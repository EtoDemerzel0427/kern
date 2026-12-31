# Kern

[中文](README.zh-CN.md)

Kern is C++ without the historical baggage: no preprocessor, no headers, no implicit narrowing, no uninitialized variables, no exceptions. What is left reads like C++, because it is meant to: classes, templates, concepts, RAII, move semantics and a standard library with the names you know.

It compiles to native code with LLVM. The compiler and the standard library are in this repository.

> Kern is a personal project and is experimental. The language still changes. It is developed on Apple silicon Macs; Linux support is new. The specification and most of the documents are in Chinese; this file and the comments in the code are in English.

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

Kern does not promise memory safety: a dangling reference is as undefined as in C++. It does not compile existing C++ code. The full list is in [docs/spec.md](docs/spec.md).

## Does it work?

Three C++ libraries have been ported, and checked against the originals:

| | Result |
|---|---|
| [LevelDB](ports/leveldb/) | Writes the same database files, byte for byte; 223 of its own tests pass |
| [Box2D 2.4](ports/box2d/) | The simulation gives the same bits |
| [tinyxml2](ports/tinyxml2/) | All 517 of its checks pass |

## Numbers

Measured on an Apple M2 Pro. Kern and clang use the same LLVM 23, both at `-O2` unless a row says otherwise. Smaller is better everywhere. The numbers are from the development of each part, not from one run on one day.

**The ported libraries.** Kern's bounds checks and assertions are on.

| | Kern | clang |
|---|---|---|
| LevelDB, random read | 0.73 µs | 0.77 µs |
| LevelDB, random seek | 0.92 µs | 0.95 µs |
| LevelDB, sequential read, per entry | 0.056 µs | 0.049 µs |
| Box2D, pyramid of 40 rows, 600 steps | 0.809 s | 0.807 s |
| Box2D, falling shapes | 1.103 s | 1.057 s |
| tinyxml2, parse 145 KB | 0.40 ms | 0.42 ms |

LevelDB in C++ is built with `NDEBUG`, so without its assertions; with them its sequential read takes 0.059 µs. All rows, and GCC for the last two libraries, are in the README of each port.

**The standard library**

| | Kern | libc++ |
|---|---|---|
| `unordered_map`/`unordered_set`: find among 100,000 integers | 2.3 ns | 8.8 ns |
| The same, insert | 15.3 ns | 38.9 ns |
| `flat_map`: find among 100,000 | 23 ns | 40 ns |
| `std::sort`, 1,000,000 random integers | 31 ms | 60 ms |
| `println("{}", i)` to a file, 10,000,000 times | 0.35 s | 0.60 s |
| Reading a file of 3,000,000 lines, one by one | 0.07 s | 0.13 s |
| `deque`, random index (Kern checks it, libc++ does not) | 1.2 ns | 1.0 ns |
| `std::stable_sort`, 1,000,000 integers | 12 ms | 4.4 ms |

The hash table is faster mostly because it is a different one: open addressing, so inserting can move elements and pointers to them do not stay valid. The last two rows are where Kern is slower. [docs/spec.md](docs/spec.md) §4.5 has the full tables, with libstdc++.

**Compiling**

| | Kern | clang |
|---|---|---|
| Hello world with `println`, `-O0` | 0.08 s | 0.39 s |
| The LevelDB library from scratch, `-O0`, CPU time | 0.41 s | 6.1 s |
| The same at `-O2` | 2.3 s | 7.4 s |
| The same after an edit to one file, `-O0` / `-O2` | 0.25 / 0.58 s | |

Most of the difference comes from having no headers: a module is read once, not once per file. The first row has the standard library in Kern's cache; without it, it takes 0.19 s.

**Size of the program**, stripped, unused code removed

| | Kern | clang, libc++ shared | clang, libc++ static |
|---|---|---|---|
| Hello world with `println` | 101 KB | 121 KB | 679 KB |
| LevelDB with a test program | 456 KB | 239 KB | 691 KB |

A Kern program contains the parts of the standard library it uses. With a shared libc++ they are in the system's file and not counted, so the static column is the closer comparison.

## Try it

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
| [`docs/spec.md`](docs/spec.md) | The language and the reasons for its rules (Chinese) |
| [`docs/audit/`](docs/audit/) | The comparison with the C++ standard, clause by clause (Chinese) |
| [`docs/development.md`](docs/development.md) | Building, testing, the source tree (Chinese) |

## License

Apache License 2.0 with LLVM Exceptions, see [LICENSE](LICENSE). Programs you compile with Kern need no notice. The ported libraries keep their own licenses; they and the algorithms taken from others are listed in [THIRD_PARTY.md](THIRD_PARTY.md).
