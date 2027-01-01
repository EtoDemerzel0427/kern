#include "basic/Target.h"

#include "llvm/Support/VersionTuple.h"
#include "llvm/TargetParser/Host.h"

#include <algorithm>
#include <cstdlib>

std::optional<std::string> kern::deploymentTarget(std::string &Error) {
  llvm::Triple Host(llvm::sys::getDefaultTargetTriple());
  const char *Value = std::getenv("MACOSX_DEPLOYMENT_TARGET");
  if (!Host.isMacOSX() || !Value || !*Value)
    return "";
  llvm::VersionTuple Version;
  if (Version.tryParse(Value)) {
    Error = std::string("'") + Value +
            "' in MACOSX_DEPLOYMENT_TARGET is not a version of macOS";
    return std::nullopt;
  }
  // As in clang, a version from before the processor means the first one
  // that ran on it: 11 for arm64. LLVM knows it for "macosx", not for
  // "darwin", as the triple of the host may have it.
  Host.setOSName("macosx");
  return std::max(Version, Host.getMinimumSupportedOSVersion()).getAsString();
}

const llvm::Triple &kern::targetTriple() {
  static const llvm::Triple Target = [] {
    llvm::Triple T(llvm::sys::getDefaultTargetTriple());
    std::string Error;
    std::optional<std::string> Version = deploymentTarget(Error);
    if (Version && !Version->empty())
      T.setOSName("macosx" + *Version);
    return T;
  }();
  return Target;
}
