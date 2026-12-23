add_library(kernLower
  Lower.cpp
  LowerTyped.cpp)
target_link_libraries(kernLower PUBLIC kernKIR kernHIR)
kern_link_llvm(kernLower support)
