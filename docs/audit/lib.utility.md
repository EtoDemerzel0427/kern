# 标准库审计 2：`unique_ptr` 和 `pair`、`tuple`、`optional`、`variant`、`expected`、`function`

对照 N4950 第 20 章 [mem]、第 22 章 [utilities] 的前半里 Kern 有的部分，2026-12-26。做法见 `docs/audit-plan.md`。`allocate`、`construct_at` 这四个函数审 [basic.life] 时看过（`basic.life.md`）。

对照程序在 `test/audit/lib-utility.kn`（Kern）和 `test/audit/Inputs/lib-utility.cpp`（C++）。手动对照：

```bash
python3 utils/audit.py --kernc "build/bin/kernc --no-cache" --cxx "clang++ -std=c++23" test/audit/lib-utility.kn
```

结果：60 个例子，Kern 和 clang 23 一致，或者不一致的地方标明了原因。拷贝、移动、析构的例子连每一步的次数和顺序都一样。

类别：**同** = 和 C++ 一样；**异** = 有意不同，spec 里写明了；**无** = 还没实现；**不适用** = Kern 没有这个语言特性。

## 审计中改的

库里的错误：

- **`optional`、`variant`、`expected` 装着只能移动的类型时，说自己能拷贝**（optional-questions、variant-questions、expected-copy）。`std::copyable<std::optional<std::unique_ptr<T>>>` 是 `true`，真的拷贝时才在库里面报错。现在没有拷贝构造函数，报错在用的地方，说出是哪个类型不行。
- **删除器是函数指针的 `unique_ptr` 可以不给删除器**，析构时调用空指针（unique-no-deleter）。
- `unique_ptr<const T>` 析构不了（unique-const）；`unique_ptr<void, D>` 写不出来（unique-void）。
- **右值 `tuple` 上的 `get`、`apply` 会把引用元素指的对象移走**：`std::get<0>(std::move(t))` 里元素是 `string&` 时，外面那个 `string` 就空了（tuple-references）。

编译器里的错误：

- **约束问得太早**（holds-itself）。选构造函数时，实参根本传不进去的候选也要算它的约束，于是问"`vector<Node>` 能不能拷贝"会去问 `initializer_list<Node>` 那个构造函数的约束，绕回 `Node`。JSON 的值、树的结点这样的类型因此写不出来。现在先看实参能不能传，和 C++ 的顺序一样。
- **`const` 的 `operator=` 不能给 `const` 对象赋值**（const-assignment）。
- **`G g{3}`，构造函数接受 `int8_t` 时报错**（constrained-constructors）。拷贝构造函数被当成了也能接受 `3` 的候选，`3` 就定不下类型。
- 带 `requires` 的类模板作友元，`template <typename T> requires C<T> friend class X;`，编译器内部报错（friend-template-constraint）。

新加的：

- `optional`、`expected` 补齐到 C++23 的接口：`in_place`、`unexpect`、从别的 `optional`/`expected` 转换、和值直接比较、`swap`、`error_or`、`emplace`、`hash`，在右值上取值得到右值。
- `pair`、`tuple` 能转成元素能转换的 `pair`、`tuple`，能从它们赋值；`swap`。
- `tie`、`ignore`、`tuple_cat`、`forward_as_tuple`、`make_from_tuple`；`apply`、`get`、`tuple_size` 也接受 `pair` 和 `array`。
- `hash`：枚举、指针、`float`、`double`、`unique_ptr`、`optional`。
- `as_const`、`in_range`；`unique_ptr` 的 `<=>` 和成员类型；`function::result_type`。
- C++ 有、Kern 不要的名字，报错里说写什么（other-names）。

## 有意和 C++ 不同的

- **`pair`、`tuple` 是聚合**，转换写成转换运算符，不是构造函数（§4.5）。这样元素能直接造在成员里，不用先造临时对象再移进去。
- **两个同类型的引用 `tuple` 不能互相赋值**（tie-same-type）：放开的话，`std::swap` 两个这样的 `tuple` 会悄悄得到错的结果。
- **`optional<const T>` 不行**（optional-of-what），写 `const std::optional<T>`。
- 没有 `make_optional`、`bind`、`bind_front`、`not_fn`、`mem_fn`、`invoke`、`ref`、`addressof`、`make_unique_for_overwrite`、`cmp_less` 这一组：都有更直接的写法，或者 Kern 里没有它们要解决的问题。
- `std::function` 的签名要写出来（function-deduce）。
- 没有异常带来的不同：`variant` 总有一个值；`expected` 的赋值和 `emplace` 不要求不抛异常的移动（expected-copy、expected-emplace）；空的 `optional` 取 `value()` 停止程序。
- `string_view` 能隐式转成 `string`，所以装着它们的 `pair`、`tuple` 也能（pair-text、tuple-text）。

## 比 C++ 弱的地方

- 没有 `shared_ptr`、`weak_ptr`，要等有原子操作；没有 `unique_ptr<T[]>`，用 `vector`。
- 没有 `move_only_function`：只能移动的 lambda 装不进 `std::function`。
- 只能显式转换的元素：`optional<U>` 到 `optional<T>`、`pair`、`tuple` 之间没有 `explicit` 的转换，要自己写 `transform` 或者逐个写。
- `unique_ptr<Circle>` 和 `unique_ptr<Shape>` 不能直接比较，写 `p.get() == q.get()`。
- C++23 里两个元素的 `tuple` 能转成 `pair`，这里不能。
- `m.insert({1, 2})`、`a = {}` 这样用花括号做实参都不行（§3.2），这一块碰到得最多。

## 逐条

| 条目 | 规则 | 类别 | 例子和说明 |
|---|---|---|---|
| [allocator.requirements]、[default.allocator]、[mem.res]、[allocator.adaptor] | 分配器 | 异 | `std::allocate`、`std::deallocate`（§11） |
| [pointer.traits]、[pointer.conversion]、[ptr.align]、[obj.lifetime] | `to_address`、`align`、`start_lifetime_as` | 无 | |
| [specialized.addressof] | `addressof` | 异 | `&` 不能重载；other-names |
| [specialized.construct]、[specialized.destroy] | `construct_at`、`destroy_at` | 同 | `basic.life.md` |
| [uninitialized.copy] 等 | `uninitialized_copy` 这一组 | 无 | 用循环加 `construct_at` |
| [unique.ptr.dltr] | `default_delete` | 同，没有 `T[]` | unique-const |
| [unique.ptr.single] | 构造、赋值、观察、修改 | 同 | unique-basics、unique-questions、unique-function-deleter、unique-no-deleter、unique-deleter、unique-void、unique-list、unique-errors |
| [unique.ptr.runtime] | `unique_ptr<T[]>` | 无 | |
| [unique.ptr.create] | `make_unique` | 同 | unique-constexpr |
| [unique.ptr.special]、[util.smartptr.hash] | 比较、`hash` | 同，只比同类型的 | unique-basics、unique-hash |
| [util.smartptr]、[out.ptr] | `shared_ptr`、`out_ptr` | 无 | other-names |
| [utility.swap]、[utility.exchange]、[forward]、[utility.as.const] | | 同 | utility-small |
| [utility.intcmp] | `in_range`；`cmp_less` 等 | 同 / 异 | utility-small；不同类型本来就不能比 |
| [utility.unreachable] | `unreachable` | 异 | 用 `std::panic`；other-names |
| [pairs] | `pair` | 同，转换的写法异 | pair-basics、pair-convert、pair-text、pair-literal、pair-references |
| [tuple.cnstr]、[tuple.assign]、[tuple.swap] | | 同，同类型的引用异 | tuple-basics、tuple-convert、tuple-text、tie-same-type、tuple-errors |
| [tuple.creation] | `make_tuple`、`tie`、`tuple_cat`、`forward_as_tuple` | 同 | tie、tie-order、tuple-cat |
| [tuple.apply]、[tuple.elem]、[tuple.helper]、[tuple.like] | | 同 | tuple-like、tuple-references、tuple-basics |
| [tuple.common.ref]、[tuple.traits] | `basic_common_reference`、`uses_allocator` | 无 / 不适用 | |
| [optional.ctor]、[optional.assign] | | 同 | optional-questions、optional-convert、optional-in-place、optional-assign、optional-errors、holds-itself |
| [optional.optional]/3 | `T` 可以是什么 | 异 | optional-of-what |
| [optional.assign]/1 | `a = {}` | 异 | optional-braces |
| [optional.observe] | | 同，出错停止程序 | optional-moved |
| [optional.monadic]、[optional.hash] | | 同 | optional-monadic、optional-hash |
| [optional.relops]、[optional.nullops]、[optional.comp.with.t] | | 同 | optional-compare |
| [variant.ctor]、[variant.assign]、[variant.mod] | | 同 | variant-questions、variant-use、variant-errors；没有 `initializer_list` 的那几个 |
| [variant.relops] | | 同 | variant-equality：libc++ 没有约束，说能比，用的时候才报错 |
| [variant.get]、[variant.visit]、[variant.hash] | | 同 | variant-use |
| [any] | `any` | 无 | |
| [expected.un]、[expected.object] | | 同，不要求 `noexcept` | expected-questions、expected-made、expected-convert、expected-assign、expected-values、expected-errors、expected-copy、expected-emplace |
| [expected.void] | | 同 | expected-void |
| [expected.bad] | `bad_expected_access` | 不适用 | 没有异常 |
| [bitset] | `bitset` | 无 | |
| [func.wrap.func] | `function` | 同，推导异 | function-use、function-deduce |
| [func.wrap.move] | `move_only_function` | 无 | other-names |
| [refwrap]、[func.invoke]、[func.bind]、[func.not.fn]、[func.memfn] | | 异 | other-names |
| [arithmetic.operations]、[comparisons]、[bitwise.operations] | `plus<T>`、`less<T>` | 异 | `std::less`、`std::greater` 不是模板，直接比两个值；别的写 lambda |
| [unord.hash] | `hash` | 同 | hash-types |
