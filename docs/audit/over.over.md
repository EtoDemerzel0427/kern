# [over] 审计（三）：函数名当值、重载的运算符、内建运算符、字面量后缀

对照 N4950 的 12.3 [over.over]、12.4 [over.oper]、12.5 [over.built]、12.6 [over.literal]，2026-12-25。12.1～12.2 在 `over.match.md` 和 `over.deduct.md`。做法见 `docs/audit-plan.md`。

对照程序在 `test/audit/over-over.kn`（Kern）和 `test/audit/Inputs/over-over.cpp`（C++）。手动对照：

```bash
python3 utils/audit.py --kernc "build/bin/kernc --no-cache" --cxx "clang++ -std=c++23" test/audit/over-over.kn
```

结果：148 个例子，Kern 和 clang 23 一致，或者不一致的地方标明了原因。

类别：**同** = 和 C++ 一样；**异** = 有意不同，spec 里写明了；**无** = 还没实现；**不适用** = Kern 没有这个语言特性。

## 审计中改的

- **函数模板当值用**（§4.3）：`Unary p = ident;` 按目标类型推导，`auto p = ident<int32_t>;` 写出实参，只写一部分也行。以前一律报"还没实现"。普通函数、静态成员函数、类模板的静态成员函数、别的模块的函数模板都一样。
- **函数有几个重载时，按每个候选的参数类型挑实参里的函数名**（ov-param-overloaded、tf-param-overloaded，以及 `over-match.kn` 的 rank-overloaded-function-name）：`run(over)` 里 `run` 自己也有重载。以前只有 `run` 只有一个时才行。经过构造函数隐式转换也可以（ov-implicit-ctor、ov-std-function）。
- **重载的名字传给函数模板**（[temp.deduct.call]/6，ov-tmpl-param-deduce-*）：只有一个函数对得上参数的样子时，用它推导。
- **`==` 的另一边、`Fn(f)`、`static_cast<Fn>(f)` 也算目标类型**（ov-compare-equal、ov-functional-cast、ov-static-cast）。

## 有意和 C++ 不同的

- `b ? f : g`，`f` 有重载、`g` 只有一个类型时，按 `g` 挑 `f`（§4.3，ov-ternary）。C++ 拒绝。
- **函数指针不能当模板的值实参**（§8.1）：ov-tmpl-value-arg、tf-template-value-arg。审第 13 章时一起定。
- **函数模板没有特化**（§8.3），写一个重载：tf-specialization。
- **`,`、`&&`、`||`、一元 `&`、`new`、`delete`、`co_await` 不能重载**（§5.6）：oper-comma、oper-logical、oper-unary-amp、oper-new-delete、oper-co-await。
- 转换运算符不能用名字调用（`a.operator int32_t()`，§5.6）：oper-conversion-call。
- 操作数不会为了内建运算符而转换（§5.6）：oper-subscript-on-builtin、built-ptr-arith-class-index。
- `{...}` 不写类型时只能做初始值（§3.2）：oper-subscript-braces。`bool` 不是数，没有位运算（§3.1）：built-assign-compound-bool。不会只拷贝基类的那部分（§5.7）：oper-assign-virtual。

## 逐条

| 条目 | 规则 | 类别 | 例子和说明 |
|---|---|---|---|
| [over.over]/1 | 目标：初始化、赋值、参数、`return`、转换 | 同 | ov-init、ov-assign、ov-param、ov-return、ov-static-cast、ov-member-init、ov-array-init、ov-ctor-param |
| /1 | 目标是模板的值参数 | 异 | ov-tmpl-value-arg |
| /1 | 名字可以加 `&` 和括号 | 同 | ov-parens、ov-exact-type-only |
| /2 | 类型要完全相同 | 同 | ov-no-match、ov-no-match-return-type、ov-exact-type-only、ov-top-level-const |
| /3 | 函数模板按目标类型推导 | 同 | tf-init、tf-deduce、tf-partly-written、tf-param、tf-return、tf-value-param、tf-variadic |
| /3 | 只看声明，`auto` 返回类型要检查函数体 | 同 | tf-auto-return、tf-auto-return-deduce、tf-unused-body-error |
| /4 | 静态和非静态的成员函数 | 同 | ov-static-member、ov-static-and-member、ov-static-member-inherited、tf-member-static、tf-static-of-class-template |
| /5 | 约束不成立的不算；不是模板的优先；更特化的、约束更强的优先 | 同 | tf-fn-beats-template、tf-more-specialized、tf-constrained、tf-constraint-fails |
| /5 | 剩下几个就是错误 | 同 | tf-ambiguous、tf-auto-not-enough、ov-auto |
| | 选中的函数被删除、是私有的 | 同 | ov-deleted、ov-private-overload |
| [over.oper.general]/1 | 哪些运算符可以重载 | 异 | oper-names、oper-no-new-names；不能的见上 |
| /4 | 用函数的写法调用：`a.operator+(b)` | 同 | oper-explicit-call、oper-address-of-operator |
| /7 | 参数里要有类或枚举 | 同 | oper-no-class-param、oper-pointer-param、oper-enum |
| /8 | `+=` 不会从 `+` 得来，`++` 也不会 | 同 | oper-plus-does-not-give-compound、oper-inc-not-from-plus |
| /9 | 没有默认实参，参数个数固定 | 同 | oper-default-argument、oper-too-many、oper-too-few |
| [over.unary]、[over.binary] | 成员或非成员 | 同 | oper-unary-binary、oper-virtual、oper-template、oper-explicit-object、oper-constexpr |
| [over.ass] | `operator=` 是成员；派生类的遮住基类的 | 同 | oper-assign-nonmember、oper-assign-hidden-in-derived、oper-assign-hidden-using |
| [over.call] | `operator()` 参数随意，可以有默认实参，可以 `static` | 同 | oper-call-many、oper-default-argument-call、oper-static-call、oper-call-nonmember |
| [over.sub] | `operator[]` 参数随意 | 同 | oper-subscript-zero、oper-subscript-pack、oper-subscript-nonmember |
| [over.ref] | `->` 的结果再用 `->` | 同 | oper-arrow-chain、oper-arrow-params、oper-arrow-returns-int、oper-arrow-nonmember |
| [over.inc] | 后置的多一个 `int` 参数，值是 0 | 同 | oper-inc-both、oper-inc-marker-value、oper-inc-post-only、oper-inc-pre-only |
| [over.built] | 内建运算符当候选 | 异 | 类的操作数不为它们转换：built-ptr-arith-class-index；内建类型之间：built-enum-ternary、built-function-pointer-compare、built-nullptr-compare |
| [over.literal] | `operator""_km` | 无 | lit-*，报错说明没有实现（§1） |

## 留下的问题

- **用户定义字面量**：没有实现，也还没有决定要不要。`std::string{"x"}`、`std::chrono::milliseconds{10}` 都写得出来，缺的只是短写法。审标准库的 [string.literals]、[time.duration.literals] 时再定。
- 泛型 lambda 转成函数指针：审 [temp.deduct] 时做，见 `expr.prim.md`。
