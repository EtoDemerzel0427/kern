#include "basic/TokenKinds.h"

namespace kern::tok {

const char *getTokenName(TokenKind Kind) {
  switch (Kind) {
#define TOK(Name)                                                              \
  case Name:                                                                   \
    return #Name;
#include "basic/TokenKinds.def"
  case NUM_TOKENS:
    break;
  }
  return "<invalid>";
}

const char *getSpelling(TokenKind Kind) {
  switch (Kind) {
#define PUNCT(Name, Spelling)                                                  \
  case Name:                                                                   \
    return Spelling;
#define KEYWORD(Spelling)                                                      \
  case kw_##Spelling:                                                          \
    return #Spelling;
#include "basic/TokenKinds.def"
  default:
    return nullptr;
  }
}

bool isKeyword(TokenKind Kind) {
  switch (Kind) {
#define KEYWORD(Spelling)                                                      \
  case kw_##Spelling:                                                          \
    return true;
#include "basic/TokenKinds.def"
  default:
    return false;
  }
}

} // namespace kern::tok
