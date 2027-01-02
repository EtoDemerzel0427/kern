add_library(kernAST
  AST.cpp
  DebugName.cpp
  RecordLayout.cpp
  Scalar.cpp
  Subobjects.cpp
  ASTDumper.cpp
  Interface.cpp
  Mangle.cpp
  TemplateValue.cpp
  Type.cpp)
target_link_libraries(kernAST PUBLIC kernBasic kernLex)
kern_link_llvm(kernAST support demangle)
