#include "ast/Subobjects.h"

#include "ast/Decl.h"

using namespace kern;

SubobjectGraph::SubobjectGraph(const RecordDecl *R) {
  addTree(R, -1, nullptr, false);
  llvm::SmallVector<const RecordDecl *, 4> Virtual;
  R->getVirtualBases(Virtual);
  for (const RecordDecl *V : Virtual)
    addTree(V, -1, nullptr, true);
  // The virtual bases are known now: every class that names one gets the
  // same node.
  for (Node &N : Nodes) {
    llvm::ArrayRef<FieldDecl *> Fields = N.Class->getBaseFields();
    for (size_t I = 0; I != Fields.size(); ++I)
      if (Fields[I]->isVirtualBase())
        if (const RecordDecl *V = RecordDecl::classOf(Fields[I]))
          N.Bases[I] = virtualBase(V);
  }
}

int SubobjectGraph::addTree(const RecordDecl *C, int Parent,
                            const FieldDecl *Via, bool Virtual) {
  int Index = size();
  Nodes.emplace_back();
  Nodes[Index].Class = C;
  Nodes[Index].Parent = Parent;
  Nodes[Index].Via = Via;
  Nodes[Index].Virtual = Virtual;
  // A pointer of its own, unless it is the primary base of its parent,
  // which then has the pointer for both.
  bool Primary = Parent >= 0 && Via == Nodes[Parent].Class->getBaseField() &&
                 Nodes[Parent].Class->getPrimaryBase() == C;
  Nodes[Index].OwnVPtr = C->isDynamic() && !Primary;
  for (const FieldDecl *F : C->getBaseFields()) {
    const RecordDecl *B = RecordDecl::classOf(F);
    int Child = B && !F->isVirtualBase() ? addTree(B, Index, F, false) : -1;
    Nodes[Index].Bases.push_back(Child);
  }
  return Index;
}

bool SubobjectGraph::contains(int A, int S) const {
  if (A == S)
    return true;
  for (int B : Nodes[A].Bases)
    if (B >= 0 && contains(B, S))
      return true;
  return false;
}

void SubobjectGraph::nodesOf(const RecordDecl *C,
                             llvm::SmallVectorImpl<int> &Out) const {
  for (int I = 0; I != size(); ++I)
    if (Nodes[I].Class == C)
      Out.push_back(I);
}

int SubobjectGraph::virtualBase(const RecordDecl *V) const {
  for (int I = 0; I != size(); ++I)
    if (Nodes[I].Virtual && Nodes[I].Class == V)
      return I;
  return -1;
}

int SubobjectGraph::primaryDescendant(int N, const RecordDecl *C) const {
  while (N >= 0 && Nodes[N].Class != C) {
    const RecordDecl *Cls = Nodes[N].Class;
    N = Cls->getPrimaryBase() ? Nodes[N].Bases[0] : -1;
  }
  return N;
}

int SubobjectGraph::vptrOwner(int N) const {
  while (!Nodes[N].OwnVPtr && Nodes[N].Parent >= 0)
    N = Nodes[N].Parent;
  return N;
}

void SubobjectGraph::vptrNodes(llvm::SmallVectorImpl<int> &Out) const {
  for (int I = 0; I != size(); ++I)
    if (Nodes[I].OwnVPtr)
      Out.push_back(I);
}

int SubobjectGraph::baseOf(int N, const FieldDecl *Base) const {
  llvm::ArrayRef<FieldDecl *> Fields = Nodes[N].Class->getBaseFields();
  for (size_t I = 0; I != Fields.size(); ++I)
    if (Fields[I] == Base)
      return Nodes[N].Bases[I];
  return -1;
}

void SubobjectGraph::pathTo(int N,
                            llvm::SmallVectorImpl<const FieldDecl *> &Out) const {
  auto Walk = [&](auto &Self, int A) -> bool {
    if (A == N)
      return true;
    llvm::ArrayRef<FieldDecl *> Fields = Nodes[A].Class->getBaseFields();
    for (size_t I = 0; I != Fields.size(); ++I) {
      if (Nodes[A].Bases[I] < 0)
        continue;
      Out.push_back(Fields[I]);
      if (Self(Self, Nodes[A].Bases[I]))
        return true;
      Out.pop_back();
    }
    return false;
  };
  Walk(Walk, 0);
}

Overrider kern::findFinalOverrider(const SubobjectGraph &G, int Sf,
                                   const FunctionDecl *F, Overrider *Other) {
  // Every object of the class has the destructor of the class.
  if (F->isDestructor())
    return {G.getClass()->getDestructor(), 0};
  llvm::SmallVector<Overrider, 4> Candidates;
  for (int A = 0; A != G.size(); ++A) {
    if (!G.contains(A, Sf))
      continue;
    if (A == Sf) {
      Candidates.push_back({F, A});
      continue;
    }
    for (const FunctionDecl *M : G[A].Class->getMethods())
      if (M->isVirtual() && M->overrides(F)) {
        Candidates.push_back({M, A});
        break;
      }
  }
  // One that a class containing it overrides again is not final.
  llvm::SmallVector<Overrider, 2> Final;
  for (const Overrider &C : Candidates)
    if (llvm::none_of(Candidates, [&](const Overrider &D) {
          return D.Node != C.Node && G.contains(D.Node, C.Node);
        }))
      Final.push_back(C);
  if (Other && Final.size() > 1)
    *Other = Final[1];
  return Final.empty() ? Overrider{F, Sf} : Final[0];
}

void kern::getTableSlots(const SubobjectGraph &G, int S,
                         llvm::SmallVectorImpl<VTableSlot> &Out) {
  const RecordDecl *C = G[S].Class;
  llvm::ArrayRef<const FunctionDecl *> Table = C->getVTable();
  llvm::ArrayRef<const FunctionDecl *> Owners = C->getVTableOwners();
  for (size_t I = 0; I != Table.size(); ++I) {
    // The function C runs is of C or of a primary base: at S's address.
    const FunctionDecl *E = Table[I];
    int Sf = E->isDestructor() ? S : G.primaryDescendant(S, E->getParent());
    VTableSlot Slot;
    Slot.Owner = Owners[I];
    Slot.Final = findFinalOverrider(G, Sf < 0 ? S : Sf, E, &Slot.Other);
    Out.push_back(Slot);
  }
}

unsigned kern::getSubVTTSize(const RecordDecl *C) {
  SubobjectGraph G(C);
  llvm::SmallVector<int, 4> VPtrs;
  G.vptrNodes(VPtrs);
  unsigned Size = VPtrs.size();
  for (const FieldDecl *F : C->getBaseFields())
    if (const RecordDecl *B = RecordDecl::classOf(F);
        B && !F->isVirtualBase() && B->hasVirtualBases())
      Size += getSubVTTSize(B);
  return Size;
}

unsigned kern::getSubVTTIndex(const RecordDecl *C, const FieldDecl *Base) {
  SubobjectGraph G(C);
  llvm::SmallVector<int, 4> VPtrs;
  G.vptrNodes(VPtrs);
  unsigned Index = VPtrs.size();
  for (const FieldDecl *F : C->getBaseFields()) {
    if (F == Base)
      return Index;
    if (const RecordDecl *B = RecordDecl::classOf(F);
        B && !F->isVirtualBase() && B->hasVirtualBases())
      Index += getSubVTTSize(B);
  }
  return Index;
}

/// The nodes of X whose parts make up its VTT, in order.
static void vttParts(const SubobjectGraph &X, llvm::SmallVectorImpl<int> &Out) {
  const RecordDecl *R = X.getClass();
  llvm::ArrayRef<FieldDecl *> Fields = R->getBaseFields();
  for (size_t I = 0; I != Fields.size(); ++I)
    if (const RecordDecl *B = RecordDecl::classOf(Fields[I]);
        B && !Fields[I]->isVirtualBase() && B->hasVirtualBases())
      Out.push_back(X[0].Bases[I]);
  for (int N = 0; N != X.size(); ++N)
    if (X[N].Virtual && X[N].Class->hasVirtualBases())
      Out.push_back(N);
}

unsigned kern::getVTTIndex(const SubobjectGraph &X, int N) {
  llvm::SmallVector<int, 4> Parts;
  vttParts(X, Parts);
  unsigned Index = 0;
  for (int P : Parts) {
    if (P == N)
      return Index;
    Index += getSubVTTSize(X[P].Class);
  }
  return Index;
}

void kern::getVTTEntries(const SubobjectGraph &X,
                         llvm::SmallVectorImpl<std::pair<int, int>> &Out) {
  auto Part = [&](auto &Self, int N) -> void {
    const RecordDecl *C = X[N].Class;
    SubobjectGraph Sub(C);
    llvm::SmallVector<int, 4> VPtrs;
    Sub.vptrNodes(VPtrs);
    for (int K : VPtrs)
      Out.push_back({N, K});
    llvm::ArrayRef<FieldDecl *> Fields = C->getBaseFields();
    for (size_t I = 0; I != Fields.size(); ++I)
      if (const RecordDecl *B = RecordDecl::classOf(Fields[I]);
          B && !Fields[I]->isVirtualBase() && B->hasVirtualBases())
        Self(Self, X[N].Bases[I]);
  };
  llvm::SmallVector<int, 4> Parts;
  vttParts(X, Parts);
  for (int P : Parts)
    Part(Part, P);
}

int kern::mapSubobject(const SubobjectGraph &G, int N,
                       const SubobjectGraph &Sub, int K) {
  // The base members from the top of K's tree down to K.
  llvm::SmallVector<const FieldDecl *, 4> Down;
  int Top = K;
  while (Sub[Top].Parent >= 0) {
    Down.push_back(Sub[Top].Via);
    Top = Sub[Top].Parent;
  }
  int At = Top == 0 ? N : G.virtualBase(Sub[Top].Class);
  for (const FieldDecl *F : llvm::reverse(Down))
    At = G.baseOf(At, F);
  return At;
}

void kern::getTableFunctions(const RecordDecl *X,
                             llvm::SmallVectorImpl<const FunctionDecl *> &Out) {
  auto AddTables = [&](const SubobjectGraph &G, llvm::ArrayRef<int> Nodes) {
    for (int N : Nodes) {
      llvm::SmallVector<VTableSlot, 8> Slots;
      getTableSlots(G, N, Slots);
      for (const VTableSlot &S : Slots)
        if (!S.Final.Fn->isPure() && !llvm::is_contained(Out, S.Final.Fn))
          Out.push_back(S.Final.Fn);
    }
  };
  SubobjectGraph G(X);
  llvm::SmallVector<int, 4> VPtrs;
  G.vptrNodes(VPtrs);
  AddTables(G, VPtrs);
  if (!X->hasVirtualBases())
    return;
  llvm::SmallVector<std::pair<int, int>, 8> Entries;
  getVTTEntries(G, Entries);
  for (auto [N, K] : Entries) {
    SubobjectGraph Sub(G[N].Class);
    AddTables(Sub, {K});
  }
}

bool kern::returnNeedsAdjustment(QualType Over, QualType Base) {
  if (!Over || !Base || Over == Base)
    return false;
  QualType O, B;
  if (Over->isPointer() && Base->isPointer()) {
    O = Over->getPointee();
    B = Base->getPointee();
  } else if (Over->isReference() && Base->isReference()) {
    O = Over->getReferent();
    B = Base->getReferent();
  } else {
    return false;
  }
  if (!O->isRecord() || !B->isRecord())
    return false;
  // Through first bases that are not virtual, the address is the same.
  for (const RecordDecl *C = O->getRecordDecl(); C;) {
    if (C == B->getRecordDecl())
      return false;
    const FieldDecl *First = C->getBaseField();
    C = First && !First->isVirtualBase() ? RecordDecl::classOf(First)
                                         : nullptr;
  }
  return true;
}
