#include "kir/Memory.h"
#include "ast/Decl.h"
#include "ast/RecordLayout.h"
#include "llvm/ADT/STLExtras.h"
#include "llvm/Support/MemAlloc.h"

using namespace kern;
using namespace kern::kir;

std::string ObjectName::str() const {
  switch (How) {
  case Plain:
    break;
  case Quoted:
    return "'" + Text.str() + "'";
  case BoundTo:
    return "the temporary bound to '" + Text.str() + "'";
  case ReferredTo:
    return "the object '" + Text.str() + "' refers to";
  case TableOf:
    return "the VTT of '" + Text.str() + "'";
  }
  return Text.str();
}

//===----------------------------------------------------------------------===//
// Allocations
//===----------------------------------------------------------------------===//

const Source Allocation::Inside;

Memory::Memory() { allocateOpaque(Allocation::Local, nullptr, {}, {}); }

Memory::~Memory() {
  for (void *Block : Large)
    std::free(Block);
}

// More than one cell: the values, then the states, in one block.
void Memory::giveStorage(Allocation &A) {
  uint64_t N = A.S->Cells;
  assert(N <= MaxCells && "too big to have storage");
  if (N == 1) {
    A.Values = &A.OneValue;
    A.States = &A.OneState;
    return;
  }
  size_t Size = N * (sizeof(Datum) + sizeof(CellState));
  void *Block;
  if (N > MaxSpare) {
    Block = llvm::safe_malloc(Size);
    Large.insert(Block);
  } else if (!Spare[N].empty()) {
    Block = Spare[N].back();
    Spare[N].pop_back();
  } else {
    Block = Arena.Allocate(Size, alignof(Datum));
  }
  A.Values = static_cast<Datum *>(Block);
  A.States = reinterpret_cast<CellState *>(A.Values + N);
}

void Memory::takeStorage(Allocation &A) {
  if (A.Values && A.Values != &A.OneValue) {
    if (A.S->Cells <= MaxSpare) {
      Spare[A.S->Cells].push_back(A.Values);
    } else {
      Large.erase(A.Values);
      std::free(A.Values);
    }
  }
  A.Values = nullptr;
  A.States = nullptr;
}

uint32_t Memory::allocateOpaque(Allocation::Origin Kind, const Shape *S,
                                ObjectName Name, llvm::SMLoc Loc) {
  if (Count % ChunkSize == 0)
    Chunks.push_back(Arena.Allocate<Allocation>(ChunkSize));
  Allocation &A = *new (&(*this)[Count]) Allocation();
  A.Kind = Kind;
  A.S = S;
  A.Name = Name;
  A.Loc = Loc;
  NumHeap += Kind == Allocation::Heap;
  return Count++;
}

uint32_t Memory::allocate(Allocation::Origin Kind, const Shape *S,
                          ObjectName Name, llvm::SMLoc Loc) {
  uint32_t Id = allocateOpaque(Kind, S, Name, Loc);
  fill((*this)[Id]);
  return Id;
}

void Memory::fill(Allocation &A) {
  giveStorage(A);
  begin({&A, A.S});
}

void Memory::kill(uint32_t Id) {
  Allocation &A = (*this)[Id];
  NumHeap -= A.Alive && A.Kind == Allocation::Heap;
  A.Alive = false;
  if (A.HasDynamics) {
    Dynamics.erase(&A);
    A.HasDynamics = false;
  }
  takeStorage(A);
}

Source &Memory::describe(Allocation &A) {
  if (A.From == &Allocation::Inside)
    A.From = new (Arena.Allocate<Source>()) Source();
  return const_cast<Source &>(*A.From);
}

//===----------------------------------------------------------------------===//
// Addresses
//===----------------------------------------------------------------------===//

Place Memory::locate(const Pointer &P, unsigned Depth) const {
  Allocation &A = (*this)[P.Alloc];
  Place L{&A, A.S};
  while (L.Depth != Depth)
    L = partOf(L, L.S->partAt(P.Cell - L.Cell));
  return L;
}

std::optional<Pointer> Memory::part(const Pointer &P, uint64_t Index) const {
  Place L = locate(P);
  // The first element of an array without any is its end.
  if (L.S->isArray() && Index == L.S->Count) {
    Pointer Q = P;
    ++Q.Depth;
    if (!Q.End)
      Q.End = Q.Depth + 1;
    Q.Cell += Index ? (Index - 1) * L.S->Elem->Cells : 0;
    return Q;
  }
  if (L.S->isScalar() || Index >= L.S->size())
    return std::nullopt;
  Pointer Q = P;
  ++Q.Depth;
  Q.Cell += L.S->part(Index).At;
  return Q;
}

Pointer Memory::around(const Pointer &P) const {
  Pointer Q = P;
  Q.Cell = locate(P).ParentCell;
  --Q.Depth;
  if (isPastEnd(P))
    Q.End = 0;
  return Q;
}

Element Memory::elementOf(const Pointer &P) const {
  Place L = locate(P);
  bool End = isPastEnd(P);
  if (!L.Parent || !L.Parent->isArray())
    return {false, End, 1, P.Cell, 0};
  return {true, L.Parent->Count ? L.Index + End : 0, L.Parent->Count,
          L.ParentCell, L.S->Cells};
}

Pointer Memory::moved(const Pointer &P, const Element &E, uint64_t Index) {
  Pointer Q = P;
  if (isPastEnd(P))
    Q.End = 0;
  if (Index == E.Count) {
    if (!Q.End)
      Q.End = Q.Depth + 1;
    Index = Index ? Index - 1 : 0;
  }
  Q.Cell = E.First + Index * E.Cells;
  return Q;
}

void Memory::getPath(const Pointer &P, llvm::SmallVectorImpl<uint32_t> &Path,
                     bool &PastEnd) const {
  const Allocation &A = (*this)[P.Alloc];
  const Shape *S = A.S;
  uint64_t Cell = P.Cell;
  PastEnd = P.End != 0;
  for (unsigned Depth = 1; Depth <= P.Depth; ++Depth) {
    uint64_t Index = S->partAt(Cell);
    Shape::Part Q = S->part(Index);
    if (S->isArray() && P.End == Depth + 1) {
      Index += S->Count != 0;
      PastEnd = false;
    }
    Path.push_back(uint32_t(Index));
    Cell -= Q.At;
    S = Q.S;
  }
}

std::optional<Pointer> Memory::follow(uint32_t Alloc,
                                      llvm::ArrayRef<uint32_t> Path,
                                      bool PastEnd) const {
  Pointer P = Pointer::to(Alloc);
  for (uint32_t Index : Path) {
    std::optional<Pointer> Q = part(P, Index);
    if (!Q)
      return std::nullopt;
    P = *Q;
  }
  if (PastEnd)
    P.End = P.Depth + 1;
  return P;
}

std::optional<uint64_t> Memory::byteOffset(const Pointer &P) const {
  Allocation &A = (*this)[P.Alloc];
  // Something around it is gone.
  if (A.States)
    if (CellState S = A.States[P.Cell];
        S.isMissing() && S.reason() != CellState::Inactive &&
        S.depth() < P.Depth)
      return std::nullopt;
  Place L{&A, A.S};
  uint64_t At = 0;
  while (L.Depth != P.Depth) {
    uint64_t Index = L.S->partAt(P.Cell - L.Cell);
    if (L.S->isArray()) {
      At += Index * getLayout(L.S->Ty).Size;
    } else {
      const RecordLayout &Layout = getRecordLayout(L.S->R);
      llvm::ArrayRef<FieldDecl *> Fields = L.S->R->getFields();
      if (Index < Fields.size()) {
        if (Fields[Index]->isVirtualBase())
          return std::nullopt;
        At += Layout.FieldOffsets[Index];
      } else {
        // A virtual base, after the members of the whole object.
        At += Layout.getVBaseOffset(L.S->Parts[Index].S->R);
      }
    }
    L = partOf(L, Index);
  }
  if (P.End && P.End != P.Depth + 1)
    return std::nullopt;
  // The end of an array without elements is its start.
  if (P.End && !(L.Parent && L.Parent->isArray() && L.Parent->Count == 0)) {
    if (L.S->isArray())
      return std::nullopt;
    At += getLayout(L.S->Ty).Size;
  }
  return At;
}

bool Memory::isSameUnionStart(const Pointer &L, const Pointer &R) const {
  if (L.End || R.End)
    return false;
  Place A{&(*this)[L.Alloc], (*this)[L.Alloc].S}, B = A;
  // Down to where the ways part.
  while (A.Depth != L.Depth && B.Depth != R.Depth && A.Cell == B.Cell) {
    Place NextA = partOf(A, A.S->partAt(L.Cell - A.Cell));
    Place NextB = partOf(B, B.S->partAt(R.Cell - B.Cell));
    if (NextA.Cell != NextB.Cell) {
      if (!A.S->isUnion())
        return false;
      // The rest: from the member into element 0 of arrays only.
      auto AtStart = [&](Place P, const Pointer &To) {
        while (P.Depth != To.Depth) {
          if (!P.S->isArray() || To.Cell - P.Cell >= P.S->Elem->Cells)
            return false;
          P = partOf(P, 0);
        }
        return true;
      };
      return AtStart(NextA, L) && AtStart(NextB, R);
    }
    A = NextA;
    B = NextB;
  }
  return false;
}

bool Memory::isSameAddress(const Pointer &L, const Pointer &R) const {
  if (L == R)
    return true;
  if (L.Alloc != R.Alloc || !L.isObject())
    return false;
  // Elements of one array, as in most loops.
  if (L.Depth == R.Depth && L.Depth) {
    Element A = elementOf(L), B = elementOf(R);
    if (A.InArray && B.InArray && A.First == B.First && A.Cells == B.Cells &&
        A.Count == B.Count)
      return A.Index == B.Index;
  }
  if (isSameUnionStart(L, R))
    return true;
  std::optional<uint64_t> A = byteOffset(L);
  return A && A == byteOffset(R);
}

// Elements of one array by index; members of one object (not a union), and
// anything in them, by the order the members are declared in, unless a
// member takes no space; an object before one past its end. Anything else,
// bases included, has no order C++ promises.
std::optional<int> Memory::order(const Pointer &L, const Pointer &R) const {
  if (!L.isObject() || L.Alloc != R.Alloc)
    return std::nullopt;
  if (L == R || isSameUnionStart(L, R))
    return 0;
  llvm::SmallVector<uint32_t, 8> LP, RP;
  bool LEnd, REnd;
  getPath(L, LP, LEnd);
  getPath(R, RP, REnd);
  size_t K = 0;
  Place P{&(*this)[L.Alloc], (*this)[L.Alloc].S};
  while (K < LP.size() && K < RP.size() && LP[K] == RP[K])
    P = partOf(P, LP[K++]);
  if (K == LP.size() && K == RP.size())
    return int(LEnd) - int(REnd);
  if (K == LP.size() || K == RP.size())
    return std::nullopt;
  uint32_t A = LP[K], B = RP[K];
  if (P.S->isRecord()) {
    llvm::ArrayRef<FieldDecl *> Fields = P.S->R->getFields();
    auto IsMember = [&](uint32_t I) {
      if (I >= Fields.size() || Fields[I]->isBase())
        return false;
      const FieldDecl *M = Fields[I];
      return !(M->isNoUniqueAddress() && isEmptyClass(M->getType()));
    };
    if (P.S->isUnion() || !IsMember(A) || !IsMember(B))
      return std::nullopt;
  }
  return A < B ? -1 : 1;
}

//===----------------------------------------------------------------------===//
// Access
//===----------------------------------------------------------------------===//

bool Memory::refuse(Fault::Kind Why, const Pointer &P) {
  LastFault = {Why, P};
  return false;
}

bool Memory::access(const Pointer &P, Access How, Place &Out) {
  if (!P.isObject())
    return refuse(P.isNull() ? Fault::Null : Fault::Function, P);
  const Allocation &A = (*this)[P.Alloc];
  if (!A.States || A.ReadOnly) [[unlikely]]
    return accessSpecial(P, How, Out);
  Out = locate(P);
  if (P.End || A.States[P.Cell].isMissing()) [[unlikely]]
    return accessMissing(P, How);
  return true;
}

bool Memory::accessSpecial(const Pointer &P, Access How, Place &Out) {
  const Allocation &A = (*this)[P.Alloc];
  Out = locate(P);
  if (A.isOpaque() && How == Access::Use) {
    if (!P.End)
      return true;
    return accessMissing(P, How);
  }
  if (A.From->Unknown)
    return refuse(Fault::Unknown, P);
  if (A.From->NotConstant)
    return refuse(Fault::NotConstant, P);
  if (A.Pending)
    return refuse(Fault::Pending, P);
  if (!A.Alive)
    return refuse(Fault::Gone, P);
  if (How == Access::Write || How == Access::Create)
    return refuse(Fault::ReadOnly, P);
  if ((P.End || A.States[P.Cell].isMissing()) && !accessMissing(P, How))
    return false;
  // A mutable member of a constant from outside the computation: the
  // program can change it, so its value is not part of the constant (C++
  // [expr.const]/4.8, /5.12). The copy the compiler keeps of a value
  // (ConstMemory::object) is read only to copy it into a variable.
  if (How != Access::Read ||
      !(A.From->Var || A.From->Static || A.From->LocalConstant) ||
      !A.S->HasMutable)
    return true;
  const FieldDecl *M = nullptr;
  Place L{Out.A, A.S};
  while (L.Depth != P.Depth && !M) {
    uint64_t Index = L.S->partAt(P.Cell - L.Cell);
    if (L.S->isRecord() && Index < L.S->R->getFields().size() &&
        L.S->R->getFields()[Index]->isMutable())
      M = L.S->R->getFields()[Index];
    L = partOf(L, Index);
  }
  // Read whole, as a copy of a union or of a class copied bit by bit is.
  if (!M)
    M = findMutable(Out);
  if (!M)
    return true;
  refuse(Fault::Mutable, P);
  LastFault.Member = M;
  return false;
}

bool Memory::accessMissing(const Pointer &P, Access How) {
  // What is wrong with the outermost object on the way counts.
  constexpr unsigned Never = ~0u;
  const Allocation &A = (*this)[P.Alloc];
  CellState S = A.States ? A.States[P.Cell] : CellState::empty();
  unsigned Missing = S.isMissing() ? S.depth() : Never;
  if (P.End && Missing >= P.End - 1u) {
    Place Past = locate(P, P.End - 1);
    return refuse(Past.Parent && Past.Parent->isArray() ? Fault::PastArray
                                                        : Fault::PastObject,
                  P);
  }
  if (Missing > P.Depth)
    return true;
  bool Creates = How == Access::Create && Missing == P.Depth;
  if (S.reason() != CellState::Inactive) {
    if (Creates)
      return true;
    refuse(S.reason() == CellState::Ended ? Fault::Ended : Fault::NotCreated,
           P);
    LastFault.Whole = Missing == 0;
    return false;
  }
  // The member of a union that is not the one it holds. Only creating an
  // object in a member changes which one that is (and "u.m = x",
  // Op::Activate); writing through an address does not (C++
  // [class.union]).
  Place Union = locate(P, Missing - 1);
  unsigned Member = unsigned(Union.S->partAt(P.Cell - Union.Cell));
  if (Creates) {
    activate(Union, Member);
    return true;
  }
  refuse(Fault::Inactive, P);
  llvm::ArrayRef<FieldDecl *> Fields = Union.S->R->getFields();
  LastFault.Member = Fields[Member];
  if (int Active = getActive(Union); Active >= 0)
    LastFault.Active = Fields[Active];
  return false;
}

const FieldDecl *Memory::findMutable(const Place &P) {
  if (!P.S->HasMutable || !P.state().has(P.Depth))
    return nullptr;
  if (P.S->isArray())
    return P.S->Count ? findMutable(partOf(P, 0)) : nullptr;
  llvm::ArrayRef<FieldDecl *> Fields = P.S->R->getFields();
  for (size_t I = 0; I != P.S->Parts.size(); ++I) {
    // Of a union, only the member it holds is read.
    if (P.S->isUnion() && int(I) != getActive(P))
      continue;
    if (I < Fields.size() && Fields[I]->isMutable())
      return Fields[I];
    if (const FieldDecl *M = findMutable(partOf(P, I)))
      return M;
  }
  return nullptr;
}

//===----------------------------------------------------------------------===//
// Objects
//===----------------------------------------------------------------------===//

void Memory::setStates(const Place &P, CellState S) {
  std::fill_n(&P.state(), P.S->Cells, S);
}

void Memory::begin(const Place &P) {
  dropDynamics(P);
  setStates(P, CellState::empty());
  if (!P.S->HasUnion)
    return;
  if (P.S->isUnion()) {
    P.value() = Datum(uint64_t(0));
    for (size_t I = 0; I != P.S->Parts.size(); ++I)
      setStates(partOf(P, I),
                CellState::missing(P.Depth + 1, CellState::Inactive));
    return;
  }
  for (uint64_t I = 0; I != P.S->size(); ++I)
    if (Place Q = partOf(P, I); Q.S->HasUnion)
      begin(Q);
}

void Memory::end(const Place &P) {
  dropDynamics(P);
  setStates(P, CellState::missing(P.Depth, CellState::Ended));
}

void Memory::activate(const Place &P, unsigned Index) {
  if (int Active = getActive(P); Active >= 0) {
    Place Old = partOf(P, Active);
    dropDynamics(Old);
    setStates(Old, CellState::missing(Old.Depth, CellState::Inactive));
  }
  P.value() = Datum(uint64_t(Index) + 1);
  begin(partOf(P, Index));
}

void Memory::zero(const Place &P) {
  if (!P.S->HasUnion) {
    std::memset(static_cast<void *>(&P.value()), 0,
                P.S->Cells * sizeof(Datum));
    setStates(P, CellState::set());
    return;
  }
  // A union's first member is the one zero-initialization makes.
  if (P.S->isUnion()) {
    if (!P.S->Parts.empty()) {
      activate(P, 0);
      zero(partOf(P, 0));
    }
    return;
  }
  for (uint64_t I = 0; I != P.S->size(); ++I)
    zero(partOf(P, I));
}

void Memory::copy(const Place &To, const Place &From) {
  // A base has no room for the virtual bases, which come last.
  uint64_t N = std::min(To.S->Cells, From.S->Cells);
  std::memmove(static_cast<void *>(&To.value()), &From.value(),
               N * sizeof(Datum));
  // The objects inside are as deep in the one as in the other, but not in
  // what is around them.
  int Deeper = int(To.Depth) - int(From.Depth);
  std::memmove(static_cast<void *>(&To.state()), &From.state(),
               N * sizeof(CellState));
  if (Deeper)
    for (CellState &S : llvm::MutableArrayRef(&To.state(), N))
      if (S.isMissing())
        S = CellState::missing(S.depth() + Deeper, S.reason());
  llvm::SmallVector<Dynamic, 1> Copied;
  if (From.A->HasDynamics)
    for (const Dynamic &D : Dynamics[From.A])
      if (D.Cell >= From.Cell && D.Cell - From.Cell < N &&
          D.Depth >= From.Depth && !(To.S->IsBase && D.Depth == From.Depth))
        Copied.push_back(
            {D.Cell - From.Cell + To.Cell, D.Depth + Deeper, D.Owners});
  dropDynamics(To);
  if (Copied.empty())
    return;
  To.A->HasDynamics = true;
  llvm::append_range(Dynamics[To.A], Copied);
}

void Memory::dropDynamics(const Place &P) {
  if (!P.A->HasDynamics)
    return;
  llvm::erase_if(Dynamics[P.A], [&](const Dynamic &D) {
    return D.Cell >= P.Cell && D.Cell - P.Cell < P.S->Cells &&
           D.Depth >= P.Depth;
  });
}

Dynamic *Memory::getDynamic(const Place &P, bool Make) {
  if (!P.A->HasDynamics && !Make)
    return nullptr;
  P.A->HasDynamics = true;
  llvm::SmallVector<Dynamic, 1> &All = Dynamics[P.A];
  for (Dynamic &D : All)
    if (D.Cell == P.Cell && D.Depth == P.Depth)
      return &D;
  if (!Make)
    return nullptr;
  All.push_back({P.Cell, P.Depth, {}});
  return &All.back();
}
