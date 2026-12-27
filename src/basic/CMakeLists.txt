add_library(kernBasic
  Diagnostic.cpp
  LibraryNames.cpp
  TokenKinds.cpp)
target_include_directories(kernBasic PUBLIC ${PROJECT_SOURCE_DIR}/src)
kern_link_llvm(kernBasic support)
