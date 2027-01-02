// The constant interpreter (Interp.h), for the files it is made of:
//
//   Interp.cpp         calls, blocks, and the instructions that use memory
//   InterpCompute.cpp  the instructions that compute a value from values
//   InterpClasses.cpp  bases, virtual bases and virtual calls
//   Memory, Shape      the objects
//   ConstMemory        constants to objects and back
//   BitCast            std::bit_cast
//   InterpReport       messages
#ifndef KERN_KIR_INTERPIMPL_H
#define KERN_KIR_INTERPIMPL_H

#include "ast/Subobjects.h"
#include "kir/ConstMemory.h"
#include "kir/Interp.h"
#include "kir/InterpReport.h"
#include "kir/Memory.h"
#include "llvm/Support/ProgramStack.h"

namespace kern::kir {

/// A function as it is run: what its instructions ask of the types they name
/// is looked up once.
struct Code {
  const Function *F;
  /// By type index. That of an address for index 0.
  std::vector<Format> Formats;
  /// By type index, when first asked for.
  std::vector<const Shape *> Shapes;
  /// The Slots that hold zero from the start of a call.
  llvm::SmallVector<uint32_t, 0> ZeroedSlots;
};

/// An operation on values: what an instruction of InterpCompute does, apart
/// from where it finds them.
struct Operation {
  Op What;
  /// Inst::Ty.
  QualType Ty;
  Format F;
  /// Of the value converted, of the count of a shift, of the number whose
  /// bits are counted.
  Format Other;
};

/// The registers of all calls being run, one behind the other. Most
/// computations are a call or two, so it begins small.
class RegisterStack {
public:
  /// N registers, all zero.
  Datum *push(size_t N);
  void pop(size_t N);

private:
  static constexpr size_t FirstSize = 128, MostSize = 1 << 13;
  struct Chunk {
    Datum *Registers;
    size_t Size, Used = 0;
  };
  llvm::BumpPtrAllocator Arena;
  llvm::SmallVector<Chunk, 8> Chunks;
  size_t Current = 0;
};

class Interp {
public:
  Interp(ASTContext &Ctx, InterpHost &Host, const InterpLimits &Limits,
         InterpFailure &Failure);

  const ConstValue *run(const Function &F, const Function *Destroy);

private:
  struct Frame : FrameInfo {
    Code *C = nullptr;
    /// The value of each instruction, by its number. That of a Slot is the
    /// address of the last object it made, or null.
    Datum *Regs = nullptr;
    /// The Slots that made an object. Each time control gets to the Slot
    /// again, a new object begins in a new allocation, so that an address
    /// kept from before is of an object whose lifetime is over.
    llvm::SmallVector<uint32_t, 8> Slots;
    /// What the object the result is made in is for the caller, if the
    /// function has a variable there (SlotResult): messages call it by the
    /// name of the variable until the function returns.
    struct ResultObject {
      uint32_t Alloc;
      ObjectName Name;
      llvm::SMLoc Loc;
      bool Const;
    };
    std::optional<ResultObject> ResultWas;

    const Pointer &pointer(uint32_t Id) const { return Regs[Id].Ptr; }
    uint64_t bits(uint32_t Id) const { return Regs[Id].Bits; }
    QualType type(const Inst &I) const { return F->getType(I.Ty); }
    Format format(const Inst &I) const { return C->Formats[I.Ty]; }
  };

  //===--- Running (Interp.cpp) -----------------------------------------===//

  Code &codeOf(const Function &F);
  const Shape *shapeOf(Frame &Fr, uint32_t Type);
  /// Runs a function that nothing calls.
  bool runWhole(const Function &F, llvm::ArrayRef<Datum> Args, Datum &Result);
  bool call(const FunctionDecl *Callee, const Function *F,
            llvm::ArrayRef<Datum> Args, Datum &Result);
  bool execute(Frame &Fr, Datum &Result);
  bool enterBlock(Frame &Fr, Block B, Block From, size_t &First);
  /// The block control goes on at after the terminator I; none if it
  /// returns or fails.
  Block leaveBlock(Frame &Fr, const Inst &I, Datum &Result, bool &Ok);
  /// Does I, which is instruction Id and no terminator.
  bool perform(Frame &Fr, uint32_t Id, const Inst &I);

  //===--- Calls --------------------------------------------------------===//

  bool callInst(Frame &Fr, const Inst &I, const FunctionDecl *Callee,
                llvm::ArrayRef<uint32_t> Operands, Datum &Out);
  bool callIndirect(Frame &Fr, const Inst &I, Datum &Out);
  /// Whether 'this' of a call to member function Callee is an object.
  bool checkThis(const FunctionDecl *Callee, llvm::ArrayRef<Datum> Args);
  /// The code of Callee, kept in Bodies; null after reporting why it cannot
  /// run.
  const Function *bodyOf(const FunctionDecl *Callee);
  /// A call of std::panic, or of std::fail, through which the library
  /// stops the program: while compiling, what it would print is the error
  /// (spec §10). Returns false after reporting it; true if Callee is
  /// neither.
  bool libraryStop(const FunctionDecl *Callee, llvm::ArrayRef<Datum> Args);
  /// The characters at P: Length of them, or up to a '\0' if Length is
  /// unset.
  bool readText(Pointer P, std::optional<uint64_t> Length, std::string &Out);

  //===--- Memory -------------------------------------------------------===//

  /// The object at P; false after reporting why How cannot be done with it.
  bool reach(const Pointer &P, Access How, const llvm::Twine &Verb,
             Place &Out) {
    return Mem.access(P, How, Out) || Report.fail(Mem.fault(), Verb);
  }
  bool give(uint32_t Alloc, Datum &Out) {
    Out = Datum(Pointer::to(Alloc));
    return Alloc != 0;
  }
  bool string(const Frame &Fr, const Inst &I, Datum &Out);
  bool slot(Frame &Fr, const Inst &I, Datum &Out);
  bool zeroedSlot(Frame &Fr, uint32_t Id, const Inst &I, Datum &Out);
  /// An object begins in the storage of the result (SlotResult).
  bool resultSlot(Frame &Fr, const Inst &I, Datum &Out);
  bool endSlot(Frame &Fr, const Inst &I);
  bool load(const Pointer &P, QualType T, Format F, Datum &Out);
  bool store(const Pointer &P, QualType T, Format F, const Datum &V);
  bool atomicUpdate(Frame &Fr, const Inst &I, Datum &Out);
  bool atomicCompareExchange(Frame &Fr, const Inst &I, Datum &Out);
  bool zero(Frame &Fr, const Inst &I);
  bool copy(Frame &Fr, const Inst &I);
  bool bitCastInst(Frame &Fr, const Inst &I);
  bool begin(Frame &Fr, const Inst &I);
  bool finish(Pointer At, QualType T);
  bool activate(Frame &Fr, const Inst &I);
  bool alive(Frame &Fr, const Inst &I);
  bool withinLifetime(const Pointer &P, Datum &Out);
  bool allocate(Frame &Fr, const Inst &I, Datum &Out);
  bool deallocate(Frame &Fr, const Inst &I);

  //===--- Addresses ----------------------------------------------------===//

  bool field(Frame &Fr, const Inst &I, Datum &Out);
  bool decay(Frame &Fr, const Inst &I, Datum &Out);
  /// P moved by N elements.
  bool offset(const Pointer &P, int64_t N, Pointer &Out);
  bool pointerDifference(Frame &Fr, const Inst &I, Datum &Out);

  //===--- Values (InterpCompute.cpp) -----------------------------------===//

  Operation operationOf(const Frame &Fr, const Inst &I) const;
  bool compute(const Operation &O, const Datum &L, const Datum &R, Datum &Out);
  bool computeFloat(const Operation &O, uint64_t L, uint64_t R, Datum &Out);
  bool convert(const Operation &O, const Datum &V, Datum &Out);
  bool comparePointers(Op O, const Pointer &L, const Pointer &R, Datum &Out);
  /// Whether == of L and R has an answer.
  bool canCompareEqual(const Pointer &L, const Pointer &R);
  /// Reports a shift that stops, or a division by zero.
  bool stops(const Operation &O, scalar::Stop Why, uint64_t R);
  bool lanes(Frame &Fr, const Inst &I, Datum &Out);
  bool readLanes(const Pointer &P, unsigned N, QualType T, Format F,
                 std::vector<Datum> &Out);
  bool writeLanes(const Pointer &P, QualType T, Format F,
                  llvm::ArrayRef<Datum> Values);

  //===--- Classes (InterpClasses.cpp) ----------------------------------===//

  /// P moved out through the bases it is in, to the object that is not a
  /// base of another; false after reporting why it cannot be.
  bool outermost(Pointer &P);
  /// Virtual base V of the object at P, which is in the whole object
  /// around P; false after reporting why there is none.
  bool virtualBaseOf(Pointer P, const RecordDecl *V, Pointer &Out);
  /// The node of G, the graph of the whole object at Whole, that the
  /// object at P (in it, through bases) is; -1 if none.
  int nodeOf(const SubobjectGraph &G, const Pointer &Whole, const Pointer &P);
  /// The address of node N of G in the whole object at Whole.
  Pointer addressOf(const SubobjectGraph &G, const Pointer &Whole, int N);
  /// The object at P is of class R from now on, for virtual calls through
  /// it and the bases of R in it (SetVPtr, SetVPtrVTT).
  bool setDynamic(const Pointer &P, const RecordDecl *R);
  /// For a virtual call: the function that runs for the object at This,
  /// with This moved to the base whose function it is.
  bool dispatch(const FunctionDecl *&Callee, Pointer &This);
  /// The result of an overrider whose return type Over is a pointer or
  /// reference to a class derived from that of Base, the one called.
  bool adjustCovariant(QualType Over, QualType Base, Datum &Result);
  bool outer(Frame &Fr, const Inst &I, Datum &Out);
  bool completeObject(const Pointer &P, Datum &Out);
  bool virtualBase(Frame &Fr, const Inst &I, Datum &Out);
  bool virtualBaseAt(Frame &Fr, const Inst &I, Datum &Out);
  bool vtt(Frame &Fr, const Inst &I, Datum &Out);

  /// What std::allocate gave has to be given back before the end (C++20).
  bool leaks();

  InterpHost &Host;
  const InterpLimits &Limits;
  InterpFailure &Failure;
  Memory Mem;
  InterpReport Report;
  ConstMemory Constants;
  RegisterStack Registers;
  llvm::DenseMap<const Function *, std::unique_ptr<Code>> Codes;
  /// What Host gave for each function called so far.
  llvm::DenseMap<const FunctionDecl *, const Function *> Bodies;
  /// Each call being run takes some of the machine's stack. Past
  /// StackRoom bytes from StackStart, the next call runs on a new stack,
  /// so that how deep calls can go is up to -fconstexpr-depth alone. At
  /// the start it is not known how much of the stack is free; a new one
  /// has NewStack bytes.
  uintptr_t StackStart;
  size_t StackRoom = size_t(256) << 10;
  static constexpr unsigned NewStack = 8u << 20;
  uint64_t Steps = 0;
};

} // namespace kern::kir

#endif
