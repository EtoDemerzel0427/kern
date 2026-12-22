# [expr] 审计（五）：C 风格转换、成员指针、乘除、加减、移位

对照 N4950 的 7.6.3～7.6.7：[expr.cast]、[expr.mptr.oper]、[expr.mul]、[expr.add]、[expr.shift]，2026-12-22。做法见 `docs/audit-plan.md`，第 7 章的分块见 `docs/audit/expr.conv.md`。常用算术转换在那一块已经审过。

对照程序在 `test/audit/expr-binary.kn`（Kern）和 `test/audit/Inputs/expr-binary.cpp`（C++）。手动对照：

```bash
python3 utils/audit.py --kernc "build/bin/kernc --no-cache" --cxx "clang++ -std=c++23" test/audit/expr-binary.kn
```

结果：40 个例子，39 个和 clang 23 对照过，一致，或者不一致的地方标明了原因。剩下一个（`mul4-quotient-that-does-not-fit`）在 C++ 里没有定义，没有对应的程序。

类别：**同** = 和 C++ 一样；**异** = 有意不同，spec 里写明了；**无** = 还没实现；**不适用** = Kern 没有这个语言特性。

## 审计中改的

**结果不对的：**

- **`1 << n` 里的 `1` 取了 `n` 的类型。** `n` 是 `uint8_t` 时 `1` 也成了 `uint8_t`，`1 << 10` 停止程序，C++ 得到 1024；`n` 是 `int64_t` 时结果是 `int64_t`，C++ 是 `int`。移位的结果是左操作数的类型，和位数无关（[expr.shift]/1），所以现在 `1` 看整个式子用在哪里，没有别的线索时是 `int32_t`（§1）。

**以前报错、现在能写的：**

- **只由字面量组成的式子和单个字面量一样对待**：`x & (1 + 2)`、`x == (1 << 3)`（`x` 是 `uint64_t`）、`v[1 - 1]` 以前报"类型不同"或者找不到 `operator[]`。连同 `m & (1 << n)`，C++ 代码里很常见。
- **类里的 `friend T operator-(T, T) = delete;`** 以前报"没有这个函数"（[dcl.fct.def.delete]）。

**新加的检查：** 只由字面量组成的式子，结果放不下就报错：`uint8_t a = 100 * 3;` 以前悄悄得到 44，`1 << 32` 以前到运行时才停止。clang 只警告。

**报错改好的：**

- C 风格转换每处只报一条，`(int)x`、`(unsigned)x`、`(decltype(a))x`、`(std::string)x`、`(typename T::type)x`、`(struct S)x`、`(int32_t(*)(int32_t))p` 以前报的是语法错误。目标是指针或引用时建议里提到 `const_cast` 和 `reinterpret_cast`。C 的 `(S){1}` 单独说明。
- `s.*m`、`p->*m`、`operator->*` 说明没有成员指针，以前是"需要成员名"。
- `p->~T();`、`int32_t S::* p;` 这类报错以后会多跳过一条语句，下一条语句里的错误报不出来。
- `f(int, unsigned)` 这样没有参数名的 C++ 类型，按同宽的 Kern 类型继续检查。

## 规则表

| 条款 | 规则 | 类别 | 例子 / 说明 |
|---|---|---|---|
| [expr.cast]/1–5 | `(T)x` | 异 | cast1-cast-notation：没有（§4.3）；各种写法的报错见 `test/parse/c-style-casts.kn` |
| /4.6–4.8 | C 风格转换可以转到不可访问的基类 | 不适用 | 只有 public 继承（§5.7） |
| [expr.cast]/2、[dcl.ambig.res] | `(a) - b`、`(f)(3)` 不是转换 | 同 | cast2-parentheses-that-are-not-casts |
| [expr.mptr.oper]/1–6 | `.*`、`->*` | 无 | mptr2-pointer-to-member：没有成员指针（§4.3） |
| [over.oper] | 重载 `operator->*` | 异 | mptr1-overloaded-arrow-star（§5.6） |
| [expr.mul]/1、[expr.add]/1、[expr.shift]/1 | 从左到右结合，以及三者的优先级 | 同 | mul1-grouping |
| [expr.mul]/2 | `*`、`/` 用于数，`%` 用于整数 | 同 | mul2-operands |
| /2 | `bool`、`char` 当数字用 | 异 | mul2-bool-and-char（§3.1） |
| /2 | 常用算术转换 | 异 | 两个操作数必须同类型（§4.2）：`expr.conv.md` |
| /4 | 商向零取整，`(a / b) * b + a % b == a` | 同 | mul4-quotient-and-remainder |
| /4 | 除以零没有定义 | 异 | 停止程序（§4.2）：mul4-remainder-by-zero，除法见 `expr-conv.kn`；浮点数按 IEEE 754：mul4-floating-division-by-zero |
| /4 | 商放不下没有定义（`INT_MIN / -1`） | 异 | mul4-quotient-that-does-not-fit、mul4-constant-quotient-that-does-not-fit：回绕（§4.2） |
| [expr.const]/5.8 | 除以零不是常量 | 同 | mul4-constant |
| [expr.add]/1、2 | 两个数；指针和整数；两个同类型的指针相减 | 同 | add1-operands、add1-pointers-to-void-and-functions |
| /1 | 指针加 `bool`、`char`；`char` 的算术 | 异 | add1-pointer-and-bool-or-char、add1-char-arithmetic（§3.1） |
| /3 | 和、差；无符号数按 2^n 取模 | 同 | add3-numbers；有符号溢出回绕（§4.2）：`basic-types.kn` 的 fund4 |
| /4 | `p + j`、`j + p`、`p - j`，`j` 是任何整数类型；结果是 `p` 的类型 | 同 | add4-pointer-and-integer、add4-null-and-single-objects |
| /4.3 | 超出数组没有定义，所以不是常量 | 同 | add4-out-of-the-array-in-a-constant、add4-from-member-to-member；运行时不检查，和 C++ 一样（§4.3） |
| /5 | `p - q` 是 `ptrdiff_t`，以元素为单位；两个空指针是 0 | 同 | add5-pointer-difference、add4-null-and-single-objects |
| /5.3 | 不同数组的指针相减没有定义，所以不是常量 | 同 | add5-different-objects-in-a-constant |
| /6 | 指针的类型和元素类型不同时没有定义 | 同 | 不检查，和 C++ 一样 |
| [expr.shift]/1 | 操作数是整数；结果是左操作数的类型 | 同 | shift1-operands、shift1-type-of-the-result（审计中改的） |
| /1 | `bool`、`char` 当数字用；先做整数提升 | 异 | shift1-bool-and-char（§3.1）、shift1-no-promotion（§4.2） |
| /1 | 位数为负或者不小于位宽时没有定义 | 异 | 停止程序（§4.2）：shift1-amount-out-of-range、shift1-negative-amount、shift1-amount-wider-than-the-operand；不是常量：shift1-constant |
| /2、3 | `<<` 按 2^n 取模；`>>` 向下取整 | 同 | shift2-value |
| /4 | 左操作数先算 | 同 | shift4-order；Kern 所有二元运算都是（§7.1） |
| [temp.names]/4 | 模板实参里的 `>>` | 同 | shift1-closing-angle-brackets |
| [over.binary] | 类自己的运算符 | 同 | op-overloaded、op-deleted-friend（审计中改的） |
| [lex.icon] | 只由字面量组成的式子的类型 | 异 | literal-arithmetic（值和 C++ 一样）、literal-arithmetic-in-a-wider-type、literal-arithmetic-that-does-not-fit（§1） |

## 留下的问题

- 类对象经过转换函数使用内建运算符（`w + 1`）仍然没有，和一元运算符一起留到审 [over] 时，见 `expr.unary.md`。
