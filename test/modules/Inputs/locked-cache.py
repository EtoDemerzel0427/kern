"""Runs a command while the file named first is locked, as another build
would lock it, and lets go once the command says that it waits."""

import fcntl
import subprocess
import sys

with open(sys.argv[1], "a") as lock:
    fcntl.lockf(lock, fcntl.LOCK_EX)
    run = subprocess.Popen(sys.argv[2:], stderr=subprocess.PIPE, text=True)
    print(run.stderr.readline(), end="")
    fcntl.lockf(lock, fcntl.LOCK_UN)
    print(run.stderr.read(), end="")
    print("done, exit code", run.wait())
