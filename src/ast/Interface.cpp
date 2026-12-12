#include "ast/Interface.h"

#include "ast/Decl.h"
#include "ast/Dependencies.h"
#include "ast/Mangle.h"
#include "ast/Expr.h"
#include "ast/Stmt.h"
#include "ast/Type.h"
#include "llvm/ADT/DenseSet.h"
#include "llvm/ADT/SmallVector.h"
#include "llvm/ADT/StringExtras.h"
#include "llvm/ADT/StringMap.h"
#include "llvm/Support/BLAKE3.h"
#include "llvm/Support/Casting.h"
#include <algorithm>

using namespace kern;
using llvm::dyn_cast;
using llvm::isa;

namespace {

llvm::StringRef textOf(llvm::SMLoc Start, llvm::SMLoc End) {
  return llvm::StringRef(Start.getPointer(), End.getPointer() - Start.getPointer());
}

/// Appends Text with every run of white space turned into one space, so
/// that re-indenting a declaration does not change the interface.
void appendCollapsed(llvm::StringRef Text, std::string &Out) {
  bool Space = false;
  for (char C : Text) {
    if (llvm::isSpace(C)) {
      Space = true;
      continue;
    }
    if (Space && !Out.empty() && Out.back() != '\n')
      Out += ' ';
    Space = false;
    Out += C;
  }
}

/// The interface of a module as a graph. A node is something a module
/// that uses this one can depend on; an edge says that depending on one
/// node means depending on another, the way a function that returns a
/// Token makes its callers depend on the layout of Token.
class InterfaceWriter {
public:
  InterfaceWriter(const ModuleDecl &M, const Dependencies &Deps,
                  ForeignHashFn Foreign)
      : M(M), Deps(Deps), Foreign(Foreign) {}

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
    return Out;
  }

private:
  /// The hash of everything that can be reached from Root, and its entry
  /// in the interface text.
  void addHash(unsigned Root, std::string Name, Interface &Out) {
    {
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
  }

  struct Node {
    /// Tells nodes apart and sorts them.
    std::string Key;
    /// The key as the interface text shows it.
    std::string Shown;
    /// What the node itself says: source text, or the hash of a name of
    /// another module.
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
    auto [N, New] = getNode(("name " + Name).str(), Name.str());
    if (!New)
      return N;

    std::string Text;
    std::vector<unsigned> Edges;
    const Decl *D = M.Names.lookup(Name);
    auto AppendTemplate = [&](const TemplateDecl *T) {
      // A template is instantiated, and its code generated, in the modules
      // that use it, so all of its text counts, bodies included. What the
      // bodies look up is known once they are instantiated, and is then a
      // dependency of whoever uses the instantiation.
      Text += T->isExported() ? "export " : "module ";
      appendCollapsed(textOf(T->getRange().Start, T->getRange().End), Text);
      Text += '\n';
    };
    if (const auto *T = llvm::dyn_cast_if_present<TemplateDecl>(D);
        T && (T->isClassTemplate() || T->isAliasTemplate())) {
      AppendTemplate(T);
    } else if (const auto *A = llvm::dyn_cast_if_present<AliasDecl>(D)) {
      // The name stands for the type: whoever uses it depends on what the
      // type is, and on what naming it looked up.
      Text += A->isExported() ? "export " : "module ";
      appendCollapsed(textOf(A->getRange().Start, A->getRange().End), Text);
      Text += '\n';
      addType(A->getType(), Edges);
      addUses(A, Edges);
    } else if (const auto *V = llvm::dyn_cast_if_present<VarDecl>(D)) {
      // A constant: its value is used where it is named, so all of the
      // declaration counts, and so does what working it out looked up.
      Text += V->isExported() ? "export " : "module ";
      appendCollapsed(textOf(V->getRange().Start, V->getRange().End), Text);
      Text += '\n';
      if (V->getType())
        addType(V->getType(), Edges);
      addUses(V, Edges);
    } else if (const auto *C = llvm::dyn_cast_if_present<ConceptDecl>(D)) {
      // All of it, like a template: whoever asks whether it holds depends
      // on how it is defined. What checking it looks up is a dependency
      // of the code that asked.
      Text += C->isExported() ? "export " : "module ";
      appendCollapsed(textOf(C->getRange().Start, C->getRange().End), Text);
      Text += '\n';
    } else if (const auto *R = llvm::dyn_cast_if_present<RecordDecl>(D)) {
      appendRecord(R, Text, /*WithBody=*/false);
      addRecordEdges(R, Edges);
    } else if (const auto *E = llvm::dyn_cast_if_present<EnumDecl>(D)) {
      // All of it: the names, the values as written and what it is
      // stored as. A value may be computed from names of other modules.
      Text += E->isExported() ? "export " : "module ";
      appendCollapsed(textOf(E->getRange().Start, E->getRange().End), Text);
      Text += '\n';
      addUses(E, Edges);
    } else {
      // Every function and function template of the name: a call chooses
      // among all of them.
      for (const TemplateDecl *T : M.FunctionTemplates.lookup(Name))
        AppendTemplate(T);
      for (const FunctionDecl *F : M.Functions.lookup(Name)) {
        Text += F->getCanonical()->isExported() ? "export " : "module ";
        appendSignature(F, Text, /*WithBody=*/false);
        Text += '\n';
        addSignatureEdges(F, Edges);
      }
    }
    // The specializations that are found through this name.
    for (const RecordDecl *S : M.Specializations)
      if (S->getSpecOwner() == Name) {
        appendRecord(S, Text, /*WithBody=*/false);
        addRecordEdges(S, Edges);
      }
    for (const TemplateDecl *S : M.PartialSpecializations)
      if (llvm::cast<RecordDecl>(S->getPattern())->getSpecOwner() == Name)
        AppendTemplate(S);
    // Nothing of that name: declaring one later is a change.
    if (Text.empty())
      Text = "(none)\n";
    Nodes[N].Content = std::move(Text);
    Nodes[N].Edges = std::move(Edges);
    return N;
  }

  /// What a module that runs a function of the name while it is compiled
  /// depends on, beyond the name: the bodies of its constexpr functions,
  /// or of the constexpr member functions of its class, and what those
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
    if (const auto *R = llvm::dyn_cast_if_present<RecordDecl>(D)) {
      if (hasConstexprBodies(R)) {
        appendRecord(R, Text, /*WithBody=*/true);
        addBodyEdges(R, Edges);
      }
    } else if (!llvm::isa_and_present<TemplateDecl>(D)) {
      for (const FunctionDecl *F : M.Functions.lookup(Name))
        if (F->isConstexpr() || F->getCanonical()->isConstexpr()) {
          appendSignature(F, Text, /*WithBody=*/true);
          Text += '\n';
          addBodyEdges(F, Edges);
        }
    }
    for (const RecordDecl *S : M.Specializations)
      if (S->getSpecOwner() == Name && hasConstexprBodies(S)) {
        appendRecord(S, Text, /*WithBody=*/true);
        addBodyEdges(S, Edges);
      }
    Nodes[N].Content = std::move(Text);
    Nodes[N].Edges = std::move(Edges);
    return {N, !Nodes[N].Content.empty()};
  }

  static bool hasConstexprBodies(const RecordDecl *R) {
    llvm::SmallVector<const FunctionDecl *, 16> Members;
    members(R, Members);
    for (const FunctionDecl *F : Members)
      if (F->isConstexpr() && (F->getBody() || F->getDefinition()))
        return true;
    for (const RecordDecl *Nested : R->getNested())
      if (hasConstexprBodies(Nested))
        return true;
    return false;
  }

  void addBodyEdges(const FunctionDecl *F, std::vector<unsigned> &Edges) {
    const FunctionDecl *Def = F->getDefinition() ? F->getDefinition() : F;
    const UseSet *Uses = Deps.findBody(Def);
    if (!Uses)
      return;
    for (const UseSet::Name &Name : Uses->Names)
      Edges.push_back(nameNode(Name.first, Name.second));
    for (const Decl *Instance : Uses->Instances)
      Edges.push_back(instanceNode(Instance));
  }

  void addBodyEdges(const RecordDecl *R, std::vector<unsigned> &Edges) {
    llvm::SmallVector<const FunctionDecl *, 16> Members;
    members(R, Members);
    for (const FunctionDecl *F : Members)
      if (F->isConstexpr())
        addBodyEdges(F, Edges);
    for (const RecordDecl *Nested : R->getNested())
      addBodyEdges(Nested, Edges);
  }

  /// A class or function made from a template: the template, the
  /// arguments, and what its code looked up.
  unsigned instanceNode(const Decl *D) {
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
      addType(F->getParent()->getType(), Edges);
      for (const TemplateArg &Arg : F->getTemplateArgs())
        if (!Arg.IsValue || Arg.Ty->isEnum())
          addType(Arg.Ty, Edges);
    } else if (const TemplateDecl *T = D->getTemplate()) {
      Edges.push_back(nameNode(T->getModule(), T->getName()));
      // A value is part of the name of the instance and depends on
      // nothing, unless it is a value of an enum.
      for (const TemplateArg &Arg : D->getTemplateArgs())
        if (!Arg.IsValue || Arg.Ty->isEnum())
          addType(Arg.Ty, Edges);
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

  void addType(QualType T, std::vector<unsigned> &Edges) {
    while (T) {
      if (T->isReference())
        T = T->getReferent();
      else if (T->isPointer())
        T = T->getPointee();
      else
        break;
    }
    if (T && T->isEnum()) {
      const EnumDecl *E = T->getEnumDecl();
      // One declared inside a class is part of the class.
      if (const RecordDecl *Parent = E->getParentClass())
        return addType(Parent->getType(), Edges);
      // One declared inside a function is part of that function.
      if (E->getModule() && !E->getLocalFunction())
        Edges.push_back(nameNode(E->getModule(), E->getName()));
      return;
    }
    if (!T || !T->isRecord())
      return;
    const RecordDecl *R = T->getRecordDecl();
    if (R->getTemplate())
      Edges.push_back(instanceNode(R));
    else if (R->getModule())
      Edges.push_back(nameNode(R->getModule(), R->getName()));
  }

  void addUses(const Decl *D, std::vector<unsigned> &Edges) {
    const UseSet *Uses = Deps.find(D);
    if (!Uses)
      return;
    for (const UseSet::Name &Name : Uses->Names)
      Edges.push_back(nameNode(Name.first, Name.second));
    for (const Decl *Instance : Uses->Instances)
      Edges.push_back(instanceNode(Instance));
  }

  void addSignatureEdges(const FunctionDecl *F, std::vector<unsigned> &Edges) {
    addType(F->getReturnType(), Edges);
    for (const ParamDecl *P : F->getParams())
      addType(P->getType(), Edges);
    addUses(F, Edges);
  }

  static void members(const RecordDecl *R,
                      llvm::SmallVectorImpl<const FunctionDecl *> &Out) {
    Out.append(R->getConstructors().begin(), R->getConstructors().end());
    // Not the destructor the compiler made for a class with virtual
    // functions: the class's own text says all there is about it.
    if (const FunctionDecl *Dtor = R->getDestructor();
        Dtor && !Dtor->isImplicit())
      Out.push_back(Dtor);
    Out.append(R->getMethods().begin(), R->getMethods().end());
    Out.append(R->getFriends().begin(), R->getFriends().end());
  }

  /// A caller needs the layout of a class it receives by value, the
  /// signatures of its members, and whatever its default member
  /// initializers use: they run where the object is created.
  void addRecordEdges(const RecordDecl *R, std::vector<unsigned> &Edges) {
    for (const FieldDecl *Field : R->getFields())
      addType(Field->getType(), Edges);
    llvm::SmallVector<const FunctionDecl *, 16> Members;
    members(R, Members);
    for (const FunctionDecl *F : Members) {
      addType(F->getReturnType(), Edges);
      for (const ParamDecl *P : F->getParams())
        addType(P->getType(), Edges);
    }
    addUses(R, Edges);
  }

  /// The declaration up to its body. For a constructor that includes the
  /// member initializer list, which is more than a caller depends on.
  /// WithBody: also the body of a constexpr function, which another
  /// module may run while it is compiled (runNode).
  static void appendSignature(const FunctionDecl *F, std::string &Text,
                              bool WithBody) {
    llvm::SMRange Range = F->getRange();
    // "auto helper()": what a caller gets comes out of the body, which a
    // template instance made in another module may call.
    bool WholeBody = F->isReturnDeduced() ||
                     (WithBody && (F->isConstexpr() ||
                                   F->getCanonical()->isConstexpr()));
    appendCollapsed(textOf(Range.Start, F->getBody() && !WholeBody
                                            ? F->getBody()->getRange().Start
                                            : Range.End),
                    Text);
    // Declared first and defined later: the module lists the declaration
    // only, and the body is in the definition.
    if (const FunctionDecl *Def = F->getDefinition();
        WholeBody && Def && Def != F) {
      Text += '\n';
      appendCollapsed(textOf(Def->getRange().Start, Def->getRange().End),
                      Text);
    }
  }

  /// The source text of the class with the bodies of the member functions
  /// defined in it cut out. WithBody: those of the constexpr ones stay,
  /// followed by the constexpr member functions of it and of the classes
  /// nested in it that are defined outside the class.
  void appendRecord(const RecordDecl *R, std::string &Text, bool WithBody) {
    appendClassText(R, Text, WithBody);
    if (!WithBody)
      return;
    // Another module may run such a body while it is compiled, and it
    // depends on the outermost class for that (Sema::noteRun).
    for (const TranslationUnit *TU : M.getFiles())
      for (const Decl *D : TU->getDecls()) {
        const auto *F = dyn_cast<FunctionDecl>(D);
        if (!F || F->getQualifier().empty() || !F->getBody() ||
            !(F->isConstexpr() || F->getCanonical()->isConstexpr()))
          continue;
        const RecordDecl *Outer = F->getParent();
        while (Outer && Outer->getParentClass())
          Outer = Outer->getParentClass();
        if (Outer != R)
          continue;
        appendCollapsed(textOf(F->getRange().Start, F->getRange().End), Text);
        Text += '\n';
      }
  }

  static void appendClassText(const RecordDecl *R, std::string &Text,
                              bool WithBody) {
    // Those of the classes nested in it too: their text is part of it.
    llvm::SmallVector<const FunctionDecl *, 16> Members;
    llvm::SmallVector<const RecordDecl *, 4> Classes = {R};
    for (size_t I = 0; I != Classes.size(); ++I) {
      members(Classes[I], Members);
      Classes.append(Classes[I]->getNested().begin(),
                     Classes[I]->getNested().end());
    }
    llvm::SmallVector<llvm::SMRange, 16> Bodies;
    // A deduced return type comes out of the body.
    for (const FunctionDecl *F : Members)
      if (F->getBody() && !F->isReturnDeduced() &&
          !(WithBody && F->isConstexpr()))
        Bodies.push_back(F->getBody()->getRange());
    std::sort(Bodies.begin(), Bodies.end(),
              [](llvm::SMRange A, llvm::SMRange B) {
                return A.Start.getPointer() < B.Start.getPointer();
              });

    Text += R->isExported() ? "export " : "module ";
    llvm::SMLoc At = R->getRange().Start;
    for (llvm::SMRange Body : Bodies) {
      // A member function defined outside the class has its body there.
      if (Body.Start.getPointer() < At.getPointer() ||
          Body.End.getPointer() > R->getRange().End.getPointer())
        continue;
      appendCollapsed(textOf(At, Body.Start), Text);
      Text += ';';
      At = Body.End;
    }
    appendCollapsed(textOf(At, R->getRange().End), Text);
    Text += '\n';
  }

  const ModuleDecl &M;
  const Dependencies &Deps;
  ForeignHashFn Foreign;
  std::vector<Node> Nodes;
  llvm::StringMap<unsigned> Index;
};

} // namespace

Interface kern::getInterface(const ModuleDecl &M, const Dependencies &Deps,
                             ForeignHashFn Foreign) {
  return InterfaceWriter(M, Deps, Foreign).run();
}
