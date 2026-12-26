# [over] 审计（一）：重载决议

对照 N4950 的 12.1 [over.pre] 和 12.2 [over.match]，2026-12-25。12.2.2.9 [over.match.class.deduct]（省略类模板的实参）和 12.3～12.6 是下一块。做法见 `docs/audit-plan.md`。

对照程序在 `test/audit/over-match.kn`（Kern）和 `test/audit/Inputs/over-match.cpp`（C++）。手动对照：

```bash
python3 utils/audit.py --kernc "build/bin/kernc --no-cache" --cxx "clang++ -std=c++23" test/audit/over-match.kn
```

结果：201 个例子，Kern 和 clang 23 一致，或者不一致的地方标明了原因。

类别：**同** = 和 C++ 一样；**异** = 有意不同，spec 里写明了；**无** = 还没实现；**不适用** = Kern 没有这个语言特性。

## 审计中改的

- **倒过来的 `==` 和 `<=>`**（[over.match.oper]/3.4，§5.6）：`3 == d`、`2 < d` 现在能用 `d` 的 `operator==(int32_t)`、`operator<=>(int32_t)`。以前要另写一个非成员函数。
- **`f(T)` 和 `f(const T&)` 之间悄悄选了前者**（rank-value-and-ref、rank-ctor-value-and-ref、rank-template-value-constref）。"加了 `const`"以前算比精确匹配低一级，跟按值的参数比也起作用；标准里它只在两个引用之间比。现在报歧义。
- **`T&&` 和 `const T&&`、`void*` 和 `const void*`、指向基类的 `A*` 和 `const A*`、`int32_t* const*` 和 `const int32_t* const*`**：以前报歧义，现在选 `const` 少的（rank-ref-kinds、rank-void-pointer、rank-base-of-pointer-const、rank-pointer-pointer-const）。
- **`T*` 变成 `const T*` 是精确匹配**：以前算一次转换，和 `void*`、基类指针比时误报歧义（rank-const-pointer-and-void、rank-const-pointer-and-base）。
- **经过同一个转换函数时，比第二步**（ics-same-user-conversion-second、ics-same-user-conversion-second-ref、conv-derived-choices）：以前报歧义。
- **转换运算符给出派生类，绑到基类的引用上**（[over.match.ref]，ics-user-conversion-to-derived、conv-derived-ref-binds-direct）：以前不行。
- **基类的成员运算符用在派生类对象上**，对象算一次"转成基类"（op-base-member-and-free）：以前算精确匹配，和接受派生类的非成员函数比时误报歧义。
- **`f<>(x)` 只在模板里选**（best-not-template、fn-explicit-empty-args）：以前空的尖括号等于没写，会选到普通函数。
- **`(&f)(x)`，`f` 有重载**（call-addressed、addr-static-members）：以前要先给指针一个类型。
- **枚举和别的类型比大小**（op-enum-order-other-type）：写了 `operator<=>(E, int32_t)` 也用不上，`e < 2` 直接报错。

## 有意和 C++ 不同的

- **没有整数提升**，也没有整数和浮点之间的转换（§4.2、§6）：rank-widening-nearest 在 Kern 里有歧义；rank-widening-choice、obj-call 在 C++ 里有歧义，Kern 里只有一个能接受。
- **操作数不会为了内建运算符而转换**（§5.6）：op-builtin-for-class-conversion。写一个转换运算符，不等于同时给这个类全部的算术和比较。前面几章留下的"到审 [over] 时再看"的那几条（一元、二元、`?:`、`*lambda`）都按这一条定下来，不做。
- **对象只通过 `operator()` 调用**（§5.6）：obj-surrogate。C++ 里能转成函数指针的对象可以直接调用。
- **拿不准时照写的来**（§5.6）：倒过来的候选只会多找到函数，不会带来歧义。op-reversed-nonconst-member、op-reversed-doubt-written 在标准里有歧义，clang 收下并警告。
- **从左到右求值**（§7.1）：op-reversed-order-evaluation、rev-destruction-order。标准没有定 `==` 两边的先后，clang 倒过来调用时先算右边。
- `==` 只返回 `bool`、`<=>` 只返回两种 ordering（§5.6）：op-rewritten-returns-nonbool、op-order-returns-int。枚举自带的 `==` 不能改（§4.6）：op-enum-equal-replaced。
- `{...}` 不写类型时只能做初始值（§3.2）：op-assign-braces、list-init-argument，所以 [over.ics.list] 基本用不上。`T{{...}}` 是列表、`T{...}` 是构造函数：list-init-overload。
- 不会只拷贝基类的那部分（§5.7）：conv-derived-by-value。
- 字符串字面量是 `std::string_view`（§4.5）：rank-string-literal、rank-string-and-view。

## 逐条

| 条目 | 规则 | 类别 | 例子和说明 |
|---|---|---|---|
| [over.pre] | 同名、参数不同的函数 | 同 | call-ordinary；哪些能同时声明见 `dcl.decl.md`、`class.static.md` |
| [over.match.funcs.general]/2～5 | 对象是一个隐含的参数；静态函数的对象不参加比较 | 同 | call-static-and-not、call-static-ambiguous-object、rank-member-ref-qualifiers |
| /4 | using 声明带来的成员算派生类的 | 同 | op-using-member-and-free |
| /4 | 继承来的成员，对象转成基类 | 同 | op-base-member-and-free、op-explicit-object-base、op-reversed-derived |
| /7 | 函数模板先推导，再一起选 | 同 | best-not-template、best-more-specialized、viable-pack-and-fixed |
| [over.call.func] | 普通的名字、加括号的名字；成员遮住外面的函数；`this` 的 `const` | 同 | call-parenthesized、call-hidden-by-block、call-member-hides-function、call-member-implicit-this-const |
| [over.match.call.general]/3 | `&f` 当被调用的函数 | 同 | call-addressed、call-addressed-single、addr-static-members、addr-overloaded-variadic、addr-overloaded-none |
| [over.call.object]/1 | 对象的 `operator()` | 同 | obj-call、obj-lambda-captureless、obj-surrogate-and-operator |
| /2 | 能转成函数指针的对象 | 异 | obj-surrogate；写出转换：obj-surrogate-explicit |
| [over.match.oper]/2 | 操作数的求值顺序 | 同 | 见 `basic.exec.md`；`==`：op-reversed-order-evaluation |
| /3.1、/3.2 | 成员和非成员候选；块里的声明、成员的名字不影响 | 同 | op-member-and-free、op-member-and-free-ambiguous、op-member-nonconst-and-free、op-block-declaration-ignored、op-named-in-member |
| /3.2 | 左操作数不会为了成员运算符而转换 | 同 | op-left-member-no-conversion |
| /3.2 | 只有枚举时，非成员函数的参数里要有这个枚举 | 同 | op-enum-overload、op-enum-equal-reversed、op-enum-order-other-type；Kern 里运算符函数只能写在它的类型所在的模块 |
| /3.3 | 内建运算符当候选 | 异 | op-builtin-for-class-conversion；op-overload-conversion-beats-builtin |
| /3.4.1 | `<`、`<=`、`>`、`>=` 用 `<=>` | 同 | op-reversed-order-member、rev-ordering-lt-both、op-less-ordering-used-by-equal |
| /3.4.2 | `!=` 用 `==` | 同 | op-reversed-equal-member、op-reversed-equal-free |
| /3.4.3、/3.4.4 | 倒过来的 `<=>` 和 `==` | 同 | op-reversed-*、rev-*。成员、友元、非成员、模板、继承、虚函数、显式对象、`constexpr`、concept 里都有 |
| /4 | 同时有 `operator!=` 时，`==` 不倒过来 | 不适用 | `!=` 不能重载 |
| /8 | `a <=> b` 倒过来时结果是 `0 <=> (b <=> a)` | 同 | op-reversed-order-member、op-reversed-order-partial（NaN）、rev-order-template |
| /9 | `!=` 要求 `==` 返回 `bool` | 异 | 声明时就要求：op-rewritten-returns-nonbool |
| /10 | `->` 的结果再用 `->` | 同 | op-arrow-chain |
| /11 | 没有内建含义的 `,`、`&`、`->` | 同 | op-address-and-comma |
| /12 | 别的运算符不倒过来 | 同 | op-reversed-not-others |
| [over.match.ctor] | `T{...}` 看所有构造函数，`T x = v` 只看 `implicit` 的 | 同 | ctor-direct-explicit、ctor-copy-init-skips-explicit、ctor-overload-most |
| [over.match.copy]、[over.match.conv] | 构造函数和转换运算符一起选；`const`、`&`、`&&`；直接初始化时才看不带 `implicit` 的 | 同 | copy-init-*、conv-const-object、conv-ref-qualified、conv-explicit-direct、best-user-conversion-result；窄化：best-user-conversion-result-2 |
| [over.match.ref] | 引用先直接绑到转换给出的对象上 | 同 | ref-init-*、conv-derived-* |
| [over.match.list] | 先看列表构造函数，再看别的；空的用默认构造函数 | 同 | list-init-empty-default、list-init-falls-to-others；list-init-overload（异） |
| [over.match.viable] | 个数、默认实参、约束、能不能转换 | 同 | viable-*；`...` 只有 C 函数有 |
| [over.match.best.general]/2.1 | 每个实参都不差，有一个更好 | 同 | best-one-better、best-each-argument、rank-two-args-value-ref、rank-two-args-const-worse |
| /2.2 | 用转换函数初始化时，比结果的转换 | 同 | best-user-conversion-result、rank-conversion-functions-const-pointer |
| /2.4、/2.5 | 不是模板的优先，更特殊的模板优先 | 同 | best-not-template、best-template-better-conversion、best-more-specialized、rank-template-*、rank-function-value-template-ref |
| /2.6 | 约束更强的优先 | 同 | best-more-constrained、best-more-constrained-member、best-constrained-unordered、best-constrained-different-params |
| /2.7 | 派生类的构造函数优先于继承来的 | 同 | ctor-inherited-tie；见 `class.init.md` |
| /2.8、/2.9 | 照写的优先于倒过来的 | 同 | op-written-better-than-reversed、op-reversed-better-conversion、op-reversed-when-in-doubt、rev-template-and-function、rev-two-templates |
| /4 | 默认实参不同的两个声明 | 不适用 | 默认值只写在第一个声明上 |
| [over.best.ics.general] | 按引用绑到派生类是一次转换；一次最多一个用户定义转换；有歧义的转换算用户定义的 | 同 | ics-*、rank-same-constructor-two-bases |
| [over.ics.scs] | 三级：精确、提升、转换 | 异 | 没有提升：rank-widening-nearest |
| [over.ics.ref]、[over.ics.user] | 引用、用户定义转换 | 同 | viable-nonconst-ref-*、ics-user-over-ellipsis、ics-standard-over-user |
| [over.ics.ellipsis] | `...` 最差 | 不适用 | 只有 C 函数有 `...`，而 C 函数不能重载 |
| [over.ics.list] | `{...}` 当实参 | 异 | list-init-argument |
| [over.ics.rank]/3.2.3 | `T&&` 优先于 `const T&` | 同 | rank-ref-kinds、rank-binding-const-temporary-widened；没有 `&`、`&&` 的成员函数不比：rank-explicit-object-vs-implicit |
| /3.2.4 | 函数的引用 | 不适用 | 没有函数的引用；函数指针：rank-ref-to-function-pointer |
| /3.2.5 | 指针加的 `const` 少的好 | 同 | rank-pointer-const、rank-pointer-pointer-const、rank-pointer-const-ref、rank-const-pointer-*；`nullptr` 不比：rank-nullptr-two-pointers |
| /3.2.6 | 引用的 `const` 少的好 | 同 | rank-ref-kinds、best-more-specialized |
| /3.3 | 同一个转换函数，比第二步 | 同 | ics-same-user-conversion-*；不同的函数：ics-user-conversions-ambiguous、ics-one-constructor-two-classes-base |
| /4.1 | 不把指针转成 `bool` 的好 | 不适用 | 指针不转成 `bool` |
| /4.4 | 近的基类好，基类比 `void*` 好 | 同 | best-ambiguous-base-pointers、ics-base-by-value-is-conversion、rank-pointer-to-derived-chain |
| | 选中的函数被删除、是私有的 | 同 | deleted-chosen、private-chosen、op-reversed-deleted、op-reversed-access |

## 留下的问题

- 实参是有重载的函数名、候选不止一个时（rank-overloaded-function-name），Kern 还不会按参数类型挑。下一块审 [over.over] 时做。
- 省略类模板的实参时有几个构造函数能推导，Kern 不在它们之间选。下一块审 [over.match.class.deduct] 时做。
