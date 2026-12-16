#!/usr/bin/env python3
"""Kern's std::flat_map against the std::flat_map and the std::map of
libc++ and libstdc++ (spec §4.5). Keys and values are uint64_t.

7 runs of every program for each job, interleaved, best and median in ns
per operation.

    python3 bench/sorted-maps/run.py build/bin/kernc /opt/homebrew/opt/llvm/bin/clang++ g++-16
"""
import os, subprocess, sys, tempfile

here = os.path.dirname(os.path.abspath(__file__))
kernc, clang, gcc = sys.argv[1], sys.argv[2], sys.argv[3]
only = [int(a) for a in sys.argv[4:]]  # the jobs to run; all if none
out = tempfile.mkdtemp()
kn, libcxx, libstdcxx = (os.path.join(out, n) for n in ("kn", "libcxx", "libstdcxx"))
subprocess.check_call([kernc, os.path.join(here, "kn"), "-O2", "--no-cache", "-o", kn])
source = os.path.join(here, "cpp", "main.cpp")
subprocess.check_call([clang, "-O2", "-std=c++23", "-stdlib=libc++", source, "-o", libcxx])
subprocess.check_call([gcc, "-O2", "-std=c++23", source, "-o", libstdcxx])

programs = [("Kern flat_map", kn, 0), ("libc++ flat_map", libcxx, 0),
            ("libstdc++ flat_map", libstdcxx, 0), ("libc++ map", libcxx, 1),
            ("libstdc++ map", libstdcxx, 1)]
# n, and how often over.
PROBES = 500000  # lookups in one round, as in the programs
small, middle, large = (1000, 10), (100000, 5), (1000000, 3)
jobs = [
    (0, "build from all the keys at once, in no order", 1, [(1000, 2000), (100000, 20), (1000000, 2)]),
    (1, "insert one by one into an empty map", 1, [(100, 20000), (1000, 2000), (10000, 50), (100000, 1)]),
    (2, "lookup, found", 1, [small, middle, large]),
    (3, "lookup, not found", 1, [small, middle, large]),
    (4, "visit every entry", 1, [(1000, 50000), (100000, 500), (1000000, 20)]),
    (5, "erase one, insert one", 2, [(100, 20000), (1000, 2000), (10000, 50), (100000, 1)]),
    (6, "lookup, found, string keys of 10 to 16 bytes", 1, [(1000, 5), (100000, 3)]),
]
for job, name, ops_per_step, sizes in jobs:
    if only and job not in only:
        continue
    print(name)
    for n, reps in sizes:
        times = {label: [] for label, _, _ in programs}
        checks = set()
        for _ in range(7):
            for label, exe, table in programs:
                seconds, check = subprocess.run(
                    [exe, str(table), str(job), str(n), str(reps)],
                    capture_output=True, text=True, check=True).stdout.split()
                times[label].append(float(seconds))
                checks.add(check)
        assert len(checks) == 1, checks
        print(f"  n = {n}")
        for label, ts in times.items():
            ts.sort()
            per = (PROBES if job in (2, 3, 6) else n) * reps * ops_per_step
            print(f"    {label:18} best {ts[0] / per * 1e9:8.2f} ns, median {ts[3] / per * 1e9:8.2f}",
                  flush=True)
