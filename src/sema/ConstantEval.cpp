// Computing the value of an expression while compiling, and the questions
// about types whose answers are such values (spec §8.4, §10).
#include "ast/ASTContext.h"
#include "basic/Diagnostic.h"
#include "sema/TypedChecker.h"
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

/// Computes one expression, and finds out why it has no value.
class Evaluator {
public:
  explicit Evaluator(const Sema &S) : S(S) {}
  std::optional<llvm::APSInt> evaluate(const hir::Expr *E) {
    std::optional<llvm::APSInt> V = evaluateNode(E);
    if (!V && !Result.NotConstant)
      Result.NotConstant = E;
    return V;
  }
  Sema::Evaluation Result;

private:
  std::optional<llvm::APSInt> evaluateNode(const hir::Expr *E);
  const Sema &S;
};

} // namespace

std::optional<llvm::APSInt> Evaluator::evaluateNode(const hir::Expr *E) {
  QualType T = E->Ty.withoutConst();
  if (!isIntegral(T))
    return std::nullopt;
  auto Known = [&](const ConstValue *V) -> std::optional<llvm::APSInt> {
    return fromBits(V->TheKind == ConstValue::Int ? V->Int64 : 0, T);
  };

  switch (E->K) {
  case hir::Kind::Int:
    return fromBits(cast<hir::Int>(E)->Value, T);
  case hir::Kind::Zero:
    return fromBits(0, T);
  case hir::Kind::Const:
    if (E->isPlace())
      return std::nullopt;
    return Known(cast<hir::Const>(E)->V);
  case hir::Kind::Read:
    return evaluate(cast<hir::Read>(E)->Place);
  case hir::Kind::Convert: {
    std::optional<llvm::APSInt> V = evaluate(cast<hir::Convert>(E)->From);
    return V ? std::optional(toType(*V, T)) : std::nullopt;
  }

  // What is stored somewhere. The value of a reference is the address of
  // what it is bound to, which only the interpreter follows.
  case hir::Kind::Global: {
    const VarDecl *V = cast<hir::Global>(E)->V;
    // A constinit variable is not a constant: it may have changed.
    if (!V->isConstexpr() || !V->getType() || V->getType()->isReference())
      return std::nullopt;
    if (V->getValue())
      return Known(V->getValue());
    Result.Unknown = cast<hir::Global>(E);
    return std::nullopt;
  }
  case hir::Kind::Local: {
    const auto *V = dyn_cast<VarDecl>(cast<hir::Local>(E)->D);
    if (!V || !V->isConstexpr() || cast<hir::Local>(E)->Through)
      return std::nullopt;
    QualType Declared;
    const ConstValue *Value = S.getLocalConstant(V, Declared);
    return Value ? Known(Value) : std::nullopt;
  }
  case hir::Kind::Static: {
    const StaticLocalRef *V = cast<hir::Static>(E)->V;
    if (!V->Var->isConstexpr() || !V->Init || !V->Ty || V->Ty->isReference())
      return std::nullopt;
    return Known(V->Init);
  }

  case hir::Kind::Unary: {
    const auto *U = cast<hir::Unary>(E);
    std::optional<llvm::APSInt> V = evaluate(U->X);
    if (!V)
      return std::nullopt;
    // Unsigned and signed alike wrap around (spec §4.2).
    if (U->Op == UnaryOp::Minus)
      return toType(-*V, T);
    if (U->Op == UnaryOp::BitNot)
      return toType(~*V, T);
    if (U->Op == UnaryOp::LogicalNot)
      return fromBits(!V->getBoolValue(), T);
    return toType(*V, T);
  }

  case hir::Kind::Logical: {
    // The right side is only evaluated if the left side leaves the answer
    // open, so it may be something that has no value.
    const auto *B = cast<hir::Binary>(E);
    std::optional<llvm::APSInt> L = evaluate(B->L);
    if (!L)
      return std::nullopt;
    if (L->getBoolValue() == (B->Op == BinaryOp::LogicalOr))
      return fromBits(L->getBoolValue(), T);
    std::optional<llvm::APSInt> R = evaluate(B->R);
    return R ? std::optional(fromBits(R->getBoolValue(), T)) : std::nullopt;
  }

  case hir::Kind::Binary: {
    const auto *B = cast<hir::Binary>(E);
    std::optional<llvm::APSInt> L = evaluate(B->L);
    std::optional<llvm::APSInt> R = L ? evaluate(B->R) : std::nullopt;
    if (!R)
      return std::nullopt;
    auto Fail = [&]() -> std::optional<llvm::APSInt> {
      Result.NotConstant = E;
      return std::nullopt;
    };

    if (B->Op == BinaryOp::Shl || B->Op == BinaryOp::Shr) {
      // A shift by a negative amount, or by the width or more, stops the
      // program when it runs (spec §4.2). It has no value here either.
      if (R->isNegative() || R->uge(L->getBitWidth()))
        return Fail();
      unsigned Amount = static_cast<unsigned>(R->getZExtValue());
      return toType(B->Op == BinaryOp::Shl ? *L << Amount : *L >> Amount, T);
    }

    // The operands were converted to a common type when they were checked.
    if (L->getBitWidth() != R->getBitWidth() ||
        L->isUnsigned() != R->isUnsigned())
      return std::nullopt;
    switch (B->Op) {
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
      return toType(B->Op == BinaryOp::Div ? *L / *R : *L % *R, T);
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

  case hir::Kind::Cond: {
    const auto *C = cast<hir::Cond>(E);
    std::optional<llvm::APSInt> If = evaluate(C->If);
    return If ? evaluate(If->getBoolValue() ? C->Then : C->Else) : std::nullopt;
  }

  default:
    return std::nullopt;
  }
}

Sema::Evaluation Sema::evaluate(const hir::Expr *E) const {
  Evaluator Run(*this);
  Run.Result.Value = Run.evaluate(E);
  return std::move(Run.Result);
}

bool Sema::reportUnknown(const Evaluation &E) {
  if (!E.Unknown)
    return false;
  if (const VarDecl *V = E.Unknown->V; V->isAsked(Property::Value)) {
    valueError(E.Unknown->Loc,
               "the value of '" + V->getName() + "' depends on itself",
               E.Unknown->range());
    note(V->getNameLoc(), "'" + V->getName() + "' is declared here");
  }
  return true;
}

std::optional<llvm::APSInt> Sema::evaluateConstant(const hir::Expr *E,
                                                   const llvm::Twine &What) {
  // Stay quiet about an expression that has an error of its own.
  if (!E)
    return std::nullopt;
  Evaluation Here = evaluate(E);
  if (Here.Value)
    return Here.Value;
  if (reportUnknown(Here))
    return std::nullopt;
  // What is not computed here, such as a call, is run (spec §10).
  QualType T = E->Ty.withoutConst();
  const ConstValue *Value = runConstant(E, T, What);
  if (!Value)
    return std::nullopt;
  return fromBits(Value->TheKind == ConstValue::Int ? Value->Int64 : 0, T);
}

/// The variable E is, or null.
static const VarDecl *variableOf(const hir::Expr *E) {
  if (const auto *G = dyn_cast<hir::Global>(E))
    return G->V;
  if (const auto *S = dyn_cast<hir::Static>(E))
    return S->V->Var;
  if (const auto *L = dyn_cast<hir::Local>(E))
    return dyn_cast<VarDecl>(L->D);
  return nullptr;
}

const VarDecl *Sema::constinitNamedBy(const hir::Expr *E) {
  if (const auto *R = llvm::dyn_cast_or_null<hir::Read>(E))
    E = R->Place;
  const VarDecl *V = E ? variableOf(E) : nullptr;
  return V && V->isConstinit() ? V : nullptr;
}

void Sema::reportNotConstant(const hir::Expr *Culprit,
                             const llvm::Twine &What) {
  llvm::SMLoc Loc = Culprit->loc();
  llvm::SMRange Range = Culprit->range();
  if (const VarDecl *V = constinitNamedBy(Culprit)) {
    valueError(Loc,
               What + " has to be a constant, and '" + V->getName() +
                   "' is a 'constinit' variable, which the program can change",
               Range);
    note(V->getNameLoc(), "'" + V->getName() + "' is declared here");
    return;
  }
  // A parameter or a variable of the code around: read as the
  // interpreter says it (Interp::whyUnknown).
  if (const auto *L = dyn_cast<hir::Local>(Culprit)) {
    const auto *Var = dyn_cast<VarDecl>(L->D);
    if (!Var || !Var->isConstexpr()) {
      valueError(
          Loc,
          What + " has to be a constant, and computing it reads '" +
              L->D->getName() + "', " +
              (Var ? "a variable of the program, which only exists when it "
                     "runs"
                   : "a parameter, which only exists when the function is "
                     "called"),
          Range);
      note(L->D->getNameLoc(), "'" + L->D->getName() + "' is declared here");
      return;
    }
  }
  // Outside every function, in a default member initializer computed on
  // its own: the object's members, 'this', its member functions.
  if (!CurFunction) {
    std::string Needs;
    const Decl *Member = nullptr;
    const auto *Ref = llvm::dyn_cast_or_null<DeclRefExpr>(Culprit->Written);
    const auto *Call = llvm::dyn_cast_or_null<CallExpr>(Culprit->Written);
    const Expr *Callee = Call ? withoutParens(Call->getCallee()) : nullptr;
    const auto *C = dyn_cast<hir::Call>(Culprit);
    if (isa<hir::This>(Culprit) && Culprit->Written &&
        isa<ThisExpr>(Culprit->Written)) {
      Needs = "it uses 'this'";
    } else if (Ref && (isa<hir::This, hir::Field>(Culprit))) {
      Member = llvm::dyn_cast_or_null<FieldDecl>(lookup(Ref->getName()));
      if (Member)
        Needs = "'" + Member->getName().str() + "' is a member of an object";
    } else if (Call && (isa<hir::This>(Culprit) || (C && C->F->isMethod()))) {
      llvm::StringRef Name;
      if (const auto *R = dyn_cast<DeclRefExpr>(Callee))
        Name = R->getName();
      else if (const auto *Q = dyn_cast<EnumeratorExpr>(Callee))
        Name = Q->getName();
      else if (C)
        Name = C->F->getName();
      Needs = "it calls '" + Name.str() + "', a member function";
    }
    if (!Needs.empty()) {
      valueError(Loc,
                 What + " has to be a constant, and " + Needs +
                     ", and there is no object here",
                 Range);
      if (Held)
        for (HeldDiag &D : llvm::reverse(*Held))
          if (D.TheKind == HeldDiag::Error) {
            D.NoObject = true;
            break;
          }
      if (Member)
        note(Member->getNameLoc(),
             "'" + Member->getName() + "' is declared here");
      return;
    }
  }
  valueError(Loc,
             What + " has to be a constant, and this cannot be computed while "
                    "compiling",
             Range);
}

/// E, which has to be a constant, cannot be run: the program has errors.
/// Only what is certain is said, as the errors may be why there is no value.
void Sema::explainNotRun(const hir::Expr *E, const llvm::Twine &What) {
  // The part to blame, as far as the evaluator here can tell.
  const hir::Expr *Culprit = E;
  if (isIntegral(E->Ty.withoutConst()))
    if (const hir::Expr *Part = evaluate(E).NotConstant)
      Culprit = Part;
  if (const auto *R = dyn_cast<hir::Read>(Culprit))
    Culprit = R->Place;
  const FunctionDecl *Callee = nullptr;
  if (const auto *Call = dyn_cast<hir::Call>(Culprit))
    Callee = Call->F;
  // Only running follows a reference to what it is bound to.
  auto NamesReference = [&] {
    if (const auto *L = dyn_cast<hir::Local>(Culprit))
      return L->Through;
    const VarDecl *V = variableOf(Culprit);
    return V && V->getType() && V->getType()->isReference();
  };
  if (Callee && !Callee->isConstexpr() &&
      !Callee->getCanonical()->isConstexpr() && !Callee->isInClosure()) {
    valueError(Culprit->Loc,
               What + " has to be a constant, and computing it calls '" +
                   Callee->getName() + "', which is not constexpr",
               Culprit->range());
    note(Callee->getNameLoc(), "'" + Callee->getName() + "' is declared here");
  } else if (!RunConstant ||
             (llvm::isa_and_present<DeclRefExpr>(Culprit->Written) &&
              !NamesReference()) ||
             constinitNamedBy(Culprit)) {
    reportNotConstant(Culprit, What);
  }
}

bool Sema::isSound(hir::Expr *E) const {
  auto Takes = [&](const FunctionDecl *F) {
    return llvm::all_of(F->getParams(), [&](const ParamDecl *P) {
      return isSoundType(P->getType());
    });
  };
  if (!isSoundType(E->Ty))
    return false;
  // A call makes the arguments as the parameters say.
  if (const auto *C = dyn_cast<hir::Call>(E); C && !Takes(C->F))
    return false;
  if (const auto *C = dyn_cast<hir::Construct>(E); C && !Takes(C->Ctor))
    return false;
  bool Sound = true;
  hir::forEachPart(E,
                   [&](hir::Expr *&Part) { Sound = Sound && isSound(Part); });
  return Sound;
}

const ConstValue *Sema::runConstant(const hir::Expr *E, QualType T,
                                    const llvm::Twine &What,
                                    RunOptions Options) {
  // Running needs the KIR of a program without errors.
  if (!RunConstant || (!isWhole() && !isSound(const_cast<hir::Expr *>(E)))) {
    // What a reference is bound to is an address: what can be said is about
    // values.
    if (!Options.Quiet && !T->isReference())
      explainNotRun(E, What);
    return nullptr;
  }
  llvm::SMLoc At = E->loc();
  llvm::SMRange Range = E->written() ? E->range() : llvm::SMRange();
  bool Destroy = !Options.Constinit && T->isRecord() &&
                 T->getRecordDecl()->needsDestruction();
  ConstantRun Run =
      RunConstant(E, T, typedBody(), CurFunction, Options.Result, Destroy);
  // The address of an immediate function is no permitted result of a
  // constant expression (C++ [expr.const]/13): the function has no code
  // in the program.
  if (const FunctionDecl *Fn = Options.Immediate
                                   ? nullptr
                                   : findImmediateAddress(Run.Value)) {
    if (!Options.Quiet)
      valueError(
          At,
          What + " has to be a constant, and its value is the address of '" +
              Fn->getName() +
              "', which is immediate: it has no code in "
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
  valueError(At,
             What + " has to be a constant, and " +
                 (Run.Destroying ? "destroying it while compiling "
                                 : "computing it ") +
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
    bool OfFunction = false;
    const auto *Decltype = dyn_cast<DecltypeTypeRepr>(Written);
    QualType T = Decltype && !Decltype->isAuto()
                     ? resolveDecltype(Decltype, &OfFunction)
                     : resolveType(Written, /*AllowAuto=*/false,
                                   E->getTrait() == TypeTrait::IsSame);
    if (!T)
      return std::nullopt;
    // "decltype(f)" is the function's type here, not the pointer it is
    // elsewhere.
    if (OfFunction && E->getTrait() == TypeTrait::IsSame &&
        T->isFunctionPointer())
      T = T->getPointee();
    // "sizeof(f)": the function, not the pointer that is its value
    // ([expr.sizeof]/3).
    if (OfFunction && (E->getTrait() == TypeTrait::SizeOf ||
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
      auto *StandIn =
          makeTyped<hir::Simple>(hir::Kind::Default, F, E->getLoc());
      StandIn->Cat = FromObject ? hir::Category::Place : hir::Category::Given;
      TypedChecker C(*this, typedBody());
      Value = bool(C.convert(C.typed(StandIn, nullptr), To));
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
