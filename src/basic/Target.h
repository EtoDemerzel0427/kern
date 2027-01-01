#ifndef KERN_BASIC_TARGET_H
#define KERN_BASIC_TARGET_H

#include "llvm/TargetParser/Triple.h"

#include <optional>
#include <string>

namespace kern {

/// The oldest macOS the program is to run on, if the environment variable
/// MACOSX_DEPLOYMENT_TARGET names one. clang, the linker and dsymutil read
/// it too, so code generated without it would not fit what they make of
/// it. Empty without the variable and on other systems. Nothing, with
/// Error filled, if its value is not a version.
std::optional<std::string> deploymentTarget(std::string &Error);

/// What the program is compiled for: the kind of machine the compiler runs
/// on, with the system version of deploymentTarget() if there is one.
const llvm::Triple &targetTriple();

} // namespace kern

#endif
