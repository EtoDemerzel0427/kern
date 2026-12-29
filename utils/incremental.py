#!/usr/bin/env python3
"""Checks the build cache against building from scratch (docs/audit/build.md).

Takes programs of several modules, builds each, makes one small edit to one
file, and builds again twice: with the cache of the first build, and without
it. Both have to say the same: the same errors, or the same object file for
every module, byte for byte. A difference means that something the object
file depends on is not in any hash (spec §2.4).

    utils/incremental.py [-j N] [--edits N] [--seed N] [--flags=...] DIR...

DIR is a package with a root module, or a directory of such packages.
"""

import argparse
import concurrent.futures
import os
import pathlib
import random
import re
import shutil
import subprocess
import sys
import tempfile

TOKEN = re.compile(
    r"//[^\n]*|/\*.*?\*/|\"(?:\\.|[^\"\\\n])*\"|'(?:\\.|[^'\\\n])*'"
    r"|\[\[|\]\]|[A-Za-z_]\w*|\d[\w.]*|<=>|[-+*/<>=!&|]=|&&|\|\||->|::|\s+|.",
    re.S,
)
# What a token can become. An empty string takes it out.
CHANGES = {
    "int32_t": ["int64_t", "double", "const int32_t"],
    "int64_t": ["int32_t"],
    "double": ["float"],
    "bool": ["int32_t"],
    "true": ["false"],
    "false": ["true"],
    "struct": ["class"],
    "public": ["private"],
    "private": ["public"],
    "protected": ["public", "private"],
    "constexpr": ["", "consteval"],
    "consteval": ["constexpr"],
    "+": ["-"],
    "*": ["+", ""],
    "<": ["<="],
    "==": ["!="],
    "&": ["", "&&"],
    "&&": ["&"],
    "auto": ["int32_t"],
}
for Word in ("export const static virtual implicit mutable final override "
             "constinit requires").split():
    CHANGES.setdefault(Word, []).append("")


def edits(text):
    """Every edit of a file, as (description, new text)."""
    found = [("a line on top", "\n" + text)]
    at = 0
    for m in TOKEN.finditer(text):
        token, at = m.group(), m.start()
        new = list(CHANGES.get(token, []))
        if token.isdigit():
            new.append(str(int(token) + 1))
        elif token[0] == '"' and len(token) > 2:
            new.append(token[:-1] + 'x"')
        line = text.count("\n", 0, at) + 1
        for n in new:
            found.append((f"line {line}: '{token}' -> '{n}'",
                          text[:at] + n + text[m.end():]))
    lines = text.splitlines(keepends=True)
    for i, line in enumerate(lines):
        if not line.strip() or line.lstrip().startswith("//"):
            continue
        found.append((f"line {i + 1} taken out: {line.strip()}",
                      "".join(lines[:i] + lines[i + 1:])))
        if i + 1 < len(lines) and lines[i + 1].strip():
            found.append((f"lines {i + 1} and {i + 2} swapped",
                          "".join(lines[:i] + [lines[i + 1], line] +
                                  lines[i + 2:])))
        if line.rstrip().endswith(";"):
            found.append((f"line {i + 1} moved right: {line.strip()}",
                          "".join(lines[:i] + ["  " + line] + lines[i + 1:])))
    return found


def objects(cache):
    return {f.name: f.read_bytes() for f in cache.rglob("*")
            if f.is_file() and f.suffix in (".o", ".bc", ".kni")
            and f.parent.name != "lto"}


class Program:
    def __init__(self, src, work, args):
        self.src, self.args = src, args
        self.work = pathlib.Path(tempfile.mkdtemp(dir=work))
        self.code = self.work / "src"
        shutil.copytree(src, self.code, ignore=shutil.ignore_patterns(".kern"))

    def build(self, cache):
        run = subprocess.run(
            [self.args.kernc, str(self.code), "--cache-dir", str(cache), "-v",
             "-j1", "-o", str(self.work / "a"), *self.args.flags],
            capture_output=True, text=True, timeout=120)
        said = run.stderr.splitlines()
        built = {l.split()[-1] for l in said if "kernc: compiling " in l}
        errors = [l for l in said if re.search(r"\b(error|Assertion)\b", l)]
        return run.returncode, errors, built

    def fresh(self, name, source, only=""):
        cache = self.work / name
        shutil.rmtree(cache, ignore_errors=True)
        cache.mkdir()
        for f in source.glob("*/" + (only or "*")):
            if f.is_file():
                to = cache / f.parent.name
                to.mkdir(exist_ok=True)
                shutil.copy2(f, to)
        return cache

    def run(self, rng, part=0, parts=1):
        """The number of edits tried, compiled, and rebuilt for nothing, and
        what went wrong."""
        base = self.work / "base"
        code, errors, _ = self.build(base)
        if code:
            return 0, 0, 0, []  # a test of errors
        before = objects(base)
        todo = [(f, what, text) for f in sorted(self.code.rglob("*.kn"))
                for what, text in edits(f.read_text(encoding="utf-8"))]
        if len(todo) > self.args.edits:
            todo = rng.sample(todo, self.args.edits)
        todo = todo[part::parts]
        wrong, compiled, needless = [], 0, 0
        for file, what, text in todo:
            old = file.read_text(encoding="utf-8")
            file.write_text(text, encoding="utf-8")
            try:
                warm = self.fresh("warm", base)
                # The standard library is not edited: it need not be built
                # each time.
                cold = self.fresh("cold", base, only="std.*")
                w, c = self.build(warm), self.build(cold)
                where = f"{self.src.name}/{file.relative_to(self.code)}: {what}"
                if w[:2] != c[:2]:
                    wrong.append(f"{where}\n  with the cache: {w[0]} {w[1][:2]}"
                                 f"\n  from scratch:   {c[0]} {c[1][:2]}")
                elif not c[0]:
                    compiled += 1
                    a, b = objects(warm), objects(cold)
                    differ = sorted(n for n in b if a.get(n) != b[n])
                    if differ:
                        wrong.append(f"{where}\n  different: "
                                     f"{' '.join(differ)}; compiled "
                                     f"{' '.join(sorted(w[2]))}")
                    own = file.parent.relative_to(self.code).parts
                    for m in w[2] - {".".join(own) or "(root)"}:
                        name = "+root" if m == "(root)" else m
                        needless += all(before.get(name + e) == b.get(name + e)
                                        for e in (".o", ".bc"))
            except subprocess.TimeoutExpired:
                wrong.append(f"{self.src.name}: {what}: timed out")
            finally:
                file.write_text(old, encoding="utf-8")
        shutil.rmtree(self.work, ignore_errors=True)
        return len(todo), compiled, needless, wrong


def main():
    p = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    p.add_argument("dirs", nargs="+", type=pathlib.Path)
    p.add_argument("-j", type=int, default=4)
    p.add_argument("--edits", type=int, default=40, help="for each program")
    p.add_argument("--seed", type=int, default=1)
    p.add_argument("--flags", type=str.split, default=[])
    p.add_argument("--kernc", default="build/bin/kernc")
    args = p.parse_args()
    args.kernc = os.path.abspath(args.kernc)

    def is_package(d):
        return any("int32_t main(" in f.read_text(encoding="utf-8")
                   for f in d.glob("*.kn"))

    found = []
    for d in args.dirs:
        found += [d] if is_package(d) else sorted(
            {f.parent for f in d.rglob("*.kn") if is_package(f.parent)
             and any(s.is_dir() and any(s.rglob("*.kn"))
                     for s in f.parent.iterdir())})
    with tempfile.TemporaryDirectory(prefix="kern-inc-") as work, \
            concurrent.futures.ThreadPoolExecutor(args.j) as pool:
        parts = max(1, args.j // len(found))
        jobs = [pool.submit(lambda d, n: Program(d, work, args).run(
            random.Random(f"{args.seed} {d.name}"), n, parts), d, n)
            for d in found for n in range(parts)]
        results = [j.result() for j in jobs]
    wrong = [w for r in results for w in r[3]]
    for w in wrong:
        print(w)
    print(f"{len(found)} programs, {sum(r[0] for r in results)} edits, "
          f"{sum(r[1] for r in results)} of them compile; "
          f"{sum(r[2] for r in results)} modules compiled again to the same "
          f"code; {len(wrong)} wrong")
    return 1 if wrong else 0


if __name__ == "__main__":
    sys.exit(main())
