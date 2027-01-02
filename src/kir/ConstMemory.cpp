#include "kir/ConstMemory.h"
#include "ast/ASTContext.h"
#include "ast/Decl.h"
#include "ast/Subobjects.h"

using namespace kern;
using namespace kern::kir;

//===----------------------------------------------------------------------===//
// Objects from outside the computation
//===----------------------------------------------------------------------===//

uint32_t ConstMemory::string(llvm::StringRef Bytes) {
  uint32_t &Id = Strings[Bytes];
  if (Id)
    return Id;
  const Shape *S = Mem.Types.array(Ctx.getCharType(), Bytes.size() + 1);
  Id = Mem.allocate(Allocation::String, S, {"a string literal"}, {});
  Allocation &A = Mem[Id];
  Mem.zero({&A, S});
  for (size_t I = 0; I != Bytes.size(); ++I)
    A.Values[I].Bits = uint8_t(Bytes[I]);
  A.ReadOnly = true;
  return Id;
}

bool ConstMemory::loadAll(uint32_t Id, const ConstValue *V) {
  Allocation &A = Mem[Id];
  if (!Report.checkSize(A.S))
    return false;
  Mem.fill(A);
  A.ReadOnly = true;
  return load(V, {&A, A.S}) || Report.failOfErrors();
}

// Each object is made before its value is filled in, so that an address of
// the object in the value is of this allocation.

uint32_t ConstMemory::variable(const VarDecl *V) {
  if (uint32_t Id = Variables.lookup(V))
    return Id;
  QualType T;
  const ConstValue *Value = nullptr;
  if (V->isGlobal()) {
    T = V->getType();
    Value = V->isConstexpr() ? V->getValue() : nullptr;
  } else {
    Value = Host.getLocalConstant(V, T);
  }
  if (!T) {
    Report.failOfErrors();
    return 0;
  }
  uint32_t Id = Mem.allocateOpaque(Allocation::Constant,
                                   Mem.Types.of(T.withoutConst()),
                                   {V->getName(), ObjectName::Quoted},
                                   V->getNameLoc());
  Variables[V] = Id;
  Allocation &A = Mem[Id];
  Source &From = Mem.describe(A);
  From.LocalConstant = !V->isGlobal();
  if (V->isGlobal()) {
    From.Var = V;
    if (!V->isConstexpr()) {
      // A constinit variable: an object, but the program can change it.
      From.NotConstant = V;
      return Id;
    }
    if (!Value && V->isAsked(Property::Value)) {
      // This computation gives its value.
      A.Pending = true;
      return Id;
    }
  }
  return loadAll(Id, Value) ? Id : 0;
}

uint32_t ConstMemory::temporary(const VarDecl *V) {
  if (uint32_t Id = Temporaries.lookup(V))
    return Id;
  QualType T = V->getTemporaryType();
  if (!T) {
    Report.failOfErrors();
    return 0;
  }
  uint32_t Id = Mem.allocateOpaque(Allocation::Constant,
                                   Mem.Types.of(T.withoutConst()),
                                   {V->getName(), ObjectName::BoundTo},
                                   V->getNameLoc());
  Temporaries[V] = Id;
  Allocation &A = Mem[Id];
  Source &From = Mem.describe(A);
  From.Var = V;
  From.BoundTemporary = true;
  // Not const, it is not a constant: only its address is (C++
  // [expr.const], "usable in constant expressions").
  if (!T.isConst()) {
    From.NotConstant = V;
    return Id;
  }
  return loadAll(Id, V->getTemporaryValue()) ? Id : 0;
}

uint32_t ConstMemory::staticLocal(const StaticLocalRef &S) {
  uint32_t &Known = Statics[{S.Var, S.Owner}];
  if (Known)
    return Known;
  // A reference holds an address, unless it holds the temporary it is
  // bound to (StaticLocalRef::Object).
  QualType T = S.Object ? S.Object.withoutConst() : S.Ty;
  uint32_t Id = Known = Mem.allocateOpaque(
      Allocation::Constant, Mem.Types.of(T),
      {S.Var->getName(), ObjectName::Quoted}, S.Var->getNameLoc());
  Allocation &A = Mem[Id];
  Source &From = Mem.describe(A);
  // Kept for its address in a constant (ConstValue::Address).
  From.Static = Ctx.create<StaticLocalRef>(S);
  // Only a constant has a value here: the program can change any other,
  // and a temporary that is not const.
  if (!S.Var->isConstexpr() || !S.Init || !T ||
      (S.Ty->isReference() && S.Object && !S.Object.isConst())) {
    From.NotConstant = S.Var;
    return Id;
  }
  return loadAll(Id, S.Init) ? Id : 0;
}

uint32_t ConstMemory::object(const ConstValue *Init, QualType T,
                             const VarDecl *Var) {
  if (uint32_t Id = Objects.lookup(Init))
    return Id;
  // Without a variable: what a consteval function gave.
  ObjectName Name{"a value computed while compiling"};
  if (Var)
    Name = {Var->getName(), ObjectName::Quoted};
  uint32_t Id =
      Mem.allocateOpaque(Allocation::Constant, Mem.Types.of(T), Name,
                         Var ? Var->getNameLoc() : llvm::SMLoc());
  Objects[Init] = Id;
  if (!Var) {
    Source &From = Mem.describe(Mem[Id]);
    From.Unnamed = Init;
    From.UnnamedType = T;
  }
  return loadAll(Id, Init) ? Id : 0;
}

uint32_t ConstMemory::unknown(const UnknownRef &U) {
  uint32_t &Id = Unknowns[{U.D, int(U.TheKind)}];
  if (Id)
    return Id;
  ObjectName Name;
  if (U.TheKind == UnknownRef::This)
    Name = {U.Ty->getRecordDecl()->getClosure() ? "the lambda's object"
                                                : "'*this'"};
  else
    Name = {U.D->getName(), U.TheKind == UnknownRef::Reference
                                ? ObjectName::ReferredTo
                                : ObjectName::Quoted};
  Id = Mem.allocateOpaque(Allocation::Constant, Mem.Types.of(U.Ty), Name,
                          U.D ? U.D->getNameLoc() : llvm::SMLoc());
  Mem.describe(Mem[Id]).Unknown = &U;
  return Id;
}

uint32_t ConstMemory::vtt(const RecordDecl *X) {
  uint32_t &Id = VTTs[X];
  if (Id)
    return Id;
  llvm::SmallVector<std::pair<int, int>, 8> Entries;
  getVTTEntries(SubobjectGraph(X), Entries);
  const Shape *S = Mem.Types.array(Ctx.getPointerType(Ctx.getVoidType()),
                                   Entries.size());
  Id = Mem.allocate(Allocation::Constant, S,
                    {X->getName(), ObjectName::TableOf}, {});
  Mem.zero({&Mem[Id], S});
  Mem[Id].ReadOnly = true;
  return Id;
}

//===----------------------------------------------------------------------===//
// Loading
//===----------------------------------------------------------------------===//

bool ConstMemory::load(const ConstValue *V, const Place &P) {
  if (!V)
    return false;
  if (V->TheKind == ConstValue::Zero)
    Mem.zero(P);
  else if (P.S->isScalar())
    return loadValue(V, P);
  else if (!loadParts(V, P))
    return false;
  // A constant is a whole object that has been constructed: its class
  // decides every virtual call through it and its bases.
  if (P.S->isRecord() && !P.S->IsBase && P.S->R->isDynamic())
    Mem.getDynamic(P, /*Make=*/true)
        ->Owners.assign(SubobjectGraph(P.S->R).size(), {0, P.S->R});
  return true;
}

bool ConstMemory::loadParts(const ConstValue *V, const Place &P) {
  const Shape &S = *P.S;
  if (V->TheKind == ConstValue::Union) {
    if (!S.isUnion())
      return false;
    if (V->Members.empty())
      return true;
    if (V->Int64 >= S.Parts.size())
      return false;
    Mem.activate(P, unsigned(V->Int64));
    return load(V->Members[0], Memory::partOf(P, V->Int64));
  }
  if (V->TheKind != ConstValue::Aggregate || S.isUnion() ||
      V->Members.size() != S.size())
    return false;
  for (uint64_t I = 0; I != S.size(); ++I) {
    // Nothing is where the member for a virtual base is.
    if (S.isRecord() && I < S.R->getFields().size() &&
        S.R->getFields()[I]->isVirtualBase())
      continue;
    if (!load(V->Members[I], Memory::partOf(P, I)))
      return false;
  }
  return true;
}

bool ConstMemory::loadValue(const ConstValue *V, const Place &P) {
  Format F = P.S->Fmt;
  Datum &Out = P.value();
  P.state() = CellState::set();
  switch (V->TheKind) {
  case ConstValue::Int:
    Out = Datum(scalar::wrap(V->Int64, F));
    return F.isInt();
  case ConstValue::Float:
    if (!F.isFloat())
      return false;
    Out = Datum(scalar::fromFloat(
        parseFloatDigits(scalar::semanticsOf(F), V->Digits)));
    return true;
  default:
    break;
  }
  if (!F.isAddress())
    return false;
  switch (V->TheKind) {
  case ConstValue::String: {
    std::optional<Pointer> At = Mem.follow(string(V->Digits),
                                           {uint32_t(V->Int64)}, false);
    if (At)
      Out = Datum(*At);
    return At.has_value();
  }
  case ConstValue::Function:
    Out = Datum(Pointer::toFunction(V->Fn));
    return V->Fn != nullptr;
  case ConstValue::Address:
    if (!V->Var && !V->Static)
      return false;
    return loadAddress(V,
                       V->Static      ? staticLocal(*V->Static)
                       : V->Temporary ? temporary(V->Var)
                                      : variable(V->Var),
                       Out);
  case ConstValue::Object:
    return V->Members.size() == 1 &&
           loadAddress(V, object(V->Members[0], V->ObjectType, nullptr), Out);
  default:
    return false;
  }
}

bool ConstMemory::loadAddress(const ConstValue *V, uint32_t Alloc,
                              Datum &Out) {
  if (!Alloc)
    return false;
  std::optional<Pointer> P = Mem.follow(Alloc, V->Path, V->Int64 != 0);
  if (P)
    Out = Datum(*P);
  return P.has_value();
}

//===----------------------------------------------------------------------===//
// Saving
//===----------------------------------------------------------------------===//

ConstValue *ConstMemory::make(ConstValue::Kind K) const {
  auto *V = Ctx.create<ConstValue>();
  V->TheKind = K;
  return V;
}

ConstValue *ConstMemory::makeAddress(ConstValue::Kind K,
                                     const Pointer &P) const {
  llvm::SmallVector<uint32_t, 8> Path;
  bool PastEnd;
  Mem.getPath(P, Path, PastEnd);
  ConstValue *V = make(K);
  V->Path = Ctx.copyArray(llvm::ArrayRef<uint32_t>(Path));
  V->Int64 = PastEnd;
  return V;
}

const ConstValue *ConstMemory::save(const Datum &V, QualType T) {
  Format F = Format::of(T);
  if (F.isInt()) {
    ConstValue *C = make(ConstValue::Int);
    C->Int64 = V.Bits;
    return C;
  }
  if (F.isFloat()) {
    ConstValue *C = make(ConstValue::Float);
    C->Digits = Ctx.copyString(getFloatDigits(scalar::toFloat(V.Bits, F)));
    return C;
  }
  return saveAddress(V.Ptr);
}

const ConstValue *ConstMemory::saveAddress(const Pointer &P) {
  if (P.isNull())
    return make(ConstValue::Zero);
  if (const FunctionDecl *F = P.getFunction()) {
    ConstValue *C = make(ConstValue::Function);
    C->Fn = F;
    return C;
  }
  const Allocation &A = Mem[P.Alloc];
  if (A.Kind == Allocation::String && P.Depth == 1) {
    std::string Bytes;
    for (uint64_t I = 0; I + 1 < A.S->Count; ++I)
      Bytes += char(A.Values[I].Bits);
    ConstValue *C = make(ConstValue::String);
    C->Digits = Ctx.copyString(Bytes);
    C->Int64 = Mem.elementOf(P).Index;
    return C;
  }
  if (A.From->Unknown)
    return failToSaveAddress(P);
  // A constant object without a name, such as a place in the source.
  if (A.From->Unnamed) {
    ConstValue *C = makeAddress(ConstValue::Object, P);
    C->Members =
        Ctx.copyArray(llvm::ArrayRef<const ConstValue *>(A.From->Unnamed));
    C->ObjectType = A.From->UnnamedType;
    return C;
  }
  // An object that lives as long as the program: a variable, or the object
  // the computation makes, which is that of a variable.
  const VarDecl *Var = A.Kind == Allocation::Result ? Host.getResultVariable()
                                                    : A.From->Var;
  if (!Var && !A.From->Static)
    return failToSaveAddress(P);
  ConstValue *C = makeAddress(ConstValue::Address, P);
  C->Var = Var;
  C->Temporary = A.From->BoundTemporary;
  C->Static = A.From->Static;
  return C;
}

const ConstValue *ConstMemory::failToSaveAddress(const Pointer &P) {
  const Allocation &A = Mem[P.Alloc];
  if (A.From->Unknown && A.From->Unknown->TheKind == UnknownRef::Object) {
    bool Param = llvm::isa<ParamDecl>(A.From->Unknown->D);
    Report.fail("gives the address of " + Report.describe(P) +
                (Param ? ", a parameter" : ", a local variable") +
                ": an address that is a constant has to be of an object that "
                "lives as long as the program" +
                (Param ? "" : "; 'static' makes it one"));
    Report.noteDeclared(A);
    return nullptr;
  }
  if (A.From->Unknown) {
    Report.fail("gives the address of " + Report.describe(P) +
                InterpReport::whyUnknown(*A.From->Unknown));
    Report.noteDeclared(A);
    return nullptr;
  }
  switch (A.Kind) {
  // The objects of the computation itself are gone once it is over.
  case Allocation::Local:
  case Allocation::Temporary:
  case Allocation::Result:
    Report.fail("gives the address of " + Report.describe(P) +
                ", which does not outlive the computation");
    break;
  case Allocation::Heap:
    Report.fail("gives the address of memory from 'std::allocate', which is "
                "freed before the computation ends");
    break;
  case Allocation::Constant:
  case Allocation::String:
    if (!A.From->LocalConstant) {
      Report.fail("gives a pointer to " + Report.describe(P) +
                  ", and a constant that holds such a pointer is not "
                  "implemented yet");
      return nullptr;
    }
    Report.fail("gives the address of " + A.Name.str() +
                ", a local variable: an address that is a constant has to be "
                "of an object that lives as long as the program; 'static' "
                "makes it one");
    break;
  }
  Report.noteOrigin(A);
  return nullptr;
}

/// "u.i", "[3].x".
std::string ConstMemory::spell(const Trail *T) {
  if (!T || !T->P.Parent)
    return "";
  std::string Path = spell(T->Up);
  const Shape &In = *T->P.Parent;
  if (In.isArray())
    return Path + "[" + std::to_string(T->P.Index) + "]";
  return Path + (Path.empty() ? "" : ".") +
         (In.isBasePart(T->P.Index)
              ? toString(T->P.S->Ty)
              : In.R->getFields()[T->P.Index]->getName().str());
}

const ConstValue *ConstMemory::failToSave(const Place &P, const Trail *Here) {
  std::string Path = spell(Here);
  if (P.state().has(P.Depth)) {
    if (Path.empty())
      Report.fail("leaves the value without a value");
    else
      Report.fail("leaves '" + Path + "' in the value without a value");
  } else {
    std::string What =
        Path.empty() ? std::string("the value") : "'" + Path + "' in the value";
    Report.fail(P.state().reason() == CellState::Ended
                    ? "leaves " + What + " after its lifetime ended"
                    : "leaves " + What + " without an object in it");
  }
  if (P.Parent && P.Parent->isRecord() &&
      P.Index < P.Parent->R->getFields().size()) {
    const FieldDecl *F = P.Parent->R->getFields()[P.Index];
    Report.noteAt(F->getNameLoc(), "'" + F->getName() + "' is declared here");
  }
  return nullptr;
}

const ConstValue *ConstMemory::save(const Place &P, const Trail *Up) {
  Trail Here{Up, P};
  if (!P.state().has(P.Depth))
    return failToSave(P, &Here);
  if (!P.S->isScalar())
    return saveParts(P, &Here);
  if (!P.state().isSet())
    return failToSave(P, &Here);
  return save(P.value(), P.S->Ty);
}

const ConstValue *ConstMemory::saveParts(const Place &P, const Trail *Here) {
  const Shape &S = *P.S;
  if (S.isUnion()) {
    ConstValue *V = make(ConstValue::Union);
    int Active = Memory::getActive(P);
    if (Active < 0)
      return V;
    const ConstValue *Held = save(Memory::partOf(P, Active), Here);
    if (!Held)
      return nullptr;
    V->Int64 = uint64_t(Active);
    V->Members = Ctx.copyArray<const ConstValue *>({Held});
    return V;
  }
  // The elements of a table of numbers that are the same share one value.
  bool Numbers = S.isArray() && S.Elem->Fmt.isInt();
  llvm::DenseMap<uint64_t, const ConstValue *> Same;
  std::vector<const ConstValue *> Members;
  Members.reserve(S.size());
  for (uint64_t I = 0; I != S.size(); ++I) {
    Place Q = Memory::partOf(P, I);
    if (S.isRecord() && I < S.R->getFields().size() &&
        S.R->getFields()[I]->isVirtualBase()) { // the whole object holds it
      Members.push_back(make(ConstValue::Zero));
      continue;
    }
    bool Shared = Numbers && Q.state().isSet() && Q.value().Bits < 1u << 16;
    const ConstValue *M = Shared ? Same.lookup(Q.value().Bits) : nullptr;
    if (!M)
      M = save(Q, Here);
    if (!M)
      return nullptr;
    if (Shared)
      Same[Q.value().Bits] = M;
    Members.push_back(M);
  }
  ConstValue *V = make(ConstValue::Aggregate);
  V->Members = Ctx.copyArray<const ConstValue *>(Members);
  return V;
}
