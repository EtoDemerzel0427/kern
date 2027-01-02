add_library(kernKIR
  KIR.cpp
  Shape.cpp
  Memory.cpp
  ConstMemory.cpp
  BitCast.cpp
  Interp.cpp
  InterpCompute.cpp
  InterpClasses.cpp
  InterpReport.cpp
  Verify.cpp)
target_link_libraries(kernKIR PUBLIC kernAST)
kern_link_llvm(kernKIR support)
