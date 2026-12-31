#ifndef KERN_PARSE_PARSER_H
#define KERN_PARSE_PARSER_H

#include "ast/Decl.h"
#include "ast/Expr.h"
#include "ast/Stmt.h"
#include "ast/TypeRepr.h"
#include "lex/Token.h"
#include "llvm/ADT/ArrayRef.h"
#include "llvm/ADT/STLExtras.h"
#include "llvm/ADT/ScopeExit.h"
#include "llvm/ADT/SmallVector.h"
#include "llvm/ADT/StringMap.h"
#include "llvm/ADT/StringSet.h"
#include "llvm/ADT/Twine.h"
#include <optional>

namespace kern {

class ASTContext;
class DiagnosticEngine;

/// Maps a built-in type keyword (int32_t, char, auto, ...) to its type kind.
/// Returns nullopt for every other token.
std::optional<BuiltinTypeKind> getBuiltinTypeKind(tok::TokenKind Kind);

/// A hand-written recursive descent parser. It turns the token array into an
/// AST without resolving names or checking types; that is semantic analysis.
///
/// Every parse function returns null after reporting an error. The caller
/// either passes the null on or, at a statement or top-level declaration,
/// skips ahead to a point where parsing can safely resume.
///
/// The code is split by grammar area, the way clang splits its parser:
///   Parser.cpp     token cursor, error recovery, declarations, types
///   ParseStmt.cpp  statements
///   ParseExpr.cpp  expressions
class Parser {
public:
  /// Tokens must end with an eof token, as Lexer::lexAll guarantees.
  Parser(llvm::MutableArrayRef<Token> Tokens, ASTContext &Ctx,
         DiagnosticEngine &Diags);

  /// What a file declares, read before it is parsed: Kern has no order
  /// of declaration, so a type or a template may be used above where it is
  /// declared, and the parser has to know what the name is by then (spec
  /// §3.4). Each declaration is filed under the class it is in.
  struct DeclSkeleton {
    /// "Point", "List::Node": classes, enums and aliases.
    std::vector<std::string> Types;
    /// The names declared with "template<...>" in front, and functions
    /// with 'auto' among their parameters. The parser has to know them to
    /// read the '<' after one as the start of template arguments rather
    /// than as "less than". A class template is among the types as well,
    /// and a member template of a class a second time as ".name".
    std::vector<std::string> Templates;
    /// "struct Circle : Shape": the types declared in Shape are types of
    /// Circle too. Derived is the path of the class, Scope the path of the
    /// class it is declared in, Name the base as written, without the
    /// template arguments it may have.
    struct Base {
      std::string Derived, Scope, Name;
      bool Template = false;
    };
    std::vector<Base> Bases;
    /// "using geom::Point;" at namespace scope: what Name is depends on
    /// the other module.
    struct Using {
      std::string Qualifier, Name;
    };
    std::vector<Using> Usings;
    /// "namespace h = net::http;" at namespace scope.
    std::vector<NamespaceAlias> Aliases;

    void append(const DeclSkeleton &Other);
  };
  /// Past the "[[...]]" at I, if there are any.
  static size_t afterAttributes(llvm::ArrayRef<Token> Tokens, size_t I);
  /// Adds what Tokens declare to Out. A module made of several files skims
  /// them all into one skeleton.
  static void skimDeclarations(llvm::ArrayRef<Token> Tokens,
                               DeclSkeleton &Out);
  /// The type names and template names of a skeleton: those declared,
  /// and the member types each class gets from its bases.
  static void namesOf(const DeclSkeleton &S, llvm::StringSet<> &Types,
                      llvm::StringSet<> &Templates);
  /// The part of that which comes from other modules, for the file of this
  /// parser, whose declarations are S: what its using-declarations name,
  /// and the member types of the bases that are classes of other modules.
  /// addModuleTypeNames has said what those are. True if Types or
  /// Templates have changed; what is new is added to All, the skeleton
  /// of the whole module, too.
  bool addImportedNames(const DeclSkeleton &S, llvm::StringSet<> &Types,
                        llvm::StringSet<> &Templates, DeclSkeleton &All) const;
  /// The names after "std::" that the compiler itself provides, with or
  /// without "import std;". Every other one is a name of the module std.
  static bool isBuiltinStdName(llvm::StringRef Name) {
    return Name == "move" || Name == "forward" || findBuiltinFn(Name) ||
           findTypeTrait(Name);
  }
  /// Adds the names of those that the using-declarations of this parser's
  /// file, S, bring in: "using std::move;".
  void addUsedStdNames(const DeclSkeleton &S, llvm::StringSet<> &Names) const;
  /// Those of all the files of the module: each of them can say "move(x)".
  void setStdNames(const llvm::StringSet<> *Used) { UsedStdNames = Used; }
  /// The parser skims its own file; a module made of several files passes
  /// the names of all of them in.
  void addTypeNames(const llvm::StringSet<> &Names);
  void addTemplateNames(const llvm::StringSet<> &Names);
  void addModuleTemplateNames(llvm::StringRef Namespace,
                              const llvm::StringSet<> *Names) {
    ModuleTemplateNames[Namespace] = Names;
  }

  /// Tells the parser which classes "Namespace::Name" can refer to. Names
  /// has to stay alive while the parser runs.
  void addModuleTypeNames(llvm::StringRef Namespace,
                          const llvm::StringSet<> *Names) {
    ModuleTypeNames[Namespace] = Names;
  }

  /// Makes the parser step over function bodies instead of parsing them.
  /// A module that is up to date is only loaded for its declarations
  /// (spec §2.4), and the bodies are the bulk of the text.
  void setSkipBodies(bool Skip) { SkipBodies = Skip; }

  /// Parses the imports at the top of the file. The caller loads the
  /// modules they name before the rest of the file is parsed, because the
  /// parser has to know which of their names are types (spec §3.4).
  llvm::MutableArrayRef<ImportDecl> parseImports();
  /// The imports that the imported modules export, which hold here too.
  void addImpliedImports(llvm::ArrayRef<ImportDecl> Implied);
  /// Whether a module declaration of C++ comes next, which Kern does not
  /// have: "export module geom;".
  bool atModuleDeclaration() const;
  void rejectModuleDeclaration();

  /// Parses the whole file. Never returns null: declarations that failed to
  /// parse are simply missing from the result.
  TranslationUnit *parseTranslationUnit();

private:
  //===--- Token cursor ---------------------------------------------------===//

  const Token &cur() const { return Tokens[Index]; }
  /// The token N positions ahead, clamped to the final eof.
  const Token &peek(unsigned N = 1) const;
  /// Moves past the current token and returns it. Never moves past eof.
  Token consume();
  bool tryConsume(tok::TokenKind Kind);
  /// Consumes a token of the given kind, or reports "expected '<spelling>'
  /// <Context>". A missing ';' is reported right after the previous token,
  /// which is where the user has to add it.
  bool expect(tok::TokenKind Kind, const llvm::Twine &Context);

  void error(llvm::SMLoc Loc, const llvm::Twine &Msg);
  void errorAtCur(const llvm::Twine &Msg) { error(cur().getLocation(), Msg); }

  /// The range from Start to the end of the last consumed token.
  llvm::SMRange rangeFrom(llvm::SMLoc Start) const { return {Start, PrevEnd}; }

  //===--- Error recovery -------------------------------------------------===//

  /// Skips to just past the next ';', or stops in front of the '}' that
  /// closes the enclosing block, whichever comes first.
  void skipToStmtEnd();
  /// Skips to the start of the next top-level declaration.
  void skipToNextTopLevelDecl();

  //===--- Declarations and types (Parser.cpp) ----------------------------===//

  /// Decides whether a statement is a declaration or an expression.
  ///
  /// This is where C++'s grammar needs to know what a name means
  /// (spec §3.4): "Point p;" is a declaration and "point * p;" is a
  /// multiplication, and only knowing that Point is a type tells them apart.
  bool isStartOfDeclaration() const;

  /// Collects the name of every class in the file before parsing starts.
  /// Declaration order does not matter in Kern, so a type may be used above
  /// its definition, and the parser has to know it is a type by then.
  void prescanTypeNames();
  /// A declaration that brings in Name, at namespace scope or in the class
  /// being parsed: the names read ahead of parsing have to include it, as
  /// a type or a template. One they do not is a mistake of the compiler,
  /// reported as such rather than as a confusing parse error elsewhere.
  void checkSkimmed(llvm::SMLoc Loc, llvm::StringRef Name, bool Template);
  static bool isBuiltinStdName(const Token &Tok) {
    if (Tok.isNot(tok::identifier))
      return true; // reported where the name is read
    return isBuiltinStdName(Tok.getText());
  }
  bool isTypeName(const Token &Tok, bool IgnoreLocals = false) const {
    if (Tok.isNot(tok::identifier))
      return false;
    llvm::StringRef Name = Tok.getText();
    if (llvm::is_contained(TemplateParams, Name) ||
        isLocalTypeName(Name, IgnoreLocals))
      return true;
    // A parameter or local variable hides a class of the same name, as in
    // C++: "bool less(...)" inside a function that has a parameter "less".
    return (TypeNames.contains(Name) ||
            llvm::is_contained(ClassTypeNames, Name) ||
            (!UsedNamespaces.empty() && isUsedTypeName(Name))) &&
           (!isLocalName(Name) || IgnoreLocals);
  }
  /// The same for the modules of "using namespace geom;".
  bool isUsedTypeName(llvm::StringRef Name) const;
  /// The same for a name followed by "::", before which only types and
  /// namespaces count ([basic.lookup.qual.general]/1): a local variable S
  /// does not hide the class in "S::make()".
  bool isTypeNameBeforeColons(const Token &Tok, const Token &Next) const {
    return Next.is(tok::coloncolon) && isTypeName(Tok, /*IgnoreLocals=*/true);
  }
  /// Whether "Class::Member" is a type: an enum declared inside the
  /// class Class of the module Qualifier, or of this one if that is empty.
  bool isMemberTypeName(llvm::StringRef Qualifier, llvm::StringRef Class,
                        llvm::StringRef Member) const;
  /// In an expression, after a type: "::Kind" for each type declared
  /// inside the one before it. Name and Qualifier say what Type is.
  TypeRepr *parseMemberTypes(TypeRepr *Type, llvm::StringRef Qualifier,
                             llvm::StringRef Name, llvm::SMLoc Start);
  /// For as long as it lives, the types declared inside the class Name
  /// can be written on their own: the parser is inside the class, or
  /// inside a member function defined outside it.
  /// Name is the whole path of the class: "Outer::Inner".
  struct ClassScope {
    ClassScope(Parser &P, llvm::StringRef Name);
    ~ClassScope() {
      P.ClassTypeNames = std::move(Saved);
      P.ClassPath = std::move(SavedPath);
    }
    Parser &P;
    llvm::SmallVector<llvm::StringRef, 2> Saved;
    std::string SavedPath;
  };
  /// Whether Name, of the module Qualifier or of this one if that is
  /// empty, is a template.
  bool isTemplateName(llvm::StringRef Qualifier, llvm::StringRef Name) const;
  /// The number of tokens of the template arguments "<...>" that start
  /// Offset tokens ahead; 0 if what is there does not look like any.
  unsigned templateArgsLength(unsigned Offset) const;
  /// Parses "<T, U>" from the '<' on.
  bool parseTemplateArgs(llvm::SmallVectorImpl<TypeRepr *> &Args);
  /// One template argument: a type, or a value up to the first '>'.
  TypeRepr *parseTemplateArg();
  /// Whether the '(' at Offset, behind a type, starts the parameters of a
  /// function type, "R(A, B)", or "(*)" of a pointer to one, rather than
  /// the operand of a conversion, "T(x)".
  bool functionTypeFollows(unsigned Offset) const;
  /// "(A, B)" or "(*)(A, B)" behind the return type Return, which starts at
  /// Start.
  TypeRepr *parseFunctionTypeSuffix(TypeRepr *Return, llvm::SMLoc Start);
  /// A type where no name follows it, which can be written as one of a
  /// pointer to a function: "int32_t(*)(int32_t)".
  TypeRepr *parseTypeId(bool NeedsTypename = false);
  /// Whether a type is written as a pointer to a function.
  static bool isFunctionPointer(const TypeRepr *T);
  /// Whether the parameter being parsed can be "this S& self", and whether
  /// it was.
  bool ObjectParamAllowed = false, ObjectParamSeen = false;
  /// Skips "noexcept" and "noexcept(...)", which the lexer reported.
  void dropNoexcept();
  /// Where the name is in "(*name)", "(&name)" or "(name)" starting at
  /// Offset; 0 if that is not what is there.
  unsigned declaratorName(unsigned Offset) const;
  /// Reports a C++ declarator around a name, "int32_t (*fp)(int32_t)", and
  /// skips it. Returns the name, or the token here if there is none.
  Token rejectDeclarator();
  /// "int32_t[3] a": reports it and skips the brackets.
  bool rejectArrayAfterType();
  /// "= default_delete<T>" after the name of a template parameter, if it
  /// is there. False after an error.
  bool parseTemplateParamDefault(TemplateParam &P);
  /// Consumes the '>' that closes template arguments. The lexer has made
  /// one token of the ">>" in "vector<vector<T>>"; this takes it as two.
  bool consumeTemplateClose(const llvm::Twine &Context);
  /// Parses "template<typename T> ..." with the declaration behind it.
  Decl *parseTemplateDecl();
  /// "template struct Box<int32_t>;", with or without 'extern'.
  void rejectExplicitInstantiation(llvm::SMLoc Start);
  /// "<typename T, size_t N>" after 'template<': the parameters, as type
  /// names from where each is written. False after an error.
  /// Which of them can be packs, or go without a default, depends on what
  /// is declared, and the caller checks it: checkPacksDeducible for a
  /// function, checkParamOrder for anything but a partial specialization.
  bool parseTemplateParams(llvm::SMLoc Start,
                           llvm::SmallVectorImpl<TemplateParam> &Params,
                           llvm::SmallVectorImpl<llvm::StringRef> &TypeParams,
                           Expr *&ParamConstraints);
  /// Every argument can be written: a pack comes last, and behind a default
  /// all have one.
  bool checkParamOrder(llvm::SMLoc Start, llvm::ArrayRef<TemplateParam> Params);
  /// For a function template F: every parameter after a pack can be
  /// worked out from F's parameters or has a default.
  bool checkPacksDeducible(llvm::SMLoc Start,
                           llvm::ArrayRef<TemplateParam> Params,
                           const FunctionDecl *F, bool Lambda = false);
  /// "template<...> R f(...)" inside a class. ReadToEnd tells, after an
  /// error, whether the declaration was still read to its end.
  /// A TemplateDecl, or for "template<>" the specialization itself.
  Decl *parseMemberTemplate(AccessSpecifier Access, unsigned Index,
                            llvm::StringRef ClassName, bool &ReadToEnd);
  /// What follows "static constexpr" or "static constinit" in a class: a
  /// constant of the class, global like one at namespace scope (spec §3.3),
  /// or a variable of it, whose first value is known the same way.
  VarDecl *parseStaticDataMember(llvm::SMLoc Start, bool IsConstinit);
  /// D, a class or an alias, becomes a member with this access.
  Decl *markMember(Decl *D, AccessSpecifier Access);
  /// A static data member that is a template or a specialization of one,
  /// for the arguments in MemberSpecArgs, as wrapVariableTemplate keeps it.
  RecordDecl *wrapMemberVariable(VarDecl *V, bool IsSpecialization);
  /// What can be wrong with the parameters of a template once it is known
  /// what the template is.
  bool checkTemplateHead(llvm::SMLoc Start,
                         llvm::ArrayRef<TemplateParam> Params,
                         const Decl *Pattern);
  /// Makes the template a function with 'auto' parameters is: Params and
  /// Requires as written in front, then the invented parameters from
  /// FirstInvented on, then the function's own requires-clause.
  Decl *wrapInventedParams(FunctionDecl *F,
                           llvm::SmallVectorImpl<TemplateParam> &Params,
                           Expr *Requires, size_t FirstInvented,
                           llvm::SMLoc Start);
  /// A call of one of the memory functions the compiler provides, from
  /// the name on: "allocate<T>(n)" after "std::".
  Expr *parseBuiltinCall(llvm::SMLoc Start);
  Expr *parseTypeTrait(llvm::SMLoc Start);
  Expr *parseRequiresExpr();
  /// "[captures](params) mutable -> T { body }", at the '['.
  Expr *parseLambda();
  /// One entry of a capture list. False after an error.
  Expr *parseCaptureInitializer();
  bool checkFoldOperand(const Expr *E);
  bool parseLambdaCapture(llvm::SmallVectorImpl<LambdaCapture> &Captures);

  /// While the body of a lambda is parsed: the names it uses that are not
  /// declared inside it, from which semantic analysis works out what it
  /// captures (LambdaExpr::getUses).
  struct OpenLambda {
    explicit OpenLambda(size_t LocalsBase) : LocalsBase(LocalsBase) {}
    /// Where its names start in LambdaLocals.
    size_t LocalsBase;
    llvm::SmallVector<NameUse, 8> Uses;
    llvm::SmallVector<EnumeratorExpr *, 1> QualifiedUses;
    llvm::SMLoc ThisUse;
    /// While a class declared in its body is parsed: the class can say what
    /// the variables around it are, but not use them, so it is no reason to
    /// capture one.
    bool InLocalClass = false;
  };
  llvm::SmallVector<OpenLambda, 2> OpenLambdas;
  /// In the operand of decltype or sizeof, or the body of a
  /// requires-expression (NameUse::Unevaluated).
  bool InUnevaluated = false;
  /// The names declared inside the open lambdas that are in scope,
  /// innermost last.
  llvm::SmallVector<llvm::StringRef, 16> LambdaLocals;
  /// Where an open lambda declares Name, counted from 1 in LambdaLocals; 0
  /// if none does.
  size_t localDepth(llvm::StringRef Name) const {
    for (size_t I = LambdaLocals.size(); I-- > 0;)
      if (LambdaLocals[I] == Name)
        return I + 1;
    return 0;
  }
  /// "xs..." inside the open lambdas (NameUse::Expanded).
  void noteExpanded(llvm::StringRef Name);
  /// A use of a plain name in an expression, or in a capture list.
  void noteNameUse(llvm::StringRef Name, llvm::SMRange Range);
  /// "&name" inside the open lambdas: marks the use of name from outside
  /// (NameUse::AddressTaken).
  void noteAddressTaken(llvm::StringRef Name);
  void noteThisUse(llvm::SMLoc Loc);
  /// "A::m" (LambdaExpr::getQualifiedUses). Returns E.
  EnumeratorExpr *noteQualifiedUse(EnumeratorExpr *E);
  void noteLocalName(llvm::StringRef Name) {
    LocalNames.push_back(Name);
    if (!OpenLambdas.empty())
      LambdaLocals.push_back(Name);
  }
  /// For a statement with its own scope: forgets the names declared in it
  /// when it ends.
  auto lambdaScope() {
    return llvm::scope_exit(
        [this, Size = LambdaLocals.size(), Locals = LocalNames.size(),
         Types = LocalTypeNames.size(), Aliases = NamespaceAliases.size(),
         Usings = LocalUsings.size(), Used = UsedNamespaces.size()] {
          NamespaceAliases.resize(Aliases);
          LocalUsings.resize(Usings);
          UsedNamespaces.resize(Used);
          LambdaLocals.truncate(Size);
          LocalTypeNames.truncate(Types);
          LocalNames.truncate(Locals);
        });
  }
  /// "namespace h = net::http;", those of the file and of the blocks
  /// around, innermost last. "h::" is replaced where a name is read.
  llvm::SmallVector<NamespaceAlias, 1> NamespaceAliases;
  /// How many of them were there when the block began.
  size_t BlockAliases = 0;
  /// The first part of a qualifier with the alias it may be replaced.
  llvm::StringRef expandAlias(llvm::StringRef First) const;
  /// The same for the beginning of "h::Request".
  std::string expandPath(llvm::StringRef Path) const;
  /// "using geom::Point;" in the blocks around, innermost last.
  struct LocalUsing {
    llvm::StringRef Qualifier, Name;
  };
  llvm::SmallVector<LocalUsing, 1> LocalUsings;
  const LocalUsing *findLocalUsing(llvm::StringRef Name) const;
  /// "using namespace geom;" in the blocks around.
  llvm::SmallVector<llvm::StringRef, 1> UsedNamespaces;
  const llvm::StringSet<> *UsedStdNames = nullptr;
  /// Whether "std::" stands I tokens on, also as an alias.
  bool atStd(unsigned I = 0) const {
    return peek(I).is(tok::identifier) && peek(I + 1).is(tok::coloncolon) &&
           expandAlias(peek(I).getText()) == "std";
  }
  /// Whether the name I tokens on is one of std that the compiler
  /// provides, written without "std::" after a using-declaration.
  bool isUsedStdName(unsigned I = 0) const;
  /// Reports Name, one of those, if the module has a concept or a variable
  /// template of that name and only "using namespace std;" speaks for the
  /// other one.
  void rejectTwoMeanings(const Token &Name);
  /// Those that are functions.
  static bool isStdFunctionName(llvm::StringRef Name) {
    return Name == "move" || Name == "forward" || findBuiltinFn(Name);
  }
  /// The parameters and local variables in scope where the parser is. A
  /// name among them is not a template: "count < n" compares, also where
  /// a function template "count" is visible, as in C++.
  llvm::SmallVector<llvm::StringRef, 16> LocalNames;
  bool isLocalName(llvm::StringRef Name) const {
    return llvm::is_contained(LocalNames, Name);
  }
  /// How many lambdas the function being parsed has, nested ones too.
  unsigned NumLambdas = 0;
  /// What follows "requires" in front of a declaration.
  Expr *parseConstraintClause();
  Decl *parseConcept(llvm::SMLoc Start, llvm::ArrayRef<TemplateParam> Params);

  /// Whether Name, "a::b", is that of a module the file imports or the
  /// beginning of one.
  bool isPartOfModuleName(llvm::StringRef Name) const;

  /// "net::http::get": a name with the module it comes from in front.
  struct QualifiedName {
    std::string Qualifier; // "net::http"
    Token Name;
    unsigned NumTokens = 0;
    /// Whether the name is a class of that module.
    bool IsType = false;
    /// Whether this file can name the module at all.
    bool ModuleKnown = false;
  };
  /// Looks at the tokens from Offset on. Returns false if they are not of
  /// the form "a::b::name".
  bool peekQualifiedName(QualifiedName &Out, unsigned Offset = 0) const;
  /// Reports that the module of Q, which is known, has no type Q.Name.
  void reportNotAType(const QualifiedName &Q);
  /// The number of tokens of the type name Offset tokens after the
  /// cursor, "int32_t", "Point" or "geom::Point"; 0 if there is none.
  unsigned typeNameLength(unsigned Offset = 0) const;
  /// At a '(': the number of tokens of "(T)" if it starts a C-style cast,
  /// otherwise 0.
  unsigned cStyleCastLength() const;
  /// Reports the cast and parses it.
  Expr *parseCStyleCast();
  /// Parses a value written as a type followed by its arguments, "T{...}"
  /// or "T(...)", once the type name has been consumed.
  Expr *parseValueOfType(TypeRepr *Type, llvm::SMLoc Start,
                         const llvm::Twine &TypeName);
  /// Whether Tok can begin a type: a built-in type keyword or a class name.
  bool isTypeStart(const Token &Tok) const;
  /// The number of tokens of "decltype(...)" at Offset, or 0.
  unsigned decltypeLength(unsigned Offset) const;
  /// What may follow the name of a type: "*", "* const", "&", "&&".
  TypeRepr *parseTypeSuffix(TypeRepr *T, llvm::SMLoc Start);

  RecordDecl *parseRecordDecl(bool IsSpecialization = false);
  /// Parses one data member or member function. Index is the position a
  /// data member would get among the fields.
  /// "friend class X;", "friend X;" and friend functions. Returns the
  /// function, or null for a class, which goes into Types.
  Decl *parseFriend(llvm::StringRef ClassName,
                    llvm::SmallVectorImpl<RecordDecl::FriendType> &Types);
  /// Whether the 'template' here begins "template <...> friend ...".
  bool isTemplateFriend() const;
  /// "friend R C::f(...);": parses "C::f(...)" and puts C in FriendOf.
  /// Type is null for "C::C(...)", "C::~C()" and "C::operator T()".
  FunctionDecl *parseFriendMember(llvm::SMLoc Start, TypeRepr *Type);
  /// "friend void f<Args>(...);" was read as F: whether it can name one
  /// instance of a function template.
  bool checkFriendInstance(FunctionDecl *F, llvm::ArrayRef<TypeRepr *> Args);
  /// Whether "C::" with a class C comes next and, for Type, one of the
  /// functions that are written without a return type.
  bool atFriendMember(bool HasType) const;
  /// Between 'friend' and the end of the declaration.
  bool AtFriend = false;
  /// The C of the last "friend R C::f(...);"; null for another friend.
  TypeRepr *FriendOf = nullptr;
  /// What a friend function cannot be: static, virtual, '= default', and
  /// const if it is no member of another class. Marks F a friend if it is
  /// none.
  bool checkFriendFunction(llvm::SMLoc FriendLoc, FunctionDecl *F);
  void parseTemplateFriend(
      llvm::SmallVectorImpl<RecordDecl::FriendTemplateName> &Out);
  RecordDecl *parseAnonymousUnion(AccessSpecifier Access);
  FieldDecl *createUnionMember(RecordDecl *Union, AccessSpecifier Access,
                               unsigned Index);
  Decl *parseMember(AccessSpecifier Access, unsigned Index,
                    llvm::StringRef ClassName);

  Decl *parseTopLevelDecl();
  /// A top-level declaration after its optional 'export'.
  Decl *parseDeclAfterExport();
  /// The class a variable template is kept as (RecordDecl::
  /// isVariableTemplate), around the variable V.
  RecordDecl *wrapVariableTemplate(VarDecl *V, llvm::StringRef Qualifier,
                                   llvm::ArrayRef<TypeRepr *> SpecArgs,
                                   bool IsSpecialization);
  /// IsMember allows the 'const' qualifier after the parameter list. For an
  /// operator function Name is the 'operator' keyword, which gives the
  /// location, and OperatorName is the name of the function.
  FunctionDecl *parseFunctionAfterName(llvm::SMLoc Start, TypeRepr *ReturnType,
                                       Token Name, bool IsExternC,
                                       bool IsMember,
                                       llvm::StringRef OperatorName = {},
                                       bool OutOfClass = false);
  /// Parses "operator T() ...", starting at the keyword. OutOfClass:
  /// "C::operator T() ...".
  FunctionDecl *parseConversionOperator(llvm::SMLoc Start, bool OutOfClass);
  /// Parses "operator+", "operator[]" and so on, starting at the keyword,
  /// and returns the name of the function: the same text without spaces.
  /// Returns an empty string after reporting an error. TypeName is what to
  /// say about "operator T", a conversion operator.
  llvm::StringRef parseOperatorName(
      const char *TypeName =
          "a conversion operator is written without a return type in front: "
          "'operator T() const { ... }'");
  /// Parses a constructor or destructor from its name on: "C(...)" or
  /// "~C()". Name is the class name token, already consumed.
  /// OutOfClass: "C::C(...)", which cannot be a template.
  /// "override", "final" and "= 0" behind the parameters of a member
  /// function (spec §5.7).
  bool parseVirtSpecifiers(bool &IsOverride, bool &IsFinal, bool &IsPure);
  FunctionDecl *parseConstructorOrDestructor(llvm::SMLoc Start, Token Name,
                                             bool IsDestructor,
                                             bool OutOfClass = false);
  /// Parses the "{ ... }" of a function, or steps over it (setSkipBodies)
  /// and returns an empty body.
  CompoundStmt *parseFunctionBody();
  ParamDecl *parseParam();
  /// Reports a parameter without a default argument after one with.
  bool checkDefaultArgOrder(llvm::ArrayRef<ParamDecl *> Params);
  /// Parses a whole variable declaration including the ';'.
  VarDecl *parseVarDecl(bool InForInit = false);
  /// The rest of a variable declaration once its name has been consumed.
  VarDecl *parseVarDeclAfterName(llvm::SMLoc Start, bool IsConstexpr,
                                 TypeRepr *Type, Token Name, bool InForInit,
                                 bool IsStatic = false);
  /// NeedsTypename: something else than a type could stand here, so in
  /// "T::Kind", with a T that the parser has not seen the members of, Kind is
  /// one only after 'typename' ([temp.res.general]/4).
  TypeRepr *parseType(bool NeedsTypename = false);
  /// Set while reading the class in "using Base::f;": the type ends
  /// before "::f", which is a member that is not a type.
  bool TypeBeforeMember = false;
  /// In a template argument: '>' (and '>>', '>=') ends the value instead
  /// of being an operator, as in C++ ([temp.names]/4). Parentheses,
  /// brackets and braces start an expression where it is one again.
  bool GreaterEndsValue = false;
  /// "using Base::f;" in a class, at 'using'.
  UsingMember *parseMemberUsing(AccessSpecifier Access);
  /// Set by 'typename' in an expression until the type behind it is read.
  bool ExprTypename = false;

  //===--- Statements (ParseStmt.cpp) -------------------------------------===//

  Stmt *parseStatement();
  CompoundStmt *parseCompoundStmt();
  Stmt *parseIfStmt();
  Stmt *parseIfHeaderAndBranches();
  /// After a statement "word (...)" at token First failed: if the error
  /// was inside the parentheses, which open at token Open, the whole
  /// statement is left out, body and all. The header has ';'s of its own,
  /// which end no statement, and the body uses names the header would
  /// have declared. Null, moving nothing, if the error was elsewhere.
  Stmt *leaveOutStatement(size_t First, size_t Open);
  /// Whether there is a ';' between here and the ')' that closes the
  /// header of the statement, outside of any brackets.
  bool headerHasSemi() const;
  /// The "init;" of "if (init; cond)", "switch (init; value)" and
  /// "for (init; T x : range)": a declaration, an expression or nothing,
  /// with the ';'. False after an error.
  bool parseInitStatement(Stmt *&Init, const char *Before);
  /// "[[likely]]" and the like in front of a statement or a label: an
  /// error for each, and they are passed over. "[[fallthrough]]" is not
  /// one of them. Returns whether there were any.
  bool rejectAttributes();
  /// Reads "[[likely]]" and "[[unlikely]]" into Hint. The caller is in front
  /// of a statement or a label that can have one.
  void parseLikelihood(Likelihood &Hint);
  /// Whether "[[likely]] case" or the like is ahead: it belongs to the label.
  bool atLikelyLabel() const;
  Stmt *parseIfConsteval(llvm::SMLoc Start);
  /// "consteval" where "constexpr" would go: an error, then taken as
  /// "constexpr".
  bool tryConsumeConsteval();
  Stmt *parseStaticAssert();
  /// Consumes '(' '[' or '{' and everything up to the bracket that closes
  /// it.
  void skipBalanced();
  /// At the 'try' of "f() try { } catch (E e) { }", a function whose body
  /// catches exceptions: skips the word, so that the body is parsed.
  /// Returns whether it was there; skipHandlers goes over what follows.
  bool skipFunctionTry();
  void skipHandlers();
  /// After E, where C++ could go on with the comma operator: "a, b" is an
  /// error that says what to write Instead, and goes on as b, whose value
  /// it is in C++. Null if b cannot be read.
  Expr *rejectComma(Expr *E, const char *Instead);
  /// Whether the '[' here starts the names of a structured binding rather
  /// than the size of an array.
  bool isBindingList() const;
  /// "[a, b]" after the type of a structured binding ([dcl.struct.bind]):
  /// the names, and the whole of it as a token that stands for the name
  /// of the variable. False after an error, with nothing to go on with.
  bool parseBindingNames(llvm::SmallVectorImpl<Token> &Names, Token &All);
  /// The rest of a structured binding, after its type.
  VarDecl *parseBinding(llvm::SMLoc Start, TypeRepr *Type, bool InForInit,
                        bool IsStatic, bool IsConstexpr, bool IsConstinit);
  /// The variable of a structured binding, with its names.
  VarDecl *makeBinding(llvm::SMLoc Start, TypeRepr *Type, const Token &All,
                       llvm::ArrayRef<Token> Names, VarDecl::InitStyle Style,
                       llvm::ArrayRef<Expr *> Args, bool Invalid);
  void addBindingNames(VarDecl *V, llvm::ArrayRef<Token> Names);
  /// Where a structured binding cannot be: reports it if there is one.
  bool rejectBinding(const char *Why);
  /// V, marked as a declaration the parser reported an error in.
  VarDecl *invalidVar(VarDecl *V);
  Stmt *parseWhileStmt();
  Stmt *parseWhileHeaderAndBody();
  /// "if (bool b = f())", "while (T x = next())": a variable declared in
  /// the condition, which Kern does not have. Reports it and returns the
  /// variable (invalid, so its uses are quiet), with the tokens up to the
  /// ')' consumed; null, consuming nothing, if this is no such thing.
  VarDecl *parseConditionDeclaration(llvm::StringRef Keyword);
  Stmt *parseSwitchStmt();
  Stmt *parseSwitchHeaderAndBody();
  Stmt *parseUsingEnum();
  /// "using geom::area;" and "using namespace geom;"
  UsingDecl *parseUsingDecl(bool Local);
  Stmt *parseUsingNamespace();
  /// "namespace h = net::http;". False after an error, with nothing
  /// consumed behind it.
  bool parseNamespaceAlias(bool Local);
  /// The module path at the cursor, "h::client", with an alias replaced.
  /// Empty after an error: there is none, or it is no module this file
  /// imports. A part of the path of one will do if PartWillDo.
  std::string parseModulePath(const char *After, bool PartWillDo);
  void errorNotImported(llvm::StringRef Path, llvm::SMLoc Loc,
                        bool InAlias = false);
  Stmt *parseDoStmt();
  Stmt *parseForStmt();
  Stmt *parseForLoop();
  Stmt *parseRangeFor(llvm::SMLoc Start, Stmt *Init, VarDecl *LoopVar);
  Stmt *parseReturnStmt();
  /// An expression used as a condition. Rejects a bare assignment (spec §7.1).
  Expr *parseCondition();

  //===--- Expressions (ParseExpr.cpp) ------------------------------------===//

  Expr *parseExpression();
  Expr *parseAssignment();
  Expr *parseBinary(unsigned MinPrec);
  /// A conditional expression whose '>' ends it: a template argument.
  Expr *parseTemplateValue();
  Expr *parseUnary();
  Expr *parsePostfix(Expr *Base);
  Expr *parsePrimary();
  Expr *parseQualifiedPrimary(const QualifiedName &Q, llvm::SMLoc Start);
  Expr *parseNamedCast(CastKind Kind);
  /// Parses "a, b, ...}" after the opening brace of an initializer list.
  /// InBracedList: the elements of "= {...}", which can be "{...}" too.
  bool parseInitListArgs(llvm::SmallVectorImpl<Expr *> &Args,
                         bool InBracedList = false);
  /// "{1, 2, 3}" after the '=' of a declaration. The current token is the
  /// '{'.
  Expr *parseBracedList();
  /// Parses "{a, b, ...}" after a type, giving T{a, b, ...}.
  Expr *parseInitList(TypeRepr *Type, llvm::SMLoc Start);
  /// Parses "arg, arg, ...)" after the opening parenthesis of a call.
  bool parseCallArgs(llvm::SmallVectorImpl<Expr *> &Args);

  /// Not const: orderSpecifiers puts "const static" in one order.
  llvm::MutableArrayRef<Token> Tokens;
  llvm::StringSet<> TypeNames;
  /// The classes of the modules this file can name, by namespace.
  llvm::StringMap<const llvm::StringSet<> *> ModuleTypeNames;
  llvm::StringSet<> TemplateNames;
  llvm::StringMap<const llvm::StringSet<> *> ModuleTemplateNames;
  /// Whether a member written "o.name" can be a member function template:
  /// a template of this name is declared in some module this file sees.
  bool isMemberTemplateName(llvm::StringRef Name) const;
  /// Whether any template this file can see has this name.
  bool isAnyTemplateName(llvm::StringRef Name) const;
  /// The data members of the classes around that have the name of a
  /// template: in "x < y" in a member function x is the member, which may
  /// be declared further down.
  llvm::SmallVector<llvm::StringRef, 2> MemberNames;
  /// Adds those of the class whose body begins here.
  void noteDataMembers();
  /// The parameters of the template being parsed. They are type names.
  llvm::SmallVector<llvm::StringRef, 2> TemplateParams;
  /// The enums declared in the blocks being parsed, innermost last. A
  /// block forgets its own when it ends.
  struct LocalType {
    llvm::StringRef Name;
    /// How many LocalNames there were: a variable of the same name declared
    /// after the type, in a block inside, hides it.
    size_t Before;
    /// For a class: what the types declared inside it are filed under in
    /// TypeNames, as "Outer::Inner" is. Two functions can each have a class
    /// of one name, so its place is part of this.
    std::string Path;
  };
  llvm::SmallVector<LocalType, 2> LocalTypeNames;
  /// "Point::Kind" with Point a class of the function being parsed: the
  /// same with the path of the class. Else Name as it is.
  std::string localTypePath(llvm::StringRef Name) const;
  bool isLocalTypeName(llvm::StringRef Name, bool IgnoreLocals = false) const {
    for (const LocalType &T : llvm::reverse(LocalTypeNames))
      if (T.Name == Name)
        return IgnoreLocals ||
               !llvm::is_contained(
                   llvm::drop_begin(LocalNames,
                                    std::min(T.Before, LocalNames.size())),
                   Name);
    return false;
  }
  void noteLocalType(llvm::StringRef Name, std::string Path = {}) {
    LocalTypeNames.push_back({Name, LocalNames.size(), std::move(Path)});
  }
  /// The types declared inside the class being parsed and the classes
  /// around it (ClassScope).
  llvm::SmallVector<llvm::StringRef, 2> ClassTypeNames;
  /// The class being parsed, with the classes it is declared inside:
  /// "Outer::Inner". Empty outside a class.
  std::string ClassPath;
  /// Whether the declaration being parsed is what a template describes.
  bool InTemplate = false;
  /// After "template<>" in front of a variable: the specialization of a
  /// variable template.
  bool InVariableSpecialization = false;
  /// The arguments written after the name of the static data member that was
  /// read last, if there were any: "fits<U*>".
  std::optional<llvm::SmallVector<TypeRepr *, 2>> MemberSpecArgs;
  /// Set when a declaration was read to its end but is rejected, so that
  /// there is nothing left of it to skip.
  bool RejectedWhole = false;
  /// Between the braces of "export { ... }", which Kern does not have.
  bool InExportBlock = false;
  /// Whether it is the function a member template describes: its 'auto'
  /// parameters go to that template.
  bool InMemberTemplate = false;
  /// The parameters of the class template whose members are being parsed:
  /// a member template cannot reuse their names.
  llvm::ArrayRef<TemplateParam> EnclosingParams;
  /// Reports a declaration inside a template that reuses the name of one
  /// of its parameters: "template<typename T> struct S { int32_t T; };",
  /// as C++ does ([temp.local]/6).
  void rejectTemplateParamName(llvm::StringRef Name, llvm::SMLoc Loc);
  /// The parameter packs of the template being parsed: "typename... Ts"
  /// and the function parameters "Ts... args".
  struct PackName {
    llvm::StringRef Name;
    /// "args" rather than "Ts". It is used only in expressions, and code
    /// inside can declare a variable of that name, so that not every token
    /// that spells it is a use.
    bool IsVariable = false;
  };
  llvm::SmallVector<PackName, 2> PackNames;
  /// What Name is among them, or null.
  const PackName *findPackName(llvm::StringRef Name) const {
    for (const PackName &P : llvm::reverse(PackNames))
      if (P.Name == Name)
        return &P;
    return nullptr;
  }
  /// Every use of one of those names read so far that no "..." has
  /// claimed yet. An expansion takes the ones read since its pattern
  /// began (takePackUses), so that it knows which packs it expands and
  /// an expansion around it does not see them.
  ///
  /// A pack can also be a member of a class, "Ts... elems;", used as
  /// "elems" inside the class and as "t.elems" anywhere. The parser
  /// cannot tell which names those are, so every other name and every
  /// member access is kept as a candidate for semantic analysis.
  ///
  /// The body of a lambda is part of the pattern around the lambda, as in
  /// C++: "([&] { f(xs); }(), ...)". Only what the lambda declares itself
  /// means nothing out there.
  struct PackUse {
    llvm::StringRef Name;
    Expr *Candidate = nullptr;
    /// The largest localDepth of the names in it.
    size_t Depth = 0;
  };
  llvm::SmallVector<PackUse, 8> PackUses;
  /// The largest localDepth of the names read so far in the operand being
  /// parsed (parsePostfix).
  size_t DeepestLocal = 0;
  /// Takes back the use of a pack just read, "xs" in "xs...[0]".
  void dropPackUse(llvm::StringRef Name);
  /// The names since Mark; the candidates go to TakenCandidates.
  llvm::ArrayRef<llvm::StringRef> takePackUses(size_t Mark);
  llvm::ArrayRef<Expr *> TakenCandidates;
  /// Reports a '...' whose pattern names no pack, and has nothing in it
  /// that could be a member pack either.
  bool checkNamesPack(llvm::ArrayRef<llvm::StringRef> Packs,
                      llvm::SMLoc Ellipsis, bool MembersToo = true);
  /// One of a list of values: an expression, with "..." behind it if it
  /// is expanded.
  Expr *parseArgument();
  /// "operator()<int32_t>" after "f." or "f->".
  MemberExpr *parseMemberOperator(Expr *Object, bool IsArrow, llvm::SMLoc Start,
                                  bool SaysTemplate = false);
  /// "Key auto x" or "auto x" as a function parameter stands for a
  /// template parameter that has no name in the source (spec §8.7).
  struct InventedParam {
    llvm::StringRef Name;
    /// "Key<name>", null for a plain 'auto'.
    Expr *Constraint;
    /// "auto... xs": any number of arguments, each of its own type.
    bool IsPack;
  };
  /// Those of the function being parsed.
  llvm::SmallVector<InventedParam, 2> InventedParams;
  /// Why 'auto' cannot be a parameter type where the parser is. Null
  /// where it can: in the parameters of a function at namespace scope.
  /// "constexpr" was written in front of the function being parsed.
  bool PendingConstexpr = false;
  /// "consteval" was written: the function that follows is consteval
  /// (PendingConstexpr is set too). Where, for the error when what
  /// follows is a variable.
  bool PendingConsteval = false;
  llvm::SMLoc ConstevalLoc;
  /// After the declaration of a variable: 'consteval' is for functions.
  void rejectConstevalVariable();
  /// "constexpr struct S { ... };": reports the specifier, which C++
  /// allows only on variables and functions, and drops it, so that the
  /// class is declared all the same. Returns whether there was one.
  bool dropSpecifierOnType();
  /// Whether the tokens from the cursor on, a type and then a name and
  /// '(', declare a function; "static constexpr" can start either.
  bool declaresFunctionAhead();
  /// Whether a data member follows: a type and a name, then '=', '{' or
  /// ';'.
  bool declaresDataMemberAhead();
  /// At the ':' of "uint32_t flags : 3;", which Kern does not have: says
  /// so and reads the width. False if that fails.
  bool rejectBitField();
  /// Parses "[[name, name("why")]] [[name]]...". One that is not known, or
  /// not written the way it has to be, is reported and left out.
  DeclAttributes parseAttributes();
  bool parseAttribute(DeclAttributes &A);
  /// What is wrong with an attribute called Name where none of the known
  /// ones of a declaration is written.
  std::string describeOtherAttribute(llvm::StringRef Name) const;
  /// Those behind 'struct', 'enum class' or the name of an alias or of a
  /// name of an enum: Of says which, for the last two, which have no
  /// '[[nodiscard]]'.
  DeclAttributes parseTypeAttributes(const char *Of = nullptr);
  /// Reports attributes written in front of a class, an enum or an alias,
  /// whose place is further in.
  void rejectAttributesOfType(DeclAttributes &A);
  void setAttributes(Decl *D, const DeclAttributes &A);
  /// 'using' that is neither an alias nor in a class.
  void rejectNamespaceUsing();
  bool atUsingDecl() const;
  /// Gives D the attributes written in front of it. One that D cannot have is
  /// reported and left out.
  void applyAttributes(Decl *D, DeclAttributes A);
  /// What follows the attributes of a declaration at namespace scope and of
  /// a member. Start is where the whole declaration begins.
  Decl *parseDeclAfterAttributes(llvm::SMLoc Start);
  Decl *parseMemberAfterAttributes(llvm::SMLoc Start, size_t StartIndex,
                                   AccessSpecifier Access, unsigned Index,
                                   llvm::StringRef ClassName);
  const char *NoAutoParams =
      "'auto' as a parameter type makes a function a template, which this "
      "one cannot be";
  /// What parseType reads the next 'auto' as: the name of an invented
  /// template parameter. Empty for 'auto' itself.
  llvm::StringRef AutoName;
  bool AutoIsConst = false;
  /// The name of a concept in front of a template parameter or of 'auto'.
  struct ConceptName {
    llvm::StringRef Qualifier, Name;
    llvm::SmallVector<TypeRepr *, 2> Args;
    llvm::SMLoc Start;
    llvm::SMRange Range;
  };
  /// "using Name = type;", at 'using'. Local: in a function, where it is
  /// a name of the block.
  Decl *parseAlias(bool Local = false);
  /// The same as a statement.
  Stmt *parseLocalAlias();
  /// How many tokens at Offset are "C auto", "C<A> decltype(auto)": a
  /// placeholder with a concept in front. 0 if they are not.
  unsigned constrainedAutoLength(unsigned Offset) const;
  /// The specifiers in front of a declaration can come in any order in
  /// C++: "const static", "constinit static". Puts those here in the order
  /// the parser reads them; one that is written twice is an error.
  /// One behind the type, "int32_t static x", is an error too.
  void orderSpecifiers();
  /// "struct R r", "enum E e": C++'s other way of naming a type. Reports
  /// the keyword and goes past it; false if this is not one.
  bool dropElaborated();
  /// "mutable", "virtual", "implicit" and "extern" in front of something
  /// that is not a member of a class. What names it: "a parameter".
  void rejectMemberSpecifiers(const char *What);
  /// Local: in a function, where it is a name of the block.
  Decl *parseEnum(bool Local = false);
  /// "struct Point { ... };" in a function.
  Stmt *parseLocalClass();
  Stmt *parseLocalUnion();
  /// Runs Parse, which reads a class in a function: its code is not code of
  /// the function or of the lambdas around it.
  RecordDecl *insideLocalClass(llvm::function_ref<RecordDecl *()> Parse);
  /// Reports what such a class, or one inside it, cannot have, and drops it.
  void rejectLocalMembers(RecordDecl *R);
  /// After a type in an expression: "::Name" makes it a name of an enum.
  Expr *parseEnumerator(TypeRepr *Type, llvm::SMLoc Start);
  /// How many tokens at Offset name a concept: "Key", "ds::Key",
  /// "Convertible<int32_t>". Zero if they do not look like one.
  unsigned conceptNameLength(unsigned Offset) const;
  bool parseConceptName(ConceptName &Out);
  /// "Name<Param, Args...>"
  Expr *makeConceptCheck(const ConceptName &C, llvm::StringRef Param);
  Expr *makeConceptCheck(const ConceptName &C, TypeRepr *Asked);
  /// What a concept in front of template parameter P requires: "C<T>", for
  /// "C auto V" "C<decltype(V)>", for a pack "(C<Ts> && ...)".
  Expr *makeParamConstraint(const ConceptName &C, const TemplateParam &P);
  /// "(Check && ...)"
  Expr *makeForEach(Expr *Check, llvm::StringRef Pack);
  /// A && B, either of which may be null.
  Expr *makeConjunction(Expr *A, Expr *B);
  /// Set when the first half of a ">>" token has closed template
  /// arguments and the second half is still to be consumed.
  bool GreaterPending = false;
  llvm::MutableArrayRef<ImportDecl> Imports;
  /// How many local variables the function being parsed has declared so
  /// far.
  unsigned NumLocals = 0;
  bool ImportsParsed = false;
  bool SkipBodies = false;
  size_t Index = 0;
  /// How many statements were left out because of an error. The error may
  /// have been counted before the function that has it: removed keywords
  /// are reported while the file is read.
  unsigned NumDropped = 0;
  /// The identifiers among the tokens [Begin, Index) are written in code
  /// that other modules compile (TranslationUnit::getTravellingNames).
  void noteTravellingNames(size_t Begin);
  std::vector<llvm::StringRef> TravellingNames;
  /// End of the most recently consumed token.
  llvm::SMLoc PrevEnd;
  ASTContext &Ctx;
  DiagnosticEngine &Diags;
};

} // namespace kern

#endif
