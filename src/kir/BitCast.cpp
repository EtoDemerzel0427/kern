// std::bit_cast while compiling: an object is taken apart into bytes, and
// another is put together from them.
#include "ast/Decl.h"
#include "ast/RecordLayout.h"
#include "kir/ConstMemory.h"

using namespace kern;
using namespace kern::kir;

namespace {
/// A byte of an object: its value, if it has one (not padding, not part of a
/// value never set).
struct Byte {
  uint8_t V = 0;
  bool Known = false;
};

/// Puts an object together.
struct Maker {
  QualType To, From;
  llvm::ArrayRef<Byte> Bytes;
  InterpReport &Report;

  /// Gives the object at P the value of the bytes at Offset. False after a
  /// failure: a value would be made of bytes without one, or a bool of a byte
  /// other than 0 and 1. Path names it as a member of the whole ("" for
  /// that).
  bool make(const Place &P, uint64_t Offset, const std::string &Path);
  bool makeValue(const Place &P, uint64_t Offset, const std::string &Path);
};
} // namespace

/// Calls Each with every part of the object at P, its offset in bytes and
/// its member, null for an element, until one returns false.
template <typename Fn> static bool forEachPart(const Place &P, Fn Each) {
  if (P.S->isArray()) {
    uint64_t Step = getLayout(P.S->Ty).Size;
    for (uint64_t I = 0; I != P.S->Count; ++I)
      if (!Each(Memory::partOf(P, I), I * Step, nullptr))
        return false;
    return true;
  }
  const RecordLayout &L = getRecordLayout(P.S->R);
  for (const FieldDecl *F : P.S->R->getFields())
    if (!F->takesNoRoom() && !Each(Memory::partOf(P, F->getIndex()),
                                   L.FieldOffsets[F->getIndex()], F))
      return false;
  return true;
}

static void takeApart(const Place &P, uint64_t Offset,
                      llvm::MutableArrayRef<Byte> Out) {
  if (!P.S->isScalar()) {
    forEachPart(P, [&](const Place &Q, uint64_t At, const FieldDecl *) {
      takeApart(Q, Offset + At, Out);
      return true;
    });
    return;
  }
  if (!P.state().isSet())
    return;
  // The targets are little-endian: the lowest byte comes first.
  uint64_t Size = getLayout(P.S->Ty).Size;
  for (uint64_t B = 0; B != Size; ++B)
    Out[Offset + B] = {uint8_t(P.value().Bits >> B * 8), true};
}

bool Maker::makeValue(const Place &P, uint64_t Offset,
                      const std::string &Path) {
  QualType T = getRepresentation(P.S->Ty);
  auto What = [&] {
    if (Path.empty())
      return "a '" + toString(P.S->Ty) + "'";
    return "member '" + Path + "' of a '" + toString(To) + "'" +
           (T->isBool() ? ", a bool," : "");
  };
  uint64_t Bits = 0;
  uint64_t Size = getLayout(T).Size;
  for (uint64_t B = 0; B != Size; ++B) {
    const Byte &Got = Bytes[Offset + B];
    if (Got.Known) {
      Bits |= uint64_t(Got.V) << B * 8;
      continue;
    }
    // A byte that holds no value may go to a byte, as C++ allows.
    if (T->isBuiltin(BuiltinTypeKind::UInt8)) {
      P.state() = CellState::empty();
      return true;
    }
    return Report.fail("makes " + What() + " with 'std::bit_cast' from byte " +
                       llvm::Twine(Offset + B) + " of a '" + toString(From) +
                       "', which holds no value: it is padding, or a part of "
                       "a member never given one. Only a 'uint8_t' can be "
                       "made from such a byte");
  }
  if (T->isBool() && Bits > 1)
    return Report.fail("makes " + What() + " with 'std::bit_cast' from the "
                       "byte " + llvm::Twine(Bits) + ": a bool is 0 or 1");
  P.value() = Datum(Bits);
  P.state() = CellState::set();
  return true;
}

bool Maker::make(const Place &P, uint64_t Offset, const std::string &Path) {
  if (P.S->isScalar())
    return makeValue(P, Offset, Path);
  return forEachPart(P, [&](const Place &Q, uint64_t At, const FieldDecl *F) {
    if (!F)
      return make(Q, Offset + At, Path + "[" + std::to_string(Q.Index) + "]");
    // A base is not named: its members are, as if they were the object's.
    if (F->isBase())
      return make(Q, Offset + At, Path);
    return make(Q, Offset + At,
                (Path.empty() ? "" : Path + ".") + F->getName().str());
  });
}

/// Why an object of type T cannot be taken apart into bytes or put together
/// from them, or empty. Path names the member of T at fault ("p",
/// "inner.p").
static std::string whyNot(QualType T, std::string &Path) {
  if (Format F = Format::of(T); F.isInt() || F.isFloat())
    return {};
  if (T->isArray())
    return whyNot(T->getElementType(), Path);
  if (!T->isRecord())
    return "is a pointer, and the address an object will have is not known "
           "while compiling";
  const RecordDecl *R = T->getRecordDecl();
  if (R->isUnion())
    return "is a union, whose bytes C++ does not let code that runs while "
           "compiling take apart or put together";
  for (const FieldDecl *F : R->getFields()) {
    std::string Inner;
    std::string Why = whyNot(F->getType(), Inner);
    if (Why.empty())
      continue;
    Path = F->isBase() ? Inner
                       : F->getName().str() + (Inner.empty() ? "" : ".") +
                             Inner;
    return Why;
  }
  return {};
}

bool kir::canBitCast(QualType To, QualType From, InterpReport &Report) {
  for (QualType T : {From, To}) {
    std::string Path;
    std::string Why = whyNot(T, Path);
    if (!Why.empty())
      return Report.fail(
          "uses 'std::bit_cast' " +
          llvm::Twine(T == From ? "on" : "to make") + " a '" + toString(T) +
          "', which code that runs while compiling cannot do: " +
          (Path.empty() ? std::string("it") : "its member '" + Path + "'") +
          " " + Why);
  }
  return true;
}

bool kir::bitCast(const Place &To, QualType T, const Place &From,
                  QualType FromT, InterpReport &Report) {
  std::vector<Byte> Bytes(getLayout(FromT).Size);
  takeApart(From, 0, Bytes);
  return Maker{T, FromT, Bytes, Report}.make(To, 0, "");
}
