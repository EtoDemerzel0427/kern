// Computing the value of an expression while compiling, and the questions
// about types whose answers are such values (spec §8.4, §10).
#include "ast/ASTContext.h"
#include "ast/Scalar.h"
#include "basic/Diagnostic.h"
#include "sema/TypedChecker.h"
#include "llvm/Support/SaveAndRestore.h"

using namespace kern;
using llvm::cast;
using llvm::dyn_cast;
using llvm::isa;

namespace {

/// A value of type T as the rest of Sema passes it on.
llvm::APSInt toAPSInt(uint64_t Bits, QualType T) {
  Format F = Format::of(T);
  return llvm::APSInt(llvm::APInt(F.Width, Bits), /*isUnsigned=*/!F.Signed);
}

/// Computes one expression, and finds out why it has no value.
class Evaluator {
public:
  explicit Evaluator(const Sema &S) : S(S) {}
  /// As the functions of scalar:: take values.
  std::optional<uint64_t> evaluate(const hir::Expr *E) {
    std::optional<uint64_t> V = evaluateNode(E);
    if (!V && !Result.NotConstant)
      Result.NotConstant = E;
    return V;
  }
  Sema::Evaluation Result;

private:
  std::optional<uint64_t> evaluateNode(const hir::Expr *E);
  /// What is stored in a variable.
  std::optional<uint64_t> evaluatePlace(const hir::Expr *E);
  std::optional<uint64_t> evaluateUnary(const hir::Unary *E);
  std::optional<uint64_t> evaluateBinary(const hir::Binary *E);
  const Sema &S;
};

} // namespace

/// V is a constant of an integer type.
static uint64_t bitsOf(const ConstValue *V) {
  return V->TheKind == ConstValue::Int ? V->Int64 : 0;
}

std::optional<uint64_t> Evaluator::evaluateNode(const hir::Expr *E) {
  Format F = Format::of(E->Ty);
  if (!F.isInt())
    return std::nullopt;
  switch (E->K) {
  case hir::Kind::Int:
    return scalar::wrap(cast<hir::Int>(E)->Value, F);
  case hir::Kind::Zero:
    return 0;
  case hir::Kind::Const:
    if (E->isPlace())
      return std::nullopt;
    return scalar::wrap(bitsOf(cast<hir::Const>(E)->V), F);
  case hir::Kind::Read:
    return evaluate(cast<hir::Read>(E)->Place);
  case hir::Kind::Convert: {
    const hir::Expr *From = cast<hir::Convert>(E)->From;
    std::optional<uint64_t> V = evaluate(From);
    return V ? std::optional(scalar::convert(*V, Format::of(From->Ty), F))
             : std::nullopt;
  }
  case hir::Kind::Global:
  case hir::Kind::Local:
  case hir::Kind::Static: {
    std::optional<uint64_t> V = evaluatePlace(E);
    return V ? std::optional(scalar::wrap(*V, F)) : std::nullopt;
  }
  case hir::Kind::Unary:
    return evaluateUnary(cast<hir::Unary>(E));
  case hir::Kind::Binary:
    return evaluateBinary(cast<hir::Binary>(E));
  case hir::Kind::Logical: {
    // The right side is only evaluated if the left side leaves the answer
    // open, so it may be something that has no value.
    const auto *B = cast<hir::Binary>(E);
    std::optional<uint64_t> L = evaluate(B->L);
    if (!L || bool(*L) == (B->Op == BinaryOp::LogicalOr))
      return L;
    return evaluate(B->R);
  }
  case hir::Kind::Cond: {
    const auto *C = cast<hir::Cond>(E);
    std::optional<uint64_t> If = evaluate(C->If);
    return If ? evaluate(*If ? C->Then : C->Else) : std::nullopt;
  }
  default:
    return std::nullopt;
  }
}

// The value of a reference is the address of what it is bound to, which
// only the interpreter follows.
std::optional<uint64_t> Evaluator::evaluatePlace(const hir::Expr *E) {
  if (const auto *G = dyn_cast<hir::Global>(E)) {
    const VarDecl *V = G->V;
    // A constinit variable is not a constant: it may have changed.
    if (!V->isConstexpr() || !V->getType() || V->getType()->isReference())
      return std::nullopt;
    if (V->getValue())
      return bitsOf(V->getValue());
    Result.Unknown = G;
    return std::nullopt;
  }
  if (const auto *L = dyn_cast<hir::Local>(E)) {
    const auto *V = dyn_cast<VarDecl>(L->D);
    if (!V || !V->isConstexpr() || L->Through)
      return std::nullopt;
    QualType Declared;
    const ConstValue *Value = S.getLocalConstant(V, Declared);
    return Value ? std::optional(bitsOf(Value)) : std::nullopt;
  }
  const StaticLocalRef *V = cast<hir::Static>(E)->V;
  if (!V->Var->isConstexpr() || !V->Init || !V->Ty || V->Ty->isReference())
    return std::nullopt;
  return bitsOf(V->Init);
}

std::optional<uint64_t> Evaluator::evaluateUnary(const hir::Unary *E) {
  std::optional<uint64_t> V = evaluate(E->X);
  if (!V)
    return std::nullopt;
  Format F = Format::of(E->Ty);
  switch (E->Op) {
  case UnaryOp::Minus:
    return scalar::subtract(0, *V, F);
  case UnaryOp::BitNot:
    return scalar::wrap(~*V, F);
  case UnaryOp::LogicalNot:
    return *V == 0;
  default:
    return V;
  }
}

std::optional<uint64_t> Evaluator::evaluateBinary(const hir::Binary *E) {
  std::optional<uint64_t> L = evaluate(E->L);
  std::optional<uint64_t> R = L ? evaluate(E->R) : std::nullopt;
  if (!R)
    return std::nullopt;
  // That of the operands. They were converted to a common type when they
  // were checked, but for the count of a shift.
  Format F = Format::of(E->L->Ty), RF = Format::of(E->R->Ty);
  // What stops the program when it runs has no value here either.
  uint64_t Out = 0;
  auto Unless = [&](scalar::Stop Why) -> std::optional<uint64_t> {
    if (Why == scalar::Stop::No)
      return Out;
    Result.NotConstant = E;
    return std::nullopt;
  };
  if (E->Op == BinaryOp::Shl)
    return Unless(scalar::shiftLeft(*L, F, *R, RF, Out));
  if (E->Op == BinaryOp::Shr)
    return Unless(scalar::shiftRight(*L, F, *R, RF, Out));
  if (F != RF)
    return std::nullopt;
  switch (E->Op) {
  case BinaryOp::Mul:
    return scalar::multiply(*L, *R, F);
  case BinaryOp::Add:
    return scalar::add(*L, *R, F);
  case BinaryOp::Sub:
    return scalar::subtract(*L, *R, F);
  case BinaryOp::Div:
    return Unless(scalar::divide(*L, *R, F, Out));
  case BinaryOp::Rem:
    return Unless(scalar::remainder(*L, *R, F, Out));
  case BinaryOp::BitAnd:
    return *L & *R;
  case BinaryOp::BitXor:
    return *L ^ *R;
  case BinaryOp::BitOr:
    return *L | *R;
  case BinaryOp::Less:
    return scalar::less(*L, *R, F);
  case BinaryOp::Greater:
    return scalar::less(*R, *L, F);
  case BinaryOp::LessEqual:
    return !scalar::less(*R, *L, F);
  case BinaryOp::GreaterEqual:
    return !scalar::less(*L, *R, F);
  case BinaryOp::Equal:
    return *L == *R;
  case BinaryOp::NotEqual:
    return *L != *R;
  default:
    return std::nullopt;
  }
}

Sema::Evaluation Sema::evaluate(const hir::Expr *E) const {
  Evaluator Run(*this);
  if (std::optional<uint64_t> V = Run.evaluate(E))
    Run.Result.Value = toAPSInt(*V, E->Ty);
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
  return toAPSInt(scalar::wrap(bitsOf(Value), Format::of(T)), T);
}

std::optional<llvm::APSInt> Sema::requireConstant(const hir::Expr *E,
                                                  const llvm::Twine &What) {
  std::optional<llvm::APSInt> Value = evaluateConstant(E, What);
  if (!Value)
    markBroken();
  return Value;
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

bool Sema::hasSoundMembers(const RecordDecl *R) const {
  if (R->getCode() && R->getCode()->Broken)
    return false;
  return llvm::all_of(R->getFields(), [&](const FieldDecl *F) {
    QualType T = F->getType();
    while (T && T->isArray())
      T = T->getElementType();
    return hasSoundDefaults(T);
  });
}

bool Sema::hasSoundDefaults(QualType T) const {
  return !T || !T->isRecord() || T->getRecordDecl()->hasConstructors() ||
         hasSoundMembers(T->getRecordDecl());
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
  if ((E->K == hir::Kind::Aggregate || E->K == hir::Kind::Array ||
       E->K == hir::Kind::Default) &&
      !hasSoundDefaults(E->Ty))
    return false;
  bool Sound = true;
  hir::forEachPart(E,
                   [&](hir::Expr *&Part) { Sound = Sound && isSound(Part); });
  return Sound;
}

const ConstValue *Sema::runConstant(const hir::Expr *E, QualType T,
                                    const llvm::Twine &What,
                                    RunOptions Options) {
  // What is wrong with it has been reported.
  if (Diags.hasErrors() && !isSound(const_cast<hir::Expr *>(E)))
    return nullptr;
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
  if (Run.OfErrors && !Diags.hasErrors())
    valueError(At, "this is a bug of the compiler: " + What +
                       " depends on an error that has not been reported");
  if (Run.Value || Run.OfErrors || Options.Quiet)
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
  bool OfObjects =
      E->getTrait() == TypeTrait::SizeOf || E->getTrait() == TypeTrait::AlignOf;
  llvm::SmallVector<QualType, 2> Types;
  for (const TypeRepr *Written : E->getTypes()) {
    bool OfFunction = false;
    const auto *Decltype = dyn_cast<DecltypeTypeRepr>(Written);
    QualType T = Decltype && !Decltype->isAuto()
                     ? resolveDecltype(Decltype, &OfFunction)
                     : resolveType(Written, /*AllowAuto=*/false,
                                   /*AllowFunction=*/!OfObjects);
    if (!T)
      return std::nullopt;
    // "decltype(f)" is the function's type here, not the pointer it is
    // elsewhere.
    if (OfFunction && !OfObjects && T->isFunctionPointer())
      T = T->getPointee();
    // "sizeof(f)": the function, not the pointer that is its value
    // ([expr.sizeof]/3).
    if (OfFunction && OfObjects) {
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
  bool IsObject = !T->isVoid() && !T->isReference() && !T->isFunction();
  // Most answers depend on the members of the class; that of is_base_of_v
  // on those of the second, unless the two are one.
  auto Holds = [&](bool Yes) {
    return std::make_pair(uint64_t(Yes),
                          Ctx.getBuiltinType(BuiltinTypeKind::Bool));
  };
  switch (E->getTrait()) {
  case TypeTrait::IsSame:
    return Holds(Types[0] == Types[1]);
  case TypeTrait::IsEnum:
    return Holds(T->isEnum());
  case TypeTrait::IsClass:
    return Holds(R && !R->isUnion());
  case TypeTrait::IsUnion:
    return Holds(R && R->isUnion());
  case TypeTrait::IsBaseOf: {
    const RecordDecl *D =
        Types[1]->isRecord() ? Types[1]->getRecordDecl() : nullptr;
    if (!R || !D || R->isUnion() || D->isUnion() || R == D)
      return Holds(R && R == D && !R->isUnion());
    if (!requireComplete(Types[1], E, getSpelling(E->getTrait())))
      return std::nullopt;
    return Holds(D->derivesFrom(R));
  }
  default:
    break;
  }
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
    Value = !T->isVoid() && !T->isFunction() &&
            (!R || (!R->needsDestruction() && isDestructibleAnywhere(T)));
    break;
  case TypeTrait::IsAbstract:
    if (R && !settleSpecialMembers(R, E))
      return std::nullopt;
    Value = R && R->isAbstract();
    break;
  case TypeTrait::IsEmpty:
    if (R && !hasLayout(T))
      return std::nullopt;
    Value = R && !R->isUnion() && isEmptyClass(T);
    break;
  case TypeTrait::IsSame:
  case TypeTrait::IsEnum:
  case TypeTrait::IsClass:
  case TypeTrait::IsUnion:
  case TypeTrait::IsBaseOf:
    llvm_unreachable("answered above");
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
    } else if (F->isFunction() || Target->isFunction()) {
      // No value has a function type; "f" is a pointer to f.
      Value = F->isFunction() && To->isPointer() &&
              isImplicitlyConvertible(Ctx.getPointerType(F), To.withoutConst());
    } else if ((F->isRecord() || Target->isRecord()) &&
               (F.getType() != Target.getType() || !To->isReference()) &&
               ToTemporary) {
      // Through an 'implicit' constructor of To or a conversion operator
      // of From, which are looked for with a value of type From standing
      // in for an expression, as std::declval<From>() does in C++.
      auto *StandIn =
          makeTyped<hir::Simple>(hir::Kind::Default, F, E->getLoc());
      StandIn->Cat = FromObject ? hir::Category::Place : hir::Category::Given;
      TypedChecker C(*this, typedBody());
      Operand O = C.typed(StandIn, E);
      if (!Target->isRecord() || To->isReference()) {
        Value = bool(C.convert(O, To));
      } else if (!settleSpecialMembers(Target->getRecordDecl(), E)) {
        return std::nullopt;
      } else {
        // A new object of the class, with the constructor that is chosen,
        // which may be deleted.
        DiagTrap Quiet;
        llvm::SaveAndRestore<DiagTrap *> Trapped(Trap, &Quiet);
        Value = !Target->getRecordDecl()->isAbstract() &&
                C.initialize(O, To, ConversionSite::Argument) && !Quiet.Errors;
      }
    } else if (!To->isReference()) {
      Value = isImplicitlyConvertible(F.withoutConst(), To.withoutConst());
    } else {
      QualType Referent = To->getReferent();
      bool Same = F.getType() == Referent.getType();
      bool ConstOk = Referent.isConst() || !F.isConst();
      if (To->isRValueReference() && Same)
        Value = !FromObject && ConstOk;
      else if (To->isRValueReference()) // to a new number or pointer
        Value =
            isImplicitlyConvertible(F.withoutConst(), Referent.withoutConst());
      else if (Referent.isConst())
        Value = isImplicitlyConvertible(F.withoutConst(),
                                        Referent.withoutConst());
      else
        Value =
            FromObject && ConstOk && (Same || baseDistance(F, Referent) > 0);
    }
    // To a base there is more than one of: which one is not known.
    if (QualType D = F->isPointer() ? F->getPointee() : F,
        B = Target->isPointer() ? Target->getPointee() : Target;
        D->isRecord() && B->isRecord() && D.getType() != B.getType() &&
        D->getRecordDecl()->isAmbiguousBase(B->getRecordDecl()))
      Value = false;
    break;
  }
  }
  return std::make_pair(Value, Ctx.getBuiltinType(Result));
}
