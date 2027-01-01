#ifndef KERN_SEMA_SEMA_H
#define KERN_SEMA_SEMA_H

#include "ast/Decl.h"
#include "ast/Dependencies.h"
#include "ast/Expr.h"
#include "ast/Stmt.h"
#include "ast/Type.h"
#include "hir/Hir.h"
#include "sema/CodeContext.h"
#include "sema/Operand.h"
#include "sema/TemplateShape.h"
#include "llvm/ADT/APSInt.h"
#include "llvm/ADT/DenseSet.h"
#include "llvm/ADT/MapVector.h"
#include "llvm/ADT/STLFunctionalExtras.h"
#include "llvm/ADT/SetVector.h"
#include "llvm/ADT/SmallPtrSet.h"
#include "llvm/ADT/SmallVector.h"
#include "llvm/ADT/StringMap.h"
#include "llvm/ADT/StringSet.h"
#include "llvm/ADT/Twine.h"
#include "llvm/Support/SaveAndRestore.h"
#include <functional>
#include <optional>
#include <vector>

namespace kern {

class ASTContext;
class DiagnosticEngine;

/// Semantic analysis: everything the grammar cannot check.
///
/// Whether the type of E can depend on what it is used for.
bool dependsOnHint(const Expr *E);
/// Whether a type written in template T names one of T's parameters.
bool namesParamOf(const TypeRepr *R, const TemplateDecl *T);
/// "area(const Rect&)" or "get() const", for listing candidates.
std::string describeFunction(const FunctionDecl *F);
/// Whether a cast, "T(x)" or static_cast, turns a From into a To when
/// nothing does it unasked.
bool isCastable(QualType From, QualType To);
bool isSimilar(QualType A, QualType B);
bool castsAwayConst(QualType From, QualType To);
class TypedChecker;

/// Sema reads the syntax tree and gives each piece of code that is run a typed
/// tree (hir/Hir.h). In that every name is the declaration it means, every
/// expression has a type, and what C++ does without being asked, conversions,
/// copies, temporaries, is written out. Every violation of the language rules
/// is reported on the way. If there is none, code can be made from the typed
/// trees without a single decision about the language.
///
/// The syntax tree is not changed: what is found out about a declaration is
/// kept with it, and what is only of use while a piece of code is checked in
/// its CodeRecord.
///
/// The work is split like this:
///   Sema.cpp           declarations and statements
///   SemaRequests.cpp   what a declaration means, when something asks
///   SemaTemplate.cpp   templates and constraints
///   SemaExpr.cpp       names, conversions and access: the rules themselves
///   TypedChecker.h     expressions, translated by those rules
///   TypedUses.cpp      what running an expression takes
///   SemaLambda.cpp     lambdas
///   SemaLocalClass.cpp classes declared in functions
///   SemaImmediate.cpp  consteval functions
///   ConstantEval.cpp   values worked out while compiling
///   Literals.cpp       what a literal says
class Sema : public ClassMaker, private CodeContext {
  friend class TypedChecker;

public:
  Sema(ASTContext &Ctx, DiagnosticEngine &Diags);
  ~Sema();

  /// Checks one module: all of its files together, since nothing at
  /// namespace scope depends on declaration order or on which file a
  /// declaration is in (spec §2.2). The modules it imports must have been
  /// checked already. Afterwards M lists what it declares, for the modules
  /// that import it.
  /// With InterfaceOnly the function bodies are left alone: the module is
  /// only needed for what other modules can see of it.
  void checkModule(ModuleDecl &M, bool InterfaceOnly = false);
  /// Decides which functions of the module no other module can call
  /// (FunctionDecl::isInternal, spec §2.7).
  void computeLinkage(ModuleDecl &M);
  /// Keeps the functions the constants of the module point to callable
  /// from other modules, which copy the constants.
  void keepFunctionsOfConstants(ModuleDecl &M);
  /// The same for the functions of the module that these values point to.
  void keepFunctionsIn(const ModuleDecl &M,
                       llvm::ArrayRef<const ConstValue *> Values);

  /// Where the names the code depends on are written down (spec §2.4).
  /// Null if nobody wants to know.
  Dependencies *Deps = nullptr;
  /// Writes down that the code being checked looked Name up at the
  /// namespace scope of M. Name must outlive the compilation.
  void noteName(const ModuleDecl *M, llvm::StringRef Name) const {
    if (CurUses)
      CurUses->addName(M, Name);
  }

  /// Called with each function whose body has been checked, right after,
  /// as long as the program has had no errors. Code is what the body does;
  /// it is only good during the call.
  std::function<void(const FunctionDecl *F, const hir::Body &Code)>
      OnBodyChecked;

  //===--- Running code while compiling (spec §10) ------------------------===//

  /// What computing the value of an expression without running it came to.
  struct Evaluation {
    /// Empty if it cannot be computed here.
    std::optional<llvm::APSInt> Value;
    /// Then the innermost part that is to blame.
    const hir::Expr *NotConstant = nullptr;
    /// Set if that is a constant at namespace scope that has no value,
    /// either because its value is what is being worked out (it depends on
    /// itself) or because working it out failed, which was reported where
    /// it is declared. Running the expression would not find one either.
    const hir::Global *Unknown = nullptr;
  };
  /// What running a constant expression came to.
  struct ConstantRun {
    /// The value, if there is one.
    const ConstValue *Value = nullptr;
    /// Or: something the expression names has no value while compiling.
    const hir::Expr *NotConstant = nullptr;
    /// Or: running it went wrong. What, to complete "computing it ...",
    /// where, and the calls it was in.
    std::string Message;
    llvm::SMLoc Loc;
    std::vector<std::pair<llvm::SMLoc, std::string>> Notes;
    /// It went wrong destroying the value: "destroying it ...".
    bool Destroying = false;
    /// Or: it needs something that has an error, which has been reported.
    /// There is no message: it is not said again.
    bool OfErrors = false;
  };
  /// Runs E, part of Code, inside function Context (null outside every
  /// function), to a value of type T. Set by the driver, which has the KIR
  /// and the interpreter. Without it only what ConstantEval.cpp computes on
  /// its own is a constant. Destroy: T is a class that needs destruction,
  /// and the value is of a constant, which is destroyed while compiling.
  /// Result: the variable at namespace scope or of a class whose value this
  /// is, or null (kir::InterpHost::getResultVariable).
  std::function<ConstantRun(const hir::Expr *E, QualType T,
                            const hir::Body &Code, const FunctionDecl *Context,
                            const VarDecl *Result, bool Destroy)>
      RunConstant;
  /// For RunConstant: the use of default code being computed (useDefault),
  /// whose place std::source_location reports. Invalid outside one.
  llvm::SMLoc useSiteLoc() const { return CurrentSite.Loc; }
  const FunctionDecl *useSiteFunction() const { return CurrentSite.Function; }
  const RecordDecl *useSiteImplicit() const {
    return CurrentSite.ImplicitConstructorOf;
  }
  /// For RunConstant: makes sure the body of F is checked, and so turned
  /// into KIR (OnBodyChecked) if the program has no errors. Returns the
  /// declaration with the body, or null if there is none.
  const FunctionDecl *prepareBody(const FunctionDecl *F);
  /// Whether F's body was checked and can be run: checking it found no
  /// error, and nothing it uses is left broken by errors elsewhere. Only
  /// such bodies become KIR, so a constant that runs nothing else can be
  /// computed in a program with errors, as in C++.
  bool isBodySound(const FunctionDecl *F) const {
    return BodiesChecked.count(F) && !UnsoundBodies.count(F);
  }
  /// For RunConstant: F has been run. The code being checked has a value
  /// that comes out of F's body, so it depends on it as on a name it
  /// looked up (spec §2.4).
  void noteRun(const FunctionDecl *F);
  /// For RunConstant: the value of a local constexpr variable of the code
  /// being checked, and its type. Null if it has none.
  const ConstValue *getLocalConstant(const VarDecl *V, QualType &T) const;

private:
  struct RunOptions {
    /// It is the first value of a constinit variable. That of a constant is
    /// also destroyed while compiling (ConstantRun::Destroying).
    bool Constinit = false;
    /// It is the value of an immediate invocation, whose caller says itself
    /// when it is the address of an immediate function.
    bool Immediate = false;
    /// Reports nothing.
    bool Quiet = false;
    /// It is the value of this variable, at namespace scope or of a class.
    const VarDecl *Result = nullptr;
  };
  /// Runs E, of the code being checked, for a value of type T with
  /// RunConstant. If there is none, reports why, as the value of What.
  const ConstValue *runConstant(const hir::Expr *E, QualType T,
                                const llvm::Twine &What, RunOptions Options);
  const ConstValue *runConstant(const hir::Expr *E, QualType T,
                                const llvm::Twine &What) {
    return runConstant(E, T, What, RunOptions());
  }
  /// The code being checked cannot be run (hir::Body::Broken).
  void markBroken();
  /// Checked bodies that cannot be run (isBodySound).
  llvm::DenseSet<const FunctionDecl *> UnsoundBodies;
  /// Whether an object of type T can be laid out: no class in it, by value
  /// or behind a pointer, was left invalid by an error.
  bool isSoundType(QualType T) const;
  /// Whether an object of type T can be made without a constructor: no
  /// default value it takes has an error. A constructor is code of its own.
  bool hasSoundDefaults(QualType T) const;
  /// The same for the members of R, which a constructor of it makes.
  bool hasSoundMembers(const RecordDecl *R) const;
  /// Whether E can be run, as far as what it is made of tells: the code of
  /// the functions it calls has an answer of its own (isBodySound).
  bool isSound(hir::Expr *E) const;
  /// The local constexpr variables whose values are known, innermost
  /// last, with their types. A function made from a template has its own
  /// values for the same variables; they come after those of a function
  /// that is being checked around it, and go with it.
  std::vector<std::tuple<const VarDecl *, const ConstValue *, QualType>>
      LocalConstants;
  /// Checks the body of F, which belongs to module Home and file File,
  /// in the middle of checking something else. Only for its return type:
  /// no code is made.
  void checkBodyElsewhere(FunctionDecl *F, ModuleDecl *Home,
                          TranslationUnit *File, bool OnlyType);

  //===--- The code being checked (CodeContext.h) ------------------------===//

  /// Replaces the context by an empty one while code written elsewhere is
  /// checked: the caller sets what the new code has, and takes over what
  /// it shares with the code that asked from outer().
  class ContextSwitch {
  public:
    explicit ContextSwitch(Sema &S)
        : S(S), Outer(std::exchange(context(S), CodeContext())) {}
    ~ContextSwitch() { context(S) = std::move(Outer); }
    ContextSwitch(const ContextSwitch &) = delete;
    ContextSwitch &operator=(const ContextSwitch &) = delete;

    const CodeContext &outer() const { return Outer; }
    /// The new code is part of what was asked.
    void keepQuestion() {
      static_cast<QuestionContext &>(context(S)) = Outer;
    }

  private:
    static CodeContext &context(Sema &S) { return S; }
    Sema &S;
    CodeContext Outer;
  };
  /// Only the piece of code is another one: it is in the same place and
  /// checked on the same terms.
  class PieceSwitch {
  public:
    explicit PieceSwitch(Sema &S)
        : S(S), Outer(std::exchange(context(S), PieceContext())) {}
    ~PieceSwitch() { context(S) = std::move(Outer); }
    PieceSwitch(const PieceSwitch &) = delete;
    PieceSwitch &operator=(const PieceSwitch &) = delete;

  private:
    static PieceContext &context(Sema &S) { return S; }
    Sema &S;
    PieceContext Outer;
  };

  //===--- What is under way ----------------------------------------------===//
  //
  // Not part of the context, and never put aside with it: these ask whether
  // something leads back to itself, or on without an end, through whatever
  // code lies in between.

  static constexpr unsigned MaxInstantiationDepth = 512;
  /// How many constraints are being checked, each because of the one before.
  unsigned ConstraintDepth = 0;
  /// How many alias templates are being written out inside one another.
  unsigned AliasDepth = 0;
  /// The constraints among those that belong to a declaration.
  struct OpenConstraint {
    const Decl *D;
    llvm::ArrayRef<TemplateArg> Args;
  };
  llvm::SmallVector<OpenConstraint, 4> OpenConstraints;
  /// One of them was asked about again, until the outermost is done.
  bool ConstraintLedToItself = false;
  /// Whether the constraint that failed last asked for a concept of one
  /// type alone, "range<R>".
  bool RefusedAlone = false;
  /// The classes whose special members are being worked out, up to where
  /// the requires clauses on them have been checked, and the one among them
  /// that was asked about in the middle of that. Such a question has no
  /// answer yet, and the class whose clause led to it reports it.
  llvm::SmallPtrSet<const RecordDecl *, 4> Settling;
  const RecordDecl *AskedWhileSettling = nullptr;

  //===--- Scopes ---------------------------------------------------------===//

  /// Adds D to the innermost scope, or reports a redefinition.
  void declare(Decl *D);
  /// In the body of a loop or a branch: whether Name is a variable of the
  /// statement itself, which the body cannot declare again. Reports it.
  bool rejectStatementName(llvm::StringRef Name, llvm::SMLoc Loc);
  /// Checks the body of a loop or a branch of an if. A name declared
  /// there, or in the block that is the body, cannot be one of the
  /// statement's own variables, as in C++ ([basic.scope.block]/2):
  /// "for (int32_t i = 0; ...) { int32_t i = 5; }" is an error. Without
  /// a Statement, the outermost scope of its variables (Scope::Statement),
  /// the body hides names like any block (while, do).
  hir::Block *checkSubstatement(Stmt *S, const Scope *Statement);
  /// A range-based for is checked as a "for" in the scope of its hidden
  /// variables, Range. The body then starts with the loop variable.
  hir::Stmt *checkFor(ForStmt *F, const Scope *Range = nullptr);
  /// The std::initializer_list that the hidden variable of
  /// "for (T x : {a, b})" refers to: the elements have one type, as when C++
  /// deduces "auto"; literals take the type of the others, or that of the
  /// loop variable. Null after an error.
  QualType rangeListType(InitListExpr *List, const VarDecl *LoopVar);
  /// Finds what a plain name refers to. Inside a member function the
  /// search goes: local scopes, then the members of the class, then
  /// namespace scope. So a local variable hides a member, and a member
  /// hides a global, as in C++. With TypesOnly, variables, functions and
  /// data members are passed over, as for a name before "::"
  /// ([basic.lookup.qual.general]/1).
  Decl *lookup(llvm::StringRef Name, bool TypesOnly = false) const;
  /// Reports Name used in the initializer of the variable it names. In C++
  /// the name is in scope there ([basic.scope.pdecl]/1): "int x = x;"
  /// reads the new x, which has no value yet, even when an outer x
  /// exists. Kern declares a variable after its initializer, so the same
  /// text would quietly read the outer one.
  bool isOwnInitializerUse(llvm::StringRef Name, llvm::SMRange Range);
  /// Reports a type name in a member declaration that finds a member type
  /// declared further down while a type of that name exists outside the
  /// class. C++ finds the outer one there, so the name would mean two
  /// things in one class ([class.member.lookup]/6, ill-formed, no
  /// diagnostic required); Kern finds members in any order.
  bool changesMeaning(llvm::StringRef Name, const Decl *Found,
                      llvm::SMRange Range);
  /// The class whose member function is being checked, or null.
  const RecordDecl *currentClass() const {
    if (CurFunction)
      return CurFunction->getParent();
    return DefaultInitClass ? DefaultInitClass : UnevaluatedClass;
  }

  /// Calls Fn for every top-level declaration of the module, file by
  /// file, with CurFile set: which modules a name may come from depends
  /// on the imports of the file it is written in.
  void forEachDecl(llvm::function_ref<void(Decl *)> Fn);
  /// Finds the module a qualified name such as "net::http::get" refers
  /// to: one the current file imports, or the current module itself.
  /// Returns false if there is none; the error has been reported.
  bool findModule(llvm::StringRef Namespace, llvm::SMRange Range,
                  const ModuleDecl *&Result);
  /// Whether a qualifier names the module being checked: its namespace,
  /// or "::" in the root module.
  bool isOwnQualifier(llvm::StringRef Qualifier) const;
  /// Whether the code being checked can use D, what Name is in Mod: it is
  /// this module, or Mod exports the name. Reports it if not.
  bool checkExported(const ModuleDecl *Mod, const Decl *D, llvm::StringRef Name,
                     llvm::SMRange Range);
  /// The functions a name stands for, and the function templates.
  struct FunctionSet {
    llvm::SmallVector<FunctionDecl *, 4> Functions;
    llvm::SmallVector<TemplateDecl *, 2> Templates;
    /// One that is not exported, or the using-declaration that is not.
    const Decl *Hidden = nullptr;
    bool empty() const { return Functions.empty() && Templates.empty(); }
  };
  /// Those Name is in Mod, declared there or brought in by a
  /// using-declaration: all, or what other modules can use.
  void findFunctions(const ModuleDecl *Mod, llvm::StringRef Name, bool All,
                     FunctionSet &Out);
  /// Those Name is when written on its own in the code being checked: the
  /// ones of the innermost using-declarations inside the function, else
  /// those of the module and of each "using namespace".
  void findFunctionsHere(llvm::StringRef Name, FunctionSet &Out);
  /// The modules of the "using namespace" the code is in the scope of.
  llvm::SmallVector<const ModuleDecl *, 2> usedNamespaces() const;
  /// Whether Name, written on its own, is one thing: false, reported, if
  /// this module and a "using namespace", or two of those, have different
  /// ones. D is what lookup() has found.
  bool isUsedNameUnambiguous(const Decl *D, llvm::StringRef Name,
                             llvm::SMRange Range);
  /// Finds what a using-declaration names; false after an error.
  bool resolveUsing(UsingDecl *U);
  void declareUsing(UsingDecl *U);
  /// The functions of this module against those that using-declarations
  /// brought in: two with the same parameters could not be told apart.
  void checkUsedOverloads(const ModuleDecl &M);
  /// The functions named Name that the current file can use from Mod.
  /// Returns false after reporting that there are none.
  bool lookupModuleFunctions(const ModuleDecl *Mod, llvm::StringRef Name,
                             llvm::SMRange Range,
                             llvm::SmallVectorImpl<FunctionDecl *> &Out);

  //===--- Declarations and statements (Sema.cpp) -------------------------===//

  /// Turns a written type into a semantic one. Returns null after reporting
  /// an error. 'auto' is only accepted where AllowAuto says so, and comes
  /// back as the Auto builtin for the caller to replace.
  /// A function type, "R(Args...)", only where AllowFunction says so: as
  /// the target of an alias, as a template argument, behind a pointer
  /// (spec §3.1). No object has a function type.
  QualType resolveType(const TypeRepr *T, bool AllowAuto = false,
                       bool AllowFunction = false);
  /// OfFunction, if given, is set if the operand names a function: the type
  /// is the pointer that is its value, and some ask about the function.
  QualType resolveDecltype(const DecltypeTypeRepr *T,
                           bool *OfFunction = nullptr);
  /// What decltype gives for O.
  QualType decltypeOf(const Operand &O);
  /// The type of variable V as a name in the code being checked: a
  /// global's own, a local's from the body, and in a lambda, that of a
  /// static local variable of an enclosing function.
  QualType varType(const VarDecl *V);
  /// The default argument of parameter P of F, checked once, where F is
  /// declared: its names are looked up there, and it is converted to
  /// the parameter's type. A function made from a template has its own,
  /// checked when a call first leaves the argument out, as in C++. Loc is
  /// that call. False if it is not valid, which has been reported.
  bool checkDefaultArg(const FunctionDecl *F, ParamDecl *P, llvm::SMLoc Loc);
  void workOutDefaultArg(const FunctionDecl *F, ParamDecl *P);
  /// Runs Check as the default argument of P, into Record.
  void asDefaultArg(const FunctionDecl *F, const ParamDecl *P,
                    CodeRecord &Record, llvm::function_ref<void()> Check);
  /// Whether D is something the default argument being checked can only
  /// name where nothing is evaluated: a parameter in front of it, or a
  /// member that each object has. Reports it.
  bool rejectDefaultArgName(const Decl *D, llvm::StringRef Name,
                            llvm::SMRange Range);
  /// Runs Check in the scope of the default arguments of F: what they
  /// look up, and no function around them.
  void inDefaultArgScope(const FunctionDecl *F, llvm::function_ref<void()> Check);
  /// The default arguments a call of F with NumArgs arguments uses.
  bool checkDefaultArgs(const FunctionDecl *F, size_t NumArgs, llvm::SMLoc Loc);
  /// Such a call at Loc is in the program (useDefault).
  void useDefaultArgs(const FunctionDecl *F, size_t NumArgs, llvm::SMLoc Loc);
  /// Layer 4: the default arguments of the functions of the module,
  /// whether or not a call uses them.
  void checkModuleDefaultArgs();
  /// No import may bring a module with the name of a type that the file
  /// sees: 'a::b::f' would mean two things.
  void checkImportedNames(ModuleDecl &M);
  /// '= delete' on a later declaration, or a body for a deleted function.
  void checkRedeclaredDeleted(FunctionDecl *F, const FunctionDecl *First);
  void checkRedeclaredConstexpr(const FunctionDecl *F,
                                const FunctionDecl *First);
  /// A default argument written on a declaration other than the first.
  void checkRedeclaredAttributes(FunctionDecl *F, const FunctionDecl *First);
  void rejectLaterDefaults(const FunctionDecl *F);
  /// "static T x = e;" in a function, once its type is known: whether the
  /// compiler can work out its first value, which constinit requires.
  void checkStaticLocal(VarDecl *V, const hir::Expr *Init);
  /// What reference V, constexpr or constinit, is bound to by Init, worked out
  /// while compiling: the address of an object (V's value), or for one
  /// bound to a temporary (VarInfo::StaticObject) that one's value. Null
  /// after reporting why there is none.
  /// Lasting: V lives as long as the program, and so does a temporary
  /// bound to it.
  const ConstValue *referenceValue(VarDecl *V, hir::Expr *Init,
                                   const llvm::Twine &What, bool Lasting);
  /// The steps of ConstValue::Path from an object of class R to the part
  /// Fields lead to, member by member (VarInfo::BoundPath).
  llvm::ArrayRef<uint32_t>
  pathOfFields(const RecordDecl *R, llvm::ArrayRef<const FieldDecl *> Fields);
  QualType resolveTypeOnly(const TypeRepr *T, bool AllowAuto);
  /// The type N stands for, whose name is the class or alias template
  /// Template: the class made for its arguments, or what the alias says.
  QualType resolveTemplateType(const NamedTypeRepr *N,
                               const TemplateDecl *Template);
  QualType resolveFunctionType(const FunctionTypeRepr *T);
  /// An error in a type that cannot be made, such as a pointer to a
  /// reference. In a class made from a template it is given once: every
  /// member with a "T*" would say the same about the T that was chosen.
  void errorInType(const TypeRepr *T, const llvm::Twine &Msg);
  llvm::DenseSet<const RecordDecl *> TypeErrorsIn;
  /// Whether a call cannot tell "f(this S& self)" from the member function
  /// Other, which has no explicit object parameter.
  static bool clashesWithObjectParam(const FunctionDecl *Explicit,
                                     const FunctionDecl *Other);

  /// Resolves the member types of a class and checks them.
  /// Finds the template and the arguments of a specialization and puts
  /// it in place of the instantiation (spec §8.3).
  void declareSpecialization(RecordDecl *R);
  /// A union template is specialized with a union, and only it
  /// ([dcl.type.elab]/7).
  void checkSameTag(const RecordDecl *R, const TemplateDecl *T);
  /// "template<typename R, typename... Args> class function<R(Args...)>"
  /// (spec §8.3): checks it and enters it with its primary template.
  /// Whether T can be specialized by its name in Mod: not on its own if a
  /// using-declaration brought it in, as in C++. Reports it.
  bool checkSpecializedName(const ModuleDecl *Mod, const TemplateDecl *T,
                            llvm::SMRange Range);
  /// The class or variable template that Spec specializes: one of module
  /// Qualifier, or one declared inside Class. Null after an error.
  const TemplateDecl *findSpecialized(const Decl *Spec,
                                      llvm::StringRef Qualifier,
                                      const RecordDecl *Class);
  void declarePartialSpecialization(TemplateDecl *T);
  /// Whether a partial specialization is for these arguments of its
  /// primary template, and if so what its own parameters stand for.
  bool matchPartialSpecialization(const TemplateDecl *T,
                                  llvm::ArrayRef<TemplateArg> Args,
                                  llvm::SmallVectorImpl<TemplateArg> &Own);
  /// The partial specialization a class made from T for Args is made
  /// from: null if none is for them, the most specialized one if several
  /// are. False after an error: two of them fit equally well.
  bool choosePartialSpecialization(const TemplateDecl *T,
                                   llvm::ArrayRef<TemplateArg> Args,
                                   llvm::SMLoc Loc,
                                   const TemplateDecl *&Chosen,
                                   llvm::SmallVectorImpl<TemplateArg> &Own);
  void checkRecordFields(RecordDecl *R);
  /// Each name of a class is one member; only functions share theirs,
  /// with each other. This looks at the members that are not functions.
  void checkMemberNames(const RecordDecl *R);
  /// D, a member function or a template of some, against those. False,
  /// reported, if its name is taken.
  bool checkFunctionMemberName(const RecordDecl *R, const Decl *D);
  void checkNotNamedAsClass(const RecordDecl *R, const Decl *D);
  /// Reports a class that contains itself by value, directly or through
  /// other classes: such an object would be infinitely large.
  void checkRecordCycles(RecordDecl *R);
  /// The members it reported.
  std::vector<FieldDecl *> CircularFields;
  /// Why a function written "= default" in a class template is deleted in
  /// a class made from it: what stops the compiler from writing it.
  llvm::DenseMap<const FunctionDecl *, std::string> WhyDeleted;
  /// Takes the type away from them, which breaks the circle for everything
  /// that walks the members of a class.
  void breakRecordCycles();
  void checkDefaultMemberInits(RecordDecl *R);
  void checkDefaultMemberInitsImpl(RecordDecl *R);
  void checkDefaultMemberInit(RecordDecl *R, FieldDecl *F);
  /// Something uses the default value of F, a member of R, which is made
  /// from a template: it is checked now, if it has not been.
  void needDefault(const RecordDecl *R, FieldDecl *F, llvm::SMLoc Loc);
  void checkStaticAssert(StaticAssertStmt *A);
  /// Checks expressions that nothing gives a type to ("{...}" lists are
  /// looked into), for the errors in them: the initializer of a
  /// declaration the parser kept despite an error.
  void checkStandalone(llvm::ArrayRef<Expr *> Exprs);
  /// The first member that has no value when an object is created without
  /// an initializer ("T x;"), or null if every member has one.
  const FieldDecl *findUninitializedField(const RecordDecl *R) const;
  /// The first const member, looking into members of class type too. A
  /// class with one cannot be assigned to.
  /// "r{x}" in a constructor's list, with r a reference member: what it is
  /// bound to, or null after an error.
  hir::Expr *checkReferenceMemberInit(const FieldDecl *Field,
                                      const MemberInit &MI,
                                      llvm::ArrayRef<Expr *> Args);
  /// Reports reference member Field bound by its class to a temporary.
  bool checkBoundMember(const FieldDecl *Field, const hir::Expr *Init);
  /// "T{}" of a class without constructors would leave a reference unbound:
  /// the member, of R or of a member of it. Null if there is none.
  const FieldDecl *findUnboundReference(const RecordDecl *R) const;
  const FieldDecl *findConstField(const RecordDecl *R) const;

  /// Resolves the return and parameter types of F. On failure the return
  /// type stays null, which marks the function as unusable.
  bool resolveSignature(FunctionDecl *F);
  static bool haveSameSignature(const FunctionDecl *A, const FunctionDecl *B);
  /// Whether A and B take the same parameters (and, for member functions,
  /// agree on 'const'). Two such functions with the same name cannot be
  /// told apart by a call, so they are either the same function declared
  /// twice or an error.
  static bool haveSameParams(const FunctionDecl *A, const FunctionDecl *B);
  /// Whether A and B have one name. That of a conversion operator is the
  /// type it converts to, however it is written ([class.conv.fct]).
  static bool haveSameName(const FunctionDecl *A, const FunctionDecl *B);
  /// The conversion operators an object of class R has: those of R, and of
  /// its bases as far as no class nearer the object has one to the same
  /// type ([class.conv.fct]).
  static void collectConversions(
      const RecordDecl *R, llvm::SmallVectorImpl<FunctionDecl *> &Out,
      llvm::SmallVectorImpl<TemplateDecl *> *Templates = nullptr);
  /// Every member function of R with the given name.
  static void collectMethods(const RecordDecl *R, llvm::StringRef Name,
                             llvm::SmallVectorImpl<FunctionDecl *> &Out);
  /// The member functions and member function templates called Name that
  /// C declares, C being the class lookup stops at (memberScope): its own,
  /// and those its using-declarations bring from bases, less the ones its
  /// own hide (same parameters, const and ref-qualifier). Either list
  /// may be null.
  static void memberOverloads(const RecordDecl *C, llvm::StringRef Name,
                              llvm::SmallVectorImpl<FunctionDecl *> *Methods,
                              llvm::SmallVectorImpl<TemplateDecl *> *Templates);
  /// One of what memberOverloads finds, or null: what a name in a member
  /// function stands for until a call collects them all.
  static Decl *firstMemberFunction(const RecordDecl *C, llvm::StringRef Name);
  /// Whether memberOverloads finds anything.
  static bool hasMemberFunction(const RecordDecl *C, llvm::StringRef Name);
  /// The name in std of the class, or of the template it is an instance
  /// of; empty for a class of another module.
  static llvm::StringRef nameInStd(const RecordDecl *R);
  /// What to write for a member of a class of std that C++'s has and
  /// Kern's does not, for the end of an error; empty mostly.
  static std::string insteadOfMember(const RecordDecl *R, llvm::StringRef Name);
  /// Whether M may declare and name a member with a number of elements
  /// (FieldDecl::isArray): the modules of std::array and std::simd.
  static bool maySeeElements(const ModuleDecl *M) {
    return M && (M->getNamespace() == "std" || M->getNamespace() == "std::simd");
  }
  /// For F, chosen for a call that names it in Naming: the class and the
  /// access its name has there. A using-declaration on the way gives its
  /// own (spec §5.7); otherwise F's class and F's access.
  struct MemberAccess {
    const RecordDecl *Class;
    AccessSpecifier Access;
    const UsingMember *Via = nullptr;
  };
  static MemberAccess accessViaUsing(const RecordDecl *Naming,
                                     const FunctionDecl *F,
                                     const RecordDecl *Declaring);
  /// Checks the using-declarations of R and finds their bases.
  void resolveUsings(RecordDecl *R);
  /// Whether U is the only one of R that names what it names in base B.
  bool checkUsingOnce(const RecordDecl *R, const UsingMember *U,
                      const RecordDecl *B);

  //===--- "using B::B;" --------------------------------------------------===//
  // Overload resolution looks at the constructors of the bases themselves
  // (RecordDecl::getUsableConstructors), with their parameters, their
  // default arguments, what they require and their access. Only for the one
  // that is chosen does the compiler write a constructor of the derived
  // class (constructorFor).

  /// Collects the constructors R has from its bases.
  void inheritConstructors(RecordDecl *R);
  /// The constructor of R that creates one the way F does: F itself, or for
  /// one of a base the function that hands the arguments to it.
  const FunctionDecl *constructorFor(const RecordDecl *R,
                                     const FunctionDecl *F);
  llvm::DenseMap<std::pair<const RecordDecl *, const FunctionDecl *>,
                 const FunctionDecl *>
      InheritedCtors;
  /// Whether F, a constructor R has from a base, can create an R.
  bool checkInherited(const RecordDecl *R, const FunctionDecl *F,
                      llvm::SMLoc Loc, llvm::SMRange Range);
  /// Whether inherited constructor F of R makes base X of R: it is handed
  /// on through X. F may be a constructor template, for all made from it.
  bool isMadeByInherited(const RecordDecl *R, const RecordDecl *X,
                         const Decl *F) const;
  /// The first member or other base that From, a constructor or constructor
  /// template that "using B::B;" brings into R, leaves without a value.
  const FieldDecl *findLeftByInherited(const RecordDecl *R,
                                       const Decl *From) const;
  /// Whether constructor F of a base of R takes a part of an R, so that with
  /// this one argument it is no candidate for creating an R: the object is
  /// copied, or it is only a base ([over.match.funcs.general]/8).
  static bool isLeftToBase(const FunctionDecl *F, const RecordDecl *R,
                           size_t NumArgs);
  /// Whether A is a constructor of a class derived from B's and takes the
  /// arguments the same way, which decides if nothing else does
  /// ([over.match.best.general]/2.7).
  static bool isNearerConstructor(const FunctionDecl *A, const FunctionDecl *B,
                                  size_t NumArgs);
  /// What the body of F, made by constructorFor, does.
  void checkInheritedBody(const FunctionDecl *F);
  /// Whether every function that U brings in from Declaring is accessible
  /// where U is written.
  bool checkUsingAccess(const RecordDecl *Declaring, const UsingMember *U);

  /// Instantiation can go 512 levels deep (MaxInstantiationDepth), and a
  /// level takes more of the stack than a thread has for that. When more
  /// than StackRoom bytes are in use since StackStart, the next level
  /// runs on a new stack of NewStackSize bytes, as Interp::call does.
  bool needsNewStack() const;
  void onNewStack(llvm::function_ref<void()> Fn);
  uintptr_t StackStart;
  size_t StackRoom = size_t(1) << 20;
  static constexpr unsigned NewStackSize = 8u << 20;
  /// Resolves the signature and enters the function into namespace scope,
  /// so that bodies can call functions declared later in the file
  /// (spec §2: declaration order does not matter).
  void declareFunction(FunctionDecl *F);
  bool checkMainSignature(FunctionDecl *F);
  /// The same for a function declared inside class R.
  void declareMethod(RecordDecl *R, FunctionDecl *M);
  void declareConstructor(RecordDecl *R, FunctionDecl *C);
  /// The type of a member, packs taken care of, and the checks on it.
  QualType resolveFieldType(FieldDecl *F);
  void setFieldType(RecordDecl *R, FieldDecl *F, QualType Ty);
  /// Declares the copy and move operations the compiler provides for a
  /// class that declares no special member of its own (spec §5.4), and
  /// checks the ones written "= default".
  void declareSpecialMembers(RecordDecl *R);
  void workOutSpecialMembers(RecordDecl *R);
  /// Reports a class with a union that only its own destructor can destroy,
  /// and that has none.
  void requireDestructor(const RecordDecl *R);
  /// The part of it for a union.
  void declareUnionSpecialMembers(RecordDecl *R);
  FunctionDecl *createImplicitMember(RecordDecl *R,
                                     FunctionDecl::FunctionKind Kind,
                                     llvm::StringRef Name, QualType ParamTy,
                                     QualType ReturnTy);
  /// Checks a function named "operator@": the operator's number of
  /// operands, and the rules of the individual operators (spec §5.6). R is
  /// the class for a member function and null otherwise. Also records the
  /// copy and move assignment operators of R. Returns false, and marks F
  /// as unusable, after reporting an error.
  /// IsPattern: F is what a template describes. Its types are not known,
  /// so only what does not depend on them is checked; the rest is when a
  /// function is made from it.
  bool checkOperatorDecl(FunctionDecl *F, RecordDecl *R,
                         bool IsPattern = false);
  /// An operator function that is a template: checks what can be without
  /// the template arguments, and that it is written in the module of a
  /// class named in its parameters (spec §5.6).
  void checkOperatorTemplate(TemplateDecl *T);
  /// Checks the member initializer list of a constructor, and that every
  /// member ends up with a value.
  void checkMemberInits(FunctionDecl *Ctor);
  /// "T x;" or "T{}" for a class with virtual bases that has no
  /// constructor: why the compiler wrote none.
  void reportNoDefaultConstructor(const RecordDecl *R, llvm::SMLoc Loc,
                                  llvm::SMRange Range = {});
  /// The base member through which R has V as a virtual base, if it does.
  const FieldDecl *findVirtualBaseField(const RecordDecl *R,
                                        const RecordDecl *V);
  /// "T() : T{0} {}": the constructor the object is handed to.
  void checkDelegation(FunctionDecl *Ctor);
  /// E is the first value of member or base Made of R, or with none what a
  /// delegating constructor hands the object to. A member read in it that
  /// the object does not have yet is an error, as is reading any variable
  /// without a value (spec §5.2); clang's -Wuninitialized warns of it.
  void checkEarlyReads(hir::Expr *E, const RecordDecl *R,
                       const FieldDecl *Made);
  /// Whether "T x;" works for class R: through its default constructor if
  /// it has constructors, otherwise if every member has a default.
  bool isDefaultConstructible(const RecordDecl *R) const;
  /// The constructor that creates an object of R without arguments: the
  /// one declared, or else what a constructor template makes for none.
  /// Null if there is neither.
  const FunctionDecl *findDefaultConstructor(const RecordDecl *R);
  /// Why R, a class with constructors, has none for no arguments: "has no
  /// default constructor", or that two fit equally well.
  static std::string lacksDefault(const RecordDecl *R);
  llvm::DenseSet<const RecordDecl *> LookedForDefault;
  /// "T C::f() { }": matches the definition to the declaration inside C.
  void checkOutOfClassDefinition(FunctionDecl *F);
  /// Second pass.
  void checkFunctionBody(FunctionDecl *F);
  /// The same for a constructor the compiler writes for a class with
  /// virtual bases, which is a function of its own (spec §5.7).
  void checkSynthesizedBody(FunctionDecl *F);

  //===--- Defaulted comparisons (SemaCompare.cpp) ------------------------===//

  /// Whether F, "operator==" or "operator<=>" that is "= default", is
  /// declared as one can be. Says what is wrong.
  bool checkDefaultedComparison(FunctionDecl *F);
  /// "operator==" gives a bool and "operator<=>" an ordering; whether T is
  /// that, if F is one of them.
  bool isComparisonResult(const FunctionDecl *F, QualType T) const;
  /// Finds out whether the members can be compared, and what F returns if it
  /// is declared 'auto'. F is deleted if they cannot. While the answer is
  /// being worked out it is taken to be yes: a tree whose nodes hold a vector
  /// of nodes can be compared if the other members can.
  void settleComparison(const FunctionDecl *F);
  void workOutComparison(FunctionDecl *F);
  /// The last one whose return type was asked for by its own members.
  const FunctionDecl *AskedWhileCompared = nullptr;
  /// The same, where its body is needed: reports it if that is a mistake.
  bool hasComparison(FunctionDecl *F);
  hir::Stmt *checkCompare(CompareStmt *S);
  /// For a function whose return type is worked out from its body (spec
  /// §6): checks the body now if that has not happened, so that a call at
  /// Loc knows what it gives. False, with an error, if the type cannot be
  /// known, as for a call from inside the body before its first return.
  bool requireReturnType(FunctionDecl *F, llvm::SMLoc Loc,
                         llvm::SMRange Range = {});
  /// The type "const auto*" stands for when it is matched against From, and
  /// in Auto what its "auto" does. Null if From has another shape: a type
  /// that is not a pointer for "auto*".
  QualType deducePlaceholder(QualType Pattern, QualType From, QualType &Auto);
  /// Whether Auto satisfies the concept in front of the placeholder in
  /// Written, "C auto x"; true without one. Reports it if not.
  bool checkPlaceholder(const TypeRepr *Written, QualType Auto,
                        llvm::SMLoc Loc, llvm::SMRange Range);
  /// What "return Value;" makes the return type of a function declared
  /// with Placeholder ("auto", "auto&", "const auto&"); null with an error
  /// if nothing.
  QualType deduceReturnType(QualType Placeholder, const Operand &Value);
  /// ListType: the std::initializer_list that the hidden variable of
  /// "for (T x : {a, b})" refers to.
  hir::Declare *checkLocalVar(VarDecl *V, QualType ListType = {});
  /// "T x = e;" as a statement.
  hir::Stmt *checkDecl(DeclStmt *S, QualType ListType = {});
  /// "auto [a, b] = e;", once the variable V that holds e or refers to it
  /// is checked: finds the member each name stands for.
  void checkBindings(VarDecl *V);
  /// The class template std::tuple_size, if the program specialized it
  /// for class R itself: C++ then takes an R apart by calling "get<I>".
  const TemplateDecl *findOwnTupleSize(const RecordDecl *R, llvm::SMLoc Loc);
  /// Whether D is a local variable or parameter whose object goes when
  /// the function being checked returns; not a reference or static.
  bool isInFrame(const Decl *D) const;

  hir::Stmt *checkStmt(Stmt *S);
  hir::Stmt *checkIf(IfStmt *S);
  hir::Stmt *checkRangeFor(RangeForStmt *S);
  hir::Stmt *checkReturn(ReturnStmt *S);

  //===--- The typed tree (SemaTyped.cpp) ---------------------------------===//

  /// The typed tree of the code being checked (hir/Hir.h). A statement gives
  /// back its part of it; null where it has an error.
  hir::Body &typedBody() { return Body->typed(); }
  /// Checks the full expression E: what it means, or null after an error
  /// (TypedChecker.h).
  enum class FullExprUse : uint8_t { Discarded, Condition, Value,
                                     Object, Returned };
  hir::Expr *buildTyped(Expr *E, FullExprUse Use, QualType T = {});
  /// Marks what running E takes as used, and puts the values of immediate
  /// invocations in place of them (TypedUses.cpp).
  void findUses(hir::Expr *&E);
  class UseFinder;
  /// An object of class T made without a value, at Loc.
  hir::Expr *typedDefault(QualType T, llvm::SMLoc Loc);
  /// The default argument or default member value D, written in the code
  /// being checked.
  hir::Expr *buildTypedDefault(const Decl *D, Expr *E, QualType T);
  /// The variable V, whose first value is Init.
  hir::Declare *typedVariable(const VarDecl *V, hir::Expr *Init);
  /// The names of a structured binding, for those that need a place.
  void nameTypedBindings(hir::Declare *D);
  /// What the static variable V has for storage, as far as it is known.
  void describeStatic(const VarDecl *V);
  /// An object of class R is made without a value by a consteval
  /// constructor in the code being checked: it is always V.
  void setDefaultObject(const RecordDecl *R, const ConstValue *V);
  template <typename T, typename... ArgTs> T *makeTyped(ArgTs &&...Args) {
    return typedBody().make<T>(std::forward<ArgTs>(Args)...);
  }
  /// The local variable O names, if it can be the result of a function that
  /// returns a T, or null.
  const VarDecl *returnedVariable(const Operand &O, QualType T);
  /// At the end of a body: decides which variables are the result, and has
  /// each "return v;" of another one move it.
  void settleReturns();
  /// The statements that do something, as one block.
  hir::Block *typedBlock(llvm::ArrayRef<hir::Stmt *> Stmts, llvm::SMLoc Loc,
                         llvm::SMLoc End = {});

  /// True if control can never run off the end of S.
  bool neverFallsThrough(const Stmt *S) const;

  //===--- Expressions (SemaExpr.cpp) -------------------------------------===//

  /// Where a value is being converted to a declared type. These four places
  /// are the only ones with implicit conversions (spec §4.2).
  enum class ConversionSite {
    Initialization,
    Assignment,
    Argument,
    Return,
    Enumerator, ///< the value of a name of an enum
  };

  /// What a literal says; none if something is wrong with it, which the
  /// lexer or this reports.
  std::optional<uint64_t> valueOf(const IntegerLiteral *L);
  std::optional<char> valueOf(const CharLiteral *C);
  std::optional<std::string> valueOf(const StringLiteral *S);
  bool checkFloatLiteral(const FloatLiteral *L);
  /// What a name in an expression means: one declaration, or functions,
  /// of which what the value is for says the one.
  struct Named {
    const Decl *D = nullptr;
    /// What it is where it is named: a member of a const object is const.
    QualType Ty;
    llvm::SmallVector<FunctionDecl *, 2> Functions;
    /// "f" or "f<int32_t>", with the arguments that are written.
    llvm::SmallVector<const TemplateDecl *, 1> Templates;
    llvm::ArrayRef<TypeRepr *> Written;
    /// "A::m" in a member function: A. A class can have m more than once,
    /// in several bases, and this is the one that A has.
    const RecordDecl *Through = nullptr;
    /// D is a concept: whether it holds.
    std::optional<bool> Holds;
    /// False if the declaration has no type, after an error in it.
    bool is(const Decl *Found, QualType T) {
      D = Found;
      Ty = T.getNonReferenceType();
      return !Ty.isNull();
    }
    /// A value the compiler knows, and no object.
    bool isConstant() const {
      return llvm::isa<ConstantDecl, EnumeratorDecl, ConceptDecl>(D);
    }
  };
  /// These return false after an error. "x", "std::x", "x_v<T>":
  bool resolveName(DeclRefExpr *E, Named &N);
  /// "Color::Red", "S::make":
  bool resolveName(EnumeratorExpr *E, Named &N);
  bool resolveStaticMember(EnumeratorExpr *E, const RecordDecl *R, Named &N);
  /// "o.x" where the class R of o or a base of it has x; Naming and Object
  /// are those of isAccessibleHere. Ty is that of the declaration.
  bool resolveMember(MemberExpr *E, const RecordDecl *R,
                     const RecordDecl *Naming, const RecordDecl *Object,
                     Named &N);
  /// The type of F for a pointer to it, which E asks for as Name. Null
  /// after an error.
  QualType pointedToType(FunctionDecl *F, const Expr *E, llvm::StringRef Name);
  /// "x_v<int32_t>", "std::x_v<T>": the variable of a variable template
  /// (RecordDecl::isVariableTemplate). IsOne: E names such a template;
  /// null then only after an error.
  VarDecl *findTemplateVariable(DeclRefExpr *E, bool &IsOne);
  /// The variable that E, a DeclRefExpr or an EnumeratorExpr, names with
  /// arguments for the variable template T. Null after an error.
  template <typename ExprT>
  VarDecl *templateVariable(const TemplateDecl *T, const ExprT *E);
  /// Whether D is a variable template, or the variable of one named
  /// inside its own initializer.
  static bool isVariableTemplate(const Decl *D);
  /// Puts the static member functions of R by that name into N, only those
  /// made from templates for "f<int32_t>". False if there are none.
  bool staticMethods(const RecordDecl *R, llvm::StringRef Name,
                     bool HasTemplateArgs, Named &N,
                     bool ExplicitObject = false);
  /// Whether the code being checked has 'this' pointing to an R: inside a
  /// member function of R that is not static, or a lambda in one that
  /// captured it.
  bool hasThisOf(const RecordDecl *R) const;
  /// "C::f" where C is a class with member functions named f.
  bool namesMemberFunction(EnumeratorExpr *E);
  /// The class C of "C::m"; null, and nothing reported, if C is none.
  const RecordDecl *quietClassOf(EnumeratorExpr *E);
  /// "C::m" where C is Self or a base of it, and m a member that each
  /// object has: in a member function of Self, one of *this.
  bool namesObjectMember(EnumeratorExpr *E, const RecordDecl *Self);
  /// The same in the body of the lambda In, which is not checked yet. C may
  /// name packs, "(Ts::m(), ...)": whether it is so for one of the elements.
  bool mayNameObjectMember(EnumeratorExpr *E, const LambdaExpr *In,
                           const RecordDecl *Self);
  /// Whether the function being checked, or the one the lambdas around
  /// the code are written in, is a static member function or a friend
  /// defined in its class: written in a class, without 'this'.
  bool inStaticMember() const;
  /// What inStaticMember is in, for messages: "a static member function"
  /// or "a friend function".
  llvm::StringRef noThisFunction() const;
  /// The function the code being checked is written in, through the
  /// lambdas around it.
  const FunctionDecl *outermostFunction() const {
    return outermostFunction(CurFunction);
  }
  static const FunctionDecl *outermostFunction(const FunctionDecl *F);

  /// Friends (spec §5.1). What "friend class X;" and "template<...>
  /// friend class X;" name, worked out before anything else in the
  /// class can use the access they give.
  void resolveFriendClasses(RecordDecl *R);
  /// The class template that "template<...> friend class A::B;" names, "A"
  /// being a module or a class. Null after reporting that there is none.
  const TemplateDecl *
  findFriendTemplate(const RecordDecl::FriendTemplateName &N);
  /// What "friend R f(...);" names: a function at namespace scope of R's
  /// module.
  void resolveFriendFunctions(RecordDecl *R);
  /// "friend R C::f(...);" in the class R: finds f in C and adds it to one
  /// of the lists.
  void
  resolveFriendMember(const RecordDecl *R,
                      const RecordDecl::FriendMember &Friend,
                      llvm::SmallVectorImpl<const FunctionDecl *> &Functions,
                      llvm::SmallVectorImpl<const TemplateDecl *> &Templates);
  /// "friend R f<Args>(...);" in the class R: the instance of one of the
  /// templates that F, the declaration, names. Name is for messages.
  void
  resolveFriendInstance(const RecordDecl *R, FunctionDecl *F,
                        llvm::ArrayRef<const TemplateDecl *> Templates,
                        const std::string &Name,
                        llvm::SmallVectorImpl<const FunctionDecl *> &Functions);
  /// Whether the code being checked is a friend of R.
  bool isFriendHere(const RecordDecl *R) const;
  /// The friend functions with that name defined in the classes of Args
  /// (C++'s "hidden friends"): those classes, the classes they are
  /// declared in, and the classes of their template arguments. Added to
  /// Out, each once. The friend function templates defined there go to
  /// Templates, if given: their instances are candidates when the
  /// arguments fit them. With TemplatesOnly ("f<0>(v)") the functions are
  /// left out.
  void collectHiddenFriends(
      llvm::StringRef Name, llvm::ArrayRef<Operand> Args,
      llvm::SmallVectorImpl<FunctionDecl *> &Out,
      llvm::SmallVectorImpl<TemplateDecl *> *Templates = nullptr,
      bool TemplatesOnly = false);
  /// After "use of undeclared name": a friend function of that name
  /// defined in a class of the module, which a call only finds through
  /// its arguments.
  void noteHiddenFriend(llvm::StringRef Name);
  /// The constinit variable E names, if it does: not a constant, which
  /// is said when a constant is asked for.
  static const VarDecl *constinitNamedBy(const hir::Expr *E);
  /// A friend function, once its signature is known.
  void declareFriend(RecordDecl *R, FunctionDecl *F);
  /// "R(Args...)" of a function.
  QualType functionTypeOf(const FunctionDecl *F);
  /// Whether the code E is in has 'this'; if not, says why.
  bool requireThis(const Expr *E);
  /// Whether E, of type T, names an object that can be changed; D is the
  /// variable or captured member if E is just its name.
  bool mayChange(const Expr *E, QualType T, bool IsLValue, const Decl *D,
                 llvm::SMLoc OpLoc, const char *Action);
  /// The operator Op of E does not take an L and an R.
  void reportOperands(const BinaryExpr *E, BinaryOp Op, QualType L,
                      QualType R);
  /// Whether the T that E computes from two known values can hold the
  /// result; if not, says so.
  bool checkLiteralArithmetic(const BinaryExpr *E, QualType T,
                              const llvm::APSInt &L, const llvm::APSInt &R);

  //===--- Lambdas (SemaLambda.cpp) ---------------------------------------===//

  /// Makes the closure type of the lambda and checks its body, unless it
  /// is generic: once, however often E is looked at. Null after an error.
  QualType checkLambda(LambdaExpr *E);
  /// The function that converts a lambda to a pointer to Call, its
  /// operator() (spec §6.1); without its return type.
  FunctionDecl *makeClosureConversion(FunctionDecl *Call, const ModuleDecl *M,
                                      llvm::SMLoc Loc, llvm::SMRange Range);
  /// Its code, once the body of operator() has been checked.
  void finishClosureConversion(FunctionDecl *F);
  /// The one of a generic lambda that gives a To: null if no instance of its
  /// operator() has that type.
  FunctionDecl *closureConversionTo(const RecordDecl *Closure, QualType To,
                                    llvm::SMLoc Loc);
  void useClosureConversion(FunctionDecl *F);
  /// The closure type whose operator() is being checked, or null.
  const ClosureInfo *currentClosure() const;
  /// The classes declared in functions that the code being checked is in,
  /// innermost first: it is code of a member of the first, say, and that is
  /// declared in a member function of the second.
  llvm::SmallVector<const LocalClassInfo *, 1> localClassesAround() const;
  /// What the lambda or the local classes the code is in know about static
  /// variable V of a function around them, or about a name bound to a member
  /// of one. Null if V is of the function being checked itself.
  const StaticLocalRef *findStaticAround(const VarDecl *V) const;
  const BindingInfo *findBindingAround(const VarDecl *V) const;
  /// The class of the object a member named on its own belongs to: the
  /// current class, or inside a lambda the class whose member function
  /// it is written in. Null if there is none.
  const RecordDecl *implicitObjectClass() const;
  /// The type of that object, const if it is const there; null inside a
  /// lambda that does not capture 'this'.
  QualType implicitObjectType() const;
  /// Whether the code being checked has the access of R's members: it is
  /// in a member function of R, or in a lambda inside one.
  bool isInsideClass(const RecordDecl *R) const;
  /// Inside a lambda: false, with an error that begins with What, if it
  /// does not capture 'this'.
  bool requireCapturedThis(llvm::SMLoc Loc, llvm::SMRange Range,
                           const llvm::Twine &What);
  /// The type of "member" named on its own: a member of the current
  /// class, a capture of the current lambda, or a member of the object a
  /// lambda captured. Null after an error.
  QualType implicitMemberType(const FieldDecl *F, llvm::SMLoc Loc,
                              llvm::SMRange Range);
  /// What a lambda being made would capture for Name: a local variable or
  /// parameter of the enclosing function, or a capture of an enclosing
  /// lambda, and the type of the object. False if Name is none of these.
  bool findCaptureSource(llvm::StringRef Name, const Decl *&Source,
                         QualType &Type);
  /// The same for what a name was found to be.
  bool captureSourceOf(Decl *D, const Decl *&Source, QualType &Type);
  /// A parameter pack a lambda being made can capture: one of the
  /// enclosing function's, or one an enclosing lambda captured. Null for
  /// a pack of types and for a member pack of the class ("Ts... elems;"),
  /// which is used through 'this'.
  const PackDecl *localPack(llvm::StringRef Name) const;
  /// Reports an error if the code being checked may not use a member with
  /// the given access. R declares the member; Naming and Object are those
  /// of isAccessibleHere, Object only counting for a member that each
  /// object has. In the signature of a function this is checked later,
  /// when it is known whose friend the function is (checkLaterAccess).
  /// Via: the using-declaration that gives Member this access in R, if
  /// that is how it is a member of R (accessViaUsing).
  /// Whether the code being checked may use a member of R declared with
  /// this access. For a protected one it matters which class it is named in
  /// (Naming: D in "D::m", the class of the object in "o.m"; null if it is
  /// R) and what it is used on (Object, null if it needs no object).
  bool isAccessibleHere(const RecordDecl *R, AccessSpecifier Access,
                        const RecordDecl *Naming,
                        const RecordDecl *Object) const;
  /// The same for the functions the compiler writes for the class that F
  /// is a member or base of, using a special member of F's class.
  bool isAccessibleFromOwner(const FieldDecl *F,
                             const FunctionDecl *Special) const;
  bool isAccessibleFromClass(const RecordDecl *R, bool IsBase,
                             const FunctionDecl *Special) const;
  /// The default constructor of the class of F, if the class F is in may
  /// not use it.
  const FunctionDecl *findBlockedDefault(const FieldDecl *F) const;
  /// The same for V, a virtual base of R at any depth: a whole R makes it.
  const FunctionDecl *findBlockedVirtualDefault(const RecordDecl *R,
                                                const RecordDecl *V) const;
  /// Whether making the members and bases of an R from "{}", as an
  /// initialization that leaves them out does, uses only constructors that
  /// may be used here.
  bool checkEmptyInit(const RecordDecl *R, const Expr *E);
  /// Whether M declares C, or the template C is made from, its friend.
  bool isFriendClassOf(const RecordDecl *C, const RecordDecl *M) const;
  bool checkMemberAccess(const RecordDecl *R, const Decl *Member,
                         AccessSpecifier Access, llvm::SMLoc UseLoc,
                         const RecordDecl *Naming = nullptr,
                         const RecordDecl *Object = nullptr,
                         const UsingMember *Via = nullptr);
  struct SignatureAccess {
    const FunctionDecl *Of;
    const RecordDecl *CurRecord;
    const RecordDecl *R;
    const Decl *Member;
    AccessSpecifier Access;
    llvm::SMLoc UseLoc;
    const RecordDecl *Naming;
    const RecordDecl *Object;
    const UsingMember *Via;
  };
  llvm::SmallVector<SignatureAccess, 0> LaterAccess;
  /// Whether the friend functions of the module's classes are known.
  bool FriendsKnown = false;
  void checkLaterAccess();
  /// Reports an error if the member type D, found by its name alone, is a
  /// private one of a base.
  bool checkTypeNameAccess(const Decl *D, llvm::SMLoc Loc);
  /// Whether a T can be made from a list of elements, as "T x = {...};"
  /// does it: it has a constructor for that, or is a std::array.
  bool takesList(QualType T);
  /// Reports a default value of a member of R, left out here, that is
  /// needed to make itself ([dcl.init.aggr]/13). Given is as for
  /// useMemberDefaults.
  bool checkDefaultCircle(const RecordDecl *R, llvm::SMLoc Loc,
                          llvm::ArrayRef<bool> Given);
  /// For each member, those whose default values its own default value
  /// uses: "int32_t n = B{}.m;".
  llvm::DenseMap<const FieldDecl *, llvm::SmallSetVector<const FieldDecl *, 2>>
      DefaultUses;
  /// "T{.x = 1, .z = 2}": finds the members and puts the values in their
  /// places in Slots. False after an error.
  bool placeDesignated(InitListExpr *E, QualType T,
                       llvm::SmallVectorImpl<Expr *> &Slots);
  /// Whether a T, a class without constructors, can be given these values
  /// one by one: null for a member that is skipped.
  bool isListable(QualType T, llvm::ArrayRef<Expr *> Args, const Expr *E);
  /// Whether the members that Args leaves out can be made without a value,
  /// and all of them destroyed.
  bool canLeaveOut(QualType T, llvm::ArrayRef<Expr *> Args, const Expr *E);
  /// If C takes a std::initializer_list and nothing else, the type of the
  /// elements; otherwise null.
  QualType listConstructorElement(const FunctionDecl *C) const;
  /// Of two candidates that the arguments fit equally well: whether A wins
  /// over B. A function wins over one made from a template, and of two
  /// made from templates the one from the more specialized template (spec
  /// §8.6); of two that take the same arguments, the one that requires
  /// more (spec §8.7). One rule for calls, conversions and the default
  /// constructor.
  /// GivenA, GivenB: how many of their parameters the call has arguments
  /// for, where the others have default arguments.
  bool winsTie(const FunctionDecl *A, const FunctionDecl *B,
               size_t GivenA = SIZE_MAX, size_t GivenB = SIZE_MAX);
  /// Whether F, chosen for a call or a conversion, is deleted. Reports it.
  /// Points to where F is deleted, and says why if nobody wrote that.
  void noteDeleted(const FunctionDecl *F);
  /// The compiler cannot write F, which R declares "= default".
  void refuseDefault(RecordDecl *R, FunctionDecl *F, std::string Why);
  /// The same for "T() = default;" in a class made from a template.
  void refuseDefaultConstructor(RecordDecl *R);
  /// "T(T&)", "T(const T&&)" and the same for operator=: copying leaves the
  /// other object alone, and moving empties one that can be changed.
  bool checkCopySource(FunctionDecl *F, const RecordDecl *R, QualType P);
  bool rejectDeleted(const FunctionDecl *F, llvm::SMLoc Loc,
                     llvm::SMRange Range);
  /// An integer literal that is passed to a class: the type its one
  /// 'implicit' constructor from an integer takes, so that "return 5;"
  /// works for a function returning optional<uint8_t>. Hint itself
  /// otherwise.
  QualType literalHint(QualType Hint) const;
  /// How an expression of class type initializes a new object.
  enum class InitSource {
    InPlace, // T{...} or f(): the new object is built directly
    Copy,    // an lvalue: the copy constructor runs
    Move,    // std::move(x) and the like: the move constructor runs
  };
  void reportNotAssignable(const RecordDecl *R, llvm::SMLoc Loc,
                           llvm::SMRange Range);
  /// Whether a new object of class T can be made in this way: the copy or
  /// move constructor it needs exists and is accessible.
  bool checkCopyOrMove(QualType T, InitSource Source, ConversionSite Site,
                       llvm::SMLoc Loc, llvm::SMRange Range);
  /// The one that is chosen; null if there is none or it is deleted.
  static const FunctionDecl *copyOrMoveConstructor(const RecordDecl *R,
                                                   InitSource Source);
  /// Whether "L Op R" is a call to an operator function, by the types of
  /// the operands; either is null for an integer literal.
  static bool usesOperatorFunction(BinaryOp Op, QualType L, QualType R);
  /// Whether a value of type From converts to To without being asked
  /// (spec §4.2: only lossless widening, plus the pointer conversions).
  bool isImplicitlyConvertible(QualType From, QualType To) const;
  /// "int32_t**" and "const int32_t**".
  static bool isSameButForConst(QualType A, QualType B);
  /// How many steps up the classes From derives from it takes to reach
  /// To: 0 for the same class, -1 if To is not a base of From. Both are
  /// class types, const or not.
  static int baseDistance(QualType From, QualType To);
  /// Reports a conversion from Derived to Base when Derived has more than
  /// one Base in it.
  bool checkUnambiguousBase(const RecordDecl *Derived, const RecordDecl *Base,
                            llvm::SMLoc Loc);
  /// "Shape s = circle;": a value of a derived class where one of its
  /// base is wanted, which would copy only the base part. Kern asks for
  /// that to be written out (spec §5.7).
  bool isSlicing(QualType From, QualType To) const;
  /// The one type two pointers, or a pointer and nullptr, are brought to
  /// when they are compared or are the branches of '?:' ("composite
  /// pointer type", [expr.type]/4). Null if there is none.
  QualType compositePointerType(QualType A, QualType B) const;

  //===--- Templates (SemaTemplate.cpp) -----------------------------------===//
  //
  // A template is instantiated by parsing its declaration again and
  // checking the new tree with the template parameters bound to types
  // (spec §8). The result is an ordinary class or function. It belongs to
  // the template's module, and names in it are looked up there: a template
  // means the same thing wherever it is used.

  /// Switches name lookup to the place a template was written, with its
  /// parameters standing for the arguments of one instantiation, for as
  /// long as it lives. What was being checked is put aside and comes back
  /// untouched.
  class InstantiationScope;

  /// Resolves the types written between '<' and '>' and checks their
  /// number against the template's parameters.
  /// What a list of template arguments is for: a template or a concept.
  struct TemplateHead {
    llvm::StringRef Name;
    llvm::SMLoc NameLoc;
    llvm::ArrayRef<TemplateParam> Params;
    /// Every parameter needs an argument: there is nothing to deduce the
    /// rest from.
    bool Exact;
    /// The template or the concept itself.
    const Decl *Owner;
    /// Set when what is resolved is the default of this one parameter,
    /// which comes after a pack; Slots then are the arguments before it,
    /// one per parameter, for the type of a value (valueParamType).
    std::optional<unsigned> Only = {};
    llvm::ArrayRef<TemplateArg> Slots = {};
  };
  /// The type of a template parameter that is a value: an integer type,
  /// bool, char or an enum. What is written names it in the module of
  /// the template or concept, Owner. Null after an error.
  ///
  /// One whose type names a parameter before it ("T... Is") has a type
  /// only with the arguments of those, Earlier, one per parameter (what
  /// is in the place of a pack is not looked at: a pack is no type); null
  /// without them. Its
  /// type is not checked here: the argument that makes it wrong is
  /// (resolveArgsFor).
  QualType valueParamType(const TemplateParam &P, const Decl *Owner,
                          llvm::ArrayRef<TemplateArg> Earlier = {});
  /// Whether a template parameter that is a value can have type Ty (spec
  /// §8.1). If not, Why says what is wrong with it, to complete "that is
  /// ..."; it is empty after an error that has been reported.
  bool isValueParamType(QualType Ty, std::string &Why);
  /// The same, with an error at Range if it cannot.
  bool checkValueParamType(const TemplateParam &P, QualType Ty,
                           llvm::SMRange Range);
  /// Whether an argument of type Ty can be deduced for a parameter of type
  /// ParamTy: the same type, or one that its "auto" can be.
  bool fitsValueParam(QualType ParamTy, QualType Ty);
  /// Whether the values deduced for parameters like "T... Is" have the
  /// type the deduced T gives them, as C++ requires. If not, Why says
  /// which does not.
  bool deducedValuesHaveTheirTypes(const TemplateDecl *T,
                                   llvm::ArrayRef<TemplateArg> Args,
                                   std::string &Why);
  llvm::DenseMap<const TemplateParam *, QualType> ValueParamTypes;
  /// The default of the parameter after those that have an argument in
  /// Args, appended to Args. It is resolved where the template is
  /// written, with the earlier parameters standing for their arguments.
  /// After a pack, Index is the parameter, Args are laid out as an
  /// instance keeps them (argsByParam), and Slots has them one per
  /// parameter.
  bool appendDefaultArg(const TemplateHead &Head,
                        llvm::SmallVectorImpl<TemplateArg> &Args,
                        llvm::SMRange Range,
                        std::optional<unsigned> Index = {},
                        llvm::ArrayRef<TemplateArg> Slots = {});
  /// Written are the arguments for the parameters after those that have
  /// one in Args already.
  bool resolveArgsFor(const TemplateHead &Head,
                      llvm::ArrayRef<TypeRepr *> Written, llvm::SMRange Range,
                      llvm::SmallVectorImpl<TemplateArg> &Args);
  bool resolveTemplateArgs(const TemplateDecl *T,
                           llvm::ArrayRef<TypeRepr *> Written,
                           llvm::SMRange Range,
                           llvm::SmallVectorImpl<TemplateArg> &Args);
  /// Checks a template argument that is a value: it has to be a constant
  /// of the parameter's type. Null after an error.
  TemplateArg checkValueArg(Expr *E, QualType ParamTy);
  /// The class a class template gives for these arguments. It is created
  /// on first use: its members get their types at once, the bodies of its
  /// member functions are checked when they are used
  /// (checkInstantiatedBody).
  QualType instantiateClass(const TemplateDecl *T,
                            llvm::ArrayRef<TemplateArg> Args, llvm::SMLoc Loc);
  /// The same for a function template. Returns null if the signature does
  /// not work out for these arguments; that has been reported.
  FunctionDecl *instantiateFunction(const TemplateDecl *T,
                                    llvm::ArrayRef<TemplateArg> Args,
                                    llvm::SMLoc Loc);
  /// Checks the default member initializers of the classes instantiated
  /// so far.
  void checkInstantiatedMemberInits();
  /// Checks the body of a function that comes from a template: a function
  /// template's instantiation, or a member function of an instantiated
  /// class. Any module's Sema can do this: an instantiation is checked in
  /// the context of its template.
  void checkInstantiatedBody(FunctionDecl *F);
  /// The same in the middle of other code that cannot go on without it.
  void needInstantiatedBody(FunctionDecl *F);
  void workOutInstantiatedBody(FunctionDecl *F);
  /// Checks the bodies of the instantiated functions the program uses,
  /// and those that they use in turn, until none is left.
  void checkUsedInstantiations();
  /// Functions of the program that markUsed heard of while they had no
  /// body yet, with where each was first used. A function is defined in
  /// its own module (spec §2.1), so once the module is checked, one still
  /// without a body is reported here rather than by the linker
  /// ([basic.def.odr]/11).
  llvm::MapVector<const FunctionDecl *, llvm::SMLoc> UsedWithoutBody;
  void reportUsedWithoutBody();
  /// "A::f()" of a pure virtual function f, which then needs a body
  /// ([class.abstract]/2).
  void noteCalledPure(const FunctionDecl *F, llvm::SMLoc Loc) {
    if (!Unevaluated && !F->getDefinition())
      UsedWithoutBody.insert({F->getCanonical(), Loc});
  }

  //===--- Which functions are used (SemaTemplate.cpp) --------------------===//
  //
  // As in C++, the body of a function made from a template is checked only
  // if the program uses the function: "vector<T>::push_back(const T&)" may
  // be wrong for a T that cannot be copied as long as nobody calls it. So
  // every place that settles on a function says so here. Most of them are
  // calls. The rest are the functions the language calls without a name
  // in the source: constructors that copy, move or create an object from
  // nothing, assignment operators, and destructors.
  //
  // The code generator relies on this: it refuses to generate a function
  // made from a template whose body was not checked.

  /// A function that is called or otherwise named. For a special member
  /// the compiler provides, which has no body of its own, the functions
  /// it calls for the members of the class are used instead.
  void markUsed(const FunctionDecl *F);
  /// After an error in the body of F: "'vector<T>::resize' is used here",
  /// and so on for the function that use is in, up to code that was not
  /// made from a template.
  void noteUses(const FunctionDecl *F);
  /// An object of class R is copied, or moved if IsMove. Computed: while
  /// compiling, and not by the program.
  void markCopyOrMoveUsed(const RecordDecl *R, bool IsMove,
                          bool Computed = false);
  /// The same for assignment.
  void markAssignUsed(const RecordDecl *R, bool IsMove);
  /// An object of class R is created without an initializer.
  /// Loc: where the object is made; FromList: left out of "T{...}", whose
  /// '}' Loc is, and so made as from "{}" (Lowerer's emitDefaultInit).
  void markDefaultInitUsed(const RecordDecl *R, llvm::SMLoc Loc = {},
                           bool FromList = false);
  /// An object of type T, if that is a class, comes into existence and so
  /// will be destroyed.
  void markDestroyUsed(QualType T);
  /// Whether the code being checked may destroy an object of type T that
  /// is not part of another one; reports an error at Loc otherwise. As in
  /// C++, that is asked wherever such an object is made.
  bool checkDestroy(QualType T, llvm::SMLoc Loc, llvm::SMRange Range = {});
  /// The destructor that the one the compiler writes for R would have to
  /// call and may not, or null. Where is then the member or base it is of.
  const FunctionDecl *findBlockedDestructor(const RecordDecl *R,
                                            const FieldDecl *&Where);
  /// Whether any code at all may destroy a T: std::is_destructible.
  bool isDestructibleAnywhere(QualType T);
  /// A constructor or destructor F has to be able to destroy the members
  /// and bases of its class; reports those it may not.
  void checkMembersDestroy(const FunctionDecl *F);
  /// Adds "in the instantiation of ... requested here" if checking an
  /// instantiation has reported errors.
  void noteInstantiation(const Decl *D, unsigned ErrorsBefore);
  /// Works out template arguments from one function argument: P is the
  /// parameter type as written in the template, A the type of the
  /// argument. Deduced has one entry per template parameter, null while
  /// unknown. Returns false if this argument asks for a different type
  /// than an earlier one did; Conflict then says which parameter.
  /// What "tuple<Ts...>" matched against "tuple<int32_t, bool>" says: all
  /// the elements of the pack at once.
  struct PackDeduction {
    bool Found = false;
    /// Two arguments gave two different lists.
    bool Conflict = false;
    llvm::SmallVector<TemplateArg, 4> Elements, Other;
    /// The above is for the last parameter. A partial specialization can
    /// have packs before it ("struct concat<list<As...>, list<Bs...>>"):
    /// theirs, by the index of the parameter.
    std::vector<PackDeduction> Earlier;
    llvm::SmallVector<unsigned, 2> EarlierParams;
    /// What was found for the pack that is parameter Param of T.
    PackDeduction &of(const TemplateDecl *T, unsigned Param);
  };
  /// Which parameters of T are packs that X expands ("Ts..." or
  /// "pair<As, Bs>..."). Empty if none is; X then expands a pack of the
  /// code around.
  /// "Ts... args" of F, made from a template: the pack of the parameters
  /// it became.
  PackDecl *packOfParams(const FunctionDecl *F, const ParamDecl *Pack);
  static llvm::SmallVector<unsigned, 2>
  packsExpanded(const TemplateDecl *T, const PackExpansionTypeRepr *X);
  /// Whether P is "T&&" with T a type parameter of T itself: a parameter
  /// that takes objects still in use as well as values given up.
  static bool isForwardingReference(const TemplateDecl *T, const TypeRepr *P);
  /// The type "Box{3}" or "Box b{3};" names when Box is a class template
  /// and no arguments are written: they are worked out from the values,
  /// as for a call of a function template. Written is the type as it is
  /// written, anything; for a type that is not a bare class template
  /// this is resolveType. Null after an error; whatever is wrong with Args
  /// has been reported as well then. Site: the "Box{3}", if it is one.
  /// CopyInit: it is "Box b = 3;", which only an 'implicit' constructor does.
  QualType resolveOrDeduceType(const TypeRepr *Written,
                               llvm::ArrayRef<Expr *> Args,
                               bool AllowAuto = false,
                               const Expr *Site = nullptr,
                               bool CopyInit = false);
  QualType deduceClassTemplate(const TemplateDecl *T,
                               llvm::ArrayRef<Expr *> Args,
                               const TypeRepr *Written, bool CopyInit);
  class ClassDeduction;
  /// The guide (ClassDeduction.cpp) with these arguments, its parameters
  /// resolved; null if there is no such function. NamesMember: they name
  /// types of the class.
  FunctionDecl *signatureOfGuide(const TemplateDecl *Guide,
                                 llvm::ArrayRef<TemplateArg> Args,
                                 llvm::SMLoc Loc, bool NamesMember);
  bool deduceTemplateArgs(const TemplateDecl *T, const TypeRepr *P, QualType A,
                          llvm::MutableArrayRef<TemplateArg> Deduced,
                          unsigned &Conflict, TemplateArg &Other,
                          PackDeduction *Whole = nullptr);
  /// The same for a list of written arguments against the arguments of a
  /// class, or parameter types against those of a function type. The
  /// last written one may be a pack expansion, which takes the rest.
  bool deduceArgList(const TemplateDecl *T,
                     llvm::ArrayRef<TypeRepr *> WrittenArgs,
                     llvm::ArrayRef<TemplateArg> Actual,
                     llvm::MutableArrayRef<TemplateArg> Deduced,
                     unsigned &Conflict, TemplateArg &Other,
                     PackDeduction *Whole);
  /// What a function template is called with: "f<int32_t>(a, b)", or the
  /// operands of an operator. For a member function template Args begins with
  /// the object only if that is one of its parameters.
  struct TemplateCall {
    /// The template arguments that are written, and the name they follow.
    llvm::ArrayRef<TypeRepr *> Written;
    llvm::SMLoc NameLoc;
    llvm::SMRange NameRange;
    llvm::ArrayRef<Operand> Args;
    llvm::SMLoc Loc;
    llvm::SMRange Range;
    /// For "a++": the parameters after those that receive an argument.
    unsigned MarkerParams = 0;
    /// For a conversion operator template, called without arguments: the
    /// type it is to convert to.
    QualType Result;
    /// "f" where it is not called ([temp.deduct.funcaddr]): the type the
    /// function is to have, or nothing but what is written to go by.
    bool NameOnly = false;
    const FunctionType *Wanted = nullptr;
  };
  //===--- Constraints (spec §8.7) ----------------------------------------===//

  class ConstraintScope;
  /// Makes the names of template parameters stand for the arguments, in
  /// the innermost scope.
  void bindTemplateParams(llvm::ArrayRef<TemplateParam> Params,
                          llvm::ArrayRef<TemplateArg> Args, llvm::SMLoc Loc);

  /// Whether a constraint holds: "A && B", "A || B", the name of a
  /// concept with arguments, a requires-expression, or any other
  /// expression that is a bool known while compiling. Code that is not
  /// valid makes it false, not an error. Why, if not null, is told what
  /// failed.
  bool isSatisfied(Expr *E, std::string *Why);
  /// The last of those: a bool known while compiling.
  bool isTrue(Expr *E, std::string *Why);
  bool isConceptSatisfied(const ConceptDecl *C,
                          llvm::ArrayRef<TemplateArg> Args, std::string *Why);
  /// The requires-clause of a template, for these arguments.
  bool checkTemplateConstraint(const TemplateDecl *T,
                               llvm::ArrayRef<TemplateArg> Args,
                               std::string *Why);
  bool isTemplateConstraintSatisfied(const TemplateDecl *T,
                                     llvm::ArrayRef<TemplateArg> Args,
                                     std::string *Why);
  bool checkRequirements(RequiresExpr *E, std::string *Why);

  //===--- Type aliases (spec §4.7) ---------------------------------------===//

  /// The type an alias that is not a template stands for. It is found
  /// out once, in the module the alias is written in, the first time
  /// somebody asks. Null if it could not be, which has been reported.
  QualType resolveAlias(AliasDecl *A, llvm::SMLoc Loc);
  void workOutAlias(AliasDecl *A);
  /// Works out the values of the names of an enum, once, the first time
  /// one is needed. A name may be given a value that uses the names
  /// before it, or another enum.
  void completeEnum(EnumDecl *E);
  void workOutEnumValues(EnumDecl *E);
  /// The part of it that does the work, in the scope it is called in.
  void computeEnumValues(EnumDecl *E);
  /// Looks at the type written after ':' of an enum.
  void resolveUnderlyingType(EnumDecl *E);
  /// Makes types of the enums declared inside R, which is written in
  /// File. What they are stored as and their values come later.
  void declareMemberEnums(RecordDecl *R, TranslationUnit *File);
  /// What the enums declared inside R are stored as.
  /// "enum class E { ... };" inside a function body.
  void checkLocalEnum(EnumDeclStmt *S);
  hir::Stmt *checkLocalClass(RecordDeclStmt *S);
  /// "union { int32_t i; float f; };" in a function: declares V, an object
  /// of R, and the names of its members. Those are the members themselves,
  /// not references to them: "f = 1.0f" makes f the one the union holds.
  hir::Stmt *checkLocalUnion(VarDecl *V, const RecordDecl *R);
  /// Whether D names a member of such a union.
  bool isUnionMemberName(const Decl *D) const;
  /// Of a class declared in a function: what stands for the function's
  /// variables, which it can ask the type of and not use, as in C++.
  llvm::DenseSet<const Decl *> OutOfReach;
  void rejectOutOfReach(const Decl *D, llvm::SMRange Range);
  /// The static local variables a lambda or a local class can use.
  struct StaticNames {
    llvm::SmallVector<StaticLocalRef, 2> Vars;
    llvm::SmallVector<const BindingInfo *, 2> Bindings;
  };
  /// Adds V, static in the function being checked or in one around it.
  void addStatic(const VarDecl *V, StaticNames &Out);
  /// The constant that local variable V is to a lambda or a class in the
  /// function: the value of a constexpr variable of a built-in type can be
  /// used as it is, as in C++ (no "odr-use"). Null for any other.
  ConstantDecl *localConstant(const VarDecl *V);
  /// Writes down where a class made in the function being checked is:
  /// everything but its variables and template parameters.
  void rememberPlace(Surroundings &Info);
  /// "using T = ...;" inside a function body.
  void checkLocalAlias(AliasDeclStmt *S);
  /// How many enums each function has declared so far.
  llvm::DenseMap<const FunctionDecl *, unsigned> LocalTypeCounts;
  /// "using enum Color;": declares the names of the enum in the innermost
  /// scope.
  void checkUsingEnum(UsingEnumStmt *S);
  void checkLocalUsing(UsingDecl *U);
  void checkUsingNamespace(const UsingNamespaceStmt *S);
  /// The type an alias template stands for with these arguments.
  QualType resolveAliasTemplate(const TemplateDecl *T,
                                llvm::ArrayRef<TemplateArg> Args,
                                llvm::SMLoc Loc);
  /// "Vec<T>" as a parameter type, where Vec is an alias template: what
  /// it stands for, written out with the arguments in place of the
  /// parameters of the alias, so that T can be deduced through it. Null
  /// if Written does not name an alias template. Where is the template
  /// whose parameter it is.
  const TypeRepr *expandAliasRepr(const NamedTypeRepr *Written,
                                  const TemplateDecl *Where);
  /// Whether R is an instance of the class template that "Name<...>",
  /// written in template Where, names.
  bool isInstanceOf(const RecordDecl *R, const NamedTypeRepr *Written,
                    const TemplateDecl *Where);
  /// The same of R or one of its bases.
  bool isMadeFrom(const RecordDecl *R, const NamedTypeRepr *Written,
                  const TemplateDecl *Where);
  /// Whether Written, as a type in template Where, names a class template.
  bool namesClassTemplate(const NamedTypeRepr *Written,
                          const TemplateDecl *Where);
  llvm::DenseMap<const NamedTypeRepr *, const TypeRepr *> ExpandedAliases;
  class AliasExpander;
  /// What a member function of a class made from a template requires of
  /// the template arguments of its class: "void sort() requires
  /// Ordered<T>". One whose requirement does not hold cannot be called.
  bool checkMemberConstraint(const FunctionDecl *F, std::string *Why);
  /// The operator() of each non-generic lambda whose requires-clause does
  /// not hold, with the reason.
  llvm::DenseMap<const FunctionDecl *, std::string> UnsatisfiedClosureCalls;
  bool isMemberConstraintSatisfied(const FunctionDecl *F, std::string *Why);
  /// Takes out of R, a class made from a template, the special members
  /// whose requires clause does not hold: R is then a class that does
  /// not declare them, and gets the compiler's if it declares none.
  void dropUnsatisfiedSpecialMembers(RecordDecl *R);
  /// Why R does not have the copy or move constructor, or assignment, that
  /// it declares with a requires clause: "its copy constructor is not
  /// there: ...". Empty if that is not what is missing.
  std::string whyDropped(const RecordDecl *R, bool Assignment, bool Move);
  /// What dropUnsatisfiedSpecialMembers took out of each class.
  llvm::DenseMap<const RecordDecl *, llvm::SmallVector<const FunctionDecl *, 2>>
      DroppedMembers;
  /// Before objects of R are copied, moved, assigned or destroyed: whether
  /// that is known. False, after an error, while the requires clauses
  /// that decide it are being checked.
  bool checkSettled(const RecordDecl *R, llvm::SMLoc Loc,
                    llvm::SMRange Range = {});
  /// Checks the constraint of D, a template with Args or a member function
  /// of a class made from one. One that leads to itself is an error, also
  /// where code that is not valid only makes a constraint false: both
  /// answers would be as good.
  bool checkConstraintOf(const Decl *D, llvm::ArrayRef<TemplateArg> Args,
                         const Expr *Clause, std::string *Why,
                         llvm::function_ref<bool()> Check);
  /// Before a type trait says how objects of R are copied or destroyed:
  /// makes sure that is settled. False, after an error, if it is being
  /// settled right now, so that the answer would depend on itself.
  bool settleSpecialMembers(const RecordDecl *R, const Expr *E);
  /// Whether two requires-clauses, either of which may be missing, say
  /// the same (ShapeBuilder::sameConstraint): those of two templates,
  /// whatever their parameters are called, or of two member functions of
  /// one class.
  bool sameConstraint(const TemplateDecl *A, const TemplateDecl *B);
  bool sameConstraint(const Expr *A, const Expr *B);
  /// Which of two function templates that take the same arguments
  /// requires more (spec §8.7): negative if A does, positive if B does,
  /// zero if neither requires everything the other one does and more.
  int compareConstraints(const TemplateDecl *A, const TemplateDecl *B);
  /// The same for two member functions of a class made from a template.
  int compareConstraints(const FunctionDecl *A, const FunctionDecl *B);
  /// Whether two function templates have the same template parameters
  /// and the same function parameters, whatever they are called.
  bool haveSameSignature(const TemplateDecl *A, const TemplateDecl *B);
  /// Which of two function templates is more specialized (spec §8.6):
  /// negative if A, positive if B, zero if neither. A is more specialized
  /// if whatever fits its parameters also fits B's, and not the other way
  /// around.
  int compareSpecialization(const TemplateDecl *A, const TemplateDecl *B,
                            size_t GivenA, size_t GivenB);
  /// The parameters of function template T, to compare it with Other. A
  /// member function starts with one for its object if Other has none.
  struct ComparedParam {
    const Shape *Type;
    const ParamDecl *Written; // null for the object
    bool isPack() const;
  };
  llvm::SmallVector<ComparedParam, 4> comparedParams(const TemplateDecl *T,
                                                     const TemplateDecl *Other,
                                                     size_t Given);
  /// The same for two partial specializations of one class template (spec
  /// §8.3), by their arguments.
  int comparePartialSpecialization(const TemplateDecl *A,
                                   const TemplateDecl *B);
  /// Whether every list of arguments A is for is one B is for.
  bool isPartialAtLeastAsSpecialized(const TemplateDecl *A,
                                     const TemplateDecl *B);
  /// Whether every list of arguments A's parameters accept is also
  /// accepted by B's, references and const left out, as they are when a
  /// call is matched.
  bool isAtLeastAsSpecialized(const TemplateDecl *A, const TemplateDecl *B,
                              size_t GivenA, size_t GivenB);
  /// Whether two function templates are one: the same parameters, whatever
  /// they are called, the same function type and the same requirements.
  bool isSameFunctionTemplate(const TemplateDecl *A, const TemplateDecl *B);
  class ConstraintOrder;
  /// Whether E, a name with template arguments in a constraint, is that of
  /// a variable template: "is_pointer_v<T>". Hidden is set if it is one its
  /// module does not export, which is reported.
  bool isTemplateVariable(const DeclRefExpr *E, bool *Hidden);
  /// Reports the names in a constraint that should be concepts and are
  /// not. They do not depend on what the template is used with, so this
  /// does not wait for a use.
  void checkConceptNames(Expr *Constraint);
  /// Those that have been reported.
  llvm::DenseSet<const DeclRefExpr *> NotConcepts;
  /// The concept a name with template arguments refers to, null if it is
  /// something else. One of another module that is not exported is not
  /// found; that is reported if Hidden is given, and nothing else is.
  const ConceptDecl *findConcept(llvm::StringRef Qualifier,
                                 llvm::StringRef Name, llvm::SMRange Range,
                                 bool *Hidden = nullptr);
  /// The arguments a concept is named with, after those in Args already.
  bool resolveConceptArgs(const ConceptDecl *C,
                          llvm::ArrayRef<TypeRepr *> Written,
                          llvm::SMRange Range,
                          llvm::SmallVectorImpl<TemplateArg> &Args);
  /// "Hashable<T>": whether C holds for what E asks about.
  std::optional<bool> holdsAsWritten(DeclRefExpr *E, const ConceptDecl *C);

  /// Why the template arguments of a call could not be found.
  struct DeductionFailure {
    llvm::SMLoc Loc;
    llvm::SMRange Range;
    std::string Message;
    /// The message speaks of the declaration, which is then pointed at.
    bool NoteDecl = false;
    /// An error was reported already.
    bool Reported = false;
    /// How far it got. The further, the more likely it is what was meant.
    enum Stage : uint8_t {
      /// It takes more or fewer arguments, whatever they are.
      Count,
      /// One of the arguments is no such thing as it takes: "'int32_t' does
      /// not satisfy 'range'".
      Kind,
      /// Its template arguments cannot be worked out from these.
      Deduction,
      /// They do not go together as its constraint says.
      Constraint,
    };
    Stage Reached = Deduction;
  };
  /// The template arguments of "f(a, b)" or "f<T>(a, b)": what is written,
  /// and the rest from the types of the arguments, which have been
  /// checked. Returns false and says why if they cannot be found.
  /// Quiet: T is one of several the call chooses among, so written
  /// arguments that do not fit it are not an error.
  bool findCallTemplateArgs(const TemplateDecl *T, const TemplateCall &Call,
                            bool Quiet,
                            llvm::SmallVectorImpl<TemplateArg> &Args,
                            DeductionFailure &Failure);
  void declareFunctionTemplate(TemplateDecl *T);
  /// What constructor template T makes to take O as its one argument:
  /// null if T does not take O (the template arguments cannot be worked
  /// out from it, or the constraint does not hold).
  FunctionDecl *deduceConversion(const TemplateDecl *T, const Operand &O);
  /// The function of that name with the type Wanted, or if that is null the
  /// only one it can be ([over.over]). Null if there is none, or more than
  /// one, which Ambiguous says if it is there.
  FunctionDecl *chooseFunction(const FunctionNames &Names,
                               const FunctionType *Wanted, llvm::SMLoc Loc,
                               llvm::SMRange Range, bool *Ambiguous = nullptr);
  /// The type a parameter written P of T is given by the name of several
  /// functions: that of the only one P could take, or null
  /// ([temp.deduct.call]/6).
  QualType typeOfFunctionFor(const TemplateDecl *T, const TypeRepr *P,
                             llvm::ArrayRef<TemplateArg> Known,
                             const Operand &O);
  bool couldTake(const TemplateDecl *T, const TypeRepr *P, QualType A);
  /// What conversion operator template T makes to convert to To
  /// ([temp.deduct.conv]), null if it does not.
  FunctionDecl *deduceConversionTo(const TemplateDecl *T, QualType To,
                                   llvm::SMLoc Loc);
  /// The member templates of a class: what they belong to (module, file),
  /// and the checks of what is written, once for a class template.
  void declareMemberTemplates(RecordDecl *R, TranslationUnit *File);
  llvm::DenseSet<const Decl *> CheckedMemberTemplates;
  /// Inside a member template of class R, which may be null: the types
  /// and constants of the class are seen. If it is made from a template,
  /// the template parameters of the class stand for its arguments, and
  /// the name of the template for the class.
  void bindOuterClass(const RecordDecl *R);
  /// Whether E, "std::bit_cast<To>(Arg)", can copy the bytes of a From.
  bool checkBitCast(BuiltinCallExpr *E, const Expr *Arg, QualType From,
                    QualType To);
  /// The value of "sizeof(T)" and the like, and its type.
  std::optional<std::pair<uint64_t, QualType>> answerTrait(TypeTraitExpr *E);
  /// In a lambda that captures by copy, the variables it only asks the
  /// type of: they stand for the copies there would be, which are const.
  llvm::DenseSet<const ParamDecl *> ConstCopies;

  //===--- Constants (ConstantEval.cpp) -----------------------------------===//
  //
  // What can be computed while compiling, for now: integers, bool and char,
  // from literals, sizeof, alignof, the type traits and local constexpr
  // variables, with the built-in operators and conversions between these
  // types. What calls functions runs in the KIR interpreter (spec §10).

  Evaluation evaluate(const hir::Expr *E) const;
  /// Whether E failed because of such a constant; reports one that depends
  /// on itself.
  bool reportUnknown(const Evaluation &E);
  /// The value of E, computed here or run; reports an error if there is
  /// none. What names the expression: "the condition of 'if constexpr'".
  /// Empty for null, which has been reported.
  std::optional<llvm::APSInt> evaluateConstant(const hir::Expr *E,
                                               const llvm::Twine &What);
  /// The same for a value that the code being checked cannot do without.
  std::optional<llvm::APSInt> requireConstant(const hir::Expr *E,
                                              const llvm::Twine &What);
  /// "What has to be a constant, and this cannot be computed": Culprit
  /// has no value while compiling.
  void reportNotConstant(const hir::Expr *Culprit, const llvm::Twine &What);

  //===--- Literals (Literals.cpp) ----------------------------------------===//

  /// Decodes the body of a character or string literal (the text between
  /// the quotes). Returns false after reporting an error.
  bool decodeLiteralBody(llvm::StringRef Body, llvm::SMLoc BodyLoc,
                         std::string &Out);

  void error(llvm::SMLoc Loc, const llvm::Twine &Msg,
             llvm::ArrayRef<llvm::SMRange> Ranges = {});
  /// An error that says only that something has no value, or that a
  /// static_assert fails. The code it is in can still be run, unless it
  /// needs the value (requireConstant).
  void valueError(llvm::SMLoc Loc, const llvm::Twine &Msg,
                  llvm::ArrayRef<llvm::SMRange> Ranges = {});
  void note(llvm::SMLoc Loc, const llvm::Twine &Msg);
  /// Something that is allowed and probably a mistake. Said once for a
  /// place in the source, however many times a template is checked.
  void warning(llvm::SMLoc Loc, const llvm::Twine &Msg,
               llvm::ArrayRef<llvm::SMRange> Ranges = {});
  llvm::DenseSet<std::pair<const char *, uint64_t>> Warned;
  /// H is evaluated and its value thrown away: warns if the value is
  /// one that is marked [[nodiscard]].
  void checkDiscarded(const hir::Expr *H);
  /// Warns that the declaration D, used at Loc, is '[[deprecated]]', if it
  /// is and the code around the use is not itself.
  void warnDeprecated(const Decl *D, llvm::SMLoc Loc);

  ASTContext &Ctx;
  DiagnosticEngine &Diags;
  /// Types and values written in templates, in the form they are compared
  /// in (TemplateShape.h).
  ShapeBuilder Shapes{Diags, [this](const NamedTypeRepr *N,
                                    const ModuleDecl *Mod,
                                    TranslationUnit *File) {
                        return findWritten(N, Mod, File);
                      }};
  /// What the name of a type written in Mod and File refers to there;
  /// quietly null if nothing.
  const Decl *findWritten(const NamedTypeRepr *N, const ModuleDecl *Mod,
                          TranslationUnit *File);
  //===--- Parameter packs (spec §8.5) ------------------------------------===//

  class PackElementScope;
  /// The parameter pack of that name, also where an expansion around the
  /// code being checked makes the name stand for one element.
  const PackDecl *findPack(llvm::StringRef Name) const;
  /// The packs among Names that are not being expanded already, and how
  /// many elements they have. An error if there is none, or if two of
  /// them differ in length.
  bool findPacks(llvm::ArrayRef<llvm::StringRef> Names,
                 llvm::ArrayRef<Expr *> Candidates, llvm::SMLoc Loc,
                 llvm::SmallVectorImpl<const PackDecl *> &Packs,
                 unsigned &Size);
  /// The same without the error for finding none. Packs can hold some
  /// already, with Size their length.
  bool collectPacks(llvm::ArrayRef<llvm::StringRef> Names,
                    llvm::ArrayRef<Expr *> Candidates, llvm::SMLoc Loc,
                    llvm::SmallVectorImpl<const PackDecl *> &Packs,
                    unsigned &Size);
  /// The member pack a name or a member access in a pattern stands for:
  /// "elems" inside the class, "t.elems" anywhere. Null if it is
  /// something else.
  const PackDecl *memberPackOf(Expr *Candidate);
  /// The element of Pack that an expansion around the code being checked
  /// makes its name stand for, or null.
  Decl *currentElement(const PackDecl *Pack) const;
  /// Its number.
  std::optional<unsigned> currentIndex(const PackDecl *Pack) const;
  /// The index of "pack...[I]", checked against the length of the pack.
  std::optional<unsigned> checkPackIndexValue(Expr *Index, const PackDecl *Pack,
                                              llvm::SMLoc Loc);
  /// The same of E, "Name...[I]"; Pack is what the name was found to be.
  std::optional<unsigned> checkPackIndexValue(PackIndexExpr *E,
                                              llvm::StringRef Name,
                                              const PackDecl *Pack);
  /// The arguments of each parameter of a template among Args, which are
  /// in the order of the parameters, the elements of a pack in its place.
  /// A pack that is not the last parameter, which only a partial
  /// specialization has, has its length in front of its elements.
  static llvm::SmallVector<llvm::ArrayRef<TemplateArg>, 4>
  argsByParam(llvm::ArrayRef<TemplateParam> Params,
              llvm::ArrayRef<TemplateArg> Args);
  /// The sizes of all the packs of T among Args, by name.
  /// If T is declared inside a class, also those of the class.
  static PackSizes packSizes(const TemplateDecl *T,
                             llvm::ArrayRef<TemplateArg> Args);
  /// The sizes of the packs that the code of R sees.
  static PackSizes packSizesOf(const RecordDecl *R);
  /// How many arguments the last parameter of T has among Args if it is a
  /// pack; 0 if it is not.
  static unsigned packSize(const TemplateDecl *T,
                           llvm::ArrayRef<TemplateArg> Args);
  /// The arguments of a call or of T{...} with every "pattern..." replaced
  /// by its elements. False if an expansion is wrong, which has been
  /// reported; Args are then the others.
  bool expandArgs(llvm::ArrayRef<Expr *> &Args);
  /// The pack "sizeof...(xs)" asks about; null after an error.
  const PackDecl *sizedPack(const SizeofPackExpr *E);
  /// What "try e" calls, where e is a Ty, InUse if it is an lvalue.
  bool findTry(TryExpr *E, QualType Ty, bool InUse, TryInfo &Info);
  /// Checks a constant at namespace scope (spec §3.3) the first time
  /// something names it, or when its turn comes. False if it is
  /// ill-formed, or if its value is being worked out right now and so
  /// depends on itself; Loc is where it was asked for.
  bool checkGlobal(VarDecl *V, llvm::SMLoc Loc);
  void workOutGlobal(VarDecl *V);
  /// The value of E for a constant of type T. Null if it is not something the
  /// compiler can work out.
  const ConstValue *constantValue(const hir::Expr *E, QualType T);
  /// The value of variable V of type T, whose initializer is Init: worked out
  /// here or run. Null if there is none, which is reported, unless Options
  /// say not to, as that of What.
  const ConstValue *variableValue(const VarDecl *V, const hir::Expr *Init,
                                  QualType T, const llvm::Twine &What,
                                  RunOptions Options);
  /// "optional", "expected", "unexpected": the name of the class template
  /// of the module std that T was made from. Empty for every other type.
  llvm::StringRef stdTemplateName(QualType T) const;
  /// std::string_view, the type of "text" (spec §1). The compiler knows
  /// it by name and by its two members, the address of the first
  /// character and how many there are. Null after an error: this file
  /// does not import std.
  /// std::source_place, what __builtin_source_location E gives the address
  /// of; null after an error.
  const RecordDecl *sourceLocationClass(const Expr *E);
  const RecordDecl *stringViewClass(const Expr *Literal);
  /// The module 'std' as this file sees it, or null.
  const ModuleDecl *importedStd() const;
  /// std::strong_ordering or std::partial_ordering, what '<=>' gives
  /// (spec §5.6): enums of the library stored as an int8_t, -1 for less,
  /// 0 for equal, 1 for greater and 2 for unordered. Null after an error.
  QualType orderingType(llvm::SMLoc Loc, bool Partial);
  /// Whether T is one of the two.
  bool isOrderingType(QualType T) const;

  /// For every instantiation, how many led to it (InstantiationDepth). A
  /// template that asks for itself with ever new arguments would go on
  /// until memory runs out, so there is a limit (C++ has one too).
  llvm::DenseMap<const Decl *, unsigned> InstantiationDepths;
  /// Counts a new instantiation; false, with an error, at the limit.
  void reportInstantiationDepth(const TemplateDecl *T, llvm::SMLoc Loc);
  bool enterInstantiation(const TemplateDecl *T, const Decl *D,
                          llvm::SMLoc Loc);
  void noteInstance(const Decl *D) const {
    if (CurUses)
      CurUses->addInstance(D);
  }
  /// The same for what is in the class R, if it is made from a template or
  /// declared inside one that is.
  void noteContents(const RecordDecl *R) const {
    if (CurUses && R->isInstantiated())
      CurUses->addInstance(R);
  }
  /// Whether only declarations are being checked (see checkModule).
  bool InterfaceOnly = false;
  /// Fn as code written inside the class R, which may be null: it sees
  /// the names of R and, if R is made from a template, what the template
  /// parameters stand for.
  void inClassOf(const RecordDecl *R, llvm::function_ref<void()> Fn);
  /// Fn for each class declared inside R, at any depth, and then R: the
  /// innermost first. Those that nothing has asked about yet are left alone.
  static void forEachClassInside(RecordDecl *R,
                                 llvm::function_ref<void(RecordDecl *)> Fn);
  /// An enum, alias or class declared inside R by that name, or null.
  static Decl *findMemberType(const RecordDecl *R, llvm::StringRef Name);
  /// Works out which member functions of R are virtual, which function
  /// of a base each overrides, and the table of virtual functions
  /// (spec §5.7). The base has its table already.
  void buildVTable(RecordDecl *R);
  /// The rules for the bases of R (spec §5.7): none final, those after the
  /// first without data, no class twice.
  void checkBases(const RecordDecl *R);
  /// Whether a function returning Over can override one returning Base:
  /// the same type, or a pointer or reference to a class derived from
  /// the one Base points or refers to.
  bool isCovariantReturn(QualType Over, QualType Base, llvm::SMLoc Loc);
  FunctionDecl *createImplicitDestructor(RecordDecl *R);
  /// Reports an error if an object of R would be created: R has a pure
  /// virtual function that nothing overrides.
  /// Where the member E names is looked up, R being the class of the
  /// object: as memberScope, or from the class "o.Base::m" names, which
  /// Through is then if it is not R. Null after an error.
  const RecordDecl *qualifiedMemberScope(const MemberExpr *E,
                                         const RecordDecl *R,
                                         const RecordDecl *&Through);
  /// A static_cast between a class and one derived from it: to one base
  /// only, and not down from a virtual base.
  bool checkClassCast(const RecordDecl *From, const RecordDecl *To,
                      const CastExpr *E);
  /// The same for an object of type T, if it is a class.
  bool requireConcrete(QualType T, llvm::SMLoc Loc, llvm::SMRange Range = {}) {
    return !T || !T->isRecord() ||
           requireConcrete(T->getRecordDecl(), Loc, Range);
  }
  bool requireConcrete(const RecordDecl *R, llvm::SMLoc Loc,
                       llvm::SMRange Range = {});
  /// "member 'x'", or "base class 'Shape'" for the member that holds the
  /// base.
  std::string describeField(const FieldDecl *F);
  /// The same for one found somewhere in R: whose it is.
  std::string describeFieldOf(const RecordDecl *R, const FieldDecl *F);
  /// "Circle() : Shape{1} {}": the member holding the base, if the type
  /// written is the base of R; reports an error otherwise.
  const FieldDecl *checkBaseInit(const RecordDecl *R, const MemberInit &MI);
  /// The base of R that T names by the name of its template alone, or null.
  static const FieldDecl *findBaseByTemplateName(const RecordDecl *R,
                                                 const TypeRepr *T);
  /// Of R and the classes it derives from, nearest first, the one that
  /// declares a member called Name, of any kind; R if none does. As in
  /// C++, lookup stops there: a member of a derived class hides every
  /// member of that name in its bases, overloads included.
  const RecordDecl *memberScope(const RecordDecl *R, llvm::StringRef Name);
  using MemberClasses = llvm::SmallVector<const RecordDecl *, 2>;
  /// The class that declares Name among R and its bases, the bases
  /// searched in order; null if none does. Others gets the further
  /// classes that do, from other bases: the name is ambiguous then.
  const RecordDecl *findDeclaringClass(const RecordDecl *R,
                                       llvm::StringRef Name,
                                       MemberClasses *Others = nullptr);
  /// Whether Name is a member type of both A and B, and the same type.
  bool isSameMemberType(const RecordDecl *A, const RecordDecl *B,
                        llvm::StringRef Name);
  /// For a name D found by unqualified lookup: if it is a member of the
  /// class the code is in, or of one around it, that the bases do not
  /// disagree.
  bool isMemberNameUnambiguous(const Decl *D, llvm::StringRef Name,
                               llvm::SMLoc Loc);
  /// Reports, at Loc, a name that two bases of R declare and R does not.
  bool checkUnambiguousMember(const RecordDecl *R, llvm::StringRef Name,
                              llvm::SMLoc Loc);
  static bool declaresMember(const RecordDecl *R, llvm::StringRef Name);
  /// The class among R and its bases that declares Name, null if none:
  /// what memberScope finds, without resolving pending functions.
  static const RecordDecl *declaringClass(const RecordDecl *R,
                                          llvm::StringRef Name);
  /// A member of R by that name that is used on an object, or null.
  static const Decl *findObjectMember(const RecordDecl *R,
                                      llvm::StringRef Name);
  /// After "undeclared name": if a class around the current one has a
  /// member of that name, says why it cannot be used here.
  void noteOuterMember(llvm::StringRef Name);
  /// A name that lookup did not find. (Silent if it is that of a function
  /// whose declaration is wrong.)
  void reportUndeclared(llvm::StringRef Name, llvm::SMRange Range);

  //===--- Declarations, when something asks (SemaRequests.cpp) -----------===//
  //
  // Nothing at namespace scope depends on the order of declarations (spec
  // §2). Once the names of the module are in their tables, what each
  // declaration means is worked out the first time something asks.

  /// Works out P of D with WorkOut, unless that is done. False if it is
  /// being worked out right now, so that D depends on itself: an error at
  /// Loc, if that is valid.
  bool ask(Decl *D, Property P, llvm::function_ref<void()> WorkOut,
           llvm::SMLoc Loc = {});
  /// Reports that working out P of D leads back to it, at Loc. Of: the
  /// function that parameter D belongs to.
  void reportCycle(const Decl *D, Property P, llvm::SMLoc Loc,
                   llvm::SMRange Range = {}, const FunctionDecl *Of = nullptr);
  /// The functions for which that was reported.
  llvm::SmallPtrSet<const Decl *, 4> ReportedCycles;
  /// WorkOut as code of D, a class or a declaration at namespace scope of
  /// the module being checked, or a class made from a template: where it
  /// is written, whoever asks, and with none of what the code that asks
  /// wants to know.
  void whereWritten(const Decl *D, llvm::function_ref<void()> WorkOut);
  /// The same for what decides which class a specialization D is: its name
  /// does not stand for the class yet.
  void whereDeclared(const Decl *D, llvm::function_ref<void()> WorkOut);
  /// The files that the functions, classes and templates of the module
  /// are in.
  llvm::DenseMap<const Decl *, TranslationUnit *> WrittenIn;

  /// The functions of the module, the members defined outside their class
  /// and the specializations, by name, from before their signatures and
  /// arguments are known.
  llvm::StringMap<llvm::SmallVector<FunctionDecl *, 2>> FunctionsByName;
  llvm::StringMap<llvm::SmallVector<FunctionDecl *, 2>> DefinitionsByName;
  llvm::StringMap<llvm::SmallVector<Decl *, 2>> SpecializationsByName;
  /// Fills the tables of the module: every name is known after this, and
  /// nothing about what it stands for.
  void declareNames(ModuleDecl &M);

  /// The signature of F: worked out where F is written, and F is entered
  /// with the functions of that name, or checked against the others of
  /// its class.
  void askSignature(FunctionDecl *F);
  /// The same, in the place F is written in.
  void declareSignature(FunctionDecl *F);
  /// Before the functions of Mod called Name are looked up, the member
  /// functions and friends of R, or the definition of the member function
  /// F that is written outside its class.
  void askFunctions(const ModuleDecl *Mod, llvm::StringRef Name);
  void askMethods(const RecordDecl *R, llvm::StringRef Name);
  void askDefinition(const FunctionDecl *F);
  /// The type of member F of R.
  void askField(RecordDecl *R, FieldDecl *F);
  void declareField(RecordDecl *R, FieldDecl *F);
  /// The same before code that names F uses its type: the class may not be
  /// complete, behind a pointer. False, after an error at Loc, if that type
  /// is what the code is being checked for.
  bool askNamedField(const FieldDecl *F, llvm::SMLoc Loc);
  /// The classes R derives from, before a name is looked up in them.
  void askBases(const RecordDecl *R);
  /// The types of the data members and the signatures of the member
  /// functions of R.
  void askMembers(RecordDecl *R);
  /// Everything about the objects of R: its members, and how it is
  /// copied, moved and destroyed (declareSpecialMembers).
  void completeClass(const RecordDecl *R);
  /// The default member initializers of R, before an object that uses them
  /// is made.
  void askDefaultMemberInits(const RecordDecl *R);
  /// A member whose type is not known yet, of R or of a class it holds.
  const FieldDecl *findUnknownField(const RecordDecl *R) const;
  /// Before an expression of type R (or pointing to one) is used: R is
  /// complete. False, after an error, if R is being completed and the
  /// members it needs are not known yet. Asks: the type trait that wants
  /// to know, if it is one.
  bool requireComplete(QualType Ty, const Expr *E, llvm::StringRef Asks = {});
  /// Before a class is made from a template called Name: those written out
  /// for some arguments. The class must not be made if one of them is for
  /// the same, whichever of the two comes first in the source.
  void askSpecializations(llvm::StringRef Name);
  void askSpecialization(Decl *D);
  /// The same for the templates declared inside R; all of them if Name is
  /// empty.
  void askMemberSpecializations(const RecordDecl *R, llvm::StringRef Name = {});
  /// Before it is checked whether something may use what is private in R.
  void askFriendClasses(const RecordDecl *R) const;
  void askFriendFunctions(const RecordDecl *R) const;
  /// The type enum E is stored as. False if that depends on itself.
  bool askUnderlyingType(EnumDecl *E, llvm::SMLoc Loc);

  /// Works out what is inside a class made from a template, or declared
  /// inside one, the first time it is asked for (RecordDecl::make): which
  /// partial specialization it is made from, and what it declares.
  void makeClass(RecordDecl *R) override;
  /// What it is written as goes into R. False if there is nothing to make it
  /// from, which has been reported.
  bool fillClass(RecordDecl *R);
  ClassMaker *OuterMaker;
  llvm::SmallPtrSet<const RecordDecl *, 4> BeingMade;
  /// Whether the module has been asked about every class and signature. A
  /// class made from a template before that may be asked about in the middle
  /// of what it needs. Only its data members are looked at then. The rest is
  /// done when something asks, or at the end (finishEarlyClasses).
  bool Declared = false;
  std::vector<RecordDecl *> EarlyClasses;
  void finishEarlyClasses();
  void finishClass(RecordDecl *R);
  /// The constraint of a class or a specialization named before that, and
  /// what first named it: it may be about the class being declared.
  std::vector<std::pair<RecordDecl *, llvm::SMLoc>> EarlyConstraints;
  void checkEarlyConstraint(RecordDecl *R, llvm::SMLoc Loc);

  /// Whether E is DecltypeOperand, parentheses aside, and a call.
  bool isDecltypeCall(const Expr *E) const;
  /// Whether the code being checked only runs while compiling.
  bool onlyWhileCompiling() const {
    return CompileTimeOnly ||
           (!CompileTimeBranches.empty() && CompileTimeBranches.back() == Body);
  }

  //===--- Immediate functions (spec §10, SemaImmediate.cpp) -------------===//
  //
  // A consteval function, and one that becomes immediate (C++23 P2564),
  // has no code in the program. A call of one outside an immediate
  // function context is an immediate invocation: it is computed while
  // compiling, and the program gets the value (hir::Const). A
  // call that cannot be computed is an error, unless the function it is
  // in can become immediate itself; whether it does is known once its
  // body is checked, so the errors wait until then (PendingImmediate).

  /// Whether F is immediate and what it gives is computed here, for the
  /// program; with no F, a builtin or default code that is computed. Not in
  /// an immediate function context, where immediate functions are called and
  /// named freely: code that only runs while compiling, the body of an
  /// immediate function, and what is never evaluated. Nor in default code
  /// where it is written (DeferScope), which is told that there is some.
  bool isComputedHere(const FunctionDecl *F);
  /// The functions that become immediate when their body needs one
  /// (P2564): the operator() of a lambda, and a function made from a
  /// constexpr template, which are not consteval already.
  static bool canEscalate(const FunctionDecl *F);
  /// Whether F is immediate. The body of one that can become so is
  /// checked first, as clang makes such a function as soon as it is used.
  bool isImmediateFunction(const FunctionDecl *F);
  /// Computes the immediate invocation E, of F if that is not a builtin,
  /// and puts its value there. What: "this call of ...". False if there is
  /// no value; why not is pending then.
  bool computeImmediate(hir::Expr *&E, const FunctionDecl *F,
                        const std::string &What);
  /// An object of class R is made without a value: if its default
  /// constructor is immediate, the object is made while compiling, once
  /// for the code being checked (hir::Body::defaultObject).
  void checkImmediateDefault(const RecordDecl *R, llvm::SMLoc Loc);
  /// An object of class R is copied or moved, or assigned (Assign), by
  /// Fn: if Fn is immediate, outside an immediate function context that
  /// cannot be done when the program runs.
  void checkImmediateCopy(const FunctionDecl *Fn, bool Assign);
  /// An immediate invocation whose value could not be computed, or the
  /// name of an immediate function, waiting for the end of the code it
  /// is in (ImmediateScope): an error then, unless an enclosing immediate
  /// invocation covers it or the function it is in becomes immediate.
  struct PendingImmediate {
    llvm::SMLoc Loc;
    llvm::SMRange Range;
    /// The immediate function; null for std::is_within_lifetime.
    const FunctionDecl *Callee = nullptr;
    /// Why it cannot be computed. Empty for a name.
    std::vector<HeldDiag> Diags;
    /// In default code, and Loc is where that is used (useDefault): Diags
    /// say all there is to say.
    bool AtUse = false;
  };
  /// Not in the context: what is pending in default code is passed on to
  /// the code that uses it, which is another piece (useDefault).
  std::vector<PendingImmediate> PendingImmediates;
  /// For the code of a body, a default argument or a default member
  /// initializer: what of it is pending, apart from the code around it.
  class ImmediateScope {
  public:
    explicit ImmediateScope(Sema &S)
        : S(S), Outer(std::move(S.PendingImmediates)) {
      S.PendingImmediates.clear();
    }
    ~ImmediateScope() { S.PendingImmediates = std::move(Outer); }

  private:
    Sema &S;
    std::vector<PendingImmediate> Outer;
  };
  /// At the end of the code: F, if it can, becomes immediate because of
  /// what is pending; otherwise that is reported.
  void finishImmediates(FunctionDecl *F);

  //===--- Default code, computed where it is used (CWG2631) -------------===//
  //
  // A default argument or default member initializer is checked where it
  // is written, but its immediate invocations are computed where it is
  // used: in C++ that is part of the call or the construction, so an
  // error is reported there, an unused one is not computed at all, and
  // std::source_location::current() gives the location of the use. Code
  // that has them (isComputedPerUse) is checked again for each use into
  // a record of its own, which the code using it keeps
  // (hir::Body::usedDefault).

  class DeferScope {
  public:
    explicit DeferScope(Sema &S) : S(S), Outer(S.DeferredImmediate) {
      ++S.DeferImmediates;
      S.DeferredImmediate = false;
    }
    ~DeferScope() {
      --S.DeferImmediates;
      S.DeferredImmediate = Outer;
    }
    /// Whether the code has anything to compute where it is used.
    bool found() const { return S.DeferredImmediate; }

  private:
    Sema &S;
    bool Outer;
  };
  /// Whether V is, or holds, the address of an immediate function, which
  /// has none in the program: the function, or null.
  static const FunctionDecl *findImmediateAddress(const ConstValue *V);
  /// The immediate invocations left since PendingImmediates had Before
  /// entries are in default member initializers, and cannot be computed
  /// on their own: they use the object. The whole object is then an
  /// immediate invocation, computed while compiling: made without a value
  /// by the constructor the compiler writes for R ([expr.const]/17.2,
  /// with E null), or by the aggregate initialization E
  /// ([expr.const]/15). Its value replaces them, or what stops it is
  /// reported in their place.
  void computeWholeObject(const RecordDecl *R, hir::Expr **E, size_t Before,
                          llvm::SMLoc Loc);
  void computeImmediateDefault(const RecordDecl *R, const FunctionDecl *Ctor,
                               llvm::SMLoc Loc);
  /// "'sq' is consteval: it has no code in the program, ...".
  std::string immediateNameMessage(const FunctionDecl *F);

  /// Default code D, a parameter of F or a member of F's class, or of
  /// class Implicit, is used at Loc. Fresh: the use is the start of a
  /// constructor's own, whatever it is part of.
  void useDefault(const Decl *D, const FunctionDecl *F, llvm::SMLoc Loc,
                  bool Fresh = false, const RecordDecl *Implicit = nullptr);
  /// Makes an object of class R without a value, while compiling.
  ConstantRun runDefault(const RecordDecl *R);
  /// Runs Check as the default code D, of a parameter of F or of a member,
  /// where it is written, into Record.
  void inDefaultCode(const Decl *D, const FunctionDecl *F, CodeRecord &Record,
                     llvm::function_ref<void()> Check);
  /// The default member initializers of R that an object made at Loc
  /// uses: those of the members that Given (if not empty) leaves out.
  void useMemberDefaults(const RecordDecl *R, llvm::SMLoc Loc, bool Fresh,
                         const FunctionDecl *Ctor,
                         llvm::ArrayRef<bool> Given = {});
  /// Runs E, an immediate invocation, for a value of type T. Null if
  /// there is none, with the reasons in Diags.
  const ConstValue *runImmediate(const hir::Expr *E, QualType T,
                                 const llvm::Twine &What,
                                 std::vector<HeldDiag> &Diags);
  void reportImmediate(PendingImmediate &P);
  /// Why F is immediate, for a note: consteval, or what its body does.
  void noteImmediate(const FunctionDecl *F);
  /// "consteval 'sq'", "'tw', an immediate function,".
  std::string describeImmediate(const FunctionDecl *F);
  /// The module checkModule was given; templates of other modules are
  /// instantiated with CurModule set to theirs.
  const ModuleDecl *CheckedModule = nullptr;
  /// Reports that the arguments of the class R, an instantiation or a
  /// specialization, do not satisfy the constraint of its template.
  /// False if they do not.
  bool checkClassConstraint(const TemplateDecl *T,
                            llvm::ArrayRef<TemplateArg> Args, llvm::SMLoc Loc,
                            bool IsSpecialization);
  /// The classes markDestroyUsed has dealt with.
  llvm::DenseSet<const RecordDecl *> DestroyMarked;
  /// What findBlockedDestructor found, for classes that are complete.
  llvm::DenseMap<const RecordDecl *,
                 std::pair<const FunctionDecl *, const FieldDecl *>>
      BlockedDestructors;
  /// In-class declarations that already have an out-of-class definition.
  llvm::DenseSet<const FunctionDecl *> DefinedOutOfClass;
  /// The bodies checked so far, so that one checked early for its return
  /// type (requireReturnType) is not checked again in its turn.
  llvm::DenseSet<const FunctionDecl *> BodiesChecked;
  /// The conversions of generic lambdas, by the operator() they point to.
  llvm::DenseMap<const FunctionDecl *, FunctionDecl *> ClosureConversions;
  /// The [[fallthrough]] statements that are where one may be: the last
  /// statement of a case that is not the last.
  llvm::SmallPtrSet<const Stmt *, 4> Fallthroughs;
  hir::Stmt *checkSwitch(SwitchStmt *S);
  /// The integer types, bool, char and enums that O, an object of a class,
  /// converts to on its own.
  llvm::SmallVector<QualType, 2> integralConversions(const Operand &O);
  /// The one integer, char or enum type that O, an object of a class,
  /// converts to; null after an error if there is none or more than one.
  QualType switchableType(const Operand &O);
  /// Whether control never gets past S to the statement after it in a
  /// case of a switch: it returns, or leaves with break or continue.
  bool leavesCase(const Stmt *S) const;
};

} // namespace kern

#endif
