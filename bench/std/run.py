#!/usr/bin/env python3
"""The standard library against libc++: the README's numbers.

libc++ is built twice, as it is and in its hardened mode, which checks
what Kern always checks: indexes, empty containers and the like.

    python3 bench/std/run.py build/bin/kernc /opt/homebrew/opt/llvm/bin/clang++
"""
import os, subprocess, sys, tempfile

here = os.path.dirname(os.path.abspath(__file__))
kernc, cxx = sys.argv[1], sys.argv[2]
rounds = 9
with tempfile.TemporaryDirectory() as out:
    kn, hard, plain, lines = (os.path.join(out, n) for n in ("kn", "hard", "plain", "lines"))
    source = os.path.join(here, "cpp", "main.cpp")
    flags = ["-O2", "-std=c++23", source]
    subprocess.check_call([kernc, "-O2", "--no-cache", os.path.join(here, "kn"), "-o", kn])
    subprocess.check_call([cxx, *flags, "-o", plain])
    subprocess.check_call([cxx, *flags, "-o", hard,
                           "-D_LIBCPP_HARDENING_MODE=_LIBCPP_HARDENING_MODE_FAST"])
    with open(lines, "w") as f:
        for i in range(3000000):
            f.write(f"line number {i} with a few words on it\n")

    # name, what one number is of, its unit and that unit in nanoseconds
    jobs = [("hash-find", "ns", 1), ("hash-insert", "ns", 1), ("flat-find", "ns", 1),
            ("sort", "ms", 1e6), ("sort-field", "ms", 1e6),
            ("stable-sort", "ms", 1e6), ("stable-sort-field", "ms", 1e6), ("sort-strings", "ms", 1e6), ("vector-index", "ns", 1), ("deque-index", "ns", 1),
            ("println", "ns", 1), ("read-lines", "ns", 1)]
    print(f"{'':18} {'Kern':>9} {'hardened':>9} {'libc++':>9}   (the fastest of {rounds})")
    for job, unit, scale in jobs:
        best, answers = {}, set()
        for _ in range(rounds):
            for exe in (kn, hard, plain):
                with open(os.path.join(out, "output"), "w") as sink:
                    r = subprocess.run([exe, job, lines], stdout=sink, stderr=subprocess.PIPE,
                                       text=True, check=True).stderr.split()
                best[exe] = min(best.get(exe, 1e18), float(r[0]) / scale)
                answers.add(r[1])
        assert len(answers) == 1, (job, answers)
        print(f"{job:18} {best[kn]:9.2f} {best[hard]:9.2f} {best[plain]:9.2f}   {unit}", flush=True)
