add_library(kernAST
  AST.cpp
  Subobjects.cpp
  ASTDumper.cpp
  Interface.cpp
  Mangle.cpp
  Type.cpp)
target_link_libraries(kernAST PUBLIC kernBasic)
kern_link_llvm(kernAST support)
