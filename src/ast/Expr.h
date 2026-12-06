#ifndef KERN_AST_EXPR_H
#define KERN_AST_EXPR_H

#include "llvm/ADT/ArrayRef.h"
#include "llvm/ADT/StringRef.h"
#include "llvm/Support/SMLoc.h"
#include <cstdint>

namespace kern {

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
/// Semantic analysis will later fill in what each name refers to and the type
/// of every expression.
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
  };

  Kind getKind() const { return TheKind; }
  llvm::SMRange getRange() const { return Range; }
  llvm::SMLoc getLoc() const { return Range.Start; }

protected:
  Expr(Kind K, llvm::SMRange Range) : TheKind(K), Range(Range) {}

private:
  Kind TheKind;
  llvm::SMRange Range;
};

/// The literal keeps its spelling. Its value is computed during semantic
/// analysis, once the context has decided the literal's type.
class IntegerLiteral : public Expr {
public:
  IntegerLiteral(llvm::StringRef Text, llvm::SMRange Range)
      : Expr(K_IntegerLiteral, Range), Text(Text) {}
  llvm::StringRef getText() const { return Text; }
  static bool classof(const Expr *E) { return E->getKind() == K_IntegerLiteral; }

private:
  llvm::StringRef Text;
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
  static bool classof(const Expr *E) { return E->getKind() == K_CharLiteral; }

private:
  llvm::StringRef Text;
};

/// Text includes the quotes and, for a C string, the c prefix.
class StringLiteral : public Expr {
public:
  StringLiteral(llvm::StringRef Text, bool IsCString, llvm::SMRange Range)
      : Expr(K_StringLiteral, Range), Text(Text), IsCString(IsCString) {}
  llvm::StringRef getText() const { return Text; }
  bool isCString() const { return IsCString; }
  static bool classof(const Expr *E) { return E->getKind() == K_StringLiteral; }

private:
  llvm::StringRef Text;
  bool IsCString;
};

class NullptrLiteral : public Expr {
public:
  explicit NullptrLiteral(llvm::SMRange Range) : Expr(K_NullptrLiteral, Range) {}
  static bool classof(const Expr *E) { return E->getKind() == K_NullptrLiteral; }
};

/// A use of a name. Which declaration it refers to is not known yet.
class DeclRefExpr : public Expr {
public:
  DeclRefExpr(llvm::StringRef Name, llvm::SMRange Range)
      : Expr(K_DeclRef, Range), Name(Name) {}
  llvm::StringRef getName() const { return Name; }
  static bool classof(const Expr *E) { return E->getKind() == K_DeclRef; }

private:
  llvm::StringRef Name;
};

/// Parentheses are kept in the tree so that diagnostics can tell "(a = b)"
/// from "a = b" and so that the source can be reproduced faithfully.
class ParenExpr : public Expr {
public:
  ParenExpr(Expr *Inner, llvm::SMRange Range)
      : Expr(K_Paren, Range), Inner(Inner) {}
  Expr *getInner() const { return Inner; }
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
  llvm::SMLoc getOpLoc() const { return OpLoc; }
  static bool classof(const Expr *E) { return E->getKind() == K_Unary; }

private:
  UnaryOp Op;
  Expr *Operand;
  llvm::SMLoc OpLoc;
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
  llvm::SMLoc getOpLoc() const { return OpLoc; }
  static bool classof(const Expr *E) { return E->getKind() == K_Binary; }

private:
  BinaryOp Op;
  Expr *LHS;
  Expr *RHS;
  llvm::SMLoc OpLoc;
};

/// cond ? then : else
class ConditionalExpr : public Expr {
public:
  ConditionalExpr(Expr *Cond, Expr *Then, Expr *Else, llvm::SMRange Range)
      : Expr(K_Conditional, Range), Cond(Cond), Then(Then), Else(Else) {}
  Expr *getCond() const { return Cond; }
  Expr *getThen() const { return Then; }
  Expr *getElse() const { return Else; }
  static bool classof(const Expr *E) { return E->getKind() == K_Conditional; }

private:
  Expr *Cond;
  Expr *Then;
  Expr *Else;
};

class CallExpr : public Expr {
public:
  CallExpr(Expr *Callee, llvm::ArrayRef<Expr *> Args, llvm::SMRange Range)
      : Expr(K_Call, Range), Callee(Callee), Args(Args) {}
  Expr *getCallee() const { return Callee; }
  llvm::ArrayRef<Expr *> getArgs() const { return Args; }
  static bool classof(const Expr *E) { return E->getKind() == K_Call; }

private:
  Expr *Callee;
  llvm::ArrayRef<Expr *> Args;
};

/// base[index]
class SubscriptExpr : public Expr {
public:
  SubscriptExpr(Expr *Base, Expr *Index, llvm::SMRange Range)
      : Expr(K_Subscript, Range), Base(Base), Index(Index) {}
  Expr *getBase() const { return Base; }
  Expr *getIndex() const { return Index; }
  static bool classof(const Expr *E) { return E->getKind() == K_Subscript; }

private:
  Expr *Base;
  Expr *Index;
};

/// An explicit conversion. Kern has no C-style casts (spec §4.3).
class CastExpr : public Expr {
public:
  CastExpr(CastKind CK, TypeRepr *Type, Expr *Operand, llvm::SMRange Range)
      : Expr(K_Cast, Range), CK(CK), Type(Type), Operand(Operand) {}
  CastKind getCastKind() const { return CK; }
  TypeRepr *getType() const { return Type; }
  Expr *getOperand() const { return Operand; }
  static bool classof(const Expr *E) { return E->getKind() == K_Cast; }

private:
  CastKind CK;
  TypeRepr *Type;
  Expr *Operand;
};

} // namespace kern

#endif
