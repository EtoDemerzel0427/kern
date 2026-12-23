#ifndef KERN_SEMA_SEMA_H
#define KERN_SEMA_SEMA_H

#include "ast/Dependencies.h"
#include "ast/BodyInfo.h"
#include "hir/Hir.h"
#include "sema/CodeContext.h"
#include "sema/TemplateShape.h"
#include "llvm/ADT/MapVector.h"
#include <optional>
#include <functional>
#include "ast/Decl.h"
#include "ast/Expr.h"
#include "ast/Stmt.h"
#include "ast/Type.h"
#include "llvm/ADT/SmallPtrSet.h"
#include "llvm/ADT/APSInt.h"
#include "llvm/Support/SaveAndRestore.h"
#include "llvm/ADT/DenseSet.h"
#include "llvm/ADT/STLFunctionalExtras.h"
#include "llvm/ADT/SetVector.h"
#include "llvm/ADT/SmallVector.h"
#include "llvm/ADT/StringMap.h"
#include "llvm/ADT/StringSet.h"
#include "llvm/ADT/Twine.h"
#include "llvm/Support/SaveAndRestore.h"
#include <vector>

namespace kern {

class ASTContext;
class DiagnosticEngine;

/// Semantic analysis: everything the grammar cannot check.
///
/// Whether the type of E comes from integer literals alone: 1, ~1, 2 * 3,
/// 1 << n. All of it takes the type that a literal in its place would:
/// "x & (1 << n)" is computed in the type of x.
bool hasLiteralType(Expr *E);
/// Whether the type of E can depend on what it is used for.
bool dependsOnHint(const Expr *E);
/// Whether E is made of integer literals and nothing else: 1, -1, (1),
/// 4 * 1024. Such an expression takes its type from context.
bool isIntegerLiteralForm(Expr *E);
/// "area(const Rect&)" or "get() const", for listing candidates.
std::string describeFunction(const FunctionDecl *F);
/// Whether a cast, "T(x)" or static_cast, turns a From into a To when
/// nothing does it unasked.
bool isCastable(QualType From, QualType To);
bool isSimilar(QualType A, QualType B);
bool castsAwayConst(QualType From, QualType To);
class TypedChecker;

/// Sema walks the tree the parser built and annotates it in place. It
/// resolves each name to its declaration, computes the type of every
/// expression, inserts ImplicitCastExpr nodes where a value is converted, and
/// reports every violation of the language rules. If it reports no error, the
/// tree is fully typed and code generation can translate it without making a
/// single decision about the language.
///
/// The work is split the same way as the parser:
///   Sema.cpp      declarations, statements, scopes, type resolution
///   SemaExpr.cpp  expressions and conversions
///   Literals.cpp  values of integer, character and string literals
class Sema : private CodeContext {
  /// The pilot of the typed tree (sema/TypedChecker.h).
  friend class TypedChecker;

public:
  Sema(ASTContext &Ctx, DiagnosticEngine &Diags);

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

  /// Where the names the code depends on are written down (spec §2.4).
  /// Null if nobody wants to know.
  Dependencies *Deps = nullptr;

  /// Called with each function whose body has been checked, right after,
  /// as long as the program has had no errors. Code is what the body does;
  /// it is only good during the call.
  std::function<void(const FunctionDecl *F, const hir::Body &Code)>
      OnBodyChecked;
  /// Leaves the record of every function body with its function
  /// (Decl::getBodyInfo), for --dump-typed-ast.
  bool KeepBodyInfo = false;

  //===--- Running code while compiling (spec §10) ------------------------===//

  /// What running a constant expression came to.
  struct ConstantRun {
    /// The value, if there is one.
    const ConstValue *Value = nullptr;
    /// Or: something the expression names has no value while compiling.
    const Expr *NotConstant = nullptr;
    /// Or: running it went wrong. What, to complete "computing it ...",
    /// where, and the calls it was in.
    std::string Message;
    llvm::SMLoc Loc;
    std::vector<std::pair<llvm::SMLoc, std::string>> Notes;
    /// It went wrong destroying the value: "destroying it ...".
    bool Destroying = false;
  };
  /// Runs E, part of Code, inside function Context (null outside every
  /// function), to a value of type T. Set by the driver, which has the KIR
  /// and the interpreter. Without it only what ConstantEval.cpp computes on
  /// its own is a constant. Destroy: T is a class that needs destruction,
  /// and the value is of a constant, which is destroyed while compiling.
  std::function<ConstantRun(const hir::Expr *E, QualType T,
                            const hir::Body &Code,
                            const FunctionDecl *Context, bool Destroy)>
      RunConstant;
  /// For RunConstant: the variable at namespace scope or of a class whose
  /// value the computation running now gives, or null
  /// (kir::InterpHost::getResultVariable). Set by runConstant from
  /// ValueOf, for the initializer of that variable only: a computation
  /// the run starts on the way is of something else.
  const VarDecl *ResultVariable = nullptr;
  /// The variable whose value its initializer, the expression, gives.
  std::pair<const VarDecl *, const Expr *> ValueOf;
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
  /// Whether every error so far is harmless: the program can still be
  /// turned into KIR and run.
  bool isWhole() const;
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
  /// Runs E for a value of type T with RunConstant. If there is none,
  /// reports why, as the value of What, unless Quiet. Remembered for the
  /// record E is checked into.
  /// Of a constant, whose value a class that needs destruction has to be
  /// able to destroy while compiling (ConstantRun::Destroying), unless
  /// Constinit: the first value of a constinit variable. Not Cache:
  /// E is run again, and its value not kept for it (an immediate
  /// invocation, which may also be run for the value after a conversion).
  /// Immediate: the value of an immediate invocation, whose caller says
  /// itself when it is the address of an immediate function.
  /// Without E, the object of class T made by its default constructor,
  /// as "constexpr T x;" makes it; errors are reported at At.
  const ConstValue *runConstant(const Expr *E, QualType T,
                                const llvm::Twine &What, bool Quiet = false,
                                bool Constinit = false, bool Cache = true,
                                bool Immediate = false, llvm::SMLoc At = {});
  /// By the serial number of the record (BodyInfo::serial), not its
  /// address: a record is used again for another body, and the
  /// instances of a template share their expressions.
  llvm::DenseMap<std::pair<uint64_t, const Expr *>, const ConstValue *>
      ConstantRuns;
  /// How many of the errors so far leave every tree whole: the value of
  /// a constant cannot be worked out, but its type is known, or a
  /// static_assert fails. Code is still made and run after them, so that
  /// every such error of a program is reported at once.
  unsigned HarmlessErrors = 0;
  /// Errors that are not harmless, without those of the function bodies
  /// checked in the middle of other code (a constant runs one first):
  /// they make that body unsound, not the code that asked for it.
  unsigned realErrors() const;
  unsigned ErrorsOfNestedBodies = 0;
  /// Counts the uses, after an error, of something that error left
  /// without a type or a layout: code that saw one cannot be run.
  unsigned UnsoundUses = 0;
  /// Checked bodies that cannot be run (isBodySound).
  llvm::DenseSet<const FunctionDecl *> UnsoundBodies;
  /// Whether an object of type T can be laid out: no class in it, by value
  /// or behind a pointer, was left invalid by an error.
  bool isSoundType(QualType T) const;
  /// Marks the code during its life as the working out of a value whose
  /// absence leaves the trees whole.
  /// Why a constant is not worked out in a program with errors.
  static constexpr const char *OtherErrors =
      ": computing it runs code of the program, which waits until the "
      "other errors are fixed";
  struct HarmlessRAII {
    explicit HarmlessRAII(Sema &S) : Saved(S.ValueOnly, true) {}
    llvm::SaveAndRestore<bool> Saved;
  };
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

  //===--- Scopes ---------------------------------------------------------===//

  /// Adds D to the innermost scope, or reports a redefinition.
  void declare(Decl *D);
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
  /// While the hidden variable of "for (T x : {a, b})" is checked: the
  /// std::initializer_list it refers to.
  QualType RangeListTy;
  /// That type: the elements have one type, as when C++ deduces "auto";
  /// literals take the type of the others, or that of the loop variable.
  /// Null after an error.
  QualType rangeListType(InitListExpr *List, const VarDecl *LoopVar);
  /// Finds what a plain name refers to. Inside a member function the
  /// search goes: local scopes, then the members of the class, then
  /// namespace scope. So a local variable hides a member, and a member
  /// hides a global, as in C++. With TypesOnly, variables, functions and
  /// data members are passed over, as for a name before "::"
  /// ([basic.lookup.qual.general]/1).
  Decl *lookup(llvm::StringRef Name, bool TypesOnly = false) const;
  /// The local variables whose initializers are being checked.
  llvm::SmallVector<const VarDecl *, 2> Initializing;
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
  /// Whether a qualifier names the module being checked: its namespace,
  /// or "::" in the root module.
  bool isOwnQualifier(llvm::StringRef Qualifier) const;
  bool findModule(llvm::StringRef Namespace, llvm::SMRange Range,
                  const ModuleDecl *&Result);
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
  QualType resolveDecltype(const DecltypeTypeRepr *T);
  /// What decltype gives for E, checked already, of type Ty.
  QualType decltypeOf(const Expr *E, QualType Ty);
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
  /// Runs Check as the default argument of P, recorded in Info.
  void asDefaultArg(const FunctionDecl *F, const ParamDecl *P, BodyInfo *Info,
                    llvm::function_ref<void()> Check);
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
  /// Layer 4: the default arguments of the functions of the module,
  /// whether or not a call uses them.
  void checkModuleDefaultArgs();
  /// '= delete' on a later declaration, or a body for a deleted function.
  void checkRedeclaredDeleted(FunctionDecl *F, const FunctionDecl *First);
  void checkRedeclaredConstexpr(const FunctionDecl *F,
                                const FunctionDecl *First);
  /// A default argument written on a declaration other than the first.
  void rejectLaterDefaults(const FunctionDecl *F);
  /// "static T x = e;" in a function, once its type is known: whether the
  /// compiler can work out its first value, which constinit requires.
  void checkStaticLocal(VarDecl *V, QualType Object);
  /// What reference V, constexpr or constinit, is bound to, worked out
  /// while compiling: the address of an object (V's value), or for one
  /// bound to a temporary the temporary's value (Temporary), whose type
  /// TempTy is not null then. Null after reporting why there is none.
  /// Lasting: V lives as long as the program, and so does a temporary
  /// bound to it.
  const ConstValue *referenceValue(VarDecl *V, const llvm::Twine &What,
                                   bool Lasting, QualType &TempTy);
  /// Whether reference initializer E binds to temporary Temp itself, not
  /// to a member of it.
  static bool isBoundWhole(const Expr *E, const Expr *Temp);
  /// The steps of ConstValue::Path from an object of class R to the part
  /// Fields lead to, member by member (VarInfo::BoundPath).
  llvm::ArrayRef<uint32_t>
  pathOfFields(const RecordDecl *R, llvm::ArrayRef<const FieldDecl *> Fields);
  QualType resolveTypeOnly(const TypeRepr *T, bool AllowAuto);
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
  /// "template<typename R, typename... Args> class function<R(Args...)>"
  /// (spec §8.3): checks it and enters it with its primary template.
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
  Expr *checkReferenceMemberInit(const FieldDecl *Field, const MemberInit &MI,
                                 llvm::ArrayRef<Expr *> Args);
  /// Reports reference member Field bound by its class to a temporary.
  bool checkBoundMember(const FieldDecl *Field, const Expr *Init);
  /// "T{}" of a class without constructors would leave a reference unbound:
  /// the member, of R or of a member of it. Null if there is none.
  const FieldDecl *findUnboundReference(const RecordDecl *R) const;
  /// "return T{x};" with a reference member of T bound to a temporary or to
  /// an object that dies as the function returns.
  void checkReturnedReferences(const Expr *Value);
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
  /// While it lives, the members of R from index First on have no value
  /// yet: Made is being initialized (a member or a base), or null for a
  /// delegating constructor. A use of one that reads it is reported when
  /// it ends, as clang's -Wuninitialized warns of it; Kern makes it an
  /// error, as it does reading any variable without a value (spec §5.2).
  class EarlyUseScope {
  public:
    EarlyUseScope(Sema &S, const RecordDecl *R, const FieldDecl *Made);
    ~EarlyUseScope();
    EarlyUseScope(const EarlyUseScope &) = delete;
    EarlyUseScope &operator=(const EarlyUseScope &) = delete;

  private:
    Sema &S;
    const FieldDecl *Made;
    const RecordDecl *OuterClass;
    unsigned OuterFirst;
    decltype(PieceContext::EarlyUses) OuterUses;
    decltype(PieceContext::NotReads) OuterNotReads;
  };
  /// E names member F of the object being made (EarlyUseScope).
  void noteMemberUse(const Expr *E, const FieldDecl *F);
  /// E is only an object whose address is taken or that a reference is
  /// bound to: if it is a member of the object being made, or a part of
  /// one, that is not a read.
  void noteNotRead(const Expr *E);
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
  QualType deduceReturnType(QualType Placeholder, Expr *Value);
  hir::Declare *checkLocalVar(VarDecl *V);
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
  void checkReturn(ReturnStmt *S);
  /// Checks a condition and returns the expression to store back.
  Expr *checkCondition(Expr *Cond);

  //===--- The typed tree (SemaTyped.cpp) ---------------------------------===//

  /// The code checked from here on is a statement, or the value of a
  /// member or parameter: an error is its own only if it comes later.
  void beginStatement();
  /// The typed tree of the code being checked (hir/Hir.h). A statement gives
  /// back its part of it; null where it has an error.
  hir::Body &typedBody();
  /// What the full expression E, which was just checked, means
  /// (TypedChecker.h).
  enum class FullExprUse : uint8_t { Discarded, Condition, Value,
                                     Object, Returned };
  hir::Expr *buildTyped(Expr *E, FullExprUse Use, QualType T = {});
  hir::Expr *recordTyped(const Expr *E, hir::Expr *H, std::string Why);
  /// The same for E as runConstant computes it, for a T.
  hir::Expr *buildTypedConstant(const Expr *E, QualType T);
  /// An object of class T made without a value while compiling.
  hir::Expr *typedDefault(QualType T);
  /// The default argument or default member value D, written in the code
  /// being checked.
  void buildTypedDefault(const Decl *D, Expr *E, QualType T);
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
  /// The statements that do something, as one block.
  hir::Block *typedBlock(llvm::ArrayRef<hir::Stmt *> Stmts, llvm::SMLoc Loc);
  void compareErrors(const Expr *E, llvm::ArrayRef<HeldDiag> Said,
                     bool Accepted, llvm::StringRef Why);

  /// True if control can never run off the end of S.
  bool neverFallsThrough(const Stmt *S) const;

  //===--- Expressions (SemaExpr.cpp) -------------------------------------===//

  /// Where a value is being converted to a declared type. These four places
  /// are the only ones with implicit conversions (spec §4.2).
  enum class ConversionSite { Initialization, Assignment, Argument, Return };

  /// Computes and stores the type of E and of everything below it. Returns
  /// that type, or null if an error was reported.
  ///
  /// Hint is the type the context would like, if it has a preference. Only
  /// integer literals look at it: a literal has no type of its own and takes
  /// the hinted one (spec §1).
  //===--- What is known about an expression ------------------------------===//
  //
  // Nothing is written into the syntax tree. What checking finds out goes
  // into the record of the code being checked (see BodyInfo).

  QualType typeOf(const Expr *E) const { return Body->typeOf(E); }
  bool isLValue(const Expr *E) const { return Body->isLValue(E); }
  bool isXValue(const Expr *E) const { return Body->isXValue(E); }
  bool isGLValue(const Expr *E) const { return Body->isGLValue(E); }
  void setType(const Expr *E, QualType T, bool IsLValue = false) {
    Body->setType(E, T, IsLValue);
  }
  void setXValue(const Expr *E) { Body->setXValue(E); }
  void setTypeFrom(const Expr *E, const Expr *Other) {
    Body->setTypeFrom(E, Other);
  }
  Decl *declOf(const DeclRefExpr *E) const { return Body->declOf(E); }
  const Decl *memberOf(const MemberExpr *E) const { return Body->memberOf(E); }
  FunctionDecl *calleeOf(const CallExpr *E) const { return Body->calleeOf(E); }
  const FunctionDecl *operatorOf(const Expr *E) const {
    return Body->operatorOf(E);
  }
  void setTarget(const Expr *E, const Decl *D) { Body->setTarget(E, D); }
  void setValue(const Expr *E, uint64_t V) { Body->setValue(E, V); }
  void setObjectType(const BuiltinCallExpr *E, QualType T) {
    Body->builtin(E).ObjectTy = T;
  }

  QualType checkExpr(Expr *E, QualType Hint = {});
  QualType checkExprOfKind(Expr *E, QualType Hint);

  QualType checkIntegerLiteral(IntegerLiteral *L, QualType Hint, bool Negated);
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
  /// "o.x" where the class R of o or a base of it has x; Naming is that of
  /// o as it is written. Ty is that of the declaration.
  bool resolveMember(MemberExpr *E, const RecordDecl *R,
                     const RecordDecl *Naming, Named &N);
  /// The type of F for a pointer to it, which E asks for as Name. Null
  /// after an error.
  QualType pointedToType(FunctionDecl *F, const Expr *E, llvm::StringRef Name);
  QualType checkDeclRef(DeclRefExpr *E, QualType Hint = {});
  /// "x_v<int32_t>", "std::x_v<T>": the variable of a variable template
  /// (RecordDecl::isVariableTemplate). IsOne: E names such a template;
  /// null then only after an error.
  VarDecl *findTemplateVariable(DeclRefExpr *E, bool &IsOne);
  /// Whether D is a variable template, or the variable of one named
  /// inside its own initializer.
  static bool isVariableTemplate(const Decl *D);
  /// A function named as a value, "f" or "geom::area": a pointer to it.
  /// Among overloads, the one whose type Hint, a function pointer type,
  /// points to (spec §3.1).
  /// For "C::f" and "f" used as a value: Name as it is to be shown.
  QualType checkFunctionName(Expr *E, llvm::StringRef Name,
                             llvm::ArrayRef<FunctionDecl *> Candidates,
                             QualType Hint);
  /// The static member functions of R by that name.
  llvm::SmallVector<FunctionDecl *, 2>
  staticMethods(const RecordDecl *R, llvm::StringRef Name,
                bool ExplicitObject = false);
  /// Whether the code being checked has 'this' pointing to an R: inside a
  /// member function of R that is not static, or a lambda in one that
  /// captured it.
  bool hasThisOf(const RecordDecl *R) const;
  /// "C::f" where C is a class with member functions named f.
  bool namesMemberFunction(EnumeratorExpr *E);
  /// Whether the function being checked, or the one the lambdas around
  /// the code are written in, is a static member function or a friend
  /// defined in its class: written in a class, without 'this'.
  bool inStaticMember() const;
  /// What inStaticMember is in, for messages: "a static member function"
  /// or "a friend function".
  llvm::StringRef noThisFunction() const;
  /// The function the code being checked is written in, through the
  /// lambdas around it.
  const FunctionDecl *outermostFunction() const;

  /// Friends (spec §5.1). What "friend class X;" and "template<...>
  /// friend class X;" name, worked out before anything else in the
  /// class can use the access they give.
  void resolveFriendClasses(RecordDecl *R);
  /// What "friend R f(...);" names: a function at namespace scope of R's
  /// module.
  void resolveFriendFunctions(RecordDecl *R);
  /// Whether the code being checked is a friend of R.
  bool isFriendHere(const RecordDecl *R) const;
  /// The friend functions with that name defined in the classes of Args
  /// (C++'s "hidden friends"): those classes, the classes they are
  /// declared in, and the classes of their template arguments. Added to
  /// Out, each once. The friend function templates defined there go to
  /// Templates, if given: their instances are candidates when the
  /// arguments fit them. With TemplatesOnly ("f<0>(v)") the functions are
  /// left out.
  void collectHiddenFriends(llvm::StringRef Name, llvm::ArrayRef<Expr *> Args,
                            llvm::SmallVectorImpl<FunctionDecl *> &Out,
                            llvm::SmallVectorImpl<TemplateDecl *> *Templates =
                                nullptr,
                            bool TemplatesOnly = false);
  /// After "use of undeclared name": a friend function of that name
  /// defined in a class of the module, which a call only finds through
  /// its arguments.
  void noteHiddenFriend(llvm::StringRef Name);
  /// The constinit variable E names, if it does: not a constant, which
  /// is said when a constant is asked for.
  const VarDecl *constinitNamedBy(const Expr *E) const;
  /// Whether E names a constexpr or constinit reference.
  bool namesReference(const Expr *E) const;
  /// A friend function, once its signature is known.
  void declareFriend(RecordDecl *R, FunctionDecl *F);
  QualType checkFunctionName(DeclRefExpr *E,
                             llvm::ArrayRef<FunctionDecl *> Candidates,
                             QualType Hint);
  /// "R(Args...)" of a function.
  QualType functionTypeOf(const FunctionDecl *F);
  /// "fp(x)", a call through a function pointer of type Callee.
  QualType checkIndirectCall(CallExpr *E, QualType Callee);
  /// The arguments of a call that match the "..." of a C function.
  bool checkVariadicArgs(llvm::ArrayRef<Expr *> Extra);
  QualType checkUnary(UnaryExpr *E, QualType Hint);
  QualType checkBinary(BinaryExpr *E, QualType Hint);
  QualType checkAssignment(BinaryExpr *E);
  QualType checkConditional(ConditionalExpr *E, QualType Hint);
  QualType checkCall(CallExpr *E);
  QualType checkSubscript(SubscriptExpr *E);
  QualType checkCast(CastExpr *E);
  QualType checkMember(MemberExpr *E, QualType Hint = {});
  QualType checkThis(ThisExpr *E);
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
  /// is generic.
  QualType checkLambda(LambdaExpr *E);
  /// "return [&x] { ... };" where x is a local variable: an error.
  void checkReturnedLambda(const Expr *Value);
  /// The closure type whose operator() is being checked, or null.
  const ClosureInfo *currentClosure() const;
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
  /// Checks the left side of "o.m" or "p->m". Returns the class of the
  /// object and says whether the object is const and whether it is an
  /// lvalue; returns null after reporting an error.
  const RecordDecl *checkMemberObject(MemberExpr *E, QualType &Object,
                                      bool &ObjectIsLValue);
  /// Reports an error if the code being checked may not use a member with
  /// the given access. R declares the member; Naming is the class of the
  /// object it is used on, if any, which for a protected member has to
  /// be the class using it or one derived from that.
  /// Via: the using-declaration that gives Member this access in R, if
  /// that is how it is a member of R (accessViaUsing).
  /// Whether the code being checked may use a member of R declared with
  /// this access. Naming: the class of the object it is used on, if that
  /// matters (protected).
  bool isAccessibleHere(const RecordDecl *R, AccessSpecifier Access,
                        const RecordDecl *Naming) const;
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
                         const UsingMember *Via = nullptr);
  QualType checkInitList(InitListExpr *E);
  /// "T x = {1, 2, 3};": Hint is T, the type the list creates (spec §3.2
  /// ③). Only a constructor that takes a std::initializer_list is called.
  QualType checkBracedList(InitListExpr *E, QualType Hint);
  /// Whether a T can be made from a list of elements, as "T x = {...};"
  /// does it: it has a constructor for that, or is a std::array.
  bool takesList(QualType T);
  /// Checks "{a, b}" for an object of type T inside another '{...}' whose
  /// type is known. It lists what the object holds: the elements of a
  /// container, or the members of an aggregate. A constructor that takes
  /// anything else is not called without the name of its class.
  QualType checkNestedList(InitListExpr *E, QualType T);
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
  /// places in argsOf(E). False after an error.
  bool placeDesignated(InitListExpr *E, QualType T,
                       llvm::SmallVectorImpl<Expr *> &Slots);
  /// Whether a T, a class without constructors, can be given these values
  /// one by one: null for a member that is skipped.
  bool isListable(QualType T, llvm::ArrayRef<Expr *> Args, const Expr *E);
  /// Whether the members that Args leaves out can be made without a value,
  /// and all of them destroyed. Made is told the class of each one that is.
  bool canLeaveOut(QualType T, llvm::ArrayRef<Expr *> Args, const Expr *E,
                   llvm::function_ref<void(const RecordDecl *)> Made);
  /// If C takes a std::initializer_list and nothing else, the type of the
  /// elements; otherwise null.
  QualType listConstructorElement(const FunctionDecl *C) const;
  /// What a call looks like to overload resolution, and how to talk about
  /// it in diagnostics.
  struct CallSite {
    llvm::SMLoc Loc;
    /// Where the default arguments are used, if not Loc
    /// (CallExpr::getSiteLoc).
    llvm::SMLoc DefaultsAt;
    llvm::SMRange Range;
    /// The function's name, quoted: "'f'".
    std::string Name;
    /// Messages for "nothing fits" and "more than one fits".
    std::string NoMatch;
    std::string Ambiguous;
    /// For a member function: called on an object ("o.f()") or on *this
    /// ("f()" inside another member function), and whether that object is
    /// const.
    bool HasObject = false;
    bool ObjectIsConst = false;
    /// The object is a temporary or given up ("std::move(o).f()"): only
    /// for "f() &&" and "f() const&" to tell apart (spec §5.1).
    bool ObjectIsRValue = false;
    bool ImplicitThis = false;
    /// A member function named where there is no object to call it on:
    /// only the static ones can be called, and NoObjectWhy says why the
    /// others cannot.
    bool NoObject = false;
    std::string NoObjectWhy;
    /// The use of an operator, "a + b". The candidates are member and
    /// non-member functions together: a member is called on the first
    /// operand and takes the rest as arguments, a non-member takes them
    /// all. ObjectIsConst then describes the first operand.
    bool OperatorCall = false;
    /// For "a++": the candidates have one int32_t parameter more than
    /// there are operands. It only marks the postfix form.
    unsigned MarkerParams = 0;
    llvm::SMLoc NameLoc;
    llvm::SMRange ObjectRange;
    /// The object of a member call when a candidate has an explicit object
    /// parameter: the first of the arguments then, as for an operator.
    Expr *Object = nullptr;
    /// Function templates of the name that are not candidates, each with
    /// the reason. Shown when the call fails.
    std::vector<std::pair<llvm::SMLoc, std::string>> Notes;
  };
  /// Picks the function a call refers to among the candidates sharing its
  /// name (spec §6), checks the arguments and converts them to the
  /// parameter types. Returns null after reporting an error. Arguments beyond the
  /// parameters of a variadic function are left for the caller.
  FunctionDecl *resolveOverload(llvm::ArrayRef<FunctionDecl *> Candidates,
                                llvm::ArrayRef<Expr *> Args,
                                const CallSite &Site);

  /// The part of checkInitList for a class with constructors: picks the
  /// constructor the values are passed to and converts them.
  bool checkConstructorCall(InitListExpr *E, const RecordDecl *R);
  /// How E becomes a To where nothing asks for it: an argument, an
  /// initializer, a return value (spec §4.2, §5.2, §6). Worked out once by
  /// findConversion, it says both how well E fits, for overload resolution,
  /// and what convertTo does.
  struct ImplicitConversion {
    enum KindTy : uint8_t {
      None,          // E does not become a To
      Ambiguous,     // through a function, but two fit equally well
      Value,         // a value of type To: E itself, or widened
      Bind,          // a reference to E itself, or to a base in it
      BindTemporary, // a reference to a temporary made from E
      User,          // through Fn, an 'implicit' constructor or operator
    };
    KindTy Kind = None;
    /// Spec §6: 0 and 1 are exact matches, 1 the one that loses a tie
    /// ("const T&" for an object that is not const); 2 a widening or a
    /// conversion to a base; 3 a conversion through a function. -1 for
    /// None.
    int Rank = -1;
    /// For a reference bound to a converted value: 1 if it is a "T&&",
    /// which fits better, 2 if a "const T&". 0 otherwise.
    int Ref = 0;
    /// How many steps up to the base, Derived* to Base* or a Base& bound
    /// to a Derived: the nearer base fits better, as in C++.
    int Up = 0;
    /// For User, and for BindTemporary through a function.
    const FunctionDecl *Fn = nullptr;
    explicit operator bool() const { return Rank >= 0; }
  };
  /// Without User, only what needs no function: what the argument of an
  /// 'implicit' constructor may need, since one such conversion happens
  /// at a time (spec §5.2).
  ImplicitConversion findConversion(const Expr *E, QualType To,
                                    bool User = true) const;
  int conversionRank(const Expr *E, QualType To) const {
    return findConversion(E, To).Rank;
  }
  /// Of two candidates that the arguments fit equally well: whether A wins
  /// over B. A function wins over one made from a template, and of two
  /// made from templates the one from the more specialized template (spec
  /// §8.6); of two that take the same arguments, the one that requires
  /// more (spec §8.7). One rule for calls, conversions and the default
  /// constructor.
  bool winsTie(const FunctionDecl *A, const FunctionDecl *B);
  /// The function that converts E to the class or from the class it is
  /// not: an 'implicit' constructor of To taking what E is, or an
  /// 'implicit' conversion operator of E's class giving a To. With
  /// AllowExplicit the conversion operators need not be marked: the
  /// conversion was asked for, as in "bool(x)" or "if (x)". Null if there
  /// is none; Ambiguous if two are equally good.
  const FunctionDecl *findUserConversion(const Expr *E, QualType To,
                                         bool &Ambiguous,
                                         bool AllowExplicit = false) const;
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
  /// Hands E to Fn where it is used (see UserConversion). False after an
  /// error.
  bool applyUserConversion(Expr *E, const FunctionDecl *Fn, QualType To,
                           ConversionSite Site);
  /// Where a bool is asked for by the language itself - a condition, the
  /// operands of '!', '&&' and '||' - an object of a class with "operator
  /// bool" is converted by it, marked 'implicit' or not: asking is what
  /// the place does. True if E is a bool afterwards.
  bool convertToBool(Expr *E);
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
  InitSource classifyInit(const Expr *E);
  /// Checks that a new object of class type T can be initialized from E,
  /// that is, that the copy or move constructor it needs exists and is
  /// accessible.
  bool requireCopyOrMove(QualType T, const Expr *E, ConversionSite Site);
  void reportNotAssignable(const RecordDecl *R, llvm::SMLoc Loc,
                           llvm::SMRange Range);
  /// The question alone, whatever the object is initialized from.
  bool checkCopyOrMove(QualType T, InitSource Source, ConversionSite Site,
                       llvm::SMLoc Loc, llvm::SMRange Range);
  /// The one that is chosen; null if there is none or it is deleted.
  static const FunctionDecl *copyOrMoveConstructor(const RecordDecl *R,
                                                   InitSource Source);
  QualType checkMove(MoveExpr *E, QualType Hint);

  /// Finds the operator function for an operator applied to an object of
  /// class type or a value of an enum (spec §5.6): the member functions
  /// named "operator@" of the first operand's class and the non-member
  /// ones of the modules the operands lead to (forEachUserTypeIn) compete
  /// in one overload resolution. Operands that are integer literals arrive unchecked and
  /// take the type of the parameter they are passed to. Extra adds
  /// candidates that are not found by name.
  const FunctionDecl *
  resolveOperator(llvm::StringRef Spelling, llvm::ArrayRef<Expr *> Operands,
                  llvm::SMLoc OpLoc, llvm::SMRange Range,
                  unsigned MarkerParams = 0,
                  llvm::ArrayRef<FunctionDecl *> Extra = {},
                  llvm::StringRef Written = {});
  QualType checkOverloadedBinary(BinaryExpr *E);
  /// Whether "L Op R" is a call to an operator function, by the types of
  /// the operands; either is null for an integer literal.
  static bool usesOperatorFunction(BinaryOp Op, QualType L, QualType R);
  /// "a = b" and "a += b" where a is an object of class type.
  QualType checkClassAssignment(BinaryExpr *E);
  /// Sets the type and value category of an expression that calls F.
  QualType setCallResult(Expr *E, const FunctionDecl *F);

  /// Checks two sibling operands. An integer literal takes its type from the
  /// operand next to it, so the non-literal side is checked first.
  void checkOperandPair(Expr *LHS, Expr *RHS, QualType Hint);
  /// "100 * 3" as a uint8_t: a value that does not fit is an error, as it
  /// is for a literal. Only for literals; of anything else it wraps around.
  bool checkLiteralArithmetic(BinaryExpr *E, QualType T);
  /// The result type of "LHS Op RHS" for a non-assignment operator, given
  /// that both operands are already checked. May wrap an operand in an
  /// implicit cast (pointer comparisons).
  QualType checkBinaryOperands(BinaryOp Op, BinaryExpr *E);

  /// Whether a value of type From converts to To without being asked
  /// (spec §4.2: only lossless widening, plus the pointer conversions).
  bool isImplicitlyConvertible(QualType From, QualType To) const;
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

  /// Converts E to type To: returns E itself, E wrapped in an
  /// ImplicitCastExpr, or null after reporting an error.
  Expr *convertTo(Expr *E, QualType To, ConversionSite Site);
  /// The part of convertTo for a destination of type "T&": decides whether
  /// the reference can refer to E directly or needs a temporary.
  /// "int32_t& r = o;": the 'implicit' conversion operator of o that
  /// returns a reference to the object a T& refers to
  /// ([over.match.ref]). Null if there is none, or no best one.
  const FunctionDecl *findReferenceConversion(const Expr *E,
                                              QualType T) const;
  Expr *bindReference(Expr *E, QualType RefTy, ConversionSite Site);
  Expr *implicitCast(Expr *E, QualType To);

  /// Reports an error unless E is an lvalue that may be written to.
  bool requireModifiableLValue(const Expr *E, llvm::SMLoc OpLoc,
                               const char *Action);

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
  /// Whether a template parameter that is a value can have type Ty.
  static bool isValueParamType(QualType Ty);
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
  /// of the parameter's type. Returns it zero-extended to 64 bits.
  std::optional<uint64_t> checkValueArg(Expr *E, QualType ParamTy);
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
  void checkInstantiatedMemberInits(RecordDecl *R);
  /// Checks the body of a function that comes from a template: a function
  /// template's instantiation, or a member function of an instantiated
  /// class. Any module's Sema can do this: an instantiation is checked in
  /// the context of its template.
  void checkInstantiatedBody(FunctionDecl *F);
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
  /// The expression being checked, or the one checked last: where a
  /// function that markUsed hears of for the first time is used.
  llvm::SMLoc UseLoc;
  /// "'vector<T>::resize' is used here", and so on for the function that
  /// use is in, up to code that was not made from a template.
  void noteUses(const FunctionDecl *F);
  /// An object of class R is copied, or moved if IsMove.
  void markCopyOrMoveUsed(const RecordDecl *R, bool IsMove);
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
  /// this is resolveType. Null after an error.
  QualType resolveOrDeduceType(const TypeRepr *Written,
                               llvm::ArrayRef<Expr *> Args,
                               bool AllowAuto = false);
  QualType deduceClassTemplate(const TemplateDecl *T,
                               llvm::ArrayRef<Expr *> Args,
                               const TypeRepr *Written);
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
  /// operands of an operator.
  struct TemplateCall;
  /// "f(a, b)" or "f<T>(a, b)" where f is a function template: finds the
  /// template arguments and returns the function to call. Returns null
  /// after reporting an error.
  FunctionDecl *resolveTemplateCall(const TemplateDecl *T,
                                    const TemplateCall &Call);
  struct TemplateCall {
    /// The template arguments that are written, and the name they follow.
    llvm::ArrayRef<TypeRepr *> Written;
    llvm::SMLoc NameLoc;
    llvm::SMRange NameRange;
    llvm::ArrayRef<Expr *> Args;
    llvm::SMLoc Loc;
    llvm::SMRange Range;
    /// For "a++": the parameters after those that receive an argument.
    unsigned MarkerParams = 0;
    /// The object of a member call, for a template with an explicit object
    /// parameter; Args does not have it.
    Expr *Object = nullptr;
    TemplateCall() = default;
    /// Args: the arguments with the expansions written out.
    TemplateCall(const DeclRefExpr *Callee, const CallExpr *E,
                 llvm::ArrayRef<Expr *> Args);
    TemplateCall(llvm::ArrayRef<TypeRepr *> Written, llvm::SMLoc NameLoc,
                 llvm::SMRange NameRange, const CallExpr *E,
                 llvm::ArrayRef<Expr *> Args);
  };
  //===--- Constraints (spec §8.7) ----------------------------------------===//

  unsigned ConstraintDepth = 0;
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
  /// "Color::Red", or "Shape::N" and "Shape::make", a static member.
  QualType checkEnumerator(EnumeratorExpr *E, QualType Hint = {});
  /// "enum class E { ... };" inside a function body.
  void checkLocalEnum(EnumDeclStmt *S);
  /// "using T = ...;" inside a function body.
  void checkLocalAlias(AliasDeclStmt *S);
  /// How many enums each function has declared so far.
  llvm::DenseMap<const FunctionDecl *, unsigned> LocalEnumCounts;
  /// "using enum Color;": declares the names of the enum in the innermost
  /// scope.
  void checkUsingEnum(UsingEnumStmt *S);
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
  /// Whether Written, as a type in template Where, names a class template.
  bool namesClassTemplate(const NamedTypeRepr *Written,
                          const TemplateDecl *Where);
  llvm::DenseMap<const NamedTypeRepr *, const TypeRepr *> ExpandedAliases;
  class AliasExpander;
  /// How many alias templates are being written out inside one another.
  unsigned AliasDepth = 0;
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
  /// The classes whose special members are being worked out, up to where
  /// the requires clauses on them have been checked, and the one among them
  /// that was asked about in the middle of that. Such a question has no answer yet, and the class whose clause led
  /// to it reports it.
  llvm::SmallPtrSet<const RecordDecl *, 4> Settling;
  const RecordDecl *AskedWhileSettling = nullptr;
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
  struct OpenConstraint {
    const Decl *D;
    llvm::ArrayRef<TemplateArg> Args;
  };
  llvm::SmallVector<OpenConstraint, 4> OpenConstraints;
  bool ConstraintLedToItself = false;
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
  int compareSpecialization(const TemplateDecl *A, const TemplateDecl *B);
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
  bool isAtLeastAsSpecialized(const TemplateDecl *A, const TemplateDecl *B);
  /// Whether two function templates are one: the same parameters, whatever
  /// they are called, the same function type and the same requirements.
  bool isSameFunctionTemplate(const TemplateDecl *A, const TemplateDecl *B);
  class ConstraintOrder;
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
  QualType checkRequiresExpr(RequiresExpr *E);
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
  /// The functions "f(...)" chooses among, f being a name of Mod with
  /// function templates: the functions of that name, and for each
  /// template the function it makes for these arguments. Returns false
  /// after reporting an error.
  bool collectCallCandidates(const ModuleDecl *Mod, DeclRefExpr *Callee,
                             CallExpr *E,
                             llvm::SmallVectorImpl<FunctionDecl *> &Out,
                             CallSite &Site,
                             llvm::ArrayRef<TemplateDecl *> FriendTemplates = {});
  /// The same for "o.f(...)" or "f(...)" inside a member function, f
  /// being a member of R: its member functions of that name, and what its
  /// member templates of that name make for these arguments.
  /// HasTemplateArgs: "o.f<T>(...)", which only the templates can take.
  bool collectMemberCandidates(const RecordDecl *R, llvm::StringRef Name,
                               const TemplateCall &Call, bool HasTemplateArgs,
                               llvm::SmallVectorImpl<FunctionDecl *> &Out,
                               CallSite &Site,
                               llvm::function_ref<Expr *()> Object = nullptr);
  /// What the two above have in common, once the templates and the
  /// functions of the name are known.
  bool chooseCallCandidates(llvm::ArrayRef<TemplateDecl *> Templates,
                            llvm::ArrayRef<FunctionDecl *> Functions,
                            const TemplateCall &Call,
                            llvm::SmallVectorImpl<FunctionDecl *> &Out,
                            CallSite &Site);
  void declareFunctionTemplate(TemplateDecl *T);
  /// What constructor template T makes to take E as its one argument:
  /// null if T does not take E (the template arguments cannot be worked
  /// out from it, or the constraint does not hold).
  FunctionDecl *deduceConversion(const TemplateDecl *T, const Expr *E);
  /// The member templates of a class: what they belong to (module, file),
  /// and the checks of what is written, once for a class template.
  void declareMemberTemplates(RecordDecl *R, TranslationUnit *File);
  llvm::DenseSet<const Decl *> CheckedMemberTemplates;
  /// For class template argument deduction: a constructor template with
  /// the parameters of its class in front of its own.
  llvm::DenseMap<const TemplateDecl *, TemplateDecl *> DeductionGuides;
  /// Inside a member template of class R, which may be null: the types
  /// and constants of the class are seen. If it is made from a template,
  /// the template parameters of the class stand for its arguments, and
  /// the name of the template for the class.
  void bindOuterClass(const RecordDecl *R);
  /// An integer literal ("1", "-1", "(1)") that was checked on its own
  /// goes back to having no type, so that it can take the type of the
  /// parameter it is passed to.
  void forgetLiteralType(Expr *E);
  /// Whether E, "std::bit_cast<To>(Arg)", can copy the bytes of a From.
  bool checkBitCast(BuiltinCallExpr *E, const Expr *Arg, QualType From,
                    QualType To);
  QualType checkBuiltinCall(BuiltinCallExpr *E);
  /// The value of "sizeof(T)" and the like, and its type.
  std::optional<std::pair<uint64_t, QualType>> answerTrait(TypeTraitExpr *E);
  QualType checkTypeTrait(TypeTraitExpr *E);
  /// Whether the operand of the last decltype resolved names a function.
  bool DecltypeOfFunction = false;
  /// In a lambda that captures by copy, the variables it only asks the
  /// type of: they stand for the copies there would be, which are const.
  llvm::DenseSet<const ParamDecl *> ConstCopies;

  //===--- Constants (ConstantEval.cpp) -----------------------------------===//
  //
  // What can be computed while compiling, for now: integers, bool and char,
  // from literals, sizeof, alignof, the type traits and local constexpr
  // variables, with the built-in operators and conversions between these
  // types. What calls functions runs in the KIR interpreter (spec §10).

  /// The value of a checked expression, converted the way the code around
  /// it uses it. Empty if it cannot be computed; NotConstant then names
  /// the innermost part that is to blame.
  std::optional<llvm::APSInt> evaluate(const Expr *E);
  std::optional<llvm::APSInt> evaluateUnconverted(const Expr *E);
  const Expr *NotConstant = nullptr;
  /// Set by evaluate: a constant at namespace scope that E names has no
  /// value, either because its value is what is being worked out (it
  /// depends on itself) or because working it out failed, which was
  /// reported where it is declared.
  const VarDecl *ValueMissing = nullptr;
  const Expr *ValueMissingAt = nullptr;
  /// The same, reporting an error if there is no value. What names the
  /// expression: "the condition of 'if constexpr'".
  std::optional<llvm::APSInt> evaluateConstant(const Expr *E,
                                               const llvm::Twine &What);
  /// "What has to be a constant, and this cannot be computed": Culprit
  /// has no value while compiling.
  void reportNotConstant(const Expr *Culprit, const llvm::Twine &What);

  //===--- Literals (Literals.cpp) ----------------------------------------===//

  /// Decodes the body of a character or string literal (the text between
  /// the quotes). Returns false after reporting an error.
  bool decodeLiteralBody(llvm::StringRef Body, llvm::SMLoc BodyLoc,
                         std::string &Out);

  void error(llvm::SMLoc Loc, const llvm::Twine &Msg,
             llvm::ArrayRef<llvm::SMRange> Ranges = {});
  void note(llvm::SMLoc Loc, const llvm::Twine &Msg);
  /// Something that is allowed and probably a mistake. Said once for a
  /// place in the source, however many times a template is checked.
  void warning(llvm::SMLoc Loc, const llvm::Twine &Msg,
               llvm::ArrayRef<llvm::SMRange> Ranges = {});
  llvm::DenseSet<const char *> Warned;
  /// E is evaluated and its value thrown away: warns if the value is
  /// one that is marked [[nodiscard]].
  void checkDiscarded(const Expr *E);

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
  /// The record all function bodies are checked into, one after another,
  /// unless they are kept.
  BodyInfo ScratchBody;
  /// Whether a body is being checked into it: another one checked
  /// meanwhile needs a record of its own.
  bool ScratchInUse = false;
  //===--- Parameter packs (spec §8.5) ------------------------------------===//

  /// A record for one element of a pack expansion in the code being
  /// checked; its variables are those of the code around it.
  BodyInfo *elementInfo();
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
  /// The index of "pack...[I]", checked against the length of the pack.
  std::optional<unsigned> checkPackIndexValue(Expr *Index, const PackDecl *Pack,
                                              llvm::SMLoc Loc);
  /// The same of E, "Name...[I]"; Pack is what the name was found to be.
  std::optional<unsigned> checkPackIndexValue(PackIndexExpr *E,
                                              llvm::StringRef Name,
                                              const PackDecl *Pack);
  QualType checkPackIndex(PackIndexExpr *E);
  /// The arguments of each parameter of a template among Args, which are
  /// in the order of the parameters, the elements of a pack in its place.
  /// A pack that is not the last parameter, which only a partial
  /// specialization has, has its length in front of its elements.
  static llvm::SmallVector<llvm::ArrayRef<TemplateArg>, 4>
  argsByParam(llvm::ArrayRef<TemplateParam> Params,
              llvm::ArrayRef<TemplateArg> Args);
  /// The sizes of all the packs of T among Args, by name.
  static PackSizes packSizes(const TemplateDecl *T,
                             llvm::ArrayRef<TemplateArg> Args);
  /// How many arguments the last parameter of T has among Args if it is a
  /// pack; 0 if it is not.
  static unsigned packSize(const TemplateDecl *T,
                           llvm::ArrayRef<TemplateArg> Args);
  /// The arguments of a call or of T{...} with every "pattern..."
  /// replaced by its elements. The list is kept with the results of
  /// checking (BodyInfo::argsOf); without an expansion it is Written.
  /// False if an expansion is wrong, which has been reported.
  bool expandArgs(const Expr *Owner, llvm::ArrayRef<Expr *> Written);
  template <typename ExprT> llvm::ArrayRef<Expr *> argsOf(const ExprT *E) const {
    return Body->argsOf(E, E->getArgs());
  }
  QualType checkPackElement(PackElementExpr *E, QualType Expected);
  /// The pack "sizeof...(xs)" asks about; null after an error.
  const PackDecl *sizedPack(const SizeofPackExpr *E);
  QualType checkSizeofPack(SizeofPackExpr *E);
  /// What "try e" calls, where e is a Ty, InUse if it is an lvalue.
  bool findTry(TryExpr *E, QualType Ty, bool InUse, TryInfo &Info);
  QualType checkTry(TryExpr *E);
  /// Checks a constant at namespace scope (spec §3.3) the first time
  /// something names it, or when its turn comes. False if it is
  /// ill-formed, or if its value is being worked out right now and so
  /// depends on itself; Loc is where it was asked for.
  bool checkGlobal(VarDecl *V, llvm::SMLoc Loc);
  void workOutGlobal(VarDecl *V);
  /// The value of an expression, or of a variable written without one,
  /// for a constant of type T. Null if it is not something the compiler
  /// can work out.
  const ConstValue *constantValue(const Expr *E, QualType T);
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
  QualType checkFold(FoldExpr *E);

  /// For every instantiation, how many led to it (InstantiationDepth). A
  /// template that asks for itself with ever new arguments would go on
  /// until memory runs out, so there is a limit (C++ has one too).
  llvm::DenseMap<const Decl *, unsigned> InstantiationDepths;
  static constexpr unsigned MaxInstantiationDepth = 512;
  /// Counts a new instantiation; false, with an error, at the limit.
  bool enterInstantiation(const TemplateDecl *T, const Decl *D,
                          llvm::SMLoc Loc);
  /// Writes down that the code being checked looked Name up at the
  /// namespace scope of M. Name must outlive the compilation.
  void noteName(const ModuleDecl *M, llvm::StringRef Name) const {
    if (CurUses)
      CurUses->addName(M, Name);
  }
  void noteInstance(const Decl *D) const {
    if (CurUses)
      CurUses->addInstance(D);
  }
  /// Whether only declarations are being checked (see checkModule).
  bool InterfaceOnly = false;
  /// Fn as code written inside the class R, which may be null: it sees
  /// the names of R and, if R is made from a template, what the template
  /// parameters stand for.
  void inClassOf(const RecordDecl *R, llvm::function_ref<void()> Fn);
  /// Fn for each class declared inside R, at any depth, and then R: the
  /// innermost first.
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
  /// object: as memberScope, or from the class "o.Base::m" names. Null
  /// after an error.
  const RecordDecl *qualifiedMemberScope(const MemberExpr *E,
                                         const RecordDecl *R);
  /// "static_cast<T&>(x)": x is the object, seen as a T.
  QualType checkReferenceCast(CastExpr *E, QualType To);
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
  /// Of R and the classes it derives from, nearest first, the one that
  /// declares a member called Name, of any kind; R if none does. As in
  /// C++, lookup stops there: a member of a derived class hides every
  /// member of that name in its bases, overloads included.
  const RecordDecl *memberScope(const RecordDecl *R, llvm::StringRef Name);
  /// The class that declares Name among R and its bases, the bases
  /// searched in order; null if none does. Other is set to a second
  /// class that does, from another base: the name is ambiguous then.
  const RecordDecl *findDeclaringClass(const RecordDecl *R,
                                       llvm::StringRef Name,
                                       const RecordDecl *&Other);
  /// For a name D found by unqualified lookup: if it is a member of the
  /// class of 'this' or of its bases, that the bases do not disagree.
  bool isMemberNameUnambiguous(const Decl *D, llvm::StringRef Name,
                               llvm::SMLoc Loc) {
    const auto *Field = llvm::dyn_cast<FieldDecl>(D);
    const auto *Fn = llvm::dyn_cast<FunctionDecl>(D);
    bool IsMember = (Field && Field->getParent()) ||
                    (Fn && Fn->getParent());
    const RecordDecl *R = IsMember ? implicitObjectClass() : nullptr;
    return !R || checkUnambiguousMember(R, Name, Loc);
  }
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
  /// The one askSpecialization is at.
  const Decl *SpecializationAsked = nullptr;
  /// Before it is checked whether something may use what is private in R.
  void askFriendClasses(const RecordDecl *R) const;
  void askFriendFunctions(const RecordDecl *R) const;
  /// The type enum E is stored as. False if that depends on itself.
  bool askUnderlyingType(EnumDecl *E, llvm::SMLoc Loc);

  /// Whether the module has been asked about every class and signature. A
  /// class made from a template before that may be named in the middle of
  /// what it needs: "box<Node>* next;" in Node. Only its data members are
  /// looked at then, as in C++, where naming a class does not instantiate
  /// it. The rest is done when something asks, or at the end
  /// (finishEarlyClasses), and so is the check of its constraint and that
  /// of a specialization.
  bool Declared = false;
  struct EarlyClass {
    RecordDecl *R;
    /// What first named it.
    llvm::SMLoc Loc;
    /// Only a member alias names it (NamedByMemberAlias).
    bool OnlyNamed;
    bool CheckConstraint;
  };
  std::vector<EarlyClass> EarlyClasses;
  void finishEarlyClasses();
  void finishClass(const EarlyClass &E);

  /// Whether E is DecltypeOperand, parentheses aside, and a call.
  bool isDecltypeCall(const Expr *E) const;
  /// Whether the code being checked only runs while compiling.
  bool onlyWhileCompiling() const {
    return CompileTimeOnly ||
           (!CompileTimeBranches.empty() && CompileTimeBranches.back() == Body);
  }

  //===--- Immediate functions (spec §10, SemaImmediate.cpp) ---------------===//
  //
  // A consteval function, and one that becomes immediate (C++23 P2564),
  // has no code in the program. A call of one outside an immediate
  // function context is an immediate invocation: it is computed while
  // compiling, and the program gets the value (BodyInfo::immediateOf). A
  // call that cannot be computed is an error, unless the function it is
  // in can become immediate itself; whether it does is known once its
  // body is checked, so the errors wait until then (PendingImmediate).

  /// An immediate function context, where immediate functions are called
  /// and named freely: code that only runs while compiling, the body of
  /// an immediate function, and what is never evaluated.
  bool inImmediateContext() const;
  /// The functions that become immediate when their body needs one
  /// (P2564): the operator() of a lambda, and a function made from a
  /// constexpr template, which are not consteval already.
  static bool canEscalate(const FunctionDecl *F);
  /// Whether F is immediate. The body of one that can become so is
  /// checked first, as clang makes such a function as soon as it is used.
  bool isImmediateFunction(const FunctionDecl *F);
  /// A call, operator or construction E of function F has been checked:
  /// if F is immediate, the value of E, of type T (a reference type for
  /// an lvalue), is computed here.
  void checkImmediateCall(const Expr *E, const FunctionDecl *F, QualType T);
  /// The same for E's conversion function (applyUserConversion).
  void checkImmediateConversion(const Expr *E, const UserConversion &C);
  /// E names immediate function F other than to call it: its address,
  /// which only code that runs while compiling may have.
  void checkImmediateName(const Expr *E, const FunctionDecl *F);
  /// A builtin that is consteval, giving a T: std::is_within_lifetime,
  /// which C++26 makes so because only the compiler knows which objects
  /// exist, and __builtin_source_location.
  void checkImmediateBuiltin(const Expr *E, QualType T, llvm::StringRef Name);
  /// An object of class R is made without a value: if its default
  /// constructor is immediate, the object is made while compiling, once
  /// for the code being checked (BodyInfo::defaultValueOf).
  void checkImmediateDefault(const RecordDecl *R, llvm::SMLoc Loc);
  /// An object of class R is copied or moved, or assigned (Assign), by
  /// Fn: if Fn is immediate, outside an immediate function context that
  /// cannot be done when the program runs.
  void checkImmediateCopy(const FunctionDecl *Fn, bool Assign);
  /// Object E is copied or moved to a new one of class T by Ctor: if Ctor
  /// is immediate, the copy is computed here, and true is returned
  /// (BodyInfo::convertedImmediateOf, as for a conversion).
  bool checkImmediateCopyOf(const Expr *E, const FunctionDecl *Ctor,
                            QualType T);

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
  // (BodyInfo::usedDefaultOf).

  class DeferScope {
  public:
    DeferScope(Sema &S, const Decl *Owner)
        : S(S), Outer(S.DeferredImmediate), OuterOwner(S.DeferOwner) {
      ++S.DeferImmediates;
      S.DeferredImmediate = false;
      S.DeferOwner = Owner;
    }
    ~DeferScope() {
      --S.DeferImmediates;
      S.DeferredImmediate = Outer;
      S.DeferOwner = OuterOwner;
    }
    /// Whether the code has anything to compute where it is used.
    bool found() const { return S.DeferredImmediate; }

  private:
    Sema &S;
    bool Outer;
    const Decl *OuterOwner;
  };
  /// For the checks of immediate invocations: true while deferring, and
  /// then C is recorded if it is to be computed (C.Fn is immediate).
  bool deferImmediate(UseComputation C);
  /// What the checks of immediate invocations do outside an immediate
  /// function context, for an invocation that is not covered by another:
  /// compute it into Body, or leave it pending.
  void computeImmediateCall(const Expr *E, const FunctionDecl *F, QualType T);
  /// Whether V is, or holds, the address of an immediate function, which
  /// has none in the program: the function, or null.
  static const FunctionDecl *findImmediateAddress(const ConstValue *V);
  void computeImmediateConversion(const Expr *E, const FunctionDecl *Fn,
                                  QualType T);
  void computeImmediateBuiltin(const Expr *E, QualType T, llvm::StringRef Name);
  void computeImmediateCopyOf(const Expr *E, const FunctionDecl *Ctor,
                              QualType T);
  /// The immediate invocations left since PendingImmediates had Before
  /// entries are in default member initializers, and cannot be computed
  /// on their own: they use the object. The whole object is then an
  /// immediate invocation, computed while compiling: made without a value
  /// by the constructor the compiler writes for R ([expr.const]/17.2,
  /// with E null), or by the aggregate initialization E
  /// ([expr.const]/15). Its value replaces them, or what stops it is
  /// reported in their place.
  void computeWholeObject(const RecordDecl *R, const InitListExpr *E,
                          size_t Before, llvm::SMLoc Loc);
  void computeImmediateDefault(const RecordDecl *R, const FunctionDecl *Ctor,
                               llvm::SMLoc Loc);
  void pendImmediateCopy(const FunctionDecl *Fn, bool Assign, llvm::SMLoc Loc);
  /// "'sq' is consteval: it has no code in the program, ...".
  std::string immediateNameMessage(const FunctionDecl *F);

  /// Default code D, a parameter of F or a member of F's class, or of
  /// class Implicit, is used at Loc. Fresh: the use is the start of a
  /// constructor's own, whatever it is part of.
  void useDefault(const Decl *D, const FunctionDecl *F, llvm::SMLoc Loc,
                  bool Fresh = false, const RecordDecl *Implicit = nullptr);
  /// Makes an object of class R without a value, while compiling.
  ConstantRun runDefault(const RecordDecl *R);
  void computeForUse(const UseComputation &C);
  /// Runs Check as the default code D, of a parameter of F or of a member,
  /// where it is written, recorded in Info.
  void inDefaultCode(const Decl *D, const FunctionDecl *F, BodyInfo *Info,
                     llvm::function_ref<void()> Check);
  /// The default member initializers of R that an object made at Loc
  /// uses: those of the members that Given (if not empty) leaves out.
  void useMemberDefaults(const RecordDecl *R, llvm::SMLoc Loc, bool Fresh,
                         const FunctionDecl *Ctor,
                         llvm::ArrayRef<bool> Given = {});
  /// "in the default argument of 'a' of 'f', which this call uses".
  std::string describeUse(const UseComputation &U);
  /// Runs E, an immediate invocation, for a value of type T. Null if
  /// there is none, with the reasons in Diags.
  const ConstValue *runImmediate(const Expr *E, QualType T,
                                 const llvm::Twine &What,
                                 std::vector<HeldDiag> &Diags);
  /// Leaves out what is pending inside Range: an immediate invocation
  /// there covers it (its value is computed with it, or not at all).
  void coverImmediates(llvm::SMRange Range);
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
  /// The [[fallthrough]] statements that are where one may be: the last
  /// statement of a case that is not the last.
  llvm::SmallPtrSet<const Stmt *, 4> Fallthroughs;
  hir::Stmt *checkSwitch(SwitchStmt *S);
  /// Converts E, an object of a class, to the one integer, char or enum
  /// type it converts to; an error if there is none or more than one.
  bool convertToSwitchable(Expr *E);
  /// Whether control never gets past S to the statement after it in a
  /// case of a switch: it returns, or leaves with break or continue.
  bool leavesCase(const Stmt *S) const;
};

} // namespace kern

#endif
