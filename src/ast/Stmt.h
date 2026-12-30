#ifndef KERN_AST_STMT_H
#define KERN_AST_STMT_H

#include "llvm/ADT/ArrayRef.h"
#include "llvm/Support/SMLoc.h"
#include <cstdint>

namespace kern {

/// "[[likely]]" and "[[unlikely]]" in front of a branch, the body of a loop
/// or a case: how often it is taken, compared with the others.
enum class Likelihood : uint8_t { None, Likely, Unlikely };

inline Likelihood opposite(Likelihood H) {
  return H == Likelihood::Likely     ? Likelihood::Unlikely
         : H == Likelihood::Unlikely ? Likelihood::Likely
                                     : H;
}

class EnumDecl;
class Expr;
class TypeRepr;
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
    K_Switch,
    K_Fallthrough,
    K_EnumDecl,
    K_RecordDecl,
    K_AliasDecl,
    K_UsingEnum,
    K_Using,
    K_UsingNamespace,
    K_RangeFor,
    K_Compare,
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
  /// Its '}'; not valid for one the parser put together, such as the
  /// statements of a case.
  llvm::SMLoc getCloseLoc() const {
    const char *Start = getRange().Start.getPointer();
    const char *End = getRange().End.getPointer();
    return Start && End && *Start == '{' && End - Start > 1 && End[-1] == '}'
               ? llvm::SMLoc::getFromPointer(End - 1)
               : llvm::SMLoc();
  }
  /// For the body of a function: the parser reported an error in it and
  /// left out what it could not read, so the code is not what was
  /// written, and is not run while compiling.
  bool hasParseErrors() const { return ParseErrors; }
  void setParseErrors() { ParseErrors = true; }
  static bool classof(const Stmt *S) { return S->getKind() == K_Compound; }

private:
  llvm::ArrayRef<Stmt *> Body;
  bool ParseErrors = false;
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

/// "enum class E { ... };" inside a function. The declaration is what is
/// written; each function body that is checked gets an enum of its own
/// made from it, since the functions made from one template share the
/// statement (Sema::checkLocalEnum).
class EnumDeclStmt : public Stmt {
public:
  EnumDeclStmt(EnumDecl *D, llvm::SMRange Range)
      : Stmt(K_EnumDecl, Range), D(D) {}
  EnumDecl *getDecl() const { return D; }
  static bool classof(const Stmt *S) { return S->getKind() == K_EnumDecl; }

private:
  EnumDecl *D;
};

/// "struct Point { ... };" inside a function: a type until the end of the
/// block. What is written; as for an enum, each function body that is
/// checked gets a class of its own made from it (Sema::checkLocalClass).
class RecordDeclStmt : public Stmt {
public:
  RecordDeclStmt(RecordDecl *D, llvm::SMRange Range, VarDecl *Object = nullptr)
      : Stmt(K_RecordDecl, Range), D(D), Object(Object) {}
  RecordDecl *getDecl() const { return D; }
  /// "union { int32_t i; float f; };": the variable without a name that it
  /// declares; i and f are names of its members (VarDecl::getBindings).
  VarDecl *getObject() const { return Object; }
  static bool classof(const Stmt *S) { return S->getKind() == K_RecordDecl; }

private:
  RecordDecl *D;
  VarDecl *Object;
};

/// "using T = int32_t;" inside a function: a name for the type until the
/// end of the block.
class AliasDeclStmt : public Stmt {
public:
  AliasDeclStmt(AliasDecl *D, llvm::SMRange Range)
      : Stmt(K_AliasDecl, Range), D(D) {}
  AliasDecl *getDecl() const { return D; }
  static bool classof(const Stmt *S) { return S->getKind() == K_AliasDecl; }

private:
  AliasDecl *D;
};

/// "using enum Color;": the names of the enum can be written on their
/// own, "Red", until the end of the block.
class UsingEnumStmt : public Stmt {
public:
  UsingEnumStmt(TypeRepr *Type, llvm::SMRange Range)
      : Stmt(K_UsingEnum, Range), Type(Type) {}
  TypeRepr *getTypeRepr() const { return Type; }
  static bool classof(const Stmt *S) { return S->getKind() == K_UsingEnum; }

private:
  TypeRepr *Type;
};

/// "using geom::area;" inside a function, until the end of the block.
class UsingStmt : public Stmt {
public:
  UsingStmt(UsingDecl *D, llvm::SMRange Range) : Stmt(K_Using, Range), D(D) {}
  UsingDecl *getDecl() const { return D; }
  static bool classof(const Stmt *S) { return S->getKind() == K_Using; }

private:
  UsingDecl *D;
};

/// "using namespace geom;" inside a function: until the end of the block,
/// what the module exports is found as if this module declared it.
class UsingNamespaceStmt : public Stmt {
public:
  UsingNamespaceStmt(llvm::StringRef Qualifier, llvm::SMRange NameRange,
                     llvm::SMRange Range)
      : Stmt(K_UsingNamespace, Range), Qualifier(Qualifier),
        NameRange(NameRange) {}
  llvm::StringRef getQualifier() const { return Qualifier; }
  llvm::SMRange getNameRange() const { return NameRange; }
  static bool classof(const Stmt *S) {
    return S->getKind() == K_UsingNamespace;
  }

private:
  llvm::StringRef Qualifier;
  llvm::SMRange NameRange;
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
  enum class IfKind : uint8_t {
    Plain,
    /// "if constexpr (cond)": one branch is part of the function.
    Constexpr,
    /// "if consteval { }": the first branch runs while compiling, the
    /// other in the program (spec §10). No condition.
    Consteval,
    /// "if !consteval { }": the other way around.
    NotConsteval,
  };
  IfStmt(Stmt *Init, Expr *Cond, Stmt *Then, Stmt *Else, IfKind Kind,
         llvm::SMRange Range)
      : Stmt(K_If, Range), Init(Init), Cond(Cond), Then(Then), Else(Else),
        Kind(Kind) {}
  IfKind getIfKind() const { return Kind; }
  bool isConstexpr() const { return Kind == IfKind::Constexpr; }
  bool isConsteval() const {
    return Kind == IfKind::Consteval || Kind == IfKind::NotConsteval;
  }
  Stmt *getInit() const { return Init; }
  Expr *getCond() const { return Cond; }
  Stmt *getThen() const { return Then; }
  Stmt *getElse() const { return Else; }
  /// Whether the first branch is '[[likely]]'. A mark on the other one says
  /// the opposite about this one.
  Likelihood getHint() const { return Hint; }
  void setHint(Likelihood H) { Hint = H; }
  static bool classof(const Stmt *S) { return S->getKind() == K_If; }

private:
  Likelihood Hint = Likelihood::None;
  Stmt *Init;
  Expr *Cond;
  Stmt *Then;
  Stmt *Else;
  IfKind Kind;
};

class WhileStmt : public Stmt {
public:
  WhileStmt(Expr *Cond, Stmt *Body, llvm::SMRange Range)
      : Stmt(K_While, Range), Cond(Cond), Body(Body) {}
  Expr *getCond() const { return Cond; }
  Stmt *getBody() const { return Body; }
  /// "while (c) [[unlikely]] { ... }"
  Likelihood getHint() const { return Hint; }
  void setHint(Likelihood H) { Hint = H; }
  static bool classof(const Stmt *S) { return S->getKind() == K_While; }

private:
  Likelihood Hint = Likelihood::None;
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
  /// "for (...) [[unlikely]] { ... }"
  Likelihood getHint() const { return Hint; }
  void setHint(Likelihood H) { Hint = H; }
  static bool classof(const Stmt *S) { return S->getKind() == K_For; }

private:
  Likelihood Hint = Likelihood::None;
  Stmt *Init;
  Expr *Cond;
  Expr *Inc;
  Stmt *Body;
};

/// for (decl : range) body
///
/// The parser writes out what the loop means, as C++ defines it, in
/// statements that exist already:
///
///     auto&& <range> = range;
///     auto <begin> = <range>.begin();
///     auto <end> = <range>.end();
///     for (; <begin> != <end>; ++<begin>) { decl = *<begin>; body }
///
/// The three variables have names no program can write. Temporaries in
/// "range" live until the loop is over (C++23, P2718).
class RangeForStmt : public Stmt {
public:
  RangeForStmt(Stmt *Init, DeclStmt *RangeVar, DeclStmt *BeginVar,
               DeclStmt *EndVar, ForStmt *Loop, VarDecl *LoopVar, Expr *RangeExpr,
               llvm::SMRange Range)
      : Stmt(K_RangeFor, Range), Init(Init), RangeVar(RangeVar),
        BeginVar(BeginVar), EndVar(EndVar), Loop(Loop), LoopVar(LoopVar), RangeExpr(RangeExpr) {}
  /// "for (init; T x : range)"; may be null.
  Stmt *getInit() const { return Init; }
  DeclStmt *getRangeVar() const { return RangeVar; }
  DeclStmt *getBeginVar() const { return BeginVar; }
  DeclStmt *getEndVar() const { return EndVar; }
  ForStmt *getLoop() const { return Loop; }
  /// The variable the program declares, and what it loops over, as
  /// written.
  VarDecl *getLoopVar() const { return LoopVar; }
  Expr *getRangeExpr() const { return RangeExpr; }
  static bool classof(const Stmt *S) { return S->getKind() == K_RangeFor; }

private:
  Stmt *Init;
  DeclStmt *RangeVar;
  DeclStmt *BeginVar;
  DeclStmt *EndVar;
  ForStmt *Loop;
  VarDecl *LoopVar;
  Expr *RangeExpr;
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

/// The body of a comparison that is "= default" (spec §5.6): it compares
/// the two objects base by base and member by member, and returns what
/// comes out. What there is to compare is known once the class is, so it
/// is found where the body is checked, for each class made from a template
/// on its own.
class CompareStmt : public Stmt {
public:
  explicit CompareStmt(llvm::SMRange Range) : Stmt(K_Compare, Range) {}
  static bool classof(const Stmt *S) { return S->getKind() == K_Compare; }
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

/// "case value:", or "default:" if Value is null.
struct CaseLabel {
  Expr *Value;
  llvm::SMLoc Loc;
};

/// The labels written one after another and the statements up to the next
/// label. The statements have a scope of their own (spec §7.3), so they
/// are a block here although none is written.
struct SwitchSection {
  llvm::ArrayRef<CaseLabel> Labels;
  CompoundStmt *Body;
  /// "[[likely]] case 1:"
  Likelihood Hint = Likelihood::None;
};

/// switch (cond) { case a: ... default: ... }
class SwitchStmt : public Stmt {
public:
  SwitchStmt(Stmt *Init, Expr *Cond, llvm::ArrayRef<UsingEnumStmt *> Usings,
             llvm::ArrayRef<SwitchSection> Sections, llvm::SMRange Range)
      : Stmt(K_Switch, Range), Init(Init), Cond(Cond), Usings(Usings),
        Sections(Sections) {}
  /// "switch (init; value)"; may be null.
  Stmt *getInit() const { return Init; }
  Expr *getCond() const { return Cond; }
  /// "switch (c) { using enum Color; case Red: ...": what is written
  /// before the first case. It holds for every case.
  llvm::ArrayRef<UsingEnumStmt *> getUsings() const { return Usings; }
  llvm::ArrayRef<SwitchSection> getSections() const { return Sections; }
  bool hasDefault() const {
    for (const SwitchSection &S : Sections)
      for (const CaseLabel &L : S.Labels)
        if (!L.Value)
          return true;
    return false;
  }
  static bool classof(const Stmt *S) { return S->getKind() == K_Switch; }

private:
  Stmt *Init;
  Expr *Cond;
  llvm::ArrayRef<UsingEnumStmt *> Usings;
  llvm::ArrayRef<SwitchSection> Sections;
};

/// [[fallthrough]]; as the last statement of a case: control goes on into
/// the next one.
class FallthroughStmt : public Stmt {
public:
  explicit FallthroughStmt(llvm::SMRange Range) : Stmt(K_Fallthrough, Range) {}
  static bool classof(const Stmt *S) { return S->getKind() == K_Fallthrough; }
};

} // namespace kern

#endif
