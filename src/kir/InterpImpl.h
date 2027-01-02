// The constant interpreter (Interp.h), for the files it is made of:
//
//   Interp.cpp         the loop, calls, and the instructions that use memory
//   InterpCode         a function, made ready to run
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
#include "kir/InterpCode.h"
#include "kir/InterpReport.h"
#include "kir/Memory.h"

namespace kern::kir {

/// A function that a computation runs, and what this computation has found
/// out about it.
struct Body {
  const Code *C;
  /// By type index, when first asked for (Interp::shapeOf).
  std::vector<const Shape *> Shapes;
  /// By Code::Targets: what the call runs, when it first has; always null
  /// if that depends on the object.
  std::vector<Body *> Runs;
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
  /// N registers, with anything in them.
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
    Body *Of = nullptr;
    const Code *C = nullptr;
    Datum *Regs = nullptr;
    /// Where it goes on when the function it called returns, and where the
    /// result of that goes.
    const Step *Next = nullptr;
    Datum *Result = nullptr;
    /// The function the call names, of which Callee may be an overrider.
    const FunctionDecl *Called = nullptr;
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

    const Pointer &pointer(uint32_t R) const { return Regs[R].Ptr; }
    uint64_t bits(uint32_t R) const { return Regs[R].Bits; }
    QualType type(const Step &I) const { return F->getType(I.Ty); }
  };

  //===--- Running (Interp.cpp) -----------------------------------------===//

  Body &bodyOf(const Function &F);
  const Shape *shapeOf(Frame &Fr, uint32_t Type);
  /// Runs a function that nothing calls.
  bool runWhole(const Function &F, llvm::ArrayRef<Datum> Args, Datum &Result);
  /// Runs the innermost call until it, and not one it makes, returns.
  bool execute();
  /// Does I, a Do::Perform that ends no block.
  bool perform(Frame &Fr, const Step &I);
  /// The step control goes on at after I, a Do::Perform that ends a block;
  /// null after reporting why there is none.
  const Step *leaveBlock(Frame &Fr, const Step &I);
  /// Loc is that of the jump or the call.
  bool tooManySteps(llvm::SMLoc Loc);
  /// A step that uses variable V, which is in registers, cannot be done:
  /// reports it as for one in memory.
  bool failOfVariable(Frame &Fr, const Step &I, uint32_t V);

  //===--- Calls --------------------------------------------------------===//

  // A call makes a frame, which execute() goes on with: calls in the program
  // take none of the compiler's own stack.

  /// A new frame, for a call of Of; its arguments are yet to be set.
  Frame &push(Body &Of, Datum *Result);
  /// The frame has its arguments and is about to run.
  bool enter(Frame &Fr);
  /// The innermost call returns.
  bool leave();
  /// A Do::Call.
  bool callKnown(Frame &Fr, const Step &I);
  bool callFunction(Frame &Fr, const Step &I, const FunctionDecl *Callee,
                    llvm::ArrayRef<uint32_t> Operands, Body **Runs);
  bool callIndirect(Frame &Fr, const Step &I);
  /// Whether 'this' of a call to member function Callee is an object.
  bool checkThis(const FunctionDecl *Callee, llvm::ArrayRef<Datum> Args);
  /// The code of Callee, kept in Functions; null after reporting why it cannot
  /// run.
  const Function *functionOf(const FunctionDecl *Callee);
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
  bool string(const Frame &Fr, const Step &I, Datum &Out);
  bool slot(Frame &Fr, const Step &I, Datum &Out);
  bool zeroedSlot(Frame &Fr, const Step &I);
  /// An object begins in the storage of the result (SlotResult).
  bool resultSlot(Frame &Fr, const Step &I, Datum &Out);
  bool endSlot(Frame &Fr, const Step &I);
  bool load(const Pointer &P, QualType T, Format F, Datum &Out);
  bool store(const Pointer &P, QualType T, Format F, const Datum &V);
  bool atomicUpdate(Frame &Fr, const Step &I, Datum &Out);
  bool atomicCompareExchange(Frame &Fr, const Step &I, Datum &Out);
  bool zero(Frame &Fr, const Step &I);
  bool copy(Frame &Fr, const Step &I);
  bool bitCastInst(Frame &Fr, const Step &I);
  bool begin(Frame &Fr, const Step &I);
  bool finish(Pointer At, QualType T);
  bool activate(Frame &Fr, const Step &I);
  bool alive(Frame &Fr, const Step &I);
  bool withinLifetime(const Pointer &P, Datum &Out);
  bool allocate(Frame &Fr, const Step &I, Datum &Out);
  bool deallocate(Frame &Fr, const Step &I);

  //===--- Addresses ----------------------------------------------------===//

  bool field(Frame &Fr, const Step &I, Datum &Out);
  bool decay(Frame &Fr, const Step &I, Datum &Out);
  /// P moved by N elements.
  bool offset(const Pointer &P, int64_t N, Pointer &Out);
  bool pointerDifference(Frame &Fr, const Step &I, Datum &Out);

  //===--- Values (InterpCompute.cpp) -----------------------------------===//

  Operation operationOf(const Frame &Fr, const Step &I) const {
    return {I.Opcode, Fr.type(I), I.F, I.Other};
  }
  bool compute(const Operation &O, const Datum &L, const Datum &R, Datum &Out);
  bool computeFloat(const Operation &O, uint64_t L, uint64_t R, Datum &Out);
  bool convert(const Operation &O, const Datum &V, Datum &Out);
  bool comparePointers(Op O, const Pointer &L, const Pointer &R, Datum &Out);
  /// Whether == of L and R has an answer.
  bool canCompareEqual(const Pointer &L, const Pointer &R);
  /// Reports a shift that stops, or a division by zero.
  bool stops(const Operation &O, scalar::Stop Why, uint64_t R);
  bool lanes(Frame &Fr, const Step &I, Datum &Out);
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
  bool outer(Frame &Fr, const Step &I, Datum &Out);
  bool completeObject(const Pointer &P, Datum &Out);
  bool virtualBase(Frame &Fr, const Step &I, Datum &Out);
  bool virtualBaseAt(Frame &Fr, const Step &I, Datum &Out);
  bool vtt(Frame &Fr, const Step &I, Datum &Out);

  /// What std::allocate gave has to be given back before the end (C++20).
  bool leaks();

  InterpHost &Host;
  const InterpLimits &Limits;
  InterpFailure &Failure;
  Memory Mem;
  InterpReport Report;
  ConstMemory Constants;
  RegisterStack Registers;
  llvm::DenseMap<const Function *, std::unique_ptr<Body>> Bodies;
  /// What Host gave for each function called so far.
  llvm::DenseMap<const FunctionDecl *, const Function *> Functions;
  /// The calls being run are the first NumFrames; the others are kept for
  /// the next ones.
  std::vector<std::unique_ptr<Frame>> Frames;
  size_t NumFrames = 0;
  uint64_t NumSteps = 0;
};

} // namespace kern::kir

#endif
