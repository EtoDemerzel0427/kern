#ifndef KERN_HIR_HIR_H
#define KERN_HIR_HIR_H

#include "ast/Decl.h"
#include "ast/Expr.h"
#include "ast/Type.h"
#include "llvm/ADT/ArrayRef.h"
#include "llvm/ADT/DenseMap.h"
#include "llvm/ADT/StringRef.h"
#include "llvm/Support/Allocator.h"
#include "llvm/Support/Casting.h"
#include "llvm/Support/SMLoc.h"
#include "llvm/Support/SourceMgr.h"
#include "llvm/Support/raw_ostream.h"

namespace kern {
struct TryInfo;
}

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
  bool isPlace() const { return Cat != Category::Value; }

protected:
  Expr(Kind K, Category C, QualType T, llvm::SMLoc L)
      : K(K), Cat(C), Ty(T), Loc(L) {}
};

using ExprList = llvm::ArrayRef<Expr *>;

/// The boilerplate of a node that is always of kind KIND.
#define KERN_HIR_NODE(NAME, KIND)                                              \
  static bool classof(const Expr *E) { return E->K == Kind::KIND; }

struct Local : Expr {
  const Decl *D;
  Local(const Decl *D, QualType T, llvm::SMLoc L)
      : Expr(Kind::Local, Category::Place, T, L), D(D) {}
  KERN_HIR_NODE(Local, Local)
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
/// Null, This and Zero: the type says it all.
struct Simple : Expr {
  Simple(Kind K, QualType T, llvm::SMLoc L)
      : Expr(K, Category::Value, T, L) {}
  static bool classof(const Expr *E) {
    return E->K == Kind::Null || E->K == Kind::This || E->K == Kind::Zero;
  }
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
  /// "a = b" and "a += b": the arguments before the object.
  bool ArgsFirst = false;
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

/// The typed trees of one function body, one for each full expression, and
/// the memory they are in.
class Body {
public:
  template <typename T, typename... ArgTs> T *make(ArgTs &&...Args) {
    ++NumNodes;
    return new (Arena) T(std::forward<ArgTs>(Args)...);
  }
  ExprList list(llvm::ArrayRef<Expr *> L) { return L.copy(Arena); }
  llvm::StringRef text(llvm::StringRef S) { return S.copy(Arena); }
  /// What the full expression written as E means, converted to what is
  /// wanted of it; null if the pilot did not cover it.
  Expr *root(const kern::Expr *E) const { return Roots.lookup(E); }
  void setRoot(const kern::Expr *E, Expr *H) { Roots[E] = H; }
  void clear() {
    Roots.clear();
    Arena.Reset();
  }
  unsigned NumNodes = 0;

private:
  llvm::BumpPtrAllocator Arena;
  llvm::DenseMap<const kern::Expr *, Expr *> Roots;
};

/// Prints the tree, one node to a line.
void dump(const Expr *E, llvm::raw_ostream &OS, unsigned Indent = 0);

/// How much of the pilot runs (--typed-tree).
enum class PilotMode : uint8_t {
  Off,
  Build,   // make the typed trees, and lower the old way
  Use,     // lower from them
  Compare, // lower both ways and report where the results differ
};
extern PilotMode Mode;
/// What the pilot did, for the report at the end.
struct PilotStats {
  unsigned Roots = 0, Covered = 0, Bodies = 0, Different = 0;
  unsigned Nodes = 0;
  std::vector<std::pair<llvm::SMLoc, std::string>> Failures;
  std::vector<std::string> Differences;
  /// What the new checker says of the statements the old one found an error
  /// in, and what both say where they differ.
  struct WrongCode {
    llvm::SMLoc Loc;
    std::string What;
    using Messages = std::vector<std::pair<llvm::SMLoc, std::string>>;
    Messages Old, New;
  };
  std::vector<WrongCode> Wrong;
};
extern PilotStats Stats;
void report(llvm::raw_ostream &OS, const llvm::SourceMgr &SM);

} // namespace kern::hir

#endif
