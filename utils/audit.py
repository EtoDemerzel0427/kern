#!/usr/bin/env python3
"""Run the cases of a standard audit file (docs/audit-plan.md).

An audit file, test/audit/<clause>.kn, holds many small programs, each
after a line '//--- <name>.kn' (the format of LLVM's split-file). Each
program says what Kern does with it:

  //> text                 a line the program prints, in order; a program
                           without 'expect-error' must compile, run, exit 0
                           and print exactly these lines.
  // exit-code: N          the program exits with N instead of 0; a
                           negative N is the signal that ends it (-6 is
                           SIGABRT). The C++ twin has to do the same. -5 is
                           a trap: SIGTRAP on ARM, SIGILL on x86.
  // expect-error: text    an error on this line whose message contains
                           text; every error of the program must be one of
                           these, and each of these must be reported.
  // expect-error@-1: text the same, for the line one above (or @+1,
                           below): a line ending in a backslash can
                           hold no comment.

Without --cxx the script checks only those expectations; lit runs it
this way. With --cxx it also compiles the C++ twin of each case, the
section of the same name in test/audit/Inputs/<clause>.cpp, and checks
that the C++ compiler accepts or rejects it the same way and that the
program prints the same lines. A case that differs from C++ on purpose
says so in a line '// differs: <spec section and why>'; then the C++ twin
has to behave differently, so that the difference stays the one written
down. So does '// clang-differs: <why>' on a case where the C++ compiler
is the one that departs from the standard (another compiler and the
standard's own example agree with Kern). A case with no C++ counterpart
says '// kern-only: <why>'.

A case of several files has them in sections '//--- <name>/<path>': for Kern
the directory <name> is the program, with its modules below it; in C++ the
.cppm files are module interfaces, each after those it imports, and
the other files are compiled with them. The remarks about the whole case
stand in any of its files.
"""

import argparse
import concurrent.futures
import os
import platform
import re
import shlex
import subprocess
import sys
import tempfile

MARK = re.compile(r"^//--- (\S+)$")


def split(path):
    """Returns {case: (first line number, {file: text})} for path."""
    cases = {}
    lines = None
    with open(path, encoding="utf-8") as f:
        for no, line in enumerate(f, 1):
            m = MARK.match(line.rstrip("\n"))
            if m:
                case, slash, file = m.group(1).partition("/")
                if not slash:
                    case, file = os.path.splitext(case)[0], case
                _, files = cases.setdefault(case, (no + 1, {}))
                if file in files or (files and not slash):
                    sys.exit(f"{path}:{no}: '{m.group(1)}' appears twice")
                lines = files[file] = []
            elif lines is not None:
                lines.append(line)
    return {case: (no, {file: "".join(l) for file, l in files.items()})
            for case, (no, files) in cases.items()}


def write(files, tmp):
    """Writes the files of a case below tmp; returns their paths."""
    paths = []
    for file, text in files.items():
        paths.append(os.path.join(tmp, file))
        os.makedirs(os.path.dirname(paths[-1]), exist_ok=True)
        with open(paths[-1], "w", encoding="utf-8") as f:
            f.write(text)
    return paths


def expectations(text):
    out = []
    errors = []
    differs = kern_only = None
    for no, line in enumerate(text.splitlines(), 1):
        m = re.search(r"//> ?(.*)$", line)
        if m:
            out.append(m.group(1))
        # "// expect-error@-1: substr" expects it on another line, for a
        # line that cannot hold a comment (one ending in a backslash).
        m = re.search(r"// expect-error(?:@([+-]\d+))?:[ \t]*(.*)$", line)
        if m:
            errors.append((no + int(m.group(1) or 0), m.group(2).strip()))
        m = re.search(r"// (?:clang-)?differs: (.*)$", line)
        if m:
            differs = m.group(1)
        m = re.search(r"// kern-only: (.*)$", line)
        if m:
            kern_only = m.group(1)
    return out, errors, differs, kern_only


def run(cmd, timeout=60):
    p = subprocess.run(cmd, capture_output=True, text=True, timeout=timeout)
    return p.returncode, p.stdout, p.stderr


def exit_code(text):
    m = re.search(r"// exit-code: (-?\d+)", text)
    return int(m.group(1)) if m else 0


class Crash(Exception):
    """The compiler stopped in another way than with errors, whatever errors
    it gave before."""


def compile_and_run(compile_cmd, exe, want_code=0):
    code, _, err = run(compile_cmd)
    if code < 0 or code > 1:
        raise Crash(f"the compiler crashed, exit code {code}:\n{err}")
    if code != 0:
        return False, None, err
    code, out, err2 = run([exe])
    if want_code == -5 and code == -4 and platform.machine() in ("x86_64", "AMD64"):
        code = -5  # x86 traps with an invalid instruction
    if code != want_code:
        return True, None, f"exit code {code}\n{out}{err2}"
    return True, out.splitlines(), ""


ERROR = re.compile(r"^([^:\n]*):(\d+):\d+: error: (.*)$", re.M)


def check_kern(kernc, files, tmp):
    paths = write(files, tmp)
    exe = os.path.join(tmp, "case.kern")
    several = len(files) > 1
    text = "".join(files.values())
    want_out, _, _, _ = expectations(text)
    want_errors = [(file if several else "", line, sub)
                   for file, t in files.items()
                   for line, sub in expectations(t)[1]]
    problems = []
    try:
        ok, out, err = compile_and_run(
            kernc + [tmp if several else paths[0], "-o", exe], exe,
            exit_code(text))
    except Crash as crash:
        return False, [str(crash)]
    if want_errors:
        if ok:
            problems.append("Kern accepts it, an error was expected")
            return False, problems
        got = [(os.path.relpath(p, tmp) if several else "", int(l), msg)
               for p, l, msg in ERROR.findall(err)]
        for file, line, sub in want_errors:
            if not any((f, l) == (file, line) and sub in msg for f, l, msg in got):
                problems.append(f"no error on line {line} {file} containing '{sub}'")
        for file, line, msg in got:
            if not any((f, l) == (file, line) and sub in msg
                       for f, l, sub in want_errors):
                problems.append(f"unexpected error on line {line} {file}: {msg}")
        if not got:
            problems.append("compilation failed without an error:\n" + err)
        return False, problems
    if not ok:
        problems.append("Kern rejects it:\n" + err)
    elif out is None:
        problems.append("the program failed: " + err)
    elif out != want_out:
        problems.append(f"output {out}, expected {want_out}")
    return True, problems


def check_cxx(cxx, files, kern_accepts, want_out, differs, tmp, want_code=0):
    paths = write(files, tmp)
    exe = os.path.join(tmp, "case.cxx")
    cmd = cxx + [f"-fprebuilt-module-path={tmp}"] if len(files) > 1 else cxx
    ok = True
    for i, (path, text) in enumerate(zip(paths, files.values())):
        m = re.search(r"^export module ([\w.:]+);", text, re.M)
        if ok and m and path.endswith(".cppm"):
            pcm = os.path.join(tmp, m.group(1).replace(":", "-") + ".pcm")
            code, _, err = run(cmd + ["--precompile", path, "-o", pcm])
            ok = code == 0
            # Not the source again: that leaves a .pcm in this directory.
            paths[i] = pcm
    if ok:
        ok, out, err = compile_and_run(cmd + paths + ["-o", exe], exe, want_code)
    if not ok:
        same = not kern_accepts
        detail = "C++ rejects it" + ("" if same else ":\n" + err)
    elif out is None:
        same = False
        detail = "the C++ program failed: " + err
    else:
        same = kern_accepts and out == want_out
        detail = f"C++ accepts it and prints {out}"
    if differs:
        return [] if not same else [f"marked 'differs', but C++ does the same ({detail})"]
    return [] if same else [detail]


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--kernc", required=True, help="the kernc command, with its flags")
    ap.add_argument("--cxx", help="a C++ compiler command to compare with, e.g. 'clang++ -std=c++23'")
    ap.add_argument("-j", type=int, default=2)
    ap.add_argument("--only", help="run only the cases whose name contains this")
    ap.add_argument("file")
    args = ap.parse_args()

    kernc = shlex.split(args.kernc)
    cases = split(args.file)
    twins = {}
    if args.cxx:
        twin = os.path.join(os.path.dirname(args.file), "Inputs",
                            os.path.splitext(os.path.basename(args.file))[0] + ".cpp")
        twins = split(twin)
        for name in twins:
            if name not in cases:
                print(f"{twin}: '{name}' has no Kern case")
    names = [n for n in cases if not args.only or args.only in n]

    def one(name):
        start, files = cases[name]
        text = "".join(files.values())
        _, _, differs, kern_only = expectations(text)
        with tempfile.TemporaryDirectory() as tmp, \
                tempfile.TemporaryDirectory() as cxx_tmp:
            accepts, problems = check_kern(kernc, files, tmp)
            if args.cxx:
                want_out = expectations(text)[0]
                if name in twins:
                    if kern_only:
                        problems.append("marked 'kern-only' but has a C++ twin")
                    problems += check_cxx(shlex.split(args.cxx), twins[name][1],
                                          accepts, want_out, differs, cxx_tmp,
                                          exit_code(text))
                elif not kern_only:
                    problems.append("no C++ twin")
        return name, start, problems

    failed = 0
    with concurrent.futures.ThreadPoolExecutor(args.j) as pool:
        for name, start, problems in pool.map(one, names):
            if problems:
                failed += 1
                print(f"FAIL {name} ({args.file}:{start})")
                for p in problems:
                    print("  " + p.replace("\n", "\n  "))
    print(f"{len(names) - failed} of {len(names)} cases pass")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
