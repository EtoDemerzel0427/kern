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

Kern 不保证内存安全，悬垂引用和 C++ 里一样是未定义行为；也不能编译现有的 C++ 代码。完整的清单和理由见 [docs/spec.md](docs/spec.md)。

## 能用吗

移植了三个 C++ 库，都和原版对照过：

| | 结果 |
|---|---|
| [LevelDB](ports/leveldb/) | 写出的数据库文件逐字节相同，它自己的 223 个测试通过 |
| [Box2D 2.4](ports/box2d/) | 模拟结果逐位相同 |
| [tinyxml2](ports/tinyxml2/) | 自带的 517 项检查全部通过 |

运行速度和 clang 编译的 C++ 版接近，数字在各自的 README 里。

从头编译 LevelDB 库，Kern 用的 CPU 时间是 0.41 秒（`-O0`）和 2.3 秒（`-O2`），clang 编译 C++ 版是 6.1 秒和 7.4 秒（Apple M2 Pro）。主要因为没有头文件：标准库只读一次，不用每个文件都读一遍。

## 试一试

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
| [`docs/spec.md`](docs/spec.md) | 语言规范，每条规则附理由 |
| [`docs/audit/`](docs/audit/) | 和 C++ 标准逐条对照的记录 |
| [`docs/development.md`](docs/development.md) | 编译、测试、源码结构 |

## 许可证

Apache License 2.0，附带 LLVM 例外，见 [LICENSE](LICENSE)。用 Kern 编译出来的程序不需要附带声明。移植的库沿用各自的许可证，它们和借用的算法列在 [THIRD_PARTY.md](THIRD_PARTY.md)。
