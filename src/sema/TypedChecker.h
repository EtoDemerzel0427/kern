#ifndef KERN_SEMA_TYPEDCHECKER_H
#define KERN_SEMA_TYPEDCHECKER_H

#include "hir/Hir.h"
#include "sema/Sema.h"

namespace kern {

/// Checks an expression by translating it: what comes back is the typed
/// tree of what it means (hir/Hir.h), or nothing if it means nothing.
///
/// A check changes nothing outside the tree it returns. Trying something
/// that does not work out, a candidate of a call or one way of reading
/// "c ? a : b", is therefore no different from anything else: what came
/// back is dropped.
///
/// This is the pilot. It runs next to the old checker, after it, for each
/// full expression that one accepted. It asks Sema what names, types and
/// classes are, and never how an expression was checked, but for the few
/// kinds of expressions it hands back to it (hir::Legacy).
class TypedChecker {
public:
  TypedChecker(Sema &S, hir::Body &Out) : S(S), Ctx(S.Ctx), Out(Out) {}

  /// The four things a full expression is for. Null if it is not covered.
  hir::Expr *discarded(Expr *E);
  hir::Expr *condition(Expr *E);
  hir::Expr *initializer(Expr *E, QualType T);
  /// "T x{a, b};"
  hir::Expr *created(InitListExpr *E, QualType T);
  hir::Expr *returned(Expr *E, QualType T);
  /// What was in the way when one of these returned null.
  std::string Why;
  /// The expressions handed back to the old checker.
  llvm::SmallPtrSet<const Expr *, 4> HandedBack;

private:
  //===--- Operands -------------------------------------------------------===//

  /// A part of an expression that has been checked, before the code around
  /// it has said what it is for. Most have a type of their own. The others
  /// get theirs from that code (adapt), and are not checked again for it.
  struct Operand {
    enum Kind : uint8_t {
      Invalid,
      Typed,     // E says all there is to say
      Number,    // made of integer literals: any integer type will do
      List,      // "{a, b}": what it makes depends on what is wanted
      Functions, // the name of several functions
    };
    Kind K = Invalid;
    /// Number: written with nothing but literals, "-1" or "2 * 3", and not
    /// "1 << n". Only such a one waits for the parameter it is passed to.
    bool Plain = false;
    hir::Expr *E = nullptr;
    Expr *Syntax = nullptr;
    /// Number: the nodes that get the type, all the same one.
    hir::ExprList Open = {};
    llvm::ArrayRef<FunctionDecl *> Overloads = {};

    explicit operator bool() const { return K != Invalid; }
    /// Null while it has none.
    QualType type() const { return K == Typed ? E->Ty : QualType(); }
    bool isRecord() const { return type() && type()->isRecord(); }
    bool isPlace() const { return K == Typed && E->isPlace(); }
    /// Names an object that stays in use.
    bool isLValue() const {
      return K == Typed && E->Cat == hir::Category::Place;
    }
  };
  using Operands = llvm::SmallVector<Operand, 6>;

  Operand typed(hir::Expr *E, Expr *Syntax) {
    return E ? Operand{Operand::Typed, false, E, Syntax} : Operand();
  }
  /// O as something that has a type: the one Want asks for if O has none
  /// of its own. Null if there is no such thing.
  hir::Expr *adapt(const Operand &O, QualType Want);
  /// The same, still an operand.
  Operand settle(const Operand &O, QualType Want = {}) {
    return typed(adapt(O, Want), O.Syntax);
  }

  //===--- Expressions ----------------------------------------------------===//

  Operand check(Expr *E);
  Operand checkKind(Expr *E);
  Operand integer(IntegerLiteral *E);
  Operand text(StringLiteral *E);
  Operand name(DeclRefExpr *E);
  Operand qualifiedName(EnumeratorExpr *E);
  Operand unary(UnaryExpr *E);
  Operand binary(BinaryExpr *E);
  Operand assignment(BinaryExpr *E);
  Operand assignClass(BinaryExpr *E, Operand To);
  Operand conditional(ConditionalExpr *E);
  Operand call(CallExpr *E);
  Operand callValue(CallExpr *E, Operand Callee, Operands &Args);
  Operand callPointer(CallExpr *E, hir::Expr *Callee, Operands &Args);
  Operand subscript(SubscriptExpr *E);
  Operand member(MemberExpr *E);
  Operand move(MoveExpr *E);
  Operand castTo(CastExpr *E);
  Operand legacy(Expr *E);
  Operand names(llvm::ArrayRef<FunctionDecl *> Functions, Expr *E);
  hir::Expr *functionValue(const FunctionDecl *F, llvm::SMLoc Loc);
  bool arguments(Expr *Owner, llvm::ArrayRef<Expr *> Written, Operands &Out);
  /// The operation on numbers and pointers, both of them values.
  hir::Expr *arithmetic(BinaryOp Op, hir::Expr *L, hir::Expr *R,
                        BinaryExpr *E);

  //===--- Places and values ----------------------------------------------===//

  /// The value of E: what is at the place, if E is one.
  hir::Expr *value(hir::Expr *E);
  /// A place that has the object E is: a temporary, if E is a value.
  hir::Expr *place(hir::Expr *E);
  hir::Expr *toBase(hir::Expr *Place, const RecordDecl *Base);
  hir::Expr *field(hir::Expr *Object, const FieldDecl *F, llvm::SMLoc Loc);
  hir::Expr *convertValue(hir::Expr *V, QualType To);
  /// *this, as the code being checked sees it.
  hir::Expr *thisObject(llvm::SMLoc Loc);
  hir::Expr *thisPointer(llvm::SMLoc Loc);
  /// What the '.' or '->' of E follows.
  hir::Expr *objectOf(MemberExpr *E);

  //===--- Conversions ----------------------------------------------------===//

  /// How an operand becomes a To where nothing asks for it. It is worked
  /// out once: overload resolution compares these, and what is chosen is
  /// then applied as it is.
  struct Conversion {
    enum Kind : uint8_t {
      None,
      Ambiguous,     // through a function, but two fit equally well
      Value,         // the value itself, or widened
      Bind,          // a reference to the object, or to a base in it
      BindTemporary, // a reference to a temporary made from it
    };
    Kind K = None;
    QualType To;
    /// How well it fits, spec §6: smaller is better, -1 not at all.
    int Rank = -1, Ref = 0, Up = 0;
    /// The 'implicit' constructor or operator it goes through, if any.
    const FunctionDecl *Through = nullptr;
    explicit operator bool() const { return Rank >= 0; }
  };
  enum FunctionUse { NoFunctions, ImplicitFunctions, AnyFunctions };
  Conversion convert(const Operand &From, QualType To,
                     FunctionUse Use = ImplicitFunctions);
  hir::Expr *apply(const Operand &From, const Conversion &C);
  /// Both, for the one thing From is for.
  hir::Expr *initialize(const Operand &From, QualType To);
  /// The function that makes a To of From; Ambiguous if several do.
  const FunctionDecl *findFunction(const Operand &From, QualType To,
                                   FunctionUse Use, bool &Ambiguous);
  const FunctionDecl *findReferenceFunction(const Operand &From, QualType To);
  hir::Expr *throughFunction(const Operand &From, const FunctionDecl *F,
                             QualType To);
  hir::Expr *toBool(const Operand &O);

  //===--- Calls ----------------------------------------------------------===//

  /// What a call chooses among. The object of a member function, if there
  /// is one, is the first argument; that is all the difference there is
  /// between "o.f(a)", "f(a)" and "o + a".
  struct Candidates {
    llvm::SmallVector<FunctionDecl *, 8> Functions;
    /// Each with whether it is a member of the class of the object.
    llvm::SmallVector<std::pair<const TemplateDecl *, bool>, 2> Templates;
    llvm::ArrayRef<TypeRepr *> Written;
    bool HasObject = false;
    /// Named where there is no object: only static ones can be called.
    bool StaticOnly = false;
    /// Parameters that only mark "a++".
    unsigned Markers = 0;
    Expr *Site = nullptr;
    /// For constructors: copying a T is what its copy constructor is for,
    /// and no constructor template.
    const RecordDecl *Made = nullptr;
  };
  struct Choice {
    enum Kind : uint8_t { NoMatch, Ambiguous, Found };
    Kind K = NoMatch;
    const FunctionDecl *F = nullptr;
    /// What is passed to F, converted to its parameters.
    llvm::SmallVector<hir::Expr *, 6> Args;
    explicit operator bool() const { return K == Found; }
  };
  Choice resolve(Candidates &C, Operands &Args);
  /// Adds the functions the templates make for these arguments.
  bool instantiate(Candidates &C, Operands &Args);
  static bool isMember(const FunctionDecl *F) {
    return F->isMethod() || F->isStatic();
  }
  /// Object is null if there is none; it goes through Naming, "o.B::f()".
  hir::Call *makeCall(const Choice &Chosen, hir::Expr *Object, Expr *E,
                      const RecordDecl *Naming = nullptr);
  Operand callOperator(llvm::StringRef Spelling, Operands &Args, Expr *E,
                       unsigned Markers = 0,
                       llvm::ArrayRef<FunctionDecl *> Extra = {},
                       const FunctionDecl **Chosen = nullptr,
                       llvm::SmallVectorImpl<hir::Expr *> *Converted = nullptr);
  /// F, which takes nothing but the object: a conversion operator, "->".
  hir::Expr *callOn(const FunctionDecl *F, hir::Expr *Object, Expr *E);
  void addMembers(Candidates &C, const RecordDecl *R, llvm::StringRef Name);
  void addFriends(Candidates &C, llvm::StringRef Name, Operands &Args);
  void addModule(Candidates &C, const ModuleDecl *M, llvm::StringRef Name);
  bool variadic(llvm::ArrayRef<Operand> Extra,
                llvm::SmallVectorImpl<hir::Expr *> &Out);

  //===--- Creating objects -----------------------------------------------===//

  /// "T{a, b}" and "T(a)".
  hir::Expr *create(QualType T, InitListExpr *E);
  hir::Expr *createFrom(QualType T, llvm::ArrayRef<Expr *> Args,
                        bool Parenthesized, InitListExpr *List, Expr *E);
  hir::Expr *construct(QualType T, Operands &Args, Expr *E);
  /// "{a, b}" where a T is wanted; Nested, as part of another list.
  hir::Expr *fromList(QualType T, InitListExpr *E, bool Nested);
  hir::Expr *element(Expr *E, QualType T);

  //===--- The rest -------------------------------------------------------===//

  /// While it lives, Sema sees these operands with the types found here:
  /// template argument deduction and the search for friends read them from
  /// a record. (After the pilot they would take operands.)
  struct Facts {
    Facts(TypedChecker &C, llvm::ArrayRef<Operand> Ops);
    BodyInfo Seen;
    llvm::SmallVector<Expr *, 6> Args;
    llvm::SaveAndRestore<BodyInfo *> In;
  };
  template <typename T, typename... ArgTs> T *make(ArgTs &&...Args) {
    return Out.make<T>(std::forward<ArgTs>(Args)...);
  }
  std::nullptr_t fail(const llvm::Twine &What) {
    if (Why.empty())
      Why = What.str();
    return nullptr;
  }
  Operand invalid(const llvm::Twine &What) {
    fail(What);
    return Operand();
  }

  Sema &S;
  ASTContext &Ctx;
  hir::Body &Out;
  /// Inside one element of an expansion.
  unsigned ElementDepth = 0;
};

} // namespace kern

#endif
