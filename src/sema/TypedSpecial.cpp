// The parts of TypedChecker for what looks like a call or a name but is
// neither: casts, the functions the compiler implements itself, lambdas,
// packs, and questions that are answered while compiling.

#include "sema/TypedChecker.h"

#include "ast/ASTContext.h"
#include "llvm/TargetParser/Host.h"
#include "llvm/TargetParser/Triple.h"

using namespace kern;
using hir::Category;
using llvm::cast;
using llvm::dyn_cast;
using llvm::isa;

//===----------------------------------------------------------------------===//
// Casts
//===----------------------------------------------------------------------===//

Operand TypedChecker::castTo(CastExpr *E) {
  QualType To = S.resolveType(E->getTypeRepr()).withoutConst();
  CastKind K = E->getCastKind();
  if (!To || K == CastKind::CStyle) { // "(T)x" is an error of its own
    standalone(E->getOperand());
    return invalid("no type to cast to");
  }
  if (To->isReference())
    return castReference(E, To);
  if (To->isRecord() && K == CastKind::Static)
    return typed(createFrom(To, E->getOperand(), /*Parenthesized=*/true, E),
                 E);
  // A literal takes the type it is cast to: uint8_t(300) does not fit.
  Operand O = settle(check(E->getOperand()), getRepresentation(To));
  if (!O)
    return O;
  if (To->isVoid() && (K == CastKind::Static || K == CastKind::Functional))
    return typed(make<hir::Sequence>(
                     Out.list(O.isRecord() ? place(O.E) : value(O.E)), To,
                     Category::Value, E->getLoc()),
                 E);
  return castValue(E, O, To);
}

Operand TypedChecker::castValue(CastExpr *E, const Operand &O, QualType To) {
  CastKind K = E->getCastKind();
  QualType From = O.type().withoutConst();
  bool Pointers = From->isPointer() && To->isPointer();
  bool DropsConst = Pointers && castsAwayConst(From, To);
  QualType A = Pointers ? From->getPointee().withoutConst() : QualType();
  QualType Z = Pointers ? To->getPointee().withoutConst() : QualType();
  // An integer as large as an address.
  auto HoldsAddress = [](QualType T) {
    return T->isInteger() && T->getIntegerWidth() == 64;
  };

  bool Ok = false;
  switch (K) {
  case CastKind::Functional:
  case CastKind::Static:
    // Everything implicit, every conversion between numbers, void* back to
    // a pointer to an object, and down to a derived class: that the object
    // is one is the programmer's promise, as in C++.
    Ok = S.isImplicitlyConvertible(From, To) || isCastable(From, To) ||
         (Pointers && !DropsConst &&
          ((A->isVoid() && !Z->isFunction()) ||
           (K == CastKind::Static && Sema::baseDistance(Z, A) > 0)));
    if (!Ok)
      if (Conversion C = convert(O, To, AnyFunctions);
          C && C.K != Conversion::Ambiguous)
        return typed(value(apply(O, C)), E);
    break;
  case CastKind::Reinterpret:
    Ok = (Pointers && !DropsConst) ||
         (From->isPointer() && HoldsAddress(To)) ||
         (HoldsAddress(From) && To->isPointer()) ||
         // To its own type: the same value ([expr.reinterpret.cast]/2).
         (From.getType() == To.getType() &&
          (To->isInteger() || To->isBool() || To->isChar() || To->isEnum()));
    break;
  case CastKind::Const:
    Ok = Pointers && !Z->isFunction() && isSimilar(From, To);
    break;
  case CastKind::Dynamic:
    // Where the whole object starts, which the table of virtual functions
    // records, needs no RTTI.
    Ok = Pointers && Z->isVoid() && !DropsConst && A->isRecord() &&
         A->getRecordDecl()->isPolymorphic();
    break;
  case CastKind::CStyle:
    llvm_unreachable("handled by castTo");
  }
  if (!Ok)
    return explainCast(E, O.type().withoutConst(), To,
                       DropsConst && K != CastKind::Const
                           ? "; removing 'const' takes a const_cast"
                           : "");
  bool Classes = Pointers && A->isRecord() && Z->isRecord();
  if (Classes && K != CastKind::Reinterpret &&
      !S.checkClassCast(A->getRecordDecl(), Z->getRecordDecl(), E))
    return invalid("no single base");

  hir::Expr *V = value(O.E);
  bool Promises = K == CastKind::Dynamic ||
                  (K == CastKind::Reinterpret && Pointers) ||
                  (K == CastKind::Static && Pointers &&
                   (Classes || A->isVoid()) && A != Z);
  return typed(Promises
                   ? make<hir::Cast>(K, V, To, Category::Value, E->getLoc())
                   : convertValue(V, To, E->getLoc()),
               E);
}

Operand TypedChecker::castReference(CastExpr *E, QualType To) {
  QualType T = To->getReferent();
  CastKind K = E->getCastKind();
  Operand O = settle(check(E->getOperand()), getRepresentation(T));
  if (!O)
    return O;
  QualType From = O.type();
  bool Moves = To->isRValueReference();
  // "T&" names an object in use, "T&&" one that is given up too. A
  // temporary is made for the rest.
  bool Exists = O.isLValue() || (Moves && O.isPlace());
  bool TakesTemporary = Moves || T.isConst();
  bool Classes = From->isRecord() && T->isRecord();
  bool Same = From.getType() == T.getType();
  bool Up = Classes && !Same &&
            From->getRecordDecl()->derivesFrom(T->getRecordDecl());
  bool Down = Classes && !Same &&
              T->getRecordDecl()->derivesFrom(From->getRecordDecl());
  bool DropsConst = From.isConst() && !T.isConst();

  hir::Expr *Object = nullptr;
  switch (K) {
  case CastKind::Static:
    if (Classes && !S.checkClassCast(From->getRecordDecl(), T->getRecordDecl(),
                                     E))
      return invalid("no single base");
    if (DropsConst)
      break;
    if (Exists ? Same || Up || Down
               : TakesTemporary && !O.isLValue() && (Same || Up))
      Object = Down ? make<hir::Cast>(K, O.E, T, O.E->Cat, E->getLoc())
               : Up ? toBase(place(O.E), T->getRecordDecl())
                    : place(O.E);
    else if (!Same && !Classes && TakesTemporary &&
             S.isImplicitlyConvertible(From.withoutConst(), T.withoutConst()))
      Object = place(convertValue(value(O.E), T));
    break;
  case CastKind::Const:
    // The same object. A temporary is one for the cast only if it is of a
    // class ([expr.const.cast]/4).
    if (isSimilar(From, T) && (Exists || (Moves && From->isRecord())))
      Object = place(O.E);
    break;
  case CastKind::Reinterpret:
    if (Exists && !DropsConst && !castsAwayConst(From, T))
      Object = Same ? O.E : make<hir::Cast>(K, O.E, T, O.E->Cat, E->getLoc());
    break;
  case CastKind::Dynamic:
  case CastKind::Functional:
    break;
  case CastKind::CStyle:
    llvm_unreachable("handled by castTo");
  }
  if (Object) {
    Object->Ty = T;
    Object->Cat = Moves ? Category::Given : Category::Place;
    return typed(Object, E);
  }

  std::string Why;
  if (K == CastKind::Dynamic)
    Why = ": Kern has no RTTI, and dynamic_cast only gives a 'void*' "
          "(spec §5.7)";
  else if (DropsConst && K != CastKind::Const &&
           (Same || Up || Down || K == CastKind::Reinterpret))
    Why = "; removing 'const' takes a const_cast";
  else if (!Exists && !Moves)
    Why = ": the operand is a temporary value, and '" + toString(To) +
          "' names an object that lives on";
  else if (K == CastKind::Const)
    Why = ", which only adds or removes 'const'";
  else if (K == CastKind::Static)
    Why = ": it goes between a class and one derived from it, or to the "
          "same type";
  return explainCast(E, From, To, Why);
}

Operand TypedChecker::explainCast(CastExpr *E, QualType From, QualType To,
                                  llvm::StringRef Why) {
  if (E->getCastKind() == CastKind::Dynamic && !To->isReference())
    S.error(E->getLoc(),
            "Kern has no RTTI: dynamic_cast only converts a pointer to an "
            "object of a class with virtual functions to 'void*', which "
            "points to the whole object it is part of (spec §5.7)",
            E->getRange());
  else
    S.error(E->getLoc(),
            "cannot convert '" + toString(From) + "' to '" + toString(To) +
                "' with " +
                (E->getCastKind() == CastKind::Functional
                     ? "a function-style cast"
                     : getCastKindName(E->getCastKind())) +
                Why,
            E->getOperand()->getRange());
  return invalid("no such cast");
}

//===----------------------------------------------------------------------===//
// Functions the compiler implements itself
//===----------------------------------------------------------------------===//

namespace {
/// How a builtin function is called.
struct Usage {
  size_t Least, Most;
  std::string Form;
};

Usage usageOf(BuiltinFn Fn) {
  std::string Name = getBuiltinName(Fn);
  switch (Fn) {
  case BuiltinFn::Allocate:
    return {1, 1, "std::allocate<T>(count)"};
  case BuiltinFn::Deallocate:
    return {2, 2, "std::deallocate(pointer, count)"};
  case BuiltinFn::ConstructAt:
    return {1, ~size_t(0), "std::construct_at(pointer, values...)"};
  case BuiltinFn::DestroyAt:
    return {1, 1, "std::destroy_at(pointer)"};
  case BuiltinFn::IsWithinLifetime:
    return {1, 1, "std::is_within_lifetime(pointer)"};
  case BuiltinFn::SourceLocation:
  case BuiltinFn::TargetOS:
  case BuiltinFn::TargetArch:
  case BuiltinFn::CpuTicks:
  case BuiltinFn::CpuTicksOrdered:
  case BuiltinFn::CpuTicksFrequency:
    return {0, 0, Name + "()"};
  case BuiltinFn::BitCast:
    return {1, 1, "std::bit_cast<To>(from)"};
  case BuiltinFn::PopCount:
  case BuiltinFn::CountLeadingZeros:
  case BuiltinFn::CountTrailingZeros:
  case BuiltinFn::ByteSwap:
  case BuiltinFn::Sqrt:
  case BuiltinFn::Floor:
  case BuiltinFn::Ceil:
  case BuiltinFn::Trunc:
  case BuiltinFn::Round:
  case BuiltinFn::FAbs:
  case BuiltinFn::ArgumentText:
  case BuiltinFn::ToUnderlying:
    return {1, 1, Name + "(x)"};
  case BuiltinFn::MulHigh:
    return {2, 2, Name + "(a, b)"};
  case BuiltinFn::AtomicLoad:
    return {2, 2, Name + "(pointer, order)"};
  case BuiltinFn::AtomicStore:
  case BuiltinFn::AtomicExchange:
  case BuiltinFn::AtomicFetchAdd:
  case BuiltinFn::AtomicFetchSub:
  case BuiltinFn::AtomicFetchAnd:
  case BuiltinFn::AtomicFetchOr:
  case BuiltinFn::AtomicFetchXor:
    return {3, 3, Name + "(pointer, value, order)"};
  case BuiltinFn::AtomicCompareExchange:
    return {6, 6,
            Name + "(pointer, expected, value, weak, success, failure)"};
  case BuiltinFn::AtomicFence:
    return {1, 1, Name + "(order)"};
  case BuiltinFn::TargetVectorBytes:
    return {0, 0, Name + "()"};
  case BuiltinFn::Lanes:
    return {3, ~size_t(0), Name + "(op, n, operands...)"};
  }
  llvm_unreachable("unknown builtin");
}
} // namespace

Operand TypedChecker::builtin(BuiltinCallExpr *E) {
  BuiltinFn Fn = E->getFn();
  std::string Name = getBuiltinName(Fn);
  llvm::ArrayRef<Expr *> Args = E->getArgs();
  if (!expand(Args))
    return {};
  if (Usage U = usageOf(Fn); Args.size() < U.Least || Args.size() > U.Most) {
    S.error(E->getLoc(), "'" + Name + "' is called as '" + U.Form + "'",
            E->getRange());
    return invalid("a wrong number of arguments");
  }
  auto Gives = [&](QualType T, QualType Object,
                   llvm::ArrayRef<hir::Expr *> Made) {
    return llvm::is_contained(Made, nullptr)
               ? Operand()
               : typed(make<hir::Builtin>(Fn, Object, Out.list(Made), T,
                                          E->getLoc()),
                       E);
  };
  auto Wrong = [&](size_t I, const llvm::Twine &What) {
    S.error(Args[I]->getLoc(), What, Args[I]->getRange());
    return invalid("a wrong argument");
  };
  auto Count = [&](size_t I) {
    return initialize(check(Args[I]), Ctx.getBuiltinType(BuiltinTypeKind::Size),
                      ConversionSite::Argument);
  };
  // The T it is given in angle brackets.
  auto Written = [&](const char *Role) -> QualType {
    QualType T = S.resolveType(E->getTypeArg());
    if (!T || !(T->isVoid() || T->isReference()) || !Role)
      return T;
    S.error(E->getTypeArg()->getRange().Start,
            llvm::Twine(Role) + " of type '" + toString(T) + "'",
            E->getTypeArg()->getRange());
    return {};
  };
  if (Fn == BuiltinFn::Allocate) {
    QualType T = Written("cannot allocate memory for objects");
    return T ? Gives(Ctx.getPointerType(T.withoutConst()), T.withoutConst(),
                     Count(0))
             : invalid("no type to allocate");
  }
  if (Fn == BuiltinFn::SourceLocation) {
    // The address of the place, a constant in read-only data.
    const RecordDecl *R = S.sourceLocationClass(E);
    return R ? Gives(Ctx.getPointerType(R->getType().withConst()), {}, {})
             : Operand();
  }
  if (Fn == BuiltinFn::TargetOS || Fn == BuiltinFn::TargetArch) {
    // The numbers of std::os and std::arch.
    static const llvm::Triple Target(llvm::sys::getDefaultTargetTriple());
    unsigned Which = Fn == BuiltinFn::TargetOS ? (Target.isMacOSX()    ? 1
                                                  : Target.isOSLinux() ? 2
                                                                       : 0)
                     : Target.isAArch64()      ? 1
                     : Target.getArch() == llvm::Triple::x86_64 ? 2
                                                                : 0;
    return typed(make<hir::Int>(Which, Ctx.getInt32Type(), E->getLoc()), E);
  }
  if (Fn == BuiltinFn::TargetVectorBytes)
    return typed(make<hir::Int>(Ctx.VectorBytes,
                                Ctx.getBuiltinType(BuiltinTypeKind::Size),
                                E->getLoc()),
                 E);
  if (Fn == BuiltinFn::Lanes)
    return lanes(E, Args);
  if (Fn == BuiltinFn::CpuTicks || Fn == BuiltinFn::CpuTicksOrdered ||
      Fn == BuiltinFn::CpuTicksFrequency)
    return Gives(Ctx.getBuiltinType(BuiltinTypeKind::UInt64), {}, {});
  if (Fn == BuiltinFn::ArgumentText) {
    // A call gives it the text (passArgumentTexts). It is only empty where
    // the argument it is about is left out too.
    if (!isa<DeclRefExpr>(Args[0]))
      return Wrong(0, "'" + Name + "' takes the name of a parameter");
    return typed(
        make<hir::String>(hir::Kind::String, "",
                          Ctx.getPointerType(Ctx.getCharType().withConst()),
                          E->getLoc()),
        E);
  }

  // Argument I, a constant: a MemoryOrder that is one of Allowed.
  using enum MemoryOrder;
  auto Order = [&](size_t I,
                   std::initializer_list<MemoryOrder> Allowed) -> hir::Expr * {
    hir::Expr *V = value(adapt(check(Args[I]), Ctx.getInt32Type()));
    std::optional<llvm::APSInt> N =
        S.requireConstant(V, "the order of '" + Name + "'");
    if (!N)
      return nullptr;
    if (llvm::none_of(Allowed, [&](MemoryOrder O) { return *N == int(O); })) {
      Wrong(I, "'" + Name + "' cannot have this order");
      return nullptr;
    }
    return make<hir::Int>(N->getZExtValue(), Ctx.getInt32Type(), E->getLoc());
  };
  if (Fn == BuiltinFn::AtomicFence)
    return Gives(Ctx.getVoidType(), {},
                 Order(0, {Acquire, Release, AcqRel, SeqCst}));

  hir::Expr *First = adapt(check(Args[0]), {});
  if (!First)
    return {};
  if (Fn == BuiltinFn::BitCast) { // it reads the object, wherever that is
    QualType To = Written(nullptr), From = First->Ty.withoutConst();
    return To && S.checkBitCast(E, Args[0], From, To)
               ? Gives(To.withoutConst(), From, place(First))
               : invalid("no bytes to copy");
  }
  First = value(First);
  QualType T = First->Ty.withoutConst();
  std::string Not = ", not a '" + toString(T) + "'";
  QualType Pointee = T->isPointer() ? T->getPointee() : QualType();
  switch (Fn) {
  case BuiltinFn::Deallocate:
    if (!Pointee)
      return Wrong(0, "the first argument of '" + Name +
                          "' has to be a pointer to the memory" + Not);
    return Gives(Ctx.getVoidType(), Pointee, {First, Count(1)});
  case BuiltinFn::ConstructAt:
  case BuiltinFn::DestroyAt:
    if (!Pointee || Pointee->isVoid() || Pointee.isConst())
      return Wrong(0, "the first argument of '" + Name +
                          "' has to be a pointer to an object that is not "
                          "const" + Not);
    if (Fn == BuiltinFn::DestroyAt)
      return S.checkDestroy(Pointee, E->getLoc(), E->getRange())
                 ? Gives(Ctx.getVoidType(), Pointee, First)
                 : invalid("nothing may destroy it");
    // The new object is created exactly as "T{values...}" would be.
    return Gives(T, Pointee,
                 {First, createFrom(Pointee, Args.drop_front(),
                                    /*Parenthesized=*/false, E)});
  case BuiltinFn::IsWithinLifetime:
    if (!Pointee || Pointee->isVoid() || Pointee->isFunction())
      return Wrong(0, "the argument of '" + Name +
                          "' has to be a pointer to an object" + Not);
    return Gives(Ctx.getBoolType(), Pointee, First);
  case BuiltinFn::PopCount:
  case BuiltinFn::CountLeadingZeros:
  case BuiltinFn::CountTrailingZeros:
    if (!T->isInteger() || T->isSignedInteger())
      return Wrong(0, "'" + Name + "' takes an unsigned integer" + Not);
    return Gives(Ctx.getInt32Type(), T, First);
  case BuiltinFn::ByteSwap:
    if (!T->isInteger())
      return Wrong(0, "'" + Name + "' takes an integer" + Not);
    return Gives(T, T, First);
  case BuiltinFn::Sqrt:
  case BuiltinFn::Floor:
  case BuiltinFn::Ceil:
  case BuiltinFn::Trunc:
  case BuiltinFn::Round:
  case BuiltinFn::FAbs:
    if (!T->isFloating())
      return Wrong(0, "'" + Name + "' takes a float or a double" + Not);
    return Gives(T, T, First);
  case BuiltinFn::ToUnderlying:
    if (!T->isEnum())
      return Wrong(0, "'" + Name + "' takes a value of an enum" + Not);
    return typed(
        convertValue(First, T->getEnumDecl()->getUnderlyingType(), E->getLoc()),
        E);
  case BuiltinFn::MulHigh: {
    hir::Expr *Second = value(adapt(check(Args[1]), T));
    if (!Second)
      return {};
    QualType R = Second->Ty.withoutConst();
    for (size_t I : {0, 1})
      if (QualType Ty = I == 0 ? T : R;
          !Ty->isInteger() || Ty->isSignedInteger())
        return Wrong(I, "'" + Name + "' takes unsigned integers, not a '" +
                            toString(Ty) + "'");
    if (T != R) {
      S.error(E->getLoc(),
              "'" + Name + "' takes two unsigned integers of one type" + Not +
                  " and a '" + toString(R) + "'",
              E->getRange());
      return invalid("two types");
    }
    return Gives(T, T, {First, Second});
  }
  case BuiltinFn::AtomicLoad:
  case BuiltinFn::AtomicStore:
  case BuiltinFn::AtomicExchange:
  case BuiltinFn::AtomicFetchAdd:
  case BuiltinFn::AtomicFetchSub:
  case BuiltinFn::AtomicFetchAnd:
  case BuiltinFn::AtomicFetchOr:
  case BuiltinFn::AtomicFetchXor:
  case BuiltinFn::AtomicCompareExchange: {
    // What one instruction reads or writes whole.
    bool Counts = Fn >= BuiltinFn::AtomicFetchAdd &&
                  Fn <= BuiltinFn::AtomicFetchXor;
    if (!Pointee || (Pointee.isConst() && Fn != BuiltinFn::AtomicLoad) ||
        !(Pointee->isInteger() ||
          (!Counts && (Pointee->isBool() || Pointee->isChar() ||
                       Pointee->isEnum() || Pointee->isPointer()))))
      return Wrong(0, "the first argument of '" + Name +
                          "' has to be a pointer to " +
                          (Counts ? "an integer" : "an integer, a bool, a "
                                                   "char, an enum or a "
                                                   "pointer") +
                          Not);
    QualType V = Pointee.withoutConst();
    auto Value = [&](size_t I, QualType To) {
      return initialize(check(Args[I]), To, ConversionSite::Argument);
    };
    if (Fn == BuiltinFn::AtomicLoad)
      return Gives(V, V, {First, Order(1, {Relaxed, Acquire, SeqCst})});
    if (Fn == BuiltinFn::AtomicStore)
      return Gives(
          Ctx.getVoidType(), V,
          {First, Value(1, V), Order(2, {Relaxed, Release, SeqCst})});
    if (Fn != BuiltinFn::AtomicCompareExchange)
      return Gives(V, V,
                   {First, Value(1, V),
                    Order(2, {Relaxed, Acquire, Release, AcqRel, SeqCst})});
    hir::Expr *Weak = Value(3, Ctx.getBoolType());
    std::optional<llvm::APSInt> IsWeak =
        S.requireConstant(Weak, "whether '" + Name + "' is weak");
    if (!IsWeak)
      return {};
    return Gives(
        Ctx.getBoolType(), V,
        {First, Value(1, Ctx.getPointerType(V)), Value(2, V),
         make<hir::Int>(IsWeak->getZExtValue(), Ctx.getInt32Type(),
                        E->getLoc()),
         Order(4, {Relaxed, Acquire, Release, AcqRel, SeqCst}),
         Order(5, {Relaxed, Acquire, SeqCst})});
  }
  case BuiltinFn::Allocate:
  case BuiltinFn::SourceLocation:
  case BuiltinFn::BitCast:
  case BuiltinFn::AtomicFence:
  case BuiltinFn::ArgumentText:
  case BuiltinFn::TargetOS:
  case BuiltinFn::CpuTicks:
  case BuiltinFn::CpuTicksOrdered:
  case BuiltinFn::CpuTicksFrequency:
  case BuiltinFn::TargetVectorBytes:
  case BuiltinFn::Lanes:
  case BuiltinFn::TargetArch: // handled above
    break;
  }
  llvm_unreachable("unknown builtin");
}

// std::simd is written with this, and says what is wrong in its own words
// (its constraints); what is reported here is a mistake in the library.
Operand TypedChecker::lanes(BuiltinCallExpr *E, llvm::ArrayRef<Expr *> Args) {
  const QualType Int32 = Ctx.getInt32Type();
  auto Wrong = [&](const llvm::Twine &What) {
    S.error(E->getLoc(), "'__builtin_lanes': " + What, E->getRange());
    return invalid("lanes that do not fit together");
  };
  // Argument I, a constant from 0 to below End.
  auto Constant = [&](size_t I, uint64_t End) -> std::optional<uint64_t> {
    hir::Expr *V = value(adapt(check(Args[I]), {}));
    if (!V)
      return std::nullopt;
    std::optional<llvm::APSInt> N =
        S.requireConstant(V, "an argument of '__builtin_lanes'");
    if (!N)
      return std::nullopt;
    if (N->isNegative() || N->getZExtValue() >= End) {
      Wrong("argument " + llvm::Twine(I + 1) + " is out of range");
      return std::nullopt;
    }
    return N->getZExtValue();
  };
  std::optional<uint64_t> OpNumber = Constant(0, NumLaneOps);
  std::optional<uint64_t> N = OpNumber ? Constant(1, 65) : std::nullopt;
  if (!N)
    return {};
  using enum LaneOp;
  LaneOp Op = LaneOp(*OpNumber);
  Args = Args.drop_front(2);
  unsigned Least = Op >= Sum                                     ? 1
                   : Op <= FAbs || Op == Convert                 ? 2
                   : Op == Select                                ? 4
                                                                 : 3;
  if (*N == 0 || (Op == Permute ? Args.size() != 3 + *N : Args.size() != Least))
    return Wrong("a wrong number of operands");

  llvm::SmallVector<hir::Expr *, 8> Made = {
      make<hir::Int>(unsigned(Op), Int32, E->getLoc()),
      make<hir::Int>(*N, Int32, E->getLoc())};
  // What operand I points to: numbers, which are written if it is the first
  // of an operation that has a "to".
  auto Numbers = [&](size_t I, bool Writes = false) -> QualType {
    hir::Expr *V = value(adapt(check(Args[I]), {}));
    if (!V)
      return {};
    Made.push_back(V);
    QualType P = V->Ty->isPointer() ? V->Ty->getPointee() : QualType();
    if (P && P->isArithmetic() && !(Writes && P.isConst()))
      return P.withoutConst();
    Wrong("operand " + llvm::Twine(I + 1) + " is a '" + toString(V->Ty) + "'");
    return {};
  };
  auto Gives = [&](QualType T, QualType Object) {
    return typed(make<hir::Builtin>(BuiltinFn::Lanes, Object, Out.list(Made), T,
                                    E->getLoc()),
                 E);
  };
  auto IsMaskFor = [](QualType M, QualType T) {
    return M->isSignedInteger() &&
           getLayout(M).Size == getLayout(T).Size;
  };

  QualType To = Numbers(0, /*Writes=*/Op < Sum);
  if (!To)
    return {};
  bool Float = To->isFloating();
  switch (Op) {
  case Sum:
  case Min:
  case Max:
  case AllOf:
  case AnyOf:
    return Float ? Wrong("an operation on integers") : Gives(To, To);
  case Bits:
    return To->isSignedInteger()
               ? Gives(Ctx.getBuiltinType(BuiltinTypeKind::UInt64), To)
               : Wrong("a mask has signed integers");
  case Splat: {
    hir::Expr *X = initialize(check(Args[1]), To, ConversionSite::Argument);
    if (!X)
      return {};
    Made.push_back(X);
    return Gives(Ctx.getVoidType(), To);
  }
  default:
    break;
  }

  QualType A = Numbers(1);
  if (!A)
    return {};
  auto Same = [&](QualType X) { return X.getType() == To.getType(); };
  bool Fits = false;
  switch (Op) {
  case Equal:
  case Less:
  case LessEqual: {
    QualType B = Numbers(2);
    if (!B)
      return {};
    Fits = A.getType() == B.getType() && IsMaskFor(To, A);
    break;
  }
  case Select: {
    QualType X = Numbers(2), Y = X ? Numbers(3) : QualType();
    if (!Y)
      return {};
    Fits = Same(X) && Same(Y) && IsMaskFor(A, To);
    break;
  }
  case DotAdd: {
    QualType B = Numbers(2);
    if (!B)
      return {};
    Fits = *N <= 16 && To->isInteger() && To->getIntegerWidth() == 32 &&
           A->isInteger() && A->getIntegerWidth() == 8 && B->isInteger() &&
           B->getIntegerWidth() == 8;
    break;
  }
  case Shl:
  case Shr: {
    hir::Expr *X = initialize(check(Args[2]), Int32, ConversionSite::Argument);
    if (!X)
      return {};
    Made.push_back(X);
    Fits = Same(A) && !Float;
    break;
  }
  case Permute: {
    std::optional<uint64_t> Size = Constant(2, 129);
    if (!Size)
      return {};
    Made.push_back(make<hir::Int>(*Size, Int32, E->getLoc()));
    for (size_t I = 3; I != Args.size(); ++I) {
      std::optional<uint64_t> Index = Constant(I, *Size);
      if (!Index)
        return {};
      Made.push_back(make<hir::Int>(*Index, Int32, E->getLoc()));
    }
    Fits = Same(A);
    break;
  }
  case Convert:
    Fits = true;
    break;
  case Copy:
  case Neg:
    Fits = Same(A);
    break;
  case Not:
    Fits = Same(A) && !Float;
    break;
  case Sqrt:
  case Floor:
  case Ceil:
  case Trunc:
  case Round:
  case FAbs:
    Fits = Same(A) && Float;
    break;
  default: {
    QualType B = Numbers(2);
    if (!B)
      return {};
    bool OnFloats = Op == Add || Op == Sub || Op == Mul || Op == Div;
    Fits = Same(A) && Same(B) && (Float ? OnFloats : Op != Div);
    break;
  }
  }
  // The type of what is worked on; that of "to" is the pointer's.
  return Fits ? Gives(Ctx.getVoidType(), A)
              : Wrong("operands of types that do not go together");
}

//===----------------------------------------------------------------------===//
// Packs
//===----------------------------------------------------------------------===//

Operand TypedChecker::packIndex(PackIndexExpr *E) {
  // "args...[I]", or "t.elems...[I]".
  const PackDecl *Pack = nullptr;
  llvm::StringRef Name;
  if (const auto *Ref = dyn_cast<DeclRefExpr>(E->getPack())) {
    Name = Ref->getName();
    Pack = S.findPack(Name);
  } else {
    auto *M = cast<MemberExpr>(E->getPack());
    Name = M->getName();
    hir::Expr *Object = objectOf(M);
    if (!Object)
      return {};
    Pack = Object->Ty->getRecordDecl()->findFieldPack(Name);
  }
  std::optional<unsigned> I = S.checkPackIndexValue(E, Name, Pack);
  if (!I)
    return {};
  // The name, where the pack stands for that element.
  S.PackIndices.push_back({Pack, *I});
  Operand O = check(E->getPack());
  S.PackIndices.pop_back();
  O.Syntax = E;
  return O;
}

Operand TypedChecker::fold(FoldExpr *E) {
  Expr *Pattern = E->getPattern(), *Whole = E->getInit();
  bool PackOnLeft = E->isPackOnLeft();
  llvm::SmallVector<const PackDecl *, 2> Packs;
  unsigned Size = 0;
  if (!E->isSideOpen()) {
    if (!S.findPacks(E->getPacks(), E->getCandidates(), E->getOpLoc(), Packs,
                     Size))
      return invalid("an expansion with an error");
  } else {
    // "(a + ... + b)" where neither side names a pack of the template: the
    // side with a member pack in it is the one that is expanded.
    if (!S.collectPacks({}, E->getCandidates(), E->getOpLoc(), Packs, Size))
      return invalid("an expansion with an error");
    if (Packs.empty()) {
      std::swap(Pattern, Whole);
      PackOnLeft = false;
      if (!S.findPacks({}, E->getInitCandidates(), E->getOpLoc(), Packs, Size))
        return invalid("an expansion with an error");
    }
  }
  llvm::ArrayRef<const PackDecl *> Kept =
      Ctx.copyArray<const PackDecl *>(Packs);
  llvm::SmallVector<Expr *, 8> Elements;
  for (unsigned K = 0; K != Size; ++K)
    Elements.push_back(Ctx.create<PackElementExpr>(Pattern, Kept, K));

  if (!E->getOp()) {
    // "(f(args), ...)": each element in turn, for what it does.
    QualType Void = Ctx.getVoidType();
    if (Elements.empty())
      return typed(make<hir::Simple>(hir::Kind::Zero, Void, E->getLoc()), E);
    llvm::SmallVector<hir::Expr *, 4> Steps;
    for (Expr *Element : Elements)
      Steps.push_back(discarded(Element));
    return llvm::is_contained(Steps, nullptr)
               ? Operand()
               : typed(make<hir::Sequence>(Out.list(Steps), Void,
                                           Category::Value, E->getLoc()),
                       E);
  }

  // Written out as the expression it stands for, which is then checked like
  // one written by hand.
  BinaryOp Op = *E->getOp();
  if (Elements.empty() && !Whole) {
    // Nothing to combine: only "and" and "or" have an answer for that.
    if (Op != BinaryOp::LogicalAnd && Op != BinaryOp::LogicalOr) {
      S.error(E->getOpLoc(),
              "this fold has no elements: the parameter pack is empty here, "
              "and only '&&' and '||' have a value for that; give a starting "
              "value, as in '(args + ... + 0)'",
              E->getRange());
      return invalid("a fold of nothing");
    }
    Whole = Ctx.create<BoolLiteral>(Op == BinaryOp::LogicalAnd, E->getRange());
  }
  auto Combine = [&](Expr *L, Expr *R) -> Expr * {
    return Ctx.create<BinaryExpr>(Op, L, R, E->getOpLoc(), E->getRange());
  };
  if (PackOnLeft) {
    // a0 + (a1 + (a2 + init))
    for (Expr *Element : llvm::reverse(Elements))
      Whole = Whole ? Combine(Element, Whole) : Element;
  } else {
    // ((init + a0) + a1) + a2
    for (Expr *Element : Elements)
      Whole = Whole ? Combine(Whole, Element) : Element;
  }
  return settle(check(Whole));
}

//===----------------------------------------------------------------------===//
// try, lambdas
//===----------------------------------------------------------------------===//

Operand TypedChecker::attempt(TryExpr *E) {
  hir::Expr *Object = adapt(check(E->getOperand()), {});
  TryInfo Calls;
  if (!Object ||
      !S.findTry(E, Object->Ty, Object->Cat == Category::Place, Calls))
    return {};
  S.Body->HasTry = true;
  return typed(make<hir::Try>(place(Object), Ctx.create<TryInfo>(Calls),
                              Calls.ValueTy,
                              Calls.ValueTy->isVoid() ? Category::Value
                              : Calls.Moves           ? Category::Given
                                                      : Category::Place,
                              E->getLoc()),
               E);
}

Operand TypedChecker::lambda(LambdaExpr *E) {
  // Its class was made where the lambda is declared; here an object of it
  // is, with a value for each thing it captures.
  QualType T = S.checkLambda(E);
  if (!T)
    return invalid("no closure type");
  llvm::SMLoc Loc = E->getLoc();
  llvm::SmallVector<hir::Expr *, 4> Members;
  for (const ClosureCapture &C : T->getRecordDecl()->getClosure()->Captures) {
    QualType Ty = C.Field->getType();
    auto Variable = [&](QualType T) {
      return variable(C.Source, T, Loc);
    };
    hir::Expr *V = nullptr;
    switch (C.TheKind) {
    case ClosureCapture::Copy:
      V = C.Init ? initializer(const_cast<Expr *>(C.Init), Ty)
                 : value(Variable(Ty));
      break;
    case ClosureCapture::Ref: // the member is a pointer
      V = C.Init ? adapt(check(const_cast<Expr *>(C.Init)), {})
                 : Variable(Ty->getPointee());
      V = V ? make<hir::AddrOf>(V, Ty, Loc) : nullptr;
      break;
    case ClosureCapture::This:
      V = thisPointer(E);
      break;
    case ClosureCapture::CopyThis:
      V = value(thisObject(E));
      break;
    }
    if (!V)
      return {};
    Members.push_back(V);
  }
  return typed(make<hir::Aggregate>(hir::Kind::Aggregate, Out.list(Members),
                                    Loc, T, Loc),
               E);
}
