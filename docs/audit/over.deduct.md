# [over] 审计（二）：省略类模板的实参

对照 N4950 的 12.2.2.9 [over.match.class.deduct]，以及 13.10.3.2 [temp.deduct.call] 里和它有关的部分，2026-12-25。做法见 `docs/audit-plan.md`。

对照程序在 `test/audit/over-deduct.kn`（Kern）和 `test/audit/Inputs/over-deduct.cpp`（C++）。手动对照：

```bash
python3 utils/audit.py --kernc "build/bin/kernc --no-cache" --cxx "clang++ -std=c++23" test/audit/over-deduct.kn
```

结果：119 个例子，Kern 和 clang 23 一致，或者不一致的地方标明了原因。

类别：**同** = 和 C++ 一样；**异** = 有意不同，spec 里写明了；**无** = 还没实现；**不适用** = Kern 没有这个语言特性。

## 审计中改的

原来 Kern 对每个构造函数单独推一次，几个推出的结果不同就报错，也不管转换、默认实参和参数包。现在按标准：每个构造函数是一个函数模板，按普通调用选一个（`src/sema/ClassDeduction.cpp`，§8.8）。因此：

- **在几个构造函数之间选**：ct-exact-over-conversion、ct-more-specialized-ctor、ct-pointer-ctor、ct-ctor-over-ctor-template、ct-ctor-requires-more。以前报"有两种可能"。
- **默认模板实参**（ct-default-args、ct-default-dependent、ct-value-param-default）、**构造函数的默认实参**（ct-default-args-ctor、ct-default-ctor-params）。
- **构造函数的参数是包**：ct-variadic-ctor、ct-class-pack、ct-class-pack-and-more、ct-pack-values、ct-overload-set。
- **`T x = v` 只看 `implicit` 的构造函数**（ct-implicit-only-copy-init）。
- **`std::initializer_list l = {1, 2};`**（ct-initializer-list），列表构造函数的元素是 `std::pair<K, V>` 这样的类型时也能推。
- **参数里写类自己的成员类型**（ct-member-type-param）、**写类自己的名字**（ct-injected-pointer）。
- **实参是有重载的函数名**（ct-overloaded-arg）。
- 推导指引的报错以前说的是函数指针的写法，现在直说没有这个特性。

## 有意和 C++ 不同的

- **没有推导指引**（§8.8）：ct-guide、ct-guide-aggregate、ct-function、ct-function-lambda。它让类外面的一行改变 `A{x}` 的意思；写一个函数就能得到同样的效果，名字也看得见。
- **不能通过别名模板推导**（§8.8）：ct-alias-template、ct-alias-template-partial。
- `T{...}` 是构造函数、`= {...}` 和 `T{{...}}` 是列表（§3.2）：ct-vector-braces、ct-initializer-list-braces、ct-list-ctor-preferred、ct-list-mixed（C++ 把 `{1, 2.5}` 当成"1 个 2.5"）、ct-list-of-members。
- `{...}` 不写类型时只能做初始值（§3.2）：ct-aggregate-nested-list、ct-braces-arg。不能省略内层的花括号（§5.5）：ct-aggregate-brace-elision。
- `std::unique_ptr u{p}` 可以（ct-unique-ptr）。C++ 特意禁止，因为分不清 `p` 指向一个对象还是一个数组；Kern 没有 C 数组。

## 逐条

| 条目 | 规则 | 类别 | 例子和说明 |
|---|---|---|---|
| [over.match.class.deduct]/1.1 | 每个构造函数是一个函数模板 | 同 | ct-basic、ct-std-example-1、ct-ctor-template、ct-const-ref、ct-nonconst-ref |
| | 类的 `requires` 和构造函数的都要成立 | 同 | ct-class-requires、ct-ctor-requires |
| /1.2 | 没有构造函数时有一个 `C()` | 同 | ct-default-args；推不出来：ct-nothing-to-deduce |
| /1.3 | 拷贝的候选 `C(C<T>)` | 同 | ct-copy、ct-copy-const、ct-copy-move、ct-copy-derived、ct-aggregate-copy、ct-copy-over-forward |
| /1.4 | 推导指引 | 异 | ct-guide |
| /1.5～1.8 | 聚合：成员当参数；写名字的；包 | 同 | ct-aggregate-*、ct-variadic-tuple、ct-overload-set、ct-union；`= {...}` 见上 |
| /3 | 别名模板 | 异 | ct-alias-template |
| /4 | `= v` 选中 `explicit` 的是错误 | 同 | ct-copy-init-explicit、ct-explicit-chosen-copy-init。C++ 选完才检查；Kern 和普通的拷贝初始化一样，先不看它们 |
| [over.match.best]/2.10～2.12 | 拷贝的候选优先；不是模板的构造函数优先 | 同 | ct-aggregate-copy、ct-copy-over-forward、ct-ctor-over-ctor-template |
| [temp.deduct.call]/3 | 类的 `T&&` 不是转发引用 | 同 | ct-forwarding、ct-std-example-forward；构造函数自己的是：ct-variadic-ctor-forward |
| [dcl.type.class.deduct] | 哪里可以省略 | 同 | ct-functional-cast、ct-return、ct-static-global、ct-param-not-allowed、ct-member-not-allowed、ct-pointer-not-allowed |
| | 特化里的构造函数不参加 | 同 | ct-partial-spec-ignored、ct-spec-ctor-ignored |
| | 选出来的构造函数被删除、是私有的 | 同 | ct-deleted-ctor、ct-private-ctor |
| | 继承来的构造函数（C++23，P2582） | 无 | ct-inherited-ctors，clang 23 也没有 |

## 留下的问题

- `std::vector(first, last)`：Kern 的 `vector` 没有接受两个迭代器的构造函数（ct-vector-iterators），审标准库的 [vector.cons] 时定。
