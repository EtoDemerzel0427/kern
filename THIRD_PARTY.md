# Work of others in this repository

## Ported libraries

Altered versions, translated to Kern. Each keeps its own license.

| | Original | License |
|---|---|---|
| `ports/leveldb/` | [LevelDB](https://github.com/google/leveldb), The LevelDB Authors | BSD 3-Clause, `ports/leveldb/LICENSE.txt` |
| `ports/box2d/` | [Box2D](https://github.com/erincatto/box2d) 2.4.2, Erin Catto | MIT, `ports/box2d/LICENSE.txt` |
| `ports/tinyxml2/` | [TinyXML-2](https://github.com/leethomason/tinyxml2), Lee Thomason | zlib, `ports/tinyxml2/LICENSE.txt` |
| `ports/ninja/` | [Ninja](https://github.com/ninja-build/ninja) 1.12.1, Google Inc. and others | Apache License 2.0, `ports/ninja/LICENSE.txt` |

## Algorithms and data in the standard library

| | From |
|---|---|
| Shortest digits of floating-point numbers, `lib/std/charconv.kn` | Dragonbox by [Junekey Jeon](https://github.com/jk-jeon/dragonbox), Apache License 2.0 with LLVM Exceptions |
| Digits for a precision and their tables, `lib/std/charconv.kn` | Ryu printf by [Ulf Adams](https://github.com/ulfjack/ryu), Apache License 2.0; the tables have the same numbers as those of LLVM's libc++, Apache License 2.0 with LLVM Exceptions |
| Reading floating-point numbers, `lib/std/from_chars.kn` | The algorithm of Daniel Lemire, "Number Parsing at a Gigabyte per Second" |
| `std::sort`, `lib/std/algorithm.kn` | Pattern-defeating quicksort by [Orson Peters](https://github.com/orlp/pdqsort), zlib license |
| Partitioning and small sorts without branches, `lib/std/algorithm.kn` | Branchless Lomuto partitioning by Orson Peters; the arrangement of the small sort and its networks as in Rust's [`sort_unstable`](https://github.com/rust-lang/rust), Apache License 2.0 or MIT |
| Properties of characters, `lib/std/unicode_data.kn` | Generated from the Unicode Character Database 17.0.0, © Unicode, Inc., [Unicode License v3](https://www.unicode.org/license.txt) |

## In the packages

`kernc` in a package for download contains [LLVM](https://llvm.org), Apache License 2.0 with LLVM Exceptions; its license is next to this file, `LICENSE-LLVM.txt`. On Linux it also contains GCC's C++ library, GPL 3 with the GCC Runtime Library Exception.
