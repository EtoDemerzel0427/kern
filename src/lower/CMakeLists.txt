add_library(kernLower
  Lower.cpp)
target_link_libraries(kernLower PUBLIC kernKIR)
kern_link_llvm(kernLower support)
