// Where the typed trees (hir/Hir.h) are put together: whole expressions, which
// TypedChecker.h translates, and the variables, statements and default values
// around them.

#include "sema/TypedChecker.h"

#include "ast/ASTContext.h"
#include "basic/Diagnostic.h"

using namespace kern;
using llvm::cast;
using llvm::dyn_cast;

//===----------------------------------------------------------------------===//
// Expressions
//===----------------------------------------------------------------------===//

hir::Expr *Sema::buildTyped(Expr *E, FullExprUse Use, QualType T) {
  TypedChecker C(*this, typedBody());
  switch (Use) {
  case FullExprUse::Discarded: {
    hir::Expr *H = C.discarded(E);
    if (H)
      checkDiscarded(H);
    return C.finish(H);
  }
  case FullExprUse::Condition:
    return C.finish(C.condition(E));
  case FullExprUse::Value:
    return C.finish(C.initializer(E, T));
  case FullExprUse::Object:
    return C.finish(C.created(cast<InitListExpr>(E), T));
  case FullExprUse::Returned:
    return C.finish(C.returned(E, T));
  }
  llvm_unreachable("covered switch");
}

void Sema::checkStandalone(llvm::ArrayRef<Expr *> Args) {
  TypedChecker C(*this, typedBody());
  expandArgs(Args);
  C.standalone(Args);
  C.finish(nullptr);
}

hir::Expr *Sema::typedDefault(QualType T, llvm::SMLoc Loc) {
  return makeTyped<hir::Simple>(hir::Kind::Default, T, Loc);
}

//===----------------------------------------------------------------------===//
// Statements and variables
//===----------------------------------------------------------------------===//

hir::Block *Sema::typedBlock(llvm::ArrayRef<hir::Stmt *> Stmts, llvm::SMLoc Loc,
                             llvm::SMLoc End) {
  llvm::SmallVector<hir::Stmt *, 16> Kept;
  for (hir::Stmt *S : Stmts)
    if (S)
      Kept.push_back(S);
  hir::Body &B = typedBody();
  return B.make<hir::Block>(B.copy(llvm::ArrayRef<hir::Stmt *>(Kept)), Loc,
                            End);
}

hir::Declare *Sema::typedVariable(const VarDecl *V, hir::Expr *Init) {
  const VarInfo &Var = Body->var(V);
  auto *D = makeTyped<hir::Declare>(V, Var.Ty, V->getNameLoc());
  D->Init = Init;
  if (!Var.Ty->isReference())
    D->Constant = Var.Constant;
  if (V->isStaticLocal())
    D->Static = typedBody().staticLocal(V);
  // Without a first value it is zero, "T x{}", or "T x{args...}" where args
  // is empty.
  bool IsZero = !Var.Ty->isRecord() &&
                llvm::all_of(V->getInitArgs(), [](const Expr *Arg) {
                  return Arg->getKind() == Expr::K_PackExpansion;
                });
  return Init || D->Constant || Var.StaticInit || IsZero ? D : nullptr;
}

void Sema::nameTypedBindings(hir::Declare *D) {
  TypedChecker C(*this, typedBody());
  llvm::SmallVector<hir::Declare *, 4> Names;
  for (const VarDecl *Name : D->V->getBindings()) {
    const BindingInfo *Bound = Body->var(Name).Binding;
    if (Name->isStaticLocal() || !Bound)
      continue;
    auto *N = makeTyped<hir::Declare>(Name, Bound->Ty, Name->getNameLoc());
    N->Init = C.bound(*Bound, D->Loc);
    Names.push_back(N);
  }
  D->Names = typedBody().copy(llvm::ArrayRef<hir::Declare *>(Names));
}

void Sema::describeStatic(const VarDecl *V) {
  const VarInfo &Var = Body->var(V);
  *typedBody().staticLocal(V) = {
      V, CurFunction, Var.Ty, Var.StaticObject, Var.StaticInit, Var.BoundPath};
}

//===----------------------------------------------------------------------===//
// Default code
//===----------------------------------------------------------------------===//

void Sema::setDefaultObject(const RecordDecl *R, const ConstValue *V) {
  typedBody().setDefaultObject(R, V);
}

hir::Expr *Sema::buildTypedDefault(const Decl *D, Expr *E, QualType T) {
  TypedChecker C(*this, typedBody());
  hir::Expr *H = C.finish(C.initialize(C.check(E), T,
                                       llvm::isa<ParamDecl>(D)
                                           ? ConversionSite::Argument
                                           : ConversionSite::Initialization));
  if (H)
    typedBody().setDefault(D, H);
  return H;
}
