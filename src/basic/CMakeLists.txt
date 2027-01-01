add_library(kernBasic
  Diagnostic.cpp
  LibraryNames.cpp
  Target.cpp
  TokenKinds.cpp)
target_include_directories(kernBasic PUBLIC ${PROJECT_SOURCE_DIR}/src)
kern_link_llvm(kernBasic support targetparser)
