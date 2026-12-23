#include "sema/Sema.h"

#include "sema/TypedChecker.h"

#include "ast/ASTContext.h"
#include "ast/Subobjects.h"
#include "basic/Diagnostic.h"
#include "llvm/ADT/ScopeExit.h"
#include "llvm/ADT/StringExtras.h"
#include "llvm/ADT/StringSet.h"
#include "llvm/Support/ProgramStack.h"
#include "llvm/Support/SaveAndRestore.h"
#include "llvm/ADT/SmallVector.h"
#include "llvm/Support/Casting.h"

using namespace kern;

using llvm::cast;
using llvm::dyn_cast;
using llvm::isa;

Sema::Sema(ASTContext &Ctx, DiagnosticEngine &Diags)
    : Ctx(Ctx), Diags(Diags) {
  StackStart = llvm::getStackPointer();
}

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

void Sema::error(llvm::SMLoc Loc, const llvm::Twine &Msg,
                 llvm::ArrayRef<llvm::SMRange> Ranges) {
  if (Trap) {
    if (Trap->Errors++ == 0)
      Trap->First = Msg.str();
    return;
  }
  bool Harmless = ValueOnly && ReportingValue;
  if (Held) {
    Held->push_back({HeldDiag::Error, Loc, Msg.str(),
                     std::vector<llvm::SMRange>(Ranges.begin(), Ranges.end()),
                     Harmless});
    return;
  }
  if (Harmless)
    ++HarmlessErrors;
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
  if (!Warned.insert(Loc.getPointer()).second)
    return;
  Diags.warning(Loc, Msg, Ranges);
}

void Sema::checkDiscarded(const Expr *E) {
  while (const auto *P = dyn_cast<ParenExpr>(E))
    E = P->getInner();
  QualType T = Body->get(E).Ty;
  if (!T || T->isVoid())
    return;
  const char *Fix = "; if that is meant, say so with 'void(...)' around it";
  const FunctionDecl *Callee = nullptr;
  if (const auto *Call = dyn_cast<CallExpr>(E))
    Callee = Body->calleeOf(Call);
  else
    Callee = Body->operatorOf(E);
  if (Callee && Callee->isNodiscard()) {
    warning(E->getLoc(),
            "the value '" + Callee->getName() +
                "' returns is thrown away, and the function is marked "
                "'[[nodiscard]]'" + Fix,
            E->getRange());
    return;
  }
  // A value of a class marked [[nodiscard]] that was computed here: a
  // call returned it. Naming an object or building one is not that.
  if (T->isRecord() && T->getRecordDecl()->isNodiscard() &&
      !Body->isGLValue(E) && !isa<InitListExpr>(E))
    warning(E->getLoc(),
            "this value of type '" + toString(T.withoutConst()) +
                "' is thrown away, and the type is marked '[[nodiscard]]': "
                "it says whether something worked" + Fix,
            E->getRange());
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
  auto &Scope = Scopes.size() == 1 ? CurModule->Names : Scopes.back();
  // The body of a loop or a branch cannot redeclare the statement's own
  // variables (checkSubstatement).
  if (!SubstatementScopes.empty() &&
      SubstatementScopes.back().Inner == Scopes.size() - 1)
    for (size_t I = SubstatementScopes.back().Outer; I != Scopes.size() - 1;
         ++I)
      if (auto Outer = Scopes[I].find(D->getName()); Outer != Scopes[I].end()) {
        error(D->getNameLoc(), "redefinition of '" + D->getName() + "'");
        note(Outer->second->getNameLoc(),
             "previous definition is here, in the statement this body "
             "belongs to");
        return;
      }
  auto [It, Inserted] = Scope.try_emplace(D->getName(), D);
  if (Inserted)
    return;
  // At namespace scope the names are declared kind by kind, not in the
  // order they are written: the error goes on the one written later.
  llvm::SMLoc Later = D->getNameLoc(), Earlier = It->second->getNameLoc();
  if (Scopes.size() == 1 && Later.getPointer() < Earlier.getPointer() &&
      Diags.getSourceMgr().FindBufferContainingLoc(Later) ==
          Diags.getSourceMgr().FindBufferContainingLoc(Earlier))
    std::swap(Later, Earlier);
  error(Later, "redefinition of '" + D->getName() + "'");
  note(Earlier, "previous definition is here");
}

bool Sema::changesMeaning(llvm::StringRef Name, const Decl *Found,
                          llvm::SMRange Range) {
  // Only where the members of a class are declared: bodies, default
  // arguments and default member initializers see the whole class in C++
  // too.
  if (!CurRecord || currentClass())
    return false;
  if (Found != CurRecord->findAlias(Name) &&
      Found != CurRecord->findEnum(Name) &&
      Found != CurRecord->findNested(Name))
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
         R->findNested(Name);
}

namespace {
/// What C++ member lookup finds in an object ([class.member.lookup]):
/// the class whose declaration of the name is found, and the bases in
/// the object that have it. A class nearer the object hides the name in
/// the bases inside it; two that hide nothing of each other make the
/// name ambiguous, unless they are the same declaration.
struct LookupSet {
  const RecordDecl *Class = nullptr;
  const RecordDecl *Other = nullptr; // another class: ambiguous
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
        if (S.Class != T.Class && !S.Other)
          S.Other = T.Class;
        else if (!S.Other)
          S.Other = T.Other;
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
                                            const RecordDecl *&Other) {
  askMethods(R, Name);
  if (declaresMember(R, Name))
    return R;
  askBases(R);
  SubobjectGraph G(R);
  LookupSet S = lookupMember(G, [&](const RecordDecl *C) {
    askMethods(C, Name);
    return declaresMember(C, Name);
  });
  if (S.Other)
    Other = S.Other;
  else if (S.Subobjects.size() > 1 && isPerObject(S.Class, Name))
    Other = S.Class; // the same class, twice in the object
  return S.Class;
}

const RecordDecl *Sema::memberScope(const RecordDecl *R,
                                    llvm::StringRef Name) {
  const RecordDecl *Other = nullptr;
  const RecordDecl *C = findDeclaringClass(R, Name, Other);
  return C ? C : R;
}

bool Sema::checkUnambiguousMember(const RecordDecl *R, llvm::StringRef Name,
                                  llvm::SMLoc Loc) {
  const RecordDecl *Other = nullptr;
  const RecordDecl *C = findDeclaringClass(R, Name, Other);
  if (!C || !Other)
    return true;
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
  error(Loc, "'" + Name + "' is ambiguous: bases '" + First + "' and '" +
                 Second + "' of '" + R->getName() +
                 "' both have a member of that name; name one, as in '" +
                 First + "::" + Name + "', or declare '" + Name + "' in '" +
                 R->getName() + "'");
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

Decl *Sema::findMemberType(const RecordDecl *R, llvm::StringRef Name) {
  // A base's member types are members of the derived class too.
  const RecordDecl *C = declaringClass(R, Name);
  if (!C)
    return nullptr;
  if (!declaresMember(C, Name))
    return nullptr;
  if (EnumDecl *E = C->findEnum(Name))
    return E;
  if (AliasDecl *A = C->findAlias(Name))
    return A;
  return C->findNested(Name);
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
  for (const RecordDecl *R = Types->getParentClass(); R;
       R = R->getParentClass())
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

Decl *Sema::lookup(llvm::StringRef Name, bool TypesOnly) const {
  // Local scopes, innermost first.
  for (size_t I = Scopes.size(); I-- > 1;) {
    auto Found = Scopes[I].find(Name);
    if (Found == Scopes[I].end() ||
        (TypesOnly && isa<VarDecl, ParamDecl, FieldDecl, FunctionDecl>(
                          Found->second)))
      continue;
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
  for (const RecordDecl *Outer = Types; Outer;
       Outer = Outer->getParentClass()) {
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
    if (Outer != Types && findObjectMember(R, Name))
      return nullptr;
    if (DefaultArgOf && !CurFunction)
      if (const Decl *M = findObjectMember(R, Name))
        return const_cast<Decl *>(M);
  }
  noteName(CurModule, Name);
  const_cast<Sema *>(this)->askFunctions(CurModule, Name);
  return CurModule->Names.lookup(Name);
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
  // "S{}", "S(x)" in an expression: S is complete first.
  // So is the class of an object that code makes: "S s;".
  if (Result && (Unevaluated || Body) && Result->isRecord())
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
    const RecordDecl *R = memberScope(Outer->getRecordDecl(), N->getName());
    // "vector<T>::value_type": an alias declared inside the class.
    if (AliasDecl *A = R->findAlias(N->getName())) {
      if (!checkMemberAccess(R, A, A->getAccess(), T->getRange().Start))
        return {};
      QualType Ty = resolveAlias(A, T->getRange().Start);
      if (!Ty)
        return {};
      return N->isConst() && !Ty->isReference() ? Ty.withConst() : Ty;
    }
    // "list<T>::node": a class declared inside the class.
    if (const RecordDecl *Inner = R->findNested(N->getName())) {
      if (!checkMemberAccess(R, Inner, Inner->getAccess(),
                             T->getRange().Start))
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
    if (!checkMemberAccess(R, E, E->getAccess(), T->getRange().Start))
      return {};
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
      if (D && changesMeaning(N->getName(), D, T->getRange()))
        return {};
      // Inside a class template its name stands for the class being
      // instantiated. With arguments, "vector<U>", it is the template.
      if (N->hasTemplateArgs() && llvm::isa_and_present<TypeAliasDecl>(D)) {
        noteName(CurModule, N->getName());
        D = CurModule->Names.lookup(N->getName());
      }
    } else {
      // "geom::Point": a class another module exports.
      const ModuleDecl *Mod;
      if (!findModule(N->getQualifier(), T->getRange(), Mod))
        return {};
      noteName(Mod, N->getName());
      D = Mod->Names.lookup(N->getName());
      if (D && Mod != CurModule && !D->isExported()) {
        error(T->getRange().Start,
              "'" + N->getName() + "' is not exported from module '" +
                  Mod->getName() + "'; only declarations marked 'export' can "
                  "be used from another module",
              T->getRange());
        note(D->getNameLoc(), "'" + N->getName() + "' is declared here");
        return {};
      }
    }

    QualType Result;
    auto *Template = llvm::dyn_cast_if_present<TemplateDecl>(D);
    if (Template && Template->isAliasTemplate()) {
      if (!N->hasTemplateArgs()) {
        error(T->getRange().Start,
              "'" + N->getName() + "' is an alias template; say which type: '" +
                  N->getName() + "<...>'",
              T->getRange());
        return {};
      }
      llvm::SmallVector<TemplateArg, 2> Args;
      if (!resolveTemplateArgs(Template, N->getTemplateArgs(), T->getRange(),
                               Args))
        return {};
      Result = resolveAliasTemplate(Template, Args, T->getRange().Start);
      if (!Result)
        return {};
      // "const Ptr<T>" where Ptr<T> is "T*" is a const pointer.
      return N->isConst() ? Result.withConst() : Result;
    }
    // The class a variable template is kept as is not a type
    // (checkVariableTemplateId makes it without naming it).
    if (Template && Template->isClassTemplate() &&
        cast<RecordDecl>(Template->getPattern())->isVariableTemplate()) {
      error(T->getRange().Start,
            "'" + N->getName() + "' is a variable template, not a type; '" +
                N->getName() + "<...>' is a value",
            T->getRange());
      return {};
    }
    if (Template && Template->isClassTemplate()) {
      // Inside a specialization the name of the template is the class
      // itself, as in C++.
      const RecordDecl *Self = currentClass() ? currentClass() : CurRecord;
      if (!N->hasTemplateArgs() && Self && Self->isSpecialization() &&
          Self->getTemplate() == Template)
        return N->isConst() ? Self->getType().withConst() : Self->getType();
      if (!N->hasTemplateArgs() && BareFor == T) {
        BareTemplate = Template;
        return {};
      }
      if (!N->hasTemplateArgs()) {
        error(T->getRange().Start,
              "'" + N->getName() + "' is a class template; say which one: '" +
                  N->getName() + "<...>'",
              T->getRange());
        return {};
      }
      llvm::SmallVector<TemplateArg, 2> Args;
      if (!resolveTemplateArgs(Template, N->getTemplateArgs(), T->getRange(),
                               Args))
        return {};
      Result = instantiateClass(Template, Args, T->getRange().Start);
      if (!Result)
        return {};
    } else if (N->hasTemplateArgs()) {
      error(T->getRange().Start, "'" + N->getName() + "' is not a template",
            T->getRange());
      return {};
    } else if (auto *Written = llvm::dyn_cast_if_present<AliasDecl>(D)) {
      Result = resolveAlias(Written, T->getRange().Start);
      if (!Result)
        return {};
    } else if (const auto *Alias = llvm::dyn_cast_if_present<TypeAliasDecl>(D)) {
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

QualType Sema::resolveDecltype(const DecltypeTypeRepr *T) {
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
  // Written in the body being checked, the operand is part of it; in a
  // signature or a member's type it has a record of its own, as a value
  // template argument does.
  BodyInfo Own;
  BodyInfo *Outer = Body;
  if (!Body || !Body->contains(E))
    Body = &Own;
  struct Restore {
    Sema &S;
    BodyInfo *Outer;
    ~Restore() { S.Body = Outer; }
  } RestoreBody{*this, Outer};
  // Not evaluated: nothing is called, nothing is captured.
  llvm::SaveAndRestore InUnevaluated(Unevaluated, true);
  // In the type of a member: the other members can be named.
  llvm::SaveAndRestore<const RecordDecl *> Members(
      UnevaluatedClass, !CurFunction && CurRecord ? CurRecord : nullptr);
  llvm::SaveAndRestore<const Expr *> Operand(DecltypeOperand, E);
  QualType Ty = checkExpr(E);
  if (!Ty)
    return {};
  DecltypeOfFunction = Body->designatesFunction(E);
  QualType Result = decltypeOf(E, Ty);
  if (!Result)
    return {}; // the declaration itself was ill-formed, and said so
  return T->isConst() && !Result->isReference() ? Result.withConst() : Result;
}

QualType Sema::decltypeOf(const Expr *E, QualType Ty) {
  QualType Result;
  // "decltype(x)" and "decltype(o.m)": the type x and m were declared
  // with, a reference included.
  const Decl *Named = nullptr;
  if (const auto *Ref = dyn_cast<DeclRefExpr>(E))
    Named = Body->declOf(Ref);
  else if (const auto *Member = dyn_cast<MemberExpr>(E))
    Named = Body->memberOf(Member);
  else if (isa<EnumeratorExpr>(E)) // "decltype(S::m)", "decltype(S::k)"
    Named = Body->get(E).Target;
  if (const auto *V = llvm::dyn_cast_if_present<VarDecl>(Named))
    Result = varType(V);
  else if (const auto *P = llvm::dyn_cast_if_present<ParamDecl>(Named))
    Result = P->getType();
  else if (const auto *F = llvm::dyn_cast_if_present<FieldDecl>(Named)) {
    // In a lambda, a name it captured: the variable's declared type.
    const ClosureInfo *C = isa<DeclRefExpr>(E) && F->getParent()
                               ? F->getParent()->getClosure()
                               : nullptr;
    const ClosureCapture *Cap = C ? C->find(F) : nullptr;
    Result = Cap && Cap->Declared ? Cap->Declared : F->getType();
  }
  else if (isLValue(E))
    Result = Ctx.getReferenceType(Ty);
  else if (isXValue(E))
    Result = Ctx.getReferenceType(Ty, /*IsRValue=*/true);
  else
    Result = Ty;
  return Result;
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
}

void Sema::checkModule(ModuleDecl &M, bool InterfaceOnly) {
  ScopeRAII NamespaceScope(*this);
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
  forEachDecl([&](Decl *D) {
    llvm::ArrayRef<TemplateParam> Params;
    if (const auto *T = dyn_cast<TemplateDecl>(D))
      Params = T->getParams();
    else if (const auto *C = dyn_cast<ConceptDecl>(D))
      Params = C->getParams();
    for (const TemplateParam &P : Params)
      if (P.ValueType && !P.TypeNamesParam)
        valueParamType(P, D);
  });
  forEachDecl([&](Decl *D) {
    if (auto *T = dyn_cast<TemplateDecl>(D); T && T->isPartialSpecialization())
      askSpecialization(T);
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
  ForEachClass([&](RecordDecl *R) { askFriendFunctions(R); });
  ForEachClass([&](RecordDecl *R) {
    for (AliasDecl *A : R->getAliases())
      resolveAlias(A, A->getNameLoc());
  });
  ForEachEnum([&](EnumDecl *E) { completeEnum(E); });
  for (const EarlyClass &E : EarlyClasses)
    finishClass(E);
  EarlyClasses.clear();
  computeLinkage(M);

  // What the modules importing this one can see is complete from here
  // on; only function bodies are left, and they are private to the module.
  for (const auto &Entry : M.Names)
    if (auto *R = dyn_cast<RecordDecl>(Entry.second))
      M.Classes[Entry.first()] = R;

  // Default member initializers and default arguments.
  checkModuleDefaultArgs();
  ForEachClass([&](RecordDecl *R) { askDefaultMemberInits(R); });
  // The constants nobody has named so far. The value of one may be made
  // of the default values of the members of a class.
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
        Body = Ctx.createBodyInfo(A->getFirstExpr(), A->getNumExprs());
        CompileTimeBody = Body;
        FunctionScopeBase = Scopes.size();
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
  std::string Dotted;
  for (llvm::StringRef Rest = Namespace; !Rest.empty();) {
    auto [Part, Tail] = Rest.split("::");
    Dotted += (Dotted.empty() ? "" : ".") + Part.str();
    Rest = Tail;
  }
  error(Range.Start,
        "'" + Namespace + "' is not a module this file imports; add 'import " +
            Dotted + ";' at the top of the file",
        Range);
  return false;
}

bool Sema::lookupModuleFunctions(const ModuleDecl *Mod, llvm::StringRef Name,
                                 llvm::SMRange Range,
                                 llvm::SmallVectorImpl<FunctionDecl *> &Out) {
  noteName(Mod, Name);
  askFunctions(Mod, Name);
  llvm::SmallVector<FunctionDecl *, 2> All = Mod->Functions.lookup(Name);
  std::string Shown = Mod->isRoot() ? "the root module"
                                    : "module '" + Mod->getName() + "'";
  if (All.empty()) {
    bool IsClass = llvm::isa_and_present<RecordDecl>(Mod->Names.lookup(Name));
    error(Range.Start,
          IsClass ? "'" + Name + "' is a class, not a function"
                  : Shown + " has no function named '" + Name + "'",
          Range);
    return false;
  }
  for (FunctionDecl *F : All)
    if (Mod == CurModule || F->isExported())
      Out.push_back(F);
  if (Out.empty()) {
    error(Range.Start,
          "'" + Name + "' is not exported from " + Shown +
              "; only declarations marked 'export' can be used from another "
              "module",
          Range);
    note(All[0]->getNameLoc(), "'" + Name + "' is declared here");
    return false;
  }
  return true;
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
  QualType Ty = resolveType(F->getTypeRepr());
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
    const ModuleDecl *M = R->getModule();
    if (!M || M->getNamespace() != "std") {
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
      std::optional<uint64_t> N = checkValueArg(
          F->getBound(), Ctx.getBuiltinType(BuiltinTypeKind::Size));
      if (N)
        F->setType(Ctx.getArrayType(Ty, *N));
      else
        R->setInvalid();
    }
  }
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
    QualType Ty = resolveType(U->Base);
    PackIndices.resize(OuterPacks);
    if (!Ty)
      continue;
    const RecordDecl *B = Ty->isRecord() ? Ty->getRecordDecl() : nullptr;
    if (!B || B == R || !R->derivesFrom(B)) {
      error(U->Base->getRange().Start,
            "'" + toString(Ty.withoutConst()) + "' is not a base of '" +
                R->getName() + "'; a using-declaration in a class names "
                "members of one of its bases",
            U->Base->getRange());
      continue;
    }
    if (U->Name == B->getName()) {
      error(U->NameLoc, "inheriting constructors ('using " + B->getName() +
                            "::" + B->getName() + ";') are not in Kern yet; "
                            "write the constructors of '" + R->getName() +
                            "'");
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
    if (const Decl *Own = R->findField(U->Name) ? (const Decl *)R->findField(U->Name)
                          : R->findFieldPack(U->Name) ? (const Decl *)R->findFieldPack(U->Name)
                          : R->findStaticVar(U->Name) ? (const Decl *)R->findStaticVar(U->Name)
                          : R->findAlias(U->Name) ? (const Decl *)R->findAlias(U->Name)
                          : R->findEnum(U->Name) ? (const Decl *)R->findEnum(U->Name)
                          : (const Decl *)R->findNested(U->Name)) {
      error(U->NameLoc, "'" + U->Name + "' is already a member of '" +
                            R->getName() + "' that is not a function");
      note(Own->getNameLoc(), "'" + U->Name + "' is declared here");
      continue;
    }
    U->Class = B;
  }
}

void Sema::checkRecordFields(RecordDecl *R) {
  llvm::SaveAndRestore<const RecordDecl *> InClass(CurRecord, R);
  llvm::StringMap<const EnumDecl *> Enums;
  for (const EnumDecl *E : R->getEnums()) {
    auto [It, Inserted] = Enums.try_emplace(E->getName(), E);
    if (!Inserted) {
      error(E->getNameLoc(), "duplicate member '" + E->getName() + "'");
      note(It->second->getNameLoc(), "previous declaration is here");
    } else if (E->getName() == R->getName()) {
      // "Token::Token" is the constructor.
      error(E->getNameLoc(),
            "a member type cannot have the name of its class, '" +
                R->getName() + "'");
    }
  }
  // A member type has a name no other member of the class has.
  for (const AliasDecl *A : R->getAliases()) {
    const Decl *Prev = Enums.lookup(A->getName());
    if (!Prev)
      Prev = R->findField(A->getName());
    if (!Prev)
      Prev = R->findMethod(A->getName());
    if (!Prev)
      for (const AliasDecl *B : R->getAliases()) {
        if (B == A)
          break;
        if (B->getName() == A->getName())
          Prev = B;
      }
    if (Prev) {
      error(A->getNameLoc(), "duplicate member '" + A->getName() + "'");
      note(Prev->getNameLoc(), "previous declaration is here");
    } else if (A->getName() == R->getName()) {
      error(A->getNameLoc(),
            "a member type cannot have the name of its class, '" +
                R->getName() + "'");
    }
  }
  for (const VarDecl *V : R->getStaticVars()) {
    const Decl *Prev = Enums.lookup(V->getName());
    if (!Prev)
      Prev = R->findAlias(V->getName());
    if (!Prev)
      Prev = R->findNested(V->getName());
    if (!Prev)
      Prev = R->findField(V->getName());
    if (!Prev)
      Prev = R->findMethod(V->getName());
    if (!Prev)
      for (const VarDecl *W : R->getStaticVars()) {
        if (W == V)
          break;
        if (W->getName() == V->getName())
          Prev = W;
      }
    if (Prev) {
      error(V->getNameLoc(), "duplicate member '" + V->getName() + "'");
      note(Prev->getNameLoc(), "previous declaration is here");
    }
  }
  for (const RecordDecl *N : R->getNested()) {
    const Decl *Prev = Enums.lookup(N->getName());
    if (!Prev)
      Prev = R->findAlias(N->getName());
    if (!Prev)
      Prev = R->findField(N->getName());
    if (!Prev)
      Prev = R->findMethod(N->getName());
    if (!Prev)
      for (const RecordDecl *M : R->getNested()) {
        if (M == N)
          break;
        if (M->getName() == N->getName())
          Prev = M;
      }
    if (Prev) {
      error(N->getNameLoc(), "duplicate member '" + N->getName() + "'");
      note(Prev->getNameLoc(), "previous declaration is here");
    } else if (N->getName() == R->getName()) {
      error(N->getNameLoc(),
            "a member type cannot have the name of its class, '" +
                R->getName() + "'");
    }
  }
  llvm::StringMap<const FieldDecl *> Seen;
  for (FieldDecl *F : R->getFields()) {
    askField(R, F);
    if (F->getPackIndex() > 0 || F->isBase())
      continue; // one name for all the elements; a base has none
    auto [It, Inserted] = Seen.try_emplace(F->getName(), F);
    if (!Inserted) {
      error(F->getNameLoc(), "duplicate member '" + F->getName() + "'");
      note(It->second->getNameLoc(), "previous declaration is here");
    } else if (auto Enum = Enums.find(F->getName()); Enum != Enums.end()) {
      error(F->getNameLoc(), "'" + F->getName() + "' is already a member "
                             "type of '" + R->getName() + "'");
      note(Enum->second->getNameLoc(), "previous declaration is here");
    }
  }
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
  llvm::SmallVector<const RecordDecl *, 8> Path;
  bool Reported = false;

  auto Visit = [&](auto &&Self, const RecordDecl *R) -> void {
    Path.push_back(R);
    for (const FieldDecl *F : R->getFields()) {
      if (Reported)
        break;
      const RecordDecl *Member = RecordDecl::classOf(F);
      if (!Member)
        continue;
      if (Member == Root) {
        if (F->isBase())
          error(F->getNameLoc(), "'" + Root->getName() + "' would derive "
                                 "from itself");
        else
          error(F->getNameLoc(),
                "member '" + F->getName() + "' makes '" + Root->getName() +
                    "' contain itself, so it would have infinite size; use a "
                    "pointer");
        Reported = true;
        // Once every class has been looked at the member loses its
        // type, which breaks the circle for everything that walks the
        // members of a class.
        CircularFields.push_back(const_cast<FieldDecl *>(F));
        const_cast<RecordDecl *>(R)->setInvalid();
      } else if (!llvm::is_contained(Path, Member)) {
        Self(Self, Member);
      }
    }
    Path.pop_back();
  };
  Visit(Visit, Root);
  if (Reported)
    Root->setInvalid();
}

void Sema::breakRecordCycles() {
  for (FieldDecl *F : CircularFields)
    F->setType({});
  CircularFields.clear();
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
  if (Was == Is)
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

void Sema::rejectLaterDefaults(const FunctionDecl *F) {
  // C++ lets later declarations add default arguments, so that what a
  // call may leave out depends on where it is. In Kern they are part of
  // the one declaration callers see.
  for (const ParamDecl *P : F->getParams())
    if (const Expr *E = P->getDefaultArg())
      error(E->getLoc(),
            "a default argument is written on the first declaration of '" +
                F->getName() + "' only" +
                (F->getQualifier().empty() ? "" : ", the one in the class"),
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
  for (size_t I = NumArgs; I < F->getParams().size(); ++I) {
    ParamDecl *P = F->getDefaultParam(I);
    if (!P->getDefaultArg())
      break; // the elements of a pack, which can be none
    if (checkDefaultArg(F->getCanonical(), P, Loc))
      useDefault(P, F, Loc);
    else
      Valid = false;
  }
  return Valid;
}

void Sema::checkDefaultMemberInits(RecordDecl *R) {
  // What is found out about the initializers is recorded with the class.
  // So is what they look up: an initializer is evaluated wherever an
  // object of the class is created, in any module.
  PieceSwitch Own(*this);
  llvm::SaveAndRestore<UseSet *> Uses(CurUses, Deps ? &Deps->of(R) : CurUses);
  llvm::SaveAndRestore<const RecordDecl *> InClass(CurRecord, R);
  DefaultInitClass = R;
  Body = Ctx.createBodyInfo(R->getFirstExpr(), R->getNumExprs());
  FunctionScopeBase = Scopes.size();
  R->setBodyInfo(Body);
  checkDefaultMemberInitsImpl(R);
}

void Sema::checkDefaultMemberInitsImpl(RecordDecl *R) {
  unsigned ErrorsBefore = realErrors();
  std::optional<ImmediateScope> Immediates(std::in_place, *this);
  for (FieldDecl *F : R->getFields()) {
    Expr *Init = F->getDefaultInit();
    if (!Init || !F->getType())
      continue;
    // Its immediate invocations are computed where it is used (CWG2631),
    // by each constructor and aggregate initialization that uses it.
    DeferScope Defer(*this, F);
    EarlyUseScope Early(*this, R, F);
    llvm::SaveAndRestore<const FieldDecl *> Default(DefaultOf, F);
    bool Checked = !checkExpr(Init, F->getType()).isNull();
    if (Defer.found())
      F->setComputedPerUse();
    if (!Checked)
      continue;
    // The elements of the list would die at the end of the constructor
    // that made the object, and leave the member pointing at nothing.
    if (const ListInit *L = Body->listInitOf(Init); L && !L->Ctor) {
      error(Init->getLoc(),
            "member '" + F->getName() + "' would view elements that are "
            "gone once the object is made: those of '{...}' live until the "
            "end of the full expression; store them in a 'std::vector'",
            Init->getRange());
      continue;
    }
    if (Expr *Value =
            convertTo(Init, F->getType(), ConversionSite::Initialization);
        Value && F->getType()->isReference())
      checkBoundMember(F, Value);
    if (Defer.found())
      F->setComputedPerUse();
  }
  finishImmediates(nullptr);
  Immediates.reset();
  // An initializer with an error leaves no way to make an object of the
  // class: code that makes one cannot be turned into KIR or run.
  if (realErrors() != ErrorsBefore)
    R->setInvalid();
  // Checked once the class is complete, so they may ask for its size, and
  // for a class made from a template, for each one, as in C++. They are
  // code of the class, also when it is completed for a function that
  // uses it.
  llvm::SaveAndRestore<const BodyInfo *> InAssert(CompileTimeBody, Body);
  for (StaticAssertStmt *A : R->getStaticAsserts())
    checkStaticAssert(A);
}

const FieldDecl *Sema::findUninitializedField(const RecordDecl *R) const {
  // A union holds the member that has a default value. Without one
  // nothing says which member a new object holds.
  if (R->isUnion())
    return R->getDefaultUnionMember() || R->getFields().empty()
               ? nullptr
               : R->getFields()[0];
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
  return "member '" + F->getName().str() + "'";
}

std::string Sema::describeFieldOf(const RecordDecl *R, const FieldDecl *F) {
  // "its member 'x'", or "'B's member 'x'" for one further inside.
  std::string Whose = F->getParent() == R
                          ? std::string("its ")
                          : "'" + F->getParent()->getName().str() + "'s ";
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
  // A constructor template that can be called without arguments: one
  // whose only parameter is a pack. What it makes for none is the
  // default constructor; of two, the more specialized one (spec §8.6).
  if (!LookedForDefault.insert(R).second)
    return nullptr;
  llvm::SmallVector<FunctionDecl *, 2> Found;
  for (const TemplateDecl *T : R->getConstructorTemplates()) {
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
  if (!R->isInstantiated()) {
    error(F->getNameLoc(),
          llvm::Twine("the ") + (IsMove ? "move " : "copy ") +
              (IsCtor ? "constructor" : "assignment operator") + " of " +
              (R->isUnion() ? "union '" : "'") + R->getName() +
              "' cannot be '= default' because " + Why);
    if (!IsCtor)
      F->setReturnType({});
  } else if (IsMove && (R->isDeleted(Copy) ||
                        (IsCtor ? R->getCopyConstructor()
                                : R->getCopyAssignment()))) {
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
  if (R->isUnion()) {
    declareUnionSpecialMembers(R);
    return;
  }
  // A class with virtual bases is not an aggregate: its objects are made
  // by a constructor, which knows whether it makes a whole object
  // (spec §5.7). Without one declared, the compiler's, if every member
  // and base can be made without being told how.
  if (R->hasVirtualBases() && !R->hasConstructors()) {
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
  const FieldDecl *NeedsCare = nullptr, *NeedsDestruction = nullptr;
  for (const FieldDecl *F : R->getFields()) {
    const RecordDecl *M = RecordDecl::classOf(F);
    if (!M)
      continue;
    if (!NeedsCare && !M->hasTrivialCopy())
      NeedsCare = F;
    if (!NeedsDestruction && M->needsDestruction())
      NeedsDestruction = F;
  }
  const FieldDecl *ConstField = nullptr;
  for (const FieldDecl *F : R->getFields())
    if (F->getType() && F->getType().isConst() && !ConstField)
      ConstField = F;

  // Nobody else destroys the members, so a union with a member that
  // needs it has to have a destructor that sees to it.
  const FunctionDecl *Dtor = R->getDestructor();
  if (NeedsDestruction && (!Dtor || Dtor->isDefaulted())) {
    error(Dtor ? Dtor->getNameLoc() : R->getNameLoc(),
          "union '" + R->getName() + "' needs a destructor with a body: its "
          "member '" + NeedsDestruction->getName() + "' has to be destroyed "
          "when it is the one the union holds, and only the union's own "
          "code knows whether it is");
    note(NeedsDestruction->getNameLoc(),
         "member '" + NeedsDestruction->getName() + "' is declared here");
  }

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
    for (Expr *Arg : Other.Args)
      checkExpr(Arg);
  }
  // "T{a, b}", checked as the same expression anywhere else: which
  // constructor runs is chosen the same way.
  auto *List = Ctx.create<InitListExpr>(nullptr, MI.Args,
                                        llvm::SMRange(MI.NameLoc, MI.NameLoc));
  setType(List, R->getType());
  bool Valid = !checkInitList(List).isNull();
  const FunctionDecl *Target = Valid ? Body->constructorOf(List) : nullptr;
  if (Valid && !Target) {
    // "T{}" of a class whose members all have defaults.
    error(MI.NameLoc, "'" + MI.Name + "{...}' hands the object to another "
                      "constructor, and this one does not take these "
                      "arguments");
    Valid = false;
  }
  Body->addMemberInit(nullptr, Valid ? List : nullptr, 0);
  if (!Valid)
    return;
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
  if (MI.IsExpansion) {
    error(MI.EllipsisLoc, "'...' follows the initializer of the base class, "
                          "which is not a member pack");
    return nullptr;
  }
  for (const FieldDecl *F : R->getBaseFields())
    if (!F->getType())
      return nullptr;
  // "Box() : Base{1}" for a base made from "template<...> struct Base":
  // the name of the template is enough, as in C++.
  const auto *Named = dyn_cast<NamedTypeRepr>(MI.BaseType);
  if (Named && Named->getQualifier().empty() && !Named->hasTemplateArgs() &&
      !Named->getOuter())
    for (const FieldDecl *F : R->getBaseFields())
      if (const RecordDecl *Base = RecordDecl::classOf(F);
          Base->getTemplate() && Named->getName() == Base->getName())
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
    EarlyUseScope Early(*this, Ctor->getParent(), nullptr);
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
    } else if (!Field) {
      error(MI.NameLoc,
            "'" + R->getName() + "' has no data member '" + MI.Name + "'");
      Valid = false;
    } else if (Field->getParent() == R && Initialized[Field->getIndex()]) {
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
      Initialized[Field->getIndex()] = true;
      // Members are always initialized in the order they are declared, so
      // a list in another order would only mislead (spec §5.2).
      if (Last && Field->getIndex() < Last->getIndex()) {
        if (Field->isBase())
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

    unsigned Written = &MI - Ctor->getMemberInits().begin();
    std::optional<EarlyUseScope> Early;
    if (Valid && Field)
      Early.emplace(*this, R, Field);
    if (!Valid || !Field->getType()) {
      for (Expr *Arg : Args)
        checkExpr(Arg);
      Body->addMemberInit(Valid ? Field : nullptr, nullptr, Written);
      return;
    }
    // "r{x}" binds a reference member to x.
    if (Field->getType()->isReference()) {
      Body->addMemberInit(Field, checkReferenceMemberInit(Field, MI, Args),
                          Written);
      return;
    }
    // "m{a, b}" initializes the member the way "T m{a, b};" initializes a
    // variable, and is checked as the same expression: T{a, b}.
    auto *List = Ctx.create<InitListExpr>(
        nullptr, Args, llvm::SMRange(MI.NameLoc, MI.NameLoc));
    setType(List, Field->getType().withoutConst());
    // The base is only part of the object: it may be abstract.
    llvm::SaveAndRestore<const InitListExpr *> Base(
        BaseInit, Field->isBase() ? List : nullptr);
    Body->addMemberInit(Field, checkInitList(List) ? List : nullptr, Written);
  };

  for (const MemberInit &MI : Ctor->getMemberInits()) {
    if (MI.IsDelegation) {
      error(MI.NameLoc, "'" + MI.Name + "{...}' hands the object to another "
                        "constructor, so it is the whole member initializer "
                        "list; it comes first and alone");
      for (Expr *Arg : MI.Args)
        checkExpr(Arg);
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
      const FieldDecl *BaseField = checkBaseInit(R, MI);
      if (!BaseField) {
        for (Expr *Arg : MI.Args)
          checkExpr(Arg);
        if (R->getBaseField())
          for (const FieldDecl *B : R->getBaseFields())
            Initialized[B->getIndex()] = true; // not also "not initialized"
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
        Initialized[Field->getIndex()] = true;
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
        Args.push_back(Ctx.create<PackElementExpr>(Arg, Kept, K,
                                                   elementInfo()));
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

Expr *Sema::checkReferenceMemberInit(const FieldDecl *Field,
                                     const MemberInit &MI,
                                     llvm::ArrayRef<Expr *> Args) {
  if (Args.size() != 1) {
    for (Expr *Arg : Args)
      checkExpr(Arg);
    error(MI.NameLoc, "member '" + Field->getName() +
                          "' is a reference; it is bound to one object, as in '" +
                          Field->getName() + "{x}'");
    return nullptr;
  }
  if (!checkExpr(Args[0], Field->getType()->getReferent()))
    return nullptr;
  Expr *Init =
      convertTo(Args[0], Field->getType(), ConversionSite::Initialization);
  if (!Init || !checkBoundMember(Field, Init))
    return nullptr;
  return Init;
}

bool Sema::checkBoundMember(const FieldDecl *Field, const Expr *Init) {
  // The temporary would be destroyed at the end of the constructor's
  // initializer, before anyone can use the object ([class.base.init]/8).
  const Expr *Temp = Body->anyExtendedTemporary(Init);
  if (!Temp)
    return true;
  error(Temp->getLoc(),
        "reference member '" + Field->getName() +
            "' would be bound to a temporary value, which is destroyed "
            "before the object can be used; make the member an object, or "
            "bind it to one that lives longer",
        Temp->getRange());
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

/// What to do instead of defaulting a comparison, which C++ allows.
static const char *comparisonHint(const FunctionDecl *F) {
  return llvm::StringSwitch<const char *>(F->getName())
      .Cases({"operator==", "operator!=", "operator<=>", "operator<",
              "operator>", "operator<=", "operator>="},
             "; a comparison is written out: Kern does not write one member "
             "by member yet")
      .Default("");
}

bool Sema::resolveSignature(FunctionDecl *F) {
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
  if (Deduced && F->isDefaulted()) {
    error(F->getNameLoc(),
          F->getName() == "operator="
              ? llvm::Twine("a defaulted assignment operator is declared as "
                            "'") + F->getParent()->getName() +
                    "& operator=(...)'"
              : llvm::Twine("only a constructor, a destructor or an "
                            "assignment operator can be '= default'") +
                    comparisonHint(F));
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
    bool Exported = !F->isInstantiated() && !RootSpecialization &&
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
    ScopeRAII Earlier(*this);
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
        Scopes.back()[P->getName()] = P;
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
    ScopeRAII Params(*this);
    for (ParamDecl *P : F->getParams())
      if (!P->getName().empty() && P->getPackIndex() < 0)
        Scopes.back()[P->getName()] = P;
    for (const ParamDecl *Pack : F->getPackPatterns())
      if (!Pack->getName().empty())
        Scopes.back()[Pack->getName()] = packOfParams(F, Pack);
    llvm::SaveAndRestore<FunctionDecl *> In(CurFunction, F);
    llvm::SaveAndRestore<BodyInfo *> NoBody(Body, nullptr);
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
  if (F->isNodiscard() && Ret->isVoid()) {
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
    }
    // "struct D : A, A": which one would 'A' mean? C++ rejects it too.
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
    if (!Bases[I]->isVirtualBase() && R->isAmbiguousBase(Base))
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
        if (C->getName() == M->getName() && clashesWithObjectParam(M, C)) {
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
      if (!C->isDestructor() && C->getName() == M->getName() &&
          haveSameParams(C, M))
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
    if (Dtor && !AnyBasePolymorphic &&
        (Dtor->isOverrideWritten() || Dtor->isFinal()))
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
  // the bases. Assignment is never taken from a base: every class has
  // its own, declared or not, as in C++.
  const RecordDecl *C = Name == "operator=" ? R : declaringClass(R, Name);
  if (!C || !declaresMember(C, Name))
    return;
  if (Name == "operator=") {
    for (FunctionDecl *M : C->getMethods())
      if (M->getName() == Name)
        Out.push_back(M);
    return;
  }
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
  const Expr *RA = A->getRequiresClause(), *RB = B->getRequiresClause();
  if (!RA != !RB)
    return false;
  return !RA ||
         templateText(RA->getRange(), A) == templateText(RB->getRange(), B);
}
} // namespace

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
      error(F->getNameLoc(),
            "'" + F->getName() + "' is declared again with the same "
            "parameters but a different " +
                (Prev->getReturnType() != F->getReturnType() ? "return type"
                                                             : "linkage") +
                "; overloads must differ in their parameters");
      note(Prev->getNameLoc(), "previous declaration is here");
      F->setReturnType({});
    } else if (Prev->getBody() && F->getBody()) {
      error(F->getNameLoc(), "redefinition of '" + F->getName() + "'");
      note(Prev->getNameLoc(), "previous definition is here");
      F->setReturnType({});
    } else {
      rejectLaterDefaults(F);
      checkRedeclaredDeleted(F, Prev);
      checkRedeclaredConstexpr(F, Prev);
      F->setCanonical(Prev);
      if (F->getBody())
        Prev->setDefinition(F);
      // 'export' on any declaration of a function exports the function.
      if (F->isExported())
        Prev->setExported();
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

  if (const FieldDecl *Clash = R->findField(M->getName())) {
    error(M->getNameLoc(), "'" + M->getName() + "' is already a data member "
                           "of '" + R->getName() + "'");
    note(Clash->getNameLoc(), "previous declaration is here");
    M->setReturnType({});
    return;
  }
  if (const EnumDecl *Clash = R->findEnum(M->getName());
      Clash && !M->isOperator()) {
    error(M->getNameLoc(), "'" + M->getName() + "' is already a member type "
                           "of '" + R->getName() + "'");
    note(Clash->getNameLoc(), "previous declaration is here");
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
    if (Prev->getName() == M->getName() && Prev->getReturnType() &&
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
    if (Prev->getName() == M->getName() && Prev->getReturnType() &&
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
    if (Prev->getName() == M->getName() && Prev->getReturnType() &&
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
    if (Prev->getName() == M->getName() && Prev->getReturnType() &&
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
      return Fail("only a constructor, a destructor or an assignment "
                  "operator can be '= default'");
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
    // named a type of the other.
    bool Here = false;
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
  if (Op == "<=>" && !isOrderingType(F->getReturnType()))
    return Fail("'operator<=>' must return 'std::strong_ordering' or "
                "'std::partial_ordering', because 'a < b' is worked out "
                "from it");
  if (Op == "==" && !F->getReturnType()->isBool())
    return Fail("'operator==' must return 'bool', because 'a != b' means "
                "'!(a == b)'");

  // "operator=" taking another object of the same class is the copy
  // assignment operator or the move assignment operator.
  bool IsCopyOrMove = false, IsMove = false;
  if (Op == "=") {
    QualType P = Params.back()->getType();
    IsCopyOrMove =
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
  } else if (F->isDefaulted()) {
    return Fail(std::string("only a constructor, a destructor or an "
                            "assignment operator can be '= default'") +
                comparisonHint(F));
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
    error(F->getQualifierLoc(), "'" + F->getQualifier() + "' is not a class");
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
    if (M->getName() == F->getName() || F->isConstructor())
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
    collectMethods(R, F->getName(), Named);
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
  // Whether the body can be run: no error, and nothing broken used.
  unsigned ErrorsAtStart = realErrors();
  unsigned UnsoundAtStart = UnsoundUses;
  auto Sound = [&] {
    if (realErrors() != ErrorsAtStart || UnsoundUses != UnsoundAtStart ||
        F->getBody()->hasParseErrors())
      return false;
    // What it returns, and its parameters, are made and destroyed here.
    if (!isWhole()) {
      if (!isSoundType(F->getReturnType()))
        return false;
      for (const ParamDecl *P : F->getParams())
        if (!isSoundType(P->getType()))
          return false;
    }
    // A constructor or destructor deals with every member, also through
    // default member initializers and destructors not written here.
    if (const RecordDecl *R = F->getParent();
        R && !isWhole() && (F->isConstructor() || F->isDestructor()))
      return isSoundType(R->getType());
    return true;
  };
  // It uses its class, and it makes and destroys its parameters and what
  // it returns.
  if (const RecordDecl *R = F->getParent(); R && !R->isClosure())
    completeClass(R);
  for (const ParamDecl *P : F->getParams())
    requireComplete(P->getType(), nullptr);
  requireComplete(F->getReturnType(), nullptr);
  // Afterwards, the body's own errors and broken uses are its own: the
  // code around it, if any, only calls it.
  llvm::scope_exit Contain([&] {
    ErrorsOfNestedBodies += realErrors() - ErrorsAtStart;
    UnsoundUses = UnsoundAtStart;
  });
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
  // What is found out about the body is recorded with the function.
  llvm::SaveAndRestore<bool> Scratch(ScratchInUse);
  std::unique_ptr<BodyInfo> Nested;
  if (KeepBodyInfo) {
    Body = Ctx.createBodyInfo(F->getFirstExpr(), F->getNumExprs(),
                              F->getNumLocals());
    F->setBodyInfo(Body);
  } else if (ScratchInUse) {
    Nested = std::make_unique<BodyInfo>();
    Nested->reset(F->getFirstExpr(), F->getNumExprs(), F->getNumLocals());
    Body = Nested.get();
  } else {
    ScratchBody.reset(F->getFirstExpr(), F->getNumExprs(), F->getNumLocals());
    Body = &ScratchBody;
    ScratchInUse = true;
  }

  // Parameters live in the same scope as the outermost block of the body,
  // so a local variable cannot reuse a parameter's name, as in C++.
  FunctionScopeBase = Scopes.size();
  Scopes.emplace_back();
  llvm::scope_exit PopScope([&] { Scopes.pop_back(); });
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
  checkCompound(F->getBody(), /*NewScope=*/false);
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

  const BodyInfo &Info = *Body;
  Own.reset();

  // The body goes on to the next stage at once, while what was found out
  // about it is at hand. The default member initializers of classes that
  // the body was the first to name are checked before that: code that
  // creates such an object evaluates them.
  checkInstantiatedMemberInits();
  if (!Sound())
    UnsoundBodies.insert(F);
  else if (OnBodyChecked && !OnlyForReturnType)
    OnBodyChecked(F, Info);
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

void Sema::checkSynthesizedBody(FunctionDecl *F) {
  if (!BodiesChecked.insert(F).second)
    return;
  // Made once, for good, whoever asks. Its code is made by the module
  // that uses it, also when that happens inside a body checked only for
  // its return type.
  llvm::SaveAndRestore<QuestionContext> Asked(*this);
  static_cast<QuestionContext &>(*this) = {};
  InstantiationDepth = Asked.get().InstantiationDepth;
  CurUses = Asked.get().CurUses;
  BodyInfo *Info = Ctx.createBodyInfo(0, 0, 0);
  if (KeepBodyInfo)
    F->setBodyInfo(Info);
  // What it does with each member and base, and with the virtual bases,
  // which are its to make too. That is its own code: an object a
  // consteval constructor makes is recorded with it.
  {
    PieceSwitch Own(*this);
    Body = Info;
    CurFunction = F;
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
      else
        markDefaultInitUsed(V, F->getNameLoc());
    for (const FieldDecl *Field : R->getFields())
      markDestroyUsed(Field->getType());
    // The default values of the members, computed for this constructor;
    // and those of members of classes without constructors, which it
    // makes inline.
    if (!IsCopy && !IsMove && F == R->getDefaultConstructor()) {
      useMemberDefaults(R, F->getNameLoc(), /*Fresh=*/true, F);
      for (const FieldDecl *Field : R->getFields())
        if (const RecordDecl *M = RecordDecl::classOf(Field);
            M && !Field->getDefaultInit())
          markDefaultInitUsed(M, F->getNameLoc());
    }
    // A class with virtual bases has no constexpr constructors: this one
    // cannot become immediate.
    finishImmediates(nullptr);
  }
  const RecordDecl *R = F->getParent();
  // It evaluates the default member initializers, of a class made from a
  // template too.
  checkInstantiatedMemberInits();
  // Made from the members: it can be run if the class can be laid out.
  if (!isWhole() && !isSoundType(R->getType()))
    UnsoundBodies.insert(F);
  else if (OnBodyChecked && !OnlyForReturnType)
    OnBodyChecked(F, *Info);
}

bool Sema::requireReturnType(FunctionDecl *F, llvm::SMLoc Loc,
                             llvm::SMRange Range) {
  if (!F->hasPendingReturnType())
    return !F->getReturnType().isNull();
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
    checkInstantiatedBody(F);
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
  ContextSwitch Switch(*this);
  Scopes.resize(1);
  CurModule = Home;
  CurFile = File;
  CurUses = Switch.outer().CurUses;
  InstantiationDepth = Switch.outer().InstantiationDepth;
  OnlyForReturnType = OnlyType;
  checkFunctionBody(F);
}

bool Sema::isWhole() const { return Diags.getNumErrors() == HarmlessErrors; }

unsigned Sema::realErrors() const {
  return Diags.getNumErrors() - HarmlessErrors - ErrorsOfNestedBodies;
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
    checkInstantiatedBody(F);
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
    Scopes.emplace_back();
    llvm::scope_exit Leave([&] { Scopes.pop_back(); });
    Scopes.back()["auto"] = Ctx.create<TypeAliasDecl>(
        "auto", Placeholder->getRange().Start, Auto);
    // The constraint of a template is checked again for other arguments.
    llvm::SaveAndRestore<BodyInfo *> In(Body, Ctx.createBodyInfo());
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

QualType Sema::deduceReturnType(QualType Placeholder, Expr *Value) {
  QualType ValueTy = typeOf(Value) ? typeOf(Value) : checkExpr(Value);
  if (!ValueTy)
    return {};
  if (ValueTy->isNullPtr()) {
    error(Value->getLoc(),
          "cannot work out a return type from 'nullptr'; write the type",
          Value->getRange());
    return {};
  }
  // "decltype(auto)": by the rules of decltype, a reference for an
  // lvalue, the declared type for a name.
  if (const auto *D = llvm::dyn_cast_if_present<DecltypeTypeRepr>(
          CurFunction->getReturnTypeRepr());
      D && D->isAuto()) {
    QualType Ty = decltypeOf(Value, ValueTy);
    return checkPlaceholder(D, Ty, Value->getLoc(), Value->getRange())
               ? Ty
               : QualType();
  }
  QualType Pattern = Placeholder.getNonReferenceType();
  if (Placeholder->isReference() && ValueTy->isVoid()) {
    error(Value->getLoc(), "cannot return a reference to 'void'",
          Value->getRange());
    return {};
  }
  // "auto": the value, without const. "auto&" refers to the object as it
  // is, const included; "const auto&" adds const.
  QualType Auto;
  QualType Ty = deducePlaceholder(
      Pattern, Placeholder->isReference() ? ValueTy : ValueTy.withoutConst(),
      Auto);
  if (!Ty) {
    error(Value->getLoc(),
          "'" + CurFunction->getName() + "' returns a pointer, '" +
              toString(Pattern) + "', and this value has type '" +
              toString(ValueTy) + "'",
          Value->getRange());
    return {};
  }
  if (Placeholder->isReference()) {
    // "auto&&" is an ordinary reference to an object still in use.
    bool Forwarding = Placeholder->isRValueReference() &&
                      Pattern->isBuiltin(BuiltinTypeKind::Auto) &&
                      !Pattern.isConst() && isLValue(Value);
    if (Forwarding)
      Auto = Ctx.getReferenceType(Auto);
    Ty = Ctx.getReferenceType(Ty,
                              Placeholder->isRValueReference() && !Forwarding);
  } else {
    Ty = Ty.withoutConst();
  }
  return checkPlaceholder(CurFunction->getReturnTypeRepr(), Auto,
                          Value->getLoc(), Value->getRange())
             ? Ty
             : QualType();
}

// A deliberately simple, purely structural analysis. It never looks at the
// value of a condition, except that a loop whose condition is the word "true",
// or which has none, is known not to finish without a break.
bool Sema::neverFallsThrough(const Stmt *S) const {
  // Whether a loop body contains a break that leaves this very loop.
  struct BreakFinder {
    const BodyInfo &Info;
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
          return find(Info.takesThen(If) ? If->getThen() : If->getElse());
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
    const BodyInfo &Info;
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
          return find(Info.takesThen(If) ? If->getThen() : If->getElse(),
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
    return true;
  case Stmt::K_Expr: {
    // "std::panic(...);": a call of a function that does not come back.
    const Expr *E = cast<ExprStmt>(S)->getExpr();
    while (const auto *P = dyn_cast<ParenExpr>(E))
      E = P->getInner();
    const auto *Call = dyn_cast<CallExpr>(E);
    const FunctionDecl *Callee = Call ? Body->calleeOf(Call) : nullptr;
    return Callee && Callee->isNoreturn();
  }
  case Stmt::K_Compound:
    for (const Stmt *Child : cast<CompoundStmt>(S)->getBody())
      if (neverFallsThrough(Child))
        return true;
    return false;
  case Stmt::K_If: {
    const auto *If = cast<IfStmt>(S);
    if (If->isConstexpr()) {
      const Stmt *Taken = Body->takesThen(If) ? If->getThen() : If->getElse();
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
    if (!Sw->hasDefault() && !Body->isExhaustive(Sw))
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
      const Stmt *Taken = Body->takesThen(If) ? If->getThen() : If->getElse();
      return Taken && leavesCase(Taken);
    }
    return If->getElse() && leavesCase(If->getThen()) &&
           leavesCase(If->getElse());
  }
  default:
    return neverFallsThrough(S);
  }
}

void Sema::checkSwitch(SwitchStmt *S) {
  // The variable of "switch (init; value)" is visible in every case, and
  // none of them can redeclare it.
  ScopeRAII SwitchScope(*this);
  if (S->getInit())
    checkStmt(S->getInit());
  QualType Ty = checkExpr(S->getCond()).withoutConst();
  if (Ty && Ty->isRecord()) {
    // An object of a class that converts to one integer or enum type
    // ([conv.general]/5).
    if (!convertToSwitchable(S->getCond()))
      return;
    Ty = typeOf(S->getCond()).withoutConst();
  }
  if (Ty && !Ty->isInteger() && !Ty->isChar() && !Ty->isEnum()) {
    error(S->getCond()->getLoc(),
          "cannot switch on a value of type '" + toString(Ty) +
              "'; only on an integer, a char or an enum (spec §7.3)" +
              (Ty->isBool() ? "; use 'if'" : ""),
          S->getCond()->getRange());
    Ty = {};
  }

  if (Ty)
    buildTyped(S->getCond(), FullExprUse::Value, Ty);

  // "using enum" in front of the first case holds for all of them.
  for (UsingEnumStmt *U : S->getUsings())
    checkUsingEnum(U);

  ++SwitchDepth;
  llvm::DenseMap<uint64_t, llvm::SMLoc> Seen;
  llvm::SMLoc Default;
  llvm::ArrayRef<SwitchSection> Sections = S->getSections();
  for (size_t I = 0; I != Sections.size(); ++I) {
    const SwitchSection &Section = Sections[I];
    for (const CaseLabel &L : Section.Labels) {
      if (!L.Value) {
        if (Default.isValid()) {
          error(L.Loc, "a switch has one 'default' at most");
          note(Default, "the first one is here");
        }
        Default = L.Loc;
        continue;
      }
      // A literal that needs more than 32 bits gets them from the value
      // the switch is on.
      bool Wide = Ty && Ty->isInteger() && Ty->getIntegerWidth() >= 32;
      QualType LabelTy =
          checkExpr(L.Value, Wide ? Ty : QualType()).withoutConst();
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
          evaluateConstant(L.Value, "the value of a case");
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
      Body->setCaseValue(L.Value, Bits);
    }

    llvm::ArrayRef<Stmt *> Stmts = Section.Body->getBody();
    bool Last = I + 1 == Sections.size();
    const Stmt *Final = Stmts.empty() ? nullptr : Stmts.back();
    if (Final && isa<FallthroughStmt>(Final) && !Last)
      Fallthroughs.insert(Final);
    {
      // The statements of a case are a scope: a variable declared in one
      // case does not exist in the next, so no case starts in the middle
      // of the life of an object.
      checkSubstatement(Section.Body);
    }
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
      if (!Seen.count(Name->getValue()) && ++Count <= 4)
        Missing += (Missing.empty() ? "'" : ", '") + Name->getName().str() + "'";
    if (Count > 4)
      Missing += " and " + std::to_string(Count - 4) + " more";
    if (Count)
      error(S->getLoc(), "this switch on '" + toString(Ty) +
                             "' has no case for " + Missing +
                             "; add the cases, or a 'default'");
    // Also after the error: "can reach the end of the function" on top
    // of it would say the same thing twice.
    Body->setExhaustive(S);
  }
}

bool Sema::convertToSwitchable(Expr *E) {
  QualType From = typeOf(E);
  requireComplete(From, nullptr);
  llvm::SmallVector<QualType, 2> Types;
  for (const FunctionDecl *M : From->getRecordDecl()->getMethods()) {
    if (!M->isConversion() || !M->isConverting() || !M->getReturnType() ||
        !M->acceptsObject(From.isConst(), !isLValue(E)))
      continue;
    QualType To = M->getReturnType().getNonReferenceType().withoutConst();
    if ((To->isInteger() || To->isBool() || To->isChar() || To->isEnum()) &&
        !llvm::is_contained(Types, To))
      Types.push_back(To);
  }
  if (Types.size() == 1) {
    bool Ambiguous = false;
    if (const FunctionDecl *Fn = findUserConversion(E, Types[0], Ambiguous))
      return applyUserConversion(E, Fn, Types[0],
                                 ConversionSite::Initialization);
  }
  std::string All;
  for (QualType T : Types)
    All += (All.empty() ? "'" : ", '") + toString(T) + "'";
  error(E->getLoc(),
        "cannot switch on a value of type '" + toString(From.withoutConst()) +
            "': " +
            (Types.size() > 1
                 ? "it converts to more than one type (" + All +
                       "); write which one is meant"
                 : "it has no 'implicit' conversion to an integer, a char "
                   "or an enum"),
        E->getRange());
  return false;
}

void Sema::resolveUnderlyingType(EnumDecl *E) {
  if (!E->getUnderlyingRepr())
    return;
  QualType U = resolveType(E->getUnderlyingRepr()).withoutConst();
  if (U && !U->isInteger())
    error(E->getUnderlyingRepr()->getRange().Start,
          "an enum is stored as an integer, not as '" + toString(U) + "'",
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
    declareMemberEnums(N, File);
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
  E->setLocal(CurFunction, LocalEnumCounts[CurFunction]++);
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
  if (A->getTarget()) // null after a syntax error
    T = resolveType(A->getTarget(), /*AllowAuto=*/false,
                    /*AllowFunction=*/true);
  // Declared after an error too, so that its uses are not reported.
  declare(Ctx.create<TypeAliasDecl>(A->getName(), A->getNameLoc(), T));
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
    auto [It, New] = Scopes.back().try_emplace(Name->getName(), Name);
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

const ConstValue *Sema::constantValue(const Expr *E, QualType T) {
  auto Make = [&](ConstValue::Kind K) {
    auto *V = Ctx.create<ConstValue>();
    V->TheKind = K;
    return V;
  };
  while (const auto *P = llvm::dyn_cast_or_null<ParenExpr>(E))
    E = P->getInner();
  if (T->isInteger() || T->isBool() || T->isChar() || T->isEnum()) {
    if (!E)
      return Make(ConstValue::Zero);
    std::optional<llvm::APSInt> Value = evaluate(E);
    if (!Value)
      return nullptr;
    ConstValue *V = Make(ConstValue::Int);
    V->Int64 = Value->getZExtValue();
    return V;
  }
  if (T->isPointer()) {
    if (!E || isa<NullptrLiteral>(E))
      return Make(ConstValue::Zero);
    // c"text": where the characters are.
    const auto *Text = dyn_cast<StringLiteral>(E);
    if (!Text)
      return nullptr;
    ConstValue *V = Make(ConstValue::String);
    V->Digits = Body->bytesOf(Text);
    return V;
  }
  if (T->isFloating()) {
    if (!E)
      return Make(ConstValue::Zero);
    // A literal, with a sign perhaps.
    bool Negative = false;
    while (true) {
      if (const auto *P = dyn_cast<ParenExpr>(E))
        E = P->getInner();
      else if (const auto *U = dyn_cast<UnaryExpr>(E);
               U && (U->getOp() == UnaryOp::Minus ||
                     U->getOp() == UnaryOp::Plus)) {
        Negative ^= U->getOp() == UnaryOp::Minus;
        E = U->getOperand();
      } else
        break;
    }
    const auto *Literal = dyn_cast<FloatLiteral>(E);
    if (!Literal)
      return nullptr;
    std::string Digits = (Negative ? "-" : "") + Literal->getDigits();
    ConstValue *V = Make(ConstValue::Float);
    V->Digits = Ctx.copyString(Digits);
    return V;
  }
  if (!T->isRecord())
    return nullptr;
  // A class without constructors: its members, each a constant. One
  // with constructors would take running them here.
  const RecordDecl *R = T->getRecordDecl();
  // "text": the two members of a std::string_view, where the characters
  // are and how many (Sema::stringViewClass). Not another class made from
  // one, such as a std::string, which a constructor builds.
  if (const auto *Text = llvm::dyn_cast_or_null<StringLiteral>(E);
      Text && !Text->isCString() &&
      Body->ownTypeOf(Text)->getRecordDecl() == R) {
    ConstValue *Chars = Make(ConstValue::String);
    Chars->Digits = Body->bytesOf(Text);
    ConstValue *Size = Make(ConstValue::Int);
    Size->Int64 = Chars->Digits.size();
    ConstValue *V = Make(ConstValue::Aggregate);
    V->Members = Ctx.copyArray<const ConstValue *>({Chars, Size});
    return V;
  }
  // Another constant: the same value.
  if (const auto *Ref = llvm::dyn_cast_or_null<DeclRefExpr>(E)) {
    const auto *Other = llvm::dyn_cast_or_null<VarDecl>(Body->declOf(Ref));
    // Not a constinit variable: what it holds can have changed. Nor a
    // reference, whose value is an address. Nor a value with a mutable
    // member, which is not a part of the constant: copying it is an error
    // the computation reports.
    return Other && Other->isGlobal() && Other->isConstexpr() &&
                   Other->getType() && !Other->getType()->isReference() &&
                   !hasMutableMember(Other->getType())
               ? Other->getValue()
               : nullptr;
  }
  if (!R->isValid() || R->isUnion() || R->hasConstructors() ||
      R->needsDestruction())
    return nullptr;
  // The default values of the members of a class made from a template
  // are checked when the class is first used for an object.
  if (R->isInstantiated())
    checkInstantiatedMemberInits(const_cast<RecordDecl *>(R));
  llvm::ArrayRef<Expr *> Args;
  if (const auto *List = llvm::dyn_cast_or_null<InitListExpr>(E)) {
    if (Body->isCopy(List) || Body->constructorOf(List))
      return nullptr;
    Args = Body->argsOf(List, List->getArgs());
  } else if (E) {
    return nullptr;
  }
  llvm::SmallVector<const ConstValue *, 8> Members;
  for (const FieldDecl *F : R->getFields()) {
    const ConstValue *Member;
    if (QualType FT = F->getType(); FT->isArray()) {
      // std::array: an Aggregate of its elements, the values and then
      // what an element is without one; all zero is Zero.
      QualType Elem = FT->getElementType();
      const ConstValue *Rest = nullptr;
      if (Args.size() < FT->getArraySize() &&
          !(Rest = constantValue(nullptr, Elem)))
        return nullptr;
      llvm::SmallVector<const ConstValue *, 16> Elements;
      bool AllZero = !Rest || Rest->TheKind == ConstValue::Zero;
      for (Expr *Arg : Args) {
        const ConstValue *Element = constantValue(Arg, Elem);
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
    if (F->getIndex() < Args.size() && Args[F->getIndex()]) {
      Member = constantValue(Args[F->getIndex()], F->getType());
    } else if (F->getDefaultInit()) {
      // Checked with the class, which keeps what was found out.
      if (!R->getBodyInfo())
        return nullptr;
      llvm::SaveAndRestore<BodyInfo *> In(Body, R->getBodyInfo());
      Member = constantValue(F->getDefaultInit(), F->getType());
    } else {
      Member = constantValue(nullptr, F->getType());
    }
    if (!Member)
      return nullptr;
    Members.push_back(Member);
  }
  ConstValue *V = Make(ConstValue::Aggregate);
  V->Members = Ctx.copyArray<const ConstValue *>(Members);
  return V;
}

bool Sema::checkGlobal(VarDecl *V, llvm::SMLoc Loc) {
  if (V->isInvalid())
    return false;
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
    Body = Ctx.createBodyInfo(V->getFirstExpr(), V->getNumExprs(), 1);
    CurUses = Deps ? &Deps->of(V) : nullptr;
    InstantiationDepth = Switch.outer().InstantiationDepth;
    V->setBodyInfo(Body);
    // The scope the variable is declared in while it is checked; at
    // namespace scope it has been declared.
    Scopes.resize(2);

    // A constant of a class sees the names of the class, and in one made
    // from a template what the template parameters stand for.
    inClassOf(V->getParentClass(), [&] {
    llvm::SaveAndRestore<UseSet *> OwnUses(CurUses,
                                           Deps ? &Deps->of(V) : nullptr);
    llvm::SaveAndRestore<BodyInfo *> OwnBody(Body, V->getBodyInfo());
    // A lambda in it is named after it (ClosureInfo::Variable).
    llvm::SaveAndRestore<const VarDecl *> InVariable(LambdaVariable, V);
    llvm::SaveAndRestore<size_t> ScopeBase(FunctionScopeBase, Scopes.size());
    llvm::SaveAndRestore<unsigned> Compiling(CompileTimeOnly,
                                             CompileTimeOnly + 1);
    unsigned Before = Diags.getNumErrors();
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
      checkLocalVar(V);
      QualType Ty = Body->var(V).Ty;
      // Whether there is a value or not, the variable has its type.
      if (Ty)
        V->setType(V->isConstexpr() ? Ty.withConst() : Ty);
      HarmlessRAII Harmless(*this);
      if (Ty && Diags.getNumErrors() == Before) {
        // "T x{a, b};" and "T x;" of a class were turned into "T{a, b}".
        llvm::ArrayRef<Expr *> Args = V->getInitArgs();
        const Expr *Init = Body->var(V).Init;
        if (!Init && Args.size() == 1)
          Init = Args[0];
        const ConstValue *Value =
            !Ty->isReference() && (Init || Args.empty())
                ? constantValue(Init, Ty)
                : nullptr;
        if (Ty->isReference()) {
          // The address of the object it is bound to, or of the temporary,
          // which lives as long as the program does.
          QualType TempTy;
          Value = referenceValue(
              V,
              "the " + llvm::StringRef(V->isConstinit() ? "first " : "") +
                  "value of '" + V->getName() + "'",
              /*Lasting=*/true, TempTy);
          if (Value && TempTy) {
            V->setTemporary(TempTy, Value);
            auto *Address = Ctx.create<ConstValue>();
            Address->TheKind = ConstValue::Address;
            Address->Var = V;
            Address->Temporary = true;
            if (TempTy->isRecord())
              Address->Path = pathOfFields(TempTy->getRecordDecl(),
                                           Body->var(V).BoundPath);
            Value = Address;
          }
        }
        // What is not folded here is run (spec §10).
        llvm::SaveAndRestore<std::pair<const VarDecl *, const Expr *>> Of(
            ValueOf, {V, Init});
        // "T x;" of a class whose value is not its members' default
        // values alone: its destructor runs too, say.
        if (!Value && !Ty->isReference() &&
            (Init || (Args.empty() && Ty->isRecord())))
          Value = runConstant(Init, Ty,
                              "the " +
                                  llvm::StringRef(V->isConstinit() ? "first "
                                                                   : "") +
                                  "value of '" + V->getName() + "'",
                              /*Quiet=*/false, V->isConstinit(),
                              /*Cache=*/true, /*Immediate=*/false,
                              V->getNameLoc());
        if (!Value) {
          llvm::SaveAndRestore<bool> Reporting(ReportingValue, true);
          // Unless running it said why.
          if (Diags.getNumErrors() == Before)
            error(V->getNameLoc(),
                  "the compiler cannot work out the " +
                      llvm::StringRef(V->isConstinit() ? "first " : "") +
                      "value of '" + V->getName() + "'" +
                      llvm::StringRef(isWhole() ? "" : OtherErrors));
        } else {
          V->setValue(Value);
        }
      }
    }
    });
  }
  // The module of the constant depends on what working it out looked up.
  if (Deps) {
    const UseSet &Own = Deps->of(V);
    UseSet &Module = Deps->of(V->getModule());
    for (const UseSet::Name &N : Own.Names)
      Module.addName(N.first, N.second);
    for (const Decl *D : Own.Instances)
      Module.addInstance(D);
  }
}

void Sema::checkStaticAssert(StaticAssertStmt *A) {
  unsigned Before = Diags.getNumErrors();
  {
    llvm::SaveAndRestore<unsigned> Compiling(CompileTimeOnly,
                                             CompileTimeOnly + 1);
    checkCondition(A->getCond());
  }
  if (Diags.getNumErrors() != Before)
    return;
  HarmlessRAII Harmless(*this);
  std::optional<llvm::APSInt> Cond =
      evaluateConstant(A->getCond(), "the condition of a static_assert");
  llvm::SaveAndRestore<bool> Reporting(ReportingValue, true);
  if (Cond && !Cond->getBoolValue())
    error(A->getLoc(),
          A->getMessage().empty()
              ? llvm::Twine("static assertion failed")
              : "static assertion failed: " + A->getMessage(),
          A->getCond()->getRange());
}

/// The members and bases from the temporary Temp to the object E names,
/// where E is Temp or a member of a member ... of it ("f().a.b").
static void appendBoundPath(const BodyInfo &Body, const Expr *E,
                            const Expr *Temp,
                            llvm::SmallVectorImpl<const FieldDecl *> &Path) {
  if (E == Temp)
    return;
  if (const auto *P = dyn_cast<ParenExpr>(E))
    return appendBoundPath(Body, P->getInner(), Temp, Path);
  if (const auto *C = dyn_cast<CastExpr>(E)) {
    // "static_cast<Base&&>(Derived{})": on to the base.
    const Expr *Operand = C->getOperand();
    appendBoundPath(Body, Operand, Temp, Path);
    if (QualType From = Body.typeOf(Operand); From->isRecord())
      From->getRecordDecl()->findBasePath(Body.typeOf(C)->getRecordDecl(),
                                          Path);
    return;
  }
  const auto *M = cast<MemberExpr>(E);
  appendBoundPath(Body, M->getBase(), Temp, Path);
  // As Lowerer's emitFieldOf: "d.B::x" through the B first, then to the
  // class that declares the member.
  const RecordDecl *R = Body.typeOf(M->getBase())->getRecordDecl();
  if (const RecordDecl *Naming = Body.get(M).NamingClass) {
    R->findBasePath(Naming, Path);
    R = Naming;
  }
  const auto *F = cast<FieldDecl>(Body.memberOf(M));
  if (const RecordDecl *Owner = F->getParent())
    R->findBasePath(Owner, Path);
  Path.push_back(F);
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
    if (!Storage && !isAccessibleHere(Holder, F->getAccess(), R)) {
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

void Sema::checkLocalVar(VarDecl *V) {
  // After errors, a local left without a type, also silently because of
  // an error reported before, or of a class an error left invalid, cannot
  // be run, nor can the body it is in.
  llvm::scope_exit NoteUnsound([&] {
    if (!isWhole() &&
        (!isSoundType(Body->var(V).Ty) ||
         llvm::any_of(V->getBindings(), [&](const VarDecl *Name) {
           return !isSoundType(Body->var(Name).Ty);
         })))
      ++UnsoundUses;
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
  if (V->isInvalid()) {
    checkStandalone(V->getInitArgs());
    return;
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
      return;
    }

  QualType Declared = resolveOrDeduceType(V->getTypeRepr(), V->getInitArgs(),
                                          /*AllowAuto=*/true);
  if (!Declared)
    return;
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

  // "decltype(auto) x = e;": the type is decltype(e), and from there on
  // it is as if it were written.
  if (const auto *D = dyn_cast<DecltypeTypeRepr>(V->getTypeRepr());
      D && D->isAuto()) {
    if (V->getInitStyle() != VarDecl::InitStyle::Copy ||
        (isa<InitListExpr>(Args[0]) &&
         cast<InitListExpr>(Args[0])->isBracedList())) {
      error(V->getNameLoc(), "a variable declared 'decltype(auto)' needs "
                             "an initializer of the form '= value'");
      return;
    }
    QualType InitTy = checkExpr(Args[0]);
    if (!InitTy)
      return;
    if (InitTy->isVoid() || InitTy->isNullPtr()) {
      error(Args[0]->getLoc(),
            "cannot deduce a variable type from an initializer of type '" +
                toString(InitTy) + "'",
            Args[0]->getRange());
      return;
    }
    Declared = decltypeOf(Args[0], InitTy);
    if (!Declared ||
        !checkPlaceholder(D, Declared, Args[0]->getLoc(), Args[0]->getRange()))
      return;
  }

  // A reference is another name for an existing object, so there is nothing
  // to initialize: it is bound, once, to the object its initializer names.
  if (Declared->isReference()) {
    if (Args.size() != 1) {
      error(V->getNameLoc(),
            Args.size() > 1
                ? "reference '" + V->getName() + "' is bound to one object, "
                  "and " + llvm::Twine(Args.size()) + " values are given"
                : "reference '" + V->getName() + "' must be bound to an "
                  "object where it is declared");
      return;
    }
    QualType Referent = Declared->getReferent();
    bool Deduce = hasPlaceholder(Referent);
    // The hidden variable of "for (T x : {a, b})" is told its type.
    QualType InitTy = checkExpr(Args[0], Deduce ? RangeListTy : Referent);
    if (!InitTy)
      return;
    if (Deduce) {
      // "auto&" takes the object's type as it is, const included;
      // "const auto&" adds const.
      if (InitTy->isVoid() || InitTy->isNullPtr()) {
        error(Args[0]->getLoc(),
              "cannot deduce a reference type from an initializer of type '" +
                  toString(InitTy) + "'",
              Args[0]->getRange());
        return;
      }
      // "auto&&" takes anything, like "T&&" in a function template: for
      // an object still in use it is an ordinary reference to it, for a
      // value given up an rvalue reference.
      bool Forwarding = Declared->isRValueReference() &&
                        !Referent.isConst() && !Referent->isPointer();
      if (Declared->isRValueReference() && !Forwarding && isLValue(Args[0])) {
        error(Args[0]->getLoc(),
              "'" + toString(Declared) + "' cannot be bound to an object "
              "that is still in use; write '" +
                  toString(Ctx.getReferenceType(Referent)) + "'",
              Args[0]->getRange());
        return;
      }
      QualType Auto;
      QualType Object = deducePlaceholder(Referent, InitTy, Auto);
      if (!Object) {
        error(Args[0]->getLoc(),
              "'" + V->getName() + "' is declared '" + toString(Declared) +
                  "', a reference to a pointer, and its initializer has type "
                  "'" + toString(InitTy) + "'",
              Args[0]->getRange());
        return;
      }
      if (Forwarding && isLValue(Args[0]))
        Auto = Ctx.getReferenceType(Auto);
      if (!checkPlaceholder(V->getTypeRepr(), Auto, Args[0]->getLoc(),
                            Args[0]->getRange()))
        return;
      Declared = Ctx.getReferenceType(
          Object, Declared->isRValueReference() && !isLValue(Args[0]));
    }
    Expr *Init = convertTo(Args[0], Declared, ConversionSite::Initialization);
    if (!Init)
      return;
    // Bound to a temporary or to a member or base of one, the reference
    // keeps the whole temporary alive ([class.temporary]/6); the path
    // leads from it to the object the reference names.
    const Expr *Temp = Body->extendedTemporary(Args[0]);
    if (Temp) {
      llvm::SmallVector<const FieldDecl *, 4> Path;
      appendBoundPath(*Body, Args[0], Temp, Path);
      if (const RecordDecl *Base = Body->get(Args[0]).BoundBase)
        typeOf(Args[0])->getRecordDecl()->findBasePath(Base, Path);
      Body->var(V).BoundPath =
          Ctx.copyArray(llvm::ArrayRef<const FieldDecl *>(Path));
    }
    // "const std::initializer_list<T>& l = {...};": the elements live as
    // long as the list does.
    if (const ListInit *L = Body->listInitOf(Args[0]); L && !L->Ctor)
      V->setKeepsTemporaries();
    Body->var(V).Ty = Declared;
    if (V->isStaticLocal()) {
      // Bound to a temporary, the reference keeps it as long as it
      // lives, to the end of the program; the storage holds it.
      // Otherwise the storage holds the address of an object. A
      // temporary of a reference to const bound whole is const: a
      // constant expression can read it (referenceValue).
      QualType Object = Temp ? typeOf(Temp).withoutConst() : QualType();
      if (Temp && (V->isConstexpr() || V->isConstinit()) &&
          isBoundWhole(Args[0], Temp) && Declared->getReferent().isConst())
        Object = Object.withConst();
      checkStaticLocal(V, Object);
    } else if (V->isConstexpr() && !V->isGlobal()) {
      // What it is bound to has to be known while compiling, as in C++;
      // the program binds it as any other reference.
      HarmlessRAII Harmless(*this);
      QualType TempTy;
      if (const ConstValue *C =
              referenceValue(V, "the initializer of a constexpr variable",
                             /*Lasting=*/false, TempTy)) {
        LocalConstants.push_back({V, C, Declared});
        Body->var(V).Constant = C;
      }
    }
    return;
  }

  bool IsAuto = hasPlaceholder(Declared);
  bool IsConst = Declared.isConst() || V->isConstexpr();

  if (Declared->isVoid()) {
    error(V->getLoc(), "a variable cannot have type 'void'");
    return;
  }

  QualType Ty;

  if (IsAuto) {
    // "auto x{1};" is not allowed (spec §3.2).
    if (V->getInitStyle() != VarDecl::InitStyle::Copy) {
      error(V->getNameLoc(), "a variable declared 'auto' needs an initializer "
                             "of the form '= value'");
      return;
    }
    if (const auto *L = dyn_cast<InitListExpr>(Args[0]); L && L->isBracedList()) {
      error(Args[0]->getLoc(),
            "'auto " + V->getName() + " = {...}' is not allowed: in C++ it "
            "makes '" + V->getName() + "' a std::initializer_list, which is "
            "rarely what was meant (spec §3.2); write the type",
            Args[0]->getRange());
      return;
    }
    QualType InitTy = checkExpr(Args[0]);
    if (!InitTy)
      return;
    if (InitTy->isVoid() || InitTy->isNullPtr()) {
      error(Args[0]->getLoc(),
            "cannot deduce a variable type from an initializer of type '" +
                toString(InitTy) + "'",
            Args[0]->getRange());
      return;
    }
    QualType Auto;
    Ty = deducePlaceholder(Declared, InitTy.withoutConst(), Auto)
             .withoutConst();
    if (!Ty) {
      error(Args[0]->getLoc(),
            "'" + V->getName() + "' is declared '" +
                toString(Declared.withoutConst()) + "', a pointer, and its "
                "initializer has type '" + toString(InitTy) + "'",
            Args[0]->getRange());
      return;
    }
    if (!checkPlaceholder(V->getTypeRepr(), Auto, Args[0]->getLoc(),
                          Args[0]->getRange()))
      return;
    if (!requireConcrete(Ty, V->getNameLoc()))
      return;
    // The types match by construction; this checks that a class object
    // may be copied.
    if (!convertTo(Args[0], Ty, ConversionSite::Initialization)) {
      buildTyped(Args[0], FullExprUse::Value, Ty);
      return;
    }
  } else {
    Ty = Declared.withoutConst();
    if (!requireConcrete(Ty, V->getNameLoc()))
      return;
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
        return;
      }
      // A scalar must be given a value. A class object may be created
      // without one if all of its members have default values (spec §3.2).
      if (!Ty->isRecord()) {
        error(V->getNameLoc(), "variable '" + V->getName() +
                                   "' must be initialized; write '" +
                                   V->getName() + "{}' for a zero value");
        return;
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
        return;
      }
      if (const FieldDecl *F = findUninitializedField(Ty->getRecordDecl());
          F && F->isArray()) {
        // "std::array<int32_t, 3> a;", which C++ leaves unknown.
        error(V->getNameLoc(),
              "variable '" + V->getName() + "' must be initialized: the "
              "elements of '" + toString(Ty) + "' have no default value; "
              "write '" + V->getName() + "{}' to make them zero, or give "
              "them values: '" + V->getName() + "{a, b, ...}'");
        return;
      } else if (F && Ty->getRecordDecl()->isClosure()) {
        error(V->getNameLoc(),
              "variable '" + V->getName() + "' must be initialized: the "
              "closure type of a lambda that captures variables has no "
              "default constructor; copy another object of it");
        return;
      } else if (const FunctionDecl *Blocked =
                     F ? findBlockedDefault(F) : nullptr) {
        error(V->getNameLoc(), "variable '" + V->getName() +
                                   "' must be initialized: the "
                                   "default constructor of " +
                                   describeFieldOf(Ty->getRecordDecl(), F) +
                                   " is " + getSpelling(Blocked->getAccess()));
        note(Blocked->getNameLoc(), "it is declared here");
        return;
      } else if (F && F->isBase()) {
        error(V->getNameLoc(),
              "variable '" + V->getName() + "' must be initialized: its " +
                  describeField(F) + " " +
                  lacksDefault(F->getType()->getRecordDecl()));
        note(F->getNameLoc(), "the base class is named here");
        return;
      } else if (const FieldDecl *Ref =
                     F ? findUnboundReference(Ty->getRecordDecl()) : nullptr) {
        error(V->getNameLoc(),
              "variable '" + V->getName() + "' must be initialized: "
              "reference member '" + Ref->getName() +
                  "' has to be bound to an object");
        note(Ref->getNameLoc(),
             "member '" + Ref->getName() + "' is declared here");
        return;
      } else if (F) {
        error(V->getNameLoc(),
              "variable '" + V->getName() + "' must be initialized: member '" +
                  F->getName() + "' has no default value; write '" +
                  V->getName() + "{}' to zero the members without one");
        note(F->getNameLoc(), "member '" + F->getName() + "' is declared here");
        return;
      }
      markDefaultInitUsed(Ty->getRecordDecl(), V->getNameLoc());
      break;
    case VarDecl::InitStyle::Direct:
      if (Ty->isRecord()) {
        // "T x{a, b};" is checked, and later compiled, as "T x = T{a, b};".
        auto *List = Ctx.create<InitListExpr>(nullptr, Args, V->getRange());
        setType(List, Ty);
        if (!checkInitList(List)) {
          buildTyped(List, FullExprUse::Object, Ty);
          return;
        }
        Body->var(V).Init = List;
        break;
      }
      if (Args.empty())
        break; // T x{}; is zero-initialization
      if (Args.size() > 1) {
        error(Args[1]->getLoc(), "a variable of type '" + toString(Ty) +
                                     "' is initialized from a single value");
        return;
      }
      [[fallthrough]];
    case VarDecl::InitStyle::Copy: {
      if (!checkExpr(Args[0], Ty) ||
          !convertTo(Args[0], Ty, ConversionSite::Initialization)) {
        buildTyped(Args[0], FullExprUse::Value, Ty);
        return;
      }
      // "std::initializer_list<int32_t> l = {1, 2};": the elements live as
      // long as l, as in C++.
      if (const ListInit *L = Body->listInitOf(Args[0]); L && !L->Ctor)
        V->setKeepsTemporaries();
      break;
    }
    }
  }

  if (!checkDestroy(Ty, V->getNameLoc()))
    return;
  markDestroyUsed(Ty);

  // The value of a constant is worked out here (ConstantEval.cpp, or by
  // running the code, spec §10). (What a constant at namespace scope can
  // be is up to checkGlobal.)
  bool IsInt = Ty->isInteger() || Ty->isBool() || Ty->isChar() || Ty->isEnum();
  // A value that cannot be worked out leaves the variable whole.
  std::optional<HarmlessRAII> Harmless;
  if (V->isConstexpr())
    Harmless.emplace(*this);
  // Named as checkGlobal names it, for one at namespace scope or of a
  // class.
  std::string What = V->isGlobal()
                         ? "the value of '" + V->getName().str() + "'"
                         : std::string("the initializer of a constexpr "
                                       "variable");
  if (V->isConstexpr() && !Args.empty() && IsInt) {
    std::optional<llvm::APSInt> Value = evaluateConstant(Args[0], What);
    if (Value && !V->isGlobal() && !V->isStaticLocal()) {
      auto *C = Ctx.create<ConstValue>();
      C->TheKind = ConstValue::Int;
      C->Int64 = Value->zextOrTrunc(64).getZExtValue();
      LocalConstants.push_back({V, C, Ty});
      Body->var(V).Constant = C;
    }
  } else if (V->isConstexpr() && !V->isGlobal() && !V->isStaticLocal()) {
    if (Ty->isReference()) {
      error(V->getNameLoc(), "a constexpr reference is not implemented yet");
      return;
    }
    const Expr *Init = Body->var(V).Init;
    if (!Init && Args.size() == 1)
      Init = Args[0];
    const ConstValue *Value =
        Init || Args.empty() ? constantValue(Init, Ty) : nullptr;
    if (!Value && (Init || (Args.empty() && Ty->isRecord())))
      Value = runConstant(Init, Ty, What, /*Quiet=*/false,
                          /*Constinit=*/false, /*Cache=*/true,
                          /*Immediate=*/false, V->getNameLoc());
    if (Value) {
      LocalConstants.push_back({V, Value, Ty});
      Body->var(V).Constant = Value;
    }
  }
  Harmless.reset();

  Body->var(V).Ty = IsConst ? Ty.withConst() : Ty;
  if (V->isStaticLocal() || V->isGlobal() || Body->var(V).Constant)
    ; // not done where it is written
  else if (Body->var(V).Init)
    buildTyped(Body->var(V).Init, FullExprUse::Object, Ty);
  else if (!Args.empty())
    buildTyped(Args[0], FullExprUse::Value, Ty);
  if (V->isStaticLocal())
    checkStaticLocal(V, Ty);
}

const ConstValue *Sema::referenceValue(VarDecl *V, const llvm::Twine &What,
                                       bool Lasting, QualType &TempTy) {
  TempTy = {};
  llvm::ArrayRef<Expr *> Args = V->getInitArgs();
  if (Args.size() != 1)
    return nullptr;
  QualType RefTy = Body->var(V).Ty;
  bool Constinit = !V->isConstexpr();
  const Expr *Temp = Body->extendedTemporary(Args[0]);
  if (!Temp) {
    unsigned Before = Diags.getNumErrors();
    const ConstValue *Value =
        runConstant(Args[0], RefTy, What, /*Quiet=*/false, Constinit);
    if (!Value && Diags.getNumErrors() == Before) {
      llvm::SaveAndRestore<bool> Reporting(ReportingValue, true);
      error(V->getNameLoc(), "the compiler cannot work out " + What +
                                 llvm::StringRef(isWhole() ? "" : OtherErrors));
    }
    return Value;
  }
  llvm::SaveAndRestore<bool> Reporting(ReportingValue, true);
  // As in C++ (clang: "reference to temporary is not a constant
  // expression").
  if (!Lasting) {
    error(Temp->getLoc(),
          What + " has to be a constant, and the temporary it is bound to "
                 "is made each time the code runs; bind it to a constant "
                 "outside every function, or make it 'static'",
          Temp->getRange());
    return nullptr;
  }
  if (V->isConstexpr() && !RefTy->getReferent().isConst()) {
    error(Temp->getLoc(),
          What + " has to be a constant, and the temporary it is bound to "
                 "could be changed through it; write a reference to const",
          Temp->getRange());
    return nullptr;
  }
  TempTy = typeOf(Temp).withoutConst();
  const ConstValue *Value = constantValue(Temp, TempTy);
  if (!Value)
    Value = runConstant(Temp, TempTy, What, /*Quiet=*/false, Constinit);
  if (!Value) {
    TempTy = {};
    return nullptr;
  }
  // Bound to the reference itself, the temporary takes its 'const' (C++
  // [dcl.init.ref]), and a constant expression can read it then; bound
  // through a member ("f().m"), it is made before, without.
  if (isBoundWhole(Args[0], Temp) && RefTy->getReferent().isConst())
    TempTy = TempTy.withConst();
  return Value;
}

bool Sema::isBoundWhole(const Expr *E, const Expr *Temp) {
  while (const auto *P = llvm::dyn_cast_or_null<ParenExpr>(E))
    E = P->getInner();
  return E == Temp;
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

void Sema::checkStaticLocal(VarDecl *V, QualType Object) {
  VarInfo &Var = Body->var(V);
  QualType Ty = Var.Ty;
  Var.StaticObject = Object;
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
  // A first value the compiler can work out is there when the program
  // starts, as for a variable at namespace scope: nothing is done when
  // control gets to the declaration. The same values as there (spec
  // §3.3); a reference is always bound when control gets there.
  llvm::ArrayRef<Expr *> Args = V->getInitArgs();
  const Expr *Init = Var.Init;
  if (!Init && Args.size() == 1)
    Init = Args[0];
  // Nor is there storage for what its reference members would keep alive.
  const Expr *Bound = nullptr;
  // "static const Ref& r = Ref{f()};": nor those of the temporary a
  // reference keeps.
  const Expr *Kept =
      Init && Ty->isReference() ? Body->extendedTemporary(Init) : Init;
  if (Kept)
    Body->forEachExtendedByMember(Kept, [&](const Expr *Temp) {
      if (!Bound)
        Bound = Temp;
    });
  else if (Init)
    Body->forEachBranchTemporary(Init, [&](const Expr *Temp) { Bound = Temp; });
  if (Bound) {
    error(Bound->getLoc(),
          llvm::Twine("a static ") +
              (Kept ? "variable whose reference member is" : "reference that "
                                                             "may be") +
              " bound to a temporary value is not implemented yet: the "
              "temporary would have to live as long as the program; store it "
              "in a static variable first",
          Bound->getRange());
    Var.Ty = {};
    return;
  }
  const ConstValue *Value = nullptr;
  unsigned Before = Diags.getNumErrors();
  bool NeedsDestruction =
      Ty->isRecord() && Ty->getRecordDecl()->needsDestruction();
  if (Ty->isReference() && (V->isConstinit() || V->isConstexpr())) {
    // The address of the object it is bound to; bound to a temporary,
    // the temporary's value, which the storage holds (Object).
    QualType TempTy;
    Value = referenceValue(V, "the first value of '" + V->getName() + "'",
                           /*Lasting=*/true, TempTy);
    if (!Value) {
      Var.Ty = {};
      return;
    }
  } else if (!Ty->isReference() && (Init || Args.empty())) {
    llvm::SaveAndRestore<const Expr *> Quiet(NotConstant, nullptr);
    Value = constantValue(Init, Ty.withoutConst());
    // As in C++, a first value that can be worked out while compiling is
    // (spec §10). A 'constinit' one has to be, and says why not. Of a
    // class that needs destruction, only one written so is: the first time
    // control gets here then only registers its destruction, and the
    // destructor may well do what the constructor did not.
    if (!Value && (Init || (Args.empty() && Ty->isRecord())) &&
        (!NeedsDestruction || V->isConstinit() || V->isConstexpr()))
      Value = runConstant(Init, Ty.withoutConst(),
                          "the first value of '" + V->getName() + "'",
                          /*Quiet=*/!V->isConstinit() && !V->isConstexpr(),
                          /*Constinit=*/!V->isConstexpr(), /*Cache=*/true,
                          /*Immediate=*/false, V->getNameLoc());
  }
  if (V->isConstinit() && !Value) {
    if (Diags.getNumErrors() == Before)
      error(V->getNameLoc(), "the compiler cannot work out the first value "
                             "of '" + V->getName() + "'" +
                                 llvm::StringRef(isWhole() ? "" : OtherErrors));
    Var.Ty = {};
    return;
  }
  Var.StaticInit = Value;
}

//===----------------------------------------------------------------------===//
// Statements
//===----------------------------------------------------------------------===//

void Sema::checkSubstatement(Stmt *S, bool OwnScope, size_t Outer) {
  ScopeRAII Scope(*this);
  size_t Inner = Scopes.size() - 1;
  SubstatementScopes.push_back(
      OwnScope ? SubstatementScope{Inner, Outer ? Outer : Inner - 1}
               : SubstatementScope{0, 0});
  llvm::scope_exit Done([&] { SubstatementScopes.pop_back(); });
  if (auto *C = dyn_cast<CompoundStmt>(S))
    checkCompound(C, /*NewScope=*/false);
  else
    checkStmt(S);
}

void Sema::checkCompound(CompoundStmt *S, bool NewScope) {
  if (NewScope)
    Scopes.emplace_back();
  for (Stmt *Child : S->getBody())
    checkStmt(Child);
  if (NewScope)
    Scopes.pop_back();
}

/// Whether the new checker says the same of E, which has an error, as the
/// old one just did.
void Sema::compareErrors(const Expr *E, llvm::ArrayRef<HeldDiag> Said,
                         bool Accepted, llvm::StringRef Why) {
  using Kind = llvm::SourceMgr::DiagKind;
  hir::PilotStats::WrongCode W{E->getLoc(), "", {}, {}};
  auto Text = [](Kind K, llvm::StringRef Msg,
                 llvm::ArrayRef<llvm::SMRange> Ranges) {
    std::string S = (K == Kind::DK_Error ? "error: " : "note: ") + Msg.str();
    for (llvm::SMRange R : Ranges)
      if (R.isValid())
        S += " [" +
             llvm::StringRef(R.Start.getPointer(),
                             R.End.getPointer() - R.Start.getPointer())
                 .take_until([](char C) { return C == '\n'; })
                 .str() +
             "]";
    return S;
  };
  for (const auto &D : llvm::ArrayRef(Diags.Record).drop_front(RecordBefore))
    if (D.Kind != Kind::DK_Warning)
      W.Old.push_back({D.Loc, Text(D.Kind, D.Msg, D.Ranges)});
  bool Errors = false;
  for (const HeldDiag &D : Said)
    if (D.TheKind != HeldDiag::Warning) {
      Errors |= D.TheKind == HeldDiag::Error;
      W.New.push_back({D.Loc, Text(D.TheKind == HeldDiag::Error
                                       ? Kind::DK_Error
                                       : Kind::DK_Note,
                                   D.Msg, D.Ranges)});
    }
  if (Errors) {
    auto Less = [](const auto &A, const auto &B) {
      return std::make_pair(A.first.getPointer(), llvm::StringRef(A.second)) <
             std::make_pair(B.first.getPointer(), llvm::StringRef(B.second));
    };
    auto Old = W.Old, New = W.New;
    llvm::sort(Old, Less);
    llvm::sort(New, Less);
    W.What = W.Old == W.New ? "SAME" : Old == New ? "REORDERED" : "DIFFERENT";
  } else {
    W.What = Accepted ? "ACCEPTED" : ("SILENT " + Why).str();
  }
  hir::Stats.Wrong.push_back(std::move(W));
}

void Sema::buildTyped(Expr *E, FullExprUse Use, QualType T) {
  // An expression with an error: is there one for the new checker too?
  bool Wrong = Diags.getNumErrors() > ErrorsBefore;
  if (hir::Mode == hir::PilotMode::Off || Trap || (ErrorsBefore && !Wrong))
    return;
  if (!Body->Typed)
    Body->Typed = std::make_shared<hir::Body>();
  TypedChecker C(*this, *Body->Typed);
  hir::Expr *H = nullptr;
  DiagTrap Quiet;
  std::vector<HeldDiag> Said;
  {
    // Where the old checker found an error, what the new one says is kept
    // to compare; elsewhere it should have nothing to say.
    llvm::SaveAndRestore<DiagTrap *> In(Trap, Wrong ? nullptr : &Quiet);
    llvm::SaveAndRestore<std::vector<HeldDiag> *> Kept(Held,
                                                       Wrong ? &Said : nullptr);
    switch (Use) {
    case FullExprUse::Discarded: H = C.discarded(E); break;
    case FullExprUse::Condition: H = C.condition(E); break;
    case FullExprUse::Value: H = C.initializer(E, T); break;
    case FullExprUse::Object: H = C.created(cast<InitListExpr>(E), T); break;
    case FullExprUse::Returned: H = C.returned(E, T); break;
    }
  }
  if (Wrong) {
    compareErrors(E, Said, H != nullptr, C.Why);
    return;
  }
  ++hir::Stats.Roots;
  if (!H || Quiet.Errors) {
    hir::Stats.Failures.push_back(
        {E->getLoc(), Quiet.Errors ? "sema: " + Quiet.First
                                   : C.Why.empty() ? "?" : C.Why});
    return;
  }
  hir::Stats.Covered += C.HandedBack.empty();
  for (const Expr *L : C.HandedBack)
    ++hir::Stats.LegacyKinds[L->getKind()];
  Body->Typed->setRoot(E, H);
}

Expr *Sema::checkCondition(Expr *Cond) {
  QualType Ty = checkExpr(Cond);
  if (!Ty || Ty->isBool() || convertToBool(Cond))
    return Cond;
  // No implicit conversion to bool (spec §7.1).
  const char *Fix = Ty->isPointer()   ? "; compare it with nullptr"
                    : Ty->isInteger() ? "; compare it with 0"
                                      : "";
  error(Cond->getLoc(),
        "a condition must have type 'bool', not '" + toString(Ty) + "'" + Fix,
        Cond->getRange());
  return Cond;
}

void Sema::checkStmt(Stmt *S) {
  ErrorsBefore = Diags.getNumErrors();
  RecordBefore = Diags.Record.size();
  switch (S->getKind()) {
  case Stmt::K_Compound:
    checkCompound(cast<CompoundStmt>(S), /*NewScope=*/true);
    return;

  case Stmt::K_Decl:
    checkLocalVar(cast<DeclStmt>(S)->getVar());
    return;

  case Stmt::K_Expr:
    if (checkExpr(cast<ExprStmt>(S)->getExpr()))
      checkDiscarded(cast<ExprStmt>(S)->getExpr());
    buildTyped(cast<ExprStmt>(S)->getExpr(), FullExprUse::Discarded);
    return;

  case Stmt::K_If: {
    auto *If = cast<IfStmt>(S);
    // The variable of "if (init; cond)" is visible in both branches and
    // nowhere else.
    ScopeRAII IfScope(*this);
    if (If->getInit())
      checkStmt(If->getInit());
    if (!If->isConsteval())
      checkCondition(If->getCond());
    if (!If->isConsteval() && !If->isConstexpr())
      buildTyped(If->getCond(), FullExprUse::Condition);

    // "if constexpr": the branch that is not taken is no part of the
    // function. In an instantiation it is not checked either, which is
    // the point: it may be code that only works for other template
    // arguments. Code outside templates is the same for everybody who
    // compiles it, so there both branches have to be correct.
    bool CheckThen = true, CheckElse = true;
    if (If->isConstexpr()) {
      std::optional<llvm::APSInt> Cond = evaluateConstant(
          If->getCond(), "the condition of 'if constexpr'");
      if (Cond) {
        Body->setValue(If->getCond(), Cond->getBoolValue());
        if (InInstantiation)
          (Cond->getBoolValue() ? CheckElse : CheckThen) = false;
      }
    }
    // The branch of "if consteval" that runs while compiling.
    auto Branch = [&](bool Then) {
      bool Compiling =
          (If->getIfKind() == IfStmt::IfKind::Consteval && Then) ||
          (If->getIfKind() == IfStmt::IfKind::NotConsteval && !Then);
      if (Compiling)
        CompileTimeBranches.push_back(Body);
      checkSubstatement(Then ? If->getThen() : If->getElse());
      if (Compiling)
        CompileTimeBranches.pop_back();
    };
    if (CheckThen)
      Branch(true);
    if (If->getElse() && CheckElse)
      Branch(false);
    return;
  }

  case Stmt::K_StaticAssert:
    checkStaticAssert(cast<StaticAssertStmt>(S));
    return;

  case Stmt::K_While: {
    auto *W = cast<WhileStmt>(S);
    checkCondition(W->getCond());
    buildTyped(W->getCond(), FullExprUse::Condition);
    ++LoopDepth;
    checkSubstatement(W->getBody(), /*OwnScope=*/false);
    --LoopDepth;
    return;
  }

  case Stmt::K_Do: {
    auto *D = cast<DoStmt>(S);
    ++LoopDepth;
    checkSubstatement(D->getBody(), /*OwnScope=*/false);
    --LoopDepth;
    // The condition is outside the body's scope, as in C++.
    checkCondition(D->getCond());
    buildTyped(D->getCond(), FullExprUse::Condition);
    return;
  }

  case Stmt::K_For: {
    auto *F = cast<ForStmt>(S);
    // Read before anything else is checked, which may be a function with
    // a range-based for of its own.
    bool IsRangeFor = F == RangeForLoop;
    size_t Outer = RangeForScope;
    if (IsRangeFor)
      RangeForLoop = nullptr;
    ScopeRAII ForScope(*this);
    if (F->getInit())
      checkStmt(F->getInit());
    if (F->getCond())
      checkCondition(F->getCond());
    if (F->getCond())
      buildTyped(F->getCond(), FullExprUse::Condition);
    if (F->getInc() && checkExpr(F->getInc()))
      checkDiscarded(F->getInc());
    if (F->getInc())
      buildTyped(F->getInc(), FullExprUse::Discarded);
    ++LoopDepth;
    if (IsRangeFor) {
      // "{ T x = *it; body }": the body cannot redeclare x.
      auto Each = cast<CompoundStmt>(F->getBody())->getBody();
      ScopeRAII LoopVarScope(*this);
      SubstatementScopes.push_back({Scopes.size() - 1, Outer});
      checkStmt(Each[0]);
      SubstatementScopes.pop_back();
      checkSubstatement(Each[1], /*OwnScope=*/true, Outer);
    } else {
      checkSubstatement(F->getBody());
    }
    --LoopDepth;
    return;
  }

  case Stmt::K_RangeFor: {
    auto *F = cast<RangeForStmt>(S);
    ScopeRAII ForScope(*this);
    if (F->getInit())
      checkStmt(F->getInit());
    VarDecl *RangeVar = F->getRangeVar()->getVar();
    if (auto *List = dyn_cast<InitListExpr>(F->getRangeExpr());
        List && List->isBracedList()) {
      // "for (T x : {a, b})": the range is a std::initializer_list.
      RangeListTy = rangeListType(List, F->getLoopVar());
      if (!RangeListTy) {
        ScopeRAII BodyScope(*this);
        declare(F->getLoopVar());
        return;
      }
    }
    checkStmt(F->getRangeVar());
    RangeListTy = {};
    QualType RangeTy = Body->var(RangeVar).Ty;
    if (!RangeTy) {
      // The loop variable is declared all the same, so that its uses in
      // the body are not reported one by one.
      ScopeRAII BodyScope(*this);
      declare(F->getLoopVar());
      return;
    }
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
      ScopeRAII BodyScope(*this);
      declare(F->getLoopVar());
      return;
    }
    checkStmt(F->getBeginVar());
    checkStmt(F->getEndVar());
    if (!Body->var(F->getBeginVar()->getVar()).Ty ||
        !Body->var(F->getEndVar()->getVar()).Ty) {
      ScopeRAII BodyScope(*this);
      declare(F->getLoopVar());
      return;
    }
    RangeForLoop = F->getLoop();
    RangeForScope = Scopes.size() - 1;
    checkStmt(F->getLoop());
    return;
  }

  case Stmt::K_Return: {
    auto *R = cast<ReturnStmt>(S);
    llvm::scope_exit Typed([&] {
      if (R->getValue() && CurFunction->getReturnType())
        buildTyped(R->getValue(), FullExprUse::Returned,
                   CurFunction->getReturnType());
    });
    QualType RetTy = CurFunction->getReturnType();
    if (!RetTy) { // a deduced return type that went wrong before
      if (R->getValue() && !typeOf(R->getValue()))
        checkExpr(R->getValue());
      return;
    }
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
          return;
        }
        if (Pending && !checkPlaceholder(CurFunction->getReturnTypeRepr(),
                                         Here, R->getLoc(), {})) {
          CurFunction->setReturnType({});
          return;
        }
      } else {
        QualType Placeholder =
            Pending ? RetTy : resolveType(CurFunction->getReturnTypeRepr(),
                                          /*AllowAuto=*/true);
        if (!Placeholder)
          return;
        Here = deduceReturnType(Placeholder, R->getValue());
        if (!Here) {
          // Nothing is known about what the function returns, and
          // whatever its callers make of it is not worth reporting.
          if (Pending)
            CurFunction->setReturnType({});
          return;
        }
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
        return;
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
      return;
    }
    if (RetTy->isVoid()) {
      // "return g();" with g returning void, as in C++: generic code can
      // pass on whatever it calls gives.
      QualType Ty = checkExpr(R->getValue());
      if (Ty && !Ty->isVoid())
        error(R->getValue()->getLoc(),
              "'" + CurFunction->getName() +
                  "' returns 'void' and cannot return a value of type '" +
                  toString(Ty) + "'",
              R->getValue()->getRange());
      return;
    }
    if (!checkExpr(R->getValue(), RetTy))
      return;
    // "return local;" The variable is about to be destroyed, so its
    // value is moved out rather than copied, as in C++.
    if (RetTy->isRecord()) {
      const Expr *Named = R->getValue();
      while (const auto *P = dyn_cast<ParenExpr>(Named))
        Named = P->getInner();
      if (const auto *Ref = dyn_cast<DeclRefExpr>(Named)) {
        QualType DeclTy;
        // Not a static one: that lives on after the function returns.
        // Nor a name of a structured binding: that is a part of another
        // object, and is copied, as in C++.
        if (const auto *V = dyn_cast<VarDecl>(declOf(Ref));
            V && !V->isStaticLocal() && !V->getBoundTo())
          DeclTy = Body->typeOf(V);
        else if (const auto *P = dyn_cast<ParamDecl>(declOf(Ref)))
          DeclTy = P->getType();
        // A "T&&" variable counts too: it was bound to something its
        // owner gave up.
        bool IsOwnObject = DeclTy && (!DeclTy->isReference() ||
                                      DeclTy->isRValueReference());
        // The object need not be of the type returned: handed to an
        // 'implicit' constructor of that type it is given up as well.
        if (IsOwnObject && !DeclTy.getNonReferenceType().isConst() &&
            DeclTy.getNonReferenceType()->isRecord()) {
          Body->setImplicitMove(R->getValue());
        }
      }
    }
    Expr *Value = convertTo(R->getValue(), RetTy, ConversionSite::Return);
    if (!Value)
      return;
    checkReturnedLambda(Value);
    checkReturnedReferences(Value);
    if (!RetTy->isReference())
      return;
    // The object a returned reference names must outlive the call. Two
    // cases are certain to fail and are rejected: a temporary, and a local
    // variable or by-value parameter of this function. (C++ accepts both
    // and hands the caller a dangling reference.)
    if (RetTy->isRValueReference() ? !isXValue(Value) : !isLValue(Value)) {
      error(Value->getLoc(),
            "cannot return a reference to a temporary value; it is destroyed "
            "when '" + CurFunction->getName() + "' returns",
            Value->getRange());
      return;
    }
    // "return std::move(local);" from a function returning "T&&" names the
    // local just the same.
    // So does either branch of "return c ? a : b;".
    llvm::SmallVector<const Expr *, 4> Work{Value};
    while (!Work.empty()) {
      const Expr *Named = Work.pop_back_val();
      while (true) {
        if (const auto *P = dyn_cast<ParenExpr>(Named))
          Named = P->getInner();
        else if (const auto *M = dyn_cast<MoveExpr>(Named))
          Named = M->getOperand();
        else if (const auto *C = dyn_cast<CastExpr>(Named); C && isGLValue(C))
          Named = C->getOperand(); // "static_cast<T&&>(local)"
        else if (const auto *C = dyn_cast<ConditionalExpr>(Named);
                 C && isGLValue(C)) {
          Work.push_back(C->getElse());
          Named = C->getThen();
        } else if (const auto *M = dyn_cast<MemberExpr>(Named);
                   M && !M->isArrow() && !Body->get(M).Converted &&
                   !Body->userConversionOf(M) &&
                   llvm::isa_and_nonnull<FieldDecl>(Body->get(M).Target) &&
                   !cast<FieldDecl>(Body->get(M).Target)
                        ->getType()
                        ->isReference())
          Named = M->getBase(); // "local.x" goes with the object it is in
        else
          break;
      }
      if (!isGLValue(Named)) {
        error(Value->getLoc(),
              "cannot return a reference to a temporary value; it is "
              "destroyed when '" + CurFunction->getName() + "' returns",
              Value->getRange());
        return;
      }
      const auto *Ref = dyn_cast<DeclRefExpr>(Named);
      if (!Ref)
        continue;
      if (isInFrame(declOf(Ref))) {
        error(Value->getLoc(),
              "cannot return a reference to '" + Ref->getName() +
                  "'; it is destroyed when '" + CurFunction->getName() +
                  "' returns",
              Value->getRange());
        return;
      }
    }
    return;
  }

  case Stmt::K_Break:
    if (LoopDepth == 0 && SwitchDepth == 0)
      error(S->getLoc(), "'break' is only allowed inside a loop or a switch");
    return;

  case Stmt::K_Continue:
    if (LoopDepth == 0)
      error(S->getLoc(), "'continue' is only allowed inside a loop");
    return;

  case Stmt::K_Switch:
    checkSwitch(cast<SwitchStmt>(S));
    return;

  case Stmt::K_Fallthrough:
    if (!Fallthroughs.count(S))
      error(S->getLoc(),
            SwitchDepth ? "'[[fallthrough]]' has to be the last statement of "
                          "a case, with another case after it"
                        : "'[[fallthrough]]' is only allowed inside a switch");
    return;

  case Stmt::K_EnumDecl:
    checkLocalEnum(cast<EnumDeclStmt>(S));
    return;

  case Stmt::K_AliasDecl:
    checkLocalAlias(cast<AliasDeclStmt>(S));
    return;

  case Stmt::K_UsingEnum:
    checkUsingEnum(cast<UsingEnumStmt>(S));
    return;

  case Stmt::K_Null:
    return;
  }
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
    // An operator has no name in the code that uses it. Rather than
    // tell which tokens stand for which operator function, every one
    // stays callable once the module has any such code. (Names is empty
    // in the root module.)
    return Names.contains(C->getName()) ||
           (C->isOperator() && !Names.empty());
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
  // A constinit variable is copied the same way, with its first value;
  // a constant reference with the temporary it is bound to.
  auto KeepVar = [&](const VarDecl *V) {
    Keep(V->getValue());
    Keep(V->getTemporaryValue());
  };
  forEachDecl([&](Decl *D) {
    if (auto *V = dyn_cast<VarDecl>(D)) {
      KeepVar(V);
    } else if (auto *R = dyn_cast<RecordDecl>(D)) {
      for (VarDecl *Static : R->getStaticVars())
        KeepVar(Static);
    }
  });
}

//===----------------------------------------------------------------------===//
// Friends
//===----------------------------------------------------------------------===//

void Sema::resolveFriendClasses(RecordDecl *R) {
  if (R->getFriendTypes().empty() && R->getFriendTemplateNames().empty())
    return;
  llvm::SaveAndRestore<const RecordDecl *> InClass(CurRecord, R);
  llvm::SmallVector<const RecordDecl *, 2> Classes;
  for (TypeRepr *T : R->getFriendTypes()) {
    QualType Ty = resolveType(T);
    if (!Ty)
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
    auto [Qualifier, Name] = N.Name.rsplit("::");
    if (Name.empty())
      std::swap(Qualifier, Name);
    Decl *D = nullptr;
    if (Qualifier.empty()) {
      D = lookup(Name);
      // Inside a class template its own name stands for the class.
      if (llvm::isa_and_present<TypeAliasDecl>(D)) {
        noteName(CurModule, Name);
        D = CurModule->Names.lookup(Name);
      }
    } else {
      const ModuleDecl *Mod;
      if (!findModule(Qualifier, N.Range, Mod))
        continue;
      noteName(Mod, Name);
      D = Mod->Names.lookup(Name);
      if (D && Mod != CurModule && !D->isExported()) {
        error(N.Range.Start,
              "'" + Name + "' is not exported from module '" + Mod->getName() +
                  "'; only declarations marked 'export' can be used from "
                  "another module",
              N.Range);
        note(D->getNameLoc(), "'" + Name + "' is declared here");
        continue;
      }
    }
    auto *T = llvm::dyn_cast_if_present<TemplateDecl>(D);
    if (!T || !T->isClassTemplate()) {
      error(N.Range.Start,
            D ? "'" + N.Name + "' is not a class template; 'template <...> "
                               "friend class' names one"
              : "use of undeclared name '" + N.Name + "'",
            N.Range);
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
        Prev->getName() == F->getName() && haveSameParams(Prev, F)) {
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
  R->setFriendFunctions(Ctx.copyArray<const FunctionDecl *>(Granted));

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
  R->setGrantedFriendTemplates(
      Ctx.copyArray<const TemplateDecl *>(GrantedTemplates));
}

bool Sema::isFriendClassOf(const RecordDecl *C, const RecordDecl *M) const {
  askFriendClasses(M);
  return llvm::is_contained(M->getFriendClasses(), C) ||
         (C->getTemplate() && !C->isSpecialization() &&
          llvm::is_contained(M->getFriendClassTemplates(), C->getTemplate()));
}

bool Sema::isFriendHere(const RecordDecl *R) const {
  const FunctionDecl *F = outermostFunction();
  // "friend void f(Box&);": the function at namespace scope.
  if (F && !F->getParent()) {
    const FunctionDecl *Own = F->getCanonical();
    askFriendFunctions(R);
    if (llvm::is_contained(R->getFriendFunctions(), Own))
      return true;
    // "template <typename T> friend void f(T);": every instance of f.
    if (const TemplateDecl *T = F->getTemplate();
        T && llvm::is_contained(R->getGrantedFriendTemplates(), T))
      return true;
  }
  // "friend class X;": the member functions of X, and what is declared
  // in it, the classes in it included.
  auto IsFriendClass = [this, R](const RecordDecl *C) {
    for (; C; C = C->getParentClass())
      if (isFriendClassOf(C, R))
        return true;
    return false;
  };
  return (F && IsFriendClass(F->getParent())) || IsFriendClass(CurRecord);
}

void Sema::collectHiddenFriends(llvm::StringRef Name,
                                llvm::ArrayRef<Expr *> Args,
                                llvm::SmallVectorImpl<FunctionDecl *> &Out,
                                llvm::SmallVectorImpl<TemplateDecl *> *Templates,
                                bool TemplatesOnly) {
  // The classes an argument is associated with, as in C++.
  llvm::SmallVector<const RecordDecl *, 4> Classes;
  auto AddType = [&](auto &&Self, QualType T) -> void {
    if (!T)
      return;
    T = T.getNonReferenceType();
    while (T && T->isPointer())
      T = T->getPointee();
    if (!T || !T->isRecord())
      return;
    for (const RecordDecl *C = T->getRecordDecl(); C; C = C->getParentClass()) {
      if (llvm::is_contained(Classes, C))
        return;
      Classes.push_back(C);
      for (const TemplateArg &A : C->getTemplateArgs())
        if (!A.IsValue)
          Self(Self, A.Ty);
    }
  };
  for (Expr *Arg : Args) {
    QualType T = typeOf(Arg);
    // What is not checked yet is checked here, except what takes its type
    // from the parameter: a literal, or a number made from literals
    // ("4 * 1024", "1 << n"), a braced list with no type written
    // ("{1, 2}", not "S{1, 2}"), a lambda, a name.
    auto *List = dyn_cast<InitListExpr>(Arg);
    if (!T && !hasLiteralType(Arg) && !(List && !List->getTypeRepr()) &&
        !isa<LambdaExpr>(Arg) && !isa<DeclRefExpr>(Arg))
      T = checkExpr(Arg);
    else if (!T && isa<DeclRefExpr>(Arg)) {
      Decl *D = lookup(cast<DeclRefExpr>(Arg)->getName());
      if (llvm::isa_and_present<VarDecl, ParamDecl, FieldDecl>(D))
        T = checkExpr(Arg);
    }
    AddType(AddType, T);
  }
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
