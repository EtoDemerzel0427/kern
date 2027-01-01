#!/bin/sh
# Installs a package with the formula of utils/brew_formula.sh and runs the
# formula's test, from a tap that is removed afterwards:
#
#     utils/try_brew.sh kern-VERSION-SYSTEM.tar.xz
set -eu
root=$(cd "$(dirname "$0")/.." && pwd)
dir=$(cd "$(dirname "$1")" && pwd)
file=$(basename "$1")
version=$(echo "$file" | sed 's/^kern-\([0-9.]*\)-.*/\1/')
sums=$(mktemp)
tap=kern-try/local
trap 'rm -f "$sums"; brew uninstall kern 2> /dev/null || true; brew untap $tap || true' EXIT
(cd "$dir" && shasum -a 256 "$file") > "$sums"

brew tap-new --no-git $tap
"$root/utils/brew_formula.sh" "$version" "$sums" "file://$dir" \
  > "$(brew --repository $tap)/Formula/kern.rb"
brew install $tap/kern
brew test $tap/kern
[ "$(kernc --version | head -1 | cut -d' ' -f2)" = "$version" ]
echo "the formula works"
