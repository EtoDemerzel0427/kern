cmake_minimum_required(VERSION 3.20)
# The project is C++ only, but LLVM's CMake config runs check_include_file,
# which compiles C, so C must be enabled too.
project(kern VERSION 0.0.1 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

# The compiler's checks of itself, in an optimized build. A debug build has
# them anyway.
option(KERN_ASSERTIONS "Keep assert() and the KIR verifier in every build" OFF)
if(KERN_ASSERTIONS)
  foreach(config RELEASE RELWITHDEBINFO MINSIZEREL)
    string(REPLACE "-DNDEBUG" "" CMAKE_CXX_FLAGS_${config} "${CMAKE_CXX_FLAGS_${config}}")
  endforeach()
endif()

# LLVM is pinned to one major version. The Homebrew install path is the
# default hint; for any other location pass -DLLVM_DIR=<prefix>/lib/cmake/llvm.
# LLVMConfigVersion.cmake demands an exact major.minor match, so no version is
# passed to find_package and only the major version is checked afterwards.
set(KERN_LLVM_MAJOR 23)
find_package(LLVM REQUIRED CONFIG
  HINTS /opt/homebrew/opt/llvm/lib/cmake/llvm)
if(NOT LLVM_VERSION_MAJOR EQUAL KERN_LLVM_MAJOR)
  message(FATAL_ERROR "Kern needs LLVM ${KERN_LLVM_MAJOR}.x, found ${LLVM_PACKAGE_VERSION} at ${LLVM_DIR}")
endif()
message(STATUS "Using LLVM ${LLVM_PACKAGE_VERSION} from ${LLVM_DIR}")

include_directories(SYSTEM ${LLVM_INCLUDE_DIRS})
separate_arguments(KERN_LLVM_DEFINITIONS NATIVE_COMMAND "${LLVM_DEFINITIONS}")
add_compile_definitions(${KERN_LLVM_DEFINITIONS})

# The compiler itself is built without exceptions or RTTI, like LLVM.
add_compile_options(-Wall -Wextra -Wno-unused-parameter -fno-exceptions -fno-rtti)

# kern_link_llvm(<target> <component>...)
# Homebrew's LLVM links against libLLVM.dylib; otherwise link the static
# component libraries.
function(kern_link_llvm target)
  if(LLVM_LINK_LLVM_DYLIB)
    target_link_libraries(${target} PRIVATE LLVM)
  else()
    llvm_map_components_to_libnames(libs ${ARGN})
    target_link_libraries(${target} PRIVATE ${libs})
  endif()
endfunction()

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${PROJECT_BINARY_DIR}/bin)

# The standard library is Kern source. The compiler looks for it next to
# itself; in the build tree that is a link to the source, so that an edit
# needs no build step.
file(MAKE_DIRECTORY ${PROJECT_BINARY_DIR}/lib/kern)
file(CREATE_LINK ${PROJECT_SOURCE_DIR}/lib/std ${PROJECT_BINARY_DIR}/lib/kern/std
     SYMBOLIC)
install(DIRECTORY lib/std DESTINATION lib/kern)
install(FILES lib/lldb/kern.py DESTINATION lib/kern/lldb)
install(FILES LICENSE THIRD_PARTY.md DESTINATION share/doc/kern)

add_subdirectory(src)
option(KERN_TESTS "Set up the tests, which need lit and LLVM's FileCheck" ON)
if(KERN_TESTS)
  add_subdirectory(test)
endif()
