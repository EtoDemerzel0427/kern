// What a function returns must not refer to what ends with the function: a
// temporary, or a variable or parameter of its own. (C++ accepts most of
// this and hands the caller a dangling reference.)
//
// Only what is certain is an error: a pointer, or what a constructor keeps
// of its arguments, is not followed.

#include "sema/TypedChecker.h"

#include "ast/ASTContext.h"

using namespace kern;
using hir::Category;
using llvm::cast;
using llvm::dyn_cast;
using llvm::isa;

namespace {

/// Whose object a place is a part of.
struct Owner {
  enum Kind { Elsewhere, Temporary, Variable } K = Elsewhere;
  const Decl *D = nullptr;
};

} // namespace

/// The first owner of the object at Place that ends with the function, of
/// the one or two there can be.
static Owner findOwner(const hir::Expr *Place,
                       llvm::function_ref<bool(const Decl *)> IsInFrame) {
  while (true) {
    if (!Place->isPlace() || isa<hir::Temp>(Place))
      return {Owner::Temporary, nullptr};
    if (const auto *F = dyn_cast<hir::Field>(Place)) {
      if (F->F->getType() && F->F->getType()->isReference())
        return {}; // bound to something else
      Place = F->Object;
    } else if (const auto *B = dyn_cast<hir::Base>(Place)) {
      Place = B->Object;
    } else if (const auto *C = dyn_cast<hir::Cast>(Place)) {
      Place = C->From;
    } else if (const auto *C = dyn_cast<hir::Cond>(Place)) {
      Owner Then = findOwner(C->Then, IsInFrame);
      if (Then.K != Owner::Elsewhere)
        return Then;
      Place = C->Else;
    } else if (const auto *L = dyn_cast<hir::Local>(Place)) {
      return IsInFrame(L->D) ? Owner{Owner::Variable, L->D} : Owner{};
    } else {
      return {};
    }
  }
}

void TypedChecker::checkReturned(hir::Expr *H, Expr *Written, QualType T) {
  auto InFrame = [&](const Decl *D) { return S.isInFrame(D); };
  const std::string Ends =
      "destroyed when '" + S.CurFunction->getName().str() + "' returns";
  if (T->isReference()) {
    Owner O = findOwner(H, InFrame);
    if (O.K == Owner::Elsewhere)
      return;
    S.error(Written->getLoc(),
            O.K == Owner::Temporary
                ? "cannot return a reference to a temporary value; it is " +
                      Ends
                : "cannot return a reference to '" + O.D->getName().str() +
                      "'; it is " + Ends,
            Written->getRange());
    return;
  }
  Written = withoutParens(Written);
  if (auto *L = dyn_cast<LambdaExpr>(Written))
    checkReturnedLambda(L);
  else if (auto *L = dyn_cast<InitListExpr>(Written))
    checkReturnedMembers(H, L);
}

/// "return [&] { ... };": whatever calls the lambda reads a dead object (spec
/// §6), also where it is kept in a std::function.
void TypedChecker::checkReturnedLambda(const LambdaExpr *E) {
  const RecordDecl *Closure = closureOf(E)->getRecordDecl();
  for (const ClosureCapture &C : Closure->getClosure()->Captures) {
    // A reference refers to something else, which may live on.
    if (C.TheKind != ClosureCapture::Ref || !C.Source ||
        !S.isInFrame(C.Source))
      continue;
    S.error(C.Field->getNameLoc(),
            "the lambda refers to '" + C.Field->getName() +
                "', which is destroyed when the function returns, and is "
                "returned; capture it by copy",
            C.Field->getRange());
    return;
  }
}

/// "return View{text};" where a member of the View is a reference.
void TypedChecker::checkReturnedMembers(const hir::Expr *H, InitListExpr *E) {
  while (const auto *Made = dyn_cast<hir::Temp>(H))
    H = Made->Init;
  const auto *Object = dyn_cast<hir::Aggregate>(H);
  if (!Object || Object->K != hir::Kind::Aggregate ||
      Object->Ty->getRecordDecl()->isUnion())
    return;
  llvm::SmallVector<Expr *, 8> Slots;
  llvm::ArrayRef<Expr *> Args = S.Body->argsOf(E, E->getArgs());
  if (E->isDesignated()) {
    S.placeDesignated(E, Object->Ty, Slots);
    Args = Slots;
  }
  const RecordDecl *R = Object->Ty->getRecordDecl();
  for (size_t I = 0; I != std::min(Args.size(), Object->Members.size()); ++I) {
    const FieldDecl *F = R->getFields()[I];
    const hir::Expr *Member = Object->Members[I];
    if (!Args[I] || !Member)
      continue;
    if (!F->getType()->isReference()) {
      if (auto *Inner = dyn_cast<InitListExpr>(withoutParens(Args[I])))
        checkReturnedMembers(Member, Inner);
      continue;
    }
    Owner O = findOwner(Member, [&](const Decl *D) {
      return S.isInFrame(D);
    });
    if (O.K == Owner::Elsewhere)
      continue;
    S.error(Args[I]->getLoc(),
            "reference member '" + F->getName() +
                "' of the object returned is bound to " +
                (O.K == Owner::Temporary ? "a temporary value"
                                         : "'" + O.D->getName().str() + "'") +
                ", which is destroyed when the function returns",
            Args[I]->getRange());
  }
}
