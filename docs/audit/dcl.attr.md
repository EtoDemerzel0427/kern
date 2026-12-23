# [dcl.asm]、[dcl.link]、[dcl.attr] 审计：汇编、`extern "C"` 和属性

对照 N4950 9.10 [dcl.asm]、9.11 [dcl.link]、9.12 [dcl.attr] 全部条款，2026-12-23。做法见 `docs/audit-plan.md`。

对照程序在 `test/audit/dcl-attr.kn`（Kern）和 `test/audit/Inputs/dcl-attr.cpp`（C++）。手动对照：

```bash
python3 utils/audit.py --kernc "build/bin/kernc --no-cache" --cxx "clang++ -std=c++23" test/audit/dcl-attr.kn
```

结果：52 个例子，Kern 和 clang 23 一致，或者不一致的地方标明了原因。

类别：**同** = 和 C++ 一样；**异** = 有意不同，spec 里写明了；**无** = 还没实现；**不适用** = Kern 没有这个语言特性。

警告的位置和次数 `utils/audit.py` 不比较，在 `test/sema/nodiscard.kn`、`test/sema/deprecated.kn` 里，和 clang 的对照过。

## 审计中改的

- **两个模块把同一个 `extern "C"` 函数声明得不一样，现在报错。** 以前不报，链接成功，参数传错，程序算出错的结果。C++ 不要求诊断，clang 也不报（`test/modules/extern-c.kn`）。
- **`[[deprecated]]`**，带或不带原因，函数、构造函数、类、枚举、枚举里的名字、别名、数据成员、变量和它们的模板都能写。
- **`[[nodiscard("原因")]]`**；`[[nodiscard]]` 可以写在构造函数和转换运算符前面；当场造出来就丢掉的 `[[nodiscard]]` 类型的对象也警告，和 clang 一样。
- **`[[likely]]`、`[[unlikely]]`**，写进 LLVM 的分支权重，`if` 和循环的比例（2000 比 1）和 clang 的相同（`test/codegen/likely.kn`）。
- 一次写几个属性：`[[a, b]]`。
- 类的 `[[nodiscard]]` 改了，导入它的模块要重新编译。以前不会，警告就少了。
- 属性只写在后面的声明上报错；以前有的悄悄没有作用。
- 报错说清楚了的：每个写错的位置都说出该写在哪里；没有的属性说出为什么没有。`alignas` 只报一个错，以前后面还跟着看不懂的语法错误。

## 有意和 C++ 不同的

- **不认识的属性是错误**，C++ 忽略。空的 `[[]]`、写两遍的也是错误。
- **每样东西只有一个位置能写属性**。
- **`[[likely]]` 只能写在有东西可选的地方**，两个分支不能标成一样的。
- **没有 `[[maybe_unused]]`**：没有它要关的那个警告。**没有 `[[assume]]`**：不成立就是 UB。spec 以前说这两个以后会有，这次改成不要。
- **`[[noreturn]]` 函数返回了是编译错误**，C++ 里是 UB。
- **`extern "C"` 只写在单个函数前面，每次声明都要写**，不能和 Kern 的函数重载。

## 还没有的

- **`alignas`**。`uint8_t` 数组按别的类型对齐、按缓存行对齐都要它，写不出来。
- **`extern "C"` 函数按值传递类对象**，要照 C ABI 分类；现在用指针。
- lambda 和参数上的属性。

## 逐条

| 条款 | 内容 | 类别 | 例子和说明 |
|---|---|---|---|
| [dcl.asm] | `asm("...")` | 异 | asm-declaration（§12） |
| [dcl.link]/2 | `extern "C"` 声明、定义 | 同 | link-declare-and-define |
| /2 | 块、`extern "C++"` | 异 | link2-block、link2-other-languages（§12） |
| /2 | 别的语言 | 同 | link2-unknown-language（由实现决定，clang 也不支持） |
| /1、/3 | 函数类型带语言 | 异 | link-pointers：不带，和 clang 一样（§12） |
| /3 | 变量 | 异 | link3-variable（§12） |
| /4 | 只能写在命名空间作用域 | 同 | link4-in-function、link4-in-class |
| /5 | 后面的声明可以不写 `extern "C"` | 异 | link5-every-declaration（§12） |
| /5 | 前面没写、后面写了 | 同 | link5-later |
| /5 | 重复声明 | 同 | link5-again、link6-return-type |
| /6 | 两个 C 函数不能重载 | 同 | link6-overloaded |
| /6 | C 函数和 C++ 函数重载 | 异 | link6-beside-a-cxx-overload（§12） |
| /6 | 不同命名空间里同名的是同一个函数 | 异 | 声明得不一样时报错，`test/modules/extern-c.kn`（§12） |
| /7 | 和 `static` 一起写 | 同 | link7-static |
| [temp.pre]/6 | 模板不能是 C 的 | 同 | link-template |
| | 按值传递类 | 无 | link-class-by-value（§12） |
| [dcl.attr.grammar]/1 | 一次写几个 | 同 | grammar1-lists |
| /1、/4 | 空的、写两遍的 | 异 | grammar1-empty、grammar4-twice（§6） |
| /1 | `[[using ns: ...]]` | 异 | grammar1-using（§6） |
| /5 | 写在什么后面 | 异 | grammar5-behind-name；类、枚举、别名的位置同 C++：grammar5-class |
| /5 | `static_assert` 不能有属性 | 同 | grammar5-nothing-to-mark |
| [expr.prim.lambda] | lambda 的属性 | 无 | grammar5-lambda |
| /6 | 不认识的属性 | 异 | grammar6-unknown（§6） |
| /7 | `[[` 只能是属性的开头 | 异 | grammar7-two-brackets：Kern 接受下标里的 lambda |
| [dcl.align] | `alignas` | 无 | align |
| [dcl.attr.assume] | `[[assume]]` | 异 | assume（§6） |
| [dcl.attr.deprecated] | 能写在哪里 | 同 | deprecated-uses、deprecated-friend、`test/sema/deprecated.kn` |
| /1 | 原因是字符串 | 同 | deprecated1-reason |
| /2 | 不能写在概念上 | 同 | deprecated2-concept |
| [dcl.attr.fallthrough]/1 | 只能在 `switch` 里、下一个标签之前，没有参数 | 同 | fallthrough、fallthrough1-where、fallthrough1-argument |
| [dcl.attr.likelihood] | 分支、循环、标签 | 同 | likelihood |
| /1 | 没有参数，不能两个都写 | 同 | likelihood1-arguments、likelihood1-both |
| /2 | 别的语句上 | 异 | likelihood2-elsewhere（§7.2） |
| [dcl.attr.unused] | `[[maybe_unused]]` | 异 | maybe-unused（§6） |
| [dcl.attr.nodiscard]/1 | 函数、构造函数、类、枚举 | 同 | nodiscard-places、nodiscard-not-a-function |
| /1 | 返回 `void` 的函数 | 异 | nodiscard-nothing：clang 只警告 |
| /2 | 只写在后面的声明上 | 异 | nodiscard2-later（§6） |
| /3、/4 | 什么算丢掉，`void(...)` 表示有意的 | 同 | nodiscard-places、`test/sema/nodiscard.kn` |
| [dcl.attr.noreturn]/1 | 写在第一次声明上，没有参数 | 同 | noreturn、noreturn1-later、noreturn1-argument |
| /2 | 函数返回了 | 异 | noreturn2-returns（§6） |
| [dcl.attr.nouniqueaddr] | 非静态数据成员，空的不占地方 | 同 | no-unique-address、no-unique-address1-static；布局见 §5.7 |
| [dcl.attr.depend] | `[[carries_dependency]]` | 异 | grammar6-unknown；C++26 也删掉了 |
