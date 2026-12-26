# [dcl.init] 审计：初始化

对照 N4950 9.4 [dcl.init] 全部条款，2026-12-22。做法见 `docs/audit-plan.md`。

对照程序在 `test/audit/dcl-init.kn`（Kern）和 `test/audit/Inputs/dcl-init.cpp`（C++）。手动对照：

```bash
python3 utils/audit.py --kernc "build/bin/kernc --no-cache" --cxx "clang++ -std=c++23" test/audit/dcl-init.kn
```

结果：70 个例子，Kern 和 clang 23 一致，或者不一致的地方标明了原因。其中五个是 clang 比标准宽（同一个成员给两次值、顺序和声明不同、按名字和按位置混写，clang 只警告；`int i{{1}}` 和从 `{1}` 隐式调用 `explicit` 构造函数，clang 接受，g++ 16 报错）。

类别：**同** = 和 C++ 一样；**异** = 有意不同，spec 里写明了；**无** = 还没实现；**不适用** = Kern 没有这个语言特性。

## 定下的设计：不写类型的 `{...}`

C++ 里 `{...}` 可以写在实参、`return`、赋值、下标里，意思由目标类型决定，可能是列表、聚合，也可能是任何一个构造函数。Kern 没有照搬，理由：

- 读代码的人要先找到目标类型才知道 `f({3, 5})` 造的是什么；有重载时还要知道 [over.ics.list] 的排序规则。
- 同一个写法意思会变。`std::vector<std::string>{{"a", "b"}}` 在 C++ 里会调用 `string(first, last)`，把两个不相关的指针当成一段范围，是未定义行为。

Kern 的规则（spec §3.2）：

1. 没有写类型的 `{...}` 只表示**内容**：容器的元素，或者聚合的成员。调用构造函数总要写出类的名字。
2. 它只出现在类型就在旁边的地方：`T x = {...}`，或者表达式 `T{{...}}`（这次加的）。写在里面的 `{...}` 跟着外层走。
3. 写了类型的 `T{a, b}` 里，每个值都要写出类型：`A{1, B{2, 3}}`。这和 Go 一样：切片和 map 的元素可以省略类型，结构体的字段不能省。

加 `T{{...}}` 是因为原来缺一块：在表达式里没有办法写出一个列表。`f(std::vector<int32_t>{1, 2, 3})` 报错，`f(std::vector<int32_t>{1, 2})` 能编译但只有一个元素；构造函数的初始化列表里也没法给 `std::vector` 成员一个列表。

代价：`return {a, b};`、`p = {};` 要写成 `return P{a, b};`、`p = P{};`；C++ 代码搬过来时这些地方要改。

## 审计中改的

**悄悄和 C++ 不同的：**

- **列表里的 `{3, 5}`**：`std::vector<std::vector<int32_t>> v = {{3, 5}}` 以前里面是 `vector{3, 5}`，3 个 5；现在是两个元素，和 C++ 一样。元素的类有普通构造函数时（`std::vector<K> v = {{1}}`）以前会调用没有标 `implicit` 的构造函数，现在报错，写 `K{1}`。
- **`T&&` 绑到还在用的对象上**：`Alaska` 有 `implicit operator Banana&()` 时，`Banana&& b = alaska;` 以前能编译，不写 `std::move` 就能把里面的东西移走。现在报错。

**编译器崩溃：**

- `struct B { int32_t n = B{}.n; };`：默认值要用到自己，创建 `B` 时编译器无限递归。现在在类里报错，经过别的类绕一圈回来也能发现。

**新加的：**

- **按名字给成员值**：`P{.x = 1, .z = 2}`（C++20）。顺序要和声明一致，漏掉的成员用默认值；没有构造函数的 union 可以从任何一个成员开始（`U{.d = 1.5}`）。类模板的实参也能从它推出来。
- **`T{{1, 2, 3}}`**：用一个列表造 `T`，见上面。
- **`T& r = o;` 用 `o` 的 `implicit operator T&()`**，实参也一样。以前只有 `const T&` 可以。

**报错改好的：**

- `std::vector<int32_t>{1, 2, 3}` 说要写 `{{...}}`；`H h{42}`（`H` 是枚举）说要写 `H(...)`；`const P& r{1, 2}` 说引用只绑定一个对象。

## 规则表

| 条款 | 规则 | 类别 | 例子 / 说明 |
|---|---|---|---|
| [dcl.init.general]/1 | `T x(args);` | 异 | general1-parenthesized：没有这种写法（§3.2） |
| /1、/16.6.2.2 | `T(args)` | 异 | 和 `T{args}` 一样：general1-functional-is-the-same；C++ 里圆括号允许会丢信息的转换，Kern 不允许：general16-narrowing-in-parentheses（§4.2） |
| /2 | 初始值可以是任意表达式 | 同 | 命名空间作用域的变量要是常量（§10） |
| /5 | 块里的 `extern` 声明不能有初始值 | 同 | general5-extern-in-a-block：块里没有 `extern` 声明 |
| /6 | 清零 | 同 | general6-zero |
| /7、/12 | 不写初始值：标量不初始化 | 异 | general7-left-without-a-value：报错（§3.2） |
| /8 | `const` 对象不写初始值要能默认构造 | 同 | general8-const-default、general8-const-needs-values |
| /9 | 值初始化 `T{}`、`T()` | 同 | general6-zero、general9-constructor-that-is-provided |
| /10 | 引用不能默认初始化 | 同 | general10-references |
| /14～16.6 | 拷贝初始化和直接初始化 | 同 | general16-explicit-constructor、general16-deleted-conversion |
| /16.6.1 | 临时对象直接成为目标 | 同 | general16-no-copy-of-a-temporary |
| /16.6.3 | 转换运算符给出派生类，初始化基类对象 | 异 | 会切掉一部分，报错（§5.7） |
| /16.8 | `bool b{nullptr}` | 异 | general16-nullptr-to-bool（§4.2） |
| /17 | 立即函数调用在使用处求值 | 同 | 见 [expr.const] 的审计 |
| /18 | `{args...}` | 同 | §8.5 |
| /21 | 同一个名字不能出现两次 | 同 | general21-same-member-twice |
| [dcl.init.aggr]/1 | 什么是聚合 | 同 | aggr1-not-an-aggregate |
| /3.1 | 按名字给值 | 同 | aggr3-designated、aggr3-designated-template、aggr3-designated-wrong、aggr3-designated-mixed |
| /4 | `.x{1}` | 异 | aggr4-designated-braces：只写 `.x = 值`（§5.5） |
| /4.2 | 元素按顺序拷贝初始化，不能窄化 | 同 | aggr4-nested |
| /4.2 | 元素写成 `{...}` | 异 | aggr4-nested-without-a-type：写出类型（§3.2） |
| /5 | 没给值的元素 | 同 | aggr5-left-out、aggr5-left-out-wrong |
| /7 | 按元素的顺序求值 | 同 | aggr7-order |
| /9 | 要能析构每个元素 | 同 | aggr9-destructor |
| /10、/15 | 未知大小的数组、多维数组 | 不适用 | 没有 C 数组 |
| /11 | 静态成员不算 | 同 | aggr11-static-member；位域没有 |
| /12 | 值太多 | 同 | aggr12-too-many |
| /13 | 默认值不能用到自己 | 同 | aggr13-default-needs-itself（审计中改的）、aggr13-default-given |
| /14 | 空的成员也要占一个位置 | 同 | aggr14-empty-member |
| /16、/17 | 省略大括号 | 异 | aggr16-brace-elision：没有（§5.5） |
| /4.1 | 匿名 union 的成员 | 无 | 没有匿名 union（§4.6） |
| /20 | union 只有一个成员有值 | 同 | aggr20-union、aggr20-union-wrong |
| [dcl.init.string]/1～3 | 用字符串初始化字符数组 | 异 | string1-char-array：`std::array<char, N>` 不能，用 `std::string_view`（§4.5） |
| [dcl.init.ref]/1、/3 | 引用必须初始化 | 同 | ref3-missing |
| /5.1.1 | `T&` 绑定同类型或派生类的对象 | 同 | ref5-lvalue、ref5-lvalue-wrong |
| /5.1.2 | `T&` 经过转换运算符 | 同 | ref5-lvalue |
| /5.3 | `T&&`、`const T&` 绑定临时对象、`std::move` 的结果、转换运算符的结果 | 同 | ref5-rvalue |
| /5.3.2 | 转换运算符给出派生类，绑定到基类的引用 | 同 | ref5-rvalue-to-a-base（审 [over.match.ref] 时做的） |
| /5.4 | 先转换成临时对象再绑定 | 同 | ref5-widened、ref5-list |
| /5.4.3 | `T&&` 不能绑定 `const` 的临时对象 | 异 | ref5-const-temporary：返回类型 `const T` 里的 `const` 不起作用，返回的临时对象没有别人在用（§5.2） |
| /5.4.4 | `T&&` 不能绑定还在用的对象 | 同 | ref5-rvalue-wrong |
| [dcl.init.list]/1 | `{...}` 写在实参、`return`、赋值里 | 异 | list1-places：写出类型（§3.2） |
| /1 | `T{{...}}` | 同 | list1-list-expression、list1-initializer-list-of-a-list；list1-list-of-two-strings：C++ 是未定义行为；list1-list-expression-wrong：`T` 不是容器时 Kern 报错 |
| /3.1 | 顺序要和声明一致 | 同 | aggr3-designated-order |
| /3.2 | `T{x}`，`x` 是 `T` 或派生类 | 同 | list3-same-class |
| /3.4 | `T x = {a, b}`，`T` 是聚合 | 异 | list3-aggregate-after-equals：写 `T x{a, b}`（§3.2） |
| /3.5 | `T x = {}` 调用默认构造函数 | 异 | list3-empty-after-equals：调用列表构造函数，传空列表（§3.2）；`T x{}` 一样：list3-empty |
| /3.7 | 选哪个列表构造函数 | 同 | list3-best-constructor |
| /3.7 | `T x{a, b}` 优先列表构造函数 | 异 | list3-direct-does-not-prefer-lists（§3.2） |
| /3.7 | 列表里的 `{...}` | 同 | list3-inside-a-list、list3-inside-a-list-constructor；list3-inside-a-list-two-arguments：有普通构造函数的类要写出类型 |
| /3.8 | 枚举 `H h{42}` | 异 | list3-enum、list3-enum-wrong：写 `H(42)`（§4.6） |
| /3.9～3.11 | 标量 | 同 | list3-scalars；`int32_t c = {1}` 报错（§3.2） |
| /4 | 从左到右求值 | 同 | aggr7-order：构造函数的实参也是 |
| /5、/6 | `std::initializer_list` 和它的数组 | 同 | list5-initializer-list、list6-member-initializer-list |
| /7 | 窄化 | 同 | list7-narrowing |
| /7 | 窄化的规则用在所有初始化上；常量不例外 | 异 | list7-narrowing-everywhere、list7-constants（§4.2） |

## 留下的问题

- `const Base& r = x;`，而 `x` 的转换运算符给出的是派生类：报错，要先存进变量。
- 列表构造函数还有别的参数时（`flat_map{{...}, comp}`），列表要先声明成 `std::initializer_list` 变量再传。
