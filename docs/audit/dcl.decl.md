# [dcl.decl] 审计：声明符、指针、引用、数组、函数、默认实参

对照 N4950 9.3 [dcl.decl] 全部条款，2026-12-22。做法见 `docs/audit-plan.md`。

对照程序在 `test/audit/dcl-decl.kn`（Kern）和 `test/audit/Inputs/dcl-decl.cpp`（C++）。手动对照：

```bash
python3 utils/audit.py --kernc "build/bin/kernc --no-cache" --cxx "clang++ -std=c++23" test/audit/dcl-decl.kn
```

结果：68 个例子全部和 clang 23 对照过，一致，或者不一致的地方标明了原因；其中 `fct6-lambdas` 让 clang 23 崩溃，用 g++ 16 对照，输出一样。

类别：**同** = 和 C++ 一样；**异** = 有意不同，spec 里写明了；**无** = 还没实现；**不适用** = Kern 没有这个语言特性。

## 审计中改的

**漏掉的错误：**

- **默认实参悄悄用了外面的变量**：`constinit int32_t a = 1; int32_t f(int32_t a, int32_t b = a)` 以前能编译，`b` 是全局的 `a`；成员函数的默认实参写非静态成员的名字、外面又有同名变量时也一样。C++ 里参数和成员遮住外面的名字，两种都是错误。不求值的地方（`sizeof(a)`）说的是参数和成员本身。
- **普通函数写 `...`**：`int32_t f(int32_t n, ...)` 以前能编译，但 Kern 没有 `va_list`，拿不到这些实参。spec 早就写了只有 `extern "C"` 声明可以。

- **隐式转换选中被删除的函数**（测试时碰到的，属于 [dcl.fct.def.delete]）：`implicit N(bool) = delete;`，`f(true)` 以前检查通过，链接时才失败；被删除的转换运算符、`operator->` 也一样。现在在使用处报错。`std::string_view`、`std::string` 从 `nullptr` 构造以前能编译、运行时崩溃，现在按 C++23 删除了这两个构造函数。

**新加的：**

- **显式对象参数**（C++23）：`int32_t f(this const C& self)`、`auto&& g(this auto&& self)`、`[](this auto self, int32_t n)`，见 spec §6。
- **没有名字的函数指针类型**：`int32_t(*)(int32_t)` 可以直接写在尾置返回类型、不带名字的参数、转换、`sizeof`、类型 trait 里，`R(**)(A)`、`R(*&)(A)`、`R(*const)(A)` 也认识。以前只有 `using` 的右边和模板实参可以。
- **参数能用前面的参数**：`auto f(int32_t a, decltype(a) b)`、`int32_t(*)(const int32_t p, decltype(p)*)`。以前说没有声明的名字。
- `std::is_same_v` 比较函数类型：`std::is_same_v<decltype(f), void(int32_t)>`。

**报错改好的：**

- C 的声明符（`int32_t (*fp)(int32_t) = &f;`、`int32_t (*pick(int32_t))(int32_t)`、`int32_t (&r)[3]`、`int32_t (x) = 3;`）和把类型整个写在前面的（`int32_t(*)(int32_t) p`、`int32_t[3] a`）各报一条，说出 Kern 的写法。以前是"没有声明的名字 `fp`"、"expected a name after the type"。
- 参数和返回类型里定义类型（`void f(struct T {...} t)`、`enum class E { A } g()`）报一条，不再连带。
- `f(void)` 说写成 `f()`；带 `const`、`&` 的函数类型说那是成员函数的类型；`requires` 写在 `->` 前面、写在类型上各有说法；`noexcept` 只报一次。
- 用函数类型的别名声明函数（`F fv;`）说函数要写出参数表。以前说缺 `constinit`。
- 从模板得到的类里，同样的类型错误（指向引用的指针、`void&`、函数类型的成员）只报一次。以前 `std::array<int32_t&, 2>` 报十几条。

## 规则表

| 条款 | 规则 | 类别 | 例子 / 说明 |
|---|---|---|---|
| [dcl.decl.general]/1、2 | 声明符：名字和 `*`、`&`、`()`、`[]` 写在一起 | 异 | general1-c-declarators：类型写在前面，名字在后面（§3.1） |
| /1 | 类型整个写在名字前面 | 同 | general1-type-first：两边都是错误，Kern 说出改法 |
| /4 | 尾部的 `requires`：在返回类型后面，只能用在模板化的函数上 | 同 | general4-trailing-requires、general4-requires-where |
| [dcl.name]/1 | 没有名字的类型：`int32_t(*)(int32_t)` 等 | 同 | name1-abstract（多数是审计中加的） |
| /1 | `int32_t*[3]`、`int32_t(*)[3]` | 异 | 没有 C 数组（§4.5） |
| [dcl.ambig.res]/1 | `S x(int32_t(a));` 是函数声明 | 异 | ambig1-declaration-or-cast：没有 `T x(...)` 这种初始化，两种读法都报错（§3.2） |
| /2 | 既能是类型又能是表达式时是类型 | 同 | ambig2-type-or-expression、ambig2-the-type-wins |
| /3 | 参数 `int32_t(C)` 里的 `C` 是类型 | 同 | 是没有名字的函数类型参数；函数类型的参数见 [dcl.fct]/5 |
| [dcl.meaning.general]/1 | `A::f` 要声明过 | 同 | 见 `basic.names.md` |
| /1、[dcl.ptr] | 指针和 `const` 的位置 | 同 | ptr1-const、ptr1-const-wrong |
| [dcl.ptr]/1 | `volatile`、`restrict` | 不适用 | Kern 没有 `volatile`（§14） |
| /4 | 没有指向引用的指针 | 同 | ptr4-to-a-reference |
| [dcl.ref]/1 | 引用：改的是它引用的对象 | 同 | ref1-example-1 |
| /1 | 引用本身不能是 `const`；经过别名写的 `const` 忽略 | 同 | ref5-wrong |
| /1 | 没有 `void&` | 同 | ref5-wrong |
| /5 | 没有引用的引用、引用的指针；引用要初始化 | 同 | ref5-wrong |
| /6 | 引用折叠 | 同 | ref6-collapsing |
| [dcl.mptr] | 指向成员的指针 | 异 | mptr1：用 lambda（§4.3） |
| [dcl.array]/1～10 | `T a[N]`、`T a[]`、多维数组、数组的 `const` | 异 | array1-std-array：用 `std::array`（§4.5） |
| /1 | 大小是大于零的常量 | 同 | array1-size-wrong；`std::array` 的大小可以是 0，C++ 也一样 |
| /4 | 元素不能是引用、`void`、函数 | 同 | 由 `std::array` 报错 |
| [dcl.fct]/2 | 尾置返回类型，前面只能是单独的 `auto` | 同 | fct2-trailing-return、fct2-trailing-needs-auto |
| /4 | 参数不能是 `void` | 同 | fct4-void |
| /4 | `f(void)` | 异 | fct4-void-list：写 `f()`（§6） |
| /4 | `...` | 异 | fct4-variadic、fct4-variadic-c-only：只有 `extern "C"` 声明可以（§6，审计中改的） |
| /5 | 参数类型上的 `const` 不算函数类型的一部分 | 同 | fct5-parameter-types、fct5-same-function |
| /5 | 数组、函数类型的参数变成指针 | 异 | 没有 C 数组；函数类型的参数报错，写成指针（§4.3） |
| /5 | 参数的名字在后面的参数里可用 | 同 | fct5-parameter-types、fct5-earlier-parameters（审计中加的） |
| /6 | 显式对象参数：写在哪里 | 同 | fct6-where、fct6-same-signature（审计中加的，以下几行也是） |
| /6 | 调用、重载、从派生类推导 | 同 | fct6-explicit-object、fct6-derived-self、fct6-through-bases、fct6-copies-and-moves、fct6-while-compiling |
| /6 | 运算符 | 同 | fct6-operators |
| /6 | 从派生类调用按值的 `this B` | 异 | fct6-by-value-from-derived：切掉派生类部分的拷贝不能隐式做（§5.7） |
| /6 | 转换运算符、`operator->`、`operator=` 的对象参数按值传；前两个的对象参数是模板参数 | 无 | 报错，要写成这个类的引用（§6） |
| /6、[expr.prim.this] | 函数体里没有 `this` | 同 | fct6-no-this |
| /6、[expr.unary.op]/3 | `&C::f` 是普通函数指针，不能省 `&` | 同 | fct6-address、fct6-address-wrong |
| /6、[expr.prim.lambda.closure] | lambda 的显式对象参数 | 同 | fct6-lambdas、fct6-lambdas-wrong |
| /6 | 捕获了东西的 lambda，对象参数的类型要是它自己或派生类 | 同 | fct6-lambda-other-type：C++ 在调用的地方报，Kern 在 lambda 那里报 |
| /7 | 函数类型是返回类型、参数、`noexcept`、`const`、`&` 合起来的 | 同 | fct7-function-type-uses、fct7-function-type-wrong |
| /7、/8 | 带 `const`、`&` 的函数类型 | 异 | fct7-cv-function-type：没有指向成员函数的指针（§4.3） |
| /11 | 函数不能返回函数、数组 | 同 | fct7-function-type-wrong |
| /12 | 用函数类型的别名声明函数 | 异 | fct11-function-by-alias：要写出参数表（§4.3） |
| /17 | 参数和返回类型里不能定义类型 | 同 | fct13-types-defined-there |
| /1、/14 | `noexcept` | 异 | fct14-noexcept：所有函数都不抛异常（§6） |
| /18 | 参数的名字可以不写，不能重复 | 同 | fct17-parameter-names |
| /22 | 参数里的 `auto` | 同 | fct22-abbreviated、fct22-auto-inside |
| /22 | 全特化这样的模板 | 异 | 函数模板不能特化（§8.3） |
| /23～25 | 参数包 | 同 | fct23-packs、fct23-packs-wrong；`T(*...t)(int32_t)` 要给类型起别名（§3.1） |
| [dcl.fct.default]/1、2 | 省略的实参用默认值 | 同 | default1-example-1 |
| /3 | 不能给参数包默认值 | 同 | default3-order |
| /4 | 后面的参数也要有默认值，参数包除外 | 同 | default3-order、default3-pack-after |
| /4 | 默认值不能写两次 | 同 | default4-twice |
| /4、/6 | 后面的声明补上默认值 | 异 | default4-added-later：只写在第一个声明上（§6） |
| /5 | 默认值按初始化参数检查，名字在声明处查找 | 同 | default5-type、default1-example-1；数字之间的隐式转换见 §4.2 |
| /6 | 类模板的成员函数在类外定义时不能补默认值 | 不适用 | 还不能在类外定义 |
| /7 | 不能用局部变量 | 同 | default7-local-variable |
| /8 | 不能用 `this` | 同 | default8-this |
| /9 | 每次调用重新求值；不能用别的参数 | 同 | default9-parameter、default9-not-evaluated（审计中改的） |
| /9 | 不能用非静态成员 | 同 | default9-member（审计中改的） |
| /9 | 访问检查在声明处 | 同 | default9-access |
| /9 | 不是函数类型的一部分 | 同 | default9-function-pointer、default9-function-type |
| /10 | 虚函数按静态类型用默认值；覆盖的函数不继承 | 同 | default10-virtual、default10-not-inherited |
| /7 | 默认值里的 lambda | 无 | §6.1 |

## 留下的问题

- 转换运算符、`operator->`、`operator=` 的显式对象参数不能按值传，前两个也不能写成模板。
- `4 == n`，而 `operator==` 是 `n` 的成员、另一个参数是 `int32_t`：C++20 会把两边倒过来再找一次。审 [over.match.oper] 时做了，见 `over.match.md`。
- 默认实参里的 lambda 还没有。
