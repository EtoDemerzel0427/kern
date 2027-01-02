// A function as the constant interpreter runs it: its instructions one
// behind the other, with what each needs to know already looked up.
//
// KIR is made to be read, checked and turned into LLVM IR. To run it, every
// instruction would be found through its block and its number, and the types
// of its operands through the tables of the function; most computations
// spend their time in a few loops and small functions, so this is done once,
// when a function is first run, and kept with it (Function::getCode):
//
//   - The constants and the arguments of a call are in registers from the
//     start; no step makes them.
//   - The values of phis are moved into place on the way to their block.
//   - A variable that only its own loads and stores use is no object in
//     memory: nothing can have its address, so nothing but the value, and
//     whether it has one, can be asked about.
#ifndef KERN_KIR_INTERPCODE_H
#define KERN_KIR_INTERPCODE_H

#include "ast/Scalar.h"
#include "kir/KIR.h"
#include "kir/Memory.h"

#include <vector>

namespace kern::kir {

/// How a step is done. Those but Perform are what computations mostly
/// consist of, and the interpreter's loop does them itself. Regs are the
/// registers of the call.
enum class Do : uint8_t {
  /// As the instruction Opcode says (Interp::perform).
  Perform,

  /// Regs[Out] = Regs[A].
  Move,
  /// Goes on at step A. A Jump and a Branch enter a block, which counts
  /// against the limit; a Goto is the way there.
  Goto,
  Jump,
  /// At step B if Regs[A] is true, otherwise at step C.
  Branch,
  Call,
  Return,

  // A variable in registers: Regs[V] is its value, Regs[V + 1] a VarState.
  MakeVar,  // V is A
  LoadVar,  // Regs[Out] = V, which is A
  StoreVar, // V, which is B, = Regs[A]
  EndVar,   // V is A

  // Regs[Out] = Regs[A] op Regs[B], of integers of format F.
  Add,
  Sub,
  Mul,
  And,
  Or,
  Xor,
  Less,
  NotLess,
  Equal,
  NotEqual,
};

/// Whether control got to a variable in registers, and if it has a value.
enum class VarState : uint64_t { NotMade, NoValue, HasValue, Ended };

/// An Inst, whose operands are registers instead of instructions, and the
/// targets of a jump steps instead of blocks.
struct Step {
  Do How = Do::Perform;
  Op Opcode = Op::Invalid;
  /// Of an End, those of the Slot, as is Ty.
  uint8_t Flags = 0;
  /// Of Ty.
  Format F;
  /// Of the value converted, of the count of a shift, of the number whose
  /// bits are counted.
  Format Other;
  uint32_t Out = 0;
  uint32_t Ty = 0;
  uint32_t A = 0, B = 0, C = 0;
};
static_assert(sizeof(Step) == 32);

struct Code {
  /// What a Call calls.
  struct Target {
    const FunctionDecl *Callee;
    /// Which argument is 'this', if that has to be an object already; or
    /// -1. (A constructor makes it.)
    int This;
  };
  /// A variable in registers, for a message about it.
  struct Variable {
    uint32_t Register;
    /// The Slot.
    uint32_t Inst;
  };

  explicit Code(const Function &F);

  const Function *F;
  std::vector<Step> Steps;
  /// For each step.
  std::vector<llvm::SMLoc> Locs;
  /// The registers of operands, for the instructions with a list of them,
  /// at the index KIR has it.
  std::vector<uint32_t> Operands;
  /// Of a Call, by A.
  std::vector<Target> Targets;
  std::vector<Variable> Variables;

  /// The registers: first the arguments; then those that hold something
  /// from the start, Initial: constants, and zero for each Slot, which says
  /// that control has not got there; then all others.
  uint32_t NumArgs = 0;
  uint32_t NumRegisters = 0;
  std::vector<Datum> Initial;
  /// The Slots that are objects in memory: the register that has the address
  /// of the last object made there, or null.
  std::vector<uint32_t> Slots;
  /// Of those, the steps that say what is there from the start of the call
  /// (SlotZeroed).
  std::vector<uint32_t> ZeroedSlots;

  llvm::ArrayRef<uint32_t> getOperands(uint32_t First, uint32_t Count) const {
    return llvm::ArrayRef<uint32_t>(Operands).slice(First, Count);
  }
  llvm::SMLoc getLoc(const Step &I) const { return Locs[&I - Steps.data()]; }
};

} // namespace kern::kir

#endif
