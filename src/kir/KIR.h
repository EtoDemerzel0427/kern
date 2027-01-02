#ifndef KERN_KIR_KIR_H
#define KERN_KIR_KIR_H

#include "ast/Decl.h"
#include "ast/Expr.h"
#include "ast/Stmt.h"
#include "ast/Type.h"
#include "llvm/ADT/ArrayRef.h"
#include "llvm/ADT/DenseMap.h"
#include "llvm/ADT/SmallVector.h"
#include "llvm/ADT/StringRef.h"
#include "llvm/Support/SMLoc.h"
#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace llvm {
class raw_ostream;
}

namespace kern {

class FunctionDecl;
class RecordDecl;
class VarDecl;

/// KIR is what a checked function body becomes before it is handed to a
/// back end: a control flow graph of simple instructions.
///
/// It sits where the meaning of a Kern program is fully spelled out and
/// nothing about a particular target has been decided yet:
///
///  - Everything the language does without being asked is an instruction.
///    Destructor calls at the end of a scope, the copy made for an argument
///    passed by value, the conversion of an operand: all of it is here, in
///    the order it happens.
///  - An instruction means what the language says the operation means.
///    "div" stops the program for a zero divisor and wraps for INT_MIN / -1
///    (spec §4.2); it is the back end that knows how to get that from the
///    target's division. So anything that reads KIR - a back end, an
///    interpreter for constant evaluation - sees the same program.
///  - Types are Kern types. A "uint8_t" and a "char" are different here even
///    though both are a byte to the machine.
///
/// A function is a few flat arrays. Instructions, blocks, types and
/// operand lists are referred to by 32-bit index, never by pointer, so a
/// function is small, compact in memory, and does not depend on where it
/// was built.
namespace kir {

/// For Op::Unknown: an object of the code around a constant expression,
/// which the computation can name but whose value, and for a reference or
/// 'this' which object it is, are only known when the program runs (C++23
/// P2280).
struct UnknownRef {
  enum Kind : uint8_t {
    /// A variable or parameter that is an object.
    Object,
    /// The object a reference variable or parameter is bound to.
    Reference,
    /// The object of the member function the expression is in.
    This,
  };
  Kind TheKind = Object;
  /// The variable (VarDecl) or parameter (ParamDecl); null for This.
  const Decl *D = nullptr;
  /// The type of the object; for This, its class.
  QualType Ty;
};

enum class Op : uint8_t {
  Invalid,

  //===--- Values ---------------------------------------------------------===//
  /// The A-th value the function was called with, in the order
  /// Convention describes.
  Param,
  /// The integer A (an index into Function::Ints), of type Ty.
  ConstInt,
  /// The floating-point number whose digits are the string A.
  ConstFloat,
  /// The null pointer.
  ConstNull,
  /// Whether the code runs while the program is compiled ("if consteval",
  /// spec §10): true in the interpreter, false in the program. Ty is bool.
  Consteval,
  /// The address of the constant bytes of string A, with a 0 behind them.
  String,
  /// The address of variable A (an index into Function::Globals) at
  /// namespace scope or of a class; with Flags = GlobalTemporary, of the
  /// temporary that reference A is bound to.
  Global,
  /// In a constant expression only: the address of the value of local
  /// constexpr variable A (an index into Function::Globals) of the code
  /// around it, which the interpreter computed when it got to the
  /// variable. A compiled function never has one: its local constants are
  /// its own variables.
  LocalConst,
  /// In a constant expression only: the address of unknown object A (an
  /// index into Function::Unknowns) of the code around it. The same object
  /// each time in one computation; it can be named, not read or written.
  Unknown,
  /// The address of the storage of static local variable A (an index into
  /// Function::Statics): one object for the whole program. One whose first
  /// value is known (StaticLocalRef::Init) holds it from the start; any
  /// other is zero until it is initialized.
  Static,
  /// The address of a read-only object that holds the value of local
  /// constexpr variable A (an index into Function::Constants), worked out
  /// while compiling: the function copies it into the variable's own
  /// storage, as clang does, rather than compute it again.
  ConstObject,
  /// The address of function A (an index into Function::Callees): the
  /// value of a function pointer.
  Function,

  //===--- Memory ---------------------------------------------------------===//
  /// The address of storage on the stack for an object of type Ty, named
  /// string A (an array for the elements of "{1, 2, 3}" behind a
  /// std::initializer_list). One slot per
  /// instruction, however often it is reached. Flags is a set of bits:
  /// SlotZeroed, the storage holds zero when the function starts;
  /// SlotTemporary, it holds a temporary object rather than a variable;
  /// SlotConst, the variable is const, and no other object may take its
  /// place (C++ [basic.life]/10); SlotResult, the storage is not on the
  /// stack: it is what the caller passed for the result, a class (spec
  /// §5.4), and the object is the result if the function returns now.
  /// The storage exists for the whole call. The object in it begins each
  /// time control gets here, and ends at an End, or when the function
  /// returns.
  Slot,
  /// The object in the storage of Slot A ends here: the end of the scope
  /// of a variable, or of the full expression for a temporary. Using it
  /// afterwards, through an address kept from before, is an error. Nothing
  /// happens if control did not get to the Slot this time. (Control always
  /// did for a SlotResult.)
  End,
  /// The value of type Ty stored at address A.
  Load,
  /// Stores value A of type Ty at address B.
  Store,
  /// As Load, Store: of a number, a bool or an address that other threads
  /// may read and write at the same time. Flags says in which order the
  /// others see it (atomicFlags).
  AtomicLoad,
  AtomicStore,
  /// Changes the value of type Ty at address B by A in one step, as Flags
  /// says (AtomicUpdate), and gives what it was.
  AtomicUpdate,
  /// If the value of type Ty at address A is the one at address B, value C
  /// takes its place, in one step; whether it did. Either way what was at A
  /// is then at B, which only this thread uses. A weak one (Flags) may
  /// fail though they are the same.
  AtomicCompareExchange,
  /// Orders what is read and written before and after it, as Flags says.
  AtomicFence,
  /// A number of type Ty from the processor's counter: which one is in
  /// Flags (CpuCounter).
  CpuCounter,
  /// Fills the object of type Ty at address A with zero bytes. With more
  /// than one of them (B, an index into Function::Ints, is how many), A is
  /// an element of an array, and the ones behind it are filled too.
  Zero,
  /// Copies the bytes of the object of type Ty at address B to address A.
  /// The two may be the same object.
  Copy,
  /// std::bit_cast: the bytes of the object of type C at address B become
  /// an object of type Ty, of the same size, at address A. While
  /// compiling, each value is taken apart into its bytes and the new one
  /// is put together from them; a pointer or a union cannot be, nor can
  /// bytes that are padding or hold no value end up in a value.
  BitCast,
  /// The address of member B of the object at address A, whose class is Ty.
  Field,
  /// The address of the first element of the array of type Ty at address
  /// A. In the program it is the same address; while compiling, the
  /// array and its first element are two objects (C++ [conv.array]).
  Decay,
  /// The address of the whole object that the object at address A, of a
  /// class Ty with virtual functions, is part of (dynamic_cast<void*>, spec
  /// §5.7). A is not null: the table is read through it.
  CompleteObject,
  /// Address A, unchanged: a reinterpret_cast between pointer types. In
  /// the program it does nothing; a computation while compiling cannot
  /// do one (C++ [expr.const]), and stops when it gets to it.
  Reinterpret,
  /// The address of the virtual base that member B of class Ty names, in
  /// the object at address A: as far from A as the table of A says,
  /// since that depends on the class of the whole object (spec §5.7).
  VBase,
  /// The address of virtual base number B (RecordDecl::getVirtualBases)
  /// of a whole object of class Ty at address A: where the class puts it.
  VBaseAt,
  /// The address of entry B of the VTT of class Ty (Subobjects.h).
  VTT,
  /// As SetVPtr, for a base of a bigger object: each pointer to a table
  /// in the object of class Ty at address A takes its table from the
  /// part of the VTT at address B.
  SetVPtrVTT,
  /// The reverse of Field for a base: A is the address of base member B
  /// of an object of class Ty, and this is the address of that object
  /// (a static_cast from a base pointer, spec §5.7).
  Outer,
  /// Address A moved forward by B elements of type Ty. B is an int64_t.
  /// Leaving the array the address points into is undefined.
  Offset,
  /// The number of elements of type Ty between addresses B and A (A - B).
  PtrDiff,

  //===--- Computation ----------------------------------------------------===//
  // Ty is the type of the operands. Integer arithmetic wraps.
  Neg,
  /// Flips every bit; for a bool, true and false.
  Not,
  /// How many bits of A, an unsigned integer of type B, are 1; how many 0
  /// bits come before its highest 1, and after its lowest 1 (its width,
  /// for 0). Ty is int32_t.
  PopCount,
  CountLeadingZeros,
  CountTrailingZeros,
  /// A with its bytes in reverse order.
  ByteSwap,
  /// Of A, a float or a double: its square root, a whole number near it
  /// (Round takes halves away from zero), its absolute value. A NaN gives
  /// a NaN, and so does the root of a negative number.
  Sqrt,
  Floor,
  Ceil,
  Trunc,
  Round,
  FAbs,
  Add,
  Sub,
  Mul,
  /// The high half of the product of A and B, unsigned integers, taken
  /// at twice their width.
  MulHigh,
  /// Stops the program if B is zero (integers).
  Div,
  Rem,
  /// Stops the program if the shift count B is negative or not smaller
  /// than the width of A. C is the type of B.
  Shl,
  Shr,
  And,
  Xor,
  Or,
  // Comparisons give a bool.
  Lt,
  Gt,
  Le,
  Ge,
  Eq,
  Ne,
  /// Value A, of type B, converted to type Ty.
  Convert,
  /// One operation on several numbers that lie next to each other: which
  /// one is in Flags (LaneOp), the rest in Function::getLanes. Those that
  /// give one number have its type Ty; for the others Ty is void.
  Lanes,
  /// The value that came with the edge that was taken into this block.
  /// The B pairs (value, block) start at operand A.
  Phi,
  /// Calls function A (an index into Function::Callees) with the C values
  /// starting at operand B, in the order Convention describes. Ty is what
  /// the function returns; void for a class, which is built at the
  /// address passed first.
  /// With Flags = CallVirtual, A is a virtual member function (spec §5.7),
  /// and what runs is the function that overrides it in the class the
  /// object it is called on really is; that object is the one passed as
  /// 'this'.
  /// With Flags = CallBaseVariant, A is a constructor or destructor of a
  /// class with virtual bases, and what runs is its version for a base of
  /// a bigger object: it leaves the virtual bases alone and takes the part
  /// of the VTT for it after 'this'.
  Call,
  /// Calls the function at the address that is the first of the C
  /// operands starting at B, with the others, as a function of type A (an
  /// index into Function::Types) is called. Ty as for Call.
  CallIndirect,
  /// The address of new storage for A objects of type Ty. Stops the
  /// program if that many bytes cannot be counted.
  Allocate,
  /// Gives the storage at address A back.
  Deallocate,
  /// Whether an object is within its lifetime at address A
  /// (std::is_within_lifetime): only while compiling, as the program
  /// never gets to one (Sema allows it in code that runs while compiling
  /// only). Ty is bool.
  IsWithinLifetime,
  /// An object of type Ty begins at address A, in storage that is there
  /// already (std::construct_at): memory from Allocate holds no object
  /// until then, and storage whose object ended (Finish) can hold a new
  /// one. Its value is set after this, as for a Slot.
  Begin,
  /// The object of type Ty at address A ends, and its storage stays
  /// (std::destroy_at, after the destructor). For a class with virtual
  /// functions, the object it is a base of ends with it, as a virtual
  /// destructor destroys that one. Using it afterwards is an error.
  Finish,
  /// Nothing in the program. While compiling, the object of type Ty at
  /// address A, unless A is null, has to be within its lifetime: a
  /// static_cast of a pointer to it to another class is undefined
  /// otherwise (C++ [basic.life]/6.4). With Flags = AliveOrNotMade, only
  /// an object whose lifetime has ended is an error: a cast from void*
  /// to storage where none has been made yet is how memory from an
  /// allocator is used.
  Alive,
  /// Member B of the union of type Ty at address A becomes the member it
  /// holds, if it is not already, without a value: what "u.m = x" does
  /// before it stores, when m's type has a trivial default constructor
  /// (C++ [class.union]/6). Otherwise only initializing a member
  /// (Begin) changes which one the union holds.
  Activate,
  /// The object at address A is from here on one of class Ty, which has
  /// virtual functions: calls through it run the functions of Ty. A
  /// constructor does this once the base is made, and a destructor before
  /// its body, so that during each the object is of its class.
  SetVPtr,
  /// Whether this thread is to initialize static local variable A now:
  /// true the first time control gets to it, in one thread only; another
  /// thread that gets there meanwhile waits until the first one is done
  /// (StaticDone), and then it is false, as it is from then on. Getting
  /// there again in the thread that is initializing it stops the program.
  StaticBegin,
  /// Static local variable A is initialized: threads waiting for it go on.
  /// With StaticGivenUp it is not: its initialization was left by a "try",
  /// and the next time control gets to it starts again.
  StaticDone,
  /// When the program exits, static local variable A is destroyed by its
  /// exit function (Function::getExitFunctions), before those registered
  /// earlier.
  AtExit,

  //===--- Ends of blocks -------------------------------------------------===//
  /// Continues at block A.
  Jump,
  /// Continues at block B if A is true, at block C otherwise.
  Branch,
  /// Continues at the block paired with the value of A, which is of type
  /// Ty, or at the default block if no pair has it. The operands start at
  /// B: the default block, then C pairs (an index into Function::Ints,
  /// block), no value twice.
  Switch,
  /// Returns, with value A if Flags = ReturnValue.
  Return,
  /// Control never gets here.
  Unreachable,
  /// Stops the program: control got somewhere the language rules out, and
  /// going on would mean working with a value that makes no sense. In a
  /// value computed while compiling: a 'try' found no value.
  Trap,
};

inline bool isTerminator(Op O) { return O >= Op::Jump; }
/// The bits of Inst::Flags of a Slot.
enum : uint8_t {
  SlotZeroed = 1,
  SlotTemporary = 2,
  SlotConst = 4,
  SlotResult = 8
};
/// What an AtomicUpdate does.
enum class AtomicUpdate : uint8_t { Exchange, Add, Sub, And, Or, Xor };
/// What a CpuCounter gives: the counter, read at once or after everything
/// before it is done, or how many ticks a second has (0: not known).
enum class CpuCounter : uint8_t { Ticks, OrderedTicks, Frequency };
/// Inst::Flags of the atomic instructions: the order in the lowest three
/// bits; above it, of an AtomicUpdate what it does, and of an
/// AtomicCompareExchange the order if it fails, and whether it is weak.
constexpr uint8_t atomicFlags(MemoryOrder O, unsigned Above = 0) {
  return uint8_t(unsigned(O) | Above << 3);
}
constexpr MemoryOrder orderOf(uint8_t Flags) { return MemoryOrder(Flags & 7); }
constexpr AtomicUpdate updateOf(uint8_t Flags) {
  return AtomicUpdate(Flags >> 3);
}
constexpr MemoryOrder failureOrderOf(uint8_t Flags) {
  return MemoryOrder(Flags >> 3 & 7);
}
enum : uint8_t { AtomicWeak = 1 << 6 };
/// Inst::Flags of a Call: which function runs.
enum : uint8_t { CallDirect = 0, CallVirtual = 1, CallBaseVariant = 2 };
/// Inst::Flags of a StaticDone.
enum : uint8_t { StaticGivenUp = 1 };
/// Inst::Flags of an Alive.
enum : uint8_t { AliveOrNotMade = 1 };
/// Inst::Flags of a Field or an Outer of a base at offset 0: a pointer
/// conversion, in which null stays null. In the program the address does
/// not change; while compiling it is the base (or the object around it).
enum : uint8_t { BaseKeepsNull = 1 };
/// Inst::Flags of a Global.
enum : uint8_t { GlobalTemporary = 1 };
/// Inst::Flags of a Return.
enum : uint8_t { ReturnVoid = 0, ReturnValue = 1 };

/// Whether a value of type T travels as the address of an object: a class
/// argument is the address of a copy the caller made just for the call,
/// and a class result is built at an address the caller passes. (A
/// reference is an address too, but that is its value.) The back end
/// puts the bytes of a small class in registers all the same, on both
/// sides of the call (CodeGen::inRegisters); extern "C" functions cannot
/// take or return a class by value yet, so the C convention never comes
/// into it.
inline bool passedByAddress(QualType T) { return T && T->isRecord(); }

/// The values a function is called with, in order (Op::Param, Op::Call,
/// Op::CallIndirect): the address to build a class result at; 'this' for
/// a member function; for the version of a constructor or destructor for
/// a base (CallBaseVariant), its part of the VTT; then the parameters.
/// Lowering, the interpreter, the verifier and the back end all take the
/// order from here.
struct Convention {
  bool ResultAddr = false;
  bool This = false;
  bool VTT = false;
  unsigned NumParams = 0;
  bool Variadic = false;

  static Convention of(const FunctionDecl *F, bool BaseVariant = false);
  /// A call through a pointer: never a member function.
  static Convention of(const FunctionType *T);

  static constexpr unsigned resultIndex() { return 0; }
  unsigned thisIndex() const { return ResultAddr ? 1 : 0; }
  unsigned vttIndex() const { return thisIndex() + (This ? 1 : 0); }
  unsigned firstParam() const { return vttIndex() + (VTT ? 1 : 0); }
  /// How many values a call passes, not counting variadic arguments.
  unsigned size() const { return firstParam() + NumParams; }
};
/// The spelling of an instruction in the textual form.
const char *getName(Op O);

/// An instruction, named by the value it computes.
struct Value {
  uint32_t Id = 0;
  explicit operator bool() const { return Id != 0; }
  bool operator==(const Value &O) const = default;
};

struct Block {
  uint32_t Id = ~0u;
  explicit operator bool() const { return Id != ~0u; }
  bool operator==(const Block &O) const = default;
};

struct Inst {
  Op Opcode = Op::Invalid;
  uint8_t Flags = 0;
  /// An index into Function::Types; 0 is "an address".
  uint32_t Ty = 0;
  uint32_t A = 0, B = 0, C = 0;
};

/// The operands of an Op::Lanes, as LaneOp describes them.
struct LaneOperands {
  LaneOp How;
  unsigned Lanes;
  /// Indices of types: of the numbers worked on, and of those written.
  uint32_t From, To;
  /// Addresses, and for Splat, Shl and Shr a number at the end.
  llvm::ArrayRef<uint32_t> Values;
  /// For Permute: how many numbers the operand has, then which one goes to
  /// each place. For DotAdd: 1 if the second operand is signed; From is the
  /// type of the first.
  llvm::ArrayRef<uint32_t> Indices;

  /// All is the list the instruction has among the operands.
  static LaneOperands of(uint8_t Flags, uint32_t NumValues,
                         llvm::ArrayRef<uint32_t> All) {
    return {LaneOp(Flags), All[0], All[1], All[2], All.slice(3, NumValues),
            All.drop_front(3 + NumValues)};
  }
};

struct BlockData {
  const char *Name;
  std::vector<uint32_t> Insts;
  /// Compared with the other blocks a branch or a switch can go to.
  Likelihood Hint = Likelihood::None;
};

/// What a debugger wants to know about a function beside its code (kernc
/// -g). No instruction depends on it, and neither the textual form nor the
/// interpreter knows of it.
struct DebugInfo {
  /// A block with variables of its own. Scope 0 is the function.
  struct Scope {
    uint32_t Parent;
    llvm::SMLoc Loc;
  };
  /// Which line an instruction belongs to, and the scope it is in. The
  /// line is not always Function::getLoc, which says what a message about
  /// the instruction points at: a destructor run at the end of a scope is
  /// at the '}' for a debugger, and at the variable for a message.
  struct Place {
    llvm::SMLoc Loc;
    uint32_t Scope = 0;
  };
  /// A variable, from an instruction on.
  struct Variable {
    llvm::StringRef Name;
    QualType Ty;
    llvm::SMLoc Loc;
    uint32_t Scope = 0;
    /// The address of the object; for a reference, of what it refers to.
    /// Neither changes. Nothing for a static variable.
    uint32_t Addr = 0;
    /// For a static variable, an index into Function::Statics.
    uint32_t Static = 0;
    /// Which parameter it is, from 1; 0 for none.
    unsigned Param = 0;
    bool IsThis = false;
    /// It is there before instruction number Before of block At.
    uint32_t At = 0, Before = 0;
  };
  std::vector<Scope> Scopes;
  /// For each instruction.
  std::vector<Place> Places;
  std::vector<Variable> Variables;
  /// The instructions before this one bring in the parameters.
  uint32_t BodyStart = 0;
};

struct Code;

class Function {
public:
  ~Function();
  explicit Function(const FunctionDecl *Decl);
  /// The exit function of static local variable S, which destroys it:
  /// it takes nothing and returns nothing. Its declaration is that of the
  /// function the variable belongs to.
  explicit Function(const StaticLocalRef &S);
  /// A constant expression (spec §10): a function of no declaration that
  /// takes nothing and returns the value, of type Result, that the code
  /// it was made from computes. Only the constant interpreter runs one.
  explicit Function(QualType Result);

  /// Null for a constant expression.
  const FunctionDecl *getDecl() const { return Decl; }
  bool isConstantExpr() const { return !Decl && !IsExit; }
  /// What the function returns: void for a class, which is built at the
  /// address passed first.
  QualType getResultType() const;
  /// The variable an exit function destroys, or null.
  const StaticLocalRef *getExitOf() const {
    return IsExit ? &ExitOf : nullptr;
  }
  /// The exit functions of the static local variables of this function
  /// that need destruction. They are part of every module this one is.
  llvm::ArrayRef<std::unique_ptr<Function>> getExitFunctions() const {
    return ExitFunctions;
  }
  Function &addExitFunction(const StaticLocalRef &S) {
    ExitFunctions.push_back(std::make_unique<Function>(S));
    return *ExitFunctions.back();
  }
  /// For a constructor or destructor of a class with virtual bases, this
  /// is the version for a whole object, and this one the version for a
  /// base (Op::Call, Flags = 2).
  Function *getBaseVariant() const { return BaseVariant.get(); }
  Function &addBaseVariant() {
    BaseVariant = std::make_unique<Function>(Decl);
    BaseVariant->IsBaseVariant = true;
    return *BaseVariant;
  }
  bool isBaseVariant() const { return IsBaseVariant; }

  //===--- Reading --------------------------------------------------------===//

  const Inst &getInst(Value V) const { return Insts[V.Id]; }
  /// Where in the source the code that became instruction V is, if known.
  llvm::SMLoc getLoc(Value V) const { return Locs[V.Id]; }
  /// Null without -g.
  const DebugInfo *getDebugInfo() const { return Debug.get(); }
  size_t getNumInsts() const { return Insts.size(); }
  const BlockData &getBlock(Block B) const { return Blocks[B.Id]; }
  size_t getNumBlocks() const { return Blocks.size(); }
  Likelihood getHint(Block B) const { return Blocks[B.Id].Hint; }
  /// Null for index 0, which stands for an address.
  QualType getType(uint32_t Index) const { return Types[Index]; }
  size_t getNumTypes() const { return Types.size(); }
  uint64_t getInt(uint32_t Index) const { return Ints[Index]; }
  llvm::StringRef getString(uint32_t Index) const { return Strings[Index]; }
  const FunctionDecl *getCallee(uint32_t Index) const { return Callees[Index]; }
  const VarDecl *getGlobal(uint32_t Index) const { return Globals[Index]; }
  size_t getNumGlobals() const { return Globals.size(); }
  const UnknownRef &getUnknown(uint32_t Index) const {
    return Unknowns[Index];
  }
  size_t getNumUnknowns() const { return Unknowns.size(); }
  const StaticLocalRef &getStatic(uint32_t Index) const {
    return Statics[Index];
  }
  size_t getNumStatics() const { return Statics.size(); }
  /// For Op::ConstObject: the variable (Var, Owner), its type (Object)
  /// and value (Init).
  const StaticLocalRef &getConstant(uint32_t Index) const {
    return Constants[Index];
  }
  size_t getNumConstants() const { return Constants.size(); }
  llvm::ArrayRef<const FunctionDecl *> getCallees() const { return Callees; }
  /// Count operands starting at index First: the arguments of a call, or
  /// the value and block of each edge into a phi.
  llvm::ArrayRef<uint32_t> getOperands(uint32_t First, uint32_t Count) const {
    return llvm::ArrayRef<uint32_t>(Operands).slice(First, Count);
  }
  llvm::ArrayRef<uint32_t> getAllOperands() const { return Operands; }
  LaneOperands getLanes(const Inst &I) const {
    return LaneOperands::of(I.Flags, I.A, getOperands(I.B, I.C));
  }
  /// The blocks control can reach, each after the blocks that every path
  /// to it goes through. Blocks left over from code behind a return are
  /// not among them.
  std::vector<Block> getBlockOrder() const;
  /// The blocks control can continue at after block B.
  void getSuccessors(Block B, llvm::SmallVectorImpl<Block> &Out) const;

  /// As the constant interpreter runs it (InterpCode.h), made when it first
  /// does. Nothing may be added to the function after that.
  const Code &getCode() const;

  void print(llvm::raw_ostream &OS) const;

private:
  friend class Builder;

  const FunctionDecl *Decl;
  QualType ConstantResult;
  bool IsExit = false;
  bool IsBaseVariant = false;
  std::unique_ptr<Function> BaseVariant;
  StaticLocalRef ExitOf;
  std::vector<std::unique_ptr<Function>> ExitFunctions;
  std::vector<Inst> Insts;
  std::vector<llvm::SMLoc> Locs;
  std::vector<BlockData> Blocks;
  std::vector<QualType> Types;
  std::vector<uint64_t> Ints;
  std::vector<std::string> Strings;
  std::vector<const FunctionDecl *> Callees;
  std::vector<const VarDecl *> Globals;
  std::vector<UnknownRef> Unknowns;
  std::vector<StaticLocalRef> Statics;
  std::vector<StaticLocalRef> Constants;
  std::vector<uint32_t> Operands;
  std::unique_ptr<DebugInfo> Debug;
  mutable std::unique_ptr<const Code> TheCode;
};

/// The functions of one Kern module, and the functions made from templates
/// that they use. It does not own them: a function made from a template
/// is lowered once and is part of every module that uses it.
struct Module {
  const ModuleDecl *Decl = nullptr;
  std::vector<const Function *> Functions;
  /// What the module does when the program starts: its exit registration
  /// function, ExitSymbol, first runs those of the modules it imports
  /// (ImportedExits), then registers to run at exit the exit functions of
  /// its constinit variables that need destruction (Exits, also among
  /// Functions), in this order. Run at exit, the last registered first,
  /// they destroy a module's variables before those of the modules it
  /// imports, and a variable before those its value points to. The
  /// function runs once, however many modules import the module; main
  /// calls the one of its module first.
  std::string ExitSymbol;
  std::vector<std::string> ImportedExits;
  struct Exit {
    const Function *Fn;
    /// A static member of a class made from a template, which is in every
    /// module that uses it: registered by the first of them only.
    bool Shared;
  };
  std::vector<Exit> Exits;
  /// The variables and constants the module declares outside every
  /// function, for a debugger; those that made it into the program are
  /// also among the globals of the functions.
  std::vector<const VarDecl *> Variables;
  void print(llvm::raw_ostream &OS) const;
};

/// Checks that a function keeps the rules of KIR: every block ends in
/// exactly one jump, branch or return; every value an instruction uses is
/// computed on every path to it and is of the kind the instruction works
/// on; a call passes what the function takes. A broken rule is a mistake
/// in the compiler, never in the program being compiled. Writes one line
/// per broken rule and returns false if there is any.
bool verify(const Function &F, llvm::raw_ostream &OS);
/// Stops the compiler, after printing what is wrong, if a function of the
/// module breaks the rules.
void verifyOrDie(const Module &M);

/// Appends instructions to the blocks of a function.
class Builder {
public:
  Builder() = default;
  explicit Builder(Function &F) : F(&F) {}

  /// Starts on another function. One builder is used for every function
  /// of a program, so that the tables it looks types and callees up in are
  /// allocated once and not kept with each function.
  void reset(Function &F);

  /// Where the code that the instructions appended from now on come from
  /// is in the source.
  void setLoc(llvm::SMLoc L) { Loc = L; }
  llvm::SMLoc getLoc() const { return Loc; }

  //===--- For a debugger (DebugInfo) -------------------------------------===//
  // Each does nothing unless startDebugInfo was called for the function.

  void startDebugInfo(llvm::SMLoc Loc);
  bool hasDebugInfo() const { return F->Debug != nullptr; }
  /// The parameters are in: what comes now is the body.
  void startBody();
  /// Instructions appended from now on belong to the line of L, whatever
  /// setLoc says; to that of setLoc again if L is not valid.
  void setLine(llvm::SMLoc L) { Line = L; }
  llvm::SMLoc getLine() const { return Line; }
  /// The line instructions belong to now.
  llvm::SMLoc getCurrentLine() const { return Line.isValid() ? Line : Loc; }
  void pushScope(llvm::SMLoc Loc);
  void popScope();
  /// Adds variable V to the current scope.
  void variable(DebugInfo::Variable V);
  void staticVariable(DebugInfo::Variable V, const StaticLocalRef &S);

  Block createBlock(const char *Name);
  void setHint(Block B, Likelihood H) { F->Blocks[B.Id].Hint = H; }
  void setInsertPoint(Block B) { Cur = B; }
  Block getInsertBlock() const { return Cur; }
  /// Whether the current block already ends in a jump or return.
  bool hasTerminator() const;

  Value param(unsigned Index, QualType T);
  Value constInt(QualType T, uint64_t V);
  Value constFloat(QualType T, llvm::StringRef Digits);
  Value constNull();
  /// True while compiling, false in the program (Op::Consteval).
  Value whileCompiling(QualType Bool);
  Value string(llvm::StringRef Bytes);
  Value global(const VarDecl *V, bool Temporary = false);
  Value localConst(const VarDecl *V);
  Value unknown(const UnknownRef &U);
  Value staticAddr(const StaticLocalRef &S);
  Value constObject(const StaticLocalRef &C);
  Value function(const FunctionDecl *F);

  Value slot(QualType T, llvm::StringRef Name, bool ZeroOnEntry = false,
             bool Temporary = false);
  /// The storage of the result, for an object of type T: a variable, or
  /// without a name whatever is returned.
  Value resultSlot(QualType T, llvm::StringRef Name);
  void end(Value Slot);
  Value load(Value Addr, QualType T);
  void store(Value V, Value Addr, QualType T);
  Value atomicLoad(Value Addr, QualType T, MemoryOrder O);
  void atomicStore(Value V, Value Addr, QualType T, MemoryOrder O);
  Value atomicUpdate(AtomicUpdate How, Value V, Value Addr, QualType T,
                     MemoryOrder O);
  Value atomicCompareExchange(Value Addr, Value Expected, Value V, QualType T,
                              bool Weak, MemoryOrder Success,
                              MemoryOrder Failure);
  void atomicFence(MemoryOrder O);
  Value cpuCounter(CpuCounter Which, QualType T);
  /// Count: of that many objects, one behind the other.
  void zero(Value Addr, QualType T, uint64_t Count = 1);
  void copy(Value Dest, Value Src, QualType T);
  void bitCast(Value Dest, QualType To, Value Src, QualType From);
  /// PopCount, CountLeadingZeros or CountTrailingZeros of V, of type T.
  Value countBits(Op O, Value V, QualType T, QualType Int32);
  Value field(Value Object, QualType Class, unsigned Index,
              bool KeepsNull = false);
  Value decay(Value Array, QualType ArrayTy);
  Value outer(Value Base, QualType Class, unsigned Index,
              bool KeepsNull = false);
  Value vbase(Value Object, QualType Class, unsigned Index);
  Value vbaseAt(Value Object, QualType Class, unsigned Index);
  Value vtt(QualType Class, unsigned Index);
  void setVPtrVTT(Value Object, QualType Class, Value VTT);
  /// Interns the functions the tables of Class name.
  void internTableFunctions(QualType Class);
  Value completeObject(Value Object, QualType Class);
  Value reinterpret(Value Pointer);
  Value offset(Value Addr, Value Count, QualType Elem);
  Value ptrDiff(Value L, Value R, QualType Elem);

  Value unary(Op O, Value V, QualType T);
  Value binary(Op O, Value L, Value R, QualType T);
  Value shift(Op O, Value L, Value R, QualType LT, QualType RT);
  Value convert(Value V, QualType From, QualType To);
  /// From and To are the types of the numbers (LaneOperands); Result is
  /// void unless the operation gives one number.
  Value lanes(LaneOp How, unsigned Lanes, QualType From, QualType To,
              llvm::ArrayRef<Value> Values, llvm::ArrayRef<uint32_t> Indices,
              QualType Result);
  Value phi(QualType T, llvm::ArrayRef<std::pair<Value, Block>> Edges);
  /// How is CallDirect, CallVirtual or CallBaseVariant.
  Value call(const FunctionDecl *Callee, llvm::ArrayRef<Value> Args,
             QualType Result, uint8_t How = CallDirect);
  void setVPtr(Value Object, QualType Class);
  Value callIndirect(Value Callee, QualType FnType,
                     llvm::ArrayRef<Value> Args, QualType Result);
  Value allocate(Value Count, QualType Elem);
  /// Count is the number of objects the caller says the memory holds.
  void deallocate(Value Addr, Value Count);
  Value isWithinLifetime(Value Addr, QualType Bool);
  void begin(Value Addr, QualType T);
  void finish(Value Addr, QualType T);
  void alive(Value Addr, QualType T, bool OrNotMade = false);
  void activate(Value Union, QualType T, unsigned Index);
  Value staticBegin(const StaticLocalRef &S);
  void staticDone(const StaticLocalRef &S, bool GivenUp = false);
  void atExit(const StaticLocalRef &S);

  void jump(Block Target);
  void branch(Value Cond, Block Then, Block Else);
  void switchOn(Value V, QualType T, Block Default,
                llvm::ArrayRef<std::pair<uint64_t, Block>> Cases);
  void ret(Value V = {});
  void unreachable();
  void trap();

private:
  Value append(Inst I);
  uint32_t internType(QualType T);
  uint32_t internString(llvm::StringRef S);
  uint32_t internCallee(const FunctionDecl *Callee);
  uint32_t internStatic(const StaticLocalRef &S);

  Function *F = nullptr;
  Block Cur;
  llvm::SMLoc Loc;
  llvm::SMLoc Line;
  uint32_t Scope = 0;
  /// Where a type or a callee already is in the tables of F.
  llvm::DenseMap<const Type *, uint32_t> TypeIndex;
  llvm::DenseMap<const FunctionDecl *, uint32_t> CalleeIndex;
};

} // namespace kir
} // namespace kern

#endif
