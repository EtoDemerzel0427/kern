# [expr] 审计（二）：基本表达式

对照 N4950 的 7.5（[expr.prim]）：字面量、`this`、括号、名字、lambda、fold、`requires` 表达式，2026-12-21。做法见 `docs/audit-plan.md`，第 7 章的分块见 `docs/audit/expr.conv.md`。

对照程序在 `test/audit/expr-prim.kn`（Kern）和 `test/audit/Inputs/expr-prim.cpp`（C++）。手动对照：

```bash
python3 utils/audit.py --kernc "build/bin/kernc --no-cache" --cxx "clang++ -std=c++23" test/audit/expr-prim.kn
```

结果：49 个例子，Kern 和 clang 23 一致，或者不一致的地方标明了原因。

类别：**同** = 和 C++ 一样；**异** = 有意不同，spec 里写明了；**无** = 还没实现；**不适用** = Kern 没有这个语言特性。

## 审计中改的

**以前报错、现在和 C++ 一样的：**

- **成员函数里的 `Base::m`**：`B::b = 5;`、`return B::b + D::b;`，以前报"每个对象都有的成员，要通过对象用"。C++ 里它是 `this->B::b`。成员函数 `B::f()` 本来就可以，数据成员不行。现在都可以，捕获了 `this` 的 lambda 里、编译期求值里也是。
- **不求值的地方不带对象写数据成员**（[expr.prim.id.general]/3.3）：`decltype(S::m)`、静态成员函数里的 `decltype(m)`、`requires { S::m; }`。`decltype(S::k)`（静态成员）以前给 `const int32_t&`，现在按声明的类型给 `const int32_t`。
- **`decltype(e)::name`**（[expr.prim.id.qual]/3）：以前只能当值用（`decltype(s)::k`），当类型用（`decltype(s)::type x;`、函数的返回类型、模板实参 `vector<decltype(s)::type>`）报错。
- **按名字用运算符函数**：`a.operator+(b)`、`p->operator()(x)`、`operator+(a, b)`、`S::operator()(x)`、派生类赋值里的 `Base::operator=(o)`。以前在 `.`、`->`、`::` 后面和表达式开头都不认 `operator`。
  - 顺带修了一个崩溃：按名字调用 `operator()`（`v.operator()(4)`），降级时当成了"调用结果对象的 `operator()`"，断言失败。
- **初始化捕获的 `x{e}`、`x(e)`**：审计时曾经加上，2026-12-31 去掉：和 `x = e` 意思相同，只留一种写法（spec §6.1）。
- **lambda 上的 `requires` 子句**：以前报"还没有实现"。两处都能写（模板参数后面、参数后面），泛型 lambda 的约束参加重载决议；模板里不是泛型的 lambda 也可以写，约束在造闭包类型时定下来。

**以前不报错、现在报错的：**

- **fold 的操作数只能是一项**（[expr.prim.fold]/1）：`(xs * 2 + ...)` 以前算成 `(xs*2) + ...`，C++ 不允许，现在报错并提示加括号。仓库里两个测试写了 `requires (sizeof(Ts) == 4 && ...)`，也是 C++ 不允许的，已改成 `((sizeof(Ts) == 4) && ...)`。
- **模板外面写错的 `requires` 表达式**（[expr.prim.req.general]/5）：`requires(A a) { a.nothing(); }` 写在普通函数里，以前是 `false`，现在报错，和 clang、gcc 一样。模板里照旧是 `false`；`requires { requires false; }` 合法但不成立，仍然是 `false`。`test/codegen/run-concepts.kn` 里有一处这样写的，改成通过 concept 问。

**报错更清楚的：**

- `p->~T()`：以前报"`.` 后面要成员名"，现在说 Kern 没有显式的析构函数调用，用 `std::destroy_at`。
- `requires(T t, ...)`：以前报"要一个类型"，现在说参数不能以 `...` 结尾。
- `{ t.f() } noexcept`：报完"Kern 没有 `noexcept`"以后不再连带报两个语法错误。
- `[x{a, b}]`：报一次错，然后按第一个值接着检查 lambda。

## 规则表

### [expr.prim.literal]、[expr.prim.this]、[expr.prim.paren]

| 条款 | 规则 | 类别 | 例子 / spec |
|---|---|---|---|
| [expr.prim.literal]/1 | 字面量的类型按写法定；字符串字面量是左值（数组） | 异（字符串） | 字符串字面量是 `std::string_view` 的值（§1）：literal1-string-literal-is-not-an-lvalue |
| [expr.prim.this]/1～4 | 成员函数、默认成员初始化里的 `this`；`const` 成员函数里指向 `const` | 同 | this-in-member-function-and-initializer |
| [expr.prim.this]/5 | 别处不能用 `this` | 同 | this-in-static-member-function、this-outside-a-class |
| [expr.prim.paren]/1 | `(E)` 和 `E` 的类型、值类别相同 | 同 | paren1-same-value-category |

### [expr.prim.id]

| 条款 | 规则 | 类别 | 例子 / spec |
|---|---|---|---|
| [expr.prim.id.general]/2 | 匿名 union 的成员 | 不适用 | 没有匿名 union（§4.6） |
| [expr.prim.id.general]/3 | 非静态成员要有对象：成员访问、隐式的 `this`，或者不求值的操作数 | 同 | id3-member-without-object-evaluated、id3-member-without-object-unevaluated（审计中改的）、id3-unevaluated-still-checks-access |
| [expr.prim.id.general]/4 | 名字指向一组重载时做重载决议 | 同 | §6 |
| [expr.prim.id.unqual]/1～3 | 名字要先声明；lambda 里用到外面的局部变量要捕获 | 同 | capture4-variable-outside-functions |
| [expr.prim.id.unqual]/4 | 可以隐式移动的实体：`return` 局部变量、右值引用参数时移动 | 同 | unqual4-implicit-move-on-return |
| [expr.prim.id.qual]/1～2、5 | 带限定的名字；静态成员是左值；成员函数里 `Base::m` 是 `this->Base::m` | 同 | qual-static-member-through-class、qual-base-member-in-member-function（审计中改的） |
| [expr.prim.id.qual]/3 | `::` 指全局命名空间；`decltype(e)::` 指 `e` 的类 | 同 | 前导 `::` 见 `docs/audit/basic.names.md`；qual3-decltype-nested-name（审计中改的） |
| [over.oper.general]/1（相关） | `operator@` 作为名字 | 同 | qual-operator-function-id（审计中改的） |
| [expr.prim.id.dtor] | 显式调用析构函数、对标量的伪析构 | 异 | dtor-explicit-call：用 `std::destroy_at`（§5.3） |

### [expr.prim.lambda]

| 条款 | 规则 | 类别 | 例子 / spec |
|---|---|---|---|
| general/2 | lambda 表达式是纯右值，结果是闭包对象 | 同 | §6.1 |
| general/2（C++20） | 不求值的操作数里的 lambda | 同（`static_assert` 等），无（类型别名） | lambda-in-decltype：`using L = decltype([]{...});` 还不行（§6.1） |
| general/4 | `mutable`、`constexpr`、`consteval`、`static` 各写一次；`constexpr` 和 `consteval` 不能都写 | 同 | lambda4-specifiers-at-most-once |
| general/5、6 | 没写参数表就是 `()`；`auto` 参数或模板参数表使它成为泛型 lambda | 同 | §6.1 |
| general、[temp.pre]/9 | `requires` 子句：模板参数后面、参数后面 | 同 | lambda-requires-clause、lambda-requires-clause-not-satisfied、lambda-requires-clause-in-template、lambda-requires-clause-without-template（审计中改的） |
| closure/1 | 每个 lambda 表达式有自己的闭包类型 | 同 | lambda2-closure-types-are-unique |
| closure/3～5 | `operator()` 是 `const` 的，除非 `mutable`；能 `constexpr` 时就是；`static` lambda 的是静态的 | 同 | lambda-constexpr-by-default、lambda-consteval、lambda-closure5-static-call-operator |
| closure/8 | 不捕获的 lambda 转成函数指针 | 同 | lambda-closure8-to-function-pointer |
| closure/9～11 | 不捕获的泛型 lambda 转成函数指针 | 同 | lambda-closure9-generic-to-function-pointer：按目标类型推导模板实参（§6.1），审 [temp.deduct] 时补上 |
| closure/14 | 不捕获时有默认构造和赋值，捕获了就没有 | 同 | lambda-closure13-default-constructor-and-assignment |
| closure/15 | 闭包类型有析构函数 | 同 | §6.1 |
| [expr.prim.lambda]（位置） | 默认成员初始化、默认参数里的 lambda | 无 | lambda-in-default-member-initializer（§6.1）：这两处在使用的地方检查，要做成同一个闭包类型还没有做 |

### [expr.prim.lambda.capture]

| 条款 | 规则 | 类别 | 例子 / spec |
|---|---|---|---|
| /2 | `&` 默认之后不能再写 `&x`，`=` 默认之后不能再写 `x`；同一个名字只捕获一次；`[=, this]` 可以 | 同 | capture2-redundant-with-default、capture2-twice、capture2-this-with-default |
| /3、4 | 只能捕获局部实体；函数之外的 lambda 不能有默认捕获 | 同 | capture4-variable-outside-functions；§6.1 |
| /5 | 捕获和参数不能同名 | 同 | capture5-capture-and-parameter |
| /6 | 初始化捕获：`x = e`、`x{e}`、`x(e)`、`&x = e`、包 `...ys = xs` | 同（`{e}`、`(e)` 异） | capture6-init-capture-forms、capture6-init-capture-brackets、capture6-init-capture-one-value |
| /7～9 | 隐式捕获：用到的局部实体；`[=]` 隐式捕获 `this`（C++20 起废弃） | 同（`this` 异） | capture-implicit-this：`[=]` 不捕获 `this`，要写 `[=, this]` 或 `[=, *this]`（§6.1） |
| /10～13 | 按值捕获的是成员，lambda 创建时拷贝；按引用的指向原对象 | 同 | capture10-copy-is-made-when-the-lambda-is |
| /14 | 内层 lambda 的捕获经过外层 | 同 | capture14-nested-lambda-captures-from-enclosing |
| /15 | 捕获按顺序初始化 | 同 | capture15-initialization-order |
| /16 | 按引用捕获的局部变量死了以后调用是 UB | 异（一部分） | 直接 `return` 按引用捕获局部变量的 lambda 报错（§6.1）；别的情况和 C++ 一样不检查 |
| /17 | 捕获里的包展开 | 同 | capture6-init-capture-forms；§6.1 |

### [expr.prim.fold]

| 条款 | 规则 | 类别 | 例子 / spec |
|---|---|---|---|
| /1 | 操作数是一项（cast-expression） | 同 | fold1-operand-is-one-term（审计中改的） |
| /2、3 | 一元左、右 fold，二元 fold；两边的运算符相同 | 同 | fold2-forms、fold3-same-operator |
| [temp.variadic]/11（相关） | 空包只有 `&&`、`\|\|`、`,` 有值 | 同 | fold-empty-pack；逗号 fold 是 Kern 里逗号唯一的用法（§8.5） |

### [expr.prim.req]

| 条款 | 规则 | 类别 | 例子 / spec |
|---|---|---|---|
| general/1～3 | `requires` 表达式是 `bool` 的纯右值 | 同 | req-kinds-of-requirements |
| general/2 | 里面的表达式不求值 | 同 | req2-operands-not-evaluated |
| general/4 | 参数不能有默认值，不能以 `...` 结尾 | 同 | req4-no-default-argument、req4-no-ellipsis |
| general/5 | 模板里写错是 `false`；模板外写错是错误 | 同 | req5-invalid-outside-template（审计中改的）；§8.7 |
| simple、type、nested | 简单要求、类型要求、嵌套要求 | 同 | req-kinds-of-requirements |
| compound/1 | `{ e } -> C`：`C<decltype((e))>` 成立 | 同 | req-kinds-of-requirements；`->` 后面只认 concept（§8.7）。`same_as` 以外的 concept 以前先去掉引用，审标准库时改成一样，见 `lib.support.md` 的 arrow-reference |
| compound/1 | `{ e } noexcept` | 不适用 | 没有异常，没有 `noexcept`：req-compound-noexcept（§9） |

## 留下的问题

- 泛型 lambda 转函数指针：审 [temp.deduct] 时做好了，见 `temp.deduct.md`。函数模板当值用（`FP p = twice;`）已经有了，见 `over.over.md`。
- 默认成员初始化、默认参数里的 lambda，类型别名里的 `decltype([]{...})`：Kern 在使用的地方检查这些写法，每处会造一个新的闭包类型，而 C++ 里它们是同一个类型（比如 lambda 里的 `static` 变量只有一份）。要先定下闭包类型归谁，再做。
- `D::B::b`（通过派生类找到基类的注入类名）不认，留到 [class] 审计。
