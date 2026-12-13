#include "lex/Lexer.h"

#include "basic/Diagnostic.h"
#include "llvm/ADT/StringExtras.h"
#include "llvm/ADT/StringMap.h"
#include "llvm/Support/MemoryBuffer.h"

using namespace kern;

// The buffer ends with a '\0' sentinel, so reading Cur[1] is always safe while
// Cur has not reached BufEnd, and reading Cur[2] is safe as long as Cur[1] is
// not '\0'. All lookahead below relies on this instead of comparing against
// BufEnd every time.

static bool isIdentStart(char C) { return llvm::isAlpha(C) || C == '_'; }
static bool isIdentContinue(char C) { return llvm::isAlnum(C) || C == '_'; }
static bool isBinaryDigit(char C) { return C == '0' || C == '1'; }
static bool isDecimalDigit(char C) { return llvm::isDigit(C); }
static bool isHexDigit(char C) { return llvm::isHexDigit(C); }

Lexer::Lexer(const llvm::MemoryBuffer &Buffer, DiagnosticEngine &Diags)
    : Diags(Diags), BufEnd(Buffer.getBufferEnd()),
      Cur(Buffer.getBufferStart()) {
  assert(*BufEnd == '\0' && "source buffer must be null-terminated");
}

void Lexer::error(const char *Loc, const llvm::Twine &Msg) {
  Diags.error(llvm::SMLoc::getFromPointer(Loc), Msg);
}

std::vector<Token> Lexer::lexAll() {
  std::vector<Token> Tokens;
  do {
    Tokens.push_back(lex());
  } while (Tokens.back().isNot(tok::eof));
  return Tokens;
}

Token Lexer::lex() {
  while (true) {
    skipTrivia();

    const char *Start = Cur;
    if (atEnd())
      return formToken(tok::eof, Start);

    char C = *Cur;

    // c"..." must be checked before identifiers, or the c would lex as one.
    if (C == 'c' && Cur[1] == '"') {
      ++Cur;
      return lexStringLiteral(Start, tok::c_string_literal);
    }
    if (isIdentStart(C))
      return lexIdentifierOrKeyword(Start);
    if (isDecimalDigit(C) || (C == '.' && isDecimalDigit(Cur[1])))
      return lexNumber(Start);
    if (C == '"')
      return lexStringLiteral(Start, tok::string_literal);
    if (C == '\'')
      return lexCharLiteral(Start);

    tok::TokenKind Kind = lexPunctuator();
    if (Kind != tok::NUM_TOKENS)
      return formToken(Kind, Start);

    // Not a character we know: report it, skip it, and lex the next token.
    diagnoseUnexpectedChar();
  }
}

//===----------------------------------------------------------------------===//
// Whitespace and comments
//===----------------------------------------------------------------------===//

void Lexer::skipTrivia() {
  while (true) {
    switch (*Cur) {
    case ' ':
    case '\t':
    case '\n':
    case '\r':
    case '\f':
    case '\v':
      ++Cur;
      continue;
    case '/':
      if (Cur[1] == '/') {
        while (!atEnd() && *Cur != '\n')
          ++Cur;
        continue;
      }
      if (Cur[1] == '*') {
        skipBlockComment();
        continue;
      }
      return;
    default:
      return;
    }
  }
}

// Block comments nest (spec §1), so the depth has to be counted.
void Lexer::skipBlockComment() {
  const char *Start = Cur;
  Cur += 2;
  unsigned Depth = 1;
  while (Depth != 0) {
    if (atEnd()) {
      error(Start, "unterminated /* comment");
      return;
    }
    if (Cur[0] == '/' && Cur[1] == '*') {
      ++Depth;
      Cur += 2;
    } else if (Cur[0] == '*' && Cur[1] == '/') {
      --Depth;
      Cur += 2;
    } else {
      ++Cur;
    }
  }
}

//===----------------------------------------------------------------------===//
// Identifiers and keywords
//===----------------------------------------------------------------------===//

namespace {
/// What an identifier-like spelling means: a keyword, or a C++ keyword that
/// Kern dropped (Kind is identifier and Hint says what to write instead).
struct KeywordInfo {
  tok::TokenKind Kind;
  const char *Hint;
};
} // namespace

// Every identifier is looked up here, so this is one hash and one compare
// rather than a comparison against each keyword in turn. The table is built
// once per process; initializing a function-local static is thread-safe, and
// after that it is only read.
static const llvm::StringMap<KeywordInfo> &keywordTable() {
  static const llvm::StringMap<KeywordInfo> Table = [] {
    llvm::StringMap<KeywordInfo> T;
    // Removed keywords go in first, so that they win if a spelling were
    // listed both ways.
#define REMOVED_KEYWORD(Spelling, Hint)                                        \
  T.try_emplace(#Spelling, KeywordInfo{tok::identifier, Hint});
#include "basic/TokenKinds.def"
#define KEYWORD(Spelling)                                                      \
  T.try_emplace(#Spelling, KeywordInfo{tok::kw_##Spelling, nullptr});
#include "basic/TokenKinds.def"
    return T;
  }();
  return Table;
}

Token Lexer::lexIdentifierOrKeyword(const char *Start) {
  while (isIdentContinue(*Cur))
    ++Cur;
  llvm::StringRef Text(Start, Cur - Start);

  const auto &Table = keywordTable();
  auto It = Table.find(Text);
  if (It == Table.end())
    return Token(tok::identifier, Text);

  // A C++ keyword that Kern dropped: report it with what to write instead,
  // then carry on as if it were an identifier to avoid a cascade of errors.
  if (const char *Hint = It->second.Hint) {
    error(Start, "'" + Text + "' is not part of Kern; " + Hint);
    return Token(tok::identifier, Text);
  }
  return Token(It->second.Kind, Text);
}

//===----------------------------------------------------------------------===//
// Numeric literals
//===----------------------------------------------------------------------===//

// This only validates the spelling and tells integers from floats. The value
// is computed during semantic analysis, because the type of an integer literal
// depends on context.
Token Lexer::lexNumber(const char *Start) {
  // Reads a run of digits. A ' separator is allowed only between two digits.
  auto LexDigits = [this](bool (*IsDigit)(char)) {
    bool Any = false;
    while (true) {
      if (IsDigit(*Cur)) {
        ++Cur;
        Any = true;
      } else if (*Cur == '\'' && Any && IsDigit(Cur[1])) {
        ++Cur;
      } else {
        return Any;
      }
    }
  };

  // Letters or digits glued to the end of a literal, as in 10u or 1.5x:
  // report them and consume them as part of the token.
  auto DiagnoseSuffix = [this](bool IsFloat) {
    const char *SuffixStart = Cur;
    while (isIdentContinue(*Cur))
      ++Cur;
    if (Cur == SuffixStart)
      return;
    llvm::StringRef Suffix(SuffixStart, Cur - SuffixStart);
    if (IsFloat)
      error(SuffixStart, "invalid suffix '" + Suffix +
                             "' on floating-point literal; only 'f' is allowed");
    else
      error(SuffixStart,
            "invalid suffix '" + Suffix +
                "' on integer literal; integer literals have no suffixes, "
                "their type comes from context");
  };

  if (Cur[0] == '0' && (Cur[1] == 'x' || Cur[1] == 'X')) {
    Cur += 2;
    if (!LexDigits(isHexDigit))
      error(Start, "hexadecimal literal has no digits");
    DiagnoseSuffix(/*IsFloat=*/false);
    return formToken(tok::integer_literal, Start);
  }

  if (Cur[0] == '0' && (Cur[1] == 'b' || Cur[1] == 'B')) {
    Cur += 2;
    if (!LexDigits(isBinaryDigit))
      error(Start, "binary literal has no digits");
    if (isDecimalDigit(*Cur)) {
      error(Cur, llvm::Twine("invalid digit '") + llvm::Twine(*Cur) +
                     "' in binary literal");
      LexDigits(isDecimalDigit);
    }
    DiagnoseSuffix(/*IsFloat=*/false);
    return formToken(tok::integer_literal, Start);
  }

  bool IsFloat = false;

  // Integer part. A literal like ".5" has none.
  LexDigits(isDecimalDigit);
  bool HasLeadingZero = Start[0] == '0' && Cur - Start > 1;

  // Fraction. The first dot of "..." is not a decimal point.
  if (*Cur == '.' && Cur[1] != '.') {
    IsFloat = true;
    ++Cur;
    LexDigits(isDecimalDigit);
  }

  // Exponent. The e belongs to the literal only if digits really follow it.
  if (*Cur == 'e' || *Cur == 'E') {
    bool HasSign = Cur[1] == '+' || Cur[1] == '-';
    if (isDecimalDigit(Cur[HasSign ? 2 : 1])) {
      IsFloat = true;
      Cur += HasSign ? 2 : 1;
      LexDigits(isDecimalDigit);
    }
  }

  if (IsFloat && (*Cur == 'f' || *Cur == 'F'))
    ++Cur;

  // In C and C++, 010 is octal 8. Kern has no octal literals, so an integer
  // with a leading zero is an error rather than silently meaning decimal 10.
  if (!IsFloat && HasLeadingZero)
    error(Start, "integer literal cannot have leading zeros; C-style octal "
                 "literals are not supported");

  DiagnoseSuffix(IsFloat);
  return formToken(IsFloat ? tok::float_literal : tok::integer_literal, Start);
}

//===----------------------------------------------------------------------===//
// Character and string literals
//===----------------------------------------------------------------------===//

// Called with Cur at the backslash. Supports \n \t \r \0 \\ \' \" and two
// forms of hex escape:
//
//   \xH, \xHH   one or two hex digits, as in C++. C++ lets \x swallow every
//               hex digit that follows, so "\x41BC" is one out-of-range
//               escape there. Kern rejects a third digit outright instead of
//               giving the same text a different meaning.
//   \x{H...}    the delimited form from C++23, which has no such ambiguity.
//
// Whether the value fits in a char is checked during semantic analysis.
void Lexer::lexEscape() {
  const char *Start = Cur;
  ++Cur;
  switch (*Cur) {
  case 'n':
  case 't':
  case 'r':
  case '0':
  case '\\':
  case '\'':
  case '"':
    ++Cur;
    return;
  case 'x':
    ++Cur;
    if (*Cur == '{') {
      ++Cur;
      const char *Digits = Cur;
      while (isHexDigit(*Cur))
        ++Cur;
      if (*Cur != '}')
        error(Start, "\\x{ must be closed by '}' after its hexadecimal digits");
      else if (Cur == Digits)
        error(Start, "\\x{} has no hexadecimal digits");
      if (*Cur == '}')
        ++Cur;
      return;
    }
    if (!isHexDigit(*Cur)) {
      error(Start, "\\x must be followed by hexadecimal digits");
      return;
    }
    ++Cur;
    if (isHexDigit(*Cur))
      ++Cur;
    if (isHexDigit(*Cur)) {
      error(Start, "\\x takes at most two hexadecimal digits; write \\x{...} "
                   "or split the string literal");
      while (isHexDigit(*Cur))
        ++Cur;
    }
    return;
  case '\n':
    // A backslash at the end of a line: the caller reports the unterminated
    // literal.
    return;
  default:
    if (atEnd())
      return;
    error(Start, llvm::Twine("unknown escape sequence '\\") +
                     llvm::Twine(*Cur) + "'");
    ++Cur;
    return;
  }
}

// Called with Cur at the opening double quote.
Token Lexer::lexStringLiteral(const char *Start, tok::TokenKind Kind) {
  ++Cur;
  while (true) {
    if (atEnd() || *Cur == '\n') {
      error(Start, "unterminated string literal");
      break;
    }
    if (*Cur == '"') {
      ++Cur;
      break;
    }
    if (*Cur == '\\')
      lexEscape();
    else
      ++Cur;
  }
  return formToken(Kind, Start);
}

// Called with Cur at the opening single quote. A char is one UTF-8 code unit
// (spec §4.1), so the literal holds exactly one ASCII character or one escape.
Token Lexer::lexCharLiteral(const char *Start) {
  ++Cur;

  if (*Cur == '\'') {
    ++Cur;
    error(Start, "empty character literal");
    return formToken(tok::char_literal, Start);
  }

  bool NonAscii = false;
  if (*Cur == '\\')
    lexEscape();
  else if (!atEnd() && *Cur != '\n') {
    NonAscii = static_cast<unsigned char>(*Cur) >= 0x80;
    ++Cur;
  }

  if (*Cur == '\'' && !NonAscii) {
    ++Cur;
    return formToken(tok::char_literal, Start);
  }

  // Something is wrong. Look for a closing quote later on this line to tell
  // "too much content" apart from "never closed".
  const char *End = Cur;
  while (End != BufEnd && *End != '\n' && *End != '\'')
    ++End;
  if (End != BufEnd && *End == '\'') {
    Cur = End + 1;
    if (NonAscii)
      error(Start, "character literal must be a single ASCII character; "
                   "'char' is one UTF-8 code unit");
    else
      error(Start, "character literal must contain exactly one character");
  } else {
    error(Start, "unterminated character literal");
  }
  return formToken(tok::char_literal, Start);
}

//===----------------------------------------------------------------------===//
// Punctuators
//===----------------------------------------------------------------------===//

// Punctuators use maximal munch: <<= is one token, never << followed by =.
// On success this advances Cur and returns the kind. If the current character
// does not start a punctuator it returns NUM_TOKENS and leaves Cur alone.
//
// Note that >> is always one token here. The >> that closes
// vector<vector<int32_t>> has to be split into two >, which the parser does
// inside template argument lists (the C++11 rule).
tok::TokenKind Lexer::lexPunctuator() {
  auto Take = [this](unsigned Len, tok::TokenKind Kind) {
    Cur += Len;
    return Kind;
  };

  char C1 = Cur[1];
  char C2 = C1 == '\0' ? '\0' : Cur[2];

  switch (*Cur) {
  case '{':
    return Take(1, tok::l_brace);
  case '}':
    return Take(1, tok::r_brace);
  case '[':
    return Take(1, tok::l_square);
  case ']':
    return Take(1, tok::r_square);
  case '(':
    return Take(1, tok::l_paren);
  case ')':
    return Take(1, tok::r_paren);
  case ';':
    return Take(1, tok::semi);
  case ',':
    return Take(1, tok::comma);
  case '?':
    return Take(1, tok::question);
  case '~':
    return Take(1, tok::tilde);
  case ':':
    return C1 == ':' ? Take(2, tok::coloncolon) : Take(1, tok::colon);
  case '.':
    if (C1 == '.' && C2 == '.')
      return Take(3, tok::ellipsis);
    return Take(1, tok::period);
  case '!':
    return C1 == '=' ? Take(2, tok::exclaimequal) : Take(1, tok::exclaim);
  case '=':
    return C1 == '=' ? Take(2, tok::equalequal) : Take(1, tok::equal);
  case '+':
    if (C1 == '+')
      return Take(2, tok::plusplus);
    return C1 == '=' ? Take(2, tok::plusequal) : Take(1, tok::plus);
  case '-':
    if (C1 == '-')
      return Take(2, tok::minusminus);
    if (C1 == '>')
      return Take(2, tok::arrow);
    return C1 == '=' ? Take(2, tok::minusequal) : Take(1, tok::minus);
  case '*':
    return C1 == '=' ? Take(2, tok::starequal) : Take(1, tok::star);
  case '/':
    return C1 == '=' ? Take(2, tok::slashequal) : Take(1, tok::slash);
  case '%':
    return C1 == '=' ? Take(2, tok::percentequal) : Take(1, tok::percent);
  case '^':
    return C1 == '=' ? Take(2, tok::caretequal) : Take(1, tok::caret);
  case '&':
    if (C1 == '&')
      return Take(2, tok::ampamp);
    return C1 == '=' ? Take(2, tok::ampequal) : Take(1, tok::amp);
  case '|':
    if (C1 == '|')
      return Take(2, tok::pipepipe);
    return C1 == '=' ? Take(2, tok::pipeequal) : Take(1, tok::pipe);
  case '<':
    if (C1 == '=')
      return C2 == '>' ? Take(3, tok::spaceship) : Take(2, tok::lessequal);
    if (C1 == '<')
      return C2 == '=' ? Take(3, tok::lesslessequal) : Take(2, tok::lessless);
    return Take(1, tok::less);
  case '>':
    if (C1 == '=')
      return Take(2, tok::greaterequal);
    if (C1 == '>')
      return C2 == '=' ? Take(3, tok::greatergreaterequal)
                       : Take(2, tok::greatergreater);
    return Take(1, tok::greater);
  default:
    return tok::NUM_TOKENS;
  }
}

void Lexer::diagnoseUnexpectedChar() {
  const char *Loc = Cur;
  unsigned char C = *Cur;
  ++Cur;

  if (C >= 0x80) {
    // Report a multi-byte UTF-8 character once: skip its continuation bytes.
    while (!atEnd() && (static_cast<unsigned char>(*Cur) & 0xC0) == 0x80)
      ++Cur;
    error(Loc, "non-ASCII character outside of a string literal or comment; "
               "identifiers must be ASCII");
  } else if (C == '#') {
    error(Loc, "'#' is not valid here; Kern has no preprocessor");
  } else if (C == '\0') {
    error(Loc, "null character in source file");
  } else {
    error(Loc, llvm::Twine("unexpected character '") +
                   llvm::Twine(static_cast<char>(C)) + "'");
  }
}
