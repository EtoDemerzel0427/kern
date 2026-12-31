# tinyxml2 的 Kern 版

[tinyxml2](https://github.com/leethomason/tinyxml2) 11.0.0（提交 `9148bdf`）改写成 Kern，是第一个移植到 Kern 的真实 C++ 库。这是改过的版本，不是原软件；许可证是 zlib，见 `LICENSE.txt`，声明也留在源文件开头。

| 文件 | 原来的文件 |
|---|---|
| `tinyxml2/tinyxml2.kn` | `tinyxml2.h` |
| `tinyxml2/tinyxml2_impl.kn` | `tinyxml2.cpp` |
| `main.kn` | `xmltest.cpp`，库自带的测试 |
| `resources/` | 测试用的文件，没有改 |
| `expected.txt` | C++ 版测试程序的输出，去掉报告时间的那一行 |

类、函数和成员的名字，算法和内存布局都照原样，注释也留着。

## 运行测试

测试要在 `resources/` 旁边运行，并且往 `resources/out/` 里写文件。`test/ports/tinyxml2.kn` 在临时目录里做这件事，再把输出和 `expected.txt` 逐字比较。

## 改了什么

多数是照着编译错误改的写法，意思不变：

- 指针和 `nullptr` 比较，字符和 `'\0'` 比较，不再直接当条件；`0` 不再当空指针。
- 整数之间的转换写出来；整数没有 `U`、`L` 后缀。
- 固定长度的数组是 `std::array`；`new`、`delete` 是 `std::allocate`、`std::construct_at`、`std::destroy_at`、`std::deallocate`。`deallocate` 要给出长度，所以 `XMLDocument` 多了一个成员 `_charBufferSize`。
- 用 `|` 组合的标志（`StrPair::Mode`）是整数常量，其余的 `enum` 是 `enum class`。
- `DynArray` 的 `_pool` 放在 `_mem` 前面：`_mem` 的初值来自 `_pool`，Kern 要求先声明的先有值。
- 去掉别的平台的分支。`TINYXML2_DEBUG` 是一个常量，`TIXMLASSERT` 是一个函数。

用起来和原来不一样的地方：

- 错误码写 `XMLError::XML_SUCCESS`，空白模式写 `Whitespace::COLLAPSE_WHITESPACE`。
- `XMLUtil::ToStr` 的缓冲区长度是 `size_t`，原来是 `int`。
- `XMLPrinter::Print` 接收写好的字符串，原来是格式串加 `...`。Kern 不能定义 `...` 函数。派生类里调用它的地方要先把字符串写好。
- `XMLDocument::Print()` 不给参数时先写进内存，再一次输出；原来边走边写到 `stdout`。

## 和 C++ 版对照

C++ 版用 clang 23 编译。

- 自带的测试 517 项全部通过，输出和写出的 9 个文件与 C++ 版逐字节相同。打开 `TINYXML2_DEBUG`、`-fpoison-ended-objects` 下也一样，`leaks` 没有查到泄漏。
- 另外把小的测试文件随机改出 1500 份，每份用三种空白模式各读一遍再写出，结果和错误信息都与 C++ 版相同。其中大约六成是读不进去的坏文件。
- 速度（`-O2`，毫秒，各取几次里的中间值）：

  | | Kern | clang 23 | GCC 16 |
  |---|---|---|---|
  | 解析 `dream.xml`（145 KB） | 0.40 | 0.42 | 0.42 |
  | 写出 | 0.41 | 0.42 | 0.42 |
  | 复制整个文档 | 0.34 | 0.35 | 0.35 |
  | 解析一个有 2 万个元素、4 万个数字属性的文件 | 5.3 | 5.5 | 5.2 |
  | 写出 | 4.2 | 4.4 | 4.4 |
  | 读出那 4 万个数字 | 2.6 | 2.7 | 2.7 |

  解析 `dream.xml` 快的几个百分点，很可能来自下面第 4 条说的那三个函数：它们只管 ASCII，macOS 的版本要查当前语言环境的表。

## 移植时发现 Kern 缺的东西

移植过程没有遇到编译器的错误，缺的是下面这些：

1. **相邻的字符串不拼接，也没有多行字符串**（后来加上了：`"""`）。`main.kn` 里 33 处分行写的 XML 当时只能并成一行，现在长的和有换行的 20 处写成了文本块；原来每行后面的注释还是没有。
2. **标准库没有文件。** 只能自己声明 C 的 `FILE` 和 `fopen`。每个库各自声明一个 `FILE`，它们是不同的类型，两个库之间传不过去。
3. **不能声明 C 的变量**，所以拿不到 `stdout`。
4. **标准库没有 `isspace`、`isalpha`、`isdigit`。** C 的头文件里它们是内联的，在 Kern 里声明成 `extern "C"` 就是真的函数调用，解析慢了 17%。现在库里自己写了三个。
5. **没有调试信息**（后来加上了：`-g`）。测试程序第一次运行时崩溃（测试里的一个数组元素类型写错了），调试器只能给出函数名，要靠最后一行输出去找位置。
