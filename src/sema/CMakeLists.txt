add_library(kernSema
  Sema.cpp
  SemaExpr.cpp
  SemaTemplate.cpp
  ClassDeduction.cpp
  SemaLambda.cpp
  SemaLocalClass.cpp
  SemaRequests.cpp
  SemaReturn.cpp
  SemaImmediate.cpp
  SemaCompare.cpp
  Literals.cpp
  ConstantEval.cpp
  TemplateShape.cpp
  SemaTyped.cpp
  TypedChecker.cpp
  TypedCreate.cpp
  TypedLifetime.cpp
  TypedSpecial.cpp
  TypedUses.cpp
  TypedDiagnostics.cpp)
target_link_libraries(kernSema PUBLIC kernAST kernHIR kernLex)
kern_link_llvm(kernSema support targetparser)
