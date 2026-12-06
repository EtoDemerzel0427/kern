add_library(kernParse
  Parser.cpp
  ParseStmt.cpp
  ParseExpr.cpp)
target_link_libraries(kernParse PUBLIC kernLex kernAST)
kern_link_llvm(kernParse support)
