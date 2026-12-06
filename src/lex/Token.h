#ifndef KERN_LEX_TOKEN_H
#define KERN_LEX_TOKEN_H

#include "basic/TokenKinds.h"
#include "llvm/ADT/StringRef.h"
#include "llvm/Support/SMLoc.h"

namespace kern {

/// A token: its kind plus the slice of source text it covers.
///
/// Text points straight into the source buffer without copying, so it also
/// carries the location: Text.data() is where the token starts. A literal's
/// value is not computed here, because the type of an integer literal depends
/// on context (spec §1) and is only known during semantic analysis.
class Token {
public:
  Token() = default;
  Token(tok::TokenKind Kind, llvm::StringRef Text) : Kind(Kind), Text(Text) {}

  tok::TokenKind getKind() const { return Kind; }
  llvm::StringRef getText() const { return Text; }

  llvm::SMLoc getLocation() const {
    return llvm::SMLoc::getFromPointer(Text.data());
  }
  llvm::SMLoc getEndLocation() const {
    return llvm::SMLoc::getFromPointer(Text.data() + Text.size());
  }
  llvm::SMRange getRange() const { return {getLocation(), getEndLocation()}; }

  bool is(tok::TokenKind K) const { return Kind == K; }
  bool isNot(tok::TokenKind K) const { return Kind != K; }
  template <typename... Ts> bool isOneOf(Ts... Ks) const {
    return (is(Ks) || ...);
  }

private:
  tok::TokenKind Kind = tok::eof;
  llvm::StringRef Text;
};

} // namespace kern

#endif
