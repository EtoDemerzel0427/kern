add_library(kernCodeGen
  CodeGen.cpp
  Backend.cpp)
target_link_libraries(kernCodeGen PUBLIC kernKIR)
kern_link_llvm(kernCodeGen support core passes target native lto bitwriter ipo)
