#include "ast/Scalar.h"
#include "llvm/ADT/APSInt.h"

using namespace kern;
using llvm::APFloat;
using llvm::APInt;

Format Format::of(QualType T) {
  T = getRepresentation(T);
  if (!T)
    return {};
  if (T->isBool())
    return {Int, 1, false};
  if (T->isInteger() || T->isChar())
    return {Int, uint8_t(T->getIntegerWidth()), T->isSignedInteger()};
  if (T->isFloating())
    return {Float, uint8_t(T->isBuiltin(BuiltinTypeKind::Float) ? 32 : 64),
            true};
  if (T->isPointer() || T->isReference() || T->isNullPtr())
    return {Address, 64, false};
  return {};
}

scalar::Stop scalar::divide(uint64_t L, uint64_t R, Format F, uint64_t &Out) {
  if (R == 0)
    return Stop::DividesByZero;
  if (!F.Signed)
    Out = L / R;
  else if (toSigned(R, F) == -1)
    Out = subtract(0, L, F);
  else
    Out = wrap(uint64_t(toSigned(L, F) / toSigned(R, F)), F);
  return Stop::No;
}

scalar::Stop scalar::remainder(uint64_t L, uint64_t R, Format F,
                               uint64_t &Out) {
  if (R == 0)
    return Stop::DividesByZero;
  if (!F.Signed)
    Out = L % R;
  else if (toSigned(R, F) == -1)
    Out = 0;
  else
    Out = wrap(uint64_t(toSigned(L, F) % toSigned(R, F)), F);
  return Stop::No;
}

static scalar::Stop checkCount(Format F, uint64_t Count, Format CountF) {
  if (Count < F.Width)
    return scalar::Stop::No;
  return scalar::isNegative(Count, CountF) ? scalar::Stop::NegativeCount
                                           : scalar::Stop::CountTooBig;
}

scalar::Stop scalar::shiftLeft(uint64_t V, Format F, uint64_t Count,
                               Format CountF, uint64_t &Out) {
  Stop Why = checkCount(F, Count, CountF);
  if (Why == Stop::No)
    Out = wrap(V << Count, F);
  return Why;
}

scalar::Stop scalar::shiftRight(uint64_t V, Format F, uint64_t Count,
                                Format CountF, uint64_t &Out) {
  Stop Why = checkCount(F, Count, CountF);
  if (Why == Stop::No)
    Out = F.Signed ? wrap(uint64_t(toSigned(V, F) >> Count), F) : V >> Count;
  return Why;
}

uint64_t scalar::convert(uint64_t V, Format From, Format To) {
  if (From.isInt() && To.isInt()) {
    if (To.Width == 1)
      return V != 0;
    return wrap(From.Signed ? uint64_t(toSigned(V, From)) : V, To);
  }
  if (From.isInt()) {
    APFloat R(semanticsOf(To));
    R.convertFromAPInt(APInt(From.Width, V), From.Signed,
                       APFloat::rmNearestTiesToEven);
    return fromFloat(R);
  }
  APFloat F = toFloat(V, From);
  if (To.isFloat()) {
    bool LosesInfo;
    F.convert(semanticsOf(To), APFloat::rmNearestTiesToEven, &LosesInfo);
    return fromFloat(F);
  }
  if (To.Width == 1)
    return !F.isZero();
  if (F.isNaN())
    return 0;
  // Out of range, this gives the nearest integer that is in it.
  llvm::APSInt R(To.Width, /*isUnsigned=*/!To.Signed);
  bool Exact;
  F.convertToInteger(R, APFloat::rmTowardZero, &Exact);
  return R.getZExtValue();
}

const llvm::fltSemantics &scalar::semanticsOf(Format F) {
  return F.Width == 32 ? APFloat::IEEEsingle() : APFloat::IEEEdouble();
}

APFloat scalar::toFloat(uint64_t Bits, Format F) {
  return APFloat(semanticsOf(F), APInt(F.Width, Bits));
}
