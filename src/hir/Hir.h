#ifndef KERN_HIR_HIR_H
#define KERN_HIR_HIR_H

#include "ast/Decl.h"
#include "ast/Expr.h"
#include "ast/Stmt.h"
#include "ast/Type.h"
#include "llvm/ADT/ArrayRef.h"
#include "llvm/ADT/DenseMap.h"
#include "llvm/ADT/StringRef.h"
#include "llvm/Support/Allocator.h"
#include "llvm/Support/Casting.h"
#include "llvm/Support/SMLoc.h"
#include "llvm/Support/raw_ostream.h"
#include <memory>

namespace kern {

/// What "try e" calls (spec §9). The compiler knows std::optional,
/// std::expected and std::unexpected by name and uses these members of
/// them:
///
///   bool has_value() const;
///   T& operator*();                      the value
///   E& error();                          expected only
///   unexpected(E&&), unexpected(const E&)
///   expected(unexpected<E>&&)            the function's result on failure
///   optional()                           the same for an optional: empty
struct TryInfo {
  const FunctionDecl *HasValue = nullptr;
  const FunctionDecl *Deref = nullptr;
  /// Null for an optional, like the next two.
  const FunctionDecl *Error = nullptr;
  const FunctionDecl *MakeUnexpected = nullptr;
  const FunctionDecl *FromUnexpected = nullptr;
  /// std::unexpected<E>.
  QualType UnexpectedTy;
  /// What the function returns.
  QualType ResultTy;
  /// "*o": the value where it is, inside the operand; Moves if it may be
  /// moved from there.
  QualType ValueTy;
  bool Moves = false;
};

} // namespace kern

/// The typed tree: what a program means, as opposed to how it was written.
///
/// The syntax tree says "a + b". This one says which function that calls,
/// what each operand is converted to first, and what is done with the
/// result. Nothing is left to look up: a node means the same wherever it
/// stands, and whoever reads the tree needs no other record of the code.
///
/// Every expression is one of two things:
///  - a place: an object that is already there (PlaceKind says whether it
///    is still in use);
///  - a value: a number or a pointer, or an object of a class that is
///    still to be made, wherever the code around it wants it.
/// Going from one to the other is always a node of its own. Read and Copy
/// take the value of a place; Temp makes an object to hold a value.
namespace kern::hir {

enum class Kind : uint8_t {
  // Places.
  Local,  // a local variable or parameter; of a reference, what it names
  Static, // a static local variable, likewise
  Global, // a variable at namespace scope or of a class
  Deref,  // what a pointer points to
  Field,  // a member of the object at a place
  Base,   // a base class in the object at a place
  Index,  // p[i], of a pointer
  Temp,   // a new object that holds a value until the full expression ends
  // Values.
  Int,
  Float,
  String,
  StringView,
  Null,
  Function,
  This,
  Read,    // the number or pointer at a place
  Copy,    // a new object of a class, from the one at a place
  AddrOf,  // the address of a place
  Convert, // a number or pointer as another type
  Unary,
  Binary,
  Logical,   // && and ||
  Order,     // "a <=> b" asked for "<", "<=", ">" or ">="
  Construct, // a new object of a class, by a constructor
  Aggregate, // a new object of a class, member by member
  Array,     // a new std::array, element by element
  List,      // a std::initializer_list, or what is made from one
  Zero,      // T{} of a number or pointer
  Default,   // a new object of a class, made without a value: "T x;",
             // or the elements of an array (FieldDecl::isArray)
  Const,     // what was computed while compiling: a value, or an address
  // Either: they have the category of what they give.
  Assign,
  AssignClass,
  Step, // ++ and --
  Cond,
  Call,
  CallPointer,
  Builtin,  // a function the compiler implements itself
  Cast,     // what only a cast that is written does
  Sequence, // one after the other
  Try,      // the value inside, or the function returns
};

enum class Category : uint8_t {
  Value,
  /// A place whose object stays in use: an lvalue.
  Place,
  /// A place whose object is given up or temporary: an xvalue.
  Given,
};

struct Expr {
  Kind K;
  Category Cat;
  QualType Ty;
  llvm::SMLoc Loc;
  /// What this is the meaning of, for messages about it. Nothing else may
  /// depend on it. Null for what nobody wrote.
  const kern::Expr *Written = nullptr;
  bool isPlace() const { return Cat != Category::Value; }
  /// That, or what a step that nobody wrote starts from.
  const kern::Expr *written() const;
  /// Where that is.
  llvm::SMLoc loc() const {
    const kern::Expr *E = written();
    return E ? E->getLoc() : Loc;
  }
  llvm::SMRange range() const {
    const kern::Expr *E = written();
    return E ? E->getRange() : llvm::SMRange(Loc, Loc);
  }

protected:
  Expr(Kind K, Category C, QualType T, llvm::SMLoc L)
      : K(K), Cat(C), Ty(T), Loc(L) {}
};

using ExprList = llvm::MutableArrayRef<Expr *>;

/// The boilerplate of a node that is always of kind KIND.
#define KERN_HIR_NODE(NAME, KIND)                                              \
  static bool classof(const Expr *E) { return E->K == Kind::KIND; }

struct Local : Expr {
  const Decl *D;
  /// D is a reference, and this the object it is bound to.
  bool Through;
  Local(const Decl *D, QualType Declared, QualType T, llvm::SMLoc L)
      : Expr(Kind::Local, Category::Place, T, L), D(D),
        Through(Declared->isReference()) {}
  KERN_HIR_NODE(Local, Local)
};
struct Static : Expr {
  /// Filled in where the variable is declared, which may be after the
  /// first use: "static Node n{&n};".
  const StaticLocalRef *V;
  Static(const StaticLocalRef *V, QualType T, llvm::SMLoc L)
      : Expr(Kind::Static, Category::Place, T, L), V(V) {}
  KERN_HIR_NODE(Static, Static)
};
struct Global : Expr {
  const VarDecl *V;
  Global(const VarDecl *V, QualType T, llvm::SMLoc L)
      : Expr(Kind::Global, Category::Place, T, L), V(V) {}
  KERN_HIR_NODE(Global, Global)
};
struct Deref : Expr {
  Expr *Pointer;
  Deref(Expr *P, llvm::SMLoc L)
      : Expr(Kind::Deref, Category::Place, P->Ty->getPointee(), L),
        Pointer(P) {}
  KERN_HIR_NODE(Deref, Deref)
};
struct Field : Expr {
  Expr *Object;
  const FieldDecl *F;
  Field(Expr *O, const FieldDecl *F, QualType T, Category C, llvm::SMLoc L)
      : Expr(Kind::Field, C, T, L), Object(O), F(F) {}
  KERN_HIR_NODE(Field, Field)
};
/// Ty is the base.
struct Base : Expr {
  Expr *Object;
  Base(Expr *O, QualType T, llvm::SMLoc L)
      : Expr(Kind::Base, O->Cat, T, L), Object(O) {}
  KERN_HIR_NODE(Base, Base)
};
struct Index : Expr {
  Expr *Pointer, *At;
  Index(Expr *P, Expr *At, llvm::SMLoc L)
      : Expr(Kind::Index, Category::Place, P->Ty->getPointee(), L), Pointer(P),
        At(At) {}
  KERN_HIR_NODE(Index, Index)
};
struct Temp : Expr {
  Expr *Init;
  Temp(Expr *Init, llvm::SMLoc L)
      : Expr(Kind::Temp, Category::Given, Init->Ty, L), Init(Init) {}
  KERN_HIR_NODE(Temp, Temp)
};

/// An integer, a character, a bool or a value of an enum.
struct Int : Expr {
  uint64_t Value;
  Int(uint64_t V, QualType T, llvm::SMLoc L)
      : Expr(Kind::Int, Category::Value, T, L), Value(V) {}
  KERN_HIR_NODE(Int, Int)
};
struct Float : Expr {
  /// As written, so that it is rounded once.
  llvm::StringRef Digits;
  Float(llvm::StringRef D, QualType T, llvm::SMLoc L)
      : Expr(Kind::Float, Category::Value, T, L), Digits(D) {}
  KERN_HIR_NODE(Float, Float)
};
/// c"text", the address of its bytes, or "text", a std::string_view.
struct String : Expr {
  llvm::StringRef Bytes;
  String(Kind K, llvm::StringRef B, QualType T, llvm::SMLoc L)
      : Expr(K, Category::Value, T, L), Bytes(B) {}
  static bool classof(const Expr *E) {
    return E->K == Kind::String || E->K == Kind::StringView;
  }
};
/// Null, Zero and Default: the type says it all.
struct Simple : Expr {
  Simple(Kind K, QualType T, llvm::SMLoc L)
      : Expr(K, Category::Value, T, L) {}
  static bool classof(const Expr *E) {
    return E->K == Kind::Null || E->K == Kind::Zero || E->K == Kind::Default;
  }
};
struct This : Expr {
  /// Needs is what needs the object: "this", a member "m" or a call "f()".
  /// A constant expression that has no object is told so there.
  This(const kern::Expr *Needs, QualType T, llvm::SMLoc L)
      : Expr(Kind::This, Category::Value, T, L) {
    Written = Needs;
  }
  KERN_HIR_NODE(This, This)
};
struct Const : Expr {
  const ConstValue *V;
  Const(const ConstValue *V, QualType T, Category C, llvm::SMLoc L)
      : Expr(Kind::Const, C, T, L), V(V) {}
  KERN_HIR_NODE(Const, Const)
};
struct Function : Expr {
  const FunctionDecl *F;
  Function(const FunctionDecl *F, QualType T, llvm::SMLoc L)
      : Expr(Kind::Function, Category::Value, T, L), F(F) {}
  KERN_HIR_NODE(Function, Function)
};
struct Read : Expr {
  Expr *Place;
  Read(Expr *P, llvm::SMLoc L)
      : Expr(Kind::Read, Category::Value, P->Ty.withoutConst(), L), Place(P) {}
  KERN_HIR_NODE(Read, Read)
};
struct Copy : Expr {
  Expr *Place;
  bool IsMove;
  Copy(Expr *P, bool IsMove, llvm::SMLoc L)
      : Expr(Kind::Copy, Category::Value, P->Ty.withoutConst(), L), Place(P),
        IsMove(IsMove) {}
  KERN_HIR_NODE(Copy, Copy)
};
struct AddrOf : Expr {
  Expr *Place;
  AddrOf(Expr *P, QualType T, llvm::SMLoc L)
      : Expr(Kind::AddrOf, Category::Value, T, L), Place(P) {}
  KERN_HIR_NODE(AddrOf, AddrOf)
};
struct Convert : Expr {
  Expr *From;
  Convert(Expr *From, QualType T, llvm::SMLoc L)
      : Expr(Kind::Convert, Category::Value, T, L), From(From) {}
  KERN_HIR_NODE(Convert, Convert)
};
/// Minus, LogicalNot and BitNot.
struct Unary : Expr {
  UnaryOp Op;
  Expr *X;
  Unary(UnaryOp Op, Expr *X, QualType T, llvm::SMLoc L)
      : Expr(Kind::Unary, Category::Value, T, L), Op(Op), X(X) {}
  KERN_HIR_NODE(Unary, Unary)
};
struct Binary : Expr {
  BinaryOp Op;
  Expr *L, *R;
  Binary(BinaryOp Op, Expr *LHS, Expr *RHS, QualType T, llvm::SMLoc Loc)
      : Expr(Op == BinaryOp::LogicalAnd || Op == BinaryOp::LogicalOr
                 ? Kind::Logical
                 : Kind::Binary,
             Category::Value, T, Loc),
        Op(Op), L(LHS), R(RHS) {}
  static bool classof(const Expr *E) {
    return E->K == Kind::Binary || E->K == Kind::Logical;
  }
};
/// "a < b", from what "a <=> b" answers. With '<=>' as the operator, what "b
/// <=> a" answers, turned round.
struct Order : Expr {
  BinaryOp Op;
  Expr *Answer;
  Order(BinaryOp Op, Expr *Answer, QualType T, llvm::SMLoc L)
      : Expr(Kind::Order, Category::Value, T, L), Op(Op), Answer(Answer) {}
  KERN_HIR_NODE(Order, Order)
};
struct Construct : Expr {
  const FunctionDecl *Ctor;
  /// Converted to the parameters. Those left out are default arguments.
  ExprList Args;
  /// Nobody wrote it: a conversion.
  bool Implied = false;
  /// In a constructor that stands for one of a base (getInheritedFrom): what
  /// that function was called with is handed on, the same objects. Args is
  /// empty.
  bool HandsOn = false;
  Construct(const FunctionDecl *C, ExprList Args, QualType T, llvm::SMLoc L)
      : Expr(Kind::Construct, Category::Value, T, L), Ctor(C), Args(Args) {}
  KERN_HIR_NODE(Construct, Construct)
};
/// One value for each member, in order; null where the member gets its
/// default. Of a std::array one for each element, the rest left out.
struct Aggregate : Expr {
  ExprList Members;
  /// The '}': where the defaults are made.
  llvm::SMLoc End;
  Aggregate(Kind K, ExprList M, llvm::SMLoc End, QualType T, llvm::SMLoc L)
      : Expr(K, Category::Value, T, L), Members(M), End(End) {}
  static bool classof(const Expr *E) {
    return E->K == Kind::Aggregate || E->K == Kind::Array;
  }
};
struct List : Expr {
  ExprList Elements;
  QualType ListTy, ElemTy;
  /// What the list is handed to; null for the list itself.
  const FunctionDecl *Ctor;
  List(ExprList E, QualType ListTy, QualType ElemTy, const FunctionDecl *C,
       QualType T, llvm::SMLoc L)
      : Expr(Kind::List, Category::Value, T, L), Elements(E), ListTy(ListTy),
        ElemTy(ElemTy), Ctor(C) {}
  KERN_HIR_NODE(List, List)
};
/// "a = b" of numbers and pointers; with Op, "a += b".
struct Assign : Expr {
  std::optional<BinaryOp> Op;
  Expr *To, *Value;
  Assign(std::optional<BinaryOp> Op, Expr *To, Expr *V, QualType T,
         llvm::SMLoc L)
      : Expr(Kind::Assign, Category::Place, T, L), Op(Op), To(To), Value(V) {}
  KERN_HIR_NODE(Assign, Assign)
};
/// An assignment the compiler writes, member by member.
struct AssignClass : Expr {
  Expr *To, *From;
  bool IsMove;
  AssignClass(Expr *To, Expr *From, bool IsMove, QualType T, llvm::SMLoc L)
      : Expr(Kind::AssignClass, Category::Place, T, L), To(To), From(From),
        IsMove(IsMove) {}
  KERN_HIR_NODE(AssignClass, AssignClass)
};
struct Step : Expr {
  Expr *Place;
  bool Up, Postfix;
  Step(Expr *P, bool Up, bool Postfix, QualType T, llvm::SMLoc L)
      : Expr(Kind::Step, Postfix ? Category::Value : Category::Place, T, L),
        Place(P), Up(Up), Postfix(Postfix) {}
  KERN_HIR_NODE(Step, Step)
};
struct Cond : Expr {
  Expr *If, *Then, *Else;
  Cond(Expr *If, Expr *T, Expr *E, QualType Ty, Category C, llvm::SMLoc L)
      : Expr(Kind::Cond, C, Ty, L), If(If), Then(T), Else(E) {}
  KERN_HIR_NODE(Cond, Cond)
};
struct Call : Expr {
  const FunctionDecl *F;
  /// The place the function is called on, the base it belongs to. Of a
  /// static member function: evaluated, and not passed.
  Expr *Object;
  ExprList Args;
  bool Virtual = false;
  /// "a = b" and "a += b", and "a == b" that calls b.operator==(a): of the
  /// two operands, the object being the first, the second is evaluated first.
  bool RightToLeft = false;
  /// Nobody wrote it: a conversion.
  bool Implied = false;
  /// Where the default arguments are used, if not at Loc.
  llvm::SMLoc Site;
  Call(const FunctionDecl *F, Expr *O, ExprList Args, QualType T, Category C,
       llvm::SMLoc L)
      : Expr(Kind::Call, C, T, L), F(F), Object(O), Args(Args) {}
  KERN_HIR_NODE(Call, Call)
};
struct CallPointer : Expr {
  Expr *Callee;
  ExprList Args;
  CallPointer(Expr *F, ExprList Args, QualType T, Category C, llvm::SMLoc L)
      : Expr(Kind::CallPointer, C, T, L), Callee(F), Args(Args) {}
  KERN_HIR_NODE(CallPointer, CallPointer)
};
struct Builtin : Expr {
  BuiltinFn Fn;
  /// What it works on: what is allocated, created, destroyed or read.
  QualType Object;
  /// Of std::construct_at the pointer and the new object.
  ExprList Args;
  Builtin(BuiltinFn Fn, QualType Object, ExprList Args, QualType T,
          llvm::SMLoc L)
      : Expr(Kind::Builtin, Category::Value, T, L), Fn(Fn), Object(Object),
        Args(Args) {}
  KERN_HIR_NODE(Builtin, Builtin)
};
/// A pointer or a place seen as another type, on the word of whoever wrote
/// the cast. By CastKind:
///  - Static: from void*, or to a class derived from the one From has;
///    also to a base, where the object has to be alive;
///  - Reinterpret;
///  - Dynamic: the whole object a pointer points into.
struct Cast : Expr {
  CastKind How;
  Expr *From;
  Cast(CastKind How, Expr *From, QualType T, Category C, llvm::SMLoc L)
      : Expr(Kind::Cast, C, T, L), How(How), From(From) {}
  KERN_HIR_NODE(Cast, Cast)
};
/// Each step for what it does; the last one is also what this is, unless
/// the type is void.
struct Sequence : Expr {
  ExprList Steps;
  Sequence(ExprList Steps, QualType T, Category C, llvm::SMLoc L)
      : Expr(Kind::Sequence, C, T, L), Steps(Steps) {}
  KERN_HIR_NODE(Sequence, Sequence)
};
/// "try e": the value in the object, or the function returns.
struct Try : Expr {
  Expr *Object;
  const TryInfo *Calls;
  Try(Expr *O, const TryInfo *Calls, QualType T, Category C, llvm::SMLoc L)
      : Expr(Kind::Try, C, T, L), Object(O), Calls(Calls) {}
  KERN_HIR_NODE(Try, Try)
};
#undef KERN_HIR_NODE

//===----------------------------------------------------------------------===//
// Statements
//===----------------------------------------------------------------------===//

/// What a function does, in order. A Block is the one thing that is a
/// scope: what is declared in it is destroyed where it ends. So "if (T x =
/// f(); x.ok())" is a Block of two statements, and so is a range-based for
/// the declarations it stands for and a loop. What only says something to
/// the compiler, a static_assert or a using declaration, is not here, nor is
/// the branch an "if constexpr" does not take.
enum class StmtKind : uint8_t {
  Block,
  Declare,
  Evaluate,
  If,
  Switch,
  Loop,
  Return,
  Break,
  Continue,
};

struct Stmt {
  StmtKind K;
  llvm::SMLoc Loc;

protected:
  Stmt(StmtKind K, llvm::SMLoc L) : K(K), Loc(L) {}
};

#define KERN_HIR_STMT(NAME)                                                    \
  static bool classof(const Stmt *S) { return S->K == StmtKind::NAME; }

struct Block : Stmt {
  llvm::ArrayRef<Stmt *> Stmts;
  /// Its '}', if it has one.
  llvm::SMLoc End;
  Block(llvm::ArrayRef<Stmt *> S, llvm::SMLoc L, llvm::SMLoc End)
      : Stmt(StmtKind::Block, L), Stmts(S), End(End) {}
  KERN_HIR_STMT(Block)
};
/// A local variable gets its first value.
struct Declare : Stmt {
  const VarDecl *V;
  QualType Ty;
  /// The first value; of a reference, the place it is bound to. Null for
  /// "T x{}" of a number or pointer, which is zero, and where the value is
  /// known already (Constant, StaticLocalRef::Init).
  Expr *Init = nullptr;
  /// The value of a constexpr variable that is not static.
  const ConstValue *Constant = nullptr;
  /// For a static variable: what its storage is.
  const StaticLocalRef *Static = nullptr;
  /// "auto [a, b] = e;": the names, each a reference to a member of V.
  /// Those of a static variable are found from it where they are used.
  llvm::ArrayRef<Declare *> Names;
  /// Made where the function builds its result (Return::Result).
  bool IsResult = false;
  Declare(const VarDecl *V, QualType T, llvm::SMLoc L)
      : Stmt(StmtKind::Declare, L), V(V), Ty(T) {}
  KERN_HIR_STMT(Declare)
};
struct Evaluate : Stmt {
  Expr *E;
  Evaluate(Expr *E, llvm::SMLoc L) : Stmt(StmtKind::Evaluate, L), E(E) {}
  KERN_HIR_STMT(Evaluate)
};
struct If : Stmt {
  /// Compiling: "if consteval", whether the code runs while compiling;
  /// Running: whether it does not. Neither has a Cond.
  enum Question : uint8_t { Condition, Compiling, Running };
  Question Asks;
  Expr *Cond;
  /// Else may be null.
  Stmt *Then, *Else;
  /// Of the first branch.
  Likelihood Hint = Likelihood::None;
  If(Question Q, Expr *C, Stmt *T, Stmt *E, llvm::SMLoc L)
      : Stmt(StmtKind::If, L), Asks(Q), Cond(C), Then(T), Else(E) {}
  KERN_HIR_STMT(If)
};
struct Switch : Stmt {
  /// Each runs into the next one, unless it leaves.
  struct Section {
    llvm::ArrayRef<uint64_t> Values;
    bool IsDefault;
    Block *Body;
    Likelihood Hint;
  };
  Expr *Value;
  llvm::ArrayRef<Section> Sections;
  /// Every value there is a name for has a case: any other is an error of
  /// the program.
  bool Exhaustive;
  Switch(Expr *V, llvm::ArrayRef<Section> S, bool Exhaustive, llvm::SMLoc L)
      : Stmt(StmtKind::Switch, L), Value(V), Sections(S),
        Exhaustive(Exhaustive) {}
  KERN_HIR_STMT(Switch)
};
struct Loop : Stmt {
  /// Do tests after the body, the others before it. Only For has a Next.
  enum Form : uint8_t { While, Do, For };
  Form As;
  /// Null for "for (;;)".
  Expr *Cond;
  /// After the body and after "continue".
  Expr *Next;
  Stmt *Body;
  /// Of the body.
  Likelihood Hint = Likelihood::None;
  Loop(Form As, Expr *C, Expr *N, Stmt *B, llvm::SMLoc L)
      : Stmt(StmtKind::Loop, L), As(As), Cond(C), Next(N), Body(B) {}
  KERN_HIR_STMT(Loop)
};
struct Return : Stmt {
  /// Null for "return;".
  Expr *Value;
  /// "return v;" with v being the result already: nothing is copied or
  /// moved (spec §5.4). There is no Value then.
  const VarDecl *Result = nullptr;
  Return(Expr *V, llvm::SMLoc L) : Stmt(StmtKind::Return, L), Value(V) {}
  KERN_HIR_STMT(Return)
};
/// "break;" and "continue;"
struct Leave : Stmt {
  Leave(StmtKind K, llvm::SMLoc L) : Stmt(K, L) {}
  static bool classof(const Stmt *S) {
    return S->K == StmtKind::Break || S->K == StmtKind::Continue;
  }
};
#undef KERN_HIR_STMT

//===----------------------------------------------------------------------===//
// One piece of code
//===----------------------------------------------------------------------===//

/// Everything one piece of code means, and the memory it is in: the body of
/// a function, the default member values of a class, a default argument, the
/// value of a variable outside every function.
class Body {
public:
  /// The statements of a function.
  Block *Code = nullptr;
  /// Of a constructor: what its member initializer list gives values, in
  /// any order. The one entry of "T() : T{0} {}", which has the other
  /// constructor make the whole object, has no member.
  struct MemberInit {
    const FieldDecl *F;
    Expr *Init;
  };
  std::vector<MemberInit> Inits;
  Expr *initOf(const FieldDecl *F) const {
    for (const MemberInit &I : Inits)
      if (I.F == F)
        return I.Init;
    return nullptr;
  }

  //===--- Default code ---------------------------------------------------===//

  /// The default values written in this code: of the members of the class
  /// it is about, or of the one parameter.
  Expr *defaultOf(const Decl *D) const { return Defaults.lookup(D); }
  void setDefault(const Decl *D, Expr *E) { Defaults[D] = E; }
  /// What the default code of D is where this code uses it at Site, if
  /// that differs from what is written: it has values computed for that
  /// use.
  const Body *usedDefault(llvm::SMLoc Site, const Decl *D) const {
    auto It = UsedDefaults.find({Site.getPointer(), D});
    return It == UsedDefaults.end() ? nullptr : It->second.get();
  }
  void setUsedDefault(llvm::SMLoc Site, const Decl *D,
                      std::shared_ptr<const Body> B) {
    UsedDefaults[{Site.getPointer(), D}] = std::move(B);
  }
  /// The object of class R that is made without a value here, where a
  /// consteval constructor makes it while compiling.
  const ConstValue *defaultObject(const RecordDecl *R) const {
    return DefaultObjects.lookup(R);
  }
  void setDefaultObject(const RecordDecl *R, const ConstValue *V) {
    DefaultObjects[R] = V;
  }
  /// The static local variable V of this code.
  StaticLocalRef *staticLocal(const VarDecl *V) {
    StaticLocalRef *&S = Statics[V];
    if (!S)
      S = new (Arena) StaticLocalRef{V, nullptr, {}, {}, nullptr, {}};
    return S;
  }

  //===--- Making nodes ---------------------------------------------------===//

  template <typename T, typename... ArgTs> T *make(ArgTs &&...Args) {
    return new (Arena) T(std::forward<ArgTs>(Args)...);
  }
  ExprList list(llvm::ArrayRef<Expr *> L) {
    auto *Copy = Arena.Allocate<Expr *>(L.size());
    llvm::copy(L, Copy);
    return {Copy, L.size()};
  }
  template <typename T> llvm::ArrayRef<T> copy(llvm::ArrayRef<T> L) {
    return L.copy(Arena);
  }
  llvm::StringRef text(llvm::StringRef S) { return S.copy(Arena); }
  /// It cannot be run: there is an error in it, or it uses something that
  /// an error left without a type, a layout or a value it needs.
  bool Broken = false;
  /// Some variable is the result (Declare::IsResult).
  bool HasResultVariable = false;

private:
  llvm::BumpPtrAllocator Arena;
  llvm::DenseMap<const Decl *, Expr *> Defaults;
  llvm::DenseMap<std::pair<const char *, const Decl *>,
                 std::shared_ptr<const Body>>
      UsedDefaults;
  llvm::DenseMap<const RecordDecl *, const ConstValue *> DefaultObjects;
  llvm::DenseMap<const VarDecl *, StaticLocalRef *> Statics;
};

/// Calls Visit with each part of E, in the order they are evaluated in. A
/// part may be replaced by another expression of the same type and category.
void forEachPart(Expr *E, llvm::function_ref<void(Expr *&)> Visit);

/// The object that what is at place E is, or is a part of.
const Expr *wholeObject(const Expr *E);
/// A temporary lives on past its full expression where a reference is bound to
/// it or a part of it ([class.temporary]/6). Calls Found with each one that
/// lives as long as what is made from E: a reference bound to it, if E is a
/// place, or else the object it makes, whose reference members a "T{...}" can
/// bind to temporaries of their own.
void forEachKept(const Expr *E, llvm::function_ref<void(const Temp *)> Found);

/// Prints the tree, one node to a line.
void dump(const Expr *E, llvm::raw_ostream &OS, unsigned Indent = 0);
void dump(const Stmt *S, llvm::raw_ostream &OS, unsigned Indent = 0);
void dump(const Body &B, llvm::raw_ostream &OS, unsigned Indent = 0);

} // namespace kern::hir

#endif
