# Kern

[中文](README.zh-CN.md)

Kern is C++ without the historical baggage: no preprocessor, no headers, no implicit narrowing, no uninitialized variables, no exceptions. What is left reads like C++, because it is meant to: classes, templates, concepts, RAII, move semantics and a standard library with the names you know.

It compiles to native code with LLVM. The compiler and the standard library are in this repository.

> Kern is a personal project and is experimental. The language still changes. It is developed on Apple silicon Macs; Linux support is new. The specification and most of the documents are in Chinese; this file, the tutorial and the comments in the code are in English.

```cpp
import std;

std::io_result<size_t> count_lines(std::string_view path) {
    std::buffered_reader in{try std::file::open(path)};
    std::string line;
    size_t n = 0;
    while (try in.read_line(line)) {
        n += 1;
    }
    return n;
}

int32_t main() {
    std::io_result<size_t> n = count_lines("README.md");
    if (!n) {
        std::println(std::stderr, "error: {}", n.error());
        return 1;
    }
    std::println("{} lines", *n);
    return 0;
}
```

## What is different from C++

| C++ | Kern |
|---|---|
| `#include`, `#define`, headers | Modules only. A directory is a module and a namespace |
| `int x;` | Every variable is initialized |
| `int` + `unsigned`, silent narrowing | An error; only conversions that lose nothing are implicit |
| Signed overflow is undefined | It wraps around |
| `v[i]` out of range is undefined | It stops the program and says where: `main.kn:4:18: std::vector: index 5 is out of range, the size is 3` |
| Exceptions | `std::expected`; `try f()` returns the error to the caller |
| One-argument constructors convert silently | Only those marked `implicit` |
| `switch` falls through | Only with `[[fallthrough]]` |
| SFINAE, `typedef`, C arrays, C casts, plain `enum` | Concepts, `using`, `std::array`, `static_cast`, `enum class` |

`import std.simd;` gives vectors of numbers, `std::simd::vec<float, 4>`, for the loops that LLVM does not vectorize by itself.

Kern does not promise memory safety: a dangling reference is as undefined as in C++. It does not compile existing C++ code. The full list is in [docs/spec.md](docs/spec.md).

## Does it work?

Four C++ projects have been ported, and checked against the originals:

| | Result |
|---|---|
| [Ninja](ports/ninja/) | Builds the Kern compiler; 395 of its own tests pass |
| [LevelDB](ports/leveldb/) | Writes the same database files, byte for byte; 223 of its own tests pass |
| [Box2D 2.4](ports/box2d/) | The simulation gives the same bits |
| [tinyxml2](ports/tinyxml2/) | All 517 of its checks pass |

## Numbers

Measured on an Apple M2 Pro. Kern and clang use the same LLVM 23, both at `-O2` unless a row says otherwise. Smaller is better everywhere. The numbers are from the development of each part, not from one run on one day.

Kern always checks indexes and `std::assert`; there is no switch to turn that off. Only `std::debug_assert`, meant for checks in hot code, can be left out of a release, with `-fno-debug-assert`. C++ usually runs without checks, so it is measured both ways: *checked* is with libc++'s hardened mode and, for LevelDB, its assertions; *unchecked* is a plain release build.

**LevelDB**, microseconds for each operation

| | Kern | C++ checked | Kern `-fno-debug-assert` | C++ unchecked |
|---|---|---|---|---|
| Random read | 0.73 | 0.78 | 0.73 | 0.77 |
| Random seek | 0.92 | 0.96 | 0.93 | 0.93 |
| Sequential read, per entry | 0.056 | 0.059 | 0.047 | 0.050 |
| Backward read, per entry | 0.143 | 0.145 | 0.130 | 0.132 |
| Random write | 3.27 | 3.35 | 3.25 | 3.29 |

Writing waits for the disk and varies by 10% or more from run to run.

**Box2D and tinyxml2**

| | Kern | clang |
|---|---|---|
| Box2D, pyramid of 40 rows, 600 steps | 0.809 s | 0.807 s |
| Box2D, falling shapes | 1.103 s | 1.057 s |
| tinyxml2, parse 145 KB | 0.40 ms | 0.42 ms |

The libraries' own assertions are off on both sides. The C++ uses plain arrays and pointers, which the hardened mode does not check, so there is one column for it. All rows, and GCC, are in the README of each port.

**Ninja**, milliseconds

| | Kern | C++ checked | C++ unchecked |
|---|---|---|---|
| Nothing to do, 10,000 sources with 40 headers each | 76 | 76 | 75 |
| Load a manifest the size of Chrome's and list its targets | 181 | 229 | 230 |

**The standard library**, against libc++

| | Kern | libc++ checked | libc++ unchecked |
|---|---|---|---|
| `unordered_map`, find among 100,000 integers | 4.6 ns | 9.4 ns | 9.4 ns |
| `unordered_map`, insert 100,000, each | 13.6 ns | 46.8 ns | 47.0 ns |
| `flat_map`, find among 100,000 | 24 ns | 41 ns | 41 ns |
| `std::sort`, 1,000,000 random `int32_t` | 15 ms | 19 ms | 19 ms |
| `std::sort`, 1,000,000 structs by an `int32_t` field | 19 ms | 52 ms | 50 ms |
| `std::sort`, 100,000 strings | 12.0 ms | 12.0 ms | 11.7 ms |
| `std::stable_sort`, 1,000,000 random `int32_t` | 3.1 ms | 12.1 ms | 12.1 ms |
| `std::stable_sort`, 1,000,000 structs by an `int32_t` field | 3.9 ms | 47.7 ms | 48.1 ms |
| `vector`, random index | 0.46 ns | 0.46 ns | 0.45 ns |
| `deque`, random index | 0.54 ns | 0.54 ns | 0.49 ns |
| `println("{}", i)` to a file, each | 32 ns | 56 ns | 56 ns |
| Reading a file line by line, each line | 15 ns | 38 ns | 38 ns |

[bench/std/run.py](bench/std/run.py) measures this table. The hash table is a different one, with open addressing: inserting can move elements, so pointers to them do not stay valid. `stable_sort` sorts by the bytes of the key when the key is a number; libc++ does that only when the elements themselves are numbers.

**Compiling**

| | Kern | clang |
|---|---|---|
| Hello world with `println`, `-O0` | 0.08 s | 0.39 s |
| The LevelDB library from scratch, `-O0`, CPU time | 0.41 s | 6.1 s |
| The same at `-O2` | 2.3 s | 7.4 s |
| Rebuilding LevelDB after an edit to one source file, `-O0`, with linking | 0.28 s | 0.37 s |
| The same at `-O2` | 0.59 s | 0.46–0.58 s |

Most of the difference comes from having no headers: a module is read once, not once per file. The first row has the standard library in Kern's cache; without it, it takes 0.19 s. An edit is where Kern gains least: it compiles the whole module again, and all of LevelDB is one module, while clang compiles one file. At `-O2` that makes it slightly slower. clang's time depends on the file; the two numbers are for `env_posix.cc` and `version_set.cc`.

**Size of the program**, stripped, unused code removed

| | Kern | clang, libc++ shared | clang, libc++ static |
|---|---|---|---|
| Hello world with `println` | 101 KB | 121 KB | 679 KB |
| LevelDB with a test program | 456 KB | 239 KB | 691 KB |

A Kern program contains the parts of the standard library it uses. With a shared libc++ they are in the system's file and not counted, so the static column is the closer comparison.

## Install

With Homebrew, on an Apple silicon Mac with macOS 15 or newer, or on Linux:

```bash
brew install EtoDemerzel0427/kern/kern
```

Or unpack the [package](https://github.com/EtoDemerzel0427/kern/releases) for your system anywhere. On a Mac:

```bash
curl -fL https://github.com/EtoDemerzel0427/kern/releases/download/v0.1.0/kern-0.1.0-macos-arm64.tar.xz | tar -xJ
```

On Linux, `linux-arm64` or:

```bash
curl -fL https://github.com/EtoDemerzel0427/kern/releases/download/v0.1.0/kern-0.1.0-linux-x86_64.tar.xz | tar -xJ
```

`bin/kernc` in the new directory is the compiler. It contains LLVM, and needs the `cc` of your system to link: on a Mac `xcode-select --install` gets it, on Linux install gcc or clang. Linux needs glibc 2.30 or newer, such as in Ubuntu 20.04.

Write the program at the top of this page to `lines.kn`, next to some `README.md`, and:

```bash
kernc lines.kn -o lines && ./lines
```

Then look at [examples/logstat](examples/logstat/), a small program of two modules that reads a log and counts; the [tutorial](docs/tutorial.en.md) writes it step by step. What is missing so far is in the [notes of the release](docs/releases/0.1.0.md#what-is-missing-or-weak).

## Build it from source

You need LLVM 23, CMake 3.20 and Ninja. On a Mac:

```bash
brew install llvm cmake ninja
```

```bash
python3 -m venv .venv && .venv/bin/pip install lit
```

```bash
cmake -G Ninja -S . -B build
```

```bash
ninja -C build kernc
```

```bash
build/bin/kernc examples/words.kn -o words && ./words README.md
```

On Linux, get LLVM 23 from [apt.llvm.org](https://apt.llvm.org) and add `-DLLVM_DIR=/usr/lib/llvm-23/lib/cmake/llvm`; [.github/workflows/ci.yml](.github/workflows/ci.yml) has every step.

## How the compiler works

```mermaid
flowchart TB
    src[".kn files of a module"] --> lex["Lexer<br/>src/lex"]
    lex --> parse["Parser<br/>src/parse"]
    parse -->|AST| sema["Semantic analysis: names, types,<br/>overloads, templates, concepts<br/>src/sema"]
    sema -->|"typed tree (HIR)"| lower["Lowering: destructors, copies and<br/>conversions become explicit<br/>src/lower"]
    lower --> kir["KIR<br/>control-flow graph per function, verified<br/>src/kir"]
    kir --> interp["Interpreter"]
    interp -->|"values of constexpr code"| sema
    kir --> codegen["LLVM IR generation<br/>src/codegen"]
    codegen --> llvm["LLVM<br/>optimizer, ThinLTO, object files"]
    llvm --> exe["executable"]
    std["Standard library, written in Kern<br/>lib/std"] --> lex
    cache[("Build cache<br/>.kern/")] <-->|"modules that did not change"| llvm
```

- **The typed tree** says what the program means: every conversion, temporary and chosen overload is a node. Semantic analysis makes it; nothing after that looks at the syntax again.
- **KIR** is Kern's own intermediate representation. What the language does by itself, such as calling destructors, is an instruction in it. The code generator and the interpreter for `constexpr` both read it, so a function means the same at compile time and in the program.
- **The build cache** works by name, not by file: a module is compiled again only if its own source changed or a name it uses means something else now.

`kernc --dump-ast`, `--dump-typed-ast`, `--dump-kir` and `--emit-llvm` show each stage.

## Where things are

| | |
|---|---|
| [`src/`](src/) | The compiler, in C++20 |
| [`lib/std/`](lib/std/) | The standard library, in Kern |
| [`test/`](test/) | The tests, about 600 files, run with LLVM's `lit` |
| [`ports/`](ports/) | The ported libraries |
| [`docs/tutorial.en.md`](docs/tutorial.en.md) | A tutorial for people who know some C++; its program is [`examples/logstat/`](examples/logstat/) |
| [`docs/spec.md`](docs/spec.md) | The language and the reasons for its rules (Chinese) |
| [`docs/audit/`](docs/audit/) | The comparison with the C++ standard, clause by clause (Chinese) |
| [`docs/development.md`](docs/development.md) | Building, testing, the source tree (Chinese) |

## License

Apache License 2.0 with LLVM Exceptions, see [LICENSE](LICENSE). Programs you compile with Kern need no notice. The ported libraries keep their own licenses; they and the algorithms taken from others are listed in [THIRD_PARTY.md](THIRD_PARTY.md).
