#ifndef KERN_AST_EXPR_H
#define KERN_AST_EXPR_H

#include "ast/Type.h"
#include "llvm/ADT/ArrayRef.h"
#include "llvm/ADT/StringRef.h"
#include "llvm/Support/Casting.h"
#include "llvm/Support/SMLoc.h"
#include <cstdint>
#include <optional>

namespace kern {

class Decl;
class PackDecl;
class ParamDecl;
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

/// The comparison that says of "b, a" what Op says of "a, b".
inline BinaryOp mirrored(BinaryOp Op) {
  switch (Op) {
  case BinaryOp::Less:
    return BinaryOp::Greater;
  case BinaryOp::Greater:
    return BinaryOp::Less;
  case BinaryOp::LessEqual:
    return BinaryOp::GreaterEqual;
  case BinaryOp::GreaterEqual:
    return BinaryOp::LessEqual;
  default:
    return Op;
  }
}

enum class CastKind : uint8_t {
  Functional, // int64_t(x)
  Static,     // static_cast<T>(x)
  Reinterpret,
  Const,
  Dynamic, // dynamic_cast<void*>(p) only
  CStyle,  // (T)x, already reported: has type T, and nothing is checked
};

const char *getSpelling(UnaryOp Op);
const char *getSpelling(BinaryOp Op);
const char *getCastKindName(CastKind Kind);

class Expr;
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
    K_Member,
    K_InitList,
    K_This,
    K_Move,
    K_BuiltinCall,
    K_TypeTrait,
    K_Requires,
    K_Enumerator,
    K_PackExpansion,
    K_Designated,
    K_PackElement,
    K_SizeofPack,
    K_PackIndex,
    K_Fold,
    K_Try,
    K_Lambda,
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
  /// 1.5f is a float, 1.5 a double. An f at the end is always the suffix:
  /// a hexadecimal literal ends in the decimal digits of its exponent.
  bool isFloat() const { return Text.ends_with_insensitive("f"); }
  /// The digits as APFloat reads them: no separators, no suffix.
  std::string getDigits() const {
    std::string Digits;
    for (char C : Text.drop_back(isFloat() ? 1 : 0))
      if (C != '\'')
        Digits.push_back(C);
    return Digits;
  }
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
  /// "&n", "&(n)": the operand of '&', which uses the variable itself, not
  /// only its value.
  bool isAddressOperand() const { return AddressOperand; }
  void setAddressOperand() { AddressOperand = true; }
  /// "move(x)" where "using std::move;" or "using namespace std;" holds:
  /// the function of std that the compiler provides, unless the name is a
  /// member of the class or something else that comes first.
  bool canBeStdBuiltin() const { return StdBuiltin; }
  void setStdBuiltin() { StdBuiltin = true; }
  static bool classof(const Expr *E) { return E->getKind() == K_DeclRef; }

private:
  llvm::StringRef Name;
  llvm::StringRef Qualifier;
  llvm::ArrayRef<TypeRepr *> TemplateArgs;
  bool HasTemplateArgs;
  bool StdBuiltin = false;
  bool AddressOperand = false;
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
  CallExpr(Expr *Callee, llvm::ArrayRef<Expr *> Args,
           llvm::SMRange Range, llvm::SMLoc LParenLoc = {})
      : Expr(K_Call, Range), Callee(Callee), Args(Args),
        LParenLoc(LParenLoc) {}
  Expr *getCallee() const { return Callee; }
  llvm::ArrayRef<Expr *> getArgs() const { return Args; }
  llvm::SMLoc getLParenLoc() const { return LParenLoc; }
  /// Where the call is for the default arguments it uses
  /// (std::source_location), as clang puts it: the '(' of "o(a)" that
  /// calls the operator() of an object, the member name of "o.f(a)", or
  /// else its start. "o[i]" is at its '[' (SubscriptExpr).
  llvm::SMLoc getSiteLoc(bool CallsObject) const;
  static bool classof(const Expr *E) { return E->getKind() == K_Call; }

private:
  Expr *Callee;
  llvm::ArrayRef<Expr *> Args;
  llvm::SMLoc LParenLoc;
};

/// base[index], or "o[]", "o[i, j]" for a class with such an operator[]
/// (C++23).
class SubscriptExpr : public Expr {
public:
  SubscriptExpr(Expr *Base, llvm::ArrayRef<Expr *> Args, llvm::SMRange Range,
                llvm::SMLoc LBracketLoc = {})
      : Expr(K_Subscript, Range), Base(Base), Args(Args),
        LBracketLoc(LBracketLoc) {}
  Expr *getBase() const { return Base; }
  /// As written: a pack is expanded by Sema::expandArgs.
  llvm::ArrayRef<Expr *> getArgs() const { return Args; }
  /// The '[': where a call of operator[] is, as clang puts it, for its
  /// errors and the default arguments it uses (std::source_location).
  llvm::SMLoc getLBracketLoc() const {
    return LBracketLoc.isValid() ? LBracketLoc : getLoc();
  }
  static bool classof(const Expr *E) { return E->getKind() == K_Subscript; }

private:
  Expr *Base;
  llvm::ArrayRef<Expr *> Args;
  llvm::SMLoc LBracketLoc;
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
  static bool classof(const Expr *E) { return E->getKind() == K_Cast; }

private:
  CastKind CK;
  TypeRepr *Type;
  Expr *Operand;
};

/// "Color::Red": a name of an enum, after the name of its type. The type
/// is written like any other, so it may be an alias, or a template
/// parameter that stands for an enum.
class EnumeratorExpr : public Expr {
public:
  EnumeratorExpr(TypeRepr *Type, llvm::StringRef Name, llvm::SMLoc NameLoc,
                 llvm::SMRange Range)
      : Expr(K_Enumerator, Range), Type(Type), Name(Name), NameLoc(NameLoc) {}
  TypeRepr *getTypeRepr() const { return Type; }
  llvm::StringRef getName() const { return Name; }
  llvm::SMLoc getNameLoc() const { return NameLoc; }
  /// "Box::make<int32_t>(x)": a static member function template, with
  /// arguments for its parameters.
  bool hasTemplateArgs() const { return HasTemplateArgs; }
  llvm::ArrayRef<TypeRepr *> getTemplateArgs() const { return TemplateArgs; }
  void setTemplateArgs(llvm::ArrayRef<TypeRepr *> Args) {
    TemplateArgs = Args;
    HasTemplateArgs = true;
  }
  /// "&Shape::f"
  bool isAddressOperand() const { return AddressOperand; }
  void setAddressOperand() { AddressOperand = true; }
  static bool classof(const Expr *E) { return E->getKind() == K_Enumerator; }

private:
  TypeRepr *Type;
  llvm::StringRef Name;
  llvm::SMLoc NameLoc;
  llvm::ArrayRef<TypeRepr *> TemplateArgs;
  bool HasTemplateArgs = false;
  bool AddressOperand = false;
};

/// "f(args)..." in a list of arguments: the pattern once for each element
/// of the parameter packs it names (spec §8.5). It is what is written;
/// what it expands to in one instantiation is a list of PackElementExpr
/// (Sema::expandArgs).
class PackExpansionExpr : public Expr {
public:
  PackExpansionExpr(Expr *Pattern, llvm::ArrayRef<llvm::StringRef> Packs,
                    llvm::ArrayRef<Expr *> Candidates, llvm::SMLoc EllipsisLoc,
                    llvm::SMRange Range)
      : Expr(K_PackExpansion, Range), Pattern(Pattern), Packs(Packs),
        Candidates(Candidates), EllipsisLoc(EllipsisLoc) {}
  Expr *getPattern() const { return Pattern; }
  /// The names in the pattern that were parameter packs where it was
  /// parsed, those inside an expansion of its own left out.
  llvm::ArrayRef<llvm::StringRef> getPacks() const { return Packs; }
  /// The other names and the member accesses in the pattern. One of them
  /// can be a pack that is a member of a class ("t.elems"), which only
  /// semantic analysis can tell.
  llvm::ArrayRef<Expr *> getCandidates() const { return Candidates; }
  llvm::SMLoc getEllipsisLoc() const { return EllipsisLoc; }
  static bool classof(const Expr *E) { return E->getKind() == K_PackExpansion; }

private:
  Expr *Pattern;
  llvm::ArrayRef<llvm::StringRef> Packs;
  llvm::ArrayRef<Expr *> Candidates;
  llvm::SMLoc EllipsisLoc;
};

/// ".x = value" in "Point{.x = 1, .y = 2}": the value of the member x. Only
/// an argument of an InitListExpr is one, and then all its arguments are.
class DesignatedExpr : public Expr {
public:
  DesignatedExpr(llvm::StringRef Name, llvm::SMLoc NameLoc, Expr *Value,
                 llvm::SMRange Range)
      : Expr(K_Designated, Range), Name(Name), NameLoc(NameLoc), Value(Value) {
  }
  llvm::StringRef getName() const { return Name; }
  llvm::SMLoc getNameLoc() const { return NameLoc; }
  Expr *getValue() const { return Value; }
  static bool classof(const Expr *E) { return E->getKind() == K_Designated; }

private:
  llvm::StringRef Name;
  llvm::SMLoc NameLoc;
  Expr *Value;
};

/// "args...[I]", "t.elems...[I]": element number I of a pack. The pack is
/// a name or a member access; I is a constant expression.
class PackIndexExpr : public Expr {
public:
  PackIndexExpr(Expr *Pack, Expr *Index, llvm::SMLoc EllipsisLoc,
                llvm::SMRange Range)
      : Expr(K_PackIndex, Range), Pack(Pack), Index(Index),
        EllipsisLoc(EllipsisLoc) {}
  Expr *getPack() const { return Pack; }
  Expr *getIndex() const { return Index; }
  llvm::SMLoc getEllipsisLoc() const { return EllipsisLoc; }
  static bool classof(const Expr *E) { return E->getKind() == K_PackIndex; }

private:
  Expr *Pack;
  Expr *Index;
  llvm::SMLoc EllipsisLoc;
};

/// One element of an expansion: the pattern with every pack standing for
/// its element number Index. Made by semantic analysis, once for each
/// instantiation.
///
/// The pattern is the tree of the template, shared by all elements. Each has
/// a typed tree of its own.
class PackElementExpr : public Expr {
public:
  PackElementExpr(Expr *Pattern, llvm::ArrayRef<const PackDecl *> Packs,
                  unsigned Index)
      : Expr(K_PackElement, Pattern->getRange()), Pattern(Pattern),
        Packs(Packs), Index(Index) {}
  Expr *getPattern() const { return Pattern; }
  /// The packs that stand for their element number Index in the pattern.
  llvm::ArrayRef<const PackDecl *> getPacks() const { return Packs; }
  unsigned getIndex() const { return Index; }
  static bool classof(const Expr *E) { return E->getKind() == K_PackElement; }

private:
  Expr *Pattern;
  llvm::ArrayRef<const PackDecl *> Packs;
  unsigned Index;
};

/// "try e" (spec §9): the value in a std::expected or std::optional; if
/// there is none, the function returns the error at this point.
class TryExpr : public Expr {
public:
  TryExpr(Expr *Operand, llvm::SMLoc TryLoc, llvm::SMRange Range)
      : Expr(K_Try, Range), Operand(Operand), TryLoc(TryLoc) {}
  Expr *getOperand() const { return Operand; }
  llvm::SMLoc getTryLoc() const { return TryLoc; }
  static bool classof(const Expr *E) { return E->getKind() == K_Try; }

private:
  Expr *Operand;
  llvm::SMLoc TryLoc;
};

/// "sizeof...(Ts)": how many elements a parameter pack has.
class SizeofPackExpr : public Expr {
public:
  SizeofPackExpr(llvm::StringRef Name, llvm::SMLoc NameLoc, llvm::SMRange Range)
      : Expr(K_SizeofPack, Range), Name(Name), NameLoc(NameLoc) {}
  llvm::StringRef getName() const { return Name; }
  llvm::SMLoc getNameLoc() const { return NameLoc; }
  static bool classof(const Expr *E) { return E->getKind() == K_SizeofPack; }

private:
  llvm::StringRef Name;
  llvm::SMLoc NameLoc;
};

/// A fold: an operator put between the elements of a pack.
///
///   (args + ...)        a0 + (a1 + a2)           pack on the left
///   (... + args)        (a0 + a1) + a2           pack on the right
///   (args + ... + x)    a0 + (a1 + (a2 + x))
///   (x + ... + args)    ((x + a0) + a1) + a2
///   (f(args), ...)      f(a0), then f(a1), then f(a2); no value
///
/// The last one is the only place a comma separates expressions that are
/// evaluated one after the other: Kern has no comma operator.
class FoldExpr : public Expr {
public:
  FoldExpr(std::optional<BinaryOp> Op, Expr *Pattern, Expr *Init,
           bool PackOnLeft, llvm::ArrayRef<llvm::StringRef> Packs,
           llvm::ArrayRef<Expr *> Candidates, llvm::SMLoc OpLoc,
           llvm::SMRange Range)
      : Expr(K_Fold, Range), Op(Op), Pattern(Pattern), Init(Init),
        Packs(Packs), Candidates(Candidates), OpLoc(OpLoc),
        PackOnLeft(PackOnLeft) {}
  /// As in PackExpansionExpr.
  llvm::ArrayRef<Expr *> getCandidates() const { return Candidates; }
  /// "(a + ... + b)" where neither side names a pack of the template.
  /// One of them has a member pack in it, which only semantic analysis
  /// can find: then the pattern is the left side and the other operand
  /// the right one, until it is known better.
  bool isSideOpen() const { return SideOpen; }
  llvm::ArrayRef<Expr *> getInitCandidates() const { return InitCandidates; }
  void setSideOpen(llvm::ArrayRef<Expr *> C) {
    SideOpen = true;
    InitCandidates = C;
  }
  /// Empty for the comma.
  std::optional<BinaryOp> getOp() const { return Op; }
  Expr *getPattern() const { return Pattern; }
  /// The operand that is not a pack, or null.
  Expr *getInit() const { return Init; }
  bool isPackOnLeft() const { return PackOnLeft; }
  llvm::ArrayRef<llvm::StringRef> getPacks() const { return Packs; }
  llvm::SMLoc getOpLoc() const { return OpLoc; }
  static bool classof(const Expr *E) { return E->getKind() == K_Fold; }

private:
  std::optional<BinaryOp> Op;
  Expr *Pattern;
  Expr *Init;
  llvm::ArrayRef<llvm::StringRef> Packs;
  llvm::ArrayRef<Expr *> Candidates;
  llvm::ArrayRef<Expr *> InitCandidates;
  llvm::SMLoc OpLoc;
  bool PackOnLeft;
  bool SideOpen = false;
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
  /// "v.get<0>()": the template arguments of a member function template.
  bool hasTemplateArgs() const { return HasTemplateArgs; }
  llvm::ArrayRef<TypeRepr *> getTemplateArgs() const { return TemplateArgs; }
  /// The name and the template arguments after it.
  llvm::SMRange getNameRange() const { return NameRange; }
  void setTemplateArgs(llvm::ArrayRef<TypeRepr *> Args, llvm::SMRange Range) {
    TemplateArgs = Args;
    HasTemplateArgs = true;
    NameRange = Range;
  }
  /// "s.Shape::area()": the class, the object's own or one of its bases,
  /// whose member is meant. A call through it is not virtual. Empty when
  /// the name is not qualified.
  llvm::StringRef getQualifier() const { return Qualifier; }
  llvm::SMLoc getQualifierLoc() const { return QualifierLoc; }
  void setQualifier(llvm::StringRef Q, llvm::SMLoc Loc) {
    Qualifier = Q;
    QualifierLoc = Loc;
  }
  /// "b.Box<int32_t>::get()": the qualifier with template arguments, as a
  /// type, when it has them; null otherwise.
  TypeRepr *getQualifierType() const { return QualifierType; }
  void setQualifierType(TypeRepr *T) { QualifierType = T; }
  static bool classof(const Expr *E) { return E->getKind() == K_Member; }

private:
  TypeRepr *QualifierType = nullptr;
  Expr *Base;
  llvm::StringRef Qualifier;
  llvm::SMLoc QualifierLoc;
  llvm::StringRef Name;
  llvm::SMLoc NameLoc;
  llvm::SMRange NameRange{NameLoc, NameLoc};
  llvm::ArrayRef<TypeRepr *> TemplateArgs;
  bool IsArrow;
  bool HasTemplateArgs = false;
};

inline llvm::SMLoc CallExpr::getSiteLoc(bool CallsObject) const {
  if (CallsObject && LParenLoc.isValid())
    return LParenLoc;
  if (const auto *M = llvm::dyn_cast<MemberExpr>(Callee))
    return M->getNameLoc();
  return getLoc();
}

/// T{a, b}: a new value of type T built from a list. For a class this
/// initializes the members in order; for a scalar the list holds at most
/// one value, and T{} is zero.
///
/// The TypeRepr is null for a node that semantic analysis created itself
/// when rewriting "T x{a, b};".
class InitListExpr : public Expr {
public:
  InitListExpr(TypeRepr *Type, llvm::ArrayRef<Expr *> Args,
               llvm::SMRange Range)
      : Expr(K_InitList, Range), Type(Type), Args(Args) {}
  TypeRepr *getTypeRepr() const { return Type; }
  llvm::ArrayRef<Expr *> getArgs() const { return Args; }
  /// Whether the values are given by the names of the members,
  /// "T{.x = 1}". Sema::placeDesignated puts them in the places of the
  /// members.
  bool isDesignated() const {
    return !Args.empty() && llvm::isa<DesignatedExpr>(Args[0]);
  }
  /// Whether it was written with parentheses, "T(x)". For a class that
  /// is the same as "T{x}". For anything else it is a conversion the
  /// programmer asked for, like "double(x)", which matters in a template,
  /// where "T(1)" has to work for every T.
  bool isParenthesized() const { return IsParenthesized; }
  void setParenthesized() { IsParenthesized = true; }
  /// "T x = {1, 2, 3};": a list of elements, with no type written, for a
  /// constructor that takes a std::initializer_list (spec §3.2 ③). Inside
  /// one, an element written "{a, b}" is also one of these: the elements of
  /// a container, or the members of an aggregate. So is the only argument
  /// of "T{{1, 2, 3}}", which makes a T from the list.
  bool isBracedList() const { return IsBracedList; }
  void setBracedList() { IsBracedList = true; }
  static bool classof(const Expr *E) { return E->getKind() == K_InitList; }

private:
  TypeRepr *Type;
  llvm::ArrayRef<Expr *> Args;
  bool IsParenthesized = false;
  bool IsBracedList = false;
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
///
/// std::forward<T>(x) is the same node with T written: x is handed on as
/// what T says its caller passed, an object still in use ("T" is "X&") or
/// a value that was given up.
class MoveExpr : public Expr {
public:
  MoveExpr(Expr *Operand, llvm::SMRange Range, TypeRepr *ForwardType = nullptr)
      : Expr(K_Move, Range), Operand(Operand), ForwardType(ForwardType) {}
  Expr *getOperand() const { return Operand; }
  /// The T of std::forward<T>; null for std::move.
  TypeRepr *getForwardType() const { return ForwardType; }
  static bool classof(const Expr *E) { return E->getKind() == K_Move; }

private:
  Expr *Operand;
  TypeRepr *ForwardType;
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
  /// std::is_within_lifetime(p): whether an object at p is within its
  /// lifetime; only while compiling (spec §10).
  IsWithinLifetime,
  /// __builtin_source_location(): a std::source_location for where it is,
  /// or for the use of the default code it is in (spec §10). Consteval;
  /// the default argument of std::source_location::current.
  SourceLocation,
  /// std::bit_cast<To>(from): an object of type To with the bytes of from
  /// (spec §4.2). Both types are trivially copyable and of one size.
  BitCast,
  /// __builtin_popcountg(x), __builtin_clzg(x), __builtin_ctzg(x): how
  /// many bits of x, an unsigned integer, are 1; how many 0 bits come
  /// before the highest 1, after the lowest 1. An int32_t; for x == 0 the
  /// counts of zeros are the width of x (clang's forms with one argument
  /// leave that undefined). What <bit> is made with.
  PopCount,
  CountLeadingZeros,
  CountTrailingZeros,
  /// __builtin_bswapg(x): x, an integer, with its bytes in reverse order.
  ByteSwap,
  /// __builtin_mul_high(a, b): the high half of the product of a and b,
  /// unsigned integers of one type, taken at twice their width: for
  /// uint64_t, the top 64 bits of the 128-bit product. Kern has no 128-bit
  /// integer type; std::to_chars is made with this.
  MulHigh,
  /// __builtin_sqrt(x), __builtin_floor(x) and so on: x, a float or a
  /// double, through what is one instruction on most machines, and is
  /// exactly rounded on all: the same while compiling. No errno. What
  /// std::sqrt, std::floor... are made with.
  Sqrt,
  Floor,
  Ceil,
  Trunc,
  Round, // halves away from zero
  FAbs,
  /// __builtin_argument_text(p), the default argument of a parameter: how
  /// the argument for p, a parameter before it, is written in the call, as
  /// the '#' of C++'s macros gives it. What std::assert is made with.
  ArgumentText,
  /// __builtin_target_os(), __builtin_target_arch(): what the program is
  /// compiled for, an int32_t. What std::target is made with.
  TargetOS,
  TargetArch,
  /// __builtin_to_underlying(e): the number of enum value e, of the type
  /// the enum is stored as.
  ToUnderlying,
  /// __builtin_cpu_ticks(), a uint64_t: the processor's own counter, read
  /// without waiting for what comes before. _ordered waits. _frequency is
  /// how many ticks a second has, or 0 where the processor does not say.
  /// What std::cpu_ticks is made with.
  CpuTicks,
  CpuTicksOrdered,
  CpuTicksFrequency,
  /// Reads and writes of the scalar at p that other threads may make at
  /// the same time (spec §11.1). The order is a constant, a MemoryOrder.
  /// What std::atomic is made with:
  ///   __builtin_atomic_load(p, order)
  ///   __builtin_atomic_store(p, value, order)
  ///   __builtin_atomic_exchange(p, value, order), the value before; and
  ///   __builtin_atomic_fetch_add and so on, for integers
  ///   __builtin_atomic_compare_exchange(p, expected, value, weak, success,
  ///     failure): whether *p was *expected and is now value; what it was
  ///     is written to *expected in any case
  ///   __builtin_atomic_fence(order)
  AtomicLoad,
  AtomicStore,
  AtomicExchange,
  AtomicFetchAdd,
  AtomicFetchSub,
  AtomicFetchAnd,
  AtomicFetchOr,
  AtomicFetchXor,
  AtomicCompareExchange,
  AtomicFence,
  /// __builtin_target_vector_bytes(): how many bytes one vector
  /// instruction of the processor works on, a size_t.
  TargetVectorBytes,
  /// __builtin_lanes(op, n, pointers...): op, a LaneOp, done to n numbers
  /// at once. What std::simd is made with; the forms are at LaneOp.
  Lanes, // the last one (findCompilerFn)
};

/// What __builtin_lanes does. The numbers are those of lane_op in
/// lib/std/simd. Each works on n numbers of one type T that lie one after
/// the other in memory, aligned as a T: everything is read before anything
/// is written, so "to" may be one of the operands. "m" is a mask: integers
/// with the sign and the width of T, 0 for no and -1 for yes.
enum class LaneOp : uint8_t {
  Splat, // (to, x): n times x
  Copy,  // (to, a)
  // (to, a), and the same as the operation on one number.
  Neg,
  Not,
  Sqrt,
  Floor,
  Ceil,
  Trunc,
  Round,
  FAbs,
  // (to, a, b), also the same; the division is of floating-point numbers.
  Add,
  Sub,
  Mul,
  Div,
  And,
  Or,
  Xor,
  MulHigh, // of signed integers too
  // (to, a, count), one int32_t for all; stops the program as the shift of
  // one number does.
  Shl,
  Shr,
  // (m, a, b)
  Equal,
  Less,
  LessEqual,
  Select,  // (to, m, a, b): a where m says yes
  Convert, // (to, a), to numbers of another type: U(x) for each
  /// (to, a, size, indices...): a has size numbers, the indices, n of them,
  /// say which goes where. All are constants.
  Permute,
  /// (to, a, b): to each of the n numbers the products of the next four
  /// of a and b are added, 8-bit integers. Wraps as int32_t does.
  DotAdd,
  // (a), the one number that n integers give together.
  Sum,
  Min,
  Max,
  AllOf, // and
  AnyOf, // or
  Bits,  // (m): a uint64_t with bit i set where m says yes
};
constexpr unsigned NumLaneOps = unsigned(LaneOp::Bits) + 1;
/// "add", as KIR prints it.
const char *getName(LaneOp O);

/// How an atomic operation orders the other reads and writes of its thread
/// for the threads that see it: C++'s, without consume. The numbers are
/// those of std::memory_order.
enum class MemoryOrder : uint8_t { Relaxed, Acquire, Release, AcqRel, SeqCst };

/// The name of builtin Fn as it is written: "std::bit_cast",
/// "__builtin_popcountg".
const char *getBuiltinName(BuiltinFn Fn);
/// The builtin whose name begins with "__builtin_" that Name is.
std::optional<BuiltinFn> findCompilerFn(llvm::StringRef Name);

/// Where "T{a, b}" ends: its '}', which is where C++ says an aggregate
/// initialization is (std::source_location of the default values it
/// uses). For one the compiler made, from "T x{a, b};" or a member
/// initializer, the '}' of what was written, or else the end of E.
inline llvm::SMLoc closingBraceOf(const Expr *E) {
  llvm::SMRange R = E->getRange();
  if (!R.Start.isValid() || !R.End.isValid())
    return E->getLoc();
  const char *P = R.End.getPointer();
  while (P > R.Start.getPointer() &&
         (P[-1] == ' ' || P[-1] == '\t' || P[-1] == '\n' || P[-1] == '\r' ||
          P[-1] == ';'))
    --P;
  if (P > R.Start.getPointer() && P[-1] == '}')
    return llvm::SMLoc::getFromPointer(P - 1);
  return R.End;
}

/// Which function "std::allocate" is; none for move and forward, which are
/// a MoveExpr.
std::optional<BuiltinFn> findBuiltinFn(llvm::StringRef Name);

class BuiltinCallExpr : public Expr {
public:
  BuiltinCallExpr(BuiltinFn Fn, TypeRepr *TypeArg,
                  llvm::ArrayRef<Expr *> Args, llvm::SMRange Range)
      : Expr(K_BuiltinCall, Range), Fn(Fn), TypeArg(TypeArg), Args(Args) {}
  BuiltinFn getFn() const { return Fn; }
  /// The T of "std::allocate<T>", or null.
  TypeRepr *getTypeArg() const { return TypeArg; }
  llvm::ArrayRef<Expr *> getArgs() const { return Args; }
  static bool classof(const Expr *E) { return E->getKind() == K_BuiltinCall; }

private:
  BuiltinFn Fn;
  TypeRepr *TypeArg;
  llvm::ArrayRef<Expr *> Args;
};

/// A question about types that the compiler answers while compiling.
enum class TypeTrait : uint8_t {
  SizeOf,                  // sizeof(T)
  AlignOf,                 // alignof(T)
  IsTriviallyCopyable,     // std::is_trivially_copyable_v<T>
  IsTriviallyDestructible, // std::is_trivially_destructible_v<T>
  IsSame,                  // std::is_same_v<A, B>, std::same_as<A, B>
  IsConvertible,           // std::convertible_to<From, To>
  IsPolymorphic,           // std::is_polymorphic_v<T>
  IsAbstract,              // std::is_abstract_v<T>
  IsEmpty,                 // std::is_empty_v<T>
  IsEnum,                  // std::is_enum_v<T>
  IsClass,                 // std::is_class_v<T>
  IsUnion,                 // std::is_union_v<T>
  IsBaseOf,                // std::is_base_of_v<Base, Derived>
};

/// The spelling of a trait, as in source.
inline const char *getSpelling(TypeTrait T) {
  static const char *const Names[] = {"sizeof",
                                      "alignof",
                                      "std::is_trivially_copyable_v",
                                      "std::is_trivially_destructible_v",
                                      "std::is_same_v",
                                      "std::convertible_to",
                                      "std::is_polymorphic_v",
                                      "std::is_abstract_v",
                                      "std::is_empty_v",
                                      "std::is_enum_v",
                                      "std::is_class_v",
                                      "std::is_union_v",
                                      "std::is_base_of_v"};
  return Names[static_cast<unsigned>(T)];
}

/// How many types the trait is asked about.
inline unsigned getNumTypes(TypeTrait T) {
  return T == TypeTrait::IsSame || T == TypeTrait::IsConvertible ||
                 T == TypeTrait::IsBaseOf
             ? 2
             : 1;
}

/// Which trait "is_same_v" is, for the ones named after "std::".
std::optional<TypeTrait> findTypeTrait(llvm::StringRef Name);

/// sizeof(T), alignof(T) and the type traits of the standard library
/// (spec §8.4). The value is a constant; semantic analysis records it.
class TypeTraitExpr : public Expr {
public:
  TypeTraitExpr(TypeTrait Trait, llvm::ArrayRef<TypeRepr *> Types,
                llvm::SMRange Range)
      : Expr(K_TypeTrait, Range), Trait(Trait), Types(Types) {}
  TypeTrait getTrait() const { return Trait; }
  llvm::ArrayRef<TypeRepr *> getTypes() const { return Types; }
  static bool classof(const Expr *E) { return E->getKind() == K_TypeTrait; }

private:
  TypeTrait Trait;
  llvm::ArrayRef<TypeRepr *> Types;
};

/// One line of a requires-expression (spec §8.7).
struct Requirement {
  enum Kind : uint8_t {
    Simple,   // a + b;                     the expression is valid
    Type,     // typename vector<T>;        the type is valid
    Compound, // { a + b } -> C<int32_t>;   valid, and its type satisfies C
    Nested,   // requires C<T>;             the constraint holds
  };
  Kind TheKind;
  /// The expression; for Nested the constraint.
  Expr *E = nullptr;
  /// For Type the type; for Compound what follows "->", written like a
  /// type with one template argument less than the concept takes, or null.
  TypeRepr *Repr = nullptr;
  llvm::SMRange Range;
};

/// One entry of a lambda's capture list (spec §6).
struct LambdaCapture {
  enum Kind : uint8_t {
    Copy,     ///< "x", or "x = e"
    Ref,      ///< "&x", or "&x = e"
    This,     ///< "this": the object, by its address
    CopyThis, ///< "*this": a copy of the object
  };
  LambdaCapture(Kind TheKind, llvm::StringRef Name, llvm::SMRange Range)
      : TheKind(TheKind), Name(Name), Range(Range) {}
  Kind TheKind;
  /// Empty for this and *this.
  llvm::StringRef Name;
  llvm::SMRange Range;
  /// "x = e": a member of the closure made from e rather than a copy of
  /// (or reference to) a variable of the enclosing code.
  Expr *Init = nullptr;
  /// "xs..." and "...ys = e": a pack, a member for each element. For the
  /// second, e is the pattern, expanded over Packs.
  bool IsPack = false;
  llvm::ArrayRef<llvm::StringRef> Packs;
  llvm::ArrayRef<Expr *> Candidates;
};

/// A name a lambda's body uses that is not declared inside the lambda,
/// at its first use. What it refers to is known only to semantic
/// analysis; a local variable of the enclosing code is captured.
struct NameUse {
  llvm::StringRef Name;
  llvm::SMRange Range;
  /// The body takes its address: "&n". That uses the variable itself, not
  /// only its value (an odr-use in C++), so a constexpr variable is
  /// captured like any other.
  bool AddressTaken = false;
  /// Only operands that are not evaluated name it, "sizeof(n)" and
  /// "decltype(n)": the body needs its type but not the variable, so it is
  /// not captured ([expr.prim.lambda.capture]/7).
  bool Unevaluated = false;
  /// The body names all of it, "f(n...)" or "n...[0]": inside an expansion
  /// around the lambda not only the element that one is at.
  bool Expanded = false;
};

/// "[captures](params) mutable -> T { body }" (spec §6): an object of a
/// class of its own, the closure type, with a member for each captured
/// variable and an operator() whose body is the lambda's. Semantic
/// analysis makes the class, one each time the lambda is checked: the
/// enclosing function may be a template, made again for each set of
/// arguments.
class LambdaExpr : public Expr {
public:
  enum class Default : uint8_t { None, Copy, Ref };

  LambdaExpr(Default D, llvm::SMLoc DefaultLoc,
             llvm::ArrayRef<LambdaCapture> Captures, Decl *Call, bool Mutable,
             llvm::ArrayRef<NameUse> Uses, llvm::SMLoc ThisUse,
             unsigned Index, llvm::SMRange Range)
      : Expr(K_Lambda, Range), Captures(Captures), Uses(Uses), Call(Call),
        DefaultLoc(DefaultLoc), ThisUse(ThisUse), Index(Index), TheDefault(D),
        Mutable(Mutable) {}

  /// "[=]" or "[&]" at the start of the capture list.
  Default getDefault() const { return TheDefault; }
  llvm::SMLoc getDefaultLoc() const { return DefaultLoc; }
  llvm::ArrayRef<LambdaCapture> getCaptures() const { return Captures; }
  /// The operator() as written: a FunctionDecl, or for a generic lambda
  /// ("auto" parameters, "[]<typename T>") a TemplateDecl. Each closure
  /// type gets its own copy.
  Decl *getCall() const { return Call; }
  bool isMutable() const { return Mutable; }
  /// The names the body uses that are declared outside it, in the order
  /// of their first use. Lambdas inside it count: their captures are
  /// uses of the names in this one.
  llvm::ArrayRef<NameUse> getUses() const { return Uses; }
  /// The "A::m" of the body, evaluated ones only: m may be a member of the
  /// enclosing object.
  llvm::ArrayRef<EnumeratorExpr *> getQualifiedUses() const {
    return QualifiedUses;
  }
  void setQualifiedUses(llvm::ArrayRef<EnumeratorExpr *> U) {
    QualifiedUses = U;
  }
  /// Where the body first uses 'this', or names it in the capture list of
  /// a lambda inside it; invalid if it does not.
  llvm::SMLoc getThisUse() const { return ThisUse; }
  /// Its number among the lambdas of the function it is written in, which
  /// tells closure types apart in symbol names.
  unsigned getIndex() const { return Index; }
  static bool classof(const Expr *E) { return E->getKind() == K_Lambda; }

private:
  llvm::ArrayRef<LambdaCapture> Captures;
  llvm::ArrayRef<NameUse> Uses;
  llvm::ArrayRef<EnumeratorExpr *> QualifiedUses;
  Decl *Call;
  llvm::SMLoc DefaultLoc;
  llvm::SMLoc ThisUse;
  unsigned Index;
  Default TheDefault;
  bool Mutable;
};

/// "requires(const T& a, const T& b) { a + b; }": whether what is written
/// between the braces is valid code. A bool that is known while compiling;
/// nothing in it is ever evaluated.
class RequiresExpr : public Expr {
public:
  RequiresExpr(llvm::ArrayRef<ParamDecl *> Params,
               llvm::ArrayRef<Requirement> Requirements, llvm::SMRange Range)
      : Expr(K_Requires, Range), Params(Params), Requirements(Requirements) {}
  /// As written. Their types depend on the template arguments, so
  /// semantic analysis declares objects of its own for them each time.
  llvm::ArrayRef<ParamDecl *> getParams() const { return Params; }
  llvm::ArrayRef<Requirement> getRequirements() const { return Requirements; }
  static bool classof(const Expr *E) { return E->getKind() == K_Requires; }

private:
  llvm::ArrayRef<ParamDecl *> Params;
  llvm::ArrayRef<Requirement> Requirements;
};

} // namespace kern

#endif
