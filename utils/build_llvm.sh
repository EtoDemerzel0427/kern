#!/bin/sh
# For making the packages only (.github/workflows/package.yml runs it, once
# for each version of LLVM). Who downloads a package needs no LLVM, and who
# builds Kern from source uses the LLVM of a package manager (README.md).
#
# Builds the part of LLVM that goes into the kernc of a package:
#
#     utils/build_llvm.sh LLVM-SOURCE BUILD-DIR PREFIX
#
# The LLVM of a package manager is made for the system it comes from, and
# wants libraries such as z3 and zstd that other machines do not have. This
# one is static, makes code for this kind of processor only and needs
# nothing but the system's C and C++ libraries. FileCheck and the other
# tools are for Kern's tests.
set -eu
source=$1 build=$2 prefix=$3

cmake -G Ninja -S "$source/llvm" -B "$build" \
  -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_INSTALL_PREFIX="$prefix" \
  -DLLVM_TARGETS_TO_BUILD=Native \
  -DLLVM_ENABLE_ZLIB=OFF \
  -DLLVM_ENABLE_ZSTD=OFF \
  -DLLVM_ENABLE_LIBXML2=OFF \
  -DLLVM_ENABLE_LIBEDIT=OFF \
  -DLLVM_ENABLE_CURL=OFF \
  -DLLVM_ENABLE_FFI=OFF \
  -DLLVM_ENABLE_Z3_SOLVER=OFF \
  -DLLVM_ENABLE_BINDINGS=OFF \
  -DLLVM_INCLUDE_TESTS=OFF \
  -DLLVM_INCLUDE_EXAMPLES=OFF \
  -DLLVM_INCLUDE_BENCHMARKS=OFF \
  -DLLVM_INCLUDE_DOCS=OFF \
  -DLLVM_INSTALL_UTILS=ON \
  -DLLVM_DISTRIBUTION_COMPONENTS="llvm-headers;llvm-libraries;cmake-exports;FileCheck;not;count;split-file;llvm-nm;llvm-objdump"
cmake --build "$build" --target install-distribution
cp "$source/llvm/LICENSE.TXT" "$prefix/LICENSE.TXT"
