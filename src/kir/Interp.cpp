// The constant interpreter: runs KIR while compiling (spec §10). This file
// has calls, blocks, and the instructions that use memory; InterpImpl.h says
// where the rest is.
#include "kir/Interp.h"
#include "ast/ASTContext.h"
#include "ast/Decl.h"
#include "kir/InterpImpl.h"
#include "llvm/Support/SaveAndRestore.h"

using namespace kern;
using namespace kern::kir;

InterpHost::~InterpHost() = default;

Interp::Interp(ASTContext &Ctx, InterpHost &Host, const InterpLimits &Limits,
               InterpFailure &Failure)
    : Host(Host), Limits(Limits), Failure(Failure),
      Report(Mem, Limits, Failure), Constants(Ctx, Host, Mem, Report),
      StackStart(llvm::getStackPointer()) {}

const ConstValue *kir::interpret(const Function &F, ASTContext &Ctx,
                                 InterpHost &Host, const InterpLimits &Limits,
                                 InterpFailure &Failure,
                                 const Function *Destroy) {
  return Interp(Ctx, Host, Limits, Failure).run(F, Destroy);
}

//===----------------------------------------------------------------------===//
// Running
//===----------------------------------------------------------------------===//

const ConstValue *Interp::run(const Function &F, const Function *Destroy) {
  QualType T = F.getResultType();
  llvm::SmallVector<Datum, 1> Args;
  // A class is built at an address passed first.
  if (T && T->isRecord()) {
    const Shape *S = Mem.Types.of(T);
    if (!Report.checkSize(S))
      return nullptr;
    Args.push_back(Datum(Pointer::to(
        Mem.allocate(Allocation::Result, S, {"the result"}, {}))));
  }
  Datum Result;
  if (!runWhole(F, Args, Result) || leaks())
    return nullptr;
  Report.Loc = llvm::SMLoc();
  const ConstValue *Value = Args.empty()
                                ? Constants.save(Result, T)
                                : Constants.save(Mem.locate(Args[0].Ptr));
  if (!Value || !Destroy)
    return Value;
  // A constant is destroyed while compiling, as C++ requires ("constant
  // destruction"); the program never destroys it.
  Failure.Destroying = true;
  return runWhole(*Destroy, Args, Result) && !leaks() ? Value : nullptr;
}

bool Interp::leaks() {
  if (!Mem.getNumHeap())
    return false;
  for (uint32_t Id = 1; Id != Mem.size(); ++Id) {
    const Allocation &A = Mem[Id];
    if (A.Kind != Allocation::Heap || !A.Alive)
      continue;
    Report.Loc = llvm::SMLoc();
    Report.fail("allocates memory and does not free it");
    Report.noteAt(A.Loc, "the memory is allocated here");
    return true;
  }
  return false;
}

Datum *RegisterStack::push(size_t N) {
  while (Current != Chunks.size() &&
         Chunks[Current].Size - Chunks[Current].Used < N)
    ++Current;
  if (Current == Chunks.size()) {
    size_t Size = std::max(N, Chunks.empty()
                                  ? FirstSize
                                  : std::min(Chunks.back().Size * 2, MostSize));
    Chunks.push_back({Arena.Allocate<Datum>(Size), Size});
  }
  Chunk &C = Chunks[Current];
  Datum *First = C.Registers + C.Used;
  C.Used += N;
  std::memset(static_cast<void *>(First), 0, N * sizeof(Datum));
  return First;
}

void RegisterStack::pop(size_t N) {
  Chunks[Current].Used -= N;
  while (Current && !Chunks[Current].Used)
    --Current;
}

Code &Interp::codeOf(const Function &F) {
  std::unique_ptr<Code> &C = Codes[&F];
  if (C)
    return *C;
  C = std::make_unique<Code>();
  C->F = &F;
  C->Formats.reserve(F.getNumTypes());
  for (size_t I = 0; I != F.getNumTypes(); ++I)
    C->Formats.push_back(I ? Format::of(F.getType(I))
                           : Format{Format::Address, 64, false});
  C->Shapes.resize(F.getNumTypes());
  for (uint32_t Id = 1; Id < F.getNumInsts(); ++Id)
    if (const Inst &I = F.getInst({Id});
        I.Opcode == Op::Slot && (I.Flags & SlotZeroed))
      C->ZeroedSlots.push_back(Id);
  return *C;
}

const Shape *Interp::shapeOf(Frame &Fr, uint32_t Type) {
  const Shape *&S = Fr.C->Shapes[Type];
  if (!S)
    S = Mem.Types.of(Fr.F->getType(Type));
  return S;
}

bool Interp::runWhole(const Function &F, llvm::ArrayRef<Datum> Args,
                      Datum &Result) {
  Frame Fr;
  Fr.F = &F;
  Fr.Args = Args;
  Report.Stack.push_back(&Fr);
  bool Ok = execute(Fr, Result);
  Report.Stack.pop_back();
  return Ok;
}

bool Interp::execute(Frame &Fr, Datum &Result) {
  const Function &F = *Fr.F;
  Fr.C = &codeOf(F);
  Fr.Regs = Registers.push(F.getNumInsts());
  // Storage that holds zero from the start of the call exists before
  // control gets to its Slot (a flag that says whether a temporary was
  // made is read where the temporary may not have been).
  bool Ok = true;
  for (uint32_t Id : Fr.C->ZeroedSlots)
    Ok = Ok && zeroedSlot(Fr, Id, F.getInst({Id}), Fr.Regs[Id]);
  Block Cur{0}, Prev;
  while (Ok && Cur) {
    size_t K;
    Ok = enterBlock(Fr, Cur, Prev, K);
    llvm::ArrayRef<uint32_t> Insts = F.getBlock(Cur).Insts;
    for (; Ok && K + 1 < Insts.size(); ++K) {
      Report.Loc = F.getLoc({Insts[K]});
      Ok = perform(Fr, Insts[K], F.getInst({Insts[K]}));
    }
    if (!Ok)
      break;
    Report.Loc = F.getLoc({Insts.back()});
    Prev = Cur;
    Cur = leaveBlock(Fr, F.getInst({Insts.back()}), Result, Ok);
  }
  Registers.pop(F.getNumInsts());
  return Ok;
}

// The phis of the block take their values all at once, from the edge that
// was taken. First is the instruction after them.
bool Interp::enterBlock(Frame &Fr, Block B, Block From, size_t &First) {
  First = 0;
  if (++Steps > Limits.Steps)
    return Report.fail("takes more than " + llvm::Twine(Limits.Steps) +
                       " steps; -fconstexpr-steps=N raises the limit");
  const Function &F = *Fr.F;
  llvm::ArrayRef<uint32_t> Insts = F.getBlock(B).Insts;
  llvm::SmallVector<Datum, 4> Values;
  for (; F.getInst({Insts[First]}).Opcode == Op::Phi; ++First) {
    const Inst &I = F.getInst({Insts[First]});
    llvm::ArrayRef<uint32_t> Edges = F.getOperands(I.A, 2 * I.B);
    size_t E = 0;
    while (E != Edges.size() && Edges[E + 1] != From.Id)
      E += 2;
    if (E == Edges.size())
      return Report.fail("reaches a phi from a block it does not name (a bug "
                         "in the compiler)");
    Values.push_back(Fr.Regs[Edges[E]]);
  }
  for (size_t K = 0; K != First; ++K)
    Fr.Regs[Insts[K]] = Values[K];
  return true;
}

Block Interp::leaveBlock(Frame &Fr, const Inst &I, Datum &Result, bool &Ok) {
  switch (I.Opcode) {
  case Op::Jump:
    return {I.A};
  case Op::Branch:
    return Fr.bits(I.A) ? Block{I.B} : Block{I.C};
  case Op::Switch: {
    llvm::ArrayRef<uint32_t> Ops = Fr.F->getOperands(I.B, 1 + 2 * I.C);
    for (size_t K = 1; K != Ops.size(); K += 2)
      if (Fr.bits(I.A) == scalar::wrap(Fr.F->getInt(Ops[K]), Fr.format(I)))
        return {Ops[K + 1]};
    return {Ops[0]};
  }
  case Op::Return:
    if (I.Flags == ReturnValue)
      Result = Fr.Regs[I.A];
    return {};
  case Op::Trap:
    Ok = Report.fail("finds no value for this 'try'");
    return {};
  default:
    Ok = Report.fail("gets to code that control never gets to (a bug in the "
                     "compiler)");
    return {};
  }
}

bool Interp::perform(Frame &Fr, uint32_t Id, const Inst &I) {
  Datum &Out = Fr.Regs[Id];
  const Function &F = *Fr.F;
  switch (I.Opcode) {
  //===--- Values -------------------------------------------------------===//
  case Op::Param:
    Out = Fr.Args[I.A];
    return true;
  case Op::ConstInt:
    Out = Datum(scalar::wrap(F.getInt(I.A), Fr.format(I)));
    return true;
  case Op::ConstFloat:
    Out = Datum(scalar::fromFloat(parseFloatDigits(
        scalar::semanticsOf(Fr.format(I)), F.getString(I.A))));
    return true;
  case Op::ConstNull:
    Out = Datum();
    return true;
  case Op::Consteval:
    // The interpreter is what runs code while compiling.
    Out = Datum(uint64_t(1));
    return true;
  case Op::String:
    return string(Fr, I, Out);
  case Op::Global:
  case Op::LocalConst:
    return give(I.Flags == GlobalTemporary
                    ? Constants.temporary(F.getGlobal(I.A))
                    : Constants.variable(F.getGlobal(I.A)),
                Out);
  case Op::Unknown:
    return give(Constants.unknown(F.getUnknown(I.A)), Out);
  case Op::Static:
    return give(Constants.staticLocal(F.getStatic(I.A)), Out);
  case Op::Function:
    Out = Datum(Pointer::toFunction(F.getCallee(I.A)));
    return true;
  case Op::ConstObject: {
    const StaticLocalRef &C = F.getConstant(I.A);
    return give(Constants.object(C.Init, C.Object.withoutConst(), C.Var), Out);
  }

  //===--- Memory -------------------------------------------------------===//
  case Op::Slot:
    return slot(Fr, I, Out);
  case Op::End:
    return endSlot(Fr, I);
  case Op::Load:
  case Op::AtomicLoad:
    return load(Fr.pointer(I.A), Fr.type(I), Fr.format(I), Out);
  case Op::Store:
  case Op::AtomicStore:
    return store(Fr.pointer(I.B), Fr.type(I), Fr.format(I), Fr.Regs[I.A]);
  // Nothing else runs while compiling, so these are what they are made of.
  case Op::AtomicFence:
    return true;
  case Op::AtomicUpdate:
    return atomicUpdate(Fr, I, Out);
  case Op::AtomicCompareExchange:
    return atomicCompareExchange(Fr, I, Out);
  case Op::CpuCounter:
    return Report.fail(
        "reads the processor's counter, which only the program can");
  case Op::Zero:
    return zero(Fr, I);
  case Op::Copy:
    return copy(Fr, I);
  case Op::BitCast:
    return bitCastInst(Fr, I);
  case Op::Begin:
    return begin(Fr, I);
  case Op::Finish:
    return finish(Fr.pointer(I.A), Fr.type(I));
  case Op::Activate:
    return activate(Fr, I);
  case Op::Alive:
    return alive(Fr, I);
  case Op::IsWithinLifetime:
    return withinLifetime(Fr.pointer(I.A), Out);
  case Op::Allocate:
    return allocate(Fr, I, Out);
  case Op::Deallocate:
    return deallocate(Fr, I);
  case Op::StaticBegin:
  case Op::StaticDone:
  case Op::AtExit:
    return Report.fail("initializes a static local variable, which would "
                       "outlive the computation");

  //===--- Addresses ----------------------------------------------------===//
  case Op::Field:
    return field(Fr, I, Out);
  case Op::Decay:
    return decay(Fr, I, Out);
  case Op::Offset:
    return offset(Fr.pointer(I.A), int64_t(Fr.bits(I.B)), Out.Ptr);
  case Op::PtrDiff:
    return pointerDifference(Fr, I, Out);
  case Op::Reinterpret:
    return Report.fail("converts a pointer with 'reinterpret_cast', which "
                       "code that runs while compiling cannot do: the object "
                       "it points to would be used as one of another type");
  case Op::Outer:
    return outer(Fr, I, Out);
  case Op::CompleteObject:
    return completeObject(Fr.pointer(I.A), Out);
  case Op::VBase:
    return virtualBase(Fr, I, Out);
  case Op::VBaseAt:
    return virtualBaseAt(Fr, I, Out);
  case Op::VTT:
    return vtt(Fr, I, Out);
  case Op::SetVPtr:
  case Op::SetVPtrVTT:
    return setDynamic(Fr.pointer(I.A), Fr.type(I)->getRecordDecl());

  //===--- Calls --------------------------------------------------------===//
  case Op::Call:
    return callInst(Fr, I, F.getCallee(I.A), F.getOperands(I.B, I.C), Out);
  case Op::CallIndirect:
    return callIndirect(Fr, I, Out);

  //===--- Computation --------------------------------------------------===//
  case Op::Lanes:
    return lanes(Fr, I, Out);
  case Op::Convert:
  case Op::PopCount:
  case Op::CountLeadingZeros:
  case Op::CountTrailingZeros:
    // B is the type of A.
    return compute(operationOf(Fr, I), Fr.Regs[I.A], Datum(), Out);
  default:
    return compute(operationOf(Fr, I), Fr.Regs[I.A], Fr.Regs[I.B], Out);
  }
}

//===----------------------------------------------------------------------===//
// Calls
//===----------------------------------------------------------------------===//

bool Interp::call(const FunctionDecl *Callee, const Function *F,
                  llvm::ArrayRef<Datum> Args, Datum &Result) {
  if (Report.Stack.size() > Limits.Depth)
    return Report.fail("calls functions more than " +
                       llvm::Twine(Limits.Depth) +
                       " deep; -fconstexpr-depth=N raises the limit");
  uintptr_t SP = llvm::getStackPointer();
  if ((SP < StackStart ? StackStart - SP : SP - StackStart) > StackRoom) {
    llvm::SaveAndRestore<uintptr_t> Start(StackStart);
    llvm::SaveAndRestore<size_t> Room(StackRoom, NewStack - (1u << 20));
    bool Ok = false;
    llvm::runOnNewStack(NewStack, [&] {
      StackStart = llvm::getStackPointer();
      Ok = call(Callee, F, Args, Result);
    });
    return Ok;
  }
  Frame Fr;
  Fr.F = F;
  Fr.Args = Args;
  Fr.CallLoc = Report.Loc;
  Fr.Callee = Callee;
  Report.Stack.push_back(&Fr);
  bool Ok = execute(Fr, Result);
  Report.Stack.pop_back();
  // The local variables of the function end with it.
  for (uint32_t Id : Fr.Slots)
    Mem.kill(Id);
  if (Fr.ResultWas) {
    Allocation &A = Mem[Fr.ResultWas->Alloc];
    A.Name = Fr.ResultWas->Name;
    A.Loc = Fr.ResultWas->Loc;
    A.Const = Fr.ResultWas->Const;
  }
  return Ok;
}

bool Interp::checkThis(const FunctionDecl *Callee,
                       llvm::ArrayRef<Datum> Args) {
  // A member function needs its object (a constructor makes it).
  if (!Callee->isMethod() || Callee->isConstructor())
    return true;
  const Pointer &This = Args[Convention::of(Callee).thisIndex()].Ptr;
  if (This.isNull())
    return Report.fail("calls '" + nameOf(Callee) +
                       "' through a null pointer");
  Place L;
  if (Mem.access(This, Access::Use, L))
    return true;
  return Report.fail(Mem.fault(),
                     Callee->isDestructor()
                         ? std::string("destroys")
                         : "calls '" + nameOf(Callee) + "' on");
}

bool Interp::readText(Pointer P, std::optional<uint64_t> Length,
                      std::string &Out) {
  // More than a message would hold: the rest is left out.
  constexpr size_t Most = 1000;
  for (uint64_t N = 0; !Length || N != *Length; ++N) {
    Place L;
    if (!reach(P, Access::Read, "reads", L))
      return false;
    if (!L.S->Fmt.isInt() || !L.state().isSet())
      return Report.fail("reads " + Report.describe(P) +
                         ", which is not a character");
    char Ch = static_cast<char>(L.value().Bits);
    if (!Length && Ch == 0)
      break;
    if (Out.size() == Most) {
      Out += "...";
      break;
    }
    Out += Ch;
    if (!offset(P, 1, P))
      return false;
  }
  return true;
}

bool Interp::libraryStop(const FunctionDecl *Callee,
                         llvm::ArrayRef<Datum> Args) {
  const ModuleDecl *M = Callee->getModule();
  if (!M || M->getNamespace() != "std" || Callee->getParent())
    return true;
  bool Assert = Callee->getName() == "fail_assert";
  bool Panic = Assert || Callee->getName() == "panic";
  if (!Panic && Callee->getName() != "fail")
    return true;
  // The text, and for std::fail how long it is.
  llvm::ArrayRef<ParamDecl *> Params = Callee->getParams();
  if (Params.empty() || !Params[0]->getType()->isPointer() ||
      (!Panic && (Params.size() < 2 || !Params[1]->getType()->isInteger())))
    return true;
  std::optional<uint64_t> Length;
  if (!Panic)
    Length = Args[1].Bits;
  std::string Text;
  if (Args[0].Ptr.isNull())
    Text = "(null)";
  else if (!readText(Args[0].Ptr, Length, Text))
    return false;
  // "panics: the queue is full", "stops the program: std::vector: index 5
  // is out of range, the size is 3".
  Report.LibraryStopping = true;
  return Report.fail((Assert  ? "fails the assertion: "
                      : Panic ? "panics: "
                              : "stops the program: ") +
                     llvm::StringRef(Text).rtrim("\n"));
}

/// Whether F may run while compiling: written constexpr, or one the
/// compiler writes, or a lambda's (C++: implicitly constexpr).
static bool mayRun(const FunctionDecl *F) {
  return F->isConstexpr() || F->getCanonical()->isConstexpr() ||
         F->isImplicit() || F->isDefaulted() || F->isSynthesized() ||
         F->isInClosure() || F->isClosureConversion();
}

const Function *Interp::bodyOf(const FunctionDecl *Callee) {
  InterpHost::Missing Why = InterpHost::Missing::NoBody;
  if (!mayRun(Callee)) {
    Report.fail("calls '" + nameOf(Callee) + "', which is not constexpr");
  } else if (const Function *F = Host.getFunction(Callee, Why)) {
    return Bodies[Callee] = F;
  } else {
    switch (Why) {
    case InterpHost::Missing::NoBody:
      Report.fail("calls '" + nameOf(Callee) +
                  "', which is declared but never defined");
      break;
    case InterpHost::Missing::Errors:
      // Its body has errors, or uses something that has: reported there.
      Report.failOfErrors();
      return nullptr;
    case InterpHost::Missing::BeingChecked:
      Report.fail("calls '" + nameOf(Callee) + "' from inside its own body, "
                  "which is not compiled until it has been checked");
      break;
    }
  }
  Report.noteAt(Callee->getNameLoc(),
                "'" + nameOf(Callee) + "' is declared here");
  return nullptr;
}

bool Interp::callInst(Frame &Fr, const Inst &I, const FunctionDecl *Callee,
                      llvm::ArrayRef<uint32_t> Operands, Datum &Out) {
  llvm::SmallVector<Datum, 8> Args;
  for (uint32_t Id : Operands)
    Args.push_back(Fr.Regs[Id]);
  const FunctionDecl *Called = Callee;
  if (!checkThis(Callee, Args))
    return false;
  if (I.Opcode == Op::Call && I.Flags == CallVirtual) {
    // Virtual: the function of the class the object is.
    Pointer &This = Args[Convention::of(Callee).thisIndex()].Ptr;
    // C++ [expr.const]: the class of an object the computation did not
    // make is not known, whatever its type says.
    if (const Allocation &A = Mem[This.Alloc]; A.isOpaque()) {
      Report.fail("calls virtual function '" + nameOf(Callee) + "' on " +
                  Report.describe(This) + ", and which class that object is "
                  "is not known while compiling");
      Report.noteDeclared(A);
      return false;
    }
    if (!dispatch(Callee, This))
      return false;
  }
  // One that has run before is none that stops the program.
  const Function *F = Bodies.lookup(Callee);
  if (!F && (!libraryStop(Callee, Args) || !(F = bodyOf(Callee))))
    return false;
  if (I.Opcode == Op::Call && I.Flags == CallBaseVariant) {
    F = F->getBaseVariant();
    if (!F)
      return Report.fail("calls the version for a base of '" +
                         nameOf(Callee) + "', which does not exist");
  }
  return call(Callee, F, Args, Out) &&
         (Callee == Called ||
          adjustCovariant(Callee->getReturnType(), Called->getReturnType(),
                          Out));
}

bool Interp::callIndirect(Frame &Fr, const Inst &I, Datum &Out) {
  llvm::ArrayRef<uint32_t> Ops = Fr.F->getOperands(I.B, I.C);
  const Pointer &P = Fr.pointer(Ops[0]);
  if (const FunctionDecl *Callee = P.getFunction())
    return callInst(Fr, I, Callee, Ops.drop_front(), Out);
  return Report.fail(P.isNull() ? "calls a null function pointer"
                                : "calls a pointer that does not point to a "
                                  "function");
}

//===----------------------------------------------------------------------===//
// Storage
//===----------------------------------------------------------------------===//

bool Interp::string(const Frame &Fr, const Inst &I, Datum &Out) {
  uint32_t Id = Constants.string(Fr.F->getString(I.A));
  Out = Datum(*Mem.part(Pointer::to(Id), 0));
  return true;
}

bool Interp::slot(Frame &Fr, const Inst &I, Datum &Out) {
  if (I.Flags & SlotResult)
    return resultSlot(Fr, I, Out);
  if (I.Flags & SlotZeroed) {
    // Made when the frame started (execute); zero again.
    Place L = Mem.locate(Out.Ptr);
    Mem.begin(L);
    Mem.zero(L);
    return true;
  }
  const Shape *S = shapeOf(Fr, I.Ty);
  if (!Report.checkSize(S))
    return false;
  llvm::StringRef Name = Fr.F->getString(I.A);
  bool Temp = I.Flags & SlotTemporary;
  uint32_t Made = Mem.allocate(
      Temp ? Allocation::Temporary : Allocation::Local, S,
      Temp || Name.empty() ? ObjectName{"a temporary object"}
                           : ObjectName{Name, ObjectName::Quoted},
      Report.Loc);
  Mem[Made].Const = I.Flags & SlotConst;
  // Reached again, in a loop: the object from before is over (if an End has
  // not said so already).
  if (!Out.Ptr.isNull()) {
    Mem.kill(Out.Ptr.Alloc);
    *llvm::find(Fr.Slots, Out.Ptr.Alloc) = Made;
  } else {
    Fr.Slots.push_back(Made);
  }
  Out = Datum(Pointer::to(Made));
  return true;
}

bool Interp::zeroedSlot(Frame &Fr, uint32_t Id, const Inst &I, Datum &Out) {
  const Shape *S = shapeOf(Fr, I.Ty);
  if (!Report.checkSize(S))
    return false;
  uint32_t Made = Mem.allocate(Allocation::Local, S,
                               {Fr.F->getString(I.A), ObjectName::Quoted},
                               Fr.F->getLoc({Id}));
  Mem.zero({&Mem[Made], S});
  Fr.Slots.push_back(Made);
  Out = Datum(Pointer::to(Made));
  return true;
}

bool Interp::resultSlot(Frame &Fr, const Inst &I, Datum &Out) {
  const Pointer At = Fr.Args[Convention::resultIndex()].Ptr;
  Out = Datum(At);
  Place L;
  if (!reach(At, Access::Create, "creates an object in", L))
    return false;
  Mem.begin(L);
  // A part of a bigger object goes by the name of that.
  if (At.Depth)
    return true;
  Allocation &A = *L.A;
  if (!Fr.ResultWas)
    Fr.ResultWas = {At.Alloc, A.Name, A.Loc, A.Const};
  llvm::StringRef Name = Fr.F->getString(I.A);
  A.Name = Name.empty() ? Fr.ResultWas->Name
                        : ObjectName{Name, ObjectName::Quoted};
  A.Loc = Name.empty() ? Fr.ResultWas->Loc : Report.Loc;
  A.Const = I.Flags & SlotConst;
  return true;
}

bool Interp::endSlot(Frame &Fr, const Inst &I) {
  const Pointer &P = Fr.pointer(I.A);
  if (const Inst &Slot = Fr.F->getInst({I.A}); Slot.Flags & SlotResult)
    return finish(P, Fr.type(Slot));
  if (!P.isNull() && Mem[P.Alloc].Alive)
    Mem.kill(P.Alloc);
  return true;
}

bool Interp::allocate(Frame &Fr, const Inst &I, Datum &Out) {
  uint64_t N = Fr.bits(I.A);
  if (N > Memory::MaxCells)
    return Report.fail("allocates " + llvm::Twine(N) +
                       " objects; the compiler allows at most " +
                       llvm::Twine(Memory::MaxCells) + " in one allocation");
  const Shape *S = Mem.Types.array(Fr.type(I), N);
  if (!Report.checkSize(S))
    return false;
  uint32_t Id = Mem.allocate(Allocation::Heap, S,
                             {"memory from 'std::allocate'"}, Report.Loc);
  // The elements begin at std::construct_at.
  Mem.leaveEmpty(Mem[Id]);
  Out = Datum(*Mem.part(Pointer::to(Id), 0));
  return true;
}

bool Interp::deallocate(Frame &Fr, const Inst &I) {
  const Pointer &P = Fr.pointer(I.A);
  if (P.isNull())
    return true;
  if (!P.isObject() || Mem[P.Alloc].Kind != Allocation::Heap || P.Depth != 1 ||
      Mem.elementOf(P).Index != 0)
    return Report.fail(
        "frees " + Report.describe(P) +
        ", which is not the start of memory from 'std::allocate'");
  const Allocation &A = Mem[P.Alloc];
  if (!A.Alive)
    return Report.fail("frees memory that was freed before");
  // C++ requires the count std::allocate was given ([allocator.members]).
  uint64_t N = Fr.bits(I.B);
  if (N != A.S->Count) {
    Report.fail("frees memory for " + llvm::Twine(N) + " object" +
                (N == 1 ? "" : "s") + ", but it was allocated for " +
                llvm::Twine(A.S->Count));
    Report.noteOrigin(A);
    return false;
  }
  Mem.kill(P.Alloc);
  return true;
}

//===----------------------------------------------------------------------===//
// Reading and writing
//===----------------------------------------------------------------------===//

/// Whether what is stored as one can be used as the other: a pointer as a
/// pointer, a number as a number of that size.
static bool isSameKind(Format A, Format B) {
  return A.K == B.K && A.Width == B.Width;
}

bool Interp::load(const Pointer &P, QualType T, Format F, Datum &Out) {
  Place L;
  if (!reach(P, Access::Read, "reads", L))
    return false;
  if (!isSameKind(L.S->Fmt, F))
    return Report.failOfType(P, T);
  if (!L.state().isSet())
    return Report.fail("reads " + Report.describe(P) +
                       ", which has no value yet");
  Out = L.value();
  return true;
}

bool Interp::store(const Pointer &P, QualType T, Format F, const Datum &V) {
  Place L;
  if (!reach(P, Access::Write, "writes", L))
    return false;
  if (!isSameKind(L.S->Fmt, F))
    return Report.failOfType(P, T);
  L.value() = V;
  L.state() = CellState::set();
  return true;
}

bool Interp::atomicUpdate(Frame &Fr, const Inst &I, Datum &Out) {
  const Pointer &P = Fr.pointer(I.B);
  QualType T = Fr.type(I);
  Format F = Fr.format(I);
  if (!load(P, T, F, Out))
    return false;
  Datum New = Fr.Regs[I.A];
  uint64_t Was = Out.Bits, By = New.Bits;
  switch (kir::updateOf(I.Flags)) {
  case AtomicUpdate::Exchange: break;
  case AtomicUpdate::Add: New = Datum(scalar::add(Was, By, F)); break;
  case AtomicUpdate::Sub: New = Datum(scalar::subtract(Was, By, F)); break;
  case AtomicUpdate::And: New = Datum(Was & By); break;
  case AtomicUpdate::Or: New = Datum(Was | By); break;
  case AtomicUpdate::Xor: New = Datum(Was ^ By); break;
  }
  return store(P, T, F, New);
}

bool Interp::atomicCompareExchange(Frame &Fr, const Inst &I, Datum &Out) {
  QualType T = Fr.type(I);
  Format F = Fr.format(I);
  Datum Was, Expected;
  if (!load(Fr.pointer(I.A), T, F, Was) ||
      !load(Fr.pointer(I.B), T, F, Expected))
    return false;
  bool Same = F.isAddress() ? Was.Ptr == Expected.Ptr
                            : Was.Bits == Expected.Bits;
  Out = Datum(uint64_t(Same));
  return (!Same || store(Fr.pointer(I.A), T, F, Fr.Regs[I.C])) &&
         store(Fr.pointer(I.B), T, F, Was);
}

bool Interp::zero(Frame &Fr, const Inst &I) {
  Pointer P = Fr.pointer(I.A);
  for (uint64_t Left = Fr.F->getInt(I.B); Left; --Left) {
    Place L;
    if (!reach(P, Access::Write, "writes", L))
      return false;
    Mem.zero(L);
    if (Left != 1 && !offset(P, 1, P))
      return false;
  }
  return true;
}

/// Whether an object of type T has no value in it: a class without members,
/// or whose members and bases are all such. A union has the one that says
/// which member it holds.
static bool holdsNothing(const Shape &S) {
  if (S.isArray())
    return !S.Count || holdsNothing(*S.Elem);
  return S.K == Shape::Record && llvm::all_of(S.Parts, [](Shape::Part P) {
           return holdsNothing(*P.S);
         });
}

bool Interp::copy(Frame &Fr, const Inst &I) {
  const Pointer &To = Fr.pointer(I.A), &From = Fr.pointer(I.B);
  if (To == From)
    return true;
  // Copying an object with nothing in it reads nothing, so it can be one
  // of the program, whose value is not known.
  bool Nothing = holdsNothing(*shapeOf(Fr, I.Ty));
  Place Dest, Src;
  if (!reach(From, Nothing ? Access::Use : Access::Read, "reads", Src) ||
      !reach(To, Access::Write, "writes", Dest))
    return false;
  // Another class is there if a pointer went through void*.
  const Shape *S = shapeOf(Fr, I.Ty);
  if (Src.S->R != S->R || Dest.S->R != S->R)
    return Report.failOfType(Src.S->R != S->R ? From : To, S->Ty);
  if (!Nothing)
    Mem.copy(Dest, Src);
  return true;
}

bool Interp::bitCastInst(Frame &Fr, const Inst &I) {
  QualType To = Fr.type(I), From = Fr.F->getType(I.C);
  Place Src, Dest;
  if (!canBitCast(To, From, Report) ||
      !reach(Fr.pointer(I.B), Access::Read, "reads", Src) ||
      !reach(Fr.pointer(I.A), Access::Write, "writes", Dest))
    return false;
  Mem.begin(Dest);
  return bitCast(Dest, To, Src, From, Report);
}

//===----------------------------------------------------------------------===//
// Lifetimes
//===----------------------------------------------------------------------===//

bool Interp::begin(Frame &Fr, const Inst &I) {
  const Pointer &At = Fr.pointer(I.A);
  QualType T = Fr.type(I);
  Place L;
  if (!reach(At, Access::Create, "creates an object in", L))
    return false;
  // T is what KIR has for the type: of an enum, its integers.
  auto Plain = [](QualType T) { return getRepresentation(T).withoutConst(); };
  if (L.S->isArray() || Plain(L.S->Ty) != Plain(T))
    return Report.fail("creates " + toString(T) + " in " +
                       Report.describe(At) + ", which is storage for " +
                       toString(L.S->Ty));
  // In the storage of a const variable, a new object is undefined (C++
  // [basic.life]/10): the program may keep using the value it had. Not
  // in a const member, which a new object of the class around replaces.
  if (!At.Depth && L.A->Const) {
    Report.fail("creates an object in the storage of " + L.A->Name.str() +
                ", which is const: the program may go on using its old value");
    Report.noteOrigin(*L.A);
    return false;
  }
  // Whatever was there ends without its destructor, as C++ allows.
  Mem.begin(L);
  return true;
}

bool Interp::finish(Pointer At, QualType T) {
  if (T->isRecord() && T->getRecordDecl()->isPolymorphic() && !outermost(At))
    return false;
  Place L;
  if (!reach(At, Access::Examine, "destroys", L))
    return false;
  Mem.end(L);
  return true;
}

bool Interp::activate(Frame &Fr, const Inst &I) {
  Place L;
  if (!reach(Fr.pointer(I.A), Access::Write, "assigns to a member of", L))
    return false;
  if (!L.S->isUnion())
    return Report.fail("makes a member of something that is not a union "
                       "active (a bug in the compiler)");
  if (Memory::getActive(L) != int(I.B))
    Mem.activate(L, I.B);
  return true;
}

bool Interp::alive(Frame &Fr, const Inst &I) {
  const Pointer &P = Fr.pointer(I.A);
  Place L;
  if (P.isNull() || Mem.access(P, Access::Use, L))
    return true;
  // A cast from void* to storage where nothing has been made yet.
  if ((I.Flags & AliveOrNotMade) && Mem.fault().Why != Fault::Ended &&
      Mem.fault().Why != Fault::Gone && P.isObject())
    return true;
  return Report.fail(Mem.fault(), "static_casts a pointer to");
}

bool Interp::withinLifetime(const Pointer &P, Datum &Out) {
  const std::string Asks = "asks 'std::is_within_lifetime' about ";
  Place L;
  bool Within = Mem.access(P, Access::Examine, L);
  Out = Datum(uint64_t(Within));
  if (Within)
    return true;
  switch (Mem.fault().Why) {
  case Fault::Gone:
  case Fault::Ended:
  case Fault::NotCreated:
  // A member of a union is within its lifetime when it is the one the
  // union holds.
  case Fault::Inactive:
    return true;
  case Fault::Function:
    return Report.fail(Asks + "a function");
  case Fault::Null:
    return Report.fail(Asks + "a null pointer");
  case Fault::PastArray:
    return Report.fail(Asks + "the address past the end of an array");
  case Fault::PastObject:
    return Report.fail(Asks + "the address past the end of an object");
  default:
    // What a constant cannot use at all is an error, as for any use.
    return Report.fail(Mem.fault(), "asks about");
  }
}

//===----------------------------------------------------------------------===//
// Addresses
//===----------------------------------------------------------------------===//

// Only the address: whether the member can be read or written is up to what
// is done with it (a member of a union is named before it is written to and
// made active).
bool Interp::field(Frame &Fr, const Inst &I, Datum &Out) {
  const Pointer &P = Fr.pointer(I.A);
  if (P.isNull() && (I.Flags & BaseKeepsNull)) {
    Out = Datum();
    return true;
  }
  if (P.isNull())
    return Report.fail("uses a member through a null pointer");
  Place L = Mem.locate(P);
  // Another class is there if the pointer went through void*.
  if (L.S->R != Fr.type(I)->getRecordDecl())
    return Report.failOfType(P, Fr.type(I));
  Out = Datum(Pointer{P.Alloc, uint16_t(P.Depth + 1), P.End,
                      P.Cell + L.S->Parts[I.B].At});
  return true;
}

bool Interp::decay(Frame &Fr, const Inst &I, Datum &Out) {
  const Pointer &P = Fr.pointer(I.A);
  if (P.isNull())
    return Report.fail("uses an array through a null pointer");
  std::optional<Pointer> First = Mem.part(P, 0);
  if (!First)
    return Report.failOfType(P, Fr.type(I));
  Out = Datum(*First);
  return true;
}

bool Interp::offset(const Pointer &P, int64_t N, Pointer &Out) {
  if (N == 0) {
    Out = P;
    return true;
  }
  if (!P.isObject())
    return Report.fail("moves a null pointer");
  if (!Mem[P.Alloc].Alive)
    return Report.fail("moves a pointer to " + Mem[P.Alloc].Name.str() +
                       " after its lifetime ended");
  // An object that is not in an array counts as an array of one.
  Element E = Mem.elementOf(P);
  if (N < 0 ? 0 - uint64_t(N) > E.Index : uint64_t(N) > E.Count - E.Index) {
    if (!E.InArray)
      return Report.fail("moves a pointer to an object that is not in an "
                         "array by " + llvm::Twine(N));
    return Report.fail("moves a pointer to element " + llvm::Twine(E.Index) +
                       " of an array of " + llvm::Twine(E.Count) + " by " +
                       llvm::Twine(N) + ", out of the array");
  }
  Out = Memory::moved(P, E, E.Index + uint64_t(N));
  return true;
}

bool Interp::pointerDifference(Frame &Fr, const Inst &I, Datum &Out) {
  const Pointer &A = Fr.pointer(I.A), &B = Fr.pointer(I.B);
  if (A.isNull() && B.isNull()) {
    Out = Datum(uint64_t(0));
    return true;
  }
  if (A.isObject() && A.Alloc == B.Alloc && A.Depth == B.Depth) {
    Element L = Mem.elementOf(A), R = Mem.elementOf(B);
    if (L.First == R.First && L.InArray == R.InArray) {
      Out = Datum(L.Index - R.Index);
      return true;
    }
  }
  return Report.fail("subtracts pointers to different objects");
}
