#include "kir/KIR.h"
#include "llvm/Support/Casting.h"

#include "ast/Decl.h"
#include "ast/Mangle.h"
#include "llvm/ADT/DenseSet.h"
#include "llvm/ADT/SmallVector.h"
#include "llvm/Support/ErrorHandling.h"
#include "llvm/Support/raw_ostream.h"

using namespace kern;
using namespace kern::kir;

namespace {

/// What kind of value an instruction computes, as far as the rules below
/// need to tell values apart.
struct ValueKind {
  enum Kind : uint8_t {
    None,    // the instruction computes nothing
    Address, // an address; also how a value of class type is passed around
    Bool,
    Integer, // an integer whose exact type the instruction does not record
    Typed,   // a number of type Ty
  };
  Kind K = None;
  const Type *Ty = nullptr;
};

class Verifier {
public:
  Verifier(const Function &F, llvm::raw_ostream &OS) : F(F), OS(OS) {}
  bool run();

private:
  // One line per broken rule; the function is printed once, after them.
  llvm::raw_ostream &fail(uint32_t Inst) {
    Broken = true;
    OS << "  %" << Inst << " (" << getName(F.getInst({Inst}).Opcode) << "): ";
    return OS;
  }
  llvm::raw_ostream &failBlock(Block B) {
    Broken = true;
    OS << "  block " << F.getBlock(B).Name << "." << B.Id << ": ";
    return OS;
  }

  ValueKind kindOfType(uint32_t Index) const;
  ValueKind kindOf(uint32_t Inst) const;
  static bool same(ValueKind A, ValueKind B);
  static const char *describe(ValueKind K);

  bool checkStructure();
  void computeDominators();
  bool dominates(Block A, Block B) const;
  /// Whether the value Def is computed on every path to instruction number
  /// Pos of block UseBlock.
  bool isAvailable(uint32_t Def, Block UseBlock, uint32_t Pos) const;
  void use(uint32_t User, uint32_t Def, Block B, uint32_t Pos,
           ValueKind::Kind Want = ValueKind::None);
  void useTyped(uint32_t User, uint32_t Def, Block B, uint32_t Pos,
                uint32_t Type);
  void checkInst(uint32_t Id, Block B, uint32_t Pos);
  void checkCall(uint32_t Id, Block B, uint32_t Pos);
  void checkPhi(uint32_t Id, Block B);

  const Function &F;
  llvm::raw_ostream &OS;
  bool Broken = false;

  std::vector<Block> Order;
  /// Position in Order of each block; ~0u for one control cannot reach.
  std::vector<uint32_t> OrderIndex;
  /// The block right above in the dominator tree, as a position in Order.
  std::vector<uint32_t> IDom;
  std::vector<llvm::SmallVector<Block, 2>> Preds;
  /// Where each instruction is: its block, and its position in the block.
  /// A block id of ~0u is an instruction that is in no reachable block.
  std::vector<std::pair<uint32_t, uint32_t>> Where;
};

ValueKind Verifier::kindOfType(uint32_t Index) const {
  QualType T = F.getType(Index);
  if (!T || T->isPointer() || T->isReference() || T->isNullPtr() ||
      T->isRecord())
    return {ValueKind::Address};
  if (T->isVoid())
    return {ValueKind::None};
  if (T->isBool())
    return {ValueKind::Bool};
  return {ValueKind::Typed, T.getType()};
}

ValueKind Verifier::kindOf(uint32_t Id) const {
  const Inst &I = F.getInst({Id});
  switch (I.Opcode) {
  case Op::Param:
  case Op::ConstInt:
  case Op::ConstFloat:
  case Op::Consteval:
  case Op::IsWithinLifetime:
  case Op::Load:
  case Op::AtomicLoad:
  case Op::AtomicUpdate:
  case Op::CpuCounter:
  case Op::Neg:
  case Op::Not:
  case Op::PopCount:
  case Op::CountLeadingZeros:
  case Op::CountTrailingZeros:
  case Op::ByteSwap:
  case Op::Sqrt:
  case Op::Floor:
  case Op::Ceil:
  case Op::Trunc:
  case Op::Round:
  case Op::FAbs:
  case Op::Add:
  case Op::Sub:
  case Op::Mul:
  case Op::MulHigh:
  case Op::Div:
  case Op::Rem:
  case Op::Shl:
  case Op::Shr:
  case Op::And:
  case Op::Xor:
  case Op::Or:
  case Op::Convert:
  case Op::Lanes:
  case Op::Phi:
    return kindOfType(I.Ty);
  case Op::Call:
  case Op::CallIndirect:
    return kindOfType(I.Ty);
  case Op::ConstNull:
  case Op::String:
  case Op::Global:
  case Op::LocalConst:
  case Op::Unknown:
  case Op::Static:
  case Op::ConstObject:
  case Op::Function:
  case Op::Slot:
  case Op::Field:
  case Op::Decay:
  case Op::Outer:
  case Op::CompleteObject:
  case Op::Reinterpret:
  case Op::VBase:
  case Op::VBaseAt:
  case Op::VTT:
  case Op::Offset:
  case Op::Allocate:
    return {ValueKind::Address};
  case Op::PtrDiff:
    return {ValueKind::Integer};
  case Op::Lt:
  case Op::Gt:
  case Op::Le:
  case Op::Ge:
  case Op::Eq:
  case Op::Ne:
  case Op::StaticBegin:
  case Op::AtomicCompareExchange:
    return {ValueKind::Bool};
  default:
    return {ValueKind::None};
  }
}

bool Verifier::same(ValueKind A, ValueKind B) {
  if (A.K == ValueKind::Integer || B.K == ValueKind::Integer) {
    const ValueKind &Other = A.K == ValueKind::Integer ? B : A;
    return Other.K == ValueKind::Integer ||
           (Other.K == ValueKind::Typed && Other.Ty->isInteger());
  }
  return A.K == B.K && A.Ty == B.Ty;
}

const char *Verifier::describe(ValueKind K) {
  switch (K.K) {
  case ValueKind::None:    return "nothing";
  case ValueKind::Address: return "an address";
  case ValueKind::Bool:    return "a bool";
  case ValueKind::Integer: return "an integer";
  case ValueKind::Typed:   return "a number";
  }
  return "?";
}

/// The rules about the shape of the function. The others assume them, so
/// nothing else is checked if one is broken.
bool Verifier::checkStructure() {
  if (F.getNumBlocks() == 0) {
    Broken = true;
    OS << "  the function has no blocks\n";
    return false;
  }
  Order = F.getBlockOrder();
  OrderIndex.assign(F.getNumBlocks(), ~0u);
  for (uint32_t I = 0; I != Order.size(); ++I)
    OrderIndex[Order[I].Id] = I;
  Where.assign(F.getNumInsts(), {~0u, 0});

  for (Block B : Order) {
    const BlockData &Data = F.getBlock(B);
    if (Data.Insts.empty()) {
      failBlock(B) << "is empty\n";
      continue;
    }
    for (uint32_t Pos = 0; Pos != Data.Insts.size(); ++Pos) {
      uint32_t Id = Data.Insts[Pos];
      if (Id == 0 || Id >= F.getNumInsts()) {
        failBlock(B) << "holds instruction number " << Id
                     << ", which does not exist\n";
        continue;
      }
      if (Where[Id].first != ~0u)
        fail(Id) << "is in two blocks\n";
      Where[Id] = {B.Id, Pos};
      const Inst &I = F.getInst({Id});
      bool IsLast = Pos + 1 == Data.Insts.size();
      if (isTerminator(I.Opcode) != IsLast)
        fail(Id) << (IsLast ? "the block does not end in a jump, branch or "
                              "return\n"
                            : "ends the block before its last instruction\n");
      // The blocks a jump or branch names.
      auto CheckTarget = [&](uint32_t Target) {
        if (Target >= F.getNumBlocks())
          fail(Id) << "continues at block " << Target
                   << ", which does not exist\n";
      };
      if (I.Opcode == Op::Jump) {
        CheckTarget(I.A);
      } else if (I.Opcode == Op::Branch) {
        CheckTarget(I.B);
        CheckTarget(I.C);
      } else if (I.Opcode == Op::Switch) {
        llvm::ArrayRef<uint32_t> Ops = F.getOperands(I.B, 1 + I.C * 2);
        CheckTarget(Ops[0]);
        llvm::DenseSet<uint64_t> Values;
        for (unsigned C = 0; C != I.C; ++C) {
          CheckTarget(Ops[2 + C * 2]);
          if (!Values.insert(F.getInt(Ops[1 + C * 2])).second)
            fail(Id) << "has the value " << F.getInt(Ops[1 + C * 2])
                     << " twice\n";
        }
      }
    }
  }
  return !Broken;
}

/// Cooper, Harvey and Kennedy, "A Simple, Fast Dominance Algorithm".
void Verifier::computeDominators() {
  Preds.assign(F.getNumBlocks(), {});
  for (Block B : Order) {
    llvm::SmallVector<Block, 2> Succs;
    F.getSuccessors(B, Succs);
    for (Block S : Succs)
      Preds[S.Id].push_back(B);
  }
  IDom.assign(Order.size(), ~0u);
  IDom[0] = 0;
  auto Intersect = [&](uint32_t A, uint32_t B) {
    while (A != B) {
      while (A > B)
        A = IDom[A];
      while (B > A)
        B = IDom[B];
    }
    return A;
  };
  for (bool Changed = true; Changed;) {
    Changed = false;
    for (uint32_t I = 1; I != Order.size(); ++I) {
      uint32_t New = ~0u;
      for (Block P : Preds[Order[I].Id]) {
        uint32_t PI = OrderIndex[P.Id];
        if (IDom[PI] == ~0u)
          continue;
        New = New == ~0u ? PI : Intersect(PI, New);
      }
      if (New != IDom[I]) {
        IDom[I] = New;
        Changed = true;
      }
    }
  }
}

bool Verifier::dominates(Block A, Block B) const {
  uint32_t AI = OrderIndex[A.Id], BI = OrderIndex[B.Id];
  while (BI > AI)
    BI = IDom[BI];
  return AI == BI;
}

bool Verifier::isAvailable(uint32_t Def, Block UseBlock, uint32_t Pos) const {
  auto [DefBlock, DefPos] = Where[Def];
  if (DefBlock == ~0u)
    return false;
  // Storage on the stack exists from the start of the function, wherever
  // the instruction that names it is.
  if (F.getInst({Def}).Opcode == Op::Slot)
    return true;
  if (DefBlock == UseBlock.Id)
    return DefPos < Pos;
  return dominates({DefBlock}, UseBlock);
}

void Verifier::use(uint32_t User, uint32_t Def, Block B, uint32_t Pos,
                   ValueKind::Kind Want) {
  if (Def == 0 || Def >= F.getNumInsts()) {
    fail(User) << "uses value %" << Def << ", which does not exist\n";
    return;
  }
  if (!isAvailable(Def, B, Pos)) {
    fail(User) << "uses %" << Def
               << ", which is not computed on every path to it\n";
    return;
  }
  ValueKind Got = kindOf(Def);
  if (Got.K == ValueKind::None)
    fail(User) << "uses %" << Def << ", which computes nothing\n";
  else if (Want != ValueKind::None && !same(Got, {Want}))
    fail(User) << "needs " << describe({Want}) << " but %" << Def << " is "
               << describe(Got) << "\n";
}

void Verifier::useTyped(uint32_t User, uint32_t Def, Block B, uint32_t Pos,
                        uint32_t Type) {
  use(User, Def, B, Pos);
  if (Def == 0 || Def >= F.getNumInsts())
    return;
  ValueKind Want = kindOfType(Type), Got = kindOf(Def);
  if (Got.K != ValueKind::None && !same(Got, Want)) {
    fail(User) << "works on '" << toString(F.getType(Type)) << "' but %"
               << Def << " is ";
    if (Got.K == ValueKind::Typed)
      OS << "'" << toString(QualType(Got.Ty, false)) << "'\n";
    else
      OS << describe(Got) << "\n";
  }
}

void Verifier::checkCall(uint32_t Id, Block B, uint32_t Pos) {
  const Inst &I = F.getInst({Id});
  for (uint32_t Arg : F.getOperands(I.B, I.C))
    use(Id, Arg, B, Pos);

  // What the callee takes and returns, and what to call it in a message.
  llvm::SmallVector<QualType, 8> Params;
  QualType Ret;
  Convention Conv;
  std::string Name;
  // The values a function is called with, in the order Op::Param lists
  // them.
  llvm::SmallVector<uint32_t, 8> Args(F.getOperands(I.B, I.C));
  if (I.Opcode == Op::Call) {
    if (I.A >= F.getCallees().size()) {
      fail(Id) << "calls function number " << I.A << ", which does not exist\n";
      return;
    }
    const FunctionDecl *Callee = F.getCallee(I.A);
    if (I.Flags > CallBaseVariant)
      fail(Id) << "calls with flags " << unsigned(I.Flags)
               << ", which mean nothing\n";
    if (I.Flags == CallVirtual && !Callee->isVirtual())
      fail(Id) << "calls '" << getSymbolName(Callee)
               << "' through the object, and it is not virtual\n";
    for (const ParamDecl *P : Callee->getParams())
      Params.push_back(P->getType());
    Ret = Callee->getReturnType();
    // The base version of a constructor or destructor takes the VTT.
    Conv = Convention::of(Callee, I.Flags == CallBaseVariant);
    Name = "'" + getSymbolName(Callee) + "'";
  } else {
    QualType FnTy = F.getType(I.A);
    const auto *Fn = FnTy ? llvm::dyn_cast<FunctionType>(FnTy.getType()) : nullptr;
    if (!Fn) {
      fail(Id) << "calls through a pointer as a type that is not a function "
                  "type\n";
      return;
    }
    if (Args.empty()) {
      fail(Id) << "calls through a pointer without the pointer\n";
      return;
    }
    Params.append(Fn->getParams().begin(), Fn->getParams().end());
    Ret = Fn->getReturnType();
    Conv = Convention::of(Fn);
    Name = "a function of type '" + toString(FnTy) + "'";
    uint32_t Callee = Args.front();
    if (Callee != 0 && Callee < F.getNumInsts() &&
        kindOf(Callee).K != ValueKind::None &&
        kindOf(Callee).K != ValueKind::Address)
      fail(Id) << "calls %" << Callee << ", which is not an address\n";
    Args.erase(Args.begin());
  }

  size_t Fixed = Params.size();
  // The result address, 'this' and the VTT: each the address of an object.
  size_t Leading = Conv.firstParam();
  if (Args.size() < Conv.size() || (Args.size() > Conv.size() && !Conv.Variadic)) {
    fail(Id) << "passes " << Args.size() << " values to " << Name
             << ", which takes " << Leading + Fixed << "\n";
    return;
  }
  auto Check = [&](size_t Index, QualType T, const char *What) {
    T = getRepresentation(T);
    uint32_t Arg = Args[Index];
    if (Arg == 0 || Arg >= F.getNumInsts())
      return;
    ValueKind Want;
    if (T->isPointer() || T->isReference() || T->isNullPtr() || T->isRecord())
      Want = {ValueKind::Address};
    else if (T->isBool())
      Want = {ValueKind::Bool};
    else
      Want = {ValueKind::Typed, T.getType()};
    ValueKind Got = kindOf(Arg);
    if (Got.K != ValueKind::None && !same(Got, Want))
      fail(Id) << "passes %" << Arg << " as " << What << " of " << Name
               << ", which is '" << toString(T) << "'\n";
  };
  for (size_t P = 0; P != Fixed; ++P)
    Check(Leading + P, Params[P], "a parameter");
  for (size_t L = 0; L != Leading; ++L)
    if (uint32_t Arg = Args[L]; Arg != 0 && Arg < F.getNumInsts() &&
                                kindOf(Arg).K != ValueKind::None &&
                                kindOf(Arg).K != ValueKind::Address)
      fail(Id) << "passes %" << Arg << " where " << Name
               << " takes the address of an object\n";

  Ret = getRepresentation(Ret);
  QualType Stated = F.getType(I.Ty);
  bool Same;
  if (Ret->isRecord()) // built at the address passed first
    Same = Stated && Stated->isVoid();
  else if (!Stated)
    Same = Ret->isPointer() || Ret->isReference();
  else
    Same = Stated.getType() == Ret.getType() ||
           Stated.getType() == Ret.getNonReferenceType().getType();
  if (!Same)
    fail(Id) << "says " << Name << " returns '"
             << (Stated ? toString(Stated) : "an address")
             << "', but it returns '" << toString(Ret) << "'\n";
}

void Verifier::checkPhi(uint32_t Id, Block B) {
  const Inst &I = F.getInst({Id});
  llvm::ArrayRef<uint32_t> Edges = F.getOperands(I.A, I.B * 2);
  llvm::SmallVector<Block, 4> Missing(Preds[B.Id].begin(), Preds[B.Id].end());
  for (size_t E = 0; E != Edges.size(); E += 2) {
    Block From{Edges[E + 1]};
    if (From.Id >= F.getNumBlocks()) {
      fail(Id) << "names block " << From.Id << ", which does not exist\n";
      continue;
    }
    // An edge from a block control cannot reach is never taken.
    if (OrderIndex[From.Id] == ~0u)
      continue;
    auto It = std::find(Missing.begin(), Missing.end(), From);
    if (It == Missing.end()) {
      fail(Id) << "has a value for block " << F.getBlock(From).Name << "."
               << From.Id << ", which does not continue here (or is named "
               << "twice)\n";
      continue;
    }
    Missing.erase(It);
    // The value has to exist where the edge leaves its block.
    useTyped(Id, Edges[E], From,
             static_cast<uint32_t>(F.getBlock(From).Insts.size()), I.Ty);
  }
  for (Block From : Missing)
    fail(Id) << "has no value for block " << F.getBlock(From).Name << "."
             << From.Id << "\n";
}

void Verifier::checkInst(uint32_t Id, Block B, uint32_t Pos) {
  const Inst &I = F.getInst({Id});
  auto Use = [&](uint32_t Def, ValueKind::Kind Want = ValueKind::None) {
    use(Id, Def, B, Pos, Want);
  };
  auto UseTyped = [&](uint32_t Def, uint32_t Type) {
    useTyped(Id, Def, B, Pos, Type);
  };
  auto NeedsObjectType = [&] {
    QualType T = F.getType(I.Ty);
    if (T && (T->isVoid() || T->isReference()))
      fail(Id) << "'" << toString(T) << "' is not the type of an object\n";
  };

  switch (I.Opcode) {
  case Op::Invalid:
    fail(Id) << "is not an instruction\n";
    return;
  case Op::Param: {
    // What the function is called with (Convention).
    unsigned Count;
    if (F.getExitOf())
      Count = 0;
    else if (F.isConstantExpr())
      Count = passedByAddress(F.getResultType()) ? 1 : 0;
    else
      Count = Convention::of(F.getDecl(), F.isBaseVariant()).size();
    if (I.A >= Count)
      fail(Id) << "reads value number " << I.A
               << " the function is called with, and it takes " << Count
               << "\n";
    return;
  }
  case Op::LocalConst:
    if (I.A >= F.getNumGlobals())
      fail(Id) << "names constant number " << I.A
               << ", which does not exist\n";
    else if (!F.isConstantExpr())
      fail(Id) << "names a local constant outside a constant expression\n";
    return;
  case Op::Unknown:
    if (I.A >= F.getNumUnknowns())
      fail(Id) << "names unknown object number " << I.A
               << ", which does not exist\n";
    else if (!F.isConstantExpr())
      fail(Id) << "names an unknown object outside a constant expression\n";
    return;
  case Op::Global:
    if (I.A >= F.getNumGlobals())
      fail(Id) << "names constant number " << I.A
               << ", which does not exist\n";
    else if (!F.getGlobal(I.A)->isGlobal())
      fail(Id) << "names local variable '" << F.getGlobal(I.A)->getName()
               << "' as a variable of the program\n";
    else if (I.Flags == GlobalTemporary &&
             !F.getGlobal(I.A)->getTemporaryType())
      fail(Id) << "names the temporary of '" << F.getGlobal(I.A)->getName()
               << "', which is bound to none\n";
    return;
  case Op::ConstInt:
  case Op::ConstFloat:
  case Op::ConstNull:
  case Op::Consteval:
  case Op::String:
    return;
  case Op::ConstObject:
    if (I.A >= F.getNumConstants() || !F.getConstant(I.A).Init ||
        !F.getConstant(I.A).Object)
      fail(Id) << "names local constant number " << I.A
               << ", which does not exist\n";
    return;
  case Op::Function:
    if (I.A >= F.getCallees().size())
      fail(Id) << "names function number " << I.A
               << ", which does not exist\n";
    return;
  case Op::Static:
  case Op::StaticBegin:
  case Op::StaticDone:
  case Op::AtExit:
    if (I.A >= F.getNumStatics())
      fail(Id) << "names static variable number " << I.A
               << ", which does not exist\n";
    else if (I.Opcode == Op::AtExit &&
             !llvm::any_of(F.getExitFunctions(), [&](const auto &X) {
               return X->getExitOf()->Var == F.getStatic(I.A).Var &&
                      X->getExitOf()->Owner == F.getStatic(I.A).Owner;
             }))
      fail(Id) << "registers a static variable without an exit function\n";
    return;
  case Op::Slot:
    NeedsObjectType();
    if (I.Flags & SlotResult && !F.getType(I.Ty)->isRecord())
      fail(Id) << "is the storage of a result that is not a class\n";
    return;
  case Op::AtomicCompareExchange:
    NeedsObjectType();
    Use(I.A, ValueKind::Address);
    Use(I.B, ValueKind::Address);
    UseTyped(I.C, I.Ty);
    return;
  case Op::AtomicFence:
    return;
  case Op::Lanes: {
    LaneOperands L = F.getLanes(I);
    bool HasNumber = L.How == LaneOp::Splat || L.How == LaneOp::Shl ||
                     L.How == LaneOp::Shr;
    for (size_t V = 0; V != L.Values.size(); ++V) {
      if (!HasNumber || V + 1 != L.Values.size())
        Use(L.Values[V], ValueKind::Address);
      else if (L.How == LaneOp::Splat)
        UseTyped(L.Values[V], L.To);
      else
        Use(L.Values[V], ValueKind::Integer);
    }
    for (uint32_t Index : L.Indices.drop_front(!L.Indices.empty()))
      if (Index >= L.Indices[0])
        fail(Id) << "takes number " << Index << " of " << L.Indices[0] << '\n';
    return;
  }
  case Op::CpuCounter:
    NeedsObjectType();
    return;
  case Op::AtomicLoad:
  case Op::Load:
    NeedsObjectType();
    Use(I.A, ValueKind::Address);
    return;
  case Op::AtomicStore:
  case Op::AtomicUpdate:
  case Op::Store:
    NeedsObjectType();
    UseTyped(I.A, I.Ty);
    Use(I.B, ValueKind::Address);
    return;
  case Op::Zero:
    Use(I.A, ValueKind::Address);
    return;
  case Op::Copy:
  case Op::BitCast:
    Use(I.A, ValueKind::Address);
    Use(I.B, ValueKind::Address);
    return;
  case Op::Field:
  case Op::VBase:
  case Op::Outer:
  case Op::Activate: {
    Use(I.A, ValueKind::Address);
    QualType T = F.getType(I.Ty);
    if (!T || !T->isRecord())
      fail(Id) << "takes a member of something that is not a class\n";
    else if (I.B >= T->getRecordDecl()->getFields().size())
      fail(Id) << "takes member " << I.B << " of '" << toString(T)
               << "', which has "
               << T->getRecordDecl()->getFields().size() << "\n";
    else if (I.Opcode == Op::Activate && !T->getRecordDecl()->isUnion())
      fail(Id) << "makes a member of '" << toString(T)
               << "' active, which is not a union\n";
    else if (I.Opcode == Op::Outer &&
             (!T->getRecordDecl()->getFields()[I.B]->isBase() ||
              T->getRecordDecl()->getFields()[I.B]->isVirtualBase()))
      fail(Id) << "goes out of a member of '" << toString(T)
               << "' that is not a base, or a virtual one\n";
    else if (I.Opcode == Op::Field &&
             T->getRecordDecl()->getFields()[I.B]->isVirtualBase())
      fail(Id) << "takes a virtual base of '" << toString(T)
               << "' as a member; it is where the table says\n";
    else if (I.Opcode == Op::VBase &&
             !T->getRecordDecl()->getFields()[I.B]->isVirtualBase())
      fail(Id) << "takes member " << I.B << " of '" << toString(T)
               << "' as a virtual base\n";
    return;
  }
  case Op::VBaseAt:
    Use(I.A, ValueKind::Address);
    return;
  case Op::Decay:
    Use(I.A, ValueKind::Address);
    if (!F.getType(I.Ty) || !F.getType(I.Ty)->isArray())
      fail(Id) << "takes the first element of something that is not an "
                  "array\n";
    return;
  case Op::VTT:
    return;
  case Op::SetVPtrVTT:
    Use(I.A, ValueKind::Address);
    Use(I.B, ValueKind::Address);
    return;
  case Op::Offset:
    Use(I.A, ValueKind::Address);
    Use(I.B, ValueKind::Integer);
    return;
  case Op::PtrDiff:
    Use(I.A, ValueKind::Address);
    Use(I.B, ValueKind::Address);
    return;
  case Op::Neg:
  case Op::Not:
  case Op::ByteSwap:
  case Op::Sqrt:
  case Op::Floor:
  case Op::Ceil:
  case Op::Trunc:
  case Op::Round:
  case Op::FAbs:
    UseTyped(I.A, I.Ty);
    return;
  case Op::PopCount:
  case Op::CountLeadingZeros:
  case Op::CountTrailingZeros:
    UseTyped(I.A, I.B);
    return;
  case Op::Shl:
  case Op::Shr:
    UseTyped(I.A, I.Ty);
    UseTyped(I.B, I.C);
    return;
  case Op::Add:
  case Op::Sub:
  case Op::Mul:
  case Op::MulHigh:
  case Op::Div:
  case Op::Rem:
  case Op::And:
  case Op::Xor:
  case Op::Or:
  case Op::Lt:
  case Op::Gt:
  case Op::Le:
  case Op::Ge:
  case Op::Eq:
  case Op::Ne:
    UseTyped(I.A, I.Ty);
    UseTyped(I.B, I.Ty);
    return;
  case Op::Convert:
    UseTyped(I.A, I.B);
    return;
  case Op::Phi:
    if (Pos != 0 && F.getInst({F.getBlock(B).Insts[Pos - 1]}).Opcode != Op::Phi)
      fail(Id) << "is not at the start of its block\n";
    checkPhi(Id, B);
    return;
  case Op::Call:
  case Op::CallIndirect:
    checkCall(Id, B, Pos);
    return;
  case Op::Allocate:
    NeedsObjectType();
    Use(I.A, ValueKind::Integer);
    return;
  case Op::Deallocate:
    Use(I.A, ValueKind::Address);
    Use(I.B, ValueKind::Integer);
    return;
  case Op::IsWithinLifetime:
    Use(I.A, ValueKind::Address);
    return;
  case Op::Begin:
  case Op::Finish:
  case Op::Alive:
    NeedsObjectType();
    Use(I.A, ValueKind::Address);
    return;
  case Op::End:
    if (I.A == 0 || I.A >= F.getNumInsts() ||
        F.getInst({I.A}).Opcode != Op::Slot)
      fail(Id) << "ends the object of %" << I.A << ", which is not a slot\n";
    return;
  case Op::Reinterpret:
    Use(I.A, ValueKind::Address);
    return;
  case Op::CompleteObject:
  case Op::SetVPtr: {
    Use(I.A, ValueKind::Address);
    QualType T = F.getType(I.Ty);
    if (!T || !T->isRecord() || !T->getRecordDecl()->isDynamic())
      fail(Id) << "sets the table of virtual functions of an object whose "
                  "class has none\n";
    return;
  }
  case Op::Jump:
  case Op::Unreachable:
  case Op::Trap:
    return;
  case Op::Branch:
    Use(I.A, ValueKind::Bool);
    return;
  case Op::Switch: {
    QualType T = F.getType(I.Ty);
    if (!T || !(T->isInteger() || T->isChar()))
      fail(Id) << "switches on a value that is not an integer or a char\n";
    UseTyped(I.A, I.Ty);
    return;
  }
  case Op::Return: {
    // An exit function returns nothing.
    QualType Ret = F.getExitOf()
                       ? QualType()
                       : getRepresentation(F.getResultType());
    if (!Ret) {
      if (I.Flags == ReturnValue)
        fail(Id) << "returns a value from an exit function\n";
      return;
    }
    bool HasValue = !Ret->isVoid() && !Ret->isRecord();
    if (HasValue != (I.Flags == ReturnValue)) {
      fail(Id) << (HasValue ? "returns nothing from" : "returns a value from")
               << " a function returning '" << toString(Ret) << "'\n";
      return;
    }
    if (!HasValue)
      return;
    Use(I.A);
    if (I.A == 0 || I.A >= F.getNumInsts())
      return;
    ValueKind Want;
    if (Ret->isPointer() || Ret->isReference())
      Want = {ValueKind::Address};
    else if (Ret->isBool())
      Want = {ValueKind::Bool};
    else
      Want = {ValueKind::Typed, Ret.getType()};
    ValueKind Got = kindOf(I.A);
    if (Got.K != ValueKind::None && !same(Got, Want))
      fail(Id) << "returns %" << I.A << ", which is not a '" << toString(Ret)
               << "'\n";
    return;
  }
  }
}

bool Verifier::run() {
  if (checkStructure()) {
    computeDominators();
    for (Block B : Order) {
      const BlockData &Data = F.getBlock(B);
      for (uint32_t Pos = 0; Pos != Data.Insts.size(); ++Pos)
        checkInst(Data.Insts[Pos], B, Pos);
    }
  }
  return !Broken;
}

} // namespace

bool kir::verify(const Function &F, llvm::raw_ostream &OS) {
  return Verifier(F, OS).run();
}

void kir::verifyOrDie(const Module &M) {
  for (const Function *F : M.Functions) {
    std::string Errors;
    llvm::raw_string_ostream OS(Errors);
    if (verify(*F, OS))
      continue;
    llvm::errs() << "kernc: internal error: the compiler produced KIR that "
                    "breaks the rules of KIR, in '"
                 << (F->getDecl() ? getSymbolName(F->getDecl())
                                  : std::string("constant"))
                 << "':\n"
                 << Errors << "\n";
    F->print(llvm::errs());
    llvm::report_fatal_error("invalid KIR", /*gen_crash_diag=*/false);
  }
}
