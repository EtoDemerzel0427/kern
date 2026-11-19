# Kern 的 lit 配置。每个测试是一个 .kn 文件，用 // RUN: 和 // CHECK: 写在注释里。
import os

import lit.formats

config.name = "Kern"
config.test_format = lit.formats.ShTest(execute_external=False)
config.suffixes = [".kn"]
config.excludes = ["Inputs"]

config.test_source_root = os.path.dirname(__file__)
config.test_exec_root = os.path.join(config.kern_obj_root, "test")

config.substitutions.append(("%kernc", os.path.join(config.kern_tools_dir, "kernc")))

# FileCheck、not 等工具从 LLVM 的 bin 目录里找。
config.environment["PATH"] = os.pathsep.join(
    [config.kern_tools_dir, config.llvm_tools_dir, config.environment.get("PATH", "")]
)
