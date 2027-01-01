# 开发 Kern

怎么编译和测试编译器、每个目录是什么。语言本身见 [spec.md](spec.md)，做过什么见 [history.md](history.md)。

## 构建与测试

```bash
cmake -G Ninja -S . -B build
```

默认编出优化过的 `kernc`。改编译器时要用 Debug：它带内部检查（断言和 KIR 的校验），测试也应该用带检查的跑。

```bash
cmake -G Ninja -S . -B build -DCMAKE_BUILD_TYPE=Debug
```

想要又快又带检查的，用 `-DKERN_ASSERTIONS=ON`，CI 就是这样编的。

```bash
ninja -C build check-kern
```

改了编译器以后，再用这两种方式各跑一遍，也应该全部通过：`-O2`，以及 `-fpoison-ended-objects`（对象结束后把存储填成 0xAA，用来发现结束后还在读的错误）。

```bash
.venv/bin/lit --param kernc_flags=-O2 build/test
```

```bash
.venv/bin/lit --param kernc_flags=-fpoison-ended-objects build/test
```

[教程](tutorial.md)和英文版 [tutorial.en.md](tutorial.en.md) 里的代码要一样，代码和输出由 `utils/check_docs.py` 运行核对，是测试 `test/driver/tutorial.kn`；代码块怎么标记写在脚本开头。

核对 LLVM IR 或者缓存文件的命令在测试里写 `%plain_kernc`，它不带这些选项；其余写 `%kernc`。

LLVM 不在 Homebrew 默认路径时，配置时加上 `-DLLVM_DIR=<prefix>/lib/cmake/llvm`。

## 安装包

给别人下载的包由 [.github/workflows/package.yml](../.github/workflows/package.yml) 做，推到名字以 `package-check` 开头的分支、打 `v*` 标签或手动启动时运行。每个系统一个 `.tar.xz`，里面是 `bin/kernc`、`lib/kern` 和许可证，解压到哪里都能用。平时它只把包留在那次运行里；打标签时还会建一个发布草稿，见下面。

- **下载的人不需要 LLVM。** 用到的部分已经静态链接在 `kernc` 里；链接程序仍然要系统的 `cc`（macOS 是 Xcode 命令行工具，Linux 是 gcc 或 clang）。
- 包里的 LLVM 是 CI 用 `utils/build_llvm.sh` 从源码编的，每个版本编一次，之后用缓存。Homebrew 的静态库要求 macOS 26，还依赖 z3 和 zstd，编出来的 `kernc` 别的机器跑不了。它编两遍：第一遍记录编译 Kern 程序时哪些代码常走，第二遍照着优化。只编一遍的话，`kernc -O2` 比用 Homebrew 的 LLVM 慢一倍。平时开发用包管理器的 LLVM 就行。
- `utils/package.sh` 编译并打包，发现依赖了系统不一定有的库就报错。`utils/try_package.sh` 在一台只有 C 编译器的机器上解压、编译并运行几个程序。CI 在几个没有 LLVM 的系统上各跑一遍。
- Linux 上要 glibc 2.30 或更新（2019 年），比如 Ubuntu 20.04、Debian 11、RHEL 9：标准库的 `condition_variable` 用的 `pthread_cond_clockwait` 是那时才有的。`kernc` 本身在 glibc 2.28 的容器里编。macOS 要 15 或更新。

### 发布一个版本

1. 改 `CMakeLists.txt` 里的版本号和 `test/driver/version.kn`，写 `docs/releases/<版本>.md`（英文，就是发布页的正文）和 `<版本>.zh-CN.md`。
2. 推到 `main`，CI 通过后打标签 `v<版本>` 并推上去。标签和版本号不一致，或者没有发布说明，流程会报错。
3. 包都做好、试过以后，流程建一个**草稿**，里面有三个包、`SHA256SUMS` 和 Homebrew 的配方 `kern.rb`。草稿只有仓库的主人看得见，检查后在 GitHub 上点发布。
4. 把 `kern.rb` 放进 Homebrew 仓库 `homebrew-kern` 的 `Formula/`。它由 `utils/brew_formula.sh` 生成，CI 每次都用它装一遍刚做好的包。

## 用法

```bash
build/bin/kernc hello.kn -o hello    # 编译并链接（链接调用系统的 cc）
build/bin/kernc -O2 hello.kn -o hello
build/bin/kernc -c hello.kn          # 只生成 hello.o
build/bin/kernc myprog -o myprog     # 目录：整个包，根模块是 myprog/*.kn
build/bin/kernc -g hello.kn -o hello # 带调试信息，可以用 lldb 调试
```

`import a.b;` 去 `<包根>/a/b/` 找模块。给的是文件时，包根是文件所在的目录，根模块只有这一个文件；给的是目录时，包根就是它。每个模块生成一个目标文件，最后一起链接。`-c` 只能用于单模块的程序。

目标文件缓存在包根下的 `.kern/` 里。一个模块只有在自己的源码变了、或者它用到的别的模块的某个名字变了的时候才重新编译：改函数体、加一个新函数，import 它的模块都不用重编。规则见 [spec.md](spec.md) §2.4。

```bash
build/bin/kernc myprog -v -o myprog  # -v：打印每个模块是重新编译了还是用了缓存
build/bin/kernc myprog --no-cache -o myprog
build/bin/kernc myprog --cache-dir /tmp/kc -o myprog
build/bin/kernc myprog -j4 -o myprog # 同时编译 4 个模块；默认是处理器的核数
build/bin/kernc myprog --time-report -o myprog # 打印每个阶段花了多少时间
build/bin/kernc -O2 -fno-strict-aliasing hello.kn -o hello # 优化时不利用严格别名规则（规范 §11）
```

用 lldb 调试时，加载 `lib/lldb/kern.py`，`std::vector`、`std::string` 等就显示成里面装的东西（规范 §15 的"调试信息"）：

```
(lldb) command script import lib/lldb/kern.py
```

查看每个阶段的输出：

| 选项 | 输出 |
|---|---|
| `--dump-tokens` | token 流 |
| `--dump-ast` | 语法分析后的语法树 |
| `--dump-typed-ast` | 带类型的树：语义分析的结果，转换、临时对象、选中的函数都是节点 |
| `--dump-kir` | KIR，Kern 自己的中间表示 |
| `--verify-kir` | 检查编译器生成的 KIR 是否守规则（带断言的构建默认打开） |
| `--emit-llvm` | LLVM IR |

## 目录

| 目录 | 内容 |
|---|---|
| `docs/` | 语言规范、`cpp-pain-log.md` |
| `src/basic/` | 各阶段共用的基础设施：报错（`DiagnosticEngine`）、token 种类表 |
| `src/lex/` | 词法分析器 |
| `src/ast/` | 语法树节点（`Decl`、`Stmt`、`Expr`、`TypeRepr`）、分配节点的 `ASTContext`、打印语法树的 `ASTDumper`、生成模块接口文本的 `Interface`、对象里每一份基类和最终覆盖函数的 `Subobjects` |
| `src/parse/` | 语法分析器：手写的递归下降，把 token 数组变成语法树 |
| `src/sema/` | 语义分析：名字查找、类型检查、隐式转换。只读语法树，把每个函数体变成一棵带类型的树 |
| `src/hir/` | 带类型的树：程序是什么意思。语义分析做出它，`src/lower/` 只读它。`kernc --dump-typed-ast` 打印它 |
| `src/kir/` | KIR：Kern 自己的中间表示，每个函数一个控制流图，语言自动做的事（析构、拷贝、转换）都是显式的指令。`kernc --dump-kir` 打印它 |
| `src/lower/` | 把检查过的函数体翻译成 KIR，一次一个函数，语义分析每检查完一个就调用它 |
| `src/codegen/` | 把 KIR 直译成 LLVM IR；优化和生成目标文件交给 LLVM |
| `lib/std/` | 标准库，用 Kern 写的普通模块（`import std;`）。编译器在自己旁边的 `lib/kern/std` 找它，构建目录里那是指向这里的链接；`--std-dir` 可以指到别处 |
| `src/driver/` | `kernc` 命令行入口；`Compilation` 按 import 加载模块树，判断哪些模块要重新编译 |
| `test/` | lit 测试，每个测试是一个 `.kn` 文件，用 `// RUN:` 和 `// CHECK:` 写在注释里 |

## 约定

- 编译器本身用 C++20 编写，和 LLVM 一样不用异常和 RTTI（`-fno-exceptions -fno-rtti`）。
- 每个功能都要配 lit 测试，包括报错信息。
