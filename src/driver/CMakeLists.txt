add_executable(kernc main.cpp Compilation.cpp)
target_compile_definitions(kernc PRIVATE KERN_VERSION="${PROJECT_VERSION}")
target_link_libraries(kernc PRIVATE kernParse kernSema kernLower kernCodeGen)
kern_link_llvm(kernc support core targetparser)
