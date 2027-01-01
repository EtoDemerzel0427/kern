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
#
# It is built twice. The first one counts what runs while a kernc with it
# compiles Kern programs; the second one is optimized for that. Without
# this, kernc -O2 takes twice as long as with Homebrew's LLVM, which is
# built in a similar way. The C++ compiler has to be clang.
set -eu
root=$(cd "$(dirname "$0")/.." && pwd)
source=$1 build=$2 prefix=$3
mkdir -p "$build"
build=$(cd "$build" && pwd)

# configure DIR PREFIX OPTIONS...
configure() {
  dir=$1 to=$2
  shift 2
  cmake -G Ninja -S "$source/llvm" -B "$dir" \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_INSTALL_PREFIX="$to" \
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
    "$@"
}

echo "== LLVM that counts"
# What the tools of the build itself do is not of interest.
export LLVM_PROFILE_FILE=/dev/null
configure "$build/counting" "$build/counting-llvm" \
  -DLLVM_BUILD_INSTRUMENTED=IR \
  -DLLVM_DISTRIBUTION_COMPONENTS="llvm-headers;llvm-libraries;cmake-exports"
cmake --build "$build/counting" --target install-distribution

echo "== Counting"
cmake -G Ninja -S "$root" -B "$build/counting-kern" -DCMAKE_BUILD_TYPE=Release \
  -DLLVM_DIR="$build/counting-llvm/lib/cmake/llvm" \
  -DKERN_TESTS=OFF \
  -DCMAKE_EXE_LINKER_FLAGS=-fprofile-generate
cmake --build "$build/counting-kern" --target kernc
mkdir -p "$build/counts" "$build/no-linker"
# The programs are not to run, and the container may be too old for them: a
# linker that does nothing.
for tool in cc dsymutil; do
  printf '#!/bin/sh\n' > "$build/no-linker/$tool"
  chmod +x "$build/no-linker/$tool"
done
export LLVM_PROFILE_FILE="$build/counts/%m.profraw"
for program in examples/words.kn examples/logstat ports/tinyxml2 ports/box2d \
               ports/ninja/main.kn ports/leveldb bench/std/kn \
               bench/hash-tables/kn; do
  for flags in "-O0" "-O0 -g" "-O1" "-O2" "-O2 -fno-lto"; do
    # shellcheck disable=SC2086
    PATH="$build/no-linker:$PATH" "$build/counting-kern/bin/kernc" --no-cache $flags "$root/$program" -o "$build/program"
  done
done
export LLVM_PROFILE_FILE=/dev/null
if [ "$(uname)" = Darwin ]; then profdata="xcrun llvm-profdata"; else profdata=llvm-profdata; fi
$profdata merge -o "$build/kernc.profdata" "$build"/counts/*.profraw

echo "== LLVM"
configure "$build/llvm" "$prefix" \
  -DLLVM_PROFDATA_FILE="$build/kernc.profdata" \
  -DLLVM_DISTRIBUTION_COMPONENTS="llvm-headers;llvm-libraries;cmake-exports;FileCheck;not;count;split-file;llvm-nm;llvm-objdump"
cmake --build "$build/llvm" --target install-distribution
cp "$source/llvm/LICENSE.TXT" "$prefix/LICENSE.TXT"
