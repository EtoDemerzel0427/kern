#include "sema/TypedChecker.h"

#include "ast/ASTContext.h"
#include "ast/Subobjects.h"
#include "basic/Diagnostic.h"
#include "basic/LibraryNames.h"
#include "lex/Lexer.h"
#include "llvm/ADT/ScopeExit.h"
#include "llvm/ADT/SmallVector.h"
#include "llvm/ADT/StringExtras.h"
#include "llvm/ADT/StringSet.h"
#include "llvm/Support/Casting.h"
#include "llvm/Support/ProgramStack.h"
#include "llvm/Support/SaveAndRestore.h"

using namespace kern;

using llvm::cast;
using llvm::dyn_cast;
using llvm::isa;

Sema::Sema(ASTContext &Ctx, DiagnosticEngine &Diags)
    : Ctx(Ctx), Diags(Diags), OuterMaker(Ctx.Pending.Maker) {
  StackStart = llvm::getStackPointer();
  Ctx.Pending.Maker = this;
}

Sema::~Sema() { Ctx.Pending.Maker = OuterMaker; }

bool Sema::needsNewStack() const {
  uintptr_t SP = llvm::getStackPointer();
  return (SP < StackStart ? StackStart - SP : SP - StackStart) > StackRoom;
}

void Sema::onNewStack(llvm::function_ref<void()> Fn) {
  llvm::SaveAndRestore<uintptr_t> Start(StackStart);
  llvm::SaveAndRestore<size_t> Room(StackRoom, NewStackSize - (1u << 20));
  llvm::runOnNewStack(NewStackSize, [&] {
    StackStart = llvm::getStackPointer();
    Fn();
  });
}

void Sema::markBroken() {
  if (Body && !Trap)
    typedBody().Broken = true;
}

void Sema::error(llvm::SMLoc Loc, const llvm::Twine &Msg,
                 llvm::ArrayRef<llvm::SMRange> Ranges) {
  // Held, it is an error of the code only if it is let through.
  if (!Held)
    markBroken();
  valueError(Loc, Msg, Ranges);
}

void Sema::valueError(llvm::SMLoc Loc, const llvm::Twine &Msg,
                      llvm::ArrayRef<llvm::SMRange> Ranges) {
  if (Trap) {
    if (Trap->Errors++ == 0)
      Trap->First = Msg.str();
    return;
  }
  if (Held) {
    Held->push_back({HeldDiag::Error, Loc, Msg.str(),
                     std::vector<llvm::SMRange>(Ranges.begin(), Ranges.end())});
    return;
  }
  Diags.error(Loc, Msg, Ranges);
}

void Sema::warning(llvm::SMLoc Loc, const llvm::Twine &Msg,
                   llvm::ArrayRef<llvm::SMRange> Ranges) {
  // Not while only asking whether something would compile.
  if (Trap)
    return;
  // Counted as reported once it is let through.
  if (Held) {
    Held->push_back({HeldDiag::Warning, Loc, Msg.str(),
                     std::vector<llvm::SMRange>(Ranges.begin(), Ranges.end())});
    return;
  }
  // Once for each place, however often its code is instantiated.
  if (!Warned.insert({Loc.getPointer(), llvm::hash_value(Msg.str())}).second)
    return;
  Diags.warning(Loc, Msg, Ranges);
}

void Sema::checkDiscarded(const hir::Expr *H) {
  while (const auto *T = dyn_cast<hir::Temp>(H))
    H = T->Init;
  if (const auto *R = dyn_cast<hir::Read>(H))
    H = R->Place;
  if (H->Ty->isVoid())
    return;
  auto Warn = [&](const std::string &What, llvm::StringRef Marked,
                  const Decl *D, const char *Else = "") {
    llvm::StringRef Reason = D->getAttributes()->NodiscardReason;
    warning(H->loc(),
            What + " is thrown away, and " + Marked +
                " is marked '[[nodiscard]]'" +
                (Reason.empty() ? std::string(Else) : ": " + Reason.str()) +
                "; if that is meant, say so with 'void(...)' around it",
            H->range());
  };
  if (const auto *C = dyn_cast<hir::Call>(H); C && C->F->isNodiscard())
    return Warn("the value '" + C->F->getName().str() + "' returns",
                "the function", C->F);
  std::string Type = "'" + toString(H->Ty.withoutConst()) + "'";
  if (const auto *C = dyn_cast<hir::Construct>(H); C && C->Ctor->isNodiscard())
    return Warn("this object of type " + Type, "the constructor", C->Ctor);
  // A value of a class or enum marked [[nodiscard]] that was computed or
  // built here; naming an object is not that.
  const Decl *D = H->Ty->isRecord() ? (const Decl *)H->Ty->getRecordDecl()
                  : H->Ty->isEnum() ? H->Ty->getEnumDecl()
                                    : nullptr;
  if (!D || !D->isNodiscard() || H->isPlace())
    return;
  if (isa<hir::Call, hir::CallPointer, hir::Cond>(H))
    Warn("this value of type " + Type, "the type", D,
         ": it says whether something worked");
  else if (isa<hir::Construct, hir::Aggregate, hir::List>(H) ||
           H->K == hir::Kind::Default)
    Warn("this object of type " + Type, "the type", D);
}

void Sema::warnDeprecated(const Decl *D, llvm::SMLoc Loc) {
  if (const auto *T = dyn_cast<TemplateDecl>(D))
    D = T->getPattern();
  if (!D->isDeprecated())
    return;
  // What is deprecated can use what else is ([dcl.attr.deprecated]).
  auto Within = [](const RecordDecl *R) {
    for (; R; R = R->getClassAround())
      if (R->isDeprecated())
        return true;
    return false;
  };
  if (Resolving && Resolving->isDeprecated())
    return;
  for (const FunctionDecl *F :
       {(const FunctionDecl *)CurFunction,
        llvm::dyn_cast_or_null<FunctionDecl>(Resolving)})
    if (F && (F->isDeprecated() || F->getCanonical()->isDeprecated() ||
              Within(F->getParent())))
      return;
  if (Within(CurRecord) || Within(currentClass()))
    return;
  const auto *F = dyn_cast<FunctionDecl>(D);
  llvm::StringRef Reason = D->getAttributes()->DeprecatedReason;
  std::string What =
      F && F->isConstructor()
          ? "this constructor of '" + F->getParent()->getName().str() + "'"
          : "'" + D->getName().str() + "'";
  warning(Loc, What + " is deprecated" + (Reason.empty() ? "" : ": ") + Reason);
}

void Sema::note(llvm::SMLoc Loc, const llvm::Twine &Msg) {
  if (Trap)
    return;
  if (Held) {
    Held->push_back({HeldDiag::Note, Loc, Msg.str(), {}});
    return;
  }
  Diags.note(Loc, Msg);
}

//===----------------------------------------------------------------------===//
// Scopes
//===----------------------------------------------------------------------===//

bool Sema::rejectStatementName(llvm::StringRef Name, llvm::SMLoc Loc) {
  if (!CurScope || !CurScope->Statement)
    return false;
  for (const Scope &Own :
       scopesWithin(CurScope->Outer, CurScope->Statement->Outer))
    if (const Decl *Outer = Own.Names.lookup(Name)) {
      error(Loc, "redefinition of '" + Name + "'");
      note(Outer->getNameLoc(),
           "previous definition is here, in the statement this body "
           "belongs to");
      return true;
    }
  return false;
}

void Sema::declare(Decl *D) {
  // "auto [a, b] = e;": the variable that holds e has no name.
  if (const auto *V = dyn_cast<VarDecl>(D); V && !V->getBindings().empty()) {
    for (VarDecl *Name : V->getBindings())
      declare(Name);
    return;
  }
  if (D->getName().empty())
    return; // an unnamed parameter
  // Namespace scope belongs to the module: it outlives this object, for
  // the modules that import this one.
  auto &Names = CurScope ? CurScope->Names : CurModule->Names;
  if (rejectStatementName(D->getName(), D->getNameLoc()))
    return;
  auto [It, Inserted] = Names.try_emplace(D->getName(), D);
  if (Inserted)
    return;
  // At namespace scope the names are declared kind by kind, not in the
  // order they are written: the error goes on the one written later.
  llvm::SMLoc Later = D->getNameLoc(), Earlier = It->second->getNameLoc();
  if (!CurScope && Later.getPointer() < Earlier.getPointer() &&
      Diags.getSourceMgr().FindBufferContainingLoc(Later) ==
          Diags.getSourceMgr().FindBufferContainingLoc(Earlier))
    std::swap(Later, Earlier);
  // "template<typename T> struct A;" and the definition.
  auto OnlyDeclared = [](const Decl *D) {
    const auto *T = dyn_cast<TemplateDecl>(D);
    return T && T->isClassTemplate() &&
           !cast<RecordDecl>(T->getPattern())->isDefined();
  };
  if (isa<TemplateDecl>(D) && isa<TemplateDecl>(It->second) &&
      (OnlyDeclared(D) || OnlyDeclared(It->second))) {
    error(Later, "'" + D->getName() +
                     "' is declared twice; a template is "
                     "written once, with its definition, and can be used "
                     "before it");
    note(Earlier, "the other declaration is here");
    return;
  }
  error(Later, "redefinition of '" + D->getName() + "'");
  note(Earlier, "previous definition is here");
}

bool Sema::changesMeaning(llvm::StringRef Name, const Decl *Found,
                          llvm::SMRange Range) {
  // Only where the members of a class are declared: bodies, default
  // arguments and default member initializers see the whole class in C++
  // too.
  if (!CurRecord || currentClass() || GrantedBy)
    return false;
  if (Found != CurRecord->findAlias(Name) &&
      Found != CurRecord->findEnum(Name) &&
      Found != CurRecord->findNested(Name) &&
      Found != CurRecord->findNestedTemplate(Name))
    return false;
  const llvm::SourceMgr &SM = Diags.getSourceMgr();
  llvm::SMLoc Member = Found->getNameLoc();
  if (Member.getPointer() < Range.Start.getPointer() ||
      SM.FindBufferContainingLoc(Member) !=
          SM.FindBufferContainingLoc(Range.Start))
    return false;
  // What C++ would find instead: a type of the class around this one, or
  // of the module.
  const Decl *Outer = nullptr;
  for (const RecordDecl *R = CurRecord->getParentClass(); R && !Outer;
       R = R->getParentClass())
    Outer = findMemberType(R, Name);
  if (!Outer)
    Outer = CurModule->Names.lookup(Name);
  if (!Outer)
    return false;
  error(Range.Start,
        "'" + Name + "' is the member declared further down, but in C++ "
        "it would still be the outer '" + Name + "' here; declare the member "
        "before its first use, or give it another name",
        Range);
  note(Member, "the member '" + Name + "' is declared here");
  note(Outer->getNameLoc(), "the outer '" + Name + "' is declared here");
  return true;
}

bool Sema::isOwnInitializerUse(llvm::StringRef Name, llvm::SMRange Range) {
  for (const VarDecl *V : llvm::reverse(Initializing)) {
    // Not the type in front of the name: "std::array<int32_t, n> n{};"
    // takes the outer n's value, as in C++.
    bool Declares =
        V->getBindings().empty()
            ? V->getName() == Name
            : llvm::any_of(V->getBindings(), [&](const VarDecl *Bound) {
                return Bound->getName() == Name;
              });
    if (!Declares ||
        Range.Start.getPointer() < V->getNameLoc().getPointer())
      continue;
    // A parameter or variable declared inside the initializer, as in a
    // lambda there, hides it: what is found is written after its name.
    if (Decl *D = lookup(Name);
        llvm::isa_and_present<VarDecl, ParamDecl>(D) &&
        D->getNameLoc().getPointer() > V->getNameLoc().getPointer())
      return false;
    error(Range.Start,
          "'" + Name + "' is used in its own initializer, where in C++ the "
          "name already means the variable being declared, which has no "
          "value yet",
          Range);
    return true;
  }
  return false;
}

bool Sema::declaresMember(const RecordDecl *R, llvm::StringRef Name) {
  return R->findField(Name) || R->findFieldPack(Name) || R->hasUsing(Name) ||
         R->findMethod(Name) || R->findMemberTemplate(Name) ||
         R->findStaticVar(Name) || R->findEnum(Name) || R->findAlias(Name) ||
         R->findNested(Name) || R->findNestedTemplate(Name);
}

namespace {
/// What C++ member lookup finds in an object ([class.member.lookup]):
/// the class whose declaration of the name is found, and the bases in
/// the object that have it. A class nearer the object hides the name in
/// the bases inside it; two that hide nothing of each other make the
/// name ambiguous, unless they are the same declaration.
struct LookupSet {
  const RecordDecl *Class = nullptr;
  llvm::SmallVector<const RecordDecl *, 1> Others; // ambiguous
  llvm::SmallVector<int, 2> Subobjects;
};

LookupSet lookupMember(const SubobjectGraph &G,
                       llvm::function_ref<bool(const RecordDecl *)> Declares) {
  std::vector<std::optional<LookupSet>> Memo(G.size());
  auto Find = [&](auto &Self, int N) -> LookupSet {
    if (Memo[N])
      return *Memo[N];
    LookupSet S;
    if (Declares(G[N].Class)) {
      S.Class = G[N].Class;
      S.Subobjects.push_back(N);
      return *(Memo[N] = S);
    }
    for (int B : G[N].Bases) {
      if (B < 0)
        continue;
      LookupSet T = Self(Self, B);
      if (!T.Class)
        continue;
      auto Within = [&](const LookupSet &Inner, const LookupSet &Outer) {
        return llvm::all_of(Inner.Subobjects, [&](int I) {
          return llvm::any_of(Outer.Subobjects,
                              [&](int O) { return G.contains(O, I); });
        });
      };
      if (!S.Class || Within(S, T)) {
        S = T;
      } else if (!Within(T, S)) {
        auto Add = [&](const RecordDecl *C) {
          if (C != S.Class && !llvm::is_contained(S.Others, C))
            S.Others.push_back(C);
        };
        Add(T.Class);
        llvm::for_each(T.Others, Add);
        for (int I : T.Subobjects)
          if (!llvm::is_contained(S.Subobjects, I))
            S.Subobjects.push_back(I);
      }
    }
    return *(Memo[N] = S);
  };
  return Find(Find, 0);
}

/// Whether a member called Name of C is one of each object: a data
/// member or a member function that is not static.
bool isPerObject(const RecordDecl *C, llvm::StringRef Name) {
  if (C->findField(Name) || C->findFieldPack(Name) ||
      C->findMemberTemplate(Name) || C->hasUsing(Name))
    return true;
  for (const FunctionDecl *M : C->getMethods())
    if (M->getName() == Name && !M->isStatic())
      return true;
  return false;
}
} // namespace

const RecordDecl *Sema::findDeclaringClass(const RecordDecl *R,
                                           llvm::StringRef Name,
                                           MemberClasses *Others) {
  askMethods(R, Name);
  // Assignment is never taken from a base: every class has its own,
  // declared or not, as in C++.
  if (declaresMember(R, Name) || Name == "operator=")
    return R;
  askBases(R);
  SubobjectGraph G(R);
  LookupSet S = lookupMember(G, [&](const RecordDecl *C) {
    askMethods(C, Name);
    return declaresMember(C, Name);
  });
  if (Others) {
    llvm::append_range(*Others, S.Others);
    if (S.Others.empty() && S.Subobjects.size() > 1 &&
        isPerObject(S.Class, Name))
      Others->push_back(S.Class); // the same class, twice in the object
  }
  return S.Class;
}

const RecordDecl *Sema::memberScope(const RecordDecl *R,
                                    llvm::StringRef Name) {
  const RecordDecl *C = findDeclaringClass(R, Name);
  return C ? C : R;
}

bool Sema::isSameMemberType(const RecordDecl *A, const RecordDecl *B,
                            llvm::StringRef Name) {
  auto TypeIn = [&](const RecordDecl *C) -> QualType {
    if (AliasDecl *Alias = C->findAlias(Name))
      return resolveAlias(Alias, Alias->getNameLoc());
    if (const EnumDecl *E = C->findEnum(Name))
      return E->getType();
    const RecordDecl *Nested = C->findNested(Name);
    return Nested ? Nested->getType() : QualType();
  };
  QualType First = TypeIn(A);
  return First && First == TypeIn(B);
}

/// The class D is a member of, if it is one.
static const RecordDecl *classWithMember(const Decl *D) {
  if (const auto *F = dyn_cast<FieldDecl>(D))
    return F->getParent();
  if (const auto *F = dyn_cast<FunctionDecl>(D))
    return F->isFriend() ? nullptr : F->getParent();
  if (const auto *T = dyn_cast<TemplateDecl>(D))
    return T->getOuterClass();
  if (const auto *V = dyn_cast<VarDecl>(D))
    return V->getParentClass();
  if (const auto *A = dyn_cast<AliasDecl>(D))
    return A->getParentClass();
  if (const auto *E = dyn_cast<EnumDecl>(D))
    return E->getParentClass();
  if (const auto *R = dyn_cast<RecordDecl>(D))
    return R->getParentClass();
  return nullptr;
}

bool Sema::checkTypeNameAccess(const Decl *D, llvm::SMLoc Loc) {
  const RecordDecl *Declared = classWithMember(D);
  if (!Declared)
    return true;
  AccessSpecifier Access;
  if (const auto *A = dyn_cast<AliasDecl>(D))
    Access = A->getAccess();
  else if (const auto *E = dyn_cast<EnumDecl>(D))
    Access = E->getAccess();
  else if (const auto *R = dyn_cast<RecordDecl>(D))
    Access = R->getAccess();
  else if (const auto *T = dyn_cast<TemplateDecl>(D);
           T && !isa<FunctionDecl>(T->getPattern()))
    Access = T->getAccess();
  else
    return true;
  // The class whose member it is there: this one or one around it. None if
  // D is found as the name of a base.
  const RecordDecl *R = implicitObjectClass();
  for (R = R ? R : CurRecord; R; R = R->getClassAround())
    if (R == Declared || R->derivesFrom(Declared))
      return checkMemberAccess(Declared, D, Access, Loc, R);
  return true;
}

bool Sema::isMemberNameUnambiguous(const Decl *D, llvm::StringRef Name,
                                   llvm::SMLoc Loc) {
  const RecordDecl *Declared = classWithMember(D);
  if (!Declared)
    return true;
  // As lookup() goes: the class the code is in, then those around it.
  const RecordDecl *R = implicitObjectClass();
  for (R = R ? R : CurRecord; R && R != Declared; R = R->getClassAround())
    if (R->derivesFrom(Declared))
      return checkUnambiguousMember(R, Name, Loc);
  return true;
}

bool Sema::checkUnambiguousMember(const RecordDecl *R, llvm::StringRef Name,
                                  llvm::SMLoc Loc) {
  MemberClasses Others;
  const RecordDecl *C = findDeclaringClass(R, Name, &Others);
  // Two aliases of one type do not disagree.
  const auto *Differs = llvm::find_if(Others, [&](const RecordDecl *Other) {
    return Other == C || !isSameMemberType(C, Other, Name);
  });
  if (!C || Differs == Others.end())
    return true;
  const RecordDecl *Other = *Differs;
  if (Other == C) {
    // "struct D : B, C" with B and C both derived from A: two A's. The
    // first base that has one makes the example.
    std::string Via = "B";
    for (const FieldDecl *F : R->getBaseFields())
      if (const RecordDecl *B = RecordDecl::classOf(F);
          B && B != C && B->derivesFrom(C)) {
        Via = B->getName().str();
        break;
      }
    error(Loc, "'" + Name + "' is ambiguous: '" + R->getName() +
                   "' has more than one '" + C->getName() + "' in it, each "
                   "with its own '" + Name + "'; name the base it is "
                   "reached through, as in '" + Via + "::" + Name +
                   "' for the '" + C->getName() + "' in '" + Via +
                   "', or make '" + C->getName() + "' a virtual base");
    note(C->getNameLoc(), "'" + C->getName() + "' is declared here");
    return false;
  }
  // C++ reports the same: neither base hides the other's member. Two
  // bases made from one template are told apart by their arguments.
  std::string First = toString(C->getType()), Second = toString(Other->getType());
  std::string Msg = "'" + Name.str() + "' is ambiguous: bases '" + First +
                    "' and '" + Second + "' of '" + R->getName().str() +
                    "' both have a member of that name; ";
  // The class of a lambda has no name to write.
  if (C->isClosure() || Other->isClosure())
    Msg += "to choose between them by the arguments, write 'using Bases::" +
           Name.str() + "...;' in '" + R->getName().str() +
           "', where 'Bases' is the pack of its bases";
  else
    Msg += "name one, as in '" + First + "::" + Name.str() + "', or declare '" +
           Name.str() + "' in '" + R->getName().str() + "'";
  error(Loc, Msg);
  note(C->getNameLoc(), "'" + C->getName() + "' is declared here");
  note(Other->getNameLoc(), "'" + Other->getName() + "' is declared here");
  return false;
}

/// The class among R and its bases that declares Name, for what is
/// declared with the class itself (no pending member functions).
const RecordDecl *Sema::declaringClass(const RecordDecl *R,
                                       llvm::StringRef Name) {
  if (declaresMember(R, Name))
    return R;
  SubobjectGraph G(R);
  return lookupMember(G, [&](const RecordDecl *C) {
           return declaresMember(C, Name);
         }).Class;
}

/// Inside a class the names of its bases mean the bases ([class.pre]/2): in
/// "struct B : geom::Shape" Shape is that one, whatever the module has under
/// the name. Not for a class made from a template, whose name can also mean
/// the template. From outside, "B::Shape" is not written (spec §5.1).
static RecordDecl *findBaseNamed(const RecordDecl *R, llvm::StringRef Name) {
  for (const FieldDecl *F : R->getBaseFields()) {
    const RecordDecl *Base = RecordDecl::classOf(F);
    if (!Base)
      continue;
    if (Base->getName() == Name && !Base->isInstantiated())
      return const_cast<RecordDecl *>(Base);
    if (RecordDecl *Found = findBaseNamed(Base, Name))
      return Found;
  }
  return nullptr;
}

Decl *Sema::findMemberType(const RecordDecl *R, llvm::StringRef Name) {
  // A base's member types are members of the derived class too.
  const RecordDecl *C = declaringClass(R, Name);
  if (!C || !declaresMember(C, Name))
    return R ? findBaseNamed(R, Name) : nullptr;
  if (EnumDecl *E = C->findEnum(Name))
    return E;
  if (AliasDecl *A = C->findAlias(Name))
    return A;
  if (RecordDecl *Nested = C->findNested(Name))
    return Nested;
  return C->findNestedTemplate(Name);
}

const Decl *Sema::findObjectMember(const RecordDecl *R, llvm::StringRef Name) {
  const RecordDecl *C = declaringClass(R, Name);
  if (!C)
    return nullptr;
  if (const FieldDecl *F = C->findField(Name))
    return F;
  if (const PackDecl *P = C->findFieldPack(Name))
    return P;
  if (const FunctionDecl *F = C->findMethod(Name))
    return F;
  if (const TemplateDecl *T = C->findMemberTemplate(Name))
    return T;
  // Only through a using-declaration.
  llvm::SmallVector<FunctionDecl *, 4> Methods;
  llvm::SmallVector<TemplateDecl *, 2> Templates;
  memberOverloads(C, Name, &Methods, &Templates);
  if (!Methods.empty())
    return Methods[0];
  return Templates.empty() ? nullptr : Templates[0];
}

/// What Kern has for Name, a macro of C++ ([cpp.predefined], <cassert>) or
/// __func__.
static llvm::StringRef insteadOfMacro(llvm::StringRef Name) {
  // <climits>, <cstdint>, <cfloat>: INT32_MAX, DBL_EPSILON.
  auto [Type, What] = Name.rsplit('_');
  if ((What == "MAX" || What == "MIN" || What == "EPSILON") &&
      llvm::StringSwitch<bool>(Type)
          .Cases({"INT8", "INT16", "INT32", "INT64", "UINT8", "UINT16",
                  "UINT32", "UINT64"},
                 true)
          .Cases({"INT", "UINT", "LONG", "ULONG", "LLONG", "ULLONG", "SHRT",
                  "USHRT", "SCHAR", "UCHAR", "SIZE", "PTRDIFF", "FLT", "DBL"},
                 true)
          .Default(false))
    return What == "MAX"   ? "; write 'std::numeric_limits<T>::max()'"
           : What == "MIN" ? "; write 'std::numeric_limits<T>::min()'"
                           : "; write 'std::numeric_limits<T>::epsilon()'";
  return llvm::StringSwitch<llvm::StringRef>(Name)
      .Cases({"__func__", "__FUNCTION__", "__PRETTY_FUNCTION__"},
             "; the name of the function is "
             "'std::source_location::current().function_name()'")
      .Case("__FILE__",
            "; the file is 'std::source_location::current().file_name()'")
      .Case("__LINE__",
            "; the line is 'std::source_location::current().line()'")
      .Cases({"__DATE__", "__TIME__"},
             "; a program cannot say when it was compiled: compiling the same "
             "code gives the same program")
      .Cases({"__APPLE__", "__linux__", "_WIN32"},
             "; the system is 'std::target::os'")
      .Cases({"__aarch64__", "__arm64__", "__x86_64__"},
             "; the processor is 'std::target::arch'")
      .Case("NDEBUG", "; 'std::assert' always checks, and 'std::debug_assert' "
                      "does unless kernc is given -fno-debug-assert")
      .Case("_Pragma", "; Kern has no preprocessor")
      .Case("assert", "; Kern's is 'std::assert', of 'import std;'")
      .Default("");
}

void Sema::reportUndeclared(llvm::StringRef Name, llvm::SMRange Range) {
  // What is wrong with the signature of a function is reported there.
  if (FunctionsByName.count(Name))
    return;
  if (Trap && !Trap->Errors)
    Trap->Undeclared = true;
  if (Lexer::isRemovedKeyword(Name))
    return; // "typeid", which the lexer reported
  error(Range.Start,
        "use of undeclared name '" + Name + "'" + insteadOfMacro(Name), Range);
  noteOuterMember(Name);
}

void Sema::noteOuterMember(llvm::StringRef Name) {
  const RecordDecl *Types = currentClass();
  if (const ClosureInfo *C = Types ? Types->getClosure() : nullptr)
    Types = C->Owner;
  if (!Types)
    Types = CurRecord;
  if (!Types) {
    noteHiddenFriend(Name);
    return;
  }
  for (const RecordDecl *R = Types->getClassAround(); R;
       R = R->getClassAround())
    if (const Decl *Member = findObjectMember(R, Name)) {
      note(Member->getNameLoc(),
           "'" + Name + "' is a member of '" + R->getName() + "'; '" +
               Types->getName() + "' is declared inside it, but is not a '" +
               R->getName() + "' and has no 'this' of one; use it on an "
               "object, as in 'o." + Name + "'");
      return;
    }
  noteHiddenFriend(Name);
}

void Sema::noteHiddenFriend(llvm::StringRef Name) {
  if (!CurModule)
    return;
  auto Visit = [&](auto &&Self, const RecordDecl *R) -> bool {
    for (const FunctionDecl *F : R->getFriends())
      if (F->getName() == Name && (F->getBody() || F->isDeleted())) {
        note(F->getNameLoc(),
             "'" + Name + "' is a friend function defined in '" +
                 R->getName() + "'; only a call with an argument of that "
                 "class finds it");
        return true;
      }
    for (const TemplateDecl *T : R->getFriendFunctionTemplates())
      if (T->getName() == Name &&
          cast<FunctionDecl>(T->getPattern())->getBody()) {
        note(T->getNameLoc(),
             "'" + Name + "' is a friend function template defined in '" +
                 R->getName() + "'; only a call with an argument of that "
                 "class finds it");
        return true;
      }
    for (const RecordDecl *N : R->getNested())
      if (Self(Self, N))
        return true;
    return false;
  };
  for (const auto &Entry : CurModule->Names)
    if (const auto *R = llvm::dyn_cast<RecordDecl>(Entry.second))
      if (Visit(Visit, R))
        return;
}

/// Whether D is a function or a template for some: a name can stand for
/// several of those.
static bool isFunctionOrTemplate(const Decl *D) {
  const auto *T = dyn_cast<TemplateDecl>(D);
  return isa<FunctionDecl>(T ? T->getPattern() : D);
}

/// What Name is in the functions around a lambda, if its body can use it
/// without a capture; null if a capture has the name.
static Decl *findAroundLambda(const Surroundings &Lambda, llvm::StringRef Name,
                              bool TypesOnly) {
  if (!TypesOnly && llvm::any_of(Lambda.Captures, [&](const ClosureCapture &C) {
        return C.Field->getName() == Name;
      }))
    return nullptr;
  for (Decl *D : Lambda.LocalNames)
    if (D->getName() == Name &&
        !(TypesOnly &&
          (isa<EnumeratorDecl, VarDecl>(D) || isFunctionOrTemplate(D))))
      return D;
  return nullptr;
}

/// What Name is in the function a class is declared in, there.
static Decl *findAroundClass(const LocalClassInfo &Class, llvm::StringRef Name,
                             bool TypesOnly) {
  for (Decl *D : Class.Outer)
    if (D->getName() == Name &&
        !(TypesOnly &&
          isa<VarDecl, ParamDecl, ConstantDecl, EnumeratorDecl>(D)))
      return D;
  return findAroundLambda(Class, Name, TypesOnly);
}

llvm::SmallVector<const LocalClassInfo *, 1> Sema::localClassesAround() const {
  llvm::SmallVector<const LocalClassInfo *, 1> Out;
  const RecordDecl *R = implicitObjectClass();
  for (R = R ? R : CurRecord; R; R = R->getClassAround())
    if (const LocalClassInfo *L = R->getLocal(); L && !R->getParentClass())
      Out.push_back(L);
  return Out;
}

Decl *Sema::lookup(llvm::StringRef Name, bool TypesOnly) const {
  // Local scopes, innermost first.
  bool UsesNamespace = false;
  for (const Scope &S : scopesWithin(CurScope)) {
    UsesNamespace |=
        !S.Namespaces.empty() || (S.Lambda && !S.Lambda->Namespaces.empty());
    auto Found = S.Names.find(Name);
    if (Found == S.Names.end() ||
        (TypesOnly &&
         (isa<VarDecl, ParamDecl, FieldDecl, EnumeratorDecl>(Found->second) ||
          isFunctionOrTemplate(Found->second)))) {
      if (Decl *D =
              S.Lambda ? findAroundLambda(*S.Lambda, Name, TypesOnly) : nullptr)
        return D;
      continue;
    }
    // Inside an expansion the name of a pack is one of its elements.
    if (const auto *Pack = dyn_cast<PackDecl>(Found->second))
      if (Decl *Element = currentElement(Pack))
        return Element;
    return Found->second;
  }
  // The members of the current class. They are found in the class itself
  // rather than in a scope map, which is why a member function can use a
  // member declared further down.
  const RecordDecl *Class = currentClass();
  // Whose member types are found: the class, or for a lambda the class
  // its function belongs to, and then the classes around that one.
  const RecordDecl *Types = Class;
  if (Class && TypesOnly) {
    // Inside a lambda the member types are those of the class whose
    // member function it is written in.
    if (const ClosureInfo *C = Class->getClosure(); C && C->Owner)
      Types = C->Owner;
  } else if (Class) {
    // A member of a base, unless this class has one of that name.
    Class = const_cast<Sema *>(this)->memberScope(Class, Name);
    // "Ts... elems;": one of the members it became, or all of them.
    if (const PackDecl *Pack = Class->findFieldPack(Name)) {
      Decl *Element = currentElement(Pack);
      return Element ? Element : const_cast<PackDecl *>(Pack);
    }
    if (const FieldDecl *F = Class->findField(Name))
      return const_cast<FieldDecl *>(F);
    const_cast<Sema *>(this)->askMethods(Class, Name);
    if (Decl *M = firstMemberFunction(Class, Name))
      return M;
    // Inside a lambda: the members of the class whose member function it
    // is written in. They are used through 'this', which the lambda has
    // to capture; whoever uses one checks that.
    if (const ClosureInfo *C = Class->getClosure(); C && C->Owner) {
      const RecordDecl *Owner =
          const_cast<Sema *>(this)->memberScope(C->Owner, Name);
      if (const PackDecl *Pack = Owner->findFieldPack(Name)) {
        Decl *Element = currentElement(Pack);
        return Element ? Element : const_cast<PackDecl *>(Pack);
      }
      if (const FieldDecl *F = Owner->findField(Name))
        return const_cast<FieldDecl *>(F);
      if (Decl *M = firstMemberFunction(Owner, Name))
        return M;
      Types = C->Owner;
    }
  }
  // The types declared in the class are also found where its members
  // are declared, outside of any function.
  if (!Types && !BeforeClassName)
    Types = CurRecord;
  const LocalClassInfo *Around = nullptr;
  auto FindAround = [&]() -> Decl * {
    Decl *D = Around ? findAroundClass(*Around, Name, TypesOnly) : nullptr;
    const auto *Pack = llvm::dyn_cast_if_present<PackDecl>(D);
    Decl *Element = Pack ? currentElement(Pack) : nullptr;
    return Element ? Element : D;
  };
  for (const RecordDecl *Outer = Types; Outer;
       Outer = Outer->getClassAround()) {
    // For a class declared in a function, what the function has declared
    // comes before the members of the class that function is in.
    if (Decl *D = FindAround())
      return D;
    Around = Outer->getParentClass() ? nullptr : Outer->getLocal();
    // The members of its base count as its own.
    const RecordDecl *R = const_cast<Sema *>(this)->memberScope(Outer, Name);
    if (Decl *T = findMemberType(R, Name))
      return T;
    if (TypesOnly)
      continue;
    // "static constexpr int32_t N": needs no object.
    if (VarDecl *V = R->findStaticVar(Name))
      return V;
    // The member functions of the class around this one, or of this one
    // where its members are declared: a call works out whether there is
    // an object for them (checkCall).
    if (Outer != Types || R != Class) {
      const_cast<Sema *>(this)->askMethods(R, Name);
      if (Decl *M = firstMemberFunction(R, Name))
        return M;
    }
    // A data member of the class around this one, which needs an object
    // of that class: C++ finds it, and the use is an error (see
    // noteOuterMember). Nothing further out is found instead.
    // In a default argument of a member function it is this class's.
    // "sizeof(m)" needs no object ([expr.prim.id.general]/3).
    if (Outer != Types)
      if (const Decl *M = findObjectMember(R, Name))
        return Unevaluated && isa<FieldDecl>(M) ? const_cast<Decl *>(M)
                                                : nullptr;
    if (DefaultArgOf && !CurFunction)
      if (const Decl *M = findObjectMember(R, Name))
        return const_cast<Decl *>(M);
  }
  if (Decl *D = FindAround())
    return D;
  if (GrantedBy) {
    // What the class of the member function does not have, the class the
    // friend declaration is in has ([basic.lookup.unqual]).
    auto &Self = const_cast<Sema &>(*this);
    llvm::SaveAndRestore<const RecordDecl *> In(Self.CurRecord, GrantedBy);
    llvm::SaveAndRestore<const RecordDecl *> Once(Self.GrantedBy, nullptr);
    llvm::SaveAndRestore Behind(Self.BeforeClassName, false);
    return lookup(Name, TypesOnly);
  }
  noteName(CurModule, Name);
  const_cast<Sema *>(this)->askFunctions(CurModule, Name);
  Decl *Found = CurModule->Names.lookup(Name);
  // Whether the others have a different one is for whoever uses it to ask
  // (isUsedNameUnambiguous).
  if (!Found && (UsesNamespace || !localClassesAround().empty()))
    for (const ModuleDecl *Used : usedNamespaces()) {
      noteName(Used, Name);
      if (Decl *D = Used->Names.lookup(Name); D && Used->exports(Name))
        return D;
    }
  return Found;
}

llvm::SmallVector<const ModuleDecl *, 2> Sema::usedNamespaces() const {
  llvm::SmallVector<const ModuleDecl *, 2> Out;
  auto Add = [&](llvm::ArrayRef<const ModuleDecl *> Modules) {
    for (const ModuleDecl *M : Modules)
      if (M != CurModule && !llvm::is_contained(Out, M))
        Out.push_back(M);
  };
  for (const Scope &S : scopesWithin(CurScope)) {
    Add(S.Namespaces);
    if (S.Lambda)
      Add(S.Lambda->Namespaces);
  }
  for (const LocalClassInfo *L : localClassesAround())
    Add(L->Namespaces);
  return Out;
}

bool Sema::isUsedNameUnambiguous(const Decl *D, llvm::StringRef Name,
                                 llvm::SMRange Range) {
  llvm::SmallVector<const ModuleDecl *, 2> Modules = usedNamespaces();
  if (Modules.empty() || !D)
    return true;
  llvm::SmallVector<const Decl *, 2> Meanings;
  if (const Decl *Own = CurModule->Names.lookup(Name))
    Meanings.push_back(Own);
  for (const ModuleDecl *Used : Modules) {
    noteName(Used, Name);
    if (const Decl *Other = Used->Names.lookup(Name);
        Other && Used->exports(Name) && !llvm::is_contained(Meanings, Other))
      Meanings.push_back(Other);
  }
  // Functions are overloads of each other. What a block or a class
  // declares comes before all of these.
  if (Meanings.size() < 2 || llvm::all_of(Meanings, isFunctionOrTemplate) ||
      !llvm::is_contained(Meanings, D))
    return true;
  for (const Scope &S : scopesWithin(CurScope))
    if (S.Names.count(Name) ||
        (S.Lambda && findAroundLambda(*S.Lambda, Name, /*TypesOnly=*/false)))
      return true;
  for (const LocalClassInfo *L : localClassesAround())
    if (findAroundClass(*L, Name, /*TypesOnly=*/false))
      return true;
  error(Range.Start,
        "'" + Name +
            "' could be the one of more than one module, because of "
            "'using namespace'; write the module in front of it",
        Range);
  for (const Decl *M : Meanings)
    note(M->getNameLoc(), "it could be this one");
  return false;
}

//===----------------------------------------------------------------------===//
// Types
//===----------------------------------------------------------------------===//

void Sema::errorInType(const TypeRepr *T, const llvm::Twine &Msg) {
  if (!Trap && !Held && !CurFunction && CurRecord &&
      CurRecord->isInstantiated() && !TypeErrorsIn.insert(CurRecord).second)
    return;
  error(T->getRange().Start, Msg, T->getRange());
}

QualType Sema::resolveType(const TypeRepr *T, bool AllowAuto,
                           bool AllowFunction) {
  QualType Result = resolveTypeOnly(T, AllowAuto);
  // "S{}", "S(x)" in an expression: S is complete first. One made from a
  // template may only be named, as an argument or behind a pointer; what
  // creates an object of it asks (requireComplete). An alias only names
  // it too: the members of S may be declared with the alias.
  bool InExpression =
      Unevaluated || (Body && !llvm::isa_and_nonnull<AliasDecl>(Resolving));
  if (InExpression && Result && Result->isRecord() &&
      Result->getRecordDecl()->isMade())
    requireComplete(Result, nullptr);
  if (!Result || !Result->isFunction())
    return Result;
  if (!AllowFunction) {
    std::string Name = toString(Result.withoutConst());
    std::string Pointer = toString(Ctx.getPointerType(Result.withoutConst()));
    errorInType(T, "'" + Name + "' is a function type, and no object or "
                   "value has one; a pointer to such a function is '" +
                       Pointer + "'");
    return {};
  }
  // "const" means nothing for a function, as in C++.
  return Result.withoutConst();
}

QualType Sema::resolveTypeOnly(const TypeRepr *T, bool AllowAuto) {
  if (const auto *F = dyn_cast<FunctionTypeRepr>(T))
    return resolveFunctionType(F);
  if (const auto *X = dyn_cast<PackIndexTypeRepr>(T)) {
    // "Ts...[I]"
    const PackDecl *Pack = findPack(X->getName());
    if (!Pack || (!Pack->getElements().empty() &&
                  !isa<TypeAliasDecl>(Pack->getElements()[0]))) {
      error(T->getRange().Start,
            "'" + X->getName() + "' is not a pack of types; '" + X->getName() +
                "...[I]' is one of the types of such a pack",
            T->getRange());
      return {};
    }
    std::optional<unsigned> I =
        checkPackIndexValue(X->getIndex(), Pack, T->getRange().Start);
    if (!I)
      return {};
    QualType Result = cast<TypeAliasDecl>(Pack->getElements()[*I])->getType();
    return T->isConst() && !Result->isReference() ? Result.withConst() : Result;
  }
  if (const auto *D = dyn_cast<DecltypeTypeRepr>(T)) {
    if (!D->isAuto())
      return resolveDecltype(D);
    // "decltype(auto)": worked out where the variable or the function is.
    if (!AllowAuto) {
      error(T->getRange().Start,
            "'decltype(auto)' is not allowed here: it is the type of a "
            "variable or the return type of a function, worked out from "
            "the initializer or from what is returned",
            T->getRange());
      return {};
    }
    return Ctx.getBuiltinType(BuiltinTypeKind::Auto);
  }
  if (isa<PackExpansionTypeRepr>(T)) {
    error(T->getRange().Start,
          "'...' expands a parameter pack into a list of template arguments; "
          "one type is expected here",
          T->getRange());
    return {};
  }
  if (const auto *R = dyn_cast<ReferenceTypeRepr>(T)) {
    // "auto&" passes through as a reference to the Auto placeholder.
    QualType Referent = resolveType(R->getReferent(), AllowAuto);
    if (!Referent)
      return {};
    if (Referent->isVoid()) {
      errorInType(T, "there are no references to 'void'");
      return {};
    }
    // Reference collapsing, as in C++: when a template parameter stands
    // for "X&", "T&" and "T&&" are both "X&"; "T&&" stays an rvalue
    // reference only when T is one.
    if (Referent->isReference())
      return R->isRValue() ? Referent
                           : Ctx.getReferenceType(Referent->getReferent());
    return Ctx.getReferenceType(Referent, R->isRValue());
  }

  if (const auto *P = dyn_cast<PointerTypeRepr>(T)) {
    QualType Pointee = resolveType(P->getPointee(), AllowAuto,
                                   /*AllowFunction=*/true);
    if (!Pointee)
      return {};
    if (Pointee->isReference()) {
      errorInType(T, "there are no pointers to references: '" +
                         toString(Pointee) +
                         "' is not an object that has an address of its own");
      return {};
    }
    QualType Result = Ctx.getPointerType(Pointee);
    return P->isConst() ? Result.withConst() : Result;
  }

  if (const auto *N = dyn_cast<NamedTypeRepr>(T); N && N->getOuter()) {
    // "Token::Kind": a type declared inside a class.
    QualType Outer = resolveType(N->getOuter());
    if (!Outer)
      return {};
    if (!Outer->isRecord()) {
      error(T->getRange().Start,
            "'" + toString(Outer.withoutConst()) +
                "' is not a class, so it has no member '" + N->getName() + "'",
            T->getRange());
      return {};
    }
    // A member type of a base is one of the derived class too.
    if (!checkUnambiguousMember(Outer->getRecordDecl(), N->getName(),
                                T->getRange().Start))
      return {};
    noteContents(Outer->getRecordDecl());
    if (Outer->getRecordDecl()->isMissing())
      return {};
    const RecordDecl *R = memberScope(Outer->getRecordDecl(), N->getName());
    // "Shapes::Box<T>": a template declared inside the class.
    if (TemplateDecl *Inner = R->findNestedTemplate(N->getName())) {
      if (!checkMemberAccess(R, Inner, Inner->getAccess(), T->getRange().Start,
                             Outer->getRecordDecl()))
        return {};
      warnDeprecated(Inner, T->getRange().Start);
      return resolveTemplateType(N, Inner);
    }
    if (N->hasTemplateArgs()) {
      error(T->getRange().Start,
            "'" + R->getQualifiedName() + "' has no member template '" +
                N->getName() + "' that is a type",
            T->getRange());
      note(R->getNameLoc(), "'" + R->getName() + "' is defined here");
      return {};
    }
    // "vector<T>::value_type": an alias declared inside the class.
    if (AliasDecl *A = R->findAlias(N->getName())) {
      if (!checkMemberAccess(R, A, A->getAccess(), T->getRange().Start,
                             Outer->getRecordDecl()))
        return {};
      warnDeprecated(A, T->getRange().Start);
      QualType Ty = resolveAlias(A, T->getRange().Start);
      if (!Ty)
        return {};
      return N->isConst() && !Ty->isReference() ? Ty.withConst() : Ty;
    }
    // "list<T>::node": a class declared inside the class.
    if (const RecordDecl *Inner = R->findNested(N->getName())) {
      if (!checkMemberAccess(R, Inner, Inner->getAccess(), T->getRange().Start,
                             Outer->getRecordDecl()))
        return {};
      return N->isConst() ? Inner->getType().withConst() : Inner->getType();
    }
    const EnumDecl *E = R->findEnum(N->getName());
    if (!E) {
      error(T->getRange().Start,
            "'" + R->getQualifiedName() + "' has no member type '" +
                N->getName() + "'",
            T->getRange());
      note(R->getNameLoc(), "'" + R->getName() + "' is defined here");
      return {};
    }
    if (!checkMemberAccess(R, E, E->getAccess(), T->getRange().Start,
                           Outer->getRecordDecl()))
      return {};
    warnDeprecated(E, T->getRange().Start);
    if (!askUnderlyingType(const_cast<EnumDecl *>(E), T->getRange().Start))
      return {};
    return N->isConst() ? E->getType().withConst() : E->getType();
  }

  if (const auto *N = dyn_cast<NamedTypeRepr>(T)) {
    Decl *D = nullptr;
    if (N->getQualifier().empty()) {
      // Only types count: the parser makes a type of a name that a local
      // variable hides only before "::", as in "S::make()".
      D = lookup(N->getName(), /*TypesOnly=*/true);
      if (D &&
          (changesMeaning(N->getName(), D, T->getRange()) ||
           !isMemberNameUnambiguous(D, N->getName(), T->getRange().Start) ||
           !checkTypeNameAccess(D, T->getRange().Start)))
        return {};
      if (!isUsedNameUnambiguous(D, N->getName(), T->getRange()))
        return {};
      // Inside a class template its name stands for the class being
      // instantiated. With arguments, "vector<U>", it is the template.
      if (const auto *Self = llvm::dyn_cast_if_present<TypeAliasDecl>(D);
          Self && N->hasTemplateArgs()) {
        const RecordDecl *C = Self->getType() && Self->getType()->isRecord()
                                  ? Self->getType()->getRecordDecl()
                                  : nullptr;
        const TemplateDecl *Of = C ? C->getTemplate() : nullptr;
        if (Of && Of->getOuterClass() && Of->getName() == N->getName()) {
          D = const_cast<TemplateDecl *>(Of);
        } else {
          noteName(CurModule, N->getName());
          D = CurModule->Names.lookup(N->getName());
        }
      }
    } else {
      // "geom::Point": a class another module exports.
      const ModuleDecl *Mod;
      if (!findModule(N->getQualifier(), T->getRange(), Mod))
        return {};
      noteName(Mod, N->getName());
      D = Mod->Names.lookup(N->getName());
      if (D && !checkExported(Mod, D, N->getName(), T->getRange()))
        return {};
    }

    if (D)
      warnDeprecated(D, T->getRange().Start);
    if (const auto *Template = llvm::dyn_cast_if_present<TemplateDecl>(D);
        Template && !isa<FunctionDecl>(Template->getPattern()))
      return resolveTemplateType(N, Template);
    QualType Result;
    if (N->hasTemplateArgs()) {
      error(T->getRange().Start, "'" + N->getName() + "' is not a template",
            T->getRange());
      return {};
    } else if (auto *Written = llvm::dyn_cast_if_present<AliasDecl>(D)) {
      Result = resolveAlias(Written, T->getRange().Start);
      if (!Result)
        return {};
    } else if (const auto *Alias =
                   llvm::dyn_cast_if_present<TypeAliasDecl>(D)) {
      Result = Alias->getType();
      if (!Result) // an alias in a function whose type was reported
        return {};
    } else if (const auto *R = llvm::dyn_cast_if_present<RecordDecl>(D)) {
      Result = R->getType();
    } else if (auto *E = llvm::dyn_cast_if_present<EnumDecl>(D)) {
      if (!askUnderlyingType(E, T->getRange().Start))
        return {};
      Result = E->getType();
    } else if (llvm::isa_and_present<PackDecl>(D)) {
      error(T->getRange().Start,
            "'" + N->getName() + "' is a parameter pack; it stands for "
            "several types and has to be expanded with '...'",
            T->getRange());
      return {};
    } else {
      // The parser only produces a NamedTypeRepr for a name its pre-scan
      // found, so this is a class that was dropped for a syntax error.
      error(T->getRange().Start, "'" + N->getName() + "' is not a usable type",
            T->getRange());
      return {};
    }
    // "const T" where T stands for "X&" is "X&": a reference cannot be
    // made to name something else in any case.
    return N->isConst() && !Result->isReference() ? Result.withConst() : Result;
  }

  if (isa<ValueTypeRepr>(T)) {
    error(T->getRange().Start, "expected a type here, not a value",
          T->getRange());
    return {};
  }

  const auto *B = cast<BuiltinTypeRepr>(T);
  if (B->getBuiltinKind() == BuiltinTypeKind::Auto && !AllowAuto) {
    error(T->getRange().Start, "'auto' is not allowed here", T->getRange());
    return {};
  }
  QualType Result = Ctx.getBuiltinType(B->getBuiltinKind());
  return B->isConst() ? Result.withConst() : Result;
}

QualType Sema::resolveTemplateType(const NamedTypeRepr *N,
                                   const TemplateDecl *Template) {
  llvm::SMRange Range = N->getRange();
  // The class a variable template is kept as is not a type (templateVariable
  // makes it without naming it).
  if (isVariableTemplate(Template)) {
    error(Range.Start,
          "'" + N->getName() + "' is a variable template, not a type; '" +
              N->getName() + "<...>' is a value",
          Range);
    return {};
  }
  bool IsAlias = Template->isAliasTemplate();
  if (!N->hasTemplateArgs()) {
    // Inside a specialization the name of the template is the class itself,
    // as in C++.
    const RecordDecl *Self = currentClass() ? currentClass() : CurRecord;
    if (!IsAlias && Self && Self->isSpecialization() &&
        Self->getTemplate() == Template)
      return N->isConst() ? Self->getType().withConst() : Self->getType();
    if (!IsAlias && BareFor == N) {
      BareTemplate = Template;
      return {};
    }
    error(Range.Start,
          "'" + N->getName() + "' is " +
              (IsAlias ? "an alias template; say which type: '"
                       : "a class template; say which one: '") +
              N->getName() + "<...>'",
          Range);
    return {};
  }
  llvm::SmallVector<TemplateArg, 2> Args;
  if (!resolveTemplateArgs(Template, N->getTemplateArgs(), Range, Args))
    return {};
  QualType Result = IsAlias ? resolveAliasTemplate(Template, Args, Range.Start)
                            : instantiateClass(Template, Args, Range.Start);
  // "const Ptr<T>" where Ptr<T> is "T*" is a const pointer.
  return Result && N->isConst() ? Result.withConst() : Result;
}

/// Whether O names a function, "f" or "*fp", rather than computing a pointer
/// to one. Either way its value is the pointer.
static bool designatesFunction(const Operand &O) {
  const Expr *E = withoutParens(O.Syntax);
  const hir::Expr *H = O.E;
  if (const auto *S = dyn_cast<hir::Sequence>(H)) // "o.f"
    H = S->Steps.back();
  if (isa<DeclRefExpr, EnumeratorExpr, MemberExpr>(E))
    return isa<hir::Function>(H);
  const auto *U = dyn_cast<UnaryExpr>(E);
  return U && U->getOp() == UnaryOp::Deref && H->Ty->isFunctionPointer() &&
         !H->isPlace();
}

QualType Sema::resolveDecltype(const DecltypeTypeRepr *T, bool *OfFunction) {
  Expr *E = T->getOperand();
  // "decltype(v)" in a class, outside its member functions: the member
  // declared before it, as in C++. There is no object, so only the name
  // on its own can be asked about.
  if (const auto *Ref = dyn_cast<DeclRefExpr>(E);
      Ref && !CurFunction && CurRecord && Ref->getQualifier().empty() &&
      !Ref->hasTemplateArgs())
    if (const FieldDecl *F = CurRecord->findField(Ref->getName())) {
      // A signature sees every member.
      bool Visible =
          !DeclaringField || F->getIndex() < DeclaringField->getIndex();
      if (Visible)
        askField(const_cast<RecordDecl *>(CurRecord),
                 const_cast<FieldDecl *>(F));
      if (!Visible || !F->getType()) {
        // If it is known, what is wrong with it has been reported.
        if (!Visible || !F->isKnown(Property::Type))
          error(E->getRange().Start,
                "'" + F->getName() + "' is declared further down; 'decltype' "
                "can only ask about the members before it",
                E->getRange());
        return {};
      }
      // Naming the storage of std::array gives its first element.
      QualType Result = getBaseElementType(F->getType());
      return T->isConst() && !Result->isReference() ? Result.withConst()
                                                    : Result;
    }
  // In a body the operand is part of it; in a signature or a member's type
  // it is a piece of code of its own.
  CodeRecord Own;
  llvm::SaveAndRestore<CodeRecord *> In(Body, Body ? Body : &Own);
  // Not evaluated: nothing is called, nothing is captured.
  llvm::SaveAndRestore InUnevaluated(Unevaluated, true);
  // In the type of a member: the other members can be named.
  llvm::SaveAndRestore<const RecordDecl *> Members(
      UnevaluatedClass, !CurFunction && CurRecord ? CurRecord : nullptr);
  llvm::SaveAndRestore<const Expr *> Asked(DecltypeOperand, E);
  TypedChecker C(*this, typedBody());
  Operand O = C.settle(C.check(E));
  if (!O)
    return {};
  if (OfFunction)
    *OfFunction = designatesFunction(O);
  QualType Result = decltypeOf(O);
  if (!Result)
    return {}; // the declaration itself was ill-formed, and said so
  return T->isConst() && !Result->isReference() ? Result.withConst() : Result;
}

QualType Sema::decltypeOf(const Operand &O) {
  // "decltype(x)" and "decltype(o.m)": the type x and m were declared
  // with, a reference included.
  Named N;
  if (auto *Ref = dyn_cast<DeclRefExpr>(O.Syntax)) {
    if (!resolveName(Ref, N))
      return {};
  } else if (auto *Q = dyn_cast<EnumeratorExpr>(O.Syntax)) {
    if (!resolveName(Q, N)) // "decltype(S::m)", "decltype(S::k)"
      return {};
  } else if (isa<MemberExpr>(O.Syntax)) {
    const hir::Expr *H = O.E;
    if (const auto *S = dyn_cast<hir::Sequence>(H)) // "o.k", a static member
      H = S->Steps.back();
    if (const auto *F = dyn_cast<hir::Field>(H))
      N.D = F->F;
    else if (const auto *G = dyn_cast<hir::Global>(H))
      N.D = G->V;
  }
  if (const auto *V = llvm::dyn_cast_if_present<VarDecl>(N.D))
    return varType(V);
  if (const auto *P = llvm::dyn_cast_if_present<ParamDecl>(N.D))
    return P->getType();
  if (const auto *F = llvm::dyn_cast_if_present<FieldDecl>(N.D)) {
    // In a lambda, a name it captured: the variable's declared type.
    const ClosureInfo *C = isa<DeclRefExpr>(O.Syntax) && F->getParent()
                               ? F->getParent()->getClosure()
                               : nullptr;
    const ClosureCapture *Cap = C ? C->find(F) : nullptr;
    return Cap && Cap->Declared ? Cap->Declared : F->getType();
  }
  // "decltype(p)" with "template<P p>": P, although p names a const object.
  if (llvm::isa_and_present<ConstantDecl>(N.D))
    return O.type().withoutConst();
  return O.isPlace() ? Ctx.getReferenceType(O.type(), O.isXValue()) : O.type();
}

//===----------------------------------------------------------------------===//
// Declarations
//===----------------------------------------------------------------------===//

void Sema::forEachDecl(llvm::function_ref<void(Decl *)> Fn) {
  // A class declared inside another one comes right after it.
  auto Visit = [&](auto &Self, Decl *D) -> void {
    Fn(D);
    if (auto *R = dyn_cast<RecordDecl>(D))
      for (RecordDecl *N : R->getNested())
        Self(Self, N);
  };
  for (TranslationUnit *TU : CurModule->getFiles()) {
    CurFile = TU;
    for (Decl *D : TU->getDecls())
      Visit(Visit, D);
  }
  CurFile = nullptr;
}

void Sema::declareNames(ModuleDecl &M) {
  forEachDecl([&](Decl *D) {
    D->setModule(&M);
    WrittenIn[D] = CurFile;
    if (auto *R = dyn_cast<RecordDecl>(D)) {
      // One declared inside a class was declared with it.
      if (R->getParentClass())
        return;
      // A class becomes a type before its members are looked at, so that
      // classes can refer to each other.
      R->setType(Ctx.createRecordType(R));
      // A specialization is found through its template, not by a name
      // of its own.
      if (R->isSpecialization())
        SpecializationsByName[R->getName()].push_back(R);
      else
        declare(R);
      declareMemberEnums(R, CurFile);
    } else if (auto *F = dyn_cast<FunctionDecl>(D)) {
      // Its name is entered with its signature (declareFunction).
      (F->getQualifier().empty() ? FunctionsByName
                                 : DefinitionsByName)[F->getName()]
          .push_back(F);
    } else if (auto *T = dyn_cast<TemplateDecl>(D)) {
      // A template is only a name until it is used (spec §8). What it
      // describes is checked once per set of template arguments.
      T->setFile(CurFile);
      // A partial specialization is found through its template, like a
      // specialization.
      if (T->isPartialSpecialization())
        SpecializationsByName[T->getName()].push_back(T);
      else if (T->isClassTemplate() || T->isAliasTemplate())
        declare(T);
      else {
        if (T->getName() == "main" && CurModule->isRoot())
          error(T->getNameLoc(), "'main' cannot be a template: the program "
                                 "starts running in one function");
        declareFunctionTemplate(T);
      }
    } else if (auto *C = dyn_cast<ConceptDecl>(D)) {
      C->setFile(CurFile);
      declare(C);
    } else if (auto *A = dyn_cast<AliasDecl>(D)) {
      A->setFile(CurFile);
      declare(A);
    } else if (auto *V = dyn_cast<VarDecl>(D)) {
      V->setFile(CurFile);
      if (V->getName() == "main" && CurModule->isRoot())
        error(V->getNameLoc(), "a variable cannot be named 'main' at the "
                               "root of the program, where 'main' is the "
                               "function the program starts in");
      declare(V);
    } else if (auto *E = dyn_cast<EnumDecl>(D)) {
      E->setFile(CurFile);
      E->setType(Ctx.createEnumType(E));
      // Until the type after ':' has been looked at, and if it is wrong.
      E->setUnderlyingType(Ctx.getInt32Type());
      for (EnumeratorDecl *Name : E->getEnumerators())
        Name->setParent(E);
      declare(E);
    }
  });
  // Once it is known which names this module declares itself.
  forEachDecl([&](Decl *D) {
    if (auto *U = dyn_cast<UsingDecl>(D))
      declareUsing(U);
  });
}

bool Sema::resolveUsing(UsingDecl *U) {
  const ModuleDecl *Mod;
  llvm::StringRef Name = U->getName();
  if (!findModule(U->getQualifier(), U->getRange(), Mod))
    return false;
  llvm::SMRange Range(U->getNameLoc(), U->getRange().End);
  FunctionSet Fns;
  findFunctions(Mod, Name, /*All=*/Mod == CurModule, Fns);
  Decl *D = !Fns.Functions.empty()   ? Fns.Functions[0]
            : !Fns.Templates.empty() ? Fns.Templates[0]
                                     : Mod->Names.lookup(Name);
  if (!D) {
    error(Range.Start,
          (Mod->isRoot() ? std::string("the root module")
                         : "module '" + Mod->getName() + "'") +
              " has no name '" + Name.str() + "'",
          Range);
    return false;
  }
  if (Fns.empty() && !checkExported(Mod, D, Name, Range))
    return false;
  U->setTarget(Mod, D);
  return true;
}

void Sema::declareUsing(UsingDecl *U) {
  llvm::StringRef Name = U->getName();
  if (isOwnQualifier(U->getQualifier())) {
    error(U->getNameLoc(), "'" + Name +
                               "' is looked for in this module "
                               "already; there is nothing to bring in");
    return;
  }
  if (!U->isBuiltin() && !resolveUsing(U))
    return;
  if (Name == "main" && CurModule->isRoot()) {
    error(U->getNameLoc(), "'main' at the root of the program is the "
                           "function the program starts in; it cannot come "
                           "from another module");
    return;
  }
  // One that the compiler provides has no declaration but this, and no
  // overloads (TypedChecker::stdBuiltin).
  Decl *D = U->isBuiltin() ? U : U->getTarget();
  const Decl *Here = CurModule->Names.lookup(Name);
  if (auto Own = FunctionsByName.find(Name); Own != FunctionsByName.end())
    Here = Own->second.front();
  bool Same = Here == D || (U->isBuiltin() && Here && isa<UsingDecl>(Here));
  if (Here && !Same &&
      !(isFunctionOrTemplate(D) && isFunctionOrTemplate(Here))) {
    error(U->getNameLoc(), "this module has another '" + Name + "'; write '" +
                               U->getQualifier() + "::" + Name +
                               "' where it is used");
    note(Here->getNameLoc(), "it is declared here");
    return;
  }
  CurModule->Usings[Name].push_back(U);
  if (!Here)
    CurModule->Names[Name] = D;
}

void Sema::checkUsedOverloads(const ModuleDecl &M) {
  for (const auto &Entry : M.Usings)
    for (const UsingDecl *U : Entry.second) {
      if (!U->getTarget() || !isFunctionOrTemplate(U->getTarget()))
        continue;
      auto Clash = [&](const Decl *Own) {
        error(U->getNameLoc(),
              "'" + U->getQualifier() + "::" + U->getName() +
                  "' has the parameters of a function '" + U->getName() +
                  "' of this module; a call could not tell them apart");
        note(Own->getNameLoc(), "it is declared here");
      };
      FunctionSet Used;
      findFunctions(U->getSource(), U->getName(), /*All=*/false, Used);
      for (const FunctionDecl *Own : M.Functions.lookup(U->getName()))
        if (llvm::any_of(Used.Functions, [&](const FunctionDecl *F) {
              return Own->getReturnType() && F->getReturnType() &&
                     haveSameParams(F, Own);
            }))
          Clash(Own);
      for (const TemplateDecl *Own : M.FunctionTemplates.lookup(U->getName()))
        if (llvm::any_of(Used.Templates, [&](const TemplateDecl *T) {
              return isSameFunctionTemplate(T, Own);
            }))
          Clash(Own);
    }
}

void Sema::checkImportedNames(ModuleDecl &M) {
  // "a::b::f" with a module a.b and a class b in module a.
  auto Check = [&](const ImportDecl &Import, const ModuleDecl *In,
                   llvm::StringRef Name) {
    noteName(In, Name);
    const Decl *D = In->Names.lookup(Name);
    const auto *T = llvm::dyn_cast_or_null<TemplateDecl>(D);
    if (!D || (In != &M && !In->exports(Name)) ||
        !(isa<RecordDecl, EnumDecl, AliasDecl>(D) ||
          (T && (T->isClassTemplate() || T->isAliasTemplate()))))
      return;
    std::string Whole =
        (In->isRoot() ? "" : In->getNamespace().str() + "::") + Name.str();
    error(Import.Range.Start,
          "'" + Whole +
              "' would be a module and a type; give one of them "
              "another name",
          Import.Range);
    note(D->getNameLoc(), "the type is declared here");
  };
  for (const TranslationUnit *TU : M.getFiles())
    for (const ImportDecl &Import : TU->getImports()) {
      // The names of this module are written without it.
      Check(Import, &M, Import.Namespace.split("::").first);
      auto [Parent, Name] = Import.Namespace.rsplit("::");
      if (Name.empty())
        continue;
      if (Parent == M.getNamespace())
        Check(Import, &M, Name);
      for (const ImportDecl &Other : TU->getImports())
        if (Other.Target && Other.Namespace == Parent)
          Check(Import, Other.Target, Name);
    }
}

void Sema::checkModule(ModuleDecl &M, bool InterfaceOnly) {
  CurModule = &M;
  CheckedModule = &M;
  this->InterfaceOnly = InterfaceOnly;
  CurUses = Deps ? &Deps->of(&M) : nullptr;

  // Nothing at namespace scope depends on declaration order (spec §2):
  // what a declaration means is worked out when something asks (Sema::ask).
  // Once the names are known, this asks for everything, one kind after the
  // other and each in the order it is written, so that every mistake is
  // reported, whether or not something uses what it is in.
  declareNames(M);
  if (!InterfaceOnly)
    checkImportedNames(M);
  auto ForEachClass = [&](llvm::function_ref<void(RecordDecl *)> Fn) {
    forEachDecl([&](Decl *D) {
      if (auto *R = dyn_cast<RecordDecl>(D))
        Fn(R);
    });
  };
  auto ForEachEnum = [&](llvm::function_ref<void(EnumDecl *)> Fn) {
    forEachDecl([&](Decl *D) {
      if (auto *E = dyn_cast<EnumDecl>(D))
        Fn(E);
      else if (auto *R = dyn_cast<RecordDecl>(D))
        for (EnumDecl *E : R->getEnums())
          Fn(E);
    });
  };

  ForEachEnum([&](EnumDecl *E) { askUnderlyingType(E, E->getNameLoc()); });
  // The types of template parameters that are values, also of templates
  // nobody uses.
  auto ForEachParams = [&](llvm::function_ref<void(Decl *)> Fn) {
    forEachDecl([&](Decl *D) {
      Fn(D);
      if (auto *R = dyn_cast<RecordDecl>(D))
        llvm::for_each(R->getNestedTemplates(), Fn);
    });
  };
  ForEachParams([&](Decl *D) {
    llvm::ArrayRef<TemplateParam> Params;
    if (const auto *T = dyn_cast<TemplateDecl>(D))
      Params = T->getParams();
    else if (const auto *C = dyn_cast<ConceptDecl>(D))
      Params = C->getParams();
    for (const TemplateParam &P : Params)
      if (P.ValueType && !P.TypeNamesParam)
        valueParamType(P, D);
    if (InterfaceOnly)
      return;
    if (const auto *T = dyn_cast<TemplateDecl>(D))
      checkConceptNames(T->getRequiresClause());
    else if (const auto *C = dyn_cast<ConceptDecl>(D))
      checkConceptNames(C->getConstraint());
    else if (const auto *R = dyn_cast<RecordDecl>(D))
      for (auto List : {R->getMemberTemplates(), R->getConstructorTemplates()})
        for (const TemplateDecl *T : List)
          checkConceptNames(T->getRequiresClause());
  });
  forEachDecl([&](Decl *D) {
    if (auto *T = dyn_cast<TemplateDecl>(D); T && T->isPartialSpecialization())
      askSpecialization(T);
    else if (auto *R = dyn_cast<RecordDecl>(D))
      askMemberSpecializations(R);
  });
  ForEachClass([&](RecordDecl *R) {
    if (R->isSpecialization())
      askSpecialization(R);
  });
  ForEachClass([&](RecordDecl *R) { askFriendClasses(R); });
  forEachDecl([&](Decl *D) {
    if (auto *A = dyn_cast<AliasDecl>(D))
      resolveAlias(A, A->getNameLoc());
  });

  // Classes. The data members of all of them come first, so that every
  // member of a circle of classes that contain each other is reported.
  ForEachClass([&](RecordDecl *R) { checkRecordFields(R); });
  ForEachClass([&](RecordDecl *R) {
    ask(R, Property::Contents, [&] { checkRecordCycles(R); });
  });
  breakRecordCycles();
  ForEachClass([&](RecordDecl *R) {
    askMembers(R);
    declareMemberTemplates(R, CurFile);
  });
  ForEachClass([&](RecordDecl *R) { declareSpecialMembers(R); });

  forEachDecl([&](Decl *D) {
    if (auto *F = dyn_cast<FunctionDecl>(D)) {
      askSignature(F);
    } else if (auto *T = dyn_cast<TemplateDecl>(D);
               T && isa<FunctionDecl>(T->getPattern()) &&
               cast<FunctionDecl>(T->getPattern())->isOperator()) {
      checkOperatorTemplate(T);
    }
  });

  // The classes made from templates so far: their members, then, as for
  // one made from now on, what may ask about any other.
  finishEarlyClasses();
  Declared = true;
  if (!InterfaceOnly)
    checkUsedOverloads(M);
  ForEachClass([&](RecordDecl *R) { askFriendFunctions(R); });
  checkLaterAccess();
  ForEachClass([&](RecordDecl *R) {
    for (AliasDecl *A : R->getAliases())
      resolveAlias(A, A->getNameLoc());
  });
  ForEachEnum([&](EnumDecl *E) { completeEnum(E); });
  // From here on a class is finished when it is made.
  for (RecordDecl *R : EarlyClasses)
    finishClass(R);
  EarlyClasses.clear();
  for (size_t I = 0; I != EarlyConstraints.size(); ++I)
    checkEarlyConstraint(EarlyConstraints[I].first, EarlyConstraints[I].second);
  EarlyConstraints.clear();
  computeLinkage(M);
  // "template<Point P>": whether a Point can be told from another one.
  forEachDecl([&](Decl *D) {
    llvm::ArrayRef<TemplateParam> Params;
    if (const auto *T = dyn_cast<TemplateDecl>(D))
      Params = T->getParams();
    else if (const auto *C = dyn_cast<ConceptDecl>(D))
      Params = C->getParams();
    for (const TemplateParam &P : Params)
      if (QualType Ty; P.ValueType && !P.TypeNamesParam &&
                       (Ty = valueParamType(P, D)) && Ty->isRecord() &&
                       !checkValueParamType(P, Ty, P.ValueType->getRange()))
        ValueParamTypes[&P] = {}; // reported once
  });

  // What the modules importing this one can see is complete from here
  // on; only function bodies are left, and they are private to the module.
  for (const auto &Entry : M.Names)
    if (auto *R = dyn_cast<RecordDecl>(Entry.second); R && M.declares(R))
      M.Classes[Entry.first()] = R;

  // Default member initializers and default arguments.
  checkModuleDefaultArgs();
  ForEachClass([&](RecordDecl *R) { askDefaultMemberInits(R); });
  // The constants nobody has named so far. The value of one may be made
  // of the default values of the members of a class. Those of a module that
  // is up to date have no mistakes, and wait until something names them:
  // a table can take longer to compute than the rest of the module.
  if (!InterfaceOnly)
    forEachDecl([&](Decl *D) {
      if (auto *V = dyn_cast<VarDecl>(D))
        checkGlobal(V, V->getNameLoc());
      else if (auto *R = dyn_cast<RecordDecl>(D))
        for (VarDecl *Static : R->getStaticVars())
          checkGlobal(Static, Static->getNameLoc());
    });
  keepFunctionsOfConstants(M);
  // The static_asserts at namespace scope, which may use any of those.
  // Only when the module is compiled: they change nothing another module
  // sees, and what they look up is recorded for the module.
  if (!InterfaceOnly)
    forEachDecl([&](Decl *D) {
      if (auto *A = dyn_cast<StaticAssertDecl>(D)) {
        PieceSwitch Own(*this);
        CodeRecord Record;
        LambdaBody = Body = &Record;
        AroundPiece = CurScope;
        checkStaticAssert(A->getAssert());
      }
    });

  // Function bodies.
  if (InterfaceOnly)
    return;
  forEachDecl([&](Decl *D) {
    if (auto *R = dyn_cast<RecordDecl>(D)) {
      for (FunctionDecl *F : R->getMemberFunctions(/*WithCompilerCopies=*/true))
        if (F->getBody() && F->getReturnType())
          checkFunctionBody(F);
        else if (F->isConstructor() && F->isSynthesized())
          checkSynthesizedBody(F);
    } else if (auto *F = dyn_cast<FunctionDecl>(D)) {
      if (F->getBody() && F->getReturnType())
        checkFunctionBody(F);
    }
  });

  // What comes from templates. The default member initializers
  // of instantiated classes, and the bodies of the instantiated functions
  // found to be used so far.
  checkUsedInstantiations();
  reportUsedWithoutBody();
}

bool Sema::isOwnQualifier(llvm::StringRef Qualifier) const {
  return Qualifier == CurModule->getNamespace() ||
         (Qualifier == "::" && CurModule->isRoot());
}

bool Sema::findModule(llvm::StringRef Namespace, llvm::SMRange Range,
                      const ModuleDecl *&Result) {
  if (isOwnQualifier(Namespace)) {
    Result = CurModule;
    return true;
  }
  for (const ImportDecl &Import : CurFile->getImports())
    if (Import.Namespace == Namespace) {
      Result = Import.Target;
      return Result != nullptr; // a module that failed to load was reported
    }
  error(Range.Start, notImported(Namespace), Range);
  return false;
}

bool Sema::checkExported(const ModuleDecl *Mod, const Decl *D,
                         llvm::StringRef Name, llvm::SMRange Range) {
  if (Mod == CurModule || Mod->exports(Name))
    return true;
  error(Range.Start,
        "'" + Name + "' is not exported from " +
            (Mod->isRoot() ? "the root module"
                           : "module '" + Mod->getName() + "'") +
            "; only declarations marked 'export' can be used from another "
            "module",
        Range);
  if (auto It = Mod->Usings.find(Name);
      !Mod->declares(D) && It != Mod->Usings.end())
    D = It->second.front();
  note(D->getNameLoc(), "'" + Name + "' is declared here");
  return false;
}

void Sema::findFunctions(const ModuleDecl *Mod, llvm::StringRef Name, bool All,
                         FunctionSet &Out) {
  // Also when there is none: one declared later would be a candidate.
  noteName(Mod, Name);
  askFunctions(Mod, Name);
  bool Several = !Out.empty(); // the name in another module, before this
  auto Add = [&](const auto &Map, auto &List) {
    auto It = Map.find(Name);
    if (It == Map.end())
      return;
    for (auto *D : It->second) {
      const auto *F = dyn_cast<FunctionDecl>(static_cast<Decl *>(D));
      if (!All && !(F ? static_cast<const Decl *>(F->getCanonical()) : D)
                       ->isExported()) {
        if (!Out.Hidden)
          Out.Hidden = D;
      } else if (!Several || !llvm::is_contained(List, D)) {
        List.push_back(D);
      }
    }
  };
  Add(Mod->Functions, Out.Functions);
  Add(Mod->FunctionTemplates, Out.Templates);
  auto It = Mod->Usings.find(Name);
  if (It == Mod->Usings.end())
    return;
  for (const UsingDecl *U : It->second) {
    if (!U->getTarget() || !isFunctionOrTemplate(U->getTarget()))
      continue;
    if (!All && !U->isExported()) {
      if (!Out.Hidden)
        Out.Hidden = U;
      continue;
    }
    // Only what that module exports, which is why Hidden stays as it is.
    FunctionSet Used;
    findFunctions(U->getSource(), Name, /*All=*/false, Used);
    for (FunctionDecl *F : Used.Functions)
      if (!llvm::is_contained(Out.Functions, F))
        Out.Functions.push_back(F);
    for (TemplateDecl *T : Used.Templates)
      if (!llvm::is_contained(Out.Templates, T))
        Out.Templates.push_back(T);
  }
}

void Sema::findFunctionsHere(llvm::StringRef Name, FunctionSet &Out) {
  auto AddUsings = [&](llvm::ArrayRef<const UsingDecl *> Usings) {
    bool Any = false;
    for (const UsingDecl *U : Usings)
      if (U->getName() == Name) {
        findFunctions(U->getSource(), Name, U->getSource() == CurModule, Out);
        Any = true;
      }
    return Any;
  };
  for (const Scope &S : scopesWithin(CurScope))
    if (AddUsings(S.Usings) || (S.Lambda && AddUsings(S.Lambda->Usings)))
      return;
  for (const LocalClassInfo *L : localClassesAround())
    if (AddUsings(L->Usings))
      return;
  findFunctions(CurModule, Name, /*All=*/true, Out);
  for (const ModuleDecl *Used : usedNamespaces())
    findFunctions(Used, Name, /*All=*/false, Out);
  Out.Hidden = nullptr; // one of those modules, which nobody named
}

bool Sema::lookupModuleFunctions(const ModuleDecl *Mod, llvm::StringRef Name,
                                 llvm::SMRange Range,
                                 llvm::SmallVectorImpl<FunctionDecl *> &Out) {
  FunctionSet Fns;
  findFunctions(Mod, Name, /*All=*/Mod == CurModule, Fns);
  if (!Fns.Functions.empty()) {
    llvm::append_range(Out, Fns.Functions);
    return true;
  }
  if (Fns.Hidden && Fns.Templates.empty())
    return checkExported(Mod, Fns.Hidden, Name, Range);
  bool IsClass = llvm::isa_and_present<RecordDecl>(Mod->Names.lookup(Name));
  error(Range.Start,
        IsClass ? "'" + Name + "' is a class, not a function"
                : (Mod->isRoot() ? "the root module"
                                 : "module '" + Mod->getName() + "'") +
                      " has no function named '" + Name + "'" +
                      (Mod->getNamespace() == "std" ? insteadOfStdName(Name)
                       : Mod->getNamespace() == "std::views"
                           ? insteadOfViewName(Name)
                           : std::string()),
        Range);
  return false;
}

QualType Sema::resolveFieldType(FieldDecl *F) {
  // An element of "Ts... elems;": the packs in its type stand for
  // their element of that number.
  llvm::SmallVector<const PackDecl *, 2> Packs;
  if (F->getPackIndex() >= 0)
    for (llvm::StringRef Name : F->getPacks())
      if (const PackDecl *Pack = findPack(Name))
        Packs.push_back(Pack);
  size_t OuterPacks = PackIndices.size();
  for (const PackDecl *Pack : Packs)
    PackIndices.push_back({Pack, unsigned(F->getPackIndex())});
  llvm::SaveAndRestore<const FieldDecl *> Declaring(DeclaringField, F);
  llvm::SaveAndRestore<const Decl *> Its(Resolving, F);
  const RecordDecl *Union = F->getAnonymousUnion();
  QualType Ty = Union ? Union->getType() : resolveType(F->getTypeRepr());
  PackIndices.resize(OuterPacks);
  return Ty;
}

void Sema::declareField(RecordDecl *R, FieldDecl *F) {
  ask(F, Property::Type, [&] {
    llvm::SaveAndRestore<const RecordDecl *> InClass(CurRecord, R);
    setFieldType(R, F, resolveFieldType(F));
  });
}

void Sema::setFieldType(RecordDecl *R, FieldDecl *F, QualType Ty) {
  if (Ty && F->isBase()) {
    // "struct Circle : Shape": Shape is a class, and not a union.
    const RecordDecl *B = Ty->isRecord() ? Ty->getRecordDecl() : nullptr;
    if (!B || B->isUnion()) {
      error(F->getLoc(),
            "'" + toString(Ty.withoutConst()) + "' cannot be a base class: " +
                (B && B->isUnion() ? "it is a union" : "it is not a class"),
            F->getRange());
      Ty = {};
    } else {
      Ty = Ty.withoutConst();
    }
  }
  if (Ty && Ty->isVoid()) {
    error(F->getLoc(), "a member cannot have type 'void'");
    Ty = {};
  }
  // A reference member (spec §4.4) is bound when the object is made. As in
  // C++, a union has none: nothing binds it when another member was there
  // before. Nor are there arrays of references.
  if (Ty && Ty->isReference() && (R->isUnion() || F->isArray())) {
    error(F->getLoc(), R->isUnion()
                           ? "a member of a union cannot be a reference; "
                             "use a pointer"
                           : "the elements of an array cannot be references; "
                             "use pointers");
    Ty = {};
  }
  if (Ty && F->isMutable() && Ty->isReference()) {
    error(F->getLoc(), "a 'mutable' member cannot be a reference: it can "
                       "never be bound again, and what it refers to is not "
                       "const in a const object anyway");
    Ty = {};
  }
  if (Ty && F->isMutable() && Ty.isConst()) {
    error(F->getLoc(), "a 'mutable' member cannot be const: 'mutable' is "
                       "what lets it change in a const object");
    Ty = {};
  }
  F->setType(Ty);
  if (!Ty)
    R->setInvalid();
  if (F->isArray()) {
    // Until it is known to be one, the member has no type: the others take
    // it for an array (RecordDecl::getArrayStorage).
    F->setType({});
    if (!maySeeElements(R->getModule())) {
      error(F->getNameLoc(),
            "C arrays are not part of Kern; use 'std::array<T, N>'");
      R->setInvalid();
    } else if (R->isUnion() || R->getFields().size() != 1 ||
               F->isPack() || F->getDefaultInit()) {
      // What std::array needs, and all the compiler handles.
      error(F->getNameLoc(), "a member with a number of elements is the "
                             "only member of a class that is not a union, "
                             "and has no default value");
      R->setInvalid();
    } else if (Ty) {
      TemplateArg N = checkValueArg(F->getBound(),
                                    Ctx.getBuiltinType(BuiltinTypeKind::Size));
      if (N.isNull())
        R->setInvalid();
      else
        F->setType(Ctx.getArrayType(Ty, N.Value));
    }
  }
}

bool Sema::checkUsingAccess(const RecordDecl *Declaring, const UsingMember *U) {
  llvm::SmallVector<FunctionDecl *, 4> Methods;
  llvm::SmallVector<TemplateDecl *, 2> Templates;
  memberOverloads(Declaring, U->Name, &Methods, &Templates);
  for (const TemplateDecl *T : Templates)
    Methods.push_back(cast<FunctionDecl>(T->getPattern()));
  for (const FunctionDecl *F : Methods) {
    MemberAccess A = accessViaUsing(Declaring, F, F->getParent());
    if (A.Class && !checkMemberAccess(A.Class, F, A.Access, U->NameLoc,
                                      Declaring, /*Object=*/nullptr, A.Via))
      return false;
  }
  return true;
}

bool Sema::checkUsingOnce(const RecordDecl *R, const UsingMember *U,
                          const RecordDecl *B) {
  for (const UsingMember *Other : R->getUsings())
    if (Other != U && Other->Class == B &&
        (Other->Name == U->Name ||
         (Other->NamesConstructor && U->NamesConstructor))) {
      error(U->NameLoc, U->NamesConstructor
                            ? "the constructors of '" + B->getName() +
                                  "' are brought in twice"
                            : "'" + U->Name + "' of '" + B->getName() +
                                  "' is brought in twice");
      note(Other->NameLoc, "the first using-declaration is here");
      return false;
    }
  return true;
}

void Sema::resolveUsings(RecordDecl *R) {
  llvm::SaveAndRestore<const RecordDecl *> InClass(CurRecord, R);
  for (UsingMember *U : R->getUsings()) {
    if (U->Class || (!U->Packs.empty() && U->PackIndex < 0))
      continue;
    llvm::SmallVector<const PackDecl *, 2> Packs;
    if (U->PackIndex >= 0)
      for (llvm::StringRef Name : U->Packs)
        if (const PackDecl *Pack = findPack(Name))
          Packs.push_back(Pack);
    size_t OuterPacks = PackIndices.size();
    for (const PackDecl *Pack : Packs)
      PackIndices.push_back({Pack, unsigned(U->PackIndex)});
    const FieldDecl *Short = findBaseByTemplateName(R, U->Base);
    QualType Ty = Short ? Short->getType() : resolveType(U->Base);
    PackIndices.resize(OuterPacks);
    if (!Ty)
      continue;
    const RecordDecl *B = Ty->isRecord() ? Ty->getRecordDecl() : nullptr;
    if (!B || B == R || !R->derivesFrom(B)) {
      error(U->Base->getRange().Start,
            "'" + toString(Ty.withoutConst()) + "' is not a base of '" +
                R->getName() + "'; " +
                (Ty->isEnum()
                     ? "for a name of an enum write 'static constexpr " +
                           toString(Ty.withoutConst()) + " " + U->Name.str() +
                           " = " + toString(Ty.withoutConst()) +
                           "::" + U->Name.str() + ";'"
                     : std::string("a using-declaration in a class names "
                                   "members of one of its bases")),
            U->Base->getRange());
      continue;
    }
    U->NamesConstructor |= U->Name == B->getName();
    if (U->NamesConstructor) {
      // [namespace.udecl]/3. Whether the declaration is private does not
      // matter: each constructor has the access it has in B (/19).
      if (llvm::none_of(R->getBaseFields(), [&](const FieldDecl *F) {
            return RecordDecl::classOf(F) == B;
          })) {
        error(U->NameLoc, "'" + B->getName() + "' is not a direct base of '" +
                              R->getName() +
                              "', and only the constructors of "
                              "a direct base can be inherited");
        continue;
      }
      if (!checkUsingOnce(R, U, B))
        continue;
      U->Class = B;
      continue;
    }
    const RecordDecl *D = memberScope(B, U->Name);
    if (!hasMemberFunction(D, U->Name)) {
      if (declaresMember(D, U->Name))
        error(U->NameLoc, "'" + U->Name + "' is not a member function of '" +
                              D->getName() + "'; a using-declaration in a "
                              "class names member functions in Kern");
      else
        error(U->NameLoc, "'" + B->getName() + "' has no member named '" +
                              U->Name + "'");
      continue;
    }
    if (const Decl *Own =
            R->findField(U->Name) ? (const Decl *)R->findField(U->Name)
            : R->findFieldPack(U->Name)
                ? (const Decl *)R->findFieldPack(U->Name)
            : R->findStaticVar(U->Name)
                ? (const Decl *)R->findStaticVar(U->Name)
            : R->findAlias(U->Name) ? (const Decl *)R->findAlias(U->Name)
            : R->findEnum(U->Name)  ? (const Decl *)R->findEnum(U->Name)
            : R->findNested(U->Name)
                ? (const Decl *)R->findNested(U->Name)
                : (const Decl *)R->findNestedTemplate(U->Name)) {
      error(U->NameLoc, "'" + U->Name + "' is already a member of '" +
                            R->getName() + "' that is not a function");
      note(Own->getNameLoc(), "'" + U->Name + "' is declared here");
      continue;
    }
    if (!checkUsingOnce(R, U, B))
      continue;
    // Every function of the name has to be accessible, as in C++: the
    // declaration would open the ones that are not to everybody.
    if (!checkUsingAccess(D, U))
      continue;
    U->Class = B;
  }
}

void Sema::checkMemberNames(const RecordDecl *R) {
  llvm::SmallVector<const Decl *, 8> Members;
  llvm::append_range(Members, R->getEnums());
  llvm::append_range(Members, R->getAliases());
  llvm::copy_if(R->getNested(), std::back_inserter(Members),
                [](const RecordDecl *N) { return !N->isSpecialization(); });
  llvm::copy_if(
      R->getNestedTemplates(), std::back_inserter(Members),
      [](const TemplateDecl *T) { return !T->isPartialSpecialization(); });
  llvm::append_range(Members, R->getStaticVars());
  // Those of an anonymous union are members of the class around it.
  if (R->isAnonymous())
    return;
  auto AddFields = [&](auto &Self, const RecordDecl *C) -> void {
    for (const FieldDecl *F : C->getFields())
      if (const RecordDecl *Union = F->getAnonymousUnion())
        Self(Self, Union);
      else if (F->getPackIndex() <= 0 && !F->isBase())
        Members.push_back(F); // one name for all the elements of a pack
  };
  AddFields(AddFields, R);
  // In the order they are written, so that the second one is reported.
  llvm::stable_sort(Members, [](const Decl *A, const Decl *B) {
    return A->getNameLoc().getPointer() < B->getNameLoc().getPointer();
  });
  llvm::StringMap<const Decl *> Seen;
  for (const Decl *D : Members) {
    checkNotNamedAsClass(R, D);
    auto [It, New] = Seen.try_emplace(D->getName(), D);
    if (New || D->getName().empty())
      continue;
    error(D->getNameLoc(), "duplicate member '" + D->getName() + "'");
    note(It->second->getNameLoc(), "previous declaration is here");
  }
}

void Sema::checkNotNamedAsClass(const RecordDecl *R, const Decl *D) {
  // "Token::Token" is the constructor. C++ lets a data member have the
  // name as long as the class has no constructor. The class of a variable
  // template holds the variable, of the same name.
  if (D->getName() != R->getName() || R->getName().empty() ||
      R->isVariableTemplate())
    return;
  const auto *T = dyn_cast<TemplateDecl>(D);
  bool IsFunction = isa<FunctionDecl>(T ? T->getPattern() : D);
  const char *What = isa<FieldDecl, VarDecl>(D) || isVariableTemplate(T)
                         ? "data member"
                     : IsFunction ? "member function"
                                  : "member type";
  error(D->getNameLoc(),
        std::string("a ") + What + " cannot have the name of its class, '" +
            R->getName().str() + "'" +
            (IsFunction ? "; a constructor is written without a return type"
                        : ""));
}

bool Sema::checkFunctionMemberName(const RecordDecl *R, const Decl *D) {
  checkNotNamedAsClass(R, D);
  llvm::StringRef Name = D->getName();
  const char *What = "data member";
  const Decl *Clash = R->findField(Name);
  if (!Clash)
    Clash = R->findFieldPack(Name);
  if (!Clash)
    Clash = R->findStaticVar(Name);
  if (!Clash) {
    What = "member type";
    Clash = R->findEnum(Name);
  }
  if (!Clash)
    Clash = R->findAlias(Name);
  if (!Clash)
    Clash = R->findNested(Name);
  if (!Clash) {
    Clash = R->findNestedTemplate(Name);
    if (isVariableTemplate(Clash))
      What = "data member";
  }
  if (!Clash)
    return true;
  error(D->getNameLoc(),
        "'" + Name + "' is already a " + What + " of '" + R->getName() + "'");
  note(Clash->getNameLoc(), "previous declaration is here");
  return false;
}

void Sema::checkRecordFields(RecordDecl *R) {
  llvm::SaveAndRestore<const RecordDecl *> InClass(CurRecord, R);
  for (FieldDecl *F : R->getFields())
    askField(R, F);
  checkMemberNames(R);
  // A default value says which member a new union holds, so only one
  // member can have one.
  if (R->isUnion()) {
    const FieldDecl *First = nullptr;
    for (const FieldDecl *F : R->getFields()) {
      if (!F->getDefaultInit() || F->getPackIndex() > 0)
        continue;
      if (First) {
        error(F->getNameLoc(),
              "only one member of a union can have a default value: it is "
              "the member a new '" + R->getName() + "' holds");
        note(First->getNameLoc(),
             "member '" + First->getName() + "' has one already");
        R->setInvalid();
        break;
      }
      First = F;
      if (F->isPack()) {
        error(F->getNameLoc(), "a member pack of a union cannot have a "
                               "default value: a union holds one member");
        R->setInvalid();
      }
    }
  }
}

void Sema::checkRecordCycles(RecordDecl *Root) {
  // Depth-first search along "has a member of class type". Path holds the
  // classes between Root and the current one; meeting one of them again
  // means a class contains itself.
  // The error is at the member of Root that leads there: "array<B, 2> b;"
  // in B, not the member of the array that is a B.
  llvm::SmallVector<const RecordDecl *, 8> Path;
  const FieldDecl *First = nullptr;
  bool Reported = false;

  auto Visit = [&](auto &&Self, const RecordDecl *R) -> void {
    Path.push_back(R);
    for (const FieldDecl *F : R->getFields()) {
      if (Reported)
        break;
      const RecordDecl *Member = RecordDecl::classOf(F);
      if (!Member)
        continue;
      if (R == Root)
        First = F;
      if (Member == Root) {
        // A class made from a template is only on the way when the circle
        // goes through one that the program itself defines.
        bool OnTheWay = Root->isInstantiated() &&
                        llvm::any_of(Path, [](const RecordDecl *P) {
                          return !P->isInstantiated();
                        });
        if (OnTheWay)
          ;
        else if (First->isBase())
          error(First->getNameLoc(),
                "'" + Root->getName() + "' would " +
                    (F->isBase() ? "derive from itself" : "contain itself"));
        else
          error(First->getNameLoc(),
                "member '" + First->getName() + "' makes '" + Root->getName() +
                    "' contain itself, so it would have infinite size; use a "
                    "pointer");
        Reported = true;
        // Once every class has been looked at the member loses its
        // type, which breaks the circle for everything that walks the
        // members of a class.
        CircularFields.push_back(const_cast<FieldDecl *>(F));
        for (const RecordDecl *P : Path) // each of them contains itself
          const_cast<RecordDecl *>(P)->setInvalid();
      } else if (!llvm::is_contained(Path, Member)) {
        Self(Self, Member);
      }
    }
    Path.pop_back();
  };
  Visit(Visit, Root);
}

void Sema::breakRecordCycles() {
  for (FieldDecl *F : CircularFields)
    F->setType({});
  CircularFields.clear();
}

/// Where to write what callers have to know, for a declaration F of a
/// function that is not the one they see (Sema::askSignature).
static std::string describeFirst(const FunctionDecl *F) {
  std::string Name = "'" + F->getName().str() + "'";
  if (!F->getQualifier().empty())
    return "the first declaration of " + Name + ", the one in the class";
  return (F->getBody() ? "the declaration without a body of "
                       : "the first declaration of ") +
         Name;
}

void Sema::checkRedeclaredDeleted(FunctionDecl *F, const FunctionDecl *First) {
  // As in C++: '= delete' is said on the first declaration, which every
  // call sees, and a deleted function has no body.
  if (F->isDeleted()) {
    error(F->getNameLoc(), "'" + F->getName() + "' is declared before; only "
                           "its first declaration can make it '= delete'");
    note(First->getNameLoc(), "the first declaration is here");
  } else if (First->isDeleted() && F->getBody()) {
    error(F->getNameLoc(), "'" + F->getName() + "' is deleted; it cannot "
                           "have a body");
    note(First->getNameLoc(), "it is deleted here");
  }
}

void Sema::checkRedeclaredConstexpr(const FunctionDecl *F,
                                    const FunctionDecl *First) {
  // As in C++: every declaration says whether the function is constexpr
  // or consteval, so that a reader of any of them knows.
  auto Spec = [](const FunctionDecl *D) -> llvm::StringRef {
    return D->isConsteval() ? "consteval" : D->isConstexpr() ? "constexpr" : "";
  };
  llvm::StringRef Was = Spec(First), Is = Spec(F);
  if (Was == Is || F->isDefaulted())
    return;
  if (Was.empty() || Is == "consteval")
    error(F->getNameLoc(),
          "'" + F->getName() + "' is declared " +
              (Was.empty() ? "without '" + Is.str() + "'"
                           : "'" + Was.str() + "'") +
              " before; every declaration of a " + Is + " function says '" +
              Is + "'");
  else
    error(F->getNameLoc(), "'" + F->getName() + "' is declared '" + Was +
                               "' before; this declaration has to say '" +
                               Was + "' too");
  note(First->getNameLoc(), "the first declaration is here");
}

void Sema::checkRedeclaredAttributes(FunctionDecl *F,
                                     const FunctionDecl *First) {
  // They are for the callers, who see the first declaration. A later one may
  // repeat them, and has them in any case: the body of a [[noreturn]]
  // function is checked against its promise.
  if (const DeclAttributes *A = F->getAttributes()) {
    const char *Added = A->Nodiscard && !First->isNodiscard()     ? "nodiscard"
                        : A->Noreturn && !First->isNoreturn()     ? "noreturn"
                        : A->Deprecated && !First->isDeprecated() ? "deprecated"
                                                                  : nullptr;
    if (Added) {
      error(A->Loc, "'[[" + llvm::Twine(Added) + "]]' is written on " +
                        describeFirst(F));
      note(First->getNameLoc(), "the first declaration is here");
    }
  }
  F->setAttributes(First->getAttributes());
}

void Sema::rejectLaterDefaults(const FunctionDecl *F) {
  // C++ lets later declarations add default arguments, so that what a
  // call may leave out depends on where it is. In Kern they are part of
  // the one declaration callers see.
  for (const ParamDecl *P : F->getParams())
    if (const Expr *E = P->getDefaultArg())
      error(E->getLoc(), "a default argument is written on " + describeFirst(F),
            E->getRange());
}

void Sema::checkModuleDefaultArgs() {
  auto CheckAll = [&](FunctionDecl *F) {
    for (ParamDecl *P : F->getParams())
      if (P->getDefaultArg())
        checkDefaultArg(F, P, P->getDefaultArg()->getLoc());
  };
  forEachDecl([&](Decl *D) {
    if (auto *R = dyn_cast<RecordDecl>(D)) {
      // A class made from a template has its own, checked on use.
      for (FunctionDecl *F : R->getMemberFunctions())
        CheckAll(F);
    } else if (auto *F = dyn_cast<FunctionDecl>(D)) {
      // One defined outside its class was checked with the class.
      if (F->getQualifier().empty())
        CheckAll(F);
    }
  });
}

bool Sema::checkDefaultArgs(const FunctionDecl *F, size_t NumArgs,
                            llvm::SMLoc Loc) {
  bool Valid = true;
  // They are the parameters of the other one, written in its class.
  if (F->getInheritedFrom())
    F = F->getInheritedFrom();
  for (size_t I = NumArgs; I < F->getParams().size(); ++I) {
    ParamDecl *P = F->getDefaultParam(I);
    if (!P->getDefaultArg())
      break; // the elements of a pack, which can be none
    Valid &= checkDefaultArg(F->getCanonical(), P, Loc);
  }
  return Valid;
}

void Sema::useDefaultArgs(const FunctionDecl *F, size_t NumArgs,
                          llvm::SMLoc Loc) {
  // They are the parameters of the other one, written in its class.
  if (F->getInheritedFrom())
    F = F->getInheritedFrom();
  for (size_t I = NumArgs; I < F->getParams().size(); ++I) {
    ParamDecl *P = F->getDefaultParam(I);
    if (!P->getDefaultArg())
      break; // the elements of a pack, which can be none
    if (checkDefaultArg(F->getCanonical(), P, Loc))
      useDefault(P, F, Loc);
  }
}

void Sema::checkDefaultMemberInits(RecordDecl *R) {
  // What is found out about the initializers is recorded with the class.
  // So is what they look up: an initializer is evaluated wherever an
  // object of the class is created, in any module.
  PieceSwitch Own(*this);
  llvm::SaveAndRestore<UseSet *> Uses(CurUses, Deps ? &Deps->of(R) : CurUses);
  llvm::SaveAndRestore<const RecordDecl *> InClass(CurRecord, R);
  DefaultInitClass = R;
  CodeRecord Record;
  Body = &Record;
  AroundPiece = CurScope;
  Ctx.keep(Record.share());
  R->setCode(&Record.typed());
  if (R->isInstantiated())
    Ctx.setDefaultCode(R, Record.share());
  checkDefaultMemberInitsImpl(R);
}

/// Whether H is a std::initializer_list itself, whose elements go with the
/// temporaries of the full expression.
static bool isListOnStack(const hir::Expr *H) {
  if (const auto *T = dyn_cast<hir::Temp>(H))
    H = T->Init;
  const auto *L = dyn_cast<hir::List>(H);
  return L && !L->Ctor;
}

/// The default value of F, a member of R. In a class made from a template it
/// may not be valid for the arguments, which is a mistake only if something
/// uses it ([temp.inst]/3).
void Sema::checkDefaultMemberInit(RecordDecl *R, FieldDecl *F) {
  // Of an anonymous union: the value of the member it holds.
  const FieldDecl *Held = F;
  while (Held && Held->getAnonymousUnion())
    Held = Held->getAnonymousUnion()->getDefaultUnionMember();
  Expr *Init = Held ? Held->getDefaultInit() : nullptr;
  if (!Init || !F->getType() || !Held->getType())
    return;
  // Its immediate invocations are computed where it is used (CWG2631),
  // by each constructor and aggregate initialization that uses it.
  DeferScope Defer(*this);
  llvm::SaveAndRestore<const FieldDecl *> Default(DefaultOf, F);
  hir::Expr *Value = buildTyped(Init, FullExprUse::Value, Held->getType());
  if (Defer.found())
    F->setComputedPerUse();
  if (!Value)
    return;
  // The elements of the list would die at the end of the constructor
  // that made the object, and leave the member pointing at nothing.
  if (isListOnStack(Value)) {
    error(Init->getLoc(),
          "member '" + Held->getName() +
              "' would view elements that are "
              "gone once the object is made: those of '{...}' live until the "
              "end of the full expression; store them in a 'std::vector'",
          Init->getRange());
    return;
  }
  if (F->getType()->isReference() && !checkBoundMember(F, Value))
    return;
  if (Held != F)
    Value = TypedChecker(*this, typedBody()).inUnions(Held, Value, R);
  typedBody().setDefault(F, Value);
  checkEarlyReads(Value, R, F);
}

void Sema::checkDefaultMemberInitsImpl(RecordDecl *R) {
  std::optional<ImmediateScope> Immediates(std::in_place, *this);
  for (FieldDecl *F : R->getFields()) {
    // It is the class around the union that has the default value. One made
    // from a template is checked when something uses it (needDefault).
    if (R->getUnionMember() || R->isInstantiated())
      break;
    checkDefaultMemberInit(R, F);
  }
  finishImmediates(nullptr);
  Immediates.reset();
  // Checked once the class is complete, so they may ask for its size, and
  // for a class made from a template, for each one, as in C++. They are
  // code of the class, also when it is completed for a function that
  // uses it.
  llvm::SaveAndRestore<const CodeRecord *> InAssert(LambdaBody, Body);
  // One that is wrong does not keep an object from being made.
  llvm::SaveAndRestore<bool> OfDefaults(typedBody().Broken);
  for (StaticAssertStmt *A : R->getStaticAsserts())
    checkStaticAssert(A);
}

namespace {
bool sameTemplateSignature(const TemplateDecl *A, const TemplateDecl *B);
}

/// Whether constructor F, or constructor template F, creates a C: it is one of
/// C, or one that C inherits.
static bool isUsableIn(const RecordDecl *C, const Decl *F) {
  if (const auto *Fn = dyn_cast<FunctionDecl>(F))
    if (Fn->getTemplate())
      F = Fn->getTemplate();
  if (const auto *T = dyn_cast<TemplateDecl>(F))
    return llvm::is_contained(C->getUsableConstructorTemplates(), T);
  return llvm::is_contained(C->getUsableConstructors(), F);
}

// "using B::B;" ([class.inhctor.init])
void Sema::inheritConstructors(RecordDecl *R) {
  llvm::SmallVector<FunctionDecl *, 8> Ctors;
  llvm::SmallVector<TemplateDecl *, 2> Templates;
  for (const UsingMember *U : R->getUsings()) {
    if (!U->NamesConstructor || !U->Class)
      continue;
    // One of the class itself hides one of B with the same parameters that
    // requires the same ([namespace.udecl]/14).
    for (FunctionDecl *F : U->Class->getUsableConstructors()) {
      // The one the compiler wrote for B is not declared: R has its own.
      if (!F->getReturnType() || F->isImplicit() ||
          llvm::is_contained(Ctors, F) ||
          llvm::any_of(R->getConstructors(), [&](const FunctionDecl *Own) {
            return Own->getReturnType() && !Own->isImplicit() &&
                   haveSameParams(Own, F) &&
                   sameConstraint(Own->getRequiresClause(),
                                  F->getRequiresClause());
          }))
        continue;
      // Without one of its own R has the compiler's default constructor,
      // which hides that of B.
      if (F->getParams().empty() && R->getConstructorTemplates().empty() &&
          llvm::all_of(R->getConstructors(),
                       [](const FunctionDecl *C) { return C->isImplicit(); }))
        continue;
      Ctors.push_back(F);
    }
    for (TemplateDecl *T : U->Class->getUsableConstructorTemplates())
      if (!llvm::is_contained(Templates, T) &&
          llvm::none_of(R->getConstructorTemplates(), [&](TemplateDecl *Own) {
            return sameTemplateSignature(Own, T);
          }))
        Templates.push_back(T);
    // What every one of them leaves without a value: a mistake in the class.
    // If only some do, or in a class made from a template, they cannot be
    // used (checkInherited).
    const FieldDecl *F = nullptr;
    auto Leaves = [&](const Decl *Ctor) {
      if (!isUsableIn(U->Class, Ctor))
        return true;
      F = findLeftByInherited(R, Ctor);
      return F != nullptr;
    };
    if (!R->isTemplated())
      if (llvm::all_of(Ctors, Leaves) && llvm::all_of(Templates, Leaves) && F) {
        error(U->NameLoc,
              "the constructors 'using " + U->Class->getName() +
                  "::" + U->Class->getName() + ";' brings in give the " +
                  describeField(F) + " of '" + R->getName() + "' no value; " +
                  (F->isBase() ? "it has no default constructor they can use"
                               : "give it a default value"));
        note(F->getNameLoc(), describeField(F) + " is declared here");
        // Said once, and not again where they are used.
        R->setInvalid();
      }
  }
  R->setInheritedConstructors(Ctx.copyArray<FunctionDecl *>(Ctors),
                              Ctx.copyArray<TemplateDecl *>(Templates));
}

bool Sema::isMadeByInherited(const RecordDecl *R, const RecordDecl *X,
                             const Decl *F) const {
  return llvm::any_of(R->getUsings(), [&](const UsingMember *U) {
    return U->NamesConstructor && U->Class && isUsableIn(U->Class, F) &&
           (U->Class == X || isMadeByInherited(U->Class, X, F));
  });
}

const FieldDecl *Sema::findLeftByInherited(const RecordDecl *R,
                                           const Decl *From) const {
  llvm::SmallVector<const RecordDecl *, 4> Virtual;
  R->getVirtualBases(Virtual);
  if (!R->isAbstract())
    for (const RecordDecl *V : Virtual)
      if (!isMadeByInherited(R, V, From) &&
          (!isDefaultConstructible(V) || findBlockedVirtualDefault(R, V)))
        return const_cast<Sema *>(this)->findVirtualBaseField(R, V);
  for (const FieldDecl *F : R->getFields()) {
    const RecordDecl *M = RecordDecl::classOf(F);
    if (F->getDefaultInit() || !F->getType() || F->isVirtualBase() ||
        F->getAnonymousUnion() ||
        (F->isBase() && isMadeByInherited(R, M, From)) ||
        (M && isDefaultConstructible(M) && !findBlockedDefault(F)))
      continue;
    return F;
  }
  return nullptr;
}

const FunctionDecl *Sema::constructorFor(const RecordDecl *R,
                                         const FunctionDecl *F) {
  if (!F || F->getParent() == R)
    return F;
  F = F->getCanonical();
  auto [It, New] = InheritedCtors.try_emplace({R, F}, nullptr);
  if (!New)
    return It->second;
  auto *Made = Ctx.create<FunctionDecl>(
      nullptr, R->getName(), R->getNameLoc(),
      Ctx.copyArray<ParamDecl *>(F->getParams()), /*Body=*/nullptr,
      /*IsExternC=*/false, /*IsVariadic=*/false, R->getRange());
  It->second = Made;
  Made->setFunctionKind(FunctionDecl::FunctionKind::Constructor);
  Made->setParent(R);
  Made->setReturnType(Ctx.getVoidType());
  Made->setImplicit();
  Made->setInheritedFrom(F);
  Made->setAccess(F->getAccess());
  Made->setAttributes(F->getAttributes());
  Made->setConstexpr(F->isConstexpr());
  if (F->isConsteval())
    Made->setConsteval();
  return Made;
}

bool Sema::checkInherited(const RecordDecl *R, const FunctionDecl *F,
                          llvm::SMLoc Loc, llvm::SMRange Range) {
  const RecordDecl *B = F->getParent();
  if (B == R || !R->isValid())
    return true;
  // Both "A : B" and "C : B" hand it on, and each has a B of its own
  // ([class.inhctor.init]/2).
  auto Paths = [&](auto &Self, const RecordDecl *C) -> unsigned {
    if (C == B)
      return 1;
    if (!isUsableIn(C, F))
      return 0;
    unsigned N = 0;
    for (const UsingMember *U : C->getUsings())
      if (U->NamesConstructor && U->Class)
        for (const FieldDecl *Base : C->getBaseFields())
          if (RecordDecl::classOf(Base) == U->Class && !Base->isVirtualBase())
            N += Self(Self, U->Class);
    return N;
  };
  if (Paths(Paths, R) > 1) {
    error(Loc,
          "'" + R->getName() + "' has more than one '" + B->getName() +
              "' and inherits this constructor for each of them; write "
              "a constructor of '" +
              R->getName() +
              "' that says what "
              "each gets",
          Range);
    note(F->getNameLoc(), "the constructor is declared here");
    return false;
  }
  if (const FieldDecl *Left = findLeftByInherited(R, F)) {
    error(Loc,
          "this constructor of '" + B->getName() + "', which '" + R->getName() +
              "' inherits, gives the " + describeField(Left) + " of '" +
              R->getName() + "' no value",
          Range);
    note(Left->getNameLoc(), describeField(Left) + " is declared here");
    return false;
  }
  return true;
}

bool Sema::isLeftToBase(const FunctionDecl *F, const RecordDecl *R,
                        size_t NumArgs) {
  if (NumArgs != 1 || F->getParent() == R || F->getParams().empty())
    return false;
  QualType P = F->getParams()[0]->getType();
  if (!P || !P->isReference() || !P->getReferent()->isRecord())
    return false;
  const RecordDecl *Of = P->getReferent()->getRecordDecl(), *B = F->getParent();
  return (Of == B || Of->derivesFrom(B)) && (Of == R || R->derivesFrom(Of));
}

bool Sema::isNearerConstructor(const FunctionDecl *A, const FunctionDecl *B,
                               size_t NumArgs) {
  if (!A->isConstructor() || !B->isConstructor() ||
      A->getParent() == B->getParent() ||
      !A->getParent()->derivesFrom(B->getParent()) ||
      A->getParams().size() < NumArgs || B->getParams().size() < NumArgs)
    return false;
  for (size_t I = 0; I != NumArgs; ++I)
    if (A->getParams()[I]->getType() != B->getParams()[I]->getType())
      return false;
  return true;
}

const FieldDecl *Sema::findUninitializedField(const RecordDecl *R) const {
  // A union holds the member that has a default value. Without one
  // nothing says which member a new object holds.
  if (R->isUnion()) {
    if (R->getDefaultUnionMember() || R->getFields().empty())
      return nullptr;
    const FieldDecl *First = R->getFields()[0];
    const RecordDecl *Inner = First->getAnonymousUnion();
    return Inner ? findUninitializedField(Inner) : First;
  }
  for (const FieldDecl *F : R->getFields()) {
    if (F->getDefaultInit() || !F->getType())
      continue;
    // A base without constructors: the member of it that has no value,
    // which is the one to name.
    if (F->isBase() && !F->getType()->getRecordDecl()->hasConstructors()) {
      if (const FieldDecl *Inner =
              findUninitializedField(F->getType()->getRecordDecl()))
        return Inner;
      continue;
    }
    if (const RecordDecl *Union = F->getAnonymousUnion()) {
      if (const FieldDecl *Inner = findUninitializedField(Union))
        return Inner;
      continue;
    }
    // A member of class type is fine if that class can be created without
    // an initializer in turn.
    if (!RecordDecl::classOf(F) ||
        !isDefaultConstructible(RecordDecl::classOf(F)) ||
        findBlockedDefault(F))
      return F;
  }
  return nullptr;
}

const FunctionDecl *Sema::findBlockedVirtualDefault(const RecordDecl *R,
                                                    const RecordDecl *V) const {
  if (!V->hasConstructors())
    return nullptr;
  const FunctionDecl *Ctor =
      const_cast<Sema *>(this)->findDefaultConstructor(V);
  return Ctor && !isAccessibleFromClass(R, /*IsBase=*/true, Ctor) ? Ctor
                                                                  : nullptr;
}

std::string Sema::describeField(const FieldDecl *F) {
  if (F->isBase())
    return "base class '" +
           (F->getType() ? toString(F->getType()) : std::string("?")) + "'";
  if (F->getAnonymousUnion())
    return "union without a name";
  return "member '" + F->getName().str() + "'";
}

std::string Sema::describeFieldOf(const RecordDecl *R, const FieldDecl *F) {
  // "its member 'x'", or "'B's member 'x'" for one further inside.
  std::string Whose = F->getOwner() == R
                          ? std::string("its ")
                          : "'" + F->getOwner()->getName().str() + "'s ";
  return Whose + (F->isArray() ? "elements" : describeField(F));
}

void Sema::reportNoDefaultConstructor(const RecordDecl *R, llvm::SMLoc Loc,
                                      llvm::SMRange Range) {
  // What stops the compiler from writing one.
  std::string Why;
  llvm::SmallVector<const RecordDecl *, 4> Virtual;
  R->getVirtualBases(Virtual);
  for (const RecordDecl *V : Virtual)
    if (const FunctionDecl *Ctor = findBlockedVirtualDefault(R, V);
        Ctor && Why.empty())
      Why = "the default constructor of its virtual base '" +
            V->getName().str() + "' is " + getSpelling(Ctor->getAccess());
    else if (Why.empty() && !isDefaultConstructible(V))
      Why = "its virtual base '" + V->getName().str() +
            "' cannot be made without arguments";
  for (const FieldDecl *F : R->getFields())
    if (Why.empty() && !F->isVirtualBase() && !F->getDefaultInit() &&
        F->getType() &&
        (!RecordDecl::classOf(F) ||
         !isDefaultConstructible(RecordDecl::classOf(F)) ||
         findBlockedDefault(F)))
      Why = describeField(F) +
            (findBlockedDefault(F) ? " has a default constructor it may not use"
                                   : " has no default value");
  error(Loc,
        "cannot create an object of '" + R->getName() + "' without "
        "arguments: it has a virtual base, so only a constructor makes its "
        "objects (spec §5.7), and the compiler writes none because " + Why +
            "; declare a constructor of '" + R->getName() + "'",
        Range);
}

bool Sema::isDefaultConstructible(const RecordDecl *R) const {
  const_cast<Sema *>(this)->completeClass(R);
  if (R->hasConstructors())
    return const_cast<Sema *>(this)->findDefaultConstructor(R) != nullptr;
  // A class with virtual bases gets the compiler's default constructor
  // when it can have one (declareSpecialMembers): without one, it cannot.
  if (R->hasVirtualBases())
    return false;
  return findUninitializedField(R) == nullptr;
}

std::string Sema::lacksDefault(const RecordDecl *R) {
  if (R->hasAmbiguousDefault())
    return "has more than one constructor that can be called without "
           "arguments, and none fits better than the others";
  return "has no default constructor";
}

const FunctionDecl *Sema::findDefaultConstructor(const RecordDecl *R) {
  completeClass(R);
  // A function wins over a template, also one that is deleted or ties
  // with another, which leave R without one.
  if (llvm::any_of(R->getConstructors(),
                   [](const FunctionDecl *C) { return C->getMinArgs() == 0; }))
    return R->getDefaultConstructor();
  if (const FunctionDecl *Ctor = R->getDefaultConstructor())
    return Ctor;
  // One of a base, with "using B::B;", if the class declares others.
  if (R->inheritsConstructors()) {
    const FunctionDecl *Found = nullptr;
    for (const FunctionDecl *C : R->getInheritedConstructors())
      if (C->getMinArgs() == 0 && !C->isDeleted() &&
          checkMemberConstraint(C, nullptr)) {
        if (Found && !isNearerConstructor(Found, C, 0))
          return nullptr;
        Found = Found ? Found : C;
      }
    // (Without any, it has the compiler's, or no way to make one.)
    if (R->getConstructors().empty() && R->getConstructorTemplates().empty())
      return nullptr;
    if (Found) {
      auto *Ctor = const_cast<FunctionDecl *>(constructorFor(R, Found));
      const_cast<RecordDecl *>(R)->setDefaultFromTemplate(Ctor);
      return Ctor;
    }
  }
  // A constructor template that can be called without arguments: one
  // whose only parameter is a pack. What it makes for none is the
  // default constructor; of two, the more specialized one (spec §8.6).
  if (!LookedForDefault.insert(R).second)
    return nullptr;
  llvm::SmallVector<FunctionDecl *, 2> Found;
  for (const TemplateDecl *T : R->getUsableConstructorTemplates()) {
    const auto *Pattern = cast<FunctionDecl>(T->getPattern());
    if (Pattern->getParams().size() > 1 ||
        (Pattern->getParams().size() == 1 && !Pattern->getParamPack()))
      continue;
    TemplateCall Call;
    Call.NameLoc = Call.Loc = T->getNameLoc();
    llvm::SmallVector<TemplateArg, 2> Args;
    DeductionFailure Failure;
    if (!findCallTemplateArgs(T, Call, /*Quiet=*/true, Args, Failure))
      continue;
    if (FunctionDecl *F = instantiateFunction(T, Args, T->getNameLoc()))
      Found.push_back(F);
  }
  for (FunctionDecl *F : Found)
    if (llvm::all_of(Found, [&](const FunctionDecl *Other) {
          return Other == F || winsTie(F, Other);
        })) {
      F = const_cast<FunctionDecl *>(constructorFor(R, F));
      const_cast<RecordDecl *>(R)->setDefaultFromTemplate(F);
      return F;
    }
  return nullptr;
}

void Sema::declareConstructor(RecordDecl *R, FunctionDecl *C) {
  llvm::SaveAndRestore<const RecordDecl *> InClass(CurRecord, R);
  if (!resolveSignature(C))
    return;

  // A constructor taking a reference to another object of the same
  // class is the copy constructor (T(const T&)) or the move constructor
  // (T(T&&)). They are what runs when an object is initialized from
  // another one.
  bool IsCopyOrMove = false;
  // "T(const T&, int32_t n = 0)" is the copy constructor too, as in C++;
  // copying passes the defaults.
  if (C->takesOneArgument()) {
    QualType P = C->getParams()[0]->getType();
    bool SameClass =
        P.getNonReferenceType().getType() == R->getType().getType();
    if (SameClass && !P->isReference()) {
      error(C->getNameLoc(),
            "a constructor cannot take its own class by value: passing "
            "the argument would itself need this constructor; take "
            "'const " + R->getName() + "&'");
      C->setReturnType({});
      return;
    }
    if (SameClass) {
      if (!checkCopySource(C, R, P))
        return;
      IsCopyOrMove = true;
      if (C->isDeleted())
        R->setDeleted(P->isRValueReference() ? RecordDecl::SM_MoveCtor
                                             : RecordDecl::SM_CopyCtor);
      else if (P->isRValueReference())
        R->setMoveConstructor(C);
      else
        R->setCopyConstructor(C);
    }
  }
  if (C->isDefaulted() && IsCopyOrMove && C->getParams().size() > 1) {
    error(C->getNameLoc(), "a '= default' copy or move constructor takes "
                           "only the object to copy or move from");
    C->setReturnType({});
    return;
  }
  if (C->isDefaulted() && !C->getParams().empty() && !IsCopyOrMove) {
    error(C->getNameLoc(), "only the default constructor, the copy "
                           "constructor and the move constructor can be "
                           "'= default'");
    C->setReturnType({});
    return;
  }

  // Constructors are told apart by their parameters, so two with the
  // same parameter types could never be chosen between. Compared with those
  // whose parameters are known; the others are compared with it later.
  for (FunctionDecl *Other : R->getConstructors()) {
    // Two that require different things of the class are told apart by
    // which requirement holds, as member functions are.
    if (Other != C && Other->getReturnType() && haveSameSignature(Other, C) &&
        sameConstraint(Other->getRequiresClause(), C->getRequiresClause())) {
      error(C->getNameLoc(), "'" + R->getName() +
                                 "' already has a constructor with these "
                                 "parameters");
      note(Other->getNameLoc(), "the other one is here");
      C->setReturnType({});
      return;
    }
  }
}

bool Sema::checkCopySource(FunctionDecl *F, const RecordDecl *R, QualType P) {
  if (!P->isReference() || P->isRValueReference() != P->getReferent().isConst())
    return true;
  bool Move = P->isRValueReference(), Assign = !F->isConstructor();
  std::string Name = R->getName().str();
  error(F->getNameLoc(),
        Move ? "a move " + std::string(Assign ? "assignment operator"
                                              : "constructor") +
                   " takes '" + Name + "&&', not 'const " + Name +
                   "&&': it empties the other object, and cannot empty one "
                   "that is const"
             : "a copy " + std::string(Assign ? "assignment operator"
                                              : "constructor") +
                   " takes 'const " + Name + "&', not '" + Name +
                   "&': copying does not change the other object");
  F->setReturnType({});
  return false;
}

FunctionDecl *Sema::createImplicitMember(RecordDecl *R,
                                         FunctionDecl::FunctionKind Kind,
                                         llvm::StringRef Name, QualType ParamTy,
                                         QualType ReturnTy) {
  auto *Param = Ctx.create<ParamDecl>(nullptr, "", R->getNameLoc(),
                                      R->getRange());
  Param->setType(ParamTy);
  ParamDecl *Params[] = {Param};
  auto *F = Ctx.create<FunctionDecl>(nullptr, Name, R->getNameLoc(),
                                     Ctx.copyArray<ParamDecl *>(Params),
                                     /*Body=*/nullptr, /*IsExternC=*/false,
                                     /*IsVariadic=*/false, R->getRange());
  F->setFunctionKind(Kind);
  F->setParent(R);
  F->setReturnType(ReturnTy);
  F->setDefaulted();
  F->setImplicit();
  return F;
}

void Sema::declareSpecialMembers(RecordDecl *R) {
  if (R->isKnown(Property::SpecialMembers) ||
      R->isAsked(Property::SpecialMembers))
    return;
  // They depend on the types of the members, on the members the class
  // declares itself, and on those of the classes it holds. Until its
  // members are known it may still hold itself (checkRecordCycles).
  askMembers(R);
  if (R->isKnown(Property::Members))
    for (const FieldDecl *F : R->getFields())
      if (const RecordDecl *M = RecordDecl::classOf(F))
        completeClass(const_cast<RecordDecl *>(M));
  // R is being completed, and a member needs this: too early if it is the
  // type of a data member. They are declared when the members are known.
  if (findUnknownField(R))
    return;
  if (R->isAsked(Property::Members)) {
    // For the signature of a member function, then. The others that this
    // depends on are asked first: every one that can be virtual.
    bool AnyVirtual = !R->getBaseFields().empty();
    llvm::SmallVector<FunctionDecl *, 16> Members = R->getMemberFunctions();
    for (FunctionDecl *F : Members)
      AnyVirtual |= F->isVirtualWritten();
    for (FunctionDecl *F : Members) {
      bool Virtual = AnyVirtual && !F->isConstructor() && !F->isFriend();
      if (Virtual && F->isAsked(Property::Type) && UseLoc.isValid() &&
          ReportedCycles.insert(F).second)
        reportCycle(F, Property::Type, UseLoc);
      if (Virtual || F->isConstructor() || F->isDestructor() ||
          F->getName() == "operator=")
        askSignature(F);
    }
  }
  auto Declare = [&] {
    ask(R, Property::SpecialMembers, [&] { workOutSpecialMembers(R); });
  };
  // A closure type is declared in the middle of the code it is written in.
  if (R->isClosure())
    Declare();
  else
    whereWritten(R, Declare);
}

void Sema::refuseDefault(RecordDecl *R, FunctionDecl *F, std::string Why) {
  bool IsCtor = F->isConstructor();
  bool IsMove = F == R->getMoveConstructor() || F == R->getMoveAssignment();
  auto Copy = IsCtor ? RecordDecl::SM_CopyCtor : RecordDecl::SM_CopyAssign;
  auto Move = IsCtor ? RecordDecl::SM_MoveCtor : RecordDecl::SM_MoveAssign;
  // In a class made from a template "= default" stands for what the
  // template arguments allow, so there it is deleted. In any other class
  // the function was asked for and cannot exist: a mistake.
  if (!R->isTemplated()) {
    error(F->getNameLoc(),
          llvm::Twine("the ") + (IsMove ? "move " : "copy ") +
              (IsCtor ? "constructor" : "assignment operator") + " of " +
              (R->isUnion() ? "union '" : "'") + R->getName() +
              "' cannot be '= default' because " + Why);
    if (!IsCtor)
      F->setReturnType({});
  } else if (IsMove &&
             (R->isDeleted(Copy) ||
              (IsCtor ? R->getCopyConstructor() : R->getCopyAssignment()))) {
    // Objects are copied instead, as in C++ ([over.match.funcs]/8).
    R->dropSpecialMember(F);
    return;
  } else {
    F->setDeleted();
    WhyDeleted[F] = std::move(Why);
    R->setDeleted(IsMove ? Move : Copy);
  }
  if (IsCtor)
    IsMove ? R->setMoveConstructor(nullptr) : R->setCopyConstructor(nullptr);
  else
    IsMove ? R->setMoveAssignment(nullptr) : R->setCopyAssignment(nullptr);
}

void Sema::refuseDefaultConstructor(RecordDecl *R) {
  // Elsewhere checkMemberInits reports the member.
  if (!R->isInstantiated() || R->isUnion())
    return;
  for (FunctionDecl *C : R->getConstructors()) {
    if (!C->isDefaulted() || C->isImplicit() || !C->getParams().empty() ||
        C->isDeleted())
      continue;
    for (const FieldDecl *F : R->getFields()) {
      if (F->getDefaultInit() || !F->getType() || F->isVirtualBase())
        continue;
      const RecordDecl *M = RecordDecl::classOf(F);
      const FunctionDecl *Blocked = findBlockedDefault(F);
      if (M && isDefaultConstructible(M) && !Blocked)
        continue;
      C->setDeleted();
      WhyDeleted[C] =
          "its " + describeField(F) +
          (Blocked ? " has a default constructor it may not use"
                   : " has no default value");
      break;
    }
    // The whole object makes these, wherever in its bases they are.
    llvm::SmallVector<const RecordDecl *, 4> Virtual;
    R->getVirtualBases(Virtual);
    for (const RecordDecl *V : Virtual) {
      if (C->isDeleted())
        break;
      if (isDefaultConstructible(V) && !findBlockedVirtualDefault(R, V))
        continue;
      C->setDeleted();
      WhyDeleted[C] = "its virtual base '" + V->getName().str() +
                      "' cannot be made without arguments";
    }
  }
}

void Sema::requireDestructor(const RecordDecl *R) {
  // Nobody else destroys the members of a union, so one with a member that
  // needs it has to have a destructor that sees to it. For a union without
  // a name that is the destructor of the class around it.
  const FunctionDecl *Dtor = R->getDestructor();
  if (R->getUnionMember() || (Dtor && !Dtor->isDefaulted()))
    return;
  auto Find = [&](auto &Self, const RecordDecl *C) -> const FieldDecl * {
    for (const FieldDecl *F : C->getFields()) {
      const RecordDecl *M = RecordDecl::classOf(F);
      if (const RecordDecl *Union = F->getAnonymousUnion()) {
        if (const FieldDecl *Inner = Self(Self, Union))
          return Inner;
      } else if (M && C->isUnion() && M->needsDestruction()) {
        return F;
      }
    }
    return nullptr;
  };
  const FieldDecl *Member = Find(Find, R);
  if (!Member)
    return;
  if (R->isAnonymous()) {
    error(R->getNameLoc(),
          "member '" + Member->getName() +
              "' of a union without a name has "
              "to be destroyed when it is the one the union holds, and nobody "
              "does that; give the union a name and a destructor, or use "
              "'std::variant'");
    note(Member->getNameLoc(),
         "member '" + Member->getName() + "' is declared here");
    return;
  }
  error(Dtor ? Dtor->getNameLoc() : R->getNameLoc(),
        (R->isUnion() ? "union '" : "'") + R->getName() +
            "' needs a destructor with a body: its member '" +
            Member->getName() +
            "' has to be destroyed when it is the one the "
            "union holds, and only the " +
            (R->isUnion() ? "union's" : "class's") +
            " own code knows whether it is");
  note(Member->getNameLoc(),
       "member '" + Member->getName() + "' is declared here");
}

void Sema::workOutSpecialMembers(RecordDecl *R) {
  // What a class can do depends on what its members can do, so they go
  // first. A class cannot contain itself, so this ends.
  Settling.insert(R);
  llvm::SmallVector<std::pair<const FieldDecl *, RecordDecl *>, 8> Members;
  for (const FieldDecl *F : R->getFields())
    if (RecordDecl::classOf(F)) {
      auto *Member = const_cast<RecordDecl *>(RecordDecl::classOf(F));
      completeClass(Member);
      Members.push_back({F, Member});
      // A requires clause on a special member of Member asked about R. What
      // is worked out here is of no use then, and that clause is reported.
      if (Settling.contains(Member))
        AskedWhileSettling = Member;
      // The base of R is only part of an object: it may be abstract.
      if (!F->isBase())
        requireConcrete(Member, F->getLoc());
    }
  // The virtual bases of the bases are copied by R as well.
  llvm::SmallVector<const RecordDecl *, 4> VirtualBases;
  R->getVirtualBases(VirtualBases);
  for (const RecordDecl *V : VirtualBases)
    if (llvm::none_of(Members, [V](auto &M) {
          return M.second == V && M.first->isVirtualBase();
        }))
      Members.push_back(
          {findVirtualBaseField(R, V), const_cast<RecordDecl *>(V)});
  // The base has its table of virtual functions now.
  buildVTable(R);
  // A virtual destructor is called through the base, so it has to exist,
  // also where no object of R is made.
  if (const FunctionDecl *Dtor = R->getDestructor();
      Dtor && Dtor->isVirtual() &&
      llvm::any_of(R->getBaseFields(), [](const FieldDecl *F) {
        const RecordDecl *B = RecordDecl::classOf(F);
        return B && B->isPolymorphic();
      })) {
    const FieldDecl *Where = nullptr;
    if (const FunctionDecl *Blocked = findBlockedDestructor(R, Where)) {
      error(
          R->getNameLoc(),
          "'" + R->getName() +
              "' needs a destructor, which overrides the "
              "virtual one of its base, and the compiler cannot write it: the "
              "destructor of " +
              describeFieldOf(R, Where) + " is " +
              getSpelling(Blocked->getAccess()));
      note(Blocked->getNameLoc(), "the destructor is declared here");
    }
  }
  // An object is moved with its move constructor if it has one and copied
  // otherwise, so "can be moved" includes "can be copied".
  // What the members have counts where the functions of R may use it.
  auto CanUse = [this, R](const FieldDecl *F, const FunctionDecl *Special) {
    return Special && isAccessibleFromClass(R, F->isBase(), Special);
  };
  auto CanCopy = [&](const FieldDecl *F, const RecordDecl *M) {
    return CanUse(F, M->getCopyConstructor());
  };
  auto CanCopyAssign = [&](const FieldDecl *F, const RecordDecl *M) {
    return CanUse(F, M->getCopyAssignment());
  };
  auto CanMove = [&](const FieldDecl *F, const RecordDecl *M) {
    return M->canMove() &&
           CanUse(F, M->getMoveConstructor() ? M->getMoveConstructor()
                                             : M->getCopyConstructor());
  };
  auto CanMoveAssign = [&](const FieldDecl *F, const RecordDecl *M) {
    return M->canMoveAssign() &&
           CanUse(F, M->getMoveAssignment() ? M->getMoveAssignment()
                                            : M->getCopyAssignment());
  };
  // Assignment writes to every member, so a const member rules it out, and
  // so does a reference, which cannot be bound again. An object with a
  // "T&&" member is not copied either: the copy would give up, through its
  // member, an object it was only shown ([class.copy.ctor]).
  const FieldDecl *ConstField = nullptr, *RValueRefField = nullptr;
  for (const FieldDecl *F : R->getFields()) {
    if (!F->getType())
      continue;
    if ((F->getType().isConst() || F->getType()->isReference()) && !ConstField)
      ConstField = F;
    if (F->getType()->isReference() && F->getType()->isRValueReference() &&
        !RValueRefField)
      RValueRefField = F;
  }

  dropUnsatisfiedSpecialMembers(R);
  Settling.erase(R);
  refuseDefaultConstructor(R);
  requireDestructor(R);
  if (R->isUnion()) {
    declareUnionSpecialMembers(R);
    return;
  }
  // A class with virtual bases is not an aggregate: its objects are made
  // by a constructor, which knows whether it makes a whole object
  // (spec §5.7). Without one declared, the compiler's, if every member
  // and base can be made without being told how.
  // One with "using B::B;" has the compiler's default constructor too:
  // B's is not what makes it.
  bool DeclaresNone =
      R->getConstructors().empty() && R->getConstructorTemplates().empty();
  if ((R->hasVirtualBases() || R->inheritsConstructors()) && DeclaresNone) {
    bool Possible = true;
    for (const FieldDecl *F : R->getFields())
      if (!F->getDefaultInit() && F->getType() &&
          (!RecordDecl::classOf(F) ||
           !isDefaultConstructible(RecordDecl::classOf(F)) ||
           findBlockedDefault(F)))
        Possible = false;
    llvm::SmallVector<const RecordDecl *, 4> Virtual;
    R->getVirtualBases(Virtual);
    for (const RecordDecl *V : Virtual)
      Possible &= isDefaultConstructible(V) && !findBlockedVirtualDefault(R, V);
    if (Possible) {
      auto *F = Ctx.create<FunctionDecl>(
          nullptr, R->getName(), R->getNameLoc(),
          llvm::ArrayRef<ParamDecl *>(), /*Body=*/nullptr,
          /*IsExternC=*/false, /*IsVariadic=*/false, R->getRange());
      F->setFunctionKind(FunctionDecl::FunctionKind::Constructor);
      F->setParent(R);
      F->setReturnType(Ctx.getVoidType());
      F->setDefaulted();
      F->setImplicit();
      F->setAccess(AccessSpecifier::Public);
      FunctionDecl *Ctors[] = {F};
      R->setConstructors(Ctx.copyArray<FunctionDecl *>(Ctors));
    }
  }

  inheritConstructors(R);

  if (R->hasUserSpecialMember()) {
    // The class manages itself: it gets nothing it did not declare. What
    // it declared "= default" works member by member, so the members have
    // to support it.
    auto Defaulted = [](FunctionDecl *F) { return F && F->isDefaulted(); };
    if (RValueRefField && Defaulted(R->getCopyConstructor()))
      refuseDefault(R, R->getCopyConstructor(),
                    "its " + describeField(RValueRefField) +
                        " is an rvalue reference");
    for (auto [Field, Member] : Members)
      if (Defaulted(R->getCopyConstructor()) && !CanCopy(Field, Member))
        refuseDefault(R, R->getCopyConstructor(),
                      "its " + describeField(Field) + " cannot be copied");
    for (auto [Field, Member] : Members)
      if (Defaulted(R->getMoveConstructor()) && !CanMove(Field, Member))
        refuseDefault(R, R->getMoveConstructor(),
                      "its " + describeField(Field) + " cannot be moved");
    // The same for the assignment operators.
    for (bool IsMove : {false, true}) {
      FunctionDecl *Op =
          IsMove ? R->getMoveAssignment() : R->getCopyAssignment();
      if (!Defaulted(Op))
        continue;
      const FieldDecl *Culprit = ConstField;
      for (auto [Field, Member] : Members)
        if (!Culprit && !(IsMove ? CanMoveAssign(Field, Member)
                                 : CanCopyAssign(Field, Member)))
          Culprit = Field;
      if (Culprit)
        refuseDefault(R, Op,
                      "its " + describeField(Culprit) +
                          (Culprit != ConstField ? " cannot be assigned to"
                           : Culprit->getType()->isReference()
                               ? " is a reference"
                               : " is const"));
    }
    return;
  }

  // Rule of zero: the compiler declares both, each working member by
  // member, provided every member supports it.
  bool Copyable = !RValueRefField, Movable = true;
  for (auto [Field, Member] : Members) {
    Copyable &= CanCopy(Field, Member);
    Movable &= CanMove(Field, Member);
  }
  QualType Self = R->getType();
  if (Copyable)
    R->setCopyConstructor(createImplicitMember(
        R, FunctionDecl::FunctionKind::Constructor, R->getName(),
        Ctx.getReferenceType(Self.withConst()), Ctx.getVoidType()));
  if (Movable)
    R->setMoveConstructor(createImplicitMember(
        R, FunctionDecl::FunctionKind::Constructor, R->getName(),
        Ctx.getReferenceType(Self, /*IsRValue=*/true), Ctx.getVoidType()));

  bool CopyAssignable = !ConstField, MoveAssignable = !ConstField;
  for (auto [Field, Member] : Members) {
    CopyAssignable &= CanCopyAssign(Field, Member);
    MoveAssignable &= CanMoveAssign(Field, Member);
  }
  QualType SelfRef = Ctx.getReferenceType(Self);
  if (CopyAssignable)
    R->setCopyAssignment(createImplicitMember(
        R, FunctionDecl::FunctionKind::Function, "operator=",
        Ctx.getReferenceType(Self.withConst()), SelfRef));
  if (MoveAssignable)
    R->setMoveAssignment(createImplicitMember(
        R, FunctionDecl::FunctionKind::Function, "operator=",
        Ctx.getReferenceType(Self, /*IsRValue=*/true), SelfRef));
}

// A union does not know which member it holds, so the compiler can do
// one thing with it: copy its bytes. That is right as long as every
// member can be copied that way and needs nothing done when it dies.
// With any other member the union has to say itself what copying and
// destroying mean, and has only the operations it declares.
void Sema::declareUnionSpecialMembers(RecordDecl *R) {
  const FieldDecl *NeedsCare = nullptr;
  for (const FieldDecl *F : R->getFields())
    if (const RecordDecl *M = RecordDecl::classOf(F);
        M && !NeedsCare && !M->hasTrivialCopy())
      NeedsCare = F;
  const FieldDecl *ConstField = nullptr;
  for (const FieldDecl *F : R->getFields())
    if (F->getType() && F->getType().isConst() && !ConstField)
      ConstField = F;

  auto Check = [&](FunctionDecl *F) {
    if (!F || !F->isDefaulted() || F->isImplicit())
      return;
    bool IsConst = !F->isConstructor() && ConstField;
    if (const FieldDecl *Culprit = IsConst ? ConstField : NeedsCare)
      refuseDefault(R, F,
                    "its " + describeField(Culprit) +
                        (IsConst ? " is const"
                                 : " cannot be copied as bytes; write what "
                                   "the operation does for the member the "
                                   "union holds"));
  };
  if (R->hasUserSpecialMember()) {
    Check(R->getCopyConstructor());
    Check(R->getMoveConstructor());
    Check(R->getCopyAssignment());
    Check(R->getMoveAssignment());
    return;
  }
  if (NeedsCare)
    return;
  QualType Self = R->getType();
  R->setCopyConstructor(createImplicitMember(
      R, FunctionDecl::FunctionKind::Constructor, R->getName(),
      Ctx.getReferenceType(Self.withConst()), Ctx.getVoidType()));
  R->setMoveConstructor(createImplicitMember(
      R, FunctionDecl::FunctionKind::Constructor, R->getName(),
      Ctx.getReferenceType(Self, /*IsRValue=*/true), Ctx.getVoidType()));
  if (ConstField)
    return;
  QualType SelfRef = Ctx.getReferenceType(Self);
  R->setCopyAssignment(createImplicitMember(
      R, FunctionDecl::FunctionKind::Function, "operator=",
      Ctx.getReferenceType(Self.withConst()), SelfRef));
  R->setMoveAssignment(createImplicitMember(
      R, FunctionDecl::FunctionKind::Function, "operator=",
      Ctx.getReferenceType(Self, /*IsRValue=*/true), SelfRef));
}

void Sema::checkDelegation(FunctionDecl *Ctor) {
  const RecordDecl *R = Ctor->getParent();
  llvm::ArrayRef<MemberInit> Inits = Ctor->getMemberInits();
  const MemberInit &MI = Inits[0];
  // The other constructor initializes every member; nothing else may.
  for (const MemberInit &Other : Inits.drop_front()) {
    error(Other.NameLoc,
          "a constructor that hands the object to another one initializes "
          "nothing itself: '" + MI.Name + "{...}' already gives every "
          "member its value");
    checkStandalone(Other.Args);
  }
  // "T{a, b}", checked as the same expression anywhere else: which
  // constructor runs is chosen the same way.
  auto *List = Ctx.create<InitListExpr>(nullptr, MI.Args,
                                        llvm::SMRange(MI.NameLoc, MI.NameLoc));
  TypedChecker C(*this, typedBody());
  hir::Expr *Whole = C.created(List, R->getType());
  const FunctionDecl *Target = nullptr;
  if (const auto *Made = llvm::dyn_cast_or_null<hir::Construct>(Whole))
    Target = Made->Ctor;
  else if (const auto *Made = llvm::dyn_cast_or_null<hir::List>(Whole))
    Target = Made->Ctor;
  if (Whole && !Target)
    // "T{}" of a class whose members all have defaults.
    error(MI.NameLoc, "'" + MI.Name + "{...}' hands the object to another "
                      "constructor, and this one does not take these "
                      "arguments");
  Whole = C.finish(Target ? Whole : nullptr);
  if (!Whole)
    return;
  checkEarlyReads(Whole, R, nullptr);
  typedBody().Inits.push_back({nullptr, Whole});
  // C++ leaves a circle undiagnosed; the program would recurse forever.
  const FunctionDecl *Self = Ctor->getCanonical();
  const_cast<FunctionDecl *>(Self)->setDelegateTarget(Target->getCanonical());
  const FunctionDecl *Next = Target->getCanonical();
  for (unsigned Steps = 0; Next && Next != Self && Steps != 64; ++Steps)
    Next = Next->getDelegateTarget();
  if (Next == Self) {
    error(MI.NameLoc, "this constructor hands the object to itself, directly "
                      "or through others; it would never finish");
    note(Target->getNameLoc(), "the constructor it hands the object to");
  }
}

// "Box() : Base{1}", "using Base::Base;" for a base made from "template<...>
// struct Base": the name of the template is enough, as in C++.
const FieldDecl *Sema::findBaseByTemplateName(const RecordDecl *R,
                                              const TypeRepr *T) {
  const auto *Named = dyn_cast<NamedTypeRepr>(T);
  if (Named && Named->getQualifier().empty() && !Named->hasTemplateArgs() &&
      !Named->getOuter())
    for (const FieldDecl *F : R->getBaseFields())
      if (const RecordDecl *Base = RecordDecl::classOf(F);
          Base && Base->getTemplate() && Named->getName() == Base->getName())
        return F;
  return nullptr;
}

const FieldDecl *Sema::checkBaseInit(const RecordDecl *R,
                                     const MemberInit &MI) {
  const FieldDecl *BaseField = R->getBaseField();
  if (!BaseField) {
    error(MI.NameLoc,
          "'" + R->getName() + "' has no base class; a member initializer "
          "list names its members, or the class itself, '" + R->getName() +
              "{...}', to hand the object to another constructor");
    return nullptr;
  }
  for (const FieldDecl *F : R->getBaseFields())
    if (!F->getType())
      return nullptr;
  if (const FieldDecl *F = findBaseByTemplateName(R, MI.BaseType))
    return F;
  QualType Written = resolveType(MI.BaseType);
  if (!Written)
    return nullptr;
  for (const FieldDecl *F : R->getBaseFields())
    if (Written.withoutConst() == F->getType())
      return F;
  // A virtual base anywhere below: the whole object makes it (spec §5.7).
  if (const FieldDecl *F = findVirtualBaseField(R, Written->getRecordDecl()))
    return F;
  std::string Bases;
  for (const FieldDecl *F : R->getBaseFields())
    Bases += (Bases.empty() ? "'" : ", '") + toString(F->getType()) + "'";
  error(MI.NameLoc,
        "'" + toString(Written.withoutConst()) + "' is not a base class of '" +
            R->getName() + "', whose bases are " + Bases +
            "; a member initializer list names the members and the bases",
        MI.BaseType->getRange());
  return nullptr;
}

const FieldDecl *Sema::findVirtualBaseField(const RecordDecl *R,
                                           const RecordDecl *V) {
  if (!V || !R->hasVirtualBases())
    return nullptr;
  llvm::SmallVector<const RecordDecl *, 4> Virtual;
  R->getVirtualBases(Virtual);
  if (!llvm::is_contained(Virtual, V))
    return nullptr;
  // Any class below that names it as a virtual base: it is the same one.
  SubobjectGraph G(R);
  for (int N = 0; N != G.size(); ++N)
    for (const FieldDecl *F : G[N].Class->getBaseFields())
      if (F->isVirtualBase() && RecordDecl::classOf(F) == V)
        return F;
  return nullptr;
}

void Sema::checkMemberInits(FunctionDecl *Ctor) {
  if (Ctor->isDelegating()) {
    checkDelegation(Ctor);
    return;
  }
  const RecordDecl *R = Ctor->getParent();
  llvm::ArrayRef<FieldDecl *> Fields = R->getFields();
  llvm::SmallVector<bool, 16> Initialized(Fields.size(), false);
  const FieldDecl *Last = nullptr;
  // The virtual bases are made first, in the order getVirtualBases gives,
  // so the list has them first in that order.
  llvm::SmallVector<const RecordDecl *, 4> Virtual;
  R->getVirtualBases(Virtual);
  llvm::SmallPtrSet<const RecordDecl *, 4> VirtualDone;
  int LastVirtual = -1;

  // One member gets its value from the values written for it.
  auto InitOne = [&](const MemberInit &MI, const FieldDecl *Field,
                     llvm::ArrayRef<Expr *> Args) {
    bool Valid = true;
    // The member of R that it is, or that is the anonymous union it is in.
    const FieldDecl *Whole = Field ? Field->getOutermost() : nullptr;
    if (Field && Field->isVirtualBase()) {
      const RecordDecl *V = RecordDecl::classOf(Field);
      int Rank = llvm::find(Virtual, V) - Virtual.begin();
      if (!VirtualDone.insert(V).second) {
        error(MI.NameLoc, "the virtual base '" + V->getName() +
                              "' is initialized more than once");
        Valid = false;
      } else if (Last || Rank < LastVirtual) {
        error(MI.NameLoc,
              "the virtual base '" + V->getName() + "' is initialized out "
              "of order; the virtual bases are initialized first, before the "
              "other bases and the members, in the order they are met "
              "going through the bases left to right, so it comes " +
                  (Last ? "before " + describeField(Last)
                        : std::string("earlier")) +
                  " in the list");
      } else {
        LastVirtual = Rank;
      }
      if (Field->getParent() == R)
        Initialized[Field->getIndex()] = true;
    } else if (Field && Field->isBase() &&
               llvm::is_contained(Virtual, RecordDecl::classOf(Field))) {
      // [class.base.init]/3
      std::string Name = RecordDecl::classOf(Field)->getName().str();
      error(MI.NameLoc, "'" + Name + "' is both a base of '" + R->getName() +
                            "' and a virtual base of one of its bases, and "
                            "this could mean either");
      Initialized[Field->getIndex()] = true;
      VirtualDone.insert(RecordDecl::classOf(Field));
      Valid = false;
    } else if (!Field) {
      error(MI.NameLoc, R->findStaticVar(MI.Name)
                            ? "'" + MI.Name +
                                  "' is static: it is no part of the object "
                                  "that a constructor creates, and gets its "
                                  "value where it is "
                                  "declared"
                            : "'" + R->getName() + "' has no data member '" +
                                  MI.Name + "'");
      Valid = false;
    } else if (Whole != Field && Last && Whole == Last->getOutermost() &&
               Field != Last) {
      error(MI.NameLoc, "a union holds one member at a time: '" + MI.Name +
                            "' cannot be initialized as well as '" +
                            Last->getName() + "'");
      Valid = false;
    } else if (Whole->getParent() == R && Initialized[Whole->getIndex()]) {
      error(MI.NameLoc,
            describeField(Field) + " is initialized more than once");
      Valid = false;
    } else if (R->isUnion() && Last) {
      error(MI.NameLoc,
            "a union holds one member at a time: '" + MI.Name +
                "' cannot be initialized as well as '" + Last->getName() +
                "'");
      Valid = false;
    } else {
      Initialized[Whole->getIndex()] = true;
      // Members are always initialized in the order they are declared, so
      // a list in another order would only mislead (spec §5.2).
      if (Last && Whole->getIndex() < Last->getOutermost()->getIndex()) {
        if (Field->isBase() && Last->isBase())
          error(MI.NameLoc, "the " + describeField(Field) +
                                " is initialized out of "
                                "order; bases are initialized in the order '" +
                                R->getName() +
                                "' names them, and it is named before the " +
                                describeField(Last));
        else if (Field->isBase())
          error(MI.NameLoc,
                "the " + describeField(Field) + " is initialized out of "
                "order; it is initialized first, before every member, so "
                "it comes first in the list");
        else
          error(MI.NameLoc,
                "member '" + MI.Name + "' is initialized out of order; "
                "members are initialized in the order they are declared, and "
                "'" + MI.Name + "' is declared before '" + Last->getName() +
                    "'");
      } else {
        Last = Field;
      }
    }

    if (!Valid || !Field->getType()) {
      checkStandalone(Args);
      return;
    }
    hir::Expr *Value;
    if (Field->getType()->isReference()) {
      // "r{x}" binds a reference member to x.
      Value = checkReferenceMemberInit(Field, MI, Args);
    } else {
      // "m{a, b}" initializes the member the way "T m{a, b};" initializes a
      // variable, and is checked as the same expression: T{a, b}.
      auto *List = Ctx.create<InitListExpr>(
          nullptr, Args, llvm::SMRange(MI.NameLoc, MI.NameLoc));
      // The base is only part of the object: it may be abstract.
      llvm::SaveAndRestore<const InitListExpr *> Base(
          BaseInit, Field->isBase() ? List : nullptr);
      Value = buildTyped(List, FullExprUse::Object,
                         Field->getType().withoutConst());
    }
    if (!Value)
      return;
    checkEarlyReads(Value, R, Field);
    typedBody().Inits.push_back(
        {Whole, TypedChecker(*this, typedBody()).inUnions(Field, Value, R)});
  };

  for (const MemberInit &MI : Ctor->getMemberInits()) {
    if (MI.IsDelegation) {
      error(MI.NameLoc, "'" + MI.Name + "{...}' hands the object to another "
                        "constructor, so it is the whole member initializer "
                        "list; it comes first and alone");
      checkStandalone(MI.Args);
      continue;
    }
    // "Tri() : Shape{3}" with Shape from another module, which the parser
    // did not know as a type: the name of the base is a name of the
    // classes derived from it, as in C++, unless a member hides it.
    const FieldDecl *NamedBase = nullptr;
    for (const FieldDecl *F : R->getBaseFields())
      if (const RecordDecl *B = RecordDecl::classOf(F);
          B && B->getName() == MI.Name)
        NamedBase = F;
    for (const RecordDecl *V : Virtual)
      if (!NamedBase && V->getName() == MI.Name)
        NamedBase = findVirtualBaseField(R, V);
    if (!MI.BaseType && !MI.IsExpansion && NamedBase &&
        !R->findField(MI.Name) && !R->findFieldPack(MI.Name)) {
      InitOne(MI, NamedBase, MI.Args);
      continue;
    }
    if (MI.BaseType) {
      auto GiveUp = [&] {
        for (const FieldDecl *B : R->getBaseFields())
          Initialized[B->getIndex()] = true; // not also "not initialized"
      };
      if (MI.IsExpansion) {
        // "Ts{vs}...": each base gets its value from the values with every
        // pack in them standing for the same element as in its type.
        llvm::SmallVector<const PackDecl *, 2> Packs;
        unsigned Size = 0;
        if (!collectPacks(MI.Packs, MI.Candidates, MI.EllipsisLoc, Packs,
                          Size)) {
          GiveUp();
          continue;
        }
        if (Packs.empty()) {
          error(MI.EllipsisLoc, "'...' expands a pack, and neither the base "
                                "class nor its values name one");
          GiveUp();
          continue;
        }
        llvm::ArrayRef<const PackDecl *> Kept =
            Ctx.copyArray<const PackDecl *>(Packs);
        for (unsigned K = 0; K != Size; ++K) {
          size_t Outer = PackIndices.size();
          for (const PackDecl *Pack : Kept)
            PackIndices.push_back({Pack, K});
          const FieldDecl *BaseField = checkBaseInit(R, MI);
          PackIndices.resize(Outer);
          if (!BaseField) {
            GiveUp();
            break;
          }
          llvm::SmallVector<Expr *, 2> Args;
          for (Expr *Arg : MI.Args)
            Args.push_back(Ctx.create<PackElementExpr>(Arg, Kept, K));
          InitOne(MI, BaseField, Ctx.copyArray<Expr *>(Args));
        }
        continue;
      }
      const FieldDecl *BaseField = checkBaseInit(R, MI);
      if (!BaseField) {
        checkStandalone(MI.Args);
        GiveUp();
        continue;
      }
      InitOne(MI, BaseField, MI.Args);
      continue;
    }
    const PackDecl *Pack = R->findFieldPack(MI.Name);
    if (!Pack && !MI.IsExpansion) {
      InitOne(MI, R->findField(MI.Name), MI.Args);
      continue;
    }
    // "elems{vs}...": each member the pack 'elems' became gets its value
    // from the values with every pack in them standing for the same
    // element.
    // After an error the members count as given a value, so that the
    // constructor is not also said to leave them without one.
    if (!Pack) {
      error(MI.EllipsisLoc,
            "'...' follows the initializer of '" + MI.Name +
                "', which is not a member pack");
      if (const FieldDecl *Field = R->findField(MI.Name))
        Initialized[Field->getOutermost()->getIndex()] = true;
      continue;
    }
    if (!MI.IsExpansion) {
      error(MI.NameLoc,
            "'" + MI.Name + "' is a member pack; its elements are initialized "
            "together, with '" + MI.Name + "{...}...'");
      for (const Decl *Element : Pack->getElements())
        Initialized[cast<FieldDecl>(Element)->getIndex()] = true;
      continue;
    }
    llvm::SmallVector<const PackDecl *, 2> Packs = {Pack};
    unsigned Size = Pack->getElements().size();
    if (!collectPacks(MI.Packs, MI.Candidates, MI.EllipsisLoc, Packs, Size))
      continue;
    llvm::ArrayRef<const PackDecl *> Kept =
        Ctx.copyArray<const PackDecl *>(Packs);
    for (unsigned K = 0; K != Size; ++K) {
      llvm::SmallVector<Expr *, 2> Args;
      for (Expr *Arg : MI.Args)
        Args.push_back(Ctx.create<PackElementExpr>(Arg, Kept, K));
      InitOne(MI, cast<FieldDecl>(Pack->getElements()[K]),
              Ctx.copyArray<Expr *>(Args));
    }
  }

  // A union: a constructor that initializes no member and has no member
  // with a default value makes one that holds no member, as in C++
  // ([class.union]/2); the next member made, by std::construct_at or by
  // assignment, is the one it holds.
  if (R->isUnion())
    return;

  // Every virtual base is made by the constructor of the whole object; an
  // abstract class has no whole objects, so it need not say how.
  for (const RecordDecl *V : Virtual) {
    if (VirtualDone.count(V))
      continue;
    if (const FunctionDecl *Blocked = findBlockedVirtualDefault(R, V);
        Blocked && !R->isAbstract()) {
      error(Ctor->getNameLoc(),
            "this constructor does not initialize the virtual base '" +
                V->getName() + "', and its default constructor is " +
                getSpelling(Blocked->getAccess()));
      note(Blocked->getNameLoc(), "it is declared here");
      continue;
    }
    if (isDefaultConstructible(V)) {
      markDefaultInitUsed(V, Ctor->getNameLoc());
      continue;
    }
    if (R->isAbstract())
      continue;
    error(Ctor->getNameLoc(),
          "this constructor does not initialize the virtual base '" +
              V->getName() + "', and " +
              (V->hasConstructors()
                   ? "it " + lacksDefault(V)
                   : "its member '" +
                         findUninitializedField(V)->getName().str() +
                         "' has no default value") +
              "; the whole object makes its virtual bases, so add '" +
              V->getName() + "{...}' to its member initializer list");
    note(V->getNameLoc(), "'" + V->getName() + "' is declared here");
  }

  // The members it leaves out get their default values, computed for
  // this constructor.
  useMemberDefaults(R, Ctor->getNameLoc(), /*Fresh=*/true, Ctor, Initialized);
  // Every member must end up with a value (spec §3.2).
  for (const FieldDecl *F : Fields) {
    if (F->isVirtualBase())
      continue;
    if (Initialized[F->getIndex()] || F->getDefaultInit() || !F->getType())
      continue;
    // An anonymous union then holds no member, as an object of a union with
    // a constructor may.
    if (F->getAnonymousUnion())
      continue;
    if (const FunctionDecl *Blocked = findBlockedDefault(F)) {
      error(Ctor->getNameLoc(), "this constructor does not initialize the " +
                                    describeField(F) +
                                    ", and the default constructor of '" +
                                    Blocked->getParent()->getName() + "' is " +
                                    getSpelling(Blocked->getAccess()));
      note(Blocked->getNameLoc(), "it is declared here");
      continue;
    }
    if (const RecordDecl *M = RecordDecl::classOf(F);
        M && isDefaultConstructible(M)) {
      markDefaultInitUsed(M, Ctor->getNameLoc());
      continue;
    }
    if (F->isBase()) {
      const RecordDecl *B = F->getType()->getRecordDecl();
      std::string Why =
          B->hasConstructors()
              ? "it " + lacksDefault(B)
              : "its member '" + findUninitializedField(B)->getName().str() +
                    "' has no default value";
      error(Ctor->getNameLoc(),
            "this constructor does not initialize the " + describeField(F) +
                ", and " + Why + "; add '" + B->getName() +
                "{...}' to its member initializer list");
      note(F->getNameLoc(), "the base class is named here");
      continue;
    }
    // Its class has constructors, and two of them fit no arguments.
    const RecordDecl *M = RecordDecl::classOf(F);
    std::string Why = M && M->hasAmbiguousDefault()
                          ? ", and '" + M->getName().str() + "' " +
                                lacksDefault(M)
                          : std::string();
    error(Ctor->getNameLoc(),
          "this constructor does not initialize member '" + F->getName() +
              "'" + Why + "; add '" + F->getName() +
              (F->isPack() ? "{...}...' to its member initializer list"
                           : "{...}' to its member initializer list, or give "
                             "the member a default value"));
    note(F->getNameLoc(), "member '" + F->getName() + "' is declared here");
  }
}

hir::Expr *Sema::checkReferenceMemberInit(const FieldDecl *Field,
                                          const MemberInit &MI,
                                          llvm::ArrayRef<Expr *> Args) {
  if (Args.size() != 1) {
    error(MI.NameLoc, "member '" + Field->getName() +
                          "' is a reference; it is bound to one object, as in '" +
                          Field->getName() + "{x}'");
    checkStandalone(Args);
    return nullptr;
  }
  hir::Expr *Init = buildTyped(Args[0], FullExprUse::Value, Field->getType());
  return Init && checkBoundMember(Field, Init) ? Init : nullptr;
}

/// A temporary that lives as long as what is made from E, or null.
static const hir::Temp *firstKept(const hir::Expr *E) {
  const hir::Temp *First = nullptr;
  hir::forEachKept(E, [&](const hir::Temp *T) { First = First ? First : T; });
  return First;
}

bool Sema::checkBoundMember(const FieldDecl *Field, const hir::Expr *Init) {
  // The temporary would be destroyed at the end of the constructor's
  // initializer, before anyone can use the object ([class.base.init]/8).
  const hir::Temp *Temp = firstKept(Init);
  if (!Temp)
    return true;
  llvm::SMLoc Loc = Temp->loc();
  llvm::SMRange Range = Temp->range();
  error(Loc,
        "reference member '" + Field->getName() +
            "' would be bound to a temporary value, which is destroyed "
            "before the object can be used; make the member an object, or "
            "bind it to one that lives longer",
        Range);
  return false;
}

const FieldDecl *Sema::findUnboundReference(const RecordDecl *R) const {
  if (R->hasConstructors() || R->isUnion())
    return nullptr;
  for (const FieldDecl *F : R->getFields()) {
    if (F->getDefaultInit() || !F->getType())
      continue;
    if (F->getType()->isReference())
      return F;
    // Not std::array<T, 0>, which holds no T.
    if (const RecordDecl *M = RecordDecl::classOf(F);
        M && !(F->getType()->isArray() && F->getType()->getArraySize() == 0))
      if (const FieldDecl *Inner = findUnboundReference(M))
        return Inner;
  }
  return nullptr;
}

const FieldDecl *Sema::findConstField(const RecordDecl *R) const {
  for (const FieldDecl *F : R->getFields()) {
    if (!F->getType())
      continue;
    if (F->getType().isConst() || F->getType()->isReference())
      return F;
    if (const RecordDecl *M = RecordDecl::classOf(F))
      if (const FieldDecl *Inner = findConstField(M))
        return Inner;
  }
  return nullptr;
}

static const char OnlyDefaulted[] =
    "only a constructor, a destructor, an assignment operator, 'operator==' "
    "and 'operator<=>' can be '= default'";

bool Sema::resolveSignature(FunctionDecl *F) {
  llvm::SaveAndRestore<const Decl *> Types(Resolving, F);
  // "auto f() -> T" arrives here with T as its return type. A lone "auto",
  // "auto&" or "const auto&" means the body says what it is.
  // A constructor or destructor has no return type; it behaves as void.
  const TypeRepr *RetRepr = F->getReturnTypeRepr();
  bool Deduced = findPlaceholder(RetRepr) != nullptr;
  // "auto f() = delete;": nothing returns from it.
  if (Deduced && F->isDeleted()) {
    Deduced = false;
    RetRepr = nullptr;
  }
  if (Deduced && F->isDefaulted() && !F->isDefaultedComparison()) {
    error(F->getNameLoc(),
          F->getName() == "operator="
              ? llvm::Twine("a defaulted assignment operator is declared as "
                            "'") +
                    F->getParent()->getName() + "& operator=(...)'"
              : llvm::Twine(OnlyDefaulted));
    return false;
  }
  if (Deduced) {
    std::string Name = "'" + F->getName().str() + "'";
    llvm::SMLoc Loc = RetRepr->getRange().Start;
    // What other modules see of a function is its declaration; a return
    // type that comes out of the body would make the body part of it.
    // A template is compiled by its users anyway. A specialization in the
    // root module (formatter<Point> in a program) is exported only
    // because its template is, and nothing imports the root module, so
    // the reason does not hold for it.
    const RecordDecl *Parent = F->getParent();
    bool RootSpecialization = Parent && Parent->isSpecialization() &&
                              Parent->getModule() &&
                              Parent->getModule()->isRoot();
    // That of a defaulted '<=>' comes from the members, which they see.
    bool Exported = !F->isInstantiated() && !RootSpecialization &&
                    !F->isDefaultedComparison() &&
                    (Parent ? Parent->isExported() : F->isExported());
    if (Exported) {
      error(Loc, Name + " is exported, so its return type is written out: "
                 "other modules see only its declaration, and a type worked "
                 "out from the body would make a change to the body a change "
                 "to the interface");
      return false;
    }
    if (!F->getQualifier().empty() || (F->isMethod() && !F->getBody())) {
      error(Loc, "a member function whose return type is worked out from "
                 "its body is defined inside its class");
      return false;
    }
    if (F->isExternC() || !F->getBody()) {
      error(Loc, Name + " has no body to work out its return type from");
      return false;
    }
    F->setReturnDeduced();
    if (!F->isInstantiated())
      F->setBodyFile(CurFile);
  }

  // A constexpr function may be run while compiling, and so may one that
  // is "= default", which C++ makes constexpr where it can be.
  if ((F->isConstexpr() || F->isDefaulted()) && !F->isInstantiated() &&
      F->getBody())
    F->setBodyFile(CurFile);

  // The parameters. A return type written behind them, "auto f(T a) ->
  // decltype(a + 1)", can name them, and in a member function the other
  // members and 'this', as in C++; so they come first then.
  auto ResolveParams = [&] {
    bool Valid = true;
    // "f(int32_t a, decltype(a) b)": the ones in front are in scope.
    Scope Earlier(CurScope);
    for (ParamDecl *P : F->getParams()) {
      // One of the parameters "Ts... args" stands for: the packs in its
      // type mean their element of that number.
      llvm::SmallVector<const PackDecl *, 2> Packs;
      if (P->getPackIndex() >= 0)
        for (llvm::StringRef Name : P->getPacks())
          if (const PackDecl *Pack = findPack(Name))
            Packs.push_back(Pack);
      size_t Outer = PackIndices.size();
      for (const PackDecl *Pack : Packs)
        PackIndices.push_back({Pack, unsigned(P->getPackIndex())});
      QualType PT = resolveType(P->getTypeRepr());
      PackIndices.resize(Outer);
      if (PT && PT->isVoid()) {
        if (P->getName().empty() && F->getParams().size() == 1 &&
            !P->getTypeRepr()->isConst() && !F->isInstantiated())
          error(P->getLoc(), "a function without parameters is written with "
                             "'()', not '(void)'");
        else
          error(P->getLoc(), "a parameter cannot have type 'void'");
        PT = {};
      }
      P->setType(PT);
      if (!P->getName().empty() && P->getPackIndex() < 0)
        CurScope->Names[P->getName()] = P;
      Valid &= !PT.isNull();
    }
    return Valid;
  };
  bool Trailing = RetRepr && !Deduced &&
                  RetRepr->getRange().Start.getPointer() >
                      F->getNameLoc().getPointer();
  bool Valid = true;
  if (Trailing)
    Valid = ResolveParams();

  QualType Ret = Ctx.getVoidType();
  if (Deduced) {
    Ret = resolveType(RetRepr, /*AllowAuto=*/true);
  } else if (Trailing) {
    Scope Params(CurScope);
    for (ParamDecl *P : F->getParams())
      if (!P->getName().empty() && P->getPackIndex() < 0)
        CurScope->Names[P->getName()] = P;
    for (const ParamDecl *Pack : F->getPackPatterns())
      if (!Pack->getName().empty())
        CurScope->Names[Pack->getName()] = packOfParams(F, Pack);
    llvm::SaveAndRestore<FunctionDecl *> In(CurFunction, F);
    llvm::SaveAndRestore<CodeRecord *> NoBody(Body, nullptr);
    llvm::SaveAndRestore<const FunctionDecl *> Sig(SignatureOf, F);
    Ret = resolveType(RetRepr);
  } else if (RetRepr) {
    // "Kind Token::next()": the return type is read before the class is
    // named, so Kind is not Token::Kind there, as in C++.
    llvm::SaveAndRestore Before(BeforeClassName, !F->getQualifier().empty());
    Ret = resolveType(RetRepr);
  }
  Valid &= !Ret.isNull();
  if (!Trailing)
    Valid &= ResolveParams();

  // Passing a class by value across the C boundary needs the platform's C
  // calling convention for structs, which is a project of its own.
  if (F->isExternC() && Valid) {
    bool UsesRecord = Ret->isRecord();
    for (const ParamDecl *P : F->getParams())
      UsesRecord |= P->getType()->isRecord();
    if (UsesRecord) {
      error(F->getLoc(), "passing or returning a class by value in an "
                         "extern \"C\" function is not implemented yet; pass "
                         "a pointer");
      Valid = false;
    }
  }
  if (!Valid)
    return false;
  if (F->isNoreturn() && !Ret->isVoid()) {
    error(F->getNameLoc(), "'" + F->getName() + "' is marked '[[noreturn]]', "
                           "so it returns nothing: its type is 'void'");
    return false;
  }
  if (F->isNodiscard() && Ret->isVoid() && !F->isConstructor()) {
    error(F->getNameLoc(), "'" + F->getName() + "' is marked "
                           "'[[nodiscard]]' and returns nothing");
    return false;
  }

  // The members of a closure are const where its object is: with "this
  // const auto& self", as in any other member function that is const.
  if (F->isExplicitObject() && F->isInClosure()) {
    QualType Self = F->getParams()[0]->getType();
    F->setConst(Self.getNonReferenceType().isConst());
    const RecordDecl *Closure = F->getParent();
    QualType Class = Self.getNonReferenceType();
    if (!Closure->getFields().empty() &&
        !(Class->isRecord() && Class->getRecordDecl()->derivesFrom(Closure))) {
      error(F->getParams()[0]->getLoc(),
            "this lambda captures something, so its explicit object "
            "parameter is the lambda itself, as in 'this auto& self', not "
            "a '" + toString(Class.withoutConst()) + "'");
      return false;
    }
  }

  F->setReturnType(Ret);
  return true;
}

bool Sema::haveSameParams(const FunctionDecl *A, const FunctionDecl *B) {
  if (A->getParams().size() != B->getParams().size() ||
      A->isExplicitObject() != B->isExplicitObject() ||
      A->isVariadic() != B->isVariadic() || A->isConst() != B->isConst() ||
      A->getRefQualifier() != B->getRefQualifier())
    return false;
  // "f(int32_t)" and "f(const int32_t)" are the same function: the const
  // only concerns the function's own copy of the argument.
  for (size_t I = 0; I != A->getParams().size(); ++I)
    if (A->getParams()[I]->getType().withoutConst() !=
        B->getParams()[I]->getType().withoutConst())
      return false;
  return true;
}

/// The classes a covariant return converts between: "Circle*" and
/// "Shape*" give Circle and Shape. Null if the types are not pointers or
/// references to classes of the same kind.
static std::pair<const RecordDecl *, const RecordDecl *>
returnClasses(QualType Over, QualType Base, bool &ConstOk) {
  QualType O, B;
  if (Over->isPointer() && Base->isPointer()) {
    O = Over->getPointee();
    B = Base->getPointee();
  } else if (Over->isReference() && Base->isReference() &&
             Over->isRValueReference() == Base->isRValueReference()) {
    O = Over->getReferent();
    B = Base->getReferent();
  } else {
    return {};
  }
  ConstOk = B.isConst() || !O.isConst();
  if (!O->isRecord() || !B->isRecord())
    return {};
  return {O->getRecordDecl(), B->getRecordDecl()};
}

bool Sema::isCovariantReturn(QualType Over, QualType Base, llvm::SMLoc Loc) {
  if (!Over || !Base)
    return false;
  if (Over == Base)
    return true;
  // The pointer it returns may promise more constness, never less, and
  // points to a class with one of the other in it: a call through the
  // base gets the address of that one (spec §5.7).
  bool ConstOk = false;
  auto [O, B] = returnClasses(Over, Base, ConstOk);
  if (!O || !ConstOk || !O->derivesFrom(B))
    return false;
  if (O->isAmbiguousBase(B)) {
    error(Loc, "'" + O->getName() + "' has more than one '" + B->getName() +
                   "' in it, so a '" + toString(Over) +
                   "' does not say which '" + toString(Base) +
                   "' to return through the base");
    return true; // reported
  }
  return true;
}

bool Sema::requireConcrete(const RecordDecl *R, llvm::SMLoc Loc,
                           llvm::SMRange Range) {
  const FunctionDecl *Pure = R ? R->getPureFunction() : nullptr;
  if (!Pure)
    return true;
  error(Loc,
        "cannot create an object of '" + R->getQualifiedName() +
            "', which is abstract: its virtual function '" + Pure->getName() +
            "' is pure ('= 0'), and only a class derived from it that "
            "overrides it has objects",
        Range);
  note(Pure->getNameLoc(), "'" + Pure->getName() + "' is declared here");
  return false;
}

void Sema::checkBases(const RecordDecl *R) {
  llvm::ArrayRef<FieldDecl *> Bases = R->getBaseFields();
  for (size_t I = 0; I != Bases.size(); ++I) {
    const RecordDecl *Base = RecordDecl::classOf(Bases[I]);
    if (!Base)
      continue;
    if (Base->isFinal()) {
      error(Bases[I]->getLoc(),
            "'" + Base->getQualifiedName() + "' is 'final': no class derives "
            "from it",
            Bases[I]->getRange());
      note(Base->getNameLoc(), "'" + Base->getName() + "' is declared here");
    } else if (const FunctionDecl *Dtor = Base->getDestructor();
               Dtor && Dtor->isFinal()) {
      error(Bases[I]->getLoc(),
            "the destructor of '" + Base->getQualifiedName() +
                "' is 'final', "
                "and every class overrides that of its base: no class derives "
                "from it",
            Bases[I]->getRange());
      note(Dtor->getNameLoc(), "it is declared here");
    }
    // "struct D : A, A": which one would 'A' mean? C++ rejects it too.
    bool Twice = false;
    for (size_t J = 0; J != Bases.size(); ++J)
      Twice |= J != I && RecordDecl::classOf(Bases[J]) == Base;
    for (size_t J = 0; J != I; ++J)
      if (RecordDecl::classOf(Bases[J]) == Base) {
        error(Bases[I]->getLoc(),
              "'" + Base->getQualifiedName() + "' is named twice as a base "
              "of '" + R->getName() + "'",
              Bases[I]->getRange());
        break;
      }
    // "struct D : B, A" with A also inside B: the direct A can never be
    // named or converted to. Allowed, as in C++; clang warns too.
    if (!Twice && !Bases[I]->isVirtualBase() && R->isAmbiguousBase(Base))
      warning(Bases[I]->getLoc(),
                    "the base '" + Base->getQualifiedName() + "' of '" +
                        R->getName() + "' cannot be reached: '" +
                        R->getName() + "' has more than one '" +
                        Base->getName() + "', so naming it or converting "
                        "to it is ambiguous",
                    Bases[I]->getRange());
  }
}

/// The base members of the classes between R and the base at node N, for
/// a message: "B" or "B::A".
static std::string describeSubobject(const SubobjectGraph &G, int N) {
  llvm::SmallVector<const FieldDecl *, 4> Path;
  G.pathTo(N, Path);
  std::string Out = G.getClass()->getName().str();
  for (const FieldDecl *F : Path)
    Out += " -> " + RecordDecl::classOf(F)->getName().str();
  return Out;
}

void Sema::buildVTable(RecordDecl *R) {
  if (R->isVTableBuilt())
    return;
  R->setVTableBuilt();
  // The layout depends on the table: whether there is a pointer to one.
  llvm::scope_exit Done([R] { R->setLayoutFinal(); });
  checkBases(R);
  if (R->isUnion()) {
    for (FunctionDecl *M : R->getMethods())
      if (M->isVirtualWritten())
        error(M->getNameLoc(), "a union cannot have virtual functions: it "
                               "has no base and no class derives from it");
    return;
  }

  // The table of the primary base is the start of this one. The tables of
  // the other bases stay theirs, each with the functions that override
  // theirs here (getTableSlots).
  const RecordDecl *Primary = R->getPrimaryBase();
  llvm::SmallVector<const FunctionDecl *, 8> Slots, Owners;
  if (Primary) {
    Slots.assign(Primary->getVTable().begin(), Primary->getVTable().end());
    Owners.assign(Primary->getVTableOwners().begin(),
                  Primary->getVTableOwners().end());
  }
  bool PrimaryPolymorphic = !Slots.empty();
  SubobjectGraph Graph(R);
  // What a function here can override: every virtual function of every
  // base, at any depth.
  llvm::SmallVector<const FunctionDecl *, 16> Candidates;
  bool AnyBasePolymorphic = false;
  for (int N = 1; N != Graph.size(); ++N) {
    AnyBasePolymorphic |= Graph[N].Class->isPolymorphic();
    for (const FunctionDecl *F : Graph[N].Class->getMethods())
      if (F->isVirtual() && !llvm::is_contained(Candidates, F))
        Candidates.push_back(F);
  }

  llvm::SmallVector<FunctionDecl *, 4> New;
  for (FunctionDecl *M : R->getMethods()) {
    if (!M->getReturnType() || M->isStatic())
      continue;
    if (M->isExplicitObject()) {
      // It would be the overrider, and there is no 'this' for it to be
      // chosen by ([class.virtual]/2).
      for (const FunctionDecl *C : Candidates)
        if (haveSameName(C, M) && clashesWithObjectParam(M, C)) {
          error(M->getNameLoc(),
                "'" + M->getName() + "' has an explicit object parameter, so "
                "it cannot override '" + C->getParent()->getQualifiedName() +
                    "::" + C->getName() + "'");
          note(C->getNameLoc(), "the virtual function is declared here");
          M->setReturnType({});
          break;
        }
      continue;
    }
    llvm::SmallVector<const FunctionDecl *, 2> Matches;
    for (const FunctionDecl *C : Candidates)
      if (!C->isDestructor() && haveSameName(C, M) && haveSameParams(C, M))
        Matches.push_back(C);
    // An override returns what the function it overrides returns, so the
    // type has to be written ([dcl.spec.auto.general]/14).
    if ((!Matches.empty() || M->isVirtualWritten()) &&
        findPlaceholder(M->getReturnTypeRepr())) {
      error(M->getNameLoc(),
            "'" + M->getName() + "' is a virtual function, so its return "
            "type is written out: a function that overrides it has to "
            "return the same");
      M->setReturnType({});
      continue;
    }
    if ((!Matches.empty() || M->isVirtualWritten()) && M->getRequiresClause())
      error(
          M->getRequiresClause()->getLoc(),
          "'" + M->getName() +
              "' is a virtual function, which cannot have a "
              "requires clause: a call through a base class could not check it",
          M->getRequiresClause()->getRange());
    if (!Matches.empty()) {
      bool Keyword = M->isOverrideWritten() || M->isFinal();
      for (const FunctionDecl *Over : Matches) {
        std::string Name = "'" + Over->getParent()->getQualifiedName() +
                           "::" + Over->getName().str() + "'";
        if (Over->isFinal()) {
          error(M->getNameLoc(), "'" + M->getName() + "' would override " +
                                     Name + ", which is 'final'");
          note(Over->getNameLoc(), Name + " is declared here");
        } else if (!Keyword) {
          // A function that overrides without saying so is the mistake
          // the rule is there for: a change to the base silently makes it
          // a new function, or makes a new function an override.
          error(M->getNameLoc(), "'" + M->getName() + "' overrides " + Name +
                                     "; write 'override' after its "
                                     "parameters to say so (spec §5.7)");
          note(Over->getNameLoc(), Name + " is declared here");
          Keyword = true; // once
        }
        // A call through the base is computed while compiling or not,
        // whichever function it ends up in ([class.virtual]).
        if (M->isConsteval() != Over->isConsteval()) {
          error(M->getNameLoc(),
                "'" + M->getName() + "' overrides " + Name + ", and " +
                    (M->isConsteval() ? "is consteval while that is not"
                                      : "is not consteval while that is") +
                    ": an override is consteval exactly when the function "
                    "it overrides is");
          note(Over->getNameLoc(), Name + " is declared here");
        }
        // Whether a call through the base is an error would depend on the
        // class of the object ([class.virtual]/16).
        if (M->isDeleted() != Over->isDeleted()) {
          error(M->getNameLoc(),
                "'" + M->getName() + "' overrides " + Name + ", and " +
                    (M->isDeleted() ? "is deleted while that is not"
                                    : "is not deleted while that is") +
                    ": a call through the base class cannot tell which of "
                    "them it reaches");
          note(Over->getNameLoc(), Name + " is declared here");
        }
        if (!isCovariantReturn(M->getReturnType(), Over->getReturnType(),
                               M->getNameLoc())) {
          error(M->getNameLoc(),
                "'" + M->getName() + "' returns '" +
                    toString(M->getReturnType()) + "', and " + Name +
                    ", which it overrides, returns '" +
                    toString(Over->getReturnType()) + "'; an override "
                    "returns the same type, or a pointer or reference to a "
                    "class derived from the one the other returns");
          note(Over->getNameLoc(), Name + " is declared here");
        }
      }
      M->setVirtual();
      M->setOverridden(Ctx.copyArray<const FunctionDecl *>(Matches));
      // In the slots of the primary base it overrides it is what runs.
      // Its own place is one of them whose callers can take its result as
      // it is; else a new one, which callers through this class use, as
      // they do for a function that only overrides those of other bases.
      std::optional<unsigned> Slot;
      for (unsigned I = 0; I != Slots.size(); ++I)
        if (llvm::is_contained(Matches, Owners[I])) {
          Slots[I] = M;
          if (!kern::returnNeedsAdjustment(M->getReturnType(),
                                     Owners[I]->getReturnType()))
            Slot = I;
        }
      if (Slot)
        M->setVTableIndex(*Slot);
      else
        New.push_back(M);
      continue;
    }
    if (M->isVirtualWritten()) {
      M->setVirtual();
      New.push_back(M);
      continue;
    }
    if (M->isOverrideWritten() || M->isFinal())
      error(M->getNameLoc(),
            "'" + M->getName() + "' is marked '" +
                (M->isOverrideWritten() ? "override" : "final") +
                "', but no base class has a virtual function with its "
                "name and parameters");
    else if (M->isPure())
      error(M->getNameLoc(), "only a virtual function can be pure ('= 0'); "
                             "write 'virtual' in front of it");
  }

  FunctionDecl *Dtor = R->getDestructor();
  bool Polymorphic = AnyBasePolymorphic || !New.empty() ||
                     (Dtor && Dtor->isVirtualWritten());
  auto CheckDtorKeyword = [&] {
    // "virtual ~B() final": no class derives from B.
    if (Dtor && !AnyBasePolymorphic &&
        (Dtor->isOverrideWritten() ||
         (Dtor->isFinal() && !Dtor->isVirtualWritten())))
      error(Dtor->getNameLoc(),
            "the destructor is marked '" +
                llvm::StringRef(Dtor->isOverrideWritten() ? "override"
                                                          : "final") +
                "', but no base class has virtual functions");
  };
  if (!Polymorphic) {
    CheckDtorKeyword();
    return;
  }
  // A class with virtual functions has a virtual destructor, written or
  // not: destroying a Circle through a Shape* destroys the Circle.
  if (!Dtor)
    Dtor = createImplicitDestructor(R);
  Dtor->setVirtual();
  CheckDtorKeyword();
  if (PrimaryPolymorphic) {
    Slots[0] = Dtor;
  } else {
    Slots.insert(Slots.begin(), Dtor);
    Owners.insert(Owners.begin(), Dtor);
  }
  for (FunctionDecl *M : New) {
    M->setVTableIndex(Slots.size());
    Slots.push_back(M);
    Owners.push_back(M);
  }
  R->setVTable(Ctx.copyArray<const FunctionDecl *>(Slots));
  R->setVTableOwners(Ctx.copyArray<const FunctionDecl *>(Owners));

  // What every slot of every table runs. Abstract: a pure function is
  // what some call through a base runs. (Anew: whether R has a pointer to
  // a table of its own is known only now.)
  SubobjectGraph Complete(R);
  llvm::SmallVector<int, 4> VPtrs;
  Complete.vptrNodes(VPtrs);
  llvm::SmallPtrSet<const FunctionDecl *, 8> Reported;
  for (int N : VPtrs) {
    llvm::SmallVector<VTableSlot, 8> Table;
    getTableSlots(Complete, N, Table);
    for (const VTableSlot &S : Table) {
      if (S.Final.Fn->isPure() && !R->getPureFunction())
        R->setPureFunction(S.Final.Fn);
      if (!S.Other.Fn || !Reported.insert(S.Owner).second)
        continue;
      // Two classes override it on two ways down to one base, and
      // neither is derived from the other (spec §5.7).
      error(R->getNameLoc(),
            "'" + R->getName() + "' has no single function for '" +
                S.Owner->getParent()->getName() + "::" + S.Owner->getName() +
                "': '" + S.Final.Fn->getParent()->getName() + "::" +
                S.Final.Fn->getName() + "' (in " +
                describeSubobject(Complete, S.Final.Node) + ") and '" +
                S.Other.Fn->getParent()->getName() + "::" +
                S.Other.Fn->getName() + "' (in " +
                describeSubobject(Complete, S.Other.Node) +
                ") both override it; override it in '" + R->getName() + "'");
    }
  }

  // The table names every function in it: those of a class made from a
  // template are needed as soon as its objects can be. (markUsed leaves
  // the other functions alone.)
  for (const FunctionDecl *F : Slots)
    if (F->getParent() == R)
      markUsed(F);
}

FunctionDecl *Sema::createImplicitDestructor(RecordDecl *R) {
  auto *Dtor = Ctx.create<FunctionDecl>(
      nullptr, R->getName(), R->getNameLoc(), llvm::ArrayRef<ParamDecl *>(),
      Ctx.create<CompoundStmt>(llvm::ArrayRef<Stmt *>(), R->getRange()),
      /*IsExternC=*/false, /*IsVariadic=*/false, R->getRange());
  Dtor->setFunctionKind(FunctionDecl::FunctionKind::Destructor);
  Dtor->setParent(R);
  Dtor->setReturnType(Ctx.getVoidType());
  Dtor->setImplicit();
  Dtor->setAccess(AccessSpecifier::Public);
  // Running it while compiling may come before the class's functions are
  // checked (prepareBody).
  Dtor->setBodyFile(CurFile);
  R->setImplicitDestructor(Dtor);
  return Dtor;
}

bool Sema::haveSameSignature(const FunctionDecl *A, const FunctionDecl *B) {
  return haveSameParams(A, B) && A->getReturnType() == B->getReturnType() &&
         A->isExternC() == B->isExternC();
}

void Sema::collectMethods(const RecordDecl *R, llvm::StringRef Name,
                          llvm::SmallVectorImpl<FunctionDecl *> &Out) {
  // The nearest class that declares the name; its overloads hide those of
  // the bases. Assignment is not taken from a base (findDeclaringClass).
  const RecordDecl *C = Name == "operator=" ? R : declaringClass(R, Name);
  if (C && declaresMember(C, Name))
    memberOverloads(C, Name, &Out, nullptr);
}

namespace {
/// The text of Range, one space between tokens, with each template
/// parameter of T written as its position: two declarations of a template
/// are the same in C++ when their tokens are, whatever the parameters are
/// called ([temp.over.link]).
std::string templateText(llvm::SMRange Range, const TemplateDecl *T) {
  llvm::StringRef Text(Range.Start.getPointer(),
                       Range.End.getPointer() - Range.Start.getPointer());
  std::string Out;
  auto IsIdent = [](char C) {
    return llvm::isAlnum(C) || C == '_';
  };
  for (size_t I = 0; I < Text.size();) {
    char C = Text[I];
    if (llvm::isSpace(C)) {
      ++I;
      continue;
    }
    if (!Out.empty())
      Out += ' ';
    if (!IsIdent(C)) {
      Out += C;
      ++I;
      continue;
    }
    size_t End = I;
    while (End < Text.size() && IsIdent(Text[End]))
      ++End;
    llvm::StringRef Word = Text.slice(I, End);
    std::string Written = Word.str();
    for (size_t K = 0; K != T->getParams().size(); ++K)
      if (T->getParams()[K].Name == Word)
        Written = "#" + std::to_string(K);
    Out += Written;
    I = End;
  }
  return Out;
}

/// Whether member function templates A and B are declared the same way:
/// template parameters, function parameters, const, ref-qualifier and
/// requires-clause. A derived class's hides the base's then.
bool sameTemplateSignature(const TemplateDecl *A, const TemplateDecl *B) {
  if (A->getParams().size() != B->getParams().size())
    return false;
  for (size_t I = 0; I != A->getParams().size(); ++I) {
    const TemplateParam &P = A->getParams()[I], &Q = B->getParams()[I];
    if (P.IsPack != Q.IsPack || !P.ValueType != !Q.ValueType ||
        (P.ValueType && templateText(P.ValueType->getRange(), A) !=
                            templateText(Q.ValueType->getRange(), B)))
      return false;
  }
  const auto *F = llvm::cast<FunctionDecl>(A->getPattern());
  const auto *G = llvm::cast<FunctionDecl>(B->getPattern());
  if (F->getParams().size() != G->getParams().size() ||
      F->isConst() != G->isConst() ||
      F->getRefQualifier() != G->getRefQualifier())
    return false;
  for (size_t I = 0; I != F->getParams().size(); ++I) {
    const ParamDecl *P = F->getParams()[I], *Q = G->getParams()[I];
    if (P->isPack() != Q->isPack() ||
        templateText(P->getTypeRepr()->getRange(), A) !=
            templateText(Q->getTypeRepr()->getRange(), B))
      return false;
  }
  // A conversion operator is named by the type it converts to.
  if (F->isConversion() &&
      (!G->isConversion() ||
       templateText(F->getReturnTypeRepr()->getRange(), A) !=
           templateText(G->getReturnTypeRepr()->getRange(), B)))
    return false;
  const Expr *RA = A->getRequiresClause(), *RB = B->getRequiresClause();
  if (!RA != !RB)
    return false;
  return !RA ||
         templateText(RA->getRange(), A) == templateText(RB->getRange(), B);
}
} // namespace

bool Sema::haveSameName(const FunctionDecl *A, const FunctionDecl *B) {
  if (!A->isConversion() || !B->isConversion())
    return A->getName() == B->getName();
  return A->getReturnType() && A->getReturnType() == B->getReturnType();
}

void Sema::collectConversions(
    const RecordDecl *R, llvm::SmallVectorImpl<FunctionDecl *> &Out,
    llvm::SmallVectorImpl<TemplateDecl *> *Templates) {
  auto Add = [&](const RecordDecl *C) {
    for (FunctionDecl *M : C->getMethods())
      if (M->isConversion() && !llvm::is_contained(Out, M))
        Out.push_back(M);
    if (Templates)
      for (TemplateDecl *T : C->getMemberTemplates())
        if (cast<FunctionDecl>(T->getPattern())->isConversion() &&
            !llvm::is_contained(*Templates, T))
          Templates->push_back(T);
  };
  if (R->getBaseFields().empty())
    return Add(R);
  SubobjectGraph G(R);
  for (const SubobjectGraph::Node &N : G.nodes())
    Add(N.Class);
  llvm::SmallVector<FunctionDecl *, 4> All(Out.begin(), Out.end());
  llvm::erase_if(Out, [&](const FunctionDecl *M) {
    return llvm::any_of(All, [&](const FunctionDecl *Nearer) {
      return haveSameName(Nearer, M) && Nearer->getParent() != M->getParent() &&
             Nearer->getParent()->derivesFrom(M->getParent());
    });
  });
  if (!Templates)
    return;
  llvm::SmallVector<TemplateDecl *, 2> AllTemplates(Templates->begin(),
                                                    Templates->end());
  llvm::erase_if(*Templates, [&](const TemplateDecl *T) {
    return llvm::any_of(AllTemplates, [&](const TemplateDecl *Nearer) {
      return Nearer->getOuterClass() != T->getOuterClass() &&
             Nearer->getOuterClass()->derivesFrom(T->getOuterClass()) &&
             sameTemplateSignature(Nearer, T);
    });
  });
}

void Sema::memberOverloads(const RecordDecl *C, llvm::StringRef Name,
                           llvm::SmallVectorImpl<FunctionDecl *> *Methods,
                           llvm::SmallVectorImpl<TemplateDecl *> *Templates) {
  size_t OwnBegin = Methods ? Methods->size() : 0;
  if (Methods)
    for (FunctionDecl *M : C->getMethods())
      if (M->getName() == Name)
        Methods->push_back(M);
  size_t OwnEnd = Methods ? Methods->size() : 0;
  size_t OwnTemplatesBegin = Templates ? Templates->size() : 0;
  if (Templates)
    for (TemplateDecl *T : C->getMemberTemplates())
      if (T->getName() == Name)
        Templates->push_back(T);
  size_t OwnTemplatesEnd = Templates ? Templates->size() : 0;
  for (const UsingMember *U : C->getUsings()) {
    if (U->Name != Name || !U->Class)
      continue;
    const RecordDecl *B = declaringClass(U->Class, Name);
    if (!B)
      continue;
    llvm::SmallVector<FunctionDecl *, 4> FromBase;
    llvm::SmallVector<TemplateDecl *, 2> TemplatesFromBase;
    memberOverloads(B, Name, Methods ? &FromBase : nullptr,
                    Templates ? &TemplatesFromBase : nullptr);
    for (FunctionDecl *M : FromBase) {
      // "using A::operator=;" is for what else can be assigned: assigning
      // an A would change that part of the object only.
      if (M == B->getCopyAssignment() || M == B->getMoveAssignment())
        continue;
      // "using A::f; int64_t f(int64_t);": the class's own f hides an f
      // of the base with the same parameters, as it would override it.
      bool Hidden = false;
      for (size_t I = OwnBegin; I != OwnEnd && !Hidden; ++I) {
        const FunctionDecl *Own = (*Methods)[I];
        Hidden = haveSameParams(Own, M) && Own->isConst() == M->isConst() &&
                 Own->getRefQualifier() == M->getRefQualifier();
      }
      if (!Hidden && !llvm::is_contained(*Methods, M))
        Methods->push_back(M);
    }
    for (TemplateDecl *T : TemplatesFromBase) {
      bool Hidden = false;
      for (size_t I = OwnTemplatesBegin; I != OwnTemplatesEnd && !Hidden; ++I)
        Hidden = sameTemplateSignature((*Templates)[I], T);
      if (!Hidden && !llvm::is_contained(*Templates, T))
        Templates->push_back(T);
    }
  }
}

Decl *Sema::firstMemberFunction(const RecordDecl *C, llvm::StringRef Name) {
  if (FunctionDecl *M = C->findMethod(Name))
    return M;
  if (TemplateDecl *T = C->findMemberTemplate(Name))
    return T;
  if (!C->hasUsing(Name))
    return nullptr;
  llvm::SmallVector<FunctionDecl *, 4> Methods;
  llvm::SmallVector<TemplateDecl *, 2> Templates;
  memberOverloads(C, Name, &Methods, &Templates);
  if (!Methods.empty())
    return Methods[0];
  return Templates.empty() ? nullptr : Templates[0];
}

bool Sema::hasMemberFunction(const RecordDecl *C, llvm::StringRef Name) {
  // Every class has one, or a reason why it does not.
  if (Name == "operator=")
    return true;
  llvm::SmallVector<FunctionDecl *, 4> Methods;
  llvm::SmallVector<TemplateDecl *, 2> Templates;
  memberOverloads(C, Name, &Methods, &Templates);
  return !Methods.empty() || !Templates.empty();
}

Sema::MemberAccess Sema::accessViaUsing(const RecordDecl *Naming, const FunctionDecl *F,
                     const RecordDecl *Declaring) {
  // The class lookup stopped at, if it is not F's: F is there through a
  // using-declaration, which gives the name its access in that class.
  if (Naming && F->getParent() && !F->isInClosure()) {
    const RecordDecl *C = declaringClass(Naming, F->getName());
    for (; C && C != F->getParent();) {
      const UsingMember *Via = nullptr;
      for (const UsingMember *U : C->getUsings())
        if (U->Name == F->getName() && U->Class &&
            (U->Class == F->getParent() ||
             U->Class->derivesFrom(F->getParent())))
          Via = U;
      if (!Via)
        break;
      return {C, Via->Access, Via};
    }
  }
  return {Declaring, F->getAccess()};
}

// [basic.start.main]/2, /3: main takes nothing, or the arguments of the
// program; it is not deleted and not overloaded.
bool Sema::checkMainSignature(FunctionDecl *F) {
  if (F->isDeleted()) {
    error(F->getNameLoc(), "'main' cannot be deleted: the program starts "
                           "running there");
    return false;
  }
  // char**, const char**, char* const*, const char* const*.
  auto isArgv = [](QualType T) {
    return T && T->isPointer() && T->getPointee()->isPointer() &&
           T->getPointee()->getPointee()->isBuiltin(BuiltinTypeKind::Char);
  };
  llvm::ArrayRef<ParamDecl *> Ps = F->getParams();
  bool Ok = Ps.empty() ||
            ((Ps.size() == 2 || Ps.size() == 3) &&
             Ps[0]->getType().getType() == Ctx.getInt32Type().getType() &&
             isArgv(Ps[1]->getType()) &&
             (Ps.size() == 2 || isArgv(Ps[2]->getType())));
  if (!Ok) {
    error(F->getNameLoc(),
          "'main' takes no parameters, or the program's arguments: "
          "'int32_t main(int32_t argc, char** argv)', optionally with "
          "the environment after them ('char** envp')");
    return false;
  }
  for (FunctionDecl *Prev : CurModule->Functions.lookup("main"))
    if (Prev != F && !haveSameParams(Prev, F)) {
      error(F->getNameLoc(), "'main' cannot be overloaded: the program has "
                             "one place where it starts");
      note(Prev->getNameLoc(), "the other 'main' is declared here");
      return false;
    }
  return true;
}

void Sema::declareFunction(FunctionDecl *F) {
  if (!resolveSignature(F))
    return;

  if (F->isMain() && F->getReturnType() != Ctx.getInt32Type()) {
    error(F->getLoc(), "'main' must return 'int32_t'");
    F->setReturnType({});
    return;
  }
  if (F->isMain() && F->isConstexpr())
    error(F->getLoc(), llvm::Twine("'main' cannot be ") +
                           (F->isConsteval() ? "consteval" : "constexpr") +
                           ": it is where the program starts running");
  if (F->isMain() && !checkMainSignature(F))
    return;
  // [basic.start.main]/3.4: the C name 'main' is the program's entry.
  if (F->getName() == "main" && F->isExternC()) {
    error(F->getNameLoc(), "'main' cannot be 'extern \"C\"': the program's "
                           "'main' is written without it, and no other "
                           "function with C linkage can take its name");
    return;
  }
  if (!checkOperatorDecl(F, nullptr))
    return;

  auto &Overloads = CurModule->Functions[F->getName()];
  for (FunctionDecl *Prev : Overloads) {
    if (!haveSameParams(Prev, F))
      continue;
    // Same name, same parameters: the same function declared again, as in
    // a prototype followed by its definition.
    if (!haveSameSignature(Prev, F)) {
      if (Prev->getReturnType() != F->getReturnType())
        error(
            F->getNameLoc(),
            "'" + F->getName() +
                "' is declared again with the same "
                "parameters but a different return type; overloads must differ "
                "in their parameters");
      else
        error(F->getNameLoc(),
              "'" + F->getName() + "' is declared " +
                  (F->isExternC() ? "without" : "with") +
                  " 'extern \"C\"' before; every declaration of a C function "
                  "says 'extern \"C\"'");
      note(Prev->getNameLoc(), "previous declaration is here");
      F->setReturnType({});
    } else if (Prev->getBody() && F->getBody()) {
      error(F->getNameLoc(), "redefinition of '" + F->getName() + "'");
      note(Prev->getNameLoc(), "previous definition is here");
      F->setReturnType({});
    } else {
      if (F->isExported() && !Prev->isExported()) {
        error(F->getNameLoc(), "'export' is written on " + describeFirst(F));
        note(Prev->getNameLoc(), "it is declared here");
        Prev->setExported();
      }
      rejectLaterDefaults(F);
      checkRedeclaredDeleted(F, Prev);
      checkRedeclaredConstexpr(F, Prev);
      checkRedeclaredAttributes(F, Prev);
      F->setCanonical(Prev);
      if (F->getBody())
        Prev->setDefinition(F);
    }
    return;
  }

  // A different parameter list: an overload.
  if (!Overloads.empty() && (F->isExternC() || Overloads[0]->isExternC())) {
    error(F->getNameLoc(),
          "'" + F->getName() + "' cannot be overloaded because one of the "
          "declarations is extern \"C\"; a C function is known to the "
          "linker by its name alone");
    note(Overloads[0]->getNameLoc(), "previous declaration is here");
    F->setReturnType({});
    return;
  }
  // A function template of the same name is fine: the name then stands
  // for the template, and a call looks at the functions as well.
  if (Overloads.empty() && !CurModule->FunctionTemplates.count(F->getName())) {
    if (CurModule->Names.count(F->getName())) {
      declare(F); // reports the clash with a class of the same name
      F->setReturnType({});
      return;
    }
    declare(F);
  }
  Overloads.push_back(F);
}

void Sema::declareMethod(RecordDecl *R, FunctionDecl *M) {
  llvm::SaveAndRestore<const RecordDecl *> InClass(CurRecord, R);
  if (!resolveSignature(M))
    return;
  if (M->isFriend()) {
    declareFriend(R, M);
    return;
  }

  if (!checkFunctionMemberName(R, M)) {
    M->setReturnType({});
    return;
  }
  // Member functions with the same name are overloads, as long as a call
  // can tell them apart.
  // M is compared with those whose parameters are known; the others are
  // compared with it later.
  for (FunctionDecl *Prev : R->getMethods()) {
    if (Prev == M)
      continue;
    // "static f()" and "f() const" cannot be told apart by a call on an
    // object, which could be either, so C++ does not allow both.
    auto SameParamTypes = [&] {
      if (Prev->getParams().size() != M->getParams().size() ||
          Prev->isVariadic() != M->isVariadic())
        return false;
      for (size_t I = 0; I != M->getParams().size(); ++I)
        if (Prev->getParams()[I]->getType().withoutConst() !=
            M->getParams()[I]->getType().withoutConst())
          return false;
      return true;
    };
    if (haveSameName(Prev, M) && Prev->getReturnType() &&
        Prev->isStatic() != M->isStatic() && SameParamTypes() &&
        sameConstraint(Prev->getRequiresClause(), M->getRequiresClause())) {
      error(M->getNameLoc(),
            "'" + M->getName() + "' with these parameters is declared both "
            "static and not static; a call on an object could not choose "
            "between them");
      note(Prev->getNameLoc(), "the other declaration is here");
      M->setReturnType({});
      return;
    }
    // "f(this S& self)" and "f()": the same function to every call, unless
    // the objects they take differ ([basic.scope.scope]/3).
    if (haveSameName(Prev, M) && Prev->getReturnType() &&
        Prev->isExplicitObject() != M->isExplicitObject() &&
        clashesWithObjectParam(M->isExplicitObject() ? M : Prev,
                               M->isExplicitObject() ? Prev : M) &&
        sameConstraint(Prev->getRequiresClause(), M->getRequiresClause())) {
      error(M->getNameLoc(),
            "'" + M->getName() + "' with these parameters is declared both "
            "with and without an explicit object parameter; a call could not "
            "choose between them");
      note(Prev->getNameLoc(), "the other declaration is here");
      M->setReturnType({});
      return;
    }
    // "f() &" and "f() const": with the same parameters either all have
    // '&' or '&&' or none do, as in C++, since a call on an rvalue could
    // not choose between "f() &&" and "f() const".
    if (haveSameName(Prev, M) && Prev->getReturnType() &&
        (Prev->getRefQualifier() == FunctionDecl::RefQualifier::None) !=
            (M->getRefQualifier() == FunctionDecl::RefQualifier::None) &&
        Prev->getParams().size() == M->getParams().size() &&
        sameConstraint(Prev->getRequiresClause(), M->getRequiresClause())) {
      bool SameParams = true;
      for (size_t I = 0; I != M->getParams().size(); ++I)
        SameParams &= Prev->getParams()[I]->getType().withoutConst() ==
                      M->getParams()[I]->getType().withoutConst();
      if (SameParams) {
        error(M->getNameLoc(),
              "'" + M->getName() + "' with these parameters is declared both "
              "with and without '&' or '&&' after them; either every one has "
              "one or none does");
        note(Prev->getNameLoc(), "the other declaration is here");
        M->setReturnType({});
        return;
      }
    }
    // Two that require different things of the class are told apart by
    // which requirement holds.
    if (haveSameName(Prev, M) && Prev->getReturnType() &&
        haveSameParams(Prev, M) && Prev->isConst() == M->isConst() &&
        sameConstraint(Prev->getRequiresClause(), M->getRequiresClause())) {
      error(M->getNameLoc(), "'" + R->getName() + "' already has a member "
                             "function '" + M->getName() +
                                 "' with these parameters");
      note(Prev->getNameLoc(), "previous declaration is here");
      M->setReturnType({});
      return;
    }
  }
  checkOperatorDecl(M, R);
}

/// What the language makes of a comparison takes one type.
static const char *comparisonResult(llvm::StringRef Op) {
  return Op == "==" ? "'operator==' must return 'bool', because 'a != b' "
                      "means '!(a == b)'"
                    : "'operator<=>' must return 'std::strong_ordering' or "
                      "'std::partial_ordering', because 'a < b' is worked "
                      "out from it";
}

bool Sema::isComparisonResult(const FunctionDecl *F, QualType T) const {
  llvm::StringRef Op = F->getOperatorSpelling();
  return Op == "==" ? T->isBool() : Op != "<=>" || isOrderingType(T);
}

bool Sema::checkOperatorDecl(FunctionDecl *F, RecordDecl *R, bool IsPattern) {
  auto Fail = [&](const llvm::Twine &Msg) {
    error(F->getNameLoc(), Msg);
    F->setReturnType({});
    return false;
  };
  // Reported by the parser: only these two can be static ([over.oper]/7).
  if (F->isStatic() && F->isOperator() && F->getOperatorSpelling() != "()" &&
      F->getOperatorSpelling() != "[]") {
    F->setReturnType({});
    return false;
  }
  // "a + b" always has its operands: only a call "o(...)" and, since
  // C++23, a subscript "o[i]" can leave arguments out.
  bool Subscript = F->getOperatorSpelling() == "[]";
  if (F->isOperator() && F->getOperatorSpelling() != "()" && !Subscript)
    for (const ParamDecl *P : F->getParams())
      if (P->getDefaultArg())
        return Fail("only 'operator()' and 'operator[]' can have default "
                    "arguments: an operator is always given all its "
                    "operands");
  // These are not called by overload resolution among functions, but by
  // what the language does with an object of the class.
  if (F->isExplicitObject() && !IsPattern &&
      (F->isConversion() || F->getOperatorSpelling() == "->" ||
       F->getOperatorSpelling() == "=")) {
    QualType Object = F->getParams()[0]->getType();
    if (!Object->isReference() || Object->getReferent().getType() !=
                                      R->getType().getType())
      return Fail("the explicit object parameter of a conversion operator, "
                  "'operator=' or 'operator->' is a reference to the class, "
                  "as in 'this const " + R->getName() + "& self'");
  }
  if (F->isConversion()) {
    if (!IsPattern && F->getReturnType()->isVoid())
      return Fail("a conversion operator cannot convert to 'void'");
    return true;
  }
  llvm::StringRef Op = F->getOperatorSpelling();
  if (Op == "->" && IsPattern && F->isExplicitObject())
    return Fail("'operator->' whose explicit object parameter is a template "
                "parameter is not implemented yet; write one for the class, "
                "'this " + R->getName() + "& self', and one for "
                "'this const " + R->getName() + "& self'");
  if (Op == "->") {
    // "p->m" is "(p.operator->())->m": the operator says where the
    // object is.
    if (!R || F->getParams().size() != F->isExplicitObject() ||
        F->isVariadic())
      return Fail("'operator->' is a member function without parameters");
    // Or where to ask next: an object with an 'operator->' of its own,
    // which is checked where it is used, when its class is complete.
    QualType Ret = IsPattern ? QualType()
                             : F->getReturnType().getNonReferenceType();
    if (Ret && !Ret->isPointer() && !Ret->isRecord())
      return Fail("'operator->' returns a pointer to the object whose "
                  "members 'p->m' names, or an object with an 'operator->', "
                  "not '" + toString(F->getReturnType()) + "'");
    return true;
  }
  if (Op.empty()) {
    if (F->isDefaulted())
      return Fail(OnlyDefaulted);
    return true;
  }
  std::string Name = ("'operator" + Op + "'").str();
  llvm::ArrayRef<ParamDecl *> Params = F->getParams();
  if (F->isVariadic())
    return Fail("an operator function cannot be variadic");
  if (!R && (Op == "=" || Op == "[]" || Op == "()"))
    return Fail(Name + " must be a member function");
  // Calling an object and, since C++23, indexing it take whatever the
  // operator is declared with.
  if (Op == "()" || Op == "[]")
    return true;

  // The number of operands, counting the object of a member function.
  size_t Operands = Params.size() + (R && !F->isExplicitObject() ? 1 : 0);
  bool Unary = Op == "+" || Op == "-" || Op == "*" || Op == "!" || Op == "~";
  bool Binary = Op != "!" && Op != "~";
  if (Op == "++" || Op == "--") {
    // "++a" has one operand. "a++" is told apart by an extra parameter
    // that carries no value, as in C++.
    if (Operands != 1 && Operands != 2)
      return Fail(Name + (R ? " as a member function takes no parameter "
                              "(prefix) or one 'int32_t' (postfix)"
                            : " takes one parameter (prefix) or two, the "
                              "second being 'int32_t' (postfix)"));
    if (Operands == 2 && !IsPattern &&
        Params.back()->getType() != Ctx.getInt32Type())
      return Fail("the postfix form of " + Name + " is marked by a "
                  "parameter of type 'int32_t', not '" +
                  toString(Params.back()->getType()) + "'");
  } else if (!(Operands == 1 && Unary) && !(Operands == 2 && Binary)) {
    if (Op == "&" && Operands == 1)
      return Fail("unary '&' cannot be overloaded; it always takes the "
                  "address of its operand");
    const char *Wanted;
    if (R)
      Wanted = Unary && Binary ? "no parameter or one"
               : Unary         ? "no parameters"
                               : "one parameter";
    else
      Wanted = Unary && Binary ? "one or two parameters"
               : Unary         ? "one parameter"
                               : "two parameters";
    return Fail(Name + (R ? " as a member function takes " : " takes ") +
                Wanted +
                (R ? "; its first operand is the object it is called on"
                   : ""));
  }

  if (IsPattern)
    return true;
  if (!R) {
    bool AnyClass = false, AllSameEnum = true;
    QualType First = Params[0]->getType().getNonReferenceType().withoutConst();
    for (const ParamDecl *P : Params) {
      QualType T = P->getType().getNonReferenceType().withoutConst();
      AnyClass |= T->isRecord() || T->isEnum();
      AllSameEnum &= T->isEnum() && T == First;
    }
    if (!AnyClass)
      return Fail("an operator function needs a parameter of class or enum "
                  "type; the operators of the built-in types cannot be "
                  "changed");
    // Comparing two values of an enum is part of the language.
    if (Op == "==" && Params.size() == 2 && AllSameEnum)
      return Fail("'==' between two values of '" + toString(First) +
                  "' compares their values and cannot be redefined");
    // It is found through its operands (resolveOperator), so it has to be
    // where they lead. That also leaves one module at most that can
    // declare an operator for given operands: two could only if each
    // named a type of the other. One defined in a class is found through
    // that class alone, also by way of a class derived from it
    // (collectHiddenFriends): "friend R operator|(X&& x, const D& d)" in a
    // base "closure<D>".
    bool Here = F->isFriend() && F->getBody();
    for (const ParamDecl *P : Params)
      Here |= forEachUserTypeIn(
          P->getType(), [&](const ModuleDecl *Home, llvm::StringRef) {
            return Home == CurModule;
          });
    if (!Here)
      return Fail(Name + " cannot be declared here: an operator function is "
                         "written in the module of a class or enum that its "
                         "parameters are made of");
  }
  if (F->isDefaultedComparison() && !checkDefaultedComparison(F))
    return false;
  // Of "auto operator<=>(...)" once it is known (checkReturn).
  if (!F->hasPendingReturnType() && !isComparisonResult(F, F->getReturnType()))
    return Fail(comparisonResult(Op));

  // "operator=" taking another object of the same class is the copy
  // assignment operator or the move assignment operator.
  bool IsCopyOrMove = false, IsMove = false;
  if (Op == "=") {
    QualType P = Params.back()->getType();
    // A template is never one of them: it does not take part when an
    // object of the class is assigned (TypedChecker::instantiate).
    IsCopyOrMove = !F->getTemplate() && !IsPattern &&
                   P.getNonReferenceType().getType() == R->getType().getType();
    IsMove = IsCopyOrMove && P->isRValueReference();
    if (IsCopyOrMove && !checkCopySource(F, R, P))
      return false;
    if (F->isDefaulted() && (F->isVirtualWritten() || F->isOverrideWritten()))
      return Fail("a virtual assignment operator cannot be '= default': the "
                  "compiler's version assigns the members of this class "
                  "only, whatever the object is; write what it does");
    if (F->isDefaulted()) {
      if (!IsCopyOrMove || !P->isReference() ||
          (!IsMove && !P->getReferent().isConst()))
        return Fail("only the copy assignment operator, taking 'const " +
                    R->getName() + "&', and the move assignment operator, "
                    "taking '" + R->getName() + "&&', can be '= default'");
      if (F->getReturnType() != Ctx.getReferenceType(R->getType()) ||
          F->isConst())
        return Fail("a defaulted assignment operator is declared as '" +
                    R->getName() + "& operator=(...)'");
    }
  } else if (F->isDefaulted() && !F->isDefaultedComparison()) {
    return Fail(OnlyDefaulted);
  }
  if (IsCopyOrMove && F->isDeleted())
    R->setDeleted(IsMove ? RecordDecl::SM_MoveAssign
                         : RecordDecl::SM_CopyAssign);
  else if (IsMove)
    R->setMoveAssignment(F);
  else if (IsCopyOrMove)
    R->setCopyAssignment(F);
  return true;
}

bool Sema::clashesWithObjectParam(const FunctionDecl *Explicit,
                                  const FunctionDecl *Other) {
  llvm::ArrayRef<ParamDecl *> Ps = Explicit->getParams();
  if (Ps.empty() || Ps.size() != Other->getParams().size() + 1 ||
      Explicit->isVariadic() != Other->isVariadic())
    return false;
  for (size_t I = 0; I != Other->getParams().size(); ++I)
    if (Ps[I + 1]->getType().withoutConst() !=
        Other->getParams()[I]->getType().withoutConst())
      return false;
  if (Other->isStatic())
    return true;
  QualType Object = Ps[0]->getType();
  QualType Referent = Object.getNonReferenceType();
  bool IsConst = Object->isReference() && Referent.isConst();
  if (Referent.getType() != Explicit->getParent()->getType().getType() ||
      IsConst != Other->isConst())
    return false;
  switch (Other->getRefQualifier()) {
  case FunctionDecl::RefQualifier::None:
    return true;
  case FunctionDecl::RefQualifier::LValue:
    return Object->isReference() && !Object->isRValueReference();
  case FunctionDecl::RefQualifier::RValue:
    return Object->isRValueReference();
  }
  return false;
}

void Sema::checkOutOfClassDefinition(FunctionDecl *F) {
  // "Outer::Inner": the class, then each class declared inside the one
  // before.
  llvm::SmallVector<llvm::StringRef, 2> Path;
  F->getQualifier().split(Path, "::");
  auto *R = llvm::dyn_cast_if_present<RecordDecl>(lookup(Path.front()));
  for (size_t I = 1; R && I != Path.size(); ++I)
    R = R->findNested(Path[I]);
  if (!R) {
    // One way to write it, so that a search for "A::" finds them all.
    const Decl *D = Path.size() == 1 ? lookup(Path.front()) : nullptr;
    const auto *A = llvm::dyn_cast_if_present<AliasDecl>(D);
    bool Named = A && A->getType() && isa<RecordType>(A->getType().getType());
    error(F->getQualifierLoc(),
          "'" + F->getQualifier() + "' is not a class" +
              (Named ? " but another name for '" + toString(A->getType()) +
                           "'; its member functions are defined with the name "
                           "of the class"
                     : std::string()));
    return;
  }
  if (!CurModule->declares(R)) {
    error(F->getQualifierLoc(), "'" + F->getQualifier() +
                                    "' is a class of another module; its "
                                    "member functions are defined there");
    F->setReturnType({});
    return;
  }
  // From here on F is a member in every respect: its body sees the other
  // members and 'this'.
  F->setParent(R);
  llvm::SaveAndRestore<const RecordDecl *> InClass(CurRecord, R);
  std::string Name =
      (R->getName() + "::" + (F->isDestructor() ? "~" : "") + F->getName())
          .str();

  // Find the declaration inside the class that this defines. Overloads
  // share a name, so it is found by parameter types.
  if (!resolveSignature(F))
    return;
  // Those of the class it can be.
  for (FunctionDecl *M : R->getMemberFunctions())
    if (M->getName() == F->getName() || F->isConstructor() || F->isConversion())
      askSignature(M);
  FunctionDecl *Decl = nullptr;
  if (F->isConstructor()) {
    for (FunctionDecl *C : R->getConstructors())
      if (C->getReturnType() && haveSameSignature(C, F))
        Decl = C;
    if (!Decl) {
      error(F->getNameLoc(), "'" + R->getName() +
                                 "' has no constructor with these parameters; "
                                 "a constructor must be declared inside its "
                                 "class");
      note(R->getNameLoc(), "'" + R->getName() + "' is defined here");
      F->setReturnType({});
      return;
    }
  } else if (F->isDestructor()) {
    Decl = R->getDestructor();
    if (!Decl) {
      error(F->getNameLoc(), "'" + R->getName() +
                                 "' does not declare a destructor; a "
                                 "destructor must be declared inside its class");
      note(R->getNameLoc(), "'" + R->getName() + "' is defined here");
      return;
    }
  } else {
    llvm::SmallVector<FunctionDecl *, 4> Named;
    for (FunctionDecl *M : R->getMethods())
      if (haveSameName(M, F))
        Named.push_back(M);
    if (Named.empty() && F->isConversion()) {
      error(F->getNameLoc(), "'" + R->getName() +
                                 "' has no conversion operator to '" +
                                 toString(F->getReturnType()) +
                                 "'; it must be declared inside the class");
      note(R->getNameLoc(), "'" + R->getName() + "' is defined here");
      F->setReturnType({});
      return;
    }
    if (Named.empty()) {
      error(F->getNameLoc(),
            "'" + R->getName() + "' has no member function '" + F->getName() +
                "'; a member function must be declared inside its class");
      note(R->getNameLoc(), "'" + R->getName() + "' is defined here");
      F->setReturnType({});
      return;
    }
    for (FunctionDecl *M : Named)
      if (M->getReturnType() && haveSameParams(M, F))
        Decl = M;
    if (!Decl && Named.size() == 1) {
      Decl = Named[0]; // reported below as a mismatch with that declaration
    } else if (!Decl) {
      error(F->getNameLoc(), "none of the declarations of '" + Name +
                                 "' in the class has these parameters");
      for (const FunctionDecl *M : Named)
        note(M->getNameLoc(), "declared here");
      F->setReturnType({});
      return;
    }
  }
  F->setAccess(Decl->getAccess());
  rejectLaterDefaults(F);
  checkRedeclaredDeleted(F, Decl);
  checkRedeclaredConstexpr(F, Decl);
  checkRedeclaredAttributes(F, Decl);
  bool Deleted = F->isDeleted(); // reported above
  F->setCanonical(Decl);
  if (F->getBody() || F->isDefaulted() || Deleted)
    Decl->setDefinition(F);
  if (F->isDefaulted())
    error(F->getNameLoc(), "'= default' is written in the class, where '" +
                               Name + "' is declared: what an object of the "
                               "class can do depends on it");
  if (F->isDefaulted() || Deleted) {
    F->setReturnType({});
    return;
  }
  // "static" is written on the declaration only, as in C++.
  if (Decl->isStatic())
    F->setStatic();
  F->setConstructorIndex(Decl->getConstructorIndex());
  if (!Decl->getReturnType()) {
    F->setReturnType({}); // the declaration is broken; so is this
    return;
  }

  if (!haveSameSignature(Decl, F)) {
    error(F->getNameLoc(), "this definition of '" + Name +
                               "' does not match its declaration in the class");
    note(Decl->getNameLoc(), "the declaration is here");
    F->setReturnType({});
  } else if (!F->getBody()) {
    error(F->getNameLoc(), "a member function is declared inside its class; "
                           "outside the class it can only be defined");
    F->setReturnType({});
  } else if (Decl->getBody() || !DefinedOutOfClass.insert(Decl).second) {
    error(F->getNameLoc(), "redefinition of '" + Name + "'");
    note(Decl->getNameLoc(), "it is declared here");
    F->setReturnType({});
  }
}

void Sema::checkFunctionBody(FunctionDecl *F) {
  if (!BodiesChecked.insert(F).second)
    return; // early, for its return type
  if (F->isDefaultedComparison() && !hasComparison(F)) {
    UnsoundBodies.insert(F);
    return;
  }
  // The values of its local constants go with it.
  size_t OuterConstants = LocalConstants.size();
  llvm::scope_exit DropConstants(
      [&] { LocalConstants.resize(OuterConstants); });
  // Another body may be in the middle of being checked: one that calls
  // F, whose return type is worked out from its body.
  // Its code runs in the program too, whatever asked for it.
  std::optional<PieceSwitch> Own(std::in_place, *this);
  CurFunction = F;
  // A constexpr function may be run by another module while it is
  // compiled, which then depends on what the body looked up; a caller
  // depends only on the signature. So the body's lookups are kept apart,
  // and they go to its module as well. That is also the module whose set
  // they belong in when the body is checked because something else, a
  // constant say, runs it first.
  CodeRecord Record(F->getNumLocals());
  Body = &Record;
  if (F->getBody()->hasParseErrors())
    markBroken();
  // It uses its class, and it makes and destroys its parameters and what
  // it returns.
  if (const RecordDecl *R = F->getParent(); R && !R->isClosure())
    completeClass(R);
  for (const ParamDecl *P : F->getParams())
    requireComplete(P->getType(), nullptr);
  requireComplete(F->getReturnType(), nullptr);
  llvm::SaveAndRestore<UseSet *> BodyUses(CurUses);
  if (Deps && !F->isInstantiated() && !F->isInClosure() &&
      (F->isConstexpr() || F->getCanonical()->isConstexpr())) {
    const RecordDecl *Outer = F->getParent();
    while (Outer && Outer->getParentClass())
      Outer = Outer->getParentClass();
    const ModuleDecl *Home = Outer ? Outer->getModule() : F->getModule();
    UseSet &Uses = Deps->bodyOf(F);
    Uses.Also = Home ? &Deps->of(Home) : nullptr;
    CurUses = &Uses;
  }

  UseLoc = F->getNameLoc();

  // Parameters live in the same scope as the outermost block of the body,
  // so a local variable cannot reuse a parameter's name, as in C++.
  AroundPiece = CurScope;
  Scope Outermost(CurScope);
  for (ParamDecl *P : F->getParams()) {
    if (P->getPackIndex() < 0)
      declare(P);
    markDestroyUsed(P->getType()); // a parameter passed by value
    requireConcrete(P->getType(), P->getLoc());
  }
  if (!F->hasPendingReturnType() && F->getReturnType())
    requireConcrete(F->getReturnType(), F->getNameLoc());
  // "Ts... args": the name stands for all of them, also when there are
  // none.
  for (const ParamDecl *Pack : F->getPackPatterns())
    if (!Pack->getName().empty())
      declare(packOfParams(F, Pack));
  // Calls of immediate functions that cannot be computed wait for the
  // end of the body: then F becomes immediate, if it can, or they are
  // errors.
  ImmediateScope Immediates(*this);
  // A constructor or destructor deals with every member of its class.
  if (const RecordDecl *R = F->getParent();
      R && (F->isConstructor() || F->isDestructor()))
    for (const FieldDecl *Field : R->getFields())
      markDestroyUsed(Field->getType());
  checkMembersDestroy(F);
  if (F->isConstructor())
    checkMemberInits(F); // they can use the parameters
  llvm::SmallVector<hir::Stmt *, 32> Typed;
  for (Stmt *S : F->getBody()->getBody())
    Typed.push_back(checkStmt(S));
  typedBody().Code =
      typedBlock(Typed, F->getBody()->getLoc(), F->getBody()->getCloseLoc());
  settleReturns();
  finishImmediates(F);
  // No "return value;": "auto" is void. "auto&" has nothing to refer to.
  if (F->hasPendingReturnType()) {
    QualType Pending = F->getReturnType();
    llvm::SMLoc End = F->getBody()->getRange().End;
    bool Ok = Pending->isBuiltin(BuiltinTypeKind::Auto);
    if (!Ok)
      error(End, llvm::Twine("'") + F->getName() + "' returns a " +
                     (Pending->isReference() ? "reference" : "pointer") +
                     " worked out from its return statements, and has none "
                     "that returns a value");
    else
      Ok = checkPlaceholder(F->getReturnTypeRepr(), Ctx.getVoidType(), End,
                            {});
    F->setReturnType(Ok ? Ctx.getVoidType() : QualType());
  }
  if (!F->getReturnType()) {
    UnsoundBodies.insert(F);
    return;
  }

  // Running off the end of a function that returns a value is undefined
  // behavior in C++. Kern rejects it at compile time (spec §6). 'main' keeps
  // its C++ special case: reaching the end means "return 0".
  // Not after a parse error: the statements left out may have returned.
  bool Whole = !F->getBody()->hasParseErrors();
  if (Whole && !F->getReturnType()->isVoid() && !F->isMain() &&
      !neverFallsThrough(F->getBody()))
    error(F->getBody()->getRange().End,
          "control can reach the end of '" + F->getName() +
              "' without returning a value");
  // What callers are told has to be true: they have no code for the
  // function coming back.
  if (Whole && F->isNoreturn() && !neverFallsThrough(F->getBody()))
    error(F->getBody()->getRange().End,
          "'" + F->getName() + "' is marked '[[noreturn]]', and control "
          "can reach its end; it has to end in a call of a function that "
          "does not return, or loop forever");

  Own.reset();

  // The body goes on to the next stage at once, while what was found out
  // about it is at hand.
  // What it returns, and its parameters, are made and destroyed here. A
  // constructor or destructor deals with every member, also through
  // default member initializers and destructors not written here.
  auto IsSound = [&] {
    if (Record.typed().Broken)
      return false;
    if (!Diags.hasErrors())
      return true;
    const RecordDecl *R = F->getParent();
    return isSoundType(F->getReturnType()) &&
           llvm::all_of(
               F->getParams(),
               [&](const ParamDecl *P) { return isSoundType(P->getType()); }) &&
           (!R || (!F->isConstructor() && !F->isDestructor()) ||
            isSoundType(R->getType())) &&
           (!F->isConstructor() || hasSoundMembers(R));
  };
  if (!IsSound())
    UnsoundBodies.insert(F);
  else if (OnBodyChecked && !OnlyForReturnType)
    OnBodyChecked(F, Record.typed());
}

void Sema::checkMembersDestroy(const FunctionDecl *F) {
  const RecordDecl *R = F->getParent();
  if (!R || (!F->isConstructor() && !F->isDestructor()))
    return;
  // "~T() = default;" is the compiler's: asked for where it is used
  // (findBlockedDestructor).
  if (R->isUnion() ||
      (F->isDestructor() && (F->isDefaulted() || F->isImplicit())))
    return;
  // The constructor too, as in C++.
  auto Check = [&](const FieldDecl *Field, bool Virtual) {
    const RecordDecl *M = RecordDecl::classOf(Field);
    if (!M)
      return;
    const FunctionDecl *Dtor = M->getDestructor();
    const FieldDecl *Where = nullptr;
    if (!Dtor || isAccessibleFromClass(R, Field->isBase(), Dtor))
      Dtor = Virtual ? nullptr : findBlockedDestructor(M, Where);
    if (!Dtor)
      return;
    error(F->getNameLoc(),
          "this " +
              llvm::Twine(F->isConstructor() ? "constructor" : "destructor") +
              " has to be able to destroy the " + describeField(Field) +
              " of '" + R->getName() + "', and the destructor of '" +
              Dtor->getParent()->getName() + "' is " +
              getSpelling(Dtor->getAccess()));
    note(Dtor->getNameLoc(), "the destructor is declared here");
  };
  for (const FieldDecl *Field : R->getFields())
    Check(Field, /*Virtual=*/false);
  // The virtual bases further up, which it destroys in a whole object.
  llvm::SmallVector<const RecordDecl *, 4> Virtual;
  if (!R->isAbstract())
    R->getVirtualBases(Virtual);
  for (const RecordDecl *V : Virtual)
    if (const FieldDecl *Field = findVirtualBaseField(R, V);
        Field && Field->getParent() != R)
      Check(Field, /*Virtual=*/true);
}

// What the constructor of a base with the same parameters gives its base,
// and a default constructor everything else.
void Sema::checkInheritedBody(const FunctionDecl *F) {
  const RecordDecl *R = F->getParent();
  const FunctionDecl *From = F->getInheritedFrom();
  llvm::SMLoc Loc = F->getNameLoc();
  auto HandOn = [&](const FieldDecl *Field, const RecordDecl *C) {
    const FunctionDecl *Ctor = constructorFor(C, From);
    auto *Call =
        Ctx.create<hir::Construct>(Ctor, hir::ExprList(), C->getType(), Loc);
    Call->HandsOn = true;
    markUsed(Ctor);
    // It has these arguments, which are no constants.
    if (isComputedHere(Ctor))
      PendingImmediates.push_back({Loc, {}, Ctor, {}});
    typedBody().Inits.push_back({Field, Call});
  };
  llvm::SmallVector<const RecordDecl *, 4> Virtual;
  R->getVirtualBases(Virtual);
  for (const RecordDecl *V : Virtual)
    if (isMadeByInherited(R, V, From))
      HandOn(findVirtualBaseField(R, V), V);
    else if (isDefaultConstructible(V))
      markDefaultInitUsed(V, Loc);
  useMemberDefaults(R, Loc, /*Fresh=*/true, F);
  for (const FieldDecl *Field : R->getFields()) {
    const RecordDecl *M = RecordDecl::classOf(Field);
    if (!M || Field->getDefaultInit() || Field->isVirtualBase())
      continue;
    if (Field->isBase() && isMadeByInherited(R, M, From))
      HandOn(Field, M);
    else if (!Field->getAnonymousUnion())
      markDefaultInitUsed(M, Loc);
  }
}

void Sema::checkSynthesizedBody(FunctionDecl *F) {
  if (!BodiesChecked.insert(F).second)
    return;
  // Its declaration was refused (declareConstructor).
  if (!F->getReturnType()) {
    UnsoundBodies.insert(F);
    return;
  }
  // Made once, for good, whoever asks. Its code is made by the module
  // that uses it, also when that happens inside a body checked only for
  // its return type.
  llvm::SaveAndRestore<QuestionContext> Asked(*this);
  static_cast<QuestionContext &>(*this) = {};
  InstantiationDepth = Asked.get().InstantiationDepth;
  CurUses = Asked.get().CurUses;
  CodeRecord Record;
  // What it does with each member and base, and with the virtual bases,
  // which are its to make too. That is its own code: an object a
  // consteval constructor makes is recorded with it.
  {
    PieceSwitch Own(*this);
    Body = &Record;
    CurFunction = F;
    UseLoc = F->getNameLoc();
    ImmediateScope Immediates(*this);
    markUsed(F);
    const RecordDecl *R = F->getParent();
    bool IsCopy = F == R->getCopyConstructor();
    bool IsMove = F == R->getMoveConstructor();
    llvm::SmallVector<const RecordDecl *, 4> Virtual;
    R->getVirtualBases(Virtual);
    for (const RecordDecl *V : Virtual)
      if (IsCopy || IsMove)
        markCopyOrMoveUsed(V, IsMove);
      else if (!F->getInheritedFrom())
        markDefaultInitUsed(V, F->getNameLoc());
    if (F->getInheritedFrom())
      checkInheritedBody(F);
    for (const FieldDecl *Field : R->getFields())
      markDestroyUsed(Field->getType());
    // The default values of the members, computed for this constructor;
    // and those of members of classes without constructors, which it
    // makes inline.
    if (!IsCopy && !IsMove && !F->getInheritedFrom() &&
        F == R->getDefaultConstructor()) {
      useMemberDefaults(R, F->getNameLoc(), /*Fresh=*/true, F);
      for (const FieldDecl *Field : R->getFields())
        if (const RecordDecl *M = RecordDecl::classOf(Field);
            M && !Field->getDefaultInit())
          markDefaultInitUsed(M, F->getNameLoc());
    }
    // A class with virtual bases has no constexpr constructors: this one
    // cannot become immediate.
    finishImmediates(F->getInheritedFrom() && !R->hasVirtualBases() ? F
                                                                    : nullptr);
  }
  const RecordDecl *R = F->getParent();
  // Made from the members: it can be run if the class can be laid out.
  if (Diags.hasErrors() &&
      (Record.typed().Broken || !isSoundType(R->getType()) ||
       ((F->getInheritedFrom() || F == R->getDefaultConstructor()) &&
        !hasSoundMembers(R))))
    UnsoundBodies.insert(F);
  else if (OnBodyChecked && !OnlyForReturnType)
    OnBodyChecked(F, Record.typed());
}

bool Sema::requireReturnType(FunctionDecl *F, llvm::SMLoc Loc,
                             llvm::SMRange Range) {
  if (!F->hasPendingReturnType())
    return !F->getReturnType().isNull();
  if (F->isDefaultedComparison()) {
    settleComparison(F);
    if (!F->hasPendingReturnType())
      return !F->getReturnType().isNull();
    if (!F->isDeleted()) { // it is being worked out
      AskedWhileCompared = F;
      error(Loc,
            "the return type of 'operator<=>' is worked out from the members "
            "of '" +
                F->getParent()->getName() +
                "', and comparing one of them leads back here; write "
                "'std::strong_ordering' instead of 'auto'",
            Range);
      note(F->getNameLoc(), "it is declared here");
    }
    return false;
  }
  askDefinition(F);
  std::string Name = "'" + F->getName().str() + "'";
  if (BodiesChecked.count(F) || F->isAsked(Property::Body) ||
      F->isKnown(Property::Body)) {
    // Called from its own body before a return said what it gives.
    error(Loc,
          Name + " is called before its return type is known: it is worked "
                 "out from the first 'return' with a value, and the body has "
                 "not got that far",
          Range);
    note(F->getNameLoc(), Name + " is declared here");
    return false;
  }
  if (F->isInstantiated()) {
    needInstantiatedBody(F);
  } else {
    // Only a function of this module can have a deduced return type
    // and be called (resolveSignature).
    // A function of another module: called by an instance of one of its
    // templates made here. Its body is checked here only for the type;
    // its code is made by its own module.
    TranslationUnit *File = F->getBodyFile();
    auto *Home = const_cast<ModuleDecl *>(
        F->getParent() ? F->getParent()->getModule() : F->getModule());
    if (!File || !Home) {
      error(Loc, Name + " has a return type worked out from its body, "
                        "which is not available here",
            Range);
      return false;
    }
    // A constexpr one is made into KIR all the same: it may be run while
    // compiling (spec §10).
    // Whose code it is goes by the module being compiled, not CurModule:
    // that is another module's while one of its templates is used (a
    // constraint of std::format asking for the return type of this
    // module's formatter<Point>::format).
    checkBodyElsewhere(F, Home, File,
                       OnlyForReturnType ||
                           ((Home != CheckedModule || InterfaceOnly) &&
                            !F->isConstexpr()));
  }
  if (F->hasPendingReturnType() || !F->getReturnType())
    return false;
  return true;
}

void Sema::checkBodyElsewhere(FunctionDecl *F, ModuleDecl *Home,
                              TranslationUnit *File, bool OnlyType) {
  // F's errors are errors, also when the call that asked was only a
  // question of whether some code is valid.
  if (const RecordDecl *R = F->getParent(); R && R->getLocal()) {
    // Its code is made with that of the function its class is in.
    whereWritten(R, [&] { checkFunctionBody(F); });
    return;
  }
  ContextSwitch Switch(*this);
  CurModule = Home;
  CurFile = File;
  CurUses = Switch.outer().CurUses;
  InstantiationDepth = Switch.outer().InstantiationDepth;
  OnlyForReturnType = OnlyType;
  checkFunctionBody(F);
}

bool Sema::isSoundType(QualType T) const {
  llvm::SmallPtrSet<const RecordDecl *, 8> Seen;
  auto Sound = [&](auto &Self, QualType T) -> bool {
    if (!T)
      return false;
    while (T->isReference() || T->isPointer() || T->isArray())
      T = T->isReference() ? T->getReferent()
          : T->isArray()   ? T->getElementType()
                           : T->getPointee();
    if (!T)
      return false;
    if (!T->isRecord())
      return true;
    const RecordDecl *R = T->getRecordDecl();
    if (!Seen.insert(R).second)
      return true;
    if (!R->isValid())
      return false;
    // The bases are members too.
    for (const FieldDecl *F : R->getFields())
      if (!Self(Self, F->getType()))
        return false;
    return true;
  };
  return Sound(Sound, T);
}

const FunctionDecl *Sema::prepareBody(const FunctionDecl *Decl) {
  askDefinition(Decl);
  const FunctionDecl *Def = Decl->getDefinition();
  if (!Def && Decl->isSynthesized())
    Def = Decl;
  if (!Def)
    return nullptr;
  auto *F = const_cast<FunctionDecl *>(Def);
  // The body is checked once, for good, also when a value that asked for
  // it may wait: nothing of the question is passed on to it.
  if (F->isSynthesized()) {
    checkSynthesizedBody(F);
    return F;
  }
  if (F->isInstantiated()) {
    needInstantiatedBody(F);
    return F;
  }
  // A lambda's operator() is checked with the lambda.
  if (BodiesChecked.count(F) || F->isInClosure() || !F->getReturnType())
    return F;
  TranslationUnit *File = F->getBodyFile();
  auto *Home = const_cast<ModuleDecl *>(
      F->getParent() ? F->getParent()->getModule() : F->getModule());
  if (!File || !Home)
    return nullptr;
  checkBodyElsewhere(F, Home, File, /*OnlyType=*/false);
  return F;
}

void Sema::noteRun(const FunctionDecl *F) {
  if (!CurUses)
    return;
  if (F->isInstantiated())
    noteInstance(F);
  // A member is part of its outermost class.
  const Decl *Named = F;
  for (const RecordDecl *R = F->getParent(); R; R = R->getParentClass()) {
    Named = R;
    if (R->getInstantiation() || R->isSpecialization())
      noteInstance(R);
  }
  const ModuleDecl *M = Named == F ? F->getModule()
                                   : cast<RecordDecl>(Named)->getModule();
  if (!M)
    return;
  // A specialization's bodies are part of the name that lets it be
  // written in its module ("Point" for formatter<Point>), not of its own
  // name, which is the template's (getInterface).
  llvm::StringRef Key = Named->getName();
  if (const auto *R = dyn_cast<RecordDecl>(Named); R && R->isSpecialization())
    Key = R->getSpecOwner();
  // Its declaration, and what running it depends on: its body and what
  // the body looked up (see getInterface). A function it calls in turn is
  // noted when that one runs.
  noteName(M, Key);
  noteName(M, Deps->save((llvm::Twine("run:") + Key).str()));
}

const ConstValue *Sema::getLocalConstant(const VarDecl *V, QualType &T) const {
  for (size_t I = LocalConstants.size(); I-- > 0;)
    if (std::get<0>(LocalConstants[I]) == V) {
      T = std::get<2>(LocalConstants[I]);
      return std::get<1>(LocalConstants[I]);
    }
  return nullptr;
}

QualType Sema::deducePlaceholder(QualType Pattern, QualType From,
                                 QualType &Auto) {
  if (Pattern->isBuiltin(BuiltinTypeKind::Auto)) {
    // "const auto*" does not match a pointer to a function.
    if (Pattern.isConst() && From->isFunction())
      return {};
    Auto = Pattern.isConst() ? From.withoutConst() : From;
    return Pattern.isConst() ? From.withConst() : From;
  }
  if (!From->isPointer())
    return {};
  QualType Pointee =
      deducePlaceholder(Pattern->getPointee(), From->getPointee(), Auto);
  if (!Pointee)
    return {};
  QualType Result = Ctx.getPointerType(Pointee);
  return Pattern.isConst() ? Result.withConst() : Result;
}

bool Sema::checkPlaceholder(const TypeRepr *Written, QualType Auto,
                            llvm::SMLoc Loc, llvm::SMRange Range) {
  const TypeRepr *Placeholder = findPlaceholder(Written);
  Expr *Constraint =
      Placeholder ? Placeholder->getPlaceholderConstraint() : nullptr;
  if (!Constraint || !Auto)
    return true;
  unsigned ErrorsBefore = Diags.getNumErrors();
  std::string Why;
  bool Holds;
  {
    // In the constraint the name "auto" is the type found.
    Scope Names(CurScope);
    CurScope->Names["auto"] = Ctx.create<TypeAliasDecl>(
        "auto", Placeholder->getRange().Start, Auto);
    // The constraint of a template is checked again for other arguments.
    CodeRecord Own;
    llvm::SaveAndRestore<CodeRecord *> In(Body, &Own);
    Holds = isSatisfied(Constraint, &Why);
  }
  std::string Text;
  llvm::raw_string_ostream OS(Text);
  OS << (isa<DecltypeTypeRepr>(Placeholder) ? "decltype(auto)" : "auto");
  if (!Holds && Diags.getNumErrors() == ErrorsBefore)
    error(Loc,
          "the type worked out for '" + Text +
              "' does not satisfy its concept: " + Why,
          Range);
  return Holds;
}

QualType Sema::deduceReturnType(QualType Placeholder, const Operand &Value) {
  QualType ValueTy = Value.type();
  if (!ValueTy)
    return {};
  if (ValueTy->isNullPtr()) {
    error(Value.loc(),
          "cannot work out a return type from 'nullptr'; write the type",
          Value.range());
    return {};
  }
  // "decltype(auto)": by the rules of decltype, a reference for an
  // lvalue, the declared type for a name.
  if (const auto *D = llvm::dyn_cast_if_present<DecltypeTypeRepr>(
          CurFunction->getReturnTypeRepr());
      D && D->isAuto()) {
    QualType Ty = decltypeOf(Value);
    return checkPlaceholder(D, Ty, Value.loc(), Value.range()) ? Ty
                                                               : QualType();
  }
  QualType Pattern = Placeholder.getNonReferenceType();
  if (Placeholder->isReference() && ValueTy->isVoid()) {
    error(Value.loc(), "cannot return a reference to 'void'", Value.range());
    return {};
  }
  // "auto": the value, without const. "auto&" refers to the object as it
  // is, const included; "const auto&" adds const.
  QualType Auto;
  QualType Ty = deducePlaceholder(
      Pattern, Placeholder->isReference() ? ValueTy : ValueTy.withoutConst(),
      Auto);
  if (!Ty) {
    error(Value.loc(),
          "'" + CurFunction->getName() + "' returns a pointer, '" +
              toString(Pattern) + "', and this value has type '" +
              toString(ValueTy) + "'",
          Value.range());
    return {};
  }
  if (Placeholder->isReference()) {
    // "auto&&" is an ordinary reference to an object still in use.
    bool Forwarding = Placeholder->isRValueReference() &&
                      Pattern->isBuiltin(BuiltinTypeKind::Auto) &&
                      !Pattern.isConst() && Value.isLValue();
    if (Forwarding)
      Auto = Ctx.getReferenceType(Auto);
    Ty = Ctx.getReferenceType(Ty,
                              Placeholder->isRValueReference() && !Forwarding);
  } else {
    Ty = Ty.withoutConst();
  }
  return checkPlaceholder(CurFunction->getReturnTypeRepr(), Auto, Value.loc(),
                          Value.range())
             ? Ty
             : QualType();
}

// A deliberately simple, purely structural analysis. It never looks at the
// value of a condition, except that a loop whose condition is the word "true",
// or which has none, is known not to finish without a break.
bool Sema::neverFallsThrough(const Stmt *S) const {
  // Whether a loop body contains a break that leaves this very loop.
  struct BreakFinder {
    const CodeRecord &Info;
    bool find(const Stmt *S) const {
      if (!S)
        return false;
      switch (S->getKind()) {
      case Stmt::K_Break:
        return true;
      case Stmt::K_Compound:
        for (const Stmt *Child : cast<CompoundStmt>(S)->getBody())
          if (find(Child))
            return true;
        return false;
      case Stmt::K_If: {
        const auto *If = cast<IfStmt>(S);
        // Only one branch of an "if constexpr" is part of the function.
        if (If->isConstexpr())
          return find(Info.isSo(If) ? If->getThen() : If->getElse());
        return find(If->getThen()) || find(If->getElse());
      }
      default:
        // A break inside a nested loop belongs to that loop.
        return false;
      }
    }
  } Breaks{*Body};
  // Whether S goes on somewhere other than behind the function: a
  // "continue" of the loop around it, or a "break" where BreakCounts.
  struct Finder {
    const CodeRecord &Info;
    bool find(const Stmt *S, bool BreakCounts) const {
      if (!S)
        return false;
      switch (S->getKind()) {
      case Stmt::K_Break:
        return BreakCounts;
      case Stmt::K_Continue:
        return true;
      case Stmt::K_Compound:
        for (const Stmt *Child : cast<CompoundStmt>(S)->getBody())
          if (find(Child, BreakCounts))
            return true;
        return false;
      case Stmt::K_If: {
        const auto *If = cast<IfStmt>(S);
        if (If->isConstexpr())
          return find(Info.isSo(If) ? If->getThen() : If->getElse(),
                      BreakCounts);
        return find(If->getThen(), BreakCounts) ||
               find(If->getElse(), BreakCounts);
      }
      case Stmt::K_Switch:
        // A break in there leaves the inner switch only.
        for (const SwitchSection &Section :
             cast<SwitchStmt>(S)->getSections())
          if (find(Section.Body, /*BreakCounts=*/false))
            return true;
        return false;
      default:
        return false; // a loop keeps both
      }
    }
  } Leaves{*Body};
  auto IsTrue = [](const Expr *Cond) {
    const auto *L = dyn_cast<BoolLiteral>(Cond);
    return L && L->getValue();
  };

  switch (S->getKind()) {
  case Stmt::K_Return:
  case Stmt::K_Compare:
    return true;
  case Stmt::K_Expr:
    // "std::panic(...);": a call of a function that does not come back.
    return Body->isSo(S);
  case Stmt::K_Compound:
    for (const Stmt *Child : cast<CompoundStmt>(S)->getBody())
      if (neverFallsThrough(Child))
        return true;
    return false;
  case Stmt::K_If: {
    const auto *If = cast<IfStmt>(S);
    if (If->isConstexpr()) {
      const Stmt *Taken = Body->isSo(If) ? If->getThen() : If->getElse();
      return Taken && neverFallsThrough(Taken);
    }
    return If->getElse() && neverFallsThrough(If->getThen()) &&
           neverFallsThrough(If->getElse());
  }
  case Stmt::K_While: {
    const auto *W = cast<WhileStmt>(S);
    return IsTrue(W->getCond()) && !Breaks.find(W->getBody());
  }
  case Stmt::K_For: {
    const auto *F = cast<ForStmt>(S);
    return (!F->getCond() || IsTrue(F->getCond())) &&
           !Breaks.find(F->getBody());
  }
  case Stmt::K_Do: {
    // The body runs at least once, so a body that always returns is
    // enough, if nothing in it leaves the loop or goes to the condition.
    const auto *D = cast<DoStmt>(S);
    if (IsTrue(D->getCond()))
      return !Breaks.find(D->getBody());
    return neverFallsThrough(D->getBody()) &&
           !Leaves.find(D->getBody(), /*BreakCounts=*/true);
  }
  case Stmt::K_Switch: {
    // Every case ends by leaving (checkSwitch), so control gets past the
    // switch only if no case matches or one leaves with 'break'. A
    // 'continue' does not get past it either, but goes on in the loop
    // around it, which is not "never" for that loop.
    // A switch that has a case for every name of an enum stops the
    // program for any other value, so it counts as having a default.
    const auto *Sw = cast<SwitchStmt>(S);
    if (!Sw->hasDefault() && !Body->isSo(Sw))
      return false;
    for (const SwitchSection &Section : Sw->getSections())
      if (Leaves.find(Section.Body, /*BreakCounts=*/true))
        return false;
    return true;
  }
  default:
    return false;
  }
}

bool Sema::leavesCase(const Stmt *S) const {
  switch (S->getKind()) {
  case Stmt::K_Break:
  case Stmt::K_Continue:
    return true;
  case Stmt::K_Compound:
    for (const Stmt *Child : cast<CompoundStmt>(S)->getBody())
      if (leavesCase(Child))
        return true;
    return false;
  case Stmt::K_If: {
    const auto *If = cast<IfStmt>(S);
    if (If->isConstexpr()) {
      const Stmt *Taken = Body->isSo(If) ? If->getThen() : If->getElse();
      return Taken && leavesCase(Taken);
    }
    return If->getElse() && leavesCase(If->getThen()) &&
           leavesCase(If->getElse());
  }
  default:
    return neverFallsThrough(S);
  }
}

hir::Stmt *Sema::checkSwitch(SwitchStmt *S) {
  // The variable of "switch (init; value)" is visible in every case, and
  // none of them can redeclare it.
  Scope SwitchScope(CurScope);
  hir::Stmt *Init = S->getInit() ? checkStmt(S->getInit()) : nullptr;
  TypedChecker C(*this, typedBody());
  Operand On = C.settle(C.check(S->getCond()));
  QualType Ty = On.type().withoutConst();
  if (Ty && Ty->isRecord()) {
    // An object of a class that converts to one integer or enum type
    // ([conv.general]/5).
    Ty = switchableType(On);
    if (!Ty) {
      C.finish(nullptr);
      return nullptr;
    }
  }
  if (Ty && !Ty->isInteger() && !Ty->isChar() && !Ty->isEnum()) {
    error(S->getCond()->getLoc(),
          "cannot switch on a value of type '" + toString(Ty) +
              "'; only on an integer, a char or an enum (spec §7.3)" +
              (Ty->isBool() ? "; use 'if'" : ""),
          S->getCond()->getRange());
    Ty = {};
  }
  hir::Expr *Value = C.finish(Ty ? C.initialize(On, Ty) : nullptr);

  // "using enum" in front of the first case holds for all of them.
  for (UsingEnumStmt *U : S->getUsings())
    checkUsingEnum(U);

  ++SwitchDepth;
  llvm::DenseMap<uint64_t, llvm::SMLoc> Seen;
  llvm::SMLoc Default;
  llvm::ArrayRef<SwitchSection> Sections = S->getSections();
  llvm::SmallVector<hir::Switch::Section, 8> Typed;
  for (size_t I = 0; I != Sections.size(); ++I) {
    const SwitchSection &Section = Sections[I];
    llvm::SmallVector<uint64_t, 4> Values;
    bool IsDefault = false;
    for (const CaseLabel &L : Section.Labels) {
      if (!L.Value) {
        if (Default.isValid()) {
          error(L.Loc, "a switch has one 'default' at most");
          note(Default, "the first one is here");
        }
        Default = L.Loc;
        IsDefault = true;
        continue;
      }
      // A literal that needs more than 32 bits gets them from the value
      // the switch is on.
      bool Wide = Ty && Ty->isInteger() && Ty->getIntegerWidth() >= 32;
      llvm::SaveAndRestore<unsigned> Compiling(CompileTimeOnly,
                                               CompileTimeOnly + 1);
      TypedChecker C(*this, typedBody());
      Operand Label = C.settle(C.check(L.Value), Wide ? Ty : QualType());
      QualType LabelTy = Label.type().withoutConst();
      if (!LabelTy || !Ty)
        continue;
      // The kind has to be the same; the width does not, since the value
      // is known here and is checked instead.
      if (Ty->isEnum() || LabelTy->isEnum()
              ? Ty != LabelTy
              : Ty->isChar() != LabelTy->isChar() ||
                    (!LabelTy->isChar() && !LabelTy->isInteger())) {
        error(L.Value->getLoc(),
              "the value of a case has type '" + toString(LabelTy) +
                  "', but the switch is on a value of type '" + toString(Ty) +
                  "'",
              L.Value->getRange());
        continue;
      }
      std::optional<llvm::APSInt> V =
          requireConstant(C.finish(C.value(Label.E)), "the value of a case");
      if (!V)
        continue;
      unsigned Width = Ty->getIntegerWidth();
      bool Signed = getRepresentation(Ty)->isSignedInteger();
      bool Fits = Signed ? (V->isSigned() ? V->getSignificantBits() <= Width
                                          : V->getActiveBits() < Width)
                         : (!V->isNegative() && V->getActiveBits() <= Width);
      if (!Fits) {
        error(L.Value->getLoc(),
              "the case value " + llvm::toString(*V, 10, V->isSigned()) +
                  " is not a value of type '" + toString(Ty) + "'",
              L.Value->getRange());
        continue;
      }
      uint64_t Bits = V->extOrTrunc(Width).getZExtValue();
      auto [It, New] = Seen.insert({Bits, L.Loc});
      if (!New) {
        error(L.Loc,
              "there is a case for " +
                  (Ty->isEnum()
                       ? "this value"
                       : "the value " + llvm::toString(*V, 10, V->isSigned())) +
                  " already");
        note(It->second, "it is here");
      }
      Values.push_back(Bits);
    }

    llvm::ArrayRef<Stmt *> Stmts = Section.Body->getBody();
    bool Last = I + 1 == Sections.size();
    const Stmt *Final = Stmts.empty() ? nullptr : Stmts.back();
    if (Final && isa<FallthroughStmt>(Final) && !Last)
      Fallthroughs.insert(Final);
    // The statements of a case are a scope: a variable declared in one
    // case does not exist in the next, so no case starts in the middle
    // of the life of an object.
    hir::Block *Inside = checkSubstatement(Section.Body, CurScope);
    Typed.push_back({typedBody().copy(llvm::ArrayRef<uint64_t>(Values)),
                     IsDefault, Inside, Section.Hint});
    if (Final && isa<FallthroughStmt>(Final))
      continue; // allowed, or reported where it is
    // Labels with nothing after them share the statements of the next
    // case. Anything else has to say where control goes (spec §7.3).
    if (Stmts.empty() ? Last : !leavesCase(Section.Body))
      error(Section.Labels.back().Loc,
            Last ? "the last case of a switch has to end with 'break', "
                   "'return' or 'continue'"
                 : "this case runs into the next one; end it with 'break', "
                   "'return' or 'continue', or with '[[fallthrough]];' if "
                   "that is meant");
  }
  --SwitchDepth;

  // Without 'default', a switch on an enum has a case for every name
  // (spec §7.3): a name added later is then an error here, not a value
  // that quietly does nothing.
  if (Ty && Ty->isEnum() && !Default.isValid()) {
    std::string Missing;
    unsigned Count = 0;
    for (const EnumeratorDecl *Name : Ty->getEnumDecl()->getEnumerators())
      if (!Name->isGuessed() && !Seen.count(Name->getValue()) && ++Count <= 4)
        Missing += (Missing.empty() ? "'" : ", '") + Name->getName().str() + "'";
    if (Count > 4)
      Missing += " and " + std::to_string(Count - 4) + " more";
    if (Count)
      error(S->getLoc(), "this switch on '" + toString(Ty) +
                             "' has no case for " + Missing +
                             "; add the cases, or a 'default'");
    // Also after the error: "can reach the end of the function" on top
    // of it would say the same thing twice.
    Body->setSo(S);
  }
  if (!Value)
    return nullptr;
  auto *Choice = makeTyped<hir::Switch>(
      Value, typedBody().copy(llvm::ArrayRef<hir::Switch::Section>(Typed)),
      Body->isSo(S), S->getLoc());
  return Init ? typedBlock({Init, Choice}, S->getLoc())
              : static_cast<hir::Stmt *>(Choice);
}

llvm::SmallVector<QualType, 2> Sema::integralConversions(const Operand &O) {
  QualType From = O.type();
  requireComplete(From, nullptr);
  llvm::SmallVector<QualType, 2> Types;
  llvm::SmallVector<FunctionDecl *, 4> Conversions;
  collectConversions(From->getRecordDecl(), Conversions);
  for (const FunctionDecl *M : Conversions) {
    if (!M->isConverting() || !M->getReturnType() ||
        !M->acceptsObject(From.isConst(), !O.isLValue()))
      continue;
    QualType To = M->getReturnType().getNonReferenceType().withoutConst();
    if ((To->isInteger() || To->isBool() || To->isChar() || To->isEnum()) &&
        !llvm::is_contained(Types, To))
      Types.push_back(To);
  }
  return Types;
}

QualType Sema::switchableType(const Operand &O) {
  QualType From = O.type();
  llvm::SmallVector<QualType, 2> Types = integralConversions(O);
  if (Types.size() == 1)
    return Types[0];
  std::string All;
  for (QualType T : Types)
    All += (All.empty() ? "'" : ", '") + toString(T) + "'";
  error(O.loc(),
        "cannot switch on a value of type '" + toString(From.withoutConst()) +
            "': " +
            (Types.size() > 1
                 ? "it converts to more than one type (" + All +
                       "); write which one is meant"
                 : "it has no 'implicit' conversion to an integer, a char "
                   "or an enum"),
        O.range());
  return {};
}

void Sema::resolveUnderlyingType(EnumDecl *E) {
  if (!E->getUnderlyingRepr())
    return;
  QualType U = resolveType(E->getUnderlyingRepr()).withoutConst();
  if (U && !U->isInteger())
    error(E->getUnderlyingRepr()->getRange().Start,
          "an enum is stored as an integer, not as '" + toString(U) + "'" +
              (U->isChar() || U->isBool()
                   ? "; write 'uint8_t', and 'uint8_t(...)' around a value"
                   : ""),
          E->getUnderlyingRepr()->getRange());
  else if (U)
    E->setUnderlyingType(U);
}

void Sema::declareMemberEnums(RecordDecl *R, TranslationUnit *File) {
  // The classes declared inside it are types from the start, like the
  // class, and belong where it belongs.
  for (VarDecl *V : R->getStaticVars()) {
    V->setModule(R->getModule());
    V->setFile(File);
    V->setExported(R->isExported());
  }
  for (RecordDecl *N : R->getNested()) {
    N->setModule(R->getModule());
    N->setExported(R->isExported());
    N->setType(Ctx.createRecordType(N));
    if (N->isMade())
      declareMemberEnums(N, File);
  }
  for (TemplateDecl *T : R->getNestedTemplates()) {
    T->setModule(R->getModule());
    T->setFile(File);
    T->setExported(R->isExported());
  }
  for (AliasDecl *A : R->getAliases()) {
    A->setModule(R->getModule());
    A->setFile(File);
    A->setExported(R->isExported());
  }
  for (EnumDecl *E : R->getEnums()) {
    E->setModule(R->getModule());
    E->setFile(File);
    E->setType(Ctx.createEnumType(E));
    // Until the type after ':' has been looked at, and if it is wrong.
    E->setUnderlyingType(Ctx.getInt32Type());
    for (EnumeratorDecl *Name : E->getEnumerators())
      Name->setParent(E);
  }
}

void Sema::checkLocalEnum(EnumDeclStmt *S) {
  // What is written is shared by every function made from a template,
  // and each of them has an enum of its own: its values can depend on
  // the template arguments, and it is a different type in each.
  EnumDecl *E = cloneEnum(S->getDecl(), Ctx);
  E->setModule(CurModule);
  E->setFile(CurFile);
  E->setType(Ctx.createEnumType(E));
  E->setLocal(CurFunction, LocalTypeCounts[CurFunction]++);
  E->setUnderlyingType(Ctx.getInt32Type());
  resolveUnderlyingType(E);
  declare(E);
  // The values can use what the function has declared so far.
  E->setKnown(Property::Type);
  ask(E, Property::Value, [&] { computeEnumValues(E); });
}

void Sema::checkLocalAlias(AliasDeclStmt *S) {
  // Resolved for each function made from a template, whose arguments it
  // can depend on.
  const AliasDecl *A = S->getDecl();
  QualType T;
  if (A->getTarget()) { // null after a syntax error
    llvm::SaveAndRestore<const Decl *> Its(Resolving, A);
    T = resolveType(A->getTarget(), /*AllowAuto=*/false,
                    /*AllowFunction=*/true);
  }
  // Declared after an error too, so that its uses are not reported.
  auto *Local = Ctx.create<TypeAliasDecl>(A->getName(), A->getNameLoc(), T);
  Local->setAttributes(A->getAttributes());
  declare(Local);
}

void Sema::checkLocalUsing(UsingDecl *U) {
  if ((!U->isBuiltin() && !resolveUsing(U)) ||
      rejectStatementName(U->getName(), U->getNameLoc()))
    return;
  Decl *D = U->isBuiltin() ? U : U->getTarget();
  auto [It, New] = CurScope->Names.try_emplace(U->getName(), D);
  // Functions of several modules are overloads of each other; a function
  // is only ever in a block because of a using-declaration.
  if (!New && It->second != D &&
      !(U->isBuiltin() && isa<UsingDecl>(It->second)) &&
      !(isFunctionOrTemplate(D) && isFunctionOrTemplate(It->second))) {
    error(U->getNameLoc(), "redefinition of '" + U->getName() + "'");
    note(It->second->getNameLoc(), "previous definition is here");
    return;
  }
  if (isFunctionOrTemplate(D))
    CurScope->Usings.push_back(U);
}

void Sema::checkUsingNamespace(const UsingNamespaceStmt *S) {
  const ModuleDecl *Mod;
  if (findModule(S->getQualifier(), S->getNameRange(), Mod))
    CurScope->Namespaces.push_back(Mod);
}

void Sema::checkUsingEnum(UsingEnumStmt *S) {
  const TypeRepr *Repr = S->getTypeRepr();
  QualType T = resolveType(Repr).withoutConst();
  if (!T)
    return;
  if (!T->isEnum()) {
    error(Repr->getRange().Start,
          "'using enum' takes the name of an enum, and '" + toString(T) +
              "' is not one",
          Repr->getRange());
    return;
  }
  auto *E = const_cast<EnumDecl *>(T->getEnumDecl());
  completeEnum(E);
  for (EnumeratorDecl *Name : E->getEnumerators()) {
    auto [It, New] = CurScope->Names.try_emplace(Name->getName(), Name);
    if (New || It->second == Name)
      continue;
    error(S->getLoc(),
          "'using enum' brings in the name '" + Name->getName() + "' of '" +
              E->getName() + "', but this block has declared '" +
              Name->getName() + "' already",
          Repr->getRange());
    note(It->second->getNameLoc(), "it is declared here");
  }
}

const ConstValue *Sema::constantValue(const hir::Expr *E, QualType T) {
  auto Make = [&](ConstValue::Kind K) {
    auto *V = Ctx.create<ConstValue>();
    V->TheKind = K;
    return V;
  };
  if (const auto *Known = llvm::dyn_cast_or_null<hir::Const>(E);
      Known && !Known->isPlace())
    return Known->V;
  if (T->isInteger() || T->isBool() || T->isChar() || T->isEnum()) {
    if (!E)
      return Make(ConstValue::Zero);
    std::optional<llvm::APSInt> Value = evaluate(E).Value;
    if (!Value)
      return nullptr;
    ConstValue *V = Make(ConstValue::Int);
    V->Int64 = Value->getZExtValue();
    return V;
  }
  if (!T->isRecord() && (!E || E->K == hir::Kind::Zero))
    return T->isReference() ? nullptr : Make(ConstValue::Zero);
  if (T->isPointer()) {
    if (const auto *C = dyn_cast<hir::Convert>(E))
      E = C->From;
    if (E->K == hir::Kind::Null)
      return Make(ConstValue::Zero);
    // c"text": where the characters are.
    if (E->K != hir::Kind::String)
      return nullptr;
    ConstValue *V = Make(ConstValue::String);
    V->Digits = Ctx.copyString(cast<hir::String>(E)->Bytes);
    return V;
  }
  if (T->isFloating()) {
    // A literal, with a sign perhaps.
    bool Negative = false;
    for (; isa<hir::Unary>(E); E = cast<hir::Unary>(E)->X)
      Negative = !Negative;
    const auto *Literal = dyn_cast<hir::Float>(E);
    if (!Literal)
      return nullptr;
    ConstValue *V = Make(ConstValue::Float);
    V->Digits = Ctx.copyString((Negative ? "-" : "") + Literal->Digits.str());
    return V;
  }
  if (!T->isRecord())
    return nullptr;
  // A class without constructors: its members, each a constant. One
  // with constructors would take running them here.
  const RecordDecl *R = T->getRecordDecl();
  // "text": the two members of a std::string_view, where the characters
  // are and how many (Sema::stringViewClass).
  if (E && E->K == hir::Kind::StringView) {
    ConstValue *Chars = Make(ConstValue::String);
    Chars->Digits = Ctx.copyString(cast<hir::String>(E)->Bytes);
    ConstValue *Size = Make(ConstValue::Int);
    Size->Int64 = Chars->Digits.size();
    ConstValue *V = Make(ConstValue::Aggregate);
    V->Members = Ctx.copyArray<const ConstValue *>({Chars, Size});
    return V;
  }
  // Another constant: the same value.
  if (const auto *C = llvm::dyn_cast_or_null<hir::Copy>(E)) {
    const auto *G = dyn_cast<hir::Global>(C->Place);
    const FunctionDecl *Ctor = copyOrMoveConstructor(
        R, C->IsMove ? InitSource::Move : InitSource::Copy);
    // Not a constinit variable: what it holds can have changed. Nor a
    // reference, whose value is an address. Nor a value with a mutable
    // member, which is not a part of the constant: copying it is an error
    // the computation reports. Nor what a constructor that is written makes
    // of the other.
    return G && G->V->isConstexpr() && G->V->getType() &&
                   !G->V->getType()->isReference() &&
                   !hasMutableMember(G->V->getType()) &&
                   (!Ctor || Ctor->isDefaulted() || Ctor->isImplicit())
               ? G->V->getValue()
               : nullptr;
  }
  if (!R->isValid() || R->isUnion() || R->hasConstructors() ||
      R->needsDestruction())
    return nullptr;
  llvm::ArrayRef<hir::Expr *> Given;
  if (const auto *A = llvm::dyn_cast_or_null<hir::Aggregate>(E))
    Given = A->Members;
  else if (E && E->K != hir::Kind::Default)
    return nullptr;
  // The default values of the members of a class made from a template
  // are checked when the class is first used for an object.
  if (R->isInstantiated())
    askDefaultMemberInits(R);
  llvm::SmallVector<const ConstValue *, 8> Members;
  for (const FieldDecl *F : R->getFields()) {
    const ConstValue *Member;
    if (QualType FT = F->getType(); FT->isArray()) {
      // std::array: an Aggregate of its elements, the values and then
      // what an element is without one; all zero is Zero.
      QualType Elem = FT->getElementType();
      const ConstValue *Rest = nullptr;
      if (Given.size() < FT->getArraySize() &&
          !(Rest = constantValue(nullptr, Elem)))
        return nullptr;
      llvm::SmallVector<const ConstValue *, 16> Elements;
      bool AllZero = !Rest || Rest->TheKind == ConstValue::Zero;
      for (const hir::Expr *Value : Given) {
        const ConstValue *Element = constantValue(Value, Elem);
        if (!Element)
          return nullptr;
        AllZero &= Element->TheKind == ConstValue::Zero;
        Elements.push_back(Element);
      }
      if (AllZero) {
        Members.push_back(Make(ConstValue::Zero));
        continue;
      }
      Elements.resize(FT->getArraySize(), Rest);
      ConstValue *All = Make(ConstValue::Aggregate);
      All->Members = Ctx.copyArray<const ConstValue *>(Elements);
      Members.push_back(All);
      continue;
    }
    const hir::Expr *Value =
        F->getIndex() < Given.size() ? Given[F->getIndex()] : nullptr;
    if (!Value && F->getDefaultInit()) {
      // Checked with the class, which keeps what it means.
      Value = R->getCode() ? R->getCode()->defaultOf(F) : nullptr;
      if (!Value)
        return nullptr;
    }
    Member = constantValue(Value, F->getType());
    if (!Member)
      return nullptr;
    Members.push_back(Member);
  }
  ConstValue *V = Make(ConstValue::Aggregate);
  V->Members = Ctx.copyArray<const ConstValue *>(Members);
  return V;
}

const ConstValue *Sema::variableValue(const VarDecl *V, const hir::Expr *Init,
                                      QualType T, const llvm::Twine &What,
                                      RunOptions Options) {
  if (const ConstValue *Value = constantValue(Init, T))
    return Value;
  if (V->isConstexpr() && Init && reportUnknown(evaluate(Init)))
    return nullptr;
  return Init ? runConstant(Init, T, What, Options) : nullptr;
}

bool Sema::checkGlobal(VarDecl *V, llvm::SMLoc Loc) {
  if (V->isInvalid())
    return false;
  // A constant of a class made from a template belongs to no module: what
  // working it out looks up is a dependency of whoever uses it.
  if (const RecordDecl *R = V->getParentClass(); R && R->isInstantiated())
    noteInstance(V);
  // Being worked out, but its type is known (checkLocalVar): what uses it
  // is checked, and reading the value is an error when it is computed.
  if (V->isAsked(Property::Value) && V->getType())
    return true;
  return ask(V, Property::Value, [&] { workOutGlobal(V); }, Loc) &&
         !V->getType().isNull();
}

void Sema::workOutGlobal(VarDecl *V) {
  {
    // In the module and the file it is written in, whoever asks first,
    // and as code of its own: not part of the function that names it.
    ContextSwitch Switch(*this);
    CurModule = const_cast<ModuleDecl *>(V->getModule());
    CurFile = V->getFile();
    CodeRecord Record(/*NumLocals=*/1);
    CurUses = Deps ? &Deps->of(V) : nullptr;
    InstantiationDepth = Switch.outer().InstantiationDepth;
    // The scope the variable is declared in while it is checked; at
    // namespace scope it has been declared.
    Scope Own(CurScope);

    // A constant of a class sees the names of the class, and in one made
    // from a template what the template parameters stand for.
    inClassOf(V->getParentClass(), [&] {
    llvm::SaveAndRestore<UseSet *> OwnUses(CurUses,
                                           Deps ? &Deps->of(V) : nullptr);
    llvm::SaveAndRestore<CodeRecord *> OwnBody(Body, &Record);
    // A lambda in it is named after it (ClosureInfo::Variable).
    llvm::SaveAndRestore<const VarDecl *> InVariable(LambdaVariable, V);
    llvm::SaveAndRestore<const Decl *> Its(Resolving, V);
    llvm::SaveAndRestore<const CodeRecord *> InBody(LambdaBody, &Record);
    llvm::SaveAndRestore<Scope *> Around(AroundPiece, CurScope);
    llvm::SaveAndRestore<unsigned> Compiling(CompileTimeOnly,
                                             CompileTimeOnly + 1);
    bool DeclaresFunction = false;
    if (V->getTypeRepr() && V->getInitArgs().empty() &&
        !findPlaceholder(V->getTypeRepr()))
      if (QualType T = resolveType(V->getTypeRepr(), /*AllowAuto=*/false,
                                   /*AllowFunction=*/true);
          T && T->isFunction()) {
        // "using F = void(); F f;"
        DeclaresFunction = true;
        error(V->getNameLoc(),
              "'" + toString(T) + "' is a function type; a function is "
              "declared with its parameters written out, and a pointer to "
              "one has the type '" + toString(Ctx.getPointerType(T)) + "'");
      }
    if (DeclaresFunction) {
    } else if (!V->isConstexpr() && !V->isConstinit()) {
      // Spec §3.3: no code runs before main, so that the order in which
      // modules are initialized can never matter.
      error(V->getNameLoc(),
            "a variable at namespace scope has its value worked out when "
            "the program is compiled, so that no code runs before 'main': "
            "write 'constinit' for a variable, 'constexpr' for a constant");
    } else {
      const hir::Declare *Typed = checkLocalVar(V);
      const VarInfo &Var = Record.var(V);
      QualType Ty = Var.Ty;
      // Whether there is a value or not, the variable has its type.
      if (Ty)
        V->setType(V->isConstexpr() ? Ty.withConst() : Ty);
      if (Typed && Ty && !Record.typed().Broken) {
        std::string What =
            (V->isConstinit() ? "the first value of '" : "the value of '") +
            V->getName().str() + "'";
        const ConstValue *Value;
        if (!Ty->isReference()) {
          RunOptions Options;
          Options.Constinit = V->isConstinit();
          Options.Result = V;
          Value = variableValue(V, Typed->Init, Ty, What, Options);
        } else if ((Value = referenceValue(V, Typed->Init, What,
                                           /*Lasting=*/true)) &&
                   Var.StaticObject) {
          // The address of the temporary, which lives as long as the
          // program does.
          V->setTemporary(Var.StaticObject, Value);
          auto *Address = Ctx.create<ConstValue>();
          Address->TheKind = ConstValue::Address;
          Address->Var = V;
          Address->Temporary = true;
          if (Var.StaticObject->isRecord())
            Address->Path =
                pathOfFields(Var.StaticObject->getRecordDecl(), Var.BoundPath);
          Value = Address;
        }
        // If there is none, it has been said why.
        if (Value)
          V->setValue(Value);
      }
    }
    });
  }
  // The module of the constant depends on what working it out looked up;
  // for one made from a template see checkGlobal.
  if (Deps && !(V->getParentClass() && V->getParentClass()->isInstantiated())) {
    const UseSet &Own = Deps->of(V);
    UseSet &Module = Deps->of(V->getModule());
    Module.addAll(Own);
  }
  // One of an imported module that nothing had named when the module was
  // checked.
  if (V->getModule() != CheckedModule)
    keepFunctionsIn(*V->getModule(), {V->getValue(), V->getTemporaryValue()});
}

void Sema::checkStaticAssert(StaticAssertStmt *A) {
  hir::Expr *Typed;
  {
    llvm::SaveAndRestore<unsigned> Compiling(CompileTimeOnly,
                                             CompileTimeOnly + 1);
    Typed = buildTyped(A->getCond(), FullExprUse::Condition);
  }
  if (!Typed)
    return;
  std::optional<llvm::APSInt> Cond =
      evaluateConstant(Typed, "the condition of a static_assert");
  if (Cond && !Cond->getBoolValue())
    valueError(A->getLoc(),
               A->getMessage().empty()
                   ? llvm::Twine("static assertion failed")
                   : "static assertion failed: " + A->getMessage(),
               A->getCond()->getRange());
}

/// The members and bases from the temporary E is in to the object at E.
static void appendBoundPath(const hir::Expr *E,
                            llvm::SmallVectorImpl<const FieldDecl *> &Path) {
  if (const auto *B = dyn_cast<hir::Base>(E)) {
    appendBoundPath(B->Object, Path);
    B->Object->Ty->getRecordDecl()->findBasePath(B->Ty->getRecordDecl(), Path);
  } else if (const auto *F = dyn_cast<hir::Field>(E)) {
    appendBoundPath(F->Object, Path);
    Path.push_back(F->F);
  }
}

const TemplateDecl *Sema::findOwnTupleSize(const RecordDecl *R,
                                           llvm::SMLoc Loc) {
  const ModuleDecl *Std = importedStd();
  if (!Std || R->getModule() == Std)
    return nullptr;
  noteName(Std, "tuple_size");
  auto *T = llvm::dyn_cast_if_present<TemplateDecl>(
      Std->Names.lookup("tuple_size"));
  if (!T || !T->isClassTemplate())
    return nullptr;
  askSpecializations("tuple_size");
  TemplateArg Arg(R->getType());
  for (const ASTContext::Instantiation &I : Ctx.getInstantiations(T))
    if (llvm::ArrayRef<TemplateArg>(I.Args) == llvm::ArrayRef(Arg))
      return T;
  const TemplateDecl *Partial = nullptr;
  llvm::SmallVector<TemplateArg, 4> PartialArgs;
  return choosePartialSpecialization(T, Arg, Loc, Partial, PartialArgs) &&
                 Partial
             ? T
             : nullptr;
}

void Sema::checkBindings(VarDecl *V) {
  llvm::ArrayRef<VarDecl *> Names = V->getBindings();
  QualType Object = Body->var(V).Ty.getNonReferenceType();
  llvm::SMLoc Loc = V->getNameLoc();
  std::string TypeName = toString(Object.withoutConst());
  if (!Object->isRecord()) {
    error(Loc, "a structured binding names the members of an object of a "
               "class, and the initializer has type '" + TypeName + "'");
    return;
  }
  const RecordDecl *R = Object->getRecordDecl();
  completeClass(R);
  if (!R->isValid())
    return;
  if (R->isClosure()) {
    error(Loc, "a structured binding cannot take a lambda apart: what it "
               "captures has no order the program can rely on");
    return;
  }
  if (R->isUnion()) {
    error(Loc, "a structured binding cannot take a union apart: '" +
                   TypeName + "' holds one of its members at a time");
    return;
  }
  if (const TemplateDecl *T = findOwnTupleSize(R, Loc)) {
    error(Loc, "'std::tuple_size' is specialized for '" + TypeName +
                   "', so C++ would call 'get<I>' for each name; in Kern a "
                   "structured binding only names members (spec §3.5). "
                   "Return a struct or a 'std::tuple' of the parts from a "
                   "function, and bind to that");
    note(T->getNameLoc(), "'std::tuple_size' is declared here");
    return;
  }

  // The members are all in one class: that of the object, or one base.
  llvm::SmallVector<const RecordDecl *, 2> Holders;
  auto Collect = [&](auto &Self, const RecordDecl *C) -> void {
    for (const FieldDecl *F : C->getFields()) {
      if (F->isBase()) {
        if (const RecordDecl *Base = RecordDecl::classOf(F))
          Self(Self, Base);
      } else if (!llvm::is_contained(Holders, C)) {
        Holders.push_back(C);
      }
    }
  };
  Collect(Collect, R);
  if (Holders.empty()) {
    error(Loc, "'" + TypeName + "' has no data members to name");
    note(R->getNameLoc(), "'" + R->getName() + "' is declared here");
    return;
  }
  if (Holders.size() > 1) {
    error(Loc, "the data members of '" + TypeName + "' are in more than one "
               "class, '" + Holders[0]->getName() + "' and '" +
                   Holders[1]->getName() + "', so a structured binding "
                   "cannot take it apart");
    note(R->getNameLoc(), "'" + R->getName() + "' is declared here");
    return;
  }
  const RecordDecl *Holder = Holders[0];
  for (const FieldDecl *F : Holder->getFields())
    if (F->getAnonymousUnion()) {
      error(Loc, "a structured binding cannot take '" + TypeName +
                     "' apart: it has a union without a name, which holds "
                     "one of its members at a time");
      note(F->getNameLoc(), "the union is here");
      return;
    }
  if (!checkUnambiguousBase(R, Holder, Loc))
    return;
  llvm::SmallVector<const FieldDecl *, 4> Fields;
  for (const FieldDecl *F : Holder->getFields()) {
    if (F->isBase())
      continue;
    if (!askNamedField(F, Loc))
      return;
    if (!F->getType())
      return; // reported where it is declared
    Fields.push_back(F);
  }
  // The elements of std::array are its members, as far as anyone who uses
  // it can tell.
  const FieldDecl *Storage =
      Fields.size() == 1 && Fields[0]->getType()->isArray() ? Fields[0]
                                                            : nullptr;
  uint64_t Count =
      Storage ? Storage->getType()->getArraySize() : Fields.size();
  for (const FieldDecl *F : Fields)
    if (!Storage && !isAccessibleHere(Holder, F->getAccess(), R, R)) {
      error(Loc, "a structured binding cannot take '" + TypeName +
                     "' apart here: its data member '" + F->getName() +
                     "' is " + getSpelling(F->getAccess()));
      note(F->getNameLoc(), "'" + F->getName() + "' is declared here");
      return;
    }
  if (Count != Names.size()) {
    error(Loc, "'" + TypeName + "' has " + llvm::Twine(Count) +
                   (Storage ? " element" : " data member") +
                   (Count == 1 ? "" : "s") + ", and " +
                   llvm::Twine(Names.size()) +
                   (Names.size() == 1 ? " name is" : " names are") +
                   " given; a structured binding names every one");
    if (!Storage)
      note(Holder->getNameLoc(),
           "'" + Holder->getName() + "' is declared here");
    return;
  }
  for (size_t I = 0; I != Names.size(); ++I) {
    const FieldDecl *F = Storage ? Storage : Fields[I];
    // As "e.m" would be: a member of a const object is const, except for
    // a mutable one and for what a reference member refers to.
    QualType Ty = F->getType();
    if (!Ty->isReference()) {
      Ty = getBaseElementType(Ty);
      if (Object.isConst() && !F->isMutable())
        Ty = Ty.withConst();
    }
    auto *Bound = Ctx.create<BindingInfo>();
    Bound->Name = Names[I];
    Bound->Ty = Ty;
    Bound->Class = R;
    Bound->Field = F;
    Bound->Element = Storage ? unsigned(I) : 0;
    Body->var(Names[I]).Ty = Ty;
    Body->var(Names[I]).Binding = Bound;
  }
}

hir::Declare *Sema::checkLocalVar(VarDecl *V, QualType ListType) {
  // After errors, a local left without a type, also silently because of
  // an error reported before, or of a class an error left invalid, cannot
  // be run, nor can the body it is in.
  llvm::scope_exit NoteUnsound([&] {
    if (Diags.hasErrors() &&
        (!isSoundType(Body->var(V).Ty) ||
         llvm::any_of(V->getBindings(), [&](const VarDecl *Name) {
           return !isSoundType(Body->var(Name).Ty);
         })))
      markBroken();
  });
  // Whatever goes wrong, the name is declared at the end, so that later uses
  // do not each report "undeclared name" on top of the real error. A null
  // type tells those uses to stay quiet.
  struct DeclareOnExit {
    Sema &S;
    VarDecl *V;
    ~DeclareOnExit() {
      if (!V->getBindings().empty() && S.Body->var(V).Ty)
        S.checkBindings(V);
      S.declare(V);
    }
  } DeclareLast{*this, V};
  // A variable at namespace scope or in a class is declared before any of
  // them is checked, so it can name itself, as in "Node n{1, &n}".
  if (!V->isGlobal())
    Initializing.push_back(V);
  llvm::scope_exit Initialized([&] {
    if (!V->isGlobal())
      Initializing.pop_back();
  });
  // A constexpr variable's value is computed while compiling.
  llvm::SaveAndRestore<unsigned> Compiling(
      CompileTimeOnly, CompileTimeOnly + (V->isConstexpr() ? 1 : 0));
  // The parser reported what is wrong with it; what it is initialized with
  // may have errors of its own.
  TypedChecker C(*this, typedBody());
  auto Fail = [&]() -> hir::Declare * {
    C.finish(nullptr);
    return nullptr;
  };
  if (V->isInvalid()) {
    checkStandalone(V->getInitArgs());
    return nullptr;
  }
  // "auto [a, b] = {1, 2};": there is no object to take apart, in C++
  // either.
  if (!V->getBindings().empty() && V->getInitArgs().size() == 1)
    if (const auto *L = dyn_cast<InitListExpr>(V->getInitArgs()[0]);
        L && L->isBracedList()) {
      error(L->getLoc(),
            "a structured binding takes an object apart, and a list alone is "
            "not one; write its type in front, as in '= T{...}'",
            L->getRange());
      return nullptr;
    }

  QualType Declared =
      resolveOrDeduceType(V->getTypeRepr(), V->getInitArgs(),
                          /*AllowAuto=*/true, /*Site=*/nullptr,
                          V->getInitStyle() == VarDecl::InitStyle::Copy);
  if (!Declared)
    return nullptr;
  llvm::ArrayRef<Expr *> Args = V->getInitArgs();

  // A variable at namespace scope or of a class can be named in its own
  // value, and in the values that one names, before its value is known,
  // as in C++ ("constexpr Node n{&n, 1};"): its type is written. Reading
  // its value there is an error, reported by whatever reads it.
  if (V->isGlobal()) {
    QualType Written = Declared->isReference() ? Declared->getReferent()
                                               : Declared;
    if (!hasPlaceholder(Written) &&
        !isa<DecltypeTypeRepr>(V->getTypeRepr()))
      V->setType(Declared->isReference()
                     ? Declared
                 : V->isConstexpr() || Declared.isConst()
                     ? Declared.withoutConst().withConst()
                     : Declared.withoutConst());
  }

  // What the initializer is, once it has been looked at to find the type.
  Operand First;
  auto CannotDeduce = [&](const char *What) {
    QualType InitTy = First.type();
    if (!InitTy->isVoid() && !InitTy->isNullPtr())
      return false;
    error(First.loc(),
          llvm::Twine("cannot deduce a ") + What +
              " type from an initializer of type '" + toString(InitTy) + "'",
          First.range());
    return true;
  };

  // "decltype(auto) x = e;": the type is decltype(e), and from there on
  // it is as if it were written.
  if (const auto *D = dyn_cast<DecltypeTypeRepr>(V->getTypeRepr());
      D && D->isAuto()) {
    if (V->getInitStyle() != VarDecl::InitStyle::Copy || untypedList(Args[0])) {
      error(V->getNameLoc(), "a variable declared 'decltype(auto)' needs "
                             "an initializer of the form '= value'");
      return nullptr;
    }
    First = C.settle(C.check(Args[0]));
    if (!First || CannotDeduce("variable"))
      return Fail();
    Declared = decltypeOf(First);
    if (!Declared || !checkPlaceholder(D, Declared, First.loc(), First.range()))
      return Fail();
  }

  // A reference is another name for an existing object, so there is nothing
  // to initialize: it is bound, once, to the object its initializer names.
  if (!requireComplete(Declared, nullptr))
    return nullptr;
  if (Declared->isReference()) {
    if (Args.size() != 1) {
      error(V->getNameLoc(),
            Args.size() > 1
                ? "reference '" + V->getName() + "' is bound to one object, "
                  "and " + llvm::Twine(Args.size()) + " values are given"
                : "reference '" + V->getName() + "' must be bound to an "
                  "object where it is declared");
      return nullptr;
    }
    QualType Referent = Declared->getReferent();
    if (!First)
      First = C.check(Args[0]);
    if (hasPlaceholder(Referent)) {
      // The hidden variable of "for (T x : {a, b})" is told its type.
      First = C.settle(First, ListType);
      // "auto&" takes the object's type as it is, const included;
      // "const auto&" adds const.
      if (!First || CannotDeduce("reference"))
        return Fail();
      // "auto&&" takes anything, like "T&&" in a function template: for
      // an object still in use it is an ordinary reference to it, for a
      // value given up an rvalue reference.
      bool Forwarding = Declared->isRValueReference() &&
                        !Referent.isConst() && !Referent->isPointer();
      if (Declared->isRValueReference() && !Forwarding && First.isLValue()) {
        error(First.loc(),
              "'" + toString(Declared) +
                  "' cannot be bound to an object "
                  "that is still in use; write '" +
                  toString(Ctx.getReferenceType(Referent)) + "'",
              First.range());
        return Fail();
      }
      QualType Auto;
      QualType Object = deducePlaceholder(Referent, First.type(), Auto);
      if (!Object) {
        error(First.loc(),
              "'" + V->getName() + "' is declared '" + toString(Declared) +
                  "', a reference to a pointer, and its initializer has type "
                  "'" +
                  toString(First.type()) + "'",
              First.range());
        return Fail();
      }
      if (Forwarding && First.isLValue())
        Auto = Ctx.getReferenceType(Auto);
      if (!checkPlaceholder(V->getTypeRepr(), Auto, First.loc(), First.range()))
        return Fail();
      Declared = Ctx.getReferenceType(Object, Declared->isRValueReference() &&
                                                  !First.isLValue());
    }
    // What is made only to bind to it is made as the reference has it;
    // a part of "f().m" was made before, by f.
    const hir::Expr *Before =
        First.isPlace() ? hir::wholeObject(First.E) : nullptr;
    hir::Expr *Init = C.finish(C.initialize(First, Declared));
    if (!Init)
      return nullptr;
    VarInfo &Var = Body->var(V);
    // Bound to a temporary or to a member or base of one, the reference
    // keeps the whole temporary alive ([class.temporary]/6), for a static
    // one to the end of the program; the path leads from it to the object
    // the reference names.
    if (const auto *Temp = dyn_cast<hir::Temp>(hir::wholeObject(Init))) {
      llvm::SmallVector<const FieldDecl *, 4> Path;
      appendBoundPath(Init, Path);
      Var.BoundPath = Ctx.copyArray(llvm::ArrayRef<const FieldDecl *>(Path));
      // A reference to const makes a const one (C++ [dcl.init.ref]), and a
      // constant expression can read it then.
      Var.StaticObject = Temp->Init->Ty.withoutConst();
      if ((V->isConstexpr() || V->isConstinit()) && Temp != Before &&
          Declared->getReferent().isConst())
        Var.StaticObject = Var.StaticObject.withConst();
    }
    // "const std::initializer_list<T>& l = {...};": the elements live as
    // long as the list does.
    if (isListOnStack(Init))
      V->setKeepsTemporaries();
    Var.Ty = Declared;
    if (V->isStaticLocal()) {
      checkStaticLocal(V, Init);
      if (!Var.Ty)
        return nullptr;
    } else if (V->isConstexpr() && !V->isGlobal()) {
      // What it is bound to has to be known while compiling, as in C++;
      // the program binds it as any other reference.
      if (const ConstValue *Bound =
              referenceValue(V, Init, "the initializer of a constexpr variable",
                             /*Lasting=*/false)) {
        LocalConstants.push_back({V, Bound, Declared});
        Var.Constant = Bound;
      }
    }
    return typedVariable(V, Var.StaticInit ? nullptr : Init);
  }

  bool IsAuto = hasPlaceholder(Declared);
  bool IsConst = Declared.isConst() || V->isConstexpr();

  if (Declared->isVoid()) {
    error(V->getLoc(), "a variable cannot have type 'void'");
    return nullptr;
  }

  QualType Ty;
  hir::Expr *Init = nullptr;

  if (IsAuto) {
    // "auto x{1};" is not allowed (spec §3.2).
    if (V->getInitStyle() != VarDecl::InitStyle::Copy) {
      error(V->getNameLoc(), "a variable declared 'auto' needs an initializer "
                             "of the form '= value'");
      return nullptr;
    }
    if (untypedList(Args[0])) {
      error(Args[0]->getLoc(),
            "'auto " + V->getName() + " = {...}' is not allowed: in C++ it "
            "makes '" + V->getName() + "' a std::initializer_list, which is "
            "rarely what was meant (spec §3.2); write the type",
            Args[0]->getRange());
      return nullptr;
    }
    First = C.settle(C.check(Args[0]));
    if (!First || CannotDeduce("variable"))
      return Fail();
    QualType Auto;
    Ty = deducePlaceholder(Declared, First.type().withoutConst(), Auto)
             .withoutConst();
    if (!Ty) {
      error(First.loc(),
            "'" + V->getName() + "' is declared '" +
                toString(Declared.withoutConst()) +
                "', a pointer, and its "
                "initializer has type '" +
                toString(First.type()) + "'",
            First.range());
      return Fail();
    }
    if (!checkPlaceholder(V->getTypeRepr(), Auto, First.loc(), First.range()) ||
        !requireConcrete(Ty, V->getNameLoc()))
      return Fail();
    // The types match by construction; this checks that a class object
    // may be copied.
    Init = C.finish(C.initialize(First, Ty));
    if (!Init)
      return nullptr;
  } else {
    Ty = Declared.withoutConst();
    if (!requireConcrete(Ty, V->getNameLoc()))
      return nullptr;
    // "T x;" for a class with constructors calls the one without
    // parameters, exactly like "T x{};".
    VarDecl::InitStyle Style = V->getInitStyle();
    if (Style == VarDecl::InitStyle::None && Ty->isRecord() &&
        Ty->getRecordDecl()->hasConstructors())
      Style = VarDecl::InitStyle::Direct;
    switch (Style) {
    case VarDecl::InitStyle::None:
      if (Ty->isRecord() && Ty->getRecordDecl()->hasVirtualBases()) {
        reportNoDefaultConstructor(Ty->getRecordDecl(), V->getNameLoc());
        return nullptr;
      }
      // A scalar must be given a value. A class object may be created
      // without one if all of its members have default values (spec §3.2).
      if (!Ty->isRecord()) {
        error(V->getNameLoc(), "variable '" + V->getName() +
                                   "' must be initialized; write '" +
                                   V->getName() + "{}' for a zero value");
        return nullptr;
      }
      if (Ty->getRecordDecl()->isUnion() &&
          !Ty->getRecordDecl()->hasConstructors() &&
          findUninitializedField(Ty->getRecordDecl())) {
        error(V->getNameLoc(),
              "variable '" + V->getName() + "' must be initialized: nothing "
              "says which member of union '" + Ty->getRecordDecl()->getName() +
                  "' it holds; write '" + V->getName() +
                  "{value}' to give its first member a value, or '" +
                  V->getName() + "{}' for zero");
        return nullptr;
      }
      if (const FieldDecl *F = findUninitializedField(Ty->getRecordDecl());
          F && F->isArray()) {
        // "std::array<int32_t, 3> a;", which C++ leaves unknown.
        error(V->getNameLoc(),
              "variable '" + V->getName() + "' must be initialized: the "
              "elements of '" + toString(Ty) + "' have no default value; "
              "write '" + V->getName() + "{}' to make them zero, or give "
              "them values: '" + V->getName() + "{a, b, ...}'");
        return nullptr;
      } else if (F && Ty->getRecordDecl()->isClosure()) {
        error(V->getNameLoc(),
              "variable '" + V->getName() + "' must be initialized: the "
              "closure type of a lambda that captures variables has no "
              "default constructor; copy another object of it");
        return nullptr;
      } else if (const FunctionDecl *Blocked =
                     F ? findBlockedDefault(F) : nullptr) {
        error(V->getNameLoc(), "variable '" + V->getName() +
                                   "' must be initialized: the "
                                   "default constructor of " +
                                   describeFieldOf(Ty->getRecordDecl(), F) +
                                   " is " + getSpelling(Blocked->getAccess()));
        note(Blocked->getNameLoc(), "it is declared here");
        return nullptr;
      } else if (F && F->isBase()) {
        error(V->getNameLoc(),
              "variable '" + V->getName() + "' must be initialized: its " +
                  describeField(F) + " " +
                  lacksDefault(F->getType()->getRecordDecl()));
        note(F->getNameLoc(), "the base class is named here");
        return nullptr;
      } else if (const FieldDecl *Ref =
                     F ? findUnboundReference(Ty->getRecordDecl()) : nullptr) {
        error(V->getNameLoc(),
              "variable '" + V->getName() + "' must be initialized: "
              "reference member '" + Ref->getName() +
                  "' has to be bound to an object");
        note(Ref->getNameLoc(),
             "member '" + Ref->getName() + "' is declared here");
        return nullptr;
      } else if (F) {
        error(V->getNameLoc(),
              "variable '" + V->getName() + "' must be initialized: member '" +
                  F->getName() + "' has no default value; write '" +
                  V->getName() + "{}' to zero the members without one");
        note(F->getNameLoc(), "member '" + F->getName() + "' is declared here");
        return nullptr;
      }
      // Default arguments of a constructor are used at the variable.
      Init = C.finish(typedDefault(Ty, V->getNameLoc()));
      break;
    case VarDecl::InitStyle::Direct:
      if (Ty->isRecord()) {
        // "T x{a, b};" is checked, and later compiled, as "T x = T{a, b};".
        auto *List = Ctx.create<InitListExpr>(
            nullptr, Args, llvm::SMRange(V->getNameLoc(), V->getRange().End));
        Init = C.finish(C.created(List, Ty));
        if (!Init)
          return nullptr;
        break;
      }
      // "T x{args...};"
      if (!expandArgs(Args))
        return nullptr;
      if (Args.empty())
        break; // T x{}; is zero-initialization
      if (Args.size() > 1) {
        error(Args[1]->getLoc(), "a variable of type '" + toString(Ty) +
                                     "' is initialized from a single value");
        return nullptr;
      }
      [[fallthrough]];
    case VarDecl::InitStyle::Copy: {
      // It may have been looked at already, for "decltype(auto)".
      if (!First)
        First = C.check(Args[0]);
      Init = C.finish(C.initialize(First, Ty));
      if (!Init)
        return nullptr;
      // "std::initializer_list<int32_t> l = {1, 2};": the elements live as
      // long as l, as in C++.
      if (isListOnStack(Init))
        V->setKeepsTemporaries();
      break;
    }
    }
  }

  if (!checkDestroy(Ty, V->getNameLoc()))
    return nullptr;
  markDestroyUsed(Ty);

  // The value of a constant is worked out here (ConstantEval.cpp, or by
  // running the code, spec §10). (What a constant at namespace scope can
  // be is up to checkGlobal, and one that is static to checkStaticLocal.)
  VarInfo &Var = Body->var(V);
  if (V->isConstexpr() && !V->isGlobal() && !V->isStaticLocal()) {
    // A value that cannot be worked out leaves the variable whole.
    Var.Constant = variableValue(V, Init, Ty,
                                 "the initializer of a constexpr variable", {});
    if (Var.Constant)
      LocalConstants.push_back({V, Var.Constant, Ty});
  }
  Var.Ty = IsConst ? Ty.withConst() : Ty;
  if (V->isStaticLocal()) {
    Var.StaticObject = Ty;
    checkStaticLocal(V, Init);
    if (!Var.Ty)
      return nullptr;
  }
  return typedVariable(V, Var.Constant || Var.StaticInit ? nullptr : Init);
}

const ConstValue *Sema::referenceValue(VarDecl *V, hir::Expr *Init,
                                       const llvm::Twine &What, bool Lasting) {
  const VarInfo &Var = Body->var(V);
  const auto *Temp = dyn_cast<hir::Temp>(hir::wholeObject(Init));
  if (!Temp) {
    return runConstant(Init, Var.Ty, What, {/*Constinit=*/!V->isConstexpr()});
  }
  llvm::SMLoc Loc = Temp->loc();
  llvm::SMRange Range = Temp->range();
  // As in C++ (clang: "reference to temporary is not a constant
  // expression").
  if (!Lasting) {
    valueError(Loc,
               What + " has to be a constant, and the temporary it is bound to "
                      "is made each time the code runs; bind it to a constant "
                      "outside every function, or make it 'static'",
               Range);
    return nullptr;
  }
  if (V->isConstexpr() && !Var.Ty->getReferent().isConst()) {
    valueError(Loc,
               What + " has to be a constant, and the temporary it is bound to "
                      "could be changed through it; write a reference to const",
               Range);
    return nullptr;
  }
  QualType T = Temp->Init->Ty.withoutConst();
  if (const ConstValue *Value = constantValue(Temp->Init, T))
    return Value;
  return runConstant(Temp->Init, T, What, {/*Constinit=*/!V->isConstexpr()});
}

llvm::ArrayRef<uint32_t>
Sema::pathOfFields(const RecordDecl *R,
                   llvm::ArrayRef<const FieldDecl *> Fields) {
  llvm::SmallVector<uint32_t, 4> Path;
  // A virtual base is not in the base whose member it is but in the whole
  // object, after its members: the innermost member of a class type (or
  // the object itself), at step WholeAt.
  const RecordDecl *Whole = R;
  size_t WholeAt = 0;
  for (const FieldDecl *F : Fields) {
    if (F->isVirtualBase()) {
      llvm::SmallVector<const RecordDecl *, 4> Virtual;
      Whole->getVirtualBases(Virtual);
      Path.resize(WholeAt);
      Path.push_back(uint32_t(Whole->getFields().size() +
                              (llvm::find(Virtual, RecordDecl::classOf(F)) -
                               Virtual.begin())));
    } else {
      Path.push_back(F->getIndex());
    }
    if (!F->isBase() && F->getType()->isRecord()) {
      Whole = F->getType()->getRecordDecl();
      WholeAt = Path.size();
    }
  }
  return Ctx.copyArray(llvm::ArrayRef<uint32_t>(Path));
}

void Sema::checkStaticLocal(VarDecl *V, const hir::Expr *Init) {
  VarInfo &Var = Body->var(V);
  QualType Ty = Var.Ty;
  describeStatic(V); // it may be named in its own first value
  if (V->keepsTemporaries()) {
    // The elements are made on the stack of the function, which they
    // would have to outlive.
    error(V->getNameLoc(),
          "a static std::initializer_list is not implemented yet: its "
          "elements would have to live as long as the program; use a "
          "std::array");
    Var.Ty = {};
    return;
  }
  // The storage has room for the one object, or the temporary the reference
  // is bound to, and not for what the members of those would keep alive.
  const auto *Held =
      Ty->isReference() ? dyn_cast<hir::Temp>(hir::wholeObject(Init)) : nullptr;
  const hir::Expr *Whole = Held ? Held->Init : Init;
  if (const hir::Temp *Bound = Whole ? firstKept(Whole) : nullptr) {
    error(Bound->loc(),
          llvm::Twine("a static ") +
              (Ty->isReference() && !Held
                   ? "reference that may be"
                   : "variable whose reference member is") +
              " bound to a temporary value is not implemented yet: the "
              "temporary would have to live as long as the program; store it "
              "in a static variable first",
          Bound->range());
    Var.Ty = {};
    return;
  }
  // A first value the compiler can work out is there when the program
  // starts, as for a variable at namespace scope: nothing is done when
  // control gets to the declaration. The same values as there (spec
  // §3.3); a reference is always bound when control gets there.
  const ConstValue *Value = nullptr;
  bool MustBeKnown = V->isConstinit() || V->isConstexpr();
  bool NeedsDestruction =
      Ty->isRecord() && Ty->getRecordDecl()->needsDestruction();
  if (Ty->isReference() && MustBeKnown) {
    // The address of the object it is bound to; bound to a temporary,
    // the temporary's value, which the storage holds.
    Value = referenceValue(V, const_cast<hir::Expr *>(Init),
                           "the first value of '" + V->getName() + "'",
                           /*Lasting=*/true);
    if (!Value) {
      Var.Ty = {};
      return;
    }
  } else if (!Ty->isReference() && (!NeedsDestruction || MustBeKnown)) {
    // As in C++, a first value that can be worked out while compiling is
    // (spec §10). A 'constinit' one has to be, and says why not. Of a
    // class that needs destruction, only one written so is: the first time
    // control gets here then only registers its destruction, and the
    // destructor may well do what the constructor did not.
    Value = variableValue(V, Init, Ty.withoutConst(),
                          "the first value of '" + V->getName() + "'",
                          {/*Constinit=*/!V->isConstexpr(),
                           /*Immediate=*/false, /*Quiet=*/!MustBeKnown});
  }
  if (V->isConstinit() && !Value) {
    Var.Ty = {};
    return;
  }
  Var.StaticInit = Value;
  describeStatic(V);
}

//===----------------------------------------------------------------------===//
// Statements
//===----------------------------------------------------------------------===//

hir::Block *Sema::checkSubstatement(Stmt *S, const Scope *Statement) {
  Scope Own(CurScope);
  Own.Statement = Statement;
  llvm::SmallVector<hir::Stmt *, 16> Typed;
  if (auto *C = dyn_cast<CompoundStmt>(S))
    for (Stmt *Child : C->getBody())
      Typed.push_back(checkStmt(Child));
  else
    Typed.push_back(checkStmt(S));
  auto *C = dyn_cast<CompoundStmt>(S);
  return typedBlock(Typed, S->getLoc(), C ? C->getCloseLoc() : llvm::SMLoc());
}

hir::Stmt *Sema::checkFor(ForStmt *F, const Scope *Range) {
  Scope Own(CurScope);
  hir::Stmt *Init = F->getInit() ? checkStmt(F->getInit()) : nullptr;
  hir::Expr *Cond = nullptr, *Next = nullptr;
  if (F->getCond())
    Cond = buildTyped(F->getCond(), FullExprUse::Condition);
  if (F->getInc())
    Next = buildTyped(F->getInc(), FullExprUse::Discarded);
  ++LoopDepth;
  hir::Stmt *Repeated;
  if (Range) {
    // "{ T x = *it; body }": the body cannot redeclare x.
    auto Each = cast<CompoundStmt>(F->getBody())->getBody();
    Scope LoopVar(CurScope);
    LoopVar.Statement = Range;
    hir::Stmt *Variable = checkStmt(Each[0]);
    Repeated = typedBlock({Variable, checkSubstatement(Each[1], Range)},
                          F->getBody()->getLoc());
  } else {
    Repeated = checkSubstatement(F->getBody(), &Own);
  }
  --LoopDepth;
  auto *Loop = makeTyped<hir::Loop>(hir::Loop::For, Cond, Next, Repeated,
                                    F->getLoc());
  Loop->Hint = F->getHint();
  return Init ? typedBlock({Init, Loop}, F->getLoc())
              : static_cast<hir::Stmt *>(Loop);
}

hir::Stmt *Sema::checkIf(IfStmt *If) {
  // The variable of "if (init; cond)" is visible in both branches and
  // nowhere else.
  Scope IfScope(CurScope);
  hir::Stmt *Init = If->getInit() ? checkStmt(If->getInit()) : nullptr;
  hir::Expr *Typed = nullptr;
  if (!If->isConsteval()) {
    llvm::SaveAndRestore<unsigned> Compiling(
        CompileTimeOnly, CompileTimeOnly + (If->isConstexpr() ? 1 : 0));
    Typed = buildTyped(If->getCond(), FullExprUse::Condition);
  }

  // "if constexpr": the branch that is not taken is no part of the
  // function. In an instantiation it is not checked either, which is
  // the point: it may be code that only works for other template
  // arguments. Code outside templates is the same for everybody who
  // compiles it, so there both branches have to be correct.
  bool CheckThen = true, CheckElse = true, TakeThen = false;
  if (If->isConstexpr()) {
    std::optional<llvm::APSInt> Cond =
        requireConstant(Typed, "the condition of 'if constexpr'");
    if (Cond) {
      TakeThen = Cond->getBoolValue();
      Body->setSo(If, TakeThen);
      if (InInstantiation)
        (TakeThen ? CheckElse : CheckThen) = false;
    }
  }
  // The branch of "if consteval" that runs while compiling.
  auto Branch = [&](bool Then) -> hir::Stmt * {
    bool Compiling =
        (If->getIfKind() == IfStmt::IfKind::Consteval && Then) ||
        (If->getIfKind() == IfStmt::IfKind::NotConsteval && !Then);
    if (Compiling)
      CompileTimeBranches.push_back(Body);
    hir::Stmt *Part =
        checkSubstatement(Then ? If->getThen() : If->getElse(), CurScope);
    if (Compiling)
      CompileTimeBranches.pop_back();
    return Part;
  };
  hir::Stmt *Then = CheckThen ? Branch(true) : nullptr;
  hir::Stmt *Else = If->getElse() && CheckElse ? Branch(false) : nullptr;
  if (If->isConstexpr())
    return typedBlock({Init, TakeThen ? Then : Else}, If->getLoc());
  auto *Choice = makeTyped<hir::If>(If->getIfKind() == IfStmt::IfKind::Consteval
                                        ? hir::If::Compiling
                                    : If->isConsteval() ? hir::If::Running
                                                        : hir::If::Condition,
                                    Typed, Then, Else, If->getLoc());
  Choice->Hint = If->getHint();
  return Init ? typedBlock({Init, Choice}, If->getLoc())
              : static_cast<hir::Stmt *>(Choice);
}

hir::Stmt *Sema::checkDecl(DeclStmt *S, QualType ListType) {
  hir::Declare *D = checkLocalVar(S->getVar(), ListType);
  if (D) {
    D->Loc = S->getLoc();
    nameTypedBindings(D);
  }
  return D;
}

hir::Stmt *Sema::checkRangeFor(RangeForStmt *F) {
  Scope ForScope(CurScope);
  hir::Stmt *Init = F->getInit() ? checkStmt(F->getInit()) : nullptr;
  VarDecl *RangeVar = F->getRangeVar()->getVar();
  QualType ListType;
  if (auto *List = dyn_cast<InitListExpr>(F->getRangeExpr());
      List && List->isBracedList()) {
    // "for (T x : {a, b})": the range is a std::initializer_list.
    ListType = rangeListType(List, F->getLoopVar());
    if (!ListType)
      return nullptr;
  }
  hir::Stmt *Over = checkDecl(F->getRangeVar(), ListType);
  QualType RangeTy = Body->var(RangeVar).Ty;
  if (!RangeTy)
    return nullptr;
  RangeTy = RangeTy.getNonReferenceType();
  const RecordDecl *Class =
      RangeTy->isRecord() ? RangeTy->getRecordDecl() : nullptr;
  auto Has = [&](llvm::StringRef Name) {
    llvm::SmallVector<FunctionDecl *, 2> Methods;
    memberOverloads(memberScope(Class, Name), Name, &Methods, nullptr);
    return !Methods.empty();
  };
  if (!Class || !Has("begin") || !Has("end")) {
    const Expr *Range = F->getRangeExpr();
    error(Range->getLoc(),
          "cannot loop over a value of type '" +
              toString(RangeTy.withoutConst()) +
              "': a range-based for calls its member functions 'begin()' "
              "and 'end()'" +
              (Class ? ", and '" + Class->getName() + "' has no '" +
                           (Class->findMethod("begin") ? "end" : "begin") +
                           "'"
                     : llvm::Twine()),
          Range->getRange());
    return nullptr;
  }
  hir::Stmt *Begin = checkStmt(F->getBeginVar());
  hir::Stmt *End = checkStmt(F->getEndVar());
  if (!Body->var(F->getBeginVar()->getVar()).Ty ||
      !Body->var(F->getEndVar()->getVar()).Ty)
    return nullptr;
  hir::Stmt *Loop = checkFor(F->getLoop(), CurScope);
  return typedBlock({Init, Over, Begin, End, Loop}, F->getLoc());
}

hir::Stmt *Sema::checkReturn(ReturnStmt *R) {
  TypedChecker C(*this, typedBody());
  Operand Value = R->getValue() ? C.check(R->getValue()) : Operand();
  auto Fail = [&]() -> hir::Stmt * {
    if (R->getValue())
      C.finish(nullptr);
    return nullptr;
  };
  QualType RetTy = CurFunction->getReturnType();
  if (!RetTy) // a deduced return type that went wrong before
    return Fail();
  if (CurFunction->isReturnDeduced()) {
    // The first return says what the function returns; each of the
    // others has to say the same, as in C++.
    bool Pending = CurFunction->hasPendingReturnType();
    QualType Here;
    if (!R->getValue()) {
      Here = Ctx.getVoidType();
      if (Pending && !RetTy->isBuiltin(BuiltinTypeKind::Auto)) {
        error(R->getLoc(), "'" + CurFunction->getName() + "' returns a " +
                               (RetTy->isReference()
                                    ? "reference, and 'return;' has "
                                      "nothing to refer to"
                                    : "pointer, and 'return;' has none"));
        CurFunction->setReturnType({});
        return nullptr;
      }
      if (Pending && !checkPlaceholder(CurFunction->getReturnTypeRepr(),
                                       Here, R->getLoc(), {})) {
        CurFunction->setReturnType({});
        return nullptr;
      }
    } else {
      QualType Placeholder =
          Pending ? RetTy : resolveType(CurFunction->getReturnTypeRepr(),
                                        /*AllowAuto=*/true);
      Value = C.settle(Value);
      if (Value)
        C.giveUpLocal(Value);
      Here = Placeholder && Value ? deduceReturnType(Placeholder, Value)
                                  : QualType();
      if (!Here) {
        // Nothing is known about what the function returns, and
        // whatever its callers make of it is not worth reporting.
        if (Pending)
          CurFunction->setReturnType({});
        return Fail();
      }
    }
    if (Pending && !isComparisonResult(CurFunction, Here)) {
      error(CurFunction->getNameLoc(),
            comparisonResult(CurFunction->getOperatorSpelling()));
      CurFunction->setReturnType({});
      return Fail();
    }
    if (Pending) {
      CurFunction->setReturnType(Here);
      RetTy = Here;
    } else if (Here != RetTy) {
      error(R->getValue() ? R->getValue()->getLoc() : R->getLoc(),
            "'" + CurFunction->getName() + "' returns '" + toString(Here) +
                "' here and '" + toString(RetTy) +
                "' at a return before; a return type worked out from the "
                "body has to be the same at every return",
            R->getValue() ? R->getValue()->getRange() : llvm::SMRange());
      return Fail();
    }
  }
  if (CurFunction->isNoreturn())
    error(R->getLoc(), "'" + CurFunction->getName() +
                           "' is marked '[[noreturn]]' and returns here");
  if (!R->getValue()) {
    if (!RetTy->isVoid())
      error(R->getLoc(), "'" + CurFunction->getName() +
                             "' must return a value of type '" +
                             toString(RetTy) + "'");
    return makeTyped<hir::Return>(nullptr, R->getLoc());
  }
  if (const VarDecl *V = returnedVariable(Value, RetTy)) {
    auto *Typed = makeTyped<hir::Return>(nullptr, R->getLoc());
    Typed->Result = V;
    Body->Returns.push_back({Typed, Value});
    return Typed;
  }
  hir::Expr *Typed = C.finish(Value ? C.returned(Value, RetTy) : nullptr);
  return Typed ? makeTyped<hir::Return>(Typed, R->getLoc()) : nullptr;
}

hir::Stmt *Sema::checkStmt(Stmt *S) {
  llvm::SMLoc Loc = S->getLoc();
  switch (S->getKind()) {
  case Stmt::K_Compound:
    return checkSubstatement(S, /*Statement=*/nullptr);

  case Stmt::K_Decl:
    return checkDecl(cast<DeclStmt>(S));

  case Stmt::K_Expr: {
    Expr *E = cast<ExprStmt>(S)->getExpr();
    hir::Expr *Typed = buildTyped(E, FullExprUse::Discarded);
    // "std::panic(...);": control does not get past it.
    if (const auto *Call = llvm::dyn_cast_or_null<hir::Call>(Typed))
      Body->setSo(S, Call->F->isNoreturn());
    return Typed ? makeTyped<hir::Evaluate>(Typed, Loc) : nullptr;
  }

  case Stmt::K_If:
    return checkIf(cast<IfStmt>(S));

  case Stmt::K_Switch:
    return checkSwitch(cast<SwitchStmt>(S));

  case Stmt::K_While: {
    auto *W = cast<WhileStmt>(S);
    hir::Expr *Cond = buildTyped(W->getCond(), FullExprUse::Condition);
    ++LoopDepth;
    hir::Block *Repeated =
        checkSubstatement(W->getBody(), /*Statement=*/nullptr);
    --LoopDepth;
    auto *Loop =
        makeTyped<hir::Loop>(hir::Loop::While, Cond, nullptr, Repeated, Loc);
    Loop->Hint = W->getHint();
    return Loop;
  }

  case Stmt::K_Do: {
    auto *D = cast<DoStmt>(S);
    ++LoopDepth;
    hir::Block *Repeated =
        checkSubstatement(D->getBody(), /*Statement=*/nullptr);
    --LoopDepth;
    // The condition is outside the body's scope, as in C++.
    hir::Expr *Cond = buildTyped(D->getCond(), FullExprUse::Condition);
    return makeTyped<hir::Loop>(hir::Loop::Do, Cond, nullptr, Repeated, Loc);
  }

  case Stmt::K_For:
    return checkFor(cast<ForStmt>(S));

  case Stmt::K_RangeFor:
    return checkRangeFor(cast<RangeForStmt>(S));

  case Stmt::K_Return:
    return checkReturn(cast<ReturnStmt>(S));

  case Stmt::K_Compare:
    return checkCompare(cast<CompareStmt>(S));

  case Stmt::K_Break:
    if (LoopDepth == 0 && SwitchDepth == 0)
      error(Loc, "'break' is only allowed inside a loop or a switch");
    return makeTyped<hir::Leave>(hir::StmtKind::Break, Loc);

  case Stmt::K_Continue:
    if (LoopDepth == 0)
      error(Loc, "'continue' is only allowed inside a loop");
    return makeTyped<hir::Leave>(hir::StmtKind::Continue, Loc);

  // The rest does nothing when the program runs.
  case Stmt::K_StaticAssert:
    checkStaticAssert(cast<StaticAssertStmt>(S));
    return nullptr;

  case Stmt::K_Fallthrough:
    if (!Fallthroughs.count(S))
      error(Loc,
            SwitchDepth ? "'[[fallthrough]]' has to be the last statement of "
                          "a case, with another case after it"
                        : "'[[fallthrough]]' is only allowed inside a switch");
    return nullptr;

  case Stmt::K_RecordDecl:
    return checkLocalClass(cast<RecordDeclStmt>(S));

  case Stmt::K_EnumDecl:
    checkLocalEnum(cast<EnumDeclStmt>(S));
    return nullptr;

  case Stmt::K_AliasDecl:
    checkLocalAlias(cast<AliasDeclStmt>(S));
    return nullptr;

  case Stmt::K_UsingEnum:
    checkUsingEnum(cast<UsingEnumStmt>(S));
    return nullptr;

  case Stmt::K_Using:
    checkLocalUsing(cast<UsingStmt>(S)->getDecl());
    return nullptr;

  case Stmt::K_UsingNamespace:
    checkUsingNamespace(cast<UsingNamespaceStmt>(S));
    return nullptr;

  case Stmt::K_Null:
    return nullptr;
  }
  llvm_unreachable("unknown kind of statement");
}

//===----------------------------------------------------------------------===//
// Linkage
//===----------------------------------------------------------------------===//

void Sema::computeLinkage(ModuleDecl &M) {
  // A function is called from another module in one of two ways: by name,
  // which takes 'export', or from code of this module that the other
  // module compiles. That code is the templates and the default member
  // initializers, and what it can reach is worked out here from this
  // module alone: a module that is up to date is not looked at again, so
  // the answer cannot depend on who uses it.
  //
  // Nobody imports the root module, so its code is compiled nowhere else.
  llvm::StringSet<> Names;
  if (!M.isRoot())
    for (const TranslationUnit *TU : M.getFiles())
      for (llvm::StringRef Name : TU->getTravellingNames())
        Names.insert(Name);

  // The classes whose objects another module can get hold of. It may
  // call their member functions, and it copies and destroys them member
  // by member, so the classes of the fields are reached as well.
  llvm::DenseSet<const RecordDecl *> Reached;
  llvm::SmallVector<const RecordDecl *, 16> Work;
  std::function<void(QualType)> ReachType = [&](QualType T) {
    while (T && (T->isPointer() || T->isReference() || T->isArray()))
      T = T->isPointer()   ? T->getPointee()
          : T->isArray()   ? T->getElementType()
                           : T->getReferent();
    if (!T || !T->isRecord())
      return;
    const RecordDecl *R = T->getRecordDecl();
    for (const TemplateArg &Arg : R->getTemplateArgs())
      if (!Arg.IsValue)
        ReachType(Arg.Ty);
    // A class made from a template has its code in every module that
    // uses it, and what that code names is in Names already.
    if (R->getModule() != &M || R->isInstantiated())
      return;
    if (Reached.insert(R).second)
      Work.push_back(R);
  };
  auto ReachSignature = [&](const FunctionDecl *F) {
    ReachType(F->getReturnType());
    for (const ParamDecl *P : F->getParams())
      ReachType(P->getType());
  };
  auto IsCallable = [&](const FunctionDecl *F) {
    const FunctionDecl *C = F->getCanonical();
    // 'export' keeps the symbol in the root module too, where no import
    // can reach it: an object file made with -c is linked by hand.
    if (F->isMain() || F->isExternC() || C->isExported())
      return true;
    // An operator has no name in the code that uses it, and the templates
    // of any module can use it for the types of this one.
    return Names.contains(C->getName()) || (C->isOperator() && !M.isRoot());
  };

  forEachDecl([&](Decl *D) {
    if (auto *F = dyn_cast<FunctionDecl>(D)) {
      if (F->getQualifier().empty() && IsCallable(F))
        ReachSignature(F);
    } else if (auto *R = dyn_cast<RecordDecl>(D)) {
      // A specialization is written inside "template<> ...", so its
      // own name is among Names.
      if (R->isExported() || R->isSpecialization() ||
          Names.contains(R->getName())) {
        ReachType(R->getType());
      }
    } else if (auto *A = dyn_cast<AliasDecl>(D)) {
      if (A->isExported() || Names.contains(A->getName()))
        ReachType(A->getType());
    }
  });
  while (!Work.empty()) {
    const RecordDecl *R = Work.pop_back_val();
    for (const FieldDecl *F : R->getFields())
      ReachType(F->getType());
    for (const FunctionDecl *F : R->getMemberFunctions())
      ReachSignature(F);
  }

  forEachDecl([&](Decl *D) {
    if (auto *F = dyn_cast<FunctionDecl>(D)) {
      if (F->getQualifier().empty())
        F->setInternal(!IsCallable(F));
    } else if (auto *R = dyn_cast<RecordDecl>(D)) {
      bool Internal = !Reached.count(R);
      for (FunctionDecl *F : R->getMemberFunctions(/*WithCompilerCopies=*/true))
        F->setInternal(Internal);
    }
  });
}

void Sema::keepFunctionsOfConstants(ModuleDecl &M) {
  // Another module that names a constant gets a copy of it, value and
  // all (spec §3.3), so a pointer to a function in the value is a use of
  // the function from there, whatever computeLinkage decided. Every
  // constant of the module counts: which ones others name is not known
  // from this module alone. Nobody imports the root module.
  if (M.isRoot())
    return;
  llvm::SmallVector<const ConstValue *, 32> Values;
  // What is made from a template for the address of a function calls it
  // from whatever module uses it.
  for (const auto &Entry : Ctx.getTemplateValues())
    Values.push_back(Entry.second->Value);
  // A constinit variable is copied the same way, with its first value;
  // a constant reference with the temporary it is bound to.
  auto Add = [&](const VarDecl *V) {
    Values.append({V->getValue(), V->getTemporaryValue()});
  };
  forEachDecl([&](Decl *D) {
    if (auto *V = dyn_cast<VarDecl>(D))
      Add(V);
    else if (auto *R = dyn_cast<RecordDecl>(D))
      llvm::for_each(R->getStaticVars(), Add);
  });
  keepFunctionsIn(M, Values);
}

void Sema::keepFunctionsIn(const ModuleDecl &M,
                           llvm::ArrayRef<const ConstValue *> Values) {
  // The flag is on the declaration (FunctionDecl::isInternal); the value
  // only points at it.
  auto KeepFunction = [&](const FunctionDecl *F) {
    if (!F || F->isInstantiated())
      return;
    const FunctionDecl *C = F->getCanonical();
    const ModuleDecl *Home =
        C->getParent() ? C->getParent()->getModule() : C->getModule();
    if (Home == &M)
      const_cast<FunctionDecl *>(C)->setInternal(false);
  };
  llvm::DenseSet<const ConstValue *> Seen;
  std::function<void(const ConstValue *)> Keep = [&](const ConstValue *V) {
    if (!V || !Seen.insert(V).second)
      return;
    if (V->TheKind == ConstValue::Function)
      KeepFunction(V->Fn);
    // A static local variable is the function's: shared with another
    // module (CodeGen::staticLinkage) when the function is.
    if (V->TheKind == ConstValue::Address && V->Static) {
      KeepFunction(V->Static->Owner);
      Keep(V->Static->Init);
    }
    for (const ConstValue *Member : V->Members)
      Keep(Member);
  };
  llvm::for_each(Values, Keep);
}

//===----------------------------------------------------------------------===//
// Friends
//===----------------------------------------------------------------------===//

const TemplateDecl *
Sema::findFriendTemplate(const RecordDecl::FriendTemplateName &N) {
  auto Split = [](llvm::StringRef Path) {
    auto [Around, Name] = Path.rsplit("::");
    return Name.empty() ? std::pair(Name, Around) : std::pair(Around, Name);
  };
  auto [Qualifier, Name] = Split(N.Name);
  auto IsModule = [&](llvm::StringRef Path) {
    DiagTrap Quiet;
    llvm::SaveAndRestore<DiagTrap *> Trapped(Trap, &Quiet);
    const ModuleDecl *Mod;
    return findModule(Path, N.Range, Mod);
  };
  // "Shapes" in "Shapes::Box", as a type.
  auto ClassNamed = [&](auto &&Self, llvm::StringRef Path) -> TypeRepr * {
    auto [Around, Last] = Split(Path);
    bool OfClass = !Around.empty() && !IsModule(Around);
    return Ctx.create<NamedTypeRepr>(
        Last, /*IsConst=*/false, N.Range, OfClass ? llvm::StringRef() : Around,
        llvm::ArrayRef<TypeRepr *>(), /*HasTemplateArgs=*/false,
        OfClass ? Self(Self, Around) : nullptr);
  };
  Decl *D = nullptr;
  if (Qualifier.empty()) {
    D = lookup(Name);
    // Inside a class template its own name stands for the class.
    if (llvm::isa_and_present<TypeAliasDecl>(D)) {
      noteName(CurModule, Name);
      D = CurModule->Names.lookup(Name);
    }
  } else if (llvm::StringRef First = Qualifier.split("::").first;
             !IsModule(Qualifier) && (Qualifier != First || lookup(First))) {
    QualType Class = resolveType(ClassNamed(ClassNamed, Qualifier));
    if (!Class)
      return nullptr;
    if (Class->isRecord())
      D = findMemberType(Class->getRecordDecl(), Name);
    if (const auto *T = llvm::dyn_cast_if_present<TemplateDecl>(D);
        T && !checkMemberAccess(T->getOuterClass(), T, T->getAccess(),
                                N.Range.Start, Class->getRecordDecl()))
      return nullptr;
  } else {
    const ModuleDecl *Mod;
    if (!findModule(Qualifier, N.Range, Mod))
      return nullptr;
    noteName(Mod, Name);
    D = Mod->Names.lookup(Name);
    if (D && !checkExported(Mod, D, Name, N.Range))
      return nullptr;
  }
  const auto *T = llvm::dyn_cast_if_present<TemplateDecl>(D);
  if (T && T->isClassTemplate())
    return T;
  error(N.Range.Start,
        D ? "'" + N.Name +
                "' is not a class template; 'template <...> "
                "friend class' names one"
          : "use of undeclared name '" + N.Name + "'",
        N.Range);
  return nullptr;
}

void Sema::resolveFriendClasses(RecordDecl *R) {
  if (R->getFriendTypes().empty() && R->getFriendTemplateNames().empty())
    return;
  llvm::SaveAndRestore<const RecordDecl *> InClass(CurRecord, R);
  llvm::SmallVector<const RecordDecl *, 2> Classes;
  for (auto [T, Tag] : R->getFriendTypes()) {
    QualType Ty = resolveType(T);
    if (!Ty)
      continue;
    // "friend class X;" names the class by its own name, and as what it is
    // ([dcl.type.elab]/2, /7).
    if (const auto *N = dyn_cast<NamedTypeRepr>(T); N && Tag) {
      const RecordDecl *C = Ty->isRecord() ? Ty->getRecordDecl() : nullptr;
      if (!C || C->getName() != N->getName()) {
        error(T->getRange().Start,
              "'" + N->getName() + "' is another name for '" + toString(Ty) +
                  "', and '" + getSpelling(*Tag) +
                  "' goes only with the name "
                  "of the class itself; write 'friend " +
                  N->getName() + ";'",
              T->getRange());
        continue;
      }
      if ((*Tag == TagKind::Union) != C->isUnion()) {
        error(T->getRange().Start,
              "'" + toString(Ty) + "' is a " + getSpelling(C->getTagKind()) +
                  ", not a " + getSpelling(*Tag),
              T->getRange());
        note(C->getNameLoc(), "it is declared here");
        continue;
      }
    }
    // "friend T;" says nothing where T is no class ([class.friend]/3).
    if (!Ty->isRecord() && R->isInstantiated())
      continue;
    if (!Ty->isRecord()) {
      error(T->getRange().Start,
            "a friend is a class or a function; '" + toString(Ty) +
                "' is neither",
            T->getRange());
      continue;
    }
    Classes.push_back(Ty->getRecordDecl());
  }
  llvm::SmallVector<const TemplateDecl *, 1> Templates;
  for (const RecordDecl::FriendTemplateName &N : R->getFriendTemplateNames()) {
    const TemplateDecl *T = findFriendTemplate(N);
    if (!T)
      continue;
    // The parameters say which template is meant, as it is declared.
    auto *Head = const_cast<TemplateDecl *>(N.Head);
    Head->setModule(CurModule);
    Head->setFile(CurFile);
    llvm::ArrayRef<TemplateParam> Own = T->getParams(),
                                  Written = N.Head->getParams();
    bool Same = Own.size() == Written.size();
    for (size_t I = 0; Same && I != Own.size(); ++I)
      Same = Own[I].IsPack == Written[I].IsPack &&
             !Own[I].ValueType == !Written[I].ValueType &&
             (!Own[I].ValueType || Shapes.of(Own[I].ValueType, T) ==
                                       Shapes.of(Written[I].ValueType, Head));
    if (!Same || !sameConstraint(T, Head)) {
      error(N.Range.Start,
            "'" + N.Name +
                "' is declared with other template parameters, or "
                "with other constraints on them",
            N.Range);
      note(T->getNameLoc(), "'" + N.Name + "' is declared here");
      continue;
    }
    Templates.push_back(T);
  }
  R->setFriendClasses(Ctx.copyArray<const RecordDecl *>(Classes));
  R->setFriendClassTemplates(Ctx.copyArray<const TemplateDecl *>(Templates));
}

void Sema::declareFriend(RecordDecl *R, FunctionDecl *F) {
  // Not a member: "friend bool operator==(const P&, const P&)" takes both
  // operands.
  if (!checkOperatorDecl(F, nullptr))
    return;
  if (!F->getBody())
    return; // names a function at namespace scope: resolveFriendFunctions
  // One defined here is a function of its own; two with the same
  // parameters could not be told apart.
  for (FunctionDecl *Prev : R->getFriends()) {
    if (Prev == F)
      break;
    if (Prev->getBody() && Prev->getReturnType() &&
        Prev->getName() == F->getName() && haveSameParams(Prev, F) &&
        sameConstraint(Prev->getRequiresClause(), F->getRequiresClause())) {
      error(F->getNameLoc(), "'" + R->getName() + "' already defines a "
                             "friend function '" + F->getName() +
                                 "' with these parameters");
      note(Prev->getNameLoc(), "previous definition is here");
      F->setReturnType({});
      return;
    }
  }
}

void Sema::resolveFriendFunctions(RecordDecl *R) {
  const ModuleDecl *M = R->getModule();
  llvm::SmallVector<const FunctionDecl *, 2> Granted;
  for (FunctionDecl *F : R->getFriends()) {
    if (!F->getReturnType() || !M)
      continue;
    if (F->namesInstance()) {
      llvm::SmallVector<const TemplateDecl *, 4> Templates;
      if (auto It = M->FunctionTemplates.find(F->getName());
          It != M->FunctionTemplates.end())
        Templates.assign(It->second.begin(), It->second.end());
      resolveFriendInstance(R, F, Templates, F->getName().str(), Granted);
      continue;
    }
    const FunctionDecl *Match = nullptr;
    if (auto It = M->Functions.find(F->getName()); It != M->Functions.end())
      for (const FunctionDecl *G : It->second)
        if (G->getReturnType() && haveSameParams(G, F)) {
          Match = G;
          break;
        }
    if (F->getBody() || F->isDeleted()) {
      // C++ would take the two for one function defined twice.
      if (Match) {
        error(F->getNameLoc(),
              "'" + F->getName() + "' with these parameters is also declared "
              "at namespace scope; a friend function defined in a class is a "
              "function of its own, so define it in one of the two places");
        note(Match->getNameLoc(), "the other declaration is here");
        F->setReturnType({});
      }
      continue;
    }
    if (!Match || Match->getReturnType() != F->getReturnType()) {
      error(F->getNameLoc(),
            "'" + F->getName() + "' is declared a friend of '" +
                R->getName() + "', but its module has no function '" +
                F->getName() +
                "' with these parameters and this return type at namespace "
                "scope; declare one there, or define it here in the class");
      if (Match)
        note(Match->getNameLoc(), "this one returns '" +
                                      toString(Match->getReturnType()) + "'");
      continue;
    }
    Granted.push_back(Match->getCanonical());
  }

  // "template <typename T> friend void f(T);": the function template at
  // namespace scope that is the same template.
  llvm::SmallVector<const TemplateDecl *, 2> GrantedTemplates;
  for (TemplateDecl *T : R->getFriendFunctionTemplates()) {
    if (!M)
      break;
    const TemplateDecl *Match = nullptr;
    if (auto It = M->FunctionTemplates.find(T->getName());
        It != M->FunctionTemplates.end())
      for (const TemplateDecl *G : It->second)
        if (isSameFunctionTemplate(G, T)) {
          Match = G;
          break;
        }
    if (cast<FunctionDecl>(T->getPattern())->getBody()) {
      // As for a function: C++ would take the two for one template
      // defined twice.
      if (Match) {
        error(T->getNameLoc(),
              "'" + T->getName() + "' with these parameters is also a "
              "function template at namespace scope; a friend function "
              "template defined in a class is a template of its own, so "
              "define it in one of the two places");
        note(Match->getNameLoc(), "the other declaration is here");
      }
      continue;
    }
    if (!Match) {
      error(T->getNameLoc(),
            "'" + T->getName() + "' is declared a friend of '" +
                R->getName() + "', but its module has no function template '" +
                T->getName() +
                "' with these template parameters, function parameters and "
                "return type at namespace scope; declare one there, or define "
                "it here in the class");
      // One that differs only in what it returns.
      if (auto It = M->FunctionTemplates.find(T->getName());
          It != M->FunctionTemplates.end())
        for (const TemplateDecl *G : It->second) {
          const TypeRepr *Ret =
              cast<FunctionDecl>(G->getPattern())->getReturnTypeRepr();
          if (!Ret || !haveSameSignature(G, T))
            continue;
          std::string Text;
          llvm::raw_string_ostream OS(Text);
          printTypeRepr(Ret, OS);
          note(G->getNameLoc(), "this one returns '" + Text + "'");
          break;
        }
      continue;
    }
    GrantedTemplates.push_back(Match);
  }
  for (const RecordDecl::FriendMember &F : R->getFriendMembers())
    resolveFriendMember(R, F, Granted, GrantedTemplates);
  R->setFriendFunctions(Ctx.copyArray<const FunctionDecl *>(Granted));
  R->setGrantedFriendTemplates(
      Ctx.copyArray<const TemplateDecl *>(GrantedTemplates));
}

void Sema::resolveFriendInstance(
    const RecordDecl *R, FunctionDecl *F,
    llvm::ArrayRef<const TemplateDecl *> Templates, const std::string &Name,
    llvm::SmallVectorImpl<const FunctionDecl *> &Functions) {
  bool Ambiguous = false;
  if (const FunctionDecl *Match =
          chooseFunction({{}, Templates, F->getInstanceArgs()},
                         cast<FunctionType>(functionTypeOf(F).getType()),
                         F->getNameLoc(), F->getRange(), &Ambiguous)) {
    Functions.push_back(Match->getCanonical());
    return;
  }
  error(F->getNameLoc(),
        "'" + Name + "<...>' is declared a friend of '" + R->getName() +
            (Ambiguous ? "', and more than one function template '" + Name +
                             "' has an instance with these parameters and "
                             "this return type; write more of its arguments"
                       : "', but no function template '" + Name +
                             "' has an instance with these parameters and "
                             "this return type"));
  for (const TemplateDecl *T : Templates)
    note(T->getNameLoc(), "this is a template '" + Name + "'");
}

void Sema::resolveFriendMember(
    const RecordDecl *R, const RecordDecl::FriendMember &Friend,
    llvm::SmallVectorImpl<const FunctionDecl *> &Functions,
    llvm::SmallVectorImpl<const TemplateDecl *> &Templates) {
  if (const auto *T = dyn_cast<TemplateDecl>(Friend.Member);
      T && namesParamOf(Friend.Class, T)) {
    error(Friend.Class->getRange().Start,
          "a member function of every class made from a template cannot be a "
          "friend; make the class template one: 'template<...> friend class "
          "...;'",
          Friend.Class->getRange());
    return;
  }
  QualType Ty = resolveType(Friend.Class);
  if (!Ty)
    return;
  auto *T = dyn_cast<TemplateDecl>(Friend.Member);
  auto *F = cast<FunctionDecl>(T ? T->getPattern() : Friend.Member);
  llvm::SMLoc Loc = F->getNameLoc();
  if (!Ty->isRecord()) {
    error(Friend.Class->getRange().Start,
          "'" + toString(Ty) +
              "' is not a class, so it has no member "
              "functions",
          Friend.Class->getRange());
    return;
  }
  auto *C = const_cast<RecordDecl *>(Ty->getRecordDecl());
  std::string Name = C->getName().str() +
                     "::" + (F->isDestructor() ? "~" : "") + F->getName().str();
  llvm::SmallVector<const Decl *, 4> Others;
  auto NoMatch = [&](const char *What) {
    error(Loc, "'" + Name + "' is declared a friend of '" + R->getName() +
                   "', but '" + C->getName() + "' declares no " + What);
    for (const Decl *D : Others)
      note(D->getNameLoc(), "this is another '" + Name + "'");
  };
  if (T) {
    T->setModule(CurModule);
    T->setFile(CurFile);
    Shapes.namesMemberOf(T, C);
    for (const TemplateDecl *M : F->isConstructor()
                                     ? C->getConstructorTemplates()
                                     : C->getMemberTemplates()) {
      if (M->getName() != T->getName())
        continue;
      const auto *Pattern = cast<FunctionDecl>(M->getPattern());
      if (isSameFunctionTemplate(M, T) && Pattern->isConst() == F->isConst() &&
          Pattern->getRefQualifier() == F->getRefQualifier()) {
        if (checkMemberAccess(C, M, Pattern->getAccess(), Loc, C))
          Templates.push_back(M);
        return;
      }
      Others.push_back(M);
    }
    NoMatch("member function template with these template parameters, "
            "parameters and return type");
    return;
  }
  // Its return type is read where the class is not named yet, the
  // parameters as in C.
  F->setParent(C);
  {
    llvm::SaveAndRestore<const RecordDecl *> In(CurRecord, C);
    llvm::SaveAndRestore<const RecordDecl *> From(GrantedBy, R);
    if (!resolveSignature(F))
      return;
  }
  const FunctionDecl *Match = nullptr;
  for (FunctionDecl *M : C->getMemberFunctions()) {
    if (F->namesInstance())
      break;
    if (M->isFriend() || M->getFunctionKind() != F->getFunctionKind() ||
        (!F->isConversion() && M->getName() != F->getName()))
      continue;
    askSignature(M);
    if (M->getReturnType() && haveSameName(M, F) && haveSameParams(M, F) &&
        M->getReturnType() == F->getReturnType())
      Match = M;
    else
      Others.push_back(M);
  }
  // "friend int32_t C::f<char>(char);", or without the '<char>', which says
  // the same if no other function is meant ([dcl.meaning]).
  if (!Match && F->getFunctionKind() == FunctionDecl::FunctionKind::Function &&
      !F->isConversion()) {
    llvm::SmallVector<const TemplateDecl *, 2> Templates;
    for (const TemplateDecl *M : C->getMemberTemplates())
      if (const auto *P = cast<FunctionDecl>(M->getPattern());
          M->getName() == F->getName() && P->isConst() == F->isConst() &&
          P->getRefQualifier() == F->getRefQualifier())
        Templates.push_back(M);
    if (F->namesInstance() || (!Templates.empty() && Others.empty())) {
      size_t Before = Functions.size();
      resolveFriendInstance(R, F, Templates, Name, Functions);
      if (Functions.size() != Before &&
          !checkMemberAccess(C, Functions.back()->getTemplate(),
                             Functions.back()->getAccess(), Loc, C))
        Functions.pop_back();
      return;
    }
  }
  if (!Match) {
    NoMatch(F->isConstructor()  ? "constructor with these parameters"
            : F->isDestructor() ? "destructor"
            : F->isConversion() ? "such conversion operator"
                                : "member function with these parameters, "
                                  "'const' or not, and this return type");
    return;
  }
  if (checkMemberAccess(C, Match, Match->getAccess(), Loc, C))
    Functions.push_back(Match->getCanonical());
}

void Sema::checkLaterAccess() {
  FriendsKnown = true;
  for (const SignatureAccess &A : LaterAccess)
    whereWritten(A.Of, [&] {
      CurRecord = A.CurRecord;
      Resolving = A.Of;
      checkMemberAccess(A.R, A.Member, A.Access, A.UseLoc, A.Naming, A.Object,
                        A.Via);
    });
  LaterAccess.clear();
}

bool Sema::isFriendClassOf(const RecordDecl *C, const RecordDecl *M) const {
  askFriendClasses(M);
  // "template <typename T> friend class X;" means also what is written out
  // for some arguments of X ([temp.friend]/5).
  return llvm::is_contained(M->getFriendClasses(), C) ||
         (C->getTemplate() &&
          llvm::is_contained(M->getFriendClassTemplates(), C->getTemplate()));
}

bool Sema::isFriendHere(const RecordDecl *R) const {
  // "friend void f(Box&);", "friend void C::f(Box&);": that function.
  auto IsFriend = [this, R](const FunctionDecl *F) {
    if (!F)
      return false;
    askFriendFunctions(R);
    if (llvm::is_contained(R->getFriendFunctions(), F->getCanonical()))
      return true;
    // "template <typename T> friend void f(T);": every instance of f.
    const TemplateDecl *T = F->getTemplate();
    return T && llvm::is_contained(R->getGrantedFriendTemplates(), T);
  };
  // "friend class X;": the member functions of X, and what is declared
  // in it, the classes in it included.
  auto IsFriendClass = [this, R](const RecordDecl *C) {
    for (; C; C = C->getClassAround())
      if (isFriendClassOf(C, R))
        return true;
    return false;
  };
  const FunctionDecl *F = outermostFunction();
  if (IsFriend(F) || (F && IsFriendClass(F->getParent())) ||
      IsFriendClass(CurRecord))
    return true;
  // Its default arguments and the types it is declared with.
  if (IsFriend(DefaultArgOf))
    return true;
  if (const auto *Of = llvm::dyn_cast_if_present<FunctionDecl>(Resolving);
      Of && (FriendsKnown || Of->getTemplate()) && IsFriend(Of))
    return true;
  // A class declared in a function has the access of that function.
  return llvm::any_of(localClassesAround(), [&](const LocalClassInfo *L) {
    return IsFriend(outermostFunction(L->Enclosing));
  });
}

void Sema::collectHiddenFriends(
    llvm::StringRef Name, llvm::ArrayRef<Operand> Args,
    llvm::SmallVectorImpl<FunctionDecl *> &Out,
    llvm::SmallVectorImpl<TemplateDecl *> *Templates, bool TemplatesOnly) {
  // The classes an argument is associated with ([basic.lookup.argdep]/3).
  llvm::SmallVector<const RecordDecl *, 4> Classes;
  auto Add = [&](const RecordDecl *C) {
    if (!C || llvm::is_contained(Classes, C))
      return false;
    Classes.push_back(C);
    return true;
  };
  auto AddBases = [&](auto &&Self, const RecordDecl *C) -> void {
    askBases(C);
    for (const FieldDecl *F : C->getBaseFields())
      if (const RecordDecl *Base = RecordDecl::classOf(F); Add(Base))
        Self(Self, Base);
  };
  auto AddType = [&](auto &&Self, QualType T) -> void {
    if (!T)
      return;
    T = getBaseElementType(T.getNonReferenceType());
    while (T && T->isPointer())
      T = T->getPointee();
    if (!T)
      return;
    if (T->isEnum())
      Add(T->getEnumDecl()->getParentClass());
    if (const auto *Fn = dyn_cast<FunctionType>(T.getType())) {
      Self(Self, Fn->getReturnType());
      for (QualType P : Fn->getParams())
        Self(Self, P);
    }
    if (!T->isRecord())
      return;
    // The class, the one it is a member of, and its bases.
    const RecordDecl *C = T->getRecordDecl();
    Add(C);
    Add(C->getParentClass());
    AddBases(AddBases, C);
    for (const TemplateArg &A : C->getTemplateArgs())
      if (!A.IsValue)
        Self(Self, A.Ty);
  };
  // What takes its type from the parameter says nothing: a number made from
  // literals, a braced list with no type written, the name of a function.
  for (const Operand &Arg : Args)
    AddType(AddType, Arg.type());
  for (const RecordDecl *C : Classes) {
    if (Templates)
      for (TemplateDecl *T : C->getFriendFunctionTemplates())
        if (T->getName() == Name &&
            cast<FunctionDecl>(T->getPattern())->getBody() &&
            !llvm::is_contained(*Templates, T))
          Templates->push_back(T);
    if (C->getFriends().empty() || TemplatesOnly)
      continue;
    askMethods(C, Name);
    for (FunctionDecl *F : C->getFriends())
      if (F->getName() == Name && (F->getBody() || F->isDeleted()) &&
          F->getReturnType() &&
          !llvm::is_contained(Out, F))
        Out.push_back(F);
  }
}

PackDecl *Sema::packOfParams(const FunctionDecl *F, const ParamDecl *Pack) {
  // Its elements are the parameters made from it: they have its name.
  llvm::SmallVector<Decl *, 4> Elements;
  for (ParamDecl *P : F->getParams())
    if (P->getPackIndex() >= 0 && P->getName() == Pack->getName())
      Elements.push_back(P);
  return Ctx.create<PackDecl>(Pack->getName(), Pack->getNameLoc(),
                              Ctx.copyArray<Decl *>(Elements));
}
