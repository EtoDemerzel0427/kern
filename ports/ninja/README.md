# Ninja 的 Kern 版

[Ninja](https://github.com/ninja-build/ninja) 1.12.1 改写成 Kern，是第四个移植到 Kern 的真实 C++ 程序，也是第一个命令行工具：要启动子进程、读管道、处理信号。它能编译 Kern 自己的编译器。这是改过的版本，不是原软件；许可证是 Apache 2.0，见 `LICENSE.txt`。

| 文件 | 原来的文件 |
|---|---|
| `ninja/*.kn` | `src` 里同名的头文件和 `.cc`，合成一个，文件开头写着是哪几个 |
| `ninja/lexer.kn`、`ninja/depfile_parser.kn` | `lexer.in.cc`、`depfile_parser.in.cc`，见下面 |
| `ninja/misc.kn` | `exit_status.h`、`load_status.h`、`timestamp.h` |
| `ninja/getopt.kn` | `getopt.c` |
| `ninja/posix.kn` | 新写的：用到的系统调用、结构体和常量，按 macOS 和 Linux 的头文件 |
| `main.kn` | `ninja.cc` 里的 `main`，其余在 `ninja/ninja.kn` |
| `ninja_test.kn`、`tests/*.kn` | 同名的 `*_test.cc`；`testing.kn` 代替 `test.h`、`test.cc` 和 googletest |
| `scenario.sh` | 新写的：反复修改、编译一个小工程，用来对照 |
| `expected.txt` | `scenario.sh` 用 C++ 版得到的输出 |

没有移植的：Windows 的部分，以及 `-t browse`（它要启动一个 Python 网页服务，用了会提示不支持）。解析 `cl.exe` 输出的 `deps = msvc` 在别的系统上也能用，所以保留了。

编译和使用：

```bash
kernc -O2 ports/ninja/main.kn -o ninja
```

```bash
kernc ports/ninja/ninja_test.kn -o ninja-test && ./ninja-test
```

`ninja-test Plan Lexer` 只跑名字里有这些字的测试。

## 改了什么

大部分用脚本按固定的规则改，剩下的照着编译错误改。类、函数和成员的名字，算法，日志的格式都照原样，注释也留着。规则和前几个移植一样（一个声明一个名字、成员有初值、下标用 `size_t`、`enum class`，`new` 和 `delete` 改成 `New<T>(…)` 和 `Delete(p)`……），另外有：

- **两个词法分析器是手写的。** 原来由 re2c 从规则生成，生成的代码里全是 `goto`，Kern 没有。现在照着规则写成普通的循环和 `switch`。
- **命令行选项**用移植过来的 `getopt.kn` 解析。选项写错时提示的第一行和系统的 `getopt` 措辞不同。
- **`Fatal`、`Warning`、`Error`、`Info` 和 `EXPLAIN`** 原来是 printf 格式，现在是模板，格式串是 `std::format` 的写法，编译时检查。`Status` 的同名虚函数收到的是拼好的一行。
- `std::set`、`std::map` 改成 `std::flat_set`、`std::flat_map`，键是指针的改成 `std::unordered_set`、`std::unordered_map`。`-d stats` 不再显示散列表有几个桶：Kern 的散列表没有桶。
- 等待子进程：Linux 用 `ppoll`，macOS 用 `pselect`，和原来一样，写在同一个函数里，用 `if constexpr` 选。
- 标准输出：C 的 `stdout` 连着终端时按行输出，Kern 的不是，所以在打印进度、写标准错误之前要自己 `flush`。

## 和 C++ 版对照

- Ninja 自己的单元测试 395 个全部通过。没有移植的 20 个：19 个是 Windows 的，1 个测的是只有 Windows 才有的文件状态缓存。同时开 1025 个子进程的那个只在 Linux 上真的运行，和原来一样，因为 macOS 的 `pselect` 做不到。
- **编译 Kern 的编译器**：从头编译完成，再运行一次显示没有要做的事；换 C++ 版接着运行也这样显示。两个版本的 `.ninja_log`、`.ninja_deps` 可以互相读。
- 随机生成 710 个小工程，每个随机修改源文件、删除产物、改构建文件，两个版本各跑 7 次左右。退出码、输出、每个产物的内容和日志都相同；只有同时跑几条命令时，进度里的总数会因为谁先跑完而不同。其中 150 个用 `-fpoison-ended-objects` 编译。
- 两个词法分析器各用 10 万段随机文本和原来的对照，结果和报错都相同。
- 在终端里的显示（改写同一行、太长时省略中间、`NINJA_STATUS` 的格式）逐字节相同。
- Ninja 的 `output_test.py` 在 macOS 上有 5 项不过，C++ 版不过的是同样的 5 项，原因是 `script` 命令多输出了 `^D`。

有两处结果可能和 C++ 版不同，原来就没有规定：目标名写错，而有几个名字一样接近时，提示的是哪一个；`.ninja_log` 整理之后各行的顺序。它们取决于散列表的遍历顺序。

速度（Apple M2 Pro，都是 `-O2`，四个版本交替跑 7 次取最快，毫秒）。C++ 用 clang 23 编译；“检查”是打开断言和 libc++ 的加固模式，“不检查”是 `NDEBUG`。Kern 总是检查：

| 操作 | Kern | C++，检查 | C++，不检查 |
|---|---|---|---|
| 没有要做的事：1 万个源文件，每个有 40 个头文件 | 76 | 76 | 75 |
| 同一个工程，`-t deps` | 65 | 272 | 269 |
| 大工程，`-t targets all` | 181 | 229 | 230 |
| 大工程，`-t query all` | 172 | 182 | 183 |
| 大工程，`-t commands` | 333 | 339 | 340 |
| 大工程，`-t graph` | 236 | 510 | 508 |
| 大工程，`-t compdb` | 681 | 894 | 893 |

大工程是 Ninja 的 `write_fake_manifests.py` 生成的，规模接近 Chrome，构建文件 27 MB。平时最常见的是第一行，时间几乎都花在问系统文件有没有变，两边一样。`-t deps`、`-t graph` 差得多，是因为要打印很多行，Kern 的 `std::println` 比 `printf` 快。内存占用差不多（第一行都是 51 MB 左右）。

程序大小（去掉符号）：Kern 472 KB；C++ 297 KB，不含共享的 libc++。

## 移植时发现的

编译器没有算错的地方，标准库也没有为它加东西。

写起来不方便的地方：

1. **系统接口要自己声明。** 标准库没有启动子进程的接口，`posix_spawn`、管道、信号、`ppoll` 都在 `posix.kn` 里，结构体和常量要按每个系统的头文件抄。
2. **整数转换多**，和 LevelDB 一样：库里写出来的转换约 190 处，大部分是下标和长度。
3. **`flat_map` 和 `unordered_map` 插入时会挪动元素**，手里的引用就失效了。C++ 的 `std::map` 不会，所以每一处拿着引用又插入的地方都要看一遍。
