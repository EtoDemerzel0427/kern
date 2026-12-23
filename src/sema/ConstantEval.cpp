// Computing the value of an expression while compiling, and the questions
// about types whose answers are such values (spec §8.4, §10).
#include "sema/Sema.h"
#include "ast/ASTContext.h"
#include "basic/Diagnostic.h"
#include "llvm/Support/SaveAndRestore.h"

using namespace kern;
using llvm::cast;
using llvm::dyn_cast;
using llvm::isa;

namespace {

/// Whether values of the type can be computed here.
bool isIntegral(QualType T) {
  return T && (T->isInteger() || T->isBool() || T->isChar() || T->isEnum());
}

/// Gives a value the width and signedness of a type. A bool is one bit;
/// everything turned into a bool is compared with zero.
llvm::APSInt toType(const llvm::APSInt &V, QualType T) {
  if (T->isBool())
    return llvm::APSInt(llvm::APInt(1, V.getBoolValue()), /*isUnsigned=*/true);
  llvm::APSInt Result = V.extOrTrunc(T->getIntegerWidth());
  Result.setIsUnsigned(!getRepresentation(T)->isSignedInteger());
  return Result;
}

llvm::APSInt fromBits(uint64_t Bits, QualType T) {
  return toType(llvm::APSInt(llvm::APInt(64, Bits), /*isUnsigned=*/true), T);
}

} // namespace

std::optional<llvm::APSInt> Sema::evaluate(const Expr *E) {
  std::optional<llvm::APSInt> V = evaluateUnconverted(E);
  QualType Converted = Body->get(E).Converted;
  if (V && Converted) {
    if (isIntegral(Converted))
      return toType(*V, Converted);
    V.reset();
  }
  if (!V && !NotConstant)
    NotConstant = E;
  return V;
}

std::optional<llvm::APSInt> Sema::evaluateUnconverted(const Expr *E) {
  QualType T = Body->get(E).Ty.withoutConst();
  if (!isIntegral(T))
    return std::nullopt;

  switch (E->getKind()) {
  case Expr::K_IntegerLiteral:
    return fromBits(Body->valueOf(cast<IntegerLiteral>(E)), T);
  case Expr::K_CharLiteral:
    return fromBits(Body->valueOf(cast<CharLiteral>(E)), T);
  case Expr::K_BoolLiteral:
    return fromBits(cast<BoolLiteral>(E)->getValue(), T);
  case Expr::K_TypeTrait:
    return fromBits(Body->valueOf(cast<TypeTraitExpr>(E)), T);
  case Expr::K_Requires:
    return fromBits(Body->isSatisfied(E), T);
  case Expr::K_Enumerator: {
    const Decl *D = Body->get(E).Target;
    // "Shape::N": a constant of a class, worked out where it is declared.
    if (const auto *V = llvm::dyn_cast_or_null<VarDecl>(D)) {
      // "Registry::count", a constinit variable: not a constant.
      if (!V->isConstexpr()) {
        NotConstant = E;
        return std::nullopt;
      }
      // A reference's value is the address of what it is bound to, which
      // only the interpreter follows.
      if (V->getType() && V->getType()->isReference())
        return std::nullopt;
      const ConstValue *Value = V->getValue();
      if (!Value) {
        ValueMissing = V;
        ValueMissingAt = E;
        return std::nullopt;
      }
      if (!isIntegral(T))
        return std::nullopt;
      return fromBits(Value->TheKind == ConstValue::Int ? Value->Int64 : 0, T);
    }
    if (const auto *N = llvm::dyn_cast_or_null<EnumeratorDecl>(D))
      return fromBits(N->getValue(), T);
    return std::nullopt;
  }
  case Expr::K_Paren:
    return evaluate(cast<ParenExpr>(E)->getInner());
  case Expr::K_PackElement: {
    // The pattern has a record of its own for this element.
    llvm::SaveAndRestore<BodyInfo *> In(Body,
                                        cast<PackElementExpr>(E)->getInfo());
    return evaluate(cast<PackElementExpr>(E)->getPattern());
  }
  case Expr::K_PackIndex:
    return evaluate(cast<PackIndexExpr>(E)->getPack());
  case Expr::K_SizeofPack:
    return fromBits(Body->get(E).Value, T);
  case Expr::K_Fold:
    // Written out as one expression, unless it is the comma.
    if (cast<FoldExpr>(E)->getOp() && Body->expansionOf(E).size() == 1)
      return evaluate(Body->expansionOf(E)[0]);
    return std::nullopt;

  case Expr::K_DeclRef: {
    if (const auto *C = llvm::dyn_cast_or_null<ConstantDecl>(
            Body->declOf(cast<DeclRefExpr>(E))))
      return fromBits(C->getValue(), T);
    if (const auto *N = llvm::dyn_cast_or_null<EnumeratorDecl>(
            Body->declOf(cast<DeclRefExpr>(E))))
      return fromBits(N->getValue(), T);
    if (llvm::isa_and_present<ConceptDecl>(Body->declOf(cast<DeclRefExpr>(E))))
      return fromBits(Body->isSatisfied(E), T);
    // A local constexpr variable: its initializer was checked, and found
    // to be a constant, before anything could name the variable.
    const auto *V = llvm::dyn_cast_or_null<VarDecl>(
        Body->declOf(cast<DeclRefExpr>(E)));
    // A constant at namespace scope: its value was worked out where it
    // is declared, in a module of its own perhaps.
    if (V && V->isGlobal()) {
      // A constinit variable is not a constant: it may have changed.
      if (!V->isConstexpr()) {
        NotConstant = E;
        return std::nullopt;
      }
      // A reference's value is the address of what it is bound to, which
      // only the interpreter follows.
      if (V->getType() && V->getType()->isReference())
        return std::nullopt;
      const ConstValue *Value = V->getValue();
      if (!Value) {
        ValueMissing = V;
        ValueMissingAt = E;
        return std::nullopt;
      }
      if (!isIntegral(T))
        return std::nullopt;
      return fromBits(Value->TheKind == ConstValue::Int ? Value->Int64 : 0, T);
    }
    if (!V || !V->isConstexpr() || V->getInitArgs().size() != 1)
      return std::nullopt;
    std::optional<llvm::APSInt> Init = evaluate(V->getInitArgs()[0]);
    if (!Init)
      return std::nullopt;
    return toType(*Init, T);
  }

  case Expr::K_Unary: {
    const auto *U = cast<UnaryExpr>(E);
    if (Body->operatorOf(E))
      return std::nullopt;
    std::optional<llvm::APSInt> V;
    switch (U->getOp()) {
    case UnaryOp::Plus:
    case UnaryOp::Minus:
    case UnaryOp::BitNot:
    case UnaryOp::LogicalNot:
      V = evaluate(U->getOperand());
      break;
    default:
      return std::nullopt;
    }
    if (!V)
      return std::nullopt;
    // Unsigned and signed alike wrap around (spec §4.2).
    if (U->getOp() == UnaryOp::Minus)
      return toType(-*V, T);
    if (U->getOp() == UnaryOp::BitNot)
      return toType(~*V, T);
    if (U->getOp() == UnaryOp::LogicalNot)
      return fromBits(!V->getBoolValue(), T);
    return toType(*V, T);
  }

  case Expr::K_Binary: {
    const auto *B = cast<BinaryExpr>(E);
    if (Body->operatorOf(E))
      return std::nullopt;
    BinaryOp Op = B->getOp();
    if (Op == BinaryOp::LogicalAnd || Op == BinaryOp::LogicalOr) {
      // The right side is only evaluated if the left side leaves the
      // answer open, so it may be something that has no value.
      std::optional<llvm::APSInt> L = evaluate(B->getLHS());
      if (!L)
        return std::nullopt;
      if (L->getBoolValue() == (Op == BinaryOp::LogicalOr))
        return fromBits(L->getBoolValue(), T);
      std::optional<llvm::APSInt> R = evaluate(B->getRHS());
      if (!R)
        return std::nullopt;
      return fromBits(R->getBoolValue(), T);
    }
    if (Op >= BinaryOp::Assign || Op == BinaryOp::Spaceship)
      return std::nullopt;

    std::optional<llvm::APSInt> L = evaluate(B->getLHS());
    std::optional<llvm::APSInt> R = L ? evaluate(B->getRHS()) : std::nullopt;
    if (!R)
      return std::nullopt;
    auto Fail = [&]() -> std::optional<llvm::APSInt> {
      NotConstant = E;
      return std::nullopt;
    };

    if (Op == BinaryOp::Shl || Op == BinaryOp::Shr) {
      // A shift by a negative amount, or by the width or more, stops the
      // program when it runs (spec §4.2). It has no value here either.
      if (R->isNegative() || R->uge(L->getBitWidth()))
        return Fail();
      unsigned Amount = static_cast<unsigned>(R->getZExtValue());
      return toType(Op == BinaryOp::Shl ? *L << Amount : *L >> Amount, T);
    }

    // The operands were converted to a common type when they were checked.
    if (L->getBitWidth() != R->getBitWidth() ||
        L->isUnsigned() != R->isUnsigned())
      return std::nullopt;
    switch (Op) {
    case BinaryOp::Mul:
      return toType(*L * *R, T);
    case BinaryOp::Add:
      return toType(*L + *R, T);
    case BinaryOp::Sub:
      return toType(*L - *R, T);
    case BinaryOp::Div:
    case BinaryOp::Rem:
      // Division by zero and INT_MIN / -1 stop the program (spec §4.2).
      if (R->isZero() ||
          (L->isSigned() && L->isMinSignedValue() && R->isAllOnes()))
        return Fail();
      return toType(Op == BinaryOp::Div ? *L / *R : *L % *R, T);
    case BinaryOp::BitAnd:
      return toType(*L & *R, T);
    case BinaryOp::BitXor:
      return toType(*L ^ *R, T);
    case BinaryOp::BitOr:
      return toType(*L | *R, T);
    case BinaryOp::Less:
      return fromBits(*L < *R, T);
    case BinaryOp::Greater:
      return fromBits(*L > *R, T);
    case BinaryOp::LessEqual:
      return fromBits(*L <= *R, T);
    case BinaryOp::GreaterEqual:
      return fromBits(*L >= *R, T);
    case BinaryOp::Equal:
      return fromBits(*L == *R, T);
    case BinaryOp::NotEqual:
      return fromBits(*L != *R, T);
    default:
      return std::nullopt;
    }
  }

  case Expr::K_Conditional: {
    const auto *C = cast<ConditionalExpr>(E);
    std::optional<llvm::APSInt> Cond = evaluate(C->getCond());
    if (!Cond)
      return std::nullopt;
    std::optional<llvm::APSInt> V =
        evaluate(Cond->getBoolValue() ? C->getThen() : C->getElse());
    if (!V)
      return std::nullopt;
    return toType(*V, T);
  }

  case Expr::K_Cast: {
    const auto *C = cast<CastExpr>(E);
    if (C->getCastKind() != CastKind::Functional &&
        C->getCastKind() != CastKind::Static)
      return std::nullopt;
    std::optional<llvm::APSInt> V = evaluate(C->getOperand());
    if (!V)
      return std::nullopt;
    return toType(*V, T);
  }

  case Expr::K_InitList: {
    // "Id{5}", and "Color(2)" where the name is not a built-in type: the
    // value, converted; "Id{}" is zero.
    llvm::ArrayRef<Expr *> Args =
        Body->argsOf(E, cast<InitListExpr>(E)->getArgs());
    if (Args.empty())
      return fromBits(0, T);
    std::optional<llvm::APSInt> V = evaluate(Args[0]);
    if (!V)
      return std::nullopt;
    return toType(*V, T);
  }

  default:
    return std::nullopt;
  }
}

bool Sema::namesReference(const Expr *E) const {
  // Only running follows a reference to what it is bound to.
  const auto *Ref = dyn_cast<DeclRefExpr>(E);
  const auto *V =
      Ref && Body ? llvm::dyn_cast_or_null<VarDecl>(Body->declOf(Ref)) : nullptr;
  return V && V->getType() && V->getType()->isReference();
}

const VarDecl *Sema::constinitNamedBy(const Expr *E) const {
  while (const auto *P = llvm::dyn_cast_or_null<ParenExpr>(E))
    E = P->getInner();
  if (!E || !Body)
    return nullptr;
  const Decl *D = nullptr;
  if (const auto *Ref = dyn_cast<DeclRefExpr>(E))
    D = Body->declOf(Ref);
  else if (llvm::isa<EnumeratorExpr>(E))
    D = Body->get(E).Target;
  const auto *V = llvm::dyn_cast_or_null<VarDecl>(D);
  return V && V->isConstinit() ? V : nullptr;
}

std::optional<llvm::APSInt> Sema::evaluateConstant(const Expr *E,
                                                   const llvm::Twine &What) {
  // Stay quiet about an expression that has an error of its own.
  const ExprInfo &Info = Body->get(E);
  if (!Info.Ty)
    return std::nullopt;
  NotConstant = nullptr;
  ValueMissing = nullptr;
  if (std::optional<llvm::APSInt> V = evaluate(E))
    return V;
  // Running it would not find the value either.
  if (const VarDecl *V = ValueMissing) {
    if (V->isAsked(Property::Value)) {
      llvm::SaveAndRestore<bool> Reporting(ReportingValue, true);
      reportCycle(V, Property::Value, ValueMissingAt->getLoc(),
                  ValueMissingAt->getRange());
    }
    return std::nullopt;
  }
  // What is not computed here, such as a call, is run (spec §10). Of the
  // type it has after its conversion: an object converted to an integer
  // by an 'implicit' conversion operator gives the integer.
  QualType T = Body->typeOf(E).withoutConst();
  const ConstValue *Value = runConstant(E, T, What);
  if (!Value)
    return std::nullopt;
  return fromBits(Value->TheKind == ConstValue::Int ? Value->Int64 : 0, T);
}

void Sema::reportNotConstant(const Expr *Culprit, const llvm::Twine &What) {
  llvm::SaveAndRestore<bool> Reporting(ReportingValue, true);
  if (const VarDecl *V = constinitNamedBy(Culprit)) {
    error(Culprit->getLoc(),
          What + " has to be a constant, and '" + V->getName() +
              "' is a 'constinit' variable, which the program can change",
          Culprit->getRange());
    note(V->getNameLoc(), "'" + V->getName() + "' is declared here");
    return;
  }
  // A parameter or a variable of the code around: read as the
  // interpreter says it (Interp::whyUnknown).
  const Decl *Named = nullptr;
  if (const auto *Ref = dyn_cast<DeclRefExpr>(Culprit))
    Named = Body->declOf(Ref);
  const auto *Var = llvm::dyn_cast_or_null<VarDecl>(Named);
  if (llvm::isa_and_present<ParamDecl>(Named) ||
      (Var && !Var->isConstexpr() && !Var->isGlobal() &&
       !Var->isStaticLocal())) {
    error(Culprit->getLoc(),
          What + " has to be a constant, and computing it reads '" +
              Named->getName() + "', " +
              (isa<ParamDecl>(Named)
                   ? "a parameter, which only exists when the function is "
                     "called"
                   : "a variable of the program, which only exists when it "
                     "runs"),
          Culprit->getRange());
    note(Named->getNameLoc(), "'" + Named->getName() + "' is declared here");
    return;
  }
  // Outside every function, in a default member initializer computed on
  // its own: the object's members, 'this', its member functions.
  auto NoObject = [&] {
    if (Held && !Held->empty())
      for (auto I = Held->rbegin(); I != Held->rend(); ++I)
        if (I->TheKind == HeldDiag::Error) {
          I->NoObject = true;
          break;
        }
  };
  if (llvm::isa_and_present<FieldDecl>(Named) && !CurFunction) {
    error(Culprit->getLoc(),
          What + " has to be a constant, and '" + Named->getName() +
              "' is a member of an object, and there is no object here",
          Culprit->getRange());
    NoObject();
    note(Named->getNameLoc(), "'" + Named->getName() + "' is declared here");
    return;
  }
  if (!CurFunction && isa<ThisExpr>(Culprit)) {
    error(Culprit->getLoc(),
          What + " has to be a constant, and it uses 'this', and there is no "
                 "object here",
          Culprit->getRange());
    NoObject();
    return;
  }
  if (const auto *Call = dyn_cast<CallExpr>(Culprit); Call && !CurFunction)
    if (const FunctionDecl *Callee = Body->calleeOf(Call);
        Callee && Callee->isMethod() && !Callee->isStatic()) {
      error(Culprit->getLoc(),
            What + " has to be a constant, and it calls '" +
                Callee->getName() + "', a member function, and there is no "
                "object here",
            Culprit->getRange());
      NoObject();
      return;
    }
  error(Culprit->getLoc(),
        What + " has to be a constant, and this cannot be computed while "
               "compiling",
        Culprit->getRange());
}

/// E, which has to be a constant, cannot be run: the program has errors.
/// Only what is certain is said, as the errors may be why there is no value.
void Sema::explainNotRun(const Expr *E, const llvm::Twine &What) {
  llvm::SaveAndRestore<bool> Reporting(ReportingValue, true);
  // The part to blame, as far as the evaluator here can tell.
  llvm::SaveAndRestore<const Expr *> Fresh(NotConstant, nullptr);
  if (isIntegral(Body->get(E).Ty.withoutConst()))
    evaluate(E);
  const Expr *Culprit = NotConstant ? NotConstant : E;
  const FunctionDecl *Callee = nullptr;
  if (const auto *Call = dyn_cast<CallExpr>(Culprit))
    Callee = Body->calleeOf(Call);
  if (Callee && !Callee->isConstexpr() &&
      !Callee->getCanonical()->isConstexpr() && !Callee->isInClosure()) {
    error(Culprit->getLoc(),
          What + " has to be a constant, and computing it calls '" +
              Callee->getName() + "', which is not constexpr",
          Culprit->getRange());
    note(Callee->getNameLoc(), "'" + Callee->getName() + "' is declared here");
  } else if (!RunConstant ||
             (isa<DeclRefExpr>(Culprit) && !namesReference(Culprit)) ||
             constinitNamedBy(Culprit)) {
    reportNotConstant(Culprit, What);
  }
}

const ConstValue *Sema::runConstant(const Expr *E, QualType T,
                                    const llvm::Twine &What, bool Quiet,
                                    bool Constinit, bool Cache,
                                    llvm::SMLoc At) {
  // Default constructions are not kept: one body has many.
  Cache &= E != nullptr;
  auto Key = std::make_pair(Body->serial(), E);
  if (const ConstValue *Known = Cache ? ConstantRuns.lookup(Key) : nullptr)
    return Known;
  // Running needs the KIR of a program without errors.
  if (!RunConstant || (E && Body->get(E).Unsound)) {
    // What a reference is bound to is an address: what can be said is about
    // values.
    if (E && !Quiet && !T->isReference())
      explainNotRun(E, What);
    return nullptr;
  }
  hir::Expr *Typed = E ? buildTypedConstant(E, T) : typedDefault(T);
  if (!Typed) // there is an error in it, which has been reported
    return nullptr;
  if (!E)
    Typed->Loc = At;
  llvm::SaveAndRestore<const VarDecl *> Result(
      ResultVariable, ValueOf.second == E ? ValueOf.first : nullptr);
  const ConstValue *V =
      runTree(Typed, T, What, {Constinit, /*Immediate=*/false, Quiet}, E);
  if (V && Cache)
    ConstantRuns[Key] = V;
  return V;
}

const ConstValue *Sema::runTree(const hir::Expr *E, QualType T,
                                const llvm::Twine &What, RunOptions Options,
                                const Expr *Written) {
  if (!Written)
    Written = E->Written;
  if (!RunConstant || (Written && Body->get(Written).Unsound)) {
    if (Written && !Options.Quiet && !T->isReference())
      explainNotRun(Written, What);
    return nullptr;
  }
  llvm::SMLoc At = Written ? Written->getLoc() : E->Loc;
  llvm::SMRange Range = Written ? Written->getRange() : llvm::SMRange();
  bool Destroy = !Options.Constinit && T->isRecord() &&
                 T->getRecordDecl()->needsDestruction();
  ConstantRun Run = RunConstant(E, T, typedBody(), CurFunction, Destroy);
  // The address of an immediate function is no permitted result of a
  // constant expression (C++ [expr.const]/13): the function has no code
  // in the program.
  if (const FunctionDecl *Fn = Options.Immediate
                                   ? nullptr
                                   : findImmediateAddress(Run.Value)) {
    if (!Options.Quiet)
      error(At,
            What + " has to be a constant, and its value is the address of '" +
                Fn->getName() + "', which is immediate: it has no code in "
                "the program",
            Range);
    return nullptr;
  }
  if (Run.Value || Options.Quiet)
    return Run.Value;
  if (Run.NotConstant) {
    reportNotConstant(Run.NotConstant, What);
    return nullptr;
  }
  llvm::SaveAndRestore<bool> Reporting(ReportingValue, true);
  error(At,
        What + " has to be a constant, and " +
            (Run.Destroying ? "destroying it while compiling " : "computing it ") +
            Run.Message,
        Range);
  // Where it stops, unless that is where the expression is.
  if (Run.Loc.isValid() && Run.Loc != At)
    note(Run.Loc, "the computation stops here");
  for (const auto &[Loc, Text] : Run.Notes)
    note(Loc, Text);
  return nullptr;
}

std::optional<std::pair<uint64_t, QualType>>
Sema::answerTrait(TypeTraitExpr *E) {
  llvm::SmallVector<QualType, 2> Types;
  for (const TypeRepr *Written : E->getTypes()) {
    DecltypeOfFunction = false;
    QualType T = resolveType(Written, /*AllowAuto=*/false,
                             E->getTrait() == TypeTrait::IsSame);
    if (!T)
      return std::nullopt;
    // "decltype(f)" is the function's type here, not the pointer it is
    // elsewhere.
    if (DecltypeOfFunction && isa<DecltypeTypeRepr>(Written) &&
        E->getTrait() == TypeTrait::IsSame && T->isFunctionPointer())
      T = T->getPointee();
    // "sizeof(f)": the function, not the pointer that is its value
    // ([expr.sizeof]/3).
    if (DecltypeOfFunction && isa<DecltypeTypeRepr>(Written) &&
        (E->getTrait() == TypeTrait::SizeOf ||
         E->getTrait() == TypeTrait::AlignOf)) {
      error(E->getLoc(),
            llvm::Twine("'") + getSpelling(E->getTrait()) +
                "' needs an object, and this is a function; '&' in front of "
                "it gives a pointer to it",
            E->getRange());
      return std::nullopt;
    }
    Types.push_back(T);
  }
  QualType T = Types[0];
  const RecordDecl *R = T->isRecord() ? T->getRecordDecl() : nullptr;
  bool IsObject = !T->isVoid() && !T->isReference();
  // The answer depends on the members.
  if (!requireComplete(T, E, getSpelling(E->getTrait())))
    return std::nullopt;

  uint64_t Value = 0;
  BuiltinTypeKind Result = BuiltinTypeKind::Bool;
  switch (E->getTrait()) {
  case TypeTrait::SizeOf:
  case TypeTrait::AlignOf: {
    // Of a reference: that of the type it refers to, as in C++.
    T = T.getNonReferenceType();
    if (T->isVoid()) {
      error(E->getLoc(),
            llvm::Twine("'") + getSpelling(E->getTrait()) +
                "' needs a type that objects can have, not 'void'",
            E->getRange());
      return std::nullopt;
    }
    // A class with an ill-formed member has been reported.
    if (!hasLayout(T))
      return std::nullopt;
    TypeLayout L = getLayout(T);
    Value = E->getTrait() == TypeTrait::SizeOf ? L.Size : L.Align;
    Result = BuiltinTypeKind::Size;
    break;
  }
  case TypeTrait::IsTriviallyCopyable:
    // Copying the bytes copies the object, and nothing has to be done
    // when it goes away.
    if (R && !settleSpecialMembers(R, E))
      return std::nullopt;
    Value = IsObject && (!R || R->isTriviallyCopyable());
    break;
  case TypeTrait::IsTriviallyDestructible:
    if (R && !settleSpecialMembers(R, E))
      return std::nullopt;
    // Not one whose destructor only some code may call, as in C++.
    Value = !T->isVoid() &&
            (!R || (!R->needsDestruction() && isDestructibleAnywhere(T)));
    break;
  case TypeTrait::IsSame:
    Value = Types[0] == Types[1];
    break;
  case TypeTrait::IsPolymorphic:
    // Whether the class has virtual functions, of its own or of a base.
    if (R && !settleSpecialMembers(R, E))
      return std::nullopt;
    Value = R && R->isPolymorphic();
    break;
  case TypeTrait::IsConvertible: {
    // Whether "To x = <a value of type From>;" works. A From that is
    // "T&" stands for an object, anything else for a value.
    QualType From = Types[0], To = Types[1];
    bool FromObject = From->isReference() && !From->isRValueReference();
    QualType F = From.getNonReferenceType();
    QualType Target = To.getNonReferenceType();
    bool ToTemporary = !To->isReference() || To->isRValueReference() ||
                       To->getReferent().isConst();
    if (F->isVoid() || To->isVoid()) {
      Value = F->isVoid() && To->isVoid();
    } else if ((F->isRecord() || Target->isRecord()) &&
               F.getType() != Target.getType() && ToTemporary) {
      // Through an 'implicit' constructor of To or a conversion operator
      // of From, which are looked for with a value of type From standing
      // in for an expression, as std::declval<From>() does in C++.
      auto *StandIn = Ctx.create<DeclRefExpr>("", E->getRange());
      Body->setType(StandIn, F, FromObject);
      if (!FromObject)
        Body->setXValue(StandIn);
      Value = conversionRank(StandIn, To) >= 0;
    } else if (!To->isReference()) {
      Value = isImplicitlyConvertible(F.withoutConst(), To.withoutConst());
    } else {
      QualType Referent = To->getReferent();
      bool Same = F.getType() == Referent.getType();
      bool ConstOk = Referent.isConst() || !F.isConst();
      if (To->isRValueReference())
        Value = !FromObject && Same && ConstOk;
      else if (Referent.isConst())
        Value = isImplicitlyConvertible(F.withoutConst(),
                                        Referent.withoutConst());
      else
        Value = FromObject && Same && ConstOk;
    }
    break;
  }
  }
  return std::make_pair(Value, Ctx.getBuiltinType(Result));
}

QualType Sema::checkTypeTrait(TypeTraitExpr *E) {
  auto Answer = answerTrait(E);
  if (!Answer)
    return {};
  Body->setType(E, Answer->second);
  Body->setValue(E, Answer->first);
  return Answer->second;
}
