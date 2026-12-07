#include "codegen/CodeGen.h"

#include "ast/Decl.h"
#include "ast/Expr.h"
#include "ast/Stmt.h"
#include "ast/Type.h"
#include "llvm/ADT/StringSwitch.h"
#include "llvm/ADT/APFloat.h"
#include "llvm/ADT/DenseMap.h"
#include "llvm/ADT/SmallString.h"
#include "llvm/IR/IRBuilder.h"
#include "llvm/IR/Intrinsics.h"
#include "llvm/IR/LLVMContext.h"
#include "llvm/IR/Module.h"
#include "llvm/IR/Verifier.h"
#include "llvm/Support/Casting.h"
#include "llvm/Support/ErrorHandling.h"
#include "llvm/Target/TargetMachine.h"
#include "llvm/Transforms/Utils/BasicBlockUtils.h"

using namespace kern;
using llvm::cast;
using llvm::dyn_cast;
using llvm::isa;

namespace {

/// "a += b" computes "a + b".
BinaryOp getUnderlyingOp(BinaryOp Op) {
  switch (Op) {
  case BinaryOp::MulAssign:
    return BinaryOp::Mul;
  case BinaryOp::DivAssign:
    return BinaryOp::Div;
  case BinaryOp::RemAssign:
    return BinaryOp::Rem;
  case BinaryOp::AddAssign:
    return BinaryOp::Add;
  case BinaryOp::SubAssign:
    return BinaryOp::Sub;
  case BinaryOp::ShlAssign:
    return BinaryOp::Shl;
  case BinaryOp::ShrAssign:
    return BinaryOp::Shr;
  case BinaryOp::AndAssign:
    return BinaryOp::BitAnd;
  case BinaryOp::XorAssign:
    return BinaryOp::BitXor;
  case BinaryOp::OrAssign:
    return BinaryOp::BitOr;
  default:
    llvm_unreachable("not a compound assignment");
  }
}

class CodeGen {
public:
  CodeGen(llvm::LLVMContext &Context, llvm::StringRef ModuleName,
          const llvm::TargetMachine &TM)
      : Context(Context), M(std::make_unique<llvm::Module>(ModuleName, Context)),
        B(Context) {
    // The data layout tells LLVM the size and alignment of every type on
    // this target; without it pointer arithmetic could not be lowered.
    M->setDataLayout(TM.createDataLayout());
    M->setTargetTriple(TM.getTargetTriple());
  }

  std::unique_ptr<llvm::Module> run(const ModuleDecl &Mod);

private:
  //===--- Types ----------------------------------------------------------===//

  /// The LLVM type of a value held in a register.
  llvm::Type *valueType(QualType T);
  /// The LLVM type of the same value stored in memory. It differs for bool
  /// only: i1 as a value, a whole byte in memory, which is the C ABI.
  /// A class has a memory type and no value type: see isAggregate.
  llvm::Type *memoryType(QualType T);
  llvm::StructType *recordType(const RecordDecl *R);
  /// Whether values of this type live in memory rather than in a register.
  /// Scalars are computed as LLVM values (emitRValue). Class objects are
  /// instead built directly in the storage they are meant for
  /// (emitAggregate), which is how clang does it too.
  static bool isAggregate(QualType T) { return T->isRecord(); }
  /// bool, char and unsigned integers are zero-extended when widened.
  static bool isSigned(QualType T) { return T->isSignedInteger(); }

  //===--- Functions and statements ---------------------------------------===//

  llvm::Function *getFunction(const FunctionDecl *F);
  void emitFunctionBody(const FunctionDecl *F);
  /// Emits S in a scope of its own: the variables it declares are
  /// destroyed when it is left. A declaration is the exception; its
  /// variable belongs to the scope around it.
  void emitStmt(const Stmt *S);
  void emitStmtImpl(const Stmt *S);
  /// For the body of an if or a loop, which is a scope even when it is a
  /// single declaration.
  void emitScoped(const Stmt *S) {
    size_t Mark = Cleanups.size();
    emitStmt(S);
    popCleanupsTo(Mark);
  }
  void emitLocalVar(const VarDecl *V);
  /// The start of a constructor: gives every member its initial value, in
  /// declaration order.
  void emitMemberInits(const FunctionDecl *Ctor);

  //===--- Destruction ----------------------------------------------------===//
  //
  // Kern has no exceptions, so an object can only die at points that are
  // visible in the source: the end of its scope, a break, continue or
  // return that leaves the scope, or the end of the full expression for a
  // temporary. At each such point the destructor calls are simply emitted
  // in line, newest object first.

  /// An object that has to be destroyed later.
  struct Cleanup {
    llvm::Value *Addr;
    QualType Ty;
    /// For a temporary created in code that may not run ("a ? T{} : b"):
    /// a bool that says at run time whether it was created. Null otherwise.
    llvm::Value *Flag;
  };
  static bool needsDestruction(QualType T) {
    return T->isRecord() && T->getRecordDecl()->needsDestruction();
  }
  /// Runs the destructor of the object at Addr, or, for a class without
  /// one, the destructors of its members.
  void emitDestroy(llvm::Value *Addr, QualType T);
  void emitCleanup(const Cleanup &C);
  /// Destroys the variables of every scope being left, down to Depth
  /// entries on the stack, without forgetting them: used by break,
  /// continue and return, after which the scopes are still open in the
  /// source.
  void emitCleanupsTo(size_t Depth) {
    for (size_t I = Cleanups.size(); I-- > Depth;)
      emitCleanup(Cleanups[I]);
  }
  /// The normal end of a scope.
  void popCleanupsTo(size_t Depth) {
    emitCleanupsTo(Depth);
    Cleanups.truncate(Depth);
  }
  /// Registers a temporary that was just created.
  void pushTemporary(llvm::Value *Addr, QualType T);
  /// A full expression: a whole expression statement, initializer or
  /// condition. Temporaries created while it is evaluated are destroyed
  /// when it ends, as in C++.
  struct FullExpr {
    explicit FullExpr(CodeGen &CG) : CG(CG), Mark(CG.Temporaries.size()) {}
    ~FullExpr() {
      for (size_t I = CG.Temporaries.size(); I-- > Mark;)
        CG.emitCleanup(CG.Temporaries[I]);
      CG.Temporaries.truncate(Mark);
    }
    CodeGen &CG;
    size_t Mark;
  };
  /// Evaluates a condition as a full expression.
  llvm::Value *emitCondition(const Expr *E) {
    FullExpr Scope(*this);
    return emitRValue(E);
  }

  llvm::AllocaInst *createAlloca(QualType T, llvm::StringRef Name);
  /// Whether F returns its result through a hidden pointer parameter.
  static bool returnsIndirectly(const FunctionDecl *F) {
    return isAggregate(F->getReturnType());
  }
  llvm::BasicBlock *createBlock(const char *Name) {
    return llvm::BasicBlock::Create(Context, Name, CurFn);
  }
  /// Jumps to Target unless the current block already ended in a return,
  /// break or continue.
  void branchTo(llvm::BasicBlock *Target) {
    if (!B.GetInsertBlock()->hasTerminator())
      B.CreateBr(Target);
  }
  /// Code after a return, break or continue can never run but still has to
  /// go somewhere. It goes into a block nothing jumps to, which is deleted
  /// when the function is finished.
  void startDeadBlock() { B.SetInsertPoint(createBlock("dead")); }

  //===--- Expressions ----------------------------------------------------===//

  /// Evaluates E and returns its value. If E names an object, this reads it.
  llvm::Value *emitRValue(const Expr *E);
  /// Evaluates E, which must name an object, and returns the object's
  /// address.
  llvm::Value *emitLValue(const Expr *E);
  /// Evaluates E, of class type, and leaves the result in the storage at
  /// Dest.
  void emitAggregate(const Expr *E, llvm::Value *Dest);
  /// The address of the object E denotes. If E is a temporary of class
  /// type, it is first evaluated into a fresh stack slot.
  llvm::Value *emitObjectAddress(const Expr *E);
  /// Initializes the storage at Dest from E, whatever kind of type T is.
  void emitInit(const Expr *E, llvm::Value *Dest, QualType T);
  /// Gives the storage at Dest the value an object of type T has when no
  /// initializer is written for it.
  void emitDefaultInit(llvm::Value *Dest, QualType T);
  void emitInitList(const InitListExpr *E, llvm::Value *Dest);
  /// Copies the bytes of an object.
  void emitCopy(llvm::Value *Dest, llvm::Value *Src, QualType T);
  /// Initializes the raw storage at Dest as a copy of the object at Src,
  /// or by moving from it: with the class's copy or move constructor if it
  /// wrote one, member by member if the constructor is the compiler's, or
  /// as plain bytes if nothing in the class needs more than that.
  void emitCopyOrMove(llvm::Value *Dest, llvm::Value *Src, QualType T,
                      bool IsMove);
  llvm::Value *emitMemberAddress(const MemberExpr *E);
  /// The address a reference bound to E holds: the object E names, or a
  /// temporary made to hold E's value.
  llvm::Value *emitReferenceBinding(const Expr *E);

  llvm::Value *emitLoad(llvm::Value *Addr, QualType T);
  void emitStore(llvm::Value *V, llvm::Value *Addr, QualType T);

  llvm::Value *emitUnary(const UnaryExpr *E);
  llvm::Value *emitIncDec(const UnaryExpr *E, bool WantAddress);
  llvm::Value *emitBinary(const BinaryExpr *E);
  llvm::Value *emitAssignment(const BinaryExpr *E, bool WantAddress);
  llvm::Value *emitLogical(const BinaryExpr *E);
  llvm::Value *emitConditional(const ConditionalExpr *E);
  /// Dest receives the result of a call that returns a class; it is null
  /// for every other call.
  llvm::Value *emitCall(const CallExpr *E, llvm::Value *Dest = nullptr);
  llvm::Value *emitBuiltinCall(const BuiltinCallExpr *E);
  /// Template instantiations this module refers to and has not generated
  /// yet.
  llvm::SmallVector<const FunctionDecl *, 16> PendingInstantiations;
  /// Evaluates the arguments of a call to F, left to right, and appends
  /// them to Out.
  void emitCallArgs(const FunctionDecl *F, llvm::ArrayRef<Expr *> Args,
                    llvm::SmallVectorImpl<llvm::Value *> &Out);
  /// An operator applied to an object of class type: a call to the
  /// operator function semantic analysis chose. Dest is as for emitCall.
  llvm::Value *emitOverloadedOperator(const Expr *E,
                                      llvm::Value *Dest = nullptr);
  /// Assigns the object at Src to the one at Dest with the copy or move
  /// assignment operator of their class.
  void emitAssign(llvm::Value *Dest, llvm::Value *Src, QualType T,
                  bool IsMove);
  /// Runs a constructor on the raw storage at Dest.
  void emitConstructorCall(const FunctionDecl *Ctor, llvm::Value *Dest,
                           llvm::ArrayRef<Expr *> Args);

  /// The operation itself, once both operands are values.
  llvm::Value *emitBinaryOp(BinaryOp Op, llvm::Value *L, llvm::Value *R,
                            QualType LT, QualType RT);
  llvm::Value *emitDivRem(bool IsDiv, llvm::Value *L, llvm::Value *R,
                          QualType T);
  llvm::Value *emitShift(bool IsLeft, llvm::Value *L, llvm::Value *R,
                         QualType LT);
  llvm::Value *emitComparison(BinaryOp Op, llvm::Value *L, llvm::Value *R,
                              QualType T);
  /// Pointer plus or minus a number of elements.
  llvm::Value *emitPointerOffset(llvm::Value *Ptr, QualType PtrTy,
                                 llvm::Value *Index, QualType IndexTy,
                                 bool Negate);
  llvm::Value *emitConversion(llvm::Value *V, QualType From, QualType To);

  /// Aborts the program if Cond is true.
  void emitTrapIf(llvm::Value *Cond);

  llvm::LLVMContext &Context;
  std::unique_ptr<llvm::Module> M;
  llvm::IRBuilder<> B;

  /// The stack slot of every local variable and parameter of the current
  /// function.
  llvm::DenseMap<const Decl *, llvm::Value *> Locals;
  llvm::DenseMap<const RecordDecl *, llvm::StructType *> RecordTypes;
  llvm::Function *CurFn = nullptr;
  const FunctionDecl *CurDecl = nullptr;
  /// The 'this' pointer of the member function being emitted.
  llvm::Value *ThisValue = nullptr;
  llvm::BasicBlock *TrapBlock = nullptr;

  /// Local variables that need destruction, oldest first.
  llvm::SmallVector<Cleanup, 16> Cleanups;
  /// Temporaries of the full expression being evaluated.
  llvm::SmallVector<Cleanup, 8> Temporaries;
  /// Non-zero while emitting code that runs only on some paths through
  /// the current full expression: a branch of ?:, the right side of && or ||.
  unsigned ConditionalDepth = 0;

  struct LoopTargets {
    llvm::BasicBlock *Break;
    llvm::BasicBlock *Continue;
    /// How many cleanups were live when the loop body was entered; break
    /// and continue destroy everything above that.
    size_t CleanupDepth;
  };
  llvm::SmallVector<LoopTargets, 4> Loops;
};

//===----------------------------------------------------------------------===//
// Types
//===----------------------------------------------------------------------===//

llvm::Type *CodeGen::valueType(QualType T) {
  // LLVM pointers carry no pointee type; every pointer is just "ptr".
  // A reference is an address too: the address of the object it names.
  if (T->isPointer() || T->isNullPtr() || T->isReference())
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
  if (T->isRecord())
    return recordType(T->getRecordDecl());
  return T->isBool() ? B.getInt8Ty() : valueType(T);
}

// A class becomes an LLVM struct with one element per member, in declaration
// order. LLVM computes offsets and padding from the target's data layout,
// using the same rules as C, so the layout matches the equivalent C struct.
std::string getStructName(const RecordDecl *R);

llvm::StructType *CodeGen::recordType(const RecordDecl *R) {
  llvm::StructType *&Ty = RecordTypes[R];
  if (Ty)
    return Ty;
  // Sema rejected classes that contain themselves, so this recursion ends.
  llvm::SmallVector<llvm::Type *, 8> Elements;
  for (const FieldDecl *F : R->getFields())
    Elements.push_back(memoryType(F->getType()));
  llvm::StructType *Result =
      llvm::StructType::create(Context, Elements, getStructName(R));
  // Look the slot up again: the recursion above may have grown the map.
  RecordTypes[R] = Result;
  return Result;
}

void CodeGen::emitCopyOrMove(llvm::Value *Dest, llvm::Value *Src, QualType T,
                             bool IsMove) {
  const RecordDecl *R = T->getRecordDecl();
  if (R->hasTrivialCopy()) {
    emitCopy(Dest, Src, T);
    return;
  }
  // A class without a move constructor is copied instead, as in C++.
  const FunctionDecl *Ctor = IsMove ? R->getMoveConstructor() : nullptr;
  if (!Ctor) {
    Ctor = R->getCopyConstructor();
    IsMove = false;
  }
  if (!Ctor->isDefaulted()) {
    llvm::Function *Fn = getFunction(Ctor);
    B.CreateCall(Fn, {Dest, Src})->setAttributes(Fn->getAttributes());
    return;
  }
  // The compiler's version: each member is copied or moved in turn.
  for (const FieldDecl *F : R->getFields()) {
    llvm::Value *To = B.CreateStructGEP(recordType(R), Dest, F->getIndex());
    llvm::Value *From = B.CreateStructGEP(recordType(R), Src, F->getIndex());
    if (isAggregate(F->getType()))
      emitCopyOrMove(To, From, F->getType(), IsMove);
    else
      emitStore(emitLoad(From, F->getType()), To, F->getType());
  }
}

void CodeGen::emitAssign(llvm::Value *Dest, llvm::Value *Src, QualType T,
                         bool IsMove) {
  const RecordDecl *R = T->getRecordDecl();
  if (R->hasTrivialCopy()) {
    emitCopy(Dest, Src, T);
    return;
  }
  // A class without a move assignment operator is copied instead.
  const FunctionDecl *Op = IsMove ? R->getMoveAssignment() : nullptr;
  if (!Op) {
    Op = R->getCopyAssignment();
    IsMove = false;
  }
  if (!Op->isDefaulted()) {
    llvm::Function *Fn = getFunction(Op);
    llvm::SmallVector<llvm::Value *, 3> Args;
    if (returnsIndirectly(Op)) {
      // An operator= that returns an object: nobody looks at it here.
      llvm::AllocaInst *Result = createAlloca(Op->getReturnType(), "tmp");
      pushTemporary(Result, Op->getReturnType());
      Args.push_back(Result);
    }
    Args.push_back(Dest);
    Args.push_back(Src);
    B.CreateCall(Fn, Args)->setAttributes(Fn->getAttributes());
    return;
  }
  // The compiler's version: each member is assigned in turn.
  for (const FieldDecl *F : R->getFields()) {
    llvm::Value *To = B.CreateStructGEP(recordType(R), Dest, F->getIndex());
    llvm::Value *From = B.CreateStructGEP(recordType(R), Src, F->getIndex());
    if (isAggregate(F->getType()))
      emitAssign(To, From, F->getType(), IsMove);
    else
      emitStore(emitLoad(From, F->getType()), To, F->getType());
  }
}

void CodeGen::emitCopy(llvm::Value *Dest, llvm::Value *Src, QualType T) {
  const llvm::DataLayout &DL = M->getDataLayout();
  llvm::Type *Ty = memoryType(T);
  // memmove, not memcpy: "a = a" passes the same address twice.
  B.CreateMemMove(Dest, DL.getABITypeAlign(Ty), Src, DL.getABITypeAlign(Ty),
                  DL.getTypeAllocSize(Ty));
}

llvm::Value *CodeGen::emitLoad(llvm::Value *Addr, QualType T) {
  llvm::Value *V = B.CreateLoad(memoryType(T), Addr);
  return T->isBool() ? B.CreateTrunc(V, B.getInt1Ty()) : V;
}

void CodeGen::emitStore(llvm::Value *V, llvm::Value *Addr, QualType T) {
  if (T->isBool())
    V = B.CreateZExt(V, B.getInt8Ty());
  B.CreateStore(V, Addr);
}

//===----------------------------------------------------------------------===//
// Functions
//===----------------------------------------------------------------------===//

/// Appends a module's part of a symbol name, N <part>* _ : net.http is
/// N3net4http_. The root module has none.
void mangleModule(const ModuleDecl *Mod, std::string &Out) {
  if (!Mod || Mod->isRoot())
    return;
  Out += 'N';
  for (llvm::StringRef Rest = Mod->getNamespace(); !Rest.empty();) {
    auto [Part, Tail] = Rest.split("::");
    Out += (llvm::Twine(Part.size()) + Part).str();
    Rest = Tail;
  }
  Out += '_';
}

void mangleType(QualType T, std::string &Out);

/// Appends the name of a class or function, <length><identifier>. An
/// instantiation of a template has its arguments behind it, between I and
/// E: vector<int32_t> is 6vectorIi32E.
void mangleName(const Decl *D, std::string &Out) {
  Out += (llvm::Twine(D->getName().size()) + D->getName()).str();
  if (!D->getTemplate())
    return;
  Out += 'I';
  for (QualType Arg : D->getTemplateArgs())
    mangleType(Arg, Out);
  Out += 'E';
}

/// Appends the encoding of a parameter type to a symbol name.
void mangleType(QualType T, std::string &Out) {
  if (T.isConst())
    Out += 'k';
  if (T->isReference()) {
    Out += T->isRValueReference() ? 'x' : 'r';
    mangleType(T->getReferent(), Out);
  } else if (T->isPointer()) {
    Out += 'p';
    mangleType(T->getPointee(), Out);
  } else if (T->isRecord()) {
    // Two modules may each have a class of this name, and a function can
    // be overloaded on them, so the module is part of the encoding.
    mangleModule(T->getRecordDecl()->getModule(), Out);
    mangleName(T->getRecordDecl(), Out);
  } else {
    static const char *const Codes[] = {
        "v",   "b",   "c",   "i8",  "i16", "i32", "i64", "u8", "u16",
        "u32", "u64", "uz",  "iz",  "f32", "f64", "a",   "n"};
    Out += Codes[static_cast<unsigned>(
        cast<BuiltinType>(T.getType())->getBuiltinKind())];
  }
}

/// The name the linker sees. extern "C" functions and main keep their name.
/// Everything else is mangled, for two reasons: a Kern function called
/// "abs" or "exit" must not collide with the C library, and overloaded
/// functions need different symbols.
///
///   _K <module>? <class>? <name> <param>*
///   <module> is N <length><part>... _ and is left out for the root module
///   <name> is <length><identifier>, C, D, or o<code> for an operator
///
///   class   length + name                      3Vec
///   name    length + name, or C for a constructor, D for the destructor,
///           plus K for a const member function  3dot  C  D  3getK
///   param   '.' + type                          .i32  .rk3Vec  .pkc
///   type    k = const, r = T&, x = T&&, p = pointer, then a built-in code
///           or <module>? length + class name
///
/// So "int32_t Vec::dot(const Vec&) const" is _K3Vec3dotK.rk3Vec. The
/// declaration in a class and a definition outside it have the same
/// parent, name and parameters, and therefore the same symbol.
/// An operator's spelling cannot appear in a symbol, so each operator has
/// a two-letter code, the one the Itanium C++ ABI uses, after an 'o'. A
/// plain name starts with its length, so the two cannot be confused.
std::string mangleOperator(llvm::StringRef Spelling) {
  const char *Code = llvm::StringSwitch<const char *>(Spelling)
                         .Case("+", "pl").Case("-", "mi").Case("*", "ml")
                         .Case("/", "dv").Case("%", "rm").Case("&", "an")
                         .Case("|", "or").Case("^", "eo").Case("<<", "ls")
                         .Case(">>", "rs").Case("==", "eq").Case("=", "aS")
                         .Case("+=", "pL").Case("-=", "mI").Case("*=", "mL")
                         .Case("/=", "dV").Case("%=", "rM").Case("&=", "aN")
                         .Case("|=", "oR").Case("^=", "eO").Case("<<=", "lS")
                         .Case(">>=", "rS").Case("!", "nt").Case("~", "co")
                         .Case("[]", "ix").Case("++", "pp").Case("--", "mm")
                         .Default(nullptr);
  assert(Code && "the parser accepted an operator without a code");
  return std::string("o") + Code;
}

/// The name of a class's LLVM struct type: "Point", or "geom.Point" for a
/// class of module geom.
std::string getStructName(const RecordDecl *R) {
  std::string Name = R->getQualifiedName();
  // "geom::Point" reads as "geom.Point" in LLVM IR, which needs no quotes.
  for (size_t At; (At = Name.find("::")) != std::string::npos;)
    Name.replace(At, 2, ".");
  return Name;
}

/// Whether F comes from a template, as an instantiated function or as a
/// member of an instantiated class.
bool isInstantiated(const FunctionDecl *F) {
  return F->getTemplate() || (F->getParent() && F->getParent()->getTemplate());
}

std::string getSymbolName(const FunctionDecl *F) {
  if (F->isExternC() || F->isMain())
    return F->getName().str();
  std::string Name = "_K";
  mangleModule(F->getOwningModule(), Name);
  if (const RecordDecl *R = F->getParent())
    mangleName(R, Name);
  if (F->isConstructor())
    Name += 'C';
  else if (F->isDestructor())
    Name += 'D';
  else if (F->isOperator())
    Name += mangleOperator(F->getOperatorSpelling());
  else
    mangleName(F, Name);
  if (F->isConst())
    Name += 'K';
  for (const ParamDecl *P : F->getParams()) {
    Name += '.';
    mangleType(P->getType().withoutConst(), Name);
  }
  return Name;
}

llvm::Function *CodeGen::getFunction(const FunctionDecl *F) {
  std::string Name = getSymbolName(F);
  if (llvm::Function *Existing = M->getFunction(Name))
    return Existing;

  // Kern's own convention for class types, used between Kern functions:
  //  - a class argument is passed as a pointer to a copy the caller made;
  //  - a class result is written through a hidden first parameter that
  //    points at storage the caller provides ("sret").
  // No bytes travel in registers, which is not the fastest choice for small
  // classes but is simple and correct. extern "C" functions cannot take
  // classes by value yet, so the C convention never comes into it.
  //
  // A member function is an ordinary function with one more parameter in
  // front: 'this', the address of the object it was called on.
  bool Indirect = returnsIndirectly(F);
  llvm::SmallVector<llvm::Type *, 8> ParamTypes;
  if (Indirect)
    ParamTypes.push_back(B.getPtrTy());
  if (F->isMethod())
    ParamTypes.push_back(B.getPtrTy());
  for (const ParamDecl *P : F->getParams())
    ParamTypes.push_back(isAggregate(P->getType()) ? B.getPtrTy()
                                                   : valueType(P->getType()));
  llvm::Type *RetTy = Indirect ? B.getVoidTy() : valueType(F->getReturnType());
  auto *FnTy = llvm::FunctionType::get(RetTy, ParamTypes, F->isVariadic());
  auto *Fn = llvm::Function::Create(FnTy, llvm::Function::ExternalLinkage,
                                    Name, M.get());
  // An instantiation belongs to no module in particular: every module
  // that uses one generates it, and the linker keeps one copy (spec §8.1).
  // It is generated once the function being worked on is finished.
  if (isInstantiated(F) && F->getBody()) {
    Fn->setLinkage(llvm::Function::LinkOnceODRLinkage);
    PendingInstantiations.push_back(F);
  }
  if (Indirect) {
    Fn->addParamAttr(0, llvm::Attribute::getWithStructRetType(
                            Context, memoryType(F->getReturnType())));
    Fn->addParamAttr(0, llvm::Attribute::NoAlias);
    Fn->getArg(0)->setName("result");
  }
  unsigned FirstParam = Indirect ? 1 : 0;
  if (F->isMethod()) {
    // 'this' always points at an object.
    Fn->addParamAttr(FirstParam, llvm::Attribute::NonNull);
    Fn->getArg(FirstParam)->setName("this");
    ++FirstParam;
  }

  // Integers narrower than a register must say how they are extended; some
  // C ABIs (arm64 on macOS, for one) let the callee rely on it.
  auto ExtAttr = [](QualType T) {
    if (T->isReference())
      return llvm::Attribute::None;
    if (T->isBool() || T->isChar() ||
        (T->isInteger() && T->getIntegerWidth() < 32))
      return T->isSignedInteger() ? llvm::Attribute::SExt
                                  : llvm::Attribute::ZExt;
    return llvm::Attribute::None;
  };
  if (auto A = ExtAttr(F->getReturnType()); A != llvm::Attribute::None)
    Fn->addRetAttr(A);
  for (unsigned I = 0; I != F->getParams().size(); ++I) {
    const ParamDecl *P = F->getParams()[I];
    if (auto A = ExtAttr(P->getType()); A != llvm::Attribute::None)
      Fn->addParamAttr(FirstParam + I, A);
    if (!P->getName().empty())
      Fn->getArg(FirstParam + I)->setName(P->getName());
  }
  return Fn;
}

llvm::AllocaInst *CodeGen::createAlloca(QualType T, llvm::StringRef Name) {
  // All stack slots go to the top of the entry block. That is where LLVM's
  // mem2reg pass looks for them when it turns variables into SSA values,
  // and it keeps a variable declared in a loop from growing the stack on
  // every iteration.
  llvm::BasicBlock &Entry = CurFn->getEntryBlock();
  auto Pos = Entry.begin();
  while (Pos != Entry.end() && isa<llvm::AllocaInst>(*Pos))
    ++Pos; // after the slots already there, to keep declaration order
  llvm::IRBuilder<> EntryBuilder(&Entry, Pos);
  return EntryBuilder.CreateAlloca(memoryType(T), nullptr, Name);
}

void CodeGen::emitFunctionBody(const FunctionDecl *F) {
  CurFn = getFunction(F);
  CurDecl = F;
  TrapBlock = nullptr;
  Locals.clear();
  Cleanups.clear();
  Temporaries.clear();
  ConditionalDepth = 0;

  B.SetInsertPoint(createBlock("entry"));

  // Parameters arrive as values. Copying each into a stack slot makes them
  // ordinary variables that can be assigned to and have their address taken.
  unsigned FirstParam = returnsIndirectly(F) ? 1 : 0;
  ThisValue = F->isMethod() ? CurFn->getArg(FirstParam++) : nullptr;
  for (unsigned I = 0; I != F->getParams().size(); ++I) {
    const ParamDecl *P = F->getParams()[I];
    llvm::Argument *Arg = CurFn->getArg(FirstParam + I);
    // The definition's parameter names win over the declaration's.
    if (!P->getName().empty())
      Arg->setName(P->getName());
    if (isAggregate(P->getType()) || P->getType()->isReference()) {
      // A class: the caller already made a copy just for this call and
      // passed its address, so that copy is the parameter.
      // A reference: the argument is the address of the object referred
      // to, and a reference can never be made to refer to something else,
      // so no slot is needed.
      Locals[P] = Arg;
      continue;
    }
    llvm::AllocaInst *Slot = createAlloca(P->getType(), P->getName());
    emitStore(Arg, Slot, P->getType());
    Locals[P] = Slot;
  }

  if (F->isConstructor())
    emitMemberInits(F);
  if (F->isDestructor()) {
    // After the body, the members are destroyed in reverse order. They
    // are registered like local variables declared before the body, so
    // every way out of the destructor destroys them.
    const RecordDecl *R = F->getParent();
    for (const FieldDecl *Field : R->getFields())
      if (needsDestruction(Field->getType()))
        Cleanups.push_back({B.CreateStructGEP(recordType(R), ThisValue,
                                              Field->getIndex(),
                                              Field->getName()),
                            Field->getType(), nullptr});
  }

  emitStmt(F->getBody());

  // Falling off the end. Sema proved this cannot happen in a function that
  // returns a value, except for main, where it means "return 0".
  if (!B.GetInsertBlock()->hasTerminator()) {
    emitCleanupsTo(0);
    if (F->getReturnType()->isVoid())
      B.CreateRetVoid();
    else if (F->isMain())
      B.CreateRet(B.getInt32(0));
    else
      B.CreateUnreachable();
  }

  // Keep the rarely taken trap block out of the middle of the function.
  if (TrapBlock)
    TrapBlock->moveAfter(&CurFn->back());

  llvm::EliminateUnreachableBlocks(*CurFn);
}

std::unique_ptr<llvm::Module> CodeGen::run(const ModuleDecl &Mod) {
  // Declare everything first so that the order of definitions is free.
  // Classes need nothing up front: their LLVM types are made on first use.
  // A member function is either defined inside its class or by a separate
  // top-level "T C::f() {...}"; both kinds are collected here.
  // Only what this module defines is collected. A function of another
  // module is declared when a call first refers to it, and the linker
  // finds its definition in that module's object file.
  llvm::SmallVector<const FunctionDecl *, 32> Functions;
  for (const TranslationUnit *TU : Mod.getFiles())
    for (const Decl *D : TU->getDecls()) {
      if (const auto *F = dyn_cast<FunctionDecl>(D))
        Functions.push_back(F);
      else if (const auto *R = dyn_cast<RecordDecl>(D)) {
        Functions.append(R->getConstructors().begin(),
                         R->getConstructors().end());
        if (R->getDestructor())
          Functions.push_back(R->getDestructor());
        Functions.append(R->getMethods().begin(), R->getMethods().end());
      }
    }
  for (const FunctionDecl *F : Functions)
    getFunction(F);
  for (const FunctionDecl *F : Functions)
    if (F->getBody())
      emitFunctionBody(F);
  // Generating one instantiation can call for more: the list grows while
  // it is walked.
  for (size_t I = 0; I != PendingInstantiations.size(); ++I) {
    const FunctionDecl *F = PendingInstantiations[I];
    // Semantic analysis checks the body of every instantiation the
    // program uses. Generating code from a tree that was never checked
    // would go wrong in ways that are hard to trace back to here.
    if (!F->isLateChecked())
      llvm::report_fatal_error(
          llvm::Twine("kernc: internal error: '") + getSymbolName(F) +
          "' is used but semantic analysis did not mark it as used");
    emitFunctionBody(F);
  }

  // A failure here is a bug in this file, never in the user's program.
  if (llvm::verifyModule(*M, &llvm::errs()))
    llvm::report_fatal_error("kernc generated invalid LLVM IR");
  return std::move(M);
}

//===----------------------------------------------------------------------===//
// Statements
//===----------------------------------------------------------------------===//

void CodeGen::emitLocalVar(const VarDecl *V) {
  QualType T = V->getType();
  if (T->isReference()) {
    // A reference is bound once and never changes, so it needs no storage
    // of its own: the name simply stands for the address it was bound to.
    const Expr *Init = V->getInitArgs()[0];
    QualType InitTy = Init->getType();
    // A member of a temporary: "const T& r = f().m;". The temporary dies
    // at the end of this declaration, so the reference keeps its own copy
    // of the member (moved out of the temporary).
    bool IsTemporaryMember = Init->isXValue() && isa<MemberExpr>(Init);
    if ((!Init->isGLValue() || IsTemporaryMember) && isAggregate(InitTy)) {
      // "const T& r = T{...};" The temporary lives as long as the
      // reference does (lifetime extension), so it is created and
      // destroyed like a local variable.
      llvm::AllocaInst *Slot = createAlloca(InitTy, V->getName());
      {
        FullExpr Scope(*this);
        emitAggregate(Init, Slot);
      }
      Locals[V] = Slot;
      if (needsDestruction(InitTy))
        Cleanups.push_back({Slot, InitTy, nullptr});
      return;
    }
    FullExpr Scope(*this);
    Locals[V] = emitReferenceBinding(Init);
    return;
  }
  llvm::AllocaInst *Slot = createAlloca(T, V->getName());
  Locals[V] = Slot;

  {
    FullExpr Scope(*this);
    if (!V->getInitArgs().empty())
      emitInit(V->getInitArgs()[0], Slot, T);
    else if (V->getInitStyle() == VarDecl::InitStyle::None)
      emitDefaultInit(Slot, T); // "T x;", a class whose members have defaults
    else
      B.CreateStore(llvm::Constant::getNullValue(memoryType(T)), Slot); // T x{};
  }
  // Registered only now: the variable exists once its initializer is done.
  if (needsDestruction(T))
    Cleanups.push_back({Slot, T, nullptr});
}

void CodeGen::emitMemberInits(const FunctionDecl *Ctor) {
  const RecordDecl *R = Ctor->getParent();
  for (const FieldDecl *F : R->getFields()) {
    llvm::Value *Addr = B.CreateStructGEP(recordType(R), ThisValue,
                                          F->getIndex(), F->getName());
    // The value comes from the member initializer list, else from the
    // member's default, else from its type's default constructor.
    const Expr *Init = F->getDefaultInit();
    for (const MemberInit &MI : Ctor->getMemberInits())
      if (MI.Field == F)
        Init = MI.Init;
    FullExpr Scope(*this);
    if (Init)
      emitInit(Init, Addr, F->getType());
    else
      emitDefaultInit(Addr, F->getType());
  }
}

//===----------------------------------------------------------------------===//
// Destruction
//===----------------------------------------------------------------------===//

void CodeGen::emitDestroy(llvm::Value *Addr, QualType T) {
  const RecordDecl *R = T->getRecordDecl();
  if (const FunctionDecl *D = R->getDestructor()) {
    // The destructor function destroys the members itself after its body.
    llvm::Function *Fn = getFunction(D);
    B.CreateCall(Fn, {Addr})->setAttributes(Fn->getAttributes());
    return;
  }
  // No destructor of its own: only the members have something to do.
  llvm::ArrayRef<FieldDecl *> Fields = R->getFields();
  for (size_t I = Fields.size(); I-- > 0;)
    if (needsDestruction(Fields[I]->getType()))
      emitDestroy(B.CreateStructGEP(recordType(R), Addr, I),
                  Fields[I]->getType());
}

void CodeGen::emitCleanup(const Cleanup &C) {
  if (!C.Flag) {
    emitDestroy(C.Addr, C.Ty);
    return;
  }
  llvm::BasicBlock *Destroy = createBlock("cleanup");
  llvm::BasicBlock *Done = createBlock("cleanup.done");
  B.CreateCondBr(B.CreateLoad(B.getInt1Ty(), C.Flag), Destroy, Done);
  B.SetInsertPoint(Destroy);
  emitDestroy(C.Addr, C.Ty);
  // Reset for the next time this expression runs, in a loop for example.
  B.CreateStore(B.getFalse(), C.Flag);
  B.CreateBr(Done);
  B.SetInsertPoint(Done);
}

void CodeGen::pushTemporary(llvm::Value *Addr, QualType T) {
  if (!needsDestruction(T))
    return;
  llvm::Value *Flag = nullptr;
  if (ConditionalDepth != 0) {
    // The flag starts out false at function entry. The store goes right
    // after the allocas, which keeps them together at the top.
    llvm::BasicBlock &Entry = CurFn->getEntryBlock();
    auto Pos = Entry.begin();
    while (Pos != Entry.end() && isa<llvm::AllocaInst>(*Pos))
      ++Pos;
    llvm::IRBuilder<> EntryBuilder(&Entry, Pos);
    Flag = EntryBuilder.CreateAlloca(B.getInt1Ty(), nullptr, "cleanup.active");
    EntryBuilder.CreateStore(B.getFalse(), Flag);
    B.CreateStore(B.getTrue(), Flag);
  }
  Temporaries.push_back({Addr, T, Flag});
}

void CodeGen::emitInit(const Expr *E, llvm::Value *Dest, QualType T) {
  if (isAggregate(T))
    emitAggregate(E, Dest); // built in place, no temporary and no copy
  else
    emitStore(emitRValue(E), Dest, T);
}

void CodeGen::emitDefaultInit(llvm::Value *Dest, QualType T) {
  if (!isAggregate(T)) {
    B.CreateStore(llvm::Constant::getNullValue(memoryType(T)), Dest);
    return;
  }
  const RecordDecl *R = T->getRecordDecl();
  if (const FunctionDecl *Ctor = R->getDefaultConstructor()) {
    emitConstructorCall(Ctor, Dest, {});
    return;
  }
  for (const FieldDecl *F : R->getFields()) {
    llvm::Value *Addr = B.CreateStructGEP(recordType(R), Dest, F->getIndex());
    if (F->getDefaultInit())
      emitInit(F->getDefaultInit(), Addr, F->getType());
    else
      emitDefaultInit(Addr, F->getType());
  }
}

// T{a, b}: each value initializes the member in the same position; the
// members after the last value get their default.
void CodeGen::emitInitList(const InitListExpr *E, llvm::Value *Dest) {
  const RecordDecl *R = E->getType()->getRecordDecl();
  llvm::ArrayRef<Expr *> Args = E->getArgs();
  if (E->isCopy()) { // "T{other}" for a class without constructors
    emitAggregate(Args[0], Dest);
    return;
  }
  // A class with constructors: the values are arguments to one of them.
  if (const FunctionDecl *Ctor = E->getConstructor()) {
    if (Ctor == R->getCopyConstructor() || Ctor == R->getMoveConstructor()) {
      // "T{other}". If other is a temporary, the new object is built
      // directly from it and no constructor runs (copy elision, as C++
      // guarantees since C++17).
      const Expr *Source = Args[0];
      if (!Source->isGLValue()) {
        emitAggregate(Source, Dest);
        return;
      }
      if (Ctor->isDefaulted()) {
        emitCopyOrMove(Dest, emitLValue(Source), E->getType(),
                       Ctor == R->getMoveConstructor());
        return;
      }
    }
    emitConstructorCall(Ctor, Dest, Args);
    return;
  }
  for (const FieldDecl *F : R->getFields()) {
    llvm::Value *Addr = B.CreateStructGEP(recordType(R), Dest, F->getIndex());
    if (F->getIndex() < Args.size())
      emitInit(Args[F->getIndex()], Addr, F->getType());
    else if (F->getDefaultInit())
      emitInit(F->getDefaultInit(), Addr, F->getType());
    else
      emitDefaultInit(Addr, F->getType());
  }
}

void CodeGen::emitStmt(const Stmt *S) {
  if (isa<DeclStmt>(S)) {
    emitStmtImpl(S);
    return;
  }
  size_t Mark = Cleanups.size();
  emitStmtImpl(S);
  popCleanupsTo(Mark);
}

void CodeGen::emitStmtImpl(const Stmt *S) {
  switch (S->getKind()) {
  case Stmt::K_Compound:
    for (const Stmt *Child : cast<CompoundStmt>(S)->getBody())
      emitStmt(Child);
    return;

  case Stmt::K_Decl:
    emitLocalVar(cast<DeclStmt>(S)->getVar());
    return;

  case Stmt::K_Expr: {
    const Expr *E = cast<ExprStmt>(S)->getExpr();
    FullExpr Scope(*this);
    // The value is thrown away, but a class value still needs somewhere to
    // be built.
    if (isAggregate(E->getType()))
      emitObjectAddress(E);
    else
      emitRValue(E);
    return;
  }

  case Stmt::K_Null:
    return;

  case Stmt::K_If: {
    //        cond ──true──> then ──┐
    //          └───false──> else ──┴─> end
    const auto *If = cast<IfStmt>(S);
    if (If->getInit())
      emitStmt(If->getInit());

    llvm::BasicBlock *Then = createBlock("if.then");
    llvm::BasicBlock *End = createBlock("if.end");
    llvm::BasicBlock *Else = If->getElse() ? createBlock("if.else") : End;
    B.CreateCondBr(emitCondition(If->getCond()), Then, Else);

    B.SetInsertPoint(Then);
    emitScoped(If->getThen());
    branchTo(End);

    if (If->getElse()) {
      B.SetInsertPoint(Else);
      emitScoped(If->getElse());
      branchTo(End);
    }
    B.SetInsertPoint(End);
    return;
  }

  case Stmt::K_While: {
    //   ┌─> cond ──true──> body ─┐
    //   │     └──false──> end    │
    //   └────────────────────────┘
    const auto *W = cast<WhileStmt>(S);
    llvm::BasicBlock *Cond = createBlock("while.cond");
    llvm::BasicBlock *Body = createBlock("while.body");
    llvm::BasicBlock *End = createBlock("while.end");

    B.CreateBr(Cond);
    B.SetInsertPoint(Cond);
    B.CreateCondBr(emitCondition(W->getCond()), Body, End);

    B.SetInsertPoint(Body);
    Loops.push_back({End, Cond, Cleanups.size()});
    emitScoped(W->getBody());
    Loops.pop_back();
    branchTo(Cond);

    B.SetInsertPoint(End);
    return;
  }

  case Stmt::K_Do: {
    // The body runs before the first test; 'continue' jumps to the test.
    const auto *D = cast<DoStmt>(S);
    llvm::BasicBlock *Body = createBlock("do.body");
    llvm::BasicBlock *Cond = createBlock("do.cond");
    llvm::BasicBlock *End = createBlock("do.end");

    B.CreateBr(Body);
    B.SetInsertPoint(Body);
    Loops.push_back({End, Cond, Cleanups.size()});
    emitScoped(D->getBody());
    Loops.pop_back();
    branchTo(Cond);

    B.SetInsertPoint(Cond);
    B.CreateCondBr(emitCondition(D->getCond()), Body, End);

    B.SetInsertPoint(End);
    return;
  }

  case Stmt::K_For: {
    //   init ─> cond ──true──> body ─> inc ─┐
    //            ^ └──false──> end          │
    //            └──────────────────────────┘
    // 'continue' jumps to inc, not to cond.
    const auto *F = cast<ForStmt>(S);
    if (F->getInit())
      emitStmt(F->getInit());

    llvm::BasicBlock *Cond = createBlock("for.cond");
    llvm::BasicBlock *Body = createBlock("for.body");
    llvm::BasicBlock *Inc = createBlock("for.inc");
    llvm::BasicBlock *End = createBlock("for.end");

    B.CreateBr(Cond);
    B.SetInsertPoint(Cond);
    if (F->getCond())
      B.CreateCondBr(emitCondition(F->getCond()), Body, End);
    else
      B.CreateBr(Body); // for (;;)

    B.SetInsertPoint(Body);
    Loops.push_back({End, Inc, Cleanups.size()});
    emitScoped(F->getBody());
    Loops.pop_back();
    branchTo(Inc);

    B.SetInsertPoint(Inc);
    if (F->getInc()) {
      FullExpr Scope(*this);
      if (isAggregate(F->getInc()->getType()))
        emitObjectAddress(F->getInc());
      else
        emitRValue(F->getInc());
    }
    B.CreateBr(Cond);

    B.SetInsertPoint(End);
    return;
  }

  case Stmt::K_Return: {
    const auto *R = cast<ReturnStmt>(S);
    // The value is computed first, then its temporaries die, then every
    // local variable of the function, and only then does control leave.
    llvm::Value *Result = nullptr;
    if (R->getValue()) {
      FullExpr Scope(*this);
      if (returnsIndirectly(CurDecl)) // built in the caller's storage
        emitAggregate(R->getValue(), CurFn->getArg(0));
      else if (CurDecl->getReturnType()->isReference())
        Result = emitReferenceBinding(R->getValue());
      else
        Result = emitRValue(R->getValue());
    }
    emitCleanupsTo(0);
    if (Result)
      B.CreateRet(Result);
    else
      B.CreateRetVoid();
    startDeadBlock();
    return;
  }

  case Stmt::K_Break:
    emitCleanupsTo(Loops.back().CleanupDepth);
    B.CreateBr(Loops.back().Break);
    startDeadBlock();
    return;

  case Stmt::K_Continue:
    emitCleanupsTo(Loops.back().CleanupDepth);
    B.CreateBr(Loops.back().Continue);
    startDeadBlock();
    return;
  }
}

//===----------------------------------------------------------------------===//
// Expressions
//===----------------------------------------------------------------------===//

llvm::Value *CodeGen::emitLValue(const Expr *E) {
  // An operator function returning "T&": "v[i]", "a = b", "++it".
  if (getOperatorDecl(E))
    return emitOverloadedOperator(E);

  switch (E->getKind()) {
  case Expr::K_DeclRef: {
    const Decl *D = cast<DeclRefExpr>(E)->getDecl();
    // A data member named inside a member function: this->m.
    if (const auto *F = dyn_cast<FieldDecl>(D))
      return B.CreateStructGEP(recordType(CurDecl->getParent()), ThisValue,
                               F->getIndex(), F->getName());
    // For a reference this is the address of the object it is bound to.
    return Locals.lookup(D);
  }

  case Expr::K_Call: // a call returning T& or T&& gives the object's address
    return emitCall(cast<CallExpr>(E));

  case Expr::K_Move: // the same object; only what may be done to it changed
    return emitLValue(cast<MoveExpr>(E)->getOperand());

  case Expr::K_Conditional: {
    // Both branches are lvalues of one type: the address of the chosen one.
    const auto *C = cast<ConditionalExpr>(E);
    llvm::BasicBlock *Then = createBlock("cond.then");
    llvm::BasicBlock *Else = createBlock("cond.else");
    llvm::BasicBlock *End = createBlock("cond.end");
    B.CreateCondBr(emitRValue(C->getCond()), Then, Else);
    ++ConditionalDepth;
    B.SetInsertPoint(Then);
    llvm::Value *ThenAddr = emitLValue(C->getThen());
    llvm::BasicBlock *ThenEnd = B.GetInsertBlock();
    B.CreateBr(End);
    B.SetInsertPoint(Else);
    llvm::Value *ElseAddr = emitLValue(C->getElse());
    llvm::BasicBlock *ElseEnd = B.GetInsertBlock();
    B.CreateBr(End);
    --ConditionalDepth;
    B.SetInsertPoint(End);
    llvm::PHINode *Phi = B.CreatePHI(ThenAddr->getType(), 2);
    Phi->addIncoming(ThenAddr, ThenEnd);
    Phi->addIncoming(ElseAddr, ElseEnd);
    return Phi;
  }

  case Expr::K_Paren:
    return emitLValue(cast<ParenExpr>(E)->getInner());

  case Expr::K_Unary: {
    const auto *U = cast<UnaryExpr>(E);
    // The address of *p is the value of p.
    if (U->getOp() == UnaryOp::Deref)
      return emitRValue(U->getOperand());
    return emitIncDec(U, /*WantAddress=*/true); // ++x and --x
  }

  case Expr::K_Subscript: {
    // p[i] is *(p + i).
    const auto *Sub = cast<SubscriptExpr>(E);
    llvm::Value *Base = emitRValue(Sub->getBase());
    llvm::Value *Index = emitRValue(Sub->getIndex());
    return emitPointerOffset(Base, Sub->getBase()->getType(), Index,
                             Sub->getIndex()->getType(), /*Negate=*/false);
  }

  case Expr::K_Binary:
    return emitAssignment(cast<BinaryExpr>(E), /*WantAddress=*/true);

  case Expr::K_Member:
    return emitMemberAddress(cast<MemberExpr>(E));

  default:
    llvm_unreachable("not an lvalue expression");
  }
}

llvm::Value *CodeGen::emitObjectAddress(const Expr *E) {
  if (E->isGLValue())
    return emitLValue(E);
  llvm::AllocaInst *Temp = createAlloca(E->getType(), "tmp");
  emitAggregate(E, Temp);
  pushTemporary(Temp, E->getType());
  return Temp;
}

llvm::Value *CodeGen::emitReferenceBinding(const Expr *E) {
  if (E->isGLValue() || isAggregate(E->getType()))
    return emitObjectAddress(E);
  // "const int32_t& r = 5": the value needs an object to live in.
  llvm::AllocaInst *Temp = createAlloca(E->getType(), "ref.tmp");
  emitStore(emitRValue(E), Temp, E->getType());
  return Temp;
}

llvm::Value *CodeGen::emitMemberAddress(const MemberExpr *E) {
  // p->m starts from the pointer's value; o.m from o's address, which for a
  // temporary such as f().m means giving the temporary a stack slot first.
  const Expr *Base = E->getBase();
  llvm::Value *Object =
      E->isArrow() ? emitRValue(Base) : emitObjectAddress(Base);
  QualType ObjectTy =
      E->isArrow() ? Base->getType()->getPointee() : Base->getType();
  return B.CreateStructGEP(recordType(ObjectTy->getRecordDecl()), Object,
                           cast<FieldDecl>(E->getMember())->getIndex(), E->getName());
}

void CodeGen::emitAggregate(const Expr *E, llvm::Value *Dest) {
  // An expression that names an existing object: the new object is a
  // copy of it, or, for std::move(x) and the like, takes over its value.
  if (E->isGLValue()) {
    bool IsMove = E->isXValue() && !E->getType().isConst();
    emitCopyOrMove(Dest, emitLValue(E), E->getType(), IsMove);
    return;
  }
  if (getOperatorDecl(E)) { // "a + b" builds its result straight in Dest
    emitOverloadedOperator(E, Dest);
    return;
  }

  switch (E->getKind()) {
  case Expr::K_Paren:
    emitAggregate(cast<ParenExpr>(E)->getInner(), Dest);
    return;
  case Expr::K_InitList:
    emitInitList(cast<InitListExpr>(E), Dest);
    return;
  case Expr::K_Call:
    emitCall(cast<CallExpr>(E), Dest);
    return;
  case Expr::K_Cast: // a cast to the operand's own type
    emitAggregate(cast<CastExpr>(E)->getOperand(), Dest);
    return;
  case Expr::K_ImplicitCast: // a temporary bound to "const T&"
    emitAggregate(cast<ImplicitCastExpr>(E)->getOperand(), Dest);
    return;
  case Expr::K_Move: // std::move of a temporary: nothing to move from
    emitAggregate(cast<MoveExpr>(E)->getOperand(), Dest);
    return;
  case Expr::K_Member: // f().m, a member of a temporary
    emitCopy(Dest, emitMemberAddress(cast<MemberExpr>(E)), E->getType());
    return;
  case Expr::K_Conditional: {
    // Only the chosen branch is evaluated, straight into Dest.
    const auto *C = cast<ConditionalExpr>(E);
    llvm::BasicBlock *Then = createBlock("cond.then");
    llvm::BasicBlock *Else = createBlock("cond.else");
    llvm::BasicBlock *End = createBlock("cond.end");
    B.CreateCondBr(emitRValue(C->getCond()), Then, Else);
    ++ConditionalDepth;
    B.SetInsertPoint(Then);
    emitAggregate(C->getThen(), Dest);
    B.CreateBr(End);
    B.SetInsertPoint(Else);
    emitAggregate(C->getElse(), Dest);
    B.CreateBr(End);
    --ConditionalDepth;
    B.SetInsertPoint(End);
    return;
  }
  default:
    llvm_unreachable("not an expression of class type");
  }
}

// The memory functions (spec §11). Memory comes from the C library.
llvm::Value *CodeGen::emitBuiltinCall(const BuiltinCallExpr *E) {
  llvm::Type *PtrTy = llvm::PointerType::getUnqual(Context);
  llvm::IntegerType *SizeTy = M->getDataLayout().getIntPtrType(Context);
  QualType T = E->getObjectType();

  switch (E->getFn()) {
  case BuiltinFn::Allocate: {
    // count * sizeof(T) must not wrap around: the caller would get less
    // memory than it asked for and write past the end of it.
    llvm::Value *Count = emitRValue(E->getArgs()[0]);
    llvm::Value *Size = llvm::ConstantInt::get(
        SizeTy, M->getDataLayout().getTypeAllocSize(memoryType(T)));
    llvm::Value *Product = B.CreateBinaryIntrinsic(
        llvm::Intrinsic::umul_with_overflow, Count, Size);
    emitTrapIf(B.CreateExtractValue(Product, 1));
    llvm::FunctionCallee Malloc = M->getOrInsertFunction(
        "malloc", llvm::FunctionType::get(PtrTy, {SizeTy}, false));
    return B.CreateCall(Malloc, {B.CreateExtractValue(Product, 0)});
  }
  case BuiltinFn::Deallocate: {
    llvm::Value *Ptr = emitRValue(E->getArgs()[0]);
    emitRValue(E->getArgs()[1]); // evaluated for its side effects only
    llvm::FunctionCallee Free = M->getOrInsertFunction(
        "free", llvm::FunctionType::get(B.getVoidTy(), {PtrTy}, false));
    B.CreateCall(Free, {Ptr});
    return nullptr;
  }
  case BuiltinFn::ConstructAt: {
    llvm::Value *Ptr = emitRValue(E->getArgs()[0]);
    emitInit(E->getInit(), Ptr, T);
    return Ptr;
  }
  case BuiltinFn::DestroyAt: {
    llvm::Value *Ptr = emitRValue(E->getArgs()[0]);
    if (needsDestruction(T))
      emitDestroy(Ptr, T);
    return nullptr;
  }
  }
  llvm_unreachable("unknown builtin");
}

llvm::Value *CodeGen::emitRValue(const Expr *E) {
  QualType T = E->getType();
  assert(!isAggregate(T) && "class values are built with emitAggregate");

  if (getOperatorDecl(E)) {
    llvm::Value *V = emitOverloadedOperator(E);
    // An operator function returning T& yields an address.
    return E->isGLValue() ? emitLoad(V, T) : V;
  }

  switch (E->getKind()) {
  case Expr::K_IntegerLiteral:
    return llvm::ConstantInt::get(valueType(T),
                                  cast<IntegerLiteral>(E)->getValue());

  case Expr::K_FloatLiteral: {
    // Parse the digits straight into the target format, so that 0.1f is
    // rounded once rather than through double.
    llvm::SmallString<32> Digits;
    for (char C : cast<FloatLiteral>(E)->getText())
      if (C != '\'' && C != 'f' && C != 'F')
        Digits.push_back(C);
    llvm::APFloat Value(valueType(T)->getFltSemantics());
    llvm::consumeError(
        Value.convertFromString(Digits, llvm::APFloat::rmNearestTiesToEven)
            .takeError());
    return llvm::ConstantFP::get(valueType(T), Value);
  }

  case Expr::K_BoolLiteral:
    return B.getInt1(cast<BoolLiteral>(E)->getValue());

  case Expr::K_CharLiteral:
    return B.getInt8(cast<CharLiteral>(E)->getValue());

  case Expr::K_StringLiteral:
    // A private constant array with a terminating NUL; its address is the
    // value of the literal.
    return B.CreateGlobalString(cast<StringLiteral>(E)->getBytes(), ".str");

  case Expr::K_NullptrLiteral:
    return llvm::ConstantPointerNull::get(B.getPtrTy());

  case Expr::K_DeclRef:
  case Expr::K_Subscript:
    return emitLoad(emitLValue(E), T);

  case Expr::K_Member:
    return emitLoad(emitMemberAddress(cast<MemberExpr>(E)), T);

  case Expr::K_InitList: {
    // A scalar: int32_t{} is zero, int32_t{x} is x.
    const auto *L = cast<InitListExpr>(E);
    if (L->getArgs().empty())
      return llvm::Constant::getNullValue(valueType(T));
    return emitRValue(L->getArgs()[0]);
  }

  case Expr::K_Paren:
    return emitRValue(cast<ParenExpr>(E)->getInner());

  case Expr::K_Unary:
    return emitUnary(cast<UnaryExpr>(E));
  case Expr::K_Binary:
    return emitBinary(cast<BinaryExpr>(E));
  case Expr::K_Conditional:
    return emitConditional(cast<ConditionalExpr>(E));
  case Expr::K_Call: {
    llvm::Value *V = emitCall(cast<CallExpr>(E));
    // A call returning T& yields an address; the value is behind it.
    return E->isGLValue() ? emitLoad(V, T) : V;
  }

  case Expr::K_Move:
    return emitRValue(cast<MoveExpr>(E)->getOperand());

  case Expr::K_BuiltinCall:
    return emitBuiltinCall(cast<BuiltinCallExpr>(E));

  case Expr::K_This:
    return ThisValue;

  case Expr::K_Cast: {
    const Expr *Operand = cast<CastExpr>(E)->getOperand();
    return emitConversion(emitRValue(Operand), Operand->getType(), T);
  }
  case Expr::K_ImplicitCast: {
    const Expr *Operand = cast<ImplicitCastExpr>(E)->getOperand();
    return emitConversion(emitRValue(Operand), Operand->getType(), T);
  }
  }
  llvm_unreachable("unknown expression kind");
}

llvm::Value *CodeGen::emitUnary(const UnaryExpr *E) {
  QualType T = E->getType();
  switch (E->getOp()) {
  case UnaryOp::Plus:
    return emitRValue(E->getOperand());
  case UnaryOp::Minus: {
    llvm::Value *V = emitRValue(E->getOperand());
    // Integer negation wraps (spec §4.2), so no "nsw" flag.
    return T->isFloating() ? B.CreateFNeg(V) : B.CreateNeg(V);
  }
  case UnaryOp::LogicalNot:
  case UnaryOp::BitNot:
    return B.CreateNot(emitRValue(E->getOperand()));
  case UnaryOp::Deref:
    return emitLoad(emitRValue(E->getOperand()), T);
  case UnaryOp::AddrOf:
    return emitLValue(E->getOperand());
  case UnaryOp::PreInc:
  case UnaryOp::PreDec:
  case UnaryOp::PostInc:
  case UnaryOp::PostDec:
    return emitIncDec(E, /*WantAddress=*/false);
  }
  llvm_unreachable("unknown unary operator");
}

llvm::Value *CodeGen::emitIncDec(const UnaryExpr *E, bool WantAddress) {
  QualType T = E->getOperand()->getType();
  bool IsInc = E->getOp() == UnaryOp::PreInc || E->getOp() == UnaryOp::PostInc;

  llvm::Value *Addr = emitLValue(E->getOperand());
  llvm::Value *Old = emitLoad(Addr, T);
  llvm::Value *New;
  if (T->isPointer()) {
    New = emitPointerOffset(Old, T, B.getInt64(1),
                            /*IndexTy=*/QualType(), /*Negate=*/!IsInc);
  } else if (T->isFloating()) {
    llvm::Value *One = llvm::ConstantFP::get(valueType(T), 1.0);
    New = IsInc ? B.CreateFAdd(Old, One) : B.CreateFSub(Old, One);
  } else {
    llvm::Value *One = llvm::ConstantInt::get(valueType(T), 1);
    New = IsInc ? B.CreateAdd(Old, One) : B.CreateSub(Old, One);
  }
  emitStore(New, Addr, T);

  if (WantAddress)
    return Addr;
  return isPostfix(E->getOp()) ? Old : New;
}

llvm::Value *CodeGen::emitBinary(const BinaryExpr *E) {
  BinaryOp Op = E->getOp();
  if (isAssignment(Op))
    return emitAssignment(E, /*WantAddress=*/false);
  if (Op == BinaryOp::LogicalAnd || Op == BinaryOp::LogicalOr)
    return emitLogical(E);

  // Left operand first, always (spec §7.1).
  llvm::Value *L = emitRValue(E->getLHS());
  llvm::Value *R = emitRValue(E->getRHS());
  return emitBinaryOp(Op, L, R, E->getLHS()->getType(), E->getRHS()->getType());
}

llvm::Value *CodeGen::emitAssignment(const BinaryExpr *E, bool WantAddress) {
  QualType T = E->getLHS()->getType();

  // Kern evaluates strictly left to right, so the destination is computed
  // before the value. (C++17 does it the other way round for assignments.)
  llvm::Value *Addr = emitLValue(E->getLHS());
  if (isAggregate(T)) {
    // The right side is completed before the left side is overwritten, so
    // "p = Point{p.y, p.x}" reads the old members.
    emitCopy(Addr, emitObjectAddress(E->getRHS()), T);
    return Addr;
  }
  llvm::Value *Value;
  if (E->getOp() == BinaryOp::Assign) {
    Value = emitRValue(E->getRHS());
  } else {
    llvm::Value *Old = emitLoad(Addr, T);
    llvm::Value *R = emitRValue(E->getRHS());
    Value = emitBinaryOp(getUnderlyingOp(E->getOp()), Old, R, T,
                         E->getRHS()->getType());
  }
  emitStore(Value, Addr, T);
  return WantAddress ? Addr : Value;
}

// a && b: b is evaluated only if a is true. The result is a phi: false when
// arriving straight from a, the value of b when arriving from b's block.
llvm::Value *CodeGen::emitLogical(const BinaryExpr *E) {
  bool IsAnd = E->getOp() == BinaryOp::LogicalAnd;
  llvm::BasicBlock *RHSBlock = createBlock(IsAnd ? "and.rhs" : "or.rhs");
  llvm::BasicBlock *End = createBlock(IsAnd ? "and.end" : "or.end");

  llvm::Value *L = emitRValue(E->getLHS());
  llvm::BasicBlock *LHSEnd = B.GetInsertBlock();
  if (IsAnd)
    B.CreateCondBr(L, RHSBlock, End);
  else
    B.CreateCondBr(L, End, RHSBlock);

  B.SetInsertPoint(RHSBlock);
  ++ConditionalDepth;
  llvm::Value *R = emitRValue(E->getRHS());
  --ConditionalDepth;
  // Evaluating b may itself have created blocks; the edge into End comes
  // from wherever that evaluation finished.
  llvm::BasicBlock *RHSEnd = B.GetInsertBlock();
  B.CreateBr(End);

  B.SetInsertPoint(End);
  llvm::PHINode *Phi = B.CreatePHI(B.getInt1Ty(), 2);
  Phi->addIncoming(B.getInt1(!IsAnd), LHSEnd);
  Phi->addIncoming(R, RHSEnd);
  return Phi;
}

llvm::Value *CodeGen::emitConditional(const ConditionalExpr *E) {
  llvm::BasicBlock *Then = createBlock("cond.then");
  llvm::BasicBlock *Else = createBlock("cond.else");
  llvm::BasicBlock *End = createBlock("cond.end");

  B.CreateCondBr(emitRValue(E->getCond()), Then, Else);
  ++ConditionalDepth;

  B.SetInsertPoint(Then);
  llvm::Value *ThenValue = emitRValue(E->getThen());
  llvm::BasicBlock *ThenEnd = B.GetInsertBlock();
  B.CreateBr(End);

  B.SetInsertPoint(Else);
  llvm::Value *ElseValue = emitRValue(E->getElse());
  llvm::BasicBlock *ElseEnd = B.GetInsertBlock();
  B.CreateBr(End);
  --ConditionalDepth;

  B.SetInsertPoint(End);
  llvm::PHINode *Phi = B.CreatePHI(valueType(E->getType()), 2);
  Phi->addIncoming(ThenValue, ThenEnd);
  Phi->addIncoming(ElseValue, ElseEnd);
  return Phi;
}

llvm::Value *CodeGen::emitCall(const CallExpr *E, llvm::Value *Dest) {
  const Expr *CalleeExpr = E->getCallee();
  while (const auto *P = dyn_cast<ParenExpr>(CalleeExpr))
    CalleeExpr = P->getInner();
  const FunctionDecl *Decl = E->getCalleeDecl();
  llvm::Function *Callee = getFunction(Decl);

  llvm::SmallVector<llvm::Value *, 8> Args;
  bool ResultIsTemporary = false;
  if (returnsIndirectly(Decl)) {
    // The result needs storage even if the caller ignores it.
    if (!Dest) {
      Dest = createAlloca(Decl->getReturnType(), "tmp");
      ResultIsTemporary = true;
    }
    Args.push_back(Dest);
  }
  if (Decl->isMethod()) {
    // The object comes first and is evaluated first: o.f(a) is f(&o, a).
    if (const auto *Member = dyn_cast<MemberExpr>(CalleeExpr))
      Args.push_back(Member->isArrow() ? emitRValue(Member->getBase())
                                       : emitObjectAddress(Member->getBase()));
    else
      Args.push_back(ThisValue); // f(a) inside a member function
  }
  emitCallArgs(Decl, E->getArgs(), Args);

  llvm::CallInst *Call = B.CreateCall(Callee, Args);
  // The sign/zero-extension attributes have to be repeated at the call.
  Call->setAttributes(Callee->getAttributes());
  if (ResultIsTemporary)
    pushTemporary(Dest, Decl->getReturnType());
  return Call;
}

void CodeGen::emitCallArgs(const FunctionDecl *F, llvm::ArrayRef<Expr *> Args,
                           llvm::SmallVectorImpl<llvm::Value *> &Out) {
  llvm::ArrayRef<ParamDecl *> Params = F->getParams();
  for (size_t I = 0; I != Args.size(); ++I) { // left to right
    const Expr *Arg = Args[I];
    if (I < Params.size() && Params[I]->getType()->isReference()) {
      Out.push_back(emitReferenceBinding(Arg));
    } else if (isAggregate(Arg->getType())) {
      // Pass by value: the callee gets its own object, built in a slot of
      // this frame. It is a temporary of the caller, which destroys it at
      // the end of the full expression; the callee never does.
      llvm::AllocaInst *Copy = createAlloca(Arg->getType(), "arg");
      emitAggregate(Arg, Copy);
      pushTemporary(Copy, Arg->getType());
      Out.push_back(Copy);
    } else {
      Out.push_back(emitRValue(Arg));
    }
  }
}

llvm::Value *CodeGen::emitOverloadedOperator(const Expr *E,
                                             llvm::Value *Dest) {
  const FunctionDecl *Decl = getOperatorDecl(E);
  llvm::SmallVector<Expr *, 2> Operands;
  bool IsPostfix = false, Negate = false;
  if (const auto *U = dyn_cast<UnaryExpr>(E)) {
    Operands = {U->getOperand()};
    IsPostfix = isPostfix(U->getOp());
  } else if (const auto *Bin = dyn_cast<BinaryExpr>(E)) {
    Operands = {Bin->getLHS(), Bin->getRHS()};
    Negate = Bin->getOp() == BinaryOp::NotEqual; // !(a == b)
  } else {
    const auto *Sub = cast<SubscriptExpr>(E);
    Operands = {Sub->getBase(), Sub->getIndex()};
  }

  // The assignment operators the compiler provides are not functions:
  // they are expanded here, member by member.
  if (Decl->isDefaulted()) {
    llvm::Value *Addr = emitLValue(Operands[0]);
    llvm::Value *Source = emitReferenceBinding(Operands[1]);
    const RecordDecl *R = Decl->getParent();
    emitAssign(Addr, Source, R->getType(), Decl == R->getMoveAssignment());
    return Addr;
  }

  llvm::Function *Callee = getFunction(Decl);
  llvm::SmallVector<llvm::Value *, 4> Args;
  bool ResultIsTemporary = false;
  if (returnsIndirectly(Decl)) {
    if (!Dest) {
      Dest = createAlloca(Decl->getReturnType(), "tmp");
      ResultIsTemporary = true;
    }
    Args.push_back(Dest);
  }
  // A member function is called on the first operand; the operands are
  // evaluated left to right either way.
  llvm::ArrayRef<Expr *> Rest = Operands;
  if (Decl->isMethod()) {
    Args.push_back(emitObjectAddress(Operands[0]));
    Rest = Rest.drop_front();
  }
  emitCallArgs(Decl, Rest, Args);
  if (IsPostfix) // the parameter that only marks "a++"
    Args.push_back(B.getInt32(0));

  llvm::CallInst *Call = B.CreateCall(Callee, Args);
  Call->setAttributes(Callee->getAttributes());
  if (ResultIsTemporary)
    pushTemporary(Dest, Decl->getReturnType());
  return Negate ? B.CreateNot(Call) : Call;
}

void CodeGen::emitConstructorCall(const FunctionDecl *Ctor, llvm::Value *Dest,
                                  llvm::ArrayRef<Expr *> Args) {
  // A constructor is a member function called on storage that does not
  // hold an object yet.
  llvm::Function *Callee = getFunction(Ctor);
  llvm::SmallVector<llvm::Value *, 8> CallArgs;
  CallArgs.push_back(Dest);
  emitCallArgs(Ctor, Args, CallArgs);
  B.CreateCall(Callee, CallArgs)->setAttributes(Callee->getAttributes());
}

//===----------------------------------------------------------------------===//
// Operators
//===----------------------------------------------------------------------===//

void CodeGen::emitTrapIf(llvm::Value *Cond) {
  // One trap block per function, shared by all checks in it.
  if (!TrapBlock) {
    llvm::IRBuilderBase::InsertPointGuard Guard(B);
    TrapBlock = createBlock("trap");
    B.SetInsertPoint(TrapBlock);
    B.CreateCall(
        llvm::Intrinsic::getOrInsertDeclaration(M.get(), llvm::Intrinsic::trap));
    B.CreateUnreachable();
  }
  llvm::BasicBlock *Continue = createBlock("cont");
  B.CreateCondBr(Cond, TrapBlock, Continue);
  B.SetInsertPoint(Continue);
}

llvm::Value *CodeGen::emitPointerOffset(llvm::Value *Ptr, QualType PtrTy,
                                        llvm::Value *Index, QualType IndexTy,
                                        bool Negate) {
  // Bring the index to 64 bits, respecting its sign.
  if (IndexTy)
    Index = B.CreateIntCast(Index, B.getInt64Ty(), isSigned(IndexTy));
  if (Negate)
    Index = B.CreateNeg(Index);
  // getelementptr scales the index by the element size. "inbounds" makes
  // leaving the object undefined, as pointer arithmetic is in C++.
  return B.CreateInBoundsGEP(memoryType(PtrTy->getPointee()), Ptr, Index);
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
llvm::Value *CodeGen::emitShift(bool IsLeft, llvm::Value *L, llvm::Value *R,
                                QualType LT) {
  unsigned Width = L->getType()->getIntegerBitWidth();
  emitTrapIf(B.CreateICmpUGE(R, llvm::ConstantInt::get(R->getType(), Width)));
  R = B.CreateZExtOrTrunc(R, L->getType());
  if (IsLeft)
    return B.CreateShl(L, R);
  // Right shift copies the sign bit for signed types.
  return isSigned(LT) ? B.CreateAShr(L, R) : B.CreateLShr(L, R);
}

llvm::Value *CodeGen::emitComparison(BinaryOp Op, llvm::Value *L,
                                     llvm::Value *R, QualType T) {
  using P = llvm::CmpInst::Predicate;
  P Pred;
  if (T->isFloating()) {
    // "Ordered" predicates are false when either side is NaN; != is the one
    // comparison that is true for NaN.
    switch (Op) {
    case BinaryOp::Less:         Pred = P::FCMP_OLT; break;
    case BinaryOp::Greater:      Pred = P::FCMP_OGT; break;
    case BinaryOp::LessEqual:    Pred = P::FCMP_OLE; break;
    case BinaryOp::GreaterEqual: Pred = P::FCMP_OGE; break;
    case BinaryOp::Equal:        Pred = P::FCMP_OEQ; break;
    default:                     Pred = P::FCMP_UNE; break;
    }
    return B.CreateFCmp(Pred, L, R);
  }
  bool S = isSigned(T);
  switch (Op) {
  case BinaryOp::Less:         Pred = S ? P::ICMP_SLT : P::ICMP_ULT; break;
  case BinaryOp::Greater:      Pred = S ? P::ICMP_SGT : P::ICMP_UGT; break;
  case BinaryOp::LessEqual:    Pred = S ? P::ICMP_SLE : P::ICMP_ULE; break;
  case BinaryOp::GreaterEqual: Pred = S ? P::ICMP_SGE : P::ICMP_UGE; break;
  case BinaryOp::Equal:        Pred = P::ICMP_EQ; break;
  default:                     Pred = P::ICMP_NE; break;
  }
  return B.CreateICmp(Pred, L, R);
}

llvm::Value *CodeGen::emitBinaryOp(BinaryOp Op, llvm::Value *L, llvm::Value *R,
                                   QualType LT, QualType RT) {
  bool IsFloat = LT->isFloating();

  switch (Op) {
  case BinaryOp::Add:
    if (LT->isPointer())
      return emitPointerOffset(L, LT, R, RT, /*Negate=*/false);
    if (RT->isPointer()) // n + p
      return emitPointerOffset(R, RT, L, LT, /*Negate=*/false);
    // Plain add/sub/mul wrap on overflow, which is what Kern specifies.
    return IsFloat ? B.CreateFAdd(L, R) : B.CreateAdd(L, R);

  case BinaryOp::Sub:
    if (LT->isPointer() && RT->isPointer()) {
      // The distance in elements: byte difference divided by element size.
      llvm::Value *Bytes = B.CreateSub(B.CreatePtrToInt(L, B.getInt64Ty()),
                                       B.CreatePtrToInt(R, B.getInt64Ty()));
      uint64_t Size = M->getDataLayout().getTypeAllocSize(
          memoryType(LT->getPointee()));
      return B.CreateExactSDiv(Bytes, B.getInt64(Size));
    }
    if (LT->isPointer())
      return emitPointerOffset(L, LT, R, RT, /*Negate=*/true);
    return IsFloat ? B.CreateFSub(L, R) : B.CreateSub(L, R);

  case BinaryOp::Mul:
    return IsFloat ? B.CreateFMul(L, R) : B.CreateMul(L, R);
  case BinaryOp::Div:
    return IsFloat ? B.CreateFDiv(L, R) : emitDivRem(/*IsDiv=*/true, L, R, LT);
  case BinaryOp::Rem:
    return emitDivRem(/*IsDiv=*/false, L, R, LT);

  case BinaryOp::Shl:
    return emitShift(/*IsLeft=*/true, L, R, LT);
  case BinaryOp::Shr:
    return emitShift(/*IsLeft=*/false, L, R, LT);

  case BinaryOp::BitAnd:
    return B.CreateAnd(L, R);
  case BinaryOp::BitXor:
    return B.CreateXor(L, R);
  case BinaryOp::BitOr:
    return B.CreateOr(L, R);

  case BinaryOp::Less:
  case BinaryOp::Greater:
  case BinaryOp::LessEqual:
  case BinaryOp::GreaterEqual:
  case BinaryOp::Equal:
  case BinaryOp::NotEqual:
    return emitComparison(Op, L, R, LT);

  default:
    llvm_unreachable("operator handled elsewhere or rejected by Sema");
  }
}

// Sema decided that the conversion is allowed; this picks the instruction.
llvm::Value *CodeGen::emitConversion(llvm::Value *V, QualType From,
                                     QualType To) {
  if (From.getType() == To.getType())
    return V;
  llvm::Type *DestTy = valueType(To);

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

} // namespace

std::unique_ptr<llvm::Module>
kern::generateIR(const ModuleDecl &Mod, llvm::LLVMContext &Context,
                 llvm::StringRef ModuleName, const llvm::TargetMachine &TM) {
  return CodeGen(Context, ModuleName, TM).run(Mod);
}
