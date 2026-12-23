#ifndef KERN_SEMA_TYPEDCHECKER_H
#define KERN_SEMA_TYPEDCHECKER_H

#include "hir/Hir.h"
#include "sema/Sema.h"

namespace kern {

/// E if it is "{a, b}" with no type in front of it.
InitListExpr *untypedList(Expr *E);
/// Looks through parentheses.
Expr *withoutParens(Expr *E);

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
/// classes are, and never how an expression was checked. What it still
/// takes from the old record: the elements of an expansion, the values of
/// immediate invocations and the class of a lambda.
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
  /// What a name of a structured binding stands for, in the variable.
  hir::Expr *bound(const BindingInfo &B, llvm::SMLoc Loc);
  /// The value of a constant expression, or of a part of one that the
  /// compiler computes on its own: E as it is, or after Through made a T
  /// of it.
  hir::Expr *constant(Expr *E, QualType T, const FunctionDecl *Through);
  /// What was in the way when one of these returned null.
  std::string Why;
  /// The largest parts that were checked without an error. When the whole
  /// has one, these are still code that uses what it names.
  llvm::SmallVector<hir::Expr *, 4> Parts;

private:
  //===--- Operands -------------------------------------------------------===//

  /// A part of an expression that has been checked, before the code around
  /// it has said what it is for. Most have a type of their own. The others
  /// get theirs from that code (adapt), and are not checked again for it.
  struct OpenNode {
    hir::Expr *E;
    Expr *Syntax;
  };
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
    /// Number: the nodes that get the type, all the same one, operands
    /// before what is computed from them.
    llvm::ArrayRef<OpenNode> Open = {};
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
  bool close(const Operand &O, QualType T, bool Asked);
  llvm::ArrayRef<OpenNode> opened(llvm::ArrayRef<OpenNode> L,
                                  llvm::ArrayRef<OpenNode> R, hir::Expr *Whole,
                                  Expr *Written);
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
  /// The steps castTo is made of.
  Operand castValue(CastExpr *E, const Operand &O, QualType To);
  Operand castReference(CastExpr *E, QualType To);
  Operand builtin(BuiltinCallExpr *E);
  Operand packIndex(PackIndexExpr *E);
  /// "(f(args), ...)"
  Operand inTurn(FoldExpr *E);
  Operand attempt(TryExpr *E);
  Operand lambda(LambdaExpr *E);
  /// The class of the lambda; null after an error.
  QualType closureOf(const LambdaExpr *E);
  Operand named(const Sema::Named &N, Expr *E);
  /// A pointer to F, which E names.
  hir::Expr *functionValue(FunctionDecl *F, Expr *E);
  void arguments(Expr *Owner, llvm::ArrayRef<Expr *> Written, Operands &Out);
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
  hir::Expr *convertValue(hir::Expr *V, QualType To, llvm::SMLoc Loc = {});
  /// *this, as the code being checked sees it, for what E writes.
  hir::Expr *thisObject(const Expr *E);
  hir::Expr *thisPointer(const Expr *E);
  /// A variable or parameter of this code, or what a lambda captured, of
  /// type T where it is named.
  hir::Expr *variable(const Decl *D, QualType T, llvm::SMLoc Loc);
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
  /// "Shape s = circle;" would keep only a part of the circle.
  bool slices(const Operand &From, QualType To) {
    return !To->isReference() && S.isSlicing(From.type(), To);
  }
  /// Whether a From has a single To in it, if that is a base.
  bool onlyOneBase(QualType From, QualType To, llvm::SMLoc Loc);
  enum FunctionUse { NoFunctions, ImplicitFunctions, AnyFunctions };
  Conversion convert(const Operand &From, QualType To,
                     FunctionUse Use = ImplicitFunctions);
  using ConversionSite = Sema::ConversionSite;
  /// Null after saying why it cannot be done.
  hir::Expr *apply(const Operand &From, const Conversion &C,
                   ConversionSite Site = ConversionSite::Initialization);
  /// Both, for the one thing From is for.
  hir::Expr *
  initialize(const Operand &From, QualType To,
             ConversionSite Site = ConversionSite::Initialization);
  /// The value of E, a T made for Site, if E may be copied or moved.
  hir::Expr *newValue(hir::Expr *E, const Operand &Of, ConversionSite Site);
  /// The function that makes a To of From; Ambiguous if several do.
  const FunctionDecl *findFunction(const Operand &From, QualType To,
                                   FunctionUse Use, bool &Ambiguous);
  const FunctionDecl *findReferenceFunction(const Operand &From, QualType To);
  hir::Expr *throughFunction(const Operand &From, const FunctionDecl *F,
                             QualType To);
  hir::Expr *toBool(const Operand &From);
  /// Whether O is a bool, or an object with an operator bool.
  bool isCondition(const Operand &O);
  /// Whether O names an object that can be changed; if not, says why.
  bool mayChange(const Operand &O, llvm::SMLoc Loc, const char *Action);
  /// The operator a class object is a condition through.
  const FunctionDecl *boolOperator(const Operand &O);

  //===--- Calls ----------------------------------------------------------===//

  static bool isMember(const FunctionDecl *F) {
    return F->isMethod() || F->isStatic();
  }
  /// What a call chooses among. The object of a member function, if there
  /// is one, is the first argument; that is all the difference there is
  /// between "o.f(a)", "f(a)" and "o + a".
  struct Candidates {
    /// What is written: "f(a)", "o(a)", "o + a", "T{a}".
    enum Form : uint8_t { Function, Object, Operator, Constructor };
    Form As = Function;
    llvm::StringRef Name;
    Expr *Site = nullptr;
    llvm::SmallVector<FunctionDecl *, 8> Functions;
    /// Each with whether it is a member of the class of the object.
    llvm::SmallVector<std::pair<const TemplateDecl *, bool>, 2> Templates;
    /// The templates that make no function for these arguments, and why.
    llvm::SmallVector<std::pair<const TemplateDecl *, std::string>, 0> Refused;
    /// One of the name that is not exported.
    const Decl *Hidden = nullptr;
    llvm::ArrayRef<TypeRepr *> Written;
    bool HasObject = false;
    /// The object is *this, and not written.
    bool OnThis = false;
    /// The class of the object as it is written, "o.f()": protected members
    /// are used through it.
    const RecordDecl *Naming = nullptr;
    /// Where members of the name were found: that class or a base of it.
    const RecordDecl *Scope = nullptr;
    /// Members of this class, named where there is no object of it: only
    /// static ones can be called.
    const RecordDecl *StaticOnly = nullptr;
    /// Parameters that only mark "a++".
    unsigned Markers = 0;
    /// For constructors: copying a T is what its copy constructor is for,
    /// and no constructor template.
    const RecordDecl *Made = nullptr;

    /// The object of a member function is not one of its parameters.
    size_t objectArgs(const FunctionDecl *F) const {
      return HasObject && isMember(F);
    }
    /// The type of the parameter that takes argument I, if there is one.
    QualType paramOf(const FunctionDecl *F, size_t I) const {
      size_t First = objectArgs(F);
      return I < First || I - First >= F->getParams().size() - Markers
                 ? QualType()
                 : F->getParams()[I - First]->getType();
    }
  };
  /// How far a candidate gets: the first thing in its way, in the order
  /// they are looked at. What a failed call says is about those that got
  /// furthest.
  enum class Stage : uint8_t {
    Broken, // its declaration has an error
    Constraint,
    Count, // of the arguments
    NeedsObject,
    ConstObject,
    Qualifier, // "f() &&" on an object in use
    Literal,   // does not take a number where one is written
    Arguments,
    Fits,
  };
  struct Candidate {
    const FunctionDecl *F;
    Stage Reached;
    /// For each argument, from Arguments on.
    llvm::SmallVector<Conversion, 6> Fit;
  };
  struct Choice {
    enum Kind : uint8_t { NoMatch, Ambiguous, Found };
    Kind K = NoMatch;
    const FunctionDecl *F = nullptr;
    /// What is passed to F, converted to its parameters.
    llvm::SmallVector<hir::Expr *, 6> Args;
    /// All there were, and the furthest one of them got.
    llvm::SmallVector<Candidate, 4> All;
    Stage Reached = Stage::Broken;
    explicit operator bool() const { return K == Found; }
  };
  /// The function a call is to, with its arguments; or none, after saying
  /// why. In steps: which could be meant, which fits best, and whether that
  /// one may be used.
  Choice resolve(Candidates &C, Operands &Args);
  Stage judge(const FunctionDecl *F, const Candidates &C, const Operands &Args);
  void compare(const Candidates &C, Operands &Args, Choice &Result);
  bool mayUse(const Candidates &C, const FunctionDecl *F);
  /// Adds the functions the templates make for these arguments.
  bool instantiate(Candidates &C, Operands &Args);
  /// Object is null if there is none; it goes through Naming, "o.B::f()".
  hir::Call *makeCall(const Choice &Chosen, hir::Expr *Object, Expr *E,
                      const RecordDecl *Naming = nullptr);
  Operand callOperator(llvm::StringRef Spelling, Operands &Args, Expr *E,
                       unsigned Markers = 0,
                       llvm::ArrayRef<FunctionDecl *> Extra = {},
                       const FunctionDecl **Chosen = nullptr,
                       llvm::SmallVectorImpl<hir::Expr *> *Converted = nullptr);
  /// F, which takes nothing but the object: a conversion operator, "->".
  hir::Call *callOn(const FunctionDecl *F, hir::Expr *Object, Expr *E);
  void addMembers(Candidates &C, const RecordDecl *R, llvm::StringRef Name);
  void addFriends(Candidates &C, llvm::StringRef Name, Operands &Args);
  void addModule(Candidates &C, const ModuleDecl *M, llvm::StringRef Name);
  bool variadic(llvm::ArrayRef<Operand> Extra,
                llvm::SmallVectorImpl<hir::Expr *> &Out);

  //===--- Creating objects (TypedCreate.cpp) -----------------------------===//

  /// "T{a, b}" and "T(a)".
  hir::Expr *create(QualType T, InitListExpr *E);
  hir::Expr *createFrom(QualType T, llvm::ArrayRef<Expr *> Args,
                        bool Parenthesized, Expr *E);
  hir::Expr *createValue(QualType T, llvm::ArrayRef<Expr *> Args,
                         bool Parenthesized, Expr *E);
  hir::Expr *fromInnerList(QualType T, InitListExpr *Inner, Expr *E);
  hir::Expr *aggregate(QualType T, llvm::ArrayRef<Expr *> Args,
                       Operands &Values, Expr *E);
  const FunctionDecl *conversionTo(QualType T, const Operand &O);
  static QualType partType(const RecordDecl *R, size_t I);
  void standalone(llvm::ArrayRef<Expr *> Args);
  hir::Expr *construct(QualType T, Operands &Args, Expr *E);
  /// "{a, b}" where a T is wanted; Nested, as part of another list.
  hir::Expr *fromList(QualType T, InitListExpr *E, bool Nested);
  hir::Expr *element(Expr *E, QualType T);

  //===--- What is wrong (TypedDiagnostics.cpp) ---------------------------===//

  /// Where the parts of a call are.
  struct Places {
    llvm::SMLoc Loc, Name;
    llvm::SMRange Range, NameRange, Object;
  };
  static Places placesOf(const Candidates &C);
  std::string nameOf(const Candidates &C);
  struct CallReport;
  void explain(const Candidates &C, const Choice &Failed, const Operands &Args);
  void explainList(QualType T, InitListExpr *E,
                   llvm::ArrayRef<const FunctionDecl *> Closest,
                   bool Ambiguous);
  void explainFunctions(const Operand &Names, QualType Want);
  /// Why follows "cannot convert A to B with static_cast".
  Operand explainCast(CastExpr *E, QualType From, QualType To,
                      llvm::StringRef Why);
  std::string whyRefused(const FunctionDecl *F);
  void explain(const Operand &From, const Conversion &C, ConversionSite Site);
  bool explainReference(const Operand &From, QualType To);
  std::string adviceFor(const Operand &From, QualType To);
  bool hasExplicitConstructor(const Operand &From, const RecordDecl *R);
  bool needsName(const Operand &From, const RecordDecl *R);

  //===--- Returned values (TypedLifetime.cpp) ----------------------------===//

  /// Whether what is returned, H of type T, refers to what ends with the
  /// function.
  void checkReturned(hir::Expr *H, Expr *Written, QualType T);
  void checkReturnedLambda(const LambdaExpr *E);
  void checkReturnedMembers(const hir::Expr *H, InitListExpr *E);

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
};

} // namespace kern

#endif
