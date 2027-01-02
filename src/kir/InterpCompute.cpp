// The constant interpreter: what gives a value for values. The rules are
// those of ast/Scalar.h.
#include "ast/Decl.h"
#include "kir/InterpImpl.h"
#include "llvm/ADT/bit.h"

#include <cmath>

using namespace kern;
using namespace kern::kir;
using llvm::APFloat;

Operation Interp::operationOf(const Frame &Fr, const Inst &I) const {
  // Which operand names a second type depends on the instruction.
  uint32_t Other = 0;
  switch (I.Opcode) {
  case Op::Convert:
  case Op::PopCount:
  case Op::CountLeadingZeros:
  case Op::CountTrailingZeros:
    Other = I.B;
    break;
  case Op::Shl:
  case Op::Shr:
    Other = I.C;
    break;
  default:
    break;
  }
  return {I.Opcode, Fr.type(I), Fr.format(I), Fr.C->Formats[Other]};
}

bool Interp::stops(const Operation &O, scalar::Stop Why, uint64_t R) {
  switch (Why) {
  case scalar::Stop::No:
    return true;
  case scalar::Stop::DividesByZero:
    return Report.fail(O.What == Op::Div
                           ? "divides by zero"
                           : "takes a remainder of a division by zero");
  case scalar::Stop::NegativeCount:
    return Report.fail("shifts by " +
                       llvm::Twine(scalar::toSigned(R, O.Other)) +
                       ", a negative amount");
  case scalar::Stop::CountTooBig:
    return Report.fail("shifts by " + llvm::Twine(R) + " bits, and '" +
                       toString(O.Ty) + "' has only " +
                       llvm::Twine(unsigned(O.F.Width)));
  }
  llvm_unreachable("unknown reason");
}

/// The high half of the product.
static uint64_t multiplyHigh(uint64_t L, uint64_t R, Format F) {
  llvm::APInt A(2 * F.Width, L), B(2 * F.Width, R);
  if (F.Signed) {
    A = llvm::APInt(F.Width, L).sext(2 * F.Width);
    B = llvm::APInt(F.Width, R).sext(2 * F.Width);
  }
  return (A * B).extractBitsAsZExtValue(F.Width, F.Width);
}

bool Interp::compute(const Operation &O, const Datum &L, const Datum &R,
                     Datum &Out) {
  if (O.What == Op::Convert)
    return convert(O, L, Out);
  if (O.F.isFloat())
    return computeFloat(O, L.Bits, R.Bits, Out);
  if (O.F.isAddress())
    return comparePointers(O.What, L.Ptr, R.Ptr, Out);
  const Format F = O.F;
  const uint64_t A = L.Bits, B = R.Bits;
  uint64_t V = 0;
  scalar::Stop Why = scalar::Stop::No;
  switch (O.What) {
  case Op::Add: V = scalar::add(A, B, F); break;
  case Op::Sub: V = scalar::subtract(A, B, F); break;
  case Op::Mul: V = scalar::multiply(A, B, F); break;
  case Op::MulHigh: V = multiplyHigh(A, B, F); break;
  case Op::Div: Why = scalar::divide(A, B, F, V); break;
  case Op::Rem: Why = scalar::remainder(A, B, F, V); break;
  case Op::Shl: Why = scalar::shiftLeft(A, F, B, O.Other, V); break;
  case Op::Shr: Why = scalar::shiftRight(A, F, B, O.Other, V); break;
  case Op::And: V = A & B; break;
  case Op::Or: V = A | B; break;
  case Op::Xor: V = A ^ B; break;
  case Op::Neg: V = scalar::subtract(0, A, F); break;
  case Op::Not: V = scalar::wrap(~A, F); break;
  case Op::Lt: V = scalar::less(A, B, F); break;
  case Op::Gt: V = scalar::less(B, A, F); break;
  case Op::Le: V = !scalar::less(B, A, F); break;
  case Op::Ge: V = !scalar::less(A, B, F); break;
  case Op::Eq: V = A == B; break;
  case Op::Ne: V = A != B; break;
  case Op::PopCount: V = llvm::popcount(A); break;
  // Of 64 bits, the ones above the number are 0 too.
  case Op::CountLeadingZeros:
    V = llvm::countl_zero(A) - (64 - O.Other.Width);
    break;
  case Op::CountTrailingZeros:
    V = A ? llvm::countr_zero(A) : O.Other.Width;
    break;
  case Op::ByteSwap: V = llvm::byteswap(A) >> (64 - F.Width); break;
  default:
    return Report.fail("does an operation on integers that the interpreter "
                       "does not know");
  }
  Out = Datum(V);
  return Why == scalar::Stop::No || stops(O, Why, B);
}

bool Interp::computeFloat(const Operation &O, uint64_t L, uint64_t R,
                          Datum &Out) {
  constexpr APFloat::roundingMode Nearest = APFloat::rmNearestTiesToEven;
  APFloat A = scalar::toFloat(L, O.F);
  auto Other = [&] { return scalar::toFloat(R, O.F); };
  auto Is = [&](bool V) {
    Out = Datum(uint64_t(V));
    return true;
  };
  switch (O.What) {
  case Op::Add: A.add(Other(), Nearest); break;
  case Op::Sub: A.subtract(Other(), Nearest); break;
  case Op::Mul: A.multiply(Other(), Nearest); break;
  case Op::Div: A.divide(Other(), Nearest); break;
  case Op::Rem: A.mod(Other()); break;
  case Op::Neg: A.changeSign(); break;
  case Op::FAbs: A.clearSign(); break;
  // False if either is a NaN, but for !=.
  case Op::Lt: return Is(A < Other());
  case Op::Gt: return Is(A > Other());
  case Op::Le: return Is(A <= Other());
  case Op::Ge: return Is(A >= Other());
  case Op::Eq: return Is(A == Other());
  case Op::Ne: return Is(A != Other());
  case Op::Floor: A.roundToIntegral(APFloat::rmTowardNegative); break;
  case Op::Ceil: A.roundToIntegral(APFloat::rmTowardPositive); break;
  case Op::Trunc: A.roundToIntegral(APFloat::rmTowardZero); break;
  case Op::Round: A.roundToIntegral(APFloat::rmNearestTiesToAway); break;
  case Op::Sqrt:
    // The square root is exactly rounded, so the compiler's machine gives
    // the same bits as the program's. The sign of the NaN of a negative
    // number is what differs between machines; here it is positive.
    if (A.isNegative() && !A.isZero() && !A.isNaN())
      A = APFloat::getQNaN(A.getSemantics());
    else if (!A.isNaN())
      A = O.F.Width == 32 ? APFloat(std::sqrt(A.convertToFloat()))
                          : APFloat(std::sqrt(A.convertToDouble()));
    break;
  default:
    return Report.fail("does an operation on floating-point numbers that the "
                       "interpreter does not know");
  }
  Out = Datum(scalar::fromFloat(A));
  return true;
}

bool Interp::convert(const Operation &O, const Datum &V, Datum &Out) {
  if (O.F.isAddress() && O.Other.isAddress()) {
    Out = V;
    return true;
  }
  if (O.F.isAddress() || O.Other.isAddress())
    return Report.fail("converts between a pointer and an integer, which is "
                       "not known while compiling");
  Out = Datum(scalar::convert(V.Bits, O.Other, O.F));
  return true;
}

//===----------------------------------------------------------------------===//
// Comparing pointers
//===----------------------------------------------------------------------===//

bool Interp::canCompareEqual(const Pointer &L, const Pointer &R) {
  if (L.Alloc == R.Alloc)
    return true;
  // What a reference or 'this' is bound to may be any object, or a part of
  // one.
  auto IsUnknown = [&](const Pointer &P) {
    return P.isObject() && Mem[P.Alloc].isUnknownIdentity();
  };
  if (IsUnknown(L) || IsUnknown(R)) {
    Report.fail("compares the address of " + Report.describe(L) + " with " +
                (R.isNull() ? "" : "the address of ") + Report.describe(R) +
                ", and whether they are the same object is not known while "
                "compiling");
    Report.noteDeclared(Mem[IsUnknown(L) ? L.Alloc : R.Alloc]);
    return false;
  }
  // One past the end of an object may or may not be where another object
  // starts: C++ leaves the answer open, so it is no constant.
  if (!L.isObject() || !R.isObject() ||
      (!Memory::isPastEnd(L) && !Memory::isPastEnd(R)))
    return true;
  const Pointer &End = Memory::isPastEnd(L) ? L : R;
  return Report.fail("compares the address one past the end of " +
                     std::string(End.Depth ? "an array in " : "") +
                     Mem[End.Alloc].Name.str() +
                     " with the address of another object, and C++ leaves "
                     "open whether they are equal");
}

bool Interp::comparePointers(Op O, const Pointer &L, const Pointer &R,
                             Datum &Out) {
  if (O == Op::Eq || O == Op::Ne) {
    if (!canCompareEqual(L, R))
      return false;
    Out = Datum(uint64_t(Mem.isSameAddress(L, R) == (O == Op::Eq)));
    return true;
  }
  std::optional<int> Order = Mem.order(L, R);
  if (!Order)
    return Report.fail("compares the order of pointers to different objects, "
                       "which is not known while compiling");
  Out = Datum(uint64_t(O == Op::Lt   ? *Order < 0
                       : O == Op::Gt ? *Order > 0
                       : O == Op::Le ? *Order <= 0
                                     : *Order >= 0));
  return true;
}

//===----------------------------------------------------------------------===//
// Several numbers at once
//===----------------------------------------------------------------------===//

bool Interp::readLanes(const Pointer &P, unsigned N, QualType T, Format F,
                       std::vector<Datum> &Out) {
  Out.resize(N);
  Pointer At;
  for (unsigned K = 0; K != N; ++K)
    if (!offset(P, K, At) || !load(At, T, F, Out[K]))
      return false;
  return true;
}

bool Interp::writeLanes(const Pointer &P, QualType T, Format F,
                        llvm::ArrayRef<Datum> Values) {
  Pointer At;
  for (unsigned K = 0; K != Values.size(); ++K)
    if (!offset(P, K, At) || !store(At, T, F, Values[K]))
      return false;
  return true;
}

/// The instruction that does for one number what How does for each; Invalid
/// if there is none.
static Op forOne(LaneOp How) {
  switch (How) {
  case LaneOp::Neg: return Op::Neg;
  case LaneOp::Not: return Op::Not;
  case LaneOp::Sqrt: return Op::Sqrt;
  case LaneOp::Floor: return Op::Floor;
  case LaneOp::Ceil: return Op::Ceil;
  case LaneOp::Trunc: return Op::Trunc;
  case LaneOp::Round: return Op::Round;
  case LaneOp::FAbs: return Op::FAbs;
  case LaneOp::Add: return Op::Add;
  case LaneOp::Sub: return Op::Sub;
  case LaneOp::Mul: return Op::Mul;
  case LaneOp::Div: return Op::Div;
  case LaneOp::And: return Op::And;
  case LaneOp::Or: return Op::Or;
  case LaneOp::Xor: return Op::Xor;
  case LaneOp::MulHigh: return Op::MulHigh;
  case LaneOp::Shl: return Op::Shl;
  case LaneOp::Shr: return Op::Shr;
  case LaneOp::Equal: return Op::Eq;
  case LaneOp::Less: return Op::Lt;
  case LaneOp::LessEqual: return Op::Le;
  case LaneOp::Convert: return Op::Convert;
  default: return Op::Invalid;
  }
}

/// One number for all of V, for Sum and what follows it.
static uint64_t reduce(LaneOp How, llvm::ArrayRef<Datum> V, Format F) {
  uint64_t X = How == LaneOp::Bits ? 0 : V[0].Bits;
  for (unsigned K = 0; K != V.size(); ++K) {
    uint64_t Y = V[K].Bits;
    switch (How) {
    case LaneOp::Sum: X = K ? scalar::add(X, Y, F) : X; break;
    case LaneOp::Min: X = scalar::less(Y, X, F) ? Y : X; break;
    case LaneOp::Max: X = scalar::less(X, Y, F) ? Y : X; break;
    case LaneOp::AllOf: X &= Y; break;
    case LaneOp::AnyOf: X |= Y; break;
    default: X |= (Y >> (F.Width - 1) & 1) << K; break; // Bits
    }
  }
  return X;
}

// Each lane by itself, with the operation for one number where there is one,
// so that the two cannot give different answers.
bool Interp::lanes(Frame &Fr, const Inst &I, Datum &Out) {
  const LaneOperands L = Fr.F->getLanes(I);
  const QualType From = Fr.F->getType(L.From), To = Fr.F->getType(L.To);
  const Format FromF = Fr.C->Formats[L.From], ToF = Fr.C->Formats[L.To];
  const unsigned N = L.Lanes;
  // All is read before anything is written.
  std::vector<Datum> A, B, C, Z(N);
  auto Read = [&](size_t Operand, unsigned Count, std::vector<Datum> &Into) {
    return readLanes(Fr.pointer(L.Values[Operand]), Count, From, FromF, Into);
  };
  auto Write = [&](llvm::ArrayRef<Datum> Values) {
    return writeLanes(Fr.pointer(L.Values[0]), To, ToF, Values);
  };

  switch (L.How) {
  case LaneOp::Splat:
    return Write(std::vector<Datum>(N, Fr.Regs[L.Values[1]]));
  case LaneOp::Copy:
    return Read(1, N, A) && Write(A);
  case LaneOp::Select:
    // Chosen by numbers of type From; the others are of type To.
    if (!Read(1, N, A) ||
        !readLanes(Fr.pointer(L.Values[2]), N, To, ToF, B) ||
        !readLanes(Fr.pointer(L.Values[3]), N, To, ToF, C))
      return false;
    for (unsigned K = 0; K != N; ++K)
      Z[K] = A[K].Bits >> (FromF.Width - 1) & 1 ? B[K] : C[K];
    return Write(Z);
  case LaneOp::Permute:
    if (!Read(1, L.Indices[0], A))
      return false;
    for (unsigned K = 0; K != N; ++K)
      Z[K] = A[L.Indices[1 + K]];
    return Write(Z);
  case LaneOp::DotAdd: {
    Format Second = FromF;
    Second.Signed = L.Indices[0];
    Format Wide{Format::Int, 32, true};
    if (!readLanes(Fr.pointer(L.Values[0]), N, To, ToF, C) ||
        !Read(1, 4 * N, A) || !Read(2, 4 * N, B))
      return false;
    for (unsigned K = 0; K != 4 * N; ++K)
      C[K / 4] = Datum(scalar::add(
          C[K / 4].Bits,
          scalar::multiply(scalar::convert(A[K].Bits, FromF, Wide),
                           scalar::convert(B[K].Bits, Second, Wide), Wide),
          Wide));
    return Write(C);
  }
  case LaneOp::Sum:
  case LaneOp::Min:
  case LaneOp::Max:
  case LaneOp::AllOf:
  case LaneOp::AnyOf:
  case LaneOp::Bits:
    if (!Read(0, N, A))
      return false;
    Out = Datum(reduce(L.How, A, FromF));
    return true;
  default:
    break;
  }

  Operation One{forOne(L.How), From, FromF, FromF};
  bool Shift = One.What == Op::Shl || One.What == Op::Shr;
  bool Compares =
      One.What == Op::Eq || One.What == Op::Lt || One.What == Op::Le;
  bool Two = L.Values.size() > 2 && !Shift;
  if (One.What == Op::Convert) {
    One.Ty = To;
    One.F = ToF;
  }
  if (!Read(1, N, A) || (Two && !Read(2, N, B)))
    return false;
  if (Shift) {
    B.assign(N, Fr.Regs[L.Values[2]]);
    One.Other = Fr.C->Formats[Fr.F->getInst({L.Values[2]}).Ty];
  }
  B.resize(N);
  for (unsigned K = 0; K != N; ++K) {
    if (!compute(One, A[K], B[K], Z[K]))
      return false;
    if (Compares) // a mask: every bit of the answer
      Z[K] = Datum(Z[K].Bits ? scalar::wrap(~uint64_t(0), ToF) : 0);
  }
  return Write(Z);
}
