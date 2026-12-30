add_library(kernCodeGen
  CodeGen.cpp
  DebugInfo.cpp
  Backend.cpp)
target_link_libraries(kernCodeGen PUBLIC kernKIR)
target_compile_definitions(kernCodeGen PRIVATE KERN_VERSION="${PROJECT_VERSION}")
kern_link_llvm(kernCodeGen support core passes target native lto bitwriter ipo)
