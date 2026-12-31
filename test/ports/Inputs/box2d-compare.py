"""Compares what the port of Box2D wrote with what the C++ library writes on
macOS: all of it there, on other systems only what does not go through the
sines and arctangents of the C library."""
import platform
import re
import sys

port, out = sys.argv[1:]
uses_libm = re.compile(r"(shapes|joints|distances|rope|draw)\b")
same = True
for want, got in (("expected.txt", "output.txt"), ("expected_dump.inl", "box2d_dump.inl")):
    a, b = (open(p, encoding="utf-8").read().splitlines()
            for p in (f"{port}/{want}", f"{out}/{got}"))
    if len(a) != len(b):
        sys.exit(f"{got}: {len(b)} lines instead of {len(a)}")
    for no, (x, y) in enumerate(zip(a, b), 1):
        if x != y and (platform.system() == "Darwin" or not uses_libm.match(x)):
            print(f"{got}:{no}: {y}\n  instead of: {x}")
            same = False
sys.exit(not same)
