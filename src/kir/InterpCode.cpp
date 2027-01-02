#include "kir/InterpCode.h"
#include "ast/Decl.h"

using namespace kern;
using namespace kern::kir;

namespace {

/// Calls Use with each operand of I that is a value. List is the operands it
/// has in the table of the function.
template <typename Fn>
void forEachValue(Inst &I, llvm::MutableArrayRef<uint32_t> List, Fn Use) {
  switch (I.Opcode) {
  case Op::Invalid:
  case Op::Param:
  case Op::ConstInt:
  case Op::ConstFloat:
  case Op::ConstNull:
  case Op::Consteval:
  case Op::String:
  case Op::Global:
  case Op::LocalConst:
  case Op::Unknown:
  case Op::Static:
  case Op::ConstObject:
  case Op::Function:
  case Op::Slot:
  case Op::AtomicFence:
  case Op::CpuCounter:
  case Op::VTT:
  case Op::StaticBegin:
  case Op::StaticDone:
  case Op::AtExit:
  case Op::Jump:
  case Op::Unreachable:
  case Op::Trap:
    return;
  case Op::End:
  case Op::Load:
  case Op::AtomicLoad:
  case Op::Zero:
  case Op::Field:
  case Op::Decay:
  case Op::CompleteObject:
  case Op::Reinterpret:
  case Op::VBase:
  case Op::VBaseAt:
  case Op::Outer:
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
  case Op::Convert:
  case Op::Allocate:
  case Op::IsWithinLifetime:
  case Op::Begin:
  case Op::Finish:
  case Op::Alive:
  case Op::Activate:
  case Op::SetVPtr:
  case Op::Branch:
  case Op::Switch:
    Use(I.A);
    return;
  case Op::Store:
  case Op::AtomicStore:
  case Op::AtomicUpdate:
  case Op::Copy:
  case Op::BitCast:
  case Op::SetVPtrVTT:
  case Op::Offset:
  case Op::PtrDiff:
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
  case Op::Lt:
  case Op::Gt:
  case Op::Le:
  case Op::Ge:
  case Op::Eq:
  case Op::Ne:
  case Op::Deallocate:
    Use(I.A);
    Use(I.B);
    return;
  case Op::AtomicCompareExchange:
    Use(I.A);
    Use(I.B);
    Use(I.C);
    return;
  case Op::Return:
    if (I.Flags == ReturnValue)
      Use(I.A);
    return;
  case Op::Call:
  case Op::CallIndirect:
    for (uint32_t &V : List)
      Use(V);
    return;
  case Op::Phi:
    for (size_t K = 0; K < List.size(); K += 2)
      Use(List[K]);
    return;
  case Op::Lanes: // after how many, from and to (Function::getLanes)
    for (uint32_t &V : List.slice(3, I.A))
      Use(V);
    return;
  }
}

/// Makes the Code of a function.
class Translator {
public:
  Translator(Code &C) : C(C), F(*C.F), Registers(F.getNumInsts(), None) {}
  void run();

private:
  static constexpr uint32_t None = ~0u;

  Format formatOf(uint32_t Type) const {
    return Type ? Format::of(F.getType(Type))
                : Format{Format::Address, 64, false};
  }
  llvm::MutableArrayRef<uint32_t> listOf(const Inst &I);
  void findVariables();
  void placeArguments();
  void placeConstants();
  /// What register a value is in.
  uint32_t registerOf(uint32_t Id) {
    uint32_t &R = Registers[Id];
    if (R == None)
      R = C.NumRegisters++;
    return R;
  }
  Step &add(const Step &S, llvm::SMLoc Loc) {
    C.Steps.push_back(S);
    C.Locs.push_back(Loc);
    return C.Steps.back();
  }

  void translate(Block B);
  void translate(uint32_t Id);
  void variableStep(Step &S);
  void integerStep(Step &S);
  void callStep(Step &S);
  /// The moves for the phis of block To, coming from From.
  void movePhis(Block From, Block To, llvm::SMLoc Loc);
  bool hasPhis(Block B) const {
    return F.getInst({F.getBlock(B).Insts.front()}).Opcode == Op::Phi;
  }
  /// Sets the targets of the terminator of B, when every block has its
  /// place.
  void connect(Block B);
  /// The step at which the way from From to To begins.
  uint32_t edge(Block From, uint32_t To, llvm::SMLoc Loc);

  Code &C;
  const Function &F;
  /// By instruction.
  std::vector<uint32_t> Registers;
  std::vector<bool> InRegisters;
  /// By block: its first step, and its terminator.
  std::vector<uint32_t> Begins, Ends;
};

llvm::MutableArrayRef<uint32_t> Translator::listOf(const Inst &I) {
  llvm::MutableArrayRef<uint32_t> All(C.Operands);
  switch (I.Opcode) {
  case Op::Phi:
    return All.slice(I.A, 2 * I.B);
  case Op::Call:
  case Op::CallIndirect:
  case Op::Lanes:
    return All.slice(I.B, I.C);
  default:
    return {};
  }
}

void Translator::findVariables() {
  InRegisters.assign(F.getNumInsts(), false);
  for (uint32_t Id = 1; Id < F.getNumInsts(); ++Id) {
    const Inst &I = F.getInst({Id});
    InRegisters[Id] = I.Opcode == Op::Slot &&
                      !(I.Flags & (SlotZeroed | SlotResult)) &&
                      formatOf(I.Ty).K != Format::None;
  }
  for (uint32_t Id = 1; Id < F.getNumInsts(); ++Id) {
    Inst I = F.getInst({Id});
    auto IsItsOwn = [&](const uint32_t &Operand) {
      if (I.Opcode == Op::End)
        return true;
      if (&Operand != (I.Opcode == Op::Store ? &I.B : &I.A) ||
          (I.Opcode != Op::Store && I.Opcode != Op::Load))
        return false;
      Format A = formatOf(I.Ty), B = formatOf(F.getInst({Operand}).Ty);
      return A.K == B.K && A.Width == B.Width;
    };
    forEachValue(I, listOf(I), [&](uint32_t &Operand) {
      if (InRegisters[Operand] && !IsItsOwn(Operand))
        InRegisters[Operand] = false;
    });
  }
}

void Translator::placeArguments() {
  if (const FunctionDecl *D = F.getDecl())
    C.NumArgs = Convention::of(D, F.isBaseVariant()).size();
  // That of a constant expression follows from what it uses.
  for (uint32_t Id = 1; Id < F.getNumInsts(); ++Id) {
    const Inst &I = F.getInst({Id});
    if (I.Opcode == Op::Param) {
      C.NumArgs = std::max(C.NumArgs, I.A + 1);
      Registers[Id] = I.A;
    } else if (I.Opcode == Op::Slot && (I.Flags & SlotResult)) {
      C.NumArgs = std::max(C.NumArgs, Convention::resultIndex() + 1);
    }
  }
  C.NumRegisters = C.NumArgs;
}

void Translator::placeConstants() {
  auto Place = [&](uint32_t Id, Datum V) {
    C.Initial.push_back(V);
    Registers[Id] = C.NumRegisters++;
  };
  for (uint32_t Id = 1; Id < F.getNumInsts(); ++Id) {
    const Inst &I = F.getInst({Id});
    switch (I.Opcode) {
    case Op::ConstInt:
      Place(Id, Datum(scalar::wrap(F.getInt(I.A), formatOf(I.Ty))));
      break;
    case Op::ConstFloat:
      Place(Id, Datum(scalar::fromFloat(parseFloatDigits(
                    scalar::semanticsOf(formatOf(I.Ty)), F.getString(I.A)))));
      break;
    case Op::ConstNull:
      Place(Id, Datum());
      break;
    case Op::Consteval: // the interpreter is what runs code while compiling
      Place(Id, Datum(uint64_t(1)));
      break;
    case Op::Function:
      Place(Id, Datum(Pointer::toFunction(F.getCallee(I.A))));
      break;
    case Op::Slot:
      Place(Id, Datum());
      if (InRegisters[Id]) {
        static_assert(uint64_t(VarState::NotMade) == 0);
        C.Variables.push_back({Registers[Id], Id});
        C.Initial.push_back(Datum());
        ++C.NumRegisters;
      } else if (!(I.Flags & SlotResult)) { // that one is the caller's
        C.Slots.push_back(Registers[Id]);
      }
      break;
    default:
      break;
    }
  }
}

void Translator::run() {
  C.Operands = F.getAllOperands();
  findVariables();
  placeArguments();
  placeConstants();
  // The operands a list has become registers; the rest of it stays.
  for (uint32_t Id = 1; Id < F.getNumInsts(); ++Id) {
    Inst I = F.getInst({Id});
    if (llvm::MutableArrayRef<uint32_t> List = listOf(I); !List.empty())
      forEachValue(I, List, [&](uint32_t &V) { V = registerOf(V); });
  }
  Begins.assign(F.getNumBlocks(), None);
  Ends.assign(F.getNumBlocks(), None);
  std::vector<Block> Order = F.getBlockOrder();
  for (Block B : Order)
    translate(B);
  for (Block B : Order)
    connect(B);
}

void Translator::translate(Block B) {
  Begins[B.Id] = uint32_t(C.Steps.size());
  llvm::ArrayRef<uint32_t> Insts = F.getBlock(B).Insts;
  for (uint32_t Id : Insts.drop_back())
    translate(Id);
  // With one way out of the block, the moves are a part of it.
  uint32_t Last = Insts.back();
  if (const Inst &I = F.getInst({Last}); I.Opcode == Op::Jump)
    movePhis(B, {I.A}, F.getLoc({Last}));
  Ends[B.Id] = uint32_t(C.Steps.size());
  translate(Last);
}

void Translator::translate(uint32_t Id) {
  Inst I = F.getInst({Id});
  switch (I.Opcode) {
  // In their registers already.
  case Op::Param:
  case Op::ConstInt:
  case Op::ConstFloat:
  case Op::ConstNull:
  case Op::Consteval:
  case Op::Function:
  case Op::Phi:
    return;
  default:
    break;
  }
  Step S;
  S.Opcode = I.Opcode;
  S.Flags = I.Flags;
  S.Ty = I.Ty;
  // Which operand names a second type depends on the instruction.
  switch (I.Opcode) {
  case Op::End: {
    const Inst &Slot = F.getInst({I.A});
    S.Flags = Slot.Flags;
    S.Ty = Slot.Ty;
    break;
  }
  case Op::Convert:
  case Op::PopCount:
  case Op::CountLeadingZeros:
  case Op::CountTrailingZeros:
    S.Other = formatOf(I.B);
    break;
  case Op::Shl:
  case Op::Shr:
    S.Other = formatOf(I.C);
    break;
  case Op::Lanes: // the count of a shift
    if (LaneOperands L = F.getLanes(I); L.Values.size() > 2)
      S.Other = formatOf(F.getInst({L.Values[2]}).Ty);
    break;
  default:
    break;
  }
  S.F = formatOf(S.Ty);
  bool IsVariable = (I.Opcode == Op::Slot && InRegisters[Id]) ||
                    ((I.Opcode == Op::End || I.Opcode == Op::Load) &&
                     InRegisters[I.A]) ||
                    (I.Opcode == Op::Store && InRegisters[I.B]);
  if (listOf(I).empty())
    forEachValue(I, {}, [&](uint32_t &V) { V = registerOf(V); });
  S.A = I.A;
  S.B = I.B;
  S.C = I.C;
  S.Out = registerOf(Id);
  if (IsVariable)
    variableStep(S);
  else if (I.Opcode == Op::Call)
    callStep(S);
  else if (S.F.isInt())
    integerStep(S);
  if (I.Opcode == Op::Slot && (I.Flags & SlotZeroed))
    C.ZeroedSlots.push_back(uint32_t(C.Steps.size()));
  add(S, F.getLoc({Id}));
}

void Translator::variableStep(Step &S) {
  switch (S.Opcode) {
  case Op::Slot:
    S.How = Do::MakeVar;
    S.A = S.Out;
    break;
  case Op::Load:
    S.How = Do::LoadVar;
    break;
  case Op::Store:
    S.How = Do::StoreVar;
    break;
  default:
    S.How = Do::EndVar;
    break;
  }
}

void Translator::integerStep(Step &S) {
  switch (S.Opcode) {
  case Op::Add: S.How = Do::Add; break;
  case Op::Sub: S.How = Do::Sub; break;
  case Op::Mul: S.How = Do::Mul; break;
  case Op::And: S.How = Do::And; break;
  case Op::Or: S.How = Do::Or; break;
  case Op::Xor: S.How = Do::Xor; break;
  case Op::Eq: S.How = Do::Equal; break;
  case Op::Ne: S.How = Do::NotEqual; break;
  case Op::Lt: S.How = Do::Less; break;
  case Op::Ge: S.How = Do::NotLess; break;
  case Op::Gt: // L > R is R < L
    S.How = Do::Less;
    std::swap(S.A, S.B);
    break;
  case Op::Le:
    S.How = Do::NotLess;
    std::swap(S.A, S.B);
    break;
  default:
    break;
  }
}

void Translator::callStep(Step &S) {
  const FunctionDecl *Callee = F.getCallee(S.A);
  bool NeedsObject = Callee->isMethod() && !Callee->isConstructor();
  S.How = Do::Call;
  S.A = uint32_t(C.Targets.size());
  C.Targets.push_back(
      {Callee, NeedsObject ? int(Convention::of(Callee).thisIndex()) : -1});
}

// They take their values all at once: one may be the value of another.
void Translator::movePhis(Block From, Block To, llvm::SMLoc Loc) {
  llvm::SmallVector<std::pair<uint32_t, uint32_t>, 4> Moves; // to, from
  for (uint32_t Id : F.getBlock(To).Insts) {
    const Inst &I = F.getInst({Id});
    if (I.Opcode != Op::Phi)
      break;
    llvm::ArrayRef<uint32_t> Edges = listOf(I);
    size_t E = 0;
    while (Edges[E + 1] != From.Id) // the verifier knows that there is one
      E += 2;
    Moves.push_back({registerOf(Id), Edges[E]});
  }
  auto Move = [&](uint32_t Out, uint32_t A) {
    Step S;
    S.How = Do::Move;
    S.Out = Out;
    S.A = A;
    add(S, Loc);
  };
  // A value that an earlier move overwrites is put aside first.
  for (size_t K = 1; K < Moves.size(); ++K)
    for (size_t J = 0; J != K; ++J)
      if (Moves[J].first == Moves[K].second) {
        uint32_t Aside = C.NumRegisters++;
        Move(Aside, Moves[K].second);
        Moves[K].second = Aside;
        break;
      }
  for (auto [Out, A] : Moves)
    if (Out != A)
      Move(Out, A);
}

uint32_t Translator::edge(Block From, uint32_t To, llvm::SMLoc Loc) {
  if (!hasPhis({To}))
    return Begins[To];
  uint32_t Begin = uint32_t(C.Steps.size());
  movePhis(From, {To}, Loc);
  Step S;
  S.How = Do::Goto;
  S.A = Begins[To];
  add(S, Loc);
  return Begin;
}

void Translator::connect(Block B) {
  uint32_t End = Ends[B.Id];
  llvm::SMLoc Loc = C.Locs[End];
  Step S = C.Steps[End];
  switch (S.Opcode) {
  case Op::Jump:
    S.How = Do::Jump;
    S.A = Begins[S.A];
    break;
  case Op::Branch:
    S.How = Do::Branch;
    S.B = edge(B, S.B, Loc);
    S.C = edge(B, S.C, Loc);
    break;
  case Op::Switch: {
    // The default, then a target behind each value.
    for (uint32_t K = 0; K <= 2 * S.C; K += 2) {
      uint32_t To = edge(B, C.Operands[S.B + K], Loc);
      C.Operands[S.B + K] = To;
    }
    break;
  }
  case Op::Return:
    S.How = Do::Return;
    break;
  default:
    break;
  }
  C.Steps[End] = S;
}

} // namespace

Code::Code(const Function &F) : F(&F) { Translator(*this).run(); }

const Code &Function::getCode() const {
  if (!TheCode)
    TheCode = std::make_unique<const Code>(*this);
  return *TheCode;
}

Function::~Function() = default;
