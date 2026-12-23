#include "sema/Sema.h"

#include "ast/ASTContext.h"
#include "llvm/ADT/SmallString.h"
#include "llvm/ADT/StringExtras.h"
#include "llvm/Support/Error.h"

using namespace kern;

// An integer literal has no type of its own. It takes the type the context
// asks for, or int32_t when the context has no preference, and it is an error
// if the value does not fit (spec §1). "Negated" says the literal is the
// operand of a unary minus, so that -128 fits in int8_t although 128 does not.
std::optional<uint64_t> Sema::valueOf(const IntegerLiteral *L) {
  // Drop the digit separators, then let LLVM parse the digits.
  llvm::SmallString<32> Digits;
  for (char C : L->getText())
    if (C != '\'')
      Digits.push_back(C);

  llvm::StringRef Text = Digits;
  unsigned Radix = 10;
  if (Text.starts_with_insensitive("0x")) {
    Radix = 16;
    Text = Text.drop_front(2);
  } else if (Text.starts_with_insensitive("0b")) {
    Radix = 2;
    Text = Text.drop_front(2);
  }

  uint64_t Value = 0;
  if (Text.getAsInteger(Radix, Value)) {
    // Letters glued to the end (10u): the lexer reported them.
    if (llvm::any_of(Text, [&](char C) {
          return !llvm::isHexDigit(C) || llvm::hexDigitValue(C) >= Radix;
        }))
      return std::nullopt;
    // Otherwise it is overflow.
    error(L->getLoc(), "integer literal is too large for any integer type",
          L->getRange());
    return std::nullopt;
  }
  return Value;
}

QualType Sema::checkIntegerLiteral(IntegerLiteral *L, QualType Hint,
                                   bool Negated) {
  std::optional<uint64_t> Known = valueOf(L);
  if (!Known)
    return {};
  uint64_t Value = *Known;
  setValue(L, Value);

  Hint = literalHint(Hint);
  bool Hinted = Hint && Hint->isInteger();
  QualType Ty = Hinted ? Hint.withoutConst() : Ctx.getInt32Type();

  unsigned Width = Ty->getIntegerWidth();
  bool Fits;
  if (Ty->isSignedInteger()) {
    uint64_t MaxMagnitude = (uint64_t(1) << (Width - 1)) - (Negated ? 0 : 1);
    Fits = Value <= MaxMagnitude;
  } else {
    uint64_t Max = Width == 64 ? UINT64_MAX : (uint64_t(1) << Width) - 1;
    Fits = Negated ? Value == 0 : Value <= Max;
  }

  if (!Fits) {
    std::string Shown = ((Negated ? "-" : "") + L->getText()).str();
    if (Hinted)
      error(L->getLoc(),
            "literal " + Shown + " does not fit in '" + toString(Ty) + "'",
            L->getRange());
    else
      error(L->getLoc(),
            "literal " + Shown +
                " does not fit in 'int32_t', the type of an integer literal "
                "when nothing else decides it; name the type, e.g. 'int64_t(" +
                L->getText() + ")'",
            L->getRange());
    return {};
  }

  setType(L, Ty);
  return Ty;
}

bool Sema::checkFloatLiteral(const FloatLiteral *L) {
  // 1.5 is a double and 1.5f is a float (spec §1).
  // A value too large for the type is an error ([lex.fcon]/3), as with
  // integers; one too small to tell from zero rounds to it, as in C++.
  llvm::APFloat V(L->isFloat() ? llvm::APFloat::IEEEsingle()
                               : llvm::APFloat::IEEEdouble());
  auto Status =
      V.convertFromString(L->getDigits(), llvm::APFloat::rmNearestTiesToEven);
  if (!Status) {
    llvm::consumeError(Status.takeError());
    return true;
  }
  if (!(*Status & llvm::APFloat::opOverflow))
    return true;
  error(L->getLoc(),
        "literal " + L->getText() + " is too large for '" +
            (L->isFloat() ? "float" : "double") + "'",
        L->getRange());
  return false;
}

std::optional<char> Sema::valueOf(const CharLiteral *C) {
  if (!C->getText().starts_with("'"))
    return std::nullopt; // u8'a' and the like: the lexer reported the prefix
  llvm::StringRef Body = C->getText().drop_front().drop_back();
  std::string Bytes;
  if (!decodeLiteralBody(Body, llvm::SMLoc::getFromPointer(Body.data()),
                         Bytes))
    return std::nullopt; // the lexer reported what was wrong
  if (Bytes.size() == 1)
    return Bytes[0];
  // A \u escape of a character beyond ASCII. ('ab': the lexer reported it.)
  if (Body.starts_with("\\u") || Body.starts_with("\\U"))
    error(C->getLoc(),
          "character literal must be a single ASCII character; 'char' is "
          "one UTF-8 code unit, and this character takes " +
              llvm::Twine(Bytes.size()) + " bytes",
          C->getRange());
  return std::nullopt;
}

std::optional<std::string> Sema::valueOf(const StringLiteral *S) {
  if (!S->isCString() && !S->getText().starts_with("\""))
    return std::nullopt; // u8"..." or R"(...)": the lexer reported the prefix
  // c" ... " or " ... "
  llvm::StringRef Body =
      S->getText().drop_front(S->isCString() ? 2 : 1).drop_back();
  std::string Bytes;
  if (!decodeLiteralBody(Body, llvm::SMLoc::getFromPointer(Body.data()),
                         Bytes))
    return std::nullopt;
  return Bytes;
}

bool Sema::decodeLiteralBody(llvm::StringRef Body, llvm::SMLoc BodyLoc,
                             std::string &Out) {
  const char *P = Body.begin();
  const char *End = Body.end();
  while (P != End) {
    if (*P != '\\') {
      Out.push_back(*P++);
      continue;
    }

    const char *EscapeStart = P;
    ++P; // the backslash
    char C = *P++;
    switch (C) {
    case 'n':
      Out.push_back('\n');
      break;
    case 't':
      Out.push_back('\t');
      break;
    case 'r':
      Out.push_back('\r');
      break;
    case 'a':
      Out.push_back('\a');
      break;
    case 'b':
      Out.push_back('\b');
      break;
    case 'f':
      Out.push_back('\f');
      break;
    case 'v':
      Out.push_back('\v');
      break;
    case '?':
      Out.push_back('?');
      break;
    case 'u':
    case 'U': {
      // \uHHHH, \UHHHHHHHH or \u{H...}, written as UTF-8 ([lex.charset]);
      // the lexer has checked the shape.
      bool Braced = C == 'u' && P != End && *P == '{';
      if (Braced)
        ++P;
      unsigned Max = Braced ? ~0u : C == 'u' ? 4 : 8, N = 0;
      uint64_t Value = 0;
      while (P != End && N != Max && llvm::isHexDigit(*P)) {
        if (Value <= 0x10FFFF)
          Value = Value * 16 + llvm::hexDigitValue(*P);
        ++P;
        ++N;
      }
      if (Braced && P != End && *P == '}')
        ++P;
      llvm::SMLoc Loc = llvm::SMLoc::getFromPointer(
          BodyLoc.getPointer() + (EscapeStart - Body.begin()));
      if (Value > 0x10FFFF || (Value >= 0xD800 && Value <= 0xDFFF)) {
        error(Loc, "\\" + llvm::Twine(C) +
                       " names no character: Unicode has none above U+10FFFF, "
                       "and U+D800 to U+DFFF are surrogates");
        return false;
      }
      char Bytes[4];
      char *Q = Bytes;
      auto Put = [&](uint64_t B) { *Q++ = static_cast<char>(B); };
      if (Value < 0x80) {
        Put(Value);
      } else if (Value < 0x800) {
        Put(0xC0 | Value >> 6);
        Put(0x80 | (Value & 0x3F));
      } else if (Value < 0x10000) {
        Put(0xE0 | Value >> 12);
        Put(0x80 | (Value >> 6 & 0x3F));
        Put(0x80 | (Value & 0x3F));
      } else {
        Put(0xF0 | Value >> 18);
        Put(0x80 | (Value >> 12 & 0x3F));
        Put(0x80 | (Value >> 6 & 0x3F));
        Put(0x80 | (Value & 0x3F));
      }
      Out.append(Bytes, Q);
      break;
    }
    case '0':
      Out.push_back('\0');
      break;
    case '\\':
    case '\'':
    case '"':
      Out.push_back(C);
      break;
    case 'x': {
      // \xH, \xHH or \x{H...}; the lexer has checked the shape.
      bool Braced = P != End && *P == '{';
      if (Braced)
        ++P;
      uint64_t Value = 0;
      while (P != End && llvm::isHexDigit(*P)) {
        // Saturate instead of overflowing on an absurdly long escape.
        if (Value <= 0xFF)
          Value = Value * 16 + llvm::hexDigitValue(*P);
        ++P;
        if (!Braced && P - EscapeStart == 4)
          break;
      }
      if (Braced && P != End && *P == '}')
        ++P;
      if (Value > 0xFF) {
        error(llvm::SMLoc::getFromPointer(BodyLoc.getPointer() +
                                          (EscapeStart - Body.begin())),
              "escape sequence does not fit in a char (maximum is \\x{FF})");
        return false;
      }
      Out.push_back(static_cast<char>(Value));
      break;
    }
    default:
      // The lexer has already reported the unknown escape.
      return false;
    }
  }
  return true;
}
