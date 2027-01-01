# lit configuration for Kern. Each test is a .kn file whose // RUN: and
# // CHECK: lines live in comments.
import os
import shutil
import sys
import platform

import lit.formats

config.name = "Kern"
config.test_format = lit.formats.ShTest(execute_external=False)
config.suffixes = [".kn"]
config.excludes = ["Inputs"]

config.test_source_root = os.path.dirname(__file__)
config.test_exec_root = os.path.join(config.kern_obj_root, "test")

# Tests do not share a build cache: it would be written into the source
# tree, and one test's leftovers could change what another test does. A
# test of the cache itself passes --cache-dir, which turns it back on.
#
# --param kernc_flags="..." puts more flags before each test's own, to run
# the whole suite another way: -O2, or -fpoison-ended-objects to show reads
# of storage after the end of its object. A test's own -O still wins.
# The whole suite passes with either. What a test says about the compiler's
# own output, the LLVM IR or the files of the cache, is about one way of
# running it: such a command is %plain_kernc, without these flags.
config.substitutions.append(
    (
        "%kernc",
        os.path.join(config.kern_tools_dir, "kernc")
        + " --no-cache "
        + lit_config.params.get("kernc_flags", ""),
    )
)

config.substitutions.append(
    ("%plain_kernc", os.path.join(config.kern_tools_dir, "kernc") + " --no-cache")
)

config.substitutions.append(("%python", sys.executable))
config.substitutions.append(
    ("%plain_path", os.path.join(config.kern_tools_dir, "kernc"))
)

# The audit files against the C++ standard (docs/audit-plan.md): each
# holds many small programs, run by utils/audit.py with the same kernc
# command as %kernc. The comparison with a C++ compiler is not part of
# the suite: utils/audit.py --cxx runs it by hand.
config.substitutions.append(
    (
        "%audit",
        '"%s" "%s" --kernc "%s --no-cache %s"'
        % (
            sys.executable,
            os.path.join(config.kern_src_root, "utils", "audit.py"),
            os.path.join(config.kern_tools_dir, "kernc"),
            lit_config.params.get("kernc_flags", ""),
        ),
    )
)

# FileCheck, not and friends come from LLVM's bin directory.
config.environment["PATH"] = os.pathsep.join(
    [config.kern_tools_dir, config.llvm_tools_dir, config.environment.get("PATH", "")]
)

# The host, for tests of what the compiler picks for it: kernc only makes
# code for the machine it runs on.
if platform.system() == "Darwin" and platform.machine() == "arm64":
    config.available_features.add("apple-arm64")
if platform.machine() in ("x86_64", "AMD64"):
    config.available_features.add("x86-64")

# Tests of the debug information run lldb. The first lldb that starts a
# program on a Mac may ask for a password (DevToolsSecurity -enable).
if platform.system() == "Darwin" and shutil.which("lldb"):
    config.available_features.add("lldb")
