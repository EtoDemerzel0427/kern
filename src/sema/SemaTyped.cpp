// Where the typed tree (hir/Hir.h) is put together while the old checker
// still runs: it says what each full expression is for, and the new checker
// (TypedChecker.h) what it means.

#include "sema/TypedChecker.h"

#include "ast/ASTContext.h"
#include "basic/Diagnostic.h"

using namespace kern;
using llvm::cast;
using llvm::dyn_cast;

void Sema::beginStatement() {
  ErrorsBefore = realErrors();
  RecordBefore = Diags.Record.size();
}

hir::Body &Sema::typedBody() {
  BodyInfo *Whole = Body->whole();
  if (!Whole->Typed)
    Whole->Typed = std::make_shared<hir::Body>();
  return *Whole->Typed;
}

//===----------------------------------------------------------------------===//
// Expressions
//===----------------------------------------------------------------------===//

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
      W.New.push_back({D.Loc, Text(D.TheKind == HeldDiag::Error ? Kind::DK_Error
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

hir::Expr *Sema::buildTyped(Expr *E, FullExprUse Use, QualType T) {
  // An expression with an error: is there one for the new checker too?
  bool Wrong = !Trap && realErrors() > ErrorsBefore;
  if (Wrong) {
    typedBody().Missing = "an error";
  }
  TypedChecker C(*this, typedBody());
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
    case FullExprUse::Discarded:
      H = C.discarded(E);
      break;
    case FullExprUse::Condition:
      H = C.condition(E);
      break;
    case FullExprUse::Value:
      H = C.initializer(E, T);
      break;
    case FullExprUse::Object:
      H = C.created(cast<InitListExpr>(E), T);
      break;
    case FullExprUse::Returned:
      H = C.returned(E, T);
      break;
    }
  }
  if (Wrong) {
    compareErrors(E, Said, H != nullptr, C.Why);
    for (hir::Expr *Part : C.Parts)
      findUses(Part);
    return nullptr;
  }
  H = recordTyped(E, H, Quiet.Errors ? "sema: " + Quiet.First : C.Why);
  if (H)
    findUses(H);
  return H;
}

/// H is what E means; Why, if it was not found out.
hir::Expr *Sema::recordTyped(const Expr *E, hir::Expr *H, std::string Why) {
  ++hir::Stats.Roots;
  if (H && !llvm::StringRef(Why).starts_with("sema: ")) {
    ++hir::Stats.Covered;
    return H;
  }
  if (Why.empty())
    Why = "?";
  if (!Diags.hasErrors() && !Trap) {
    hir::Stats.Failures.push_back({E->getLoc(), Why});
    error(E->getLoc(), "this is a bug of the compiler: " + Why, E->getRange());
  }
  typedBody().Missing = Why;
  return nullptr;
}

hir::Expr *Sema::typedDefault(QualType T) {
  return makeTyped<hir::Simple>(hir::Kind::Default, T,
                                T->getRecordDecl()->getNameLoc());
}

hir::Expr *Sema::buildTypedConstant(const Expr *E, QualType T) {
  TypedChecker C(*this, typedBody());
  DiagTrap Quiet;
  hir::Expr *H;
  {
    llvm::SaveAndRestore<DiagTrap *> In(Trap, &Quiet);
    llvm::SaveAndRestore<std::vector<HeldDiag> *> Kept(Held, nullptr);
    const UserConversion *Through = Body->userConversionOf(E);
    H = C.constant(const_cast<Expr *>(E), T, Through ? Through->Fn : nullptr);
  }
  H = recordTyped(E, H,
                  Quiet.Errors ? "sema: constant: " + Quiet.First
                  : H          ? ""
                               : "constant: " + C.Why);
  if (H)
    findUses(H);
  return H;
}

//===----------------------------------------------------------------------===//
// Statements and variables
//===----------------------------------------------------------------------===//

hir::Block *Sema::typedBlock(llvm::ArrayRef<hir::Stmt *> Stmts,
                             llvm::SMLoc Loc) {
  llvm::SmallVector<hir::Stmt *, 16> Kept;
  for (hir::Stmt *S : Stmts)
    if (S)
      Kept.push_back(S);
  hir::Body &B = typedBody();
  return B.make<hir::Block>(B.copy(llvm::ArrayRef<hir::Stmt *>(Kept)), Loc);
}

hir::Declare *Sema::typedVariable(const VarDecl *V, hir::Expr *Init) {
  const VarInfo &Var = Body->var(V);
  auto *D = makeTyped<hir::Declare>(V, Var.Ty, V->getNameLoc());
  D->Init = Init;
  if (!Var.Ty->isReference())
    D->Constant = Var.Constant;
  if (V->isStaticLocal())
    D->Static = typedBody().staticLocal(V);
  // Without a first value it is zero, "T x{}".
  bool IsZero = !Var.Init && V->getInitArgs().empty();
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
  Body->setDefaultValue(R, V);
  typedBody().setDefaultObject(R, V);
}

hir::Expr *Sema::buildTypedDefault(const Decl *D, Expr *E, QualType T) {
  hir::Expr *H = buildTyped(E, FullExprUse::Value, T);
  if (H)
    typedBody().setDefault(D, H);
  return H;
}
