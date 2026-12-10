#ifndef KERN_AST_RECORDLAYOUT_H
#define KERN_AST_RECORDLAYOUT_H

#include "llvm/ADT/SmallVector.h"

#include <cstdint>
#include <utility>

namespace kern {

class FieldDecl;
class RecordDecl;

/// Where everything in an object of a class is (spec §5.7): the rules of
/// the Itanium C++ ABI, as clang applies them for the target, so that
/// sizeof, alignof and offsets are those clang gives the same class.
///
///  - The class's own pointer to a table, if it has one, is at offset 0,
///    before every base. The primary base (the first base that is not
///    virtual and has a pointer, or else a virtual base that is nothing
///    but a pointer) is at offset 0 and shares it.
///  - The other bases, then the members, each at the first offset after
///    the data so far that suits its alignment. The data so far ends
///    before the tail padding of a base (or of a [[no_unique_address]]
///    member), so the next member may go there; not after a base that is
///    trivial and standard-layout (a C++11 POD), or, outside Apple's
///    arm64 ABI, a C++03 POD.
///  - A class without data (an empty class) takes no room as a base or a
///    [[no_unique_address]] member: it goes at offset 0 when no other
///    object of its class is there, which C++ forbids.
///  - The virtual bases last, each once.
struct RecordLayout {
  /// The whole object.
  uint64_t Size = 0;
  uint64_t Align = 1;
  /// How much of it is data: what a copy has to copy. Past it, as a base
  /// or a [[no_unique_address]] member, may be members of the object it
  /// is in. Size, for a POD.
  uint64_t DataSize = 0;
  /// The object as a base: without its virtual bases, and without its
  /// tail padding (unless it is a POD).
  uint64_t NVSize = 0;
  uint64_t NVAlign = 1;
  /// The primary base, when it is not virtual: the member that holds it.
  const FieldDecl *PrimaryBaseField = nullptr;
  /// The primary base, when it is virtual.
  const RecordDecl *PrimaryVirtualBase = nullptr;
  /// Whether the pointer to the table at offset 0 belongs to this class,
  /// not to a primary base that is not virtual.
  bool HasVPtr = false;
  bool IsEmpty = false;
  bool IsPOD = false;
  /// For each member (bases first): its offset. 0 for a virtual base,
  /// which is elsewhere.
  llvm::SmallVector<uint64_t, 8> FieldOffsets;
  /// Where each virtual base is in a whole object.
  llvm::SmallVector<std::pair<const RecordDecl *, uint64_t>, 2> VBaseOffsets;

  const RecordDecl *getPrimaryBase() const;
  uint64_t getVBaseOffset(const RecordDecl *V) const;
};

/// The layout of R, once its members and its table are known.
const RecordLayout &getRecordLayout(const RecordDecl *R);

/// The primary base of R, if any, and whether it is virtual. It does not
/// depend on R's own table, only on its bases: semantic analysis needs it
/// to build that table.
const RecordDecl *findPrimaryBase(const RecordDecl *R, bool *IsVirtual);

/// Whether a class with nothing but a pointer to a table could share it
/// with a class that derives from it virtually.
bool isNearlyEmpty(const RecordDecl *R);

} // namespace kern

#endif
