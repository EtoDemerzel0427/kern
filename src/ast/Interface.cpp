#include "ast/Interface.h"

#include "ast/Decl.h"
#include "ast/Dependencies.h"
#include "ast/Expr.h"
#include "ast/Mangle.h"
#include "ast/Stmt.h"
#include "ast/Type.h"
#include "basic/Diagnostic.h"
#include "lex/Lexer.h"
#include "llvm/ADT/DenseSet.h"
#include "llvm/ADT/SmallVector.h"
#include "llvm/ADT/StringExtras.h"
#include "llvm/ADT/StringMap.h"
#include "llvm/Support/BLAKE3.h"
#include "llvm/Support/Casting.h"
#include "llvm/Support/ErrorHandling.h"
#include "llvm/Support/MemoryBuffer.h"
#include "llvm/Support/SourceMgr.h"
#include "llvm/Support/raw_ostream.h"
#include <algorithm>
#include <functional>

using namespace kern;
using llvm::dyn_cast;
using llvm::isa;

namespace {

/// The interface of a module as a graph. A node is something a module
/// that uses this one can depend on; an edge says that depending on one
/// node means depending on another, the way a function that returns a
/// Token makes its callers depend on the layout of Token.
class InterfaceWriter {
public:
  InterfaceWriter(const ModuleDecl &M, const Dependencies &Deps,
                  ForeignHashFn Foreign, CodeFn Code, PlaceFn Place)
      : M(M), Deps(Deps), Foreign(Foreign), Code(Code), Place(Place), Decls(M) {
  }

  Interface run() {
    std::vector<llvm::StringRef> Names;
    for (const auto &Entry : M.Names)
      Names.push_back(Entry.first());
    std::sort(Names.begin(), Names.end());

    Interface Out;
    Out.Text = "module " + M.getName() + "\n";
    for (llvm::StringRef Name : Names) {
      addHash(nameNode(&M, Name), Name.str(), Out);
      // Running it while compiling has a hash of its own, for a name with
      // constexpr function bodies.
      auto [Run, HasBodies] = runNode(Name);
      if (HasBodies)
        addHash(Run, "run:" + Name.str(), Out);
    }
    std::vector<llvm::StringRef> Sorted(Decls.byName().keys().begin(),
                                        Decls.byName().keys().end());
    std::sort(Sorted.begin(), Sorted.end());
    for (llvm::StringRef Name : Sorted)
      addHash(placeNode(Name), Name.str(), Out);
    if (unsigned Passed = importsNode(); !Nodes[Passed].Content.empty())
      addHash(Passed, "import:", Out);
    return Out;
  }

private:
  /// The hash of everything that can be reached from Root, and its entry
  /// in the interface text.
  void addHash(unsigned Root, std::string Name, Interface &Out) {
    // Everything that can be reached, in an order that does not depend
    // on how it was reached.
    std::vector<unsigned> Reached = {Root};
    llvm::DenseSet<unsigned> Seen = {Root};
    for (size_t I = 0; I != Reached.size(); ++I)
      for (unsigned To : Nodes[Reached[I]].Edges)
        if (Seen.insert(To).second)
          Reached.push_back(To);
    std::sort(Reached.begin() + 1, Reached.end(), [&](unsigned A, unsigned B) {
      return Nodes[A].Key < Nodes[B].Key;
    });

    llvm::BLAKE3 Hash;
    auto Add = [&](llvm::StringRef Text) {
      // The length keeps "ab" + "c" apart from "a" + "bc".
      uint64_t Size = Text.size();
      Hash.update(llvm::ArrayRef<uint8_t>(
          reinterpret_cast<const uint8_t *>(&Size), sizeof(Size)));
      Hash.update(Text);
    };
    for (unsigned N : Reached) {
      Add(Nodes[N].Key);
      Add(Nodes[N].Content);
    }
    std::string Hex = llvm::toHex(Hash.final<16>(), /*LowerCase=*/true);

    Out.Text += "[" + Name + "] " + Hex + "\n" + Nodes[Root].Content;
    for (size_t I = 1; I != Reached.size(); ++I)
      Out.Text += (I == 1 ? "  needs: " : ", ") + Nodes[Reached[I]].Shown;
    if (Reached.size() > 1)
      Out.Text += '\n';
    Out.Hashes.emplace_back(std::move(Name), std::move(Hex));
  }

  struct Node {
    /// Tells nodes apart and sorts them.
    std::string Key;
    /// The key as the interface text shows it.
    std::string Shown;
    /// What the node itself says (InterfaceWriter's description of a
    /// declaration, or the hash of a name of another module), one line per
    /// part, the parts of a class indented.
    std::string Content;
    std::vector<unsigned> Edges;
  };

  /// The node with a key, and whether it is new.
  std::pair<unsigned, bool> getNode(std::string Key, std::string Shown) {
    auto [It, New] = Index.try_emplace(Key, Nodes.size());
    if (New) {
      Nodes.emplace_back();
      Nodes.back().Key = std::move(Key);
      Nodes.back().Shown = std::move(Shown);
    }
    return {It->second, New};
  }

  /// The imports a module that imports this one gets with it.
  unsigned importsNode() {
    std::vector<llvm::StringRef> Passed;
    for (const TranslationUnit *TU : M.getFiles())
      for (const ImportDecl &Import : TU->getImports())
        if (Import.Exported && !llvm::is_contained(Passed, Import.Namespace))
          Passed.push_back(Import.Namespace);
    std::sort(Passed.begin(), Passed.end());
    unsigned N = getNode("imports", "import:").first;
    for (llvm::StringRef Name : Passed)
      Nodes[N].Content += ("export import " + Name + "\n").str();
    return N;
  }

  /// A name at the namespace scope of a module. For another module that
  /// is one hash, which already covers what the name leads to there.
  unsigned nameNode(const ModuleDecl *Mod, llvm::StringRef Name) {
    if (Mod != &M) {
      std::string Qualified = (Mod->getNamespace() + "::" + Name).str();
      auto [N, New] = getNode("ext " + Qualified, Qualified);
      if (New)
        Nodes[N].Content = Foreign(*Mod, Name);
      return N;
    }
    // What running a function of the name depends on, noted by
    // Sema::noteRun.
    if (Name.starts_with("run:"))
      return runNode(Name.drop_front(4)).first;
    if (Name.starts_with("at:"))
      return placeNode(Name);
    auto [N, New] = getNode(("name " + Name).str(), Name.str());
    if (!New)
      return N;

    std::string Text;
    std::vector<unsigned> Edges;
    const Decl *D = M.Names.lookup(Name);
    // What a using-declaration names is described where it is declared.
    if (auto It = M.Usings.find(Name); It != M.Usings.end())
      for (const UsingDecl *U : It->second) {
        Text += (U->isExported() ? "export using " : "module using ") +
                U->getQualifier().str() + "::" + Name.str() + "\n";
        if (U->getSource())
          Edges.push_back(nameNode(U->getSource(), Name));
      }
    if (D && (!M.declares(D) || llvm::isa<UsingDecl>(D)))
      D = nullptr;
    if (const auto *T = llvm::dyn_cast_if_present<TemplateDecl>(D);
        T && (T->isClassTemplate() || T->isAliasTemplate())) {
      describeTemplate(T, Text, 0);
    } else if (const auto *A = llvm::dyn_cast_if_present<AliasDecl>(D)) {
      describeAlias(A, Text, Edges, 0);
    } else if (const auto *V = llvm::dyn_cast_if_present<VarDecl>(D)) {
      describeVar(V, Text, Edges, 0);
    } else if (const auto *C = llvm::dyn_cast_if_present<ConceptDecl>(D)) {
      // A concept is checked where it is used: whoever asks whether it
      // holds depends on how it is written, and what checking it looks
      // up is a dependency of the code that asked.
      Text += C->isExported() ? "export " : "module ";
      appendTokens(C->getRange(), Text);
      Text += '\n';
    } else if (const auto *R = llvm::dyn_cast_if_present<RecordDecl>(D)) {
      describeRecord(R, Text, Edges, 0);
    } else if (const auto *E = llvm::dyn_cast_if_present<EnumDecl>(D)) {
      describeEnum(E, Text, 0);
    } else {
      // Every function and function template of the name: a call chooses
      // among all of them.
      for (const TemplateDecl *T : M.FunctionTemplates.lookup(Name))
        describeTemplate(T, Text, 0);
      for (const FunctionDecl *F : M.Functions.lookup(Name))
        describeFunction(F, Text, Edges, 0);
    }
    // The specializations that are found through this name.
    for (const RecordDecl *S : M.Specializations)
      if (S->getSpecOwner() == Name)
        describeRecord(S, Text, Edges, 0);
    for (const TemplateDecl *S : M.PartialSpecializations)
      if (llvm::cast<RecordDecl>(S->getPattern())->getSpecOwner() == Name)
        describeTemplate(S, Text, 0);
    // Nothing of that name: declaring one later is a change.
    if (Text.empty())
      Text = "(none)\n";
    Nodes[N].Content = std::move(Text);
    Nodes[N].Edges = std::move(Edges);
    return N;
  }

  /// Where the declarations of a name are written, and their text as it is
  /// laid out: what the places inside them depend on.
  unsigned placeNode(llvm::StringRef Name) {
    auto [N, New] = getNode(Name.str(), Name.str());
    if (!New)
      return N;
    auto Add = [&](llvm::SMRange Range) {
      llvm::StringRef Text(Range.Start.getPointer(),
                           Range.End.getPointer() - Range.Start.getPointer());
      Nodes[N].Content +=
          "at " + Place(Range.Start) + " " +
          llvm::toHex(llvm::BLAKE3::hash<16>(llvm::arrayRefFromStringRef(Text)),
                      /*LowerCase=*/true) +
          "\n";
    };
    if (Name == "at:") {
      for (const TranslationUnit *TU : M.getFiles())
        Add(TU->getExtent());
    } else {
      if (auto It = Decls.byName().find(Name); It != Decls.byName().end())
        for (llvm::SMRange Range : It->second)
          Add(Range);
    }
    return N;
  }

  /// What a module that runs a function of the name while it is compiled
  /// depends on, beyond the name: the code of its constexpr functions, or
  /// of the constexpr member functions of its class, and what their
  /// bodies looked up. A module that only calls the function depends on
  /// the name alone, so a change to such a body recompiles only the
  /// modules that ran it. Whether there are any such bodies is the second
  /// part.
  std::pair<unsigned, bool> runNode(llvm::StringRef Name) {
    auto [N, New] = getNode(("run " + Name).str(), ("run:" + Name).str());
    if (!New)
      return {N, !Nodes[N].Content.empty()};
    std::string Text;
    std::vector<unsigned> Edges = {nameNode(&M, Name)};
    const Decl *D = M.Names.lookup(Name);
    if (D && (!M.declares(D) || llvm::isa<UsingDecl>(D)))
      D = nullptr;
    if (const auto *R = llvm::dyn_cast_if_present<RecordDecl>(D)) {
      addConstexprCode(R, Text, Edges);
    } else if (!llvm::isa_and_present<TemplateDecl>(D)) {
      for (const FunctionDecl *F : M.Functions.lookup(Name))
        if (F->isConstexpr() || F->getCanonical()->isConstexpr())
          addCode(F, Text, Edges);
    }
    for (const RecordDecl *S : M.Specializations)
      if (S->getSpecOwner() == Name)
        addConstexprCode(S, Text, Edges);
    Nodes[N].Content = std::move(Text);
    Nodes[N].Edges = std::move(Edges);
    return {N, !Nodes[N].Content.empty()};
  }

  /// The code of the constexpr member functions of a class and of the
  /// classes nested in it, wherever they are defined.
  void addConstexprCode(const RecordDecl *R, std::string &Text,
                        std::vector<unsigned> &Edges) {
    llvm::SmallVector<const FunctionDecl *, 16> Members;
    members(R, Members);
    for (const FunctionDecl *F : Members)
      if (F->isConstexpr() && (F->getBody() || F->getDefinition()))
        addCode(F, Text, Edges);
    for (const RecordDecl *Nested : R->getNested())
      if (Nested->isMade())
        addConstexprCode(Nested, Text, Edges);
  }

  /// The code of function F, which has a body here or in a definition
  /// elsewhere, and what that body looked up; the lambdas it makes or
  /// calls have their code in their own nodes (localNode).
  void addCode(const FunctionDecl *F, std::string &Text,
               std::vector<unsigned> &Edges) {
    const FunctionDecl *Def = F->getDefinition() ? F->getDefinition() : F;
    if (!Def->getBody() || Def->isDeleted())
      return;
    std::string KIR;
    std::vector<const FunctionDecl *> Callees;
    if (!Code(Def, KIR, Callees))
      llvm::report_fatal_error(llvm::Twine("kernc: internal error: '") +
                               getSymbolName(Def) +
                               "' has a body but no code");
    // The code itself is long; its hash stands for it.
    Text += "code " + getSymbolName(Def) + " " +
            llvm::toHex(llvm::BLAKE3::hash<16>(llvm::arrayRefFromStringRef(KIR)),
                        /*LowerCase=*/true) +
            "\n";
    for (const FunctionDecl *Callee : Callees)
      if (Callee->isInLocalType())
        Edges.push_back(localNode(outermost(Callee->getParent())));
    addUses(Deps.findBody(Def), Edges);
  }

  /// The class R is declared inside, if any, at namespace scope or in a
  /// function.
  static const RecordDecl *outermost(const RecordDecl *R) {
    while (R->getParentClass())
      R = R->getParentClass();
    return R;
  }

  /// A type that has no name another module could look up: a lambda's
  /// class, or a class or an enum declared in a function, reached through
  /// the type of a constant or a deduced return type. The member functions
  /// are made in every module that has the constant (spec §6.1), so their
  /// code counts.
  unsigned localNode(const Decl *D) {
    QualType T = llvm::isa<RecordDecl>(D)
                     ? llvm::cast<RecordDecl>(D)->getType()
                     : llvm::cast<EnumDecl>(D)->getType();
    auto [N, New] = getNode("local " + getTypeSymbol(T), typeText(T));
    if (!New)
      return N;
    std::string Text;
    std::vector<unsigned> Edges;
    if (const auto *R = llvm::dyn_cast<RecordDecl>(D)) {
      describeRecord(R, Text, Edges, 0);
      auto AddCode = [&](auto &Self, const RecordDecl *C) -> void {
        for (const FunctionDecl *F : C->getMemberFunctions())
          addCode(F, Text, Edges);
        for (const RecordDecl *N : C->getNested())
          if (N->isMade())
            Self(Self, N);
      };
      AddCode(AddCode, R);
    } else {
      describeEnum(llvm::cast<EnumDecl>(D), Text, 0);
    }
    Nodes[N].Content = std::move(Text);
    Nodes[N].Edges = std::move(Edges);
    return N;
  }

  /// A value is part of the name of the instance and depends on nothing,
  /// unless its type is declared somewhere.
  static bool dependsOnType(const TemplateArg &Arg) {
    return !Arg.IsValue || Arg.Ty->isEnum() || Arg.Other;
  }

  /// What stands for D, made from a template: the template and the
  /// arguments.
  void addNaming(const Decl *D, std::vector<unsigned> &Edges) {
    const TemplateDecl *T = D->getTemplate();
    if (!T)
      return;
    // One declared in a class is part of that.
    if (const RecordDecl *Outer = T->getOuterClass())
      addType(Outer->getType(), Edges);
    else
      Edges.push_back(nameNode(T->getModule(), T->getName()));
    addArguments(D, Edges);
  }

  void addArguments(const Decl *D, std::vector<unsigned> &Edges) {
    for (const TemplateArg &Arg : D->getTemplateArgs()) {
      if (dependsOnType(Arg))
        addType(Arg.Ty, Edges);
      // The value itself is in the name of the instance; what it points
      // at is not.
      if (Arg.IsValue && Arg.Other) {
        std::string InName;
        appendValue(Arg.Other->Value, InName, Edges);
      }
    }
  }

  /// A variable whose address is in a value. Whoever has the address can
  /// make the variable, first value and all, in its own object file, so it
  /// depends on more than which variable it is.
  unsigned variableNode(const VarDecl *V) {
    const RecordDecl *R = V->getParentClass();
    if (!R)
      return nameNode(V->getModule(), V->getName());
    if (R->isInstantiated())
      return instanceNode(V);
    R = outermost(R);
    return nameNode(R->getModule(),
                    R->isSpecialization() ? R->getSpecOwner() : R->getName());
  }

  /// The same for a static local variable.
  unsigned staticNode(const StaticLocalRef &S) {
    std::string Name = getSymbolName(S);
    auto [N, New] = getNode("static " + Name, Name);
    if (!New)
      return N;
    std::string Text = "static " + typeText(S.Ty);
    std::vector<unsigned> Edges;
    addType(S.Ty, Edges);
    if (S.Init) {
      Text += " = ";
      appendValue(S.Init, Text, Edges);
    }
    Nodes[N].Content = Text + "\n";
    Nodes[N].Edges = std::move(Edges);
    return N;
  }

  /// A class made from a template, for code that only names it: what is in it
  /// does not matter. Code that uses that says so itself (UseSet::Instances),
  /// so a module does not look different to others because something else has
  /// made the class.
  unsigned namedNode(const RecordDecl *R) {
    if (R->isSpecialization())
      return nameNode(R->getModule(), R->getSpecOwner());
    std::string Name = R->getQualifiedName();
    auto [N, New] = getNode("named " + getClassSymbol(R), Name);
    if (!New)
      return N;
    std::vector<unsigned> Edges;
    addNaming(R, Edges);
    addUses(Deps.findNaming(R), Edges);
    Nodes[N].Edges = std::move(Edges);
    return N;
  }

  /// A class or function made from a template: the template, the
  /// arguments, and what its code looked up. Also a class declared inside
  /// such a class, which is made apart from it, and a static member of one.
  unsigned instanceNode(const Decl *D) {
    if (const auto *V = dyn_cast<VarDecl>(D)) {
      std::string Name = getSymbolName(V);
      auto [N, New] = getNode("inst " + Name, Name);
      if (New) {
        std::vector<unsigned> Edges = {instanceNode(V->getParentClass())};
        if (V->getType())
          addType(V->getType(), Edges);
        addUses(Deps.find(V), Edges);
        Nodes[N].Edges = std::move(Edges);
      }
      return N;
    }
    const auto *R = dyn_cast<RecordDecl>(D);
    const auto *F = dyn_cast<FunctionDecl>(D);
    // A specialization is a class of the module it is written in.
    if (R && R->isSpecialization())
      return nameNode(R->getModule(), R->getSpecOwner());
    // Two enums declared in different functions can have the same name,
    // and so can the classes made from a template for them; the symbol
    // tells them apart.
    std::string Name = R ? R->getQualifiedName() : getSymbolName(F);
    auto [N, New] =
        getNode("inst " + (R ? getClassSymbol(R) : Name), Name);
    if (!New)
      return N;
    std::vector<unsigned> Edges;
    // A member function of an instantiated class is described by its
    // class and by what its own body looked up. One made from a member
    // template also by its own template arguments; the template is part
    // of the class.
    if (F && F->getParent()) {
      addHeld(F->getParent()->getType(), Edges);
      addArguments(F, Edges);
    } else if (R && !R->getTemplate()) {
      Edges.push_back(instanceNode(R->getParentClass()));
    } else if (R) {
      Edges.push_back(namedNode(R));
    } else {
      addNaming(D, Edges);
    }
    // Made from a partial specialization: that is its code.
    if (const TemplateDecl *P = R ? R->getPatternTemplate() : nullptr;
        P && P != R->getTemplate())
      Edges.push_back(nameNode(
          P->getModule(),
          llvm::cast<RecordDecl>(P->getPattern())->getSpecOwner()));
    if (R)
      addRecordEdges(R, Edges);
    else
      addSignatureEdges(F, Edges);
    Nodes[N].Edges = std::move(Edges);
    return N;
  }

  /// What a module that uses type T depends on: the classes and enums it
  /// is made of (forEachTypeDeclIn).
  void addType(QualType T, std::vector<unsigned> &Edges) {
    forEachTypeDeclIn(T, [&](const Decl *D) {
      if (const auto *E = dyn_cast<EnumDecl>(D)) {
        if (E->getLocalFunction())
          Edges.push_back(localNode(E));
        else if (E->getModule())
          Edges.push_back(nameNode(E->getModule(), E->getName()));
        return false;
      }
      const auto *R = llvm::cast<RecordDecl>(D);
      if (R->isClosure() || R->getLocal())
        Edges.push_back(localNode(outermost(R)));
      else if (R->getTemplate() || R->isSpecialization())
        Edges.push_back(namedNode(R));
      else if (R->getModule())
        Edges.push_back(nameNode(R->getModule(), R->getName()));
      return false;
    });
  }

  /// The same for the type of a member or a base: an object of the class has
  /// it inside, so what is in it matters too.
  void addHeld(QualType T, std::vector<unsigned> &Edges) {
    addType(T, Edges);
    T = getBaseElementType(T);
    if (T && T->isRecord())
      if (const RecordDecl *R = T->getRecordDecl();
          R->isInstantiated() && R->isMade())
        Edges.push_back(instanceNode(R));
  }

  void addUses(const UseSet *Uses, std::vector<unsigned> &Edges) {
    if (!Uses)
      return;
    for (const UseSet::Name &Name : Uses->Names)
      Edges.push_back(nameNode(Name.first, Name.second));
    for (const Decl *Instance : Uses->Instances)
      Edges.push_back(instanceNode(Instance));
    for (const Decl *Named : Uses->Named)
      Edges.push_back(namedNode(llvm::cast<RecordDecl>(Named)));
  }

  void addSignatureEdges(const FunctionDecl *F, std::vector<unsigned> &Edges) {
    addType(F->getReturnType(), Edges);
    for (const ParamDecl *P : F->getParams())
      addType(P->getType(), Edges);
    addUses(Deps.find(F), Edges);
  }

  static void members(const RecordDecl *R,
                      llvm::SmallVectorImpl<const FunctionDecl *> &Out) {
    for (const FunctionDecl *F : R->getMemberFunctions())
      Out.push_back(F);
  }

  /// A caller needs the layout of a class it receives by value, the
  /// signatures of its members, and whatever its default member
  /// initializers use: they run where the object is created. The same
  /// for the classes declared inside it.
  void addRecordEdges(const RecordDecl *R, std::vector<unsigned> &Edges) {
    for (const FieldDecl *Field : R->getFields())
      addHeld(Field->getType(), Edges);
    llvm::SmallVector<const FunctionDecl *, 16> Members;
    members(R, Members);
    for (const FunctionDecl *F : Members) {
      addType(F->getReturnType(), Edges);
      for (const ParamDecl *P : F->getParams())
        addType(P->getType(), Edges);
    }
    for (const VarDecl *V : R->getStaticVars())
      addType(V->getType(), Edges);
    for (const AliasDecl *A : R->getAliases())
      addType(A->getType(), Edges);
    addUses(Deps.find(R), Edges);
    for (const RecordDecl *Nested : R->getNested())
      if (!Nested->isInstantiated())
        addRecordEdges(Nested, Edges);
  }

  // The descriptions. Each writes one line per part at the given indent,
  // a member with its access, and adds the edges of what it writes.

  /// What the parser made of a name because of something elsewhere in the
  /// file or module: "h" with "namespace h = net::http;", and "move" with
  /// "using std::move;".
  void appendMeaning(llvm::StringRef Name,
                     llvm::ArrayRef<NamespaceAlias> Aliases,
                     std::string &Text) {
    for (const NamespaceAlias &A : Aliases)
      if (A.Name == Name)
        Text += ("=" + A.Target).str();
    if (auto It = M.Usings.find(Name); It != M.Usings.end())
      for (const UsingDecl *U : It->second)
        if (U->isBuiltin())
          Text += "=std";
  }

  /// The tokens of a piece of source, one space apart: what it says, not
  /// how it is laid out or commented.
  void appendTokens(llvm::SMRange Range, std::string &Text) {
    if (!Range.Start.isValid() || !Range.End.isValid()) {
      Text += "(implicit)";
      return;
    }
    std::unique_ptr<llvm::MemoryBuffer> Buffer =
        llvm::MemoryBuffer::getMemBufferCopy(llvm::StringRef(
            Range.Start.getPointer(),
            Range.End.getPointer() - Range.Start.getPointer()));
    Lexer L(*Buffer, LexDiags);
    bool First = true;
    llvm::ArrayRef<NamespaceAlias> Aliases = aliasesAt(Range.Start);
    for (const Token &T : L.lexAll()) {
      if (T.is(tok::eof))
        break;
      if (!First)
        Text += ' ';
      First = false;
      Text += T.getText();
      if (T.is(tok::identifier))
        appendMeaning(T.getText(), Aliases, Text);
    }
  }

  /// Those of the file that Loc is in.
  llvm::ArrayRef<NamespaceAlias> aliasesAt(llvm::SMLoc Loc) const {
    for (const TranslationUnit *TU : M.getFiles())
      if (Loc.getPointer() >= TU->getExtent().Start.getPointer() &&
          Loc.getPointer() < TU->getExtent().End.getPointer())
        return TU->getAliases();
    return {};
  }

  static void appendHead(const Decl *D, AccessSpecifier Access,
                         std::string &Text, unsigned Indent) {
    Text.append(Indent, ' ');
    if (Indent)
      Text += getSpelling(Access) + std::string(" ");
    else
      Text += D->isExported() ? "export " : "module ";
  }

  /// The attributes that a module using D is told about.
  static void appendAttributes(const Decl *D, std::string &Text) {
    const DeclAttributes *A = D->getAttributes();
    if (!A)
      return;
    auto Append = [&](llvm::StringRef Name, llvm::StringRef Reason) {
      Text += "[[" + Name.str();
      if (!Reason.empty())
        Text += "(\"" + Reason.str() + "\")";
      Text += "]] ";
    };
    if (A->Nodiscard)
      Append("nodiscard", A->NodiscardReason);
    if (A->Noreturn)
      Append("noreturn", {});
    if (A->Deprecated)
      Append("deprecated", A->DeprecatedReason);
  }

  /// A template, whose code is made in the modules that use it: all of
  /// it, bodies included. What the bodies look up is known once they are
  /// instantiated, and is then a dependency of whoever uses the instance.
  void describeTemplate(const TemplateDecl *T, std::string &Text,
                        unsigned Indent) {
    appendHead(T, T->getAccess(), Text, Indent);
    appendTokens(T->getRange(), Text);
    Text += '\n';
  }

  /// A type as it was resolved; one with no name of its own (localNode)
  /// with its symbol, which tells it apart.
  static std::string typeText(QualType T) {
    std::string Text = toString(T);
    bool Local = forEachTypeDeclIn(T, [](const Decl *D) {
      if (const auto *R = dyn_cast<RecordDecl>(D))
        return R->isClosure() || R->getLocal();
      return llvm::cast<EnumDecl>(D)->getLocalFunction() != nullptr;
    });
    if (Local)
      Text += " [" + getTypeSymbol(T) + "]";
    return Text;
  }

  void describeAlias(const AliasDecl *A, std::string &Text,
                     std::vector<unsigned> &Edges, unsigned Indent) {
    appendHead(A, A->getAccess(), Text, Indent);
    appendAttributes(A, Text);
    Text += "using " + A->getName().str() + " = " + typeText(A->getType()) +
            "\n";
    addType(A->getType(), Edges);
  }

  void describeEnum(const EnumDecl *E, std::string &Text, unsigned Indent) {
    if (E->getLocalFunction())
      Text.append(Indent, ' ');
    else
      appendHead(E, E->getAccess(), Text, Indent);
    Text += "enum class ";
    appendAttributes(E, Text);
    Text +=
        E->getQualifiedName() + " : " + toString(E->getUnderlyingType()) + " {";
    for (const EnumeratorDecl *Value : E->getEnumerators()) {
      Text += Value == E->getEnumerators().front() ? " " : ", ";
      appendAttributes(Value, Text);
      Text +=
          Value->getName().str() + " = " + std::to_string(Value->getValue());
    }
    Text += " }\n";
  }

  /// A constant's value as the program's data has it (ConstValue).
  void appendValue(const ConstValue *V, std::string &Text,
                   std::vector<unsigned> &Edges) {
    auto Path = [&] {
      for (uint32_t Step : V->Path)
        Text += "." + std::to_string(Step);
      if (V->Int64)
        Text += "+end";
    };
    switch (V->TheKind) {
    case ConstValue::Zero:
      Text += "zero";
      return;
    case ConstValue::Int:
      Text += std::to_string(V->Int64);
      return;
    case ConstValue::Float:
      Text += "float " + V->Digits.str();
      return;
    case ConstValue::String: {
      llvm::raw_string_ostream OS(Text);
      OS << '"';
      llvm::printEscapedString(V->Digits, OS);
      OS << "\"+" << V->Int64;
      return;
    }
    case ConstValue::Aggregate:
    case ConstValue::Union:
      if (V->TheKind == ConstValue::Union)
        Text += "member " + std::to_string(V->Int64) + " ";
      Text += '{';
      for (size_t I = 0; I != V->Members.size(); ++I) {
        if (I)
          Text += ", ";
        appendValue(V->Members[I], Text, Edges);
      }
      Text += '}';
      return;
    case ConstValue::Function:
      Text += "&" + getSymbolName(V->Fn);
      // A lambda's operator() is made where the constant is.
      if (V->Fn->isInLocalType())
        Edges.push_back(localNode(outermost(V->Fn->getParent())));
      return;
    case ConstValue::Address:
      Text += "&" + (V->Var ? getSymbolName(V->Var) +
                                  (V->Temporary ? ".temporary" : "")
                            : getSymbolName(*V->Static));
      Path();
      Edges.push_back(V->Var ? variableNode(V->Var) : staticNode(*V->Static));
      return;
    case ConstValue::Object:
      Text += "&(";
      appendValue(V->Members[0], Text, Edges);
      Text += ')' + V->Members[0]->Symbol.str();
      Path();
      return;
    }
  }

  void describeVar(const VarDecl *V, std::string &Text,
                   std::vector<unsigned> &Edges, unsigned Indent) {
    appendHead(V, V->getAccess(), Text, Indent);
    appendAttributes(V, Text);
    if (Indent)
      Text += "static ";
    if (V->isConstexpr())
      Text += "constexpr ";
    if (V->isConstinit())
      Text += "constinit ";
    Text += typeText(V->getType()) + " " + V->getName().str();
    addType(V->getType(), Edges);
    if (const ConstValue *Value = V->getValue()) {
      Text += " = ";
      appendValue(Value, Text, Edges);
    }
    // A reference bound to a temporary: the temporary's value.
    if (const ConstValue *Value = V->getTemporaryValue()) {
      Text += ", temporary " + typeText(V->getTemporaryType()) + " = ";
      addType(V->getTemporaryType(), Edges);
      appendValue(Value, Text, Edges);
    }
    Text += '\n';
    // What working the value out looked up: a lambda in it calls what its
    // body names.
    addUses(Deps.find(V), Edges);
  }

  /// A function's declaration as a caller sees it: no parameter names,
  /// no body, and for a deduced return type the type it came to.
  void describeFunction(const FunctionDecl *F, std::string &Text,
                        std::vector<unsigned> &Edges, unsigned Indent) {
    const FunctionDecl *Canon = F->getCanonical();
    if (F->isFriend()) {
      Text.append(Indent, ' ');
      Text += Canon->isExported() ? "export friend " : "module friend ";
    } else {
      appendHead(Canon, F->getAccess(), Text, Indent);
    }
    if (F->isImplicit())
      Text += "compiler-made ";
    if (F->isExternC())
      Text += "extern \"C\" ";
    if (F->isStatic())
      Text += "static ";
    if (F->isExplicitObject())
      Text += "explicit-object ";
    if (F->isVirtual())
      Text += "virtual ";
    // Kern's spelling: a constructor or conversion function converts
    // only when written 'implicit'.
    if (F->isConverting())
      Text += "implicit ";
    if (F->isImmediate() || Canon->isImmediate())
      Text += "consteval ";
    else if (F->isConstexpr() || Canon->isConstexpr())
      Text += "constexpr ";
    appendAttributes(F, Text);
    if (!F->isConstructor() && !F->isDestructor()) {
      // Known once somebody asks, who then depends on the members it is
      // worked out from (Sema::settleComparison).
      if (F->isDefaultedOrder() && F->isReturnDeduced())
        Text += "auto ";
      else if (F->isReturnDeduced())
        Text += "auto(" + typeText(F->getReturnType()) + ") ";
      else
        Text += typeText(F->getReturnType()) + " ";
    }
    if (F->isDestructor() && !F->getName().starts_with("~"))
      Text += '~';
    Text += F->getName();
    Text += '(';
    for (const ParamDecl *P : F->getParams()) {
      if (P != F->getParams().front())
        Text += ", ";
      Text += typeText(P->getType());
      if (const Expr *Default = P->getDefaultArg()) {
        Text += " = ";
        appendTokens(Default->getRange(), Text);
      }
    }
    if (F->isVariadic())
      Text += F->getParams().empty() ? "..." : ", ...";
    Text += ')';
    if (F->isConst())
      Text += " const";
    if (F->getRefQualifier() == FunctionDecl::RefQualifier::LValue)
      Text += " &";
    else if (F->getRefQualifier() == FunctionDecl::RefQualifier::RValue)
      Text += " &&";
    if (const Expr *Requires = F->getRequiresClause()) {
      Text += " requires ";
      appendTokens(Requires->getRange(), Text);
    }
    if (F->isFinal())
      Text += " final";
    if (F->isPure())
      Text += F->getDefinition() ? " = 0 [defined]" : " = 0";
    if (F->isDeleted())
      Text += " = delete";
    else if (F->isDefaulted())
      Text += " = default";
    // Using it is an error then (Sema::reportUsedWithoutBody).
    if (!F->getDefinition() && !F->isExternC() && !F->isDeleted() &&
        !F->isDefaulted() && !F->isImplicit() && !F->isPure() &&
        !F->isInstantiated())
      Text += " [not defined]";
    if (F->isVirtual())
      Text += " [vtable " + std::to_string(F->getVTableIndex()) + "]";
    Text += '\n';
    addSignatureEdges(F, Edges);
  }

  /// A class: its bases and members in order, which is its layout; the
  /// signatures of its member functions; its virtual function table; what
  /// the compiler worked out about copying and destroying it; and the
  /// classes, enums and aliases declared inside it.
  void describeRecord(const RecordDecl *R, std::string &Text,
                      std::vector<unsigned> &Edges, unsigned Indent) {
    std::string In(Indent + 2, ' ');
    if (R->isClosure() || R->getLocal())
      Text.append(Indent, ' ');
    else
      appendHead(R, R->getAccess(), Text, Indent);
    Text += std::string(R->isClosure() ? "lambda" : R->getTagName()) + " ";
    appendAttributes(R, Text);
    Text += R->getQualifiedName();
    if (R->isFinal())
      Text += " final";
    Text += '\n';
    if (!Indent)
      addRecordEdges(R, Edges);

    for (const FieldDecl *Field : R->getFields()) {
      Text += In + getSpelling(Field->getAccess()) + " ";
      if (Field->isBase()) {
        Text += Field->isVirtualBase() ? "virtual base " : "base ";
        Text += typeText(Field->getType()) + "\n";
        continue;
      }
      if (Field->isMutable())
        Text += "mutable ";
      if (Field->isNoUniqueAddress())
        Text += "[[no_unique_address]] ";
      appendAttributes(Field, Text);
      QualType FT = Field->getType();
      Text += typeText(getBaseElementType(FT)) + " " + Field->getName().str();
      if (FT && FT->isArray())
        Text += "[" + std::to_string(FT->getArraySize()) + "]";
      if (const Expr *Init = Field->getDefaultInit()) {
        Text += " = ";
        appendTokens(Init->getRange(), Text);
      }
      Text += '\n';
    }
    llvm::SmallVector<const FunctionDecl *, 16> Members;
    members(R, Members);
    for (const FunctionDecl *F : Members)
      describeFunction(F, Text, Edges, Indent + 2);
    for (const TemplateDecl *T : R->getConstructorTemplates())
      describeTemplate(T, Text, Indent + 2);
    for (const TemplateDecl *T : R->getMemberTemplates())
      describeTemplate(T, Text, Indent + 2);
    for (const TemplateDecl *T : R->getNestedTemplates())
      describeTemplate(T, Text, Indent + 2);
    for (const TemplateDecl *T : R->getFriendFunctionTemplates())
      describeTemplate(T, Text, Indent + 2);
    for (const VarDecl *V : R->getStaticVars())
      describeVar(V, Text, Edges, Indent + 2);
    for (const UsingMember *U : R->getUsings())
      Text += In + getSpelling(U->Access) + " using " +
              (U->Class ? U->Class->getQualifiedName() : std::string("?")) +
              "::" + U->Name.str() + "\n";
    for (const RecordDecl *C : R->getFriendClasses())
      Text += In + "friend " + C->getQualifiedName() + "\n";
    for (const TemplateDecl *T : R->getFriendClassTemplates())
      Text += In + "friend " + T->getModule()->getNamespace().str() +
              "::" + T->getName().str() + "<>\n";
    for (const TemplateDecl *T : R->getGrantedFriendTemplates())
      Text += In + "friend " +
              (T->getOuterClass() ? T->getOuterClass()->getQualifiedName()
                                  : T->getModule()->getNamespace().str()) +
              "::" + T->getName().str() + "<>()\n";
    for (const FunctionDecl *F : R->getFriendFunctions())
      Text += In + "friend " + getSymbolName(F) + "\n";
    if (R->isPolymorphic()) {
      Text += In + "vtable";
      for (const FunctionDecl *F : R->getVTable())
        Text += " " + getSymbolName(F);
      Text += '\n';
    }
    Text += In + "special";
    if (R->isDeleted(RecordDecl::SM_CopyCtor))
      Text += " no-copy";
    if (R->isDeleted(RecordDecl::SM_MoveCtor))
      Text += " no-move";
    if (R->isDeleted(RecordDecl::SM_CopyAssign))
      Text += " no-copy-assign";
    if (R->isDeleted(RecordDecl::SM_MoveAssign))
      Text += " no-move-assign";
    if (R->isTriviallyCopyable())
      Text += " trivially-copyable";
    if (R->hasTrivialCopy())
      Text += " trivial-copy";
    if (R->needsDestruction())
      Text += " destroyed";
    if (R->isAbstract())
      Text += " abstract";
    Text += '\n';
    for (const EnumDecl *E : R->getEnums())
      describeEnum(E, Text, Indent + 2);
    for (const AliasDecl *A : R->getAliases())
      describeAlias(A, Text, Edges, Indent + 2);
    for (const RecordDecl *Nested : R->getNested())
      if (Nested->isMade())
        describeRecord(Nested, Text, Edges, Indent + 2);
  }

  const ModuleDecl &M;
  const Dependencies &Deps;
  ForeignHashFn Foreign;
  CodeFn Code;
  PlaceFn Place;
  DeclIndex Decls;
  /// For appendTokens: the text was lexed before, without errors.
  llvm::SourceMgr LexSources;
  DiagnosticEngine LexDiags{LexSources, llvm::nulls()};
  std::vector<Node> Nodes;
  llvm::StringMap<unsigned> Index;
};

} // namespace

Interface kern::getInterface(const ModuleDecl &M, const Dependencies &Deps,
                             ForeignHashFn Foreign, CodeFn Code,
                             PlaceFn Place) {
  return InterfaceWriter(M, Deps, Foreign, Code, Place).run();
}

DeclIndex::DeclIndex(const ModuleDecl &M) {
  ByName["at:"];
  for (const TranslationUnit *TU : M.getFiles())
    for (const Decl *D : TU->getDecls()) {
      if (!D->getRange().isValid())
        continue;
      const Decl *Of = D;
      if (const auto *T = dyn_cast<TemplateDecl>(D))
        Of = T->getPattern();
      // "T Shape::area() {...}" belongs to Shape.
      if (const auto *F = dyn_cast<FunctionDecl>(Of))
        for (const RecordDecl *R = F->getParent(); R; R = R->getParentClass())
          Of = R;
      llvm::StringRef Name = Of->getName();
      if (const auto *R = dyn_cast<RecordDecl>(Of); R && R->isSpecialization())
        Name = R->getSpecOwner();
      auto &Entry = *ByName.try_emplace(("at:" + Name).str()).first;
      Entry.second.push_back(D->getRange());
      ByAddress.push_back({D->getRange(), Entry.first()});
    }
  std::sort(ByAddress.begin(), ByAddress.end(),
            [](const auto &A, const auto &B) {
              return std::less<>()(A.first.Start.getPointer(),
                                   B.first.Start.getPointer());
            });
}

llvm::StringRef DeclIndex::nameOf(llvm::SMLoc Loc) const {
  auto After =
      std::upper_bound(ByAddress.begin(), ByAddress.end(), Loc.getPointer(),
                       [](const char *P, const auto &E) {
                         return std::less<>()(P, E.first.Start.getPointer());
                       });
  if (After != ByAddress.begin())
    if (const auto &[Range, Name] = *std::prev(After);
        !std::less<>()(Range.End.getPointer(), Loc.getPointer()))
      return Name;
  return "at:";
}
