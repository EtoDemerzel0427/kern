# Prefer lit from the project's own virtualenv
# (python3 -m venv .venv && .venv/bin/pip install lit), then fall back to a
# lit on PATH or LLVM's llvm-lit.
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
