#ifndef KERN_AST_STMT_H
#define KERN_AST_STMT_H

#include "llvm/ADT/ArrayRef.h"
#include "llvm/Support/SMLoc.h"
#include <cstdint>

namespace kern {

class Expr;
class VarDecl;

/// Base class of every statement. Uses the same Kind/classof scheme as Expr.
class Stmt {
public:
  enum Kind : uint8_t {
    K_Compound,
    K_Decl,
    K_Expr,
    K_If,
    K_While,
    K_Do,
    K_For,
    K_Return,
    K_Break,
    K_Continue,
    K_Null,
    K_StaticAssert,
  };

  Kind getKind() const { return TheKind; }
  llvm::SMRange getRange() const { return Range; }
  llvm::SMLoc getLoc() const { return Range.Start; }

protected:
  Stmt(Kind K, llvm::SMRange Range) : TheKind(K), Range(Range) {}

private:
  Kind TheKind;
  llvm::SMRange Range;
};

/// { ... }
class CompoundStmt : public Stmt {
public:
  CompoundStmt(llvm::ArrayRef<Stmt *> Body, llvm::SMRange Range)
      : Stmt(K_Compound, Range), Body(Body) {}
  llvm::ArrayRef<Stmt *> getBody() const { return Body; }
  static bool classof(const Stmt *S) { return S->getKind() == K_Compound; }

private:
  llvm::ArrayRef<Stmt *> Body;
};

/// A local variable declaration used as a statement.
class DeclStmt : public Stmt {
public:
  DeclStmt(VarDecl *Var, llvm::SMRange Range) : Stmt(K_Decl, Range), Var(Var) {}
  VarDecl *getVar() const { return Var; }
  static bool classof(const Stmt *S) { return S->getKind() == K_Decl; }

private:
  VarDecl *Var;
};

/// An expression followed by a semicolon.
class ExprStmt : public Stmt {
public:
  ExprStmt(Expr *E, llvm::SMRange Range) : Stmt(K_Expr, Range), E(E) {}
  Expr *getExpr() const { return E; }
  static bool classof(const Stmt *S) { return S->getKind() == K_Expr; }

private:
  Expr *E;
};

/// if (init; cond) then else else_. Init and Else may be null.
///
/// "if constexpr": the condition is a constant, and only the branch it
/// selects becomes code. In an instantiation of a template the other
/// branch is not even checked, so it may contain what makes no sense for
/// these template arguments.
class IfStmt : public Stmt {
public:
  IfStmt(Stmt *Init, Expr *Cond, Stmt *Then, Stmt *Else, bool IsConstexpr,
         llvm::SMRange Range)
      : Stmt(K_If, Range), Init(Init), Cond(Cond), Then(Then), Else(Else),
        IsConstexpr(IsConstexpr) {}
  bool isConstexpr() const { return IsConstexpr; }
  Stmt *getInit() const { return Init; }
  Expr *getCond() const { return Cond; }
  Stmt *getThen() const { return Then; }
  Stmt *getElse() const { return Else; }
  static bool classof(const Stmt *S) { return S->getKind() == K_If; }

private:
  Stmt *Init;
  Expr *Cond;
  Stmt *Then;
  Stmt *Else;
  bool IsConstexpr;
};

class WhileStmt : public Stmt {
public:
  WhileStmt(Expr *Cond, Stmt *Body, llvm::SMRange Range)
      : Stmt(K_While, Range), Cond(Cond), Body(Body) {}
  Expr *getCond() const { return Cond; }
  Stmt *getBody() const { return Body; }
  static bool classof(const Stmt *S) { return S->getKind() == K_While; }

private:
  Expr *Cond;
  Stmt *Body;
};

/// do body while (cond);
class DoStmt : public Stmt {
public:
  DoStmt(Stmt *Body, Expr *Cond, llvm::SMRange Range)
      : Stmt(K_Do, Range), Body(Body), Cond(Cond) {}
  Stmt *getBody() const { return Body; }
  Expr *getCond() const { return Cond; }
  static bool classof(const Stmt *S) { return S->getKind() == K_Do; }

private:
  Stmt *Body;
  Expr *Cond;
};

/// for (init; cond; inc) body. Init, Cond and Inc may each be null.
class ForStmt : public Stmt {
public:
  ForStmt(Stmt *Init, Expr *Cond, Expr *Inc, Stmt *Body, llvm::SMRange Range)
      : Stmt(K_For, Range), Init(Init), Cond(Cond), Inc(Inc), Body(Body) {}
  Stmt *getInit() const { return Init; }
  Expr *getCond() const { return Cond; }
  Expr *getInc() const { return Inc; }
  Stmt *getBody() const { return Body; }
  static bool classof(const Stmt *S) { return S->getKind() == K_For; }

private:
  Stmt *Init;
  Expr *Cond;
  Expr *Inc;
  Stmt *Body;
};

/// return; or return value;
class ReturnStmt : public Stmt {
public:
  ReturnStmt(Expr *Value, llvm::SMRange Range)
      : Stmt(K_Return, Range), Value(Value) {}
  Expr *getValue() const { return Value; }
  static bool classof(const Stmt *S) { return S->getKind() == K_Return; }

private:
  Expr *Value;
};

class BreakStmt : public Stmt {
public:
  explicit BreakStmt(llvm::SMRange Range) : Stmt(K_Break, Range) {}
  static bool classof(const Stmt *S) { return S->getKind() == K_Break; }
};

class ContinueStmt : public Stmt {
public:
  explicit ContinueStmt(llvm::SMRange Range) : Stmt(K_Continue, Range) {}
  static bool classof(const Stmt *S) { return S->getKind() == K_Continue; }
};

/// A lone semicolon.
class NullStmt : public Stmt {
public:
  explicit NullStmt(llvm::SMRange Range) : Stmt(K_Null, Range) {}
  static bool classof(const Stmt *S) { return S->getKind() == K_Null; }
};

/// static_assert(cond); or static_assert(cond, "message");
/// Compilation fails if the constant cond is false.
class StaticAssertStmt : public Stmt {
public:
  StaticAssertStmt(Expr *Cond, llvm::StringRef Message, llvm::SMRange Range)
      : Stmt(K_StaticAssert, Range), Cond(Cond), Message(Message) {}
  Expr *getCond() const { return Cond; }
  /// The text between the quotes as written, or empty.
  llvm::StringRef getMessage() const { return Message; }
  static bool classof(const Stmt *S) { return S->getKind() == K_StaticAssert; }

private:
  Expr *Cond;
  llvm::StringRef Message;
};

} // namespace kern

#endif
