# 模块、增量编译、链接：审计 Kern 自己的规则

2026-12-29。这些规则标准里没有，对照的是 `docs/spec.md` §2.4、§2.6、§2.7 自己写下的话。模块的语言规则（`import`、`export`、看得见什么）在 `docs/audit/module.md`。

## 怎么审的

1. **把能改变编译结果的输入逐个列出来**，每一个都要说出它进了哪个哈希（下面的表）。
2. **随机改动**。增量编译只有一条总规则：结果和从头编译一样。`utils/incremental.py` 直接检查它：取一个多模块的程序，改一处（改类型、改数字、去掉 `const`、删一行、交换两行、在开头加一行……），用缓存编一次，从头编一次，目标文件要逐字节相同，报错也要相同。

```bash
python3 utils/incremental.py -j8 --edits 45 test/modules/Inputs
python3 utils/incremental.py -j8 --edits 1000 test/modules/Inputs/dense
```

`test/modules/Inputs/dense` 是为它写的程序，把一个模块能从别的模块拿的东西尽量都用上。

## 输入和哈希

| 输入 | 在哪里 | 测试 |
|---|---|---|
| 模块自己的源码，有哪些文件 | stamp 的 `source` | `incremental.kn` |
| 源文件的路径（`file_name()`） | `source`；别的模块的位置在 `at:名字` | `places.kn` |
| 别的模块的名字代表什么 | `use 哈希 模块 名字` | `incremental.kn`、`dense.kn` |
| 别的模块的 `constexpr` 函数的代码 | `run:名字` | `constexpr-run.kn` |
| 别的模块的声明写在第几行 | `at:名字` | `places.kn` |
| 函数有没有定义 | 名字的哈希 | `cache.kn` |
| 模板的实例查过的名字，包括静态常量的值 | 实例的记录，算进用它的模块 | `dense.kn` |
| 值里带着地址的变量，它的初始值 | 变量的名字算进带着它的常量、模板实参 | `dense.kn` |
| 导入的模块转发了什么 | `import:` | `reexport.kn` |
| `extern "C"` 函数怎么传参、有没有定义 | stamp 的 `extern`，每次构建都比 | `extern-c.kn`、`cache.kn` |
| 编译器 | stamp 的 `compiler`：版本、文件大小、修改时间 | |
| `-O`、`-fno-lto`、`-fno-strict-aliasing` | 缓存的子目录 | |
| `-fconstexpr-steps`、`-fconstexpr-depth` | `compiler` 那一行 | `cache.kn` |
| 别的模块里被内联的函数体 | ThinLTO 自己的缓存键 | `thinlto.kn` |
| 只改报错怎么显示的选项、`-j`、`-v` | 不影响目标文件 | |
| 系统的 `cc`、C 库 | 不进哈希：每次都重新链接 | |

## 审计中改的

- **类模板的静态常量和变量模板用到的名字，没有算进用它们的模块，会编译出错误的程序。** `template <typename T> struct Box { static constexpr int32_t n = base(); };`，改了 `base` 的函数体，用 `Box<int32_t>::n` 的模块不重编，还是旧值。最严重的一个，写 `places.kn` 时发现的。
- **拿到变量地址的模块，不知道它的初始值变了，会编译出错误的程序。** `export using Behind = Of<&behind>;`，或者从 `constexpr` 函数返回的 `static` 局部变量的地址，做成了导出的常量：用它们的模块把整个变量连初始值放进自己的目标文件，但哈希里只有变量的名字。改了初始值，程序可能还打印旧的（该是 15，打印 5）。提交前最后一轮随机改动找到的，3280 处里 1 处；写进 `dense/lib/addresses.kn`。
- **别的模块的模板里的位置会过时**：在模板上面加一行，调用方崩溃时报的还是旧行号。
- **换一个路径编译同一个目录，程序打印的还是原来的路径。**
- **两个构建同时用一个缓存没有锁**（读代码看出来的，没有实际撞上过）。
- 改 `-fconstexpr-steps` 以后，约束成不成立可能变，但不重编。
- 目录叫 `_root` 的模块和根模块用同一个缓存文件，构建失败。
- `import Geom;` 和 `import geom;` 在 macOS 上找到同一个目录，构建失败。
- 只删掉函数的定义时，用缓存编译要到链接才失败，给的是符号名。纯虚函数写在类外的定义也算（`Shape::area()` 点名调用的就是它）。
- 两个模块冲突的 `extern "C"` 声明，用缓存时指的地方和从头编译不同；都没重编时没有地方可指。
- 两个模块都定义同一个 `extern "C"` 函数，以前由链接器报。
- `kernc main.kn -o main.kn` 会把源文件覆盖掉。
- `kernc a.txt` 当成 Kern 源码来编译。
- spec 里几处写的是早先的做法：哈希截取源码、导出模板的模块整个算进接口、标准库只有两个组件。

## 还弱的地方

- 警告只在模块重编时出现（§6），第二次构建就看不到了。
- 声明了但谁也没定义的 `extern "C"` 函数，报错来自链接器，给的是符号名，没有源码的位置。
- 不检查缓存里的目标文件有没有被别的程序改坏；删掉 `.kern` 就好。
- 删掉的模块留在缓存里的文件不清理。
- 换路径编译全部重编。
