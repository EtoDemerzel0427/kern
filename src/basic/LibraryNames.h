#ifndef KERN_BASIC_LIBRARYNAMES_H
#define KERN_BASIC_LIBRARYNAMES_H

#include "llvm/ADT/StringRef.h"

#include <string>

namespace kern {

/// What to write in Kern for std::Name, a name of C++'s library that
/// Kern's does not have (spec §8.4, §9, §11): "; write a lambda", to go at
/// the end of the error. Empty if there is nothing to say.
std::string insteadOfStdName(llvm::StringRef Name);

/// The same for a member of the class std::Class that C++'s has.
std::string insteadOfStdMember(llvm::StringRef Class, llvm::StringRef Name);

} // namespace kern

#endif
