# [basic] 审计（一）：名字、声明、作用域、查找、链接

对照 N4950 的 6.1～6.6（[basic.pre]、[basic.def]、[basic.def.odr]、[basic.scope]、[basic.lookup]、[basic.link]），2026-12-21。做法见 `docs/audit-plan.md`。第 6 章分三块审：这一块；6.7～6.8（对象、存储期、类型，[basic.life] 已经单独审过）；6.9（程序的执行、开始和结束）。

对照程序在 `test/audit/basic-names.kn`（Kern）和 `test/audit/Inputs/basic-names.cpp`（C++）。审计中修的规则另有测试：`test/sema/names-and-scopes.kn`，跨模块的 `test/modules/undefined-functions.kn`。手动对照：

```bash
python3 utils/audit.py --kernc "build/bin/kernc --no-cache" --cxx "clang++ -std=c++23" test/audit/basic-names.kn
```

结果：58 个例子，Kern 和 clang 23 一致，或者不一致的地方标明了原因。标成 clang-differs 的那个，g++ 16 和 Kern 一样报错。

要几个模块才能对照的规则（导入、导出、链接、按实参查找）不在这个文件里，测试在 `test/modules/`，表里写出是哪个。

类别：**同** = 和 C++ 一样；**异** = 有意不同，spec 里写明了；**无** = 还没实现；**不适用** = Kern 没有这个语言特性。

## 审计中改的

**同一段代码，Kern 和 C++ 意思不同**（改成报错）：

- `int32_t x = x;`，外面还有一个 `x`：C++ 里初始值中的 `x` 已经是新变量（读它是未定义行为），Kern 以前读的是外面那个。现在报错（spec §3.2）。
- 类外有类型 `T`，类里先用 `T`、后声明成员别名 `T`：C++ 在那里是外面的 `T`（g++ 报错，clang 照用），Kern 一律是成员。现在报错（spec §4.7）。

**C++ 合法、Kern 以前错了的：**

- 类里定义的友元函数，实参写成 `S{4}`（花括号前写了类型）时找不到：按实参找友元时把所有花括号列表都当成"类型取自参数"，跳过了。现在只跳过没写类型的 `{...}`。
- 局部变量 `S` 和类 `S` 同名时，`S::make()`、`S::E e` 找不到类：解析器和语义分析都让局部变量挡住了 `::` 前面的类。C++ 里 `::` 前面只找类型和命名空间。`S::E e = ...;` 以前还会被悄悄丢掉，不报错。

**以前不报错、现在报错的：**

- 声明了、用到了、却从没定义的函数：以前到链接时才失败，报的是改编过的符号名。现在检查完模块就报，指出用到的地方和声明（spec §6）。不是纯虚函数的虚函数没定义也报。`test/codegen/ir-lifetimes.kn` 以前靠一个只声明的函数造出不透明的调用，补上了定义。
- `for` 的循环体、range-for 的循环体、`if` 的分支重新声明这条语句自己的变量（spec §7.2）。
- lambda 的捕获和参数同名（spec §6.1）。
- 模板里的成员、参数、局部变量和模板参数同名（spec §8.1）。
- concept 的定义里用到自己：以前到用的时候才报"超过 512 层"，现在在定义处报（spec §8.7）。
- 命名空间作用域里函数和变量同名时，报错的位置以前是先被处理的那个，可能是写在前面的；现在是写在后面的那个，和 clang 一样。

**以前报错、但一个错报成好几条的**（现在每处一条，名字照样声明）：

- 命名空间作用域的 `static` 函数：以前整个声明丢掉，后面每次调用都报"未声明"。
- `static inline int32_t n = 4;`、`inline int32_t f()`、`explicit S(...)`、`volatile`、`register`、`thread_local`：以前把这个词当成类型名，再连带报错。现在报一条，当作没写（spec §1）。
- `static int32_t n;`（没写 `constinit`）：以前当成普通成员，用 `S::n` 又报"每个对象都有的成员"。现在按 `static constinit` 继续。类外的 `int32_t S::n = 3;` 报错时说明值写在类里。
- 函数里的 `int32_t g(int32_t);`、`P p();`：以前报"不是有效的初始化"加一条语法错。现在说明 C++ 把它读成函数声明（spec §3.1、§13）。
- `auto [a, b] = p;`：以前报"需要变量名"，后面每用一次 `a`、`b` 报一次未声明。现在报一条"还没实现"（spec §3.1）。
- `if (bool b = f())`、`while (T x = next())`：以前两三条语法错。现在一条，并给出 Kern 的写法（spec §7.1、§13）。

## 规则表

### [basic.pre]、[basic.def]

| 条款 | 规则 | 类别 | 例子 / spec |
|---|---|---|---|
| [basic.pre]/3～9 | 实体、名字、声明引入名字，名字相同的判定 | 同 | 下面各条 |
| [basic.pre]/5 | 引入名字的声明种类 | 同；结构化绑定无 | pdecl10-structured-binding（§3.1）；异常声明不适用（§9） |
| [basic.def]/2.1 | 没有函数体的函数声明不是定义 | 同 | def2-declaration-then-definition |
| [basic.def]/2.2 | `extern` 变量声明 | 不适用 | 没有 `extern` 变量；`extern "C"` 只用于函数（§12） |
| [basic.def]/2.3、2.4 | 类里的静态数据成员只是声明，类外定义 | 异 | def2-static-member-defined-outside；值写在类里：def2-static-constinit-member（§5.1） |
| [basic.def]/2.3 | `static inline` 数据成员 | 异 | def2-inline-static-member（§1、§5.1） |
| [basic.def]/2.5、2.6 | 类的前置声明 `struct S;`、不透明的枚举声明 `enum class E;` | 异 | 声明不分先后（§2.2），写了报错并说明不需要 |
| [basic.def]/3 | 隐式定义的特殊成员 | 异 | 规则见 §5.4 |
| [basic.def]/5 | 对象的类型不能是不完整类型、抽象类 | 同 | def5-object-of-abstract-class、def5-class-contains-itself |

### [basic.def.odr]

| 条款 | 规则 | 类别 | 例子 / spec |
|---|---|---|---|
| /2 | 一个翻译单元里一个东西只能定义一次 | 同 | odr2-function-twice、odr2-class-twice、odr2-variable-twice |
| /3～9 | 潜在求值、odr-use | 同 | odr11-unevaluated-needs-no-definition、odr5-* |
| /5.2 | 读常量的值不算 odr-use（lambda 不用捕获） | 同 | odr5-lambda-reads-constant-without-capture；取地址算：odr5-lambda-takes-address-of-constant |
| /10 | 局部实体只在可用的作用域里 odr-use | 同 | odr10-lambda-uses-local-without-capture |
| /11 | odr-use 的函数要有定义（C++ 不要求报错） | 同，Kern 编译时就报 | odr11-used-never-defined；跨模块：`test/modules/undefined-functions.kn`（§6） |
| /12、13 | inline 函数的定义可达；类用到时完整 | 异 | 一个模块是一个编译单元，声明不分先后（§2.4） |
| /14～16 | 多个翻译单元里的定义要一致 | 异 | 每个名字只在一个模块里定义；模板的实例在各模块合并，内容相同（§8.1、§2.7） |
| /17 | 同名的无名枚举 | 不适用 | 没有无名枚举 |

### [basic.scope]

| 条款 | 规则 | 类别 | 例子 / spec |
|---|---|---|---|
| [basic.scope.scope]/3、4 | 什么样的两个声明对应：参数相同、引用限定 | 同 | scope4-overloads-by-parameters、scope4-overloads-by-return-type、scope3-member-overloads-by-ref-qualifier |
| [basic.scope.scope]/4.2 | 类和变量可以同名，变量挡住类 | 异 | scope4-class-and-variable（§3.1：同一个作用域里一个名字只指一样东西） |
| [basic.scope.scope]/5 | 同一个作用域里冲突的声明 | 同 | scope5-variable-twice-in-block、scope5-function-and-variable |
| [basic.scope.pdecl]/1 | 名字从声明符结束处有效，初始值里已经是新变量 | 异 | pdecl1-own-initializer（§3.2）。命名空间作用域和类里同 C++ |
| [basic.scope.pdecl]/2 | 外面的名字到声明处为止都可见 | 同 | pdecl2-outer-name-until-locus |
| [basic.scope.pdecl]/3 | 类名在类体里有效 | 同 | pdecl3-class-name-in-own-body |
| [basic.scope.pdecl]/5 | 枚举的名字在它自己的定义之后有效 | 同 | pdecl5-enumerator-and-outer-constant、pdecl5-enumerator-uses-earlier |
| [basic.scope.pdecl]/6 | 声明过的成员在类还不完整时就能用 | 同 | pdecl6-member-enum-in-member-type |
| [basic.scope.pdecl]/8 | 注入类名 | 同 | pdecl8-injected-class-name |
| [basic.scope.pdecl]/10 | 结构化绑定 | 无 | pdecl10-structured-binding（§3.1） |
| [basic.scope.pdecl]/11 | range-for 变量在范围表达式之后才有效 | 同 | pdecl11-range-for-same-name |
| [basic.scope.pdecl]/12 | 模板参数在它自己之后有效 | 同 | pdecl12-template-parameter-default-uses-earlier |
| [basic.scope.pdecl]/13 | concept 不能用自己的名字 | 同 | pdecl13-concept-uses-itself |
| [basic.scope.pdecl]/14、15 | 命名空间定义、友元 | 异 | 没有 `namespace` 声明（§2.1）；友元见 §5.1 |
| [basic.scope.block]/1 | 语句、块各是一个作用域；内层可以遮住外层 | 同 | block2-nested-block-hides |
| [basic.scope.block]/2 | 函数体、循环体、分支不能重新声明参数和语句自己的变量 | 同 | block2-parameter-redeclared-in-body、block2-for-init-redeclared-in-body、block2-init-redeclared-in-branch、block2-range-for-redeclared-in-body |
| [stmt.pre]/1（相关） | 条件里声明变量 | 异 | stmt-condition-declaration（§7.1、§13） |
| [basic.scope.param] | 参数在默认实参里不能用 | 同 | param1-default-argument-uses-parameter |
| [basic.scope.lambda]、[expr.prim.lambda.capture]/5 | 捕获和参数不能同名 | 同 | lambda-capture-and-parameter-same-name |
| [basic.scope.namespace] | 命名空间作用域 | 异 | 模块就是命名空间，声明不分先后：namespace-use-before-declaration（§2.2） |
| [basic.scope.class] | 成员函数体看得见后面声明的成员 | 同 | class-member-used-before-declared |
| [basic.scope.class] | 成员声明只看得见前面的成员 | 异 | class-alias-used-before-declared（§4.7）；改变意思的报错：class-member-changes-meaning |
| [basic.scope.enum] | 枚举作用域 | 同 | `enum class` 的名字写 `E::x`（§4.6） |
| [basic.scope.temp]、[temp.local]/6 | 模板里不能再声明模板参数的名字 | 同 | temp-parameter-redeclared |

### [basic.lookup]

| 条款 | 规则 | 类别 | 例子 / spec |
|---|---|---|---|
| [basic.lookup.general]/3 | 只找到在前面声明的 | 异 | namespace-use-before-declaration（§2.2）；函数里同 C++ |
| [basic.lookup.general]/4 | 类和别的东西同名时类被丢掉 | 异 | 不允许同名（§3.1） |
| [class.member.lookup]/4～6 | 派生类的成员挡住基类所有同名成员 | 同 | member-lookup-hides-base-overloads |
| [class.member.lookup]/6 | 在两个基类里找到：二义 | 同 | member-lookup-ambiguous |
| [class.member.lookup]/6 | 类里查找的结果在类完整前后不同 | 同（报错，同 g++） | class-member-changes-meaning（clang 不报） |
| [class.member.lookup]/8 | 经两条路径找到的静态成员不二义 | 同 | member-lookup-static-through-two-paths |
| [class.member.lookup]/9 | 虚基类：派生的声明在每条路径上都挡住 | 同 | member-lookup-virtual-base-dominance |
| [basic.lookup.unqual]/1、2 | using 指示 | 无 | `using namespace` 还没有（§2.6） |
| [basic.lookup.unqual]/2 | 局部、成员、基类、命名空间依次找 | 同 | unqual-local-hides-function、unqual-member-hides-namespace-function、unqual-base-member-before-namespace |
| [basic.lookup.unqual] | 不带限定的名字找到外层命名空间 | 异 | 只在本模块里找，子模块看不见根模块的名字（§2.6） |
| [basic.lookup.argdep] | 按实参找函数（ADL） | 异 | 没有 ADL（§2.6）；运算符按操作数找（§5.6）；类里定义的友元按实参找，和 C++ 一样：argdep-hidden-friend、argdep-hidden-friend-without-argument；跨模块：`test/modules/friends.kn` |
| [basic.lookup.qual.general]/1 | `::` 前面只找类型和命名空间 | 同 | qual1-variable-ignored-before-colons |
| [class.qual] | `B::f` 指基类的函数，不是虚调用 | 同 | member-lookup-base-qualified |
| [namespace.qual] | 命名空间成员的限定查找 | 异 | `geom::f` 找的是模块导出的（§2.6）；开头的 `::` 是根模块（§2.1，`test/modules/global-qualifier.kn`）；内联命名空间不适用 |
| [basic.lookup.elab] | 详细类型说明符 `struct S* p` | 不适用 | 类和变量不同名，不需要 |
| [basic.lookup.udir] | using 指示、命名空间别名里的查找 | 无 | 还没有（§2.6） |

### [basic.link]

| 条款 | 规则 | 类别 | 例子 / spec |
|---|---|---|---|
| /1 | 程序由翻译单元链接而成 | 异 | 模块（§2.4） |
| /2～4 | 外部链接、内部链接、模块链接；`static` | 异 | 没导出的函数是内部链接（§2.7）：link3-static-function；`test/modules/linkage.kn` |
| /5 | 类的成员有它所在类的链接 | 异 | 够得着的类的成员是外部链接（§2.7） |
| /6、7 | 块作用域的函数声明；局部名字没有链接 | 异 | link6-block-scope-function-declaration（§3.1、§13） |
| /8～11 | 两个声明是同一个实体：类型要一致 | 同 | scope4-overloads-by-return-type；跨文件也是同一个模块，按同一个作用域查 |
| /10 | 一个实体的声明不能属于两个模块 | 同 | 名字属于声明它的目录（§2.1） |
| /12 | 语言链接 | 同 | link-extern-c（§12） |
| /13～19 | 暴露 TU 局部的实体 | 异 | 导出的声明可以提到没导出的类，用的模块照样知道它的布局（§2.4、§2.7） |
