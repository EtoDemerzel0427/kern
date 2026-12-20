#include "ast/RecordLayout.h"

#include "ast/Decl.h"
#include "ast/Type.h"

#include "llvm/ADT/DenseMap.h"
#include "llvm/ADT/DenseSet.h"
#include "llvm/ADT/STLExtras.h"
#include "llvm/ADT/SmallPtrSet.h"
#include "llvm/Support/MathExtras.h"
#include "llvm/TargetParser/Host.h"
#include "llvm/TargetParser/Triple.h"

#include <atomic>
#include <deque>
#include <optional>

using namespace kern;

//===----------------------------------------------------------------------===//
// What kind of class it is
//===----------------------------------------------------------------------===//

/// Whether the class, as a base or a [[no_unique_address]] member, takes
/// no room: no pointer to a table and no data, here or in a base.
static bool isEmpty(const RecordDecl *R) { return isEmptyClass(R->getType()); }

/// The class of the objects a member holds: its type, or the element type
/// of std::array's elements.
static const RecordDecl *memberClass(const FieldDecl *F) {
  return RecordDecl::classOf(F);
}

/// Whether the constructor that takes no arguments does nothing: the
/// compiler's, or one written "= default", with no default member
/// values anywhere.
static bool hasTrivialDefaultConstructor(const RecordDecl *R) {
  if (R->isDynamic() || !R->getConstructorTemplates().empty())
    return false;
  // A constructor the class declares takes the compiler's away; only a
  // default one written "= default" brings it back.
  bool Declared = false, DefaultedDefault = false;
  for (const FunctionDecl *C : R->getConstructors()) {
    if (C->isImplicit())
      continue;
    Declared = true;
    if (C->getParams().empty() && C->isDefaulted())
      DefaultedDefault = true;
  }
  for (const FunctionDecl *C : {R->getCopyConstructor(), R->getMoveConstructor()})
    Declared |= C && !C->isImplicit();
  if (Declared && !DefaultedDefault)
    return false;
  for (const FieldDecl *F : R->getFields()) {
    if (!F->isBase() && F->getDefaultInit())
      return false;
    if (const RecordDecl *M = memberClass(F);
        M && !hasTrivialDefaultConstructor(M))
      return false;
  }
  return true;
}

/// The bases of R at every depth, each time it is one.
static void allBases(const RecordDecl *R,
                     llvm::SmallVectorImpl<const RecordDecl *> &Out) {
  for (const FieldDecl *F : R->getBaseFields())
    if (const RecordDecl *B = RecordDecl::classOf(F)) {
      Out.push_back(B);
      allBases(B, Out);
    }
}

static bool hasOwnData(const RecordDecl *R) {
  return llvm::any_of(R->getFields(),
                      [](const FieldDecl *F) { return !F->isBase(); });
}

/// M(X) of [class.prop]: the types that may be at the start of X.
static void initialTypes(const RecordDecl *R,
                         llvm::SmallVectorImpl<const RecordDecl *> &Out) {
  for (const FieldDecl *F : R->getFields()) {
    if (F->isBase())
      continue;
    if (const RecordDecl *M = memberClass(F)) {
      Out.push_back(M);
      initialTypes(M, Out);
    }
    if (!R->isUnion())
      return; // only the first member
  }
}

/// [class.prop]: a class that a C program could also have.
static bool isStandardLayout(const RecordDecl *R) {
  if (R->isDynamic())
    return false;
  std::optional<AccessSpecifier> Access;
  for (const FieldDecl *F : R->getFields()) {
    if (const RecordDecl *M = memberClass(F); M && !isStandardLayout(M))
      return false;
    if (F->isBase())
      continue;
    if (Access && *Access != F->getAccess())
      return false;
    Access = F->getAccess();
  }
  llvm::SmallVector<const RecordDecl *, 8> Bases;
  allBases(R, Bases);
  // Data in one class of the hierarchy only, and no class twice.
  const RecordDecl *WithData = hasOwnData(R) ? R : nullptr;
  for (size_t I = 0; I != Bases.size(); ++I) {
    if (llvm::is_contained(llvm::ArrayRef(Bases).take_front(I), Bases[I]))
      return false;
    if (hasOwnData(Bases[I])) {
      if (WithData && WithData != Bases[I])
        return false;
      WithData = Bases[I];
    }
  }
  // No base where the first member is.
  llvm::SmallVector<const RecordDecl *, 4> Initial;
  initialTypes(R, Initial);
  for (const RecordDecl *T : Initial)
    if (llvm::is_contained(Bases, T))
      return false;
  return true;
}

static bool isPOD11(const RecordDecl *R) {
  return hasTrivialDefaultConstructor(R) && R->isTriviallyCopyable() &&
         isStandardLayout(R);
}

/// C++03's POD, as clang has it: also an aggregate of that time, with no
/// base, no member that is not public and no constructor with a body.
static bool isPOD03(const RecordDecl *R) {
  if (!isPOD11(R) || !R->getBaseFields().empty())
    return false;
  for (const FunctionDecl *C : R->getConstructors())
    if (!C->isImplicit() && !C->isDefaulted())
      return false;
  for (const FieldDecl *F : R->getFields()) {
    if (F->getAccess() != AccessSpecifier::Public)
      return false;
    if (const RecordDecl *M = memberClass(F); M && !isPOD03(M))
      return false;
  }
  return true;
}

/// Whether a base of class R keeps its tail padding to itself. Apple's
/// arm64 ABI asks for a C++11 POD, the generic Itanium ABI for a C++03 one.
static bool isPODForLayout(const RecordDecl *R) {
  static const bool AppleARM64 = [] {
    llvm::Triple T(llvm::sys::getDefaultTargetTriple());
    return T.isAArch64() && T.isOSDarwin();
  }();
  return AppleARM64 ? isPOD11(R) : isPOD03(R);
}

bool kern::isNearlyEmpty(const RecordDecl *R) {
  return R->isDynamic() && getRecordLayout(R).NVSize == 8;
}

/// The virtual bases that are the primary base of some base of R.
static void indirectPrimaryBases(const RecordDecl *R,
                                 llvm::SmallPtrSetImpl<const RecordDecl *> &Out) {
  for (const FieldDecl *F : R->getBaseFields()) {
    const RecordDecl *B = RecordDecl::classOf(F);
    if (!B || !B->hasVirtualBases())
      continue;
    if (const RecordDecl *P = getRecordLayout(B).PrimaryVirtualBase)
      Out.insert(P);
    indirectPrimaryBases(B, Out);
  }
}

const RecordDecl *kern::findPrimaryBase(const RecordDecl *R, bool *IsVirtual) {
  if (IsVirtual)
    *IsVirtual = false;
  if (R->isUnion())
    return nullptr;
  // The first base that is not virtual and has a pointer to a table.
  for (const FieldDecl *F : R->getBaseFields())
    if (const RecordDecl *B = RecordDecl::classOf(F);
        B && !F->isVirtualBase() && B->isDynamic())
      return B;
  if (!R->hasVirtualBases())
    return nullptr;
  // Else a virtual base that is nothing but a pointer to a table: the
  // first one, in the order of the bases, that is not already the primary
  // base of another base; or else the first one.
  llvm::SmallPtrSet<const RecordDecl *, 4> Indirect;
  indirectPrimaryBases(R, Indirect);
  const RecordDecl *First = nullptr;
  auto Select = [&](auto &Self, const RecordDecl *C) -> const RecordDecl * {
    for (const FieldDecl *F : C->getBaseFields()) {
      const RecordDecl *B = RecordDecl::classOf(F);
      if (!B)
        continue;
      if (F->isVirtualBase() && isNearlyEmpty(B)) {
        if (!Indirect.count(B))
          return B;
        if (!First)
          First = B;
      }
      if (const RecordDecl *Found = Self(Self, B))
        return Found;
    }
    return nullptr;
  };
  const RecordDecl *P = Select(Select, R);
  if (!P)
    P = First;
  if (P && IsVirtual)
    *IsVirtual = true;
  return P;
}

//===----------------------------------------------------------------------===//
// The layout
//===----------------------------------------------------------------------===//

namespace {

/// A base in the object being laid out (clang's BaseSubobjectInfo).
struct BaseInfo {
  const RecordDecl *Class = nullptr;
  bool IsVirtual = false;
  /// One for each base member of Class, null where unresolved.
  llvm::SmallVector<BaseInfo *, 4> Bases;
  /// The primary virtual base of Class, when this base is the one it is
  /// at the start of.
  BaseInfo *PrimaryVirtualBaseInfo = nullptr;
  /// The base the virtual base is the primary base of, and is with.
  BaseInfo *Derived = nullptr;
};

class Builder {
public:
  explicit Builder(const RecordDecl *R) : R(R) {}
  RecordLayout run();

private:
  const RecordDecl *R;
  RecordLayout L;
  uint64_t Size = 0, DataSize = 0, Align = 1, PaddedFieldSize = 0;

  std::deque<BaseInfo> Infos;
  llvm::DenseMap<const RecordDecl *, BaseInfo *> VirtualBaseInfo;
  llvm::SmallVector<BaseInfo *, 4> NonVirtualBaseInfo;
  llvm::SmallPtrSet<const RecordDecl *, 4> IndirectPrimaryBases;
  llvm::SmallPtrSet<const RecordDecl *, 4> VisitedVirtualBases;

  /// The empty classes placed so far, by offset: two objects of one
  /// class are never at the same address.
  llvm::DenseMap<uint64_t, llvm::SmallVector<const RecordDecl *, 1>> Empties;
  uint64_t MaxEmptyOffset = 0;
  bool AnyEmpty = false;

  BaseInfo *computeBaseInfo(const RecordDecl *C, bool IsVirtual);
  void layoutNonVirtualBases();
  uint64_t layoutBase(BaseInfo *Info);
  void layoutNonVirtualBase(BaseInfo *Info, size_t Index);
  void layoutVirtualBase(BaseInfo *Info);
  void layoutVirtualBases(const RecordDecl *C);
  void addPrimaryVirtualBaseOffsets(BaseInfo *Info, uint64_t Offset);
  void layoutField(const FieldDecl *F);

  bool canPlace(const RecordDecl *C, uint64_t Offset) const;
  void add(const RecordDecl *C, uint64_t Offset);
  bool canPlaceBase(const BaseInfo *Info, uint64_t Offset) const;
  void addBase(const BaseInfo *Info, uint64_t Offset);
  bool canPlaceObject(const RecordDecl *C, const RecordDecl *Whole,
                      uint64_t Offset) const;
  void addObject(const RecordDecl *C, const RecordDecl *Whole,
                 uint64_t Offset);
  bool canPlaceMember(const FieldDecl *F, uint64_t Offset) const;
  void addMember(const FieldDecl *F, uint64_t Offset);
  void grow(uint64_t A) { Align = std::max(Align, A); }
};

} // namespace

/// Whether an object of class C has an empty class in it anywhere.
static bool hasEmptyInside(const RecordDecl *C) {
  if (isEmpty(C))
    return true;
  for (const FieldDecl *F : C->getFields())
    if (const RecordDecl *M = memberClass(F); M && hasEmptyInside(M))
      return true;
  for (auto [V, Offset] : getRecordLayout(C).VBaseOffsets)
    if (hasEmptyInside(V))
      return true;
  return false;
}

bool Builder::canPlace(const RecordDecl *C, uint64_t Offset) const {
  if (!isEmpty(C))
    return true;
  auto It = Empties.find(Offset);
  return It == Empties.end() || !llvm::is_contained(It->second, C);
}

void Builder::add(const RecordDecl *C, uint64_t Offset) {
  if (!isEmpty(C))
    return;
  auto &At = Empties[Offset];
  if (!llvm::is_contained(At, C))
    At.push_back(C);
  MaxEmptyOffset = std::max(MaxEmptyOffset, Offset);
  AnyEmpty = true;
}

bool Builder::canPlaceBase(const BaseInfo *Info, uint64_t Offset) const {
  if (!AnyEmpty || Offset > MaxEmptyOffset)
    return true;
  if (!canPlace(Info->Class, Offset))
    return false;
  const RecordLayout &CL = getRecordLayout(Info->Class);
  llvm::ArrayRef<FieldDecl *> Fields = Info->Class->getFields();
  for (size_t I = 0; I != Info->Bases.size(); ++I)
    if (Info->Bases[I] && !Info->Bases[I]->IsVirtual &&
        !canPlaceBase(Info->Bases[I], Offset + CL.FieldOffsets[I]))
      return false;
  if (const BaseInfo *P = Info->PrimaryVirtualBaseInfo;
      P && P->Derived == Info && !canPlaceBase(P, Offset))
    return false;
  for (size_t I = Info->Bases.size(); I != Fields.size(); ++I)
    if (!canPlaceMember(Fields[I], Offset + CL.FieldOffsets[I]))
      return false;
  return true;
}

void Builder::addBase(const BaseInfo *Info, uint64_t Offset) {
  if (!hasEmptyInside(Info->Class))
    return;
  add(Info->Class, Offset);
  const RecordLayout &CL = getRecordLayout(Info->Class);
  llvm::ArrayRef<FieldDecl *> Fields = Info->Class->getFields();
  for (size_t I = 0; I != Info->Bases.size(); ++I)
    if (Info->Bases[I] && !Info->Bases[I]->IsVirtual)
      addBase(Info->Bases[I], Offset + CL.FieldOffsets[I]);
  if (const BaseInfo *P = Info->PrimaryVirtualBaseInfo; P && P->Derived == Info)
    addBase(P, Offset);
  for (size_t I = Info->Bases.size(); I != Fields.size(); ++I)
    addMember(Fields[I], Offset + CL.FieldOffsets[I]);
}

bool Builder::canPlaceObject(const RecordDecl *C, const RecordDecl *Whole,
                             uint64_t Offset) const {
  if (Offset > MaxEmptyOffset)
    return true;
  if (!canPlace(C, Offset))
    return false;
  const RecordLayout &CL = getRecordLayout(C);
  llvm::ArrayRef<FieldDecl *> Fields = C->getFields();
  for (size_t I = 0; I != Fields.size(); ++I) {
    const FieldDecl *F = Fields[I];
    if (F->isBase()) {
      if (const RecordDecl *B = RecordDecl::classOf(F);
          B && !F->isVirtualBase() &&
          !canPlaceObject(B, Whole, Offset + CL.FieldOffsets[I]))
        return false;
    } else if (!canPlaceMember(F, Offset + CL.FieldOffsets[I])) {
      return false;
    }
  }
  if (C == Whole)
    for (auto [V, VOffset] : CL.VBaseOffsets)
      if (!canPlaceObject(V, Whole, Offset + VOffset))
        return false;
  return true;
}

void Builder::addObject(const RecordDecl *C, const RecordDecl *Whole,
                        uint64_t Offset) {
  if (!hasEmptyInside(C))
    return;
  add(C, Offset);
  const RecordLayout &CL = getRecordLayout(C);
  llvm::ArrayRef<FieldDecl *> Fields = C->getFields();
  for (size_t I = 0; I != Fields.size(); ++I) {
    const FieldDecl *F = Fields[I];
    if (!F->isBase())
      addMember(F, Offset + CL.FieldOffsets[I]);
    else if (const RecordDecl *B = RecordDecl::classOf(F);
             B && !F->isVirtualBase())
      addObject(B, Whole, Offset + CL.FieldOffsets[I]);
  }
  if (C == Whole)
    for (auto [V, VOffset] : CL.VBaseOffsets)
      addObject(V, Whole, Offset + VOffset);
}

bool Builder::canPlaceMember(const FieldDecl *F, uint64_t Offset) const {
  const RecordDecl *M = memberClass(F);
  if (!M || !AnyEmpty || Offset > MaxEmptyOffset || !hasEmptyInside(M))
    return true;
  uint64_t Count = F->getType()->isArray() ? F->getType()->getArraySize() : 1;
  uint64_t Stride = getRecordLayout(M).Size;
  for (uint64_t I = 0; I != Count && Offset + I * Stride <= MaxEmptyOffset; ++I)
    if (!canPlaceObject(M, M, Offset + I * Stride))
      return false;
  return true;
}

void Builder::addMember(const FieldDecl *F, uint64_t Offset) {
  const RecordDecl *M = memberClass(F);
  if (!M || !hasEmptyInside(M))
    return;
  uint64_t Count = F->getType()->isArray() ? F->getType()->getArraySize() : 1;
  uint64_t Stride = getRecordLayout(M).Size;
  for (uint64_t I = 0; I != Count; ++I)
    addObject(M, M, Offset + I * Stride);
}

BaseInfo *Builder::computeBaseInfo(const RecordDecl *C, bool IsVirtual) {
  if (IsVirtual)
    if (BaseInfo *Known = VirtualBaseInfo.lookup(C))
      return Known;
  BaseInfo *Info = &Infos.emplace_back();
  Info->Class = C;
  Info->IsVirtual = IsVirtual;
  if (IsVirtual)
    VirtualBaseInfo[C] = Info;
  // The primary virtual base of C is with the first base of its class
  // that claims it.
  const RecordDecl *PrimaryVirtual = nullptr;
  BaseInfo *PrimaryInfo = nullptr;
  if (C->hasVirtualBases()) {
    PrimaryVirtual = getRecordLayout(C).PrimaryVirtualBase;
    if (PrimaryVirtual) {
      PrimaryInfo = VirtualBaseInfo.lookup(PrimaryVirtual);
      if (PrimaryInfo) {
        if (PrimaryInfo->Derived) {
          PrimaryVirtual = nullptr; // another base has it already
        } else {
          Info->PrimaryVirtualBaseInfo = PrimaryInfo;
          PrimaryInfo->Derived = Info;
        }
      }
    }
  }
  for (const FieldDecl *F : C->getBaseFields()) {
    const RecordDecl *B = RecordDecl::classOf(F);
    Info->Bases.push_back(B ? computeBaseInfo(B, F->isVirtualBase()) : nullptr);
  }
  if (PrimaryVirtual && !PrimaryInfo) {
    PrimaryInfo = VirtualBaseInfo.lookup(PrimaryVirtual);
    Info->PrimaryVirtualBaseInfo = PrimaryInfo;
    PrimaryInfo->Derived = Info;
  }
  return Info;
}

uint64_t Builder::layoutBase(BaseInfo *Info) {
  const RecordLayout &BL = getRecordLayout(Info->Class);
  uint64_t BaseAlign = BL.NVAlign;
  // An empty base goes at the start, if no object of its class is there.
  if (isEmpty(Info->Class) && canPlaceBase(Info, 0)) {
    addBase(Info, 0);
    Size = std::max(Size, BL.Size);
    grow(BaseAlign);
    return 0;
  }
  uint64_t Offset = llvm::alignTo(DataSize, BaseAlign);
  while (!canPlaceBase(Info, Offset))
    Offset += BaseAlign;
  addBase(Info, Offset);
  if (!isEmpty(Info->Class)) {
    DataSize = Offset + BL.NVSize;
    Size = std::max(Size, DataSize);
  } else {
    Size = std::max(Size, Offset + BL.Size);
  }
  grow(BaseAlign);
  return Offset;
}

void Builder::addPrimaryVirtualBaseOffsets(BaseInfo *Info, uint64_t Offset) {
  if (!Info->Class->hasVirtualBases())
    return;
  if (BaseInfo *P = Info->PrimaryVirtualBaseInfo; P && P->Derived == Info) {
    if (llvm::none_of(L.VBaseOffsets,
                      [&](auto &E) { return E.first == P->Class; }))
      L.VBaseOffsets.push_back({P->Class, Offset});
    addPrimaryVirtualBaseOffsets(P, Offset);
  }
  const RecordLayout &CL = getRecordLayout(Info->Class);
  for (size_t I = 0; I != Info->Bases.size(); ++I)
    if (Info->Bases[I] && !Info->Bases[I]->IsVirtual)
      addPrimaryVirtualBaseOffsets(Info->Bases[I], Offset + CL.FieldOffsets[I]);
}

void Builder::layoutNonVirtualBase(BaseInfo *Info, size_t Index) {
  uint64_t Offset = layoutBase(Info);
  L.FieldOffsets[Index] = Offset;
  addPrimaryVirtualBaseOffsets(Info, Offset);
}

void Builder::layoutVirtualBase(BaseInfo *Info) {
  uint64_t Offset = layoutBase(Info);
  L.VBaseOffsets.push_back({Info->Class, Offset});
  addPrimaryVirtualBaseOffsets(Info, Offset);
}

void Builder::layoutNonVirtualBases() {
  llvm::ArrayRef<FieldDecl *> Bases = R->getBaseFields();
  indirectPrimaryBases(R, IndirectPrimaryBases);
  for (const FieldDecl *F : Bases) {
    const RecordDecl *B = RecordDecl::classOf(F);
    NonVirtualBaseInfo.push_back(
        B ? computeBaseInfo(B, F->isVirtualBase()) : nullptr);
  }
  bool PrimaryIsVirtual = false;
  const RecordDecl *Primary = findPrimaryBase(R, &PrimaryIsVirtual);
  if (Primary && PrimaryIsVirtual) {
    // It is with this class, whichever base would have it otherwise.
    L.PrimaryVirtualBase = Primary;
    BaseInfo *Info = VirtualBaseInfo.lookup(Primary);
    Info->Derived = nullptr;
    IndirectPrimaryBases.insert(Primary);
    VisitedVirtualBases.insert(Primary);
    layoutVirtualBase(Info);
  } else if (Primary) {
    for (size_t I = 0; I != Bases.size(); ++I)
      if (!Bases[I]->isVirtualBase() && RecordDecl::classOf(Bases[I]) == Primary) {
        L.PrimaryBaseField = Bases[I];
        layoutNonVirtualBase(NonVirtualBaseInfo[I], I);
        break;
      }
  } else if (R->isDynamic()) {
    Size = DataSize = 8;
    grow(8);
  }
  L.HasVPtr = R->isDynamic() && !L.PrimaryBaseField;
  for (size_t I = 0; I != Bases.size(); ++I)
    if (NonVirtualBaseInfo[I] && !Bases[I]->isVirtualBase() &&
        Bases[I] != L.PrimaryBaseField)
      layoutNonVirtualBase(NonVirtualBaseInfo[I], I);
}

void Builder::layoutField(const FieldDecl *F) {
  const RecordDecl *M = memberClass(F);
  TypeLayout T = F->getType() ? getLayout(F->getType()) : TypeLayout{0, 1};
  uint64_t FieldSize = T.Size;
  uint64_t FieldAlign = T.Align;
  // [[no_unique_address]]: what comes after may go in its tail padding;
  // an empty one takes no room.
  bool Overlapping = F->isNoUniqueAddress() && M && !F->getType()->isArray();
  bool OverlappingEmpty = Overlapping && isEmpty(M);
  uint64_t Effective = FieldSize;
  if (Overlapping)
    Effective = std::max(getRecordLayout(M).NVSize, getRecordLayout(M).DataSize);
  uint64_t Offset =
      R->isUnion() || OverlappingEmpty ? 0 : llvm::alignTo(DataSize, FieldAlign);
  if (!R->isUnion())
    while (!canPlaceMember(F, Offset)) {
      if (Offset == 0 && DataSize != 0)
        Offset = llvm::alignTo(DataSize, FieldAlign);
      else
        Offset += FieldAlign;
    }
  if (!R->isUnion())
    addMember(F, Offset);
  L.FieldOffsets[F->getIndex()] = Offset;
  if (!OverlappingEmpty) {
    DataSize = R->isUnion() ? std::max(DataSize, Effective) : Offset + Effective;
    PaddedFieldSize = std::max(PaddedFieldSize, Offset + FieldSize);
    Size = std::max(Size, DataSize);
  } else {
    Size = std::max(Size, Offset + FieldSize);
  }
  grow(FieldAlign);
}

void Builder::layoutVirtualBases(const RecordDecl *C) {
  for (const FieldDecl *F : C->getBaseFields()) {
    const RecordDecl *B = RecordDecl::classOf(F);
    if (!B)
      continue;
    if (F->isVirtualBase() && !IndirectPrimaryBases.count(B) &&
        VisitedVirtualBases.insert(B).second)
      layoutVirtualBase(VirtualBaseInfo.lookup(B));
    if (B->hasVirtualBases())
      layoutVirtualBases(B);
  }
}

RecordLayout Builder::run() {
  L.FieldOffsets.assign(R->getFields().size(), 0);
  L.IsEmpty = isEmpty(R);
  if (!R->isUnion())
    layoutNonVirtualBases();
  for (const FieldDecl *F : R->getFields())
    if (!F->isBase())
      layoutField(F);
  L.NVSize = Size;
  L.NVAlign = Align;
  layoutVirtualBases(R);
  // An indirect primary virtual base whose class claimed it was placed
  // with that class (addPrimaryVirtualBaseOffsets).
  Size = std::max(Size, PaddedFieldSize);
  if (Size == 0)
    Size = 1; // two objects never share an address
  Size = llvm::alignTo(Size, Align);
  L.Size = Size;
  L.Align = Align;
  L.DataSize = DataSize;
  L.IsPOD = isPODForLayout(R);
  if (L.IsPOD || R->isUnion()) {
    L.DataSize = Size;
    L.NVSize = Size;
  }
  return L;
}

const RecordDecl *RecordLayout::getPrimaryBase() const {
  return PrimaryBaseField ? RecordDecl::classOf(PrimaryBaseField)
                          : PrimaryVirtualBase;
}

uint64_t RecordLayout::getVBaseOffset(const RecordDecl *V) const {
  for (auto [Base, Offset] : VBaseOffsets)
    if (Base == V)
      return Offset;
  return 0;
}

const RecordLayout &kern::getRecordLayout(const RecordDecl *R) {
  // Worked out once, the first time it is asked for after the class is
  // complete; several threads may ask at once.
  std::atomic_ref<const RecordLayout *> Cache(R->LayoutCache);
  if (const RecordLayout *Known = Cache.load(std::memory_order_acquire))
    return *Known;
  if (!R->isLayoutFinal()) {
    // Asked while the table is being made (a covariant return): the
    // answer does not depend on it then, as the class has a base with a
    // table. It is not kept.
    thread_local std::deque<RecordLayout> Provisional;
    return Provisional.emplace_back(Builder(R).run());
  }
  auto *Computed = new RecordLayout(Builder(R).run());
  const RecordLayout *Expected = nullptr;
  if (!Cache.compare_exchange_strong(Expected, Computed,
                                     std::memory_order_acq_rel)) {
    delete Computed;
    return *Expected;
  }
  return *Computed;
}

//===----------------------------------------------------------------------===//
// sizeof and alignof
//===----------------------------------------------------------------------===//

kern::TypeLayout kern::getLayout(QualType T) {
  assert(!T->isFunction() && "a function is not an object");
  if (T->isPointer() || T->isReference())
    return {8, 8};
  if (T->isEnum())
    return getLayout(getRepresentation(T));
  if (T->isRecord()) {
    const RecordLayout &L = getRecordLayout(T->getRecordDecl());
    return {L.Size, L.Align};
  }
  if (T->isArray()) {
    TypeLayout E = getLayout(T->getElementType());
    return {E.Size * T->getArraySize(), E.Align};
  }
  return getScalarLayout(T);
}

bool kern::hasLayout(QualType T) {
  if (!T)
    return false;
  if (T->isArray())
    return hasLayout(T->getElementType());
  if (!T->isRecord())
    return true;
  const RecordDecl *R = T->getRecordDecl();
  if (!R->isValid())
    return false;
  for (const FieldDecl *F : R->getFields())
    if (!hasLayout(F->getType()))
      return false;
  return true;
}

kern::TypeLayout kern::getBaseLayout(const RecordDecl *R) {
  const RecordLayout &L = getRecordLayout(R);
  return {L.NVSize, L.NVAlign};
}
