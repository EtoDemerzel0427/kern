cmake_minimum_required(VERSION 3.20)
# 只写 C++，但 LLVM 的 CMake 配置会用 C 做 check_include_file，所以要启用 C。
project(kern VERSION 0.0.1 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Debug CACHE STRING "Build type" FORCE)
endif()

# LLVM：固定大版本。Homebrew 的安装路径作为默认提示，
# 其他位置用 -DLLVM_DIR=<prefix>/lib/cmake/llvm 指定。
# LLVMConfigVersion.cmake 要求 major.minor 完全一致，所以这里不传版本号，只检查大版本。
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

# 编译器本身也不用异常和 RTTI，和 LLVM 的代码风格一致。
add_compile_options(-Wall -Wextra -Wno-unused-parameter -fno-exceptions -fno-rtti)

# kern_link_llvm(<target> <component>...)
# Homebrew 的 LLVM 默认链接 libLLVM.dylib；否则按组件链接静态库。
function(kern_link_llvm target)
  if(LLVM_LINK_LLVM_DYLIB)
    target_link_libraries(${target} PRIVATE LLVM)
  else()
    llvm_map_components_to_libnames(libs ${ARGN})
    target_link_libraries(${target} PRIVATE ${libs})
  endif()
endfunction()

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${PROJECT_BINARY_DIR}/bin)

add_subdirectory(src)
add_subdirectory(test)
