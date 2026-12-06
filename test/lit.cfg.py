# lit configuration for Kern. Each test is a .kn file whose // RUN: and
# // CHECK: lines live in comments.
import os

import lit.formats

config.name = "Kern"
config.test_format = lit.formats.ShTest(execute_external=False)
config.suffixes = [".kn"]
config.excludes = ["Inputs"]

config.test_source_root = os.path.dirname(__file__)
config.test_exec_root = os.path.join(config.kern_obj_root, "test")

config.substitutions.append(("%kernc", os.path.join(config.kern_tools_dir, "kernc")))

# FileCheck, not and friends come from LLVM's bin directory.
config.environment["PATH"] = os.pathsep.join(
    [config.kern_tools_dir, config.llvm_tools_dir, config.environment.get("PATH", "")]
)
