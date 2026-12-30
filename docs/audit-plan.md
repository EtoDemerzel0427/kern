# 对照 C++ 标准审计：方案

## 为什么要做

到现在为止，每个功能的测试都是照着自己想到的情况写的，漏掉的规则只能碰巧撞上。constexpr 第 2 步之后修的那个 bug 就是这样：函数体不在模块登记它的地方时没算进哈希，是写测试时碰巧发现的（`docs/constexpr-plan.md` 第 2 步）。所以要换一种做法：从标准出发，一条一条地核对。

## 什么时候做

先把 `docs/constexpr-plan.md` 的第 3～5 步做完（已定，2026-12-10），再补标准库（`docs/std-plan.md`，2026-12-11 定），再做 `docs/refactor-plan.md` 的 B 部分（2026-12-10 定），然后开始审计。审计会逐条改规则，一条规则只有一份实现时才好改。

## 范围

- **核心语言**：C++23 标准（N4950）从 [lex] 到 [except]、[temp]，加上 [cpp] 里 Kern 保留的部分。
- **标准库**：只审 `lib/std` 里有的组件，对照标准里相应的条款。M9 之后有哪些见下面的表。
- **Kern 自己的规则**：模块、增量编译、链接这些标准里没有的部分，审的是 Kern 自己定下的规则。比如"能改变编译结果的输入都要进哈希"：把所有输入逐个列出来，每一个都要能说出它进了哪个哈希。上面那个 bug 就属于这一类，只对照标准是查不出来的。

### 标准库的组件

`lib/std` 里有、要审的（2026-12-16，M9 做完时）。标了"M9"的是标准库补全时加的。条款名照 N4950；C++26 的部分对照加它的提案。没有实现的函数不审，只核对 spec 里有没有写明。

| 组件 | 条款 | spec |
|---|---|---|
| `string`、`string_view` | [basic.string]、[string.view] | §4.5 |
| `vector`、`array`、`span` | [vector]、[array]、[views.span] | §4.5 |
| `deque`、`queue`、`priority_queue`、堆的算法 | [deque]、[queue]、[priority.queue]、[alg.heap.operations] | §4.5 |
| `unordered_map`、`unordered_set`（M9） | [unord.map]、[unord.set]、[unord.req]、[unord.hash] | §4.5 |
| `flat_map`、`flat_set`、`flat_multimap`、`flat_multiset`（M9） | [flat.map]、[flat.set]、[flat.multimap]、[flat.multiset] | §4.5 |
| `pair`、`tuple`（M9）、`integer_sequence`（M9） | [pairs]、[tuple]、[intseq] | §4.5 |
| `optional`、`expected` | [optional]、[expected] | §9 |
| `variant`、`visit`（M9） | [variant]，成员 `visit` 照 P2637 | §4.5 |
| `unique_ptr` | [unique.ptr] | §11 |
| `function`、`less`、`greater`、`identity` | [func.wrap.func]、[range.cmp]、[func.identity] | §6.1、§4.5 |
| 算法、`range` 这些 concept、`reverse_iterator`、`back_inserter` 等 | [algorithms]，`std::ranges` 的版本；[iterators]、[ranges] 里有的 | §4.5 |
| 比较的结果类型 | [cmp] | §5.6 |
| concepts、类型特征 | [concepts]、[type.traits] | §8.7、§4.7 |
| `initializer_list` | [support.initlist] | §3.2 |
| `bit_cast`、`<bit>`（M9） | [bit] | §4.2、§10 |
| `to_chars`（M9）、`from_chars` | [charconv] | §4.5 |
| `format`、`print`（M9），包括范围和 `tuple` 的格式 | [format]、[print.fun] | §4.5 |
| `source_location`（M9） | [support.srcloc] | §10 |
| `is_within_lifetime`（M9 改成 `consteval`） | P2641 | §10 |

M9 加的组件做的时候已经和 libc++、libstdc++ 对照过输出，但那是照着想到的情况写的，没有逐条过标准，所以仍然要审。核心语言里 M9 动过的也一样：[dcl.constexpr] 和 [expr.const] 里 `consteval` 的规则、P2564、P2280，以及引用成员（[class.mem]、[class.temporary]）和 `operator->`（[over.ref]）。

## 做法

按条款分块，一块一块做，每块单独提交：

1. **列规则。** 把条款逐段列成表，每条规则标成四类之一：
   - 和 C++ 一样；
   - 有意不同，spec 里写明了（写出 spec 的哪一节）；
   - 还没实现；
   - 不确定。
2. **对照行为。** "一样"和"不确定"的规则，各写一个小程序，用 clang++（`-std=c++23`）和 Kern 分别编译、运行，比较输出是否相同，以及是否都接受或都拒绝。Kern 的语法和 C++ 不同的地方（模块、`c"..."` 字符串等），两边各写一份。
3. **处理结果。** 不一致的，要么修 Kern，要么在 spec 里写明这是有意的不同。"还没实现"的，写进 spec 相应一节的"还没有的"。

每块的表放在 `docs/audit/<条款>.md`，对照用的程序放进 `test/`，以后也一直跑。

## 顺序

先审第 3～5 步碰到的条款，趁记忆还新：[expr.const]、[dcl.constexpr]、[basic.life]、[class.union]，以及它们引用的地方。然后按标准的顺序审核心语言，再审标准库，Kern 自己的规则穿插在相关的条款之后。

标准库也按标准的顺序，分成这几块（2026-12-26 定）：

1. 第 17、18、21 章：语言支持、concept、类型特征。
2. 第 20 章：`unique_ptr`、`allocate` 这些；第 22 章前半：`pair`、`tuple`、`optional`、`variant`、`expected`、`function`。
3. 第 22 章后半：`<bit>`、`to_chars`、`format`、`print`；第 23 章：`string`、`string_view`。
4. 第 24 章：容器。
5. 第 25～27 章里有的：迭代器、范围、算法。

## 进度

| 条款 | 表 | 对照程序 | 日期 |
|---|---|---|---|
| [expr.const] | `docs/audit/expr.const.md` | `test/audit/expr-const.kn`，C++ 的在 `test/audit/Inputs/expr-const.cpp`，用 `utils/audit.py --cxx` 对照 | 2026-12-20 |
| [dcl.constexpr]、[dcl.constinit] | `docs/audit/dcl.constexpr.md` | `test/audit/dcl-constexpr.kn`，C++ 的在 `test/audit/Inputs/dcl-constexpr.cpp` | 2026-12-20 |
| [basic.life] | `docs/audit/basic.life.md` | `test/audit/basic-life.kn`，C++ 的在 `test/audit/Inputs/basic-life.cpp` | 2026-12-21 |
| [class.union] | `docs/audit/class.union.md` | `test/audit/class-union.kn`，C++ 的在 `test/audit/Inputs/class-union.cpp` | 2026-12-21 |
| [lex] | `docs/audit/lex.md` | `test/audit/lex.kn`，C++ 的在 `test/audit/Inputs/lex.cpp` | 2026-12-21 |
| [basic] 6.1～6.6（名字、声明、ODR、作用域、查找、链接） | `docs/audit/basic.names.md` | `test/audit/basic-names.kn`，C++ 的在 `test/audit/Inputs/basic-names.cpp` | 2026-12-21 |
| [basic] 6.7～6.8（内存、对象、存储期、对齐、临时对象、类型） | `docs/audit/basic.types.md` | `test/audit/basic-types.kn`，C++ 的在 `test/audit/Inputs/basic-types.cpp` | 2026-12-21 |
| [basic] 6.9（程序的执行、开始和结束） | `docs/audit/basic.exec.md` | `test/audit/basic-exec.kn`，C++ 的在 `test/audit/Inputs/basic-exec.cpp` | 2026-12-21 |
| [expr] 7.1～7.4（值类别、标准转换、常用算术转换） | `docs/audit/expr.conv.md` | `test/audit/expr-conv.kn`，C++ 的在 `test/audit/Inputs/expr-conv.cpp` | 2026-12-21 |
| [expr] 7.5（基本表达式：名字、lambda、fold、requires） | `docs/audit/expr.prim.md` | `test/audit/expr-prim.kn`，C++ 的在 `test/audit/Inputs/expr-prim.cpp` | 2026-12-21 |
| [expr] 7.6.1（后缀表达式：下标、调用、`T(x)`、成员访问、`x++`、四种转换） | `docs/audit/expr.post.md` | `test/audit/expr-post.kn`，C++ 的在 `test/audit/Inputs/expr-post.cpp` | 2026-12-21 |
| [expr] 7.6.2（一元表达式：`*`、`&`、`+`、`-`、`!`、`~`、`++x`、`sizeof`、`alignof`，以及 Kern 没有的 `co_await`、`noexcept(e)`、`new`、`delete`） | `docs/audit/expr.unary.md` | `test/audit/expr-unary.kn`，C++ 的在 `test/audit/Inputs/expr-unary.cpp` | 2026-12-22 |
| [expr] 7.6.3～7.6.7（C 风格转换、`.*` 和 `->*`、乘除、加减、移位） | `docs/audit/expr.binary.md` | `test/audit/expr-binary.kn`，C++ 的在 `test/audit/Inputs/expr-binary.cpp` | 2026-12-22 |
| [expr] 7.6.8～7.6.20（`<=>`、关系、相等、按位运算、逻辑与和逻辑或、`?:`、`co_yield`、`throw`、赋值和复合赋值、逗号），第 7 章到此审完 | `docs/audit/expr.compare.md` | `test/audit/expr-compare.kn`，C++ 的在 `test/audit/Inputs/expr-compare.cpp` | 2026-12-22 |
| [stmt] 第 8 章（标签、表达式语句、块、`if`、`switch`、循环、跳转、声明语句） | `docs/audit/stmt.md` | `test/audit/stmt.kn`，C++ 的在 `test/audit/Inputs/stmt.cpp` | 2026-12-22 |
| [dcl.pre]、[dcl.spec] 9.1～9.2（`static_assert`、说明符、类型别名、`decltype`、`auto`、省略类模板的实参） | `docs/audit/dcl.spec.md` | `test/audit/dcl-spec.kn`，C++ 的在 `test/audit/Inputs/dcl-spec.cpp` | 2026-12-22 |
| [dcl.decl] 9.3（声明符、没有名字的类型、指针、引用、数组、函数、显式对象参数、默认实参） | `docs/audit/dcl.decl.md` | `test/audit/dcl-decl.kn`，C++ 的在 `test/audit/Inputs/dcl-decl.cpp` | 2026-12-22 |
| [dcl.init] 9.4（没有初始值、清零、聚合、按名字给成员值、引用、列表、窄化） | `docs/audit/dcl.init.md` | `test/audit/dcl-init.kn`，C++ 的在 `test/audit/Inputs/dcl-init.cpp` | 2026-12-22 |
| [dcl.fct.def] 9.5（函数定义、`= default`、`= delete`、协程） | `docs/audit/dcl.fct.def.md` | `test/audit/dcl-fct-def.kn`，C++ 的在 `test/audit/Inputs/dcl-fct-def.cpp` | 2026-12-22 |
| [dcl.struct.bind] 9.6（结构化绑定） | `docs/audit/dcl.struct.bind.md` | `test/audit/dcl-struct-bind.kn`，C++ 的在 `test/audit/Inputs/dcl-struct-bind.cpp` | 2026-12-22 |
| [enum] 9.7（枚举、`using enum`） | `docs/audit/enum.md` | `test/audit/enum.kn`，C++ 的在 `test/audit/Inputs/enum.cpp` | 2026-12-23 |
| [basic.namespace] 9.8、[namespace.udecl] 9.9（命名空间、using 声明） | `docs/audit/namespace.md` | `test/audit/namespace.kn`，C++ 的在 `test/audit/Inputs/namespace.cpp` | 2026-12-23 |
| [dcl.asm] 9.10、[dcl.link] 9.11、[dcl.attr] 9.12（`asm`、`extern "C"`、属性），第 9 章到此审完 | `docs/audit/dcl.attr.md` | `test/audit/dcl-attr.kn`，C++ 的在 `test/audit/Inputs/dcl-attr.cpp` | 2026-12-23 |
| [module] 第 10 章（模块单元、`export`、`import`、实例化时看得见什么、可达性） | `docs/audit/module.md` | `test/audit/module.kn`，C++ 的在 `test/audit/Inputs/module.cpp` | 2026-12-23 |
| [class] 11.1～11.4.3（类的定义、性质、类名、成员的一般规则、成员函数） | `docs/audit/class.general.md` | `test/audit/class-general.kn`，C++ 的在 `test/audit/Inputs/class-general.cpp` | 2026-12-23 |
| [class] 11.4.4～11.4.8（特殊成员函数、构造、拷贝和赋值、析构、转换） | `docs/audit/class.special.md` | `test/audit/class-special.kn`，C++ 的在 `test/audit/Inputs/class-special.cpp` | 2026-12-23 |
| [class] 11.4.9～11.4.12（静态成员、位域、嵌套类）、6.5.2 的成员查找 | `docs/audit/class.static.md` | `test/audit/class-static.kn`，C++ 的在 `test/audit/Inputs/class-static.cpp` | 2026-12-23 |
| [class.union.anon] 11.5.2、[class.local] 11.6（没有名字的 union、函数里的类） | `docs/audit/class.local.md` | `test/audit/class-local.kn`，C++ 的在 `test/audit/Inputs/class-local.cpp` | 2026-12-24 |
| [class.derived] 11.7（基类、多个基类、虚基类、虚函数、抽象类） | `docs/audit/class.derived.md` | `test/audit/class-derived.kn`，C++ 的在 `test/audit/Inputs/class-derived.cpp` | 2026-12-24 |
| [class.access] 11.8（访问控制、友元） | `docs/audit/class.access.md` | `test/audit/class-access.kn`，C++ 的在 `test/audit/Inputs/class-access.cpp` | 2026-12-24 |
| [class.init] 11.9（初始化列表、继承构造函数、构造和析构期间、省略拷贝） | `docs/audit/class.init.md` | `test/audit/class-init.kn`，C++ 的在 `test/audit/Inputs/class-init.cpp` | 2026-12-24 |
| [class.compare] 11.10（默认的 `==` 和 `<=>`），第 11 章到此审完 | `docs/audit/class.compare.md` | `test/audit/class-compare.kn`，C++ 的在 `test/audit/Inputs/class-compare.cpp` | 2026-12-25 |
| [over] 12.1～12.2（重载决议，不含省略类模板的实参） | `docs/audit/over.match.md` | `test/audit/over-match.kn`，C++ 的在 `test/audit/Inputs/over-match.cpp` | 2026-12-25 |
| [over.match.class.deduct] 12.2.2.9（省略类模板的实参） | `docs/audit/over.deduct.md` | `test/audit/over-deduct.kn`，C++ 的在 `test/audit/Inputs/over-deduct.cpp` | 2026-12-25 |
| [over] 12.3～12.6（函数名当值、重载的运算符、内建运算符、用户定义字面量），第 12 章到此审完 | `docs/audit/over.over.md` | `test/audit/over-over.kn`，C++ 的在 `test/audit/Inputs/over-over.cpp` | 2026-12-25 |
| [temp] 13.1～13.6（模板参数、实参、约束、什么算同一个） | `docs/audit/temp.param.md` | `test/audit/temp-param.kn`，C++ 的在 `test/audit/Inputs/temp-param.cpp` | 2026-12-26 |
| [temp] 13.7（模板声明：成员模板、变参、友元、偏特化、重载） | `docs/audit/temp.decls.md` | `test/audit/temp-decls.kn`，C++ 的在 `test/audit/Inputs/temp-decls.cpp` | 2026-12-26 |
| [temp] 13.8、13.9（模板里的名字、什么时候实例化、全特化） | `docs/audit/temp.res.md` | `test/audit/temp-res.kn`，C++ 的在 `test/audit/Inputs/temp-res.cpp` | 2026-12-26 |
| [temp] 13.10（模板实参推导、函数模板的次序、重载） | `docs/audit/temp.deduct.md` | `test/audit/temp-deduct.kn`，C++ 的在 `test/audit/Inputs/temp-deduct.cpp` | 2026-12-26 |
| [except] 第 14 章（异常；Kern 用 `std::expected` 和 `try` 代替） | `docs/audit/except.md` | `test/audit/except.kn`，C++ 的在 `test/audit/Inputs/except.cpp` | 2026-12-26 |
| [cpp] 第 15 章（预处理；Kern 没有，审的是代替它的写法），核心语言到此审完 | `docs/audit/cpp.md` | `test/audit/cpp.kn`，C++ 的在 `test/audit/Inputs/cpp.cpp` | 2026-12-26 |
| 标准库：[support] 第 17 章里有的（`numeric_limits`、`exit`、`source_location`、`initializer_list`、比较的结果类型）、[concepts] 第 18 章、[meta] 第 21 章 | `docs/audit/lib.support.md` | `test/audit/lib-support.kn`，C++ 的在 `test/audit/Inputs/lib-support.cpp` | 2026-12-26 |
| 标准库：[mem] 第 20 章里有的（`unique_ptr`）、[utilities] 第 22 章前半（`pair`、`tuple`、`optional`、`variant`、`expected`、`function`、`hash`、`exchange` 这些小函数） | `docs/audit/lib.utility.md` | `test/audit/lib-utility.kn`，C++ 的在 `test/audit/Inputs/lib-utility.cpp` | 2026-12-26 |
| 标准库：[utilities] 第 22 章后半（`<bit>`、`<charconv>`、`<format>`、`<print>`）、[strings] 第 23 章（`string`、`string_view`） | `docs/audit/lib.text.md` | `test/audit/lib-text.kn`，C++ 的在 `test/audit/Inputs/lib-text.cpp` | 2026-12-28 |
| 标准库：[containers] 第 24 章里有的（`vector`、`array`、`span`、`unordered_map`、`unordered_set`、`flat_map`、`flat_set` 和 multi 版本、`initializer_list`），加上 `reverse_iterator`；之后补了 `deque`、`queue`、`priority_queue` 和堆的算法 | `docs/audit/lib.containers.md` | `test/audit/lib-containers.kn`、`lib-queues.kn`，C++ 的在 `test/audit/Inputs/` 的同名 `.cpp` | 2026-12-28 |
| 标准库：[iterators] 第 25 章、[ranges] 第 26 章、[algorithms] 第 27 章里有的 | `docs/audit/lib.algorithms.md` | `test/audit/lib-algorithms.kn`，之后补的算法在 `lib-algorithms-more.kn`、`lib-algorithms-rest.kn`；C++ 的在 `test/audit/Inputs/` 的同名 `.cpp` | 2026-12-28，补的 2026-12-29、2026-12-30 |
| Kern 自己的规则：增量编译、缓存、链接、命令行（模块的规则在 [module] 那一行） | `docs/audit/build.md` | `utils/incremental.py`：随机改动，用缓存和从头编译对照；`test/modules/places.kn`、`cache.kn`、`dense.kn` | 2026-12-29 |
