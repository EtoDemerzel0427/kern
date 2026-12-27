# [class] 审计（一）：类、类名、成员、成员函数

对照 N4950 的 11.1～11.4.3：[class.pre]、[class.prop]、[class.name]、[class.mem.general]、[class.mfct]、[class.mfct.non.static]，2026-12-23。做法见 `docs/audit-plan.md`。

对照程序在 `test/audit/class-general.kn`（Kern）和 `test/audit/Inputs/class-general.cpp`（C++）。手动对照：

```bash
python3 utils/audit.py --kernc "build/bin/kernc --no-cache" --cxx "clang++ -std=c++23" test/audit/class-general.kn
```

结果：153 个例子，Kern 和 clang 23 一致，或者不一致的地方标明了原因。

类别：**同** = 和 C++ 一样；**异** = 有意不同，spec 里写明了；**无** = 还没实现；**不适用** = Kern 没有这个语言特性。

## 审计中改的

该报错没报的：

- **和类同名的数据成员、成员函数**：`struct A { int32_t A = 1; A() {} };`、`struct B { int32_t B() { ... } };` 以前都接受。现在报错（mem20、mem21、mem-function-named-as-the-class-template）。
- **函数模板和类型、静态成员同名**：`struct A { using T = int32_t; template <typename U> U T(U); };` 以前不报（mem3-function-template-and-others）。检查成员重名的代码原来每种成员写一遍，漏的就是没写到的组合；现在只有一份。

报错位置或内容不对的：

- **类包含自己，中间隔着模板**：`struct B { std::array<B, 2> b; };` 的错误以前指到标准库 `array.kn` 里面，现在指到 `B` 的成员 `b`。`struct A { std::optional<A> a; };` 以前多报两条标准库里的 requires 子句，现在只报一条（mem15-contains-itself、mem15-optional-of-itself）。两个类互相包含时，每个类的错误在它自己的成员上。
- 说清楚了的：用别名定义成员函数、`struct A::B { ... };`、类里写 `int32_t A::f()`、函数里定义成员函数、`int32_t a(1);`、`int32_t a = 1, b = 2;`、`final final`、局部变量挡住类型时的 `struct Point p{};`（以前说"函数里的类还没实现"）、`f() volatile`（以前多报一条缺分号）。

## 有意和 C++ 不同的

- **没有声明顺序**，所以没有前置声明，也没有在外面定义的嵌套类（§2.2、§5.1）。
- **一个名字一个意思**：类和函数、成员类型和数据成员不能同名，也就不需要 `struct stat s;`（§3.1、§5.1）。
- **任何成员都不能和类同名**，不看有没有构造函数（§5.1）。
- **成员函数在类外定义时写类自己的名字**，不能写别名；模板和要推导返回类型的函数写在类里（§5.1、§6）。
- **`static_assert(sizeof(A) == 4)` 可以写在 `A` 里面**，类完整以后才检查；`static constexpr A zero{3};` 同理（§10、§5.1）。
- 声明了析构函数的类没有自动生成的拷贝（§5.4），所以 `std::is_trivially_copyable_v` 是 `false`，哪怕析构函数是 `= default` 的（prop1-private-destructor）。

## clang 和标准不同的

- 拷贝和移动全部删除的类不是可平凡拷贝的（[class.prop]/1.1 要求至少有一个没删除的）。Kern 照标准；clang 和 g++ 给 `true`（prop1-nothing-to-copy-with、prop1-more-kinds）。

## 逐条

### [class.pre]

| 条款 | 内容 | 类别 | 例子和说明 |
|---|---|---|---|
| /1 | 类由成员和基类组成，可以是空的 | 同 | pre1-objects |
| /2 | 类名在自己的定义里就能用 | 同 | pre2-name-inside-itself、pre2-injected-name-of-a-base、pre2-injected-name-of-a-template |
| /2 | 类名是它自己的成员，`B::A` | 异 | pre2-injected-name-qualified（§5.1）；指定基类的 `b.A::v` 同：pre2-injected-name-and-members |
| /3 | 定义已经声明的嵌套类 `struct A::B {}` | 异 | pre3-nested-defined-outside、pre3-nested-defined-outside-not-declared（§5.1） |
| /4 | `final` | 同 | pre4-final、pre4-final-virtual、pre4-final-union、pre4-final-twice、pre4-nested-final、pre4-final-in-a-template |
| /4 | `final` 在别处是普通名字 | 同 | pre4-final-is-a-name（`struct final f` 这种写法没有，§3.1） |
| /5 | 只能定义一次 | 同 | pre2-class-twice |
| 语法 | 分号、名字、`class` 和 `struct` 混用 | 同 | pre-semicolon、pre-no-name、pre-class-key-must-match |
| 语法 | 定义类的同时声明变量 | 异 | pre-object-after-the-class（§3.1） |
| [class.derived.general]/2 | 基类要完整 | 同 | pre1-base-is-itself、pre1-bases-in-a-circle |

### [class.prop]

| 条款 | 内容 | 类别 | 例子和说明 |
|---|---|---|---|
| /1 | 可平凡拷贝 | 同 | prop1-trivially-copyable、prop1-more-kinds、prop1-nothing-to-copy-with、prop1-private-destructor-with-copies；异：prop1-private-destructor（§5.4） |
| /2～6 | 标准布局、POD | 无 | 没有 `std::is_standard_layout_v`、`std::is_trivial_v`：prop3-standard-layout。布局本身和 clang 一样（§5.7） |
| [basic.compound]/4 | 对象和它的第一个成员地址相同 | 同 | prop3-first-member |

### [class.name]

| 条款 | 内容 | 类别 | 例子和说明 |
|---|---|---|---|
| /1 | 每个类是不同的类型 | 同 | name1-distinct-types、name1-distinct-types-wrong |
| /2 | 类名被同名的函数、变量挡住，用 `struct X` 找到 | 异 | name2-hidden-by-a-function、name2-hidden-by-a-local（§3.1） |
| /2、3 | 只声明不定义，`struct X* p` 顺便声明 | 异 | name2-forward、name2-only-declared、name3-elaborated-declares（§2.2） |
| /5 | 类的别名 | 同 | name5-alias-as-the-name；用别名定义成员函数：异，name5-alias-of-a-class（§5.1） |

### [class.mem.general]

| 条款 | 内容 | 类别 | 例子和说明 |
|---|---|---|---|
| /1 | 能有哪些成员 | 同 | mem1-kinds-of-members、mem-extra-semicolons、mem-access-label-alone、mem-access-label-without-colon；不带 `class` 的枚举：异，mem1-plain-enum-member（§4.6） |
| /3 | 成员不能声明两次 | 同 | mem3-data-member-twice、mem3-data-and-function、mem3-function-twice、mem3-function-differs-in-return、mem3-type-twice、mem3-same-alias-twice、mem3-function-and-alias、mem3-function-template-and-others |
| /3 | 类型和数据成员同名 | 异 | mem3-type-and-data（§5.1） |
| /4 | 友元不是成员 | 同 | mem3-friend-is-no-member |
| /6、7 | 函数体、默认实参、默认成员初始值里类是完整的 | 同 | mem6-complete-class-contexts、mem6-nested-class-in-context、mem6-incomplete-in-declarations |
| /7 | `static_assert`、静态常量里类是完整的 | 异 | mem6-incomplete-in-static-assert、mem-static-constexpr-of-its-own-class（§10、§5.1） |
| /8 | 默认成员初始值 | 同 | mem8-initializers、mem8-initializer-in-parentheses、mem8-auto-member、mem8-static-auto-member |
| /9 | `extern`、`thread_local` | 同 | mem9-extern、mem9-thread-local |
| /10 | `mutable` | 同 | mem10-mutable、mem10-mutable-reference、mem10-mutable-pointer-to-const |
| 语法 | 一条声明一个名字，不能不带名字 | 异 | mem-several-in-one、mem-names-nothing（§3.1） |
| /12～14 | `override`、`final`、`= 0` | 同 | mem12-virtual-specifiers、mem12-override-without-virtual、mem12-specifier-twice、mem12-specifier-outside、mem12-pure-and-override、mem12-static-virtual、mem12-const-after-override、mem13-pure-not-virtual、mem13-pure-other-number、mem13-pure-zero-spelled-otherwise、mem13-pure-with-a-body |
| /15 | 成员的类型要完整、不是抽象类 | 同 | mem15-contains-itself、mem15-contains-itself-by-way-of-another、mem15-optional-of-itself、mem15-vector-of-itself、mem15-array-of-unfinished、mem15-abstract-member、mem15-void-member |
| /18 | 指向成员的指针 | 异 | Kern 没有，见 `basic.types.md` |
| /19 | 后声明的成员地址更高，跨访问权限也是 | 同 | mem19-order-of-addresses |
| /20、21 | 成员不能和类同名 | 同 | mem20-named-as-the-class、mem21-data-named-as-the-class、mem-function-named-as-the-class-template、mem-members-of-an-enclosing-class-name、mem-base-class-member-named-as-derived |
| /21 | 没有构造函数时数据成员可以同名 | 异 | mem21-data-named-as-the-class-no-constructor（§5.1） |
| /26 | 公共开头部分：从 union 的另一个成员读 | 同 | mem26-common-initial-sequence |
| 语法 | requires 子句只能给模板里的函数 | 同 | mem-requires-on-a-plain-member、mem-requires-in-a-template |
| [class.access.nest] | 嵌套类能用外层类的私有成员，反过来不行 | 同 | mem-nested-uses-private-of-outer、mem-outer-uses-private-of-nested |

### [class.mfct]

| 条款 | 内容 | 类别 | 例子和说明 |
|---|---|---|---|
| /1 | 类外定义，要在类里声明过，只能定义一次 | 同 | mfct1-defined-outside、mfct1-not-declared-in-the-class、mfct1-defined-twice、mfct1-declared-again-outside、mfct-nested-class、mfct-operators-outside、mfct-overloads-outside、mfct-parameter-spelled-otherwise |
| /1 | 用了没有定义 | 同 | mfct1-never-defined（C++ 到链接才报）、mfct1-never-defined-not-used |
| /1 | `inline` | 不适用 | mfct2-inline（§1） |
| /1 | 不能在别处定义、不是成员函数 | 同 | mfct-inside-a-class、mfct-inside-its-class-with-the-name、mfct-inside-a-function、mfct-data-member-outside、mfct-friend-outside、mfct-member-of-an-enum、mfct-member-of-nothing |
| /1 | 模板写在类外 | 异 | mfct-template-outside、mfct-of-a-template-outside（§5.1） |
| /1 | 推导返回类型的函数写在类外 | 异 | mfct-auto-return-outside（§5.1、§6）；mfct-auto-in-the-class-only |
| /1 | `static`、`virtual` 只写在类里；`constexpr` 两边都写 | 同 | mfct-specifiers-outside、mfct-constexpr-outside、mfct-constexpr-in-one-place |
| [dcl.fct.default]/6 | 类外的定义加默认实参 | 异 | mfct-default-argument-outside（§6）；两边都写：同，mfct-default-argument-in-both |
| /3 | 成员函数里的 `static` 变量所有对象共用 | 同 | mfct3-static-local-shared |
| /4 | 用函数类型的别名声明 | 异 | mfct4-declared-by-an-alias、mem15-function-type-member（§6） |
| /5 | 函数名后面的名字在类里查找，前面的不在 | 同 | mfct-example-1、mfct5-names-in-the-signature、mfct5-return-type-in-front、mfct-type-in-front-is-qualified、mfct-outside-uses-private |

### [class.mfct.non.static]

| 条款 | 内容 | 类别 | 例子和说明 |
|---|---|---|---|
| /1 | 在本类和派生类的对象上调用 | 同 | nonstatic1-on-a-derived-object、nonstatic1-on-another-class、nonstatic-call-without-object |
| /2 | 直接写成员名就是 `(*this).` | 同 | nonstatic2-names-are-members-of-this、nonstatic2-shadowed-by-a-parameter、nonstatic-return-star-this、nonstatic-this-is-no-lvalue |
| /3、[dcl.fct]/8 | `const`、引用限定 | 同 | nonstatic3-const、nonstatic3-const-wrong、nonstatic3-ref-qualifiers、nonstatic3-ref-qualifier-on-some、nonstatic-const-in-the-middle、nonstatic-hides-by-const-overload-return、nonstatic-const-write-through-const-access、nonstatic-pointer-member-of-const |
| /3 | `volatile` | 不适用 | nonstatic3-volatile（§1） |
| /3 | 显式对象参数 | 同 | nonstatic-explicit-object、nonstatic-explicit-object-wrong |
| [class.static.mfct] | 通过空指针调用静态成员函数 | 同 | nonstatic-through-null |

## 还没有的

- `std::is_standard_layout_v`、`std::is_trivial_v` 没有（`lib.support.md`）。
- 函数里的类留到审 [class.local] 时，就在这一章后面。
