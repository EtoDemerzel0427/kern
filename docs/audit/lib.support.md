# 标准库审计 1：语言支持、concept、类型特征

对照 N4950 第 17 章 [support]、第 18 章 [concepts]、第 21 章 [meta] 里 Kern 有的部分，2026-12-26。做法见 `docs/audit-plan.md`。

对照程序在 `test/audit/lib-support.kn`（Kern）和 `test/audit/Inputs/lib-support.cpp`（C++）。手动对照：

```bash
python3 utils/audit.py --kernc "build/bin/kernc --no-cache" --cxx "clang++ -std=c++23" test/audit/lib-support.kn
```

结果：34 个例子，Kern 和 clang 23 一致，或者不一致的地方标明了原因。另外把 42 个特征和 concept 乘上几十种类型，整张表和 clang 比过一遍（一次性的，没有留在测试里），剩下的不同都属于下面"有意和 C++ 不同的"，或者是 clang 不对的两处：

- 拷贝和移动全部删除的类，clang 说可平凡拷贝，标准说不算（[class.prop]/1.2 要至少有一个能用的）。
- libc++ 的 `pair`、`vector` 的 `==` 没有约束，元素不能比也说 `equality_comparable`，真的比较时才报错；Kern 说不能。

类别：**同** = 和 C++ 一样；**异** = 有意不同，spec 里写明了；**无** = 还没实现；**不适用** = Kern 没有这个语言特性。

## 审计中改的

编译器里的错误：

- **`convertible_to` 答错的几种**（same-convertible、derived）：
  - 拷贝不了的类的左值说能转成它自己；抽象类说能转成自己；选中的构造函数被删除也说能转。
  - `Derived&` 到 `Base&` 说不能；`int8_t` 到 `int32_t&&` 说不能。
  - 派生类里有两个同样的基类，指针说能转过去。
- **`requires std::is_pointer_v<T>` 报"不是 concept"**（concepts-in-use）。约束里现在能直接写 `bool` 的变量模板。
- **`{ e } -> std::xxx` 只认 `same_as` 和 `convertible_to`**，标准库别的 concept 不能写在箭头后面。自己写的 concept 能写，但问的是去掉了引用的类型，所以“是不是引用”、`assignable_from` 这样的永远不成立。现在和 C++ 一样，问的都是 `decltype((e))`（arrow-reference）。
- **`const T` 的偏特化会匹配函数类型**，`is_const_v<void()>` 因此是 `true`（meta-properties）。
- 类型特征不接受函数类型作实参。
- **`T x{...};` 和 `T x;` 的位置**在 `source_location` 里是类型名，现在是变量名，和 clang 一样（srcloc-places）。

库里的错误：

- `default_initializable` 对引用和 `void` 是 `true`；`copy_constructible` 不看移动构造函数是不是删除了；`three_way_comparable` 不要求 `==`。
- `std::swap` 没有约束，问"能不能交换"总是能（assign-swap）。
- `std::string` 和 `std::string_view` 能从 `nullptr` 构造，运行时读空指针。现在是删除的，和 C++23 一样。

新加的：

- `std::numeric_limits`。以前写不出 `int32_t` 的最大值，只能自己写数字。
- `<concepts>` 剩下的大部分、常用的类型特征、`declval`、`to_underlying`（§8.4）。
- C++ 的旧名字和宏（`is_integral_v`、`enable_if_t`、`INT32_MAX`……）、`weak_ordering`、`(a <=> b) < 0`，报错里说出 Kern 的写法。

## 有意和 C++ 不同的

- **有 concept 的问题没有对应的 `is_..._v`**（§8.4，meta-other-names）。
- **`integral` 不包括 `bool` 和 `char`**（§8.4，arithmetic-bool-char）。
- `convertible_to` 跟着 Kern 的隐式转换走（convertible-narrowing）；`default_initializable` 不要求 `T x;`（default-init-const）。
- `numeric_limits` 只有数有；有符号整数的 `is_modulo` 是 `true`（limits-\*）。
- 比较的结果是枚举，没有 `weak_ordering`，不能和 `0` 比（§5.6，cmp-with-zero、cmp-weak）。
- `source_location::function_name()` 是 Kern 报错里的写法（§10，srcloc-function-name）。标准把写法留给实现。

## 比 C++ 弱的地方

- 没有 `is_standard_layout_v`、`is_aggregate_v`、`is_final_v`、`is_array_v`、`common_type_t`、`common_reference_t`、`*_with` 的 concept。
- 没有 `compare_three_way`、`strong_order` 这些函数对象和 `common_comparison_category_t`。`strong_order` 能给含 NaN 的浮点数排序，现在要自己写。
- `numeric_limits` 没有 `traps`、`round_style`、`tinyness_before`。

## 逐条

| 条目 | 规则 | 类别 | 例子和说明 |
|---|---|---|---|
| [support.types]、[cstddef.syn] | `size_t`、`ptrdiff_t`、`nullptr_t`、`byte`、`offsetof` | 异 | 前三个是内建类型，不写 `std::`；`byte` 用 `uint8_t`；没有 `offsetof` |
| [numeric.limits] | 每种数的范围和精度 | 同，类型少 | limits-integers、limits-floating、limits-not-numbers、limits-modulo |
| [climits.syn]、[cfloat.syn]、[cstdint.syn] | 宏 | 异 | limits-macros |
| [support.start.term] | `abort`、`exit`、`atexit` | 同 | exit-runs-atexit；`quick_exit`、`at_quick_exit` 自己声明成 `extern "C"` |
| [support.dynamic] | `operator new`、`launder`、`bad_alloc` | 不适用 | 没有 `new`（§11） |
| [support.rtti]、[support.exception] | `type_info`、异常 | 不适用 | |
| [support.srcloc] | `source_location` | 同 | srcloc-places、srcloc-function-name |
| [support.initlist] | `initializer_list` | 同 | initlist-members；没有 `std::begin`、`std::end`、`std::data` 这些非成员函数 |
| [cmp.categories]、[cmp.syn] | 结果类型，`is_eq` 等 | 异 | cmp-named、cmp-with-zero、cmp-weak |
| [cmp.concept] | `three_way_comparable` | 同 | cmp-concept；没有第二个参数，也没有 `three_way_comparable_with` |
| [cmp.common]、[cmp.object]、[cmp.alg] | `common_comparison_category`、`compare_three_way`、`strong_order` | 无 | |
| [support.coroutine] | 协程 | 无 | 语言还没有 |
| [concepts.lang] | `same_as` 到 `copy_constructible` | 同 | same-convertible、derived、arithmetic、lifetime、default-init、copy-move、assign-swap |
| [concept.commonref]、[concept.common] | `common_reference_with`、`common_with` | 无 | |
| [concepts.compare]、[concepts.object] | `equality_comparable` 到 `regular` | 同 | objects；没有 `*_with` 的 |
| [concepts.callable] | `invocable` 到 `strict_weak_order` | 同 | callable；没有 `equivalence_relation` |
| [meta.unary] | 问一个类型 | 同，名字少 | meta-kinds、meta-properties |
| [meta.unary.prop] 里的 `is_nothrow_*` | 会不会抛出 | 不适用 | 没有异常 |
| [meta.rel] | 问两个类型 | 同 | derived、same-convertible |
| [meta.trans] | 从类型得到类型 | 同，名字少 | meta-transform、meta-wrong-kind |
| [meta.const.eval] | `is_constant_evaluated`、`is_within_lifetime` | 异 | `if consteval`（§10） |
| [meta.help] | `integral_constant` | 异 | `constexpr` 变量 |
