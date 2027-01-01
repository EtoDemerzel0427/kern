#!/bin/sh
# Makes the archive that people download:
#
#     utils/package.sh LLVM-PREFIX BUILD-DIR OUT-DIR
#
# LLVM-PREFIX is what utils/build_llvm.sh installed. The result is
# OUT-DIR/kern-VERSION-SYSTEM.tar.xz, with everything in one directory:
# bin/kernc, lib/kern and the licenses. It can be put anywhere.
# utils/try_package.sh tries it.
set -eu
llvm=$1 build=$2 out=$3
root=$(cd "$(dirname "$0")/.." && pwd)

version=$(sed -n 's/^project(kern VERSION \([0-9.]*\).*/\1/p' "$root/CMakeLists.txt")
case $(uname -sm) in
  "Darwin arm64")  system=macos-arm64 flags="-Wl,-dead_strip" ;;
  "Linux x86_64")  system=linux-x86_64 flags="-Wl,--gc-sections -static-libstdc++ -static-libgcc" ;;
  "Linux aarch64") system=linux-arm64 flags="-Wl,--gc-sections -static-libstdc++ -static-libgcc" ;;
  *) echo "no packages are made for $(uname -sm)" >&2; exit 1 ;;
esac

cmake -G Ninja -S "$root" -B "$build" -DCMAKE_BUILD_TYPE=Release \
  -DLLVM_DIR="$llvm/lib/cmake/llvm" -DCMAKE_EXE_LINKER_FLAGS="$flags"
cmake --build "$build" --target kernc

name=kern-$version-$system
mkdir -p "$out"
stage=$(mktemp -d)
trap 'rm -rf "$stage"' EXIT
cmake --install "$build" --prefix "$stage/$name" --strip > /dev/null
cp "$llvm/LICENSE.TXT" "$stage/$name/share/doc/kern/LICENSE-LLVM.txt"

# Only what every system has may be left to find at run time.
echo "kernc needs:"
if [ "$(uname)" = Darwin ]; then
  needs=$(otool -L "$stage/$name/bin/kernc" | tail -n +2 | awk '{print $1}')
  others=$(echo "$needs" | grep -v '^/usr/lib/' || true)
else
  needs=$(objdump -p "$stage/$name/bin/kernc" | awk '$1 == "NEEDED" {print $2}')
  others=$(echo "$needs" | grep -vE '^(libc|libm|libdl|librt|libpthread|ld-linux-.*)\.so' || true)
fi
echo "$needs"
if [ -n "$others" ]; then
  echo "error: not every system has: $others" >&2
  exit 1
fi

tar -C "$stage" -cJf "$out/$name.tar.xz" "$name"
ls -l "$out/$name.tar.xz" "$stage/$name/bin/kernc"
