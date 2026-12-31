#!/bin/sh
# Builds a small project again and again, changing it in between, and prints
# what Ninja says: scenario.sh NINJA DIRECTORY. expected.txt is the output with
# the C++ Ninja 1.12.1.
set -e
ninja=$1
mkdir -p "$2"
cd "$2"
unset NINJA_STATUS

cat > build.ninja <<'END'
ninja_required_version = 1.5
builddir = log
pool one
  depth = 1
rule compile
  command = cat $in $headers > $out && echo "$out: $in $headers" > $out.d$also
  depfile = $out.d
  deps = gcc
  description = COMPILE $out
rule link
  command = cat $out.list > /dev/null && cat $in > $out
  rspfile = $out.list
  rspfile_content = $in_newline
  pool = one
rule configure
  command = if cmp -s $in $out; then :; else cp $in $out; fi
  restat = 1
rule scan
  command = cp $in $out
rule fail
  command = echo "something is wrong" && exit 3
build config.h: configure config.h.in
build a.o: compile a.c || config.h
  headers = config.h
build b$ c.o: compile b.c | list.h || config.h
  headers = list.h
build order.dd: scan order.dd.in
build d.o: compile d.c || order.dd
  headers = list.h
  dyndep = order.dd
  also =  && : > d.extra
build program: link a.o b$ c.o d.o
build broken: fail
build one: phony two
build two: phony one
build all: phony program
default all
END
cat > order.dd.in <<'END'
ninja_dyndep_version = 1
build d.o | d.extra: dyndep | a.o
END
for file in a.c b.c d.c list.h config.h.in; do echo "$file" > $file; done

run() {
  echo "== ninja $*"
  "$ninja" "$@" 2>&1 || echo "== exit $?"
}
# The time of a file has to differ from what was written before it.
change() {
  sleep 0.05
  echo "== change $1"
  echo "$2" >> "$1"
}

run -j1
run
change list.h "more"
run -j1 -v
change config.h.in "more"
run -j1
sleep 0.05
echo "== touch config.h.in"
touch config.h.in
run -j1
rm program
run -n
run -j1
run -j1 broken a.o
run one
run progam
run -t targets all
run -t targets depth 2
run -t query program
run -t commands program
run -t inputs all
run -t rules -d
run -t deps a.o | sed 's/mtime [0-9]*/mtime N/'
run -t missingdeps
run -t recompact
run
cut -f 4,5 log/.ninja_log | sort
run -t clean
ls
