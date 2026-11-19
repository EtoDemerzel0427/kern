# lit 优先用项目自带的虚拟环境（python3 -m venv .venv && .venv/bin/pip install lit），
# 其次找 PATH 里的 lit 或 LLVM 自带的 llvm-lit。
find_program(KERN_LIT NAMES lit llvm-lit
  HINTS ${PROJECT_SOURCE_DIR}/.venv/bin ${LLVM_TOOLS_BINARY_DIR}
  REQUIRED)
find_program(KERN_FILECHECK FileCheck HINTS ${LLVM_TOOLS_BINARY_DIR} REQUIRED)
find_program(KERN_NOT not HINTS ${LLVM_TOOLS_BINARY_DIR} REQUIRED)

configure_file(lit.site.cfg.py.in ${CMAKE_CURRENT_BINARY_DIR}/lit.site.cfg.py @ONLY)

add_custom_target(check-kern
  COMMAND ${KERN_LIT} -sv ${CMAKE_CURRENT_BINARY_DIR}
  DEPENDS kernc
  COMMENT "Running Kern lit tests"
  USES_TERMINAL)
