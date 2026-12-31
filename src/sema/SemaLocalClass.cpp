//===--- SemaLocalClass.cpp - Classes declared in functions ---------------===//
//
// "void f() { struct S { ... }; }" (C++ [class.local], spec §5.1). Such a
// class is a class like any other but for where it is: its members can use
// what the function has declared so far, except for the function's variables,
// which are gone when an object of the class lives on.
//
// The class is made each time the body of the function is checked, which for
// a function template is once per instantiation, and all of it is checked
// there, as C++ instantiates it with the function. Its members still ask
// about each other in any order, and each is checked on its own, as for every
// class (SemaRequests.cpp). By then the scopes of the function are not where
// they were, so what its names mean is written down first (Surroundings),
// and Sema::lookup goes from the members of the class to that.
//
//===----------------------------------------------------------------------===//

#include "ast/ASTContext.h"
#include "sema/Sema.h"
#include "sema/TypedChecker.h"
#include "llvm/ADT/STLExtras.h"
#include "llvm/ADT/StringSet.h"
#include "llvm/Support/Casting.h"

using namespace kern;
using llvm::cast;
using llvm::dyn_cast;
using llvm::isa;

//===----------------------------------------------------------------------===//
// Where a class made in a function is: also for the closure type of a lambda
//===----------------------------------------------------------------------===//

const StaticLocalRef *Sema::findStaticAround(const VarDecl *V) const {
  if (const ClosureInfo *C = currentClosure())
    if (const StaticLocalRef *S = C->findStatic(V))
      return S;
  for (const LocalClassInfo *L : localClassesAround())
    if (const StaticLocalRef *S = L->findStatic(V))
      return S;
  return nullptr;
}

const BindingInfo *Sema::findBindingAround(const VarDecl *V) const {
  if (const ClosureInfo *C = currentClosure())
    if (const BindingInfo *B = C->findStaticBinding(V))
      return B;
  for (const LocalClassInfo *L : localClassesAround())
    if (const BindingInfo *B = L->findStaticBinding(V))
      return B;
  return nullptr;
}

static bool isTypeDecl(const Decl *D) {
  const auto *T = dyn_cast<TemplateDecl>(D);
  return isa<EnumDecl, TypeAliasDecl, AliasDecl, RecordDecl>(T ? T->getPattern()
                                                               : D);
}

void Sema::rememberPlace(Surroundings &Info) {
  Info.Enclosing = CurFunction;
  Info.Owner = implicitObjectClass();
  // In the value of a static member, of a name of an enum in a class, or in
  // a static_assert there: the code sees the names of the class, though it
  // has no object of it.
  if (!Info.Owner && !CurFunction)
    Info.Owner = CurRecord;
  // The types declared in the functions around, and the names of enums.
  // A variable in between hides them; a type it hides is still what stands
  // before "::".
  llvm::SmallVector<Decl *, 4> Locals;
  llvm::SmallVector<const UsingDecl *, 0> Usings;
  llvm::StringMap<const Scope *> DeclaredIn;
  for (const Scope &S : scopesWithin(CurScope, AroundPiece)) {
    for (auto &Entry : S.Names) {
      if (!DeclaredIn.try_emplace(Entry.first(), &S).second &&
          !isTypeDecl(Entry.second))
        continue;
      const auto *V = dyn_cast<VarDecl>(Entry.second);
      if (V ? V->isGlobal()
            : !isa<ParamDecl, FieldDecl, PackDecl, ConstantDecl>(Entry.second))
        Locals.push_back(Entry.second);
    }
    for (const UsingDecl *U : S.Usings)
      if (DeclaredIn.lookup(U->getName()) == &S)
        Usings.push_back(U);
  }
  if (const ClosureInfo *C = currentClosure()) {
    for (Decl *D : C->LocalNames)
      if (!DeclaredIn.count(D->getName()) || isTypeDecl(D))
        Locals.push_back(D);
    for (const UsingDecl *U : C->Usings)
      if (!DeclaredIn.count(U->getName()))
        Usings.push_back(U);
  }
  Info.LocalNames = Ctx.copyArray<Decl *>(Locals);
  Info.Usings = Ctx.copyArray<const UsingDecl *>(Usings);
  Info.Namespaces = Ctx.copyArray<const ModuleDecl *>(usedNamespaces());
}

void Sema::addStatic(const VarDecl *V, StaticNames &Out) {
  // Of the function being checked, or of one further out.
  if (const VarDecl *Object = V->getBoundTo()) {
    // "static auto [a, b] = e;": a is a member of a static variable.
    const BindingInfo *Bound = findBindingAround(V);
    if (!Bound)
      Bound = Body->var(V).Binding;
    if (!Bound)
      return; // an error reported before
    if (!llvm::is_contained(Out.Bindings, Bound))
      Out.Bindings.push_back(Bound);
    V = Object;
  }
  if (llvm::any_of(Out.Vars,
                   [&](const StaticLocalRef &S) { return S.Var == V; }))
    return;
  if (const StaticLocalRef *Outer = findStaticAround(V)) {
    Out.Vars.push_back(*Outer);
  } else if (Body->typeOf(V)) {
    const VarInfo &Var = Body->var(V);
    Out.Vars.push_back({V, CurFunction, Var.Ty, Var.StaticObject,
                        Var.StaticInit, Var.BoundPath});
  }
}

ConstantDecl *Sema::localConstant(const VarDecl *V) {
  QualType T = V->isGlobal() || !V->isConstexpr() ? QualType() : varType(V);
  if (!T || !(T->isInteger() || T->isBool() || T->isChar() || T->isEnum()))
    return nullptr;
  const StaticLocalRef *Outer = findStaticAround(V);
  const ConstValue *Value = Outer                ? Outer->Init
                            : V->isStaticLocal() ? Body->var(V).StaticInit
                                                 : Body->var(V).Constant;
  if (!Value)
    return nullptr;
  return Ctx.create<ConstantDecl>(
      V->getName(), V->getNameLoc(), T.withoutConst(),
      Value->TheKind == ConstValue::Int ? Value->Int64 : 0);
}

//===----------------------------------------------------------------------===//
// Classes declared in functions
//===----------------------------------------------------------------------===//

void Sema::rejectOutOfReach(const Decl *D, llvm::SMRange Range) {
  error(Range.Start,
        "'" + D->getName() +
            "' is a variable of the function that this class "
            "is declared in; an object of the class does not have it and can "
            "outlive it. Give the class a member for it, or make the variable "
            "'static', or 'constexpr' if it is a constant",
        Range);
  note(D->getNameLoc(), "'" + D->getName() + "' is declared here");
}

hir::Stmt *Sema::checkLocalClass(RecordDeclStmt *S) {
  auto *Info = Ctx.create<LocalClassInfo>();
  Info->Index = LocalTypeCounts[CurFunction]++;
  rememberPlace(*Info);

  // The variables, and what is in front of the function: template parameters,
  // and in a lambda, what it has from outside.
  llvm::SmallVector<Decl *, 8> Outer;
  StaticNames Statics;
  llvm::StringSet<> Seen;
  PackSizes Sizes;
  llvm::SmallVector<std::pair<const PackDecl *, unsigned>, 2> Expanding;
  auto Placeholder = [&](const Decl *D, QualType T) -> Decl * {
    auto *P = Ctx.create<ParamDecl>(nullptr, D->getName(), D->getNameLoc(),
                                    D->getRange());
    P->setType(T);
    OutOfReach.insert(P);
    return P;
  };
  auto Remember = [&](Decl *D, QualType Captured = {}) {
    if (!Seen.insert(D->getName()).second)
      return;
    if (Captured) {
      Outer.push_back(Placeholder(D, Captured));
    } else if (auto *V = dyn_cast<VarDecl>(D)) {
      if (V->isGlobal())
        return; // a using-declaration's
      if (V->isStaticLocal()) {
        addStatic(V, Statics);
        Outer.push_back(V);
      } else if (ConstantDecl *C = localConstant(V)) {
        Outer.push_back(C);
      } else {
        Outer.push_back(Placeholder(V, varType(V)));
      }
    } else if (auto *P = dyn_cast<ParamDecl>(D)) {
      Outer.push_back(Placeholder(P, P->getType()));
    } else if (auto *Pack = dyn_cast<PackDecl>(D)) {
      Sizes.set(Pack->getName(), Pack->getElements().size());
      // "args" can still be counted and asked the types of.
      llvm::SmallVector<Decl *, 4> Elements;
      for (Decl *E : Pack->getElements()) {
        if (const auto *P = dyn_cast<ParamDecl>(E))
          E = Placeholder(P, P->getType());
        else if (const auto *V = dyn_cast<VarDecl>(E))
          E = Placeholder(V, varType(V));
        else if (const auto *F = dyn_cast<FieldDecl>(E))
          E = Placeholder(F, F->getType());
        Elements.push_back(E);
      }
      auto *Known = Ctx.create<PackDecl>(Pack->getName(), Pack->getNameLoc(),
                                         Ctx.copyArray<Decl *>(Elements));
      Outer.push_back(Known);
      if (std::optional<unsigned> At = currentIndex(Pack))
        Expanding.push_back({Known, *At});
    } else {
      Outer.push_back(D);
    }
  };
  for (const Scope &Sc : scopesWithin(CurScope, AroundPiece))
    for (auto &Entry : Sc.Names)
      if (isa<VarDecl, ParamDecl, PackDecl, ConstantDecl>(Entry.second))
        Remember(Entry.second);
      else
        Seen.insert(Entry.first()); // in Info->LocalNames
  if (const ClosureInfo *C = currentClosure()) {
    for (PackDecl *P : currentClass()->getFieldPacks())
      Remember(P);
    for (const ClosureCapture &Capture : C->Captures)
      if (Capture.Field != C->ThisField)
        Remember(const_cast<FieldDecl *>(Capture.Field), Capture.Declared);
  }
  for (const Scope &Sc : scopesWithin(AroundPiece))
    for (auto &Entry : Sc.Names)
      Remember(Entry.second);
  // Those of a class around this one that the function is a member of, for
  // the packs its members are declared with.
  for (const LocalClassInfo *L : localClassesAround())
    for (const Decl *D : L->Outer)
      if (const auto *Pack = dyn_cast<PackDecl>(D);
          Pack && !Seen.contains(Pack->getName()))
        Sizes.set(Pack->getName(), Pack->getElements().size());

  auto *R = cast<RecordDecl>(cloneSignature(S->getDecl(), Ctx, Sizes));
  R->setModule(CurModule);
  R->setType(Ctx.createRecordType(R));
  R->setLocal(Info);
  declareMemberEnums(R, CurFile);
  auto Each = [&](llvm::function_ref<void(RecordDecl *)> Fn) {
    forEachClassInside(R, Fn);
  };
  Each([&](RecordDecl *C) { WrittenIn[C] = CurFile; });
  if (!S->getDecl()->isValid())
    R->setInvalid();
  // The class can name itself, whatever else had the name.
  Outer.insert(Outer.begin(), R);
  Info->Outer = Ctx.copyArray<Decl *>(Outer);
  Info->Expanding =
      Ctx.copyArray<std::pair<const PackDecl *, unsigned>>(Expanding);
  Info->StaticLocals = Ctx.copyArray<StaticLocalRef>(Statics.Vars);
  Info->StaticBindings = Ctx.copyArray<const BindingInfo *>(Statics.Bindings);
  declare(R);

  // As Sema::checkModule does for the classes of a module.
  Each([&](RecordDecl *C) { askFriendClasses(C); });
  Each([&](RecordDecl *C) {
    for (AliasDecl *A : C->getAliases())
      resolveAlias(A, A->getNameLoc());
  });
  Each([&](RecordDecl *C) {
    whereWritten(C, [&] {
      checkRecordFields(C);
      ask(C, Property::Contents, [&] { checkRecordCycles(C); });
      breakRecordCycles();
    });
  });
  Each([&](RecordDecl *C) { completeClass(C); });
  Each([&](RecordDecl *C) {
    askFriendFunctions(C);
    for (EnumDecl *E : C->getEnums())
      completeEnum(E);
    for (FunctionDecl *F : C->getMemberFunctions())
      for (ParamDecl *P : F->getParams())
        if (P->getDefaultArg())
          checkDefaultArg(F, P, P->getDefaultArg()->getLoc());
  });
  Each([&](RecordDecl *C) { askDefaultMemberInits(C); });
  Each([&](RecordDecl *C) {
    whereWritten(C, [&] {
      for (FunctionDecl *F : C->getMemberFunctions(/*WithCompilerCopies=*/true))
        if (F->getBody() && F->getReturnType())
          checkFunctionBody(F);
        else if (F->isConstructor() && F->isSynthesized())
          checkSynthesizedBody(F);
    });
  });
  return S->getObject() ? checkLocalUnion(S->getObject(), R) : nullptr;
}

//===----------------------------------------------------------------------===//
// Unions without a name in functions
//===----------------------------------------------------------------------===//

bool Sema::isUnionMemberName(const Decl *D) const {
  const auto *V = llvm::dyn_cast_if_present<VarDecl>(D);
  if (!V || !V->getBoundTo() || !Body)
    return false;
  const BindingInfo *Bound = Body->var(V).Binding;
  return Bound && Bound->Class->isAnonymous();
}

hir::Stmt *Sema::checkLocalUnion(VarDecl *V, const RecordDecl *R) {
  auto Bind = [&](auto &Self, const RecordDecl *Union,
                  llvm::ArrayRef<VarDecl *> &Names) -> void {
    for (const FieldDecl *F : Union->getFields()) {
      if (const RecordDecl *Inner = F->getAnonymousUnion()) {
        Self(Self, Inner, Names);
        continue;
      }
      VarDecl *Name = Names.front();
      Names = Names.drop_front();
      if (!F->getType())
        continue; // reported where it is declared
      auto *Bound = Ctx.create<BindingInfo>();
      Bound->Name = Name;
      Bound->Ty = F->getType();
      Bound->Class = R;
      Bound->Field = F;
      Body->var(Name).Ty = getBaseElementType(F->getType());
      Body->var(Name).Binding = Bound;
    }
  };
  llvm::ArrayRef<VarDecl *> Names = V->getBindings();
  Bind(Bind, R, Names);
  declare(V);
  Body->var(V).Ty = R->getType();
  if (!R->isValid()) {
    markBroken();
    return nullptr;
  }
  if (findUninitializedField(R)) {
    error(R->getNameLoc(),
          "nothing says which of its members this union holds; give one of "
          "them a default value, as in 'int32_t i = 0;' (spec §3.2)");
    markBroken();
    return nullptr;
  }
  TypedChecker C(*this, typedBody());
  hir::Expr *Init = C.finish(typedDefault(R->getType(), R->getNameLoc()));
  if (!Init) {
    markBroken();
    return nullptr;
  }
  hir::Declare *D = typedVariable(V, Init);
  if (D)
    D->Loc = R->getNameLoc();
  return D;
}
