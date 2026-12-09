#!/usr/bin/env python3
"""What the bounds checks of std::vector cost (spec §4.5).

Builds the same three loops in Kern (checked and unchecked) and in C++
(libc++ as it is, and in its hardened mode, which checks operator[]),
and prints the best and the median of 15 runs of each, interleaved.

    python3 bench/bounds-checks/run.py build/bin/kernc /opt/homebrew/opt/llvm/bin/clang++
"""
import os, subprocess, sys, tempfile

here = os.path.dirname(os.path.abspath(__file__))
kernc, cxx = sys.argv[1], sys.argv[2]
out = tempfile.mkdtemp()
kn, cpp, hard = (os.path.join(out, n) for n in ("kn", "cpp", "cpp-hardened"))
subprocess.check_call([kernc, os.path.join(here, "kn"), "-O2", "--no-cache", "-o", kn])
sources = [os.path.join(here, "cpp", f) for f in ("main.cpp", "kernels.cpp")]
flags = ["-O2", "-std=c++20", "-fwrapv"]
subprocess.check_call([cxx, *flags, *sources, "-o", cpp])
subprocess.check_call([cxx, *flags, "-D_LIBCPP_HARDENING_MODE=_LIBCPP_HARDENING_MODE_FAST",
                       *sources, "-o", hard])

# name, size, repetitions, then (label, program, which loop)
groups = [
    ("sum", 100000, 20000, [("Kern v[i]", kn, 0), ("Kern unchecked", kn, 1),
                            ("Kern range-for", kn, 2), ("C++", cpp, 0), ("C++ hardened", hard, 0)]),
    ("axpy", 100000, 20000, [("Kern a[i], b[i]", kn, 3), ("Kern unchecked", kn, 4),
                             ("C++", cpp, 3), ("C++ hardened", hard, 3)]),
    ("gather, 100 thousand", 100000, 5000, [("Kern v[idx[i]]", kn, 5), ("Kern unchecked", kn, 6),
                                            ("C++", cpp, 5), ("C++ hardened", hard, 5)]),
    ("gather, 20 million", 20000000, 10, [("Kern v[idx[i]]", kn, 5), ("Kern unchecked", kn, 6),
                                          ("C++", cpp, 5), ("C++ hardened", hard, 5)]),
]
for name, n, reps, programs in groups:
    times = {label: [] for label, _, _ in programs}
    for _ in range(15):
        for label, exe, which in programs:
            fields = subprocess.run([exe, str(n), str(reps), str(which)],
                                    capture_output=True, text=True, check=True).stdout.split()
            times[label].append(float(fields[1]))
    print(name)
    for label, ts in times.items():
        ts.sort()
        print(f"  {label:18} best {ts[0] / (n * reps) * 1e9:6.3f} ns per element, "
              f"median {ts[7] / (n * reps) * 1e9:6.3f}")
