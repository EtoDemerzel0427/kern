#include "codegen/CodeGen.h"
#include "codegen/DebugInfo.h"

#include "ast/Decl.h"
#include "ast/Mangle.h"
#include "ast/RecordLayout.h"
#include "ast/Subobjects.h"
#include "ast/Type.h"
#include "kir/KIR.h"
#include "llvm/ADT/APFloat.h"
#include "llvm/ADT/DenseMap.h"
#include "llvm/Analysis/VectorUtils.h"
#include "llvm/IR/IRBuilder.h"
#include "llvm/IR/InlineAsm.h"
#include "llvm/IR/Intrinsics.h"
#include "llvm/IR/LLVMContext.h"
#include "llvm/IR/MDBuilder.h"
#include "llvm/IR/Module.h"
#include "llvm/IR/Verifier.h"
#include "llvm/IR/IntrinsicsAArch64.h"
#include "llvm/IR/IntrinsicsX86.h"
#include "llvm/MC/MCSubtargetInfo.h"
#include "llvm/Support/ErrorHandling.h"
#include "llvm/Target/TargetMachine.h"

using namespace kern;
using kir::Op;

namespace {

class CodeGen {
public:
  CodeGen(llvm::LLVMContext &Context, llvm::StringRef ModuleName,
          const llvm::SourceMgr &SM, const llvm::TargetMachine &TM,
          const CodeGenOptions &Opts)
      : Context(Context),
        M(std::make_unique<llvm::Module>(ModuleName, Context)), SM(SM),
        B(Context), Opts(Opts), TM(TM) {
    // The data layout tells LLVM the size and alignment of every type on
    // this target; without it pointer arithmetic could not be lowered.
    M->setDataLayout(TM.createDataLayout());
    M->setTargetTriple(TM.getTargetTriple());
  }

  std::unique_ptr<llvm::Module> run(const kir::Module &Mod);

private:
  //===--- Types ----------------------------------------------------------===//

  /// The LLVM type of a value held in a register. A null T is an address.
  llvm::Type *valueType(QualType T);
  /// The LLVM type of the same value stored in memory. It differs for bool
  /// only: i1 as a value, a whole byte in memory, which is the C ABI.
  /// A class has a memory type and no value type.
  llvm::Type *memoryType(QualType T);
  /// A class as an LLVM struct: the elements are at the offsets the front
  /// end gave (RecordLayout), with arrays of bytes for the gaps; packed
  /// when LLVM's own alignment would put them elsewhere.
  struct LoweredRecord {
    llvm::StructType *Ty = nullptr;
    /// For each member of the class: its element, or -1 for a member
    /// that takes no room or is a virtual base.
    llvm::SmallVector<int, 8> FieldElements;
    /// For each virtual base (RecordDecl::getVirtualBases): its element
    /// in the whole object, or -1.
    llvm::SmallVector<int, 2> VBaseElements;
    /// The pointer to a table of the class's own, or -1.
    int VPtrElement = -1;
  };
  const LoweredRecord &lowerRecord(const RecordDecl *R, bool AsBase);
  /// The type of a whole object of class R.
  llvm::StructType *recordType(const RecordDecl *R) {
    return lowerRecord(R, false).Ty;
  }
  /// The type of R as a base: without its virtual bases and its tail
  /// padding, where the class derived from it may have members.
  llvm::StructType *baseType(const RecordDecl *R) {
    return lowerRecord(R, true).Ty;
  }
  /// How far into an object of R a member is.
  uint64_t fieldOffset(const RecordDecl *R, unsigned Field);
  /// The pointers to tables of a whole object of class R (in a constant),
  /// by where they are in it: what Op::SetVPtr stores.
  using TablePointers = llvm::DenseMap<uint64_t, llvm::Constant *>;
  TablePointers tablePointersOf(const RecordDecl *R);
  /// Tables: those of the whole object the value is part of, At bytes
  /// into it.
  llvm::Constant *recordConstant(const ConstValue *V, const RecordDecl *R,
                                 bool AsBase,
                                 const TablePointers *Tables = nullptr,
                                 uint64_t At = 0);
  /// The value V of member F, as recordConstant puts it in the object.
  llvm::Constant *fieldConstant(const ConstValue *V, const FieldDecl *F,
                                const TablePointers *Tables = nullptr,
                                uint64_t At = 0);
  /// How far into an object of type T the part Path leads to is
  /// (ConstValue::Address); PastEnd: one past its end.
  uint64_t offsetOfPath(QualType T, llvm::ArrayRef<uint32_t> Path,
                        bool PastEnd);
  /// A constant of Size bytes with each of Parts at its offset and zero
  /// between them. Its type is a packed struct of its own: for a value
  /// whose LLVM type cannot be that of its type, as a union's (which
  /// only has the size).
  llvm::Constant *packConstant(
      llvm::ArrayRef<std::pair<uint64_t, llvm::Constant *>> Parts,
      uint64_t Size);

  //===--- Virtual functions (spec §5.7) ----------------------------------===//

  /// A table of virtual functions of R: for node 0 of its subobject graph
  /// its own, the one its pointer at the start of the object holds; for
  /// another node with a pointer of its own (SubobjectGraph::vptrNodes),
  /// the one for that base. One per class and node, in every module that
  /// makes objects of R, and the linker keeps one. What the object holds
  /// is the address of the first function in it; the word before that is
  /// how far the object starts before the pointer, which
  /// dynamic_cast<void*> reads, and before that, the offset of each
  /// virtual base, the last first.
  llvm::Constant *getVTable(const RecordDecl *R, int Node = 0);
  /// The table for node K of the graph of the class of node C of X's
  /// graph, while that base of an object of class X is being made
  /// (Subobjects.h); C = 0, K a node of X's graph, for X's own tables.
  llvm::Constant *getTable(const SubobjectGraph &X, int C,
                           const SubobjectGraph &Sub, int K);
  /// The VTT of X (Subobjects.h).
  llvm::GlobalVariable *getVTT(const RecordDecl *X);
  /// A function that calls Target with 'this' moved by Delta bytes and,
  /// if Ret is not null, its result converted to a pointer or reference
  /// to class Ret: what the table of a base elsewhere than the start of
  /// the object holds, or a slot whose callers expect a base of what the
  /// function returns.
  llvm::Function *getThunk(const FunctionDecl *Target, int64_t Delta,
                           const RecordDecl *Ret = nullptr);
  /// The address of the base To in the object at P of class From,
  /// through the table where it is a virtual base.
  llvm::Value *emitBaseConversion(llvm::IRBuilder<> &IRB, llvm::Value *P,
                                  const RecordDecl *From, const RecordDecl *To);
  /// The version of a constructor or destructor of a class with virtual
  /// bases for a base of a bigger object: it takes the VTT after 'this'.
  llvm::Function *getBaseVariant(const FunctionDecl *F);
  /// What the slot of a pure virtual function points to: it stops the
  /// program. Only a call from the constructor or destructor of an
  /// abstract class gets there.
  llvm::Function *getPureVirtual();
  /// bool, char and unsigned integers are zero-extended when widened.
  static bool isSigned(QualType T) { return T->isSignedInteger(); }

  //===--- Functions ------------------------------------------------------===//

  /// The parts of an object that go in a register each.
  struct Piece {
    llvm::Type *Ty;
    uint64_t Offset;
  };
  using Pieces = llvm::SmallVector<Piece, 4>;
  /// What decides how a function is called: its result, 'this' (for a
  /// member function, its class), its parameters.
  struct Signature {
    QualType Ret;
    llvm::SmallVector<QualType, 8> Params;
    /// The class of 'this', for a member function.
    const RecordDecl *This = nullptr;
    /// The values of the call.
    kir::Convention Conv;

    /// How one of them travels: as it is, or, for the address of a small
    /// class (inRegisters), as the bytes of the object, a piece in each
    /// register.
    struct Passed {
      unsigned Arg = 0; ///< The first argument of the LLVM function.
      bool InRegisters = false;
      Pieces Bytes;
      unsigned size() const { return InRegisters ? Bytes.size() : 1; }
    };
    /// By their index in Conv. A result in registers takes no argument.
    llvm::SmallVector<Passed, 8> Values;
    Passed &result() { return Values[Conv.resultIndex()]; }
    const Passed &result() const { return Values[Conv.resultIndex()]; }
    bool returnsInRegisters() const {
      return Conv.ResultAddr && result().InRegisters;
    }
  };
  /// Whether an object of type T is passed and returned in registers, and
  /// which parts of it go in one register.
  bool inRegisters(QualType T, Pieces &Bytes);
  /// The scalars in an object of type T at Offset; false when they are not
  /// known, in a union, or are too many.
  bool scalarsOf(QualType T, uint64_t Offset, Pieces &Scalars);
  void placeValues(Signature &Sig);
  Signature signatureOf(const FunctionDecl *F, bool BaseVariant = false);
  Signature signatureOf(const FunctionType *F);
  /// The type a result in registers has: its one piece, or a struct.
  llvm::Type *registersType(const Pieces &Bytes);
  llvm::Value *placeOf(const Piece &P, llvm::Value *Addr);
  /// Reads an object from memory for the registers, and puts it back.
  void loadPieces(const Pieces &Bytes, llvm::Value *Addr, uint64_t Align,
                  llvm::SmallVectorImpl<llvm::Value *> &Out);
  void storePieces(const Pieces &Bytes, llvm::ArrayRef<llvm::Value *> Values,
                   llvm::Value *Addr, uint64_t Align);
  /// A stack slot for an object, at the current place.
  llvm::AllocaInst *createSlot(QualType T, const llvm::Twine &Name);
  /// Calls Callee, a function of the type and attributes of Sig, with the
  /// values of kir::Convention.
  llvm::Value *emitCall(const Signature &Sig, llvm::Value *Callee,
                        llvm::ArrayRef<llvm::Value *> Values);
  /// What the values of kir::Convention are in CurFn. One that came in
  /// registers has a slot.
  void receiveValues(const Signature &Sig);
  llvm::FunctionType *functionType(const Signature &Sig);
  llvm::AttributeList attributesOf(const Signature &Sig);
  llvm::Function *getFunction(const FunctionDecl *F);
  /// Names the arguments of Fn, the function or base variant of F, after
  /// what they are in the source.
  void nameArgs(llvm::Function *Fn, const FunctionDecl *F,
                const Signature &Sig);
  /// The constant a constexpr variable at namespace scope is. Every
  /// module that names it has a copy, and the linker keeps one.
  llvm::GlobalVariable *getGlobal(const VarDecl *V);
  /// The temporary constant reference V is bound to, which lives as long
  /// as the program; as V, in every module that names V.
  llvm::GlobalVariable *getTemporary(const VarDecl *V);
  llvm::Constant *constantOf(const ConstValue *V, QualType T);
  /// The elements of an array, each of type T's elements.
  llvm::Constant *arrayConstant(const ConstValue *V, QualType T);

  //===--- Static local variables (spec §3.3) -----------------------------===//

  /// One object for the program: in the object file of the function if
  /// only that module has the function, otherwise in every module that
  /// has it, and the linker keeps one.
  void poisonObject(llvm::Value *Addr, QualType T);
  llvm::GlobalValue::LinkageTypes staticLinkage(const StaticLocalRef &S);
  llvm::GlobalVariable *getStatic(const StaticLocalRef &S);
  /// For Op::ConstObject: the value of a local constant, in read-only data
  /// of this module.
  llvm::GlobalVariable *getConstObject(const StaticLocalRef &C);
  /// The same for value Init of type T, named Name.
  llvm::GlobalVariable *getConstObject(const ConstValue *Init, QualType T,
                                       const llvm::Twine &Name);
  llvm::DenseMap<const ConstValue *, llvm::GlobalVariable *> ConstObjects;
  /// The bytes of a string, with a 0 behind them, in read-only data: one
  /// object for each text in the module, as clang makes them, so that the
  /// file of every std::source_location is there once.
  llvm::GlobalVariable *getString(llvm::StringRef Bytes);
  llvm::StringMap<llvm::GlobalVariable *> Strings;
  /// 0 until the variable is initialized, then 1; meanwhile, which thread
  /// is initializing it.
  llvm::GlobalVariable *getStaticGuard(const StaticLocalRef &S);
  llvm::Function *getStaticExit(const StaticLocalRef &S);
  /// The module's exit registration function (kir::Module::ExitSymbol),
  /// and a call to it at the start of main.
  void emitExitRegistration(const kir::Module &Mod);
  /// The part of kir::Op::StaticBegin and StaticDone that is the same for
  /// every variable: functions that every module has, and the linker
  /// keeps one of. One lock for all variables, as in the C++ runtime
  /// libraries; it is taken only until the variables are initialized.
  llvm::Function *getStaticBegin();
  llvm::Function *getStaticDone();
  /// The lock, and the condition threads wait on for an initialization.
  std::pair<llvm::GlobalVariable *, llvm::GlobalVariable *> getStaticLock();
  llvm::FunctionCallee getLibC(llvm::StringRef Name, llvm::Type *Ret,
                               llvm::ArrayRef<llvm::Type *> Params);
  llvm::Value *emitStaticBegin(const StaticLocalRef &S);

  void emitFunction(const kir::Function &F);
  /// How often a branch or a switch goes to each of Targets, or null if the
  /// source does not say.
  llvm::MDNode *branchWeights(const kir::Function &F,
                              llvm::ArrayRef<uint32_t> Targets);
  /// Returns the value the instruction computes, or null if it has none.
  llvm::Value *emitInst(const kir::Function &F, const kir::Inst &I);

  /// AddrInst is the KIR instruction that computed the address.
  llvm::Value *emitAtomic(const kir::Inst &I, QualType T);
  llvm::Value *emitCpuCounter(kir::CpuCounter Which);
  llvm::Value *emitLoad(llvm::Value *Addr, QualType T, uint32_t AddrInst);
  void emitStore(llvm::Value *V, llvm::Value *Addr, QualType T,
                 uint32_t AddrInst);

  //===--- Which type an access is to (spec §11) --------------------------===//
  //
  // LLVM is told with every load and store what is accessed: "an int32_t"
  // or, when the address is that of a member, "the int64_t at offset 8 of
  // a vector<int32_t>". It then knows that a store to an int32_t leaves a
  // size_t alone, and that a store to the member len of one class leaves
  // the member cap of another alone. The types form a tree; an access to
  // a type may touch an object of any type above it.

  /// The node of a type that is not a class. A signed integer and the
  /// unsigned one of the same size share a node, as do all pointers and
  /// references. char, int8_t and uint8_t are the node above all others:
  /// bytes may be used to look at any object.
  llvm::MDNode *scalarNode(QualType T);
  /// What may be read or written as any type.
  llvm::MDNode *byteNode();
  /// The node of a class: its members with their offsets. Null for a
  /// class without members.
  llvm::MDNode *recordNode(const RecordDecl *R);
  /// What to attach to a load or store of a T at an address.
  llvm::MDNode *accessTag(QualType T, uint32_t AddrInst);
  llvm::Value *emitDivRem(bool IsDiv, llvm::Value *L, llvm::Value *R,
                          QualType T);
  /// Op::Neg to Op::Ne: on A, and Bv if there are two operands, numbers of
  /// type T or vectors of them.
  llvm::Value *compute(Op O, llvm::Value *A, llvm::Value *Bv, QualType T);
  llvm::Value *emitLanes(const kir::Inst &I, const kir::Function &F);
  /// Acc plus the products of each four numbers of X and Y, vectors of i8.
  llvm::Value *emitDotAdd(llvm::Value *Acc, llvm::Value *X, bool XSigned,
                          llvm::Value *Y, bool YSigned);
  llvm::Value *emitShift(bool IsLeft, llvm::Value *L, llvm::Value *R,
                         QualType LT);
  llvm::Value *emitComparison(Op O, llvm::Value *L, llvm::Value *R,
                              QualType T);
  llvm::Value *emitConversion(llvm::Value *V, QualType From, QualType To);
  llvm::Value *emitAllocate(llvm::Value *Count, QualType Elem);
  /// Aborts the program if Cond is true.
  void emitTrapIf(llvm::Value *Cond);
  llvm::BasicBlock *getTrapBlock();

  llvm::LLVMContext &Context;
  std::unique_ptr<llvm::Module> M;
  const llvm::SourceMgr &SM;
  /// Null without -g.
  std::unique_ptr<DebugInfoWriter> Debug;
  llvm::IRBuilder<> B;

  llvm::DenseMap<const RecordDecl *, LoweredRecord> BaseTypes;
  llvm::DenseMap<const RecordDecl *, LoweredRecord> CompleteTypes;
  CodeGenOptions Opts;
  const llvm::TargetMachine &TM;
  llvm::MDNode *ByteNode = nullptr;
  llvm::StringMap<llvm::MDNode *> ScalarNodes;
  llvm::DenseMap<const RecordDecl *, llvm::MDNode *> RecordNodes;
  /// For a KIR instruction that is the address of a member: the outermost
  /// class the address was reached from, and the offset in it. The member
  /// m of a member of class type has the outer class and both offsets
  /// added up.
  struct MemberPath {
    const RecordDecl *Base = nullptr;
    uint64_t Offset = 0;
    /// The address is that of a member of a union, or of something
    /// inside one.
    bool InUnion = false;
  };
  std::vector<MemberPath> Paths;
  llvm::Function *CurFn = nullptr;
  Signature CurSig;
  /// What each value of kir::Convention is in CurFn (receiveValues).
  llvm::SmallVector<llvm::Value *, 8> Received;
  llvm::BasicBlock *TrapBlock = nullptr;
  /// The LLVM value of each KIR instruction of the current function.
  std::vector<llvm::Value *> Values;
};

//===----------------------------------------------------------------------===//
// Types
//===----------------------------------------------------------------------===//

llvm::Type *CodeGen::valueType(QualType T) {
  T = getRepresentation(T); // an enum is the integers it is stored as
  // LLVM pointers carry no pointee type; every pointer is just "ptr".
  // A reference is an address too: the address of the object it names.
  if (!T || T->isPointer() || T->isNullPtr() || T->isReference())
    return B.getPtrTy();
  if (T->isVoid())
    return B.getVoidTy();
  if (T->isBool())
    return B.getInt1Ty();
  if (T->isBuiltin(BuiltinTypeKind::Float))
    return B.getFloatTy();
  if (T->isBuiltin(BuiltinTypeKind::Double))
    return B.getDoubleTy();
  // LLVM integers have no sign; the operations do (sdiv/udiv, sext/zext).
  return B.getIntNTy(T->getIntegerWidth());
}

llvm::Type *CodeGen::memoryType(QualType T) {
  if (T && T->isRecord())
    return recordType(T->getRecordDecl());
  if (T && T->isArray())
    return llvm::ArrayType::get(memoryType(T->getElementType()),
                                T->getArraySize());
  return T && T->isBool() ? B.getInt8Ty() : valueType(T);
}

const CodeGen::LoweredRecord &CodeGen::lowerRecord(const RecordDecl *R,
                                                  bool AsBase) {
  const RecordLayout &L = getRecordLayout(R);
  // As a base, a class without virtual bases and without tail padding to
  // lend is the same as a whole object.
  if (AsBase && (R->isUnion() || (!R->hasVirtualBases() &&
                                  (L.NVSize == L.Size || L.NVSize == 0))))
    AsBase = false;
  auto &Cache = AsBase ? BaseTypes : CompleteTypes;
  if (auto Found = Cache.find(R); Found != Cache.end())
    return Found->second;
  const llvm::DataLayout &DL = M->getDataLayout();
  LoweredRecord Out;
  Out.FieldElements.assign(R->getFields().size(), -1);
  llvm::SmallVector<const RecordDecl *, 4> Virtual;
  R->getVirtualBases(Virtual);
  Out.VBaseElements.assign(Virtual.size(), -1);
  uint64_t Size = AsBase ? L.NVSize : L.Size;
  llvm::SmallVector<llvm::Type *, 8> Elements;
  bool Packed = false;
  if (R->isUnion()) {
    // The members share the storage, so there is nothing to list: the
    // type only has to have the size and the alignment. Each access
    // says what it reads or writes.
    Elements.push_back(llvm::ArrayType::get(B.getIntNTy(L.Align * 8),
                                            L.Size / L.Align));
  } else {
    struct Piece {
      uint64_t Offset;
      llvm::Type *Ty;
      int Field = -1, VBase = -1;
    };
    llvm::SmallVector<Piece, 8> Pieces;
    if (L.HasVPtr)
      Pieces.push_back({0, B.getPtrTy()});
    llvm::ArrayRef<FieldDecl *> Fields = R->getFields();
    // Sema rejected classes that contain themselves, so the recursion ends.
    for (size_t I = 0; I != Fields.size(); ++I) {
      const FieldDecl *F = Fields[I];
      if (F->isVirtualBase() || F->takesNoRoom() || !F->getType())
        continue;
      const RecordDecl *C =
          F->getType()->isRecord() ? F->getType()->getRecordDecl() : nullptr;
      llvm::Type *Ty;
      if (F->isBase()) {
        if (!C || isEmptyClass(F->getType()))
          continue;
        Ty = baseType(C);
      } else if (F->isNoUniqueAddress() && C) {
        Ty = baseType(C); // what comes after may be in its tail padding
      } else {
        Ty = memoryType(F->getType());
      }
      Pieces.push_back({L.FieldOffsets[I], Ty, int(I)});
    }
    if (!AsBase)
      for (size_t K = 0; K != Virtual.size(); ++K)
        if (!isEmptyClass(Virtual[K]->getType()))
          Pieces.push_back(
              {L.getVBaseOffset(Virtual[K]), baseType(Virtual[K]), -1, int(K)});
    llvm::stable_sort(Pieces, [](const Piece &X, const Piece &Y) {
      return X.Offset < Y.Offset;
    });
    // The elements, with LLVM's alignment or none; false if LLVM would
    // not put them where they are.
    auto Build = [&](bool AsPacked) {
      Elements.clear();
      Out.FieldElements.assign(Fields.size(), -1);
      Out.VBaseElements.assign(Virtual.size(), -1);
      Out.VPtrElement = -1;
      uint64_t At = 0, MaxAlign = 1;
      auto Pad = [&](uint64_t N) {
        if (N)
          Elements.push_back(llvm::ArrayType::get(B.getInt8Ty(), N));
        At += N;
      };
      for (const Piece &P : Pieces) {
        // A virtual base that is nothing but a pointer to a table, the
        // primary base of the one already there: that pointer is its.
        if (P.VBase >= 0 && P.Offset < At && isNearlyEmpty(Virtual[P.VBase]))
          continue;
        uint64_t A = AsPacked ? 1 : DL.getABITypeAlign(P.Ty).value();
        if (P.Offset < At || P.Offset % A)
          return false;
        if (llvm::alignTo(At, A) != P.Offset)
          Pad(P.Offset - At);
        At = P.Offset;
        if (P.Field >= 0)
          Out.FieldElements[P.Field] = Elements.size();
        else if (P.VBase >= 0)
          Out.VBaseElements[P.VBase] = Elements.size();
        else
          Out.VPtrElement = Elements.size();
        Elements.push_back(P.Ty);
        At += DL.getTypeAllocSize(P.Ty);
        MaxAlign = std::max(MaxAlign, A);
      }
      if (At > Size || Size % MaxAlign)
        return false;
      // An object takes at least one byte (spec §5.1).
      if (Elements.empty() && Size <= 1)
        Elements.push_back(B.getInt8Ty());
      else if (llvm::alignTo(At, MaxAlign) != Size) // LLVM's own padding
        Pad(Size - At);
      return true;
    };
    if (!Build(false)) {
      Packed = true;
      bool Fits = Build(true);
      assert(Fits && "members overlap");
      (void)Fits;
    }
  }
  Out.Ty = llvm::StructType::create(Context, Elements,
                                    getStructName(R) + (AsBase ? ".base" : ""),
                                    Packed);
  assert(DL.getTypeAllocSize(Out.Ty) == std::max<uint64_t>(Size, 1) &&
         "the front end and LLVM lay the class out differently");
  // Look the slot up again: the recursion above may have grown the map.
  return Cache[R] = std::move(Out);
}

llvm::Value *CodeGen::emitLoad(llvm::Value *Addr, QualType T,
                               uint32_t AddrInst) {
  llvm::LoadInst *V = B.CreateLoad(memoryType(T), Addr);
  if (llvm::MDNode *Tag = accessTag(T, AddrInst))
    V->setMetadata(llvm::LLVMContext::MD_tbaa, Tag);
  return T && T->isBool() ? B.CreateTrunc(V, B.getInt1Ty()) : V;
}

void CodeGen::emitStore(llvm::Value *V, llvm::Value *Addr, QualType T,
                        uint32_t AddrInst) {
  if (T && T->isBool())
    V = B.CreateZExt(V, B.getInt8Ty());
  llvm::StoreInst *Store = B.CreateStore(V, Addr);
  if (llvm::MDNode *Tag = accessTag(T, AddrInst))
    Store->setMetadata(llvm::LLVMContext::MD_tbaa, Tag);
}

static llvm::AtomicOrdering orderingOf(MemoryOrder O) {
  switch (O) {
  case MemoryOrder::Relaxed:
    return llvm::AtomicOrdering::Monotonic;
  case MemoryOrder::Acquire:
    return llvm::AtomicOrdering::Acquire;
  case MemoryOrder::Release:
    return llvm::AtomicOrdering::Release;
  case MemoryOrder::AcqRel:
    return llvm::AtomicOrdering::AcquireRelease;
  case MemoryOrder::SeqCst:
    return llvm::AtomicOrdering::SequentiallyConsistent;
  }
  llvm_unreachable("unknown order");
}

llvm::Value *CodeGen::emitCpuCounter(kir::CpuCounter Which) {
  const llvm::Triple &TT = M->getTargetTriple();
  bool Arm = TT.isAArch64(), X86 = TT.getArch() == llvm::Triple::x86_64;
  auto Asm = [&](llvm::Type *Result, llvm::StringRef Text,
                 llvm::StringRef Constraints) {
    return B.CreateCall(llvm::InlineAsm::get(
        llvm::FunctionType::get(Result, false), Text, Constraints,
        /*hasSideEffects=*/true));
  };
  if (Which == kir::CpuCounter::Frequency)
    return Arm ? Asm(B.getInt64Ty(), "mrs $0, cntfrq_el0", "=r")
               : static_cast<llvm::Value *>(B.getInt64(0));
  // The processor finishes what comes before, and only then reads.
  if (Which == kir::CpuCounter::OrderedTicks && (Arm || X86))
    Asm(B.getVoidTy(), Arm ? "isb" : "lfence", "~{memory}");
  // rdtsc on x86-64, cntvct_el0 on 64-bit ARM.
  return B.CreateIntrinsic(llvm::Intrinsic::readcyclecounter, {});
}

llvm::Value *CodeGen::emitAtomic(const kir::Inst &I, QualType T) {
  using kir::AtomicUpdate;
  llvm::AtomicOrdering Order = orderingOf(kir::orderOf(I.Flags));
  if (I.Opcode == kir::Op::AtomicFence) {
    B.CreateFence(Order);
    return nullptr;
  }
  llvm::Type *Ty = memoryType(T);
  llvm::Align Align = M->getDataLayout().getABITypeAlign(Ty);
  bool IsBool = T && T->isBool();
  auto Stored = [&](uint32_t Id) {
    return IsBool ? B.CreateZExt(Values[Id], B.getInt8Ty()) : Values[Id];
  };
  auto Loaded = [&](llvm::Value *V) {
    return IsBool ? B.CreateTrunc(V, B.getInt1Ty()) : V;
  };
  switch (I.Opcode) {
  case kir::Op::AtomicLoad: {
    llvm::LoadInst *V = B.CreateAlignedLoad(Ty, Values[I.A], Align);
    V->setAtomic(Order);
    return Loaded(V);
  }
  case kir::Op::AtomicStore:
    B.CreateAlignedStore(Stored(I.A), Values[I.B], Align)->setAtomic(Order);
    return nullptr;
  case kir::Op::AtomicUpdate: {
    static const llvm::AtomicRMWInst::BinOp Ops[] = {
        llvm::AtomicRMWInst::Xchg, llvm::AtomicRMWInst::Add,
        llvm::AtomicRMWInst::Sub,  llvm::AtomicRMWInst::And,
        llvm::AtomicRMWInst::Or,   llvm::AtomicRMWInst::Xor};
    return Loaded(B.CreateAtomicRMW(Ops[unsigned(kir::updateOf(I.Flags))],
                                    Values[I.B], Stored(I.A), Align, Order));
  }
  default: {
    llvm::Value *Expected = B.CreateLoad(Ty, Values[I.B]);
    llvm::AtomicCmpXchgInst *X = B.CreateAtomicCmpXchg(
        Values[I.A], Expected, Stored(I.C), Align, Order,
        orderingOf(kir::failureOrderOf(I.Flags)));
    X->setWeak(I.Flags & kir::AtomicWeak);
    B.CreateStore(B.CreateExtractValue(X, 0), Values[I.B]);
    return B.CreateExtractValue(X, 1);
  }
  }
}

llvm::MDNode *CodeGen::byteNode() {
  llvm::MDBuilder MD(Context);
  if (!ByteNode)
    ByteNode =
        MD.createTBAAScalarTypeNode("byte", MD.createTBAARoot("Kern types"));
  return ByteNode;
}

llvm::MDNode *CodeGen::scalarNode(QualType T) {
  // An enum and the integers it is stored as may be read through each
  // other's pointers after a reinterpret_cast.
  T = getRepresentation(T);
  llvm::MDBuilder MD(Context);
  byteNode();
  const char *Name;
  if (!T || T->isPointer() || T->isReference() || T->isNullPtr())
    Name = "pointer";
  else if (T->isBool())
    Name = "bool";
  else if (T->isChar())
    return ByteNode;
  else if (T->isInteger())
    switch (T->getIntegerWidth()) {
    case 8:
      return ByteNode;
    case 16:
      Name = "int16";
      break;
    case 32:
      Name = "int32";
      break;
    default:
      Name = "int64";
      break;
    }
  else if (T->isFloating())
    Name = valueType(T)->isFloatTy() ? "float" : "double";
  else
    return ByteNode; // nothing is known: may be anything
  llvm::MDNode *&Node = ScalarNodes[Name];
  if (!Node)
    Node = MD.createTBAAScalarTypeNode(Name, ByteNode);
  return Node;
}

llvm::Constant *CodeGen::getVTable(const RecordDecl *R, int Node) {
  SubobjectGraph G(R);
  return getTable(G, 0, G, Node);
}

llvm::Constant *CodeGen::getTable(const SubobjectGraph &X, int C,
                                  const SubobjectGraph &Sub, int K) {
  const RecordDecl *R = X.getClass();
  // _KTV<R> for R's own table, _KTV<R>_<n> for that of node n of R;
  // _KTC<R>_<c>_<k> while the base at node c is being made.
  std::string Name = (C == 0 ? "_KTV" : "_KTC") + getClassSymbol(R);
  if (C != 0)
    Name += "_" + std::to_string(C);
  if (K != 0 || C != 0)
    Name += "_" + std::to_string(K);
  llvm::GlobalVariable *V = M->getGlobalVariable(Name, true);
  if (!V) {
    int At = mapSubobject(X, C, Sub, K);
    int64_t Here = X.offset(At);
    int64_t Start = X.offset(C);
    const RecordDecl *Cls = Sub[K].Class;
    // Before the functions: where each virtual base of the class is, the
    // last first (RecordDecl::getVBaseTableIndex), an unused place, then how
    // far the object starts before this pointer.
    llvm::SmallVector<const RecordDecl *, 4> Order;
    Cls->getVBaseTableOrder(Order);
    llvm::SmallVector<llvm::Constant *, 4> VBases;
    for (const RecordDecl *Base : llvm::reverse(Order))
      VBases.push_back(B.getInt64(
          int64_t(X.offset(X.virtualBase(Base))) - Here));
    if (!Order.empty())
      VBases.push_back(B.getInt64(0));
    llvm::SmallVector<VTableSlot, 8> Table;
    getTableSlots(Sub, K, Table);
    llvm::SmallVector<llvm::Constant *, 8> Slots;
    for (const VTableSlot &S : Table) {
      if (S.Final.Fn->isPure()) {
        Slots.push_back(getPureVirtual());
        continue;
      }
      // An immediate function has no code: a call through the table is
      // computed while compiling, from the compiler's own table.
      // Nor does a deleted one, which no program calls.
      if (S.Final.Fn->isImmediate() || S.Final.Fn->isDeleted() ||
          S.Final.Fn->getCanonical()->isImmediate()) {
        Slots.push_back(llvm::ConstantPointerNull::get(B.getPtrTy()));
        continue;
      }
      // The function wants 'this' where its class is; a caller through
      // the slot may want the result as a base of what it returns.
      int64_t Delta =
          int64_t(X.offset(mapSubobject(X, C, Sub, S.Final.Node))) - Here;
      const RecordDecl *Ret = nullptr;
      if (!S.Final.Fn->isDestructor() &&
          returnNeedsAdjustment(S.Final.Fn->getReturnType(),
                                S.Owner->getReturnType())) {
        QualType OT = S.Owner->getReturnType();
        Ret = (OT->isPointer() ? OT->getPointee() : OT->getReferent())
                  ->getRecordDecl();
      }
      Slots.push_back(Delta == 0 && !Ret ? getFunction(S.Final.Fn)
                                         : getThunk(S.Final.Fn, Delta, Ret));
    }
    auto *Array = llvm::ArrayType::get(B.getPtrTy(), Slots.size());
    llvm::SmallVector<llvm::Type *, 3> Types;
    llvm::SmallVector<llvm::Constant *, 3> Parts;
    if (!VBases.empty()) {
      auto *Offsets = llvm::ArrayType::get(B.getInt64Ty(), VBases.size());
      Types.push_back(Offsets);
      Parts.push_back(llvm::ConstantArray::get(Offsets, VBases));
    }
    Types.push_back(B.getInt64Ty());
    Parts.push_back(B.getInt64(Start - Here));
    Types.push_back(Array);
    Parts.push_back(llvm::ConstantArray::get(Array, Slots));
    auto *Ty = llvm::StructType::get(Context, Types);
    V = new llvm::GlobalVariable(*M, Ty, /*isConstant=*/true,
                                 llvm::GlobalValue::LinkOnceODRLinkage,
                                 llvm::ConstantStruct::get(Ty, Parts), Name);
    V->setUnnamedAddr(llvm::GlobalValue::UnnamedAddr::Global);
  }
  // The object points at the first function.
  auto *Ty = llvm::cast<llvm::StructType>(V->getValueType());
  llvm::Constant *Indices[] = {B.getInt32(0),
                               B.getInt32(Ty->getNumElements() - 1),
                               B.getInt32(0)};
  return llvm::ConstantExpr::getInBoundsGetElementPtr(Ty, V, Indices);
}

llvm::GlobalVariable *CodeGen::getVTT(const RecordDecl *X) {
  std::string Name = "_KTT" + getClassSymbol(X);
  if (llvm::GlobalVariable *V = M->getGlobalVariable(Name, true))
    return V;
  SubobjectGraph G(X);
  llvm::SmallVector<std::pair<int, int>, 8> Entries;
  getVTTEntries(G, Entries);
  llvm::SmallVector<llvm::Constant *, 8> Tables;
  for (auto [N, K] : Entries) {
    SubobjectGraph Sub(G[N].Class);
    Tables.push_back(getTable(G, N, Sub, tableNode(G, N, Sub, K)));
  }
  auto *Ty = llvm::ArrayType::get(B.getPtrTy(), Tables.size());
  auto *V = new llvm::GlobalVariable(*M, Ty, /*isConstant=*/true,
                                     llvm::GlobalValue::LinkOnceODRLinkage,
                                     llvm::ConstantArray::get(Ty, Tables),
                                     Name);
  V->setUnnamedAddr(llvm::GlobalValue::UnnamedAddr::Global);
  return V;
}

llvm::Value *CodeGen::emitBaseConversion(llvm::IRBuilder<> &IRB,
                                         llvm::Value *P, const RecordDecl *From,
                                         const RecordDecl *To) {
  llvm::SmallVector<const FieldDecl *, 4> Path;
  From->findBasePath(To, Path);
  for (const FieldDecl *F : Path) {
    const RecordDecl *C = F->getParent();
    if (!F->isVirtualBase()) {
      uint64_t Offset = fieldOffset(C, F->getIndex());
      if (Offset)
        P = IRB.CreateInBoundsPtrAdd(P, IRB.getInt64(Offset));
      continue;
    }
    // Where the table of the object says the virtual base is.
    llvm::SmallVector<const RecordDecl *, 4> Order;
    C->getVBaseTableOrder(Order);
    unsigned K = llvm::find(Order, RecordDecl::classOf(F)) - Order.begin();
    llvm::Value *Table =
        IRB.CreateLoad(IRB.getPtrTy(), P, "vtable");
    llvm::Value *Offset = IRB.CreateLoad(
        IRB.getInt64Ty(),
        IRB.CreateConstInBoundsGEP1_64(IRB.getInt64Ty(), Table,
                                       RecordDecl::getVBaseTableIndex(K)),
        "vbase.offset");
    P = IRB.CreateInBoundsPtrAdd(P, Offset, "vbase");
  }
  return P;
}

llvm::Function *CodeGen::getThunk(const FunctionDecl *Target, int64_t Delta,
                                  const RecordDecl *Ret) {
  llvm::Function *Fn = getFunction(Target);
  std::string Name = "_KTh" + std::to_string(Delta) + "_";
  if (Ret)
    Name += "R" + getClassSymbol(Ret) + "_";
  Name += Fn->getName().str();
  if (llvm::Function *Existing = M->getFunction(Name))
    return Existing;
  auto *Thunk = llvm::Function::Create(Fn->getFunctionType(),
                                       llvm::GlobalValue::InternalLinkage,
                                       Name, M.get());
  Thunk->setAttributes(Fn->getAttributes());
  llvm::IRBuilder<> TB(llvm::BasicBlock::Create(Context, "entry", Thunk));
  llvm::SmallVector<llvm::Value *, 8> Args;
  for (llvm::Argument &A : Thunk->args())
    Args.push_back(&A);
  // 'this' comes after the address of the result, if there is one.
  Signature Sig = signatureOf(Target);
  unsigned This = Sig.Values[Sig.Conv.thisIndex()].Arg;
  if (Delta)
    Args[This] = TB.CreatePtrAdd(Args[This], TB.getInt64(Delta), "this");
  llvm::CallInst *Call = TB.CreateCall(Fn, Args);
  Call->setAttributes(Fn->getAttributes());
  if (Fn->getReturnType()->isVoidTy()) {
    Call->setTailCallKind(llvm::CallInst::TCK_Tail);
    TB.CreateRetVoid();
    return Thunk;
  }
  if (!Ret) {
    Call->setTailCallKind(llvm::CallInst::TCK_Tail);
    TB.CreateRet(Call);
    return Thunk;
  }
  // "Sheep* clone()" in a slot for "IClone* clone()": the IClone in the
  // Sheep. A null pointer stays null; a reference is never null.
  QualType RT = Target->getReturnType();
  const RecordDecl *From =
      (RT->isPointer() ? RT->getPointee() : RT->getReferent())->getRecordDecl();
  if (!RT->isPointer()) {
    TB.CreateRet(emitBaseConversion(TB, Call, From, Ret));
    return Thunk;
  }
  llvm::BasicBlock *Entry = TB.GetInsertBlock();
  llvm::BasicBlock *Adjust = llvm::BasicBlock::Create(Context, "adjust", Thunk);
  llvm::BasicBlock *Done = llvm::BasicBlock::Create(Context, "done", Thunk);
  TB.CreateCondBr(TB.CreateIsNull(Call), Done, Adjust);
  TB.SetInsertPoint(Adjust);
  llvm::Value *Adjusted = emitBaseConversion(TB, Call, From, Ret);
  llvm::BasicBlock *AdjustEnd = TB.GetInsertBlock();
  TB.CreateBr(Done);
  TB.SetInsertPoint(Done);
  llvm::PHINode *Phi = TB.CreatePHI(TB.getPtrTy(), 2);
  Phi->addIncoming(Call, Entry);
  Phi->addIncoming(Adjusted, AdjustEnd);
  TB.CreateRet(Phi);
  return Thunk;
}

uint64_t CodeGen::fieldOffset(const RecordDecl *R, unsigned Field) {
  return R->isUnion() ? 0 : getRecordLayout(R).FieldOffsets[Field];
}

llvm::MDNode *CodeGen::recordNode(const RecordDecl *R) {
  auto Found = RecordNodes.find(R);
  if (Found != RecordNodes.end())
    return Found->second;
  llvm::SmallVector<std::pair<llvm::MDNode *, uint64_t>, 8> Members;
  for (size_t I = 0; I != R->getFields().size(); ++I) {
    if (R->getFields()[I]->takesNoRoom() ||
        (R->getFields()[I]->isBase() &&
         isEmptyClass(R->getFields()[I]->getType())))
      continue;
    // An array is described by its first element, as clang does.
    QualType T = getBaseElementType(R->getFields()[I]->getType());
    // What is in a union is not known: it may be anything.
    // So is a class with virtual functions or virtual bases: its pointer to
    // the table is not among the members.
    llvm::MDNode *Member = !T->isRecord()
                               ? scalarNode(T)
                               : T->getRecordDecl()->isUnion() ||
                                         T->getRecordDecl()->isDynamic()
                                     ? byteNode()
                                     : recordNode(T->getRecordDecl());
    if (Member)
      Members.push_back({Member, fieldOffset(R, I)});
  }
  llvm::MDNode *Node =
      Members.empty() ? nullptr
                      : llvm::MDBuilder(Context).createTBAAStructTypeNode(
                            R->getQualifiedName(), Members);
  return RecordNodes[R] = Node;
}

llvm::MDNode *CodeGen::accessTag(QualType T, uint32_t AddrInst) {
  if (!Opts.StrictAliasing || (T && T->isRecord()))
    return nullptr;
  llvm::MDBuilder MD(Context);
  llvm::MDNode *Access = scalarNode(T);
  const MemberPath &Path = Paths[AddrInst];
  // Storage that is shared with members of other types (clang does the
  // same for a member of a union).
  if (Path.InUnion)
    return MD.createTBAAStructTagNode(byteNode(), byteNode(), 0);
  if (llvm::MDNode *Base = Path.Base ? recordNode(Path.Base) : nullptr)
    return MD.createTBAAStructTagNode(Base, Access, Path.Offset);
  return MD.createTBAAStructTagNode(Access, Access, 0);
}

//===----------------------------------------------------------------------===//
// Functions
//===----------------------------------------------------------------------===//

llvm::Constant *CodeGen::constantOf(const ConstValue *V, QualType T) {
  llvm::Type *Ty = memoryType(T);
  switch (V->TheKind) {
  case ConstValue::Zero:
    break;
  case ConstValue::Int:
    return llvm::ConstantInt::get(Ty, V->Int64);
  case ConstValue::Float:
    return llvm::ConstantFP::get(
        Ty->getContext(), parseFloatDigits(Ty->getFltSemantics(), V->Digits));
  case ConstValue::String: {
    llvm::GlobalVariable *G = getString(V->Digits);
    if (!V->Int64)
      return G;
    return llvm::ConstantExpr::getInBoundsGetElementPtr(
        B.getInt8Ty(), G, B.getInt64(V->Int64));
  }
  case ConstValue::Function:
    return getFunction(V->Fn);
  case ConstValue::Address: {
    llvm::Constant *Object;
    QualType ObjectType;
    if (const StaticLocalRef *S = V->Static) {
      Object = getStatic(*S);
      ObjectType = S->Object ? S->Object : S->Ty;
    } else if (V->Temporary) {
      Object = getTemporary(V->Var);
      ObjectType = V->Var->getTemporaryType();
    } else {
      Object = getGlobal(V->Var);
      ObjectType = V->Var->getType();
    }
    uint64_t Offset = offsetOfPath(ObjectType, V->Path, V->Int64 != 0);
    if (!Offset)
      return Object;
    return llvm::ConstantExpr::getInBoundsGetElementPtr(
        B.getInt8Ty(), Object, B.getInt64(Offset));
  }
  case ConstValue::Object: {
    // In read-only data, as clang puts the place of a source_location.
    llvm::Constant *G =
        getConstObject(V->Members[0], V->ObjectType, "__const.object");
    uint64_t Offset = offsetOfPath(V->ObjectType, V->Path, V->Int64 != 0);
    if (!Offset)
      return G;
    return llvm::ConstantExpr::getInBoundsGetElementPtr(B.getInt8Ty(), G,
                                                        B.getInt64(Offset));
  }
  case ConstValue::Aggregate: {
    if (T->isArray())
      return arrayConstant(V, T);
    const RecordDecl *R = T->getRecordDecl();
    TablePointers Tables = tablePointersOf(R);
    return recordConstant(V, R, false, &Tables);
  }
  case ConstValue::Union: {
    // The member it holds at the start, then zero.
    const RecordDecl *R = T->getRecordDecl();
    if (V->Members.empty())
      break;
    const FieldDecl *F = R->getFields()[V->Int64];
    llvm::Constant *Held = fieldConstant(V->Members[0], F);
    return packConstant({{0, Held}}, getRecordLayout(R).Size);
  }
  }
  return llvm::Constant::getNullValue(Ty);
}

llvm::Constant *CodeGen::packConstant(
    llvm::ArrayRef<std::pair<uint64_t, llvm::Constant *>> Parts,
    uint64_t Size) {
  const llvm::DataLayout &DL = M->getDataLayout();
  llvm::SmallVector<llvm::Constant *, 8> Elements;
  uint64_t At = 0;
  auto Gap = [&](uint64_t To) {
    if (To > At)
      Elements.push_back(llvm::Constant::getNullValue(
          llvm::ArrayType::get(B.getInt8Ty(), To - At)));
    At = std::max(At, To);
  };
  for (auto [Offset, C] : Parts) {
    uint64_t N = DL.getTypeAllocSize(C->getType());
    if (N == 0)
      continue;
    Gap(Offset);
    Elements.push_back(C);
    At = Offset + N;
  }
  Gap(Size);
  return llvm::ConstantStruct::getAnon(Context, Elements, /*Packed=*/true);
}

CodeGen::TablePointers CodeGen::tablePointersOf(const RecordDecl *R) {
  TablePointers Tables;
  if (R->isUnion() || (!R->isPolymorphic() && !R->hasVirtualBases()))
    return Tables;
  SubobjectGraph G(R);
  llvm::SmallVector<int, 4> VPtrs;
  G.vptrNodes(VPtrs);
  for (int N : VPtrs)
    if (tableNode(G, 0, G, N) == N)
      Tables[G.offset(N)] = getVTable(R, N);
  return Tables;
}

uint64_t CodeGen::offsetOfPath(QualType T, llvm::ArrayRef<uint32_t> Path,
                               bool PastEnd) {
  uint64_t Offset = 0;
  QualType Ty = T->isReference() ? T->getReferent() : T;
  for (uint32_t Step : Path) {
    if (Ty->isArray()) {
      Ty = Ty->getElementType();
      Offset += Step * getLayout(Ty).Size;
      continue;
    }
    const RecordDecl *R = Ty->getRecordDecl();
    const RecordLayout &L = getRecordLayout(R);
    llvm::ArrayRef<FieldDecl *> Fields = R->getFields();
    if (Step >= Fields.size()) { // a virtual base of a whole object
      llvm::SmallVector<const RecordDecl *, 4> Virtual;
      R->getVirtualBases(Virtual);
      const RecordDecl *V = Virtual[Step - Fields.size()];
      Offset += L.getVBaseOffset(V);
      Ty = V->getType();
      continue;
    }
    if (!R->isUnion())
      Offset += L.FieldOffsets[Step];
    Ty = Fields[Step]->getType();
  }
  if (PastEnd)
    Offset += getLayout(Ty).Size;
  return Offset;
}

llvm::Constant *CodeGen::fieldConstant(const ConstValue *V, const FieldDecl *F,
                                       const TablePointers *Tables,
                                       uint64_t At) {
  QualType FT = F->getType();
  if (F->isBase())
    // Without its tail padding.
    return recordConstant(V, FT->getRecordDecl(), true, Tables, At);
  if (F->isNoUniqueAddress() && FT->isRecord()) {
    // An object of its own, without its tail padding.
    TablePointers Own = tablePointersOf(FT->getRecordDecl());
    return recordConstant(V, FT->getRecordDecl(), true, &Own);
  }
  return constantOf(V, FT);
}

llvm::Constant *CodeGen::arrayConstant(const ConstValue *V, QualType T) {
  QualType Elem = T->getElementType();
  llvm::Type *ElemTy = memoryType(Elem);
  auto *ArrTy = llvm::ArrayType::get(ElemTy, T->getArraySize());
  llvm::SmallVector<llvm::Constant *, 16> Items;
  bool Same = true;
  for (const ConstValue *Item : V->Members) {
    Items.push_back(constantOf(Item, Elem));
    Same &= Items.back()->getType() == ElemTy;
  }
  if (Same)
    return llvm::ConstantArray::get(ArrTy, Items);
  // Elements that are or hold unions: each at its place.
  uint64_t Step = M->getDataLayout().getTypeAllocSize(ElemTy);
  llvm::SmallVector<std::pair<uint64_t, llvm::Constant *>, 16> Parts;
  for (size_t I = 0; I != Items.size(); ++I)
    Parts.push_back({I * Step, Items[I]});
  return packConstant(Parts, Step * Items.size());
}

llvm::Constant *CodeGen::recordConstant(const ConstValue *V,
                                        const RecordDecl *R, bool AsBase,
                                        const TablePointers *Tables,
                                        uint64_t At) {
  // Copy the element out: the calls below may grow the caches.
  const LoweredRecord Lowered = lowerRecord(R, AsBase);
  llvm::StructType *Ty = Lowered.Ty;
  // The gaps are zero.
  llvm::SmallVector<llvm::Constant *, 8> Elements;
  for (llvm::Type *E : Ty->elements())
    Elements.push_back(llvm::Constant::getNullValue(E));
  if (Lowered.VPtrElement >= 0 && Tables)
    if (llvm::Constant *Table = Tables->lookup(At))
      Elements[Lowered.VPtrElement] = Table;
  llvm::ArrayRef<FieldDecl *> Fields = R->getFields();
  if (V->TheKind == ConstValue::Zero)
    return llvm::ConstantStruct::get(Ty, Elements);
  const RecordLayout &L = getRecordLayout(R);
  bool Same = true;
  for (size_t I = 0; I != Fields.size(); ++I) {
    int E = Lowered.FieldElements[I];
    if (E < 0)
      continue;
    Elements[E] = fieldConstant(V->Members[I], Fields[I], Tables,
                                At + L.FieldOffsets[I]);
    Same &= Elements[E]->getType() == Ty->getElementType(E);
  }
  // The virtual bases of a whole object, after its members in the value.
  llvm::SmallVector<const RecordDecl *, 4> Virtual;
  if (!AsBase)
    R->getVirtualBases(Virtual);
  for (size_t K = 0; K != Virtual.size(); ++K) {
    int E = Lowered.VBaseElements[K];
    if (E < 0 || Fields.size() + K >= V->Members.size())
      continue;
    Elements[E] = recordConstant(V->Members[Fields.size() + K], Virtual[K],
                                 true, Tables,
                                 At + L.getVBaseOffset(Virtual[K]));
    Same &= Elements[E]->getType() == Ty->getElementType(E);
  }
  if (Same)
    return llvm::ConstantStruct::get(Ty, Elements);
  // A member is or holds a union: each element at its place.
  const llvm::StructLayout *SL = M->getDataLayout().getStructLayout(Ty);
  llvm::SmallVector<std::pair<uint64_t, llvm::Constant *>, 8> Parts;
  for (size_t E = 0; E != Elements.size(); ++E)
    Parts.push_back({SL->getElementOffset(E), Elements[E]});
  return packConstant(Parts, SL->getSizeInBytes());
}

/// The variable Name of the type of its value Init: Placeholder, made
/// first so that the value can hold the variable's own address, or one
/// that takes its place.
static llvm::GlobalVariable *settle(llvm::GlobalVariable *Placeholder,
                                    llvm::Constant *Init) {
  if (Init->getType() == Placeholder->getValueType()) {
    Placeholder->setInitializer(Init);
    return Placeholder;
  }
  auto *G = new llvm::GlobalVariable(
      *Placeholder->getParent(), Init->getType(), Placeholder->isConstant(),
      Placeholder->getLinkage(), Init, "", Placeholder);
  G->takeName(Placeholder);
  G->setAlignment(Placeholder->getAlign());
  Placeholder->replaceAllUsesWith(G);
  Placeholder->eraseFromParent();
  return G;
}

llvm::GlobalVariable *CodeGen::getGlobal(const VarDecl *V) {
  std::string Name = getSymbolName(V);
  if (llvm::GlobalVariable *Existing = M->getNamedGlobal(Name))
    return Existing;
  QualType T = V->getType();
  // A constinit variable, and a constant whose class has a 'mutable'
  // member, can be changed, so they are not put in read-only memory.
  // Every module that uses one makes it, and the linker keeps one: the
  // program has one object, as for a C++ inline variable. A reference
  // holds the address of the object it is bound to.
  bool IsReference = T->isReference();
  auto *G = new llvm::GlobalVariable(
      *M, IsReference ? B.getPtrTy() : memoryType(T),
      /*isConstant=*/V->isConstexpr() && (IsReference || !hasMutableMember(T)),
      llvm::GlobalValue::LinkOnceODRLinkage, nullptr, Name);
  G->setAlignment(IsReference ? M->getDataLayout().getPointerABIAlignment(0)
                              : llvm::Align(getLayout(T).Align));
  // The initializer's type is the type's own unless the value is or holds
  // a union (packConstant).
  G = settle(G, constantOf(V->getValue(), T));
  if (Debug)
    Debug->declareGlobal(V, G);
  return G;
}

llvm::GlobalVariable *CodeGen::getTemporary(const VarDecl *V) {
  std::string Name = getSymbolName(V) + ".temp";
  if (llvm::GlobalVariable *Existing = M->getNamedGlobal(Name))
    return Existing;
  QualType T = V->getTemporaryType();
  // A const temporary cannot be changed (Sema::referenceValue).
  bool IsConstant = T.isConst() && !hasMutableMember(T);
  auto *G = new llvm::GlobalVariable(*M, memoryType(T), IsConstant,
                                     llvm::GlobalValue::LinkOnceODRLinkage,
                                     nullptr, Name);
  G->setAlignment(llvm::Align(getLayout(T).Align));
  return settle(G, constantOf(V->getTemporaryValue(), T));
}

bool CodeGen::scalarsOf(QualType T, uint64_t Offset, Pieces &Scalars) {
  // More than this never fits in the registers.
  if (Scalars.size() > 16)
    return false;
  if (T->isArray()) {
    uint64_t Size = getLayout(T->getElementType()).Size;
    for (uint64_t I = 0; I != T->getArraySize(); ++I)
      if (!scalarsOf(T->getElementType(), Offset + I * Size, Scalars))
        return false;
    return true;
  }
  if (!T->isRecord()) {
    Scalars.push_back({memoryType(T), Offset});
    return true;
  }
  const RecordDecl *R = T->getRecordDecl();
  if (R->isUnion())
    return false;
  for (size_t I = 0; I != R->getFields().size(); ++I) {
    const FieldDecl *F = R->getFields()[I];
    if (!F->takesNoRoom() &&
        !scalarsOf(F->getType(), Offset + fieldOffset(R, I), Scalars))
      return false;
  }
  return true;
}

// The bytes of a class can move to a register and back only when copying
// the bytes copies the object. That leaves out every class that has to
// know where it is. Up to four floating-point numbers of one type go in
// their own registers, as C++ does on arm64; anything else of up to 16 bytes goes
// in one or two, eight bytes in each. A pointer stays a pointer, so that
// the optimizer still knows what it points into.
bool CodeGen::inRegisters(QualType T, Pieces &Bytes) {
  constexpr uint64_t Register = 8;
  if (!kir::passedByAddress(T) || !T->getRecordDecl()->isMade() ||
      !T->getRecordDecl()->isTriviallyCopyable())
    return false;
  if (isEmptyClass(T))
    return true; // nothing to pass
  // std::simd::vec: whole, as one vector. In pieces it would stay in
  // pieces after inlining, and be put together at each use. LLVM takes as
  // many registers as the machine needs.
  if (const FieldDecl *F = T->getRecordDecl()->getArrayStorage();
      F && F->isLanes()) {
    QualType Array = F->getType();
    Bytes.push_back({llvm::FixedVectorType::get(
                         memoryType(Array->getElementType()),
                         unsigned(Array->getArraySize())),
                     0});
    return true;
  }
  // Without the bytes at the end that another object may use.
  uint64_t Size = getBaseLayout(T->getRecordDecl()).Size;
  if (Size > 4 * Register)
    return false;
  Pieces Scalars;
  bool Known = scalarsOf(T, 0, Scalars) && !Scalars.empty();
  if (Known && Scalars.size() <= 4 && Scalars[0].Ty->isFloatingPointTy() &&
      llvm::all_of(Scalars, [&](const Piece &P) {
        return P.Ty == Scalars[0].Ty;
      })) {
    Bytes = std::move(Scalars);
    return true;
  }
  if (Size > 2 * Register)
    return false;
  for (uint64_t At = 0; At < Size; At += Register) {
    uint64_t Width = std::min(Register, Size - At);
    llvm::Type *Ty = B.getIntNTy(Width * 8);
    if (Known)
      for (const Piece &P : Scalars)
        if (P.Offset == At && Width == Register &&
            (P.Ty->isPointerTy() || P.Ty->isDoubleTy()))
          Ty = P.Ty;
    Bytes.push_back({Ty, At});
  }
  return true;
}

void CodeGen::placeValues(Signature &Sig) {
  const kir::Convention &C = Sig.Conv;
  Sig.Values.resize(C.firstParam() + Sig.Params.size());
  if (C.ResultAddr)
    Sig.result().InRegisters = inRegisters(Sig.Ret, Sig.result().Bytes);
  for (unsigned I = 0; I != Sig.Params.size(); ++I) {
    Signature::Passed &P = Sig.Values[C.firstParam() + I];
    P.InRegisters = inRegisters(Sig.Params[I], P.Bytes);
  }
  unsigned Arg = 0;
  for (Signature::Passed &P : Sig.Values) {
    P.Arg = Arg;
    if (!Sig.returnsInRegisters() || &P != &Sig.result())
      Arg += P.size();
  }
}

CodeGen::Signature CodeGen::signatureOf(const FunctionDecl *F,
                                        bool BaseVariant) {
  Signature Sig;
  Sig.Ret = F->getReturnType();
  for (const ParamDecl *P : F->getParams())
    Sig.Params.push_back(P->getType());
  Sig.This = F->isMethod() ? F->getParent() : nullptr;
  Sig.Conv = kir::Convention::of(F, BaseVariant);
  placeValues(Sig);
  return Sig;
}

CodeGen::Signature CodeGen::signatureOf(const FunctionType *F) {
  Signature Sig;
  Sig.Ret = F->getReturnType();
  Sig.Params.append(F->getParams().begin(), F->getParams().end());
  Sig.Conv = kir::Convention::of(F);
  placeValues(Sig);
  return Sig;
}

llvm::Type *CodeGen::registersType(const Pieces &Bytes) {
  if (Bytes.empty())
    return B.getVoidTy();
  if (Bytes.size() == 1)
    return Bytes[0].Ty;
  llvm::SmallVector<llvm::Type *, 4> Types;
  for (const Piece &P : Bytes)
    Types.push_back(P.Ty);
  return llvm::StructType::get(Context, Types);
}

// The values a function is called with, in the order of kir::Convention.
llvm::FunctionType *CodeGen::functionType(const Signature &Sig) {
  const kir::Convention &C = Sig.Conv;
  llvm::SmallVector<llvm::Type *, 8> ParamTypes(
      C.firstParam() - Sig.returnsInRegisters(), B.getPtrTy());
  for (unsigned I = 0; I != Sig.Params.size(); ++I) {
    QualType P = Sig.Params[I];
    const Signature::Passed &V = Sig.Values[C.firstParam() + I];
    if (V.InRegisters)
      for (const Piece &Part : V.Bytes)
        ParamTypes.push_back(Part.Ty);
    else
      ParamTypes.push_back(kir::passedByAddress(P) ? B.getPtrTy()
                                                   : valueType(P));
  }
  llvm::Type *RetTy = Sig.returnsInRegisters()
                          ? registersType(Sig.result().Bytes)
                      : C.ResultAddr ? B.getVoidTy()
                                     : valueType(Sig.Ret);
  return llvm::FunctionType::get(RetTy, ParamTypes, C.Variadic);
}

llvm::Value *CodeGen::placeOf(const Piece &P, llvm::Value *Addr) {
  return P.Offset ? B.CreateInBoundsPtrAdd(Addr, B.getInt64(P.Offset)) : Addr;
}

void CodeGen::loadPieces(const Pieces &Bytes, llvm::Value *Addr,
                         uint64_t Align,
                         llvm::SmallVectorImpl<llvm::Value *> &Out) {
  for (const Piece &P : Bytes)
    Out.push_back(B.CreateAlignedLoad(
        P.Ty, placeOf(P, Addr),
        llvm::commonAlignment(llvm::Align(Align), P.Offset)));
}

void CodeGen::storePieces(const Pieces &Bytes,
                          llvm::ArrayRef<llvm::Value *> Values,
                          llvm::Value *Addr, uint64_t Align) {
  for (auto [P, V] : llvm::zip_equal(Bytes, Values))
    B.CreateAlignedStore(
        V, placeOf(P, Addr),
        llvm::commonAlignment(llvm::Align(Align), P.Offset));
}

llvm::AllocaInst *CodeGen::createSlot(QualType T, const llvm::Twine &Name) {
  llvm::AllocaInst *Slot = B.CreateAlloca(memoryType(T), nullptr, Name);
  // A packed struct has no alignment of its own.
  if (T && T->isRecord())
    Slot->setAlignment(
        std::max(Slot->getAlign(), llvm::Align(getLayout(T).Align)));
  return Slot;
}

llvm::Value *CodeGen::emitCall(const Signature &Sig, llvm::Value *Callee,
                               llvm::ArrayRef<llvm::Value *> Values) {
  const kir::Convention &C = Sig.Conv;
  llvm::SmallVector<llvm::Value *, 8> Args;
  for (unsigned I = 0; I != Values.size(); ++I) {
    // What comes after the parameters goes to the "..." of a C function.
    if (I >= Sig.Values.size() || !Sig.Values[I].InRegisters)
      Args.push_back(Values[I]);
    else if (I >= C.firstParam())
      loadPieces(Sig.Values[I].Bytes, Values[I],
                 getLayout(Sig.Params[I - C.firstParam()]).Align, Args);
  }
  llvm::CallInst *Call = B.CreateCall(functionType(Sig), Callee, Args);
  // The attributes have to be repeated at the call.
  auto *Fn = llvm::dyn_cast<llvm::Function>(Callee);
  Call->setAttributes(Fn ? Fn->getAttributes() : attributesOf(Sig));
  if (!Sig.returnsInRegisters())
    return Call;
  const Pieces &Bytes = Sig.result().Bytes;
  llvm::SmallVector<llvm::Value *, 4> Parts;
  if (Bytes.size() == 1)
    Parts.push_back(Call);
  else
    for (unsigned I = 0; I != Bytes.size(); ++I)
      Parts.push_back(B.CreateExtractValue(Call, I));
  storePieces(Bytes, Parts, Values[C.resultIndex()],
              getLayout(Sig.Ret).Align);
  return nullptr;
}

void CodeGen::receiveValues(const Signature &Sig) {
  const kir::Convention &C = Sig.Conv;
  Received.clear();
  for (unsigned I = 0; I != Sig.Values.size(); ++I) {
    const Signature::Passed &V = Sig.Values[I];
    if (!V.InRegisters) {
      Received.push_back(CurFn->getArg(V.Arg));
      continue;
    }
    if (I < C.firstParam()) { // the result: Op::Return reads it
      Received.push_back(createSlot(Sig.Ret, "result"));
      continue;
    }
    QualType T = Sig.Params[I - C.firstParam()];
    llvm::Value *Slot = createSlot(T, "param");
    llvm::SmallVector<llvm::Value *, 4> Parts;
    for (unsigned K = 0; K != V.Bytes.size(); ++K)
      Parts.push_back(CurFn->getArg(V.Arg + K));
    storePieces(V.Bytes, Parts, Slot, getLayout(T).Align);
    Received.push_back(Slot);
  }
}

// The attributes are part of how a function is called, so a call through
// a pointer repeats them as a direct call does.
llvm::AttributeList CodeGen::attributesOf(const Signature &Sig) {
  llvm::AttributeList Attrs;
  const kir::Convention &C = Sig.Conv;
  if (C.ResultAddr && !Sig.returnsInRegisters()) {
    Attrs = Attrs.addParamAttribute(
        Context, C.resultIndex(),
        llvm::Attribute::getWithStructRetType(Context, memoryType(Sig.Ret)));
    Attrs = Attrs.addParamAttribute(Context, C.resultIndex(),
                                    llvm::Attribute::NoAlias);
  }
  // Kern has no exceptions: no call ever unwinds.
  Attrs = Attrs.addFnAttribute(Context, llvm::Attribute::NoUnwind);
  // 'this' and references always stand for an object: the address is not
  // null, suitably aligned, and that many bytes can be read there. Not
  // for a class without data: a member that takes no room may be at the
  // end of the object it is in (FieldDecl::takesNoRoom).
  auto ObjectAttrs = [&](QualType T) {
    llvm::AttrBuilder Object(Context);
    Object.addAttribute(llvm::Attribute::NonNull);
    // Nor for one made from a template that nothing has looked into: no code
    // of this program reads it.
    if (T->isVoid() || (T->isRecord() && !T->getRecordDecl()->isMade()) ||
        isEmptyClass(T))
      return Object;
    // A base of a bigger object has its virtual bases elsewhere.
    TypeLayout L = T->isRecord() ? getBaseLayout(T->getRecordDecl())
                                 : getLayout(T);
    Object.addDereferenceableAttr(L.Size);
    Object.addAlignmentAttr(L.Align);
    return Object;
  };
  // The VTT is the address of pointers, nothing to say about it.
  if (Sig.This)
    Attrs = Attrs.addParamAttributes(Context, Sig.Values[C.thisIndex()].Arg,
                                     ObjectAttrs(Sig.This->getType()));
  unsigned FirstParam = C.firstParam();
  if (Sig.Ret->isReference())
    Attrs = Attrs.addRetAttributes(Context,
                                   ObjectAttrs(Sig.Ret->getReferent()));

  // Integers narrower than a register must say how they are extended; some
  // C ABIs (arm64 on macOS, for one) let the callee rely on it.
  auto ExtAttr = [](QualType T) {
    T = getRepresentation(T);
    if (T->isReference())
      return llvm::Attribute::None;
    if (T->isBool() || T->isChar() ||
        (T->isInteger() && T->getIntegerWidth() < 32))
      return T->isSignedInteger() ? llvm::Attribute::SExt
                                  : llvm::Attribute::ZExt;
    return llvm::Attribute::None;
  };
  if (auto A = ExtAttr(Sig.Ret); A != llvm::Attribute::None)
    Attrs = Attrs.addRetAttribute(Context, A);
  for (unsigned I = 0; I != Sig.Params.size(); ++I) {
    QualType P = Sig.Params[I];
    unsigned Arg = Sig.Values[FirstParam + I].Arg;
    if (auto A = ExtAttr(P); A != llvm::Attribute::None)
      Attrs = Attrs.addParamAttribute(Context, Arg, A);
    if (P->isReference())
      Attrs = Attrs.addParamAttributes(Context, Arg,
                                       ObjectAttrs(P->getReferent()));
  }
  return Attrs;
}

llvm::Function *CodeGen::getFunction(const FunctionDecl *F) {
  std::string Name = getSymbolName(F);
  if (llvm::Function *Existing = M->getFunction(Name))
    return Existing;

  Signature Sig = signatureOf(F);
  auto *Fn = llvm::Function::Create(functionType(Sig),
                                    llvm::Function::ExternalLinkage, Name,
                                    M.get());
  Fn->setAttributes(attributesOf(Sig));
  // A function made from a template belongs to no module in particular:
  // every module that uses one has a copy, and the linker keeps one
  // (spec §8.1).
  if (F->isMadeByUsers() &&
      (F->getBody() || F->isSynthesized() || F->isClosureConversion()))
    Fn->setLinkage(llvm::Function::LinkOnceODRLinkage);
  if (F->isNoreturn()) {
    // std::panic and the like. Cold: the code that leads to a call is
    // moved out of the way of the code that does not.
    Fn->addFnAttr(llvm::Attribute::NoReturn);
    Fn->addFnAttr(llvm::Attribute::Cold);
  }
  nameArgs(Fn, F, Sig);
  return Fn;
}

void CodeGen::nameArgs(llvm::Function *Fn, const FunctionDecl *F,
                       const Signature &Sig) {
  const kir::Convention &C = Sig.Conv;
  auto Name = [&](unsigned Index, const llvm::Twine &What) {
    const Signature::Passed &V = Sig.Values[Index];
    for (unsigned I = 0; I != V.size(); ++I)
      Fn->getArg(V.Arg + I)
          ->setName(V.size() == 1 ? What : What + "." + llvm::Twine(I));
  };
  if (C.ResultAddr && !Sig.returnsInRegisters())
    Name(C.resultIndex(), "result");
  if (C.This)
    Name(C.thisIndex(), "this");
  if (C.VTT)
    Name(C.vttIndex(), "vtt");
  for (unsigned I = 0; I != F->getParams().size(); ++I)
    if (!F->getParams()[I]->getName().empty())
      Name(C.firstParam() + I, F->getParams()[I]->getName());
}

llvm::Function *CodeGen::getBaseVariant(const FunctionDecl *F) {
  llvm::Function *Whole = getFunction(F);
  std::string Name = Whole->getName().str() + "$base";
  if (llvm::Function *Existing = M->getFunction(Name))
    return Existing;
  // The same parameters, with the VTT after 'this' (kir::Convention).
  Signature Sig = signatureOf(F, /*BaseVariant=*/true);
  auto *Fn = llvm::Function::Create(functionType(Sig), Whole->getLinkage(),
                                    Name, M.get());
  Fn->setAttributes(attributesOf(Sig));
  nameArgs(Fn, F, Sig);
  return Fn;
}

llvm::MDNode *CodeGen::branchWeights(const kir::Function &F,
                                     llvm::ArrayRef<uint32_t> Targets) {
  // Each step is the 2000 to 1 that LLVM takes "expected" to mean.
  constexpr uint32_t Unlikely = 1, Unmarked = 2000, Likely = 2000 * 2000;
  llvm::SmallVector<uint32_t, 8> Weights;
  bool Differ = false;
  for (uint32_t Target : Targets) {
    Likelihood H = F.getHint({Target});
    Weights.push_back(H == Likelihood::Likely     ? Likely
                      : H == Likelihood::Unlikely ? Unlikely
                                                  : Unmarked);
    Differ |= Weights.back() != Weights.front();
  }
  return Differ ? llvm::MDBuilder(Context).createBranchWeights(Weights)
                : nullptr;
}

void CodeGen::emitFunction(const kir::Function &F) {
  const FunctionDecl *Decl = F.getDecl();
  TrapBlock = nullptr;
  Values.assign(F.getNumInsts(), nullptr);
  Paths.assign(F.getNumInsts(), MemberPath());
  if (const StaticLocalRef *S = F.getExitOf()) {
    CurFn = getStaticExit(*S);
    CurSig = Signature();
  } else {
    CurFn = F.isBaseVariant() ? getBaseVariant(Decl) : getFunction(Decl);
    // Only here, where the function gets its body: no other module can
    // call it (spec §2.7), so the symbol stays in this object file and
    // the optimizer is free to inline every call and drop the function.
    if ((Decl->isInternal() || Decl->isInLocalType()) &&
        !Decl->isMadeByUsers()) {
      CurFn->setLinkage(llvm::Function::InternalLinkage);
      // What C++ says with "static inline": a helper of this module may be
      // somewhat bigger than another function and still be inlined.
      CurFn->addFnAttr(llvm::Attribute::InlineHint);
    }

    // The definition's parameter names win over the declaration's.
    CurSig = signatureOf(Decl, F.isBaseVariant());
    nameArgs(CurFn, Decl, CurSig);
  }

  // Only the blocks control can reach, each after the blocks that lead to
  // it, so a value is always generated before it is used.
  std::vector<kir::Block> Order = F.getBlockOrder();
  std::vector<llvm::BasicBlock *> Blocks(F.getNumBlocks());
  for (kir::Block Blk : Order)
    Blocks[Blk.Id] =
        llvm::BasicBlock::Create(Context, F.getBlock(Blk).Name, CurFn);

  // All stack slots go to the top of the entry block. That is where LLVM's
  // mem2reg pass looks for them when it turns variables into SSA values,
  // and it keeps a variable declared in a loop from growing the stack on
  // every iteration.
  B.SetInsertPoint(Blocks[Order.front().Id]);
  B.SetCurrentDebugLocation({});
  const kir::DebugInfo *Info = Debug ? F.getDebugInfo() : nullptr;
  // The variables of each block, in the order they appear.
  llvm::DenseMap<uint32_t, llvm::SmallVector<const kir::DebugInfo::Variable *>>
      Variables;
  if (Info) {
    Debug->startFunction(F, CurFn);
    for (const kir::DebugInfo::Variable &V : Info->Variables)
      if (V.Addr)
        Variables[V.At].push_back(&V);
  }
  receiveValues(CurSig); // none for the exit of a static variable
  llvm::SmallVector<llvm::Value *, 4> ZeroedSlots;
  for (kir::Block Blk : Order)
    for (uint32_t Id : F.getBlock(Blk).Insts) {
      const kir::Inst &I = F.getInst({Id});
      if (I.Opcode != Op::Slot)
        continue;
      if (I.Flags & kir::SlotResult) {
        Values[Id] = Received[kir::Convention::resultIndex()];
        continue;
      }
      Values[Id] = createSlot(F.getType(I.Ty), F.getString(I.A));
      if (I.Flags & kir::SlotZeroed)
        ZeroedSlots.push_back(Values[Id]);
    }
  for (llvm::Value *Slot : ZeroedSlots)
    B.CreateStore(
        llvm::Constant::getNullValue(
            llvm::cast<llvm::AllocaInst>(Slot)->getAllocatedType()),
        Slot);

  // Where each block ends. A check that can stop the program splits a
  // block in two, and an edge out of the block starts in the second half.
  std::vector<llvm::BasicBlock *> Ends(F.getNumBlocks());
  llvm::SmallVector<std::pair<llvm::PHINode *, const kir::Inst *>, 8> Phis;

  for (kir::Block Blk : Order) {
    B.SetInsertPoint(Blocks[Blk.Id]);
    llvm::ArrayRef<const kir::DebugInfo::Variable *> Next;
    if (auto It = Variables.find(Blk.Id); It != Variables.end())
      Next = It->second;
    uint32_t Number = 0;
    for (uint32_t Id : F.getBlock(Blk).Insts) {
      const kir::Inst &I = F.getInst({Id});
      if (Info) {
        for (; !Next.empty() && Next.front()->Before <= Number;
             Next = Next.drop_front())
          Debug->declare(*Next.front(), Values[Next.front()->Addr], B);
        ++Number;
        B.SetCurrentDebugLocation(Debug->locationOf(Id));
      }
      switch (I.Opcode) {
      case Op::Slot:
        // Made above; the object begins here. A zeroed slot is in use
        // from the start of the call, so it has no markers.
        // The storage of the result is the caller's.
        if (Opts.LifetimeMarkers &&
            !(I.Flags & (kir::SlotZeroed | kir::SlotResult)))
          B.CreateLifetimeStart(Values[Id]);
        break;
      case Op::Phi: {
        // The values that arrive may not exist yet: filled in below.
        auto *Phi = B.CreatePHI(valueType(F.getType(I.Ty)), I.B);
        Phis.push_back({Phi, &I});
        Values[Id] = Phi;
        break;
      }
      case Op::Jump:
        B.CreateBr(Blocks[I.A]);
        break;
      case Op::Branch:
        B.CreateCondBr(Values[I.A], Blocks[I.B], Blocks[I.C],
                       branchWeights(F, {I.B, I.C}));
        break;
      case Op::Switch: {
        llvm::ArrayRef<uint32_t> Ops = F.getOperands(I.B, 1 + I.C * 2);
        auto *Ty = llvm::cast<llvm::IntegerType>(valueType(F.getType(I.Ty)));
        llvm::SmallVector<uint32_t, 8> Targets{Ops[0]};
        for (unsigned C = 0; C != I.C; ++C)
          Targets.push_back(Ops[2 + C * 2]);
        llvm::SwitchInst *Sw = B.CreateSwitch(Values[I.A], Blocks[Ops[0]], I.C,
                                              branchWeights(F, Targets));
        for (unsigned C = 0; C != I.C; ++C)
          Sw->addCase(llvm::ConstantInt::get(Ty, F.getInt(Ops[1 + C * 2])),
                      Blocks[Ops[2 + C * 2]]);
        break;
      }
      default:
        Values[Id] = emitInst(F, I);
        if (I.Opcode == Op::Decay)
          Paths[Id] = Paths[I.A]; // the same place
        if (I.Opcode == Op::Field) {
          // The member of a member continues the path of the outer one.
          const RecordDecl *R = F.getType(I.Ty)->getRecordDecl();
          const MemberPath &Outer = Paths[I.A];
          // As in recordNode: one with a pointer to a table is not
          // described.
          if (R->isUnion() || R->isDynamic() || Outer.InUnion) {
            Paths[Id].InUnion = true;
          } else {
            uint64_t Offset = fieldOffset(R, I.B);
            Paths[Id] = Outer.Base
                            ? MemberPath{Outer.Base, Outer.Offset + Offset}
                            : MemberPath{R, Offset};
          }
        }
        break;
      }
    }
    Ends[Blk.Id] = B.GetInsertBlock();
  }

  for (auto [Phi, I] : Phis) {
    llvm::ArrayRef<uint32_t> Edges = F.getOperands(I->A, I->B * 2);
    for (unsigned E = 0; E != I->B; ++E)
      if (llvm::BasicBlock *From = Ends[Edges[E * 2 + 1]]) // reachable
        Phi->addIncoming(Values[Edges[E * 2]], From);
  }

  if (Info) {
    B.SetCurrentDebugLocation({});
    for (const kir::DebugInfo::Variable &V : Info->Variables)
      if (!V.Addr)
        if (llvm::GlobalVariable *G =
                M->getNamedGlobal(getSymbolName(F.getStatic(V.Static))))
          Debug->declareStatic(V, G);
  }

  // Keep the rarely taken trap block out of the middle of the function.
  if (TrapBlock)
    TrapBlock->moveAfter(&CurFn->back());
}

llvm::Value *CodeGen::emitInst(const kir::Function &F, const kir::Inst &I) {
  QualType T = F.getType(I.Ty);
  // What A and B are is up to the instruction: if not values, these are not
  // used, and the number can be one that no value has.
  auto ValueOf = [&](uint32_t Id) {
    return Id < Values.size() ? Values[Id] : nullptr;
  };
  llvm::Value *A = ValueOf(I.A);
  llvm::Value *Bv = ValueOf(I.B);

  switch (I.Opcode) {
  case Op::Param:
    return Received[I.A];
  case Op::ConstInt:
    return llvm::ConstantInt::get(valueType(T), F.getInt(I.A));
  case Op::ConstFloat: {
    // Parse the digits straight into the target format.
    return llvm::ConstantFP::get(
        valueType(T), parseFloatDigits(valueType(T)->getFltSemantics(),
                                       F.getString(I.A)));
  }
  case Op::ConstNull:
    return llvm::ConstantPointerNull::get(B.getPtrTy());
  case Op::Consteval:
    // The program runs after it is compiled.
    return B.getFalse();
  case Op::String:
    // A private constant array with a terminating NUL.
    return getString(F.getString(I.A));
  case Op::Global:
    return I.Flags == kir::GlobalTemporary ? getTemporary(F.getGlobal(I.A))
                                           : getGlobal(F.getGlobal(I.A));
  case Op::LocalConst:
    llvm_unreachable("a local constant outside a constant expression "
                     "(kir::verify)");
  case Op::Unknown:
    llvm_unreachable("an unknown object outside a constant expression "
                     "(kir::verify)");
  case Op::Static:
    return getStatic(F.getStatic(I.A));
  case Op::ConstObject:
    return getConstObject(F.getConstant(I.A));
  case Op::StaticBegin:
    return emitStaticBegin(F.getStatic(I.A));
  case Op::StaticDone:
    B.CreateCall(getStaticDone(), {getStaticGuard(F.getStatic(I.A)),
                                   B.getInt1(!(I.Flags & kir::StaticGivenUp))});
    return nullptr;
  case Op::AtExit:
    // In the C library: run at exit, the last registered first.
    B.CreateCall(getLibC("atexit", B.getInt32Ty(), {B.getPtrTy()}),
                 {getStaticExit(F.getStatic(I.A))});
    return nullptr;
  case Op::Function:
    // An immediate function has no code, and so no address: only code the
    // program never gets to names it, the first branch of "if consteval".
    if (const FunctionDecl *Fn = F.getCallee(I.A);
        Fn->isImmediate() || Fn->getCanonical()->isImmediate())
      return llvm::ConstantPointerNull::get(B.getPtrTy());
    return getFunction(F.getCallee(I.A));

  case Op::AtomicLoad:
  case Op::AtomicStore:
  case Op::AtomicUpdate:
  case Op::AtomicCompareExchange:
  case Op::AtomicFence:
    return emitAtomic(I, T);
  case Op::CpuCounter:
    return emitCpuCounter(kir::CpuCounter(I.Flags));
  case Op::Load:
    return emitLoad(A, T, I.A);
  case Op::Store:
    emitStore(A, Bv, T, I.B);
    return nullptr;
  case Op::Zero:
  case Op::Copy: {
    // The one byte of a class without data is nobody's: for a member
    // that takes no room it belongs to whatever comes next.
    if (isEmptyClass(T))
      return nullptr;
    // A class: its data only. The object may be a base, or a member that
    // lends its tail padding, with members of the bigger object there.
    uint64_t Size;
    llvm::Align Align;
    if (T->isRecord()) {
      const RecordLayout &L = getRecordLayout(T->getRecordDecl());
      Size = L.DataSize;
      Align = llvm::Align(L.Align);
    } else {
      const llvm::DataLayout &DL = M->getDataLayout();
      Size = DL.getTypeAllocSize(memoryType(T));
      Align = DL.getABITypeAlign(memoryType(T));
    }
    if (I.Opcode == Op::Zero)
      B.CreateMemSet(
          A, B.getInt8(0),
          (F.getInt(I.B) - 1) * getLayout(T).Size + Size, Align);
    else // memmove, not memcpy: "a = a" passes the same address twice.
      B.CreateMemMove(A, Align, Bv, Align, Size);
    return nullptr;
  }
  case Op::BitCast: {
    // The bytes of the value, padding and all, as memcpy copies them.
    // Into a class, as far as its data goes: what comes after may belong
    // to the object it is a member of.
    if (isEmptyClass(T))
      return nullptr;
    const llvm::DataLayout &DL = M->getDataLayout();
    QualType From = F.getType(I.C);
    auto AlignOf = [&](QualType Ty) {
      return Ty->isRecord()
                 ? llvm::Align(getRecordLayout(Ty->getRecordDecl()).Align)
                 : DL.getABITypeAlign(memoryType(Ty));
    };
    uint64_t Size = T->isRecord()
                        ? getRecordLayout(T->getRecordDecl()).DataSize
                        : DL.getTypeAllocSize(memoryType(T)).getFixedValue();
    B.CreateMemCpy(A, AlignOf(T), Bv, AlignOf(From), Size);
    return nullptr;
  }
  case Op::Field: {
    // A base at offset 0, null or not: the same address.
    if (I.Flags & kir::BaseKeepsNull)
      return A;
    const RecordDecl *R = T->getRecordDecl();
    if (R->isUnion()) // every member is at the start
      return A;
    const FieldDecl *Field = R->getFields()[I.B];
    int Element = lowerRecord(R, true).FieldElements[I.B];
    if (Element < 0) {
      // A member that takes no room: where the layout put it.
      uint64_t Offset = fieldOffset(R, I.B);
      return Offset == 0 ? A
                         : B.CreateInBoundsPtrAdd(A, B.getInt64(Offset),
                                                  Field->getName());
    }
    return B.CreateStructGEP(baseType(R), A, Element, Field->getName());
  }
  case Op::Reinterpret: // pointers have no types in LLVM
  case Op::Decay:       // an array starts with its first element
    return A;
  case Op::CompleteObject: {
    // The word before the first function of the table says how far the
    // object starts before the pointer to the table, at offset 0.
    llvm::Value *Table = B.CreateLoad(B.getPtrTy(), A, "vtable");
    llvm::Value *Top = B.CreateLoad(
        B.getInt64Ty(), B.CreateConstInBoundsGEP1_64(B.getInt64Ty(), Table, -1),
        "offset.to.top");
    return B.CreatePtrAdd(A, Top, "complete");
  }
  case Op::Outer: {
    // The base is inside the object, so the object starts before it.
    uint64_t Offset = fieldOffset(T->getRecordDecl(), I.B);
    return Offset == 0 ? A
                       : B.CreateInBoundsPtrAdd(
                             A, B.getInt64(-int64_t(Offset)), "outer");
  }
  case Op::Offset:
    // getelementptr scales the count by the element size. "inbounds" makes
    // leaving the object undefined, as pointer arithmetic is in C++.
    return B.CreateInBoundsGEP(memoryType(T), A, Bv);
  case Op::PtrDiff: {
    // Byte difference divided by element size.
    llvm::Value *Bytes = B.CreateSub(B.CreatePtrToInt(A, B.getInt64Ty()),
                                     B.CreatePtrToInt(Bv, B.getInt64Ty()));
    uint64_t Size = M->getDataLayout().getTypeAllocSize(memoryType(T));
    return B.CreateExactSDiv(Bytes, B.getInt64(Size));
  }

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
  case Op::Lt:
  case Op::Gt:
  case Op::Le:
  case Op::Ge:
  case Op::Eq:
  case Op::Ne:
    return compute(I.Opcode, A, Bv, T);
  case Op::Convert:
    return emitConversion(A, F.getType(I.B), T);
  case Op::Lanes:
    return emitLanes(I, F);

  case Op::Call: {
    // std's way to keep a branch a branch: an empty piece of assembly in
    // one arm, which LLVM can neither move nor run when the arm is not
    // taken. Otherwise "if (c) x += n;" becomes a select, which has to wait
    // for c; a branch lets the processor go ahead on a guess. (spec §4.5,
    // flat_map)
    if (const FunctionDecl *Keep = F.getCallee(I.A);
        Keep->getName() == "__kern_keep_branch") {
      B.CreateCall(llvm::InlineAsm::get(
          llvm::FunctionType::get(B.getVoidTy(), false), "", "",
          /*hasSideEffects=*/true));
      return nullptr;
    }
    const FunctionDecl *Decl = F.getCallee(I.A);
    // Every call of an immediate function the program gets to was computed
    // while compiling (Sema::checkImmediateCall); what is left is in the
    // first branch of "if consteval", which the program skips.
    if (Decl->isImmediate() || Decl->getCanonical()->isImmediate()) {
      B.CreateCall(llvm::Intrinsic::getOrInsertDeclaration(
          M.get(), llvm::Intrinsic::trap));
      return T && !T->isVoid() ? llvm::PoisonValue::get(valueType(T))
                               : nullptr;
    }
    llvm::Function *Callee =
        I.Flags == kir::CallBaseVariant ? getBaseVariant(Decl)
                                        : getFunction(Decl);
    Signature Sig = signatureOf(Decl, I.Flags == kir::CallBaseVariant);
    llvm::SmallVector<llvm::Value *, 8> Args;
    for (uint32_t Arg : F.getOperands(I.B, I.C))
      Args.push_back(Values[Arg]);
    if (I.Flags == kir::CallVirtual) {
      // Through the table of the object.
      llvm::Value *This = Args[Sig.Conv.thisIndex()];
      llvm::Value *Table =
          B.CreateLoad(B.getPtrTy(), This, "vtable");
      llvm::Value *Slot = B.CreateConstInBoundsGEP1_64(
          B.getPtrTy(), Table, Decl->getVTableIndex());
      llvm::Value *Target = B.CreateLoad(B.getPtrTy(), Slot, "virtual");
      return emitCall(Sig, Target, Args);
    }
    return emitCall(Sig, Callee, Args);
  }
  case Op::CallIndirect: {
    Signature Sig = signatureOf(llvm::cast<FunctionType>(F.getType(I.A).getType()));
    llvm::ArrayRef<uint32_t> Ops = F.getOperands(I.B, I.C);
    llvm::SmallVector<llvm::Value *, 8> Args;
    for (uint32_t Arg : Ops.drop_front())
      Args.push_back(Values[Arg]);
    return emitCall(Sig, Values[Ops[0]], Args);
  }
  case Op::Allocate:
    return emitAllocate(A, T);
  case Op::SetVPtr: {
    // Every pointer to a table in the whole object: its own, those of its
    // bases elsewhere than the start, and those of its virtual bases.
    const RecordDecl *R = T->getRecordDecl();
    SubobjectGraph G(R);
    llvm::SmallVector<int, 4> VPtrs;
    G.vptrNodes(VPtrs);
    for (int N : VPtrs) {
      // A virtual base that shares the pointer of another base gets that
      // one's table, which starts with its own.
      if (tableNode(G, 0, G, N) != N)
        continue;
      uint64_t At = G.offset(N);
      llvm::Value *Base = At ? B.CreateInBoundsPtrAdd(A, B.getInt64(At)) : A;
      B.CreateStore(getVTable(R, N), Base);
    }
    return nullptr;
  }
  case Op::SetVPtrVTT: {
    // The same for a base of a bigger object, with the tables its part of
    // the VTT has. Its virtual bases are where its new table says.
    const RecordDecl *R = T->getRecordDecl();
    SubobjectGraph G(R);
    llvm::SmallVector<int, 4> VPtrs;
    G.vptrNodes(VPtrs);
    llvm::SmallVector<const RecordDecl *, 4> Order;
    R->getVBaseTableOrder(Order);
    llvm::Value *Primary = nullptr;
    for (unsigned Idx = 0; Idx != VPtrs.size(); ++Idx) {
      int N = VPtrs[Idx];
      llvm::Value *Table = B.CreateLoad(
          B.getPtrTy(), B.CreateConstInBoundsGEP1_64(B.getPtrTy(), Bv, Idx),
          "vtt.table");
      if (Idx == 0)
        Primary = Table;
      int Top = N;
      while (G[Top].Parent >= 0)
        Top = G[Top].Parent;
      uint64_t At = G.offset(N) - G.offset(Top);
      llvm::Value *Base = A;
      if (Top != 0) {
        unsigned K = llvm::find(Order, G[Top].Class) - Order.begin();
        llvm::Value *Offset = B.CreateLoad(
            B.getInt64Ty(),
            B.CreateConstInBoundsGEP1_64(B.getInt64Ty(), Primary,
                                         RecordDecl::getVBaseTableIndex(K)),
            "vbase.offset");
        Base = B.CreateInBoundsPtrAdd(A, Offset, "vbase");
      }
      if (At)
        Base = B.CreateInBoundsPtrAdd(Base, B.getInt64(At));
      B.CreateStore(Table, Base);
    }
    return nullptr;
  }
  case Op::VBase: {
    const RecordDecl *R = T->getRecordDecl();
    return emitBaseConversion(B, A, R,
                              RecordDecl::classOf(R->getFields()[I.B]));
  }
  case Op::VBaseAt: {
    // In a whole object of the class: where the layout put it.
    const RecordDecl *R = T->getRecordDecl();
    llvm::SmallVector<const RecordDecl *, 4> Virtual;
    R->getVirtualBases(Virtual);
    uint64_t Offset = getRecordLayout(R).getVBaseOffset(Virtual[I.B]);
    return Offset ? B.CreateInBoundsPtrAdd(A, B.getInt64(Offset), "vbase") : A;
  }
  case Op::VTT: {
    llvm::GlobalVariable *V = getVTT(T->getRecordDecl());
    return B.CreateConstInBoundsGEP2_64(V->getValueType(), V, 0, I.B, "vtt");
  }
  case Op::End: {
    if (const kir::Inst &Slot = F.getInst({I.A}); Slot.Flags & kir::SlotResult)
      return poisonObject(A, F.getType(Slot.Ty)), nullptr;
    // KIR promises that the storage is not used again until control gets
    // back to the Slot (spec §KIR), which is what LLVM needs of
    // lifetime.end. If control never got to the Slot this time, the
    // storage is dead already and marking it dead again does nothing.
    auto *Slot = llvm::cast<llvm::AllocaInst>(A);
    if (Opts.PoisonEnded)
      B.CreateMemSet(Slot, B.getInt8(0xAA),
                     B.getInt64(*Slot->getAllocationSize(M->getDataLayout())),
                     Slot->getAlign(), /*isVolatile=*/true);
    else if (Opts.LifetimeMarkers)
      B.CreateLifetimeEnd(Slot);
    return nullptr;
  }
  case Op::IsWithinLifetime:
    // Only in code that the program never gets to (Sema): the first
    // branch of "if consteval", which it skips.
    return B.getFalse();
  case Op::Deallocate: {
    llvm::FunctionCallee Free = M->getOrInsertFunction(
        "free", llvm::FunctionType::get(B.getVoidTy(), {B.getPtrTy()}, false));
    B.CreateCall(Free, {A});
    return nullptr;
  }
  case Op::Begin:
  case Op::Activate:
  case Op::Alive:
    return nullptr;
  case Op::Finish:
    return poisonObject(A, F.getType(I.Ty)), nullptr;

  case Op::Return:
    if (I.Flags == kir::ReturnValue) {
      B.CreateRet(A);
    } else if (!CurSig.returnsInRegisters() || CurSig.result().Bytes.empty()) {
      B.CreateRetVoid();
    } else {
      llvm::SmallVector<llvm::Value *, 4> Parts;
      loadPieces(CurSig.result().Bytes,
                 Received[kir::Convention::resultIndex()],
                 getLayout(CurSig.Ret).Align, Parts);
      if (Parts.size() == 1)
        B.CreateRet(Parts[0]);
      else
        B.CreateAggregateRet(Parts);
    }
    return nullptr;
  case Op::Unreachable:
    B.CreateUnreachable();
    return nullptr;
  case Op::Trap:
    B.CreateBr(getTrapBlock());
    return nullptr;

  case Op::Invalid:
  case Op::Slot:
  case Op::Phi:
  case Op::Jump:
  case Op::Branch:
  case Op::Switch:
    break; // handled by the caller
  }
  llvm_unreachable("unknown KIR instruction");
}

//===----------------------------------------------------------------------===//
// Operations that need more than one instruction
//===----------------------------------------------------------------------===//

// An object ends in storage that stays. Nothing to do; with
// -fpoison-ended-objects, garbage, so that a read after std::destroy_at
// shows. Only the object's own bytes: as a base or a member, its tail
// padding may hold the next member.
void CodeGen::poisonObject(llvm::Value *Addr, QualType T) {
  if (!Opts.PoisonEnded || T->isVoid() || isEmptyClass(T))
    return;
  TypeLayout L =
      T->isRecord() ? getBaseLayout(T->getRecordDecl()) : getLayout(T);
  if (L.Size)
    B.CreateMemSet(Addr, B.getInt8(0xAA), B.getInt64(L.Size),
                   llvm::MaybeAlign(L.Align), /*isVolatile=*/true);
}

llvm::GlobalValue::LinkageTypes
CodeGen::staticLinkage(const StaticLocalRef &S) {
  // A function made from a template is in every module that uses it, and
  // so is a lambda's operator() that another module needs (spec §6): a
  // lambda in a function another module can call may name the variable
  // from there. Only a function no other module can call keeps it to
  // itself.
  return S.Owner->isInternal() && !S.Owner->isMadeByUsers() &&
                 !S.Owner->isInLocalType()
             ? llvm::GlobalValue::InternalLinkage
             : llvm::GlobalValue::LinkOnceODRLinkage;
}

llvm::GlobalVariable *CodeGen::getStatic(const StaticLocalRef &S) {
  std::string Name = getSymbolName(S);
  if (llvm::GlobalVariable *Existing = M->getNamedGlobal(Name))
    return Existing;
  llvm::Type *Ty;
  llvm::Align Align;
  if (S.Object) {
    Ty = memoryType(S.Object);
    Align = llvm::Align(getLayout(S.Object).Align);
  } else { // a reference: the address of the object
    Ty = B.getPtrTy();
    Align = M->getDataLayout().getPointerABIAlignment(0);
  }
  // A first value the compiler worked out is there from the start; any
  // other is zero until the variable is initialized.
  llvm::Constant *Init = S.Init ? constantOf(S.Init, S.Object ? S.Object : S.Ty)
                                : llvm::Constant::getNullValue(Ty);
  bool IsConstant =
      S.Init && S.Ty.isConst() && !hasMutableMember(S.Object);
  auto *G = new llvm::GlobalVariable(*M, Init->getType(), IsConstant,
                                     staticLinkage(S), Init, Name);
  G->setAlignment(Align);
  return G;
}

llvm::GlobalVariable *CodeGen::getString(llvm::StringRef Bytes) {
  llvm::GlobalVariable *&G = Strings[Bytes];
  if (G)
    return G;
  llvm::Constant *Init =
      llvm::ConstantDataArray::getString(Context, Bytes, /*AddNull=*/true);
  G = new llvm::GlobalVariable(*M, Init->getType(), /*isConstant=*/true,
                               llvm::GlobalValue::PrivateLinkage, Init, ".str");
  G->setUnnamedAddr(llvm::GlobalValue::UnnamedAddr::Global);
  G->setAlignment(llvm::Align(1));
  return G;
}

llvm::GlobalVariable *CodeGen::getConstObject(const StaticLocalRef &C) {
  // Without a variable: the value of an immediate invocation.
  return getConstObject(
      C.Init, C.Object,
      "__const." + getSymbolName(C.Owner) + "." +
          (C.Var ? C.Var->getName() : llvm::StringRef("immediate")));
}

llvm::GlobalVariable *CodeGen::getConstObject(const ConstValue *Value,
                                              QualType T,
                                              const llvm::Twine &Name) {
  if (llvm::GlobalVariable *G = ConstObjects.lookup(Value))
    return G;
  llvm::Constant *Init = constantOf(Value, T);
  auto *G = new llvm::GlobalVariable(*M, Init->getType(), /*isConstant=*/true,
                                     llvm::GlobalValue::PrivateLinkage, Init,
                                     Name);
  if (Value->Symbol.empty()) {
    G->setUnnamedAddr(llvm::GlobalValue::UnnamedAddr::Global);
  } else {
    // One object for the program, whose address tells it from others.
    G->setLinkage(llvm::GlobalValue::LinkOnceODRLinkage);
    G->setName(Value->Symbol);
  }
  G->setAlignment(llvm::Align(getLayout(T).Align));
  ConstObjects[Value] = G;
  return G;
}

llvm::GlobalVariable *CodeGen::getStaticGuard(const StaticLocalRef &S) {
  std::string Name = getSymbolName(S) + ".guard";
  if (llvm::GlobalVariable *Existing = M->getNamedGlobal(Name))
    return Existing;
  llvm::Type *Word = M->getDataLayout().getIntPtrType(Context);
  auto *G = new llvm::GlobalVariable(*M, Word, /*isConstant=*/false,
                                     staticLinkage(S),
                                     llvm::ConstantInt::get(Word, 0), Name);
  G->setAlignment(M->getDataLayout().getPointerABIAlignment(0));
  return G;
}

llvm::Function *CodeGen::getStaticExit(const StaticLocalRef &S) {
  // With no function, the exit function of a constinit variable at
  // namespace scope or of a class: only its module's exit registration
  // function uses it.
  std::string Name =
      (S.Owner ? getSymbolName(S) : getSymbolName(S.Var)) + ".exit";
  if (llvm::Function *Existing = M->getFunction(Name))
    return Existing;
  return llvm::Function::Create(
      llvm::FunctionType::get(B.getVoidTy(), /*isVarArg=*/false),
      S.Owner ? staticLinkage(S) : llvm::GlobalValue::InternalLinkage, Name,
      M.get());
}

void CodeGen::emitExitRegistration(const kir::Module &Mod) {
  auto *VoidFn = llvm::FunctionType::get(B.getVoidTy(), /*isVarArg=*/false);
  auto *Fn = llvm::Function::Create(VoidFn, llvm::GlobalValue::ExternalLinkage,
                                    Mod.ExitSymbol, M.get());
  Fn->setDoesNotThrow();
  // Once, however many modules import this one.
  auto *Done = new llvm::GlobalVariable(
      *M, B.getInt1Ty(), /*isConstant=*/false,
      llvm::GlobalValue::InternalLinkage, B.getFalse(), Mod.ExitSymbol + ".done");
  auto *Entry = llvm::BasicBlock::Create(Context, "entry", Fn);
  auto *Run = llvm::BasicBlock::Create(Context, "run", Fn);
  auto *Return = llvm::BasicBlock::Create(Context, "return", Fn);
  B.SetInsertPoint(Entry);
  B.CreateCondBr(B.CreateLoad(B.getInt1Ty(), Done), Return, Run);
  B.SetInsertPoint(Run);
  B.CreateStore(B.getTrue(), Done);
  // Registered first, the variables of the modules imported are destroyed
  // last.
  for (const std::string &Imported : Mod.ImportedExits)
    B.CreateCall(M->getOrInsertFunction(Imported, VoidFn));
  for (const kir::Module::Exit &Exit : Mod.Exits) {
    const StaticLocalRef &S = *Exit.Fn->getExitOf();
    llvm::BasicBlock *Next = nullptr;
    if (Exit.Shared) {
      // Every module that uses the variable has this flag, and the linker
      // keeps one: the first module to get here registers it.
      std::string Name = getSymbolName(S.Var) + ".registered";
      llvm::GlobalVariable *Registered = M->getNamedGlobal(Name);
      if (!Registered)
        Registered = new llvm::GlobalVariable(
            *M, B.getInt1Ty(), /*isConstant=*/false,
            llvm::GlobalValue::LinkOnceODRLinkage, B.getFalse(), Name);
      auto *Now = llvm::BasicBlock::Create(Context, "register", Fn, Return);
      Next = llvm::BasicBlock::Create(Context, "next", Fn, Return);
      B.CreateCondBr(B.CreateLoad(B.getInt1Ty(), Registered), Next, Now);
      B.SetInsertPoint(Now);
      B.CreateStore(B.getTrue(), Registered);
    }
    B.CreateCall(getLibC("atexit", B.getInt32Ty(), {B.getPtrTy()}),
                 {getStaticExit(S)});
    if (Next) {
      B.CreateBr(Next);
      B.SetInsertPoint(Next);
    }
  }
  B.CreateBr(Return);
  B.SetInsertPoint(Return);
  B.CreateRetVoid();

  // Before anything else, the program registers what its modules destroy.
  if (llvm::Function *Main = M->getFunction("main");
      Main && !Main->isDeclaration()) {
    B.SetInsertPoint(&*Main->getEntryBlock().getFirstInsertionPt());
    if (llvm::DISubprogram *Program = Main->getSubprogram())
      B.SetCurrentDebugLocation(
          llvm::DILocation::get(Context, 0, 0, Program)); // nobody wrote it
    B.CreateCall(Fn);
  }
}

llvm::FunctionCallee CodeGen::getLibC(llvm::StringRef Name, llvm::Type *Ret,
                                      llvm::ArrayRef<llvm::Type *> Params) {
  return M->getOrInsertFunction(
      Name, llvm::FunctionType::get(Ret, Params, /*isVarArg=*/false));
}

std::pair<llvm::GlobalVariable *, llvm::GlobalVariable *>
CodeGen::getStaticLock() {
  // pthread_mutex_t and pthread_cond_t, made with PTHREAD_MUTEX_INITIALIZER
  // and PTHREAD_COND_INITIALIZER: a signature word and zeros on Darwin,
  // all zeros elsewhere. 64 bytes hold either of them on every target.
  auto Make = [&](llvm::StringRef Name, uint64_t DarwinSignature) {
    if (llvm::GlobalVariable *Existing = M->getNamedGlobal(Name))
      return Existing;
    llvm::Type *I64 = B.getInt64Ty();
    auto *Ty = llvm::StructType::get(
        Context, {I64, llvm::ArrayType::get(B.getInt8Ty(), 56)});
    uint64_t Signature =
        M->getTargetTriple().isOSDarwin() ? DarwinSignature : 0;
    auto *Init = llvm::ConstantStruct::get(
        Ty, {llvm::ConstantInt::get(I64, Signature),
             llvm::ConstantAggregateZero::get(Ty->getElementType(1))});
    auto *G = new llvm::GlobalVariable(*M, Ty, /*isConstant=*/false,
                                       llvm::GlobalValue::LinkOnceODRLinkage,
                                       Init, Name);
    G->setVisibility(llvm::GlobalValue::HiddenVisibility);
    G->setAlignment(llvm::Align(8));
    return G;
  };
  return {Make("__kern_static_mutex", 0x32AAABA7),
          Make("__kern_static_cond", 0x3CB0B1BB)};
}

llvm::Function *CodeGen::getStaticBegin() {
  if (llvm::Function *Existing = M->getFunction("__kern_static_begin"))
    return Existing;
  llvm::Type *Ptr = B.getPtrTy();
  llvm::Type *I32 = B.getInt32Ty();
  llvm::Type *Word = M->getDataLayout().getIntPtrType(Context);
  llvm::Align WordAlign = M->getDataLayout().getPointerABIAlignment(0);
  auto *Fn = llvm::Function::Create(
      llvm::FunctionType::get(B.getInt1Ty(), {Ptr}, /*isVarArg=*/false),
      llvm::GlobalValue::LinkOnceODRLinkage, "__kern_static_begin", M.get());
  Fn->setVisibility(llvm::GlobalValue::HiddenVisibility);
  Fn->addFnAttr(llvm::Attribute::Cold);
  Fn->addFnAttr(llvm::Attribute::NoInline);
  llvm::Value *Guard = Fn->getArg(0);
  Guard->setName("guard");
  auto [Mutex, Cond] = getStaticLock();

  // lock
  // loop:
  //   switch guard: 0 -> claim it with this thread's id, unlock, true
  //                 1 -> initialized: unlock, false
  //                 this thread's id -> initializing itself: stop
  //                 another id -> wait for the condition, loop
  llvm::IRBuilder<> RB(llvm::BasicBlock::Create(Context, "entry", Fn));
  RB.CreateCall(getLibC("pthread_mutex_lock", I32, {Ptr}), {Mutex});
  llvm::Value *Self = RB.CreatePtrToInt(
      RB.CreateCall(getLibC("pthread_self", Ptr, {})), Word, "self");
  auto *Loop = llvm::BasicBlock::Create(Context, "loop", Fn);
  auto *Claim = llvm::BasicBlock::Create(Context, "claim", Fn);
  auto *Done = llvm::BasicBlock::Create(Context, "done", Fn);
  auto *Busy = llvm::BasicBlock::Create(Context, "busy", Fn);
  auto *Wait = llvm::BasicBlock::Create(Context, "wait", Fn);
  auto *Again = llvm::BasicBlock::Create(Context, "recursive", Fn);
  RB.CreateBr(Loop);

  RB.SetInsertPoint(Loop);
  // Written by the thread that finishes under the lock, read without it
  // by the fast path: atomic.
  llvm::LoadInst *State = RB.CreateAlignedLoad(Word, Guard, WordAlign, "state");
  State->setAtomic(llvm::AtomicOrdering::Monotonic);
  llvm::SwitchInst *Sw = RB.CreateSwitch(State, Busy, 2);
  Sw->addCase(llvm::ConstantInt::get(llvm::cast<llvm::IntegerType>(Word), 0),
              Claim);
  Sw->addCase(llvm::ConstantInt::get(llvm::cast<llvm::IntegerType>(Word), 1),
              Done);

  RB.SetInsertPoint(Claim);
  RB.CreateAlignedStore(Self, Guard, WordAlign)
      ->setAtomic(llvm::AtomicOrdering::Monotonic);
  RB.CreateCall(getLibC("pthread_mutex_unlock", I32, {Ptr}), {Mutex});
  RB.CreateRet(RB.getTrue());

  RB.SetInsertPoint(Done);
  RB.CreateCall(getLibC("pthread_mutex_unlock", I32, {Ptr}), {Mutex});
  RB.CreateRet(RB.getFalse());

  RB.SetInsertPoint(Busy);
  RB.CreateCondBr(RB.CreateICmpEQ(State, Self), Again, Wait);

  RB.SetInsertPoint(Wait);
  RB.CreateCall(getLibC("pthread_cond_wait", I32, {Ptr, Ptr}), {Cond, Mutex});
  RB.CreateBr(Loop);

  // Its initialization got to the declaration again: in C++ undefined
  // behavior, which waits forever with most runtime libraries.
  RB.SetInsertPoint(Again);
  llvm::StringRef Message =
      "kern: a static local variable is used in its own initialization\n";
  RB.CreateCall(getLibC("write", Word, {I32, Ptr, Word}),
                {RB.getInt32(2), RB.CreateGlobalString(Message, ".str"),
                 llvm::ConstantInt::get(Word, Message.size())});
  llvm::FunctionCallee Abort = getLibC("abort", B.getVoidTy(), {});
  llvm::cast<llvm::Function>(Abort.getCallee())
      ->addFnAttr(llvm::Attribute::NoReturn);
  RB.CreateCall(Abort);
  RB.CreateUnreachable();
  return Fn;
}

llvm::Function *CodeGen::getPureVirtual() {
  if (llvm::Function *Existing = M->getFunction("__kern_pure_virtual"))
    return Existing;
  llvm::Type *Ptr = B.getPtrTy();
  llvm::Type *I32 = B.getInt32Ty();
  llvm::Type *Word = M->getDataLayout().getIntPtrType(Context);
  auto *Fn = llvm::Function::Create(
      llvm::FunctionType::get(B.getVoidTy(), {}, /*isVarArg=*/false),
      llvm::GlobalValue::LinkOnceODRLinkage, "__kern_pure_virtual", M.get());
  Fn->addFnAttr(llvm::Attribute::NoReturn);
  Fn->addFnAttr(llvm::Attribute::Cold);
  llvm::IRBuilder<> RB(llvm::BasicBlock::Create(Context, "entry", Fn));
  llvm::StringRef Message =
      "kern: a pure virtual function was called, from the constructor or "
      "destructor of an abstract class\n";
  RB.CreateCall(getLibC("write", Word, {I32, Ptr, Word}),
                {RB.getInt32(2), RB.CreateGlobalString(Message, ".str"),
                 llvm::ConstantInt::get(Word, Message.size())});
  llvm::FunctionCallee Abort = getLibC("abort", B.getVoidTy(), {});
  llvm::cast<llvm::Function>(Abort.getCallee())
      ->addFnAttr(llvm::Attribute::NoReturn);
  RB.CreateCall(Abort);
  RB.CreateUnreachable();
  return Fn;
}

llvm::Function *CodeGen::getStaticDone() {
  if (llvm::Function *Existing = M->getFunction("__kern_static_done"))
    return Existing;
  llvm::Type *Ptr = B.getPtrTy();
  llvm::Type *I32 = B.getInt32Ty();
  llvm::Type *Word = M->getDataLayout().getIntPtrType(Context);
  auto *Fn = llvm::Function::Create(
      llvm::FunctionType::get(B.getVoidTy(), {Ptr, B.getInt1Ty()},
                              /*isVarArg=*/false),
      llvm::GlobalValue::LinkOnceODRLinkage, "__kern_static_done", M.get());
  Fn->setVisibility(llvm::GlobalValue::HiddenVisibility);
  Fn->addFnAttr(llvm::Attribute::NoInline);
  Fn->getArg(0)->setName("guard");
  Fn->getArg(1)->setName("initialized");
  auto [Mutex, Cond] = getStaticLock();
  llvm::IRBuilder<> RB(llvm::BasicBlock::Create(Context, "entry", Fn));
  RB.CreateCall(getLibC("pthread_mutex_lock", I32, {Ptr}), {Mutex});
  // 1, or 0 again if its initialization was given up.
  // Release: a thread that sees the 1 without the lock sees the object.
  RB.CreateAlignedStore(RB.CreateZExt(Fn->getArg(1), Word), Fn->getArg(0),
                        M->getDataLayout().getPointerABIAlignment(0))
      ->setAtomic(llvm::AtomicOrdering::Release);
  RB.CreateCall(getLibC("pthread_cond_broadcast", I32, {Ptr}), {Cond});
  RB.CreateCall(getLibC("pthread_mutex_unlock", I32, {Ptr}), {Mutex});
  RB.CreateRetVoid();
  return Fn;
}

llvm::Value *CodeGen::emitStaticBegin(const StaticLocalRef &S) {
  // Once the variable is initialized, all it costs is a load: acquire,
  // so that what the initializing thread wrote is seen.
  llvm::GlobalVariable *Guard = getStaticGuard(S);
  llvm::Type *Word = Guard->getValueType();
  llvm::LoadInst *State =
      B.CreateAlignedLoad(Word, Guard, Guard->getAlign(), "guard");
  State->setAtomic(llvm::AtomicOrdering::Acquire);
  llvm::BasicBlock *Fast = B.GetInsertBlock();
  auto *Slow = llvm::BasicBlock::Create(Context, "static.check", CurFn);
  auto *Join = llvm::BasicBlock::Create(Context, "static.checked", CurFn);
  B.CreateCondBr(B.CreateICmpEQ(State, llvm::ConstantInt::get(Word, 1)), Join,
                 Slow,
                 llvm::MDBuilder(Context).createLikelyBranchWeights());
  B.SetInsertPoint(Slow);
  llvm::Value *First = B.CreateCall(getStaticBegin(), {Guard});
  B.CreateBr(Join);
  B.SetInsertPoint(Join);
  llvm::PHINode *Result = B.CreatePHI(B.getInt1Ty(), 2, "static.first");
  Result->addIncoming(B.getFalse(), Fast);
  Result->addIncoming(First, Slow);
  return Result;
}

llvm::BasicBlock *CodeGen::getTrapBlock() {
  // One trap block per function, shared by all checks in it: it belongs to
  // no line in particular. For a debugger, unoptimized code has one for
  // each, so that it can show which check failed.
  if (TrapBlock && Debug) {
    if (!Opts.Optimized) {
      TrapBlock = nullptr;
    } else {
      llvm::Instruction &Trap = TrapBlock->front();
      Trap.applyMergedLocation(Trap.getDebugLoc(), B.getCurrentDebugLocation());
    }
  }
  if (!TrapBlock) {
    llvm::IRBuilderBase::InsertPointGuard Guard(B);
    TrapBlock = llvm::BasicBlock::Create(Context, "trap", CurFn);
    B.SetInsertPoint(TrapBlock);
    B.CreateCall(
        llvm::Intrinsic::getOrInsertDeclaration(M.get(), llvm::Intrinsic::trap));
    B.CreateUnreachable();
  }
  return TrapBlock;
}

void CodeGen::emitTrapIf(llvm::Value *Cond) {
  llvm::BasicBlock *Trap = getTrapBlock();
  llvm::BasicBlock *Continue = llvm::BasicBlock::Create(Context, "cont", CurFn);
  B.CreateCondBr(Cond, Trap, Continue);
  B.SetInsertPoint(Continue);
}

// Integer division in LLVM is undefined for a zero divisor and for
// INT_MIN / -1. Kern defines both: the first traps, the second wraps like
// every other signed overflow (spec §4.2).
llvm::Value *CodeGen::emitDivRem(bool IsDiv, llvm::Value *L, llvm::Value *R,
                                 QualType T) {
  llvm::Type *Ty = L->getType();
  emitTrapIf(B.CreateICmpEQ(R, llvm::ConstantInt::get(Ty, 0)));

  if (!isSigned(T))
    return IsDiv ? B.CreateUDiv(L, R) : B.CreateURem(L, R);

  // x / -1 is -x and x % -1 is 0. Dividing by 1 instead and fixing up the
  // result keeps the sdiv itself away from the undefined case.
  llvm::Value *IsMinusOne =
      B.CreateICmpEQ(R, llvm::ConstantInt::getAllOnesValue(Ty));
  llvm::Value *SafeR = B.CreateSelect(IsMinusOne, llvm::ConstantInt::get(Ty, 1), R);
  if (IsDiv)
    return B.CreateSelect(IsMinusOne, B.CreateNeg(L), B.CreateSDiv(L, SafeR));
  return B.CreateSelect(IsMinusOne, llvm::ConstantInt::get(Ty, 0),
                        B.CreateSRem(L, SafeR));
}

// Shifting by the bit width or more is undefined in LLVM and in C++; in
// Kern it traps (spec §4.2). A negative amount is caught by the same
// unsigned comparison.
llvm::Value *CodeGen::compute(Op O, llvm::Value *A, llvm::Value *Bv,
                              QualType T) {
  const bool IsFloat = T && T->isFloating();
  switch (O) {
  // Integer negation, add, sub and mul wrap on overflow (spec §4.2), so
  // they carry no "nsw" flag.
  case Op::Neg:
    return IsFloat ? B.CreateFNeg(A) : B.CreateNeg(A);
  case Op::Not:
    return B.CreateNot(A);
  // Zero is not poison for the counts: the answer is the width.
  case Op::PopCount:
  case Op::CountLeadingZeros:
  case Op::CountTrailingZeros: {
    llvm::Value *N =
        O == Op::PopCount
            ? B.CreateUnaryIntrinsic(llvm::Intrinsic::ctpop, A)
            : B.CreateBinaryIntrinsic(O == Op::CountLeadingZeros
                                          ? llvm::Intrinsic::ctlz
                                          : llvm::Intrinsic::cttz,
                                      A, B.getFalse());
    return B.CreateZExtOrTrunc(N, valueType(T));
  }
  case Op::ByteSwap: // one byte is its own reverse
    return A->getType()->getIntegerBitWidth() == 8
               ? A
               : B.CreateUnaryIntrinsic(llvm::Intrinsic::bswap, A);
  case Op::Sqrt:
    return B.CreateUnaryIntrinsic(llvm::Intrinsic::sqrt, A);
  case Op::Floor:
    return B.CreateUnaryIntrinsic(llvm::Intrinsic::floor, A);
  case Op::Ceil:
    return B.CreateUnaryIntrinsic(llvm::Intrinsic::ceil, A);
  case Op::Trunc:
    return B.CreateUnaryIntrinsic(llvm::Intrinsic::trunc, A);
  case Op::Round:
    return B.CreateUnaryIntrinsic(llvm::Intrinsic::round, A);
  case Op::FAbs:
    return B.CreateUnaryIntrinsic(llvm::Intrinsic::fabs, A);
  case Op::Add:
    return IsFloat ? B.CreateFAdd(A, Bv) : B.CreateAdd(A, Bv);
  case Op::Sub:
    return IsFloat ? B.CreateFSub(A, Bv) : B.CreateSub(A, Bv);
  case Op::Mul:
    return IsFloat ? B.CreateFMul(A, Bv) : B.CreateMul(A, Bv);
  case Op::MulHigh: {
    // One multiplication at twice the width; a single umulh on arm64, one
    // mul on x86-64.
    llvm::Type *Ty = A->getType();
    unsigned Width = Ty->getScalarSizeInBits();
    llvm::Type *Wide = Ty->getWithNewBitWidth(2 * Width);
    llvm::Value *P = B.CreateMul(B.CreateIntCast(A, Wide, isSigned(T)),
                                 B.CreateIntCast(Bv, Wide, isSigned(T)));
    return B.CreateTrunc(B.CreateLShr(P, Width), Ty);
  }
  case Op::Div:
    return IsFloat ? B.CreateFDiv(A, Bv) : emitDivRem(/*IsDiv=*/true, A, Bv, T);
  case Op::Rem:
    return emitDivRem(/*IsDiv=*/false, A, Bv, T);
  case Op::Shl:
    return emitShift(/*IsLeft=*/true, A, Bv, T);
  case Op::Shr:
    return emitShift(/*IsLeft=*/false, A, Bv, T);
  case Op::And:
    return B.CreateAnd(A, Bv);
  case Op::Xor:
    return B.CreateXor(A, Bv);
  case Op::Or:
    return B.CreateOr(A, Bv);
  case Op::Lt:
  case Op::Gt:
  case Op::Le:
  case Op::Ge:
  case Op::Eq:
  case Op::Ne:
    return emitComparison(O, A, Bv, T);
  default:
    llvm_unreachable("not a computation");
  }
}

llvm::Value *CodeGen::emitLanes(const kir::Inst &I, const kir::Function &F) {
  const kir::LaneOperands L = F.getLanes(I);
  const QualType From = F.getType(L.From), To = F.getType(L.To);
  auto Operand = [&](size_t K) { return Values[L.Values[K]]; };
  auto VectorOf = [&](llvm::Type *Elem, unsigned N) {
    return llvm::FixedVectorType::get(Elem, N);
  };
  // The numbers are aligned as one of them is, not as a vector.
  auto Access = [&](auto *V, QualType T, uint32_t Addr) {
    if (llvm::MDNode *Tag = accessTag(T, Addr))
      V->setMetadata(llvm::LLVMContext::MD_tbaa, Tag);
    return V;
  };
  auto Read = [&](size_t K, llvm::Type *Elem, unsigned N) -> llvm::LoadInst * {
    return B.CreateAlignedLoad(VectorOf(Elem, N), Operand(K),
                               M->getDataLayout().getABITypeAlign(Elem));
  };
  auto ReadFrom = [&](size_t K, unsigned N) -> llvm::Value * {
    return Access(Read(K, valueType(From), N), From, L.Values[K]);
  };
  auto Write = [&](llvm::Value *V) -> llvm::Value * {
    llvm::Align Align =
        M->getDataLayout().getABITypeAlign(V->getType()->getScalarType());
    Access(B.CreateAlignedStore(V, Operand(0), Align), To, L.Values[0]);
    return nullptr;
  };
  // A mask says yes where it is negative: the machines look at that bit.
  auto IsYes = [&](llvm::Value *Mask) {
    return B.CreateICmpSLT(Mask, llvm::Constant::getNullValue(Mask->getType()));
  };
  auto One = [&](Op O) { return Write(compute(O, ReadFrom(1, L.Lanes), nullptr, From)); };
  auto Two = [&](Op O) {
    llvm::Value *A = ReadFrom(1, L.Lanes);
    return compute(O, A, ReadFrom(2, L.Lanes), From);
  };
  auto Mask = [&](Op O) {
    return Write(B.CreateSExt(Two(O), VectorOf(valueType(To), L.Lanes)));
  };
  auto Shift = [&](Op O) {
    return Write(compute(O, ReadFrom(1, L.Lanes), Operand(2), From));
  };
  switch (L.How) {
  case LaneOp::Splat:
    return Write(B.CreateVectorSplat(L.Lanes, Operand(1)));
  case LaneOp::Copy:      return Write(ReadFrom(1, L.Lanes));
  case LaneOp::Neg:       return One(Op::Neg);
  case LaneOp::Not:       return One(Op::Not);
  case LaneOp::Sqrt:      return One(Op::Sqrt);
  case LaneOp::Floor:     return One(Op::Floor);
  case LaneOp::Ceil:      return One(Op::Ceil);
  case LaneOp::Trunc:     return One(Op::Trunc);
  case LaneOp::Round:     return One(Op::Round);
  case LaneOp::FAbs:      return One(Op::FAbs);
  case LaneOp::Add:       return Write(Two(Op::Add));
  case LaneOp::Sub:       return Write(Two(Op::Sub));
  case LaneOp::Mul:       return Write(Two(Op::Mul));
  case LaneOp::Div:       return Write(Two(Op::Div));
  case LaneOp::And:       return Write(Two(Op::And));
  case LaneOp::Or:        return Write(Two(Op::Or));
  case LaneOp::Xor:       return Write(Two(Op::Xor));
  case LaneOp::MulHigh:   return Write(Two(Op::MulHigh));
  case LaneOp::Shl:       return Shift(Op::Shl);
  case LaneOp::Shr:       return Shift(Op::Shr);
  case LaneOp::Equal:     return Mask(Op::Eq);
  case LaneOp::Less:      return Mask(Op::Lt);
  case LaneOp::LessEqual: return Mask(Op::Le);
  case LaneOp::Select: {
    // The mask is of integers as wide as the numbers.
    llvm::Type *Elem = B.getIntNTy(valueType(To)->getScalarSizeInBits());
    llvm::Value *Yes = IsYes(Read(1, Elem, L.Lanes));
    auto Numbers = [&](size_t K) {
      return Access(Read(K, valueType(To), L.Lanes), To, L.Values[K]);
    };
    llvm::Value *A = Numbers(2);
    return Write(B.CreateSelect(Yes, A, Numbers(3)));
  }
  case LaneOp::Convert:
    return Write(emitConversion(ReadFrom(1, L.Lanes), From, To));
  case LaneOp::Permute: {
    llvm::SmallVector<int, 64> Indices(L.Indices.drop_front());
    return Write(
        B.CreateShuffleVector(ReadFrom(1, L.Indices[0]), Indices));
  }
  case LaneOp::DotAdd: {
    llvm::Value *Acc =
        Access(Read(0, valueType(To), L.Lanes), To, L.Values[0]);
    llvm::Value *X = Read(1, B.getInt8Ty(), 4 * L.Lanes);
    llvm::Value *Y = Read(2, B.getInt8Ty(), 4 * L.Lanes);
    return Write(emitDotAdd(Acc, X, isSigned(From), Y, L.Indices[0] != 0));
  }
  case LaneOp::Sum:
    return B.CreateAddReduce(ReadFrom(0, L.Lanes));
  case LaneOp::Min:
    return B.CreateIntMinReduce(ReadFrom(0, L.Lanes), isSigned(From));
  case LaneOp::Max:
    return B.CreateIntMaxReduce(ReadFrom(0, L.Lanes), isSigned(From));
  case LaneOp::AllOf:
    return B.CreateAndReduce(ReadFrom(0, L.Lanes));
  case LaneOp::AnyOf:
    return B.CreateOrReduce(ReadFrom(0, L.Lanes));
  case LaneOp::Bits:
    return B.CreateZExt(B.CreateBitCast(IsYes(ReadFrom(0, L.Lanes)),
                                        B.getIntNTy(L.Lanes)),
                        B.getInt64Ty());
  }
  llvm_unreachable("unknown lane operation");
}

// The instruction for it, where the processor has one, on as many lanes as it
// takes. Not llvm.vector.partial.reduce.add, which those are also made from:
// it only promises the sum of all lanes, and mixes them up when it has to be
// split.
llvm::Value *CodeGen::emitDotAdd(llvm::Value *Acc, llvm::Value *X,
                                 bool XSigned, llvm::Value *Y, bool YSigned) {
  using namespace llvm::Intrinsic;
  const unsigned N =
      llvm::cast<llvm::FixedVectorType>(Acc->getType())->getNumElements();
  const llvm::MCSubtargetInfo &CPU = TM.getMCSubtargetInfo();
  const llvm::Triple &TT = TM.getTargetTriple();
  const bool IsX86 = TT.getArch() == llvm::Triple::x86_64;
  const bool HasArm = TT.isAArch64() && CPU.checkFeatures("+dotprod");
  const bool HasEvex =
      IsX86 && CPU.checkFeatures("+avx512vnni,+avx512vl");
  const bool HasX86 =
      HasEvex || (IsX86 && CPU.checkFeatures("+avxvnni"));
  const unsigned Most = HasArm ? 4 : HasEvex ? 16 : HasX86 ? 8 : 16;
  if (N > Most) {
    llvm::Value *Half[2];
    for (unsigned H : {0, 1}) {
      auto Part = [&](llvm::Value *V, unsigned Size) {
        return B.CreateShuffleVector(
            V, llvm::createSequentialMask(H * Size / 2, Size / 2, 0));
      };
      Half[H] = emitDotAdd(Part(Acc, N), Part(X, 4 * N), XSigned,
                           Part(Y, 4 * N), YSigned);
    }
    return B.CreateShuffleVector(Half[0], Half[1],
                                 llvm::createSequentialMask(0, N, 0));
  }

  // The mixed instructions take the unsigned numbers first.
  if (XSigned && !YSigned) {
    std::swap(X, Y);
    std::swap(XSigned, YSigned);
  }
  llvm::Value *Zero = llvm::Constant::getNullValue(Acc->getType());
  llvm::Value *High = llvm::ConstantInt::get(X->getType(), 0x80);
  auto Use = [&](ID Which, llvm::Value *To, llvm::Value *A, llvm::Value *C) {
    llvm::SmallVector<llvm::Type *, 2> Overloads;
    if (HasArm)
      Overloads = {Acc->getType(), X->getType()};
    llvm::Function *Dot =
        getOrInsertDeclaration(M.get(), Which, Overloads);
    llvm::FunctionType *Ty = Dot->getFunctionType();
    return B.CreateCall(Dot, {To, B.CreateBitCast(A, Ty->getParamType(1)),
                              B.CreateBitCast(C, Ty->getParamType(2))});
  };
  if (HasArm) {
    if (XSigned == YSigned)
      return Use(XSigned ? aarch64_neon_sdot : aarch64_neon_udot, Acc, X, Y);
    if (CPU.checkFeatures("+i8mm"))
      return Use(aarch64_neon_usdot, Acc, X, Y);
    // x = (x - 128) + 128, and x - 128 is signed: the same bits but for the
    // highest. As a signed number High is -128.
    return B.CreateSub(Use(aarch64_neon_sdot, Acc, B.CreateXor(X, High), Y),
                       Use(aarch64_neon_sdot, Zero, High, Y));
  }
  if (HasX86 && N >= 4 && YSigned) {
    ID Which = N == 4   ? x86_avx512_vpdpbusd_128
               : N == 8 ? x86_avx512_vpdpbusd_256
                        : x86_avx512_vpdpbusd_512;
    if (!XSigned)
      return Use(Which, Acc, X, Y);
    // The other way around: x = (x + 128) - 128, and x + 128 is unsigned.
    return B.CreateSub(Use(Which, Acc, B.CreateXor(X, High), Y),
                       Use(Which, Zero, High, Y));
  }

  // The products, then neighbours added twice.
  llvm::Type *Wide = llvm::FixedVectorType::get(B.getInt32Ty(), 4 * N);
  llvm::Value *Sums = B.CreateMul(B.CreateIntCast(X, Wide, XSigned),
                                  B.CreateIntCast(Y, Wide, YSigned));
  for (unsigned Size : {2 * N, N})
    Sums = B.CreateAdd(
        B.CreateShuffleVector(Sums, llvm::createStrideMask(0, 2, Size)),
        B.CreateShuffleVector(Sums, llvm::createStrideMask(1, 2, Size)));
  return B.CreateAdd(Acc, Sums);
}

llvm::Value *CodeGen::emitShift(bool IsLeft, llvm::Value *L, llvm::Value *R,
                                QualType LT) {
  unsigned Width = L->getType()->getScalarSizeInBits();
  emitTrapIf(B.CreateICmpUGE(R, llvm::ConstantInt::get(R->getType(), Width)));
  R = B.CreateZExtOrTrunc(R, L->getType()->getScalarType());
  if (auto *V = llvm::dyn_cast<llvm::FixedVectorType>(L->getType()))
    R = B.CreateVectorSplat(V->getNumElements(), R);
  if (IsLeft)
    return B.CreateShl(L, R);
  // Right shift copies the sign bit for signed types.
  return isSigned(LT) ? B.CreateAShr(L, R) : B.CreateLShr(L, R);
}

llvm::Value *CodeGen::emitComparison(Op O, llvm::Value *L, llvm::Value *R,
                                     QualType T) {
  using P = llvm::CmpInst::Predicate;
  P Pred;
  if (T && T->isFloating()) {
    // "Ordered" predicates are false when either side is NaN; != is the one
    // comparison that is true for NaN.
    switch (O) {
    case Op::Lt: Pred = P::FCMP_OLT; break;
    case Op::Gt: Pred = P::FCMP_OGT; break;
    case Op::Le: Pred = P::FCMP_OLE; break;
    case Op::Ge: Pred = P::FCMP_OGE; break;
    case Op::Eq: Pred = P::FCMP_OEQ; break;
    default:     Pred = P::FCMP_UNE; break;
    }
    return B.CreateFCmp(Pred, L, R);
  }
  bool S = T && isSigned(T);
  switch (O) {
  case Op::Lt: Pred = S ? P::ICMP_SLT : P::ICMP_ULT; break;
  case Op::Gt: Pred = S ? P::ICMP_SGT : P::ICMP_UGT; break;
  case Op::Le: Pred = S ? P::ICMP_SLE : P::ICMP_ULE; break;
  case Op::Ge: Pred = S ? P::ICMP_SGE : P::ICMP_UGE; break;
  case Op::Eq: Pred = P::ICMP_EQ; break;
  default:     Pred = P::ICMP_NE; break;
  }
  return B.CreateICmp(Pred, L, R);
}

// Semantic analysis decided that the conversion is allowed; this picks the
// instruction.
llvm::Value *CodeGen::emitConversion(llvm::Value *V, QualType From,
                                     QualType To) {
  llvm::Type *DestTy = valueType(To);
  if (auto *Vector = llvm::dyn_cast<llvm::FixedVectorType>(V->getType()))
    DestTy = llvm::FixedVectorType::get(DestTy, Vector->getNumElements());

  bool FromPtr = From->isPointer() || From->isNullPtr();
  if (FromPtr && To->isPointer())
    return V; // all pointers are the same LLVM type
  if (FromPtr)
    return B.CreatePtrToInt(V, DestTy);
  if (To->isPointer())
    return B.CreateIntToPtr(V, DestTy);

  if (To->isBool()) // "is it non-zero", not "keep the lowest bit"
    return From->isFloating()
               ? B.CreateFCmpUNE(V, llvm::ConstantFP::get(V->getType(), 0.0))
               : B.CreateICmpNE(V, llvm::ConstantInt::get(V->getType(), 0));

  if (From->isFloating() && To->isFloating())
    return B.CreateFPCast(V, DestTy);

  if (From->isFloating()) {
    // fptosi/fptoui are undefined when the value is out of range. The
    // saturating intrinsics clamp instead and turn NaN into 0.
    llvm::Intrinsic::ID ID = isSigned(To) ? llvm::Intrinsic::fptosi_sat
                                          : llvm::Intrinsic::fptoui_sat;
    return B.CreateIntrinsic(ID, {DestTy, V->getType()}, {V});
  }
  if (To->isFloating())
    return isSigned(From) ? B.CreateSIToFP(V, DestTy) : B.CreateUIToFP(V, DestTy);

  // Integer-like to integer-like: widening extends by the source's sign,
  // narrowing drops the high bits.
  return B.CreateIntCast(V, DestTy, isSigned(From));
}

// Memory comes from the C library (spec §11).
llvm::Value *CodeGen::emitAllocate(llvm::Value *Count, QualType Elem) {
  llvm::IntegerType *SizeTy = M->getDataLayout().getIntPtrType(Context);
  // count * sizeof(T) must not wrap around: the caller would get less
  // memory than it asked for and write past the end of it.
  llvm::Value *Size = llvm::ConstantInt::get(
      SizeTy, M->getDataLayout().getTypeAllocSize(memoryType(Elem)));
  llvm::Value *Product = B.CreateBinaryIntrinsic(
      llvm::Intrinsic::umul_with_overflow, Count, Size);
  emitTrapIf(B.CreateExtractValue(Product, 1));
  llvm::FunctionCallee Malloc = M->getOrInsertFunction(
      "malloc", llvm::FunctionType::get(B.getPtrTy(), {SizeTy}, false));
  llvm::Value *Memory =
      B.CreateCall(Malloc, {B.CreateExtractValue(Product, 0)});
  // No memory: what the caller would write through the null pointer could be
  // far enough from it to hit something else.
  emitTrapIf(B.CreateIsNull(Memory));
  return Memory;
}

std::unique_ptr<llvm::Module> CodeGen::run(const kir::Module &Mod) {
  if (Opts.DebugInfo)
    Debug = std::make_unique<DebugInfoWriter>(*M, SM, Mod, Opts.Optimized);
  // Declare everything first, in the order of the source, so that the
  // order of definitions is free. Classes need nothing up front: their
  // LLVM types are made on first use. A function of another module is
  // declared when a call first refers to it, and the linker finds its
  // definition in that module's object file.
  for (const auto &F : Mod.Functions)
    if (!F->getExitOf())
      getFunction(F->getDecl());
  for (const auto &F : Mod.Functions)
    emitFunction(*F);
  emitExitRegistration(Mod);
  if (Debug) {
    // Of the constants no code reads from memory, the values.
    for (const VarDecl *V : Mod.Variables)
      Debug->declareGlobal(V, nullptr);
    Debug->finish();
  }

  // Every function says which processor it is for, as clang's do: the
  // optimizer asks each function's subtarget (costs for inlining and
  // vectorizing), and the tuning is only read from the attribute.
  const llvm::Triple &TT = M->getTargetTriple();
  // Who called whom can be found from outside, by a debugger, a profiler
  // or a crash report, with or without -g, as clang does it. Apple's
  // platforms ask for a frame pointer in every function that calls another;
  // both have tables that say how to undo each frame.
  bool Darwin = TT.isOSDarwin();
  auto Tables = Darwin ? llvm::UWTableKind::Sync : llvm::UWTableKind::Async;
  llvm::StringRef Frames = !Darwin          ? (Opts.Optimized ? "none" : "all")
                           : TT.isAArch64() ? "non-leaf-no-reserve"
                                            : "all";
  M->setUwtable(Tables);
  for (llvm::Function &F : *M) {
    if (F.isDeclaration())
      continue;
    F.addFnAttr("target-cpu", Opts.Target.CPU);
    if (!Opts.Target.Features.empty())
      F.addFnAttr("target-features", Opts.Target.Features);
    F.setUWTableKind(Tables);
    F.addFnAttr("frame-pointer", Frames);
    if (!Opts.Target.Tune.empty())
      F.addFnAttr("tune-cpu", Opts.Target.Tune);
  }

  // A failure here is a bug in the compiler, never in the user's program.
  if (llvm::verifyModule(*M, &llvm::errs()))
    llvm::report_fatal_error("kernc generated invalid LLVM IR");
  return std::move(M);
}

} // namespace

std::unique_ptr<llvm::Module>
kern::generateIR(const kir::Module &Mod, llvm::LLVMContext &Context,
                 llvm::StringRef ModuleName, const llvm::SourceMgr &SM,
                 const llvm::TargetMachine &TM, const CodeGenOptions &Opts) {
  return CodeGen(Context, ModuleName, SM, TM, Opts).run(Mod);
}
