#ifndef KERN_SEMA_TYPEDCHECKER_H
#define KERN_SEMA_TYPEDCHECKER_H

#include "hir/Hir.h"
#include "sema/Operand.h"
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
/// It asks Sema what names, types and classes are. A caller that only wants
/// the tree of a whole expression calls Sema::buildTyped; one that has to
/// know the type first, as for "auto x = e;", takes the operand (check) and
/// says what it is for afterwards (initialize, finish).
class TypedChecker {
public:
  /// The member that value I of "S{1, 2}" is for (TypedCreate.cpp).
  static const FieldDecl *memberFor(const RecordDecl *R, size_t I);

  TypedChecker(Sema &S, hir::Body &Out) : S(S), Ctx(S.Ctx), Out(Out) {}

  //===--- Full expressions -----------------------------------------------===//

  /// The things a full expression is for. Null after an error.
  hir::Expr *discarded(Expr *E);
  hir::Expr *discarded(const Operand &O);
  hir::Expr *condition(Expr *E);
  hir::Expr *initializer(Expr *E, QualType T);
  /// "T x{a, b};"
  hir::Expr *created(InitListExpr *E, QualType T);
  hir::Expr *returned(Expr *E, QualType T);
  hir::Expr *returned(Operand O, QualType T);
  QualType giveUpLocal(const Operand &O);
  /// What a name of a structured binding stands for, in the variable.
  /// A value of member F as a value of the anonymous unions it is in: of
  /// the member of Whole that they are.
  hir::Expr *inUnions(const FieldDecl *F, hir::Expr *Value,
                      const RecordDecl *Whole);
  hir::Expr *bound(const BindingInfo &B, llvm::SMLoc Loc);
  /// What F, a comparison that is "= default", compares, in order: "a.x ==
  /// b.x" or "a.x <=> b.x" for each base and member. Says why if there is
  /// one it cannot compare; nothing is reported.
  std::string compareParts(const FunctionDecl *F,
                           llvm::SmallVectorImpl<hir::Expr *> &Out);
  /// H, one of the above, is all of a full expression: what running it takes
  /// is found (Sema::findUses). For null, what is known of the parts is,
  /// which are still code that uses what it names.
  hir::Expr *finish(hir::Expr *H);

  //===--- Operands -------------------------------------------------------===//

  Operand check(Expr *E);
  /// O as something that has a type: the one Want asks for if O has none
  /// of its own. Null if there is no such thing.
  hir::Expr *adapt(const Operand &O, QualType Want);
  /// The same, still an operand.
  Operand settle(const Operand &O, QualType Want = {});
  Operand typed(hir::Expr *E, Expr *Syntax) {
    return E ? Operand{Operand::Typed, false, E, Syntax} : Operand();
  }
  /// Checks each of Args for its own errors, where there is nothing to do
  /// with them.
  void standalone(llvm::ArrayRef<Expr *> Args);
  /// The value of E: what is at the place, if E is one.
  hir::Expr *value(hir::Expr *E);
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
    /// How well it fits, spec §6: smaller is better, -1 not at all. After
    /// that, what comes after the function it goes through, and how far up
    /// a base is.
    int Rank = -1, Second = 0, Up = 0;
    /// The object of a member function declared without '&' and '&&', which
    /// takes any.
    bool AnyObject = false;
    /// From a pointer, not from nullptr.
    bool OfPointer = false;
    /// The 'implicit' constructor or operator it goes through, if any.
    const FunctionDecl *Through = nullptr;
    explicit operator bool() const { return Rank >= 0; }
  };
  enum FunctionUse { NoFunctions, ImplicitFunctions, AnyFunctions };
  Conversion convert(const Operand &From, QualType To,
                     FunctionUse Use = ImplicitFunctions);
  /// The object of a call to its member function F, found in Scope: its
  /// class or a base of that.
  Conversion convertObject(const Operand &Object, const FunctionDecl *F,
                           const RecordDecl *Scope);
  /// Which of two conversions of one operand is better: negative for A, 0
  /// for neither ([over.ics.rank]).
  int compare(const Conversion &A, const Conversion &B) const;
  using ConversionSite = Sema::ConversionSite;
  /// Null after saying why it cannot be done.
  hir::Expr *apply(const Operand &From, const Conversion &C,
                   ConversionSite Site = ConversionSite::Initialization);
  /// Both, for the one thing From is for.
  hir::Expr *initialize(const Operand &From, QualType To,
                        ConversionSite Site = ConversionSite::Initialization);
  /// What F, an 'implicit' constructor or a conversion operator, makes of
  /// From: a To.
  hir::Expr *throughFunction(const Operand &From, const FunctionDecl *F,
                             QualType To);

private:
  // Chooses among the ways of making an object as a call does.
  friend class Sema;
  using OpenNode = Operand::OpenNode;
  /// What was in the way, in short, when something came to nothing.
  std::string Why;
  /// The largest parts that were checked without an error.
  llvm::SmallVector<hir::Expr *, 4> Parts;

  bool close(const Operand &O, QualType T, bool Asked);
  llvm::ArrayRef<OpenNode> opened(llvm::ArrayRef<OpenNode> L,
                                  llvm::ArrayRef<OpenNode> R, hir::Expr *Whole,
                                  Expr *Written);

  //===--- Expressions ----------------------------------------------------===//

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
  /// "move(x)" without "std::": the call of the one the compiler provides
  /// that it stands for. Null if the name is a function of the program;
  /// Failed after an error.
  Expr *stdBuiltin(CallExpr *E, DeclRefExpr *Ref, bool &Failed);
  Operand castTo(CastExpr *E);
  /// The steps castTo is made of.
  Operand castValue(CastExpr *E, const Operand &O, QualType To);
  Operand castReference(CastExpr *E, QualType To);
  Operand builtin(BuiltinCallExpr *E);
  /// __builtin_lanes, with its packs expanded.
  Operand lanes(BuiltinCallExpr *E, llvm::ArrayRef<Expr *> Args);
  Operand packIndex(PackIndexExpr *E);
  /// "(args + ... + 0)" and "(f(args), ...)"
  Operand fold(FoldExpr *E);
  Operand attempt(TryExpr *E);
  Operand lambda(LambdaExpr *E);
  Operand named(const Sema::Named &N, Expr *E);
  /// A pointer to F, which E names.
  hir::Expr *functionValue(FunctionDecl *F, Expr *E);
  /// Which function the name of several is where a Want is wanted.
  FunctionDecl *chooseFunction(const Operand &O, QualType Want,
                               bool *Ambiguous = nullptr);
  /// Checks the arguments of a call. False if there is no telling how many
  /// there are, because of an expansion with an error.
  bool arguments(llvm::ArrayRef<Expr *> Written, Operands &Out);
  /// Writes out the pack expansions among Args. After an error, the others
  /// are checked on their own.
  bool expand(llvm::ArrayRef<Expr *> &Args);
  /// The operation on numbers and pointers, both of them values.
  hir::Expr *arithmetic(BinaryOp Op, hir::Expr *L, hir::Expr *R,
                        BinaryExpr *E);

  //===--- Places and values ----------------------------------------------===//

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

  //===--- Converting -----------------------------------------------------===//

  /// "Shape s = circle;" would keep only a part of the circle.
  bool slices(const Operand &From, QualType To) {
    return !To->isReference() && S.isSlicing(From.type(), To);
  }
  /// Whether a From has a single To in it, if that is a base.
  bool onlyOneBase(QualType From, QualType To, llvm::SMLoc Loc);
  /// The value of E, a T made for Site, if E may be copied or moved.
  hir::Expr *newValue(hir::Expr *E, const Operand &Of, ConversionSite Site);
  /// The function that makes a To of From; Ambiguous if several do. ForRef:
  /// an object of a class derived from To will do.
  const FunctionDecl *findFunction(const Operand &From, QualType To,
                                   FunctionUse Use, bool &Ambiguous,
                                   bool ForRef = false);
  const FunctionDecl *findReferenceFunction(const Operand &From, QualType To);
  /// The conversion operators of From, those of its bases too, that can be
  /// used here, and what templates of them make for a To.
  llvm::SmallVector<const FunctionDecl *, 4>
  conversionsOf(const Operand &From, QualType To, FunctionUse Use);
  hir::Expr *toBool(const Operand &From);
  /// Whether O is a bool, or an object with an operator bool.
  bool isCondition(const Operand &O);
  /// The declaration a const O is the name of, if it is one.
  const Decl *namedBy(const Operand &O);
  /// Whether O names an object that can be changed; if not, says why.
  bool mayChange(const Operand &O, llvm::SMLoc Loc, const char *Action);
  /// The operator a class object is a condition through.
  const FunctionDecl *boolOperator(const Operand &O);

  //===--- Calls ----------------------------------------------------------===//

  static bool isMember(const FunctionDecl *F) {
    return F->isMethod() || F->isStatic();
  }
  /// How far a candidate gets: the first thing in its way, in the order
  /// they are looked at. What a failed call says is about those that got
  /// furthest.
  enum class Stage : uint8_t {
    Broken,  // its declaration has an error
    Count,   // of the arguments
    Unasked, // an argument does not convert, so its constraint is not asked
    Constraint,
    NeedsObject,
    ConstObject,
    Qualifier, // "f() &&" on an object in use
    Literal,   // does not take a number where one is written
    Arguments,
    Fits,
  };
  struct Candidate {
    const FunctionDecl *F;
    /// "b == a" for what is written "a == b" (spec §5.6): F takes the
    /// arguments in the opposite order.
    bool Reversed = false;
    Stage Reached = Stage::Broken;
    /// For each argument, as written, from Arguments on.
    llvm::SmallVector<Conversion, 6> Fit = {};
  };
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
    /// The same for the two operands in the opposite order.
    llvm::SmallVector<FunctionDecl *, 0> Reversed;
    llvm::SmallVector<std::pair<const TemplateDecl *, bool>, 0>
        ReversedTemplates;
    /// The templates that make no function for these arguments, and why.
    llvm::SmallVector<std::pair<const TemplateDecl *, std::string>, 0> Refused;
    /// How many of those take this many arguments, not counting the place
    /// of the call, and so may be what was meant.
    unsigned NumMeant = 0;
    /// How many of them got the furthest, how far that is, and where the
    /// last of them is.
    unsigned NumClosest = 0;
    Sema::DeductionFailure::Stage Closest = Sema::DeductionFailure::Count;
    size_t LastClosest = 0;
    /// One of the name that is not exported.
    const Decl *Hidden = nullptr;
    llvm::ArrayRef<TypeRepr *> Written;
    /// "f<int32_t>(a)" and "f<>(a)", which are only ever templates.
    bool TemplatesOnly = false;
    bool HasObject = false;
    /// The object is *this, and not written.
    bool OnThis = false;
    /// The class the function is named in: that of the object in "o.f()", B
    /// in "o.B::f()" and "B::f()". What access the name gives is decided
    /// there.
    const RecordDecl *Naming = nullptr;
    /// The class of the object, which protected members are used through.
    const RecordDecl *ObjectClass = nullptr;
    /// Where members of the name were found: that class or a base of it.
    const RecordDecl *Scope = nullptr;
    /// The same for the second operand, if it is the object.
    const RecordDecl *ReversedScope = nullptr;
    /// Several bases have such members, which has been reported.
    bool SeveralBases = false;
    /// Members of this class, named where there is no object of it: only
    /// static ones can be called.
    const RecordDecl *StaticOnly = nullptr;
    /// Parameters that only mark "a++".
    unsigned Markers = 0;
    /// For constructors: copying a T is what its copy constructor is for,
    /// and no constructor template.
    const RecordDecl *Made = nullptr;

    /// The object of a member function is not one of its parameters.
    size_t objectArgs(const Candidate &F) const {
      return (HasObject || F.Reversed) && isMember(F.F);
    }
    /// The first parameter is the object, and there is none to give it.
    bool lacksObject(const FunctionDecl *F) const {
      return StaticOnly && F->isExplicitObject();
    }
    /// The place among the arguments, the object being the first, of the one
    /// written as number I.
    static size_t placeOf(const Candidate &F, size_t I) {
      return F.Reversed ? 1 - I : I;
    }
    /// Argument I is the object that member function F is called on.
    bool isObject(const Candidate &F, size_t I) const {
      return placeOf(F, I) < objectArgs(F);
    }
    /// The type of the parameter that takes argument I, if there is one.
    QualType paramOf(const Candidate &F, size_t I) const {
      if (isObject(F, I))
        return {};
      I = placeOf(F, I) + lacksObject(F.F) - objectArgs(F);
      return I >= F.F->getParams().size() - Markers
                 ? QualType()
                 : F.F->getParams()[I]->getType();
    }
  };
  struct Choice {
    enum Kind : uint8_t { NoMatch, Ambiguous, Found };
    Kind K = NoMatch;
    const FunctionDecl *F = nullptr;
    bool Reversed = false;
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
  /// Adds the arguments the call leaves out, after the first Given, whose
  /// default is __builtin_argument_text; how many those are.
  size_t passArgumentTexts(Choice &Chosen, size_t Given);
  Stage judge(const Candidate &F, const Candidates &C, const Operands &Args);
  void compare(const Candidates &C, Operands &Args, Choice &Result);
  bool mayUse(const Candidates &C, const FunctionDecl *F);
  /// Adds the functions the templates make for these arguments.
  bool instantiate(Candidates &C, Operands &Args);
  /// Object is null if there is none; it goes through Naming, "o.B::f()".
  /// What std::debug_assert checks may not be there to change something:
  /// with -fno-debug-assert it is not computed.
  void checkNoEffect(hir::Expr *Condition);
  hir::Call *makeCall(const Choice &Chosen, hir::Expr *Object, Expr *E,
                      const RecordDecl *Naming = nullptr);
  /// Made, if wanted, is what was chosen.
  Operand callOperator(llvm::StringRef Spelling, Operands &Args, Expr *E,
                       unsigned Markers = 0, Choice *Made = nullptr);
  /// Adds what "b == a" could call, for "a == b": the functions of C from
  /// Free and FreeTemplates on, which are no members, and the members of the
  /// class of b.
  void addReversed(Candidates &C, const Operands &Args, size_t Free,
                   size_t FreeTemplates);
  /// F, which takes nothing but the object: a conversion operator, "->".
  hir::Call *callOn(const FunctionDecl *F, hir::Expr *Object, Expr *E);
  void addMembers(Candidates &C, const RecordDecl *R, llvm::StringRef Name);
  void addFriends(Candidates &C, llvm::StringRef Name, Operands &Args);
  /// InTemplates: templates see the functions that are not exported too.
  void addFunctions(Candidates &C, const Sema::FunctionSet &Fns);
  void addModule(Candidates &C, const ModuleDecl *M, llvm::StringRef Name,
                 bool InTemplates = false);
  bool variadic(llvm::ArrayRef<Operand> Extra,
                llvm::SmallVectorImpl<hir::Expr *> &Out);

  //===--- Creating objects (TypedCreate.cpp) -----------------------------===//

  /// "T{a, b}" and "T(a)", with the type written in front.
  Operand createWritten(InitListExpr *E);
  /// The same once the T is known.
  hir::Expr *create(QualType T, InitListExpr *E);
  /// Values: what Args is, if it is one thing and known already.
  hir::Expr *createFrom(QualType T, llvm::ArrayRef<Expr *> Args,
                        bool Parenthesized, Expr *E, Operands Values = {});
  hir::Expr *createValue(QualType T, llvm::ArrayRef<Expr *> Args,
                         bool Parenthesized, Expr *E);
  hir::Expr *fromInnerList(QualType T, InitListExpr *Inner, Expr *E);
  hir::Expr *aggregate(QualType T, llvm::ArrayRef<Expr *> Args,
                       Operands &Values, Expr *E);
  const FunctionDecl *conversionTo(QualType T, const Operand &O);
  static QualType partType(const RecordDecl *R, size_t I);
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
  /// "vector<int32_t>{1, 2, 3}": what C++ takes for a list of elements is a
  /// call of a constructor here (spec §3.2).
  bool areElements(const Candidates &C, const Operands &Args);
  struct CallReport;
  /// After the error for a call of T, one of the algorithms, that is
  /// written as in C++: "std::sort(v.begin(), v.end())".
  void noteWholeRange(const Candidates &C, const TemplateDecl *T,
                      const Operands &Args);
  void explain(const Candidates &C, const Choice &Failed, const Operands &Args);
  void explainList(QualType T, InitListExpr *E,
                   llvm::ArrayRef<const FunctionDecl *> Closest,
                   bool Ambiguous);
  void explainFunctions(const Operand &Names, QualType Want, bool Ambiguous);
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
  void checkReturnedLambda(LambdaExpr *E);
  void checkReturnedMembers(const hir::Expr *H, InitListExpr *E);

  //===--- The rest -------------------------------------------------------===//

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
