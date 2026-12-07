add_library(kernAST
  AST.cpp
  ASTDumper.cpp
  Interface.cpp
  Type.cpp)
target_link_libraries(kernAST PUBLIC kernBasic)
kern_link_llvm(kernAST support)
