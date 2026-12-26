#include "ast/ASTContext.h"
#include "parse/Parser.h"
#include "llvm/ADT/ScopeExit.h"
#include "llvm/ADT/SmallVector.h"
#include "llvm/Support/Casting.h"
#include "llvm/Support/SaveAndRestore.h"

using namespace kern;

// When the only thing wrong with a statement is a missing ';', the error is
// reported and the statement is kept as if the ';' were there. Skipping ahead
// to the next ';' instead would swallow the following statement.
//
// statement:
//   compound-stmt | if-stmt | while-stmt | do-stmt | for-stmt
//   'return' expression? ';' | 'break' ';' | 'continue' ';' | ';'
//   var-decl
//   expression ';'
Stmt *Parser::parseStatement() {
  llvm::SMLoc Start = cur().getLocation();

  dropSpecifierOnType();
  // "co_return x;": the lexer reported the word; the statement is dropped.
  if (cur().is(tok::identifier)) {
    llvm::StringRef Word = cur().getText();
    if (Word == "co_return" || Word == "co_yield" || Word == "throw" ||
        Word == "goto" || Word == "typedef")
      return nullptr;
    if (Word == "co_await") // "co_await x;" is checked as "x;"
      return consume(), parseStatement();
    if (peek().is(tok::colon)) {
      // "again: ...": the statement behind it is parsed as ever.
      errorAtCur("Kern has no labels, since it has no 'goto'; write a loop, "
                 "or leave with 'break', 'continue' or 'return'");
      consume();
      consume();
      if (cur().is(tok::r_brace))
        return Ctx.create<NullStmt>(rangeFrom(Start));
      return parseStatement();
    }
  }
  if (rejectAttributes())
    return parseStatement();
  switch (cur().getKind()) {
  case tok::l_brace:
    return parseCompoundStmt();
  case tok::semi:
    consume();
    return Ctx.create<NullStmt>(rangeFrom(Start));
  case tok::kw_if:
    return parseIfStmt();
  case tok::kw_while:
    return parseWhileStmt();
  case tok::kw_do:
    return parseDoStmt();
  case tok::kw_for:
    return parseForStmt();
  case tok::kw_return:
    return parseReturnStmt();
  case tok::kw_break:
    consume();
    expect(tok::semi, "after 'break'");
    return Ctx.create<BreakStmt>(rangeFrom(Start));
  case tok::kw_continue:
    consume();
    expect(tok::semi, "after 'continue'");
    return Ctx.create<ContinueStmt>(rangeFrom(Start));
  case tok::kw_static_assert:
    return parseStaticAssert();
  case tok::kw_using:
    if (peek().is(tok::kw_enum))
      return parseUsingEnum();
    if (peek().is(tok::kw_namespace))
      return parseUsingNamespace();
    if (atUsingDecl()) {
      UsingDecl *U = parseUsingDecl(/*Local=*/true);
      return U ? Ctx.create<UsingStmt>(U, rangeFrom(Start)) : nullptr;
    }
    return parseLocalAlias();
  case tok::kw_enum: {
    if (dropElaborated())
      return parseStatement();
    auto *E = llvm::cast_or_null<EnumDecl>(parseEnum(/*Local=*/true));
    if (!E)
      return nullptr;
    // A type from here to the end of the block.
    noteLocalType(E->getName());
    return Ctx.create<EnumDeclStmt>(E, rangeFrom(Start));
  }
  case tok::kw_struct:
  case tok::kw_class:
  case tok::kw_union:
    if (dropElaborated())
      return parseStatement();
    if (cur().is(tok::kw_union) && peek().is(tok::l_brace))
      return parseLocalUnion();
    else if (peek().is(tok::identifier) &&
             (peek(2).isOneOf(tok::star, tok::amp) ||
              (peek(2).is(tok::identifier) && peek(2).getText() != "final")))
      // C++'s way to name a type that something else hides (otherwise
      // dropElaborated has taken care of it).
      errorAtCur("'" + peek().getText() + "' is not a type here, and '" +
                 cur().getText() +
                 "' in front does not make it one: if a "
                 "variable hides the type, give one of them another name");
    else
      return parseLocalClass();
    skipToStmtEnd();
    return nullptr;
  case tok::kw_switch:
    return parseSwitchStmt();
  case tok::kw_extern:
    errorAtCur("an 'extern' declaration belongs outside of functions");
    return nullptr;
  case tok::kw_template:
    errorAtCur("a template cannot be declared inside a function, as in C++");
    return nullptr;
  case tok::kw_friend:
    errorAtCur("'friend' is written inside the class that gives access");
    return nullptr;
  case tok::kw_namespace:
    if (peek().is(tok::identifier) && peek(2).is(tok::equal))
      return parseNamespaceAlias(/*Local=*/true)
                 ? Ctx.create<NullStmt>(rangeFrom(Start))
                 : nullptr;
    errorAtCur("there is no 'namespace' declaration in Kern: the directory a "
               "file is in is its namespace");
    return nullptr;
  case tok::kw_else:
    errorAtCur("this 'else' belongs to no 'if'");
    consume();
    parseStatement();
    ++NumDropped;
    return Ctx.create<NullStmt>(rangeFrom(Start));
  case tok::kw_try: {
    if (peek().isNot(tok::l_brace))
      break;
    // "try { ... } catch (...) { ... }": the lexer reported "catch". The
    // block is checked; the handlers, whose variables have no meaning
    // here, are not.
    consume();
    Stmt *Block = parseCompoundStmt();
    if (cur().isNot(tok::identifier) || cur().getText() != "catch")
      errorAtCur("a 'try' block needs a 'catch' in C++, and Kern has no "
                 "exceptions; 'try' stands in front of an expression");
    while (cur().is(tok::identifier) && cur().getText() == "catch") {
      consume();
      if (cur().is(tok::l_paren))
        skipBalanced();
      if (cur().is(tok::l_brace))
        skipBalanced();
    }
    ++NumDropped;
    return Block;
  }
  case tok::kw_case:
  case tok::kw_default:
    // No jumping into the middle of a loop or a block (Duff's device).
    errorAtCur(llvm::Twine("'") + cur().getText() +
               "' is only allowed directly inside the braces of a switch");
    return nullptr;
  case tok::l_square:
    if (peek(1).is(tok::l_square)) {
      // rejectAttributes left only "[[fallthrough]]".
      skipBalanced();
      expect(tok::semi, "after '[[fallthrough]]'");
      return Ctx.create<FallthroughStmt>(rangeFrom(Start));
    }
    break;
  default:
    break;
  }

  // "int32_t (*fp)(int32_t) = &f;", "int32_t (x) = 3;": declarations in
  // C++, and the last could only assign to a temporary otherwise.
  bool CDeclarator = false;
  if (unsigned Length = typeNameLength(); Length != 0) {
    if (unsigned Name = declaratorName(Length))
      CDeclarator =
          Name == Length + 1
              ? peek(Name + 2).is(tok::equal)
              : peek(Name + 2).isOneOf(tok::l_paren, tok::l_square, tok::equal,
                                       tok::semi, tok::l_brace);
    // "int32_t(*)(int32_t) p"
    CDeclarator |= peek(Length).is(tok::l_paren) &&
                   peek(Length + 1).is(tok::star) &&
                   peek(Length + 2).is(tok::r_paren);
  }
  if (CDeclarator || isStartOfDeclaration()) {
    VarDecl *Var = parseVarDecl();
    if (!Var)
      return nullptr;
    return Ctx.create<DeclStmt>(Var, rangeFrom(Start));
  }

  // "Foo x" can only be a declaration, so Foo was meant to be a type. The
  // name is still declared (VarDecl::isInvalid).
  if (cur().is(tok::identifier) && peek().is(tok::identifier)) {
    errorAtCur("unknown type name '" + cur().getText() + "'");
    consume();
    Token Name = consume();
    VarDecl *Var = invalidVar(parseVarDeclAfterName(
        Start, /*IsConstexpr=*/false, nullptr, Name, /*InForInit=*/false,
        /*IsStatic=*/false));
    if (!Var)
      return nullptr;
    return Ctx.create<DeclStmt>(Var, rangeFrom(Start));
  }

  // And so can "Token::Missing x", "Token::Missing<char> x": parseType says
  // that Missing is not known to be a type.
  if (unsigned Length = typeNameLength();
      Length != 0 && peek(Length).is(tok::coloncolon) &&
      peek(Length + 1).is(tok::identifier) &&
      peek(Length + 2 + templateArgsLength(Length + 2)).is(tok::identifier)) {
    parseType(/*NeedsTypename=*/true);
    return nullptr;
  }

  // The same for "geom::Foo x": parseType says what is wrong with the name.
  if (QualifiedName Q; peekQualifiedName(Q) && !Q.IsType &&
                       peek(Q.NumTokens).is(tok::identifier)) {
    parseType(/*NeedsTypename=*/true);
    return nullptr;
  }

  Expr *E = parseExpression();
  if (!E)
    return nullptr;
  E = rejectComma(E, "write one statement for each expression");
  if (!E)
    return nullptr;
  expect(tok::semi, "after expression");
  return Ctx.create<ExprStmt>(E, rangeFrom(Start));
}

// compound-stmt:
//   '{' statement* '}'
/// C++ [class.local]. The tokens are read like those of any other class; what
/// is different is that the names in it are not known ahead.
Stmt *Parser::parseLocalClass() {
  llvm::SMLoc Start = cur().getLocation();
  size_t NameAt = afterAttributes(Tokens, Index + 1);
  if (Tokens[NameAt].isNot(tok::identifier)) {
    parseRecordDecl(/*IsSpecialization=*/false); // says what is wrong
    skipToStmtEnd();
    return nullptr;
  }
  llvm::StringRef Name = Tokens[NameAt].getText();
  if (Tokens[NameAt + 1].is(tok::semi)) {
    error(Tokens[NameAt].getLocation(),
          "a class in a function is declared by its definition: write that "
          "here, in front of what uses '" +
              Name + "'");
    skipToStmtEnd();
    return nullptr;
  }

  // The types declared inside it, under a path no other class has.
  std::string Scope =
      (ClassPath.empty() ? "" : ClassPath + "::") + "#" + std::to_string(Index);
  size_t End = Index;
  for (unsigned Depth = 0; Tokens[End].isNot(tok::eof); ++End) {
    if (Tokens[End].is(tok::l_brace))
      ++Depth;
    else if (Tokens[End].is(tok::r_brace) && --Depth == 0)
      break;
  }
  DeclSkeleton Inside;
  skimDeclarations(
      Tokens.slice(Index, std::min(End + 2, Tokens.size()) - Index), Inside);
  for (std::string &Type : Inside.Types)
    Type = Scope + "::" + Type;
  for (DeclSkeleton::Base &B : Inside.Bases) {
    B.Derived = Scope + "::" + B.Derived;
    B.Scope = B.Scope.empty() ? Scope : Scope + "::" + B.Scope;
    if (isLocalTypeName(llvm::StringRef(B.Name).split("::").first, true))
      B.Name = localTypePath(B.Name);
  }
  namesOf(Inside, TypeNames, TemplateNames);
  // It can name itself.
  noteLocalType(Name, Scope + "::" + Name.str());

  RecordDecl *R = insideLocalClass([&] {
    llvm::SaveAndRestore<std::string> Path(ClassPath, Scope);
    return parseRecordDecl(/*IsSpecialization=*/false);
  });
  if (!R) {
    skipToStmtEnd();
    return nullptr;
  }
  rejectLocalMembers(R);
  return Ctx.create<RecordDeclStmt>(R, rangeFrom(Start));
}

RecordDecl *Parser::insideLocalClass(llvm::function_ref<RecordDecl *()> Parse) {
  llvm::SaveAndRestore<bool> NotTemplate(InTemplate, false);
  llvm::SaveAndRestore<bool> Evaluated(InUnevaluated, false);
  llvm::SaveAndRestore<unsigned> Locals(NumLocals), Lambdas(NumLambdas);
  llvm::SmallVector<bool, 2> Outside;
  for (OpenLambda &L : OpenLambdas)
    Outside.push_back(std::exchange(L.InLocalClass, true));
  RecordDecl *R = Parse();
  for (size_t I = 0; I != Outside.size(); ++I)
    OpenLambdas[I].InLocalClass = Outside[I];
  return R;
}

/// "union { int32_t i; float f; };" in a function: a class, and an object of
/// it without a name.
Stmt *Parser::parseLocalUnion() {
  llvm::SMLoc Start = cur().getLocation();
  RecordDecl *R = insideLocalClass(
      [&] { return parseAnonymousUnion(AccessSpecifier::Public); });
  if (!R)
    return nullptr;
  auto *Object = Ctx.create<VarDecl>(
      nullptr, "", Start, VarDecl::InitStyle::None, llvm::ArrayRef<Expr *>(),
      /*IsConstexpr=*/false, NumLocals++, R->getRange());
  llvm::SmallVector<VarDecl *, 4> Names;
  auto AddNames = [&](auto &Self, const RecordDecl *Union) -> void {
    for (const FieldDecl *F : Union->getFields()) {
      if (const RecordDecl *Inner = F->getAnonymousUnion()) {
        Self(Self, Inner);
        continue;
      }
      rejectTemplateParamName(F->getName(), F->getNameLoc());
      noteLocalName(F->getName());
      Names.push_back(Ctx.create<VarDecl>(
          nullptr, F->getName(), F->getNameLoc(), VarDecl::InitStyle::None,
          llvm::ArrayRef<Expr *>(), /*IsConstexpr=*/false, NumLocals++,
          F->getRange()));
    }
  };
  AddNames(AddNames, R);
  Object->setBindings(Ctx.copyArray<VarDecl *>(Names));
  return Ctx.create<RecordDeclStmt>(R, rangeFrom(Start), Object);
}

void Parser::rejectLocalMembers(RecordDecl *R) {
  auto Reject = [&](auto List, const llvm::Twine &Msg) {
    for (const auto *D : List) {
      error(D->getNameLoc(), Msg);
      R->setInvalid();
    }
  };
  for (auto List :
       {R->getMemberTemplates(), R->getNestedTemplates(),
        R->getConstructorTemplates(), R->getFriendFunctionTemplates()})
    Reject(List, "a class declared in a function has no member templates, as "
                 "in C++; declare the class outside the function");
  Reject(R->getStaticVars(),
         "a class declared in a function has no static data members, as in "
         "C++; declare the variable in the function instead, in front of the "
         "class, which can use it");
  Reject(R->getFriends(),
         "a class declared in a function has no friend functions; make this "
         "a member function");
  R->setMemberTemplates({});
  R->setNestedTemplates({});
  R->setConstructorTemplates({});
  R->setFriendFunctionTemplates({});
  R->setStaticVars({});
  R->setFriends({});
  for (RecordDecl *N : R->getNested())
    rejectLocalMembers(N);
}

CompoundStmt *Parser::parseCompoundStmt() {
  llvm::SMLoc Start = cur().getLocation();
  consume(); // '{'
  llvm::scope_exit Forget(
      [&, Size = LocalTypeNames.size()] { LocalTypeNames.truncate(Size); });
  auto Names = lambdaScope();
  llvm::SaveAndRestore<size_t> OwnAliases(BlockAliases,
                                          NamespaceAliases.size());

  llvm::SmallVector<Stmt *, 16> Body;
  while (cur().isNot(tok::r_brace) && cur().isNot(tok::eof)) {
    if (Stmt *S = parseStatement())
      Body.push_back(S);
    else {
      skipToStmtEnd(); // drop the broken statement and keep going
      ++NumDropped;
    }
  }
  if (!expect(tok::r_brace, "to close the block"))
    return nullptr;
  return Ctx.create<CompoundStmt>(Ctx.copyArray<Stmt *>(Body), rangeFrom(Start));
}

Expr *Parser::rejectComma(Expr *E, const char *Instead) {
  if (cur().isNot(tok::comma))
    return E;
  errorAtCur(llvm::Twine("Kern has no comma operator; ") + Instead);
  while (E && tryConsume(tok::comma))
    E = parseExpression();
  return E;
}

Expr *Parser::parseCondition() {
  Expr *Cond = parseExpression();
  if (!Cond)
    return nullptr;
  Cond = rejectComma(Cond,
                     "evaluate the first expression before the condition");
  if (!Cond)
    return nullptr;
  // "if (a = b)" is almost always a typo for "==" (spec §7.1). The syntax is
  // fine, so the error is reported and the condition is kept: the rest of the
  // statement still gets parsed and checked.
  if (const auto *B = llvm::dyn_cast<BinaryExpr>(Cond)) {
    if (isAssignment(B->getOp()))
      error(B->getOpLoc(), "an assignment cannot be used as a condition; "
                           "assign first, then test the value");
  }
  return Cond;
}

// static-assert:
//   'static_assert' '(' expression (',' string-literal)? ')' ';'
Stmt *Parser::parseStaticAssert() {
  llvm::SMLoc Start = cur().getLocation();
  consume(); // 'static_assert'
  if (!expect(tok::l_paren, "after 'static_assert'"))
    return nullptr;
  Expr *Cond = parseAssignment();
  if (!Cond)
    return nullptr;
  llvm::StringRef Message;
  if (tryConsume(tok::comma)) {
    if (cur().isNot(tok::string_literal) &&
        cur().isNot(tok::c_string_literal)) {
      errorAtCur("expected the message of the static_assert, a string "
                 "literal");
      return nullptr;
    }
    // The message is shown as written: nothing reads its bytes.
    Message = consume().getText();
    Message.consume_front("c");
    Message = Message.drop_front().drop_back();
  }
  if (!expect(tok::r_paren, "after the static_assert") ||
      !expect(tok::semi, "after the static_assert"))
    return nullptr;
  return Ctx.create<StaticAssertStmt>(Cond, Message, rangeFrom(Start));
}

// if-stmt:
//   'if' 'constexpr'? '(' init-statement? expression ')' statement
//   ('else' statement)?
//   'if' '!'? 'consteval' compound-stmt ('else' compound-stmt)?
Stmt *Parser::leaveOutStatement(size_t First, size_t Open) {
  if (Tokens[Open].isNot(tok::l_paren))
    return nullptr;
  size_t At = Index;
  Index = Open;
  skipBalanced();
  if (At >= Index || cur().is(tok::eof)) {
    Index = At; // the error was in the body
    return nullptr;
  }
  // "if (using T = ...; c)": T is a type in what is left out.
  size_t Known = LocalTypeNames.size();
  llvm::scope_exit Forget([&] { LocalTypeNames.truncate(Known); });
  if (Tokens[Open + 1].is(tok::kw_using) &&
      Tokens[Open + 2].is(tok::identifier))
    noteLocalType(Tokens[Open + 2].getText());
  if (Tokens[First].is(tok::kw_switch) && cur().is(tok::l_brace))
    skipBalanced(); // "case" means nothing without the switch
  else
    parseStatement();
  if (Tokens[First].is(tok::kw_if) && tryConsume(tok::kw_else))
    parseStatement();
  ++NumDropped;
  return Ctx.create<NullStmt>(rangeFrom(Tokens[First].getLocation()));
}

bool Parser::headerHasSemi() const {
  unsigned Depth = 0;
  for (unsigned I = 0;; ++I) {
    const Token &T = peek(I);
    if (T.is(tok::eof))
      return false;
    if (T.isOneOf(tok::l_paren, tok::l_square, tok::l_brace))
      ++Depth;
    else if (T.isOneOf(tok::r_paren, tok::r_square, tok::r_brace) &&
             Depth-- == 0)
      return false;
    else if (T.is(tok::semi) && Depth == 0)
      return true;
  }
}

bool Parser::parseInitStatement(Stmt *&Init, const char *Before) {
  llvm::SMLoc Start = cur().getLocation();
  if (tryConsume(tok::semi))
    return true; // "if (; cond)"
  if (cur().is(tok::kw_using)) {
    Init = parseLocalAlias();
    return Init != nullptr;
  }
  if (isStartOfDeclaration()) {
    VarDecl *Var = parseVarDecl(/*InForInit=*/true);
    if (!Var)
      return false;
    Init = Ctx.create<DeclStmt>(Var, rangeFrom(Start));
    return true;
  }
  Expr *E = parseExpression();
  if (E)
    E = rejectComma(E, Before);
  if (!E || !expect(tok::semi, "after the first statement in the parentheses"))
    return false;
  Init = Ctx.create<ExprStmt>(E, rangeFrom(Start));
  return true;
}

/// "[[likely]]" at the cursor.
static bool isLikelihood(const Token &Open, const Token &Second,
                         const Token &Name) {
  return Open.is(tok::l_square) && Second.is(tok::l_square) &&
         Name.is(tok::identifier) &&
         (Name.getText() == "likely" || Name.getText() == "unlikely");
}

bool Parser::atLikelyLabel() const {
  unsigned I = 0;
  while (isLikelihood(peek(I), peek(I + 1), peek(I + 2)) &&
         peek(I + 3).is(tok::r_square) && peek(I + 4).is(tok::r_square))
    I += 5;
  return I != 0 && peek(I).isOneOf(tok::kw_case, tok::kw_default);
}

void Parser::parseLikelihood(Likelihood &Hint) {
  while (isLikelihood(cur(), peek(), peek(2))) {
    const Token &Name = peek(2);
    if (Hint != Likelihood::None)
      error(Name.getLocation(), "'[[likely]]' or '[[unlikely]]' is said "
                                "once");
    else if (peek(3).isNot(tok::r_square))
      error(peek(3).getLocation(), "'[[" + Name.getText() +
                                       "]]' stands alone and takes no "
                                       "arguments");
    Hint =
        Name.getText() == "likely" ? Likelihood::Likely : Likelihood::Unlikely;
    skipBalanced();
  }
}

bool Parser::rejectAttributes() {
  bool Any = false;
  // The lexer has said that there is no 'alignas'.
  if (cur().is(tok::identifier) && cur().getText() == "alignas" &&
      peek().is(tok::l_paren)) {
    consume();
    skipBalanced();
    Any = true;
  }
  while (cur().is(tok::l_square) && peek().is(tok::l_square) &&
         !atLikelyLabel() &&
         !(peek(2).getText() == "fallthrough" && peek(3).is(tok::r_square))) {
    llvm::StringRef Name = peek(2).getText();
    if (peek(2).isNot(tok::identifier))
      error(peek(2).getLocation(), "expected the name of an attribute");
    else if (Name == "nodiscard" || Name == "noreturn" ||
             Name == "deprecated" || Name == "no_unique_address")
      error(peek(2).getLocation(),
            "'[[" + Name +
                "]]' does not go in front of a statement or a "
                "local variable");
    else if (Name == "fallthrough")
      error(peek(3).getLocation(), "'[[fallthrough]]' stands alone and takes "
                                   "no arguments");
    else
      error(peek(2).getLocation(), describeOtherAttribute(Name));
    skipBalanced();
    Any = true;
  }
  return Any;
}

Stmt *Parser::parseIfStmt() {
  size_t First = Index;
  size_t Open = First + (peek().is(tok::kw_constexpr) ? 2 : 1);
  if (Stmt *If = parseIfHeaderAndBranches())
    return If;
  return leaveOutStatement(First, Open);
}

Stmt *Parser::parseIfHeaderAndBranches() {
  llvm::SMLoc Start = cur().getLocation();
  auto Names = lambdaScope();
  consume(); // 'if'

  if (cur().is(tok::kw_consteval) ||
      (cur().is(tok::exclaim) && peek().is(tok::kw_consteval)))
    return parseIfConsteval(Start);

  bool IsConstexpr = tryConsume(tok::kw_constexpr);
  if (!expect(tok::l_paren, IsConstexpr ? "after 'if constexpr'" : "after 'if'"))
    return nullptr;

  Stmt *Init = nullptr;
  Expr *Cond = nullptr;
  if (headerHasSemi() &&
      !parseInitStatement(Init, "evaluate the first expression before the "
                                "'if'"))
    return nullptr;
  if (VarDecl *V = parseConditionDeclaration("if")) {
    // In scope in both branches, so that its uses are quiet.
    if (Init)
      return nullptr;
    Init = Ctx.create<DeclStmt>(V, V->getRange());
    Cond = Ctx.create<BoolLiteral>(true, V->getRange());
  }

  if (!Cond)
    Cond = parseCondition();
  if (!Cond)
    return nullptr;
  if (!expect(tok::r_paren, "after the condition"))
    return nullptr;

  llvm::SMLoc ThenLoc = cur().getLocation();
  Likelihood OfThen = Likelihood::None, OfElse = Likelihood::None;
  parseLikelihood(OfThen);
  Stmt *Then = parseStatement();
  if (!Then)
    return nullptr;

  // An 'else' binds to the nearest 'if', which falls out of the recursion.
  Stmt *Else = nullptr;
  if (tryConsume(tok::kw_else)) {
    llvm::SMLoc ElseLoc = cur().getLocation();
    parseLikelihood(OfElse);
    if (OfElse != Likelihood::None && OfElse == OfThen)
      error(ElseLoc, "both branches of this 'if' are marked the same; one of "
                     "them is taken less often than the other");
    Else = parseStatement();
    if (!Else)
      return nullptr;
  }
  if (IsConstexpr && (OfThen != Likelihood::None || OfElse != Likelihood::None))
    error(OfThen != Likelihood::None ? ThenLoc : Else->getLoc(),
          "the branch of an 'if constexpr' is chosen while compiling, so none "
          "is likely or unlikely");
  auto *If = Ctx.create<IfStmt>(Init, Cond, Then, Else,
                                IsConstexpr ? IfStmt::IfKind::Constexpr
                                            : IfStmt::IfKind::Plain,
                                rangeFrom(Start));
  If->setHint(OfThen != Likelihood::None ? OfThen : opposite(OfElse));
  return If;
}

// "if consteval { ... } else { ... }": braces around both branches, as in
// C++23.
Stmt *Parser::parseIfConsteval(llvm::SMLoc Start) {
  bool Negated = tryConsume(tok::exclaim);
  consume(); // 'consteval'
  if (cur().is(tok::l_paren)) {
    errorAtCur("'if consteval' has no condition: the first branch is what "
               "runs while compiling, in braces");
    return nullptr;
  }
  if (cur().isNot(tok::l_brace)) {
    errorAtCur("expected '{' after 'if consteval': its branches are in "
               "braces");
    return nullptr;
  }
  Stmt *Then = parseStatement();
  if (!Then)
    return nullptr;
  Stmt *Else = nullptr;
  if (tryConsume(tok::kw_else)) {
    if (cur().isNot(tok::l_brace)) {
      errorAtCur("expected '{' after 'else' of 'if consteval': its "
                 "branches are in braces");
      return nullptr;
    }
    Else = parseStatement();
    if (!Else)
      return nullptr;
  }
  return Ctx.create<IfStmt>(nullptr, nullptr, Then, Else,
                            Negated ? IfStmt::IfKind::NotConsteval
                                    : IfStmt::IfKind::Consteval,
                            rangeFrom(Start));
}

// while-stmt:
//   'while' '(' expression ')' statement
Stmt *Parser::parseWhileStmt() {
  size_t First = Index;
  if (Stmt *Loop = parseWhileHeaderAndBody())
    return Loop;
  return leaveOutStatement(First, First + 1);
}

Stmt *Parser::parseWhileHeaderAndBody() {
  auto Names = lambdaScope();
  llvm::SMLoc Start = cur().getLocation();
  consume(); // 'while'

  if (!expect(tok::l_paren, "after 'while'"))
    return nullptr;
  VarDecl *Declared = parseConditionDeclaration("while");
  Expr *Cond = Declared ? Ctx.create<BoolLiteral>(false, Declared->getRange())
                        : parseCondition();
  if (!Cond)
    return nullptr;
  if (!expect(tok::r_paren, "after the condition"))
    return nullptr;

  Likelihood Hint = Likelihood::None;
  parseLikelihood(Hint);
  Stmt *Body = parseStatement();
  if (!Body)
    return nullptr;
  auto *Loop = Ctx.create<WhileStmt>(Cond, Body, rangeFrom(Start));
  Loop->setHint(Hint);
  if (!Declared)
    return Loop;
  // The variable is in scope in the body, so that its uses are quiet.
  Stmt *Both[] = {Ctx.create<DeclStmt>(Declared, Declared->getRange()), Loop};
  return Ctx.create<CompoundStmt>(Ctx.copyArray<Stmt *>(Both),
                                  rangeFrom(Start));
}

VarDecl *Parser::parseConditionDeclaration(llvm::StringRef Keyword) {
  // A declaration that ends at the ')' rather than at a ';'.
  if (!isStartOfDeclaration())
    return nullptr;
  unsigned Depth = 0;
  for (unsigned I = 0;; ++I) {
    const Token &T = peek(I);
    if (T.is(tok::eof) || (T.is(tok::semi) && Depth == 0))
      return nullptr;
    if (T.isOneOf(tok::l_paren, tok::l_square, tok::l_brace))
      ++Depth;
    else if (T.isOneOf(tok::r_paren, tok::r_square, tok::r_brace) &&
             Depth-- == 0)
      break;
  }
  llvm::SMLoc Start = cur().getLocation();
  TypeRepr *Type = parseType(/*NeedsTypename=*/true);
  if (!Type)
    return nullptr;
  if (cur().is(tok::l_square) && isBindingList()) {
    // C++26's "if (auto [a, b] = f())".
    llvm::SmallVector<Token, 4> Names;
    Token All;
    if (!parseBindingNames(Names, All))
      return nullptr;
    error(All.getLocation(),
          Keyword == "while"
              ? "a condition cannot declare variables in Kern; declare them in "
                "the body and leave the loop with 'break'"
              : "a condition cannot declare variables in Kern; declare them "
                "first, as in '" + Keyword.str() + " (auto " +
                    All.getText().str() + " = ...; ...)'");
    while (cur().isNot(tok::r_paren) && cur().isNot(tok::eof)) {
      if (cur().isOneOf(tok::l_paren, tok::l_square, tok::l_brace))
        skipBalanced();
      else
        consume();
    }
    return makeBinding(Start, Type, All, Names, VarDecl::InitStyle::Copy, {},
                       /*Invalid=*/true);
  }
  if (cur().isNot(tok::identifier))
    return nullptr;
  Token Name = consume();
  error(Name.getLocation(),
        Keyword == "switch"
            ? "the value to switch on cannot be a declaration in Kern; declare "
              "it first, as in 'switch (auto " + Name.getText().str() +
                  " = ...; " + Name.getText().str() + ")'"
        : Keyword == "if"
            ? "a condition cannot declare a variable in Kern; declare it "
              "first, as in 'if (bool " + Name.getText().str() + " = ...; " +
                  Name.getText().str() + ")'"
            : "a condition cannot declare a variable in Kern; declare it in "
              "the body and leave the loop with 'break', as in 'while "
              "(true) { bool " + Name.getText().str() + " = ...; if (!" +
                  Name.getText().str() + ") break; ... }'");
  // Up to the ')', which the caller expects.
  while (cur().isNot(tok::r_paren) && cur().isNot(tok::eof)) {
    if (cur().isOneOf(tok::l_paren, tok::l_square, tok::l_brace))
      skipBalanced();
    else
      consume();
  }
  noteLocalName(Name.getText());
  return invalidVar(Ctx.create<VarDecl>(
      Type, Name.getText(), Name.getLocation(), VarDecl::InitStyle::Copy,
      llvm::ArrayRef<Expr *>(), /*IsConstexpr=*/false, NumLocals++,
      rangeFrom(Start)));
}

// switch-stmt:
//   'switch' '(' init-statement? expression ')' '{' section* '}'
// section:
//   label+ statement*
// label:
//   'case' expression ':' | 'default' ':'
Stmt *Parser::parseSwitchStmt() {
  size_t First = Index;
  if (Stmt *Switch = parseSwitchHeaderAndBody())
    return Switch;
  return leaveOutStatement(First, First + 1);
}

Stmt *Parser::parseSwitchHeaderAndBody() {
  auto Names = lambdaScope();
  llvm::SMLoc Start = cur().getLocation();
  consume(); // 'switch'

  if (!expect(tok::l_paren, "after 'switch'"))
    return nullptr;
  Stmt *Init = nullptr;
  if (headerHasSemi() &&
      !parseInitStatement(Init, "evaluate the first expression before the "
                                "'switch'"))
    return nullptr;
  Expr *Cond = nullptr;
  if (VarDecl *V = parseConditionDeclaration("switch")) {
    if (Init)
      return nullptr;
    Init = Ctx.create<DeclStmt>(V, V->getRange());
    Cond = Ctx.create<DeclRefExpr>(V->getName(), V->getRange());
  } else {
    Cond = parseExpression();
    if (Cond)
      Cond = rejectComma(Cond, "evaluate the first expression before the "
                               "'switch'");
  }
  if (!Cond)
    return nullptr;
  if (!expect(tok::r_paren, "after the value to switch on"))
    return nullptr;
  if (!expect(tok::l_brace, "to open the body of the switch"))
    return nullptr;

  // "using enum Color;" in front of the first case, for all of them.
  llvm::SmallVector<UsingEnumStmt *, 1> Usings;
  while (cur().is(tok::kw_using) && peek().is(tok::kw_enum)) {
    if (auto *U = llvm::cast_or_null<UsingEnumStmt>(parseUsingEnum()))
      Usings.push_back(U);
    else
      skipToStmtEnd();
  }

  llvm::SmallVector<SwitchSection, 8> Sections;
  bool Broken = false;
  while (cur().isNot(tok::r_brace) && cur().isNot(tok::eof)) {
    llvm::SmallVector<CaseLabel, 4> Labels;
    Likelihood Hint = Likelihood::None;
    auto AtLabel = [&] {
      rejectAttributes();
      if (atLikelyLabel())
        parseLikelihood(Hint);
      return cur().isOneOf(tok::kw_case, tok::kw_default);
    };
    while (AtLabel()) {
      llvm::SMLoc Loc = cur().getLocation();
      Expr *Value = nullptr;
      if (consume().is(tok::kw_case)) {
        Value = parseExpression();
        if (!Value) {
          // Go on at the ':' if there is one close by.
          Broken = true;
          while (!cur().isOneOf(tok::colon, tok::semi, tok::r_brace, tok::eof))
            consume();
          tryConsume(tok::colon);
          continue;
        }
      }
      if (Value && cur().is(tok::ellipsis)) {
        errorAtCur("Kern has no ranges of cases, a GNU extension of C++; "
                   "write a 'case' for each value, or use 'if'");
        consume();
        if (!parseExpression())
          Broken = true;
      }
      expect(tok::colon, Value ? "after the value of a case"
                               : "after 'default'");
      Labels.push_back({Value, Loc});
    }
    if (Labels.empty() && !Broken && Sections.empty()) {
      errorAtCur("a statement in a switch has to come after a 'case' or "
                 "'default'");
      Broken = true;
    }

    llvm::SMLoc BodyStart = cur().getLocation();
    llvm::SmallVector<Stmt *, 8> Body;
    while (rejectAttributes(),
           !atLikelyLabel() && !cur().isOneOf(tok::kw_case, tok::kw_default,
                                              tok::r_brace, tok::eof)) {
      if (Stmt *S = parseStatement())
        Body.push_back(S);
      else
        skipToStmtEnd();
    }
    if (Labels.empty())
      continue; // after an error
    Sections.push_back({Ctx.copyArray<CaseLabel>(Labels),
                        Ctx.create<CompoundStmt>(Ctx.copyArray<Stmt *>(Body),
                                                 rangeFrom(BodyStart)),
                        Hint});
  }
  if (!expect(tok::r_brace, "to close the switch"))
    return nullptr;
  return Ctx.create<SwitchStmt>(Init, Cond, Ctx.copyArray<UsingEnumStmt *>(Usings),
                                Ctx.copyArray<SwitchSection>(Sections),
                                rangeFrom(Start));
}

Stmt *Parser::parseLocalAlias() {
  llvm::SMLoc Start = cur().getLocation();
  Token Name = peek();
  bool Named = Name.is(tok::identifier) && peek(2).is(tok::equal);
  auto *A = llvm::cast_or_null<AliasDecl>(parseAlias(/*Local=*/true));
  if (!A) {
    if (!Named)
      return nullptr;
    // Known as a type all the same, so that its uses are quiet.
    skipToStmtEnd();
    A = Ctx.create<AliasDecl>(Name.getText(), Name.getLocation(), nullptr,
                              rangeFrom(Start));
  }
  // A type from here to the end of the block.
  noteLocalType(A->getName());
  return Ctx.create<AliasDeclStmt>(A, rangeFrom(Start));
}

// using-enum:
//   'using' 'enum' type ';'
Stmt *Parser::parseUsingEnum() {
  llvm::SMLoc Start = consume().getLocation(); // 'using'
  consume();                                   // 'enum'
  if (typeNameLength() == 0) {
    if (cur().is(tok::identifier))
      errorAtCur("unknown type name '" + cur().getText() + "'");
    else
      errorAtCur("expected the name of an enum after 'using enum'");
    return nullptr;
  }
  TypeRepr *Type = parseType();
  if (!Type)
    return nullptr;
  expect(tok::semi, "after 'using enum'");
  return Ctx.create<UsingEnumStmt>(Type, rangeFrom(Start));
}

// do-stmt:
//   'do' statement 'while' '(' expression ')' ';'
Stmt *Parser::parseDoStmt() {
  auto Names = lambdaScope();
  llvm::SMLoc Start = cur().getLocation();
  consume(); // 'do'

  Stmt *Body = parseStatement();
  if (!Body)
    return nullptr;

  if (!expect(tok::kw_while, "after the body of a do loop"))
    return nullptr;
  if (!expect(tok::l_paren, "after 'while'"))
    return nullptr;
  Expr *Cond = parseCondition();
  if (!Cond)
    return nullptr;
  if (!expect(tok::r_paren, "after the condition"))
    return nullptr;
  expect(tok::semi, "after do-while statement");
  return Ctx.create<DoStmt>(Body, Cond, rangeFrom(Start));
}

// for-stmt:
//   'for' '(' for-init expression? ';' expression? ')' statement
// for-init:
//   ';' | var-decl | expression ';'
Stmt *Parser::parseForStmt() {
  size_t Open = Index + 1;
  if (Stmt *Loop = parseForLoop())
    return Loop;
  return leaveOutStatement(Open - 1, Open);
}

Stmt *Parser::parseForLoop() {
  llvm::SMLoc Start = cur().getLocation();
  auto Names = lambdaScope();
  consume(); // 'for'

  if (!expect(tok::l_paren, "after 'for'"))
    return nullptr;

  Stmt *Init = nullptr;
  llvm::SMLoc InitStart = cur().getLocation();
  rejectAttributes();
  if (tryConsume(tok::semi)) {
    // no initializer
  } else if (cur().is(tok::kw_using)) {
    Init = parseLocalAlias();
    if (!Init)
      return nullptr;
  } else if (isStartOfDeclaration()) {
    VarDecl *Var = parseVarDecl(/*InForInit=*/true);
    if (!Var)
      return nullptr;
    if (cur().is(tok::colon))
      return parseRangeFor(Start, nullptr, Var);
    Init = Ctx.create<DeclStmt>(Var, rangeFrom(InitStart));
  } else if (cur().is(tok::identifier) && peek().is(tok::identifier)) {
    errorAtCur("unknown type name '" + cur().getText() + "'");
    return nullptr;
  } else {
    Expr *E = parseExpression();
    if (!E)
      return nullptr;
    E = rejectComma(E, "evaluate the first expression before the loop");
    if (!E)
      return nullptr;
    if (cur().is(tok::colon)) {
      error(InitStart, "the variable of a range-based for is a new one and "
                       "needs its type, as in 'for (auto x : v)'");
      return nullptr;
    }
    if (!expect(tok::semi, "after the for-loop initializer"))
      return nullptr;
    Init = Ctx.create<ExprStmt>(E, rangeFrom(InitStart));
  }

  // "for (init; T x : range)" (C++20): one ';', and a variable behind it.
  if (!headerHasSemi() && (rejectAttributes(), isStartOfDeclaration())) {
    VarDecl *Var = parseVarDecl(/*InForInit=*/true);
    if (!Var)
      return nullptr;
    if (cur().isNot(tok::colon)) {
      errorAtCur("expected ':' and what to loop over, or a ';' after the "
                 "condition");
      return nullptr;
    }
    return parseRangeFor(Start, Init, Var);
  }

  Expr *Cond = nullptr;
  if (cur().isNot(tok::semi)) {
    Cond = parseCondition();
    if (!Cond)
      return nullptr;
  }
  if (!expect(tok::semi, "after the for-loop condition"))
    return nullptr;

  Expr *Inc = nullptr;
  if (cur().isNot(tok::r_paren)) {
    Inc = parseExpression();
    if (!Inc)
      return nullptr;
    Inc = rejectComma(Inc, "do the second step at the end of the loop's body");
    if (!Inc)
      return nullptr;
  }
  if (!expect(tok::r_paren, "to close the for-loop header"))
    return nullptr;

  Likelihood Hint = Likelihood::None;
  parseLikelihood(Hint);
  Stmt *Body = parseStatement();
  if (!Body)
    return nullptr;
  auto *Loop = Ctx.create<ForStmt>(Init, Cond, Inc, Body, rangeFrom(Start));
  Loop->setHint(Hint);
  return Loop;
}

// range-for:
//   'for' '(' init-statement? type identifier ':' range ')' statement
// range:
//   expression | '{' (expression (',' expression)*)? '}'
Stmt *Parser::parseRangeFor(llvm::SMLoc Start, Stmt *Init, VarDecl *LoopVar) {
  llvm::SMLoc Colon = consume().getLocation();
  Expr *Range =
      cur().is(tok::l_brace) ? parseBracedList() : parseExpression();
  if (Range)
    Range = rejectComma(Range, "evaluate the first expression before the "
                               "loop");
  if (!Range)
    return nullptr;
  if (!expect(tok::r_paren, "to close the for-loop header"))
    return nullptr;
  Likelihood Hint = Likelihood::None;
  parseLikelihood(Hint);
  Stmt *Body = parseStatement();
  if (!Body)
    return nullptr;

  // What the loop means, written out (RangeForStmt). Everything made up
  // here is located at what is looped over.
  llvm::SMRange At = Range->getRange();
  auto Ref = [&](llvm::StringRef Name) -> Expr * {
    return Ctx.create<DeclRefExpr>(Name, At);
  };
  auto Declare = [&](llvm::StringRef Name, bool Forwarding, Expr *Init) {
    TypeRepr *Type = Ctx.create<BuiltinTypeRepr>(BuiltinTypeKind::Auto,
                                                 /*IsConst=*/false, At);
    if (Forwarding)
      Type = Ctx.create<ReferenceTypeRepr>(Type, /*IsRValue=*/true, At);
    Expr *Args[] = {Init};
    auto *Var = Ctx.create<VarDecl>(Type, Name, At.Start,
                                    VarDecl::InitStyle::Copy,
                                    Ctx.copyArray<Expr *>(Args), false,
                                    NumLocals++, At);
    return Ctx.create<DeclStmt>(Var, At);
  };
  auto Call = [&](llvm::StringRef Member) -> Expr * {
    Expr *Callee = Ctx.create<MemberExpr>(Ref("<range>"), /*IsArrow=*/false,
                                          Member, At.Start, At);
    return Ctx.create<CallExpr>(Callee, llvm::ArrayRef<Expr *>(), At);
  };
  DeclStmt *RangeVar = Declare("<range>", /*Forwarding=*/true, Range);
  RangeVar->getVar()->setKeepsTemporaries();
  DeclStmt *BeginVar = Declare("<begin>", false, Call("begin"));
  DeclStmt *EndVar = Declare("<end>", false, Call("end"));
  Expr *Cond = Ctx.create<BinaryExpr>(BinaryOp::NotEqual, Ref("<begin>"),
                                      Ref("<end>"), Colon, At);
  Expr *Inc =
      Ctx.create<UnaryExpr>(UnaryOp::PreInc, Ref("<begin>"), Colon, At);
  Stmt *Each[] = {Ctx.create<DeclStmt>(LoopVar, LoopVar->getRange()), Body};
  Stmt *LoopBody = Ctx.create<CompoundStmt>(Ctx.copyArray<Stmt *>(Each),
                                            Body->getRange());
  auto *Loop = Ctx.create<ForStmt>(nullptr, Cond, Inc, LoopBody,
                                   rangeFrom(Start));
  Loop->setHint(Hint);
  return Ctx.create<RangeForStmt>(Init, RangeVar, BeginVar, EndVar, Loop, LoopVar,
                                  Range, rangeFrom(Start));
}

// return-stmt:
//   'return' expression? ';'
Stmt *Parser::parseReturnStmt() {
  llvm::SMLoc Start = cur().getLocation();
  consume(); // 'return'

  Expr *Value = nullptr;
  if (cur().isNot(tok::semi)) {
    Value = parseExpression();
    if (!Value)
      return nullptr;
    Value = rejectComma(Value, "evaluate the first expression in a statement "
                               "before the 'return'");
    if (!Value)
      return nullptr;
  }
  expect(tok::semi, "after return statement");
  return Ctx.create<ReturnStmt>(Value, rangeFrom(Start));
}
