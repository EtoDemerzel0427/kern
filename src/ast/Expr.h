#ifndef KERN_AST_EXPR_H
#define KERN_AST_EXPR_H

#include "ast/Type.h"
#include "llvm/ADT/ArrayRef.h"
#include "llvm/ADT/StringRef.h"
#include "llvm/Support/SMLoc.h"
#include <cstdint>

namespace kern {

class Decl;
class FunctionDecl;
class TypeRepr;

enum class UnaryOp : uint8_t {
  Plus,
  Minus,
  LogicalNot,
  BitNot,
  Deref,
  AddrOf,
  PreInc,
  PreDec,
  PostInc,
  PostDec,
};

enum class BinaryOp : uint8_t {
  Mul,
  Div,
  Rem,
  Add,
  Sub,
  Shl,
  Shr,
  Spaceship,
  Less,
  Greater,
  LessEqual,
  GreaterEqual,
  Equal,
  NotEqual,
  BitAnd,
  BitXor,
  BitOr,
  LogicalAnd,
  LogicalOr,
  Assign,
  MulAssign,
  DivAssign,
  RemAssign,
  AddAssign,
  SubAssign,
  ShlAssign,
  ShrAssign,
  AndAssign,
  XorAssign,
  OrAssign,
};

enum class CastKind : uint8_t {
  Functional, // int64_t(x)
  Static,     // static_cast<T>(x)
  Reinterpret,
  Const,
};

const char *getSpelling(UnaryOp Op);
const char *getSpelling(BinaryOp Op);
const char *getCastKindName(CastKind Kind);

class Expr;
/// The operator function an expression calls, if it is an operator applied
/// to an object of class type; null otherwise.
const FunctionDecl *getOperatorDecl(const Expr *E);

inline bool isPostfix(UnaryOp Op) {
  return Op == UnaryOp::PostInc || Op == UnaryOp::PostDec;
}
inline bool isAssignment(BinaryOp Op) { return Op >= BinaryOp::Assign; }

/// Base class of every expression.
///
/// The compiler is built without RTTI, so the hierarchy uses LLVM's scheme
/// instead: each node stores its Kind, each class has a classof(), and
/// llvm::isa<> / cast<> / dyn_cast<> work on top of that.
///
/// The parser builds these nodes without resolving names or computing types.
/// Semantic analysis then annotates the same nodes in place: it sets the type
/// and value category of every expression, links each name to its
/// declaration, and wraps an operand in an ImplicitCastExpr wherever the
/// language converts a value implicitly.
class Expr {
public:
  enum Kind : uint8_t {
    K_IntegerLiteral,
    K_FloatLiteral,
    K_BoolLiteral,
    K_CharLiteral,
    K_StringLiteral,
    K_NullptrLiteral,
    K_DeclRef,
    K_Paren,
    K_Unary,
    K_Binary,
    K_Conditional,
    K_Call,
    K_Subscript,
    K_Cast,
    K_ImplicitCast,
    K_Member,
    K_InitList,
    K_This,
    K_Move,
    K_BuiltinCall,
  };

  Kind getKind() const { return TheKind; }
  llvm::SMRange getRange() const { return Range; }
  llvm::SMLoc getLoc() const { return Range.Start; }

  /// Null until semantic analysis has run, and afterwards for an expression
  /// that contains an error.
  QualType getType() const { return Ty; }
  /// Whether the expression names an object (a variable, *p, p[i]) rather
  /// than producing a temporary value.
  bool isLValue() const { return LValue; }
  /// Whether the expression is an rvalue that nevertheless refers to an
  /// existing object: std::move(x), a call returning T&&, a member of a
  /// temporary. To the programmer it is simply an rvalue (spec §4.4); the
  /// compiler has to know that the object is already there, so that it
  /// moves from it instead of building a new one.
  bool isXValue() const { return XValue; }
  /// Whether the expression refers to an object that has an address.
  bool isGLValue() const { return LValue || XValue; }
  void setType(QualType T, bool IsLValue = false) {
    Ty = T;
    LValue = IsLValue;
    XValue = false;
  }
  void setXValue() {
    LValue = false;
    XValue = true;
  }
  /// Copies type and value category from another expression.
  void setTypeFrom(const Expr *Other) {
    Ty = Other->Ty;
    LValue = Other->LValue;
    XValue = Other->XValue;
  }

protected:
  Expr(Kind K, llvm::SMRange Range) : TheKind(K), Range(Range) {}

private:
  Kind TheKind;
  bool LValue = false;
  bool XValue = false;
  llvm::SMRange Range;
  QualType Ty;
};

/// The literal keeps its spelling. Its value is computed during semantic
/// analysis, once the context has decided the literal's type.
class IntegerLiteral : public Expr {
public:
  IntegerLiteral(llvm::StringRef Text, llvm::SMRange Range)
      : Expr(K_IntegerLiteral, Range), Text(Text) {}
  llvm::StringRef getText() const { return Text; }
  /// Set by semantic analysis.
  uint64_t getValue() const { return Value; }
  void setValue(uint64_t V) { Value = V; }
  static bool classof(const Expr *E) { return E->getKind() == K_IntegerLiteral; }

private:
  llvm::StringRef Text;
  uint64_t Value = 0;
};

class FloatLiteral : public Expr {
public:
  FloatLiteral(llvm::StringRef Text, llvm::SMRange Range)
      : Expr(K_FloatLiteral, Range), Text(Text) {}
  llvm::StringRef getText() const { return Text; }
  static bool classof(const Expr *E) { return E->getKind() == K_FloatLiteral; }

private:
  llvm::StringRef Text;
};

class BoolLiteral : public Expr {
public:
  BoolLiteral(bool Value, llvm::SMRange Range)
      : Expr(K_BoolLiteral, Range), Value(Value) {}
  bool getValue() const { return Value; }
  static bool classof(const Expr *E) { return E->getKind() == K_BoolLiteral; }

private:
  bool Value;
};

/// Text includes the quotes, e.g. 'a' or '\n'.
class CharLiteral : public Expr {
public:
  CharLiteral(llvm::StringRef Text, llvm::SMRange Range)
      : Expr(K_CharLiteral, Range), Text(Text) {}
  llvm::StringRef getText() const { return Text; }
  /// The code unit the literal stands for. Set by semantic analysis.
  uint8_t getValue() const { return Value; }
  void setValue(uint8_t V) { Value = V; }
  static bool classof(const Expr *E) { return E->getKind() == K_CharLiteral; }

private:
  llvm::StringRef Text;
  uint8_t Value = 0;
};

/// Text includes the quotes and, for a C string, the c prefix.
class StringLiteral : public Expr {
public:
  StringLiteral(llvm::StringRef Text, bool IsCString, llvm::SMRange Range)
      : Expr(K_StringLiteral, Range), Text(Text), IsCString(IsCString) {}
  llvm::StringRef getText() const { return Text; }
  bool isCString() const { return IsCString; }
  /// The bytes of the string with escapes decoded and without a terminating
  /// NUL. Set by semantic analysis.
  llvm::StringRef getBytes() const { return Bytes; }
  void setBytes(llvm::StringRef B) { Bytes = B; }
  static bool classof(const Expr *E) { return E->getKind() == K_StringLiteral; }

private:
  llvm::StringRef Text;
  llvm::StringRef Bytes;
  bool IsCString;
};

class NullptrLiteral : public Expr {
public:
  explicit NullptrLiteral(llvm::SMRange Range) : Expr(K_NullptrLiteral, Range) {}
  static bool classof(const Expr *E) { return E->getKind() == K_NullptrLiteral; }
};

/// A use of a name. The parser records the name; semantic analysis looks it up
/// and records the declaration.
class DeclRefExpr : public Expr {
public:
  DeclRefExpr(llvm::StringRef Name, llvm::SMRange Range,
              llvm::StringRef Qualifier = {},
              llvm::ArrayRef<TypeRepr *> TemplateArgs = {},
              bool HasTemplateArgs = false)
      : Expr(K_DeclRef, Range), Name(Name), Qualifier(Qualifier),
        TemplateArgs(TemplateArgs), HasTemplateArgs(HasTemplateArgs) {}
  /// For "max<int32_t>": the types between the angle brackets.
  bool hasTemplateArgs() const { return HasTemplateArgs; }
  llvm::ArrayRef<TypeRepr *> getTemplateArgs() const { return TemplateArgs; }
  llvm::StringRef getName() const { return Name; }
  /// For "net::http::get": the module, "net::http". Empty for a name
  /// written on its own.
  llvm::StringRef getQualifier() const { return Qualifier; }
  Decl *getDecl() const { return D; }
  void setDecl(Decl *Target) { D = Target; }
  static bool classof(const Expr *E) { return E->getKind() == K_DeclRef; }

private:
  llvm::StringRef Name;
  llvm::StringRef Qualifier;
  llvm::ArrayRef<TypeRepr *> TemplateArgs;
  bool HasTemplateArgs;
  Decl *D = nullptr;
};

/// Parentheses are kept in the tree so that diagnostics can tell "(a = b)"
/// from "a = b" and so that the source can be reproduced faithfully.
class ParenExpr : public Expr {
public:
  ParenExpr(Expr *Inner, llvm::SMRange Range)
      : Expr(K_Paren, Range), Inner(Inner) {}
  Expr *getInner() const { return Inner; }
  void setInner(Expr *E) { Inner = E; }
  static bool classof(const Expr *E) { return E->getKind() == K_Paren; }

private:
  Expr *Inner;
};

class UnaryExpr : public Expr {
public:
  UnaryExpr(UnaryOp Op, Expr *Operand, llvm::SMLoc OpLoc, llvm::SMRange Range)
      : Expr(K_Unary, Range), Op(Op), Operand(Operand), OpLoc(OpLoc) {}
  UnaryOp getOp() const { return Op; }
  Expr *getOperand() const { return Operand; }
  void setOperand(Expr *E) { Operand = E; }
  llvm::SMLoc getOpLoc() const { return OpLoc; }
  /// For an operand of class type: the operator function this calls
  /// (spec §5.6). Null for the built-in operators.
  const FunctionDecl *getOperator() const { return Operator; }
  void setOperator(const FunctionDecl *F) { Operator = F; }
  static bool classof(const Expr *E) { return E->getKind() == K_Unary; }

private:
  UnaryOp Op;
  Expr *Operand;
  llvm::SMLoc OpLoc;
  const FunctionDecl *Operator = nullptr;
};

/// Covers arithmetic, comparison, logical and assignment operators.
class BinaryExpr : public Expr {
public:
  BinaryExpr(BinaryOp Op, Expr *LHS, Expr *RHS, llvm::SMLoc OpLoc,
             llvm::SMRange Range)
      : Expr(K_Binary, Range), Op(Op), LHS(LHS), RHS(RHS), OpLoc(OpLoc) {}
  BinaryOp getOp() const { return Op; }
  Expr *getLHS() const { return LHS; }
  Expr *getRHS() const { return RHS; }
  void setLHS(Expr *E) { LHS = E; }
  void setRHS(Expr *E) { RHS = E; }
  llvm::SMLoc getOpLoc() const { return OpLoc; }
  /// For operands of class type: the operator function this calls
  /// (spec §5.6). Null for the built-in operators. "a != b" refers to
  /// operator== and negates its result.
  const FunctionDecl *getOperator() const { return Operator; }
  void setOperator(const FunctionDecl *F) { Operator = F; }
  static bool classof(const Expr *E) { return E->getKind() == K_Binary; }

private:
  BinaryOp Op;
  Expr *LHS;
  Expr *RHS;
  llvm::SMLoc OpLoc;
  const FunctionDecl *Operator = nullptr;
};

/// cond ? then : else
class ConditionalExpr : public Expr {
public:
  ConditionalExpr(Expr *Cond, Expr *Then, Expr *Else, llvm::SMRange Range)
      : Expr(K_Conditional, Range), Cond(Cond), Then(Then), Else(Else) {}
  Expr *getCond() const { return Cond; }
  Expr *getThen() const { return Then; }
  Expr *getElse() const { return Else; }
  void setCond(Expr *E) { Cond = E; }
  void setThen(Expr *E) { Then = E; }
  void setElse(Expr *E) { Else = E; }
  static bool classof(const Expr *E) { return E->getKind() == K_Conditional; }

private:
  Expr *Cond;
  Expr *Then;
  Expr *Else;
};

class CallExpr : public Expr {
public:
  CallExpr(Expr *Callee, llvm::MutableArrayRef<Expr *> Args,
           llvm::SMRange Range)
      : Expr(K_Call, Range), Callee(Callee), Args(Args) {}
  Expr *getCallee() const { return Callee; }
  llvm::ArrayRef<Expr *> getArgs() const { return Args; }
  void setArg(unsigned I, Expr *E) { Args[I] = E; }
  /// The function being called. Set by semantic analysis, whichever way
  /// the callee was written: f(x), obj.f(x), ptr->f(x), or a member
  /// function calling another one on the same object.
  FunctionDecl *getCalleeDecl() const { return CalleeDecl; }
  void setCalleeDecl(FunctionDecl *F) { CalleeDecl = F; }
  static bool classof(const Expr *E) { return E->getKind() == K_Call; }

private:
  Expr *Callee;
  FunctionDecl *CalleeDecl = nullptr;
  llvm::MutableArrayRef<Expr *> Args;
};

/// base[index]
class SubscriptExpr : public Expr {
public:
  SubscriptExpr(Expr *Base, Expr *Index, llvm::SMRange Range)
      : Expr(K_Subscript, Range), Base(Base), Index(Index) {}
  Expr *getBase() const { return Base; }
  Expr *getIndex() const { return Index; }
  void setBase(Expr *E) { Base = E; }
  void setIndex(Expr *E) { Index = E; }
  /// For a base of class type: the operator[] this calls. Null for a
  /// pointer.
  const FunctionDecl *getOperator() const { return Operator; }
  void setOperator(const FunctionDecl *F) { Operator = F; }
  static bool classof(const Expr *E) { return E->getKind() == K_Subscript; }

private:
  Expr *Base;
  Expr *Index;
  const FunctionDecl *Operator = nullptr;
};

/// An explicit conversion. Kern has no C-style casts (spec §4.3).
class CastExpr : public Expr {
public:
  CastExpr(CastKind CK, TypeRepr *Type, Expr *Operand, llvm::SMRange Range)
      : Expr(K_Cast, Range), CK(CK), Type(Type), Operand(Operand) {}
  CastKind getCastKind() const { return CK; }
  /// The target type as written. The resolved type is Expr::getType().
  TypeRepr *getTypeRepr() const { return Type; }
  Expr *getOperand() const { return Operand; }
  void setOperand(Expr *E) { Operand = E; }
  static bool classof(const Expr *E) { return E->getKind() == K_Cast; }

private:
  CastKind CK;
  TypeRepr *Type;
  Expr *Operand;
};

/// base.name or base->name
class MemberExpr : public Expr {
public:
  MemberExpr(Expr *Base, bool IsArrow, llvm::StringRef Name,
             llvm::SMLoc NameLoc, llvm::SMRange Range)
      : Expr(K_Member, Range), Base(Base), Name(Name), NameLoc(NameLoc),
        IsArrow(IsArrow) {}
  Expr *getBase() const { return Base; }
  bool isArrow() const { return IsArrow; }
  llvm::StringRef getName() const { return Name; }
  llvm::SMLoc getNameLoc() const { return NameLoc; }
  /// The member the name refers to: a FieldDecl, or a FunctionDecl when
  /// the expression is the callee of a member function call. Set by
  /// semantic analysis.
  const Decl *getMember() const { return Member; }
  void setMember(const Decl *D) { Member = D; }
  static bool classof(const Expr *E) { return E->getKind() == K_Member; }

private:
  Expr *Base;
  llvm::StringRef Name;
  llvm::SMLoc NameLoc;
  const Decl *Member = nullptr;
  bool IsArrow;
};

/// T{a, b}: a new value of type T built from a list. For a class this
/// initializes the members in order; for a scalar the list holds at most
/// one value, and T{} is zero.
///
/// The TypeRepr is null for a node that semantic analysis created itself
/// when rewriting "T x{a, b};".
class InitListExpr : public Expr {
public:
  InitListExpr(TypeRepr *Type, llvm::MutableArrayRef<Expr *> Args,
               llvm::SMRange Range)
      : Expr(K_InitList, Range), Type(Type), Args(Args) {}
  TypeRepr *getTypeRepr() const { return Type; }
  llvm::ArrayRef<Expr *> getArgs() const { return Args; }
  void setArg(unsigned I, Expr *E) { Args[I] = E; }
  /// The constructor the values are passed to, or null when the class is
  /// an aggregate and the values initialize its members directly. Set by
  /// semantic analysis.
  const FunctionDecl *getConstructor() const { return Ctor; }
  void setConstructor(const FunctionDecl *F) { Ctor = F; }
  /// "T{x}" where x is itself a T and T has no constructors: the new
  /// object is a copy of x, or x itself if x is a temporary.
  bool isCopy() const { return IsCopy; }
  void setCopy() { IsCopy = true; }
  /// Whether it was written with parentheses, "T(x)". For a class that
  /// is the same as "T{x}". For anything else it is a conversion the
  /// programmer asked for, like "double(x)", which matters in a template,
  /// where "T(1)" has to work for every T.
  bool isParenthesized() const { return IsParenthesized; }
  void setParenthesized() { IsParenthesized = true; }
  static bool classof(const Expr *E) { return E->getKind() == K_InitList; }

private:
  TypeRepr *Type;
  llvm::MutableArrayRef<Expr *> Args;
  const FunctionDecl *Ctor = nullptr;
  bool IsCopy = false;
  bool IsParenthesized = false;
};

/// 'this': inside a member function, a pointer to the object the function
/// was called on.
class ThisExpr : public Expr {
public:
  explicit ThisExpr(llvm::SMRange Range) : Expr(K_This, Range) {}
  static bool classof(const Expr *E) { return E->getKind() == K_This; }
};

/// std::move(x): says that x's value is no longer needed, so it may be
/// moved from. It generates no code of its own. Semantic analysis also
/// wraps the operand of "return local;" in one, which is how a local
/// variable is moved out of a function instead of copied.
class MoveExpr : public Expr {
public:
  MoveExpr(Expr *Operand, bool IsImplicit, llvm::SMRange Range)
      : Expr(K_Move, Range), Operand(Operand), IsImplicit(IsImplicit) {}
  Expr *getOperand() const { return Operand; }
  void setOperand(Expr *E) { Operand = E; }
  /// Whether the compiler added it.
  bool isImplicit() const { return IsImplicit; }
  static bool classof(const Expr *E) { return E->getKind() == K_Move; }

private:
  Expr *Operand;
  bool IsImplicit;
};

/// The memory functions of the standard library that the compiler
/// implements itself (spec §11). They are what a container is written
/// with: memory without objects in it, and objects created and destroyed
/// in that memory by hand.
enum class BuiltinFn : uint8_t {
  Allocate,    // std::allocate<T>(n): memory for n objects of type T
  Deallocate,  // std::deallocate(p, n): gives that memory back
  ConstructAt, // std::construct_at(p, args...): creates a T(args...) at p
  DestroyAt,   // std::destroy_at(p): runs the destructor of *p
};

class BuiltinCallExpr : public Expr {
public:
  BuiltinCallExpr(BuiltinFn Fn, TypeRepr *TypeArg,
                  llvm::MutableArrayRef<Expr *> Args, llvm::SMRange Range)
      : Expr(K_BuiltinCall, Range), Fn(Fn), TypeArg(TypeArg), Args(Args) {}
  BuiltinFn getFn() const { return Fn; }
  /// The T of "std::allocate<T>", or null.
  TypeRepr *getTypeArg() const { return TypeArg; }
  llvm::MutableArrayRef<Expr *> getArgs() const { return Args; }
  /// The type the function works on: what is allocated, constructed or
  /// destroyed. Set by semantic analysis.
  QualType getObjectType() const { return ObjectTy; }
  void setObjectType(QualType T) { ObjectTy = T; }
  /// For construct_at: the value the new object is created from, "T{...}"
  /// built from the arguments after the pointer. Set by semantic analysis.
  Expr *getInit() const { return Init; }
  void setInit(Expr *E) { Init = E; }
  static bool classof(const Expr *E) { return E->getKind() == K_BuiltinCall; }

private:
  BuiltinFn Fn;
  TypeRepr *TypeArg;
  llvm::MutableArrayRef<Expr *> Args;
  QualType ObjectTy;
  Expr *Init = nullptr;
};

/// A conversion the programmer did not write: int32_t widened to int64_t,
/// nullptr turned into a typed pointer, and so on. Only semantic analysis
/// creates these. The target type is the node's own type, so later stages
/// never have to work out which conversions apply where.
class ImplicitCastExpr : public Expr {
public:
  ImplicitCastExpr(Expr *Operand, QualType To)
      : Expr(K_ImplicitCast, Operand->getRange()), Operand(Operand) {
    setType(To);
  }
  Expr *getOperand() const { return Operand; }
  static bool classof(const Expr *E) { return E->getKind() == K_ImplicitCast; }

private:
  Expr *Operand;
};

} // namespace kern

#endif
