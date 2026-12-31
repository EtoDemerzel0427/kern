#ifndef KERN_LEX_LEXER_H
#define KERN_LEX_LEXER_H

#include "lex/Token.h"
#include "llvm/ADT/SmallVector.h"
#include "llvm/ADT/Twine.h"
#include <optional>
#include <string>
#include <vector>

namespace llvm {
class MemoryBuffer;
}

namespace kern {

class DiagnosticEngine;

/// Splits one source file into tokens (spec §1).
///
/// Whitespace and comments are skipped and produce no tokens. After an error
/// the lexer reports it and keeps going, so that one compilation reports as
/// many problems as possible.
class Lexer {
public:
  /// Buffer must be null-terminated, which llvm::MemoryBuffer::getFile does by
  /// default. The terminating '\0' serves as a sentinel.
  Lexer(const llvm::MemoryBuffer &Buffer, DiagnosticEngine &Diags);

  /// Returns the next token. Keeps returning eof once the end is reached.
  Token lex();

  /// Lexes the whole file. The last token of the result is always eof.
  ///
  /// This is what the parser uses. C++'s grammar needs tentative parsing
  /// (spec §3.4), and with every token in an array, backtracking is just
  /// resetting an index.
  std::vector<Token> lexAll();

  /// Whether Text is a C++ keyword that Kern dropped, which was reported
  /// where it is written ("noexcept", "typeid").
  static bool isRemovedKeyword(llvm::StringRef Text);

private:
  void skipTrivia();
  void skipBlockComment();

  Token lexIdentifierOrKeyword(const char *Start);
  std::optional<Token> lexCxxIntegerType(const char *Start,
                                         llvm::StringRef Text);
  Token lexNumber(const char *Start);
  Token lexCharLiteral(const char *Start);
  Token lexStringLiteral(const char *Start, tok::TokenKind Kind);
  Token lexTextBlock(const char *Start, tok::TokenKind Kind);
  void checkTextBlock(const char *Text, const char *Close);
  void lexEscape();
  bool isLineSplice(const char *P) const;
  static const char *digraphFor(const char *P);
  bool isDirective(const char *P) const;
  void diagnoseDirective();
  bool diagnoseLiteralPrefix(llvm::StringRef Prefix);
  Token lexRawStringLiteral(const char *Start);
  void diagnoseLiteralSuffix();
  tok::TokenKind lexPunctuator();
  void diagnoseUnexpectedChar();

  Token formToken(tok::TokenKind Kind, const char *Start) const {
    return Token(Kind, llvm::StringRef(Start, Cur - Start));
  }
  bool atEnd() const { return Cur == BufEnd; }
  void error(const char *Loc, const llvm::Twine &Msg);

  DiagnosticEngine &Diags;
  const char *BufStart;
  const char *BufEnd;
  const char *Cur;
  /// How many "#if" are open, which were reported.
  unsigned OpenConditionals = 0;
};

/// One line of a text block, a literal between two '"""' (spec §1).
struct TextLine {
  /// Without the indentation that every line has and the line break;
  /// escapes are as they are written.
  llvm::StringRef Text;
  /// Whether a line break follows in the value: not after the last line,
  /// and not where the line ends in '\'.
  bool Breaks;
};

/// Whether Literal, a string literal as it is written, is a text block.
bool isTextBlock(llvm::StringRef Literal);
/// The lines of one. It may be a broken one that the lexer has reported.
llvm::SmallVector<TextLine> linesOfTextBlock(llvm::StringRef Literal);
/// What a message says that is shown as it is written, with its escapes:
/// what is between the quotes, or the lines of a text block.
std::string writtenText(llvm::StringRef Literal);

} // namespace kern

#endif
