#ifndef KERN_AST_INTERFACE_H
#define KERN_AST_INTERFACE_H

#include "llvm/ADT/STLFunctionalExtras.h"
#include "llvm/ADT/StringRef.h"
#include <utility>
#include <vector>
#include <string>

namespace kern {

class Dependencies;
class ModuleDecl;

/// What a checked module looks like to the code that uses it (spec §2.4),
/// one name at a time.
struct Interface {
  /// Every name the module declares at namespace scope, exported or not,
  /// sorted, each with a hash. The hash of a name changes exactly when
  /// code that uses the name may have to be compiled again.
  std::vector<std::pair<std::string, std::string>> Hashes;
  /// The same for people to read: each name with its declarations and
  /// with what else it stands for.
  std::string Text;
};

/// The hash of a name of another module; "(none)" if it has no such name.
using ForeignHashFn =
    llvm::function_ref<std::string(const ModuleDecl &, llvm::StringRef)>;

/// Works out the interface of a module that has been checked.
///
/// What a name stands for is its declarations without the function
/// bodies - the functions of that name, or the class, or the template
/// with its bodies, which are compiled by whoever instantiates it - and
/// everything those lead to: the classes in a signature or in a member,
/// exported or not, since a caller needs the layout and the members of a
/// class it receives by value; and the names that the default member
/// initializers of such a class look up, since they run in the module
/// that creates the object. A name of another module that is reached
/// this way counts with its hash there.
///
/// So an edit to a function body changes nothing here, an edit to one
/// function's signature changes the hash of that name alone, and an edit
/// to a class changes the hash of every name that leads to it.
Interface getInterface(const ModuleDecl &M, const Dependencies &Deps,
                       ForeignHashFn Foreign);

} // namespace kern

#endif
