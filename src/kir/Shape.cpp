#include "kir/Shape.h"
#include "ast/Decl.h"
#include "llvm/ADT/STLExtras.h"
#include "llvm/Support/MathExtras.h"

using namespace kern;
using namespace kern::kir;

uint64_t Shape::partAt(uint64_t Cell) const {
  if (isArray())
    return Elem->Cells == 1 ? Cell : Cell / Elem->Cells;
  const Part *After = llvm::upper_bound(
      Parts, Cell, [](uint64_t C, const Part &P) { return C < P.At; });
  return uint64_t(After - Parts.begin()) - 1;
}

bool Shape::isBasePart(uint64_t Index) const {
  if (!isRecord())
    return false;
  llvm::ArrayRef<FieldDecl *> Fields = R->getFields();
  return Index >= Fields.size() || Fields[Index]->isBase();
}

const Shape *Shapes::of(QualType T, bool IsBase) {
  if (T && T->isArray())
    return array(T->getElementType(), T->getArraySize());
  std::pair<const Type *, unsigned> Key(T.getType(), T.isConst() | IsBase << 1);
  if (const Shape *S = Known.lookup(Key))
    return S;
  const Shape *Made;
  if (T && T->isRecord()) {
    Made = record(T, IsBase);
  } else {
    Shape S;
    S.Ty = T;
    S.Fmt = Format::of(T);
    Made = keep(std::move(S));
  }
  return Known[Key] = Made;
}

const Shape *Shapes::record(QualType T, bool IsBase) {
  Shape S;
  S.R = T->getRecordDecl();
  S.K = S.R->isUnion() ? Shape::Union : Shape::Record;
  S.HasUnion = S.isUnion();
  S.Ty = T;
  S.IsBase = IsBase;
  uint64_t At = S.isUnion() ? 1 : 0;
  auto Add = [&](const Shape *P) {
    S.Parts.push_back({P, At});
    S.HasUnion |= P->HasUnion;
    S.HasMutable |= P->HasMutable;
    At = llvm::SaturatingAdd(At, P->Cells);
  };
  for (const FieldDecl *F : S.R->getFields()) {
    if (F->isVirtualBase()) {
      Shape Nothing;
      Nothing.K = Shape::Record;
      Nothing.R = F->getType()->getRecordDecl();
      Nothing.Ty = F->getType();
      Nothing.IsBase = true;
      Add(keep(std::move(Nothing)));
    } else {
      Add(of(F->getType(), F->isBase()));
    }
    S.HasMutable |= F->isMutable();
  }
  if (!IsBase && S.R->hasVirtualBases()) {
    llvm::SmallVector<const RecordDecl *, 4> Virtual;
    S.R->getVirtualBases(Virtual);
    for (const RecordDecl *V : Virtual)
      Add(of(V->getType(), /*IsBase=*/true));
  }
  S.Cells = std::max<uint64_t>(At, 1);
  return keep(std::move(S));
}

const Shape *Shapes::array(QualType Elem, uint64_t Count) {
  const Shape *E = of(Elem);
  const Shape *&Known = Arrays[{E, Count}];
  if (Known)
    return Known;
  Shape S;
  S.K = Shape::Array;
  S.Ty = Elem;
  S.Elem = E;
  S.Count = Count;
  S.HasUnion = E->HasUnion;
  S.HasMutable = E->HasMutable;
  S.Cells = std::max<uint64_t>(llvm::SaturatingMultiply(E->Cells, Count), 1);
  return Known = keep(std::move(S));
}
