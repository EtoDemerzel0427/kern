// What running an expression takes, found on its typed tree: the functions
// it calls, by name or on its own account (copies, destructors, default
// values), which are then compiled; and the immediate invocations in it
// (spec §10), which are computed here and replaced by their values.
//
// Only code of the program is looked at. What is never evaluated, as the
// operand of a decltype, uses nothing.

#include "sema/Sema.h"

#include "ast/ASTContext.h"
#include "hir/Hir.h"

using namespace kern;
using hir::Category;
using llvm::cast;
using llvm::dyn_cast;
using llvm::isa;

/// Finds what one expression uses, its parts before itself.
class Sema::UseFinder {
public:
  explicit UseFinder(Sema &S) : S(S) {}
  void visit(hir::Expr *&E);

private:
  void call(const FunctionDecl *F, size_t NumArgs, llvm::SMLoc Site);
  void immediate(hir::Expr *&E, const FunctionDecl *F, bool Implied,
                 size_t Before);
  void compute(hir::Expr *&E, const FunctionDecl *F, const std::string &What,
               size_t Before);
  void copy(hir::Expr *&E, size_t Before);
  void list(hir::List *E);
  void leftOut(hir::Aggregate *A, hir::Expr *&E);
  void attempt(const TryInfo &Calls);

  Sema &S;
};

void Sema::findUses(hir::Expr *&E) {
  if (Unevaluated)
    return;
  llvm::SaveAndRestore<llvm::SMLoc> Keep(UseLoc);
  UseFinder(*this).visit(E);
}

void Sema::UseFinder::visit(hir::Expr *&E) {
  // What is pending from here on is part of E.
  size_t Before = S.PendingImmediates.size();
  hir::forEachPart(E, [&](hir::Expr *&Part) { visit(Part); });

  S.UseLoc = E->Loc;
  // An object that is made is destroyed in the end, wherever it ends up.
  if (!E->isPlace())
    S.markDestroyUsed(E->Ty);

  switch (E->K) {
  case hir::Kind::Function: {
    const FunctionDecl *F = cast<hir::Function>(E)->F;
    S.markUsed(F);
    S.warnDeprecated(F, E->Loc);
    // An error at the end, unless a call computed while compiling has it
    // as an argument, or the function it is in becomes immediate.
    if (S.isComputedHere(F))
      S.PendingImmediates.push_back({E->Loc, E->range(), F, {}});
    return;
  }
  case hir::Kind::Call: {
    auto *C = cast<hir::Call>(E);
    call(C->F, C->Args.size(), C->Site.isValid() ? C->Site : C->Loc);
    return immediate(E, C->F, C->Implied, Before);
  }
  case hir::Kind::Construct: {
    auto *C = cast<hir::Construct>(E);
    call(C->Ctor, C->Args.size(), C->Loc);
    return immediate(E, C->Ctor, C->Implied, Before);
  }
  case hir::Kind::List:
    list(cast<hir::List>(E));
    return immediate(E, cast<hir::List>(E)->Ctor, /*Implied=*/false, Before);
  case hir::Kind::Copy:
    return copy(E, Before);
  case hir::Kind::AssignClass: {
    auto *A = cast<hir::AssignClass>(E);
    return S.markAssignUsed(A->Ty->getRecordDecl(), A->IsMove);
  }
  case hir::Kind::Aggregate:
    return leftOut(cast<hir::Aggregate>(E), E);
  case hir::Kind::Array: {
    auto *A = cast<hir::Aggregate>(E);
    const FieldDecl *Elements = A->Ty->getRecordDecl()->getArrayStorage();
    const RecordDecl *Element = RecordDecl::classOf(Elements);
    if (Element && A->Members.size() < Elements->getType()->getArraySize())
      S.markDefaultInitUsed(Element, A->End, /*FromList=*/true);
    return;
  }
  case hir::Kind::Default:
    // The elements of "lanes_" are numbers, which nothing has to make.
    return E->Ty->isRecord()
               ? S.markDefaultInitUsed(E->Ty->getRecordDecl(), E->Loc)
               : void();
  case hir::Kind::Try:
    return attempt(*cast<hir::Try>(E)->Calls);
  case hir::Kind::Builtin: {
    auto *B = cast<hir::Builtin>(E);
    if (B->Fn == BuiltinFn::DestroyAt)
      S.markDestroyUsed(B->Object);
    // The program cannot tell which objects exist; only the compiler knows,
    // so C++26 makes is_within_lifetime consteval. A source location is for
    // where the code that runs while compiling is used.
    if ((B->Fn == BuiltinFn::IsWithinLifetime ||
         B->Fn == BuiltinFn::SourceLocation) &&
        S.isComputedHere(nullptr))
      compute(E, nullptr,
              "this call of '" + std::string(getBuiltinName(B->Fn)) +
                  "', which is consteval,",
              Before);
    return;
  }
  default:
    return;
  }
}

/// F is called with NumArgs arguments; the rest are its default ones.
void Sema::UseFinder::call(const FunctionDecl *F, size_t NumArgs,
                           llvm::SMLoc Site) {
  S.useDefaultArgs(F, NumArgs, Site);
  S.UseLoc = Site;
  S.markUsed(F);
  S.warnDeprecated(F, Site);
}

/// E calls F: an immediate invocation, if F is an immediate function.
void Sema::UseFinder::immediate(hir::Expr *&E, const FunctionDecl *F,
                                bool Implied, size_t Before) {
  if (F && S.isComputedHere(F))
    compute(E, F,
            (Implied ? "this conversion by " : "this call of ") +
                S.describeImmediate(F),
            Before);
}

void Sema::UseFinder::compute(hir::Expr *&E, const FunctionDecl *F,
                              const std::string &What, size_t Before) {
  // Its value is computed with its parts, or not at all.
  S.PendingImmediates.erase(S.PendingImmediates.begin() + Before,
                            S.PendingImmediates.end());
  S.computeImmediate(E, F, What);
}

void Sema::UseFinder::copy(hir::Expr *&E, size_t Before) {
  auto *C = cast<hir::Copy>(E);
  const RecordDecl *R = C->Ty->getRecordDecl();
  const FunctionDecl *Ctor = S.copyOrMoveConstructor(
      R, C->IsMove ? InitSource::Move : InitSource::Copy);
  // By a consteval constructor: the copy is computed here, and not one of
  // those the program makes.
  bool Computed = false;
  if (Ctor && !Ctor->isDefaulted()) {
    if (S.isComputedHere(Ctor)) {
      compute(E, Ctor, "this copy by " + S.describeImmediate(Ctor), Before);
      Computed = true;
    } else if (S.DeferImmediates && S.isImmediateFunction(Ctor)) {
      Computed = true;
    }
  }
  S.markCopyOrMoveUsed(R, C->IsMove, Computed);
}

void Sema::UseFinder::list(hir::List *E) {
  S.markDestroyUsed(E->ElemTy);
  if (E->Ctor)
    call(E->Ctor, 1, E->Loc);
}

/// The members "T{...}" says nothing about get their default values.
void Sema::UseFinder::leftOut(hir::Aggregate *A, hir::Expr *&E) {
  const RecordDecl *R = A->Ty->getRecordDecl();
  if (R->isClosure())
    return;
  size_t Before = S.PendingImmediates.size();
  llvm::ArrayRef<FieldDecl *> Fields = R->getFields();
  auto IsGiven = [&](size_t I) {
    return I < A->Members.size() && A->Members[I];
  };
  // A union holds one member: the one that is given, or the one with a
  // default value, or else the first.
  bool HoldsGiven = R->isUnion() && !A->Members.empty();
  if (!HoldsGiven) {
    llvm::SmallVector<bool, 8> Given(Fields.size(), false);
    for (size_t I = 0; I != Fields.size(); ++I)
      Given[I] = IsGiven(I);
    S.useMemberDefaults(R, A->End, /*Fresh=*/false, nullptr, Given);
    for (size_t I = 0; I != Fields.size(); ++I) {
      if (R->isUnion() && (I != 0 || R->getDefaultUnionMember()))
        break;
      if (const RecordDecl *M = RecordDecl::classOf(Fields[I]);
          M && !Given[I] && !Fields[I]->getDefaultInit())
        S.markDefaultInitUsed(M, A->End, /*FromList=*/true);
    }
  }
  // What those cannot compute on their own makes the whole initialization
  // an immediate invocation ([expr.const]/15).
  S.computeWholeObject(R, &E, Before, A->End);
}

/// "try e" asks e whether it has a value, and returns another if not.
void Sema::UseFinder::attempt(const TryInfo &Calls) {
  for (const FunctionDecl *F : {Calls.HasValue, Calls.Deref, Calls.Error,
                                Calls.MakeUnexpected, Calls.FromUnexpected})
    S.markUsed(F);
  if (Calls.UnexpectedTy)
    S.markDestroyUsed(Calls.UnexpectedTy);
  else
    S.markDefaultInitUsed(Calls.ResultTy->getRecordDecl());
}
