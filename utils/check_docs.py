"""Runs what a document shows: check_docs.py KERNC DOC.md DIRECTORY [OTHER.md]

OTHER.md is a translation, which has to have the same code.

Every block of code in it says what it is, behind the language:

    ```cpp hello.kn         a file; it is written into DIRECTORY
    ```cpp part=a/b.kn      lines that a file of the repository has
    ```bash                 commands, run in DIRECTORY; "kernc" is KERNC
    ```text                 what the commands in front of it print
    ```... unchecked        nothing is done with it

"<!-- before: COMMAND -->" in a line of its own is run and not shown: for what
the reader has typed in. GitHub shows none of all that.
"""

import pathlib
import re
import subprocess
import sys


def blocks(text):
    pattern = r"^```(\S+)[ ]*(.*)\n((?:.*\n)*?)```$|^<!-- before: (.*) -->$"
    for m in re.finditer(pattern, text, re.M):
        line = text[: m.start()].count("\n") + 1
        yield (line, "bash", "", m[4] + "\n") if m[4] else (line, m[1], m[2], m[3])


def main():
    kernc, doc, directory, *others = map(pathlib.Path, sys.argv[1:])
    kernc, doc = kernc.resolve(), doc.resolve()
    root = pathlib.Path(__file__).resolve().parent.parent
    printed, failed = None, 0

    def wrong(line, message):
        nonlocal failed
        failed += 1
        print(f"{doc.name}:{line}: {message}")

    def checked(path):
        found = blocks(path.read_text(encoding="utf-8"))
        return [b[1:] for b in found if b[2] != "unchecked"]

    for other in others:
        if checked(other) != checked(doc):
            wrong(1, f"{other.name} does not have the same code")
    for line, language, what, body in blocks(doc.read_text(encoding="utf-8")):
        if what == "unchecked":
            continue
        if language == "cpp" and what.startswith("part="):
            path = root / what[5:]
            if body not in path.read_text(encoding="utf-8"):
                wrong(line, f"{what[5:]} does not have these lines")
        elif language == "cpp" and what:
            path = directory / what
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_text(body, encoding="utf-8")
        elif language == "bash":
            if printed:
                wrong(line, f"nothing says that this was printed before:\n{printed}")
            run = subprocess.run(
                ["bash", "-c", f'kernc() {{ "{kernc}" "$@"; }}\n{body}'],
                cwd=directory, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                encoding="utf-8", env={"PATH": "/usr/bin:/bin", "EXAMPLES": str(root / "examples")})
            # What the shell says of a program that stopped is its own.
            printed = re.sub(r"^bash: .*\n", "", run.stdout, flags=re.M)
        elif language == "text":
            if printed != body:
                wrong(line, f"printed was:\n{printed}")
            printed = None
        else:
            wrong(line, f"what is this block of {language}? See {sys.argv[0]}")
    if printed:
        wrong(line, f"nothing says that this was printed:\n{printed}")
    print("wrong:", failed)
    return failed != 0


sys.exit(main())
