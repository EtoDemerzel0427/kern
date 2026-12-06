#include "codegen/CodeGen.h"

#include "ast/Decl.h"
#include "ast/Expr.h"
#include "ast/Stmt.h"
#include "ast/Type.h"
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

  std::unique_ptr<llvm::Module> run(const TranslationUnit &TU);

private:
  //===--- Types ----------------------------------------------------------===//

  /// The LLVM type of a value held in a register.
  llvm::Type *valueType(QualType T);
  /// The LLVM type of the same value stored in memory. It differs for bool
  /// only: i1 as a value, a whole byte in memory, which is the C ABI.
  llvm::Type *memoryType(QualType T);
  /// bool, char and unsigned integers are zero-extended when widened.
  static bool isSigned(QualType T) { return T->isSignedInteger(); }

  //===--- Functions and statements ---------------------------------------===//

  llvm::Function *getFunction(const FunctionDecl *F);
  void emitFunctionBody(const FunctionDecl *F);
  void emitStmt(const Stmt *S);
  void emitLocalVar(const VarDecl *V);

  llvm::AllocaInst *createAlloca(QualType T, llvm::StringRef Name);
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

  llvm::Value *emitLoad(llvm::Value *Addr, QualType T);
  void emitStore(llvm::Value *V, llvm::Value *Addr, QualType T);

  llvm::Value *emitUnary(const UnaryExpr *E);
  llvm::Value *emitIncDec(const UnaryExpr *E, bool WantAddress);
  llvm::Value *emitBinary(const BinaryExpr *E);
  llvm::Value *emitAssignment(const BinaryExpr *E, bool WantAddress);
  llvm::Value *emitLogical(const BinaryExpr *E);
  llvm::Value *emitConditional(const ConditionalExpr *E);
  llvm::Value *emitCall(const CallExpr *E);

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
  llvm::DenseMap<const Decl *, llvm::AllocaInst *> Locals;
  llvm::Function *CurFn = nullptr;
  const FunctionDecl *CurDecl = nullptr;
  llvm::BasicBlock *TrapBlock = nullptr;

  struct LoopTargets {
    llvm::BasicBlock *Break;
    llvm::BasicBlock *Continue;
  };
  llvm::SmallVector<LoopTargets, 4> Loops;
};

//===----------------------------------------------------------------------===//
// Types
//===----------------------------------------------------------------------===//

llvm::Type *CodeGen::valueType(QualType T) {
  // LLVM pointers carry no pointee type; every pointer is just "ptr".
  if (T->isPointer() || T->isNullPtr())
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
  return T->isBool() ? B.getInt8Ty() : valueType(T);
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

/// The name the linker sees. extern "C" functions and main keep their name.
/// Everything else gets a prefix so that a Kern function called "abs" or
/// "exit" cannot collide with the C library. This is a placeholder until
/// modules and overloading define the real mangling scheme.
std::string getSymbolName(const FunctionDecl *F) {
  if (F->isExternC() || F->getName() == "main")
    return F->getName().str();
  return ("_K" + llvm::Twine(F->getName().size()) + F->getName()).str();
}

llvm::Function *CodeGen::getFunction(const FunctionDecl *F) {
  std::string Name = getSymbolName(F);
  if (llvm::Function *Existing = M->getFunction(Name))
    return Existing;

  llvm::SmallVector<llvm::Type *, 8> ParamTypes;
  for (const ParamDecl *P : F->getParams())
    ParamTypes.push_back(valueType(P->getType()));
  auto *FnTy = llvm::FunctionType::get(valueType(F->getReturnType()),
                                       ParamTypes, F->isVariadic());
  auto *Fn = llvm::Function::Create(FnTy, llvm::Function::ExternalLinkage,
                                    Name, M.get());

  // Integers narrower than a register must say how they are extended; some
  // C ABIs (arm64 on macOS, for one) let the callee rely on it.
  auto ExtAttr = [](QualType T) {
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
      Fn->addParamAttr(I, A);
    if (!P->getName().empty())
      Fn->getArg(I)->setName(P->getName());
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

  B.SetInsertPoint(createBlock("entry"));

  // Parameters arrive as values. Copying each into a stack slot makes them
  // ordinary variables that can be assigned to and have their address taken.
  for (unsigned I = 0; I != F->getParams().size(); ++I) {
    const ParamDecl *P = F->getParams()[I];
    llvm::AllocaInst *Slot = createAlloca(P->getType(), P->getName());
    emitStore(CurFn->getArg(I), Slot, P->getType());
    Locals[P] = Slot;
  }

  emitStmt(F->getBody());

  // Falling off the end. Sema proved this cannot happen in a function that
  // returns a value, except for main, where it means "return 0".
  if (!B.GetInsertBlock()->hasTerminator()) {
    if (F->getReturnType()->isVoid())
      B.CreateRetVoid();
    else if (F->getName() == "main")
      B.CreateRet(B.getInt32(0));
    else
      B.CreateUnreachable();
  }

  // Keep the rarely taken trap block out of the middle of the function.
  if (TrapBlock)
    TrapBlock->moveAfter(&CurFn->back());

  llvm::EliminateUnreachableBlocks(*CurFn);
}

std::unique_ptr<llvm::Module> CodeGen::run(const TranslationUnit &TU) {
  // Declare everything first so that the order of definitions is free.
  for (const Decl *D : TU.getDecls())
    getFunction(cast<FunctionDecl>(D));
  for (const Decl *D : TU.getDecls())
    if (cast<FunctionDecl>(D)->getBody())
      emitFunctionBody(cast<FunctionDecl>(D));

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
  llvm::AllocaInst *Slot = createAlloca(T, V->getName());
  Locals[V] = Slot;

  llvm::Value *Init = V->getInitArgs().empty()
                          ? llvm::Constant::getNullValue(valueType(T)) // T x{};
                          : emitRValue(V->getInitArgs()[0]);
  emitStore(Init, Slot, T);
}

void CodeGen::emitStmt(const Stmt *S) {
  switch (S->getKind()) {
  case Stmt::K_Compound:
    for (const Stmt *Child : cast<CompoundStmt>(S)->getBody())
      emitStmt(Child);
    return;

  case Stmt::K_Decl:
    emitLocalVar(cast<DeclStmt>(S)->getVar());
    return;

  case Stmt::K_Expr:
    emitRValue(cast<ExprStmt>(S)->getExpr());
    return;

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
    B.CreateCondBr(emitRValue(If->getCond()), Then, Else);

    B.SetInsertPoint(Then);
    emitStmt(If->getThen());
    branchTo(End);

    if (If->getElse()) {
      B.SetInsertPoint(Else);
      emitStmt(If->getElse());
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
    B.CreateCondBr(emitRValue(W->getCond()), Body, End);

    B.SetInsertPoint(Body);
    Loops.push_back({End, Cond});
    emitStmt(W->getBody());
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
    Loops.push_back({End, Cond});
    emitStmt(D->getBody());
    Loops.pop_back();
    branchTo(Cond);

    B.SetInsertPoint(Cond);
    B.CreateCondBr(emitRValue(D->getCond()), Body, End);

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
      B.CreateCondBr(emitRValue(F->getCond()), Body, End);
    else
      B.CreateBr(Body); // for (;;)

    B.SetInsertPoint(Body);
    Loops.push_back({End, Inc});
    emitStmt(F->getBody());
    Loops.pop_back();
    branchTo(Inc);

    B.SetInsertPoint(Inc);
    if (F->getInc())
      emitRValue(F->getInc());
    B.CreateBr(Cond);

    B.SetInsertPoint(End);
    return;
  }

  case Stmt::K_Return: {
    const auto *R = cast<ReturnStmt>(S);
    if (R->getValue())
      B.CreateRet(emitRValue(R->getValue()));
    else
      B.CreateRetVoid();
    startDeadBlock();
    return;
  }

  case Stmt::K_Break:
    B.CreateBr(Loops.back().Break);
    startDeadBlock();
    return;

  case Stmt::K_Continue:
    B.CreateBr(Loops.back().Continue);
    startDeadBlock();
    return;
  }
}

//===----------------------------------------------------------------------===//
// Expressions
//===----------------------------------------------------------------------===//

llvm::Value *CodeGen::emitLValue(const Expr *E) {
  switch (E->getKind()) {
  case Expr::K_DeclRef:
    return Locals.lookup(cast<DeclRefExpr>(E)->getDecl());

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

  default:
    llvm_unreachable("not an lvalue expression");
  }
}

llvm::Value *CodeGen::emitRValue(const Expr *E) {
  QualType T = E->getType();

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

  case Expr::K_Paren:
    return emitRValue(cast<ParenExpr>(E)->getInner());

  case Expr::K_Unary:
    return emitUnary(cast<UnaryExpr>(E));
  case Expr::K_Binary:
    return emitBinary(cast<BinaryExpr>(E));
  case Expr::K_Conditional:
    return emitConditional(cast<ConditionalExpr>(E));
  case Expr::K_Call:
    return emitCall(cast<CallExpr>(E));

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
  llvm::Value *R = emitRValue(E->getRHS());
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

  B.SetInsertPoint(Then);
  llvm::Value *ThenValue = emitRValue(E->getThen());
  llvm::BasicBlock *ThenEnd = B.GetInsertBlock();
  B.CreateBr(End);

  B.SetInsertPoint(Else);
  llvm::Value *ElseValue = emitRValue(E->getElse());
  llvm::BasicBlock *ElseEnd = B.GetInsertBlock();
  B.CreateBr(End);

  B.SetInsertPoint(End);
  llvm::PHINode *Phi = B.CreatePHI(valueType(E->getType()), 2);
  Phi->addIncoming(ThenValue, ThenEnd);
  Phi->addIncoming(ElseValue, ElseEnd);
  return Phi;
}

llvm::Value *CodeGen::emitCall(const CallExpr *E) {
  const Expr *CalleeExpr = E->getCallee();
  while (const auto *P = dyn_cast<ParenExpr>(CalleeExpr))
    CalleeExpr = P->getInner();
  llvm::Function *Callee =
      getFunction(cast<FunctionDecl>(cast<DeclRefExpr>(CalleeExpr)->getDecl()));

  llvm::SmallVector<llvm::Value *, 8> Args;
  for (const Expr *Arg : E->getArgs()) // left to right
    Args.push_back(emitRValue(Arg));

  llvm::CallInst *Call = B.CreateCall(Callee, Args);
  // The sign/zero-extension attributes have to be repeated at the call.
  Call->setAttributes(Callee->getAttributes());
  return Call;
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
kern::generateIR(const TranslationUnit &TU, llvm::LLVMContext &Context,
                 llvm::StringRef ModuleName, const llvm::TargetMachine &TM) {
  return CodeGen(Context, ModuleName, TM).run(TU);
}
