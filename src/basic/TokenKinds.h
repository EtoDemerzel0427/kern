#ifndef KERN_BASIC_TOKENKINDS_H
#define KERN_BASIC_TOKENKINDS_H

#include <cstdint>

namespace kern::tok {

enum TokenKind : uint8_t {
#define TOK(Name) Name,
#include "basic/TokenKinds.def"
  NUM_TOKENS
};

/// The enumerator's own name, e.g. "identifier", "kw_if", "l_brace".
/// Used by --dump-tokens and for debugging.
const char *getTokenName(TokenKind Kind);

/// How a punctuator or keyword is written in source, e.g. "{" or "if".
/// Returns nullptr for every other kind.
const char *getSpelling(TokenKind Kind);

/// Whether Kind is a keyword (kw_if, kw_import, ...).
bool isKeyword(TokenKind Kind);

} // namespace kern::tok

#endif
