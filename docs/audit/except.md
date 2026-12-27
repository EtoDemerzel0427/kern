# [except] 审计：代替异常的 `std::expected` 和 `try`

对照 N4950 第 14 章 [except]，2026-12-26。做法见 `docs/audit-plan.md`。

Kern 没有异常（§9），这一章大部分条目不适用。要审的是代替它的东西：`try` 提前返回时，析构哪些对象、按什么顺序，应该和 C++ 抛出异常、展开栈时一样。所以 C++ 的对照程序在 Kern 返回错误的地方 `throw`，两边的输出逐行比较。

对照程序在 `test/audit/except.kn`（Kern）和 `test/audit/Inputs/except.cpp`（C++）。手动对照：

```bash
python3 utils/audit.py --kernc "build/bin/kernc --no-cache" --cxx "clang++ -std=c++23" test/audit/except.kn
```

结果：27 个例子，Kern 和 clang 23 一致，或者不一致的地方标明了原因。

类别：**同** = 和 C++ 一样；**异** = 有意不同，spec 里写明了；**无** = 还没实现；**不适用** = Kern 没有这个语言特性。

## 审计中改的

- **`static` 局部变量的初始值里 `try` 失败，以后每次执行到它程序都会停止**（dcl4-static-again），是个错误。变量停在"正在初始化"的状态，再执行到就报"在自己的初始化里用到了自己"；另一个线程会一直等。现在改回"没有初始化"，下次重新开始，和 C++ 一样。
- **`std::expected<void, E>`**（§9，void-function）：以前没有，可能失败、又没有东西可返回的函数只能编一个返回值。`try` 能用在它前面。`expected<T, E>` 的 `transform` 能给不返回东西的函数。
- **错误类型是枚举的 `expected` 不能在编译期装错误**（§10，try-while-compiling）。解释器把枚举和它的底层类型当成两种类型，`std::construct_at` 一个枚举成员就报错；`union` 里的枚举成员也一样。
- 报错：编译期算一个值，里面的 `try` 没有值时，以前说"通过空指针访问成员"；返回类型是 `auto` 时，说要写出什么类型；`throw()` 只报一次；`std::terminate` 说用 `std::abort`。

## 有意和 C++ 不同的

- **没有 `throw`、`catch`、`noexcept`**（§9）：pre1-\*、spec1-noexcept、terminate-function。
- **构造函数不能失败**（ctor3-constructor）：没有返回值可以放错误。写一个返回 `expected` 的静态函数，先做好会失败的部分，再构造（ctor3-factory）。
- **错误的类型写在函数的类型里，不自动转换**（handle-another-error）：两层函数的错误类型不同时，中间要写 `transform_error`。C++ 的异常会穿过不知道它的函数。
- **`vector` 扩容时一律移动**（§4.5，spec-move-on-growth）：C++ 在移动构造函数没标 `noexcept` 时拷贝。

## C++ 的异常碰到 Kern 的函数

C++ 写的 `extern "C"` 函数抛出的异常不能穿过 Kern 的函数。Kern 的函数没有展开表，异常碰到它时 C++ 运行库调用 `std::terminate`，和 C++ 的 `noexcept` 函数一样，Kern 函数里的对象不析构。在这台机器（macOS，arm64）上用 clang 编译的 C++ 文件手动试过，`-O0` 和 `-O2` 都是这样；没有自动测试，因为测试环境不编译 C++。

## 逐条

| 条目 | 规则 | 类别 | 例子和说明 |
|---|---|---|---|
| [except.pre]/1～/5 | `try` 块、处理程序、函数 `try` 块 | 异 | pre1-try-block、pre1-function-try；`try` 在 Kern 里是表达式 |
| [except.throw]/1～/7 | 抛出、异常对象、重新抛出 | 异 | 返回 `std::unexpected`；handle-another-error |
| [except.ctor]/1、/2 | 离开的每个块，局部变量和临时对象按相反的顺序析构 | 同 | ctor2-\* |
| /3、/4 | 造到一半的对象，析构已经完成的部分 | 同，构造函数除外 | ctor3-members-made、ctor3-array-elements、ctor2-list；ctor3-constructor、ctor3-factory |
| /5 | `new` 得到的内存还回去 | 同 | ctor2-heap |
| [stmt.dcl]/3 | 初始化没完成的 `static` 变量下次重新初始化 | 同 | dcl4-static-again |
| [except.handle] | 按类型选处理程序 | 异 | handle-by-kind：错误是普通的值，用 `switch`、`visit`、`get_if` 区分 |
| [except.spec] | `noexcept` | 异 | spec1-noexcept、spec-move-on-growth |
| [except.terminate] | 没人处理就停止程序 | 同 | terminate1-nobody-looks：`value()` 遇到错误时停止程序。不看返回的 `expected` 是警告（`[[nodiscard]]`） |
| [except.uncaught] | `uncaught_exceptions` | 不适用 | 没有异常 |
