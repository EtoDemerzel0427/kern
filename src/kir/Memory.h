// The memory of the constant interpreter (Interp.h).
//
// It holds objects, not bytes, which is what lets the interpreter tell
// apart what C++ requires a constant evaluation to reject: reading past the
// end of an array, reading a value that was never written, using an object
// after its lifetime, reading a member of a union that is not the one it
// holds.
//
// An allocation (a local variable, memory from std::allocate, a constant, a
// string literal) is one object and the objects in it: an array of cells,
// one for each single value (Shape.h). A pointer is the allocation, a cell,
// and how deep in the nest of objects there the one it points to is: a class
// and its first member begin in the same cell, one deeper than the other.
//
// A cell also knows how much of that nest there is. An object can only be
// within its lifetime if the one around it is, so that is one number: from
// which depth on there is nothing. So whether an object may be used is a
// question about the one cell it begins in, however deep it is.
//
// Memory knows nothing of instructions or messages: what cannot be done is
// a Fault, and InterpReport puts it into words.
#ifndef KERN_KIR_MEMORY_H
#define KERN_KIR_MEMORY_H

#include "kir/KIR.h"
#include "kir/Shape.h"
#include "llvm/ADT/DenseMap.h"
#include "llvm/ADT/DenseSet.h"
#include "llvm/Support/Allocator.h"
#include "llvm/Support/SMLoc.h"

#include <array>
#include <cstring>
#include <optional>
#include <string>
#include <vector>

namespace kern {

struct ConstValue;

namespace kir {

/// The address of an object, or of a function, or null.
struct Pointer {
  /// 0 for null.
  uint32_t Alloc = 0;
  /// How many objects are around the one it points to.
  uint16_t Depth = 0;
  /// If it is past the end of an object, 1 + the depth of that one; Cell and
  /// Depth are then those of that object, for an array of its last element
  /// (or of something in it). Otherwise 0.
  uint16_t End = 0;
  /// The cell the object begins in. For a function, its declaration.
  uint64_t Cell = 0;

  static constexpr uint32_t FunctionAlloc = ~0u;
  static Pointer to(uint32_t Alloc) { return {Alloc, 0, 0, 0}; }
  static Pointer toFunction(const FunctionDecl *F) {
    return {FunctionAlloc, 0, 0, uint64_t(reinterpret_cast<uintptr_t>(F))};
  }
  bool isNull() const { return Alloc == 0; }
  bool isFunction() const { return Alloc == FunctionAlloc; }
  bool isObject() const { return !isNull() && !isFunction(); }
  const FunctionDecl *getFunction() const {
    return isFunction() ? reinterpret_cast<const FunctionDecl *>(
                              static_cast<uintptr_t>(Cell))
                        : nullptr;
  }
  bool operator==(const Pointer &) const = default;
};

/// A single value. Which of the two it is, its type says (Format). All bits
/// zero is the value zero of any type.
union Datum {
  /// As the functions of scalar:: take it.
  uint64_t Bits;
  Pointer Ptr;

  Datum() : Ptr() {}
  Datum(uint64_t Bits) : Ptr() { this->Bits = Bits; }
  Datum(const Pointer &P) : Ptr(P) {}
};
static_assert(sizeof(Datum) == 16);

/// What a cell knows of the objects it is in, beside the value.
class CellState {
public:
  enum Reason : uint8_t {
    /// Memory from std::allocate, before std::construct_at.
    NotCreated,
    /// The lifetime is over.
    Ended,
    /// A member of a union that holds another, or none.
    Inactive,
  };
  /// All are there, and the innermost has no value yet, or has one.
  static CellState empty() { return CellState(0); }
  static CellState set() { return CellState(1); }
  /// There are Depth objects, and nothing in the last of them.
  static CellState missing(unsigned Depth, Reason Why) {
    return CellState(uint16_t(FirstMissing + Depth * 4 + Why));
  }
  CellState() = default;

  bool isSet() const { return V == 1; }
  bool isMissing() const { return V >= FirstMissing; }
  /// Whether the object at Depth is there.
  bool has(unsigned Depth) const { return !isMissing() || Depth < depth(); }
  /// Of one with something missing.
  unsigned depth() const { return (V - FirstMissing) / 4; }
  Reason reason() const { return Reason((V - FirstMissing) % 4); }

private:
  static constexpr uint16_t FirstMissing = 4;
  explicit CellState(uint16_t V) : V(V) {}
  uint16_t V = 0;
};

/// What an object is called in messages. Kept as it is found: a name is
/// wanted for few of the objects a computation makes.
struct ObjectName {
  enum Style : uint8_t { Plain, Quoted, BoundTo, ReferredTo, TableOf };
  llvm::StringRef Text;
  Style How = Plain;
  std::string str() const;
};

/// What an object from outside the computation is there. All null for one
/// that the computation made.
struct Source {
  /// A variable whose value is not a constant: any use is an error.
  const VarDecl *NotConstant = nullptr;
  /// An object of the code around the computation (Op::Unknown): it can
  /// be named, not read or written; for a reference or 'this', which
  /// object it is is not known either (C++23 P2280).
  const UnknownRef *Unknown = nullptr;
  /// The object of a variable that lives as long as the program, which a
  /// constant can hold the address of (ConstValue::Address): one at
  /// namespace scope or of a class, or with BoundTemporary the temporary a
  /// constant reference is bound to.
  const VarDecl *Var = nullptr;
  /// Or the object of a static local variable.
  const StaticLocalRef *Static = nullptr;
  /// Or a constant object without a name made from this value
  /// (Op::ConstObject, ConstValue::Object).
  const ConstValue *Unnamed = nullptr;
  QualType UnnamedType;
  /// Var is a reference, and this the temporary it is bound to.
  bool BoundTemporary = false;
  /// A local constexpr variable of the code a constant expression is in
  /// (Op::LocalConst).
  bool LocalConstant = false;
};

/// A computation makes one for each local variable each time control gets to
/// it, and keeps it to the end, so that the address of one that is gone is
/// known to be that. So it is small, and what few of them have is elsewhere:
/// Source, and the classes that decide virtual calls (Dynamic).
struct Allocation {
  /// Temporary is a Local that holds a temporary object.
  enum Origin : uint8_t { Local, Temporary, Heap, Constant, String, Result };
  Origin Kind = Local;
  bool Alive = true;
  bool ReadOnly = false;
  /// A const variable, in whose storage no other object may be created
  /// (C++ [basic.life]/10). Not ReadOnly: its value is not a constant,
  /// and it is still written while it is made.
  bool Const = false;
  /// Its value is being worked out: the computation is the one that gives
  /// it. Its address can be taken, as in C++ ("constexpr Node n{&n};"), but
  /// there is nothing to read yet.
  bool Pending = false;
  bool HasDynamics = false;
  /// The state of an object of one cell.
  CellState OneState;

  const Shape *S = nullptr;
  /// S->Cells of each; null for an object that has no value here
  /// (isOpaque, Pending), and one that is gone.
  Datum *Values = nullptr;
  CellState *States = nullptr;
  const Source *From = &Inside;

  /// For messages: what it is ("'x'") and where it was made.
  ObjectName Name;
  llvm::SMLoc Loc;

  /// The value of an object of one cell.
  Datum OneValue;

  /// Whether the computation may use the object only as an object: name
  /// it, its members and bases, call member functions on it.
  bool isOpaque() const { return From->NotConstant || From->Unknown; }
  /// Whether which object it is is not known: it may be a part of a
  /// bigger one, of a class derived from its type.
  bool isUnknownIdentity() const {
    return From->Unknown && From->Unknown->TheKind != UnknownRef::Object;
  }

  static const Source Inside;
};
static_assert(std::is_trivially_destructible_v<Allocation>);

/// Which class decides virtual calls through the parts of a whole object
/// of a class with virtual functions: for each node of its subobject
/// graph (Subobjects.h), the object whose class does, as (node, class);
/// null class for none yet. SetVPtr and SetVPtrVTT set it for every node
/// of their class's graph, virtual bases included: while a base is
/// constructed, it decides for its part, as the construction tables do.
struct Dynamic {
  uint64_t Cell;
  unsigned Depth;
  llvm::SmallVector<std::pair<int, const RecordDecl *>, 2> Owners;
};

/// An object, found by its address.
struct Place {
  Allocation *A = nullptr;
  const Shape *S = nullptr;
  uint64_t Cell = 0;
  unsigned Depth = 0;
  /// The object around it, null for a whole allocation, and which part of
  /// that it is.
  const Shape *Parent = nullptr;
  uint64_t ParentCell = 0;
  uint64_t Index = 0;

  Datum &value() const { return A->Values[Cell]; }
  CellState &state() const { return A->States[Cell]; }
};

/// What is to be done with an object.
enum class Access : uint8_t {
  Read,
  Write,
  /// An object begins there. The one that was there may be missing; those
  /// around it may not.
  Create,
  /// It has to be there, whatever it holds: it ends, or is asked about.
  Examine,
  /// It is named, a member function is called on it. What has no value
  /// here (Allocation::isOpaque) can still be used so.
  Use,
};

/// Why an object cannot be accessed.
struct Fault {
  enum Kind : uint8_t {
    Null,
    Function,
    /// Source::Unknown and NotConstant, Allocation::Pending and ReadOnly.
    Unknown,
    NotConstant,
    Pending,
    ReadOnly,
    /// The allocation is gone.
    Gone,
    Ended,
    NotCreated,
    PastArray,
    PastObject,
    /// Member is not the one the union holds: that is Active, or null.
    Inactive,
    /// Member, of a constant, is mutable.
    Mutable,
  };
  Kind Why = Null;
  Pointer At;
  /// Ended, NotCreated: the whole object, not a part of it.
  bool Whole = false;
  const FieldDecl *Member = nullptr;
  const FieldDecl *Active = nullptr;
};

/// An object as an element of the array it is in. One that is in none counts
/// as an array of one.
struct Element {
  bool InArray;
  uint64_t Index, Count;
  /// The first element, and the cells of each.
  uint64_t First, Cells;
};

class Memory {
public:
  Memory();
  ~Memory();
  Memory(const Memory &) = delete;
  Memory &operator=(const Memory &) = delete;

  Shapes Types;

  //===--- Allocations --------------------------------------------------===//

  /// Most cells an allocation can have.
  static constexpr uint64_t MaxCells = uint64_t(1) << 24;
  /// An object whose parts are there and have no value yet. It has to have
  /// at most MaxCells.
  uint32_t allocate(Allocation::Origin Kind, const Shape *S, ObjectName Name,
                    llvm::SMLoc Loc);
  /// Only the address of one.
  uint32_t allocateOpaque(Allocation::Origin Kind, const Shape *S,
                          ObjectName Name, llvm::SMLoc Loc);
  /// No element of A, an array, is there yet.
  void leaveEmpty(Allocation &A) {
    std::fill_n(A.States, A.S->Cells,
                CellState::missing(1, CellState::NotCreated));
  }
  /// Gives an allocateOpaque its cells, empty.
  void fill(Allocation &A);
  Allocation &operator[](uint32_t Id) const {
    return Chunks[Id / ChunkSize][Id % ChunkSize];
  }
  /// A.From, to say what A is.
  Source &describe(Allocation &A);
  uint32_t size() const { return Count; }
  /// How many allocations of Kind Heap are alive.
  uint32_t getNumHeap() const { return NumHeap; }
  /// The lifetime of the object in allocation Id is over, or its memory is
  /// given back.
  void kill(uint32_t Id);

  //===--- Addresses ----------------------------------------------------===//

  /// Where P, the address of an object, points.
  Place locate(const Pointer &P) const { return locate(P, P.Depth); }
  /// The object around it, or itself, that is Depth deep.
  Place locate(const Pointer &P, unsigned Depth) const {
    Allocation &A = (*this)[P.Alloc];
    Place L{&A, A.S};
    while (L.Depth != Depth)
      L = partOf(L, L.S->partAt(P.Cell - L.Cell));
    return L;
  }
  /// The address of part Index of the object at P; none if it has no such
  /// part, which the program can only get by going through void*.
  std::optional<Pointer> part(const Pointer &P, uint64_t Index) const;
  /// The address of the object around the one at P, which has one.
  Pointer around(const Pointer &P) const;
  Element elementOf(const Pointer &P) const;
  /// P, which E is of, moved to element Index of the same array; that can
  /// be the end.
  static Pointer moved(const Pointer &P, const Element &E, uint64_t Index);
  /// Whether P points one past the end of an object or an array.
  static bool isPastEnd(const Pointer &P) { return P.End == P.Depth + 1; }

  /// The way from the allocation down to the object: the index of a part or
  /// an element at each step, for an array maybe one past the last. As a
  /// constant has it (ConstValue::Path), with PastEnd for the end of an
  /// object that is in no array.
  void getPath(const Pointer &P, llvm::SmallVectorImpl<uint32_t> &Path,
               bool &PastEnd) const;
  std::optional<Pointer> follow(uint32_t Alloc, llvm::ArrayRef<uint32_t> Path,
                                bool PastEnd) const;

  /// Whether two addresses of objects are the same in the program: a class
  /// and its first member, the members of a union, the end of a member and
  /// the next one.
  bool isSameAddress(const Pointer &L, const Pointer &R) const;
  /// Less than, equal to or greater than 0 as L is before, at or after R by
  /// the rules of C++ ([expr.rel]); none if they leave it open.
  std::optional<int> order(const Pointer &L, const Pointer &R) const;

  //===--- Objects ------------------------------------------------------===//

  /// The object at P, if How can be done with it; otherwise false, and
  /// fault() says why not. To create a member of a union makes it the one
  /// the union holds.
  bool access(const Pointer &P, Access How, Place &Out) {
    if (!P.isObject()) [[unlikely]]
      return accessSpecial(P, How, Out);
    const Allocation &A = (*this)[P.Alloc];
    if (!A.States || A.ReadOnly) [[unlikely]]
      return accessSpecial(P, How, Out);
    Out = locate(P);
    if (P.End || A.States[P.Cell].isMissing()) [[unlikely]]
      return accessMissing(P, How);
    return true;
  }
  const Fault &fault() const { return LastFault; }

  /// What is at P is a new object, or none any more, without running
  /// anything.
  void begin(const Place &P);
  void end(const Place &P);
  void zero(const Place &P);
  void copy(const Place &To, const Place &From);
  /// Member Index of the union at P is the one it holds now, without a
  /// value; the lifetime of the one before is over.
  void activate(const Place &P, unsigned Index);
  /// The member it holds, or -1.
  static int getActive(const Place &P) { return int(P.value().Bits) - 1; }
  /// Part Index of the object at P.
  static Place partOf(const Place &P, uint64_t Index) {
    Shape::Part Q = P.S->part(Index);
    return {P.A,     Q.S, P.Cell + Q.At, P.Depth + 1,
            P.S, P.Cell, Index};
  }

  /// Of the whole object at P; null if it has none. Made if asked for,
  /// without owners.
  Dynamic *getDynamic(const Place &P, bool Make = false);

private:
  bool refuse(Fault::Kind Why, const Pointer &P);
  /// access() for what is not simply there.
  bool accessSpecial(const Pointer &P, Access How, Place &Out);
  bool accessMissing(const Pointer &P, Access How);
  /// The first mutable member the object holds, in it or in its parts.
  static const FieldDecl *findMutable(const Place &P);
  /// Where P points in its allocation, in bytes, by the layout the program
  /// has. None if that is not known: P passes through a virtual base of a
  /// base, or an object that is not there.
  std::optional<uint64_t> byteOffset(const Pointer &P) const;
  bool isSameUnionStart(const Pointer &L, const Pointer &R) const;
  static void setStates(const Place &P, CellState S);
  void dropDynamics(const Place &P);
  void giveStorage(Allocation &A);
  void takeStorage(Allocation &A);

  /// The allocations, and the values of those that have few cells.
  llvm::BumpPtrAllocator Arena;
  static constexpr uint32_t ChunkSize = 32;
  std::vector<Allocation *> Chunks;
  uint32_t Count = 0, NumHeap = 0;
  /// Storage of dead allocations for the next ones, by how many cells.
  static constexpr uint64_t MaxSpare = 64;
  std::array<std::vector<void *>, MaxSpare + 1> Spare;
  /// Storage of those alive that have more.
  llvm::DenseSet<void *> Large;
  llvm::DenseMap<const Allocation *, llvm::SmallVector<Dynamic, 1>> Dynamics;
  Fault LastFault;
};

} // namespace kir
} // namespace kern

#endif
