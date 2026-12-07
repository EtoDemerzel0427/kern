add_library(kernSema
  Sema.cpp
  SemaExpr.cpp
  SemaTemplate.cpp
  Literals.cpp)
target_link_libraries(kernSema PUBLIC kernAST)
kern_link_llvm(kernSema support)
