#ifndef KERN_AST_INTERFACE_H
#define KERN_AST_INTERFACE_H

#include "llvm/ADT/SmallVector.h"
#include <string>

namespace kern {

class ModuleDecl;

/// Writes down everything about a checked module that the compilation of
/// another module can depend on: its interface (spec §2.4).
///
/// Two versions of a module with the same interface text are
/// interchangeable for every module that imports them, so a change that
/// leaves the text alone, such as an edit to a function body, does not
/// force the importers to be compiled again.
///
/// The text holds the exported functions and classes, and the classes
/// those mention, exported or not: a caller needs the layout and the
/// members of a class it receives by value. Each declaration is its source
/// text without the function bodies.
///
/// A class of another module that the interface mentions makes that
/// module's interface part of this one. Those modules are returned in
/// Uses; the caller adds their identity to the text.
std::string getInterfaceText(const ModuleDecl &M,
                             llvm::SmallVectorImpl<const ModuleDecl *> &Uses);

} // namespace kern

#endif
