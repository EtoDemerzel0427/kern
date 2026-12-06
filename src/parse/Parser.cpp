#include "parse/Parser.h"

#include "ast/ASTContext.h"
#include "basic/Diagnostic.h"
#include "llvm/ADT/SmallVector.h"
#include "llvm/Support/Casting.h"
#include <algorithm>

using namespace kern;

Parser::Parser(llvm::ArrayRef<Token> Tokens, ASTContext &Ctx,
               DiagnosticEngine &Diags)
    : Tokens(Tokens), PrevEnd(Tokens.front().getLocation()), Ctx(Ctx),
      Diags(Diags) {
  assert(!Tokens.empty() && Tokens.back().is(tok::eof) &&
         "token array must end with eof");
}

//===----------------------------------------------------------------------===//
// Token cursor
//===----------------------------------------------------------------------===//

const Token &Parser::peek(unsigned N) const {
  return Tokens[std::min(Index + N, Tokens.size() - 1)];
}

Token Parser::consume() {
  Token T = cur();
  PrevEnd = T.getEndLocation();
  if (T.isNot(tok::eof))
    ++Index;
  return T;
}

bool Parser::tryConsume(tok::TokenKind Kind) {
  if (cur().isNot(Kind))
    return false;
  consume();
  return true;
}

bool Parser::expect(tok::TokenKind Kind, const llvm::Twine &Context) {
  if (tryConsume(Kind))
    return true;
  llvm::SMLoc Loc = Kind == tok::semi ? PrevEnd : cur().getLocation();
  error(Loc, llvm::Twine("expected '") + tok::getSpelling(Kind) + "' " + Context);
  return false;
}

void Parser::error(llvm::SMLoc Loc, const llvm::Twine &Msg) {
  Diags.error(Loc, Msg);
}

//===----------------------------------------------------------------------===//
// Error recovery
//===----------------------------------------------------------------------===//

void Parser::skipToStmtEnd() {
  unsigned Depth = 0;
  while (cur().isNot(tok::eof)) {
    switch (cur().getKind()) {
    case tok::semi:
      if (Depth == 0) {
        consume();
        return;
      }
      break;
    case tok::l_brace:
    case tok::l_paren:
    case tok::l_square:
      ++Depth;
      break;
    case tok::r_brace:
      // The '}' of the enclosing block: leave it for the block to consume.
      if (Depth == 0)
        return;
      // A block that closes back at the starting level ends the statement:
      // "if (bad) { ... }" has no ';' of its own to stop at.
      if (--Depth == 0) {
        consume();
        return;
      }
      break;
    case tok::r_paren:
    case tok::r_square:
      if (Depth != 0)
        --Depth;
      break;
    default:
      break;
    }
    consume();
  }
}

void Parser::skipToNextTopLevelDecl() {
  unsigned Depth = 0;
  while (cur().isNot(tok::eof)) {
    tok::TokenKind Kind = consume().getKind();
    if (Kind == tok::l_brace) {
      ++Depth;
    } else if (Kind == tok::r_brace) {
      // The end of a function body ends the declaration.
      if (Depth <= 1)
        return;
      --Depth;
    } else if (Kind == tok::semi && Depth == 0) {
      return;
    }
  }
}

//===----------------------------------------------------------------------===//
// Types
//===----------------------------------------------------------------------===//

std::optional<BuiltinTypeKind> kern::getBuiltinTypeKind(tok::TokenKind Kind) {
  switch (Kind) {
  case tok::kw_void:
    return BuiltinTypeKind::Void;
  case tok::kw_bool:
    return BuiltinTypeKind::Bool;
  case tok::kw_char:
    return BuiltinTypeKind::Char;
  case tok::kw_int8_t:
    return BuiltinTypeKind::Int8;
  case tok::kw_int16_t:
    return BuiltinTypeKind::Int16;
  case tok::kw_int32_t:
    return BuiltinTypeKind::Int32;
  case tok::kw_int64_t:
    return BuiltinTypeKind::Int64;
  case tok::kw_uint8_t:
    return BuiltinTypeKind::UInt8;
  case tok::kw_uint16_t:
    return BuiltinTypeKind::UInt16;
  case tok::kw_uint32_t:
    return BuiltinTypeKind::UInt32;
  case tok::kw_uint64_t:
    return BuiltinTypeKind::UInt64;
  case tok::kw_size_t:
    return BuiltinTypeKind::Size;
  case tok::kw_ptrdiff_t:
    return BuiltinTypeKind::PtrDiff;
  case tok::kw_float:
    return BuiltinTypeKind::Float;
  case tok::kw_double:
    return BuiltinTypeKind::Double;
  case tok::kw_auto:
    return BuiltinTypeKind::Auto;
  default:
    return std::nullopt;
  }
}

bool Parser::isStartOfDeclaration() const {
  switch (cur().getKind()) {
  case tok::kw_const:
  case tok::kw_constexpr:
  case tok::kw_constinit:
  case tok::kw_static:
  case tok::kw_auto:
    return true;
  default:
    if (!getBuiltinTypeKind(cur().getKind()))
      return false;
    // "int32_t(x)" is a functional cast. A declarator cannot be parenthesized
    // (spec §3.1), so a type followed by '(' is never a declaration.
    return peek().isNot(tok::l_paren);
  }
}

// type:
//   'const'? builtin-type 'const'? ('*' 'const'?)*
TypeRepr *Parser::parseType() {
  llvm::SMLoc Start = cur().getLocation();

  bool IsConst = tryConsume(tok::kw_const);

  std::optional<BuiltinTypeKind> BK = getBuiltinTypeKind(cur().getKind());
  if (!BK) {
    if (cur().is(tok::identifier))
      errorAtCur("unknown type name '" + cur().getText() + "'");
    else
      errorAtCur("expected a type");
    return nullptr;
  }
  consume();

  // "T const" means the same as "const T".
  if (cur().is(tok::kw_const)) {
    if (IsConst)
      errorAtCur("duplicate 'const'");
    IsConst = true;
    consume();
  }

  TypeRepr *T = Ctx.create<BuiltinTypeRepr>(*BK, IsConst, rangeFrom(Start));
  while (tryConsume(tok::star)) {
    bool IsPointerConst = tryConsume(tok::kw_const);
    T = Ctx.create<PointerTypeRepr>(T, IsPointerConst, rangeFrom(Start));
  }

  if (cur().isOneOf(tok::amp, tok::ampamp)) {
    errorAtCur("reference types are not implemented yet");
    return nullptr;
  }
  return T;
}

//===----------------------------------------------------------------------===//
// Declarations
//===----------------------------------------------------------------------===//

TranslationUnit *Parser::parseTranslationUnit() {
  llvm::SmallVector<Decl *, 16> Decls;
  while (cur().isNot(tok::eof)) {
    // A stray ';' at file scope is harmless, as in C++.
    if (tryConsume(tok::semi))
      continue;
    if (Decl *D = parseTopLevelDecl())
      Decls.push_back(D);
    else
      skipToNextTopLevelDecl();
  }
  return Ctx.create<TranslationUnit>(Ctx.copyArray<Decl *>(Decls));
}

// top-level-decl:
//   'extern' "C" type name function-rest
//   type name function-rest
//   'constexpr'? type name initializer ';'
Decl *Parser::parseTopLevelDecl() {
  llvm::SMLoc Start = cur().getLocation();

  bool IsExternC = false;
  if (tryConsume(tok::kw_extern)) {
    if (cur().isNot(tok::string_literal) || cur().getText() != "\"C\"") {
      errorAtCur("expected \"C\" after 'extern'; only extern \"C\" is supported");
      return nullptr;
    }
    consume();
    if (cur().is(tok::l_brace)) {
      errorAtCur("extern \"C\" blocks are not supported; write extern \"C\" in "
                 "front of each declaration");
      return nullptr;
    }
    IsExternC = true;
  }

  if (cur().is(tok::kw_static)) {
    errorAtCur("'static' is not allowed at namespace scope; a declaration is "
               "private to its module unless it is exported");
    return nullptr;
  }

  bool IsConstexpr = tryConsume(tok::kw_constexpr);

  TypeRepr *Type = parseType();
  if (!Type)
    return nullptr;

  if (cur().is(tok::l_paren)) {
    errorAtCur("a declarator cannot be parenthesized; give a function pointer "
               "type a name with 'using'");
    return nullptr;
  }
  if (cur().isNot(tok::identifier)) {
    errorAtCur("expected a name after the type");
    return nullptr;
  }
  Token Name = consume();

  if (cur().is(tok::l_paren)) {
    if (IsConstexpr) {
      error(Start, "constexpr functions are not implemented yet");
      return nullptr;
    }
    return parseFunctionAfterName(Start, Type, Name, IsExternC);
  }

  if (IsExternC) {
    error(Start, "extern \"C\" can only be applied to a function");
    return nullptr;
  }
  return parseVarDeclAfterName(Start, IsConstexpr, Type, Name,
                               /*InForInit=*/false);
}

// function-rest:
//   '(' param-list? ')' ('->' type)? (';' | compound-stmt)
// param-list:
//   param (',' param)* (',' '...')?
//   '...'
FunctionDecl *Parser::parseFunctionAfterName(llvm::SMLoc Start,
                                             TypeRepr *ReturnType, Token Name,
                                             bool IsExternC) {
  consume(); // '('

  llvm::SmallVector<ParamDecl *, 8> Params;
  bool IsVariadic = false;
  if (cur().isNot(tok::r_paren)) {
    do {
      if (tryConsume(tok::ellipsis)) {
        IsVariadic = true;
        if (cur().is(tok::comma)) {
          errorAtCur("'...' must be the last parameter");
          return nullptr;
        }
        break;
      }
      ParamDecl *P = parseParam();
      if (!P)
        return nullptr;
      Params.push_back(P);
    } while (tryConsume(tok::comma));
  }
  if (!expect(tok::r_paren, "to close the parameter list"))
    return nullptr;

  // auto f() -> T
  if (cur().is(tok::arrow)) {
    const auto *Leading = llvm::dyn_cast<BuiltinTypeRepr>(ReturnType);
    if (!Leading || Leading->getBuiltinKind() != BuiltinTypeKind::Auto) {
      errorAtCur("a trailing return type requires 'auto' before the function "
                 "name");
      return nullptr;
    }
    consume();
    ReturnType = parseType();
    if (!ReturnType)
      return nullptr;
  }

  CompoundStmt *Body = nullptr;
  if (cur().is(tok::l_brace)) {
    Body = parseCompoundStmt();
    if (!Body)
      return nullptr;
  } else if (!expect(tok::semi, "after function declaration")) {
    return nullptr;
  }

  return Ctx.create<FunctionDecl>(ReturnType, Name.getText(),
                                  Name.getLocation(),
                                  Ctx.copyArray<ParamDecl *>(Params), Body,
                                  IsExternC, IsVariadic, rangeFrom(Start));
}

// param:
//   type name?
ParamDecl *Parser::parseParam() {
  llvm::SMLoc Start = cur().getLocation();
  TypeRepr *Type = parseType();
  if (!Type)
    return nullptr;

  llvm::StringRef Name;
  llvm::SMLoc NameLoc = cur().getLocation();
  if (cur().is(tok::identifier))
    Name = consume().getText();

  if (cur().is(tok::l_square)) {
    errorAtCur("C array parameters are not part of Kern; pass a pointer or a "
               "'std::span'");
    return nullptr;
  }
  if (cur().is(tok::l_paren)) {
    errorAtCur("a declarator cannot be parenthesized; give a function pointer "
               "type a name with 'using'");
    return nullptr;
  }
  if (cur().is(tok::equal)) {
    errorAtCur("default arguments are not implemented yet");
    return nullptr;
  }
  return Ctx.create<ParamDecl>(Type, Name, NameLoc, rangeFrom(Start));
}

// var-decl:
//   'constexpr'? type name initializer ';'
VarDecl *Parser::parseVarDecl(bool InForInit) {
  llvm::SMLoc Start = cur().getLocation();

  if (cur().is(tok::kw_static)) {
    errorAtCur("static local variables are not implemented yet");
    return nullptr;
  }
  if (cur().is(tok::kw_constinit)) {
    errorAtCur("'constinit' is not implemented yet");
    return nullptr;
  }
  bool IsConstexpr = tryConsume(tok::kw_constexpr);

  TypeRepr *Type = parseType();
  if (!Type)
    return nullptr;

  if (cur().is(tok::l_paren)) {
    errorAtCur("a declarator cannot be parenthesized; give a function pointer "
               "type a name with 'using'");
    return nullptr;
  }
  if (cur().isNot(tok::identifier)) {
    errorAtCur("expected a variable name after the type");
    return nullptr;
  }
  Token Name = consume();
  return parseVarDeclAfterName(Start, IsConstexpr, Type, Name, InForInit);
}

// initializer:
//   <empty>
//   '=' expression
//   '{' (expression (',' expression)*)? '}'
//
// These are the only forms (spec §3.2). The C++ forms that Kern bans are
// recognized here so that each gets an error saying what to write instead.
VarDecl *Parser::parseVarDeclAfterName(llvm::SMLoc Start, bool IsConstexpr,
                                       TypeRepr *Type, Token Name,
                                       bool InForInit) {
  VarDecl::InitStyle Style = VarDecl::InitStyle::None;
  llvm::SmallVector<Expr *, 2> Args;

  if (tryConsume(tok::equal)) {
    if (cur().is(tok::l_brace)) {
      errorAtCur("list initialization with '= {...}' is not implemented yet");
      return nullptr;
    }
    Expr *Init = parseExpression();
    if (!Init)
      return nullptr;
    Style = VarDecl::InitStyle::Copy;
    Args.push_back(Init);
  } else if (tryConsume(tok::l_brace)) {
    Style = VarDecl::InitStyle::Direct;
    if (cur().isNot(tok::r_brace)) {
      do {
        Expr *Arg = parseExpression();
        if (!Arg)
          return nullptr;
        Args.push_back(Arg);
      } while (tryConsume(tok::comma));
    }
    if (!expect(tok::r_brace, "to close the initializer"))
      return nullptr;
  } else if (cur().is(tok::l_paren)) {
    // "T x(args);" is where C++'s most vexing parse comes from.
    errorAtCur("'" + Name.getText() + "(...)' is not a valid initializer; "
               "write '" + Name.getText() + "{...}' or '" + Name.getText() +
               " = ...'");
    return nullptr;
  } else if (cur().is(tok::l_square)) {
    errorAtCur("C arrays are not part of Kern; use 'array<T, N>'");
    return nullptr;
  } else if (InForInit && cur().is(tok::colon)) {
    errorAtCur("range-based for loops are not implemented yet");
    return nullptr;
  }

  if (cur().is(tok::comma)) {
    errorAtCur("a declaration introduces exactly one name; write a separate "
               "declaration for each variable");
    return nullptr;
  }
  // A for-loop header needs its ';' to make sense of what follows; anywhere
  // else a missing ';' is reported and the declaration is kept.
  if (!expect(tok::semi, "after variable declaration") && InForInit)
    return nullptr;

  return Ctx.create<VarDecl>(Type, Name.getText(), Name.getLocation(), Style,
                             Ctx.copyArray<Expr *>(Args), IsConstexpr,
                             rangeFrom(Start));
}
