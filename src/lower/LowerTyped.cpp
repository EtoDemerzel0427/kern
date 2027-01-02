// KIR from the typed tree (hir/Hir.h). A node says all there is to know
// about it, so each has one short case here, in the order things happen in
// the program.

#include "lower/LowerImpl.h"

using namespace kern;
using hir::Kind;

//===----------------------------------------------------------------------===//
// Places
//===----------------------------------------------------------------------===//

Value Lowerer::Impl::place(const hir::Expr *E, bool Assigned) {
  AtLoc Here(B, E->Loc);
  switch (E->K) {
  case Kind::Local:
    return local(cast<hir::Local>(E));
  case Kind::Static: {
    const StaticLocalRef &S = *cast<hir::Static>(E)->V;
    Value Addr = B.staticAddr(S);
    // A reference bound to an object that lives on its own holds its
    // address.
    if (S.Ty->isReference() && !S.Object)
      return B.load(Addr, Ctx.getPointerType(S.Ty->getReferent()));
    return emitPath(Addr, S.Path);
  }
  case Kind::Global:
    return emitGlobalAddress(cast<hir::Global>(E)->V);
  case Kind::Deref:
    return value(cast<hir::Deref>(E)->Pointer);
  case Kind::Index: {
    const auto *I = cast<hir::Index>(E);
    Value Pointer = value(I->Pointer);
    Value At = value(I->At);
    return emitPointerOffset(Pointer, I->Pointer->Ty, At, I->At->Ty,
                             /*Negate=*/false);
  }
  case Kind::Field: {
    const auto *M = cast<hir::Field>(E);
    Value Object = place(M->Object, Assigned);
    if (Assigned && M->F->getParent()->isUnion() &&
        hasTrivialDefaultConstructor(M->F->getType()))
      Activations.push_back({Object, M->Object->Ty, M->F->getIndex()});
    return emitFieldOf(Object, M->Object->Ty->getRecordDecl(), M->F);
  }
  case Kind::Base: {
    const auto *P = cast<hir::Base>(E);
    return emitBaseAddress(place(P->Object, Assigned),
                           P->Object->Ty->getRecordDecl(),
                           P->Ty->getRecordDecl());
  }
  case Kind::Temp: {
    const hir::Expr *Init = cast<hir::Temp>(E)->Init;
    if (Made.first == E)
      return Made.second;
    Value Slot = tempSlot(E->Ty, isAggregate(E->Ty) ? "tmp" : "ref.tmp");
    init(Init, Slot, E->Ty);
    if (Kept.erase(E))
      Cleanups.push_back({Slot, E->Ty, madeFlag(E->Ty), 0, {}, Slot});
    else
      pushTemporary(Slot, E->Ty);
    return Slot;
  }
  case Kind::Const:
    return emitConstAddress(cast<hir::Const>(E)->V, E->Ty);
  case Kind::Assign:
    return assign(cast<hir::Assign>(E), /*WantAddress=*/true);
  case Kind::AssignClass: {
    const auto *A = cast<hir::AssignClass>(E);
    const RecordDecl *R = A->To->Ty->getRecordDecl();
    Value From = place(A->From);
    Value To = place(A->To, hasTrivialAssignment(R));
    emitActivations();
    emitAssign(To, From, R->getType(), A->IsMove);
    return To;
  }
  case Kind::Step:
    return step(cast<hir::Step>(E), /*WantAddress=*/true);
  case Kind::Cond:
    return choose(cast<hir::Cond>(E), QualType(),
                  [&](const hir::Expr *X) { return place(X); });
  case Kind::Call:
    return call(cast<hir::Call>(E));
  case Kind::CallPointer:
    return callPointer(cast<hir::CallPointer>(E));
  case Kind::Sequence:
    return place(allButLast(cast<hir::Sequence>(E)));
  case Kind::Try: {
    const auto *T = cast<hir::Try>(E);
    return emitTry(place(T->Object), *T->Calls);
  }
  case Kind::Cast: {
    const auto *C = cast<hir::Cast>(E);
    Value Object = place(C->From);
    if (C->How == CastKind::Reinterpret)
      return B.reinterpret(Object);
    return emitDerivedAddress(Object, C->Ty->getRecordDecl(),
                              C->From->Ty->getRecordDecl());
  }
  default:
    llvm_unreachable("a value is not a place");
  }
}

Value Lowerer::Impl::local(const hir::Local *E) {
  const Decl *D = E->D;
  if (const auto *F = dyn_cast<FieldDecl>(D))
    return emitCaptured(F);
  if (Value Addr = Locals.lookup(D))
    return Addr;
  // A constant expression: a local constexpr variable of the code around
  // it has a value the interpreter knows; any other variable of that code
  // is an object it can name but not read (C++23 P2280).
  assert(ConstantMode && "a variable that was never declared");
  if (const auto *V = dyn_cast<VarDecl>(D); V && V->isConstexpr()) {
    Value Known = B.localConst(V);
    return E->Through ? B.load(Known, Ctx.getPointerType(E->Ty)) : Known;
  }
  return B.unknown({E->Through ? kir::UnknownRef::Reference
                               : kir::UnknownRef::Object,
                    D, E->Ty.withoutConst()});
}

//===----------------------------------------------------------------------===//
// Numbers and pointers
//===----------------------------------------------------------------------===//

Value Lowerer::Impl::value(const hir::Expr *E) {
  AtLoc Here(B, E->Loc);
  switch (E->K) {
  case Kind::Int:
    return B.constInt(E->Ty, cast<hir::Int>(E)->Value);
  case Kind::Float:
    return B.constFloat(E->Ty, cast<hir::Float>(E)->Digits);
  case Kind::String:
    return B.string(cast<hir::String>(E)->Bytes);
  case Kind::Null:
    return B.constNull();
  case Kind::Zero:
    return E->Ty->isVoid() ? Value() : emitZeroValue(E->Ty);
  case Kind::Const:
    return emitConstScalar(cast<hir::Const>(E)->V, E->Ty.withoutConst(),
                           nullptr);
  case Kind::Function:
    return B.function(cast<hir::Function>(E)->F);
  case Kind::This:
    return ThisValue ? emitImplicitObject() : notConstant(E);
  case Kind::Read: {
    // What was just stored is known, and not loaded again.
    const hir::Expr *P = cast<hir::Read>(E)->Place;
    if (const auto *A = dyn_cast<hir::Assign>(P))
      return assign(A, /*WantAddress=*/false);
    if (const auto *S = dyn_cast<hir::Step>(P))
      return step(S, /*WantAddress=*/false);
    return B.load(place(P), P->Ty);
  }
  case Kind::AddrOf:
    return place(cast<hir::AddrOf>(E)->Place);
  case Kind::Convert: {
    const hir::Expr *From = cast<hir::Convert>(E)->From;
    return emitConversion(value(From), From->Ty, E->Ty);
  }
  case Kind::Unary: {
    const auto *U = cast<hir::Unary>(E);
    return B.unary(U->Op == UnaryOp::Minus ? Op::Neg : Op::Not, value(U->X),
                   E->Ty);
  }
  case Kind::Binary: {
    const auto *O = cast<hir::Binary>(E);
    Value L = value(O->L);
    Value R = value(O->R);
    return emitBinaryOp(O->Op, L, R, O->L->Ty, O->R->Ty);
  }
  case Kind::Logical: {
    // The right one is evaluated only if the left one does not decide.
    const auto *O = cast<hir::Binary>(E);
    bool IsAnd = O->Op == BinaryOp::LogicalAnd;
    Block Right = B.createBlock(IsAnd ? "and.rhs" : "or.rhs");
    Block End = B.createBlock(IsAnd ? "and.end" : "or.end");
    Value L = value(O->L);
    Value Short = B.constInt(Bool, !IsAnd);
    Block LeftEnd = B.getInsertBlock();
    B.branch(L, IsAnd ? Right : End, IsAnd ? End : Right);
    B.setInsertPoint(Right);
    ++ConditionalDepth;
    Value R = value(O->R);
    --ConditionalDepth;
    Block RightEnd = B.getInsertBlock();
    B.jump(End);
    B.setInsertPoint(End);
    return B.phi(Bool, {{Short, LeftEnd}, {R, RightEnd}});
  }
  case Kind::Order: {
    // The answer is -1, 0, 1 or, for "unordered", 2 (Sema::orderingType).
    const auto *O = cast<hir::Order>(E);
    QualType Int8 = Ctx.getBuiltinType(BuiltinTypeKind::Int8);
    Value Answer = value(O->Answer);
    if (O->Op == BinaryOp::Spaceship) { // ((1 - x) & 3) - 1
      Value One = B.constInt(Int8, 1);
      Value Turned = B.binary(Op::And, B.binary(Op::Sub, One, Answer, Int8),
                              B.constInt(Int8, 3), Int8);
      return B.binary(Op::Sub, Turned, One, Int8);
    }
    if (O->Op == BinaryOp::Less)
      return B.binary(Op::Lt, Answer, B.constInt(Int8, 0), Int8);
    if (O->Op == BinaryOp::LessEqual)
      return B.binary(Op::Le, Answer, B.constInt(Int8, 0), Int8);
    if (O->Op == BinaryOp::GreaterEqual) // 0 or 1
      Answer = B.binary(Op::Or, Answer, B.constInt(Int8, 1), Int8);
    return B.binary(Op::Eq, Answer, B.constInt(Int8, 1), Int8);
  }
  case Kind::Step:
    return step(cast<hir::Step>(E), /*WantAddress=*/false);
  case Kind::Cond:
    return choose(cast<hir::Cond>(E), E->Ty,
                  [&](const hir::Expr *X) { return value(X); });
  case Kind::Call:
    return call(cast<hir::Call>(E));
  case Kind::CallPointer:
    return callPointer(cast<hir::CallPointer>(E));
  case Kind::Sequence: {
    const hir::Expr *Last = allButLast(cast<hir::Sequence>(E));
    if (!E->Ty->isVoid())
      return value(Last);
    evaluate(Last);
    return {};
  }
  case Kind::Try: {
    const auto *T = cast<hir::Try>(E); // of an expected<void, E>
    return emitTry(place(T->Object), *T->Calls);
  }
  case Kind::Builtin:
    return builtin(cast<hir::Builtin>(E));
  case Kind::Cast: {
    const auto *C = cast<hir::Cast>(E);
    Value P = value(C->From);
    if (C->How == CastKind::Reinterpret)
      return B.reinterpret(P);
    if (C->How == CastKind::Dynamic)
      return emitCompleteObject(P, C->From->Ty->getPointee().withoutConst());
    return emitStaticPointerCast(P, C->From->Ty, C->Ty);
  }
  default:
    llvm_unreachable("not a number or a pointer");
  }
}

/// Does all the steps but the last one, which it gives back.
const hir::Expr *Lowerer::Impl::allButLast(const hir::Sequence *E) {
  for (const hir::Expr *Step : E->Steps.drop_back())
    evaluate(Step);
  return E->Steps.back();
}

Value Lowerer::Impl::builtin(const hir::Builtin *E) {
  QualType T = E->Object;
  if (E->Fn == BuiltinFn::SourceLocation)
    return emitSourceLocation(E->Loc, E->Ty->getPointee());
  if (E->Fn == BuiltinFn::BitCast) {
    Value Dest = tempSlot(E->Ty, "bit_cast");
    B.bitCast(Dest, E->Ty, place(E->Args[0]), T);
    pushTemporary(Dest, E->Ty);
    return B.load(Dest, E->Ty);
  }
  // Sema has worked these out (TypedChecker::builtin).
  auto Constant = [&](size_t I) { return cast<hir::Int>(E->Args[I])->Value; };
  auto Order = [&](size_t I) { return MemoryOrder(Constant(I)); };
  if (E->Fn == BuiltinFn::AtomicFence) {
    B.atomicFence(Order(0));
    return {};
  }
  if (E->Fn == BuiltinFn::CpuTicks)
    return B.cpuCounter(kir::CpuCounter::Ticks, E->Ty);
  if (E->Fn == BuiltinFn::CpuTicksOrdered)
    return B.cpuCounter(kir::CpuCounter::OrderedTicks, E->Ty);
  if (E->Fn == BuiltinFn::CpuTicksFrequency)
    return B.cpuCounter(kir::CpuCounter::Frequency, E->Ty);
  if (E->Fn == BuiltinFn::Lanes) {
    LaneOp How = LaneOp(Constant(0));
    bool Writes = How < LaneOp::Sum;
    // The addresses and numbers it works on, then the indices.
    size_t End = How == LaneOp::Permute ? 4 : E->Args.size();
    llvm::SmallVector<Value, 4> Operands;
    for (size_t I = 2; I != End; ++I)
      Operands.push_back(value(E->Args[I]));
    llvm::SmallVector<uint32_t, 17> Indices;
    for (size_t I = End; I != E->Args.size(); ++I)
      Indices.push_back(Constant(I));
    if (How == LaneOp::DotAdd)
      Indices.push_back(E->Args[4]->Ty->getPointee()->isSignedInteger());
    QualType To = Writes ? E->Args[2]->Ty->getPointee().withoutConst() : T;
    return B.lanes(How, Constant(1), T, To, Operands, Indices, E->Ty);
  }
  Value First = value(E->Args[0]);
  auto Update = [&](kir::AtomicUpdate How) {
    return B.atomicUpdate(How, value(E->Args[1]), First, T, Order(2));
  };
  switch (E->Fn) {
  case BuiltinFn::AtomicLoad:
    return B.atomicLoad(First, T, Order(1));
  case BuiltinFn::AtomicStore:
    B.atomicStore(value(E->Args[1]), First, T, Order(2));
    return {};
  case BuiltinFn::AtomicExchange:
    return Update(kir::AtomicUpdate::Exchange);
  case BuiltinFn::AtomicFetchAdd:
    return Update(kir::AtomicUpdate::Add);
  case BuiltinFn::AtomicFetchSub:
    return Update(kir::AtomicUpdate::Sub);
  case BuiltinFn::AtomicFetchAnd:
    return Update(kir::AtomicUpdate::And);
  case BuiltinFn::AtomicFetchOr:
    return Update(kir::AtomicUpdate::Or);
  case BuiltinFn::AtomicFetchXor:
    return Update(kir::AtomicUpdate::Xor);
  case BuiltinFn::AtomicCompareExchange: {
    Value Expected = value(E->Args[1]);
    Value New = value(E->Args[2]);
    return B.atomicCompareExchange(First, Expected, New, T, Constant(3) != 0,
                                   Order(4), Order(5));
  }
  case BuiltinFn::Allocate:
    return B.allocate(First, T);
  case BuiltinFn::Deallocate:
    B.deallocate(First, value(E->Args[1]));
    return {};
  case BuiltinFn::ConstructAt:
    B.begin(First, T);
    init(E->Args[1], First, T);
    return First;
  case BuiltinFn::DestroyAt:
    emitDestroyAt(First, T);
    return {};
  case BuiltinFn::IsWithinLifetime:
    return B.isWithinLifetime(First, Bool);
  case BuiltinFn::PopCount:
    return B.countBits(Op::PopCount, First, T, E->Ty);
  case BuiltinFn::CountLeadingZeros:
    return B.countBits(Op::CountLeadingZeros, First, T, E->Ty);
  case BuiltinFn::CountTrailingZeros:
    return B.countBits(Op::CountTrailingZeros, First, T, E->Ty);
  case BuiltinFn::ByteSwap:
    return B.unary(Op::ByteSwap, First, T);
  case BuiltinFn::Sqrt:
    return B.unary(Op::Sqrt, First, T);
  case BuiltinFn::Floor:
    return B.unary(Op::Floor, First, T);
  case BuiltinFn::Ceil:
    return B.unary(Op::Ceil, First, T);
  case BuiltinFn::Trunc:
    return B.unary(Op::Trunc, First, T);
  case BuiltinFn::Round:
    return B.unary(Op::Round, First, T);
  case BuiltinFn::FAbs:
    return B.unary(Op::FAbs, First, T);
  case BuiltinFn::MulHigh:
    return B.binary(Op::MulHigh, First, value(E->Args[1]), T);
  case BuiltinFn::SourceLocation:
  case BuiltinFn::BitCast:
  case BuiltinFn::AtomicFence:
  case BuiltinFn::ArgumentText:
  case BuiltinFn::TargetOS:
  case BuiltinFn::TargetArch:
  case BuiltinFn::TargetVectorBytes:
  case BuiltinFn::Lanes:
  case BuiltinFn::CpuTicks:
  case BuiltinFn::CpuTicksOrdered:
  case BuiltinFn::CpuTicksFrequency:
  case BuiltinFn::ToUnderlying:
    break;
  }
  llvm_unreachable("unknown builtin");
}

Value Lowerer::Impl::assign(const hir::Assign *E, bool WantAddress) {
  // The right side first ([expr.ass]/1, spec §7.1). It is complete before
  // the left side changes: "p = Point{p.y, p.x}".
  QualType T = E->To->Ty;
  if (isAggregate(T)) {
    Value From = place(E->Value);
    Value To = place(E->To, /*Assigned=*/!E->Op);
    emitActivations();
    B.copy(To, From, T);
    return To;
  }
  Value V = value(E->Value);
  Value To = place(E->To, /*Assigned=*/!E->Op);
  if (E->Op) // "x += f()": f may change x
    V = emitBinaryOp(*E->Op, B.load(To, T), V, T, E->Value->Ty);
  else
    emitActivations();
  B.store(V, To, T);
  return WantAddress ? To : V;
}

Value Lowerer::Impl::step(const hir::Step *E, bool WantAddress) {
  QualType T = E->Place->Ty;
  Value Addr = place(E->Place);
  Value Old = B.load(Addr, T);
  Value New;
  if (T->isPointer()) {
    New = emitPointerOffset(Old, T, B.constInt(Int64, 1), QualType(),
                            /*Negate=*/!E->Up);
  } else {
    Value One = T->isFloating() ? B.constFloat(T, "1") : B.constInt(T, 1);
    New = B.binary(E->Up ? Op::Add : Op::Sub, Old, One, T);
  }
  B.store(New, Addr, T);
  return WantAddress ? Addr : E->Postfix ? Old : New;
}

/// Evaluates one of the branches. T is the type of what they give, null
/// for an address, void for nothing.
Value Lowerer::Impl::choose(
    const hir::Cond *E, QualType T,
    llvm::function_ref<Value(const hir::Expr *)> Branch) {
  Block Then = B.createBlock("cond.then");
  Block Else = B.createBlock("cond.else");
  Block End = B.createBlock("cond.end");
  B.branch(value(E->If), Then, Else);
  ++ConditionalDepth;
  auto In = [&](Block Start, const hir::Expr *X) {
    B.setInsertPoint(Start);
    Value V = Branch(X);
    Block Last = B.getInsertBlock();
    B.jump(End);
    return std::make_pair(V, Last);
  };
  auto A = In(Then, E->Then);
  auto Z = In(Else, E->Else);
  --ConditionalDepth;
  B.setInsertPoint(End);
  if (T && T->isVoid())
    return {};
  if (T && (T->isPointer() || T->isNullPtr()))
    T = QualType();
  return B.phi(T, {{A.first, A.second}, {Z.first, Z.second}});
}

//===----------------------------------------------------------------------===//
// Calls
//===----------------------------------------------------------------------===//

Value Lowerer::Impl::argument(const hir::Expr *E) {
  if (E->isPlace())
    return place(E);
  if (!isAggregate(E->Ty))
    return value(E);
  // The callee gets an object of its own, which the caller destroys.
  Value Slot = tempSlot(E->Ty, "arg");
  into(E, Slot);
  pushTemporary(Slot, E->Ty);
  return Slot;
}

Value Lowerer::Impl::call(const hir::Call *E, Value Dest) {
  const FunctionDecl *F = E->F;
  if (LeaveOutDebugAsserts && F->isDebugAssert())
    return {};
  llvm::SmallVector<Value, 8> Args;
  if (returnsIndirectly(F))
    Args.push_back(Dest);
  if (E->RightToLeft) {
    Value Right = argument(E->Args.back());
    Args.push_back(F->isMethod() ? place(E->Object) : argument(E->Args[0]));
    Args.push_back(Right);
  } else {
    if (Value Object = E->Object ? place(E->Object) : Value(); F->isMethod())
      Args.push_back(Object);
    for (const hir::Expr *Arg : E->Args)
      Args.push_back(argument(Arg));
  }
  CallSiteLoc = E->Site;
  return emitCallTo(F, Args, E->Virtual);
}

Value Lowerer::Impl::callPointer(const hir::CallPointer *E, Value Dest) {
  const auto *Fn =
      cast<FunctionType>(E->Callee->Ty->getPointee().getType());
  Value Target = value(E->Callee);
  llvm::SmallVector<Value, 8> Args;
  if (kir::Convention::of(Fn).ResultAddr)
    Args.push_back(Dest);
  for (const hir::Expr *Arg : E->Args)
    Args.push_back(argument(Arg));
  return B.callIndirect(Target, QualType(Fn), Args,
                        callValueType(Fn->getReturnType()));
}

//===----------------------------------------------------------------------===//
// Objects
//===----------------------------------------------------------------------===//

void Lowerer::Impl::init(const hir::Expr *E, Value Dest, QualType T) {
  AtLoc Here(B, E->Loc);
  if (T->isReference()) // a member: bound, for good
    B.store(place(E), Dest, Ctx.getPointerType(T->getReferent()));
  else if (E->K == Kind::Default)
    emitDefaultInit(Dest, T);
  else if (isAggregate(T))
    into(E, Dest);
  else
    B.store(value(E), Dest, T);
}

void Lowerer::Impl::constructArgs(const hir::Construct *C,
                                  llvm::SmallVectorImpl<Value> &Args) {
  for (const hir::Expr *Arg : C->Args)
    Args.push_back(argument(Arg));
  if (!C->HandsOn)
    return;
  for (const ParamDecl *P : C->Ctor->getParams()) {
    QualType T = P->getType();
    Args.push_back(kir::passedByAddress(T) || T->isReference()
                       ? Locals[P]
                       : B.load(Locals[P], T));
  }
}

void Lowerer::Impl::into(const hir::Expr *E, Value Dest) {
  AtLoc Here(B, E->Loc);
  switch (E->K) {
  case Kind::Copy: {
    const auto *C = cast<hir::Copy>(E);
    emitCopyOrMove(Dest, place(C->Place), C->Ty, C->IsMove);
    return;
  }
  case Kind::Construct: {
    const auto *C = cast<hir::Construct>(E);
    llvm::SmallVector<Value, 8> Args{Dest};
    constructArgs(C, Args);
    emitCallTo(C->Ctor, Args);
    return;
  }
  case Kind::Const: {
    QualType T = E->Ty.withoutConst();
    B.copy(Dest, emitConstObject(cast<hir::Const>(E)->V, T, nullptr), T);
    return;
  }
  case Kind::Default:
    emitDefaultInit(Dest, E->Ty);
    return;
  case Kind::Aggregate:
  case Kind::Array:
    return aggregate(cast<hir::Aggregate>(E), Dest);
  case Kind::List:
    return list(cast<hir::List>(E), Dest);
  case Kind::StringView: {
    llvm::ArrayRef<FieldDecl *> Fields = E->Ty->getRecordDecl()->getFields();
    llvm::StringRef Bytes = cast<hir::String>(E)->Bytes;
    B.store(B.string(Bytes), B.field(Dest, E->Ty, 0), Fields[0]->getType());
    B.store(B.constInt(Fields[1]->getType(), Bytes.size()),
            B.field(Dest, E->Ty, 1), Fields[1]->getType());
    return;
  }
  case Kind::Cond:
    choose(cast<hir::Cond>(E), Ctx.getVoidType(), [&](const hir::Expr *X) {
      into(X, Dest);
      return Value();
    });
    return;
  case Kind::Call:
    call(cast<hir::Call>(E), Dest);
    return;
  case Kind::CallPointer:
    callPointer(cast<hir::CallPointer>(E), Dest);
    return;
  case Kind::Sequence:
    return into(allButLast(cast<hir::Sequence>(E)), Dest);
  case Kind::Builtin: { // std::bit_cast<Class>(x)
    const auto *C = cast<hir::Builtin>(E);
    B.bitCast(Dest, C->Ty, place(C->Args[0]), C->Object);
    return;
  }
  default:
    llvm_unreachable("not an object of a class");
  }
}

void Lowerer::Impl::aggregate(const hir::Aggregate *E, Value Dest) {
  const RecordDecl *R = E->Ty->getRecordDecl();
  hir::ExprList Given = E->Members;
  if (R->isUnion()) {
    if (Given.empty()) {
      emitUnionInit(R, Dest, E->End, /*Fresh=*/false);
      return;
    }
    const FieldDecl *F = R->getFields()[Given.size() - 1];
    Value Addr = B.field(Dest, E->Ty, F->getIndex());
    B.begin(Addr, F->getType());
    init(Given.back(), Addr, F->getType());
    return;
  }

  // Until the last value is in, the parts made so far are all there is of
  // the object: leaving early destroys them.
  unsigned Object = ++NumPartialObjects;
  auto MadePart = [&](size_t I, Value Addr, QualType T) {
    if (I + 1 < Given.size() && needsDestruction(T))
      Temporaries.push_back({Addr, T, {}, Object});
  };
  auto Default = [&](Value Addr, QualType T) { // made at the '}'
    AtLoc Here(B, E->End);
    emitDefaultInit(Addr, T, E->End);
  };
  if (E->K == Kind::Array) {
    QualType ArrayTy = R->getArrayStorage()->getType();
    QualType Elem = ArrayTy->getElementType();
    Value First = B.decay(B.field(Dest, E->Ty, 0), ArrayTy);
    auto At = [&](size_t I) {
      return I == 0 ? First : B.offset(First, B.constInt(Int64, I), Elem);
    };
    for (size_t I = 0; I != Given.size(); ++I) {
      Value Addr = At(I);
      init(Given[I], Addr, Elem);
      MadePart(I, Addr, Elem);
    }
    if (uint64_t Size = ArrayTy->getArraySize(); Given.size() < Size) {
      uint64_t Rest = Size - Given.size();
      if (isZeroByDefault(Elem)) {
        AtLoc Here(B, E->End);
        B.zero(At(Given.size()), Elem, Rest);
      } else {
        forEachElement(At(Given.size()), Elem, Rest, /*Reverse=*/false,
                       [&](Value A) { Default(A, Elem); });
      }
    }
  } else {
    buildParts(R, E->Ty, Dest, nullptr, [&](const FieldDecl *F, Value Addr) {
      size_t I = F->getIndex();
      if (I < Given.size() && Given[I])
        init(Given[I], Addr, F->getType());
      else if (F->getDefaultInit())
        emitDefaultMemberInit(R, F, Dest, Addr, E->End, /*Fresh=*/false);
      else
        Default(Addr, F->getType());
      MadePart(I, Addr, F->getType());
    });
  }
  llvm::erase_if(Temporaries,
                 [&](const Cleanup &C) { return C.Partial == Object; });
}

void Lowerer::Impl::list(const hir::List *E, Value Dest) {
  Value First;
  if (E->Elements.empty()) {
    First = B.constNull();
  } else {
    QualType ArrayTy = Ctx.getArrayType(E->ElemTy, E->Elements.size());
    Value Array = tempSlot(ArrayTy, "list");
    // The array ends after its elements are destroyed.
    Temporaries.push_back({Array, QualType(), {}, 0, {}, Array});
    First = B.decay(Array, ArrayTy);
    for (size_t I = 0; I != E->Elements.size(); ++I) {
      Value Addr =
          I == 0 ? First : B.offset(First, B.constInt(Int64, I), E->ElemTy);
      init(E->Elements[I], Addr, E->ElemTy);
      pushTemporary(Addr, E->ElemTy, /*OwnsStorage=*/false);
    }
  }
  Value View = Dest;
  if (E->Ctor) {
    View = tempSlot(E->ListTy, "list.view");
    pushTemporary(View, E->ListTy);
  }
  llvm::ArrayRef<FieldDecl *> Fields = E->ListTy->getRecordDecl()->getFields();
  B.store(First, B.field(View, E->ListTy, 0), Fields[0]->getType());
  B.store(B.constInt(Fields[1]->getType(), E->Elements.size()),
          B.field(View, E->ListTy, 1), Fields[1]->getType());
  if (E->Ctor)
    emitCallTo(E->Ctor, {Dest, View});
}
