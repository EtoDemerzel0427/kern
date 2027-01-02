// The constant interpreter: bases, virtual bases and virtual calls.
#include "ast/Decl.h"
#include "kir/InterpImpl.h"

using namespace kern;
using namespace kern::kir;

/// The step from a whole object of class X to its virtual base V.
static uint64_t virtualBaseStep(const RecordDecl *X, const RecordDecl *V) {
  llvm::SmallVector<const RecordDecl *, 4> Virtual;
  X->getVirtualBases(Virtual);
  auto It = llvm::find(Virtual, V);
  assert(It != Virtual.end() && "not a virtual base of the class");
  return X->getFields().size() + uint64_t(It - Virtual.begin());
}

bool Interp::outermost(Pointer &P) {
  while (P.Depth) {
    Pointer Up = Mem.around(P);
    Place Outer;
    if (!reach(Up, Access::Use, "uses", Outer))
      return false;
    if (!Outer.S->isBasePart(Outer.S->partAt(P.Cell - Outer.Cell)))
      break;
    P = Up;
  }
  // What a reference or 'this' is bound to may be a base of an object of
  // a class derived from its type.
  if (P.Depth || !P.isObject() || !Mem[P.Alloc].isUnknownIdentity())
    return true;
  const Allocation &A = Mem[P.Alloc];
  Report.fail("needs the class of the whole object " + A.Name.str() +
              " is a part of, and which object that is is not known while "
              "compiling");
  Report.noteDeclared(A);
  return false;
}

bool Interp::virtualBaseOf(Pointer P, const RecordDecl *V, Pointer &Out) {
  if (!outermost(P))
    return false;
  const Shape *Whole = Mem.locate(P).S;
  if (!Whole->isRecord())
    return Report.fail("finds a virtual base of something that is not an "
                       "object (a bug in the compiler)");
  Out = *Mem.part(P, virtualBaseStep(Whole->R, V));
  return true;
}

int Interp::nodeOf(const SubobjectGraph &G, const Pointer &Whole,
                   const Pointer &P) {
  Place L = Mem.locate(Whole);
  int N = 0;
  while (L.Depth < P.Depth && N >= 0) {
    if (!L.S->isRecord())
      return -1;
    uint64_t Index = L.S->partAt(P.Cell - L.Cell);
    Place Next = Memory::partOf(L, Index);
    llvm::ArrayRef<FieldDecl *> Fields = L.S->R->getFields();
    // A virtual base comes after the members: only the whole object has
    // these.
    N = Index < Fields.size() ? G.baseOf(N, Fields[Index])
                              : G.virtualBase(Next.S->R);
    L = Next;
  }
  return N;
}

Pointer Interp::addressOf(const SubobjectGraph &G, const Pointer &Whole,
                          int N) {
  llvm::SmallVector<const FieldDecl *, 4> Way;
  G.pathTo(N, Way);
  Pointer P = Whole;
  for (const FieldDecl *F : Way)
    P = F->isVirtualBase()
            ? *Mem.part(Whole, virtualBaseStep(G.getClass(),
                                               RecordDecl::classOf(F)))
            : *Mem.part(P, F->getIndex());
  return P;
}

bool Interp::setDynamic(const Pointer &P, const RecordDecl *R) {
  Pointer Whole = P;
  if (!outermost(Whole))
    return false;
  Place X = Mem.locate(Whole);
  if (!X.S->isRecord())
    return Report.fail("sets the class of something that is not an object (a "
                       "bug in the compiler)");
  SubobjectGraph G(X.S->R);
  int S = nodeOf(G, Whole, P);
  if (S < 0)
    return Report.fail("sets the class of an object it cannot place (a bug in "
                       "the compiler)");
  auto &Owners = Mem.getDynamic(X, /*Make=*/true)->Owners;
  if (Owners.empty())
    Owners.assign(G.size(), {-1, nullptr});
  if (S == 0 && R == G.getClass()) {
    Owners.assign(G.size(), {0, R});
    return true;
  }
  SubobjectGraph Sub(R);
  for (int K = 0; K != Sub.size(); ++K)
    Owners[mapSubobject(G, S, Sub, K)] = {S, R};
  return true;
}

bool Interp::dispatch(const FunctionDecl *&Callee, Pointer &This) {
  // The class that decides calls through This now: the whole object
  // around it records it for each of its parts (setDynamic).
  if (!This.isObject())
    return true;
  Pointer Whole = This;
  if (!outermost(Whole))
    return false;
  Place X = Mem.locate(Whole);
  const Dynamic *D = Mem.getDynamic(X);
  if (!X.S->isRecord() || !D)
    return true;
  SubobjectGraph G(X.S->R);
  int Here = nodeOf(G, Whole, This);
  if (Here < 0)
    return true;
  auto [S, R] = D->Owners[Here];
  if (!R)
    return true;

  // Which base of the class R This is, and what the tables of a compiled
  // program run for it (the same function, findFinalOverrider).
  bool Same = S == 0 && R == G.getClass();
  SubobjectGraph Own(R);
  auto ToWhole = [&, S = S](int K) {
    return Same ? K : mapSubobject(G, S, Own, K);
  };
  int N = 0;
  while (N != Own.size() && ToWhole(N) != Here)
    ++N;
  if (N == Own.size())
    return true;
  if (!Callee->isDestructor() && Own[N].Class != Callee->getParent())
    N = Own.primaryDescendant(N, Callee->getParent());
  if (N < 0)
    return true;
  Overrider O = findFinalOverrider(Own, N, Callee);

  // 'this' for it is the object of the class that declares it, as a thunk
  // makes it in a compiled program.
  This = addressOf(G, Whole, ToWhole(O.Node));
  Callee = O.Fn;
  return true;
}

bool Interp::adjustCovariant(QualType Over, QualType Base, Datum &Result) {
  // "Derived* clone() override" called as "Base* clone()": the caller
  // gets the Base in the Derived, as a thunk gives it.
  if (!Over || !Base || Over == Base || !Format::of(Over).isAddress() ||
      Result.Ptr.isNull())
    return true;
  QualType O = Over->isPointer() ? Over->getPointee() : Over->getReferent();
  QualType B = Base->isPointer() ? Base->getPointee() : Base->getReferent();
  llvm::SmallVector<const FieldDecl *, 4> Way;
  if (!O || !B || !O->isRecord() || !B->isRecord() ||
      !O->getRecordDecl()->findBasePath(B->getRecordDecl(), Way))
    return true;
  Pointer P = Result.Ptr;
  for (const FieldDecl *F : Way) {
    if (!F->isVirtualBase())
      P = *Mem.part(P, F->getIndex());
    else if (!virtualBaseOf(P, RecordDecl::classOf(F), P))
      return false;
  }
  Result = Datum(P);
  return true;
}

bool Interp::outer(Frame &Fr, const Inst &I, Datum &Out) {
  const Pointer &P = Fr.pointer(I.A);
  if (P.isNull() && (I.Flags & BaseKeepsNull)) {
    Out = Datum(P);
    return true;
  }
  if (P.isObject() && !P.Depth && Mem[P.Alloc].isUnknownIdentity()) {
    const Allocation &A = Mem[P.Alloc];
    Report.fail("casts " + A.Name.str() + " to a class derived from its "
                "type, and whether it is a part of an object of that class "
                "is not known while compiling");
    Report.noteDeclared(A);
    return false;
  }
  if (P.isObject() && P.Depth) {
    Place L = Mem.locate(P);
    if (L.Parent->R == Fr.type(I)->getRecordDecl() && L.Index == I.B) {
      Out = Datum(Mem.around(P));
      return true;
    }
  }
  return Report.fail("casts a pointer to a base to the class around it, and "
                     "the object is not part of one");
}

bool Interp::completeObject(const Pointer &P, Datum &Out) {
  Pointer Whole = P;
  Place L;
  // Outside its lifetime it is undefined (C++ [basic.life]/6.5).
  if (!P.isNull() && (!reach(P, Access::Use, "uses dynamic_cast on", L) ||
                      !outermost(Whole)))
    return false;
  Out = Datum(Whole);
  return true;
}

bool Interp::virtualBase(Frame &Fr, const Inst &I, Datum &Out) {
  // Where the whole object around A has it: what the table of A says.
  const Pointer &P = Fr.pointer(I.A);
  Place L;
  Pointer In;
  const FieldDecl *M = Fr.type(I)->getRecordDecl()->getFields()[I.B];
  if (!reach(P, Access::Use, P.isNull() ? "finds a virtual base"
                                        : "finds a virtual base of", L) ||
      !virtualBaseOf(P, RecordDecl::classOf(M), In))
    return false;
  Out = Datum(In);
  return true;
}

bool Interp::virtualBaseAt(Frame &Fr, const Inst &I, Datum &Out) {
  const RecordDecl *R = Fr.type(I)->getRecordDecl();
  std::optional<Pointer> P =
      Mem.part(Fr.pointer(I.A), R->getFields().size() + I.B);
  if (!P)
    return Report.fail("finds a virtual base that is not there (a bug in the "
                       "compiler)");
  Out = Datum(*P);
  return true;
}

bool Interp::vtt(Frame &Fr, const Inst &I, Datum &Out) {
  uint32_t Id = Constants.vtt(Fr.type(I)->getRecordDecl());
  Out = Datum(*Mem.part(Pointer::to(Id), I.B));
  return true;
}
