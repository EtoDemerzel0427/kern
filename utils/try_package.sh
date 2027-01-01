#!/bin/sh
# Tries a package the way someone who downloaded it would, on a system that
# has a C compiler and nothing else of ours:
#
#     utils/try_package.sh kern-VERSION-SYSTEM.tar.xz
set -eu
root=$(cd "$(dirname "$0")/.." && pwd)
dir=$(mktemp -d)
trap 'rm -rf "$dir"' EXIT

# A directory with a space in its name, and a link to kernc from another.
mkdir "$dir/some where" "$dir/bin"
tar -C "$dir/some where" -xf "$1"
ln -s "$dir/some where"/kern-*/bin/kernc "$dir/bin/kernc"
kernc=$dir/bin/kernc
cp -R "$root/examples" "$dir/examples"
cd "$dir"

"$kernc" --version

cat > all.kn <<'EOF'
import std;
import std.fs;
import std.simd;
import std.views;

int32_t main() {
    std::atomic<int32_t> n{0};
    {
        std::vector<std::thread> threads{};
        for (int32_t i = 0; i < 4; i++) {
            threads.push_back(std::thread{[&n] { n.fetch_add(1); }});
        }
        for (std::thread& t : threads) {
            t.join();
        }
    }
    std::simd::vec<float, 4> v = {1.0f, 2.0f, 3.0f, 4.0f};
    std::println("{} {} {:.3f}", n.load(), std::simd::reduce_add(v * v), std::sin(1.0));
    return 0;
}
EOF
for flags in "-O0" "-O2" "-O2 -mcpu=native" "-g"; do
  echo "== $flags"
  # shellcheck disable=SC2086
  "$kernc" $flags all.kn -o all
  [ "$(./all)" = "4 30 0.841" ]
  # shellcheck disable=SC2086
  "$kernc" $flags examples/words.kn -o words
  ./words "$root/README.md" > words.txt
  [ -s words.txt ]
  # shellcheck disable=SC2086
  "$kernc" $flags examples/logstat -o logstat
done
echo "the package works"
