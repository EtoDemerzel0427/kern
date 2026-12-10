add_library(kernKIR
  KIR.cpp
  Interp.cpp
  Verify.cpp)
target_link_libraries(kernKIR PUBLIC kernAST)
kern_link_llvm(kernKIR support)
