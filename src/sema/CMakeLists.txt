add_library(kernSema
  Sema.cpp
  SemaExpr.cpp
  SemaTemplate.cpp
  SemaLambda.cpp
  SemaRequests.cpp
  SemaImmediate.cpp
  Literals.cpp
  ConstantEval.cpp
  TemplateShape.cpp)
target_link_libraries(kernSema PUBLIC kernAST kernLex)
kern_link_llvm(kernSema support)
