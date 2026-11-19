add_executable(kernc main.cpp)
target_compile_definitions(kernc PRIVATE KERN_VERSION="${PROJECT_VERSION}")
kern_link_llvm(kernc support core targetparser)
