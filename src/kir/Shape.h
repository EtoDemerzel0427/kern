// What an object is made of, for the interpreter's memory (Memory.h).
#ifndef KERN_KIR_SHAPE_H
#define KERN_KIR_SHAPE_H

#include "ast/Scalar.h"
#include "ast/Type.h"
#include "llvm/ADT/DenseMap.h"
#include "llvm/ADT/SmallVector.h"

#include <memory>
#include <vector>

namespace kern {

class RecordDecl;

namespace kir {

/// The values an object of a type holds, laid out one after the other in
/// cells. A single value takes one cell. The parts of a class and the
/// elements of an array follow each other; a class or an array without any
/// takes one all the same, so that every object is somewhere. A union has a
/// cell that says which member it holds, and then room for each of them:
/// what is in one member is never mistaken for another.
struct Shape {
  enum Kind : uint8_t { Scalar, Record, Union, Array };
  struct Part {
    const Shape *S;
    /// The first cell, counted from that of the object.
    uint64_t At;
  };

  Kind K = Scalar;
  /// A class that is a base of a bigger object: it has no room for its
  /// virtual bases, which the whole object holds after its own members.
  bool IsBase = false;
  /// Whether there is a union, or a mutable member, in it.
  bool HasUnion = false;
  bool HasMutable = false;
  /// Of a single value.
  Format Fmt;
  /// The type; for an array, of its elements.
  QualType Ty;
  uint64_t Cells = 1;

  /// Of a class or union: a part for each member, then for a whole object
  /// one for each virtual base (RecordDecl::getVirtualBases). The member
  /// that names a virtual base is a part with nothing in it.
  const RecordDecl *R = nullptr;
  llvm::SmallVector<Part, 4> Parts;
  /// Of an array.
  const Shape *Elem = nullptr;
  uint64_t Count = 0;

  bool isScalar() const { return K == Scalar; }
  bool isArray() const { return K == Array; }
  bool isUnion() const { return K == Union; }
  /// A class, which may be a union.
  bool isRecord() const { return K == Record || K == Union; }

  /// Which part or element cell Cell of the object is in. In an array
  /// without elements, 0.
  uint64_t partAt(uint64_t Cell) const {
    if (isArray())
      return Elem->Cells == 1 ? Cell : Cell / Elem->Cells;
    return Parts.size() == 1 ? 0 : memberAt(Cell);
  }
  Part part(uint64_t Index) const {
    return isArray() ? Part{Elem, Index * Elem->Cells} : Parts[Index];
  }
  uint64_t size() const { return isArray() ? Count : Parts.size(); }
  /// Whether a part is a base.
  bool isBasePart(uint64_t Index) const;

private:
  uint64_t memberAt(uint64_t Cell) const;
};

/// The shapes of the types of one computation.
class Shapes {
public:
  const Shape *of(QualType T, bool IsBase = false);
  const Shape *array(QualType Elem, uint64_t Count);

private:
  const Shape *record(QualType T, bool IsBase);
  const Shape *keep(Shape S) {
    All.push_back(std::make_unique<Shape>(std::move(S)));
    return All.back().get();
  }
  std::vector<std::unique_ptr<Shape>> All;
  /// By the type, and whether it is const and whether it is a base.
  llvm::DenseMap<std::pair<const Type *, unsigned>, const Shape *> Known;
  llvm::DenseMap<std::pair<const Shape *, uint64_t>, const Shape *> Arrays;
};

} // namespace kir
} // namespace kern

#endif
