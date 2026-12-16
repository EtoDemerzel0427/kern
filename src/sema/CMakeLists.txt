add_library(kernSema
  Sema.cpp
  SemaExpr.cpp
  SemaTemplate.cpp
  SemaLambda.cpp
  SemaRequests.cpp
  SemaImmediate.cpp
  Literals.cpp
  ConstantEval.cpp)
target_link_libraries(kernSema PUBLIC kernAST)
kern_link_llvm(kernSema support)
