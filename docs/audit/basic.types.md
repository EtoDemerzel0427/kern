# [basic] 审计（二）：内存、对象、存储期、对齐、临时对象、类型

对照 N4950 的 6.7～6.8：[basic.memobj]（[intro.memory]、[intro.object]、[basic.indet]、[basic.stc]、[basic.align]、[class.temporary]）和 [basic.types]（[basic.types.general]、[basic.fundamental]、[basic.extended.fp]、[basic.compound]、[basic.type.qualifier]、[conv.rank]），2026-12-21。[basic.life] 已经单独审过（`docs/audit/basic.life.md`），这里不重复。做法见 `docs/audit-plan.md`。

对照程序在 `test/audit/basic-types.kn`（Kern）和 `test/audit/Inputs/basic-types.cpp`（C++）。审计中改的报错另有测试 `test/parse/cxx-types.kn`。手动对照：

```bash
python3 utils/audit.py --kernc "build/bin/kernc --no-cache" --cxx "clang++ -std=c++23" test/audit/basic-types.kn
```

结果：63 个例子，Kern 和 clang 23 一致，或者不一致的地方标明了原因。

类别：**同** = 和 C++ 一样；**异** = 有意不同，spec 里写明了；**无** = 还没实现；**不适用** = Kern 没有这个语言特性。

这两节大多是对实现的要求（宽度、对齐、布局），Kern 按 clang 在同一平台上的结果来做（spec §5.7，`test/codegen/run-layout.kn` 逐个类对照），所以对照程序主要看两件事：程序能看到的结果（`sizeof`、地址、析构的顺序）是否相同；C++ 写法在 Kern 里没有时，报错是否清楚、是否只报一条。

## 审计中改的

**C++ 合法、Kern 以前错了的：**

- `int32_t**` 转不成 `const int32_t* const*`：以前只看最外一层指针加没加 `const`，下面的层要求类型完全相同。现在按 [conv.qual] 的规则逐层看，加 `const` 的那层上面（最外层除外）都得是 `const`，和 clang 的结果逐个相同（spec §4.3）。

**以前一个错报成好几条的**（现在一条，并说出该写什么，之后照常检查）：

- `unsigned long long`、`signed char`、`short int`、`long double`、`unsigned` 这些 C++ 的类型写法：以前每个词一条错，再加"未知类型"和语法错，三四条。现在几个词合起来读成 Kern 里同宽的类型（`uint64_t`、`int8_t`、`int16_t`、`double`、`uint32_t`），报一条错（spec §4.1）。
- `std::size_t`、`std::int32_t`、`std::nullptr_t`：以前报"`std::` 后面要一个名字"，接着一串错。现在报一条，说明这是内建类型，不带 `std::`（spec §4.1）。
- 位域 `uint32_t a : 3;`：以前两条语法错。现在一条，成员按整个类型保留（spec §4.6）。
- 成员指针 `int32_t S::* p`：以前三条语法错。现在一条，建议改用接受对象的 lambda（spec §4.3）。
- `operator delete`：以前报"`operator` 后面要一个运算符"。现在说明 Kern 用 `std::deallocate`。`operator new` 以前在关键字的报错之后还多一条，去掉了。

## 规则表

### [intro.memory]、[intro.object]

| 条款 | 规则 | 类别 | 例子 / spec |
|---|---|---|---|
| [intro.memory]/1 | 字节是存储的单位，`char` 占一个字节 | 同 | mem1-byte-is-eight-bits；8 位（§4.1） |
| [intro.memory]/3～5 | 内存位置；相邻的位域共用一个 | 不适用 | 没有位域：mem3-bit-field（§4.6）。数据竞争的规则等有了线程再审 |
| [intro.object]/1、2 | 对象由定义、`new`、隐式创建产生；子对象：成员、基类、元素 | 同（`new` 异） | obj2-subobjects-inside-the-object；没有 `new`，用 `std::construct_at`（§11） |
| [intro.object]/3、4 | `unsigned char` / `std::byte` 数组为别的对象提供存储 | 无 | 没有 `std::byte`，也没有 `alignas` 来对齐这样的数组；`std::allocate` 拿到的内存代替 |
| [intro.object]/5、6 | 完整对象、最派生类 | 同 | 虚函数调用和 `dynamic_cast` 按最派生类（§5.7） |
| [intro.object]/7、8 | 基类和 `[[no_unique_address]]` 成员可以不占空间；别的对象大小不为零 | 同 | obj8-empty-class-has-size-one、obj8-empty-base-takes-no-space、obj8-no-unique-address |
| [intro.object]/9 | 生命期重叠的两个对象地址不同，除非一个套在另一个里，或者是不同类型的零大小子对象 | 同 | obj9-two-objects-of-one-type-differ、obj9-distinct-complete-objects |
| [intro.object]/10～13 | 隐式创建对象（`malloc`、`memcpy`、`unsigned char` 数组） | 同（编译期） | 编译期没有隐式创建，和 clang 一样报错：obj10-allocated-storage-needs-an-object。运行时 Kern 不检查，用法上要先 `construct_at`（§11） |

### [basic.indet]

| 条款 | 规则 | 类别 | 例子 / spec |
|---|---|---|---|
| /1 | 不初始化的自动变量的值不确定 | 异 | 标量、没有默认值的成员必须初始化：indet1-scalar-without-initializer、indet1-member-without-initializer（§3.2） |
| /2 | 读不确定的值是未定义行为，`unsigned char` 例外 | 异 | 写不出不确定的值；`std::allocate` 来的内存在编译期读报错（obj10），运行时是 UB（§11）。`std::bit_cast` 读填充字节的规则见 §4.2 |

### [basic.stc]

| 条款 | 规则 | 类别 | 例子 / spec |
|---|---|---|---|
| [basic.stc.general]/1～3 | 四种存储期；引用也有存储期 | 同（线程存储期无） | 下面各条 |
| [basic.stc.general]/4 | 存储期结束后指向它的指针失效 | 同 | 编译期报错（`docs/audit/basic.life.md`） |
| [basic.stc.static]/1 | 命名空间作用域和 `static` 变量 | 异 | 命名空间作用域的变量是 `constexpr` 或 `constinit`（§3.3）；函数里的 `static` 变量第一次经过时初始化，和 C++ 一样：stc-static-local-initialized-once |
| [basic.stc.static]/2 | 有副作用的静态变量不能因为没用到而去掉 | 同 | stc-static-destroyed-at-exit |
| [basic.stc.thread] | `thread_local` | 无 | stc-thread-local（§1） |
| [basic.stc.auto]/1、3 | 自动变量活到块结束；有副作用的不能提前去掉 | 同 | stc-automatic-destroyed-in-reverse |
| [basic.stc.dynamic]/1、2 | `new`、`delete`；全局分配函数 | 异 | stc-dynamic-storage：`std::allocate`、`std::construct_at`、`std::destroy_at`、`std::deallocate`（§11） |
| [basic.stc.dynamic.allocation]、[basic.stc.dynamic.deallocation] | 替换全局的 `operator new`、`operator delete`，类自己的分配函数 | 异 | stc-replace-operator-new、stc-replace-operator-delete（§11：链接期替换 `__kern_alloc`，或者给类型一个分配器参数） |
| [basic.stc.inherit] | 子对象的存储期跟随完整对象 | 同 | 成员和基类随对象析构（§5.3） |

### [basic.align]

| 条款 | 规则 | 类别 | 例子 / spec |
|---|---|---|---|
| /1、6 | 每个类型有对齐要求，`alignof` 能问 | 同 | align1-fundamental-alignments；类的布局和 clang 相同（§5.7） |
| /2 | 基本对齐，`alignof(std::max_align_t)` | 无 | 没有 `std::max_align_t`；`alignof(表达式)` 也还没有（§7.1） |
| /3、9 | 扩展对齐，`alignas` | 无 | align-alignas（§1） |
| /4、5、7、8 | 对齐是 2 的幂、可以比较 | 同 | 由 LLVM 的数据布局决定 |

### [class.temporary]

| 条款 | 规则 | 类别 | 例子 / spec |
|---|---|---|---|
| /1～3 | 什么时候产生临时对象；按值传、返回能平凡拷贝的类时可以多一个 | 同 | 调用约定和 clang 相同（§15） |
| /4 | 临时对象在完整表达式结束时析构 | 同 | temp4-destroyed-at-end-of-full-expression |
| /5 | 数组元素拷贝时默认实参里的临时对象 | 不适用 | 没有 C 数组 |
| /6.1、6.2、6.4、6.7 | 绑定到引用的临时对象活到引用结束，经过括号、成员访问、条件表达式 | 同 | temp6-reference-extends-lifetime、temp6-member-of-temporary-extends-whole、temp6-extended-through-parentheses-and-conditional |
| /6 注 6 | 引用成员绑定的临时对象一起延长 | 同 | temp6-extended-through-parentheses-and-conditional；嵌套的情况 Kern 和 gcc 一样延长（§4.4） |
| /6.3、6.5、6.8 | 经过内建数组下标、`.*`、逗号 | 不适用 | 没有 C 数组、成员指针、逗号运算符 |
| /6 | `static` 引用绑到的临时对象，它的引用成员又绑到临时值 | 无 | temp6-static-reference-to-object-with-reference-member：报错（审 [expr.post] 时改的，以前不报错，读到已经结束的值） |
| /6.6 | 经过 `static_cast` 等转换 | 同 | temp6-extended-through-cast（审 [expr.post] 时改的） |
| /6.9 | 绑定到引用参数的临时对象活到调用所在的完整表达式结束 | 同 | temp6-reference-parameter-until-end-of-call |
| /6.10 | `return` 里绑定到返回的引用的临时对象不延长 | 异 | temp6-returned-temporary-not-extended：Kern 报错（§4.4），C++26 也改成了错误（P2748） |
| /6.11 | `new` 的初始值里的临时对象 | 不适用 | 没有 `new` |
| /7 | range-for 初始值里的临时对象活到循环结束（C++23） | 同 | temp7-range-for-initializer（§7.2） |
| /8、9 | 析构顺序：和创建相反 | 同 | temp8-reverse-order-of-construction |

### [basic.types.general]

| 条款 | 规则 | 类别 | 例子 / spec |
|---|---|---|---|
| /2、3 | 能平凡拷贝的类型，拷贝字节就是拷贝值 | 同 | types2-copy-bytes-of-trivially-copyable、types2-user-copy-is-not-trivial；`std::bit_cast`（§4.2） |
| /4 | 对象表示和值表示，填充 | 同 | types4-padding |
| /5～7 | 不完整类型：声明了没定义的类、`void` | 异（类）、同（`void`） | 没有前置声明：types5-incomplete-class（§2.2）；types5-void-cannot-be-completed、types5-variable-of-type-void |
| /8、9 | 对象类型、标量类型、能平凡拷贝的类型的分类 | 同 | `std::is_trivially_copyable_v`（§8.4） |
| /10 | 字面类型：`constexpr` 变量需要 | 同 | types10-literal-type-for-constexpr |
| /11 | 布局兼容的类型 | 无 | 没有 `std::is_layout_compatible`；读 union 不活跃的成员是 UB（§4.6） |

### [basic.fundamental]、[basic.extended.fp]

| 条款 | 规则 | 类别 | 例子 / spec |
|---|---|---|---|
| /1～4 | 标准整数类型 `int`、`long` 等，宽度只给下限 | 异 | 只有定宽的名字：fund-fixed-widths、fund-int-and-long；C++ 的写法报一条错（§4.1） |
| [cstdint.syn]（相关） | `std::int32_t`、`std::size_t` | 异 | fund-std-qualified-fixed-width（§4.1） |
| /2、5 | 无符号运算模 2^N | 同，但没有整数提升 | fund2-unsigned-arithmetic-wraps：`uint8_t + uint8_t` 是 `uint8_t`（§4.2） |
| /4（及 [expr.pre]/4） | 有符号溢出是 UB，不是常量 | 异 | fund4-signed-overflow-in-constant：补码回绕（§4.2） |
| /7 | `char`、`signed char`、`unsigned char` 是三个类型 | 同 | fund7-character-types-are-distinct；`char` 不能做算术：fund7-char-arithmetic（§4.1） |
| /8、9 | `wchar_t`、`char8_t`、`char16_t`、`char32_t` | 异 | fund8-wide-character-types（§4.1） |
| /10 | `bool` 的表示；提升成 `int` | 同（表示）、异（转换） | fund10-bool-is-not-an-integer（§4.2） |
| /12 | `float`、`double`、`long double` | 同，Kern 保证 IEEE 754 | fund12-double-is-ieee；`long double`：fund12-long-double（§4.1） |
| /14 | `void`；表达式可以转成 `void` | 同 | fund14-discarded-void-expression |
| /15 | `nullptr_t` 能转成任何指针，大小同指针 | 同 | fund15-nullptr-type；Kern 里叫 `nullptr_t`，不带 `std::`（§4.1） |
| [basic.extended.fp] | 可选的 `float16_t` 等 | 同（都没有） | extfp-float16：标准允许不提供，libc++ 也没有 |

### [basic.compound]

| 条款 | 规则 | 类别 | 例子 / spec |
|---|---|---|---|
| /1 | 数组、函数、指针、引用、类、union、枚举、成员指针 | 同；C 数组、成员指针异 | `std::array`（§4.5）；comp1-pointer-to-member（§4.3） |
| /3 | 指针的值：指向对象、过尾、空、无效 | 同 | comp-pointer-past-the-end |
| /4 | 指针可互转：对象和它的第一个成员、union 和它的成员 | 同 | comp4-object-and-first-member、comp4-union-and-member；按别的类型读写守严格别名（§11） |
| /5 | 经由指针能到达的字节 | 同 | 编译期越界报错（§10） |
| /6 | `void*` 能放任何对象指针 | 同 | comp6-void-pointer-round-trip；函数指针不能转成 `void*`（§4.3） |

### [basic.type.qualifier]、[conv.rank]

| 条款 | 规则 | 类别 | 例子 / spec |
|---|---|---|---|
| [basic.type.qualifier]/1 | `const` 对象不能改 | 同 | cv1-const-object |
| [basic.type.qualifier]/1 | `volatile` | 异 | cv1-volatile：`std::volatile_load`、`std::volatile_store`（§1） |
| [basic.type.qualifier]/2、3 | 数组的元素是 `const` 时数组也是 | 同 | cv3-const-array-elements |
| [basic.type.qualifier]/5 | cv 的偏序：只能加 `const` | 同 | cv5-adding-const-through-a-pointer、cv5-const-below-a-const-level（§4.3） |
| [conv.rank] | 整数、浮点的转换等级，决定通常算术转换 | 异 | 两个操作数必须同类型，隐式转换只有无损拓宽：rank-mixed-widths、rank-signed-and-unsigned-compare（§4.2） |
