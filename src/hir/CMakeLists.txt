add_library(kernHIR
  Hir.cpp)
target_link_libraries(kernHIR PUBLIC kernAST)
kern_link_llvm(kernHIR support)
