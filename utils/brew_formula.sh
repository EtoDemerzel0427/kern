#!/bin/sh
# Prints the Homebrew formula that installs the packages of a release:
#
#     utils/brew_formula.sh VERSION SHA256SUMS [URL]
#
# SHA256SUMS is what `shasum -a 256 *.tar.xz` prints. URL is the directory
# the packages are in; without it, that of the release on GitHub. A package
# that SHA256SUMS does not have is left out, which is for trying one alone.
set -eu
version=$1 sums=$2
url=${3:-https://github.com/EtoDemerzel0427/kern/releases/download/v$version}

package() { # SYSTEM, INDENT
  file=kern-$version-$1.tar.xz
  sha=$(awk -v file="$file" '$2 == file {print $1}' "$sums")
  [ -z "$sha" ] || printf '%surl "%s/%s"\n%ssha256 "%s"\n' "$2" "$url" "$file" "$2" "$sha"
}

cat <<EOF
# Made by utils/brew_formula.sh in https://github.com/EtoDemerzel0427/kern
class Kern < Formula
  desc "Compiler for Kern, C++ without the historical baggage"
  homepage "https://github.com/EtoDemerzel0427/kern"
  version "$version"
  license "Apache-2.0" => { with: "LLVM-exception" }

  on_macos do
    depends_on arch: :arm64
    depends_on macos: :sequoia

$(package macos-arm64 '    ')
  end

  on_linux do
    on_intel do
$(package linux-x86_64 '      ')
    end
    on_arm do
$(package linux-arm64 '      ')
    end
  end

  def install
    prefix.install Dir["*"]
  end

  test do
    (testpath/"hello.kn").write <<~KERN
      import std;

      int32_t main() {
          std::println("hello, {}", "Kern");
          return 0;
      }
    KERN
    system bin/"kernc", "hello.kn", "-o", "hello"
    assert_equal "hello, Kern\n", shell_output("./hello")
  end
end
EOF
