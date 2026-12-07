#include "sema/Sema.h"

#include "ast/ASTContext.h"
#include "basic/Diagnostic.h"
#include "llvm/ADT/SmallVector.h"
#include "llvm/Support/Casting.h"

using namespace kern;
using llvm::cast;
using llvm::dyn_cast;
using llvm::isa;

Sema::Sema(ASTContext &Ctx, DiagnosticEngine &Diags) : Ctx(Ctx), Diags(Diags) {}

void Sema::error(llvm::SMLoc Loc, const llvm::Twine &Msg,
                 llvm::ArrayRef<llvm::SMRange> Ranges) {
  Diags.error(Loc, Msg, Ranges);
}

void Sema::note(llvm::SMLoc Loc, const llvm::Twine &Msg) {
  Diags.note(Loc, Msg);
}

//===----------------------------------------------------------------------===//
// Scopes
//===----------------------------------------------------------------------===//

void Sema::declare(Decl *D) {
  if (D->getName().empty())
    return; // an unnamed parameter
  auto [It, Inserted] = Scopes.back().try_emplace(D->getName(), D);
  if (Inserted)
    return;
  error(D->getNameLoc(), "redefinition of '" + D->getName() + "'");
  note(It->second->getNameLoc(), "previous definition is here");
}

Decl *Sema::lookup(llvm::StringRef Name) const {
  // Local scopes, innermost first.
  for (size_t I = Scopes.size(); I-- > 1;) {
    auto Found = Scopes[I].find(Name);
    if (Found != Scopes[I].end())
      return Found->second;
  }
  // The members of the current class. They are found in the class itself
  // rather than in a scope map, which is why a member function can use a
  // member declared further down.
  if (const RecordDecl *R = currentClass()) {
    if (const FieldDecl *F = R->findField(Name))
      return const_cast<FieldDecl *>(F);
    if (FunctionDecl *M = R->findMethod(Name))
      return M;
  }
  auto Found = Scopes[0].find(Name);
  return Found != Scopes[0].end() ? Found->second : nullptr;
}

//===----------------------------------------------------------------------===//
// Types
//===----------------------------------------------------------------------===//

QualType Sema::resolveType(const TypeRepr *T, bool AllowAuto) {
  if (const auto *R = dyn_cast<ReferenceTypeRepr>(T)) {
    // "auto&" passes through as a reference to the Auto placeholder.
    QualType Referent = resolveType(R->getReferent(), AllowAuto);
    if (!Referent)
      return {};
    if (Referent->isVoid()) {
      error(T->getRange().Start, "there are no references to 'void'",
            T->getRange());
      return {};
    }
    return Ctx.getReferenceType(Referent);
  }

  if (const auto *P = dyn_cast<PointerTypeRepr>(T)) {
    QualType Pointee = resolveType(P->getPointee());
    if (!Pointee)
      return {};
    QualType Result = Ctx.getPointerType(Pointee);
    return P->isConst() ? Result.withConst() : Result;
  }

  if (const auto *N = dyn_cast<NamedTypeRepr>(T)) {
    // The parser only produces a NamedTypeRepr for a name its pre-scan
    // found, so the lookup can only fail for a class that was itself
    // dropped because of a syntax error.
    auto *R = llvm::dyn_cast_if_present<RecordDecl>(lookup(N->getName()));
    if (!R) {
      error(T->getRange().Start, "'" + N->getName() + "' is not a usable type",
            T->getRange());
      return {};
    }
    return N->isConst() ? R->getType().withConst() : R->getType();
  }

  const auto *B = cast<BuiltinTypeRepr>(T);
  if (B->getBuiltinKind() == BuiltinTypeKind::Auto && !AllowAuto) {
    error(T->getRange().Start, "'auto' is not allowed here", T->getRange());
    return {};
  }
  QualType Result = Ctx.getBuiltinType(B->getBuiltinKind());
  return B->isConst() ? Result.withConst() : Result;
}

//===----------------------------------------------------------------------===//
// Declarations
//===----------------------------------------------------------------------===//

void Sema::checkTranslationUnit(TranslationUnit &TU) {
  ScopeRAII NamespaceScope(*this);

  // Nothing at namespace scope depends on declaration order (spec §2), so
  // the file is checked in layers, each one using only what the layers
  // before it established.

  // Layer 1: class names. A class becomes a type before its members are
  // looked at, so that classes can refer to each other.
  for (Decl *D : TU.getDecls())
    if (auto *R = dyn_cast<RecordDecl>(D)) {
      R->setType(Ctx.createRecordType(R));
      declare(R);
    }

  // Layer 2: class members, which may use any class.
  for (Decl *D : TU.getDecls())
    if (auto *R = dyn_cast<RecordDecl>(D))
      checkRecordFields(R);
  for (Decl *D : TU.getDecls())
    if (auto *R = dyn_cast<RecordDecl>(D))
      checkRecordCycles(R);

  // Layer 3: function signatures, members first so that an out-of-class
  // definition finds the declaration it belongs to. After this every
  // function is known.
  for (Decl *D : TU.getDecls())
    if (auto *R = dyn_cast<RecordDecl>(D)) {
      declareConstructors(R);
      for (FunctionDecl *M : R->getMethods())
        declareMethod(R, M);
    }
  for (Decl *D : TU.getDecls()) {
    if (auto *F = dyn_cast<FunctionDecl>(D)) {
      if (F->getQualifier().empty())
        declareFunction(F);
      else
        checkOutOfClassDefinition(F);
    } else if (isa<VarDecl>(D)) {
      error(D->getLoc(), "namespace-scope variables are not implemented yet");
    }
  }

  // Layer 4: default member initializers. They are expressions, so they
  // need the complete layout of every class and may call any function.
  for (Decl *D : TU.getDecls())
    if (auto *R = dyn_cast<RecordDecl>(D))
      checkDefaultMemberInits(R);

  // Layer 5: function bodies.
  for (Decl *D : TU.getDecls()) {
    if (auto *R = dyn_cast<RecordDecl>(D)) {
      for (FunctionDecl *C : R->getConstructors())
        if (C->getBody() && C->getReturnType())
          checkFunctionBody(C);
      if (FunctionDecl *Dtor = R->getDestructor();
          Dtor && Dtor->getBody() && Dtor->getReturnType())
        checkFunctionBody(Dtor);
      for (FunctionDecl *M : R->getMethods())
        if (M->getBody() && M->getReturnType())
          checkFunctionBody(M);
    } else if (auto *F = dyn_cast<FunctionDecl>(D)) {
      if (F->getBody() && F->getReturnType())
        checkFunctionBody(F);
    }
  }
}

void Sema::checkRecordFields(RecordDecl *R) {
  llvm::StringMap<const FieldDecl *> Seen;
  for (FieldDecl *F : R->getFields()) {
    QualType Ty = resolveType(F->getTypeRepr());
    if (Ty && Ty->isVoid()) {
      error(F->getLoc(), "a member cannot have type 'void'");
      Ty = {};
    }
    // A reference member would make the class impossible to assign
    // (spec §4.4).
    if (Ty && Ty->isReference()) {
      error(F->getLoc(), "a class member cannot be a reference; use a pointer");
      Ty = {};
    }
    F->setType(Ty);
    if (!Ty)
      R->setInvalid();

    auto [It, Inserted] = Seen.try_emplace(F->getName(), F);
    if (!Inserted) {
      error(F->getNameLoc(), "duplicate member '" + F->getName() + "'");
      note(It->second->getNameLoc(), "previous declaration is here");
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
      if (!F->getType() || !F->getType()->isRecord())
        continue;
      const RecordDecl *Member = F->getType()->getRecordDecl();
      if (Member == Root) {
        error(F->getNameLoc(),
              "member '" + F->getName() + "' makes '" + Root->getName() +
                  "' contain itself, so it would have infinite size; use a "
                  "pointer");
        Reported = true;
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

void Sema::checkDefaultMemberInits(RecordDecl *R) {
  for (FieldDecl *F : R->getFields()) {
    Expr *Init = F->getDefaultInit();
    if (!Init || !F->getType())
      continue;
    if (!checkExpr(Init, F->getType()))
      continue;
    if (Expr *Converted =
            convertTo(Init, F->getType(), ConversionSite::Initialization))
      F->setDefaultInit(Converted);
  }
}

const FieldDecl *Sema::findUninitializedField(const RecordDecl *R) const {
  for (const FieldDecl *F : R->getFields()) {
    if (F->getDefaultInit() || !F->getType())
      continue;
    // A member of class type is fine if that class can be created without
    // an initializer in turn.
    if (!F->getType()->isRecord() ||
        !isDefaultConstructible(F->getType()->getRecordDecl()))
      return F;
  }
  return nullptr;
}

bool Sema::isDefaultConstructible(const RecordDecl *R) const {
  if (!R->getConstructors().empty())
    return R->getDefaultConstructor() != nullptr;
  return findUninitializedField(R) == nullptr;
}

void Sema::declareConstructors(RecordDecl *R) {
  llvm::ArrayRef<FunctionDecl *> Ctors = R->getConstructors();
  for (size_t I = 0; I != Ctors.size(); ++I) {
    FunctionDecl *C = Ctors[I];
    if (!resolveSignature(C))
      continue;

    // A constructor taking another object of the same class is a copy (or
    // move) constructor, which changes how objects are passed around.
    if (C->getParams().size() == 1) {
      QualType P = C->getParams()[0]->getType();
      if (P->isReference())
        P = P->getReferent();
      if (P.getType() == R->getType().getType()) {
        error(C->getNameLoc(), "copy and move constructors are not "
                               "implemented yet");
        C->setReturnType({});
        continue;
      }
    }

    // Constructors are told apart by their parameters, so two with the
    // same parameter types could never be chosen between.
    for (size_t J = 0; J != I; ++J)
      if (Ctors[J]->getReturnType() && haveSameSignature(Ctors[J], C)) {
        error(C->getNameLoc(), "'" + R->getName() +
                                   "' already has a constructor with these "
                                   "parameters");
        note(Ctors[J]->getNameLoc(), "the other one is here");
        C->setReturnType({});
        break;
      }
  }
  if (FunctionDecl *D = R->getDestructor())
    resolveSignature(D);
}

void Sema::checkMemberInits(FunctionDecl *Ctor) {
  const RecordDecl *R = Ctor->getParent();
  llvm::ArrayRef<FieldDecl *> Fields = R->getFields();
  llvm::SmallVector<bool, 16> Initialized(Fields.size(), false);
  const FieldDecl *Last = nullptr;

  for (MemberInit &MI : Ctor->getMemberInits()) {
    const FieldDecl *Field = R->findField(MI.Name);
    bool Valid = true;
    if (!Field) {
      error(MI.NameLoc,
            "'" + R->getName() + "' has no data member '" + MI.Name + "'");
      Valid = false;
    } else if (Initialized[Field->getIndex()]) {
      error(MI.NameLoc,
            "member '" + MI.Name + "' is initialized more than once");
      Valid = false;
    } else {
      Initialized[Field->getIndex()] = true;
      // Members are always initialized in the order they are declared, so
      // a list in another order would only mislead (spec §5.2).
      if (Last && Field->getIndex() < Last->getIndex()) {
        error(MI.NameLoc,
              "member '" + MI.Name + "' is initialized out of order; members "
              "are initialized in the order they are declared, and '" +
                  MI.Name + "' is declared before '" + Last->getName() + "'");
      } else {
        Last = Field;
      }
      MI.Field = Field;
    }

    if (!Valid || !Field->getType()) {
      for (Expr *Arg : MI.Args)
        checkExpr(Arg);
      continue;
    }
    // "m{a, b}" initializes the member the way "T m{a, b};" initializes a
    // variable, and is checked as the same expression: T{a, b}.
    auto *List = Ctx.create<InitListExpr>(nullptr, MI.Args,
                                          llvm::SMRange(MI.NameLoc, MI.NameLoc));
    List->setType(Field->getType().withoutConst());
    if (checkInitList(List))
      MI.Init = List;
  }

  // Every member must end up with a value (spec §3.2).
  for (const FieldDecl *F : Fields) {
    if (Initialized[F->getIndex()] || F->getDefaultInit() || !F->getType())
      continue;
    if (F->getType()->isRecord() &&
        isDefaultConstructible(F->getType()->getRecordDecl()))
      continue;
    error(Ctor->getNameLoc(),
          "this constructor does not initialize member '" + F->getName() +
              "'; add '" + F->getName() + "{...}' to its member initializer "
              "list, or give the member a default value");
    note(F->getNameLoc(), "member '" + F->getName() + "' is declared here");
  }
}

const FieldDecl *Sema::findConstField(const RecordDecl *R) const {
  for (const FieldDecl *F : R->getFields()) {
    if (!F->getType())
      continue;
    if (F->getType().isConst())
      return F;
    if (F->getType()->isRecord())
      if (const FieldDecl *Inner =
              findConstField(F->getType()->getRecordDecl()))
        return Inner;
  }
  return nullptr;
}

bool Sema::resolveSignature(FunctionDecl *F) {
  // "auto f() -> T" arrives here with T as its return type. A lone "auto"
  // would mean return type deduction.
  // A constructor or destructor has no return type; it behaves as void.
  const TypeRepr *RetRepr = F->getReturnTypeRepr();
  const auto *RetBuiltin = llvm::dyn_cast_if_present<BuiltinTypeRepr>(RetRepr);
  if (RetBuiltin && RetBuiltin->getBuiltinKind() == BuiltinTypeKind::Auto) {
    error(RetRepr->getRange().Start,
          "return type deduction is not implemented yet; write the return "
          "type");
    return false;
  }

  QualType Ret = RetRepr ? resolveType(RetRepr) : Ctx.getVoidType();
  bool Valid = !Ret.isNull();

  for (ParamDecl *P : F->getParams()) {
    QualType PT = resolveType(P->getTypeRepr());
    if (PT && PT->isVoid()) {
      error(P->getLoc(), "a parameter cannot have type 'void'");
      PT = {};
    }
    P->setType(PT);
    Valid &= !PT.isNull();
  }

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

  F->setReturnType(Ret);
  return true;
}

bool Sema::haveSameSignature(const FunctionDecl *A, const FunctionDecl *B) {
  if (A->getReturnType() != B->getReturnType() ||
      A->getParams().size() != B->getParams().size() ||
      A->isVariadic() != B->isVariadic() || A->isExternC() != B->isExternC() ||
      A->isConst() != B->isConst())
    return false;
  // "f(int32_t)" and "f(const int32_t)" are the same function: the const
  // only concerns the function's own copy of the argument.
  for (size_t I = 0; I != A->getParams().size(); ++I)
    if (A->getParams()[I]->getType().withoutConst() !=
        B->getParams()[I]->getType().withoutConst())
      return false;
  return true;
}

void Sema::declareFunction(FunctionDecl *F) {
  if (!resolveSignature(F))
    return;

  if (F->getName() == "main" && F->getReturnType() != Ctx.getInt32Type()) {
    error(F->getLoc(), "'main' must return 'int32_t'");
    F->setReturnType({});
    return;
  }

  // There is no overloading yet, so a second declaration of the same name
  // must be the same function again: a prototype followed by its definition.
  auto *Prev = llvm::dyn_cast_if_present<FunctionDecl>(lookup(F->getName()));
  if (!Prev) {
    declare(F);
    return;
  }

  if (!haveSameSignature(Prev, F)) {
    error(F->getNameLoc(), "'" + F->getName() +
                               "' is declared again with a different "
                               "signature; overloading is not implemented yet");
    note(Prev->getNameLoc(), "previous declaration is here");
    F->setReturnType({});
  } else if (Prev->getBody() && F->getBody()) {
    error(F->getNameLoc(), "redefinition of '" + F->getName() + "'");
    note(Prev->getNameLoc(), "previous definition is here");
    F->setReturnType({});
  }
}

void Sema::declareMethod(RecordDecl *R, FunctionDecl *M) {
  if (!resolveSignature(M))
    return;

  // Members share one set of names; without overloading each name can be
  // used once.
  const Decl *Clash = R->findField(M->getName());
  if (!Clash && R->findMethod(M->getName()) != M)
    Clash = R->findMethod(M->getName());
  if (Clash) {
    error(M->getNameLoc(), "'" + M->getName() + "' is already a member of '" +
                               R->getName() +
                               "'; overloading is not implemented yet");
    note(Clash->getNameLoc(), "previous declaration is here");
    M->setReturnType({});
  }
}

void Sema::checkOutOfClassDefinition(FunctionDecl *F) {
  auto *R = llvm::dyn_cast_if_present<RecordDecl>(lookup(F->getQualifier()));
  if (!R) {
    error(F->getQualifierLoc(), "'" + F->getQualifier() + "' is not a class");
    return;
  }
  // From here on F is a member in every respect: its body sees the other
  // members and 'this'.
  F->setParent(R);
  std::string Name =
      (R->getName() + "::" + (F->isDestructor() ? "~" : "") + F->getName())
          .str();

  // Find the declaration inside the class that this defines. Constructors
  // share a name, so theirs is found by parameter types.
  FunctionDecl *Decl = nullptr;
  if (F->isConstructor()) {
    if (!resolveSignature(F))
      return;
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
    Decl = R->findMethod(F->getName());
    if (!Decl) {
      error(F->getNameLoc(),
            "'" + R->getName() + "' has no member function '" + F->getName() +
                "'; a member function must be declared inside its class");
      note(R->getNameLoc(), "'" + R->getName() + "' is defined here");
      return;
    }
  }
  F->setAccess(Decl->getAccess());
  F->setCanonical(Decl);
  F->setConstructorIndex(Decl->getConstructorIndex());
  if (!F->isConstructor() && !resolveSignature(F))
    return;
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
  CurFunction = F;
  LoopDepth = 0;

  // Parameters live in the same scope as the outermost block of the body,
  // so a local variable cannot reuse a parameter's name, as in C++.
  ScopeRAII FunctionScope(*this);
  for (ParamDecl *P : F->getParams())
    declare(P);
  if (F->isConstructor())
    checkMemberInits(F); // they can use the parameters
  checkCompound(F->getBody(), /*NewScope=*/false);

  // Running off the end of a function that returns a value is undefined
  // behavior in C++. Kern rejects it at compile time (spec §6). 'main' keeps
  // its C++ special case: reaching the end means "return 0".
  if (!F->getReturnType()->isVoid() && F->getName() != "main" &&
      !neverFallsThrough(F->getBody()))
    error(F->getBody()->getRange().End,
          "control can reach the end of '" + F->getName() +
              "' without returning a value");

  CurFunction = nullptr;
}

// A deliberately simple, purely structural analysis. It never looks at the
// value of a condition, except that "while (true)" and "for (;;)" without a
// break are known not to finish.
bool Sema::neverFallsThrough(const Stmt *S) {
  // Whether a loop body contains a break that leaves this very loop.
  struct BreakFinder {
    static bool find(const Stmt *S) {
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
      case Stmt::K_If:
        return find(cast<IfStmt>(S)->getThen()) ||
               find(cast<IfStmt>(S)->getElse());
      default:
        // A break inside a nested loop belongs to that loop.
        return false;
      }
    }
  };

  switch (S->getKind()) {
  case Stmt::K_Return:
    return true;
  case Stmt::K_Compound:
    for (const Stmt *Child : cast<CompoundStmt>(S)->getBody())
      if (neverFallsThrough(Child))
        return true;
    return false;
  case Stmt::K_If: {
    const auto *If = cast<IfStmt>(S);
    return If->getElse() && neverFallsThrough(If->getThen()) &&
           neverFallsThrough(If->getElse());
  }
  case Stmt::K_While: {
    const auto *W = cast<WhileStmt>(S);
    const auto *Cond = dyn_cast<BoolLiteral>(W->getCond());
    return Cond && Cond->getValue() && !BreakFinder::find(W->getBody());
  }
  case Stmt::K_For: {
    const auto *F = cast<ForStmt>(S);
    return !F->getCond() && !BreakFinder::find(F->getBody());
  }
  case Stmt::K_Do:
    return neverFallsThrough(cast<DoStmt>(S)->getBody());
  default:
    return false;
  }
}

void Sema::checkLocalVar(VarDecl *V) {
  // Whatever goes wrong, the name is declared at the end, so that later uses
  // do not each report "undeclared name" on top of the real error. A null
  // type tells those uses to stay quiet.
  struct DeclareOnExit {
    Sema &S;
    VarDecl *V;
    ~DeclareOnExit() { S.declare(V); }
  } DeclareLast{*this, V};

  QualType Declared = resolveType(V->getTypeRepr(), /*AllowAuto=*/true);
  if (!Declared)
    return;
  llvm::ArrayRef<Expr *> Args = V->getInitArgs();

  // A reference is another name for an existing object, so there is nothing
  // to initialize: it is bound, once, to the object its initializer names.
  if (Declared->isReference()) {
    if (V->isConstexpr()) {
      error(V->getLoc(), "constexpr references are not implemented yet");
      return;
    }
    if (Args.size() != 1) {
      error(V->getNameLoc(), "reference '" + V->getName() +
                                 "' must be bound to an object where it is "
                                 "declared");
      return;
    }
    QualType Referent = Declared->getReferent();
    bool Deduce = Referent->isBuiltin(BuiltinTypeKind::Auto);
    QualType InitTy = checkExpr(Args[0], Deduce ? QualType() : Referent);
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
      Declared = Ctx.getReferenceType(
          QualType(InitTy.getType(), InitTy.isConst() || Referent.isConst()));
    }
    Expr *Init = convertTo(Args[0], Declared, ConversionSite::Initialization);
    if (!Init)
      return;
    V->setInitArg(0, Init);
    V->setType(Declared);
    return;
  }

  bool IsAuto = Declared->isBuiltin(BuiltinTypeKind::Auto);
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
    Ty = InitTy.withoutConst();
    // The types match by construction; this checks that a class object
    // may be copied.
    if (!convertTo(Args[0], Ty, ConversionSite::Initialization))
      return;
  } else {
    Ty = Declared.withoutConst();
    // "T x;" for a class with constructors calls the one without
    // parameters, exactly like "T x{};".
    VarDecl::InitStyle Style = V->getInitStyle();
    if (Style == VarDecl::InitStyle::None && Ty->isRecord() &&
        !Ty->getRecordDecl()->getConstructors().empty())
      Style = VarDecl::InitStyle::Direct;
    switch (Style) {
    case VarDecl::InitStyle::None:
      // A scalar must be given a value. A class object may be created
      // without one if all of its members have default values (spec §3.2).
      if (!Ty->isRecord()) {
        error(V->getNameLoc(), "variable '" + V->getName() +
                                   "' must be initialized; write '" +
                                   V->getName() + "{}' for a zero value");
        return;
      }
      if (const FieldDecl *F = findUninitializedField(Ty->getRecordDecl())) {
        error(V->getNameLoc(),
              "variable '" + V->getName() + "' must be initialized: member '" +
                  F->getName() + "' has no default value; write '" +
                  V->getName() + "{}' to zero the members without one");
        note(F->getNameLoc(), "member '" + F->getName() + "' is declared here");
        return;
      }
      break;
    case VarDecl::InitStyle::Direct:
      if (Ty->isRecord()) {
        // Rewrite "T x{a, b};" into "T x = T{a, b};".
        auto *List = Ctx.create<InitListExpr>(nullptr, V->getMutableInitArgs(),
                                              V->getRange());
        List->setType(Ty);
        if (!checkInitList(List))
          return;
        Expr *Elems[] = {List};
        V->setInit(VarDecl::InitStyle::Copy, Ctx.copyArray<Expr *>(Elems));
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
      if (!checkExpr(Args[0], Ty))
        return;
      Expr *Init = convertTo(Args[0], Ty, ConversionSite::Initialization);
      if (!Init)
        return;
      V->setInitArg(0, Init);
      break;
    }
    }
  }

  // There is no constant evaluator yet, so constexpr is limited to what is
  // constant by construction.
  if (V->isConstexpr()) {
    const Expr *Init = Args.empty() ? nullptr : V->getInitArgs()[0];
    while (Init && (isa<ParenExpr>(Init) || isa<ImplicitCastExpr>(Init) ||
                    isa<UnaryExpr>(Init))) {
      if (const auto *P = dyn_cast<ParenExpr>(Init))
        Init = P->getInner();
      else if (const auto *C = dyn_cast<ImplicitCastExpr>(Init))
        Init = C->getOperand();
      else
        Init = cast<UnaryExpr>(Init)->getOperand();
    }
    if (Init && !isa<IntegerLiteral>(Init) && !isa<FloatLiteral>(Init) &&
        !isa<BoolLiteral>(Init) && !isa<CharLiteral>(Init) &&
        !isa<NullptrLiteral>(Init)) {
      error(Init->getLoc(), "constant evaluation is not implemented yet; a "
                            "constexpr variable can only be initialized from "
                            "a literal for now");
      return;
    }
  }

  V->setType(IsConst ? Ty.withConst() : Ty);
}

//===----------------------------------------------------------------------===//
// Statements
//===----------------------------------------------------------------------===//

void Sema::checkCompound(CompoundStmt *S, bool NewScope) {
  if (NewScope)
    Scopes.emplace_back();
  for (Stmt *Child : S->getBody())
    checkStmt(Child);
  if (NewScope)
    Scopes.pop_back();
}

Expr *Sema::checkCondition(Expr *Cond) {
  QualType Ty = checkExpr(Cond);
  if (!Ty || Ty->isBool())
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
  switch (S->getKind()) {
  case Stmt::K_Compound:
    checkCompound(cast<CompoundStmt>(S), /*NewScope=*/true);
    return;

  case Stmt::K_Decl:
    checkLocalVar(cast<DeclStmt>(S)->getVar());
    return;

  case Stmt::K_Expr:
    checkExpr(cast<ExprStmt>(S)->getExpr());
    return;

  case Stmt::K_If: {
    auto *If = cast<IfStmt>(S);
    // The variable of "if (init; cond)" is visible in both branches and
    // nowhere else.
    ScopeRAII IfScope(*this);
    if (If->getInit())
      checkStmt(If->getInit());
    If->setCond(checkCondition(If->getCond()));
    {
      ScopeRAII ThenScope(*this);
      checkStmt(If->getThen());
    }
    if (If->getElse()) {
      ScopeRAII ElseScope(*this);
      checkStmt(If->getElse());
    }
    return;
  }

  case Stmt::K_While: {
    auto *W = cast<WhileStmt>(S);
    W->setCond(checkCondition(W->getCond()));
    ScopeRAII BodyScope(*this);
    ++LoopDepth;
    checkStmt(W->getBody());
    --LoopDepth;
    return;
  }

  case Stmt::K_Do: {
    auto *D = cast<DoStmt>(S);
    {
      ScopeRAII BodyScope(*this);
      ++LoopDepth;
      checkStmt(D->getBody());
      --LoopDepth;
    }
    // The condition is outside the body's scope, as in C++.
    D->setCond(checkCondition(D->getCond()));
    return;
  }

  case Stmt::K_For: {
    auto *F = cast<ForStmt>(S);
    ScopeRAII ForScope(*this);
    if (F->getInit())
      checkStmt(F->getInit());
    if (F->getCond())
      F->setCond(checkCondition(F->getCond()));
    if (F->getInc())
      checkExpr(F->getInc());
    ScopeRAII BodyScope(*this);
    ++LoopDepth;
    checkStmt(F->getBody());
    --LoopDepth;
    return;
  }

  case Stmt::K_Return: {
    auto *R = cast<ReturnStmt>(S);
    QualType RetTy = CurFunction->getReturnType();
    if (!R->getValue()) {
      if (!RetTy->isVoid())
        error(R->getLoc(), "'" + CurFunction->getName() +
                               "' must return a value of type '" +
                               toString(RetTy) + "'");
      return;
    }
    if (RetTy->isVoid()) {
      error(R->getValue()->getLoc(),
            "'" + CurFunction->getName() +
                "' returns 'void' and cannot return a value",
            R->getValue()->getRange());
      return;
    }
    if (!checkExpr(R->getValue(), RetTy))
      return;
    Expr *Value = convertTo(R->getValue(), RetTy, ConversionSite::Return);
    if (!Value)
      return;
    R->setValue(Value);
    if (!RetTy->isReference())
      return;
    // The object a returned reference names must outlive the call. Two
    // cases are certain to fail and are rejected: a temporary, and a local
    // variable or by-value parameter of this function. (C++ accepts both
    // and hands the caller a dangling reference.)
    if (!Value->isLValue()) {
      error(Value->getLoc(),
            "cannot return a reference to a temporary value; it is destroyed "
            "when '" + CurFunction->getName() + "' returns",
            Value->getRange());
      return;
    }
    const Expr *Named = Value;
    while (const auto *P = dyn_cast<ParenExpr>(Named))
      Named = P->getInner();
    if (const auto *Ref = dyn_cast<DeclRefExpr>(Named)) {
      const Decl *D = Ref->getDecl();
      QualType Ty;
      if (const auto *V = dyn_cast<VarDecl>(D))
        Ty = V->getType();
      else if (const auto *P = dyn_cast<ParamDecl>(D))
        Ty = P->getType();
      if (Ty && !Ty->isReference())
        error(Value->getLoc(),
              "cannot return a reference to '" + Ref->getName() +
                  "'; it is destroyed when '" + CurFunction->getName() +
                  "' returns",
              Value->getRange());
    }
    return;
  }

  case Stmt::K_Break:
  case Stmt::K_Continue:
    if (LoopDepth == 0)
      error(S->getLoc(), llvm::Twine("'") +
                             (isa<BreakStmt>(S) ? "break" : "continue") +
                             "' is only allowed inside a loop");
    return;

  case Stmt::K_Null:
    return;
  }
}
