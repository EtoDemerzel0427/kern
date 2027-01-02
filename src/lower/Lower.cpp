// The Lowerer from outside, and the parts of it that know nothing of the
// typed tree: destroying, copying and assigning objects, objects made
// without a value, bases, and the operations themselves.

#include "lower/LowerImpl.h"

#include "ast/RecordLayout.h"
#include "llvm/Support/SourceMgr.h"
#include "llvm/ADT/DenseSet.h"
#include "llvm/ADT/SmallString.h"
#include "llvm/ADT/Twine.h"
#include "llvm/Support/ErrorHandling.h"

using namespace kern;

//===----------------------------------------------------------------------===//
// Functions
//===----------------------------------------------------------------------===//

std::unique_ptr<kir::Function>
Lowerer::Impl::lower(const FunctionDecl *F, const hir::Body &FunctionCode) {
  auto Out = std::make_unique<kir::Function>(F);
  CurDecl = F;
  Code = &FunctionCode;
  lowerBody(F, *Out, /*Base=*/false);
  // A constructor or destructor of a class with virtual bases is also
  // made for a base of a bigger object (spec §5.7).
  if ((F->isConstructor() || F->isDestructor()) && F->getParent() &&
      F->getParent()->hasVirtualBases())
    lowerBody(F, Out->addBaseVariant(), /*Base=*/true);
  return Out;
}

std::unique_ptr<kir::Function>
Lowerer::Impl::lowerConstant(const hir::Expr *E, QualType T,
                             const hir::Body &In, const FunctionDecl *Context,
                             const hir::Expr *&Culprit) {
  auto Out = std::make_unique<kir::Function>(T);
  CurDecl = Context;
  Code = &In;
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
    if (ResultAddr)
      into(E, ResultAddr);
    else // of a reference, the address of the object it is bound to
      Result = evaluate(E);
  }
  B.ret(Result);
  Culprit = NotConstant;
  return Out;
}

std::unique_ptr<kir::Function>
Lowerer::Impl::lowerDestroy(QualType T, const FunctionDecl *Context,
                            llvm::SMLoc Loc) {
  auto Out = std::make_unique<kir::Function>(T);
  CurDecl = Context;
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
  Code = nullptr;
  B.reset(*Out);
  if (KeepDebugInfo)
    B.startDebugInfo(V->getNameLoc());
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
  if (KeepDebugInfo) {
    llvm::SMLoc At = F->getNameLoc();
    if (!At.isValid() && F->getParent())
      At = F->getParent()->getNameLoc();
    B.startDebugInfo(At);
  }

  B.setInsertPoint(B.createBlock("entry"));

  // What a function is called with (kir::Convention).
  kir::Convention Conv = kir::Convention::of(F, Base);
  ResultAddr = Conv.ResultAddr ? B.param(Conv.resultIndex(), {}) : Value();
  ThisValue = Conv.This ? B.param(Conv.thisIndex(), {}) : Value();
  if (Conv.VTT)
    VTTValue = B.param(Conv.vttIndex(), {});
  unsigned Number = 0; // of the parameter, for a debugger
  if (Conv.This)
    B.variable({"this",
                QualType(F->getParent()->getType().getType(), F->isConst()),
                {},
                0,
                ThisValue.Id,
                0,
                ++Number,
                /*IsThis=*/true});
  unsigned Index = Conv.firstParam();

  // "operator R(*)(Args...)()" of a lambda that captures nothing: the
  // address of its static operator().
  if (F->isClosureConversion()) {
    B.ret(B.function(F->getClosureCall()));
    return;
  }
  auto Describe = [&](const ParamDecl *P) {
    ++Number;
    if (!P->getName().empty())
      B.variable({P->getName(), P->getType(), P->getNameLoc(), 0, Locals[P].Id,
                  0, Number});
  };
  for (const ParamDecl *P : F->getParams()) {
    QualType T = P->getType();
    if (kir::passedByAddress(T) || T->isReference()) {
      // A class: the caller already made a copy just for this call and
      // passed its address, so that copy is the parameter.
      // A reference: the argument is the address of the object referred
      // to, and a reference can never be made to refer to something else,
      // so no slot is needed.
      Locals[P] = B.param(Index++, {});
      Describe(P);
      continue;
    }
    // Any other parameter arrives as a value. Copying it into a stack slot
    // makes it an ordinary variable that can be assigned to and have its
    // address taken.
    Value Arg = B.param(Index++, T);
    Value Slot = B.slot(T, P->getName());
    B.store(Arg, Slot, T);
    Locals[P] = Slot;
    Describe(P);
  }
  B.startBody();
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
    else
      memberInits(F);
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

  if (Code->Code)
    run(Code->Code);

  // Falling off the end. Sema proved this cannot happen in a function that
  // returns a value, except for main, where it means "return 0".
  if (!B.hasTerminator()) {
    OnLine Close(B, Code->Code ? Code->Code->End : llvm::SMLoc());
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
    if (KeepDebugInfo)
      B.startDebugInfo(S.Var->getNameLoc());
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
// Values known while compiling
//===----------------------------------------------------------------------===//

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
    QualType Object = C->ObjectType;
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
  // For a debugger, where the scope is left.
  OnLine Leaving(B, B.getCurrentLine());
  AtLoc Here(B, C.Loc);
  if (C.Static)
    return B.staticDone(*C.Static, /*GivenUp=*/true);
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

bool Lowerer::Impl::isZeroByDefault(QualType T) const {
  T = getBaseElementType(T);
  if (!isAggregate(T))
    return true;
  const RecordDecl *R = T->getRecordDecl();
  return !R->isUnion() && !R->isDynamic() && !R->getDefaultConstructor() &&
         !Code->defaultObject(R) &&
         llvm::all_of(R->getFields(), [&](const FieldDecl *F) {
           return !F->getDefaultInit() && isZeroByDefault(F->getType());
         });
}

void Lowerer::Impl::emitDefaultInit(Value Dest, QualType T,
                                    llvm::SMLoc FromList) {
  if (T->isArray() && isZeroByDefault(T)) {
    B.zero(Dest, T);
    return;
  }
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
  if (const ConstValue *C = Code->defaultObject(R)) {
    B.copy(Dest, emitConstObject(C, T.withoutConst(), nullptr),
           T.withoutConst());
    return;
  }
  if (const FunctionDecl *Ctor = R->getDefaultConstructor()) {
    emitCallTo(Ctor, {Dest});
    return;
  }
  // Without a constructor, the members get their default values as the
  // constructor the compiler would write in C++ gives them.
  bool List = FromList.isValid();
  if (R->isUnion()) {
    emitUnionInit(R, Dest, List ? FromList : R->getNameLoc(),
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

// Every byte is zero, and then the member that has a default value is
// given it, or else the first member is created the way its type is without
// a value. Giving a member a value makes it the one the union holds
// (kir::Op::Begin).
void Lowerer::Impl::emitUnionInit(const RecordDecl *R, Value Dest,
                                  llvm::SMLoc Site, bool Fresh) {
  QualType T = R->getType();
  llvm::ArrayRef<FieldDecl *> Fields = R->getFields();
  B.zero(Dest, T);
  if (const FieldDecl *F = R->getDefaultUnionMember()) {
    Value Addr = B.field(Dest, T, F->getIndex());
    B.begin(Addr, F->getType());
    emitDefaultMemberInit(R, F, Dest, Addr, Site, Fresh);
  } else if (!Fields.empty() && isAggregate(Fields[0]->getType())) {
    emitDefaultInit(B.field(Dest, T, 0), Fields[0]->getType(),
                    Fresh ? llvm::SMLoc() : Site);
  }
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
  llvm::SaveAndRestore<const hir::Body *> In(Code, defaultCode(F));
  const hir::Expr *Value = Code ? Code->defaultOf(F) : nullptr;
  if (!Value)
    llvm::report_fatal_error("internal compiler error: the default value of '" +
                             R->getQualifiedName() + "::" + F->getName() +
                             "' is used but was never checked");
  init(Value, Addr, F->getType());
}

Value Lowerer::Impl::emitTry(Value Object, const TryInfo &T) {
  Block Fail = B.createBlock("try.fail");
  Block HasValue = B.createBlock("try.value");
  B.branch(emitCallTo(T.HasValue, {Object}), HasValue, Fail);

  // No value: the function returns what there is instead. First its
  // result is built, out of the operand; then everything that is alive
  // goes, as for a return statement.
  B.setInsertPoint(Fail);
  if (ConstantMode) { // there is no function to return from
    B.trap();
    B.setInsertPoint(HasValue);
    return emitCallTo(T.Deref, {Object});
  }
  beginResult();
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

Value Lowerer::Impl::emitGlobalAddress(const VarDecl *V) {
  // A reference holds the address of the object it is bound to.
  if (V->getType() && V->getType()->isReference())
    return B.load(B.global(V), Ctx.getPointerType(V->getType()->getReferent()));
  return B.global(V);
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
                                 const FieldDecl *F) {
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

void Lowerer::Impl::emitDestroyAt(Value Ptr, QualType T) {
  // The object may be of a class derived from T: its destructor is the
  // one in the table.
  if (T->isRecord() && T->getRecordDecl()->isPolymorphic())
    emitCallTo(T->getRecordDecl()->getDestructor(), {Ptr}, /*Virtual=*/true);
  else if (needsDestruction(T))
    emitDestroy(Ptr, T);
  B.finish(Ptr, T);
}

Value Lowerer::Impl::emitZeroValue(QualType T) {
  if (T->isPointer() || T->isNullPtr())
    return B.constNull();
  if (T->isFloating())
    return B.constFloat(T, "0");
  return B.constInt(T, 0);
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
    if (const LocalClassInfo *L = R->getLocal()) {
      // "main::Point::area": a class of main.
      for (; R; R = R->getParentClass())
        Name = R->getName().str() + "::" + Name;
      Name = sourceFunctionName(L->Enclosing, nullptr) + "::" + Name;
    } else {
      Name = R->getQualifiedName() + "::";
    }
    Name += (F->isDestructor() ? "~" : "") + F->getName().str();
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
  if (OnPlace)
    OnPlace(Loc);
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
    // For a debugger too: stepping over a call does not go to where the
    // default arguments are written.
    OnLine Call(B, B.getCurrentLine());
    // A call of an immediate function, with its default arguments, is
    // computed while compiling (Sema::checkImmediateCall); it is lowered
    // only in a program with errors that leave it.
    llvm::SaveAndRestore<unsigned> Immediate(
        CompileTimeBranch,
        CompileTimeBranch +
            (F->isImmediate() || F->getCanonical()->isImmediate()));
    for (size_t I = Args.size() - Lead; I != F->getParams().size(); ++I) {
      const ParamDecl *P = F->getDefaultParam(I);
      llvm::SaveAndRestore<const hir::Body *> In(Code, defaultCode(P));
      Full.push_back(argument(Code->defaultOf(P)));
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
    : P(std::make_unique<Impl>(Ctx, SM, OnPlace)) {}

void kern::Lowerer::keepDebugInfo() { P->KeepDebugInfo = true; }
void kern::Lowerer::leaveOutDebugAsserts() { P->LeaveOutDebugAsserts = true; }

void kern::Lowerer::setUseSite(llvm::SMLoc Loc, const FunctionDecl *Fn,
                               const RecordDecl *Implicit) {
  P->NextSite = {Loc, Fn, Implicit, nullptr};
}
kern::Lowerer::~Lowerer() = default;

std::unique_ptr<kir::Function>
kern::Lowerer::lower(const FunctionDecl *F, const hir::Body &Code) {
  return P->lower(F, Code);
}

std::unique_ptr<kir::Function>
kern::Lowerer::lowerConstant(const hir::Expr *E, QualType T,
                             const hir::Body &Code, const FunctionDecl *Context,
                             const hir::Expr *&NotConstant) {
  return P->lowerConstant(E, T, Code, Context, NotConstant);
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
