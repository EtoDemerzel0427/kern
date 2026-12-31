# [expr] 审计（四）：一元表达式

对照 N4950 的 7.6.2（[expr.unary]）：`*`、`&`、`+`、`-`、`!`、`~`、`++x`、`--x`、`co_await`、`sizeof`、`alignof`、`noexcept(e)`、`new`、`delete`，2026-12-22。做法见 `docs/audit-plan.md`，第 7 章的分块见 `docs/audit/expr.conv.md`。

对照程序在 `test/audit/expr-unary.kn`（Kern）和 `test/audit/Inputs/expr-unary.cpp`（C++）。手动对照：

```bash
python3 utils/audit.py --kernc "build/bin/kernc --no-cache" --cxx "clang++ -std=c++23" test/audit/expr-unary.kn
```

结果：51 个例子，Kern 和 clang 23 一致，或者不一致的地方标明了原因。

类别：**同** = 和 C++ 一样；**异** = 有意不同，spec 里写明了；**无** = 还没实现；**不适用** = Kern 没有这个语言特性。

## 审计中改的

**以前报错、现在和 C++ 一样的：**

- **`sizeof` 表达式**：`sizeof(x)`、`sizeof x`、`sizeof s.m`、`(sizeof(xs) + ...)`。以前只能写类型。`sizeof x` 当成 `sizeof(decltype(x))` 处理，所以操作数不求值，在模板、数组大小、`static_assert` 里都能用。
- **`&S::g`，`g` 是静态成员函数**：以前报"不能取临时值的地址"，只能写不带 `&` 的 `S::g`。
- **`o.g`、`&o.g`、`p->g`，`g` 是没有重载的静态成员函数**：是指向它的指针，`o` 照样求值（[expr.ref]/6.3，上一块漏掉的）。有重载时 C++ 只允许调用，Kern 也报错。
- **`+p`、`+f`、`+[](int32_t x) {...}`**：审计时曾经加上，2026-12-31 去掉：`+` 只用于数字，函数指针写出类型来要（spec §7.1）。
- **lambda 里只在 `sizeof`、`decltype`、`requires` 里提到的变量不算用到**（[expr.prim.lambda.capture]/7）：以前 `[] { return sizeof(decltype(x)); }` 要求捕获 `x`，`[=]` 会多捕获一份，闭包变大（C++ 是 1 字节，Kern 是 4）。成员和 `this`、参数包、嵌套的 lambda 也一样。审 7.5 时没有发现。

**报错改好的：** `new`、`delete`、`co_await`、`noexcept(e)`、`typeid` 只报一条"不是 Kern 的一部分"，后面不再跟着"没有声明的名字"或语法错误。

## 规则表

| 条款 | 规则 | 类别 | 例子 / 说明 |
|---|---|---|---|
| [expr.unary.op]/1 | `*p` 是左值；`p` 要是指向对象或函数的指针 | 同 | op1-indirection、op1-indirection-needs-an-object-pointer、op1-indirection-through-void |
| [over.built] | 类对象经过转换函数用内建运算符：`-w`、`*lambda` | 异 | op-through-a-conversion-function、op1-indirection-of-a-lambda。不做（§5.6），二元运算符也一样 |
| [expr.unary.op]/3 | `&` 的操作数是左值；结果带上对象的 `const` | 同 | op3-address、op3-address-of-a-prvalue |
| /3 | 字符串字面量的地址 | 异 | op3-address-of-a-string-literal：字面量是 `std::string_view` 的值（§3.1） |
| /3.2 | 静态成员函数的地址 | 同 | op3-address-of-a-static-member-function（审计中改的）、op3-overloaded-static-member-function-through-an-object、op3-address-of-a-private-static-member-function |
| /4 | `&S::m` 是成员指针；加了括号就不是 | 无 | op4-pointer-to-member：没有成员指针（§4.3）；op4-qualified-name-in-a-member-function：`&(S::a)` 同 |
| /5 | 重载的 `operator&` | 异 | op5-overloaded-address：不能重载（§5.6），所以 `&` 永远取地址 |
| /6 | 重载函数的地址由上下文决定是哪一个 | 同 | op6-address-of-an-overloaded-function、op6-which-function-is-not-known |
| /7 | `+` 用于数字、指针；函数和 lambda 先转成指针 | 异（指针） | op7-plus、op7-plus-of-a-pointer、op7-pointer-to-a-lambda、op7-plus-of-a-lambda-that-captures |
| /7、8、10 | 先做整数提升 | 异 | op7-no-promotion：结果是操作数自己的类型（§4.2） |
| /8 | `-`；无符号数按 2^n 取模 | 同 | op8-minus、op8-minus-of-a-pointer |
| /7、8 | `bool`、`char` 当数字用 | 异 | op8-minus-of-bool-and-char（§3.1） |
| /9 | `!` 的操作数按条件转成 `bool` | 同（类），异（数字、指针） | op9-not、op9-not-of-a-number-or-pointer（§7.1） |
| /10 | `~` 用于整数 | 同 | op10-complement、op10-complement-of-a-float |
| [over.unary] | 类自己的一元运算符 | 同 | op-overloaded |
| [expr.pre.incr]/1、2 | 操作数是能改的左值，结果是它自己；`bool` 不行 | 同 | incr1-prefix、incr1-operand、incr2-decrement-of-bool |
| [expr.await] | `co_await` | 不适用 | await-co-await：没有协程 |
| [expr.sizeof]/1 | 类型或者不求值的表达式；不能是函数、`void` | 同 | sizeof1-type、sizeof1-expression（审计中改的）、sizeof1-in-a-template、sizeof1-operand、sizeof1-function-or-void、sizeof1-type-of-a-function、sizeof1-type-without-parentheses |
| /1 | `sizeof(int32_t(*)(int32_t))` | 同 | sizeof1-function-pointer-type（审 [dcl.decl] 时加的） |
| [expr.prim.lambda.capture]/7 | 不求值的操作数不引起捕获 | 同 | sizeof1-lambda-does-not-capture、sizeof1-lambda-pack（审计中改的）、sizeof1-lambda-still-has-to-capture |
| [expr.sizeof]/2 | 引用给被引用的类型的大小；类算上末尾的填充 | 同 | sizeof2-reference-and-padding |
| /3 | 函数、数组不转成指针 | 同（函数），不适用（C 数组） | sizeof1-function-or-void |
| /4 | `sizeof...(包)` | 同 | sizeof4-pack |
| /5 | 结果是 `size_t` 类型的常量 | 同 | sizeof5-type、sizeof1-expression |
| [expr.alignof]/1–3 | 操作数是完整的对象类型，引用给被引用的类型 | 同 | alignof1-type、alignof1-void；`alignof(x)` 是扩展，clang 接受：alignof1-expression |
| [expr.unary.noexcept] | `noexcept(e)` | 不适用 | noexcept-operator：没有异常 |
| [expr.new]、[expr.delete] | `new`、`delete` | 不适用 | new-delete；对应的库函数见 §11：new-delete-library |

## 留下的问题

- **类对象经过转换函数使用内建运算符**（`-w`、`w + 1`、`*lambda`）：审 [over] 时定下来不做（§5.6），写一个转换运算符不等于给这个类全部的算术和比较，见 `over.match.md`。报"没有给它声明 `operator-`"，要写 `-int32_t(w)`。
