#include "sema/Sema.h"

#include "ast/ASTContext.h"
#include "basic/Diagnostic.h"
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
  for (auto It = Scopes.rbegin(), End = Scopes.rend(); It != End; ++It) {
    auto Found = It->find(Name);
    if (Found != It->end())
      return Found->second;
  }
  return nullptr;
}

//===----------------------------------------------------------------------===//
// Types
//===----------------------------------------------------------------------===//

QualType Sema::resolveType(const TypeRepr *T, bool AllowAuto) {
  if (const auto *P = dyn_cast<PointerTypeRepr>(T)) {
    QualType Pointee = resolveType(P->getPointee());
    if (!Pointee)
      return {};
    QualType Result = Ctx.getPointerType(Pointee);
    return P->isConst() ? Result.withConst() : Result;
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

  // Pass 1: signatures. After this every function is known by name.
  for (Decl *D : TU.getDecls()) {
    if (auto *F = dyn_cast<FunctionDecl>(D))
      declareFunction(F);
    else
      error(D->getLoc(), "namespace-scope variables are not implemented yet");
  }

  // Pass 2: bodies.
  for (Decl *D : TU.getDecls()) {
    auto *F = dyn_cast<FunctionDecl>(D);
    if (F && F->getBody() && F->getReturnType())
      checkFunctionBody(F);
  }
}

void Sema::declareFunction(FunctionDecl *F) {
  // "auto f() -> T" arrives here with T as its return type. A lone "auto"
  // would mean return type deduction.
  const TypeRepr *RetRepr = F->getReturnTypeRepr();
  const auto *RetBuiltin = dyn_cast<BuiltinTypeRepr>(RetRepr);
  if (RetBuiltin && RetBuiltin->getBuiltinKind() == BuiltinTypeKind::Auto) {
    error(RetRepr->getRange().Start,
          "return type deduction is not implemented yet; write the return "
          "type");
    return;
  }

  QualType Ret = resolveType(RetRepr);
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
  if (!Valid)
    return; // getReturnType() stays null, which marks the function as broken

  if (F->getName() == "main" && Ret != Ctx.getInt32Type()) {
    error(F->getLoc(), "'main' must return 'int32_t'");
    return;
  }
  F->setReturnType(Ret);

  // There is no overloading yet, so a second declaration of the same name
  // must be the same function again: a prototype followed by its definition.
  auto *Prev = llvm::dyn_cast_if_present<FunctionDecl>(lookup(F->getName()));
  if (!Prev) {
    declare(F);
    return;
  }

  bool Same = Prev->getReturnType() == F->getReturnType() &&
              Prev->getParams().size() == F->getParams().size() &&
              Prev->isVariadic() == F->isVariadic() &&
              Prev->isExternC() == F->isExternC();
  for (size_t I = 0; Same && I != F->getParams().size(); ++I)
    Same = Prev->getParams()[I]->getType().withoutConst() ==
           F->getParams()[I]->getType().withoutConst();

  if (!Same) {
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

void Sema::checkFunctionBody(FunctionDecl *F) {
  CurFunction = F;
  LoopDepth = 0;

  // Parameters live in the same scope as the outermost block of the body,
  // so a local variable cannot reuse a parameter's name, as in C++.
  ScopeRAII FunctionScope(*this);
  for (ParamDecl *P : F->getParams())
    declare(P);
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
  bool IsAuto = Declared->isBuiltin(BuiltinTypeKind::Auto);
  bool IsConst = Declared.isConst() || V->isConstexpr();

  if (Declared->isVoid()) {
    error(V->getLoc(), "a variable cannot have type 'void'");
    return;
  }

  llvm::ArrayRef<Expr *> Args = V->getInitArgs();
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
  } else {
    Ty = Declared.withoutConst();
    switch (V->getInitStyle()) {
    case VarDecl::InitStyle::None:
      // Every type that exists so far is a scalar (spec §3.2).
      error(V->getNameLoc(), "variable '" + V->getName() +
                                 "' must be initialized; write '" +
                                 V->getName() + "{}' for a zero value");
      return;
    case VarDecl::InitStyle::Direct:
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
    if (Expr *Value =
            convertTo(R->getValue(), RetTy, ConversionSite::Return))
      R->setValue(Value);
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
