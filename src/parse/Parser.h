#ifndef KERN_PARSE_PARSER_H
#define KERN_PARSE_PARSER_H

#include "ast/Decl.h"
#include "ast/Expr.h"
#include "ast/Stmt.h"
#include "ast/TypeRepr.h"
#include "lex/Token.h"
#include "llvm/ADT/ArrayRef.h"
#include "llvm/ADT/SmallVector.h"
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
  Parser(llvm::ArrayRef<Token> Tokens, ASTContext &Ctx,
         DiagnosticEngine &Diags);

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
  bool isTypeName(const Token &Tok) const {
    return Tok.is(tok::identifier) && TypeNames.contains(Tok.getText());
  }
  /// Whether Tok can begin a type: a built-in type keyword or a class name.
  bool isTypeStart(const Token &Tok) const;

  RecordDecl *parseRecordDecl();
  /// Parses one data member or member function. Index is the position a
  /// data member would get among the fields.
  Decl *parseMember(AccessSpecifier Access, unsigned Index,
                    llvm::StringRef ClassName);

  Decl *parseTopLevelDecl();
  /// IsMember allows the 'const' qualifier after the parameter list. For an
  /// operator function Name is the 'operator' keyword, which gives the
  /// location, and OperatorName is the name of the function.
  FunctionDecl *parseFunctionAfterName(llvm::SMLoc Start, TypeRepr *ReturnType,
                                       Token Name, bool IsExternC,
                                       bool IsMember,
                                       llvm::StringRef OperatorName = {});
  /// Parses "operator+", "operator[]" and so on, starting at the keyword,
  /// and returns the name of the function: the same text without spaces.
  /// Returns an empty string after reporting an error.
  llvm::StringRef parseOperatorName();
  /// Parses a constructor or destructor from its name on: "C(...)" or
  /// "~C()". Name is the class name token, already consumed.
  FunctionDecl *parseConstructorOrDestructor(llvm::SMLoc Start, Token Name,
                                             bool IsDestructor);
  ParamDecl *parseParam();
  /// Parses a whole variable declaration including the ';'.
  VarDecl *parseVarDecl(bool InForInit = false);
  /// The rest of a variable declaration once its name has been consumed.
  VarDecl *parseVarDeclAfterName(llvm::SMLoc Start, bool IsConstexpr,
                                 TypeRepr *Type, Token Name, bool InForInit);
  TypeRepr *parseType();

  //===--- Statements (ParseStmt.cpp) -------------------------------------===//

  Stmt *parseStatement();
  CompoundStmt *parseCompoundStmt();
  Stmt *parseIfStmt();
  Stmt *parseWhileStmt();
  Stmt *parseDoStmt();
  Stmt *parseForStmt();
  Stmt *parseReturnStmt();
  /// An expression used as a condition. Rejects a bare assignment (spec §7.1).
  Expr *parseCondition();

  //===--- Expressions (ParseExpr.cpp) ------------------------------------===//

  Expr *parseExpression();
  Expr *parseAssignment();
  Expr *parseBinary(unsigned MinPrec);
  Expr *parseUnary();
  Expr *parsePostfix(Expr *Base);
  Expr *parsePrimary();
  Expr *parseNamedCast(CastKind Kind);
  /// Parses "a, b, ...}" after the opening brace of an initializer list.
  bool parseInitListArgs(llvm::SmallVectorImpl<Expr *> &Args);
  /// Parses "{a, b, ...}" after a type, giving T{a, b, ...}.
  Expr *parseInitList(TypeRepr *Type, llvm::SMLoc Start);
  /// Parses "arg, arg, ...)" after the opening parenthesis of a call.
  bool parseCallArgs(llvm::SmallVectorImpl<Expr *> &Args);

  llvm::ArrayRef<Token> Tokens;
  llvm::StringSet<> TypeNames;
  size_t Index = 0;
  /// End of the most recently consumed token.
  llvm::SMLoc PrevEnd;
  ASTContext &Ctx;
  DiagnosticEngine &Diags;
};

} // namespace kern

#endif
