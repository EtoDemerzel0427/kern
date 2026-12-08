#include "sema/Sema.h"

#include "ast/ASTContext.h"
#include "llvm/ADT/SmallString.h"
#include "llvm/ADT/StringExtras.h"

using namespace kern;

// An integer literal has no type of its own. It takes the type the context
// asks for, or int32_t when the context has no preference, and it is an error
// if the value does not fit (spec §1). "Negated" says the literal is the
// operand of a unary minus, so that -128 fits in int8_t although 128 does not.
QualType Sema::checkIntegerLiteral(IntegerLiteral *L, QualType Hint,
                                   bool Negated) {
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
    // The lexer already rejected malformed literals, so this is overflow.
    error(L->getLoc(), "integer literal is too large for any integer type",
          L->getRange());
    return {};
  }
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
