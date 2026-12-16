#ifndef KERN_SEMA_SEMA_H
#define KERN_SEMA_SEMA_H

#include "ast/Dependencies.h"
#include "ast/BodyInfo.h"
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
/// What a type written in a template stands for if it names an alias
/// template (Sema::expandAliasRepr); null if it does not.
using AliasExpandFn = llvm::function_ref<const TypeRepr *(
    const NamedTypeRepr *, const TemplateDecl *)>;
/// Which of two function templates is more specialized: negative if A,
/// positive if B, zero if neither. A is more specialized if whatever
/// fits its parameters also fits B's, and not the other way around.
/// Alias templates are compared as what they stand for, with Expand.
int compareSpecialization(const TemplateDecl *A, const TemplateDecl *B,
                          AliasExpandFn Expand = {});
/// The same for two partial specializations of one class template (spec
/// §8.3), by their arguments as written.
int comparePartialSpecialization(const TemplateDecl *A, const TemplateDecl *B,
                                 AliasExpandFn Expand = {});
/// Whether every list of arguments A is for is one B is for.
bool isPartialAtLeastAsSpecialized(const TemplateDecl *A,
                                   const TemplateDecl *B,
                                   AliasExpandFn Expand = {});

class Sema {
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
  /// as long as the program has had no errors. Info is what was found out
  /// about the body. It is only good during the call unless KeepBodyInfo
  /// is set: the next body is recorded in the same memory.
  std::function<void(const FunctionDecl *F, const BodyInfo &Info)>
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
  /// Runs E, checked into Info inside function Context (null outside
  /// every function), to a value of type T. Set by the driver, which has
  /// the KIR and the interpreter. Without it only what ConstantEval.cpp
  /// computes on its own is a constant. Destroy: T is a class that needs
  /// destruction, and the value is of a constant, which is destroyed
  /// while compiling.
  std::function<ConstantRun(const Expr *E, QualType T, const BodyInfo &Info,
                            const FunctionDecl *Context, bool Destroy)>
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
  const ConstValue *runConstant(const Expr *E, QualType T,
                                const llvm::Twine &What, bool Quiet = false,
                                bool Constinit = false, bool Cache = true);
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
  /// Whether a missing value would leave the trees whole: while working
  /// out the value of a constant or the condition of a static_assert,
  /// not while checking some other code that needs.
  bool ValueOnly = false;
  /// Whether the error being reported is about a missing value.
  bool ReportingValue = false;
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

  //===--- Scopes ---------------------------------------------------------===//

  /// One map per nested block; Scopes[0] is namespace scope. A lookup walks
  /// from the innermost scope outwards, which is all C++ shadowing needs.
  std::vector<llvm::StringMap<Decl *>> Scopes;

  struct ScopeRAII {
    explicit ScopeRAII(Sema &S) : S(S) { S.Scopes.emplace_back(); }
    ~ScopeRAII() { S.Scopes.pop_back(); }
    Sema &S;
  };

  /// Adds D to the innermost scope, or reports a redefinition.
  void declare(Decl *D);
  /// Finds what a plain name refers to. Inside a member function the
  /// search goes: local scopes, then the members of the class, then
  /// namespace scope. So a local variable hides a member, and a member
  /// hides a global, as in C++.
  Decl *lookup(llvm::StringRef Name) const;
  /// The class whose member function is being checked, or null.
  const RecordDecl *currentClass() const {
    return CurFunction ? CurFunction->getParent() : UnevaluatedClass;
  }
  /// "decltype(a + 1)" in the type of a member: the members of the class
  /// can be named, as in C++, though there is no object. The member whose
  /// type it is: only those before it can.
  const RecordDecl *UnevaluatedClass = nullptr;
  /// The function whose return type, written behind its parameters, is
  /// being worked out: CurFunction is it, but its body is not checked.
  const FunctionDecl *SignatureOf = nullptr;
  /// Outside every function, where a lambda may be written
  /// (ClosureInfo::Variable): the declaration of the constant or
  /// constinit variable LambdaVariable, or code that only runs while
  /// compiling, whose expressions CompileTimeBody holds: a static_assert
  /// at namespace or class scope, the values of an enum. Each only
  /// while Body is that one: not in a signature checked meanwhile.
  const VarDecl *LambdaVariable = nullptr;
  const BodyInfo *CompileTimeBody = nullptr;
  const FieldDecl *DeclaringField = nullptr;

  /// Calls Fn for every top-level declaration of the module, file by
  /// file, with CurFile set: which modules a name may come from depends
  /// on the imports of the file it is written in.
  void forEachDecl(llvm::function_ref<void(Decl *)> Fn);
  /// Finds the module a qualified name such as "net::http::get" refers
  /// to: one the current file imports, or the current module itself.
  /// Returns false if there is none; the error has been reported.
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
  static bool containsDecltype(const TypeRepr *T);
  QualType resolveTypeOnly(const TypeRepr *T, bool AllowAuto);
  QualType resolveFunctionType(const FunctionTypeRepr *T);

  /// Resolves the member types of a class and checks them.
  /// Finds the template and the arguments of a specialization and puts
  /// it in place of the instantiation (spec §8.3).
  void declareSpecialization(RecordDecl *R);
  /// The specializations of the module being checked that are not
  /// declared yet, each with the file it is written in.
  std::vector<std::pair<RecordDecl *, TranslationUnit *>>
      PendingSpecializations;
  /// Declares the pending ones that are written for a template called
  /// Name. A class is about to be made from that template, and it must
  /// not be made if one of them is for the same arguments, whichever of
  /// the two comes first in the source.
  void declarePendingSpecializations(llvm::StringRef Name);
  /// "template<typename R, typename... Args> class function<R(Args...)>"
  /// (spec §8.3): checks it and enters it with its primary template.
  void declarePartialSpecialization(TemplateDecl *T);
  std::vector<std::pair<TemplateDecl *, TranslationUnit *>>
      PendingPartialSpecializations;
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
  /// Classes whose using-declarations wait for the types of their bases.
  llvm::SmallPtrSet<RecordDecl *, 4> WaitingUsings;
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
  /// The same for a function declared inside class R.
  void declareMethod(RecordDecl *R, FunctionDecl *M, bool Late = false);
  void declareConstructor(RecordDecl *R, FunctionDecl *C, bool Late = false);
  /// The type of a member, packs taken care of, and the checks on it.
  QualType resolveFieldType(FieldDecl *F);
  void setFieldType(RecordDecl *R, FieldDecl *F, QualType Ty);
  /// Resolves the constructors and the destructor of R.
  void declareConstructors(RecordDecl *R);
  /// Declares the copy and move operations the compiler provides for a
  /// class that declares no special member of its own (spec §5.4), and
  /// checks the ones written "= default".
  void declareSpecialMembers(RecordDecl *R);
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
  /// Whether "T x;" works for class R: through its default constructor if
  /// it has constructors, otherwise if every member has a default.
  bool isDefaultConstructible(const RecordDecl *R) const;
  /// The constructor that creates an object of R without arguments: the
  /// one declared, or else what a constructor template makes for none.
  /// Null if there is neither.
  const FunctionDecl *findDefaultConstructor(const RecordDecl *R);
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
  /// What "return Value;" makes the return type of a function declared
  /// with Placeholder ("auto", "auto&", "const auto&"); null with an error
  /// if nothing.
  QualType deduceReturnType(QualType Placeholder, Expr *Value);
  void checkLocalVar(VarDecl *V);

  void checkStmt(Stmt *S);
  void checkCompound(CompoundStmt *S, bool NewScope);
  /// Checks a condition and returns the expression to store back.
  Expr *checkCondition(Expr *Cond);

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
  QualType checkDeclRef(DeclRefExpr *E, QualType Hint = {});
  /// "x_v<int32_t>", "std::x_v<T>": the variable of a variable template
  /// (RecordDecl::isVariableTemplate). Null type if E names none.
  QualType checkVariableTemplateId(DeclRefExpr *E, bool &IsOne);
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
  llvm::SmallVector<FunctionDecl *, 2> staticMethods(const RecordDecl *R,
                                                     llvm::StringRef Name);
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
  /// module, which therefore waits until those are declared.
  void resolveFriendFunctions(RecordDecl *R);
  /// The classes whose friend functions wait for the functions of the
  /// module.
  std::vector<RecordDecl *> AwaitingFriendFunctions;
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
  QualType checkMember(MemberExpr *E);
  QualType checkThis(ThisExpr *E);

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
  /// Where the scopes of the function being checked start in Scopes; the
  /// ones in front belong to the namespace and the template parameters.
  size_t FunctionScopeBase = 1;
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
  static bool isAccessibleFromOwner(const FieldDecl *F,
                                    const FunctionDecl *Special);
  static bool isAccessibleFromClass(const RecordDecl *R, bool IsBase,
                                    const FunctionDecl *Special);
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
  static bool isFriendClassOf(const RecordDecl *C, const RecordDecl *M);
  bool checkMemberAccess(const RecordDecl *R, const Decl *Member,
                         AccessSpecifier Access, llvm::SMLoc UseLoc,
                         const RecordDecl *Naming = nullptr,
                         const UsingMember *Via = nullptr);
  QualType checkInitList(InitListExpr *E);
  /// "T x = {1, 2, 3};": Hint is T, the type the list creates (spec §3.2
  /// ③). Only a constructor that takes a std::initializer_list is called.
  QualType checkBracedList(InitListExpr *E, QualType Hint);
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
  /// How well E fits a parameter of type To; lower is better, and -1
  /// means it cannot be passed (spec §6).
  int conversionRank(const Expr *E, QualType To) const;
  /// The same without the conversions through an 'implicit' constructor
  /// or conversion operator.
  int standardRank(const Expr *E, QualType To) const;
  /// The function that converts E to the class or from the class it is
  /// not: an 'implicit' constructor of To taking what E is, or an
  /// 'implicit' conversion operator of E's class giving a To. With
  /// AllowExplicit the conversion operators need not be marked: the
  /// conversion was asked for, as in "bool(x)" or "if (x)". Null if there
  /// is none; Ambiguous if two are equally good.
  const FunctionDecl *findUserConversion(const Expr *E, QualType To,
                                         bool &Ambiguous,
                                         bool AllowExplicit = false) const;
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
  /// For overload resolution, of two conversions of the same rank: how
  /// far a conversion to a base class goes, Derived* to Base* or a
  /// Base& bound to a Derived. The nearer base fits better, as in C++;
  /// 0 for any other conversion.
  int upcastDistance(const Expr *E, QualType To) const;
  /// "Shape s = circle;": a value of a derived class where one of its
  /// base is wanted, which would copy only the base part. Kern asks for
  /// that to be written out (spec §5.7).
  bool isSlicing(QualType From, QualType To) const;

  /// Converts E to type To: returns E itself, E wrapped in an
  /// ImplicitCastExpr, or null after reporting an error.
  Expr *convertTo(Expr *E, QualType To, ConversionSite Site);
  /// The part of convertTo for a destination of type "T&": decides whether
  /// the reference can refer to E directly or needs a temporary.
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
  /// Declares the constructors, member functions and special members of
  /// an instantiated class.
  void declareInstantiatedMembers(RecordDecl *R);
  /// Checks the default member initializers of the classes instantiated
  /// so far. They wait until every function of the module is declared.
  void checkInstantiatedMemberInits();
  void checkInstantiatedMemberInits(RecordDecl *R);
  /// Checks the body of a function that comes from a template: a function
  /// template's instantiation, or a member function of an instantiated
  /// class. Any module's Sema can do this: an instantiation is checked in
  /// the context of its template.
  void checkInstantiatedBody(FunctionDecl *F);
  /// Checks the bodies of the instantiated functions the program uses,
  /// and those that they use in turn, until none is left.
  void checkUsedInstantiations();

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
  /// Set while resolveOrDeduceType resolves BareFor: a class template
  /// named without arguments there is handed back, not reported.
  const TypeRepr *BareFor = nullptr;
  const TemplateDecl *BareTemplate = nullptr;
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
    TemplateCall() = default;
    /// Args: the arguments with the expansions written out.
    TemplateCall(const DeclRefExpr *Callee, const CallExpr *E,
                 llvm::ArrayRef<Expr *> Args);
    TemplateCall(llvm::ArrayRef<TypeRepr *> Written, llvm::SMLoc NameLoc,
                 llvm::SMRange NameRange, const CallExpr *E,
                 llvm::ArrayRef<Expr *> Args);
  };
  //===--- Constraints (spec §8.7) ----------------------------------------===//

  /// While one is set, errors are counted in it and not reported: the
  /// question is only whether some code is valid.
  struct DiagTrap {
    unsigned Errors = 0;
    /// The first error, to say why the code is not valid.
    std::string First;
  };
  DiagTrap *Trap = nullptr;
  /// The code being checked is never run: what it calls does not count as
  /// used, so nothing is compiled because of it.
  bool Unevaluated = false;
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
  bool checkRequirements(RequiresExpr *E, std::string *Why);

  //===--- Type aliases (spec §4.7) ---------------------------------------===//

  /// The type an alias that is not a template stands for. It is found
  /// out once, in the module the alias is written in, the first time
  /// somebody asks. Null if it could not be, which has been reported.
  QualType resolveAlias(AliasDecl *A, llvm::SMLoc Loc);
  /// Works out the values of the names of an enum, once, the first time
  /// one is needed. A name may be given a value that uses the names
  /// before it, or another enum.
  void completeEnum(EnumDecl *E);
  /// completeEnum where nothing asks for the values: before the functions
  /// of the module are known, an enum whose values need them waits.
  void completeEnumOrWait(EnumDecl *E);
  /// The part of it that does the work, in the scope it is called in.
  void computeEnumValues(EnumDecl *E);
  /// Looks at the type written after ':' of an enum.
  void resolveUnderlyingType(EnumDecl *E);
  /// Makes types of the enums declared inside R, which is written in
  /// File. What they are stored as and their values come later.
  void declareMemberEnums(RecordDecl *R, TranslationUnit *File);
  /// What the enums declared inside R are stored as.
  void resolveMemberEnumTypes(RecordDecl *R);
  /// "Color::Red", or "Shape::N" and "Shape::make", a static member.
  QualType checkEnumerator(EnumeratorExpr *E, QualType Hint = {});
  QualType checkStaticMember(EnumeratorExpr *E, const RecordDecl *R,
                             QualType Hint);
  /// "enum class E { ... };" inside a function body.
  void checkLocalEnum(EnumDeclStmt *S);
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
  /// expandAliasRepr, for comparing templates (compareSpecialization).
  /// A member, so that the function_ref to it stays valid.
  struct AliasExpandCall {
    Sema *S;
    const TypeRepr *operator()(const NamedTypeRepr *N,
                               const TemplateDecl *T) const {
      return S->expandAliasRepr(N, T);
    }
  } AliasExpand{this};
  AliasExpandFn aliasExpander() { return AliasExpand; }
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
  bool checkMemberConstraint(const FunctionDecl *F, std::string *Why,
                             bool BeforeFunctions = false);
  /// Takes out of R, a class made from a template, the special members
  /// whose requires clause does not hold: R is then a class that does
  /// not declare them, and gets the compiler's if it declares none.
  void dropUnsatisfiedSpecialMembers(RecordDecl *R);
  llvm::DenseSet<const Expr *> ReportedClauses;
  /// Set by settleSpecialMembers when it has to refuse.
  const RecordDecl *AskedWhileSettling = nullptr;
  /// Before a type trait says how objects of R are copied or destroyed:
  /// makes sure that is settled. False, after an error, if it is being
  /// settled right now, so that the answer would depend on itself.
  bool settleSpecialMembers(const RecordDecl *R, const Expr *E);
  /// Whether two requires-clauses, either of which may be missing, are
  /// written the same way.
  static bool sameConstraint(const Expr *A, const Expr *B);
  /// Which of two function templates that take the same arguments
  /// requires more (spec §8.7): negative if A does, positive if B does,
  /// zero if neither requires everything the other one does and more.
  int compareConstraints(const TemplateDecl *A, const TemplateDecl *B);
  /// The same for two member functions of a class made from a template.
  int compareConstraints(const FunctionDecl *A, const FunctionDecl *B);
  /// Whether two function templates have the same template parameters
  /// and the same function parameters, whatever they are called.
  static bool haveSameSignature(const TemplateDecl *A, const TemplateDecl *B);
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
  QualType checkConceptId(DeclRefExpr *E, const ConceptDecl *C);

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
                               CallSite &Site);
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
  /// Inside a member template of a class made from a template: the
  /// template parameters of the class stand for its arguments, and the
  /// name of the template for the class.
  void bindOuterClass(const RecordDecl *R);
  /// An integer literal ("1", "-1", "(1)") that was checked on its own
  /// goes back to having no type, so that it can take the type of the
  /// parameter it is passed to.
  void forgetLiteralType(Expr *E);
  QualType checkBuiltinCall(BuiltinCallExpr *E);
  QualType checkTypeTrait(TypeTraitExpr *E);

  //===--- Constants (ConstantEval.cpp) -----------------------------------===//
  //
  // What can be computed while compiling, for now: integers, bool and char,
  // from literals, sizeof, alignof, the type traits and local constexpr
  // variables, with the built-in operators and conversions between these
  // types. Calling functions waits for the KIR interpreter (spec §10).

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
  ModuleDecl *CurModule = nullptr;
  /// The file the declaration being checked is in.
  TranslationUnit *CurFile = nullptr;
  /// The record of the code being checked: a function body, or the
  /// default member initializers of a class.
  BodyInfo *Body = nullptr;
  /// The record all function bodies are checked into, one after another,
  /// unless they are kept.
  BodyInfo ScratchBody;
  /// The function whose body is being checked.
  FunctionDecl *CurFunction = nullptr;
  /// The class whose member types and member function signatures are
  /// being resolved, outside of any function body.
  const RecordDecl *CurRecord = nullptr;
  //===--- Parameter packs (spec §8.5) ------------------------------------===//

  /// Inside an expansion: which element each pack being expanded stands
  /// for. A name of one of these packs then means that element (lookup).
  llvm::SmallVector<std::pair<const PackDecl *, unsigned>, 4> PackIndices;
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
  QualType checkSizeofPack(SizeofPackExpr *E);
  QualType checkTry(TryExpr *E);
  /// Checks a constant at namespace scope (spec §3.3) the first time
  /// something names it, or when its turn comes. False if it is
  /// ill-formed, or if its value is being worked out right now and so
  /// depends on itself; Loc is where it was asked for.
  bool checkGlobal(VarDecl *V, llvm::SMLoc Loc);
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

  /// The enum whose values are being worked out: between its braces its
  /// names are integers, also when written "Flags::A".
  const EnumDecl *EnumBeingValued = nullptr;
  /// Set while the return type of a member function defined outside its
  /// class is resolved: it is written before "Token::", so a plain name
  /// in it is not looked up among the members.
  bool BeforeClassName = false;
  /// Whether the code being checked is an instantiation of a template.
  bool InInstantiation = false;
  /// How many instantiations led to the code being checked, each asked
  /// for by the one before; and that number for every instantiation. A
  /// template that asks for itself with ever new arguments would go on
  /// until memory runs out, so there is a limit (C++ has one too).
  unsigned InstantiationDepth = 0;
  llvm::DenseMap<const Decl *, unsigned> InstantiationDepths;
  static constexpr unsigned MaxInstantiationDepth = 512;
  /// Counts a new instantiation; false, with an error, at the limit.
  bool enterInstantiation(const TemplateDecl *T, const Decl *D,
                          llvm::SMLoc Loc);
  /// The use set of the code being checked: that of the module, or of
  /// the instantiation or class the code belongs to.
  UseSet *CurUses = nullptr;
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
  /// Whether the member functions of the module's classes have been
  /// declared, so that those of a new instantiation can be as well.
  bool MembersDeclared = false;
  std::vector<RecordDecl *> AwaitingMembers;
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
  /// The list that initializes the base in the member initializer list
  /// being checked: the one place an abstract class is created.
  const InitListExpr *BaseInit = nullptr;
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
  /// Classes made from templates before the functions of the module were
  /// declared, whose aliases are resolved then.
  std::vector<RecordDecl *> AwaitingAliases;
  /// While a member alias of a class made from a template is resolved:
  /// a class it names is only named, as in C++, where that does not
  /// instantiate it, so its own aliases are not resolved with it. Else
  /// "using doubled = seq<Is..., (N + Is)...>;" inside seq would make
  /// seq of twice the length, then of four times, and so on.
  bool NamedByMemberAlias = false;
  /// Whether every function of the module has been declared. A constraint
  /// asks whether expressions are valid, which depends on the functions
  /// there are, so none is checked before. The classes that were made
  /// from a constrained template, or that specialize one, before that
  /// point wait here, with the place that asked for them.
  bool FunctionsDeclared = false;

  /// "decltype(f())" in the type of a class member or in the signature
  /// of a function that is not a template asks about the functions of
  /// the module, which are not all known while those are worked out
  /// (spec §2: in layers). So does a value that calls one: "Arr<N>"
  /// where "constexpr int32_t N = f();", or an enum whose values call
  /// one. Such a declaration waits: once every other function is
  /// declared, it is resolved, and on the way whatever it asks about
  /// that is waiting as well. A function is not visible in its own
  /// signature, as in C++.
  struct PendingDecl {
    enum Kind : uint8_t { Field, Constructor, Method, Function, OutOfClass };
    enum State : uint8_t { Waiting, Resolving, Done };
    Kind TheKind;
    State TheState = Waiting;
    Decl *D;
    RecordDecl *Record;
    TranslationUnit *File;
  };
  std::vector<PendingDecl> Pending;
  /// What is reported while working out something that may wait: kept
  /// back until it is known whether it does, and dropped if so (it is
  /// worked out, and reported, again).
  struct HeldDiag {
    enum Kind : uint8_t { Error, Warning, Note };
    Kind TheKind;
    llvm::SMLoc Loc;
    std::string Msg;
    std::vector<llvm::SMRange> Ranges;
    bool Harmless = false;
  };
  std::vector<HeldDiag> *Held = nullptr;
  /// The operand of the decltype being worked out: a call there may
  /// return a class that is not complete, as in C++.
  const Expr *DecltypeOperand = nullptr;
  /// Whether E is that operand, parentheses aside, and a call.
  bool isDecltypeCall(const Expr *E) const;
  /// Set while working out a declaration that may wait; Waited is set
  /// when it does: by resolveDecltype, or by a value that needs the
  /// functions of the module (waitForFunctions).
  bool CanWait = false;
  bool Waited = false;
  /// Nonzero while checking a value that is worked out where it is
  /// needed, possibly before the functions of the module are known: the
  /// value of a name of an enum, of a constant, or a template argument.
  /// Before then, a call in it, or an error (perhaps a function that is
  /// not declared yet), makes what needs it wait.
  unsigned CheckingValue = 0;
  /// Above zero while checking code that only runs while compiling: the
  /// value of a constant, of a constexpr variable, of a name of an enum,
  /// a template argument, a static_assert. A function body checked
  /// meanwhile is not.
  unsigned CompileTimeOnly = 0;
  /// The bodies whose code being checked is in the first branch of an
  /// "if consteval" (or the second of "if !consteval"), innermost last.
  llvm::SmallVector<const BodyInfo *, 2> CompileTimeBranches;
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
  /// Set while that copy is marked used: it is not done by the program.
  bool CopyComputed = false;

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

  /// Set while default code of DeferOwner is checked where it is
  /// written: what it computes is recorded in its BodyInfo (perUse), and
  /// DeferredImmediate is set if there is anything.
  unsigned DeferImmediates = 0;
  bool DeferredImmediate = false;
  const Decl *DeferOwner = nullptr;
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
  void computeImmediateConversion(const Expr *E, const FunctionDecl *Fn,
                                  QualType T);
  void computeImmediateBuiltin(const Expr *E, QualType T, llvm::StringRef Name);
  void computeImmediateCopyOf(const Expr *E, const FunctionDecl *Ctor,
                              QualType T);
  void computeImmediateDefault(const RecordDecl *R, const FunctionDecl *Ctor,
                               llvm::SMLoc Loc);
  void pendImmediateCopy(const FunctionDecl *Fn, bool Assign, llvm::SMLoc Loc);
  /// "'sq' is consteval: it has no code in the program, ...".
  std::string immediateNameMessage(const FunctionDecl *F);

  /// The use of default code that source_location reports: the outermost
  /// one, since default code used by other default code is part of the
  /// same use; a constructor starts a use of its own.
  struct UseSite {
    /// Invalid outside any use.
    llvm::SMLoc Loc;
    /// The function the use is in; for a constructor, itself.
    const FunctionDecl *Function = nullptr;
    /// Or: the constructor the compiler would write for this class, which
    /// has no declaration (a class without constructors made without a
    /// value).
    const RecordDecl *ImplicitConstructorOf = nullptr;
    /// The code that keeps the records of the use.
    BodyInfo *Root = nullptr;
  };
  UseSite CurrentSite;
  /// For code of its own, a function body: not part of default code that
  /// is being checked or used.
  struct OwnCodeScope {
    explicit OwnCodeScope(Sema &S)
        : Defer(S.DeferImmediates, 0), Found(S.DeferredImmediate, false),
          Owner(S.DeferOwner, nullptr), Site(S.CurrentSite, UseSite()),
          Elsewhere(S.DefaultUsesElsewhere, false) {}
    llvm::SaveAndRestore<unsigned> Defer;
    llvm::SaveAndRestore<bool> Found;
    llvm::SaveAndRestore<const Decl *> Owner;
    llvm::SaveAndRestore<UseSite> Site;
    llvm::SaveAndRestore<bool> Elsewhere;
  };
  /// Set while what a constructor the compiler writes uses is marked used:
  /// the default code it uses is computed with its own body.
  bool DefaultUsesElsewhere = false;
  /// Default code D, a parameter of F or a member of F's class, or of
  /// class Implicit, is used at Loc. Fresh: the use is the start of a
  /// constructor's own, whatever it is part of.
  void useDefault(const Decl *D, const FunctionDecl *F, llvm::SMLoc Loc,
                  bool Fresh = false, const RecordDecl *Implicit = nullptr);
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
  /// Whether a value being checked has to wait for the functions of the
  /// module: they are not all declared yet, and the value is checked
  /// for this module. Sets Waited if what needs the value can wait, and
  /// is then true.
  bool waitForFunctions();
  /// Before a call or the construction of a class E in a value: true if
  /// the functions of the module are not known yet, so that E cannot be
  /// checked now; then what needs the value waits, or this is an error.
  bool stopBeforeFunctions(const Expr *E);
  /// Runs Fn, which works out D, a constant or an enum of the module
  /// Home named at Loc. Where nothing can wait and the functions are not
  /// all known, false if D needs them: What says so at Loc.
  bool valueUsableHere(const Decl *D, const std::string &What,
                       const ModuleDecl *Home, llvm::SMLoc Loc,
                       llvm::SMRange Range, llvm::function_ref<void()> Fn);
  /// Whether the functions of the module are not all declared yet while
  /// a value of this module is checked.
  bool beforeFunctions() const {
    return CheckingValue && !FunctionsDeclared && CurModule == CheckedModule;
  }
  /// The classes whose waiting members are being resolved.
  llvm::SmallPtrSet<const RecordDecl *, 4> CompletingClasses;
  /// Classes whose special members wait for the type of a member.
  std::vector<RecordDecl *> WaitingSpecialMembers;
  /// Functions of the module whose signature waited and could not be
  /// worked out: that has been reported, not what uses them.
  llvm::StringSet<> FailedPending;
  /// Runs Fn, letting decltype wait. True if it did: what Fn worked out
  /// is then not valid, and nothing was reported.
  bool deferring(llvm::function_ref<void()> Fn);
  /// resolveSignature, or false and F waits.
  bool resolveSignatureOrDefer(FunctionDecl *F, PendingDecl::Kind K,
                               RecordDecl *R);
  void addPending(PendingDecl::Kind K, Decl *D, RecordDecl *R);
  void resolvePending(size_t I);
  /// Resolves what waits of the class: the types of its members, then
  /// its constructors and member functions; then declares its special
  /// members.
  void completeClass(const RecordDecl *R);
  bool hasPending(const RecordDecl *R) const;
  /// Whether the special members of R depend on the type of a member
  /// that waits, of R or of a class it holds.
  bool waitsForMembers(const RecordDecl *R) const;
  /// The functions of the module with this name, and the member
  /// functions of R, that wait.
  void resolvePendingFunctions(llvm::StringRef Name);
  void resolvePendingMethods(const RecordDecl *R, llvm::StringRef Name);
  /// Before an expression of type R (or pointing to one) is used: R is
  /// complete. False, after an error, if R is being completed and the
  /// members it needs are not known yet.
  bool requireComplete(QualType Ty, const Expr *E);
  /// Everything that waits, in the order it was written.
  void resolveAllPending();
  /// The module checkModule was given; templates of other modules are
  /// instantiated with CurModule set to theirs.
  const ModuleDecl *CheckedModule = nullptr;
  std::vector<std::pair<RecordDecl *, llvm::SMLoc>> AwaitingConstraint;
  /// Reports that the arguments of the class R, an instantiation or a
  /// specialization, do not satisfy the constraint of its template.
  /// False if they do not.
  bool checkClassConstraint(const TemplateDecl *T,
                            llvm::ArrayRef<TemplateArg> Args, llvm::SMLoc Loc,
                            bool IsSpecialization);
  /// Reports a constraint that is asked about too early. False if so.
  bool constraintsUsable(llvm::SMLoc Loc, llvm::SMRange Range);
  /// The classes markDestroyUsed has dealt with.
  llvm::DenseSet<const RecordDecl *> DestroyMarked;
  /// What findBlockedDestructor found, for classes that are complete.
  llvm::DenseMap<const RecordDecl *,
                 std::pair<const FunctionDecl *, const FieldDecl *>>
      BlockedDestructors;
  /// In-class declarations that already have an out-of-class definition.
  llvm::DenseSet<const FunctionDecl *> DefinedOutOfClass;
  /// How many loops enclose the current statement.
  unsigned LoopDepth = 0;
  /// How many switch statements the statement being checked is inside of.
  unsigned SwitchDepth = 0;
  /// The bodies checked so far, so that one checked early for its return
  /// type (requireReturnType) is not checked again in its turn.
  llvm::DenseSet<const FunctionDecl *> BodiesChecked;
  /// Checking the body of a function of another module only for its
  /// return type: its code is that module's, not made here.
  bool OnlyForReturnType = false;
  /// The [[fallthrough]] statements that are where one may be: the last
  /// statement of a case that is not the last.
  llvm::SmallPtrSet<const Stmt *, 4> Fallthroughs;
  void checkSwitch(SwitchStmt *S);
  /// Whether control never gets past S to the statement after it in a
  /// case of a switch: it returns, or leaves with break or continue.
  bool leavesCase(const Stmt *S) const;
};

} // namespace kern

#endif
