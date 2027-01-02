#include "kir/KIR.h"
#include "kir/InterpCode.h"
#include "ast/Subobjects.h"

#include "ast/Decl.h"
#include "ast/Mangle.h"
#include "llvm/ADT/APInt.h"
#include "llvm/ADT/SmallVector.h"
#include "llvm/ADT/Twine.h"
#include "llvm/Support/raw_ostream.h"

using namespace kern;
using namespace kern::kir;

const char *kir::getName(Op O) {
  switch (O) {
  case Op::Invalid:     return "invalid";
  case Op::Param:       return "param";
  case Op::ConstInt:    return "int";
  case Op::ConstFloat:  return "float";
  case Op::ConstNull:   return "null";
  case Op::Consteval:   return "consteval";
  case Op::String:      return "string";
  case Op::Global:      return "global";
  case Op::LocalConst:  return "localconst";
  case Op::Unknown:     return "unknown";
  case Op::Static:      return "static";
  case Op::ConstObject: return "constobject";
  case Op::StaticBegin: return "static.begin";
  case Op::StaticDone:  return "static.done";
  case Op::AtExit:      return "atexit";
  case Op::Function:    return "function";
  case Op::Slot:        return "slot";
  case Op::End:         return "end";
  case Op::Load:        return "load";
  case Op::Store:       return "store";
  case Op::AtomicLoad:
    return "atomic.load";
  case Op::AtomicStore:
    return "atomic.store";
  case Op::AtomicUpdate:
    return "atomic.update";
  case Op::AtomicCompareExchange:
    return "atomic.cmpxchg";
  case Op::AtomicFence:
    return "atomic.fence";
  case Op::CpuCounter:
    return "cpu.counter";
  case Op::Zero:        return "zero";
  case Op::Copy:        return "copy";
  case Op::BitCast:     return "bit_cast";
  case Op::Field:       return "field";
  case Op::Decay:       return "decay";
  case Op::Outer:       return "outer";
  case Op::CompleteObject: return "complete";
  case Op::Reinterpret: return "reinterpret";
  case Op::VBase:       return "vbase";
  case Op::VBaseAt:     return "vbase.at";
  case Op::VTT:         return "vtt";
  case Op::SetVPtrVTT:  return "setvptr.vtt";
  case Op::Offset:      return "offset";
  case Op::PtrDiff:     return "ptrdiff";
  case Op::Neg:         return "neg";
  case Op::Not:         return "not";
  case Op::PopCount:    return "popcount";
  case Op::CountLeadingZeros: return "clz";
  case Op::CountTrailingZeros: return "ctz";
  case Op::ByteSwap:    return "bswap";
  case Op::Sqrt:
    return "sqrt";
  case Op::Floor:
    return "floor";
  case Op::Ceil:
    return "ceil";
  case Op::Trunc:
    return "trunc";
  case Op::Round:
    return "round";
  case Op::FAbs:
    return "fabs";
  case Op::Add:         return "add";
  case Op::Sub:         return "sub";
  case Op::Mul:         return "mul";
  case Op::MulHigh:     return "mul.high";
  case Op::Lanes:       return "lanes";
  case Op::Div:         return "div";
  case Op::Rem:         return "rem";
  case Op::Shl:         return "shl";
  case Op::Shr:         return "shr";
  case Op::And:         return "and";
  case Op::Xor:         return "xor";
  case Op::Or:          return "or";
  case Op::Lt:          return "lt";
  case Op::Gt:          return "gt";
  case Op::Le:          return "le";
  case Op::Ge:          return "ge";
  case Op::Eq:          return "eq";
  case Op::Ne:          return "ne";
  case Op::Convert:     return "convert";
  case Op::Phi:         return "phi";
  case Op::Call:        return "call";
  case Op::CallIndirect: return "call.indirect";
  case Op::Allocate:    return "allocate";
  case Op::Deallocate:  return "deallocate";
  case Op::IsWithinLifetime: return "within_lifetime";
  case Op::Begin:       return "begin";
  case Op::Finish:      return "finish";
  case Op::Alive:       return "alive";
  case Op::Activate:    return "activate";
  case Op::SetVPtr:     return "setvptr";
  case Op::Jump:        return "jump";
  case Op::Branch:      return "branch";
  case Op::Switch:      return "switch";
  case Op::Return:      return "return";
  case Op::Unreachable: return "unreachable";
  case Op::Trap:        return "trap";
  }
  return "?";
}

//===----------------------------------------------------------------------===//
// Function
//===----------------------------------------------------------------------===//

Function::Function(const FunctionDecl *Decl) : Decl(Decl) {
  Insts.emplace_back();  // value 0 is "no value"
  Locs.emplace_back();
  Types.emplace_back();  // type 0 is "an address"
}

Function::Function(QualType Result) : Function(nullptr) {
  ConstantResult = Result;
}

QualType Function::getResultType() const {
  if (IsExit)
    return {};
  return Decl ? Decl->getReturnType() : ConstantResult;
}

Function::Function(const StaticLocalRef &S)
    : Function(S.Owner) {
  IsExit = true;
  ExitOf = S;
}

void Function::getSuccessors(Block B,
                             llvm::SmallVectorImpl<Block> &Out) const {
  const BlockData &Data = Blocks[B.Id];
  if (Data.Insts.empty())
    return;
  const Inst &Last = Insts[Data.Insts.back()];
  if (Last.Opcode == Op::Jump) {
    Out.push_back({Last.A});
  } else if (Last.Opcode == Op::Branch) {
    Out.push_back({Last.B});
    Out.push_back({Last.C});
  } else if (Last.Opcode == Op::Switch) {
    llvm::ArrayRef<uint32_t> Ops = getOperands(Last.B, 1 + Last.C * 2);
    Out.push_back({Ops[0]});
    for (unsigned I = 0; I != Last.C; ++I)
      Out.push_back({Ops[2 + I * 2]});
  }
}

std::vector<Block> Function::getBlockOrder() const {
  // Reverse post-order of a depth-first walk from the entry block.
  std::vector<Block> PostOrder;
  if (Blocks.empty())
    return PostOrder;
  std::vector<bool> Seen(Blocks.size());
  struct Frame {
    Block B;
    llvm::SmallVector<Block, 2> Succs;
    unsigned Next = 0;
  };
  std::vector<Frame> Stack;
  auto Push = [&](Block B) {
    Seen[B.Id] = true;
    Stack.push_back({B, {}, 0});
    getSuccessors(B, Stack.back().Succs);
    // The second successor is walked first, so that the first one, the
    // "then" side of a branch, comes out right behind its block.
    std::reverse(Stack.back().Succs.begin(), Stack.back().Succs.end());
  };
  Push({0});
  while (!Stack.empty()) {
    Frame &Top = Stack.back();
    if (Top.Next == Top.Succs.size()) {
      PostOrder.push_back(Top.B);
      Stack.pop_back();
      continue;
    }
    Block S = Top.Succs[Top.Next++];
    if (!Seen[S.Id])
      Push(S);
  }
  std::reverse(PostOrder.begin(), PostOrder.end());
  return PostOrder;
}

//===----------------------------------------------------------------------===//
// Builder
//===----------------------------------------------------------------------===//

void Builder::reset(Function &Fn) {
  F = &Fn;
  Cur = {};
  Loc = {};
  Line = {};
  Scope = 0;
  TypeIndex.clear();
  CalleeIndex.clear();
}

void Builder::startDebugInfo(llvm::SMLoc Where) {
  F->Debug = std::make_unique<DebugInfo>();
  F->Debug->Scopes.push_back({0, Where});
  F->Debug->Places.resize(F->Insts.size());
}

void Builder::startBody() {
  if (F->Debug)
    F->Debug->BodyStart = F->Insts.size();
}

void Builder::pushScope(llvm::SMLoc Where) {
  if (!F->Debug)
    return;
  F->Debug->Scopes.push_back({Scope, Where});
  Scope = F->Debug->Scopes.size() - 1;
}

void Builder::popScope() {
  if (F->Debug)
    Scope = F->Debug->Scopes[Scope].Parent;
}

void Builder::variable(DebugInfo::Variable V) {
  if (!F->Debug)
    return;
  V.Scope = Scope;
  V.At = Cur.Id;
  V.Before = F->Blocks[Cur.Id].Insts.size();
  F->Debug->Variables.push_back(V);
}

void Builder::staticVariable(DebugInfo::Variable V, const StaticLocalRef &S) {
  if (!F->Debug)
    return;
  V.Static = internStatic(S);
  variable(V);
}

uint32_t Builder::internType(QualType T) {
  // const does not change what an instruction does.
  if (!T)
    return 0;
  // An enum is the integers it is stored as from here on.
  T = getRepresentation(T);
  auto [It, New] = TypeIndex.try_emplace(T.getType(), F->Types.size());
  if (New)
    F->Types.push_back(QualType(T.getType(), false));
  return It->second;
}

uint32_t Builder::internString(llvm::StringRef S) {
  F->Strings.emplace_back(S);
  return F->Strings.size() - 1;
}

uint32_t Builder::internCallee(const FunctionDecl *Callee) {
  auto [It, New] = CalleeIndex.try_emplace(Callee, F->Callees.size());
  if (New)
    F->Callees.push_back(Callee);
  return It->second;
}

Block Builder::createBlock(const char *Name) {
  F->Blocks.push_back({Name, {}});
  return {static_cast<uint32_t>(F->Blocks.size() - 1)};
}

bool Builder::hasTerminator() const {
  const BlockData &Data = F->Blocks[Cur.Id];
  return !Data.Insts.empty() &&
         isTerminator(F->Insts[Data.Insts.back()].Opcode);
}

Value Builder::append(Inst I) {
  assert(Cur && "no block to add the instruction to");
  assert(!hasTerminator() && "the block has ended");
  F->Insts.push_back(I);
  F->Locs.push_back(Loc);
  if (F->Debug)
    F->Debug->Places.push_back({getCurrentLine(), Scope});
  uint32_t Id = F->Insts.size() - 1;
  F->Blocks[Cur.Id].Insts.push_back(Id);
  return {Id};
}

Value Builder::param(unsigned Index, QualType T) {
  return append({Op::Param, 0, internType(T), Index, 0, 0});
}

Value Builder::constInt(QualType T, uint64_t V) {
  F->Ints.push_back(V);
  return append({Op::ConstInt, 0, internType(T),
                 static_cast<uint32_t>(F->Ints.size() - 1), 0, 0});
}

Value Builder::constFloat(QualType T, llvm::StringRef Digits) {
  return append(
      {Op::ConstFloat, 0, internType(T), internString(Digits), 0, 0});
}

Value Builder::constNull() { return append({Op::ConstNull, 0, 0, 0, 0, 0}); }

Value Builder::whileCompiling(QualType Bool) {
  return append({Op::Consteval, 0, internType(Bool), 0, 0, 0});
}

Value Builder::string(llvm::StringRef Bytes) {
  return append({Op::String, 0, 0, internString(Bytes), 0, 0});
}

Value Builder::global(const VarDecl *V, bool Temporary) {
  auto It = std::find(F->Globals.begin(), F->Globals.end(), V);
  uint32_t Index = It - F->Globals.begin();
  if (It == F->Globals.end())
    F->Globals.push_back(V);
  return append({Op::Global, uint8_t(Temporary ? GlobalTemporary : 0), 0,
                 Index, 0, 0});
}

Value Builder::localConst(const VarDecl *V) {
  auto It = std::find(F->Globals.begin(), F->Globals.end(), V);
  uint32_t Index = It - F->Globals.begin();
  if (It == F->Globals.end())
    F->Globals.push_back(V);
  return append({Op::LocalConst, 0, 0, Index, 0, 0});
}

Value Builder::unknown(const UnknownRef &U) {
  auto It = std::find_if(F->Unknowns.begin(), F->Unknowns.end(),
                         [&](const UnknownRef &X) {
                           return X.TheKind == U.TheKind && X.D == U.D;
                         });
  uint32_t Index = It - F->Unknowns.begin();
  if (It == F->Unknowns.end())
    F->Unknowns.push_back(U);
  return append({Op::Unknown, 0, 0, Index, 0, 0});
}

uint32_t Builder::internStatic(const StaticLocalRef &S) {
  for (uint32_t I = 0; I != F->Statics.size(); ++I)
    if (F->Statics[I].Var == S.Var && F->Statics[I].Owner == S.Owner)
      return I;
  F->Statics.push_back(S);
  return F->Statics.size() - 1;
}

Value Builder::staticAddr(const StaticLocalRef &S) {
  return append({Op::Static, 0, 0, internStatic(S), 0, 0});
}

Value Builder::constObject(const StaticLocalRef &C) {
  uint32_t Index = F->Constants.size();
  F->Constants.push_back(C);
  return append({Op::ConstObject, 0, 0, Index, 0, 0});
}

Value Builder::staticBegin(const StaticLocalRef &S) {
  return append({Op::StaticBegin, 0, 0, internStatic(S), 0, 0});
}

void Builder::staticDone(const StaticLocalRef &S, bool GivenUp) {
  append({Op::StaticDone, uint8_t(GivenUp ? StaticGivenUp : 0), 0,
          internStatic(S), 0, 0});
}

void Builder::atExit(const StaticLocalRef &S) {
  append({Op::AtExit, 0, 0, internStatic(S), 0, 0});
}

Value Builder::slot(QualType T, llvm::StringRef Name, bool ZeroOnEntry,
                   bool Temporary) {
  uint8_t Flags = (ZeroOnEntry ? SlotZeroed : 0) |
                  (Temporary ? SlotTemporary : 0) |
                  (T && T.isConst() && !Temporary ? SlotConst : 0);
  return append({Op::Slot, Flags, internType(T), internString(Name), 0, 0});
}

Value Builder::resultSlot(QualType T, llvm::StringRef Name) {
  uint8_t Flags = SlotResult | (T.isConst() ? SlotConst : 0);
  return append({Op::Slot, Flags, internType(T), internString(Name), 0, 0});
}

Value Builder::load(Value Addr, QualType T) {
  return append({Op::Load, 0, internType(T), Addr.Id, 0, 0});
}

void Builder::store(Value V, Value Addr, QualType T) {
  append({Op::Store, 0, internType(T), V.Id, Addr.Id, 0});
}

Value Builder::atomicLoad(Value Addr, QualType T, MemoryOrder O) {
  return append({Op::AtomicLoad, atomicFlags(O), internType(T), Addr.Id});
}

void Builder::atomicStore(Value V, Value Addr, QualType T, MemoryOrder O) {
  append({Op::AtomicStore, atomicFlags(O), internType(T), V.Id, Addr.Id});
}

Value Builder::atomicUpdate(AtomicUpdate How, Value V, Value Addr, QualType T,
                            MemoryOrder O) {
  return append({Op::AtomicUpdate, atomicFlags(O, unsigned(How)),
                 internType(T), V.Id, Addr.Id});
}

Value Builder::atomicCompareExchange(Value Addr, Value Expected, Value V,
                                     QualType T, bool Weak,
                                     MemoryOrder Success,
                                     MemoryOrder Failure) {
  uint8_t Flags =
      atomicFlags(Success, unsigned(Failure)) | (Weak ? AtomicWeak : 0);
  return append({Op::AtomicCompareExchange, Flags, internType(T), Addr.Id,
                 Expected.Id, V.Id});
}

Value Builder::lanes(LaneOp How, unsigned Lanes, QualType From, QualType To,
                     llvm::ArrayRef<Value> Values,
                     llvm::ArrayRef<uint32_t> Indices, QualType Result) {
  uint32_t FromType = internType(From), ToType = internType(To);
  uint32_t First = F->Operands.size();
  F->Operands.insert(F->Operands.end(), {Lanes, FromType, ToType});
  for (Value V : Values)
    F->Operands.push_back(V.Id);
  F->Operands.insert(F->Operands.end(), Indices.begin(), Indices.end());
  return append({Op::Lanes, uint8_t(How), internType(Result),
                 uint32_t(Values.size()), First,
                 uint32_t(F->Operands.size() - First)});
}

void Builder::atomicFence(MemoryOrder O) {
  append({Op::AtomicFence, atomicFlags(O)});
}

Value Builder::cpuCounter(CpuCounter Which, QualType T) {
  return append({Op::CpuCounter, uint8_t(Which), internType(T)});
}

void Builder::zero(Value Addr, QualType T, uint64_t Count) {
  F->Ints.push_back(Count);
  append({Op::Zero, 0, internType(T), Addr.Id,
          static_cast<uint32_t>(F->Ints.size() - 1), 0});
}

void Builder::copy(Value Dest, Value Src, QualType T) {
  append({Op::Copy, 0, internType(T), Dest.Id, Src.Id, 0});
}

Value Builder::field(Value Object, QualType Class, unsigned Index,
                     bool KeepsNull) {
  return append({Op::Field, uint8_t(KeepsNull ? BaseKeepsNull : 0),
                 internType(Class), Object.Id, Index, 0});
}

Value Builder::decay(Value Array, QualType ArrayTy) {
  return append({Op::Decay, 0, internType(ArrayTy), Array.Id, 0, 0});
}

Value Builder::reinterpret(Value Pointer) {
  return append({Op::Reinterpret, 0, 0, Pointer.Id, 0, 0});
}

Value Builder::completeObject(Value Object, QualType Class) {
  return append({Op::CompleteObject, 0, internType(Class), Object.Id, 0, 0});
}

Value Builder::outer(Value Base, QualType Class, unsigned Index,
                     bool KeepsNull) {
  return append({Op::Outer, uint8_t(KeepsNull ? BaseKeepsNull : 0),
                 internType(Class), Base.Id, Index, 0});
}

Value Builder::offset(Value Addr, Value Count, QualType Elem) {
  return append({Op::Offset, 0, internType(Elem), Addr.Id, Count.Id, 0});
}

Value Builder::ptrDiff(Value L, Value R, QualType Elem) {
  return append({Op::PtrDiff, 0, internType(Elem), L.Id, R.Id, 0});
}

void Builder::bitCast(Value Dest, QualType To, Value Src, QualType From) {
  append({Op::BitCast, 0, internType(To), Dest.Id, Src.Id, internType(From)});
}

Value Builder::countBits(Op O, Value V, QualType T, QualType Int32) {
  return append({O, 0, internType(Int32), V.Id, internType(T), 0});
}

Value Builder::unary(Op O, Value V, QualType T) {
  return append({O, 0, internType(T), V.Id, 0, 0});
}

Value Builder::binary(Op O, Value L, Value R, QualType T) {
  return append({O, 0, internType(T), L.Id, R.Id, 0});
}

Value Builder::shift(Op O, Value L, Value R, QualType LT, QualType RT) {
  return append({O, 0, internType(LT), L.Id, R.Id, internType(RT)});
}

Value Builder::convert(Value V, QualType From, QualType To) {
  return append(
      {Op::Convert, 0, internType(To), V.Id, internType(From), 0});
}

Value Builder::phi(QualType T,
                   llvm::ArrayRef<std::pair<Value, Block>> Edges) {
  uint32_t First = F->Operands.size();
  for (auto [V, B] : Edges) {
    F->Operands.push_back(V.Id);
    F->Operands.push_back(B.Id);
  }
  return append({Op::Phi, 0, internType(T), First,
                 static_cast<uint32_t>(Edges.size()), 0});
}

Value Builder::call(const FunctionDecl *Callee, llvm::ArrayRef<Value> Args,
                    QualType Result, uint8_t How) {
  uint32_t First = F->Operands.size();
  for (Value V : Args)
    F->Operands.push_back(V.Id);
  return append({Op::Call, How,
                 internType(Result),
                 internCallee(Callee), First,
                 static_cast<uint32_t>(Args.size())});
}

void Builder::setVPtr(Value Object, QualType Class) {
  // The table names its functions: they are used wherever it is, and a
  // function made from a template goes with the module that uses it.
  internTableFunctions(Class);
  append({Op::SetVPtr, 0, internType(Class), Object.Id, 0, 0});
}

void Builder::internTableFunctions(QualType Class) {
  llvm::SmallVector<const FunctionDecl *, 16> Fns;
  getTableFunctions(Class->getRecordDecl(), Fns);
  for (const FunctionDecl *Fn : Fns)
    internCallee(Fn);
}

Value Builder::vbase(Value Object, QualType Class, unsigned Index) {
  return append({Op::VBase, 0, internType(Class), Object.Id, Index, 0});
}

Value Builder::vbaseAt(Value Object, QualType Class, unsigned Index) {
  return append({Op::VBaseAt, 0, internType(Class), Object.Id, Index, 0});
}

Value Builder::vtt(QualType Class, unsigned Index) {
  internTableFunctions(Class);
  return append({Op::VTT, 0, internType(Class), 0, Index, 0});
}

void Builder::setVPtrVTT(Value Object, QualType Class, Value VTT) {
  append({Op::SetVPtrVTT, 0, internType(Class), Object.Id, VTT.Id, 0});
}

Value Builder::function(const FunctionDecl *Fn) {
  return append({Op::Function, 0, 0, internCallee(Fn), 0, 0});
}

Value Builder::callIndirect(Value Callee, QualType FnType,
                            llvm::ArrayRef<Value> Args, QualType Result) {
  uint32_t First = F->Operands.size();
  F->Operands.push_back(Callee.Id);
  for (Value V : Args)
    F->Operands.push_back(V.Id);
  return append({Op::CallIndirect, 0, internType(Result), internType(FnType),
                 First, static_cast<uint32_t>(Args.size() + 1)});
}

Value Builder::allocate(Value Count, QualType Elem) {
  return append({Op::Allocate, 0, internType(Elem), Count.Id, 0, 0});
}

void Builder::end(Value Slot) {
  append({Op::End, 0, 0, Slot.Id, 0, 0});
}

void Builder::deallocate(Value Addr, Value Count) {
  append({Op::Deallocate, 0, 0, Addr.Id, Count.Id, 0});
}

Value Builder::isWithinLifetime(Value Addr, QualType Bool) {
  return append({Op::IsWithinLifetime, 0, internType(Bool), Addr.Id, 0, 0});
}

void Builder::begin(Value Addr, QualType T) {
  append({Op::Begin, 0, internType(T), Addr.Id, 0, 0});
}

void Builder::finish(Value Addr, QualType T) {
  append({Op::Finish, 0, internType(T), Addr.Id, 0, 0});
}

void Builder::alive(Value Addr, QualType T, bool OrNotMade) {
  append({Op::Alive, uint8_t(OrNotMade ? AliveOrNotMade : 0), internType(T),
          Addr.Id, 0, 0});
}

void Builder::activate(Value Union, QualType T, unsigned Index) {
  append({Op::Activate, 0, internType(T), Union.Id, Index, 0});
}

void Builder::jump(Block Target) {
  append({Op::Jump, 0, 0, Target.Id, 0, 0});
}

void Builder::branch(Value Cond, Block Then, Block Else) {
  append({Op::Branch, 0, 0, Cond.Id, Then.Id, Else.Id});
}

void Builder::switchOn(Value V, QualType T, Block Default,
                       llvm::ArrayRef<std::pair<uint64_t, Block>> Cases) {
  uint32_t First = F->Operands.size();
  F->Operands.push_back(Default.Id);
  for (auto [Value, Target] : Cases) {
    F->Ints.push_back(Value);
    F->Operands.push_back(F->Ints.size() - 1);
    F->Operands.push_back(Target.Id);
  }
  append({Op::Switch, 0, internType(T), V.Id, First,
          static_cast<uint32_t>(Cases.size())});
}

void Builder::ret(Value V) {
  append({Op::Return, V ? ReturnValue : ReturnVoid, 0, V.Id, 0, 0});
}

void Builder::unreachable() { append({Op::Unreachable, 0, 0, 0, 0, 0}); }
void Builder::trap() { append({Op::Trap, 0, 0, 0, 0, 0}); }

//===----------------------------------------------------------------------===//
// Calling convention
//===----------------------------------------------------------------------===//

Convention Convention::of(const FunctionDecl *F, bool BaseVariant) {
  Convention C;
  C.ResultAddr = passedByAddress(F->getReturnType());
  C.This = F->isMethod();
  C.VTT = BaseVariant;
  C.NumParams = F->getParams().size();
  C.Variadic = F->isVariadic();
  return C;
}

Convention Convention::of(const FunctionType *T) {
  Convention C;
  C.ResultAddr = passedByAddress(T->getReturnType());
  C.NumParams = T->getParams().size();
  C.Variadic = T->isVariadic();
  return C;
}

//===----------------------------------------------------------------------===//
// Text
//===----------------------------------------------------------------------===//

// One instruction per line:
//
//   %5 = add int32_t %3, %4
//   store int32_t %5, %2
//   branch %7, if.then, if.end
//
// Blocks are numbered where two have the same name: "if.then.4".
void Function::print(llvm::raw_ostream &OS) const {
  OS << "func "
     << (IsExit   ? (ExitOf.Owner ? getSymbolName(ExitOf)
                                  : getSymbolName(ExitOf.Var)) +
                        ".exit"
         : Decl ? getSymbolName(Decl)
                : std::string("constant"))
     // The version of a constructor or destructor for a base of a bigger
     // object, which takes the VTT after 'this'.
     << (isBaseVariant() ? " base" : "") << " {\n";

  auto BlockName = [&](uint32_t Id) {
    return (llvm::Twine(Blocks[Id].Name) + "." + llvm::Twine(Id)).str();
  };
  auto TypeName = [&](uint32_t Index) {
    return Index == 0 ? std::string("ptr") : toString(Types[Index]);
  };

  for (Block B : getBlockOrder()) {
    OS << BlockName(B.Id) << ":";
    if (Blocks[B.Id].Hint != Likelihood::None)
      OS << (Blocks[B.Id].Hint == Likelihood::Likely ? " likely" : " unlikely");
    OS << '\n';
    for (uint32_t Id : Blocks[B.Id].Insts) {
      const Inst &I = Insts[Id];
      OS << "  ";
      bool HasValue = !isTerminator(I.Opcode) && I.Opcode != Op::Store &&
                      I.Opcode != Op::AtomicStore &&
                      I.Opcode != Op::AtomicFence &&
                      I.Opcode != Op::Zero && I.Opcode != Op::Copy &&
                      I.Opcode != Op::BitCast &&
                      I.Opcode != Op::Deallocate && I.Opcode != Op::End &&
                      I.Opcode != Op::Begin && I.Opcode != Op::Finish &&
                      I.Opcode != Op::Alive &&
                      I.Opcode != Op::Activate &&
                      I.Opcode != Op::SetVPtr &&
                      I.Opcode != Op::SetVPtrVTT &&
                      I.Opcode != Op::StaticDone && I.Opcode != Op::AtExit;
      if ((I.Opcode == Op::Call || I.Opcode == Op::CallIndirect) &&
          (!Types[I.Ty] || Types[I.Ty]->isVoid() || Types[I.Ty]->isRecord()))
        HasValue = false;
      if (HasValue)
        OS << '%' << Id << " = ";
      OS << getName(I.Opcode);

      switch (I.Opcode) {
      case Op::Param:
        OS << ' ' << TypeName(I.Ty) << ' ' << I.A;
        break;
      case Op::ConstInt:
        OS << ' ' << TypeName(I.Ty) << ' ' << Ints[I.A];
        break;
      case Op::Global:
        OS << ' ' << getSymbolName(Globals[I.A]);
        if (I.Flags == GlobalTemporary)
          OS << " temporary";
        break;
      case Op::LocalConst:
        OS << ' ' << Globals[I.A]->getName();
        break;
      case Op::Unknown:
        if (Unknowns[I.A].D)
          OS << ' ' << Unknowns[I.A].D->getName();
        else
          OS << " this";
        if (Unknowns[I.A].TheKind == UnknownRef::Reference)
          OS << " referent";
        break;
      case Op::Static:
      case Op::StaticBegin:
      case Op::StaticDone:
      case Op::AtExit:
        OS << (I.Flags & StaticGivenUp && I.Opcode == Op::StaticDone
                   ? " given_up "
                   : " ")
           << getSymbolName(Statics[I.A]);
        break;
      case Op::ConstObject:
        // Without a variable: the value of an immediate invocation.
        OS << ' '
           << (Constants[I.A].Var ? Constants[I.A].Var->getName()
                                  : llvm::StringRef("<immediate>"));
        break;
      case Op::Function:
        OS << ' ' << getSymbolName(Callees[I.A]);
        break;
      case Op::CallIndirect: {
        llvm::ArrayRef<uint32_t> Ops = getOperands(I.B, I.C);
        OS << ' ' << TypeName(I.A) << " %" << Ops[0] << '(';
        for (unsigned A = 1; A != Ops.size(); ++A)
          OS << (A > 1 ? ", " : "") << '%' << Ops[A];
        OS << ')';
        break;
      }
      case Op::ConstFloat:
        OS << ' ' << TypeName(I.Ty) << ' ' << Strings[I.A];
        break;
      case Op::ConstNull:
      case Op::Consteval:
      case Op::Unreachable:
      case Op::Trap:
        break;
      case Op::String:
        OS << " \"";
        OS.write_escaped(Strings[I.A], /*UseHexEscapes=*/true);
        OS << '"';
        break;
      case Op::Slot:
        OS << ' ' << TypeName(I.Ty);
        if (!Strings[I.A].empty())
          OS << " '" << Strings[I.A] << "'";
        if (I.Flags & SlotTemporary)
          OS << " temporary";
        if (I.Flags & SlotZeroed)
          OS << " zeroed";
        if (I.Flags & SlotConst)
          OS << " const";
        if (I.Flags & SlotResult)
          OS << " result";
        break;
      case Op::CpuCounter: {
        static const char *const Which[] = {"ticks", "ordered", "frequency"};
        OS << ' ' << TypeName(I.Ty) << ' ' << Which[I.Flags];
        break;
      }
      case Op::AtomicLoad:
      case Op::AtomicStore:
      case Op::AtomicUpdate:
      case Op::AtomicCompareExchange:
      case Op::AtomicFence: {
        static const char *const Orders[] = {"relaxed", "acquire", "release",
                                             "acq_rel", "seq_cst"};
        static const char *const Updates[] = {"xchg", "add", "sub",
                                              "and",  "or",  "xor"};
        if (I.Opcode == Op::AtomicUpdate)
          OS << ' ' << Updates[unsigned(updateOf(I.Flags))];
        if (I.Opcode == Op::AtomicCompareExchange && I.Flags & AtomicWeak)
          OS << " weak";
        if (I.Opcode != Op::AtomicFence)
          OS << ' ' << TypeName(I.Ty);
        for (uint32_t Id : {I.A, I.B, I.C})
          if (Id != 0)
            OS << (Id == I.A ? " %" : ", %") << Id;
        OS << ' ' << Orders[unsigned(orderOf(I.Flags))];
        if (I.Opcode == Op::AtomicCompareExchange)
          OS << ' ' << Orders[unsigned(failureOrderOf(I.Flags))];
        break;
      }
      case Op::Load:
      case Op::Zero:
      case Op::Alive:
        OS << ' ' << TypeName(I.Ty) << " %" << I.A;
        if (I.Opcode == Op::Zero && Ints[I.B] != 1)
          OS << ", " << Ints[I.B];
        if (I.Flags & AliveOrNotMade)
          OS << " ornotmade";
        break;
      case Op::Begin:
      case Op::Finish:
      case Op::Neg:
      case Op::Not:
      case Op::ByteSwap:
      case Op::Sqrt:
      case Op::Floor:
      case Op::Ceil:
      case Op::Trunc:
      case Op::Round:
      case Op::FAbs:
      case Op::Allocate:
        OS << ' ' << TypeName(I.Ty) << " %" << I.A;
        break;
      case Op::Deallocate:
        OS << " %" << I.A << ", %" << I.B;
        break;
      case Op::End:
      case Op::IsWithinLifetime:
      case Op::Reinterpret:
        OS << " %" << I.A;
        break;
      case Op::SetVPtr:
      case Op::CompleteObject:
      case Op::Decay:
        OS << ' ' << TypeName(I.Ty) << " %" << I.A;
        break;
      case Op::SetVPtrVTT:
        OS << ' ' << TypeName(I.Ty) << " %" << I.A << ", %" << I.B;
        break;
      case Op::VBaseAt:
        OS << ' ' << TypeName(I.Ty) << " %" << I.A << ", " << I.B;
        break;
      case Op::VTT:
        OS << ' ' << TypeName(I.Ty) << ", " << I.B;
        break;
      case Op::Field:
      case Op::VBase:
      case Op::Outer:
      case Op::Activate: {
        const RecordDecl *R = Types[I.Ty]->getRecordDecl();
        const FieldDecl *Member = R->getFields()[I.B];
        OS << ' ' << TypeName(I.Ty) << " %" << I.A << ", ";
        if (Member->isBase() && Member->getIndex() == 0)
          OS << "base";
        else if (Member->isBase())
          OS << "base." << Member->getIndex();
        else
          OS << Member->getName();
        if ((I.Opcode == Op::Field || I.Opcode == Op::Outer) &&
            (I.Flags & BaseKeepsNull))
          OS << " keepsnull";
        break;
      }
      case Op::Convert:
        OS << ' ' << TypeName(I.B) << " %" << I.A << " to " << TypeName(I.Ty);
        break;
      case Op::PopCount:
      case Op::CountLeadingZeros:
      case Op::CountTrailingZeros:
        OS << ' ' << TypeName(I.B) << " %" << I.A;
        break;
      case Op::BitCast:
        OS << ' ' << TypeName(I.Ty) << " %" << I.A << ", " << TypeName(I.C)
           << " %" << I.B;
        break;
      case Op::Lanes: {
        LaneOperands L = getLanes(I);
        OS << ' ' << getName(L.How) << ' ' << L.Lanes << " x "
           << TypeName(L.From);
        if (L.To != L.From)
          OS << " to " << TypeName(L.To);
        for (size_t V = 0; V != L.Values.size(); ++V)
          OS << (V ? ", %" : " %") << L.Values[V];
        for (size_t V = 0; V != L.Indices.size(); ++V)
          OS << (V == 0 ? " of " : V == 1 ? ": " : ", ") << L.Indices[V];
        break;
      }
      case Op::Phi: {
        OS << ' ' << TypeName(I.Ty);
        llvm::ArrayRef<uint32_t> Edges = getOperands(I.A, I.B * 2);
        for (unsigned E = 0; E != I.B; ++E)
          OS << (E ? ", " : " ") << "[%" << Edges[E * 2] << ", "
             << BlockName(Edges[E * 2 + 1]) << ']';
        break;
      }
      case Op::Call: {
        if (I.Flags == CallVirtual)
          OS << " virtual";
        else if (I.Flags == CallBaseVariant)
          OS << " base";
        OS << ' ' << getSymbolName(Callees[I.A]) << '(';
        llvm::ArrayRef<uint32_t> Args = getOperands(I.B, I.C);
        for (unsigned A = 0; A != Args.size(); ++A)
          OS << (A ? ", " : "") << '%' << Args[A];
        OS << ')';
        break;
      }
      case Op::Jump:
        OS << ' ' << BlockName(I.A);
        break;
      case Op::Branch:
        OS << " %" << I.A << ", " << BlockName(I.B) << ", " << BlockName(I.C);
        break;
      case Op::Switch: {
        llvm::ArrayRef<uint32_t> Ops = getOperands(I.B, 1 + I.C * 2);
        OS << ' ' << TypeName(I.Ty) << " %" << I.A;
        QualType T = Types[I.Ty];
        for (unsigned C = 0; C != I.C; ++C) {
          llvm::APInt V(T->getIntegerWidth(), Ints[Ops[1 + C * 2]]);
          OS << ", ";
          V.print(OS, T->isSignedInteger());
          OS << " -> " << BlockName(Ops[2 + C * 2]);
        }
        OS << ", default -> " << BlockName(Ops[0]);
        break;
      }
      case Op::Return:
        if (I.Flags == ReturnValue)
          OS << " %" << I.A;
        break;
      default: // two operands of one type
        OS << ' ' << TypeName(I.Ty) << " %" << I.A << ", %" << I.B;
        break;
      }
      OS << '\n';
    }
  }
  OS << "}\n";
}

void Module::print(llvm::raw_ostream &OS) const {
  bool First = true;
  for (const auto &F : Functions) {
    if (!First)
      OS << '\n';
    First = false;
    F->print(OS);
  }
}
