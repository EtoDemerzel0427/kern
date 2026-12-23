#ifndef KERN_LOWER_LOWERIMPL_H
#define KERN_LOWER_LOWERIMPL_H

// The inside of the Lowerer. Lower.cpp reads the syntax tree and its
// BodyInfo; LowerTyped.cpp reads the typed tree (hir/Hir.h). What they
// share, which knows nothing of either, is storage, destruction and
// copying.

#include "lower/Lower.h"

#include "ast/ASTContext.h"
#include "ast/BodyInfo.h"
#include "ast/Decl.h"
#include "ast/Expr.h"
#include "ast/Stmt.h"
#include "ast/Subobjects.h"
#include "ast/Type.h"
#include "hir/Hir.h"
#include "llvm/ADT/DenseMap.h"
#include "llvm/ADT/SmallPtrSet.h"
#include "llvm/ADT/SmallVector.h"
#include "llvm/Support/Casting.h"
#include "llvm/Support/SaveAndRestore.h"

namespace kern {

using kir::Block;
using kir::Op;
using kir::Value;
using llvm::cast;
using llvm::dyn_cast;
using llvm::isa;

/// Gives the instructions emitted while it lives the location of the
/// code they come from (kir::Function::getLoc).
struct AtLoc {
  AtLoc(kir::Builder &B, llvm::SMLoc L) : B(B), Saved(B.getLoc()) {
    if (L.isValid())
      B.setLoc(L);
  }
  ~AtLoc() { B.setLoc(Saved); }
  kir::Builder &B;
  llvm::SMLoc Saved;
};
/// Whether creating an object of type T without a value runs nothing:
/// C++'s trivial default constructor.
bool hasTrivialDefaultConstructor(QualType T);
/// Whether assigning an object of class R copies its bytes and runs
/// nothing: C++'s trivial copy and move assignment.
bool hasTrivialAssignment(const RecordDecl *R);

class Lowerer::Impl {
public:
  /// Lower from the typed trees.
  bool UseTyped = false;

  Impl(ASTContext &Ctx, const llvm::SourceMgr &SM)
      : Ctx(Ctx), SM(SM), Bool(Ctx.getBoolType()), Int32(Ctx.getInt32Type()),
        Int64(Ctx.getBuiltinType(BuiltinTypeKind::Int64)) {}

  /// The use of default code being lowered, as Sema::UseSite: where
  /// std::source_location says it is, and the code whose record has what
  /// the use computed (BodyInfo::usedDefaultOf).
  struct UseSite {
    llvm::SMLoc Loc;
    const FunctionDecl *Fn = nullptr;
    const RecordDecl *Implicit = nullptr;
    const BodyInfo *Root = nullptr;
    const hir::Body *Code = nullptr;
  };
  /// For the next constant (Lowerer::setUseSite).
  UseSite NextSite;

  std::unique_ptr<kir::Function> lower(const FunctionDecl *F,
                                       const BodyInfo &FunctionInfo);
  std::unique_ptr<kir::Function> lowerConstant(const Expr *E,
                                               const hir::Expr *Typed,
                                               QualType T, const BodyInfo &I,
                                               const FunctionDecl *Context,
                                               const Expr *&Culprit);
  std::unique_ptr<kir::Function> lowerDefault(QualType T,
                                              const FunctionDecl *Context,
                                              llvm::SMLoc Loc);
  std::unique_ptr<kir::Function> lowerDestroy(QualType T,
                                              const FunctionDecl *Context,
                                              llvm::SMLoc Loc);
  std::unique_ptr<kir::Function> lowerGlobalExit(const VarDecl *V);

private:
  /// Lowering a constant expression: names that have no value while
  /// compiling are noted instead of lowered.
  bool ConstantMode = false;

  //===--- Default code (Sema::useDefault) --------------------------------===//

  UseSite CurSite;
  /// Where the next emitCallTo is for the default arguments it uses, if
  /// not at the builder's location (CallExpr::getSiteLoc).
  llvm::SMLoc CallSiteLoc;
  /// Inside code that only runs while compiling: the branch of "if
  /// consteval" that does, or the default arguments of a call of an
  /// immediate function.
  unsigned CompileTimeBranch = 0;
  /// While default code is lowered for a use at Loc. Default code inside
  /// it is part of the same use; a constructor (Fresh) starts its own,
  /// that of Fn, or of the one the compiler would write for Implicit.
  struct SiteScope {
    SiteScope(Impl &L, llvm::SMLoc Loc, bool Fresh = false,
              const FunctionDecl *Fn = nullptr,
              const RecordDecl *Implicit = nullptr)
        : L(L), Saved(L.CurSite) {
      if (Fresh || !L.CurSite.Loc.isValid())
        L.CurSite = {Loc, Fresh ? Fn : L.CurDecl, Implicit,
                     L.Info ? L.Info->whole() : nullptr, L.Code};
    }
    ~SiteScope() { L.CurSite = Saved; }
    Impl &L;
    UseSite Saved;
  };
  /// The record to lower default code D (a parameter or member), written
  /// with record Written, by: that of this use, which has what it
  /// computed, if there is one.
  const BodyInfo *usedDefault(const Decl *D, const BodyInfo *Written) const {
    if (CurSite.Root)
      if (const BodyInfo *U = CurSite.Root->usedDefaultOf(CurSite.Loc, D))
        return U;
    // Sema computes every use in code that runs in the program; code
    // that only runs while compiling computes it as it runs.
    assert((ConstantMode || CompileTimeBranch ||
            (CurDecl && (CurDecl->isImmediate() ||
                         CurDecl->getCanonical()->isImmediate())) ||
            !(llvm::isa<ParamDecl>(D)
                  ? llvm::cast<ParamDecl>(D)->isComputedPerUse()
                  : llvm::cast<FieldDecl>(D)->isComputedPerUse())) &&
           "a use of default code that computes something was not computed");
    return Written;
  }
  /// The same for the typed tree.
  const hir::Body *usedDefaultCode(const Decl *D,
                                   const hir::Body *Written) const {
    if (CurSite.Code)
      if (const hir::Body *Use = CurSite.Code->usedDefault(CurSite.Loc, D))
        return Use;
    return Written;
  }
  /// __builtin_source_location() at At: the address of a constant
  /// std::source_place for the use of default code it is in, or else for
  /// At.
  Value emitSourceLocation(llvm::SMLoc At, QualType PlaceTy);
  /// How std::source_location::function_name names F: "geom::Shape::area"
  /// (spec §10). The constructor the compiler would write for Implicit is
  /// "Point::Point".
  std::string sourceFunctionName(const FunctionDecl *F,
                                 const RecordDecl *Implicit) const;
  const Expr *NotConstant = nullptr;
  /// The expression being lowered, innermost.
  const Expr *CurExpr = nullptr;
  Value notConstant(const Expr *E) {
    if (!NotConstant)
      NotConstant = E;
    return B.constNull();
  }
  /// In a constant expression: the address of variable or parameter D of
  /// the code around it, an object the computation can name but not read
  /// (C++23 P2280); for a reference, the object it is bound to. Null if D
  /// is neither.
  Value emitUnknown(const Decl *D) {
    QualType T;
    if (const auto *P = dyn_cast<ParamDecl>(D))
      T = P->getType();
    else if (const auto *V = dyn_cast<VarDecl>(D))
      T = Info->var(V).Ty;
    if (!T)
      return Value();
    if (T->isReference())
      return B.unknown(
          {kir::UnknownRef::Reference, D, T->getReferent().withoutConst()});
    return B.unknown({kir::UnknownRef::Object, D, T.withoutConst()});
  }
  /// The address of local variable or parameter D: its storage, or in a
  /// constant expression an unknown object.
  Value emitLocalAddress(const Decl *D) {
    if (Value Addr = Locals.lookup(D))
      return Addr;
    return ConstantMode ? emitUnknown(D) : Value();
  }
  void resetFunctionState() {
    CurSite = UseSite();
    CompileTimeBranch = 0;
    VTTValue = Value();
    DefaultInitClass = nullptr;
    Locals.clear();
    Cleanups.clear();
    Temporaries.clear();
    Loops.clear();
    ExitFunctions.clear();
    ConditionalDepth = 0;
  }

  //===--- Types ----------------------------------------------------------===//

  /// Whether values of this type live in memory rather than being passed
  /// around as values. Scalars are computed as values (emitRValue). Class
  /// objects are instead built directly in the storage they are meant for
  /// (emitAggregate), which is how clang does it too.
  static bool isAggregate(QualType T) { return T->isRecord(); }

  //===--- Functions and statements ---------------------------------------===//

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
  /// "static T x = e;": initializes x the first time control gets here.
  void emitStaticLocal(const VarDecl *V);
  /// Static local variable V as the current function names it: one of its
  /// own, or in a lambda, one of an enclosing function.
  StaticLocalRef staticRef(const VarDecl *V) const;
  /// The address of the object static local variable V names.
  Value emitStaticAddress(const VarDecl *V);
  /// The member of the object at Object that a name of a structured
  /// binding stands for.
  Value emitBound(Value Object, const BindingInfo &Bound);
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
    Value Addr;
    QualType Ty;
    /// For a temporary created in code that may not run ("a ? T{} : b"):
    /// the address of a bool that says at run time whether it was created.
    /// No value otherwise.
    Value Flag;
    /// Not zero for a member of an object that is still being built,
    /// "T{a, b}" after a and before b: it is destroyed only if the
    /// function returns before the object is complete, which "try" in b
    /// can do. The number says which object.
    unsigned Partial = 0;
    /// For a base with virtual bases, in a destructor: the part of the
    /// VTT its destructor gets, which then leaves its virtual bases alone.
    Value VTT = Value();
    /// A slot whose object ends here, after it is destroyed (kir::Op::End):
    /// Addr for a variable or a temporary in a slot of its own. No value
    /// for a part of an object.
    Value Storage = Value();
    /// For a variable: where it is declared, which is where a message
    /// about destroying it at the end of its scope points.
    llvm::SMLoc Loc = llvm::SMLoc();
  };
  static bool needsDestruction(QualType T) {
    T = getBaseElementType(T);
    return T->isRecord() && T->getRecordDecl()->needsDestruction();
  }
  /// Runs the destructor of the object at Addr, or, for a class without
  /// one, the destructors of its members; for an array, those of its
  /// elements, the last first.
  void emitDestroy(Value Addr, QualType T, Value VTT = Value());
  void emitCleanup(const Cleanup &C);
  /// Calls Each with the address of each of Count objects of type Elem
  /// that follow one another from First, the last first if Reverse. Many
  /// of them make a loop.
  void forEachElement(Value First, QualType Elem, uint64_t Count,
                      bool Reverse, llvm::function_ref<void(Value)> Each);
  /// The same for the elements of the array of type T at Array.
  void forEachElementOf(Value Array, QualType T, bool Reverse,
                        llvm::function_ref<void(Value)> Each) {
    if (T->getArraySize() != 0)
      forEachElement(B.decay(Array, T), T->getElementType(),
                     T->getArraySize(), Reverse, Each);
  }
  /// Each with the addresses of the elements in the same places in the
  /// arrays of type T at To and From.
  void forEachElementPair(Value To, Value From, QualType T,
                          llvm::function_ref<void(Value, Value)> Each) {
    if (T->getArraySize() == 0)
      return;
    QualType Elem = T->getElementType();
    Value ToFirst = B.decay(To, T), FromFirst = B.decay(From, T);
    forEachElement(ToFirst, Elem, T->getArraySize(), false, [&](Value A) {
      Value Distance = B.ptrDiff(A, ToFirst, Elem);
      Each(A, B.offset(FromFirst, Distance, Elem));
    });
  }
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
  /// Registers a temporary that was just created. With OwnsStorage, Addr
  /// is a slot of its own (tempSlot), whose object ends with it.
  void pushTemporary(Value Addr, QualType T, bool OwnsStorage = true);
  /// Registers the end of the object of variable V at the end of its
  /// scope, after it is destroyed if it needs that.
  void pushLocal(Value Slot, QualType T, const VarDecl *V) {
    Cleanups.push_back({Slot, T, {}, 0, {}, Slot, V->getNameLoc()});
  }
  /// Storage for variable V, which says where V is declared.
  Value varSlot(QualType T, const VarDecl *V) {
    AtLoc Here(B, V->getNameLoc());
    return B.slot(T, V->getName());
  }
  /// Storage for a temporary object.
  Value tempSlot(QualType T, llvm::StringRef Name) {
    return B.slot(T, Name, /*ZeroOnEntry=*/false, /*Temporary=*/true);
  }
  /// A full expression: a whole expression statement, initializer or
  /// condition. Temporaries created while it is evaluated are destroyed
  /// when it ends, as in C++.
  struct FullExpr {
    /// With Keep the temporaries are not destroyed here: they become
    /// locals of the scope the expression is in.
    explicit FullExpr(Lowerer::Impl &L, bool Keep = false)
        : L(L), Mark(L.Temporaries.size()), Keep(Keep) {}
    ~FullExpr() {
      if (Keep)
        L.Cleanups.append(L.Temporaries.begin() + Mark, L.Temporaries.end());
      else
        for (size_t I = L.Temporaries.size(); I-- > Mark;)
          L.emitCleanup(L.Temporaries[I]);
      L.Temporaries.truncate(Mark);
    }
    Lowerer::Impl &L;
    size_t Mark;
    bool Keep;
  };
  /// Evaluates a condition as a full expression.
  Value emitCondition(const Expr *E) {
    FullExpr Scope(*this);
    return emitRValue(E);
  }

  /// What a call instruction to a function that returns Ret gives back:
  /// nothing for a class, which is built at the address passed first, and
  /// an address for a reference.
  QualType callValueType(QualType Ret) const {
    if (kir::passedByAddress(Ret))
      return Ctx.getVoidType();
    if (Ret->isReference())
      return QualType();
    return Ret;
  }
  /// Whether F returns its result through an address the caller passes.
  static bool returnsIndirectly(const FunctionDecl *F) {
    return kir::Convention::of(F).ResultAddr;
  }
  /// Jumps to Target unless the current block already ended in a return,
  /// break or continue.
  void branchTo(Block Target) {
    if (!B.hasTerminator())
      B.jump(Target);
  }
  /// Code after a return, break or continue can never run but still has to
  /// go somewhere. It goes into a block nothing jumps to, which no reader
  /// of the function ever gets to.
  void startDeadBlock() { B.setInsertPoint(B.createBlock("dead")); }

  //===--- The typed tree (LowerTyped.cpp) --------------------------------===//

  /// What is being lowered; null for code that is only of a declaration,
  /// such as what destroys a variable at exit.
  const hir::Body *Code = nullptr;
  /// Statements (LowerStmt.cpp).
  void run(const hir::Stmt *S);
  void choose(const hir::If *S);
  void select(const hir::Switch *S);
  void loop(const hir::Loop *S);
  /// Evaluates a condition as a full expression.
  Value condition(const hir::Expr *E);
  void declare(const hir::Declare *D);
  /// "static T x = e;": initializes x the first time control gets here.
  void declareStatic(const hir::Declare *D);
  /// The start of a constructor: gives every member its first value, in
  /// declaration order.
  void memberInits(const FunctionDecl *Ctor);
  /// Initializes the base of class R at Addr, which has virtual bases,
  /// with Init (its default constructor if null) and VTT, the part of the
  /// VTT for it.
  void baseInit(const hir::Expr *Init, Value Addr, const RecordDecl *R,
                Value VTT);
  /// The three things there are to do with an expression: take the number
  /// or pointer it is, take the address of the object it names, or make
  /// the object it is at Dest. A place that is assigned to makes the union
  /// members on the way to it active.
  Value value(const hir::Expr *E);
  Value place(const hir::Expr *E, bool Assigned = false);
  Value local(const hir::Local *E);
  void into(const hir::Expr *E, Value Dest);
  Value evaluate(const hir::Expr *E) {
    return E->isPlace() ? place(E) : value(E);
  }
  /// Gives an object, a member or an element of type T its first value.
  void init(const hir::Expr *E, Value Dest, QualType T);
  Value argument(const hir::Expr *E);
  Value call(const hir::Call *E, Value Dest = {});
  Value callPointer(const hir::CallPointer *E, Value Dest = {});
  Value builtin(const hir::Builtin *E);
  const hir::Expr *allButLast(const hir::Sequence *E);
  Value assign(const hir::Assign *E, bool WantAddress);
  Value step(const hir::Step *E, bool WantAddress);
  Value choose(const hir::Cond *E, QualType T,
               llvm::function_ref<Value(const hir::Expr *)> Branch);
  void aggregate(const hir::Aggregate *E, Value Dest);
  void list(const hir::List *E, Value Dest);
  /// "T& r = e;": what r stands for.
  Value bindVariable(const VarDecl *V, const hir::Expr *E, bool Keep);
  /// The temporaries that live as long as the variable being created:
  /// those a reference in it is bound to.
  void keep(const hir::Expr *Bound);
  static const hir::Expr *wholeObject(const hir::Expr *E);
  void keepMembers(const hir::Expr *E);
  llvm::SmallPtrSet<const hir::Expr *, 2> Kept;
  /// The temporary a reference variable is bound to, already made.
  std::pair<const hir::Expr *, Value> Made;

  //===--- Expressions ----------------------------------------------------===//

  /// Evaluates E and returns its value. If E names an object, this reads it.
  Value emitRValue(const Expr *E);
  /// The same before any implicit conversion of E is applied.
  Value emitOwnRValue(const Expr *E);
  /// Evaluates E, which must name an object, and returns the object's
  /// address.
  Value emitLValue(const Expr *E);
  /// Evaluates E, of class type, and leaves the result in the storage at
  /// Dest.
  void emitAggregate(const Expr *E, Value Dest);
  /// The address of the object E denotes. If E is a temporary of class
  /// type, it is first evaluated into a fresh stack slot.
  Value emitObjectAddress(const Expr *E);
  /// Initializes the storage at Dest from E, whatever kind of type T is.
  void emitInit(const Expr *E, Value Dest, QualType T);
  /// Gives the storage at Dest the value an object of type T has when no
  /// initializer is written for it.
  /// FromList: an object "T{...}" leaves out, made as from "{}" there,
  /// at its '}': the default values of a class without constructors are
  /// then part of that initialization, not of the constructor the
  /// compiler would write.
  void emitDefaultInit(Value Dest, QualType T, llvm::SMLoc FromList = {});
  /// A value worked out while compiling: that of local constant V, or
  /// with V null of an immediate invocation. As a value of type T, which
  /// is not a class; nothing for void.
  Value emitConstScalar(const ConstValue *C, QualType T, const VarDecl *V);
  /// The same for a class: the object, in read-only data, as clang does
  /// it. Its address.
  Value emitConstObject(const ConstValue *C, QualType T, const VarDecl *V);
  /// What an immediate invocation that gives a reference was computed
  /// to: the address of an object that lives as long as the program.
  Value emitConstAddress(const ConstValue *C, QualType Referent);
  void emitInitList(const InitListExpr *E, Value Dest);
  /// "T x = {1, 2, 3};" (spec §3.2 ③): the elements in an array on the
  /// stack, which dies with the full expression, a std::initializer_list
  /// that views them, and the constructor called with it.
  void emitBracedList(const InitListExpr *E, const ListInit &L, Value Dest);
  /// Site and Fresh: for the default value of a member, as for
  /// emitDefaultMemberInit.
  void emitUnionInit(const RecordDecl *R, const Expr *Given, Value Dest,
                     llvm::SMLoc Site, bool Fresh, size_t Member = 0);
  /// Initializes member F of an object of class R, at Addr, from the
  /// default written for it in the class.
  /// A lambda (spec §6): its closure object, built in Dest member by
  /// member from what it captures.
  void emitLambda(const LambdaExpr *E, Value Dest);
  /// Inside the operator() of a lambda: the address of the object the
  /// capture F holds, or refers to.
  Value emitCaptured(const FieldDecl *F) {
    const RecordDecl *R = CurDecl->getParent();
    Value Addr = B.field(ThisValue, R->getType(), F->getIndex());
    const ClosureCapture *C = R->getClosure()->find(F);
    if (C && C->TheKind == ClosureCapture::Ref)
      return B.load(Addr, F->getType());
    return Addr;
  }
  /// The address of the object a member named on its own belongs to:
  /// 'this', or inside a lambda the object it captured.
  Value emitImplicitObject() {
    if (!ThisValue)
      return notConstant(CurExpr);
    const RecordDecl *R = thisClass();
    const ClosureInfo *C = R ? R->getClosure() : nullptr;
    if (!C)
      return ThisValue;
    const FieldDecl *F = C->ThisField;
    Value Addr = B.field(ThisValue, R->getType(), F->getIndex());
    // "[this]" holds the pointer, "[*this]" a copy of the object.
    return F->getType()->isPointer() ? B.load(Addr, F->getType()) : Addr;
  }
  /// The default value of member F of R, at Addr in the object at Object,
  /// for the use of it at Site: by constructor Ctor (Fresh), by the one
  /// the compiler would write (Fresh without Ctor), or by an aggregate
  /// initialization.
  void emitDefaultMemberInit(const RecordDecl *R, const FieldDecl *F,
                             Value Object, Value Addr, llvm::SMLoc Site,
                             bool Fresh, const FunctionDecl *Ctor = nullptr);
  /// While a default member initializer of this class is lowered: the
  /// class whose object ThisValue is, in place of the function's own.
  const RecordDecl *DefaultInitClass = nullptr;
  /// The class of the object a member named on its own belongs to, before
  /// a lambda's capture of 'this' is followed. Null in a constant
  /// expression outside every function: there is no object there.
  const RecordDecl *thisClass() const {
    if (DefaultInitClass)
      return DefaultInitClass;
    return CurDecl ? CurDecl->getParent() : nullptr;
  }
  /// Initializes the raw storage at Dest as a copy of the object at Src,
  /// or by moving from it: with the class's copy or move constructor if it
  /// wrote one, member by member if the constructor is the compiler's, or
  /// as plain bytes if nothing in the class needs more than that.
  /// VTT: for a base with virtual bases, the part of the VTT for it; the
  /// version of the constructor for a base runs (spec §5.7).
  void emitCopyOrMove(Value Dest, Value Src, QualType T, bool IsMove,
                      Value VTT = Value());
  /// One member or element: a class with emitCopyOrMove, anything else
  /// by loading and storing it.
  void copyOrMoveOne(Value To, Value From, QualType T, bool IsMove,
                     Value VTT = Value()) {
    // Of a reference member, the address it holds is copied: the new one
    // is bound to the same object.
    if (T->isReference())
      T = Ctx.getPointerType(T->getReferent());
    if (T->isArray())
      forEachElementPair(To, From, T, [&](Value ToElem, Value FromElem) {
        copyOrMoveOne(ToElem, FromElem, T->getElementType(), IsMove);
      });
    else if (isAggregate(T))
      emitCopyOrMove(To, From, T, IsMove, VTT);
    else
      B.store(B.load(From, T), To, T);
  }
  /// The object variable V at namespace scope or of a class names.
  Value emitGlobalAddress(const VarDecl *V);
  Value emitMemberAddress(const MemberExpr *E);
  /// "p->m": the pointer to the object, and its type.
  Value emitArrow(const MemberExpr *E);
  QualType arrowType(const MemberExpr *E) const {
    llvm::ArrayRef<const FunctionDecl *> Chain = Info->arrowChainOf(E);
    return Chain.empty()
               ? typeOf(E->getBase())
               : Chain.back()->getReturnType().getNonReferenceType();
  }
  /// "u.m = x" and "u.s.k = x" make the union members on the left the ones
  /// their unions hold, when their types have a trivial default
  /// constructor (C++ [class.union]/6): the member accesses to watch for
  /// while the left side is emitted, and what was found.
  llvm::SmallPtrSet<const Expr *, 2> AssignedMembers;
  llvm::SmallVector<std::tuple<Value, QualType, unsigned>, 2> Activations;
  /// Emits the address of the left side of an assignment, noting the
  /// union members it makes active; emitActivations then makes them so,
  /// once the right side is computed too.
  Value emitAssignedAddress(const Expr *LHS);
  void emitActivations();
  /// "S s{f()};" where f() gives a temporary that a reference member of s is
  /// bound to: it lives as long as s ([class.temporary]/6), not just to
  /// the end of the full expression. These are the expressions that make
  /// such temporaries in the initializer being emitted.
  llvm::SmallPtrSet<const Expr *, 2> ExtendedTemporaries;
  void findExtendedTemporaries(const Expr *E) {
    Info->forEachExtendedByMember(
        E, [&](const Expr *Temp) { ExtendedTemporaries.insert(Temp); });
  }
  /// Has the temporary that E made at Temp destroyed when its time comes:
  /// with the locals of the scope if it is one of those above.
  void ownTemporary(const Expr *E, Value Temp);
  /// Cleanup::Flag for a temporary of type T that was just made: none if
  /// the code that makes it always runs.
  Value madeFlag(QualType T);
  /// The address a reference bound to E holds: the object E names, or a
  /// temporary made to hold E's value.
  Value emitReferenceBinding(const Expr *E);
  /// The value an object of scalar type T has when it is zero.
  Value emitZeroValue(QualType T);

  Value emitCompleteObject(Value P, QualType T);
  Value emitStaticPointerCast(Value P, QualType From, QualType T);
  Value emitUnary(const UnaryExpr *E);
  Value emitIncDec(const UnaryExpr *E, bool WantAddress);
  Value emitBinary(const BinaryExpr *E);
  Value emitAssignment(const BinaryExpr *E, bool WantAddress);
  Value emitLogical(const BinaryExpr *E);
  Value emitConditional(const ConditionalExpr *E);
  /// Dest receives the result of a call that returns a class; it has no
  /// value for every other call.
  Value emitCall(const CallExpr *E, Value Dest = {});
  Value emitBuiltinCall(const BuiltinCallExpr *E);
  /// std::destroy_at(Ptr).
  void emitDestroyAt(Value Ptr, QualType T);
  /// std::bit_cast E: its result, made in the storage at Dest.
  void emitBitCast(const BuiltinCallExpr *E, Value Dest);
  /// Evaluates the arguments of a call to F, left to right, and appends
  /// them to Out.
  /// "fp(x)": a call through a function pointer.
  Value emitIndirectCall(const CallExpr *E, Value Dest);
  void emitCallArgs(llvm::ArrayRef<QualType> Params,
                    llvm::ArrayRef<Expr *> Args,
                    llvm::SmallVectorImpl<Value> &Out);
  void emitCallArgs(const FunctionDecl *F, llvm::ArrayRef<Expr *> Args,
                    llvm::SmallVectorImpl<Value> &Out);
  /// An operator applied to an object of class type: a call to the
  /// operator function semantic analysis chose. Dest is as for emitCall.
  Value emitOverloadedOperator(const Expr *E, Value Dest = {});
  /// Assigns the object at Src to the one at Dest with the copy or move
  /// assignment operator of their class.
  void emitAssign(Value Dest, Value Src, QualType T, bool IsMove);
  /// E where it is handed to an 'implicit' constructor or to a conversion
  /// operator (spec §5.2). Dest is as for emitCall. Returns what the call
  /// instruction gives: an address if the function returns a reference.
  Value emitUserConversion(const Expr *E, const UserConversion &C,
                           Value Dest = {});
  /// "try e": returns the address of the value, after the code that
  /// returns from the function if there is none.
  Value emitTry(Value Object, const TryInfo &T);
  /// The address of the part of the object at Object, of class From,
  /// that is its base To (From itself, or a class it derives from).
  Value emitBaseAddress(Value Object, const RecordDecl *From,
                        const RecordDecl *To);
  /// The address of member F of the object at Object, of class R; F may
  /// be a member of a base of R.
  Value emitFieldOf(Value Object, const RecordDecl *R, const FieldDecl *F,
                    const RecordDecl *Naming = nullptr);
  /// The address of the object of class Derived that the base at Base,
  /// of class To, is in.
  Value emitDerivedAddress(Value Base, const RecordDecl *Derived,
                           const RecordDecl *To);
  /// A pointer converted between a class and one of its bases, either
  /// way. A base other than the first is elsewhere than the start of the
  /// object, and a null pointer stays null.
  Value emitClassPointerConversion(Value P, const RecordDecl *From,
                                   const RecordDecl *To);
  /// The address a member function F is called with when the object is
  /// at Object and of class R: that of the base of R that F belongs to.
  Value emitThisFor(Value Object, const RecordDecl *R, const FunctionDecl *F,
                    const RecordDecl *Naming = nullptr) {
    if (Naming && R) {
      Object = emitBaseAddress(Object, R, Naming);
      R = Naming;
    }
    return F->getParent() && R ? emitBaseAddress(Object, R, F->getParent())
                               : Object;
  }
  /// The class of what emitImplicitObject gives.
  const RecordDecl *implicitObjectClass() const {
    const RecordDecl *R = thisClass();
    if (const ClosureInfo *C = R ? R->getClosure() : nullptr)
      return C->Owner;
    return R;
  }
  /// While the members of an object of class R at Object are created in
  /// order: before member I, the object becomes one of class R for calls
  /// of virtual functions, once its base is made (spec §5.7). I is the
  /// number of members for the point after the last one.
  void emitVPtrBefore(const RecordDecl *R, Value Object, size_t I) {
    if (!R->isDynamic() || I != R->getVPtrPosition())
      return;
    // In the version of a constructor for a base, the tables come from
    // the VTT.
    if (BaseVariant && CurDecl->getParent() == R && Object.Id == ThisValue.Id)
      B.setVPtrVTT(Object, R->getType(), VTTValue);
    else
      B.setVPtr(Object, R->getType());
  }
  /// Runs a constructor on the raw storage at Dest; with VTT, its version
  /// for a base (emitCallTo).
  void emitConstructorCall(const FunctionDecl *Ctor, Value Dest,
                           llvm::ArrayRef<Expr *> Args, Value VTT = Value());
  /// The call instruction itself. This is the one place a function is
  /// referred to, so it is also where a function made from a template is
  /// found to be needed. VTT is given for a constructor or destructor of
  /// a class with virtual bases run on a base of a bigger object: the
  /// part of the VTT for that base, and its version for a base runs.
  Value emitCallTo(const FunctionDecl *F, llvm::ArrayRef<Value> Args,
                   bool Virtual = false, Value VTT = Value());
  /// Initializes the base of class R at Addr, which has virtual bases,
  /// from Init (its default constructor if null), with VTT, the part of
  /// the VTT for it.
  void emitBaseInit(const Expr *Init, Value Addr, const RecordDecl *R,
                    Value VTT);

  /// The operation itself, once both operands are values.
  Value emitBinaryOp(BinaryOp Op, Value L, Value R, QualType LT, QualType RT);
  /// Pointer plus or minus a number of elements.
  Value emitPointerOffset(Value Ptr, QualType PtrTy, Value Index,
                          QualType IndexTy, bool Negate);
  Value emitConversion(Value V, QualType From, QualType To);

  //===--- What semantic analysis found out -------------------------------===//

  QualType typeOf(const Expr *E) const { return Info->typeOf(E); }
  bool isLValue(const Expr *E) const { return Info->isLValue(E); }
  bool isXValue(const Expr *E) const { return Info->isXValue(E); }
  bool isGLValue(const Expr *E) const { return Info->isGLValue(E); }
  const Decl *declOf(const DeclRefExpr *E) const { return Info->declOf(E); }
  const Decl *memberOf(const MemberExpr *E) const { return Info->memberOf(E); }
  const FunctionDecl *calleeOf(const CallExpr *E) const {
    return Info->calleeOf(E);
  }
  const FunctionDecl *operatorOf(const Expr *E) const {
    return Info->operatorOf(E);
  }
  const FunctionDecl *constructorOf(const InitListExpr *E) const {
    return Info->constructorOf(E);
  }
  bool isCopy(const InitListExpr *E) const { return Info->isCopy(E); }
  /// The arguments with every "pattern..." written out (spec §8.5).
  template <typename ExprT> llvm::ArrayRef<Expr *> argsOf(const ExprT *E) const {
    return Info->argsOf(E, E->getArgs());
  }
  /// What a fold with an operator was written out as.
  const Expr *foldOf(const Expr *E) const { return Info->expansionOf(E)[0]; }
  template <typename LiteralT> auto valueOf(const LiteralT *E) const {
    return Info->valueOf(E);
  }
  llvm::StringRef bytesOf(const StringLiteral *E) const {
    return Info->bytesOf(E);
  }

  ASTContext &Ctx;
  const llvm::SourceMgr &SM;
  /// The record of the code the expression being lowered belongs to.
  const BodyInfo *Info = nullptr;
  kir::Builder B;
  QualType Bool, Int32, Int64;

  /// The address of every local variable and parameter of the current
  /// function.
  llvm::DenseMap<const Decl *, Value> Locals;
  const FunctionDecl *CurDecl = nullptr;
  /// The address the result of the current function is built at, if it
  /// returns a class.
  Value ResultAddr;
  /// The 'this' pointer of the member function being emitted.
  Value ThisValue;
  /// In a constructor or destructor of a class with virtual bases:
  /// whether this is its version for a base of a bigger object, which
  /// leaves the virtual bases alone and takes the part of the VTT for it
  /// (spec §5.7, Subobjects.h).
  bool BaseVariant = false;
  Value VTTValue;
  /// The part of the VTT for base member F of class R, which has virtual
  /// bases, in an object of class R that has VTT as its part (null for a
  /// whole object of class R).
  Value vttOfBase(const RecordDecl *R, Value VTT, const FieldDecl *F) {
    if (VTT)
      return B.offset(VTT, B.constInt(Int64, getSubVTTIndex(R, F)),
                      Ctx.getPointerType(Ctx.getVoidType()));
    SubobjectGraph G(R);
    return B.vtt(R->getType(), getVTTIndex(G, G.baseOf(0, F)));
  }
  /// The same for virtual base V of a whole object of class R.
  Value vttOfVirtualBase(const RecordDecl *R, const RecordDecl *V) {
    SubobjectGraph G(R);
    return B.vtt(R->getType(), getVTTIndex(G, G.virtualBase(V)));
  }
  /// The two for the class of the current constructor or destructor.
  Value vttForBase(const FieldDecl *F) {
    return vttOfBase(CurDecl->getParent(), BaseVariant ? VTTValue : Value(),
                     F);
  }
  Value vttForVirtualBase(const RecordDecl *V) {
    return vttOfVirtualBase(CurDecl->getParent(), V);
  }
  /// For member F of the current constructor's class: vttForBase if F is
  /// a base with virtual bases of its own, which is built with the VTT;
  /// nothing otherwise.
  Value vttIfNeeded(const FieldDecl *F) {
    const RecordDecl *Base = F->isBase() ? RecordDecl::classOf(F) : nullptr;
    return Base && Base->hasVirtualBases() ? vttForBase(F) : Value();
  }
  /// The address of base member F of class R in the object at Object.
  Value emitBaseField(Value Object, const RecordDecl *R, const FieldDecl *F) {
    return F->isVirtualBase() ? B.vbase(Object, R->getType(), F->getIndex())
                              : B.field(Object, R->getType(), F->getIndex());
  }
  /// Through members and bases, outermost first (VarInfo::BoundPath).
  Value emitPath(Value Object, llvm::ArrayRef<const FieldDecl *> Path) {
    for (const FieldDecl *F : Path)
      Object = emitBaseField(Object, F->getParent(), F);
    return Object;
  }
  /// The members and bases of the current constructor's class, built in
  /// order; the virtual bases first in the version for a whole object.
  void emitVirtualBaseInits(const RecordDecl *R,
                            llvm::function_ref<void(const RecordDecl *V,
                                                    Value Addr)> Init);
  /// Builds the parts of an object of class R, of type T, at Object in
  /// the order C++ constructs them, which every way of making one follows
  /// (a constructor's member initializers, a copy or move the compiler
  /// writes, a braced list): with VirtualBase, the virtual bases first
  /// (emitVirtualBaseInits); then each base and member that Builds lets
  /// through, at its address, except the virtual bases. The pointer to the
  /// virtual function table is set where the class needs it, before a
  /// member or after the last (emitVPtrBefore). Assignment is not this:
  /// it sets no such pointer, and assigns a virtual base through each
  /// base that has it (emitAssign).
  void buildParts(
      const RecordDecl *R, QualType T, Value Object,
      llvm::function_ref<void(const RecordDecl *V, Value Addr)> VirtualBase,
      llvm::function_ref<void(const FieldDecl *F, Value Addr)> Member,
      llvm::function_ref<bool(const FieldDecl *F)> Builds = nullptr) {
    if (VirtualBase)
      emitVirtualBaseInits(R, VirtualBase);
    for (const FieldDecl *F : R->getFields()) {
      if (Builds && !Builds(F))
        continue;
      emitVPtrBefore(R, Object, F->getIndex());
      if (F->isVirtualBase())
        continue;
      Member(F, B.field(Object, T, F->getIndex()));
    }
    emitVPtrBefore(R, Object, R->getFields().size());
  }
  /// The body of a constructor the compiler writes for a class with
  /// virtual bases: copying or moving each base and member.
  void emitSynthesizedCopy(const FunctionDecl *Ctor, bool IsMove);
  void lowerBody(const FunctionDecl *F, kir::Function &Out, bool Base);

  /// Local variables that need destruction, oldest first.
  llvm::SmallVector<Cleanup, 16> Cleanups;
  /// Temporaries of the full expression being evaluated, and the finished
  /// parts of the objects it is building (Cleanup::Partial).
  llvm::SmallVector<Cleanup, 8> Temporaries;
  unsigned NumPartialObjects = 0;
  /// Non-zero while emitting code that runs only on some paths through
  /// the current full expression: a branch of ?:, the right side of && or ||.
  unsigned ConditionalDepth = 0;

  struct LoopTargets {
    Block Break;
    Block Continue;
    /// How many cleanups were live when the loop body was entered; break
    /// destroys everything above that.
    size_t CleanupDepth;
    /// The same for continue. Inside a switch the two differ: break
    /// leaves the switch, continue the body of the loop around it.
    size_t ContinueDepth;
  };
  llvm::SmallVector<LoopTargets, 4> Loops;
  /// The static local variables of the current function to be given an
  /// exit function once its body is done.
  llvm::SmallVector<StaticLocalRef, 2> ExitFunctions;
};

} // namespace kern

#endif
