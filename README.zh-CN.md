# Kern

[English](README.md)

Kern 是去掉历史包袱的 C++：没有预处理器和头文件，没有隐式窄化，没有未初始化的变量，没有异常。剩下的部分读起来就是 C++：类、模板、concepts、RAII、移动语义，标准库也沿用熟悉的名字。

它用 LLVM 生成本机代码。编译器和标准库都在这个仓库里。

> Kern 是个人项目，还在试验阶段，语言仍会改动。平时在 Apple 芯片的 Mac 上开发，Linux 支持刚加上。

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

## 和 C++ 有什么不同

| C++ | Kern |
|---|---|
| `#include`、`#define`、头文件 | 只有模块，一个目录就是一个模块，也是一个命名空间 |
| `int x;` | 变量必须初始化 |
| `int` 和 `unsigned` 相加，悄悄窄化 | 报错；只有不丢信息的转换才能隐式进行 |
| 有符号溢出是未定义行为 | 回绕 |
| `v[i]` 越界是未定义行为 | 程序停止并指出位置：`main.kn:4:18: std::vector: index 5 is out of range, the size is 3` |
| 异常 | `std::expected`；`try f()` 出错时把错误返回给调用者 |
| 单参数构造函数会悄悄转换 | 标了 `implicit` 的才会 |
| `switch` 默认落到下一个分支 | 写了 `[[fallthrough]]` 才会 |
| SFINAE、`typedef`、C 数组、C 风格转换、普通 `enum` | concepts、`using`、`std::array`、`static_cast`、`enum class` |

LLVM 不能自动向量化的循环，可以 `import std.simd;`，用 `std::simd::vec<float, 4>` 这样的类型一次算几个数。

Kern 不保证内存安全，悬垂引用和 C++ 里一样是未定义行为；也不能编译现有的 C++ 代码。完整的清单和理由见 [docs/spec.md](docs/spec.md)。

## 能用吗

移植了四个 C++ 项目，都和原版对照过：

| | 结果 |
|---|---|
| [Ninja](ports/ninja/) | 能编译 Kern 的编译器，它自己的 395 个测试通过 |
| [LevelDB](ports/leveldb/) | 写出的数据库文件逐字节相同，它自己的 223 个测试通过 |
| [Box2D 2.4](ports/box2d/) | 模拟结果逐位相同 |
| [tinyxml2](ports/tinyxml2/) | 自带的 517 项检查全部通过 |

## 性能数字

在 Apple M2 Pro 上测的。Kern 和 clang 用同一个 LLVM 23，没有特别注明的都是 `-O2`。所有数字都是越小越好。它们是开发各部分时分别测的，不是同一天一次测完的。

Kern 总是检查下标和 `std::assert`，没有关掉的开关；只有给热点代码用的 `std::debug_assert`，发布时可以用 `-fno-debug-assert` 关掉。C++ 平时不检查，所以两种都测了：“有检查”是打开 libc++ 的加固模式，LevelDB 还打开它自己的断言；“无检查”是普通的发布版。

**LevelDB**，每次操作的微秒数

| | Kern | C++ 有检查 | Kern `-fno-debug-assert` | C++ 无检查 |
|---|---|---|---|---|
| 随机读 | 0.73 | 0.78 | 0.73 | 0.77 |
| 随机定位 | 0.92 | 0.96 | 0.93 | 0.93 |
| 顺序遍历，每条 | 0.056 | 0.059 | 0.047 | 0.050 |
| 倒序遍历，每条 | 0.143 | 0.145 | 0.130 | 0.132 |
| 随机写入 | 3.27 | 3.35 | 3.25 | 3.29 |

写入要等磁盘，各次之间能差 10% 以上。

**Box2D 和 tinyxml2**

| | Kern | clang |
|---|---|---|
| Box2D 40 层金字塔，600 步 | 0.809 s | 0.807 s |
| Box2D 各种形状落地 | 1.103 s | 1.057 s |
| tinyxml2 解析 145 KB | 0.40 ms | 0.42 ms |

库自带的断言两边都关着。C++ 版用的是裸数组和指针，加固模式不检查它们，所以只有一列。全部数据和 GCC 的在各个移植的 README 里。

**Ninja**，毫秒

| | Kern | C++ 有检查 | C++ 无检查 |
|---|---|---|---|
| 没有要做的事：1 万个源文件，每个有 40 个头文件 | 76 | 76 | 75 |
| 读入 Chrome 规模的构建文件，列出目标 | 181 | 229 | 230 |

**标准库**，和 libc++ 比

| | Kern | libc++ 有检查 | libc++ 无检查 |
|---|---|---|---|
| `unordered_map`，在 10 万个整数里查找 | 4.6 ns | 9.4 ns | 9.4 ns |
| `unordered_map`，插入 10 万个，每个 | 13.6 ns | 46.8 ns | 47.0 ns |
| `flat_map`，在 10 万个键里查找 | 24 ns | 41 ns | 41 ns |
| `std::sort`，100 万个随机 `int32_t` | 15 ms | 19 ms | 19 ms |
| `std::sort`，100 万个结构体，按一个 `int32_t` 字段 | 19 ms | 52 ms | 50 ms |
| `std::sort`，10 万个字符串 | 12.0 ms | 12.0 ms | 11.7 ms |
| `std::stable_sort`，100 万个随机 `int32_t` | 3.1 ms | 12.1 ms | 12.1 ms |
| `std::stable_sort`，100 万个结构体，按一个 `int32_t` 字段 | 3.9 ms | 47.7 ms | 48.1 ms |
| `vector` 随机下标 | 0.46 ns | 0.46 ns | 0.45 ns |
| `deque` 随机下标 | 0.54 ns | 0.54 ns | 0.49 ns |
| `println("{}", i)` 写到文件，每次 | 32 ns | 56 ns | 56 ns |
| 逐行读文件，每行 | 15 ns | 38 ns | 38 ns |

这张表用 [bench/std/run.py](bench/std/run.py) 测。哈希表是另一种表：开放寻址，插入时元素可能搬家，指向元素的指针会失效。`stable_sort` 在键是数字时按字节分组；libc++ 只在元素本身是数字时这样做。

**编译速度**

| | Kern | clang |
|---|---|---|
| 用 `println` 的 hello world，`-O0` | 0.08 s | 0.39 s |
| 从头编译 LevelDB 库，`-O0`，CPU 时间 | 0.41 s | 6.1 s |
| 同上，`-O2` | 2.3 s | 7.4 s |
| LevelDB 改一个源文件后重新编译，`-O0`，包括链接 | 0.28 s | 0.37 s |
| 同上，`-O2` | 0.59 s | 0.46–0.58 s |

差距主要来自没有头文件：一个模块只读一次，不用每个文件都读一遍。第一行里标准库已经在 Kern 的缓存里，没有缓存时是 0.19 s。改一个文件时 Kern 的优势最小：它要重编整个模块，而 LevelDB 整个是一个模块，clang 只编那一个文件，所以 `-O2` 时 Kern 还略慢。clang 的时间和改哪个文件有关，两个数分别是 `env_posix.cc` 和 `version_set.cc`。

**程序大小**，去掉符号和没用到的代码

| | Kern | clang，共享的 libc++ | clang，静态的 libc++ |
|---|---|---|---|
| 用 `println` 的 hello world | 101 KB | 121 KB | 679 KB |
| LevelDB 加一个测试程序 | 456 KB | 239 KB | 691 KB |

Kern 程序把用到的标准库都装在自己里面。用共享的 libc++ 时，这部分在系统的文件里，没有算进去，所以和静态那一列比更公平。

## 安装

可以用 Homebrew，支持 Apple 芯片、macOS 15 或更新的 Mac，以及 Linux：

```bash
brew install EtoDemerzel0427/kern/kern
```

也可以下载对应系统的[压缩包](https://github.com/EtoDemerzel0427/kern/releases)，解压到任何地方。Mac 上：

```bash
curl -fL https://github.com/EtoDemerzel0427/kern/releases/download/v0.1.0/kern-0.1.0-macos-arm64.tar.xz | tar -xJ
```

Linux 上，arm64 的是 `linux-arm64`，x86-64 的是：

```bash
curl -fL https://github.com/EtoDemerzel0427/kern/releases/download/v0.1.0/kern-0.1.0-linux-x86_64.tar.xz | tar -xJ
```

解压出来的目录里，`bin/kernc` 就是编译器。LLVM 已经在里面，链接时用系统的 `cc`：Mac 上用 `xcode-select --install` 安装，Linux 上装 gcc 或 clang。Linux 要 glibc 2.30 或更新，比如 Ubuntu 20.04。

把本页开头的程序存成 `lines.kn`，旁边放一个 `README.md`，然后：

```bash
kernc lines.kn -o lines && ./lines
```

接着看[入门教程](docs/tutorial.md)：从 hello world 开始，写完一个读访问记录、做统计的小程序。目前还缺什么，见[发布说明](docs/releases/0.1.0.zh-CN.md#缺什么弱在哪里)。

## 从源码编译

需要 LLVM 23、CMake 3.20 和 Ninja。Mac 上：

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

Linux 上从 [apt.llvm.org](https://apt.llvm.org) 安装 LLVM 23，配置时加上 `-DLLVM_DIR=/usr/lib/llvm-23/lib/cmake/llvm`，完整步骤见 [.github/workflows/ci.yml](.github/workflows/ci.yml)。

## 编译器怎么工作

```mermaid
flowchart TB
    src["模块的 .kn 文件"] --> lex["词法分析<br/>src/lex"]
    lex --> parse["语法分析<br/>src/parse"]
    parse -->|AST| sema["语义分析：名字、类型、<br/>重载、模板、concepts<br/>src/sema"]
    sema -->|"带类型的树 (HIR)"| lower["降级：析构、拷贝、<br/>转换都变成明确的指令<br/>src/lower"]
    lower --> kir["KIR<br/>每个函数一张控制流图，生成后会校验<br/>src/kir"]
    kir --> interp["解释器"]
    interp -->|"constexpr 代码的值"| sema
    kir --> codegen["生成 LLVM IR<br/>src/codegen"]
    codegen --> llvm["LLVM<br/>优化、ThinLTO、目标文件"]
    llvm --> exe["可执行文件"]
    std["标准库，用 Kern 写成<br/>lib/std"] --> lex
    cache[("构建缓存<br/>.kern/")] <-->|"没变的模块"| llvm
```

- **带类型的树**表示程序的意思：每次转换、每个临时对象、选中的每个重载都是一个节点。语义分析做出它，后面的步骤不再看语法。
- **KIR** 是 Kern 自己的中间表示。语言自动做的事，比如调用析构函数，在里面都是明确的指令。代码生成和 `constexpr` 的解释器读的是同一份 KIR，所以一个函数在编译时和运行时意思相同。
- **构建缓存**按名字而不是按文件：一个模块只有自己的源码变了，或者用到的某个名字变了，才重新编译。

`kernc --dump-ast`、`--dump-typed-ast`、`--dump-kir`、`--emit-llvm` 可以看到每一步的结果。

## 目录

| | |
|---|---|
| [`src/`](src/) | 编译器，用 C++20 写成 |
| [`lib/std/`](lib/std/) | 标准库，用 Kern 写成 |
| [`test/`](test/) | 测试，约 600 个文件，用 LLVM 的 `lit` 运行 |
| [`ports/`](ports/) | 移植的库 |
| [`docs/tutorial.md`](docs/tutorial.md) | 入门教程，写给会一点 C++ 的人 |
| [`docs/spec.md`](docs/spec.md) | 语言规范，每条规则附理由 |
| [`docs/audit/`](docs/audit/) | 和 C++ 标准逐条对照的记录 |
| [`docs/development.md`](docs/development.md) | 编译、测试、源码结构 |

## 许可证

Apache License 2.0，附带 LLVM 例外，见 [LICENSE](LICENSE)。用 Kern 编译出来的程序不需要附带声明。移植的库沿用各自的许可证，它们和借用的算法列在 [THIRD_PARTY.md](THIRD_PARTY.md)。
