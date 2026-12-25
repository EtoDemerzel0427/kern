// Objects used when they are not alive, as far as the typed tree shows it:
// what a function returns that refers to something of its own, and members
// read before the object being made has them. (C++ accepts most of this and
// leaves it to warnings.)
//
// Only what is certain is an error: a pointer, or what a constructor keeps
// of its arguments, is not followed.

#include "sema/TypedChecker.h"

#include "ast/ASTContext.h"
#include "llvm/ADT/MapVector.h"

using namespace kern;
using hir::Category;
using llvm::cast;
using llvm::dyn_cast;
using llvm::isa;

//===----------------------------------------------------------------------===//
// Returned values
//===----------------------------------------------------------------------===//

namespace {

/// Whose object a place is a part of.
struct Owner {
  enum Kind { Elsewhere, Temporary, Variable } K = Elsewhere;
  const Decl *D = nullptr;
  /// The temporary.
  const hir::Expr *Made = nullptr;
};

} // namespace

/// The first owner of the object at Place that ends with the function, of
/// the one or two there can be.
static Owner findOwner(const hir::Expr *Place,
                       llvm::function_ref<bool(const Decl *)> IsInFrame) {
  while (true) {
    if (!Place->isPlace() || isa<hir::Temp>(Place))
      return {Owner::Temporary, nullptr, Place};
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
void TypedChecker::checkReturnedLambda(LambdaExpr *E) {
  const RecordDecl *Closure = S.checkLambda(E)->getRecordDecl();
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
  llvm::ArrayRef<Expr *> Args = E->getArgs();
  S.expandArgs(Args);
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
    const Expr *At = O.Made && O.Made->written() ? O.Made->written() : Args[I];
    S.error(At->getLoc(),
            "reference member '" + F->getName() +
                "' of the object returned is bound to " +
                (O.K == Owner::Temporary ? "a temporary value"
                                         : "'" + O.D->getName().str() + "'") +
                ", which is destroyed when the function returns",
            At->getRange());
  }
}

//===----------------------------------------------------------------------===//
// The object used before it is made
//===----------------------------------------------------------------------===//

namespace {

/// Finds the members of the object being made that an expression reads.
class EarlyReads {
public:
  EarlyReads(const RecordDecl *R, unsigned FirstUnmade)
      : R(R), FirstUnmade(FirstUnmade) {}
  /// Where each is read first, in the order they are.
  llvm::MapVector<const FieldDecl *, const hir::Expr *> Found;
  /// The member functions called on it.
  llvm::SmallVector<const hir::Call *, 2> Calls;

  /// Only: E is a place that something takes the address of or is bound to,
  /// which reads nothing.
  void visit(hir::Expr *E, bool Only) {
    if (auto *F = dyn_cast<hir::Field>(E); F && !Only && isMember(F)) {
      Found.insert({F->F, F});
      return;
    }
    if (auto *C = dyn_cast<hir::Call>(E); C && C->Object && C->F->isMethod()) {
      const hir::Expr *Object = C->Object;
      while (const auto *B = dyn_cast<hir::Base>(Object))
        Object = B->Object;
      if (isThis(Object))
        Calls.push_back(C);
    }
    hir::forEachPart(E, [&](hir::Expr *&Part) {
      visit(Part, isOnlyNamed(E, Part, Only));
    });
  }

private:
  static bool isThis(const hir::Expr *E) {
    const auto *Object = dyn_cast<hir::Deref>(E);
    return Object && isa<hir::This>(Object->Pointer);
  }
  bool isMember(const hir::Field *F) const {
    // Through the anonymous union that a member is in.
    if (F->F->getParent()->getUnionMember())
      return isMember(cast<hir::Field>(F->Object));
    return isThis(F->Object) && F->F->getParent() == R &&
           F->F->getIndex() >= FirstUnmade;
  }
  static bool isOnlyNamed(const hir::Expr *Whole, const hir::Expr *Part,
                          bool Only) {
    if (!Part->isPlace())
      return false;
    switch (Whole->K) {
    case hir::Kind::AddrOf:
      return true;
    // A part of what is only named.
    case hir::Kind::Field:
    case hir::Kind::Base:
      return Only;
    case hir::Kind::Cond:
      return Only && Part != cast<hir::Cond>(Whole)->If;
    // Bound to a reference parameter or member.
    case hir::Kind::Call:
      return Part != cast<hir::Call>(Whole)->Object;
    case hir::Kind::CallPointer:
    case hir::Kind::Construct:
    case hir::Kind::Aggregate:
    case hir::Kind::Cast:
      return true;
    default:
      return false;
    }
  }

  const RecordDecl *R;
  unsigned FirstUnmade;
};

} // namespace

void Sema::checkEarlyReads(hir::Expr *E, const RecordDecl *R,
                           const FieldDecl *Made) {
  if (!E)
    return;
  // A union has none of its members before it is given one; a base and the
  // constructor a delegating one hands the object to come before every
  // member.
  bool HasEarlier =
      Made && !R->isUnion() && Made->getOwner() == R && !Made->isBase();
  EarlyReads Reads(R, HasEarlier ? Made->getOutermost()->getIndex() : 0);
  Reads.visit(E, /*Only=*/E->isPlace());
  // [class.base.init]/16. A function of a base that is made already does no
  // harm.
  if (Made && Made->isBase())
    for (const hir::Call *C : Reads.Calls) {
      auto Holds = [&](const FieldDecl *F) {
        const RecordDecl *B = RecordDecl::classOf(F);
        return (F->isVirtualBase() || F->getIndex() < Made->getIndex()) && B &&
               (B == C->F->getParent() || B->derivesFrom(C->F->getParent()));
      };
      if (llvm::any_of(R->getBaseFields(), Holds))
        continue;
      error(C->Loc,
            "'" + C->F->getName() + "' is called on the object before its " +
                describeField(Made) +
                " is made; a function that needs no "
                "object can be 'static'",
            C->range());
      note(C->F->getNameLoc(), "'" + C->F->getName() + "' is declared here");
    }
  for (auto [F, At] : Reads.Found) {
    std::string Name = "'" + F->getName().str() + "'";
    std::string Why;
    if (F == Made)
      Why = Name + " is read in its own initializer, before it has a value";
    else if (!Made)
      Why = Name + " is read before it has a value: the constructor the "
                   "object is handed to has not made it yet";
    else if (Made->isBase())
      Why = Name + " is read before it has a value: the " +
            describeField(Made) + " is made first, before every member";
    else if (R->isUnion() || F->getOutermost() == Made->getOutermost())
      Why = Name + " is read, but the union does not hold it: it is being "
                   "given '" + Made->getName().str() + "'";
    else
      Why = Name + " is read before it has a value: members are made in the "
                   "order they are declared, and " + Name + " comes after '" +
            Made->getName().str() + "'";
    error(At->Loc, Why, At->range());
    if (F != Made)
      note(F->getLoc(), Name + " is declared here");
  }
}
