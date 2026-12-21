# [basic] 审计（三）：程序的执行、开始和结束

对照 N4950 的 6.9（[basic.exec]）：[intro.execution]、[intro.multithread]、[basic.start]，2026-12-21。做法见 `docs/audit-plan.md`。第 6 章到这里审完。

对照程序在 `test/audit/basic-exec.kn`（Kern）和 `test/audit/Inputs/basic-exec.cpp`（C++）。`main` 的规则另有测试：`test/sema/main-function.kn`、`main-signature.kn`、`main-deleted.kn`、`main-variable.kn`。手动对照：

```bash
python3 utils/audit.py --kernc "build/bin/kernc --no-cache" --cxx "clang++ -std=c++23" test/audit/basic-exec.kn
```

结果：32 个例子，Kern 和 clang 23 一致，或者不一致的地方标明了原因。两个 clang-differs 的例子：标准不允许，clang 和 gcc 默认都接受，用 g++ 16 核实过。

为了测 `std::exit` 和 `std::abort`，`utils/audit.py` 加了一个标记 `// exit-code: N`：程序要以 N 退出（负数是结束它的信号，`-6` 是 `SIGABRT`），C++ 的程序也要一样。

类别：**同** = 和 C++ 一样；**异** = 有意不同，spec 里写明了；**无** = 还没实现；**不适用** = Kern 没有这个语言特性。

## 审计中改的

**编译器崩溃：**

- 写两个参数不同的 `main`，后端在给参数起名字时断言失败。现在报"`main` 不能重载"。

**以前不报错、现在报错的**（`main` 的规则，[basic.start.main]/2、/3）：

- `int32_t main(double)`：以前照样编译，运行时 `d` 是 `argc` 的那个寄存器里的东西。现在参数只能是 `()`、`(int32_t, char**)`，后面可以再有 `char** envp`；`argv` 也可以写成 `const char**`，和 clang 一样。
- `int32_t main() = delete;`：以前到链接时才失败。
- 函数模板 `main`、根模块里的变量 `main`：以前报"没有 `main` 函数"或链接失败，没说出原因。
- 程序里调用 `main`、取它的地址：以前照样编译。标准不允许，clang 和 gcc 接受。
- `extern "C"` 的 `main`：标准不允许，clang 和 gcc 接受。

**标准库补的：**

- `std::exit`、`std::abort`、`std::atexit`：本来就在 `lib/std` 里（标准输出靠 `atexit` 在退出时写出缓冲），没有导出，`[basic.start.main]/4` 和 `[basic.start.term]` 说的结束方式写不出来。现在导出，就是 C 库的函数，和 C++ 的 `<cstdlib>` 一样。

## 规则表

### [intro.execution]

| 条款 | 规则 | 类别 | 例子 / spec |
|---|---|---|---|
| /1 | 每次进入块，自动对象各有一份 | 同 | 递归调用各有自己的局部变量 |
| /2～6 | 子表达式、完整表达式；完整表达式包括临时对象的析构 | 同 | exec9-full-expression-before-the-next |
| /7 | 副作用：`volatile` 读写、改对象、I/O | 同（`volatile` 异） | 没有 `volatile`，用 `std::volatile_load`、`std::volatile_store`（§1） |
| /8、9 | 前一个完整表达式先于后一个 | 同 | exec9-full-expression-before-the-next |
| /10 | 运算符的操作数之间没有先后；改一个变量又读它是 UB | 异（规定了） | exec10-operands-left-to-right、exec10-modified-and-read-in-one-expression：一律从左到右（§7.1）。结果和 clang 相同 |
| /11 | 实参先于函数体；被调用的函数整个先于或后于调用方的其他求值，不交错 | 同；实参的顺序 Kern 规定从左到右 | exec11-arguments-before-the-body；被调用的表达式和成员调用的对象先算（C++17）：exec11-callee-before-arguments |
| [expr.shift]/4（相关） | `<<` 左边先算 | 同 | exec-shift-left-to-right |
| [expr.ass]/1、[over.match.oper]/2（相关） | 赋值先算右边，运算符函数也是 | 同 | exec-assignment-right-first、exec-assignment-sees-size-before-insert、exec-compound-assignment-right-first、exec-overloaded-assignment-right-first、exec-assignment-order-at-compile-time（§7.1、§5.6）。审计后改的，见下面 |
| /12 | `std::raise` 调用的信号处理函数 | 不适用 | 没有 `<csignal>` |

### [intro.multithread]

| 条款 | 规则 | 类别 | 例子 / spec |
|---|---|---|---|
| [intro.multithread.general] | 线程 | 无 | 还没有线程和原子操作（§14）。已经按多线程写好的：函数里 `static` 变量的初始化是线程安全的（§3.3），`std::println` 每次调用加锁（§4.5） |
| [intro.races] | 数据竞争、happens-before、原子操作的顺序 | 无 | 等有了原子操作再审 |
| [intro.progress]/1 | 实现可以假定每个线程最终结束、做 I/O、读写 `volatile` 或做同步 | 异 | Kern 不给函数标 LLVM 的 `mustprogress`，没有副作用的循环照写的执行（§7.1）。C++26（P2809）对条件是常量的循环也这样规定 |
| [intro.progress]/2～18 | 无锁执行、并发和并行的前进保证 | 无 | 等有了线程 |

### [basic.start.main]

| 条款 | 规则 | 类别 | 例子 / spec |
|---|---|---|---|
| /1 | 程序有且只有一个全局的 `main` | 同 | 根模块里的 `main`（§2.1）；没有时报"没有 `main` 函数"；别处可以叫 `main`：main1-only-one-entry |
| /2 | 返回 `int`；参数 `()` 或 `(int, char**)`，后面可以再有 | 同 | main2-program-arguments、main2-environment-parameter、main2-wrong-parameter、main2-returns-int（§6） |
| /2 | 只有一个 `main`，类型固定 | 同 | main2-overloaded |
| /3 | 程序里不能用 `main` | 同（clang 不报） | main3-used |
| /3 | 不能 `= delete`、`inline`、`static`、`constexpr`、`consteval`，不能是协程 | 同 | main3-deleted、main3-constexpr；`inline`、`static` 本来就不能写（§1、§2.7）；没有协程 |
| /3 | 不能有链接说明 | 同（clang 不报） | main3-c-linkage |
| /3.1、3.3 | 全局的变量、函数模板不能叫 `main` | 同 | main3-variable、main3-template |
| /3.2 | 附属于具名模块的全局 `main` | 异 | Kern 的模块就是命名空间，`main` 只在根模块里（§2.1）；别的模块里的 `main` 是普通函数 |
| /4 | `std::exit` 不析构还没返回的函数里的对象 | 同 | main4-exit-skips-automatic-objects |
| /5 | `return` 先析构局部变量，再以返回值调用 `std::exit`；走到末尾等于 `return 0` | 同 | main5-return-then-exit、main5-flowing-off-the-end |

### [basic.start.static]、[basic.start.dynamic]

| 条款 | 规则 | 类别 | 例子 / spec |
|---|---|---|---|
| [basic.start.static]/1、2 | 常量初始化在程序开始之前 | 同 | static2-constant-initialization |
| [basic.start.static]/3 | 实现可以把动态初始化提前成静态的 | 不适用 | 命名空间作用域没有动态初始化 |
| [basic.start.dynamic]/1～7 | 命名空间作用域的变量在运行时初始化，同一个文件里按顺序，不同文件之间没有规定 | 异 | dynamic1-initialization-at-run-time：值在编译时算出（§3.3），所以没有初始化顺序的问题；运行时才知道的值用函数里的 `static` 变量：dynamic-static-local-instead |
| [basic.start.dynamic]/8 | 初始化抛出异常就调用 `std::terminate` | 不适用 | 没有异常（§9） |

### [basic.start.term]

| 条款 | 规则 | 类别 | 例子 / spec |
|---|---|---|---|
| /1 | 静态对象在 `std::exit` 里析构 | 同 | main4-exit-skips-automatic-objects、main5-return-then-exit |
| /2 | 线程存储期的对象在线程结束时析构 | 无 | 没有 `thread_local` |
| /3 | 析构的顺序和构造完成的顺序相反；函数里的 `static` 变量后构造，先析构 | 同 | term3-reverse-order-of-construction（§3.3） |
| /4 | 析构静态对象时再调用一个已经析构了 `static` 变量的函数是 UB | 同 | 编译期不检查，和 C++ 一样 |
| /5 | `std::atexit` 登记的函数和静态对象的析构按登记、构造完成的顺序交错 | 同 | term5-atexit-after-construction |
| /6 | 信号处理函数里不能用的库函数 | 不适用 | 没有 `<csignal>` |
| /7 | `std::abort` 不析构、不调用 `atexit` 登记的函数 | 同 | term7-abort-runs-no-destructors；`std::panic` 也一样，先写出错误信息（§9） |

## 审计之后改的：赋值的求值顺序

spec 原来规定"全部从左到右"，连赋值也是（§7.1），并写明了和 C++17 不同（§5.6）。这次对照显出它的代价：`m[k] = m.size();`、`a[f()] = g();` 这类在 C++17 里结果确定的代码，搬到 Kern 不报错，结果却不同，和审计（一）里改成报错的 `int32_t x = x;` 是同一类问题。所以改成了 C++17 的规则：`=` 和 `+=` 这类赋值先算右边，再算左边；运算符函数（`operator=`、`operator+=`）和编译器生成的赋值也一样；复合赋值在右边算完之后才读左边的旧值。代码生成和编译期求值用同一份 KIR，一处改动两边都变了。对照：exec-assignment-right-first、exec-assignment-sees-size-before-insert、exec-compound-assignment-right-first、exec-overloaded-assignment-right-first、exec-assignment-order-at-compile-time，-O0 和 -O2 下都和 clang 相同。
