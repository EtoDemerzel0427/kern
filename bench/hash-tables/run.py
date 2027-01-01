#!/usr/bin/env python3
"""Kern's std::unordered_set and unordered_map against libc++ and libstdc++
(spec §4.5).

Kern's table is open addressing and compares sixteen control bytes at a
time; bytewise::set (kn/bytewise/) is the same table walking the bytes
one by one, so that the two Kern columns differ in that alone. C++'s
tables are chained nodes.

First counts key comparisons per lookup (no timing), then times each job:
11 runs of every program, interleaved, best and median in ns per
operation.

    python3 bench/hash-tables/run.py build/bin/kernc /opt/homebrew/opt/llvm/bin/clang++ g++-16
"""
import os, subprocess, sys, tempfile

here = os.path.dirname(os.path.abspath(__file__))
kernc, clang, gcc = sys.argv[1], sys.argv[2], sys.argv[3]
out = tempfile.mkdtemp()
kn, libcxx, libstdcxx = (os.path.join(out, n) for n in ("kn", "libcxx", "libstdcxx"))
subprocess.check_call([kernc, os.path.join(here, "kn"), "-O2", "--no-cache", "-o", kn])
source = os.path.join(here, "cpp", "main.cpp")
subprocess.check_call([clang, "-O2", "-std=c++23", "-stdlib=libc++", source, "-o", libcxx])
subprocess.check_call([gcc, "-O2", "-std=c++23", source, "-o", libstdcxx])

def run(exe, table, job, n, reps):
    return subprocess.run([exe, str(table), str(job), str(n), str(reps)],
                          capture_output=True, text=True, check=True).stdout.split()

print("key comparisons per lookup (found, not found)")
for n, load in ((458752, "7/16"), (917504, "7/8")):
    print(f"  {n} keys, Kern's table {load} full")
    for label, exe, table in (("Kern, 16 bytes at a time", kn, 0), ("Kern, byte by byte", kn, 1),
                              ("libc++", libcxx, 0), ("libstdc++", libstdcxx, 0)):
        hit, miss = run(exe, table, 9, n, 1)
        print(f"    {label:24} {hit}  {miss}")

everyone = [("Kern", kn, 0), ("Kern byte by byte", kn, 1), ("libc++", libcxx, 0),
            ("libstdc++", libstdcxx, 0)]
std_only = [("Kern", kn, 0), ("libc++", libcxx, 0), ("libstdc++", libstdcxx, 0)]
jobs = [
    (0, "insert into an empty set, which grows", everyone, 1),
    (1, "lookup, found", everyone, 1),
    (2, "lookup, not found", everyone, 1),
    (3, "erase one, insert one", everyone, 2),
    (4, "visit every key", everyone, 1),
    (5, "map: m[k] += 1, n / 4 distinct keys", std_only, 1),
    (6, "lookup, found, string keys of 10 to 16 bytes", std_only, 1),
]
# n, and how many times over: about 2 * 10^7 operations a run. Kern's
# table is 49%, 76% and 83% full at these sizes.
sizes = [(1000, 20000), (100000, 200), (3500000, 6)]
for job, name, programs, ops_per_step in jobs:
    print(name)
    for n, reps in sizes:
        times = {label: [] for label, _, _ in programs}
        for _ in range(11):
            for label, exe, table in programs:
                times[label].append(float(run(exe, table, job, n, reps)[1]))
        print(f"  n = {n}")
        for label, ts in times.items():
            ts.sort()
            per = n * reps * ops_per_step
            print(f"    {label:18} best {ts[0] / per * 1e9:7.2f} ns, median {ts[5] / per * 1e9:7.2f}")
