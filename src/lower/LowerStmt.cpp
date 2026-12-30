// KIR from the statements of the typed tree (hir/Hir.h), and from the
// values that variables, members and left-out arguments start with.

#include "lower/LowerImpl.h"

using namespace kern;
using hir::StmtKind;

//===----------------------------------------------------------------------===//
// Statements
//===----------------------------------------------------------------------===//

void Lowerer::Impl::run(const hir::Stmt *S) {
  AtLoc Here(B, S->Loc);
  switch (S->K) {
  case StmtKind::Block: {
    // What is declared in it is destroyed where it ends.
    size_t Mark = Cleanups.size();
    const auto *Whole = cast<hir::Block>(S);
    bool Scope = S != Code->Code &&
                 llvm::any_of(Whole->Stmts, [](const hir::Stmt *Child) {
                   return isa<hir::Declare>(Child);
                 });
    if (Scope)
      B.pushScope(S->Loc);
    for (const hir::Stmt *Child : Whole->Stmts)
      run(Child);
    {
      OnLine Close(B, Whole->End);
      popCleanupsTo(Mark);
    }
    if (Scope)
      B.popScope();
    return;
  }
  case StmtKind::Declare:
    return declare(cast<hir::Declare>(S));
  case StmtKind::Evaluate: {
    FullExpr Scope(*this);
    evaluate(cast<hir::Evaluate>(S)->E);
    return;
  }
  case StmtKind::If:
    return choose(cast<hir::If>(S));
  case StmtKind::Switch:
    return select(cast<hir::Switch>(S));
  case StmtKind::Loop:
    return loop(cast<hir::Loop>(S));
  case StmtKind::Return: {
    // The value is computed first, then its temporaries die, then every
    // local variable of the function, and only then does control leave.
    Value Result;
    if (const VarDecl *V = cast<hir::Return>(S)->Result) {
      // It is made already, and it is the one variable that stays.
      for (size_t I = Cleanups.size(); I-- > 0;)
        if (Cleanups[I].Addr.Id != Locals.lookup(V).Id)
          emitCleanup(Cleanups[I]);
      B.ret(Result);
      startDeadBlock();
      return;
    }
    if (const hir::Expr *E = cast<hir::Return>(S)->Value) {
      FullExpr Scope(*this);
      if (returnsIndirectly(CurDecl)) { // built in the caller's storage
        beginResult();
        into(E, ResultAddr);
      } else if (Value V = evaluate(E); !CurDecl->getReturnType()->isVoid())
        Result = V;
    }
    emitCleanupsTo(0);
    B.ret(Result);
    startDeadBlock();
    return;
  }
  case StmtKind::Break:
    emitCleanupsTo(Loops.back().CleanupDepth);
    B.jump(Loops.back().Break);
    startDeadBlock();
    return;
  case StmtKind::Continue:
    emitCleanupsTo(Loops.back().ContinueDepth);
    B.jump(Loops.back().Continue);
    startDeadBlock();
    return;
  }
}

Value Lowerer::Impl::condition(const hir::Expr *E) {
  FullExpr Scope(*this);
  return value(E);
}

void Lowerer::Impl::choose(const hir::If *S) {
  //        cond ──true──> then ──┐
  //          └───false──> else ──┴─> end
  Block Then = B.createBlock("if.then");
  Block End = B.createBlock("if.end");
  Block Else = S->Else ? B.createBlock("if.else") : End;
  B.setHint(Then, S->Hint);
  switch (S->Asks) {
  case hir::If::Condition:
    B.branch(condition(S->Cond), Then, Else);
    break;
  case hir::If::Compiling:
    B.branch(B.whileCompiling(Bool), Then, Else);
    break;
  case hir::If::Running:
    B.branch(B.whileCompiling(Bool), Else, Then);
    break;
  }
  auto Branch = [&](Block Start, const hir::Stmt *Body, bool OnlyCompiling) {
    B.setInsertPoint(Start);
    llvm::SaveAndRestore<unsigned> In(CompileTimeBranch,
                                      CompileTimeBranch + OnlyCompiling);
    run(Body);
    branchTo(End);
  };
  Branch(Then, S->Then, S->Asks == hir::If::Compiling);
  if (S->Else)
    Branch(Else, S->Else, S->Asks == hir::If::Running);
  B.setInsertPoint(End);
}

void Lowerer::Impl::select(const hir::Switch *S) {
  //   value ─┬─ a ──> case ──┐      a case runs into the next one only
  //          ├─ b ──> case ──┤      where the source says so
  //          └─ else ────────┴─> end
  Value V = condition(S->Value);
  Block End = B.createBlock("switch.end");
  Block Default = End;
  // Every name of the enum has a case: a value that is none of them was
  // made by a cast, and nothing after the switch expects it.
  if (S->Exhaustive) {
    Default = B.createBlock("switch.invalid");
    Block Here = B.getInsertBlock();
    B.setInsertPoint(Default);
    B.trap();
    B.setInsertPoint(Here);
  }
  llvm::SmallVector<Block, 8> Blocks;
  llvm::SmallVector<std::pair<uint64_t, Block>, 8> Cases;
  for (const hir::Switch::Section &Part : S->Sections) {
    Blocks.push_back(B.createBlock("switch.case"));
    B.setHint(Blocks.back(), Part.Hint);
    for (uint64_t Value : Part.Values)
      Cases.push_back({Value, Blocks.back()});
    if (Part.IsDefault)
      Default = Blocks.back();
  }
  B.switchOn(V, S->Value->Ty.withoutConst(), Default, Cases);

  // 'continue' still means the loop around the switch, if there is one.
  LoopTargets Outer = Loops.empty() ? LoopTargets{} : Loops.back();
  Loops.push_back({End, Outer.Continue, Cleanups.size(), Outer.ContinueDepth});
  for (size_t I = 0; I != Blocks.size(); ++I) {
    B.setInsertPoint(Blocks[I]);
    run(S->Sections[I].Body);
    // Labels with nothing after them, or [[fallthrough]]. Every other case
    // has left by now.
    branchTo(I + 1 != Blocks.size() ? Blocks[I + 1] : End);
  }
  Loops.pop_back();
  B.setInsertPoint(End);
}

void Lowerer::Impl::loop(const hir::Loop *S) {
  //   ┌─> cond ──true──> body ─> next ─┐      "do" enters at the body;
  //   │     └──false──> end            │      without a next, the body
  //   └────────────────────────────────┘      goes straight to cond
  bool IsDo = S->As == hir::Loop::Do, IsFor = S->As == hir::Loop::For;
  const char *Names[][3] = {{"while.cond", "while.body", "while.end"},
                            {"do.cond", "do.body", "do.end"},
                            {"for.cond", "for.body", "for.end"}};
  auto Named = [&](int Which) { return B.createBlock(Names[S->As][Which]); };
  Block Cond, Body;
  if (IsDo) {
    Body = Named(1);
    Cond = Named(0);
  } else {
    Cond = Named(0);
    Body = Named(1);
  }
  Block Next = IsFor ? B.createBlock("for.inc") : Cond;
  Block End = Named(2);
  B.setHint(Body, S->Hint);

  auto Test = [&] {
    B.setInsertPoint(Cond);
    if (S->Cond)
      B.branch(condition(S->Cond), Body, End);
    else
      B.jump(Body); // for (;;)
  };
  B.jump(IsDo ? Body : Cond);
  if (!IsDo)
    Test();

  B.setInsertPoint(Body);
  Loops.push_back({End, Next, Cleanups.size(), Cleanups.size()});
  run(S->Body);
  Loops.pop_back();
  branchTo(Next);

  if (IsDo)
    Test();
  if (IsFor) {
    B.setInsertPoint(Next);
    if (S->Next) {
      FullExpr Scope(*this);
      evaluate(S->Next);
    }
    B.jump(Cond);
  }
  B.setInsertPoint(End);
}

//===----------------------------------------------------------------------===//
// Variables
//===----------------------------------------------------------------------===//

void Lowerer::Impl::declare(const hir::Declare *D) {
  if (D->Static)
    return declareStatic(D);
  const VarDecl *V = D->V;
  QualType T = D->Ty;
  if (T->isReference()) {
    // A reference is bound once and never changes, so it needs no storage
    // of its own: the name simply stands for the address it was bound to.
    Locals[V] = bindVariable(V, D->Init, V->keepsTemporaries());
    describe(V, T, Locals[V]);
  } else {
    Value Slot = D->IsResult ? resultSlot(V, T) : varSlot(T, V);
    Locals[V] = Slot;
    describe(V, T, Slot);
    if (const ConstValue *C = D->Constant) {
      // Not computed again. It is not destroyed when the program runs: C++
      // destroys it while compiling (Sema::runConstant), and clang and gcc
      // leave it there.
      QualType Plain = T.withoutConst();
      if (isAggregate(T))
        B.copy(Slot, emitConstObject(C, Plain, V), Plain);
      else
        B.store(emitConstScalar(C, Plain, V), Slot, T);
      pushLocal(Slot, QualType(), V);
    } else {
      {
        // "for (x : f().items())": the temporaries of what is looped over
        // are destroyed with the hidden variable, after the loop.
        // "std::initializer_list<T> l = {...};" keeps its elements.
        FullExpr Scope(*this, V->keepsTemporaries());
        if (D->Init) {
          keep(D->Init);
          init(D->Init, Slot, T);
        } else {
          B.zero(Slot, T); // "T x{};"
        }
      }
      // Registered only now: the variable is destroyed only once its first
      // value is done.
      pushLocal(Slot, T, V);
    }
  }
  // "auto [a, b] = e;": like references, the names need no storage.
  for (const hir::Declare *Name : D->Names) {
    Locals[Name->V] = place(Name->Init);
    describe(Name->V, Name->Ty.getNonReferenceType(), Locals[Name->V]);
  }
}

void Lowerer::Impl::describe(const VarDecl *V, QualType T, Value Addr) {
  // "<range>", the hidden variable of a range-based for, and "[a, b]", what
  // a structured binding takes apart, are not names.
  char First = V->getName().empty() ? '<' : V->getName().front();
  if (First != '<' && First != '[')
    B.variable({V->getName(), T, V->getNameLoc(), 0, Addr.Id});
}

void Lowerer::Impl::declareStatic(const hir::Declare *D) {
  const VarDecl *V = D->V;
  const StaticLocalRef &S = *D->Static;
  // A value the compiler worked out is there when the program starts. A
  // constant is never destroyed (C++ destroys it while compiling); a
  // variable is from the first time control gets here, as in C++.
  if (!V->getName().starts_with("["))
    B.staticVariable({V->getName(), S.Ty, V->getNameLoc()}, S);
  bool Destroyed = S.Object && needsDestruction(S.Object) && !V->isConstexpr();
  if (S.Init && !Destroyed)
    return;
  Block Init = B.createBlock("static.init");
  Block Done = B.createBlock("static.end");
  B.branch(B.staticBegin(S), Init, Done);
  B.setInsertPoint(Init);
  Value Addr = B.staticAddr(S);
  if (!S.Init) {
    Cleanups.emplace_back().Static = &S;
    if (FullExpr Scope(*this); !D->Init)
      B.zero(Addr, S.Ty);
    else if (S.Ty->isReference() && S.Object) // the temporary it keeps alive
      init(cast<hir::Temp>(hir::wholeObject(D->Init))->Init, Addr, S.Object);
    else
      init(D->Init, Addr, S.Ty);
    Cleanups.pop_back();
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

/// The temporaries that live as long as what is made from E do so.
void Lowerer::Impl::keep(const hir::Expr *E) {
  hir::forEachKept(E, [&](const hir::Temp *T) { Kept.insert(T); });
}

Value Lowerer::Impl::bindVariable(const VarDecl *V, const hir::Expr *E,
                                  bool Keep) {
  const auto *T = dyn_cast<hir::Temp>(hir::wholeObject(E));
  if (!T) {
    FullExpr Scope(*this, Keep);
    keep(E);
    return place(E);
  }
  // The temporary lives as long as the reference: it is created and
  // destroyed like a local variable.
  QualType Object = T->Init->Ty;
  Value Slot = varSlot(Object, V);
  {
    FullExpr Scope(*this, Keep);
    keep(T->Init);
    init(T->Init, Slot, Object);
  }
  llvm::SaveAndRestore<std::pair<const hir::Expr *, Value>> Is(Made, {T, Slot});
  Value Bound = place(E);
  pushLocal(Slot, Object, V);
  return Bound;
}

//===----------------------------------------------------------------------===//
// Members
//===----------------------------------------------------------------------===//

void Lowerer::Impl::memberInits(const FunctionDecl *Ctor) {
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
      baseInit(Code->initOf(nullptr), ThisValue, R, VTTValue);
    else
      into(Code->initOf(nullptr), ThisValue);
    return;
  }
  // A union holds one member: the one the constructor names, or else the
  // one with a default value.
  const FieldDecl *Held = nullptr;
  if (R->isUnion())
    Held =
        Code->Inits.empty() ? R->getDefaultUnionMember() : Code->Inits.back().F;
  buildParts(
      R, R->getType(), ThisValue,
      // The virtual bases first, by the object as a whole (spec §5.7).
      [&](const RecordDecl *V, Value Addr) {
        const hir::Expr *Init = nullptr;
        for (const hir::Body::MemberInit &I : Code->Inits)
          if (I.F->isVirtualBase() && RecordDecl::classOf(I.F) == V)
            Init = I.Init;
        FullExpr Scope(*this);
        if (V->hasVirtualBases())
          baseInit(Init, Addr, V, vttForVirtualBase(V));
        else if (Init)
          into(Init, Addr);
        else
          emitDefaultInit(Addr, V->getType());
      },
      [&](const FieldDecl *F, Value Addr) {
        // The value comes from the member initializer list, else from the
        // member's default, else from its type's default constructor.
        const hir::Expr *Init = Code->initOf(F);
        // An anonymous union may hold no member.
        if (F->getAnonymousUnion() && !Init && !F->getDefaultInit())
          return;
        FullExpr Scope(*this);
        if (Value VTT = vttIfNeeded(F)) {
          baseInit(Init, Addr, RecordDecl::classOf(F), VTT);
          return;
        }
        if (R->isUnion()) // the member it holds from now on
          B.begin(Addr, F->getType());
        if (Init)
          init(Init, Addr, F->getType());
        else if (F->getDefaultInit())
          emitDefaultMemberInit(R, F, ThisValue, Addr, Ctor->getNameLoc(),
                                /*Fresh=*/true, Ctor);
        else
          emitDefaultInit(Addr, F->getType());
      },
      [&](const FieldDecl *F) { return !R->isUnion() || F == Held; });
}

// Only a constructor can make a base with virtual bases, in its version
// for a base: an object of the class made some other way (a function that
// returns one, "c ? B{1} : B{2}") is a whole object, with the virtual bases
// in it. So such a value is made in a temporary and moved in, as gcc and
// clang do (CWG2403); C++17's "the value is built in place" cannot apply.
void Lowerer::Impl::baseInit(const hir::Expr *Init, Value Addr,
                             const RecordDecl *R, Value VTT) {
  if (!Init) {
    emitCallTo(R->getDefaultConstructor(), {Addr}, /*Virtual=*/false, VTT);
    return;
  }
  AtLoc Here(B, Init->Loc);
  if (const auto *C = dyn_cast<hir::Construct>(Init)) {
    llvm::SmallVector<Value, 8> Args{Addr};
    constructArgs(C, Args);
    emitCallTo(C->Ctor, Args, /*Virtual=*/false, VTT);
    return;
  }
  if (const auto *C = dyn_cast<hir::Copy>(Init)) {
    emitCopyOrMove(Addr, place(C->Place), C->Ty, C->IsMove, VTT);
    return;
  }
  Value Whole = tempSlot(Init->Ty, "tmp");
  into(Init, Whole);
  pushTemporary(Whole, Init->Ty);
  emitCopyOrMove(Addr, Whole, R->getType(), /*IsMove=*/true, VTT);
}
