#include "lower/LowerImpl.h"

#include "ast/ASTContext.h"
#include "ast/BodyInfo.h"
#include "ast/RecordLayout.h"
#include "ast/Subobjects.h"
#include "llvm/Support/SaveAndRestore.h"
#include "llvm/Support/SourceMgr.h"
#include "ast/Decl.h"
#include "ast/Expr.h"
#include "ast/Stmt.h"
#include "ast/Type.h"
#include "llvm/ADT/DenseMap.h"
#include "llvm/ADT/DenseSet.h"
#include "llvm/ADT/SmallPtrSet.h"
#include "llvm/ADT/SmallString.h"
#include "llvm/ADT/SmallVector.h"
#include "llvm/ADT/Twine.h"
#include "llvm/Support/Casting.h"
#include "llvm/Support/ErrorHandling.h"

using namespace kern;
using kir::Block;
using kir::Op;
using kir::Value;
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

} // namespace


//===----------------------------------------------------------------------===//
// Functions
//===----------------------------------------------------------------------===//

std::unique_ptr<kir::Function>
Lowerer::Impl::lower(const FunctionDecl *F, const BodyInfo &FunctionInfo) {
  auto Out = std::make_unique<kir::Function>(F);
  CurDecl = F;
  Info = &FunctionInfo;
  Code = UseTyped ? FunctionInfo.Typed.get() : nullptr;
  lowerBody(F, *Out, /*Base=*/false);
  // A constructor or destructor of a class with virtual bases is also
  // made for a base of a bigger object (spec §5.7).
  if ((F->isConstructor() || F->isDestructor()) && F->getParent() &&
      F->getParent()->hasVirtualBases())
    lowerBody(F, Out->addBaseVariant(), /*Base=*/true);
  return Out;
}

std::unique_ptr<kir::Function>
Lowerer::Impl::lowerConstant(const Expr *E, const hir::Expr *Typed, QualType T,
                             const BodyInfo &I,
                             const FunctionDecl *Context,
                             const Expr *&Culprit) {
  auto Out = std::make_unique<kir::Function>(T);
  CurDecl = Context;
  Info = &I;
  Code = UseTyped ? I.whole()->Typed.get() : nullptr;
  B.reset(*Out);
  BaseVariant = false;
  resetFunctionState();
  CurSite = NextSite;
  NextSite = UseSite();
  llvm::SaveAndRestore<bool> Constant(ConstantMode, true);
  NotConstant = nullptr;
  B.setInsertPoint(B.createBlock("entry"));
  // In a member function, the object it is called on: known only when it
  // is called (C++23 P2280).
  ThisValue = Value();
  if (Context && kir::Convention::of(Context).This)
    ThisValue = B.unknown(
        {kir::UnknownRef::This, nullptr, Context->getParent()->getType()});
  ResultAddr = kir::passedByAddress(T) ? B.param(0, {}) : Value();
  Value Result;
  {
    FullExpr Scope(*this);
    if (UseTyped && ResultAddr)
      into(Typed, ResultAddr);
    else if (UseTyped)
      Result = evaluate(Typed);
    else if (ResultAddr)
      emitAggregate(E, ResultAddr);
    else if (T->isReference()) // the address of the object it is bound to
      Result = emitReferenceBinding(E);
    else
      Result = emitRValue(E);
  }
  B.ret(Result);
  Culprit = NotConstant;
  return Out;
}

std::unique_ptr<kir::Function>
Lowerer::Impl::lowerDefault(QualType T, const FunctionDecl *Context,
                            llvm::SMLoc Loc) {
  auto Out = std::make_unique<kir::Function>(T);
  CurDecl = Context;
  Info = nullptr;
  Code = nullptr;
  B.reset(*Out);
  BaseVariant = false;
  resetFunctionState();
  CurSite = NextSite;
  NextSite = UseSite();
  llvm::SaveAndRestore<bool> Constant(ConstantMode, true);
  NotConstant = nullptr;
  B.setInsertPoint(B.createBlock("entry"));
  ThisValue = Value();
  ResultAddr = B.param(0, {});
  AtLoc Here(B, Loc);
  {
    FullExpr Scope(*this);
    emitDefaultInit(ResultAddr, T);
  }
  B.ret(Value());
  return Out;
}

std::unique_ptr<kir::Function>
Lowerer::Impl::lowerDestroy(QualType T, const FunctionDecl *Context,
                            llvm::SMLoc Loc) {
  auto Out = std::make_unique<kir::Function>(T);
  CurDecl = Context;
  Info = nullptr;
  Code = nullptr;
  B.reset(*Out);
  BaseVariant = false;
  resetFunctionState();
  llvm::SaveAndRestore<bool> Constant(ConstantMode, true);
  NotConstant = nullptr;
  B.setInsertPoint(B.createBlock("entry"));
  ThisValue = Value();
  ResultAddr = B.param(0, {});
  AtLoc Here(B, Loc);
  emitDestroy(ResultAddr, T);
  B.ret(Value());
  return Out;
}

std::unique_ptr<kir::Function>
Lowerer::Impl::lowerGlobalExit(const VarDecl *V) {
  QualType T = V->getType();
  bool IsReference = T && T->isReference();
  QualType Object = IsReference ? V->getTemporaryType() : T;
  if (!V->isConstinit() || !Object || !needsDestruction(Object))
    return nullptr;
  // An exit function with no function around it.
  auto Out = std::make_unique<kir::Function>(
      StaticLocalRef{V, nullptr, T, Object, V->getValue(), {}});
  CurDecl = nullptr;
  Info = nullptr;
  Code = nullptr;
  B.reset(*Out);
  BaseVariant = false;
  resetFunctionState();
  B.setInsertPoint(B.createBlock("entry"));
  ThisValue = Value();
  AtLoc Here(B, V->getNameLoc());
  emitDestroy(B.global(V, /*Temporary=*/IsReference), Object);
  B.ret();
  return Out;
}

void Lowerer::Impl::lowerBody(const FunctionDecl *F, kir::Function &Out,
                              bool Base) {
  B.reset(Out);
  BaseVariant = Base;
  resetFunctionState();

  B.setInsertPoint(B.createBlock("entry"));

  // What a function is called with (kir::Convention).
  kir::Convention Conv = kir::Convention::of(F, Base);
  ResultAddr = Conv.ResultAddr ? B.param(Conv.resultIndex(), {}) : Value();
  ThisValue = Conv.This ? B.param(Conv.thisIndex(), {}) : Value();
  if (Conv.VTT)
    VTTValue = B.param(Conv.vttIndex(), {});
  unsigned Index = Conv.firstParam();

  // "operator R(*)(Args...)()" of a lambda that captures nothing: the
  // address of its static operator().
  if (F->isClosureConversion()) {
    B.ret(B.function(F->getParent()->findMethod("operator()")));
    return;
  }
  for (const ParamDecl *P : F->getParams()) {
    QualType T = P->getType();
    if (kir::passedByAddress(T) || T->isReference()) {
      // A class: the caller already made a copy just for this call and
      // passed its address, so that copy is the parameter.
      // A reference: the argument is the address of the object referred
      // to, and a reference can never be made to refer to something else,
      // so no slot is needed.
      Locals[P] = B.param(Index++, {});
      continue;
    }
    // Any other parameter arrives as a value. Copying it into a stack slot
    // makes it an ordinary variable that can be assigned to and have its
    // address taken.
    Value Arg = B.param(Index++, T);
    Value Slot = B.slot(T, P->getName());
    B.store(Arg, Slot, T);
    Locals[P] = Slot;
  }
  // "[x](this auto self) { ... }": what the lambda captured is in self.
  if (F->isExplicitObject() && F->isInClosure()) {
    const ParamDecl *Self = F->getParams()[0];
    if (QualType T = Self->getType().getNonReferenceType(); T->isRecord())
      ThisValue =
          emitBaseAddress(Locals[Self], T->getRecordDecl(), F->getParent());
  }

  if (F->isConstructor()) {
    const RecordDecl *R = F->getParent();
    if (F->isSynthesized() &&
        (F == R->getCopyConstructor() || F == R->getMoveConstructor()))
      emitSynthesizedCopy(F, F == R->getMoveConstructor());
    else if (UseTyped)
      memberInits(F);
    else
      emitMemberInits(F);
  }
  if (F->isDestructor()) {
    // During the destructor the object is of this class again: what a
    // derived class added is gone (spec §5.7).
    const RecordDecl *R = F->getParent();
    if (R->isDynamic()) {
      if (BaseVariant)
        B.setVPtrVTT(ThisValue, R->getType(), VTTValue);
      else
        B.setVPtr(ThisValue, R->getType());
    }
    // After the body, the members are destroyed in reverse order. They
    // are registered like local variables declared before the body, so
    // every way out of the destructor destroys them. The virtual bases
    // go last, and only in the version for a whole object.
    // Not those of a union: what its destructor does is all that happens.
    if (!BaseVariant && R->hasVirtualBases()) {
      llvm::SmallVector<const RecordDecl *, 4> Virtual;
      R->getVirtualBases(Virtual);
      for (unsigned K = 0; K != Virtual.size(); ++K)
        if (needsDestruction(Virtual[K]->getType()))
          Cleanups.push_back(
              {B.vbaseAt(ThisValue, R->getType(), K), Virtual[K]->getType(),
               {}, 0,
               Virtual[K]->hasVirtualBases() ? vttForVirtualBase(Virtual[K])
                                             : Value()});
    }
    for (const FieldDecl *Field : R->getFields()) {
      if (R->isUnion() || Field->isVirtualBase() ||
          !needsDestruction(Field->getType()) ||
          (Field->getType()->isArray() &&
           Field->getType()->getArraySize() == 0))
        continue;
      Cleanups.push_back(
          {B.field(ThisValue, R->getType(), Field->getIndex()),
           Field->getType(), {}, 0, vttIfNeeded(Field)});
    }
  }

  if (UseTyped && Code && Code->Code)
    run(Code->Code);
  else if (F->getBody())
    emitStmt(F->getBody());

  // Falling off the end. Sema proved this cannot happen in a function that
  // returns a value, except for main, where it means "return 0".
  if (!B.hasTerminator()) {
    emitCleanupsTo(0);
    if (F->getReturnType()->isVoid())
      B.ret();
    else if (F->isMain())
      B.ret(B.constInt(Int32, 0));
    else
      B.unreachable();
  }

  // What destroys a static local variable when the program exits.
  // (Once: the version for a base has the same variables.)
  for (const StaticLocalRef &S : ExitFunctions) {
    if (Base)
      break;
    kir::Function &Exit = Out.addExitFunction(S);
    B.reset(Exit);
    B.setInsertPoint(B.createBlock("entry"));
    emitDestroy(B.staticAddr(S), S.Object);
    B.ret();
  }
}

//===----------------------------------------------------------------------===//
// Copying and assigning objects
//===----------------------------------------------------------------------===//

void Lowerer::Impl::emitCopyOrMove(Value Dest, Value Src, QualType T,
                                   bool IsMove, Value VTT) {
  const RecordDecl *R = T->getRecordDecl();
  assert((!VTT || R->hasVirtualBases()) && "a VTT for a class without one");
  if (R->hasTrivialCopy()) {
    B.copy(Dest, Src, T);
    return;
  }
  // A class without a move constructor is copied instead, as in C++.
  const FunctionDecl *Ctor = IsMove ? R->getMoveConstructor() : nullptr;
  if (!Ctor) {
    Ctor = R->getCopyConstructor();
    IsMove = false;
  }
  if (!Ctor->isDefaulted() || R->hasVirtualBases()) {
    emitCallTo(Ctor, {Dest, Src}, /*Virtual=*/false, VTT);
    return;
  }
  if (R->isUnion()) { // "= default" in a union: the bytes
    B.copy(Dest, Src, T);
    return;
  }
  // The compiler's version: each member is copied or moved in turn. The
  // new object is of class T, whatever the one it copies is. A class with
  // virtual bases has a function for it (above).
  buildParts(R, T, Dest, nullptr, [&](const FieldDecl *F, Value To) {
    copyOrMoveOne(To, B.field(Src, T, F->getIndex()), F->getType(), IsMove);
  });
}

void Lowerer::Impl::emitAssign(Value Dest, Value Src, QualType T, bool IsMove) {
  const RecordDecl *R = T->getRecordDecl();
  if (R->hasTrivialCopy()) {
    B.copy(Dest, Src, T);
    return;
  }
  // A class without a move assignment operator is copied instead.
  const FunctionDecl *Op = IsMove ? R->getMoveAssignment() : nullptr;
  if (!Op) {
    Op = R->getCopyAssignment();
    IsMove = false;
  }
  if (!Op->isDefaulted()) {
    llvm::SmallVector<Value, 3> Args;
    if (returnsIndirectly(Op)) {
      // An operator= that returns an object: nobody looks at it here.
      Value Result = tempSlot(Op->getReturnType(), "tmp");
      pushTemporary(Result, Op->getReturnType());
      Args.push_back(Result);
    }
    Args.push_back(Dest);
    Args.push_back(Src);
    emitCallTo(Op, Args);
    return;
  }
  if (R->isUnion()) {
    B.copy(Dest, Src, T);
    return;
  }
  // The compiler's version: each member is assigned in turn. A virtual
  // base may be assigned more than once, through each base that has it,
  // which C++ allows.
  for (const FieldDecl *F : R->getFields()) {
    Value To = F->isBase() ? emitBaseField(Dest, R, F)
                           : B.field(Dest, T, F->getIndex());
    Value From = F->isBase() ? emitBaseField(Src, R, F)
                             : B.field(Src, T, F->getIndex());
    QualType FT = getBaseElementType(F->getType());
    auto AssignOne = [&](Value ToElem, Value FromElem) {
      if (isAggregate(FT))
        emitAssign(ToElem, FromElem, FT, IsMove);
      else
        B.store(B.load(FromElem, FT), ToElem, FT);
    };
    if (F->getType()->isArray())
      forEachElementPair(To, From, F->getType(), AssignOne);
    else
      AssignOne(To, From);
  }
}

//===----------------------------------------------------------------------===//
// Statements
//===----------------------------------------------------------------------===//

StaticLocalRef Lowerer::Impl::staticRef(const VarDecl *V) const {
  if (CurDecl->isInClosure())
    if (const StaticLocalRef *S =
            CurDecl->getParent()->getClosure()->findStatic(V))
      return *S;
  const VarInfo &Var = Info->var(V);
  return {V, CurDecl, Var.Ty, Var.StaticObject, Var.StaticInit,
          Var.BoundPath};
}

Value Lowerer::Impl::emitBound(Value Object, const BindingInfo &Bound) {
  // Of the storage of std::array this is the first element.
  Value Member = emitFieldOf(Object, Bound.Class, Bound.Field);
  if (Bound.Element == 0)
    return Member;
  return B.offset(Member, B.constInt(Int64, Bound.Element),
                  Bound.Ty.withoutConst());
}

Value Lowerer::Impl::emitStaticAddress(const VarDecl *V) {
  if (const VarDecl *Object = V->getBoundTo()) {
    const BindingInfo *Bound = nullptr;
    if (CurDecl->isInClosure())
      Bound = CurDecl->getParent()->getClosure()->findStaticBinding(V);
    return emitBound(emitStaticAddress(Object),
                     Bound ? *Bound : *Info->var(V).Binding);
  }
  StaticLocalRef S = staticRef(V);
  Value Addr = B.staticAddr(S);
  // A reference bound to an object that lives on its own holds its
  // address.
  if (S.Ty->isReference() && !S.Object)
    return B.load(Addr, Ctx.getPointerType(S.Ty->getReferent()));
  return emitPath(Addr, S.Path);
}

void Lowerer::Impl::emitStaticLocal(const VarDecl *V) {
  StaticLocalRef S = staticRef(V);
  // A value the compiler worked out is there when the program starts. A
  // constant is never destroyed (C++ destroys it while compiling); a
  // variable is from the first time control gets here, as in C++.
  bool Destroyed = S.Object && needsDestruction(S.Object) && !V->isConstexpr();
  if (S.Init && !Destroyed)
    return;
  Block Init = B.createBlock("static.init");
  Block Done = B.createBlock("static.end");
  B.branch(B.staticBegin(S), Init, Done);
  B.setInsertPoint(Init);
  Value Addr = B.staticAddr(S);
  if (!S.Init) {
    FullExpr Scope(*this, /*Keep=*/false);
    const VarInfo &Var = Info->var(V);
    if (S.Ty->isReference()) {
      const Expr *E = V->getInitArgs()[0];
      if (!S.Object) // the address of an object that lives on its own
        B.store(emitReferenceBinding(E), Addr,
                Ctx.getPointerType(S.Ty->getReferent()));
      else if (isAggregate(S.Object)) // the temporary it keeps alive
        emitAggregate(Info->extendedTemporary(E), Addr);
      else
        B.store(emitRValue(Info->extendedTemporary(E)), Addr, S.Object);
    } else if (Var.Init) { // "static T x{a, b};" for a class
      emitInit(Var.Init, Addr, S.Ty);
    } else if (!V->getInitArgs().empty()) {
      emitInit(V->getInitArgs()[0], Addr, S.Ty);
    } else if (V->getInitStyle() == VarDecl::InitStyle::None) {
      // Default arguments of a constructor are used at the variable.
      AtLoc Here(B, V->getNameLoc());
      emitDefaultInit(Addr, S.Ty);
    } else {
      B.zero(Addr, S.Ty);
    }
  }
  // Registered once the object exists, so objects are destroyed in the
  // reverse order of their construction, as in C++.
  if (Destroyed) {
    if (!llvm::any_of(ExitFunctions,
                      [&](const StaticLocalRef &E) { return E.Var == V; }))
      ExitFunctions.push_back(S);
    B.atExit(S);
  }
  B.staticDone(S);
  B.jump(Done);
  B.setInsertPoint(Done);
}

void Lowerer::Impl::emitLocalVar(const VarDecl *V) {
  if (V->isStaticLocal()) {
    emitStaticLocal(V);
    return;
  }
  const VarInfo &Var = Info->var(V);
  QualType T = Var.Ty;
  // "for (x : f().items())": the temporaries of what is looped over are
  // destroyed with the hidden variable, after the loop.
  bool Keep = V->keepsTemporaries();
  if (T->isReference()) {
    // A reference is bound once and never changes, so it needs no storage
    // of its own: the name simply stands for the address it was bound to.
    const Expr *Init = V->getInitArgs()[0];
    // "const T& r = T{...};", "const int32_t& r = 5;", "const T& r =
    // f().m;": the temporary lives as long as the reference does
    // (lifetime extension), all of it also when the reference names a
    // member or base of it, so it is created and destroyed like a local
    // variable.
    if (const Expr *Temp = Info->extendedTemporary(Init)) {
      QualType TempTy = typeOf(Temp);
      Value Slot = varSlot(TempTy, V);
      {
        FullExpr Scope(*this, Keep);
        // "const Ref& r = Ref{4};": the 4 as well.
        findExtendedTemporaries(Temp);
        if (isAggregate(TempTy))
          emitAggregate(Temp, Slot);
        else
          B.store(emitRValue(Temp), Slot, TempTy);
      }
      Locals[V] = emitPath(Slot, Var.BoundPath);
      pushLocal(Slot, TempTy, V);
      return;
    }
    FullExpr Scope(*this, Keep);
    // "T&& r = c ? f() : std::move(x);": the result of f(), if it is made.
    Info->forEachBranchTemporary(Init, [&](const Expr *Temp) {
      ExtendedTemporaries.insert(Temp);
      findExtendedTemporaries(Temp);
    });
    Locals[V] = emitReferenceBinding(Init);
    return;
  }
  Value Slot = varSlot(T, V);
  Locals[V] = Slot;

  // A constant whose value was worked out while compiling is not
  // computed again. It is not destroyed when the program runs: C++
  // destroys it while compiling (Sema::runConstant), and clang and gcc
  // leave it there.
  if (const ConstValue *C = Var.Constant) {
    if (isAggregate(T))
      B.copy(Slot, emitConstObject(C, T.withoutConst(), V), T.withoutConst());
    else
      B.store(emitConstScalar(C, T.withoutConst(), V), Slot, T);
    pushLocal(Slot, QualType(), V);
    return;
  }

  {
    // "std::initializer_list<T> l = {...};" keeps its elements.
    FullExpr Scope(*this, Keep);
    if (Var.Init)
      findExtendedTemporaries(Var.Init);
    else if (!V->getInitArgs().empty())
      findExtendedTemporaries(V->getInitArgs()[0]);
    if (Var.Init) // "T x{a, b};" for a class
      emitInit(Var.Init, Slot, T);
    else if (!V->getInitArgs().empty())
      emitInit(V->getInitArgs()[0], Slot, T);
    else if (V->getInitStyle() == VarDecl::InitStyle::None) {
      // "T x;", a class whose members have defaults. Default arguments of
      // a constructor are used at the variable.
      AtLoc Here(B, V->getNameLoc());
      emitDefaultInit(Slot, T);
    }
    else
      B.zero(Slot, T); // T x{};
  }
  // Registered only now: the variable is destroyed only once its
  // initializer is done.
  pushLocal(Slot, T, V);
}

Value Lowerer::Impl::emitConstScalar(const ConstValue *C, QualType T,
                                      const VarDecl *V) {
  if (T->isVoid())
    return Value();
  QualType R = T;
  if (R->isEnum())
    R = R->getEnumDecl()->getUnderlyingType();
  bool IsInt = R->isInteger() || R->isBool() || R->isChar();
  if (IsInt &&
      (C->TheKind == ConstValue::Int || C->TheKind == ConstValue::Zero))
    return B.constInt(T, C->TheKind == ConstValue::Int ? C->Int64 : 0);
  if (R->isFloating() && C->TheKind == ConstValue::Float)
    return B.constFloat(T, C->Digits);
  if (R->isPointer() && (C->TheKind == ConstValue::Function ||
                         C->TheKind == ConstValue::Zero))
    return C->Fn ? B.function(C->Fn) : B.constNull();
  // The address of a whole object without a name: the object itself.
  if (R->isPointer() && C->TheKind == ConstValue::Object && C->Path.empty() &&
      !C->Int64) {
    QualType Object = R->getPointee().withoutConst();
    return B.constObject({nullptr, CurDecl, Object, Object, C->Members[0], {}});
  }
  // Anything else, as clang does it: loaded from an object in read-only
  // data.
  return B.load(emitConstObject(C, T, V), T);
}

Value Lowerer::Impl::emitConstObject(const ConstValue *C, QualType T,
                                     const VarDecl *V) {
  return B.constObject({V, CurDecl, T, T, C, {}});
}

Value Lowerer::Impl::emitConstAddress(const ConstValue *C, QualType Referent) {
  return emitConstScalar(C, Ctx.getPointerType(Referent), nullptr);
}

void Lowerer::Impl::emitVirtualBaseInits(
    const RecordDecl *R,
    llvm::function_ref<void(const RecordDecl *V, Value Addr)> Init) {
  // Only the version for the whole object: in a base of a bigger one,
  // the bigger one has made them already.
  if (BaseVariant || !R->hasVirtualBases())
    return;
  llvm::SmallVector<const RecordDecl *, 4> Virtual;
  R->getVirtualBases(Virtual);
  for (unsigned K = 0; K != Virtual.size(); ++K)
    Init(Virtual[K], B.vbaseAt(ThisValue, R->getType(), K));
}

void Lowerer::Impl::emitSynthesizedCopy(const FunctionDecl *Ctor,
                                        bool IsMove) {
  const RecordDecl *R = Ctor->getParent();
  Value Src = Locals[Ctor->getParams()[0]];
  // The virtual bases of the other object are where its table says: it
  // may itself be a base of something bigger.
  buildParts(
      R, R->getType(), ThisValue,
      [&](const RecordDecl *V, Value Addr) {
        copyOrMoveOne(Addr, emitBaseAddress(Src, R, V), V->getType(), IsMove,
                      V->hasVirtualBases() ? vttForVirtualBase(V) : Value());
      },
      [&](const FieldDecl *F, Value To) {
        Value From = B.field(Src, R->getType(), F->getIndex());
        copyOrMoveOne(To, From, F->getType(), IsMove, vttIfNeeded(F));
      });
}

void Lowerer::Impl::emitMemberInits(const FunctionDecl *Ctor) {
  const RecordDecl *R = Ctor->getParent();
  // What it makes without a value is made here: the default arguments of
  // the constructors that does are used at it (Sema::checkMemberInits).
  AtLoc Here(B, Ctor->getNameLoc());
  // "T() : T{0} {}": the other constructor creates the whole object; the
  // body of this one runs on it afterwards. In the version for a base,
  // the other one's version for a base.
  if (Ctor->isDelegating()) {
    FullExpr Scope(*this);
    if (BaseVariant)
      emitBaseInit(Info->getMemberInits()[0].Init, ThisValue, R, VTTValue);
    else
      emitInit(Info->getMemberInits()[0].Init, ThisValue, R->getType());
    return;
  }
  // A union holds one member: the one the constructor names, or else the
  // one with a default value.
  const FieldDecl *Held = nullptr;
  if (R->isUnion()) {
    for (const MemberInitInfo &MI : Info->getMemberInits())
      if (MI.Field)
        Held = MI.Field;
    if (!Held)
      Held = R->getDefaultUnionMember();
  }
  buildParts(
      R, R->getType(), ThisValue,
      // The virtual bases first, by the object as a whole (spec §5.7).
      [&](const RecordDecl *V, Value Addr) {
        const Expr *Init = nullptr;
        for (const MemberInitInfo &MI : Info->getMemberInits())
          if (MI.Field && MI.Field->isVirtualBase() &&
              RecordDecl::classOf(MI.Field) == V)
            Init = MI.Init;
        FullExpr Scope(*this);
        if (V->hasVirtualBases())
          emitBaseInit(Init, Addr, V, vttForVirtualBase(V));
        else if (Init)
          emitInit(Init, Addr, V->getType());
        else
          emitDefaultInit(Addr, V->getType());
      },
      [&](const FieldDecl *F, Value Addr) {
        // The value comes from the member initializer list, else from the
        // member's default, else from its type's default constructor.
        const Expr *Init = nullptr;
        for (const MemberInitInfo &MI : Info->getMemberInits())
          if (MI.Field == F)
            Init = MI.Init;
        FullExpr Scope(*this);
        if (Value VTT = vttIfNeeded(F)) {
          emitBaseInit(Init, Addr, RecordDecl::classOf(F), VTT);
          return;
        }
        if (R->isUnion()) // the member it holds from now on
          B.begin(Addr, F->getType());
        if (Init)
          emitInit(Init, Addr, F->getType());
        else if (F->getDefaultInit())
          emitDefaultMemberInit(R, F, ThisValue, Addr, Ctor->getNameLoc(),
                                /*Fresh=*/true, Ctor);
        else
          emitDefaultInit(Addr, F->getType());
      },
      [&](const FieldDecl *F) { return !R->isUnion() || F == Held; });
}

void Lowerer::Impl::emitStmt(const Stmt *S) {
  AtLoc Here(B, S->getLoc());
  if (isa<DeclStmt>(S)) {
    emitStmtImpl(S);
    return;
  }
  size_t Mark = Cleanups.size();
  emitStmtImpl(S);
  popCleanupsTo(Mark);
}

void Lowerer::Impl::emitStmtImpl(const Stmt *S) {
  switch (S->getKind()) {
  case Stmt::K_Compound:
    for (const Stmt *Child : cast<CompoundStmt>(S)->getBody())
      emitStmt(Child);
    return;

  case Stmt::K_Decl:
    emitLocalVar(cast<DeclStmt>(S)->getVar());
    // "auto [a, b] = e;": like references, the names need no storage. A
    // static one is found from the variable wherever it is used.
    for (const VarDecl *Name : cast<DeclStmt>(S)->getVar()->getBindings())
      if (!Name->isStaticLocal())
        Locals[Name] = emitBound(Locals[Name->getBoundTo()],
                                 *Info->var(Name).Binding);
    return;

  case Stmt::K_Expr: {
    const Expr *E = cast<ExprStmt>(S)->getExpr();
    FullExpr Scope(*this);
    // The value is thrown away, but a class value still needs somewhere to
    // be built.
    if (isAggregate(typeOf(E)))
      emitObjectAddress(E);
    else
      emitRValue(E);
    return;
  }

  case Stmt::K_Null:
  case Stmt::K_StaticAssert:
  case Stmt::K_EnumDecl:
  case Stmt::K_AliasDecl:
  case Stmt::K_UsingEnum:
  case Stmt::K_Fallthrough: // the switch below sees it
    return;

  case Stmt::K_Switch: {
    //   value ─┬─ a ──> case ──┐      a case runs into the next one only
    //          ├─ b ──> case ──┤      where the source says so
    //          └─ else ────────┴─> end
    const auto *Sw = cast<SwitchStmt>(S);
    llvm::ArrayRef<SwitchSection> Sections = Sw->getSections();
    if (Sw->getInit())
      emitStmt(Sw->getInit());
    Value V = emitCondition(Sw->getCond());
    Block End = B.createBlock("switch.end");
    Block Default = End;
    // Every name of the enum has a case: a value that is none of them
    // was made by a cast, and nothing after the switch expects it.
    if (Info->isExhaustive(Sw)) {
      Default = B.createBlock("switch.invalid");
      Block Here = B.getInsertBlock();
      B.setInsertPoint(Default);
      B.trap();
      B.setInsertPoint(Here);
    }
    llvm::SmallVector<Block, 8> Blocks;
    llvm::SmallVector<std::pair<uint64_t, Block>, 8> Cases;
    for (const SwitchSection &Section : Sections) {
      Blocks.push_back(B.createBlock("switch.case"));
      for (const CaseLabel &L : Section.Labels)
        if (L.Value)
          Cases.push_back({Info->caseValueOf(L.Value), Blocks.back()});
        else
          Default = Blocks.back();
    }
    B.switchOn(V, typeOf(Sw->getCond()).withoutConst(), Default, Cases);

    // 'continue' still means the loop around the switch, if there is one.
    LoopTargets Outer = Loops.empty() ? LoopTargets{} : Loops.back();
    Loops.push_back({End, Outer.Continue, Cleanups.size(), Outer.ContinueDepth});
    for (size_t I = 0; I != Sections.size(); ++I) {
      B.setInsertPoint(Blocks[I]);
      emitScoped(Sections[I].Body);
      // Labels with nothing after them, or [[fallthrough]]. Every other
      // case has left by now.
      branchTo(I + 1 != Sections.size() ? Blocks[I + 1] : End);
    }
    Loops.pop_back();
    B.setInsertPoint(End);
    return;
  }

  case Stmt::K_If: {
    //        cond ──true──> then ──┐
    //          └───false──> else ──┴─> end
    const auto *If = cast<IfStmt>(S);
    if (If->getInit())
      emitStmt(If->getInit());

    // "if constexpr": semantic analysis knows which branch it is.
    if (If->isConstexpr()) {
      if (const Stmt *Taken =
              Info->takesThen(If) ? If->getThen() : If->getElse())
        emitScoped(Taken);
      return;
    }

    Block Then = B.createBlock("if.then");
    Block End = B.createBlock("if.end");
    Block Else = If->getElse() ? B.createBlock("if.else") : End;
    switch (If->getIfKind()) {
    case IfStmt::IfKind::Consteval:
      B.branch(B.whileCompiling(Bool), Then, Else);
      break;
    case IfStmt::IfKind::NotConsteval:
      B.branch(B.whileCompiling(Bool), Else, Then);
      break;
    default:
      B.branch(emitCondition(If->getCond()), Then, Else);
      break;
    }

    bool Consteval = If->getIfKind() == IfStmt::IfKind::Consteval;
    bool NotConsteval = If->getIfKind() == IfStmt::IfKind::NotConsteval;
    B.setInsertPoint(Then);
    {
      llvm::SaveAndRestore<unsigned> Branch(CompileTimeBranch,
                                            CompileTimeBranch + Consteval);
      emitScoped(If->getThen());
    }
    branchTo(End);

    if (If->getElse()) {
      B.setInsertPoint(Else);
      llvm::SaveAndRestore<unsigned> Branch(CompileTimeBranch,
                                            CompileTimeBranch + NotConsteval);
      emitScoped(If->getElse());
      branchTo(End);
    }
    B.setInsertPoint(End);
    return;
  }

  case Stmt::K_While: {
    //   ┌─> cond ──true──> body ─┐
    //   │     └──false──> end    │
    //   └────────────────────────┘
    const auto *W = cast<WhileStmt>(S);
    Block Cond = B.createBlock("while.cond");
    Block Body = B.createBlock("while.body");
    Block End = B.createBlock("while.end");

    B.jump(Cond);
    B.setInsertPoint(Cond);
    B.branch(emitCondition(W->getCond()), Body, End);

    B.setInsertPoint(Body);
    Loops.push_back({End, Cond, Cleanups.size(), Cleanups.size()});
    emitScoped(W->getBody());
    Loops.pop_back();
    branchTo(Cond);

    B.setInsertPoint(End);
    return;
  }

  case Stmt::K_Do: {
    // The body runs before the first test; 'continue' jumps to the test.
    const auto *D = cast<DoStmt>(S);
    Block Body = B.createBlock("do.body");
    Block Cond = B.createBlock("do.cond");
    Block End = B.createBlock("do.end");

    B.jump(Body);
    B.setInsertPoint(Body);
    Loops.push_back({End, Cond, Cleanups.size(), Cleanups.size()});
    emitScoped(D->getBody());
    Loops.pop_back();
    branchTo(Cond);

    B.setInsertPoint(Cond);
    B.branch(emitCondition(D->getCond()), Body, End);

    B.setInsertPoint(End);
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

    Block Cond = B.createBlock("for.cond");
    Block Body = B.createBlock("for.body");
    Block Inc = B.createBlock("for.inc");
    Block End = B.createBlock("for.end");

    B.jump(Cond);
    B.setInsertPoint(Cond);
    if (F->getCond())
      B.branch(emitCondition(F->getCond()), Body, End);
    else
      B.jump(Body); // for (;;)

    B.setInsertPoint(Body);
    Loops.push_back({End, Inc, Cleanups.size(), Cleanups.size()});
    emitScoped(F->getBody());
    Loops.pop_back();
    branchTo(Inc);

    B.setInsertPoint(Inc);
    if (F->getInc()) {
      FullExpr Scope(*this);
      if (isAggregate(typeOf(F->getInc())))
        emitObjectAddress(F->getInc());
      else
        emitRValue(F->getInc());
    }
    B.jump(Cond);

    B.setInsertPoint(End);
    return;
  }

  case Stmt::K_RangeFor: {
    // The hidden variables are locals of the statement: emitStmt
    // destroys them when the loop is over.
    const auto *F = cast<RangeForStmt>(S);
    if (F->getInit())
      emitStmt(F->getInit());
    emitStmt(F->getRangeVar());
    emitStmt(F->getBeginVar());
    emitStmt(F->getEndVar());
    emitStmt(F->getLoop());
    return;
  }

  case Stmt::K_Return: {
    const auto *R = cast<ReturnStmt>(S);
    // The value is computed first, then its temporaries die, then every
    // local variable of the function, and only then does control leave.
    Value Result;
    if (R->getValue()) {
      FullExpr Scope(*this);
      if (CurDecl->getReturnType()->isVoid()) // "return g();"
        emitRValue(R->getValue());
      else if (returnsIndirectly(CurDecl)) // built in the caller's storage
        emitAggregate(R->getValue(), ResultAddr);
      else if (CurDecl->getReturnType()->isReference())
        Result = emitReferenceBinding(R->getValue());
      else
        Result = emitRValue(R->getValue());
    }
    emitCleanupsTo(0);
    B.ret(Result);
    startDeadBlock();
    return;
  }

  case Stmt::K_Break:
    emitCleanupsTo(Loops.back().CleanupDepth);
    B.jump(Loops.back().Break);
    startDeadBlock();
    return;

  case Stmt::K_Continue:
    emitCleanupsTo(Loops.back().ContinueDepth);
    B.jump(Loops.back().Continue);
    startDeadBlock();
    return;
  }
}

//===----------------------------------------------------------------------===//
// Destruction
//===----------------------------------------------------------------------===//

void Lowerer::Impl::emitDestroy(Value Addr, QualType T, Value VTT) {
  if (T->isArray()) {
    forEachElementOf(Addr, T, /*Reverse=*/true, [&](Value A) {
      emitDestroy(A, T->getElementType());
    });
    return;
  }
  const RecordDecl *R = T->getRecordDecl();
  if (const FunctionDecl *D = R->getDestructor()) {
    // The destructor function destroys the members itself after its body.
    emitCallTo(D, {Addr}, /*Virtual=*/false, VTT);
    return;
  }
  // No destructor of its own: only the members have something to do.
  // Those of a union are not destroyed by anybody but its destructor.
  if (R->isUnion())
    return;
  // As a destructor does it: the members last first, then, for a whole
  // object, the virtual bases last first (a base of a bigger object
  // leaves them to that one).
  llvm::ArrayRef<FieldDecl *> Fields = R->getFields();
  for (size_t I = Fields.size(); I-- > 0;) {
    const FieldDecl *F = Fields[I];
    if (F->isVirtualBase() || !needsDestruction(F->getType()))
      continue;
    if (const RecordDecl *Base = F->isBase() ? RecordDecl::classOf(F) : nullptr;
        Base && Base->hasVirtualBases()) {
      emitDestroy(B.field(Addr, T, I), F->getType(), vttOfBase(R, VTT, F));
      continue;
    }
    emitDestroy(B.field(Addr, T, I), F->getType());
  }
  if (VTT || !R->hasVirtualBases())
    return;
  llvm::SmallVector<const RecordDecl *, 4> Virtual;
  R->getVirtualBases(Virtual);
  for (size_t K = Virtual.size(); K-- > 0;)
    if (needsDestruction(Virtual[K]->getType()))
      emitDestroy(B.vbaseAt(Addr, T, K), Virtual[K]->getType(),
                  Virtual[K]->hasVirtualBases()
                      ? vttOfVirtualBase(R, Virtual[K])
                      : Value());
}

void Lowerer::Impl::forEachElement(Value First, QualType Elem, uint64_t Count,
                                   bool Reverse,
                                   llvm::function_ref<void(Value)> Each) {
  if (Count == 0)
    return;
  if (Count == 1) {
    Each(First);
    return;
  }
  // for (i = 0; i != Count; ++i), or for (i = Count; i != 0; --i) with
  // the element before i. The optimizer unrolls what is worth it.
  Value Index = B.slot(Int64, "elem.i");
  B.store(B.constInt(Int64, Reverse ? Count : 0), Index, Int64);
  Block Cond = B.createBlock("elems.cond");
  Block Body = B.createBlock("elems.body");
  Block Done = B.createBlock("elems.done");
  B.jump(Cond);
  B.setInsertPoint(Cond);
  Value I = B.load(Index, Int64);
  B.branch(B.binary(Op::Ne, I, B.constInt(Int64, Reverse ? 0 : Count), Int64),
           Body, Done);
  B.setInsertPoint(Body);
  Value At = Reverse ? B.binary(Op::Sub, I, B.constInt(Int64, 1), Int64) : I;
  Each(B.offset(First, At, Elem));
  B.store(Reverse ? At : B.binary(Op::Add, At, B.constInt(Int64, 1), Int64),
          Index, Int64);
  B.jump(Cond);
  B.setInsertPoint(Done);
}

void Lowerer::Impl::emitCleanup(const Cleanup &C) {
  AtLoc Here(B, C.Loc);
  auto Destroy = [&] { emitDestroy(C.Addr, C.Ty, C.VTT); };
  if (!C.Ty || !needsDestruction(C.Ty)) {
    // Nothing to destroy.
  } else if (!C.Flag) {
    Destroy();
  } else {
    Block DestroyBlock = B.createBlock("cleanup");
    Block Done = B.createBlock("cleanup.done");
    B.branch(B.load(C.Flag, Bool), DestroyBlock, Done);
    B.setInsertPoint(DestroyBlock);
    Destroy();
    // Reset for the next time this expression runs, in a loop for example.
    B.store(B.constInt(Bool, 0), C.Flag, Bool);
    B.jump(Done);
    B.setInsertPoint(Done);
  }
  // Then the object ends. For a temporary that may not have been made the
  // End is reached all the same; it does nothing then.
  if (C.Storage)
    B.end(C.Storage);
}

void Lowerer::Impl::pushTemporary(Value Addr, QualType T, bool OwnsStorage) {
  Value Storage = OwnsStorage ? Addr : Value();
  if (!needsDestruction(T)) {
    if (Storage)
      Temporaries.push_back({Addr, T, {}, 0, {}, Storage});
    return;
  }
  Temporaries.push_back({Addr, T, madeFlag(T), 0, {}, Storage});
}

Value Lowerer::Impl::madeFlag(QualType T) {
  if (ConditionalDepth == 0 || !needsDestruction(T))
    return {};
  // The flag is false when the function starts.
  Value Flag = B.slot(Bool, "cleanup.active", /*ZeroOnEntry=*/true);
  B.store(B.constInt(Bool, 1), Flag, Bool);
  return Flag;
}

//===----------------------------------------------------------------------===//
// Initialization
//===----------------------------------------------------------------------===//

void Lowerer::Impl::emitInit(const Expr *E, Value Dest, QualType T) {
  AtLoc Here(B, E->getLoc());
  if (T->isReference()) // a member: bound, for good
    B.store(emitReferenceBinding(E), Dest, Ctx.getPointerType(T->getReferent()));
  else if (isAggregate(T))
    emitAggregate(E, Dest); // built in place, no temporary and no copy
  else
    B.store(emitRValue(E), Dest, T);
}

void Lowerer::Impl::emitDefaultInit(Value Dest, QualType T,
                                    llvm::SMLoc FromList) {
  if (T->isArray()) {
    forEachElementOf(Dest, T, /*Reverse=*/false, [&](Value A) {
      emitDefaultInit(A, T->getElementType(), FromList);
    });
    return;
  }
  if (!isAggregate(T)) {
    B.zero(Dest, T);
    return;
  }
  const RecordDecl *R = T->getRecordDecl();
  // Made by a consteval constructor: the object it made while compiling.
  const ConstValue *Made = UseTyped ? Code ? Code->defaultObject(R) : nullptr
                           : Info   ? Info->defaultValueOf(R)
                                    : nullptr;
  if (const ConstValue *C = Made) {
    B.copy(Dest, emitConstObject(C, T.withoutConst(), nullptr),
           T.withoutConst());
    return;
  }
  if (const FunctionDecl *Ctor = R->getDefaultConstructor()) {
    emitConstructorCall(Ctor, Dest, {});
    return;
  }
  // Without a constructor, the members get their default values as the
  // constructor the compiler would write in C++ gives them.
  bool List = FromList.isValid();
  if (R->isUnion()) {
    emitUnionInit(R, nullptr, Dest, List ? FromList : R->getNameLoc(),
                  /*Fresh=*/!List);
    return;
  }
  // The members are made where the constructor the compiler would write
  // is, the class (Sema::markDefaultInitUsed); the elements of a std::array
  // where the array is.
  std::optional<SiteScope> Implicit;
  if (!List && !R->getArrayStorage())
    Implicit.emplace(*this, R->getNameLoc(), /*Fresh=*/true, nullptr, R);
  AtLoc Here(B, Implicit ? R->getNameLoc() : FromList);
  for (const FieldDecl *F : R->getFields()) {
    emitVPtrBefore(R, Dest, F->getIndex());
    Value Addr = B.field(Dest, T, F->getIndex());
    if (F->getDefaultInit())
      emitDefaultMemberInit(R, F, Dest, Addr,
                            List ? FromList : R->getNameLoc(),
                            /*Fresh=*/!List);
    else
      emitDefaultInit(Addr, F->getType(), FromList);
  }
  emitVPtrBefore(R, Dest, R->getFields().size());
}

// A union created without a constructor. With a value: its first member
// gets it. Without: every byte is zero, and then the member that has a
// default value is given it, or else the first member is created the way
// its type is without a value.
void Lowerer::Impl::emitUnionInit(const RecordDecl *R, const Expr *Given,
                                  Value Dest, llvm::SMLoc Site, bool Fresh,
                                  size_t Member) {
  QualType T = R->getType();
  llvm::ArrayRef<FieldDecl *> Fields = R->getFields();
  // Initializing a member makes it the one the union holds (kir::Op::Begin).
  if (Given) {
    Value Addr = B.field(Dest, T, Member);
    B.begin(Addr, Fields[Member]->getType());
    emitInit(Given, Addr, Fields[Member]->getType());
    return;
  }
  B.zero(Dest, T);
  if (const FieldDecl *F = R->getDefaultUnionMember()) {
    Value Addr = B.field(Dest, T, F->getIndex());
    B.begin(Addr, F->getType());
    emitDefaultMemberInit(R, F, Dest, Addr, Site, Fresh);
  }
  else if (!Fields.empty() && isAggregate(Fields[0]->getType()))
    emitDefaultInit(B.field(Dest, T, 0), Fields[0]->getType(),
                    Fresh ? llvm::SMLoc() : Site);
}

void Lowerer::Impl::emitDefaultMemberInit(const RecordDecl *R,
                                          const FieldDecl *F, Value Object,
                                          Value Addr, llvm::SMLoc Site,
                                          bool Fresh,
                                          const FunctionDecl *Ctor) {
  SiteScope Use(*this, Site, Fresh, Ctor, Fresh && !Ctor ? R : nullptr);
  // Its members and 'this' are those of the object being made.
  llvm::SaveAndRestore<Value> KeepThis(ThisValue, Object);
  llvm::SaveAndRestore<const RecordDecl *> KeepClass(DefaultInitClass, R);
  if (UseTyped) {
    llvm::SaveAndRestore<const hir::Body *> In(
        Code, usedDefaultCode(F, R->getBodyInfo()->Typed.get()));
    init(Code->defaultOf(F), Addr, F->getType());
    return;
  }
  // The initializer was checked with its class, not with the function
  // that is being lowered: what is known about it is recorded there.
  const BodyInfo *Outer = Info;
  Info = usedDefault(F, R->getBodyInfo());
  emitInit(F->getDefaultInit(), Addr, F->getType());
  Info = Outer;
}

void Lowerer::Impl::emitBracedList(const InitListExpr *E, const ListInit &L,
                                   Value Dest) {
  llvm::ArrayRef<Expr *> Elems = argsOf(E);
  Value First;
  if (Elems.empty()) {
    First = B.constNull();
  } else {
    QualType ArrayTy = Ctx.getArrayType(L.ElemTy, Elems.size());
    Value Array = tempSlot(ArrayTy, "list");
    // The array ends after its elements are destroyed.
    Temporaries.push_back({Array, QualType(), {}, 0, {}, Array});
    First = B.decay(Array, ArrayTy);
    for (size_t I = 0; I != Elems.size(); ++I) {
      Value Addr = I == 0 ? First
                          : B.offset(First, B.constInt(Int64, I), L.ElemTy);
      emitInit(Elems[I], Addr, L.ElemTy);
      // Destroyed with the other temporaries, last element first; an
      // early return out of a later element destroys those made so far.
      pushTemporary(Addr, L.ElemTy, /*OwnsStorage=*/false);
    }
  }
  const RecordDecl *List = L.ListTy->getRecordDecl();
  Value View = Dest;
  if (L.Ctor) {
    View = tempSlot(L.ListTy, "list.view");
    pushTemporary(View, L.ListTy);
  }
  QualType PtrTy = List->getFields()[0]->getType();
  QualType SizeTy = List->getFields()[1]->getType();
  B.store(First, B.field(View, L.ListTy, 0), PtrTy);
  B.store(B.constInt(SizeTy, Elems.size()), B.field(View, L.ListTy, 1),
          SizeTy);
  if (L.Ctor)
    emitCallTo(L.Ctor, {Dest, View});
}

// T{a, b}: each value initializes the member in the same position; the
// members after the last value get their default.
void Lowerer::Impl::emitInitList(const InitListExpr *E, Value Dest) {
  if (const ListInit *L = Info->listInitOf(E)) {
    emitBracedList(E, *L, Dest);
    return;
  }
  const RecordDecl *R = typeOf(E)->getRecordDecl();
  llvm::ArrayRef<Expr *> Args = argsOf(E);
  // "Shape{circle}": a copy of the Shape at the start of the circle. A
  // temporary circle is created whole first, and destroyed with the
  // other temporaries.
  bool Slices = (isCopy(E) || constructorOf(E)) && Args.size() == 1 &&
                typeOf(Args[0])->isRecord() &&
                typeOf(Args[0])->getRecordDecl() != R &&
                typeOf(Args[0])->getRecordDecl()->derivesFrom(R);
  if (Slices) {
    const FunctionDecl *Ctor = constructorOf(E);
    if (!Ctor || Ctor->isDefaulted() || Ctor->isImplicit()) {
      Value Src;
      if (isGLValue(Args[0])) {
        Src = emitLValue(Args[0]);
      } else {
        Src = tempSlot(typeOf(Args[0]), "tmp");
        emitAggregate(Args[0], Src);
        pushTemporary(Src, typeOf(Args[0]));
      }
      Src = emitBaseAddress(Src, typeOf(Args[0])->getRecordDecl(), R);
      emitCopyOrMove(Dest, Src, typeOf(E),
                     Ctor && Ctor == R->getMoveConstructor());
      return;
    }
    emitConstructorCall(Ctor, Dest, Args);
    return;
  }
  if (isCopy(E)) { // "T{other}" for a class without constructors
    emitAggregate(Args[0], Dest);
    return;
  }
  // A class with constructors: the values are arguments to one of them.
  if (const FunctionDecl *Ctor = constructorOf(E)) {
    if (Ctor == R->getCopyConstructor() || Ctor == R->getMoveConstructor()) {
      // "T{other}". If other is a temporary, the new object is built
      // directly from it and no constructor runs (copy elision, as C++
      // guarantees since C++17).
      const Expr *Source = Args[0];
      if (!isGLValue(Source)) {
        emitAggregate(Source, Dest);
        return;
      }
      if (Ctor->isDefaulted()) {
        emitCopyOrMove(Dest, emitLValue(Source), typeOf(E),
                       Ctor == R->getMoveConstructor());
        return;
      }
    }
    emitConstructorCall(Ctor, Dest, Args);
    return;
  }
  if (R->isUnion()) {
    // "U{x}" is for the first member, "U{.b = x}" for b.
    size_t Member = Args.empty() ? 0 : Args.size() - 1;
    emitUnionInit(R, Args.empty() ? nullptr : Args.back(), Dest,
                  closingBraceOf(E), /*Fresh=*/false, Member);
    return;
  }
  unsigned Object = ++NumPartialObjects;
  bool AnyPartial = false;
  if (const FieldDecl *Storage = R->getArrayStorage()) {
    // std::array: the values go to the first elements, and the rest are
    // created as they are without one.
    QualType ArrayTy = Storage->getType();
    QualType Elem = ArrayTy->getElementType();
    uint64_t Size = ArrayTy->getArraySize();
    Value First = B.decay(B.field(Dest, typeOf(E), 0), ArrayTy);
    for (size_t I = 0; I != Args.size(); ++I) {
      Value Addr = I == 0 ? First : B.offset(First, B.constInt(Int64, I), Elem);
      emitInit(Args[I], Addr, Elem);
      if (I + 1 < Args.size() && needsDestruction(Elem)) {
        Temporaries.push_back({Addr, Elem, {}, Object});
        AnyPartial = true;
      }
    }
    if (Args.size() < Size) {
      // Creating an element without a value cannot leave the function
      // early, so nothing has to be undone after this point.
      Value Rest = Args.empty()
                       ? First
                       : B.offset(First, B.constInt(Int64, Args.size()), Elem);
      forEachElement(Rest, Elem, Size - Args.size(), false,
                     [&](Value A) {
                       // Made at the '}' (Sema::checkInitList).
                       AtLoc Here(B, closingBraceOf(E));
                       emitDefaultInit(A, Elem, closingBraceOf(E));
                     });
    }
    if (AnyPartial)
      llvm::erase_if(Temporaries,
                     [&](const Cleanup &C) { return C.Partial == Object; });
    return;
  }
  buildParts(R, typeOf(E), Dest, nullptr, [&](const FieldDecl *F, Value Addr) {
    if (F->getIndex() < Args.size() && Args[F->getIndex()])
      emitInit(Args[F->getIndex()], Addr, F->getType());
    else if (F->getDefaultInit())
      emitDefaultMemberInit(R, F, Dest, Addr, closingBraceOf(E),
                            /*Fresh=*/false);
    else {
      // Made at the '}' (Sema::checkInitList).
      AtLoc Here(B, closingBraceOf(E));
      emitDefaultInit(Addr, F->getType(), closingBraceOf(E));
    }
    // Until the last value is in, the members built so far are all there
    // is of the object.
    if (F->getIndex() + 1 < Args.size() && needsDestruction(F->getType())) {
      Temporaries.push_back({Addr, F->getType(), {}, Object});
      AnyPartial = true;
    }
  });
  if (AnyPartial)
    llvm::erase_if(Temporaries,
                   [&](const Cleanup &C) { return C.Partial == Object; });
}

void Lowerer::Impl::emitLambda(const LambdaExpr *E, Value Dest) {
  QualType T = typeOf(E);
  llvm::ArrayRef<ClosureCapture> Captures =
      T->getRecordDecl()->getClosure()->Captures;
  // Where a captured variable is: a local of this function, or a capture
  // of the lambda this one is written in.
  auto Source = [&](const Decl *D) {
    if (const auto *F = dyn_cast<FieldDecl>(D))
      return emitCaptured(F);
    return emitLocalAddress(D);
  };
  unsigned Object = ++NumPartialObjects;
  bool AnyPartial = false;
  for (size_t I = 0; I != Captures.size(); ++I) {
    const ClosureCapture &C = Captures[I];
    QualType FT = C.Field->getType();
    Value Addr = B.field(Dest, T, C.Field->getIndex());
    switch (C.TheKind) {
    case ClosureCapture::Copy:
      if (C.Init)
        emitInit(C.Init, Addr, FT);
      else
        copyOrMoveOne(Addr, Source(C.Source), FT, /*IsMove=*/false);
      break;
    case ClosureCapture::Ref:
      B.store(C.Init ? emitLValue(C.Init) : Source(C.Source), Addr, FT);
      break;
    case ClosureCapture::This:
      B.store(emitImplicitObject(), Addr, FT);
      break;
    case ClosureCapture::CopyThis:
      copyOrMoveOne(Addr, emitImplicitObject(), FT, /*IsMove=*/false);
      break;
    }
    // A "try" in what a later member is made from can leave the function
    // before the object is complete (as in emitInitList).
    if (I + 1 < Captures.size() && needsDestruction(FT)) {
      Temporaries.push_back({Addr, FT, {}, Object});
      AnyPartial = true;
    }
  }
  if (AnyPartial)
    llvm::erase_if(Temporaries,
                   [&](const Cleanup &C) { return C.Partial == Object; });
}

Value Lowerer::Impl::emitTry(Value Object, const TryInfo &T) {
  Block Fail = B.createBlock("try.fail");
  Block HasValue = B.createBlock("try.value");
  B.branch(emitCallTo(T.HasValue, {Object}), HasValue, Fail);

  // No value: the function returns what there is instead. First its
  // result is built, out of the operand; then everything that is alive
  // goes, as for a return statement.
  B.setInsertPoint(Fail);
  if (T.Error) {
    // return std::unexpected<E>(e.error());
    Value Error = emitCallTo(T.Error, {Object});
    Value Unexpected = B.slot(T.UnexpectedTy, "try.error");
    emitCallTo(T.MakeUnexpected, {Unexpected, Error});
    emitCallTo(T.FromUnexpected, {ResultAddr, Unexpected});
    if (needsDestruction(T.UnexpectedTy))
      emitDestroy(Unexpected, T.UnexpectedTy);
  } else {
    emitDefaultInit(ResultAddr, T.ResultTy); // an empty optional
  }
  for (size_t I = Temporaries.size(); I-- > 0;)
    emitCleanup(Temporaries[I]);
  emitCleanupsTo(0);
  B.ret({});

  B.setInsertPoint(HasValue);
  return emitCallTo(T.Deref, {Object});
}

//===----------------------------------------------------------------------===//
// Expressions
//===----------------------------------------------------------------------===//

Value Lowerer::Impl::emitUserConversion(const Expr *E, const UserConversion &C,
                                        Value Dest) {
  // From here on E is what it is before the conversion: the argument.
  BodyInfo::BeforeConversion Raw(*Info, E);
  const FunctionDecl *Fn = C.Fn;
  QualType Result = Fn->isConstructor() ? C.Ty : Fn->getReturnType();
  bool ResultIsTemporary = false;
  if (isAggregate(Result) && !Dest) {
    Dest = tempSlot(Result, "tmp");
    ResultIsTemporary = true;
  }
  Value Call;
  if (Fn->isConstructor()) {
    emitConstructorCall(Fn, Dest, {const_cast<Expr *>(E)});
    Call = Dest;
  } else {
    llvm::SmallVector<Value, 2> Args;
    if (returnsIndirectly(Fn))
      Args.push_back(Dest);
    Args.push_back(emitThisFor(emitObjectAddress(E),
                               typeOf(E)->getRecordDecl(), Fn));
    Call = emitCallTo(Fn, Args);
  }
  if (ResultIsTemporary)
    pushTemporary(Dest, Result);
  return Call;
}

Value Lowerer::Impl::emitLValue(const Expr *E) {
  AtLoc Here(B, E->getLoc());
  llvm::SaveAndRestore<const Expr *> InExpr(CurExpr, E);
  if (const UserConversion *C = Info->userConversionOf(E)) {
    if (const ConstValue *V = Info->convertedImmediateOf(E))
      return emitConstAddress(V, C->Ty);
    return emitUserConversion(E, *C); // "operator T&()"
  }
  // A call computed while compiling: the object it refers to.
  if (const ConstValue *V = Info->immediateOf(E); V && isGLValue(E))
    return emitConstAddress(V, typeOf(E));
  // An operator function returning "T&": "v[i]", "a = b", "++it".
  if (operatorOf(E))
    return emitOverloadedOperator(E);

  switch (E->getKind()) {
  case Expr::K_ObjectArg: {
    // "p->f()", "f()" on 'this', for "f(this S& self)".
    const Expr *Callee = cast<ObjectArgExpr>(E)->getCallee();
    if (const auto *Member = dyn_cast<MemberExpr>(Callee))
      return emitArrow(Member);
    return emitImplicitObject();
  }
  case Expr::K_Enumerator: // "Shape::N", a constant of a class
  case Expr::K_DeclRef: {
    const Decl *D = isa<DeclRefExpr>(E) ? declOf(cast<DeclRefExpr>(E))
                                        : Info->get(E).Target;
    if (isa<EnumeratorExpr>(E) && !isa<FieldDecl>(D))
      return emitGlobalAddress(cast<VarDecl>(D));
    // A data member named inside a member function: this->m, also as
    // "Base::m". Inside a lambda: a capture, or a member of the object it
    // captured.
    if (const auto *F = dyn_cast<FieldDecl>(D)) {
      // In a constant outside every function, as in the type of another
      // member: there is no object.
      if (!ThisValue)
        return notConstant(E);
      const RecordDecl *R = thisClass();
      if (const ClosureInfo *C = R->getClosure()) {
        if (llvm::is_contained(R->getFields(), F))
          return emitCaptured(F);
        Value Object = emitImplicitObject();
        if (AssignedMembers.count(E))
          Activations.push_back({Object, C->Owner->getType(), F->getIndex()});
        return emitFieldOf(Object, C->Owner, F);
      }
      if (AssignedMembers.count(E)) // a union has no bases: 'this' is it
        Activations.push_back({ThisValue, R->getType(), F->getIndex()});
      return emitFieldOf(ThisValue, R, F);
    }
    // A constant at namespace scope is an object in the program's data.
    if (const auto *V = dyn_cast<VarDecl>(D); V && V->isGlobal())
      return emitGlobalAddress(V);
    if (const auto *V = dyn_cast<VarDecl>(D); V && V->isStaticLocal())
      return emitStaticAddress(V);
    // For a reference this is the address of the object it is bound to.
    if (Value Addr = Locals.lookup(D))
      return Addr;
    // A constant expression: a local constexpr variable of the code
    // around it has a value the interpreter knows; any other variable of
    // that code is an object it can name but not read.
    if (!ConstantMode)
      return Value();
    if (const auto *V = dyn_cast<VarDecl>(D); V && V->isConstexpr()) {
      QualType T = Info->var(V).Ty;
      if (T && T->isReference())
        return B.load(B.localConst(V), Ctx.getPointerType(T->getReferent()));
      return B.localConst(V);
    }
    if (Value Addr = emitUnknown(D))
      return Addr;
    return notConstant(E);
  }

  case Expr::K_Call: // a call returning T& or T&& gives the object's address
    return emitCall(cast<CallExpr>(E));

  case Expr::K_Move: // the same object; only what may be done to it changed
    return emitLValue(cast<MoveExpr>(E)->getOperand());

  case Expr::K_Cast: {
    // "static_cast<Base&>(d)": the same object, maybe a base inside it or
    // the object around it.
    // Of a temporary, "static_cast<T&&>(f())": the object it is made in.
    const Expr *Operand = Info->operandOf(cast<CastExpr>(E));
    Value Object = emitReferenceBinding(Operand);
    if (cast<CastExpr>(E)->getCastKind() == CastKind::Reinterpret)
      return typeOf(Operand).getType() == typeOf(E).getType()
                 ? Object
                 : B.reinterpret(Object);
    const RecordDecl *From = typeOf(Operand)->isRecord()
                                 ? typeOf(Operand)->getRecordDecl()
                                 : nullptr;
    const RecordDecl *To = typeOf(E)->isRecord()
                               ? typeOf(E)->getRecordDecl()
                               : nullptr;
    if (!From || !To || From == To)
      return Object;
    if (From->derivesFrom(To))
      return emitBaseAddress(Object, From, To);
    return emitDerivedAddress(Object, To, From);
  }

  case Expr::K_Conditional: {
    // Both branches name an object: the address of the chosen one, or of
    // the base in it that the result names.
    const auto *C = cast<ConditionalExpr>(E);
    Block Then = B.createBlock("cond.then");
    Block Else = B.createBlock("cond.else");
    Block End = B.createBlock("cond.end");
    B.branch(emitRValue(C->getCond()), Then, Else);
    ++ConditionalDepth;
    B.setInsertPoint(Then);
    Value ThenAddr = emitReferenceBinding(C->getThen());
    Block ThenEnd = B.getInsertBlock();
    B.jump(End);
    B.setInsertPoint(Else);
    Value ElseAddr = emitReferenceBinding(C->getElse());
    Block ElseEnd = B.getInsertBlock();
    B.jump(End);
    --ConditionalDepth;
    B.setInsertPoint(End);
    return B.phi({}, {{ThenAddr, ThenEnd}, {ElseAddr, ElseEnd}});
  }

  case Expr::K_Paren:
    return emitLValue(cast<ParenExpr>(E)->getInner());
  case Expr::K_PackIndex: // the element it was found to be
    return emitLValue(cast<PackIndexExpr>(E)->getPack());

  case Expr::K_PackElement: {
    // The pattern, with the results recorded for this element.
    llvm::SaveAndRestore<const BodyInfo *> In(
        Info, cast<PackElementExpr>(E)->getInfo());
    return emitLValue(cast<PackElementExpr>(E)->getPattern());
  }
  case Expr::K_Fold:
    return emitLValue(foldOf(E));

  case Expr::K_Try:
    return emitTry(emitObjectAddress(cast<TryExpr>(E)->getOperand()),
                   Info->tryOf(cast<TryExpr>(E)));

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
    Value Base = emitRValue(Sub->getBase());
    const Expr *At = argsOf(Sub)[0];
    Value Index = emitRValue(At);
    return emitPointerOffset(Base, typeOf(Sub->getBase()), Index, typeOf(At),
                             /*Negate=*/false);
  }

  case Expr::K_Binary:
    return emitAssignment(cast<BinaryExpr>(E), /*WantAddress=*/true);

  case Expr::K_Member:
    return emitMemberAddress(cast<MemberExpr>(E));

  default:
    llvm_unreachable("not an lvalue expression");
  }
}

Value Lowerer::Impl::emitObjectAddress(const Expr *E) {
  if (isGLValue(E))
    return emitLValue(E);
  Value Temp = tempSlot(typeOf(E), "tmp");
  emitAggregate(E, Temp);
  ownTemporary(E, Temp);
  return Temp;
}

void Lowerer::Impl::ownTemporary(const Expr *E, Value Temp) {
  if (ExtendedTemporaries.erase(E))
    Cleanups.push_back({Temp, typeOf(E), madeFlag(typeOf(E)), 0, {}, Temp});
  else
    pushTemporary(Temp, typeOf(E));
}

Value Lowerer::Impl::emitReferenceBinding(const Expr *E) {
  AtLoc Here(B, E->getLoc());
  if (isGLValue(E) || isAggregate(typeOf(E))) {
    Value Object = emitObjectAddress(E);
    if (const RecordDecl *Base = Info->get(E).BoundBase)
      Object = emitBaseAddress(Object, typeOf(E)->getRecordDecl(), Base);
    return Object;
  }
  // "const int32_t& r = 5": the value needs an object to live in.
  Value Temp = tempSlot(typeOf(E), "ref.tmp");
  B.store(emitRValue(E), Temp, typeOf(E));
  ownTemporary(E, Temp);
  return Temp;
}

Value Lowerer::Impl::emitGlobalAddress(const VarDecl *V) {
  // A reference holds the address of the object it is bound to.
  if (V->getType() && V->getType()->isReference())
    return B.load(B.global(V), Ctx.getPointerType(V->getType()->getReferent()));
  return B.global(V);
}

Value Lowerer::Impl::emitArrow(const MemberExpr *E) {
  llvm::ArrayRef<const FunctionDecl *> Chain = Info->arrowChainOf(E);
  if (Chain.empty())
    return emitRValue(E->getBase());
  // Every object an operator gives on the way is a temporary of the full
  // expression, so what it points into lives as long.
  Value Object = emitObjectAddress(E->getBase());
  QualType Ty = typeOf(E->getBase());
  Value Result;
  for (const FunctionDecl *Fn : Chain) {
    QualType Ret = Fn->getReturnType();
    Value Dest;
    llvm::SmallVector<Value, 2> Args;
    if (returnsIndirectly(Fn)) {
      Dest = tempSlot(Ret, "tmp");
      Args.push_back(Dest);
    }
    Args.push_back(emitThisFor(Object, Ty->getRecordDecl(), Fn));
    Result = emitCallTo(Fn, Args);
    if (Dest) {
      pushTemporary(Dest, Ret);
      Result = Dest;
    }
    Object = Result;
    Ty = Ret.getNonReferenceType();
  }
  // "T*& operator->()": the pointer is where the reference says.
  return Chain.back()->getReturnType()->isReference() ? B.load(Result, Ty)
                                                      : Result;
}

Value Lowerer::Impl::emitMemberAddress(const MemberExpr *E) {
  // p->m starts from the pointer's value; o.m from o's address, which for a
  // temporary such as f().m means giving the temporary a stack slot first.
  const Expr *Base = E->getBase();
  Value Object = E->isArrow() ? emitArrow(E) : emitObjectAddress(Base);
  // "o.N", a constant of the class: o only for what evaluating it does.
  if (const auto *V = dyn_cast<VarDecl>(memberOf(E)))
    return emitGlobalAddress(V);
  QualType ObjectTy =
      E->isArrow() ? arrowType(E)->getPointee() : typeOf(Base);
  if (AssignedMembers.count(E))
    Activations.push_back(
        {Object, ObjectTy, cast<FieldDecl>(memberOf(E))->getIndex()});
  return emitFieldOf(Object, ObjectTy->getRecordDecl(),
                     cast<FieldDecl>(memberOf(E)), Info->get(E).NamingClass);
}

/// Whether creating an object of type T without a value runs nothing:
/// C++'s trivial default constructor.
bool kern::hasTrivialDefaultConstructor(QualType T) {
  if (!T || T->isReference())
    return false;
  if (!T->isRecord())
    return true;
  const RecordDecl *R = T->getRecordDecl();
  if (R->isPolymorphic() || R->hasVirtualBases())
    return false;
  if (R->hasConstructors()) {
    const FunctionDecl *D = R->getDefaultConstructor();
    if (!D || !D->isDefaulted())
      return false;
  }
  // A const member without a default value deletes it (C++
  // [class.default.ctor]/2): nothing would give the member its value.
  for (const FieldDecl *F : R->getFields())
    if (F->getDefaultInit() || F->getType().isConst() ||
        !hasTrivialDefaultConstructor(F->getType()))
      return false;
  return true;
}

/// Whether assigning an object of class R copies its bytes and runs
/// nothing: C++'s trivial copy and move assignment.
bool kern::hasTrivialAssignment(const RecordDecl *R) {
  if (R->isPolymorphic() || R->hasVirtualBases())
    return false;
  for (const FunctionDecl *Op : {R->getCopyAssignment(), R->getMoveAssignment()})
    if (Op && !Op->isDefaulted() && !Op->isImplicit())
      return false;
  for (const FieldDecl *F : R->getFields())
    if (F->getType() && F->getType()->isRecord() &&
        !hasTrivialAssignment(F->getType()->getRecordDecl()))
      return false;
  return true;
}

Value Lowerer::Impl::emitAssignedAddress(const Expr *LHS) {
  // The member accesses of the left side, "a.b.c" and "p->b.c" ("m" in
  // a member function is "this->m"): p->b is (*p).b, so it is the first
  // of them.
  for (const Expr *E = LHS;;) {
    if (const auto *P = dyn_cast<ParenExpr>(E)) {
      E = P->getInner();
      continue;
    }
    if (const auto *I = dyn_cast<PackIndexExpr>(E)) { // "u.alts...[1]"
      E = I->getPack();
      continue;
    }
    if (const auto *Ref = dyn_cast<DeclRefExpr>(E)) {
      if (const auto *F = dyn_cast<FieldDecl>(declOf(Ref));
          F && F->getParent()->isUnion() &&
          hasTrivialDefaultConstructor(F->getType()))
        AssignedMembers.insert(Ref);
      break;
    }
    const auto *M = dyn_cast<MemberExpr>(E);
    if (!M)
      break;
    const auto *F = dyn_cast<FieldDecl>(memberOf(M));
    if (!F)
      break;
    if (F->getParent()->isUnion() &&
        hasTrivialDefaultConstructor(F->getType()))
      AssignedMembers.insert(M);
    if (M->isArrow())
      break;
    E = M->getBase();
  }
  Value Addr = emitLValue(LHS);
  AssignedMembers.clear();
  return Addr;
}

void Lowerer::Impl::emitActivations() {
  // The outermost union first: its member holds the next one.
  for (auto &[Union, T, Index] : Activations)
    B.activate(Union, T, Index);
  Activations.clear();
}

Value Lowerer::Impl::emitBaseAddress(Value Object, const RecordDecl *From,
                                     const RecordDecl *To) {
  // A base is a member of the class derived from it: the first one at
  // the same address, the others after it.
  llvm::SmallVector<const FieldDecl *, 4> Path;
  if (!From || !To || !From->findBasePath(To, Path))
    return Object;
  for (const FieldDecl *F : Path)
    Object = emitBaseField(Object, F->getParent(), F);
  return Object;
}

Value Lowerer::Impl::emitDerivedAddress(Value Base, const RecordDecl *Derived,
                                        const RecordDecl *To) {
  llvm::SmallVector<const FieldDecl *, 4> Path;
  Derived->findBasePath(To, Path);
  for (const FieldDecl *F : llvm::reverse(Path))
    Base = B.outer(Base, F->getParent()->getType(), F->getIndex());
  return Base;
}

Value Lowerer::Impl::emitClassPointerConversion(Value P, const RecordDecl *From,
                                                const RecordDecl *To) {
  llvm::SmallVector<const FieldDecl *, 4> Path;
  bool Up = From->findBasePath(To, Path);
  if (!Up && !To->findBasePath(From, Path))
    return P; // not related: a reinterpret_cast
  // Through bases at offset 0 only: the same address, null or not, so no
  // test for null. While compiling it is still the base, or the object
  // around it (Op::Field, Op::Outer with BaseKeepsNull).
  if (llvm::all_of(Path, [](const FieldDecl *F) {
        return !F->isVirtualBase() &&
               getRecordLayout(F->getParent()).FieldOffsets[F->getIndex()] == 0;
      })) {
    if (Up)
      for (const FieldDecl *F : Path)
        P = B.field(P, F->getParent()->getType(), F->getIndex(),
                    /*KeepsNull=*/true);
    else
      for (const FieldDecl *F : llvm::reverse(Path))
        P = B.outer(P, F->getParent()->getType(), F->getIndex(),
                    /*KeepsNull=*/true);
    return P;
  }
  Block Adjust = B.createBlock("cast.notnull");
  Block Done = B.createBlock("cast.end");
  Block Before = B.getInsertBlock();
  B.branch(B.binary(Op::Eq, P, B.constNull(), QualType()), Done, Adjust);
  B.setInsertPoint(Adjust);
  Value Adjusted = Up ? emitBaseAddress(P, From, To)
                      : emitDerivedAddress(P, To, From);
  Block AdjustEnd = B.getInsertBlock();
  B.jump(Done);
  B.setInsertPoint(Done);
  return B.phi({}, {{P, Before}, {Adjusted, AdjustEnd}});
}

Value Lowerer::Impl::emitFieldOf(Value Object, const RecordDecl *R,
                                 const FieldDecl *F,
                                 const RecordDecl *Naming) {
  // "d.B::x": through the B first.
  if (Naming) {
    Object = emitBaseAddress(Object, R, Naming);
    R = Naming;
  }
  const RecordDecl *Owner = F->getParent() ? F->getParent() : R;
  Value Addr = emitBaseAddress(Object, R, Owner);
  Value Member = B.field(Addr, Owner->getType(), F->getIndex());
  // A reference member holds the address of the object it is bound to.
  if (F->getType()->isReference())
    return B.load(Member, Ctx.getPointerType(F->getType()->getReferent()));
  // The storage of std::array names its first element.
  if (F->getType()->isArray())
    return B.decay(Member, F->getType());
  return Member;
}

void Lowerer::Impl::emitAggregate(const Expr *E, Value Dest) {
  AtLoc Here(B, E->getLoc());
  // A conversion through a constructor, or through a conversion operator
  // that returns an object, builds its result straight in Dest.
  if (const UserConversion *C = Info->userConversionOf(E); C && !C->LValue) {
    // Through a consteval constructor: the object made while compiling.
    if (const ConstValue *V = Info->convertedImmediateOf(E))
      B.copy(Dest, emitConstObject(V, C->Ty, nullptr), C->Ty);
    else
      emitUserConversion(E, *C, Dest);
    return;
  }
  if (const ConstValue *V = Info->immediateOf(E); V && !isGLValue(E)) {
    QualType T = typeOf(E).withoutConst();
    B.copy(Dest, emitConstObject(V, T, nullptr), T);
    return;
  }
  // An expression that names an existing object: the new object is a
  // copy of it, or, for std::move(x) and the like, takes over its value.
  if (isGLValue(E)) {
    // By a consteval constructor: the copy made while compiling.
    if (const ConstValue *V = Info->convertedImmediateOf(E)) {
      QualType T = typeOf(E).withoutConst();
      B.copy(Dest, emitConstObject(V, T, nullptr), T);
      return;
    }
    bool IsMove = isXValue(E) && !typeOf(E).isConst();
    emitCopyOrMove(Dest, emitLValue(E), typeOf(E), IsMove);
    return;
  }
  if (operatorOf(E)) { // "a + b" builds its result straight in Dest
    emitOverloadedOperator(E, Dest);
    return;
  }

  switch (E->getKind()) {
  case Expr::K_Paren:
    emitAggregate(cast<ParenExpr>(E)->getInner(), Dest);
    return;
  case Expr::K_PackIndex:
    emitAggregate(cast<PackIndexExpr>(E)->getPack(), Dest);
    return;
  case Expr::K_PackElement: {
    llvm::SaveAndRestore<const BodyInfo *> In(
        Info, cast<PackElementExpr>(E)->getInfo());
    emitAggregate(cast<PackElementExpr>(E)->getPattern(), Dest);
    return;
  }
  case Expr::K_Fold:
    emitAggregate(foldOf(E), Dest);
    return;
  case Expr::K_InitList:
    emitInitList(cast<InitListExpr>(E), Dest);
    return;
  case Expr::K_Lambda:
    emitLambda(cast<LambdaExpr>(E), Dest);
    return;
  case Expr::K_StringLiteral: {
    // "text", a std::string_view: the address of the constant bytes and
    // their number (Sema::stringViewClass).
    QualType View = typeOf(E);
    llvm::ArrayRef<FieldDecl *> Fields = View->getRecordDecl()->getFields();
    llvm::StringRef Bytes = bytesOf(cast<StringLiteral>(E));
    B.store(B.string(Bytes), B.field(Dest, View, 0), Fields[0]->getType());
    B.store(B.constInt(Fields[1]->getType(), Bytes.size()),
            B.field(Dest, View, 1), Fields[1]->getType());
    return;
  }
  case Expr::K_Call:
    emitCall(cast<CallExpr>(E), Dest);
    return;
  case Expr::K_Cast: // to the operand's own type, or "S(x)" (operandOf)
    emitAggregate(Info->operandOf(cast<CastExpr>(E)), Dest);
    return;
  case Expr::K_BuiltinCall: // std::bit_cast<Class>(x)
    emitBitCast(cast<BuiltinCallExpr>(E), Dest);
    return;
  case Expr::K_Move: // std::move of a temporary: nothing to move from
    emitAggregate(cast<MoveExpr>(E)->getOperand(), Dest);
    return;
  case Expr::K_Member: // f().m, a member of a temporary
    B.copy(Dest, emitMemberAddress(cast<MemberExpr>(E)), typeOf(E));
    return;
  case Expr::K_Conditional: {
    // Only the chosen branch is evaluated, straight into Dest.
    const auto *C = cast<ConditionalExpr>(E);
    Block Then = B.createBlock("cond.then");
    Block Else = B.createBlock("cond.else");
    Block End = B.createBlock("cond.end");
    B.branch(emitRValue(C->getCond()), Then, Else);
    ++ConditionalDepth;
    B.setInsertPoint(Then);
    emitAggregate(C->getThen(), Dest);
    B.jump(End);
    B.setInsertPoint(Else);
    emitAggregate(C->getElse(), Dest);
    B.jump(End);
    --ConditionalDepth;
    B.setInsertPoint(End);
    return;
  }
  default:
    llvm_unreachable("not an expression of class type");
  }
}

// The memory functions (spec §11).
Value Lowerer::Impl::emitBuiltinCall(const BuiltinCallExpr *E) {
  BuiltinCallInfo Builtin = Info->builtinOf(E);
  QualType T = Builtin.ObjectTy;

  switch (E->getFn()) {
  case BuiltinFn::Allocate:
    return B.allocate(emitRValue(argsOf(E)[0]), T);
  case BuiltinFn::Deallocate: {
    Value Ptr = emitRValue(argsOf(E)[0]);
    Value Count = emitRValue(argsOf(E)[1]);
    B.deallocate(Ptr, Count);
    return {};
  }
  case BuiltinFn::ConstructAt: {
    Value Ptr = emitRValue(argsOf(E)[0]);
    B.begin(Ptr, T);
    emitInit(Builtin.Init, Ptr, T);
    return Ptr;
  }
  case BuiltinFn::DestroyAt: {
    emitDestroyAt(emitRValue(argsOf(E)[0]), T);
    return {};
  }
  case BuiltinFn::IsWithinLifetime:
    return B.isWithinLifetime(emitRValue(argsOf(E)[0]), Bool);
  case BuiltinFn::SourceLocation:
    return emitSourceLocation(E->getLoc(), typeOf(E)->getPointee());
  case BuiltinFn::BitCast: {
    QualType To = typeOf(E);
    Value Dest = tempSlot(To, "bit_cast");
    emitBitCast(E, Dest);
    pushTemporary(Dest, To);
    return B.load(Dest, To);
  }
  case BuiltinFn::PopCount:
    return B.countBits(Op::PopCount, emitRValue(argsOf(E)[0]), T, typeOf(E));
  case BuiltinFn::CountLeadingZeros:
    return B.countBits(Op::CountLeadingZeros, emitRValue(argsOf(E)[0]), T,
                       typeOf(E));
  case BuiltinFn::CountTrailingZeros:
    return B.countBits(Op::CountTrailingZeros, emitRValue(argsOf(E)[0]), T,
                       typeOf(E));
  case BuiltinFn::ByteSwap:
    return B.unary(Op::ByteSwap, emitRValue(argsOf(E)[0]), T);
  case BuiltinFn::MulHigh: {
    Value L = emitRValue(argsOf(E)[0]);
    return B.binary(Op::MulHigh, L, emitRValue(argsOf(E)[1]), T);
  }
  }
  llvm_unreachable("unknown builtin");
}

void Lowerer::Impl::emitDestroyAt(Value Ptr, QualType T) {
  // The object may be of a class derived from T: its destructor is the
  // one in the table.
  if (T->isRecord() && T->getRecordDecl()->isPolymorphic())
    emitCallTo(T->getRecordDecl()->getDestructor(), {Ptr}, /*Virtual=*/true);
  else if (needsDestruction(T))
    emitDestroy(Ptr, T);
  B.finish(Ptr, T);
}

void Lowerer::Impl::emitBitCast(const BuiltinCallExpr *E, Value Dest) {
  // The bytes are read from an object: the one the argument names, or a
  // temporary that holds its value, as for a "const From&" bound to it.
  QualType From = Info->builtinOf(E).ObjectTy;
  Value Src = emitReferenceBinding(argsOf(E)[0]);
  B.bitCast(Dest, typeOf(E), Src, From);
}

Value Lowerer::Impl::emitZeroValue(QualType T) {
  if (T->isPointer() || T->isNullPtr())
    return B.constNull();
  if (T->isFloating())
    return B.constFloat(T, "0");
  return B.constInt(T, 0);
}

Value Lowerer::Impl::emitRValue(const Expr *E) {
  AtLoc Here(B, E->getLoc());
  llvm::SaveAndRestore<const Expr *> InExpr(CurExpr, E);
  if (const UserConversion *C = Info->userConversionOf(E)) {
    // Through a consteval function: its value, converted already.
    if (const ConstValue *V = Info->convertedImmediateOf(E))
      return C->LValue ? B.load(emitConstAddress(V, C->Ty), C->Ty)
                       : emitConstScalar(V, C->Converted ? C->Converted
                                                         : C->Ty,
                                         nullptr);
    Value V = emitUserConversion(E, *C);
    if (C->Fn->getReturnType()->isReference())
      V = B.load(V, C->Ty);
    return C->Converted ? emitConversion(V, C->Ty, C->Converted) : V;
  }
  // A conversion nobody wrote: the value of E itself, then converted.
  const ExprInfo &I = Info->get(E);
  Value V = emitOwnRValue(E);
  return I.Converted ? emitConversion(V, I.Ty, I.Converted) : V;
}

Value Lowerer::Impl::emitOwnRValue(const Expr *E) {
  const ExprInfo &Own = Info->get(E);
  QualType T = Own.Ty;
  bool OwnGLValue = Own.LValue || Own.XValue;
  assert(!isAggregate(T) && "class values are built with emitAggregate");

  // A call of a consteval function: what it was computed to.
  if (const ConstValue *V = Info->immediateOf(E))
    return OwnGLValue ? B.load(emitConstAddress(V, T), T)
                      : emitConstScalar(V, T.withoutConst(), nullptr);

  if (operatorOf(E)) {
    Value V = emitOverloadedOperator(E);
    // An operator function returning T& yields an address.
    return OwnGLValue ? B.load(V, T) : V;
  }

  switch (E->getKind()) {
  case Expr::K_IntegerLiteral:
    return B.constInt(T, valueOf(cast<IntegerLiteral>(E)));

  case Expr::K_FloatLiteral: {
    // The digits are kept as written, so that 0.1f is rounded once, to
    // float, rather than through double.
    return B.constFloat(T, cast<FloatLiteral>(E)->getDigits());
  }

  case Expr::K_BoolLiteral:
    return B.constInt(Bool, cast<BoolLiteral>(E)->getValue());

  case Expr::K_CharLiteral:
    return B.constInt(T, valueOf(cast<CharLiteral>(E)));

  case Expr::K_StringLiteral:
    // The address of the constant bytes is the value of the literal.
    return B.string(bytesOf(cast<StringLiteral>(E)));

  case Expr::K_NullptrLiteral:
    return B.constNull();

  case Expr::K_DeclRef:
    // A template parameter that is a value.
    if (const auto *C =
            dyn_cast<ConstantDecl>(declOf(cast<DeclRefExpr>(E))))
      return B.constInt(T, C->getValue());
    // A name of an enum, after "using enum".
    if (const auto *N =
            dyn_cast<EnumeratorDecl>(declOf(cast<DeclRefExpr>(E))))
      return B.constInt(T, N->getValue());
    // "Hashable<T>": whether it holds was found out when it was checked.
    if (isa<ConceptDecl>(declOf(cast<DeclRefExpr>(E))))
      return B.constInt(T, Info->isSatisfied(E));
    // A function named as a value: a pointer to it.
    if (const auto *F = dyn_cast<FunctionDecl>(declOf(cast<DeclRefExpr>(E))))
      return B.function(F);
    return B.load(emitLValue(E), T);

  case Expr::K_Subscript:
    return B.load(emitLValue(E), T);

  case Expr::K_Member:
    // "o.f", a static member function: o only for what evaluating it does.
    if (const auto *F =
            dyn_cast<FunctionDecl>(Info->memberOf(cast<MemberExpr>(E)))) {
      const auto *M = cast<MemberExpr>(E);
      if (M->isArrow())
        emitArrow(M);
      else
        emitObjectAddress(M->getBase());
      return B.function(F);
    }
    return B.load(emitMemberAddress(cast<MemberExpr>(E)), T);

  case Expr::K_InitList: {
    // A scalar: int32_t{} is zero, int32_t{x} is x.
    const auto *L = cast<InitListExpr>(E);
    if (T->isVoid()) // "void()"
      return {};
    if (argsOf(L).empty())
      return emitZeroValue(T);
    return emitRValue(argsOf(L)[0]);
  }

  case Expr::K_Paren:
    return emitRValue(cast<ParenExpr>(E)->getInner());
  case Expr::K_PackIndex:
    return emitRValue(cast<PackIndexExpr>(E)->getPack());

  case Expr::K_PackElement: {
    llvm::SaveAndRestore<const BodyInfo *> In(
        Info, cast<PackElementExpr>(E)->getInfo());
    return emitRValue(cast<PackElementExpr>(E)->getPattern());
  }
  case Expr::K_SizeofPack:
    return B.constInt(T, Own.Value);
  case Expr::K_Fold: {
    if (cast<FoldExpr>(E)->getOp())
      return emitRValue(foldOf(E));
    // "(f(args), ...)": one after the other, the values thrown away.
    for (const Expr *Element : Info->expansionOf(E)) {
      if (isAggregate(typeOf(Element)))
        emitObjectAddress(Element);
      else
        emitRValue(Element);
    }
    return Value();
  }
  case Expr::K_PackExpansion:
    llvm_unreachable("an expansion is replaced by its elements");
  case Expr::K_Designated:
    llvm_unreachable("argsOf has the value in the place of its member");
  case Expr::K_Lambda:
    llvm_unreachable("a lambda is an object of class type (emitAggregate)");

  case Expr::K_Try:
    return B.load(emitLValue(E), T);
  case Expr::K_Unary:
    return emitUnary(cast<UnaryExpr>(E));
  case Expr::K_Binary:
    return emitBinary(cast<BinaryExpr>(E));
  case Expr::K_Conditional:
    return emitConditional(cast<ConditionalExpr>(E));
  case Expr::K_Call: {
    Value V = emitCall(cast<CallExpr>(E));
    // A call returning T& yields an address; the value is behind it.
    return OwnGLValue ? B.load(V, T) : V;
  }

  case Expr::K_Move:
    return emitRValue(cast<MoveExpr>(E)->getOperand());

  case Expr::K_BuiltinCall:
    return emitBuiltinCall(cast<BuiltinCallExpr>(E));

  case Expr::K_TypeTrait:
    return B.constInt(T, Info->valueOf(cast<TypeTraitExpr>(E)));

  case Expr::K_Requires:
    // Nothing between its braces is ever run.
    return B.constInt(T, Info->isSatisfied(E));

  case Expr::K_Enumerator: {
    const Decl *D = Info->get(E).Target;
    // "Shape::N" and "Shape::make": static members. "Base::m" in a member
    // function: this->Base::m.
    if (isa<VarDecl>(D) || isa<FieldDecl>(D))
      return B.load(emitLValue(E), T);
    if (const auto *F = dyn_cast<FunctionDecl>(D))
      return B.function(F);
    return B.constInt(T, cast<EnumeratorDecl>(D)->getValue());
  }

  case Expr::K_This:
    return emitImplicitObject();

  case Expr::K_ObjectArg:
    llvm_unreachable("an object of class type (emitAggregate)");

  case Expr::K_Cast: {
    const Expr *Operand = Info->operandOf(cast<CastExpr>(E));
    if (OwnGLValue) // a cast to a reference
      return B.load(emitLValue(E), T);
    // "void(f())": for what evaluating it does.
    if (T->isVoid()) {
      if (isAggregate(typeOf(Operand)))
        emitObjectAddress(Operand);
      else
        emitRValue(Operand);
      return {};
    }
    if (cast<CastExpr>(E)->getCastKind() == CastKind::Dynamic) {
      return emitCompleteObject(emitRValue(Operand),
                                typeOf(Operand)->getPointee().withoutConst());
    }
    // Between pointer types: marked, for a computation while compiling.
    if (cast<CastExpr>(E)->getCastKind() == CastKind::Reinterpret &&
        typeOf(Operand)->isPointer() && T->isPointer())
      return B.reinterpret(emitRValue(Operand));
    QualType From = typeOf(Operand);
    if (cast<CastExpr>(E)->getCastKind() == CastKind::Static &&
        From->isPointer() && T->isPointer())
      return emitStaticPointerCast(emitRValue(Operand), From, T);
    return emitConversion(emitRValue(Operand), From, T);
  }
  }
  llvm_unreachable("unknown expression kind");
}

/// dynamic_cast<void*>(P): the object of the class T at P is a part of.
Value Lowerer::Impl::emitCompleteObject(Value P, QualType T) {
  // Null stays null; there is no table to read then.
  Block NotNull = B.createBlock("cast.notnull");
  Block Done = B.createBlock("cast.end");
  Block Before = B.getInsertBlock();
  B.branch(B.binary(Op::Eq, P, B.constNull(), QualType()), Done, NotNull);
  B.setInsertPoint(NotNull);
  Value Whole = B.completeObject(P, T);
  B.jump(Done);
  B.setInsertPoint(Done);
  return B.phi({}, {{P, Before}, {Whole, NotNull}});
}

Value Lowerer::Impl::emitStaticPointerCast(Value P, QualType From, QualType T) {
  QualType A = From->getPointee().withoutConst();
  QualType Z = T->getPointee().withoutConst();
  // Of a pointer to an object outside its lifetime to another class, this
  // is undefined (C++ [basic.life]/6.4); an implicit conversion to a base
  // that is not virtual is not.
  if (A->isRecord() && Z->isRecord() && A->getRecordDecl() != Z->getRecordDecl())
    B.alive(P, A);
  // From void*, to an object that has ended.
  else if (A->isVoid() && !Z->isVoid() && !Z->isFunction())
    B.alive(P, Z, /*OrNotMade=*/true);
  return emitConversion(P, From, T);
}

Value Lowerer::Impl::emitUnary(const UnaryExpr *E) {
  QualType T = Info->get(E).Ty;
  switch (E->getOp()) {
  case UnaryOp::Plus:
    return emitRValue(E->getOperand());
  case UnaryOp::Minus:
    return B.unary(Op::Neg, emitRValue(E->getOperand()), T);
  case UnaryOp::LogicalNot:
  case UnaryOp::BitNot:
    return B.unary(Op::Not, emitRValue(E->getOperand()), T);
  case UnaryOp::Deref:
    // "*fp" is the function, and its value is the pointer again.
    if (typeOf(E->getOperand())->isFunctionPointer())
      return emitRValue(E->getOperand());
    return B.load(emitRValue(E->getOperand()), T);
  case UnaryOp::AddrOf:
    // "&f" and "&*fp": the pointer.
    if (Info->designatesFunction(E->getOperand()))
      return emitRValue(E->getOperand());
    return emitLValue(E->getOperand());
  case UnaryOp::PreInc:
  case UnaryOp::PreDec:
  case UnaryOp::PostInc:
  case UnaryOp::PostDec:
    return emitIncDec(E, /*WantAddress=*/false);
  }
  llvm_unreachable("unknown unary operator");
}

Value Lowerer::Impl::emitIncDec(const UnaryExpr *E, bool WantAddress) {
  QualType T = typeOf(E->getOperand());
  bool IsInc = E->getOp() == UnaryOp::PreInc || E->getOp() == UnaryOp::PostInc;

  Value Addr = emitLValue(E->getOperand());
  Value Old = B.load(Addr, T);
  Value New;
  if (T->isPointer()) {
    New = emitPointerOffset(Old, T, B.constInt(Int64, 1),
                            /*IndexTy=*/QualType(), /*Negate=*/!IsInc);
  } else {
    Value One = T->isFloating() ? B.constFloat(T, "1") : B.constInt(T, 1);
    New = B.binary(IsInc ? Op::Add : Op::Sub, Old, One, T);
  }
  B.store(New, Addr, T);

  if (WantAddress)
    return Addr;
  return isPostfix(E->getOp()) ? Old : New;
}

Value Lowerer::Impl::emitBinary(const BinaryExpr *E) {
  BinaryOp Op = E->getOp();
  if (isAssignment(Op))
    return emitAssignment(E, /*WantAddress=*/false);
  if (Op == BinaryOp::LogicalAnd || Op == BinaryOp::LogicalOr)
    return emitLogical(E);

  // Left operand first, always (spec §7.1).
  Value L = emitRValue(E->getLHS());
  Value R = emitRValue(E->getRHS());
  return emitBinaryOp(Op, L, R, typeOf(E->getLHS()), typeOf(E->getRHS()));
}

Value Lowerer::Impl::emitAssignment(const BinaryExpr *E, bool WantAddress) {
  QualType T = typeOf(E->getLHS());

  // The right operand is evaluated before the left one, as in C++17
  // ([expr.ass]/1, spec §7.1): "a[f()] = g()" calls g first, and
  // "m[k] = m.size()" takes the size before m[k] inserts. Every other
  // operator goes left to right.
  bool Plain = E->getOp() == BinaryOp::Assign;
  if (isAggregate(T)) {
    // The right side is completed before the left side is overwritten, so
    // "p = Point{p.y, p.x}" reads the old members.
    Value Src = emitObjectAddress(E->getRHS());
    // "make() = s": the temporary is made and then assigned to.
    Value Addr = !isGLValue(E->getLHS()) ? emitObjectAddress(E->getLHS())
                 : Plain                 ? emitAssignedAddress(E->getLHS())
                                         : emitLValue(E->getLHS());
    emitActivations();
    B.copy(Addr, Src, T);
    return Addr;
  }
  Value R = emitRValue(E->getRHS());
  Value Addr = Plain ? emitAssignedAddress(E->getLHS()) : emitLValue(E->getLHS());
  Value V;
  if (Plain) {
    V = R;
    emitActivations();
  } else {
    // "x += f()": the old value is read after f, which may change x.
    Value Old = B.load(Addr, T);
    V = emitBinaryOp(getUnderlyingOp(E->getOp()), Old, R, T,
                     typeOf(E->getRHS()));
  }
  B.store(V, Addr, T);
  return WantAddress ? Addr : V;
}

// a && b: b is evaluated only if a is true. The result is a phi: false when
// arriving straight from a, the value of b when arriving from b's block.
Value Lowerer::Impl::emitLogical(const BinaryExpr *E) {
  bool IsAnd = E->getOp() == BinaryOp::LogicalAnd;
  Block RHSBlock = B.createBlock(IsAnd ? "and.rhs" : "or.rhs");
  Block End = B.createBlock(IsAnd ? "and.end" : "or.end");

  Value L = emitRValue(E->getLHS());
  Value Short = B.constInt(Bool, !IsAnd);
  Block LHSEnd = B.getInsertBlock();
  if (IsAnd)
    B.branch(L, RHSBlock, End);
  else
    B.branch(L, End, RHSBlock);

  B.setInsertPoint(RHSBlock);
  ++ConditionalDepth;
  Value R = emitRValue(E->getRHS());
  --ConditionalDepth;
  // Evaluating b may itself have created blocks; the edge into End comes
  // from wherever that evaluation finished.
  Block RHSEnd = B.getInsertBlock();
  B.jump(End);

  B.setInsertPoint(End);
  return B.phi(Bool, {{Short, LHSEnd}, {R, RHSEnd}});
}

Value Lowerer::Impl::emitConditional(const ConditionalExpr *E) {
  Block Then = B.createBlock("cond.then");
  Block Else = B.createBlock("cond.else");
  Block End = B.createBlock("cond.end");

  B.branch(emitRValue(E->getCond()), Then, Else);
  ++ConditionalDepth;

  B.setInsertPoint(Then);
  Value ThenValue = emitRValue(E->getThen());
  Block ThenEnd = B.getInsertBlock();
  B.jump(End);

  B.setInsertPoint(Else);
  Value ElseValue = emitRValue(E->getElse());
  Block ElseEnd = B.getInsertBlock();
  B.jump(End);
  --ConditionalDepth;

  B.setInsertPoint(End);
  if (Info->get(E).Ty->isVoid()) // "c ? f() : g()", two calls
    return {};
  // A pointer, a null pointer and a reference are all addresses.
  QualType T = Info->get(E).Ty;
  if (T->isPointer() || T->isNullPtr())
    T = QualType();
  return B.phi(T, {{ThenValue, ThenEnd}, {ElseValue, ElseEnd}});
}

//===----------------------------------------------------------------------===//
// std::source_location
//===----------------------------------------------------------------------===//

std::string Lowerer::Impl::sourceFunctionName(const FunctionDecl *F,
                                              const RecordDecl *Implicit) const {
  if (Implicit)
    return Implicit->getQualifiedName() + "::" + Implicit->getName().str();
  if (!F)
    return "";
  std::string Name;
  if (const RecordDecl *R = F->getParent()) {
    // A lambda is named after where it is written.
    if (const ClosureInfo *C = R->getClosure()) {
      std::string Outer =
          C->Enclosing  ? sourceFunctionName(C->Enclosing, nullptr)
          : C->Variable ? C->Variable->getName().str()
                        : std::string();
      return Outer.empty() ? "(lambda)" : Outer + "::(lambda)";
    }
    Name = R->getQualifiedName() + "::" + (F->isDestructor() ? "~" : "") +
           F->getName().str();
  } else {
    Name = F->getName().str();
    if (const ModuleDecl *M = F->getModule(); M && !M->isRoot())
      Name = (M->getNamespace() + "::" + Name).str();
  }
  if (F->getTemplate()) {
    Name += '<';
    for (size_t I = 0; I != F->getTemplateArgs().size(); ++I)
      Name += (I ? ", " : "") + toString(F->getTemplateArgs()[I]);
    Name += '>';
  }
  return Name;
}

Value Lowerer::Impl::emitSourceLocation(llvm::SMLoc At, QualType PlaceTy) {
  // Inside default code: where it is used.
  bool AtUse = CurSite.Loc.isValid();
  llvm::SMLoc Loc = AtUse ? CurSite.Loc : At;
  std::string Function =
      AtUse ? sourceFunctionName(CurSite.Fn, CurSite.Implicit)
            : sourceFunctionName(CurDecl, nullptr);
  unsigned Buffer = SM.FindBufferContainingLoc(Loc);
  auto [Line, Column] = SM.getLineAndColumn(Loc, Buffer);
  llvm::StringRef File = SM.getMemoryBuffer(Buffer)->getBufferIdentifier();
  // The place, a constant object without a name (ConstValue::Object).
  auto Make = [&](ConstValue::Kind K) {
    auto *C = Ctx.create<ConstValue>();
    C->TheKind = K;
    return C;
  };
  auto Text = [&](llvm::StringRef S) {
    ConstValue *C = Make(ConstValue::String);
    C->Digits = Ctx.copyString(S);
    return C;
  };
  auto Number = [&](uint64_t N) {
    ConstValue *C = Make(ConstValue::Int);
    C->Int64 = N;
    return C;
  };
  ConstValue *Place = Make(ConstValue::Aggregate);
  const ConstValue *Members[] = {Text(File), Text(Function), Number(Line),
                                 Number(Column)};
  Place->Members = Ctx.copyArray(llvm::ArrayRef<const ConstValue *>(Members));
  QualType T = PlaceTy.withoutConst();
  return B.constObject({nullptr, CurDecl, T, T, Place, {}});
}

//===----------------------------------------------------------------------===//
// Calls
//===----------------------------------------------------------------------===//

Value Lowerer::Impl::emitCallTo(const FunctionDecl *F, llvm::ArrayRef<Value> Args,
                                bool Virtual, Value VTT) {
  // The arguments a call left out are the default arguments, evaluated
  // here, after the others, in the caller, as part of its full
  // expression. Every way of calling a function comes through here: a
  // constructor run for "T x;" passes no arguments at all.
  llvm::SMLoc Site = std::exchange(CallSiteLoc, llvm::SMLoc());
  size_t Lead = kir::Convention::of(F).firstParam();
  llvm::SmallVector<Value, 8> Full;
  if (Args.size() < Lead + F->getParams().size()) {
    Full.assign(Args.begin(), Args.end());
    // A use of the default arguments: at this call, unless it is part of
    // the use of other default code.
    SiteScope Use(*this, Site.isValid() ? Site : B.getLoc());
    // A call of an immediate function, with its default arguments, is
    // computed while compiling (Sema::checkImmediateCall); it is lowered
    // only in a program with errors that leave it.
    llvm::SaveAndRestore<unsigned> Immediate(
        CompileTimeBranch,
        CompileTimeBranch +
            (F->isImmediate() || F->getCanonical()->isImmediate()));
    for (size_t I = Args.size() - Lead; I != F->getParams().size(); ++I) {
      const ParamDecl *P = F->getDefaultParam(I);
      assert(P->getDefaultArg() && P->getBodyInfo() &&
             "a call left out an argument that has no default");
      if (UseTyped) {
        llvm::SaveAndRestore<const hir::Body *> In(
            Code, usedDefaultCode(P, P->getBodyInfo()->Typed.get()));
        Full.push_back(argument(Code->defaultOf(P)));
        continue;
      }
      const BodyInfo *Outer = Info;
      Info = usedDefault(P, P->getBodyInfo());
      Expr *Default = P->getDefaultArg();
      emitCallArgs({F->getParams()[I]->getType()}, {Default}, Full);
      Info = Outer;
    }
    Args = Full;
  }
  QualType Result = callValueType(F->getReturnType());
  // The constructor or destructor of a base with virtual bases: its
  // version for a base, with its part of the VTT after 'this'.
  if (VTT) {
    assert((F->isConstructor() || F->isDestructor()) &&
           F->getParent()->hasVirtualBases() && !Args.empty() &&
           "a VTT for a function that takes none");
    llvm::SmallVector<Value, 8> WithVTT(Args.begin(), Args.end());
    WithVTT.insert(WithVTT.begin() + kir::Convention::of(F, true).vttIndex(),
                   VTT);
    return B.call(F, WithVTT, Result, kir::CallBaseVariant);
  }
  return B.call(F, Args, Result,
                Virtual && F->isVirtual() ? kir::CallVirtual : kir::CallDirect);
}

Value Lowerer::Impl::emitCall(const CallExpr *E, Value Dest) {
  AtLoc Here(B, E->getLoc());
  const Expr *CalleeExpr = E->getCallee();
  while (const auto *P = dyn_cast<ParenExpr>(CalleeExpr))
    CalleeExpr = P->getInner();
  const FunctionDecl *Decl = calleeOf(E);
  if (!Decl)
    return emitIndirectCall(E, Dest);

  llvm::SmallVector<Value, 8> Args;
  bool ResultIsTemporary = false;
  if (returnsIndirectly(Decl)) {
    // The result needs storage even if the caller ignores it.
    if (!Dest) {
      Dest = tempSlot(Decl->getReturnType(), "tmp");
      ResultIsTemporary = true;
    }
    Args.push_back(Dest);
  }
  // "o(a)" calls the operator() of o; "o.operator()(a)" and
  // "S::operator()(a)" name it, as any member function is named.
  llvm::StringRef CalleeName =
      isa<MemberExpr>(CalleeExpr)       ? cast<MemberExpr>(CalleeExpr)->getName()
      : isa<EnumeratorExpr>(CalleeExpr) ? cast<EnumeratorExpr>(CalleeExpr)->getName()
      : isa<DeclRefExpr>(CalleeExpr)    ? cast<DeclRefExpr>(CalleeExpr)->getName()
                                        : llvm::StringRef();
  bool CallsObject =
      Decl->getOperatorSpelling() == "()" && CalleeName != "operator()";
  // A static member function does not get the object, but it is still
  // evaluated, for what that does.
  if (Decl->isExplicitObject()) {
    // The object is the first of the arguments (Sema::checkCall).
  } else if (CallsObject) {
    // "o(a)": the callee is the object, whatever expression it is.
    if (Decl->isMethod())
      Args.push_back(emitThisFor(emitObjectAddress(CalleeExpr),
                                 typeOf(CalleeExpr)->getRecordDecl(), Decl));
    else
      emitObjectAddress(CalleeExpr);
  } else if (Decl->isMethod()) {
    // The object comes first and is evaluated first: o.f(a) is f(&o, a).
    if (const auto *Member = dyn_cast<MemberExpr>(CalleeExpr)) {
      const Expr *Base = Member->getBase();
      QualType ObjectTy = Member->isArrow() ? arrowType(Member)->getPointee()
                                            : typeOf(Base);
      Value Object = Member->isArrow() ? emitArrow(Member)
                                       : emitObjectAddress(Base);
      Args.push_back(emitThisFor(Object, ObjectTy->getRecordDecl(), Decl,
                                 Info->get(Member).NamingClass));
    } else {
      // f(a) inside a member function
      Args.push_back(
          emitThisFor(emitImplicitObject(), implicitObjectClass(), Decl));
    }
  } else if (const auto *Member = dyn_cast<MemberExpr>(CalleeExpr)) {
    // "o.make(a)" of a static member function: o is evaluated, for what
    // that does, and not passed (C++ [expr.ref]).
    if (Member->isArrow())
      emitArrow(Member);
    else
      emitObjectAddress(Member->getBase());
  }
  emitCallArgs(Decl, argsOf(E), Args);

  // "o.f()", "p->f()", "f()" on this: the function of the class the
  // object really is. "Shape::f()" names the function itself.
  bool Virtual = (isa<MemberExpr>(CalleeExpr) &&
                  cast<MemberExpr>(CalleeExpr)->getQualifier().empty()) ||
                 CallsObject ||
                 (isa<DeclRefExpr>(CalleeExpr) &&
                  cast<DeclRefExpr>(CalleeExpr)->getQualifier().empty());
  // Where the call is for the default arguments it uses (Sema::checkCall).
  QualType CalleeTy = typeOf(CalleeExpr);
  CallSiteLoc = E->getSiteLoc(Decl->getOperatorSpelling() == "()" &&
                              CalleeTy && CalleeTy->isRecord());
  Value Call = emitCallTo(Decl, Args, Virtual);
  if (ResultIsTemporary)
    pushTemporary(Dest, Decl->getReturnType());
  return Call;
}

Value Lowerer::Impl::emitIndirectCall(const CallExpr *E, Value Dest) {
  // The callee is evaluated first, then the arguments, as for "o(a)".
  // Sema checked the callee without its parentheses.
  const Expr *CalleeExpr = E->getCallee();
  while (const auto *P = dyn_cast<ParenExpr>(CalleeExpr))
    CalleeExpr = P->getInner();
  QualType Callee = typeOf(CalleeExpr);
  const auto *Fn = cast<FunctionType>(Callee->getPointee().getType());
  Value Target = emitRValue(CalleeExpr);
  llvm::SmallVector<Value, 8> Args;
  QualType Ret = Fn->getReturnType();
  bool ResultIsTemporary = false;
  if (kir::Convention::of(Fn).ResultAddr) {
    if (!Dest) {
      Dest = tempSlot(Ret, "tmp");
      ResultIsTemporary = true;
    }
    Args.push_back(Dest);
  }
  emitCallArgs(Fn->getParams(), argsOf(E), Args);
  Value Call = B.callIndirect(Target, QualType(Fn), Args, callValueType(Ret));
  if (ResultIsTemporary)
    pushTemporary(Dest, Ret);
  return Call;
}

void Lowerer::Impl::emitCallArgs(const FunctionDecl *F,
                                 llvm::ArrayRef<Expr *> Args,
                                 llvm::SmallVectorImpl<Value> &Out) {
  llvm::SmallVector<QualType, 8> Params;
  for (const ParamDecl *P : F->getParams())
    Params.push_back(P->getType());
  emitCallArgs(Params, Args, Out);
}

void Lowerer::Impl::emitCallArgs(llvm::ArrayRef<QualType> Params,
                                 llvm::ArrayRef<Expr *> Args,
                                 llvm::SmallVectorImpl<Value> &Out) {
  for (size_t I = 0; I != Args.size(); ++I) { // left to right
    const Expr *Arg = Args[I];
    if (I < Params.size() && Params[I]->isReference()) {
      Out.push_back(emitReferenceBinding(Arg));
    } else if (isAggregate(typeOf(Arg))) {
      // Pass by value: the callee gets its own object, built in a slot of
      // this frame. It is a temporary of the caller, which destroys it at
      // the end of the full expression; the callee never does.
      Value Copy = tempSlot(typeOf(Arg), "arg");
      emitAggregate(Arg, Copy);
      pushTemporary(Copy, typeOf(Arg));
      Out.push_back(Copy);
    } else {
      Out.push_back(emitRValue(Arg));
    }
  }
}

Value Lowerer::Impl::emitOverloadedOperator(const Expr *E, Value Dest) {
  const FunctionDecl *Decl = operatorOf(E);
  llvm::SmallVector<Expr *, 2> Operands;
  bool IsPostfix = false, Negate = false;
  BinaryOp Relation = BinaryOp::Spaceship; // "a < b": what to ask of a <=> b
  if (const auto *U = dyn_cast<UnaryExpr>(E)) {
    Operands = {U->getOperand()};
    IsPostfix = isPostfix(U->getOp());
  } else if (const auto *Bin = dyn_cast<BinaryExpr>(E)) {
    Operands = {Bin->getLHS(), Bin->getRHS()};
    Negate = Bin->getOp() == BinaryOp::NotEqual; // !(a == b)
    if (Bin->getOp() > BinaryOp::Spaceship &&
        Bin->getOp() <= BinaryOp::GreaterEqual)
      Relation = Bin->getOp();
  } else {
    const auto *Sub = cast<SubscriptExpr>(E);
    Operands = {Sub->getBase()};
    Operands.append(argsOf(Sub).begin(), argsOf(Sub).end());
  }

  // The assignment operators the compiler provides are not functions:
  // they are expanded here, member by member.
  if (Decl->isDefaulted()) {
    const RecordDecl *R = Decl->getParent();
    // The right operand first, as for "=" (emitAssignment). A trivial
    // assignment makes a union member active as "=" does.
    Value Source = emitReferenceBinding(Operands[1]);
    // "make() = s": the temporary is made and then assigned to.
    Value Addr = !isGLValue(Operands[0])     ? emitObjectAddress(Operands[0])
                 : hasTrivialAssignment(R) ? emitAssignedAddress(Operands[0])
                                           : emitLValue(Operands[0]);
    emitActivations();
    emitAssign(Addr, Source, R->getType(), Decl == R->getMoveAssignment());
    return Addr;
  }

  llvm::SmallVector<Value, 4> Args;
  bool ResultIsTemporary = false;
  if (returnsIndirectly(Decl)) {
    if (!Dest) {
      Dest = tempSlot(Decl->getReturnType(), "tmp");
      ResultIsTemporary = true;
    }
    Args.push_back(Dest);
  }
  // A member function is called on the first operand. The operands are
  // evaluated left to right, but for an assignment operator ("=", "+=")
  // the right one first, as for the built-in ones ([over.match.oper]/2).
  bool RightFirst = isa<BinaryExpr>(E) &&
                    isAssignment(cast<BinaryExpr>(E)->getOp());
  llvm::ArrayRef<Expr *> Rest = Operands;
  if (RightFirst) {
    llvm::SmallVector<QualType, 2> Params;
    for (const ParamDecl *P : Decl->getParams())
      Params.push_back(P->getType());
    llvm::ArrayRef<QualType> RightParam =
        llvm::ArrayRef<QualType>(Params).take_back(1);
    llvm::SmallVector<Value, 1> Right;
    emitCallArgs(RightParam, {Operands[1]}, Right);
    if (Decl->isMethod())
      Args.push_back(emitThisFor(emitObjectAddress(Operands[0]),
                                 typeOf(Operands[0])->getRecordDecl(), Decl));
    else
      emitCallArgs(llvm::ArrayRef<QualType>(Params).take_front(1),
                   {Operands[0]}, Args);
    Args.append(Right.begin(), Right.end());
  } else {
    if (Decl->isMethod()) {
      Args.push_back(emitThisFor(emitObjectAddress(Operands[0]),
                                 typeOf(Operands[0])->getRecordDecl(), Decl));
      Rest = Rest.drop_front();
    } else if (Decl->isStatic()) {
      // "static operator[]": the object is only evaluated.
      emitObjectAddress(Operands[0]);
      Rest = Rest.drop_front();
    }
    emitCallArgs(Decl, Rest, Args);
  }
  if (IsPostfix) // the parameter that only marks "a++"
    Args.push_back(B.constInt(Int32, 0));

  // A virtual operator function is chosen by the class of the object.
  // "o[i]" is at its '[' for the default arguments (Sema::checkSubscript).
  if (const auto *Sub = dyn_cast<SubscriptExpr>(E))
    CallSiteLoc = Sub->getLBracketLoc();
  Value Call = emitCallTo(Decl, Args, /*Virtual=*/Decl->isMethod());
  if (ResultIsTemporary)
    pushTemporary(Dest, Decl->getReturnType());
  // The answer is -1, 0, 1 or, for "unordered", 2 (Sema::orderingType).
  QualType Int8 = Ctx.getBuiltinType(BuiltinTypeKind::Int8);
  switch (Relation) {
  case BinaryOp::Less:
    return B.binary(Op::Lt, Call, B.constInt(Int8, 0), Int8);
  case BinaryOp::LessEqual:
    return B.binary(Op::Le, Call, B.constInt(Int8, 0), Int8);
  case BinaryOp::Greater:
    return B.binary(Op::Eq, Call, B.constInt(Int8, 1), Int8);
  case BinaryOp::GreaterEqual: // 0 or 1
    return B.binary(Op::Eq,
                    B.binary(Op::Or, Call, B.constInt(Int8, 1), Int8),
                    B.constInt(Int8, 1), Int8);
  default:
    break;
  }
  return Negate ? B.unary(Op::Not, Call, Bool) : Call;
}

void Lowerer::Impl::emitConstructorCall(const FunctionDecl *Ctor, Value Dest,
                                        llvm::ArrayRef<Expr *> Args,
                                        Value VTT) {
  // A constructor is a member function called on storage that does not
  // hold an object yet.
  llvm::SmallVector<Value, 8> CallArgs;
  CallArgs.push_back(Dest);
  emitCallArgs(Ctor, Args, CallArgs);
  emitCallTo(Ctor, CallArgs, /*Virtual=*/false, VTT);
}

// Only a constructor can make a base with virtual bases, in its version
// for a base: an object of the class made some other way (a function that
// returns one, "c ? B{1} : B{2}") is a whole object, with the virtual bases
// in it. So such a value is made in a temporary and moved in, as gcc and
// clang do (CWG2403); C++17's "the value is built in place" cannot apply.
void Lowerer::Impl::emitBaseInit(const Expr *Init, Value Addr,
                                 const RecordDecl *R, Value VTT) {
  QualType T = R->getType();
  if (!Init) {
    emitConstructorCall(R->getDefaultConstructor(), Addr, {}, VTT);
    return;
  }
  AtLoc Here(B, Init->getLoc());
  const Expr *E = Init;
  while (const auto *P = dyn_cast<ParenExpr>(E))
    E = P->getInner();
  // "B(args)", "B{args}": the constructor, with the arguments as they are.
  // A copy or move constructor binds its reference to the object, or to
  // a temporary made from a value.
  if (const auto *L = dyn_cast<InitListExpr>(E);
      L && !Info->listInitOf(L) && !Info->userConversionOf(L)) {
    if (const FunctionDecl *Ctor = constructorOf(L)) {
      emitConstructorCall(Ctor, Addr, argsOf(L), VTT);
      return;
    }
  }
  QualType From = typeOf(E);
  const RecordDecl *FromClass = From->getRecordDecl();
  Value Src;
  bool IsMove = true;
  if (isGLValue(E) && !Info->userConversionOf(E)) {
    Src = emitLValue(E);
    IsMove = isXValue(E) && !From.isConst();
  } else {
    if (Info->userConversionOf(E)) {
      From = T;
      FromClass = R;
    }
    Src = tempSlot(From, "tmp");
    emitAggregate(E, Src);
    pushTemporary(Src, From);
  }
  if (FromClass != R)
    Src = emitBaseAddress(Src, FromClass, R);
  emitCopyOrMove(Addr, Src, T, IsMove, VTT);
}

//===----------------------------------------------------------------------===//
// Operators
//===----------------------------------------------------------------------===//

Value Lowerer::Impl::emitPointerOffset(Value Ptr, QualType PtrTy, Value Index,
                               QualType IndexTy, bool Negate) {
  // Bring the index to 64 bits, respecting its sign.
  if (IndexTy && IndexTy.getType() != Int64.getType())
    Index = B.convert(Index, IndexTy, Int64);
  if (Negate)
    Index = B.unary(Op::Neg, Index, Int64);
  return B.offset(Ptr, Index, PtrTy->getPointee());
}

Value Lowerer::Impl::emitBinaryOp(BinaryOp Operator, Value L, Value R, QualType LT,
                          QualType RT) {
  switch (Operator) {
  case BinaryOp::Add:
    if (LT->isPointer())
      return emitPointerOffset(L, LT, R, RT, /*Negate=*/false);
    if (RT->isPointer()) // n + p
      return emitPointerOffset(R, RT, L, LT, /*Negate=*/false);
    return B.binary(Op::Add, L, R, LT);

  case BinaryOp::Sub:
    if (LT->isPointer() && RT->isPointer())
      return B.ptrDiff(L, R, LT->getPointee()); // the distance in elements
    if (LT->isPointer())
      return emitPointerOffset(L, LT, R, RT, /*Negate=*/true);
    return B.binary(Op::Sub, L, R, LT);

  case BinaryOp::Mul:
    return B.binary(Op::Mul, L, R, LT);
  case BinaryOp::Div:
    return B.binary(Op::Div, L, R, LT);
  case BinaryOp::Rem:
    return B.binary(Op::Rem, L, R, LT);

  case BinaryOp::Shl:
    return B.shift(Op::Shl, L, R, LT, RT);
  case BinaryOp::Shr:
    return B.shift(Op::Shr, L, R, LT, RT);

  case BinaryOp::BitAnd:
    return B.binary(Op::And, L, R, LT);
  case BinaryOp::BitXor:
    return B.binary(Op::Xor, L, R, LT);
  case BinaryOp::BitOr:
    return B.binary(Op::Or, L, R, LT);

  case BinaryOp::Spaceship: {
    // (a > b) - (a < b), which LLVM knows as a three-way comparison.
    QualType Int8 = Ctx.getBuiltinType(BuiltinTypeKind::Int8);
    QualType As = getRepresentation(LT);
    Value Result =
        B.binary(Op::Sub, B.convert(B.binary(Op::Gt, L, R, As), Bool, Int8),
                 B.convert(B.binary(Op::Lt, L, R, As), Bool, Int8), Int8);
    if (!As->isFloating())
      return Result;
    // Neither is true of a NaN, and nor is "a == b": unordered, 2.
    Value Unordered = B.binary(Op::Or, B.binary(Op::Ne, L, L, As),
                               B.binary(Op::Ne, R, R, As), Bool);
    Value Two = B.binary(Op::Add, B.convert(Unordered, Bool, Int8),
                         B.convert(Unordered, Bool, Int8), Int8);
    return B.binary(Op::Add, Result, Two, Int8);
  }
  case BinaryOp::Less:
    return B.binary(Op::Lt, L, R, LT);
  case BinaryOp::Greater:
    return B.binary(Op::Gt, L, R, LT);
  case BinaryOp::LessEqual:
    return B.binary(Op::Le, L, R, LT);
  case BinaryOp::GreaterEqual:
    return B.binary(Op::Ge, L, R, LT);
  case BinaryOp::Equal:
    return B.binary(Op::Eq, L, R, LT);
  case BinaryOp::NotEqual:
    return B.binary(Op::Ne, L, R, LT);

  default:
    llvm_unreachable("operator handled elsewhere or rejected by Sema");
  }
}

// Sema decided that the conversion is allowed. Which machine operation it
// takes is for the back end to say.
Value Lowerer::Impl::emitConversion(Value V, QualType From, QualType To) {
  // To and from an enum nothing happens to the value.
  From = getRepresentation(From);
  To = getRepresentation(To);
  if (From.getType() == To.getType())
    return V;
  // Pointers to different types are the same kind of value; between a
  // class and its base the address may change.
  if (From->isPointer() && To->isPointer() &&
      From->getPointee()->isRecord() && To->getPointee()->isRecord())
    return emitClassPointerConversion(V, From->getPointee()->getRecordDecl(),
                                      To->getPointee()->getRecordDecl());
  if ((From->isPointer() || From->isNullPtr()) && To->isPointer())
    return V;
  if ((From->isPointer() || From->isNullPtr()) && To->isBool())
    return B.binary(Op::Ne, V, B.constNull(), QualType());
  return B.convert(V, From, To);
}

kern::Lowerer::Lowerer(ASTContext &Ctx, const llvm::SourceMgr &SM)
    : P(std::make_unique<Impl>(Ctx, SM)) {}

void kern::Lowerer::setUseSite(llvm::SMLoc Loc, const FunctionDecl *Fn,
                               const RecordDecl *Implicit) {
  P->NextSite = {Loc, Fn, Implicit, nullptr, nullptr};
}
kern::Lowerer::~Lowerer() = default;

/// Lowers from the typed tree, from the syntax tree, or both ways, and
/// then the same code is asked of them.
template <typename LowerT>
static std::unique_ptr<kir::Function>
lowerAs(bool &UseTyped, bool Complete, LowerT Lower,
        llvm::function_ref<bool()> NotRun = [] { return false; }) {
  auto Typed = [&] {
    llvm::SaveAndRestore<bool> Use(UseTyped, true);
    return Lower();
  };
  if (hir::Mode == hir::PilotMode::Use && Complete)
    return Typed();
  auto Old = Lower();
  if (hir::Mode != hir::PilotMode::Compare || hir::Stats.Errors)
    return Old;
  ++hir::Stats.Bodies;
  if (!Complete)
    return Old;
  auto New = Typed();
  if (NotRun())
    return Old;
  std::string A, B;
  llvm::raw_string_ostream OA(A), OB(B);
  Old->print(OA);
  New->print(OB);
  if (A == B) {
    Old->printLocs(OA);
    New->printLocs(OB);
  }
  if (A != B) {
    ++hir::Stats.Different;
    hir::Stats.Differences.push_back("--- old\n" + A + "--- new\n" + B);
  }
  return Old;
}

std::unique_ptr<kir::Function> kern::Lowerer::lower(const FunctionDecl *F,
                                                    const BodyInfo &Info) {
  return lowerAs(P->UseTyped, !Info.Typed || Info.Typed->Missing.empty(),
                 [&] { return P->lower(F, Info); });
}

std::unique_ptr<kir::Function>
kern::Lowerer::lowerConstant(const Expr *E, const hir::Expr *Typed, QualType T,
                             const BodyInfo &Info, const FunctionDecl *Context,
                             const Expr *&NotConstant) {
  Impl::UseSite Site = P->NextSite;
  const Expr *Before = nullptr;
  bool First = true;
  auto Out = lowerAs(P->UseTyped, Typed != nullptr, [&] {
    P->NextSite = Site;
    auto F = P->lowerConstant(E, Typed, T, Info, Context, NotConstant);
    if (First)
      Before = NotConstant;
    else if (Before != NotConstant)
      hir::Stats.Failures.push_back({E->getLoc(), "another culprit"});
    First = false;
    return F;
  }, [&] { return NotConstant != nullptr; });
  if (hir::Mode == hir::PilotMode::Compare)
    NotConstant = Before;
  return Out;
}

std::unique_ptr<kir::Function>
kern::Lowerer::lowerDefault(QualType T, const FunctionDecl *Context,
                            llvm::SMLoc Loc) {
  Impl::UseSite Site = P->NextSite;
  return lowerAs(P->UseTyped, true, [&] {
    P->NextSite = Site;
    return P->lowerDefault(T, Context, Loc);
  });
}

std::unique_ptr<kir::Function>
kern::Lowerer::lowerDestroy(QualType T, const FunctionDecl *Context,
                            llvm::SMLoc Loc) {
  return P->lowerDestroy(T, Context, Loc);
}

std::unique_ptr<kir::Function>
kern::Lowerer::lowerGlobalExit(const VarDecl *V) {
  return P->lowerGlobalExit(V);
}
