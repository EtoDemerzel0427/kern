#ifndef KERN_AST_INTERFACE_H
#define KERN_AST_INTERFACE_H

#include "llvm/ADT/STLFunctionalExtras.h"
#include "llvm/ADT/SmallVector.h"
#include "llvm/ADT/StringMap.h"
#include "llvm/ADT/StringRef.h"
#include "llvm/Support/SMLoc.h"
#include <string>
#include <utility>
#include <vector>

namespace kern {

class Dependencies;
class FunctionDecl;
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

/// The code of a function with a body, as text (kir::Function::print),
/// and the functions it calls. False if it was not turned into code.
using CodeFn = llvm::function_ref<bool(
    const FunctionDecl *, std::string &Text,
    std::vector<const FunctionDecl *> &Callees)>;

/// A place in the source as a program shows it: "geom/area.kn:3:7".
using PlaceFn = llvm::function_ref<std::string(llvm::SMLoc)>;

/// The declarations of a module at namespace scope, by where they are
/// written.
class DeclIndex {
public:
  explicit DeclIndex(const ModuleDecl &M);
  /// "at:where" for a place inside a declaration that belongs to the name
  /// 'where': the name whose hash changes when the place may have moved
  /// (Interface::Hashes). "at:" alone stands for the whole module.
  llvm::StringRef nameOf(llvm::SMLoc Loc) const;

  using Ranges = llvm::SmallVector<llvm::SMRange, 1>;
  /// For each such name its declarations, in the order of the files and
  /// within a file as they are written.
  const llvm::StringMap<Ranges> &byName() const { return ByName; }

private:
  llvm::StringMap<Ranges> ByName;
  /// By address, for nameOf. Which of two files comes first differs from
  /// run to run, so this order must not show in any result.
  std::vector<std::pair<llvm::SMRange, llvm::StringRef>> ByAddress;
};

/// Works out the interface of a module that has been checked.
///
/// What a name stands for is what semantic analysis made of its
/// declarations, written out in one canonical form: the types of a
/// function's parameters and its return type as they were resolved; the
/// members of a class, its bases and its virtual function table; the
/// values of an enum and of a constant. A template, a concept, a default
/// argument and a default member initializer are checked where they are
/// used, so for those it is their tokens, and the names they look up
/// there are dependencies of the code that uses them. Function bodies are
/// not part of it, except the code of those another module may run while
/// it is compiled (a constexpr function: the "run:" names) or that it
/// makes itself (a lambda's).
///
/// Then everything that leads to: the classes in a signature or in a
/// member, exported or not, since a caller needs the layout and the
/// members of a class it receives by value; and the names that the
/// default arguments and default member initializers look up, since they
/// run in the module that calls or creates the object. A name of another
/// module that is reached this way counts with its hash there.
///
/// Where a declaration is written has a hash of its own, "at:name". Code
/// that another module makes or runs may have a place in it: a template
/// whose v[i] says where it is when i is out of range.
///
/// So an edit to a function body changes nothing here, an edit to one
/// function's signature changes the hash of that name alone, and an edit
/// to a class changes the hash of every name that leads to it.
Interface getInterface(const ModuleDecl &M, const Dependencies &Deps,
                       ForeignHashFn Foreign, CodeFn Code, PlaceFn Place);

} // namespace kern

#endif
