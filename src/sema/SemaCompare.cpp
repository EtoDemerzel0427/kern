// Comparisons that are "= default" (spec §5.6): "operator==" and
// "operator<=>" of a class that compare its bases and members one after the
// other.
//
// Whether there is such a function depends on the members, and is asked
// apart from its body (settleComparison): a constraint can ask it without
// the program using the function, and in a class made from a template "no"
// is an answer and no mistake.

#include "sema/TypedChecker.h"

#include "ast/ASTContext.h"
#include "basic/Diagnostic.h"
#include "llvm/Support/SaveAndRestore.h"

using namespace kern;
using llvm::cast;

bool Sema::checkDefaultedComparison(FunctionDecl *F) {
  const RecordDecl *R = F->getParent();
  std::string Op = F->getName().str(), Name = R->getName().str();
  auto Fail = [&](const llvm::Twine &Msg) {
    // Said of the "operator<=>" it comes with.
    if (!F->isImpliedComparison())
      error(F->getNameLoc(), Msg);
    F->setReturnType({});
    return false;
  };
  // Two objects of the class: both constant references, or both values.
  unsigned References = 0, Values = 0;
  if (F->isMethod() && F->isConst() &&
      F->getRefQualifier() != FunctionDecl::RefQualifier::RValue)
    ++References;
  for (const ParamDecl *P : F->getParams()) {
    QualType T = P->getType();
    if (T == Ctx.getReferenceType(R->getType().withConst()))
      ++References;
    else if (T.withoutConst() == R->getType())
      ++Values;
  }
  if (References != 2 && Values != 2) {
    std::string Ret = F->isDefaultedOrder() ? "auto " : "bool ";
    return Fail("a defaulted '" + Op +
                "' compares two constant objects of "
                "its class: '" +
                Ret + Op + "(const " + Name +
                "&) const = default;', or 'friend " + Ret + Op + "(const " +
                Name + "&, const " + Name + "&) = default;'");
  }
  if (F->hasPendingReturnType() &&
      (F->getReturnType() != Ctx.getBuiltinType(BuiltinTypeKind::Auto) ||
       !F->isDefaultedOrder()))
    return Fail(F->isDefaultedOrder()
                    ? "a defaulted 'operator<=>' returns 'auto', "
                      "'std::strong_ordering' or 'std::partial_ordering'"
                    : "a defaulted 'operator==' returns 'bool'");
  return true;
}

void Sema::settleComparison(const FunctionDecl *CF) {
  auto *F = const_cast<FunctionDecl *>(CF);
  if (!F->isDefaultedComparison() || !F->getReturnType())
    return;
  const RecordDecl *R = F->getParent();
  // Whoever asks depends on what the answer was found from.
  noteRun(F);
  if (F->isKnown(Property::Comparison) || F->isAsked(Property::Comparison))
    return;
  auto WorkOut = [&] {
    ask(F, Property::Comparison, [&] { workOutComparison(F); });
  };
  if (R->getLocal() || R->isInstantiated() || !F->getBodyFile())
    return whereWritten(R, WorkOut);
  ContextSwitch Switch(*this);
  CurModule = const_cast<ModuleDecl *>(R->getModule());
  CurFile = F->getBodyFile();
  CurRecord = R;
  InstantiationDepth = Switch.outer().InstantiationDepth;
  // As for the body of a constexpr function (checkFunctionBody).
  if (Deps) {
    UseSet &Uses = Deps->bodyOf(F);
    const RecordDecl *Outer = R;
    while (Outer->getParentClass())
      Outer = Outer->getParentClass();
    Uses.Also = Outer->getModule() ? &Deps->of(Outer->getModule()) : nullptr;
    CurUses = &Uses;
  }
  WorkOut();
}

void Sema::workOutComparison(FunctionDecl *F) {
  completeClass(F->getParent());
  PieceSwitch Own(*this);
  CodeRecord Record(F->getNumLocals());
  Body = &Record;
  CurFunction = F;
  UseLoc = F->getNameLoc();
  // Only a question: nothing is used yet.
  llvm::SaveAndRestore<bool> Asked(Unevaluated, true);
  TypedChecker C(*this, Record.typed());
  llvm::SmallVector<hir::Expr *, 8> Steps;
  std::string Why = C.compareParts(F, Steps);
  if (!Why.empty() && AskedWhileCompared == F && F->hasPendingReturnType())
    Why = "comparing its " +
          describeField(F->getParent()->getFields()[Steps.size()]) +
          " needs its return type, and 'auto' takes that from the members; "
          "write 'std::strong_ordering'";
  if (Why.empty() && F->isDefaultedOrder()) {
    QualType Partial;
    for (const hir::Expr *Step : Steps)
      if (Step->Ty->getEnumDecl()->getName() == "partial_ordering")
        Partial = Step->Ty.withoutConst();
    if (F->hasPendingReturnType()) {
      QualType T = Partial ? Partial
                   : Steps.empty()
                       ? orderingType(F->getNameLoc(), /*Partial=*/false)
                       : Steps[0]->Ty.withoutConst();
      F->setReturnType(T);
    } else if (Partial && F->getReturnType() != Partial) {
      size_t I = llvm::find_if(Steps,
                               [&](const hir::Expr *Step) {
                                 return Step->Ty.withoutConst() == Partial;
                               }) -
                 Steps.begin();
      Why = "its " + describeField(F->getParent()->getFields()[I]) +
            " compares as '" + toString(Partial) +
            "', which does not become '" + toString(F->getReturnType()) +
            "'; return 'auto'";
    }
  }
  if (Why.empty())
    return;
  F->setDeleted();
  WhyDeleted[F] = std::move(Why);
}

bool Sema::hasComparison(FunctionDecl *F) {
  settleComparison(F);
  if (!F->isDeleted())
    return F->getReturnType() && !F->hasPendingReturnType();
  // In a class made from a template it stands for what the arguments allow.
  // Anywhere else it was asked for and cannot be, which is a mistake.
  const RecordDecl *R = F->getParent();
  if (!R->isTemplated() && !F->isImpliedComparison())
    error(F->getNameLoc(), "'" + F->getName() + "' of '" + R->getName() +
                               "' cannot be '= default' because " +
                               WhyDeleted.lookup(F));
  return false;
}

std::string
TypedChecker::compareParts(const FunctionDecl *F,
                           llvm::SmallVectorImpl<hir::Expr *> &Out) {
  const RecordDecl *R = F->getParent();
  BinaryOp Op = F->isDefaultedOrder() ? BinaryOp::Spaceship : BinaryOp::Equal;
  if (R->isUnion())
    return "a union does not know which member it holds";
  llvm::SMLoc Loc = F->getNameLoc();
  // Stands for what nobody wrote.
  Expr *Object = Ctx.create<ThisExpr>(llvm::SMRange(Loc, Loc));
  auto *Site =
      Ctx.create<BinaryExpr>(Op, Object, Object, Loc, llvm::SMRange(Loc, Loc));
  auto Whole = [&](size_t I) {
    if (F->isMethod() && I-- == 0)
      return thisObject(Object);
    const ParamDecl *P = F->getParams()[I];
    return variable(P, P->getType().getNonReferenceType(), Loc);
  };
  for (const FieldDecl *Field : R->getFields()) {
    std::string Named = "its " + S.describeField(Field);
    if (Field->getAnonymousUnion())
      return "it has a union without a name, which does not know which member "
             "it holds";
    if (!Field->getType())
      return Named + " has an error";
    if (Field->getType()->isReference())
      return Named + " is a reference: whether to compare it or what it "
                     "refers to is for you to say";
    auto PartOf = [&](size_t I) {
      return typed(Field->isBase()
                       ? toBase(Whole(I), RecordDecl::classOf(Field))
                       : field(Whole(I), Field, Loc),
                   Object);
    };
    Sema::DiagTrap Quiet;
    hir::Expr *Step;
    {
      llvm::SaveAndRestore<Sema::DiagTrap *> Trapped(S.Trap, &Quiet);
      Operands Args{PartOf(0), PartOf(1)};
      QualType T = Args[0].type();
      Step =
          value(S.usesOperatorFunction(Op, T, T)
                    ? callOperator(getSpelling(Op), Args, Site).E
                    : arithmetic(Op, value(Args[0].E), value(Args[1].E), Site));
    }
    if (!Step || Quiet.Errors)
      return Named +
             " cannot be compared: " + (Quiet.Errors ? Quiet.First : Why);
    Out.push_back(Step);
  }
  return "";
}

hir::Stmt *Sema::checkCompare(CompareStmt *S) {
  llvm::SMLoc Loc = S->getLoc();
  TypedChecker C(*this, typedBody());
  llvm::SmallVector<hir::Expr *, 8> Steps;
  // It has been asked whether that works (hasComparison).
  if (!C.compareParts(CurFunction, Steps).empty()) {
    markBroken();
    return nullptr;
  }
  QualType T = CurFunction->getReturnType(), Bool = Ctx.getBoolType();
  bool IsOrder = CurFunction->isDefaultedOrder();
  auto Return = [&](hir::Expr *E) { return makeTyped<hir::Return>(E, Loc); };
  auto Number = [&](unsigned N) { return makeTyped<hir::Int>(N, T, Loc); };
  llvm::SmallVector<hir::Stmt *, 16> Code;
  // "if (!(a.x == b.x)) return false;", or "auto c = a.x <=> b.x; if (c !=
  // equal) return c;". Each step is a full expression, whose temporaries
  // are gone before the next one.
  for (size_t I = 0; I != Steps.size(); ++I) {
    hir::Expr *Step = Steps[I];
    if (Step->Ty.withoutConst() != T)
      Step = makeTyped<hir::Convert>(Step, T, Loc);
    Step = C.finish(Step);
    if (I + 1 == Steps.size()) {
      Code.push_back(Return(Step));
      break;
    }
    hir::Expr *Differ, *Answer;
    if (IsOrder) {
      auto *V = Ctx.create<VarDecl>(
          nullptr, "", Loc, VarDecl::InitStyle::Copy, llvm::ArrayRef<Expr *>(),
          /*IsConstexpr=*/false, 0, llvm::SMRange(Loc, Loc));
      auto *D = makeTyped<hir::Declare>(V, T, Loc);
      D->Init = Step;
      Code.push_back(D);
      auto Result = [&] {
        return makeTyped<hir::Read>(makeTyped<hir::Local>(V, T, T, Loc), Loc);
      };
      Differ = makeTyped<hir::Binary>(BinaryOp::NotEqual, Result(), Number(0),
                                      Bool, Loc);
      Answer = Result();
    } else {
      Differ = makeTyped<hir::Unary>(UnaryOp::LogicalNot, Step, Bool, Loc);
      Answer = Number(false);
    }
    Code.push_back(makeTyped<hir::If>(hir::If::Condition, Differ,
                                      Return(Answer), nullptr, Loc));
  }
  if (Steps.empty())
    Code.push_back(Return(Number(!IsOrder)));
  return typedBlock(Code, Loc);
}
