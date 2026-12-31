#include "lex/Lexer.h"

#include "basic/Diagnostic.h"
#include "llvm/ADT/StringExtras.h"
#include "llvm/ADT/StringMap.h"
#include "llvm/ADT/StringSwitch.h"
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
    : Diags(Diags), BufStart(Buffer.getBufferStart()),
      BufEnd(Buffer.getBufferEnd()), Cur(Buffer.getBufferStart()) {
  assert(*BufEnd == '\0' && "source buffer must be null-terminated");
  // A UTF-8 byte order mark at the start is dropped, as in C++
  // ([lex.phases]/1.2).
  if (llvm::StringRef(Cur, BufEnd - Cur).starts_with("\xEF\xBB\xBF"))
    Cur += 3;
}

void Lexer::error(const char *Loc, const llvm::Twine &Msg) {
  Diags.error(llvm::SMLoc::getFromPointer(Loc), Msg);
}

std::vector<Token> Lexer::lexAll() {
  std::vector<Token> Tokens;
  do {
    Tokens.push_back(lex());
    // "std::size_t", "std::int32_t": C++ declares these in std, Kern has
    // them as built-in types. One error, then the type as if written alone.
    size_t N = Tokens.size();
    if (N >= 3 &&
        Tokens.back().isOneOf(tok::kw_int8_t, tok::kw_int16_t,
                              tok::kw_int32_t, tok::kw_int64_t,
                              tok::kw_uint8_t, tok::kw_uint16_t,
                              tok::kw_uint32_t, tok::kw_uint64_t,
                              tok::kw_size_t, tok::kw_ptrdiff_t,
                              tok::kw_nullptr_t) &&
        Tokens[N - 2].is(tok::coloncolon) && Tokens[N - 3].is(tok::identifier) &&
        Tokens[N - 3].getText() == "std") {
      Diags.error(Tokens[N - 3].getLocation(),
                  "'" + Tokens.back().getText() +
                      "' is a built-in type in Kern, not a name in 'std'; "
                      "write it without 'std::'");
      Token Type = Tokens.back();
      Tokens.resize(N - 3);
      if (!Tokens.empty() && Tokens.back().is(tok::coloncolon))
        Tokens.pop_back();
      Tokens.push_back(Type);
    }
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
    if (isIdentStart(C) || (C == '$' && isIdentContinue(Cur[1]))) {
      const char *End = Cur;
      while (isIdentContinue(*End))
        ++End;
      if (*End == '"' || *End == '\'') {
        llvm::StringRef Prefix(Start, End - Start);
        if (diagnoseLiteralPrefix(Prefix)) {
          // The prefix and the literal are one token, which semantic
          // analysis leaves alone: the error is reported.
          Cur = End;
          if (Prefix.ends_with("R") && *Cur == '"')
            return lexRawStringLiteral(Start);
          return *Cur == '"' ? lexStringLiteral(Start, tok::string_literal)
                             : lexCharLiteral(Start);
        }
      }
      return lexIdentifierOrKeyword(Start);
    }
    if (isDecimalDigit(C) || (C == '.' && isDecimalDigit(Cur[1])))
      return lexNumber(Start);
    if (C == '\\' && isLineSplice(Cur)) {
      error(Cur, "Kern does not join lines with '\\'; a statement can go on "
                 "across lines as it is");
      ++Cur;
      continue;
    }
    if (C == '"')
      return lexStringLiteral(Start, tok::string_literal);
    if (C == '\'')
      return lexCharLiteral(Start);

    if (isDirective(Cur)) {
      diagnoseDirective();
      continue;
    }

    // C++'s digraphs ([lex.digraph]): reported, then taken as the token they
    // spell. "<::" is "<" "::", as in C++ ([lex.pptoken]/3.2).
    if (const char *Primary = digraphFor(Cur)) {
      error(Cur, llvm::Twine("Kern has no digraphs; write '") + Primary + "'");
      tok::TokenKind Kind = llvm::StringSwitch<tok::TokenKind>(Primary)
                                .Case("{", tok::l_brace)
                                .Case("}", tok::r_brace)
                                .Case("[", tok::l_square)
                                .Default(tok::r_square);
      Cur += 2;
      return formToken(Kind, Start);
    }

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
        const char *Last = nullptr; // the last character not a space
        // A CR alone ends a line too ([lex.phases]/1).
        while (!atEnd() && *Cur != '\n' &&
               !(*Cur == '\r' && Cur[1] != '\n')) {
          if (*Cur != ' ' && *Cur != '\t' && *Cur != '\r')
            Last = Cur;
          ++Cur;
        }
        // C++ joins the next line to this one ([lex.phases]/2), so the
        // comment would go on there; Kern joins no lines. Rather than give
        // the same text two meanings, it is an error.
        if (Last && *Last == '\\')
          error(Last, "a // comment cannot end in '\\': in C++ it would go "
                      "on into the next line");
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

// Whether the '#' or "%:" at P begins a line, as a preprocessing directive
// does ([cpp.pre]/1).
bool Lexer::isDirective(const char *P) const {
  if (*P != '#' && !(P[0] == '%' && P[1] == ':'))
    return false;
  while (P != BufStart && (P[-1] == ' ' || P[-1] == '\t'))
    --P;
  return P == BufStart || P[-1] == '\n' || P[-1] == '\r';
}

// Called with Cur at the '#': says what Kern has instead, and skips the
// directive, so that nothing in it is reported again.
void Lexer::diagnoseDirective() {
  const char *Loc = Cur;
  Cur += *Cur == '#' ? 1 : 2;
  while (*Cur == ' ' || *Cur == '\t')
    ++Cur;
  const char *NameStart = Cur;
  while (isIdentContinue(*Cur))
    ++Cur;
  llvm::StringRef Name(NameStart, Cur - NameStart);
  const char *RestStart = Cur;
  // It ends with the line, unless a '\' or a comment takes it further.
  while (!atEnd() && *Cur != '\n') {
    if (*Cur == '\\' && isLineSplice(Cur)) {
      while (!atEnd() && *Cur != '\n')
        ++Cur;
      if (!atEnd())
        ++Cur;
    } else if (Cur[0] == '/' && Cur[1] == '*') {
      skipBlockComment();
    } else if (*Cur == '"') {
      ++Cur;
      while (!atEnd() && *Cur != '"' && *Cur != '\n')
        Cur += *Cur == '\\' && Cur[1] != '\n' && Cur + 1 != BufEnd ? 2 : 1;
      if (*Cur == '"')
        ++Cur;
    } else {
      ++Cur;
    }
  }
  llvm::StringRef Rest = llvm::StringRef(RestStart, Cur - RestStart).trim();
  llvm::StringRef Word =
      Rest.take_until([](char C) { return llvm::isSpace(C); });
  // One error for "#if" to "#endif".
  if (Name.starts_with("if"))
    ++OpenConditionals;
  else if (OpenConditionals != 0 &&
           (Name.starts_with("el") || Name == "endif")) {
    OpenConditionals -= Name == "endif";
    return;
  }

  const char *Instead = "";
  if (Name == "include" && Rest.starts_with("<"))
    Instead = Rest.take_until([](char C) { return C == '>'; }).ends_with(".h")
                  ? "; declare the C functions you call, as in "
                    "'extern \"C\" int32_t getpid();'"
                  : "; write 'import std;' for the standard library";
  else if (Name == "include")
    Instead = "; write 'import' and the name of the module";
  else if (Name == "define")
    Instead = Word.contains('(') ? "; write a function or a template"
                                 : "; write a 'constexpr' variable for a value";
  else if (Name.starts_with("if"))
    Instead = "; inside a function, 'if constexpr' chooses while compiling, "
              "and 'std::target' says what for";
  else if (Name == "error" || Name == "warning")
    Instead = "; 'static_assert' stops the compiler with a message";
  else if (Name == "pragma" && Word == "once")
    Instead = "; a file is never read twice, so remove it";
  error(Loc, "'#" + Name + "' is not valid here; Kern has no preprocessor" +
                 Instead);
}

// The primary token of the digraph at P ("<%" is "{"), or nullptr. "%:",
// C++'s "#", only counts at the beginning of a line (isDirective).
const char *Lexer::digraphFor(const char *P) {
  if (P[0] == '<' && P[1] == '%')
    return "{";
  if (P[0] == '%' && P[1] == '>')
    return "}";
  if (P[0] == '<' && P[1] == ':' && P[2] != ':')
    return "[";
  if (P[0] == ':' && P[1] == '>')
    return "]";
  return nullptr;
}

// A backslash with only spaces after it on its line: C++'s line splice.
bool Lexer::isLineSplice(const char *P) const {
  ++P;
  while (*P == ' ' || *P == '\t' || *P == '\r')
    ++P;
  return *P == '\n' || P == BufEnd;
}

//===----------------------------------------------------------------------===//
// Identifiers and keywords
//===----------------------------------------------------------------------===//

// An identifier glued to a quote: one of C++'s encoding prefixes or a raw
// string literal. The literal itself is then lexed as an ordinary one.
bool Lexer::diagnoseLiteralPrefix(llvm::StringRef Prefix) {
  const char *Loc = Prefix.data();
  if (llvm::is_contained({"R", "u8R", "uR", "UR", "LR", "cR"}, Prefix)) {
    error(Loc, "Kern has no raw string literals; write text of several "
               "lines or with quotes in it between '\"\"\"', with escapes for "
               "the backslashes");
    return true;
  }
  if (Prefix == "u8") {
    error(Loc, "a literal is already UTF-8 in Kern; remove 'u8'");
    return true;
  }
  if (Prefix == "u" || Prefix == "U" || Prefix == "L") {
    error(Loc, "Kern has no UTF-16, UTF-32 or wide literals; a literal is "
               "UTF-8, written without a prefix");
    return true;
  }
  return false;
}

// Called with Cur at the quote of R"delim( ... )delim", only to find its
// end: the literal itself has been reported.
Token Lexer::lexRawStringLiteral(const char *Start) {
  ++Cur;
  const char *Delim = Cur;
  while (!atEnd() && *Cur != '(' && *Cur != '\n' && *Cur != '"')
    ++Cur;
  if (*Cur != '(') {
    Cur = Delim;
    return formToken(tok::string_literal, Start);
  }
  std::string Close = (")" + llvm::StringRef(Delim, Cur - Delim) + "\"").str();
  size_t At = llvm::StringRef(Cur, BufEnd - Cur).find(Close);
  if (At == llvm::StringRef::npos) {
    error(Start, "unterminated raw string literal");
    Cur = BufEnd;
  } else {
    Cur += At + Close.size();
  }
  return formToken(tok::string_literal, Start);
}

// Letters glued to the end of a string or character literal: a C++
// user-defined literal ("text"s).
void Lexer::diagnoseLiteralSuffix() {
  if (!isIdentStart(*Cur))
    return;
  const char *Start = Cur;
  while (isIdentContinue(*Cur))
    ++Cur;
  error(Start, "user-defined literals are not implemented; '" +
                   llvm::StringRef(Start, Cur - Start) +
                   "' cannot follow a literal");
}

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

bool Lexer::isRemovedKeyword(llvm::StringRef Text) {
  auto It = keywordTable().find(Text);
  return It != keywordTable().end() && It->second.Hint;
}

// "unsigned long long", "signed char", "long double", "int": C++'s
// fundamental types spelled with removed keywords ([basic.fundamental]).
// The words are read together and go on as the Kern type of the same width
// (as clang has them on the 64-bit targets), with one error. Text is the
// first word, already read.
std::optional<Token> Lexer::lexCxxIntegerType(const char *Start,
                                              llvm::StringRef Text) {
  if (!llvm::is_contained({"int", "long", "short", "signed", "unsigned"}, Text))
    return std::nullopt;
  unsigned Int = 0, Long = 0, Short = 0, Signed = 0, Unsigned = 0, Char = 0,
           Double = 0;
  auto count = [&](llvm::StringRef W) {
    unsigned *C = llvm::StringSwitch<unsigned *>(W)
                      .Case("int", &Int)
                      .Case("long", &Long)
                      .Case("short", &Short)
                      .Case("signed", &Signed)
                      .Case("unsigned", &Unsigned)
                      .Case("char", &Char)
                      .Case("double", &Double)
                      .Default(nullptr);
    if (C)
      ++*C;
    return C != nullptr;
  };
  count(Text);
  const char *End = Cur;
  while (true) {
    const char *W = End;
    while (*W == ' ' || *W == '\t')
      ++W;
    const char *E = W;
    while (isIdentContinue(*E))
      ++E;
    if (E == W || !count(llvm::StringRef(W, E - W)))
      break;
    End = E;
  }
  llvm::StringRef Words(Start, End - Start);
  // One word where a name goes ("int32_t long = 1;") is left to the
  // caller. Alone in parentheses or in a list it is a type: "(int)x",
  // "f(int, long)".
  auto IsBlank = [](char C) { return C == ' ' || C == '\t'; };
  const char *Before = Start;
  while (Before != BufStart && IsBlank(Before[-1]))
    --Before;
  const char *After = End;
  while (IsBlank(*After))
    ++After;
  bool InList = Before != BufStart && llvm::is_contained("(,", Before[-1]) &&
                llvm::is_contained(",)", *After);
  if (End == Cur && !InList &&
      (llvm::is_contained(";,)]{}", *After) ||
       (*After == '=' && After[1] != '=')))
    return std::nullopt;
  tok::TokenKind Kind = tok::identifier;
  const char *Name = nullptr;
  bool Sign = Signed + Unsigned <= 1 && Int <= 1;
  unsigned Total = Int + Long + Short + Signed + Unsigned + Char + Double;
  if (Double == 1 && Long == 1 && Total == 2)
    Kind = tok::kw_double, Name = "double";
  else if (Double || !Sign)
    Kind = tok::identifier;
  else if (Char == 1 && !Int && !Long && !Short && (Signed || Unsigned))
    Kind = Unsigned ? tok::kw_uint8_t : tok::kw_int8_t,
    Name = Unsigned ? "uint8_t" : "int8_t";
  else if (Char)
    Kind = tok::identifier;
  else if (Short == 1 && !Long)
    Kind = Unsigned ? tok::kw_uint16_t : tok::kw_int16_t,
    Name = Unsigned ? "uint16_t" : "int16_t";
  else if (!Short && (Long == 1 || Long == 2))
    Kind = Unsigned ? tok::kw_uint64_t : tok::kw_int64_t,
    Name = Unsigned ? "uint64_t" : "int64_t";
  else if (!Short && !Long)
    Kind = Unsigned ? tok::kw_uint32_t : tok::kw_int32_t,
    Name = Unsigned ? "uint32_t" : "int32_t";
  if (!Name)
    return std::nullopt;
  error(Start, "'" + Words + "' is not part of Kern; write '" + Name + "'" +
                   (Kind == tok::kw_double
                        ? "; Kern has no wider floating-point type"
                        : ""));
  Cur = End;
  return Token(Kind, Words);
}

Token Lexer::lexIdentifierOrKeyword(const char *Start) {
  const char *Dollar = nullptr;
  while (isIdentContinue(*Cur) || *Cur == '$') {
    if (*Cur == '$' && !Dollar)
      Dollar = Cur;
    ++Cur;
  }
  llvm::StringRef Text(Start, Cur - Start);
  // clang and gcc take '$' in a name; the standard does not ([lex.name]).
  // Taken as part of the name, so that it is reported once.
  if (Dollar)
    error(Dollar, "'$' cannot be part of a name");

  const auto &Table = keywordTable();
  auto It = Table.find(Text);
  if (It == Table.end())
    return Token(tok::identifier, Text);

  // A C++ keyword that Kern dropped: report it with what to write instead,
  // then carry on as if it were an identifier to avoid a cascade of errors.
  if (It->second.Hint)
    if (std::optional<Token> Type = lexCxxIntegerType(Start, Text))
      return *Type;
  if (const char *Hint = It->second.Hint) {
    if (Text == "explicit") {
      // "explicit(sizeof(T) > 4) Box(T)", skipped with its condition.
      const char *Open = Cur;
      while (*Open == ' ' || *Open == '\t')
        ++Open;
      const char *Close = Open;
      unsigned Depth = 0;
      while (*Open == '(' && *Close) {
        Depth += *Close == '(';
        if (*Close++ == ')' && --Depth == 0)
          break;
      }
      if (Close != Open) {
        error(Start, "'explicit(condition)' is not part of Kern; write the "
                     "constructor twice, one of them 'implicit', each with a "
                     "requires-clause that says when it is meant");
        Cur = Close;
        return lex();
      }
    }
    error(Start, "'" + Text + "' is not part of Kern; " + Hint);
    // C++'s alternative tokens ([lex.digraph]) go on as the operator they
    // spell, so that "a and b" reports one error.
    tok::TokenKind Alt = llvm::StringSwitch<tok::TokenKind>(Text)
                             .Case("and", tok::ampamp)
                             .Case("or", tok::pipepipe)
                             .Case("not", tok::exclaim)
                             .Case("bitand", tok::amp)
                             .Case("bitor", tok::pipe)
                             .Case("xor", tok::caret)
                             .Case("compl", tok::tilde)
                             .Case("and_eq", tok::ampequal)
                             .Case("or_eq", tok::pipeequal)
                             .Case("xor_eq", tok::caretequal)
                             .Case("not_eq", tok::exclaimequal)
                             .Default(tok::identifier);
    // Where a name goes ("int32_t xor = 1;") it stays an identifier.
    const char *Next = Cur;
    while (*Next == ' ' || *Next == '\t')
      ++Next;
    bool NameGoesHere = llvm::is_contained(";,)]{}", *Next) ||
                        (*Next == '=' && Next[1] != '=');
    if (NameGoesHere)
      Alt = tok::identifier;
    // A word that only qualifies a declaration ("static inline int32_t
    // n", "explicit S(int32_t)") goes on as if it were not written.
    else if (Text == "inline" || Text == "register" || Text == "explicit" ||
             Text == "volatile" || Text == "thread_local")
      return lex();
    return Token(Alt, Text);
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
    bool Any = LexDigits(isHexDigit);
    // A hexadecimal floating literal (C++17): 0x1.8p3 is 1.5 * 2^3. The
    // exponent is in decimal and cannot be left out, since 'e' and 'f' are
    // hexadecimal digits.
    bool IsFloat = false;
    if (*Cur == '.' && Cur[1] != '.') {
      ++Cur;
      Any |= LexDigits(isHexDigit);
      IsFloat = true;
    }
    if (!Any)
      error(Start, "hexadecimal literal has no digits");
    if (*Cur == 'p' || *Cur == 'P') {
      bool HasSign = Cur[1] == '+' || Cur[1] == '-';
      Cur += HasSign ? 2 : 1;
      if (!LexDigits(isDecimalDigit))
        error(Start, "the exponent of a hexadecimal floating literal has no "
                     "digits");
      IsFloat = true;
      if (*Cur == 'f' || *Cur == 'F')
        ++Cur;
    } else if (IsFloat) {
      error(Start, "a hexadecimal floating literal needs an exponent: 'p' "
                   "and a power of 2, as in 0x1.8p0");
    }
    DiagnoseSuffix(IsFloat);
    return formToken(IsFloat ? tok::float_literal : tok::integer_literal,
                     Start);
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

// Called with Cur at the backslash. Supports C++'s simple escapes (\n \t
// \r \a \b \f \v \\ \' \" \?), \0, the universal character names \uHHHH,
// \UHHHHHHHH and \u{H...} (written as UTF-8), and two forms of hex escape:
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
  case '0':
    // \0 followed by an octal digit is an octal escape in C++: "\01" is
    // one character there, \x01.
    if (Cur[1] >= '0' && Cur[1] <= '7') {
      error(Start, "Kern has no octal escapes; write \\x{...}");
      Cur += 2;
      while (*Cur >= '0' && *Cur <= '7')
        ++Cur;
      return;
    }
    ++Cur;
    return;
  case '1': case '2': case '3': case '4': case '5': case '6': case '7':
    error(Start, "Kern has no octal escapes; write \\x{...}");
    while (*Cur >= '0' && *Cur <= '7')
      ++Cur;
    return;
  case 'o':
    error(Start, "Kern has no octal escapes; write \\x{...}");
    ++Cur;
    return;
  case 'n':
  case 't':
  case 'r':
  case 'a':
  case 'b':
  case 'f':
  case 'v':
  case '?':
  case '\\':
  case '\'':
  case '"':
    ++Cur;
    return;
  case 'N':
    error(Start, "named escapes \\N{...} are not implemented; write \\u{...}");
    ++Cur;
    return;
  case 'u':
  case 'U': {
    // \uHHHH, \UHHHHHHHH, or \u{H...}. Whether it names a character is
    // checked during semantic analysis.
    unsigned Want = *Cur == 'u' ? 4 : 8;
    ++Cur;
    if (Want == 4 && *Cur == '{') {
      ++Cur;
      const char *Digits = Cur;
      while (isHexDigit(*Cur))
        ++Cur;
      if (*Cur != '}' || Cur == Digits)
        error(Start, "\\u{ must have hexadecimal digits and a closing '}'");
      if (*Cur == '}')
        ++Cur;
      return;
    }
    unsigned N = 0;
    while (N != Want && isHexDigit(*Cur)) {
      ++Cur;
      ++N;
    }
    if (N != Want)
      error(Start, llvm::Twine("\\") + (Want == 4 ? "u" : "U") + " takes " +
                       llvm::Twine(Want) + " hexadecimal digits");
    return;
  }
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

// Takes the first line off Rest, without the CR LF, LF or CR that ends it.
static llvm::StringRef takeLine(llvm::StringRef &Rest, bool &Ended) {
  size_t End = Rest.find_first_of("\r\n");
  llvm::StringRef Line = Rest.take_front(End);
  Rest = Rest.drop_front(Line.size());
  Ended = !Rest.empty();
  if (!Rest.consume_front("\r\n") && Ended)
    Rest = Rest.drop_front();
  return Line;
}

static bool isBlank(llvm::StringRef Line) {
  return Line.find_first_not_of(" \t") == llvm::StringRef::npos;
}

bool kern::isTextBlock(llvm::StringRef Literal) {
  Literal.consume_front("c");
  return Literal.starts_with("\"\"\"");
}

llvm::SmallVector<TextLine> kern::linesOfTextBlock(llvm::StringRef Literal) {
  Literal.consume_front("c");
  Literal.consume_front("\"\"\"");
  Literal.consume_back("\"\"\"");
  bool Ended;
  takeLine(Literal, Ended); // what is behind the opening quotes: nothing
  llvm::SmallVector<TextLine> Lines;
  while (true) {
    llvm::StringRef Line = takeLine(Literal, Ended);
    if (Ended) {
      size_t Slashes = Line.size() - Line.rtrim('\\').size();
      Lines.push_back({Line, Slashes % 2 == 0});
      continue;
    }
    // The line of the closing quotes: what is in front of them is the
    // indentation of the others.
    for (TextLine &L : Lines) {
      if (!L.Text.consume_front(Line) && isBlank(L.Text))
        L.Text = {};
      if (!L.Breaks)
        L.Text.consume_back("\\");
    }
    if (!Lines.empty())
      Lines.back().Breaks = false;
    return Lines;
  }
}

std::string kern::writtenText(llvm::StringRef Literal) {
  if (!isTextBlock(Literal)) {
    Literal.consume_front("c");
    return Literal.drop_front().drop_back().str();
  }
  std::string Text;
  for (const TextLine &L : linesOfTextBlock(Literal)) {
    Text += L.Text;
    if (L.Breaks)
      Text += '\n';
  }
  return Text;
}

// What is between the quotes of a text block, from Text to Close: it starts
// on a new line, and every line is indented as the closing quotes are.
void Lexer::checkTextBlock(const char *Text, const char *Close) {
  llvm::StringRef Rest(Text, Close - Text);
  bool Ended;
  if (llvm::StringRef First = takeLine(Rest, Ended); !isBlank(First) || !Ended)
    return error(First.ltrim(" \t").begin(),
                 "the text of a '\"\"\"' literal starts on the next line");
  llvm::SmallVector<llvm::StringRef> Lines;
  while (Ended)
    Lines.push_back(takeLine(Rest, Ended));
  llvm::StringRef Indent = Lines.pop_back_val();
  if (!isBlank(Indent))
    return error(Close, "the closing '\"\"\"' has to be on a line of its own; "
                        "the line break in front of it is not part of the "
                        "text. Quotes in the text are written '\\\"\"\"'");
  for (llvm::StringRef Line : Lines) {
    if (Line.starts_with(Indent) || isBlank(Line))
      continue;
    // The first of them is enough: the closing quotes may be what is wrong.
    size_t Own = Line.size() - Line.ltrim(" \t").size();
    return error(Line.begin() + Own,
                 Own < Indent.size()
                     ? "this line is indented less than the closing '\"\"\"', "
                       "whose indentation is taken off every line"
                     : "this line is not indented with the same spaces and "
                       "tabs as the closing '\"\"\"', whose indentation is "
                       "taken off every line");
  }
}

// Called with Cur at the opening quotes of a text block:
//
//   std::string_view usage = """
//       usage: "tool" <file>
//         -v   say more
//       """;
//
// It is "usage: ...\n  -v   say more". Escapes are those of every literal,
// and a '\' at the end of a line leaves the line break out.
Token Lexer::lexTextBlock(const char *Start, tok::TokenKind Kind) {
  Cur += 3;
  const char *Text = Cur;
  while (!atEnd() && !llvm::StringRef(Cur, BufEnd - Cur).starts_with("\"\"\"")) {
    if (*Cur != '\\') {
      ++Cur;
      continue;
    }
    const char *Next = Cur + 1;
    while (*Next == ' ' || *Next == '\t')
      ++Next;
    if (*Next != '\n' && *Next != '\r') {
      lexEscape();
      continue;
    }
    if (Next != Cur + 1)
      error(Cur, "a '\\' that joins two lines has to be the last character of "
                 "its line; there are spaces behind it");
    Cur = Next;
  }
  if (atEnd()) {
    error(Start, "unterminated '\"\"\"' literal");
    return formToken(Kind, Start);
  }
  checkTextBlock(Text, Cur);
  Cur += 3;
  Token T = formToken(Kind, Start);
  diagnoseLiteralSuffix();
  return T;
}

// Called with Cur at the opening double quote.
Token Lexer::lexStringLiteral(const char *Start, tok::TokenKind Kind) {
  if (Cur[1] == '"' && Cur[2] == '"')
    return lexTextBlock(Start, Kind);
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
  Token T = formToken(Kind, Start);
  diagnoseLiteralSuffix();
  return T;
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
    Token T = formToken(tok::char_literal, Start);
    diagnoseLiteralSuffix();
    return T;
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
