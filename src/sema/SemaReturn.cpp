// "return v;" (spec §5.4). A local variable that is what the function
// returns, whichever way control goes, is made where the result is built, so
// nothing is copied or moved, and its class need not be able to. Which
// variables are is known at the end of the body: a return further down can
// give something else.

#include "sema/TypedChecker.h"

#include "llvm/ADT/DenseSet.h"
#include "llvm/ADT/SmallVector.h"

using namespace kern;
using llvm::cast;
using llvm::dyn_cast;
using llvm::isa;

namespace {

/// Finds the variables that are the result of a function: every return in
/// the scope of one, after its declaration, returns it. A "try" is a
/// return of something else.
class ResultVariables {
public:
  explicit ResultVariables(bool HasTry) : HasTry(HasTry) {}
  llvm::SmallVector<hir::Declare *, 2> Found;

  void visit(hir::Stmt *S) {
    if (!S)
      return;
    switch (S->K) {
    case hir::StmtKind::Block:
      return block(cast<hir::Block>(S));
    case hir::StmtKind::Declare: {
      auto *D = cast<hir::Declare>(S);
      visit(D->Init);
      for (hir::Declare *Name : D->Names)
        visit(Name->Init);
      return;
    }
    case hir::StmtKind::Evaluate:
      return visit(cast<hir::Evaluate>(S)->E);
    case hir::StmtKind::If: {
      auto *I = cast<hir::If>(S);
      visit(I->Cond);
      visit(I->Then);
      return visit(I->Else);
    }
    case hir::StmtKind::Switch: {
      auto *W = cast<hir::Switch>(S);
      visit(W->Value);
      for (const hir::Switch::Section &Part : W->Sections)
        visit(Part.Body);
      return;
    }
    case hir::StmtKind::Loop: {
      auto *L = cast<hir::Loop>(S);
      visit(L->Cond);
      visit(L->Body);
      return visit(L->Next);
    }
    case hir::StmtKind::Return: {
      auto *R = cast<hir::Return>(S);
      visit(R->Value);
      Returned.push_back(R->Result);
      return;
    }
    case hir::StmtKind::Break:
    case hir::StmtKind::Continue:
      return;
    }
  }

private:
  void block(hir::Block *B) {
    // The variables that may be the result, each with the number of returns
    // before its scope.
    llvm::SmallVector<std::pair<hir::Declare *, size_t>, 4> Open;
    for (hir::Stmt *S : B->Stmts) {
      visit(S);
      if (auto *D = dyn_cast<hir::Declare>(S); D && !D->Static && !D->Constant)
        Open.push_back({D, Returned.size()});
    }
    for (auto [D, Before] : Open) {
      auto Here = llvm::ArrayRef(Returned).drop_front(Before);
      if (!Here.empty() &&
          llvm::all_of(Here, [&](const VarDecl *V) { return V == D->V; }))
        Found.push_back(D);
    }
  }

  void visit(hir::Expr *E) {
    if (!E || !HasTry)
      return;
    if (isa<hir::Try>(E))
      Returned.push_back(nullptr);
    hir::forEachPart(E, [&](hir::Expr *&Part) { visit(Part); });
  }

  bool HasTry;
  /// What each return so far returns, if it is a variable.
  llvm::SmallVector<const VarDecl *, 8> Returned;
};

} // namespace

const VarDecl *Sema::returnedVariable(const Operand &O, QualType T) {
  const auto *L = O.K == Operand::Typed ? dyn_cast<hir::Local>(O.E) : nullptr;
  const auto *V = L ? dyn_cast<VarDecl>(L->D) : nullptr;
  if (!V || !T->isRecord() || !isa<DeclRefExpr>(withoutParens(O.Syntax)) ||
      V->isStaticLocal() || V->isConstexpr() || V->getBoundTo() ||
      varType(V).withoutConst() != T.withoutConst())
    return nullptr;
  return V;
}

void Sema::settleReturns() {
  std::vector<CodeRecord::LocalReturn> Returns = std::move(Body->Returns);
  if (Returns.empty())
    return;
  hir::Body &Out = typedBody();
  ResultVariables Results(Body->HasTry);
  Results.visit(Out.Code);
  llvm::SmallPtrSet<const VarDecl *, 2> Made;
  for (hir::Declare *D : Results.Found) {
    D->IsResult = true;
    Made.insert(D->V);
    Out.HasResultVariable = true;
  }
  for (const CodeRecord::LocalReturn &R : Returns) {
    if (Made.contains(R.Typed->Result))
      continue;
    // Moved, or copied if it is const.
    R.Typed->Result = nullptr;
    TypedChecker C(*this, Out);
    R.Typed->Value =
        C.finish(C.returned(R.Value, CurFunction->getReturnType()));
  }
}
