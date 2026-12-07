#ifndef KERN_LOWER_LOWER_H
#define KERN_LOWER_LOWER_H

#include "kir/KIR.h"

namespace kern {

class ASTContext;
class ModuleDecl;

/// Turns the checked syntax tree of a module into KIR.
///
/// This is where everything the language does implicitly is written out:
/// which objects are destroyed at the end of a scope and in which order,
/// where a temporary lives and when it dies, what a copy of a class does
/// member by member. After this step no part of the compiler has to know
/// those rules again.
///
/// The tree must have passed semantic analysis without errors. Besides the
/// functions the module defines, the result has every function made from a
/// template that they call, directly or through one another.
kir::Module lowerModule(const ModuleDecl &Mod, ASTContext &Ctx);

} // namespace kern

#endif
