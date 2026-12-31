"""Writes a C program that does not compile if a number in lib/std differs
from the system's header: those of os.kn by their names, the others from
the list here."""
import platform
import re
import sys

lib = sys.argv[1]
NAMES = {
    "read_only": "O_RDONLY", "write_only": "O_WRONLY", "read_write": "O_RDWR",
    "append": "O_APPEND", "create": "O_CREAT", "truncate": "O_TRUNC",
    "exclusive": "O_EXCL", "close_on_exec": "O_CLOEXEC",
}
mac = platform.system() == "Darwin"
print("#define _GNU_SOURCE\n#include <dirent.h>\n#include <errno.h>\n#include <fcntl.h>\n"
      "#include <stddef.h>\n#include <time.h>\n#include <unistd.h>")


def same(value, c):
    print(f'_Static_assert(({c}) == ({value}), "{c}");')


found = 0
for name, value in re.findall(
        r"static constexpr int32_t (\w+) = ([^;]+);", open(lib + "/os.kn").read()):
    choice = re.fullmatch(r"on_macos_ \? (\S+) : (\S+)", value)
    if choice:
        value = choice[1 if mac else 2]
    same(value, NAMES.get(name, name.upper()))
    found += 1
assert found == 18, found


def either(file, pattern, c):
    """A number chosen by 'macOS ? a : b' where pattern is in the file."""
    text = open(f"{lib}/{file}").read()
    m = re.search(pattern + r".*? \? (?:size_t\()?(-?\d+)\)? : (?:size_t\()?(-?\d+)", text)
    same(m[1 if mac else 2], c)


either("thread.kn", r"sysconf\(target", "_SC_NPROCESSORS_ONLN")
either("time.kn", r"steady_clock_ =", "CLOCK_UPTIME_RAW" if mac else "CLOCK_MONOTONIC")
either("fs/fs.kn", r"name_at =", "offsetof(struct dirent, d_name)")
either("fs/fs.kn", r"here =", "AT_FDCWD")
same(0, "CLOCK_REALTIME")
same(40, "offsetof(struct tm, tm_gmtoff)")
print('_Static_assert(sizeof(struct tm) <= 64, "tm");')
same(16, "sizeof(struct timespec)")
if mac:
    same(51, "F_FULLFSYNC")
print("int main(void) { return 0; }")
