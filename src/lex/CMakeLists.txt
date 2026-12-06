add_library(kernLex Lexer.cpp)
target_link_libraries(kernLex PUBLIC kernBasic)
kern_link_llvm(kernLex support)
