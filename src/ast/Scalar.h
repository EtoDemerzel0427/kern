// What operations on single values give (spec §4): the rules for
// arithmetic, comparison and conversion, in one place for everything that
// computes while compiling.
#ifndef KERN_AST_SCALAR_H
#define KERN_AST_SCALAR_H

#include "ast/Type.h"
#include "llvm/ADT/APFloat.h"
#include "llvm/Support/MathExtras.h"

#include <cstdint>

namespace kern {

/// How a value of a type that is not a class or an array is represented.
struct Format {
  enum Kind : uint8_t { None, Int, Float, Address };
  Kind K = None;
  /// In bits. A bool has one.
  uint8_t Width = 0;
  bool Signed = false;

  /// An enum is its underlying integer, a reference an address. None for a
  /// class, an array, void and no type.
  static Format of(QualType T);

  bool isInt() const { return K == Int; }
  bool isFloat() const { return K == Float; }
  bool isAddress() const { return K == Address; }
  bool operator==(const Format &) const = default;
};

/// Values are passed as 64 bits: an integer of format F zero-extended,
/// whether it is signed or not; a floating-point number as its bits.
namespace scalar {

/// The low bits of V that an integer of format F has.
inline uint64_t wrap(uint64_t V, Format F) {
  return V & llvm::maskTrailingOnes<uint64_t>(F.Width);
}
inline int64_t toSigned(uint64_t V, Format F) {
  return llvm::SignExtend64(V, F.Width);
}
inline bool isNegative(uint64_t V, Format F) {
  return F.Signed && toSigned(V, F) < 0;
}

/// Integers wrap around, signed ones too (spec §4.2).
inline uint64_t add(uint64_t L, uint64_t R, Format F) { return wrap(L + R, F); }
inline uint64_t subtract(uint64_t L, uint64_t R, Format F) {
  return wrap(L - R, F);
}
inline uint64_t multiply(uint64_t L, uint64_t R, Format F) {
  return wrap(L * R, F);
}

/// Why an operation has no value: it stops the program.
enum class Stop : uint8_t {
  No,
  DividesByZero,
  /// The count of a shift.
  NegativeCount,
  CountTooBig,
};
/// INT_MIN / -1 wraps around, and INT_MIN % -1 is 0.
Stop divide(uint64_t L, uint64_t R, Format F, uint64_t &Out);
Stop remainder(uint64_t L, uint64_t R, Format F, uint64_t &Out);
/// Count has a format of its own.
Stop shiftLeft(uint64_t V, Format F, uint64_t Count, Format CountF,
               uint64_t &Out);
Stop shiftRight(uint64_t V, Format F, uint64_t Count, Format CountF,
                uint64_t &Out);

inline bool less(uint64_t L, uint64_t R, Format F) {
  return F.Signed ? toSigned(L, F) < toSigned(R, F) : L < R;
}

/// Between integers and floating-point numbers. To a bool: whether V is not
/// zero. A floating-point number that does not fit an integer becomes the
/// nearest one that does, and a NaN 0.
uint64_t convert(uint64_t V, Format From, Format To);

const llvm::fltSemantics &semanticsOf(Format F);
llvm::APFloat toFloat(uint64_t Bits, Format F);
inline uint64_t fromFloat(const llvm::APFloat &V) {
  return V.bitcastToAPInt().getZExtValue();
}

} // namespace scalar
} // namespace kern

#endif
