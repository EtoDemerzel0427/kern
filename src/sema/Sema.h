#ifndef KERN_SEMA_SEMA_H
#define KERN_SEMA_SEMA_H

#include "ast/Decl.h"
#include "ast/Expr.h"
#include "ast/Stmt.h"
#include "ast/Type.h"
#include "llvm/ADT/DenseSet.h"
#include "llvm/ADT/StringMap.h"
#include "llvm/ADT/Twine.h"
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
class Sema {
public:
  Sema(ASTContext &Ctx, DiagnosticEngine &Diags);

  void checkTranslationUnit(TranslationUnit &TU);

private:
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
    return CurFunction ? CurFunction->getParent() : nullptr;
  }

  //===--- Declarations and statements (Sema.cpp) -------------------------===//

  /// Turns a written type into a semantic one. Returns null after reporting
  /// an error. 'auto' is only accepted where AllowAuto says so, and comes
  /// back as the Auto builtin for the caller to replace.
  QualType resolveType(const TypeRepr *T, bool AllowAuto = false);

  /// Resolves the member types of a class and checks them.
  void checkRecordFields(RecordDecl *R);
  /// Reports a class that contains itself by value, directly or through
  /// other classes: such an object would be infinitely large.
  void checkRecordCycles(RecordDecl *R);
  void checkDefaultMemberInits(RecordDecl *R);
  /// The first member that has no value when an object is created without
  /// an initializer ("T x;"), or null if every member has one.
  const FieldDecl *findUninitializedField(const RecordDecl *R) const;
  /// The first const member, looking into members of class type too. A
  /// class with one cannot be assigned to.
  const FieldDecl *findConstField(const RecordDecl *R) const;

  /// Resolves the return and parameter types of F. On failure the return
  /// type stays null, which marks the function as unusable.
  bool resolveSignature(FunctionDecl *F);
  static bool haveSameSignature(const FunctionDecl *A, const FunctionDecl *B);
  /// Resolves the signature and enters the function into namespace scope,
  /// so that bodies can call functions declared later in the file
  /// (spec §2: declaration order does not matter).
  void declareFunction(FunctionDecl *F);
  /// The same for a function declared inside class R.
  void declareMethod(RecordDecl *R, FunctionDecl *M);
  /// Resolves the constructors and the destructor of R.
  void declareConstructors(RecordDecl *R);
  /// Checks the member initializer list of a constructor, and that every
  /// member ends up with a value.
  void checkMemberInits(FunctionDecl *Ctor);
  /// Whether "T x;" works for class R: through its default constructor if
  /// it has constructors, otherwise if every member has a default.
  bool isDefaultConstructible(const RecordDecl *R) const;
  /// "T C::f() { }": matches the definition to the declaration inside C.
  void checkOutOfClassDefinition(FunctionDecl *F);
  /// Second pass.
  void checkFunctionBody(FunctionDecl *F);
  void checkLocalVar(VarDecl *V);

  void checkStmt(Stmt *S);
  void checkCompound(CompoundStmt *S, bool NewScope);
  /// Checks a condition and returns the expression to store back.
  Expr *checkCondition(Expr *Cond);

  /// True if control can never run off the end of S.
  static bool neverFallsThrough(const Stmt *S);

  //===--- Expressions (SemaExpr.cpp) -------------------------------------===//

  /// Computes and stores the type of E and of everything below it. Returns
  /// that type, or null if an error was reported.
  ///
  /// Hint is the type the context would like, if it has a preference. Only
  /// integer literals look at it: a literal has no type of its own and takes
  /// the hinted one (spec §1).
  QualType checkExpr(Expr *E, QualType Hint = {});

  QualType checkIntegerLiteral(IntegerLiteral *L, QualType Hint, bool Negated);
  QualType checkDeclRef(DeclRefExpr *E);
  QualType checkUnary(UnaryExpr *E, QualType Hint);
  QualType checkBinary(BinaryExpr *E, QualType Hint);
  QualType checkAssignment(BinaryExpr *E);
  QualType checkConditional(ConditionalExpr *E, QualType Hint);
  QualType checkCall(CallExpr *E);
  QualType checkSubscript(SubscriptExpr *E);
  QualType checkCast(CastExpr *E);
  QualType checkMember(MemberExpr *E);
  QualType checkThis(ThisExpr *E);
  /// Checks the left side of "o.m" or "p->m". Returns the class of the
  /// object and says whether the object is const and whether it is an
  /// lvalue; returns null after reporting an error.
  const RecordDecl *checkMemberObject(MemberExpr *E, QualType &Object,
                                      bool &ObjectIsLValue);
  /// Reports an error if the code being checked may not use a member with
  /// the given access.
  bool checkMemberAccess(const RecordDecl *R, const Decl *Member,
                         AccessSpecifier Access, llvm::SMLoc UseLoc);
  QualType checkInitList(InitListExpr *E);
  /// The part of checkInitList for a class with constructors: picks the
  /// constructor the values are passed to and converts them.
  bool checkConstructorCall(InitListExpr *E, const RecordDecl *R);
  /// How well E fits a parameter of type To: 0 for an exact match, 1 for a
  /// lossless widening, -1 if it cannot be passed (spec §6).
  int conversionRank(const Expr *E, QualType To) const;
  /// Whether using E to initialize an object copies an existing object,
  /// as opposed to building the new object directly ("T{...}", "f()").
  static bool requiresCopy(const Expr *E);
  /// Reports an error if a value of class type T cannot be copied.
  bool requireCopyable(QualType T, const Expr *E, const char *Action);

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
  /// Where a value is being converted to a declared type. These four places
  /// are the only ones with implicit conversions (spec §4.2).
  enum class ConversionSite { Initialization, Assignment, Argument, Return };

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

  //===--- Literals (Literals.cpp) ----------------------------------------===//

  /// Decodes the body of a character or string literal (the text between
  /// the quotes). Returns false after reporting an error.
  bool decodeLiteralBody(llvm::StringRef Body, llvm::SMLoc BodyLoc,
                         std::string &Out);

  void error(llvm::SMLoc Loc, const llvm::Twine &Msg,
             llvm::ArrayRef<llvm::SMRange> Ranges = {});
  void note(llvm::SMLoc Loc, const llvm::Twine &Msg);

  ASTContext &Ctx;
  DiagnosticEngine &Diags;
  /// The function whose body is being checked.
  FunctionDecl *CurFunction = nullptr;
  /// In-class declarations that already have an out-of-class definition.
  llvm::DenseSet<const FunctionDecl *> DefinedOutOfClass;
  /// How many loops enclose the current statement.
  unsigned LoopDepth = 0;
};

} // namespace kern

#endif
