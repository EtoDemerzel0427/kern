# [enum] 审计：枚举

对照 N4950 9.7 [enum] 全部条款（[dcl.enum]、[enum.udecl]），2026-12-23。做法见 `docs/audit-plan.md`。

对照程序在 `test/audit/enum.kn`（Kern）和 `test/audit/Inputs/enum.cpp`（C++）。手动对照：

```bash
python3 utils/audit.py --kernc "build/bin/kernc --no-cache" --cxx "clang++ -std=c++23" test/audit/enum.kn
```

结果：60 个例子，Kern 和 clang 23 一致，或者不一致的地方标明了原因。

类别：**同** = 和 C++ 一样；**异** = 有意不同，spec 里写明了；**无** = 还没实现；**不适用** = Kern 没有这个语言特性。

## 审计中改的

- **函数里的枚举和类型别名，在 lambda 里能用了。** 以前报"不是可用的类型"。更糟的是外面有同名的枚举时不报错，直接用了外面那个，算出错的结果。`using enum` 带进来的名字也一样，以前在 lambda 里找不到。现在外层函数里的类型和枚举名在 lambda 里都看得见，不用捕获；同名的捕获和更里层的变量优先（enum11-local-in-lambda、udecl2-lambda）。
- **被变量遮住的局部枚举**，写 `E::B` 时能认出来，和 C++ 一样，`::` 前面只找类型。以前只对函数外面的枚举有效（enum11-hidden-by-variable）。
- **名字的值可以是能隐式转成整数的类对象，只要值放得下**：`enum class E : uint8_t { C = W{9} }`，`W` 转成 `int32_t`。以前要求转换运算符给出的类型正好能无损地变成 `uint8_t`（enum2-converted-constant）。
- **模板里的枚举和别名不能和模板参数同名**，以前不报（enum11-template-parameter-name）。
- **`enum class [[nodiscard]] Status { ... }`** 可以写了，返回它的调用被丢掉时警告（enum1-nodiscard、`test/sema/nodiscard.kn`）。以前是看不懂的语法错误。
- 报错说清楚了的：两个名字之间缺逗号；`enum class E e;`；在类外面定义类的枚举（`enum class S::E`）；`static enum class E`；底层类型写成 `char`、`bool`；值是 `char`、`bool`；`using E::A;`。

## 有意和 C++ 不同的

- **只有 `enum class`**，底层类型只能是整数类型。`char` 和 `bool` 在 Kern 里不是整数类型（§4.2），所以也不行：写 `uint8_t` 和 `uint8_t('B')`。
- **枚举只和整数互相转换**。转成别的枚举、`bool`、`double` 要先转成整数；`E{0}` 是初始化，不是转换，报错。
- **`using enum` 只能写在函数里**，不能写在类里和命名空间作用域；也没有只带进一个名字的 `using E::A;`，写成常量就行：`constexpr E A = E::A;`。理由见 spec §4.6。
- 没有不透明的枚举声明 `enum class E : int32_t;`：声明不分先后（§2），用不着。
- 没有 `default` 的 `switch` 遇到没有名字的值时停止程序，C++ 里是未定义行为（§4.6）。

## 逐条

| 条款 | 内容 | 类别 | 例子和说明 |
|---|---|---|---|
| [dcl.enum]/1 | 语法：底层类型、末尾的逗号、没有名字的枚举 | 同 | enum1-forms、enum1-no-name、enum1-commas |
| /1 | 属性 | 同 | enum1-nodiscard；其他的见 `docs/audit/dcl.attr.md` |
| /1 | 定义的同时声明变量 | 异 | enum1-declares-variable（§4.6） |
| /1 | `constexpr`、`static` 等说明符 | 同 | enum1-specifiers |
| /2 | 不限作用域的 `enum`，`enum struct` | 异 | enum1-unscoped、enum1-enum-struct（§4.6） |
| /2 | 底层类型是整数类型，忽略 cv | 同 | enum2-underlying-type、enum2-underlying-not-integer、enum2-underlying-auto |
| /2 | 底层类型是 `bool`、`char` | 异 | enum2-underlying-bool、enum2-underlying-char、enum2-character-codes（§4.6） |
| /2 | 值：从 0 开始、前一个加一、写出来的 | 同 | enum2-values、enum2-duplicate |
| /2 | 值是转换后的常量表达式 | 同 | enum2-converted-constant、enum2-does-not-fit、enum2-wrong-value |
| /2 | 值是 `bool`、`char` | 异 | enum2-bool-and-char-values（§4.2） |
| /2 | 名字在它的值之后才声明 | 同 | enum2-point-of-declaration |
| /3 | 不透明的声明 | 异 | enum3-opaque、enum3-no-order（§2） |
| /3 | 重复定义 | 同 | enum4-redefined |
| /4 | 在类外面定义类里声明的枚举 | 不适用 | 没有不透明的声明；定义一个类里没有的，报错：enum4-out-of-class |
| /5 | 花括号里名字的类型是底层类型，之后是枚举 | 同 | enum5-type-inside、enum5-arithmetic-inside；`uint8_t` 相加不提升，异：enum5-no-promotion（§4.2） |
| /5 | 加一之后放不下 | 同 | enum5-one-too-many |
| /6 | 默认是 `int`（Kern 是 `int32_t`） | 同 | enum1-forms |
| /7 | 不限作用域的枚举的底层类型 | 不适用 | |
| /8 | 底层类型的每个值都是枚举的值 | 同 | enum8-values、enum1-forms |
| /9 | 布局兼容 | 同 | 存成底层类型（§4.6） |
| /10 | 不隐式转换 | 同 | enum10-no-conversion、enum10-overloads |
| [expr.static.cast]/9、10 | 显式转换 | 同 | enum10-explicit；和整数以外的类型，异：enum10-explicit-other（§4.6） |
| [dcl.init.list]/3.8 | `E{0}` | 异 | enum10-list（§4.6） |
| [expr.rel]、[expr.eq]、[expr.spaceship] | 比较 | 同 | enum10-comparisons |
| [expr.prim.id.qual] | `E::A` 是纯右值 | 同 | enum10-names-are-values、enum10-names-are-not-objects |
| /11 | 名字的作用域，在类里、通过派生类 | 同 | enum11-scope、enum11-scope-errors |
| [basic.lookup.qual] | `::` 前面只找类型 | 同 | enum11-hidden-by-variable |
| [expr.prim.lambda] | 函数里的枚举和别名在 lambda 里 | 同 | enum11-local-in-lambda |
| [temp.local]/6 | 不能用模板参数的名字 | 同 | enum11-template-parameter-name |
| [temp.param] | 做模板的值参数 | 同 | enum11-template-argument |
| [stmt.switch] | 没有名字的值 | 异 | enum-switch-any-value（§4.6） |
| [enum.udecl]/1 | 取枚举的名字，可以是别名，要能访问 | 同 | udecl1-function、udecl1-not-an-enum、udecl1-keyword |
| /1 | 不能依赖模板参数 | 异 | udecl1-dependent：Kern 接受，模板的函数体在实参确定之后才检查（§4.6） |
| /2 | 相当于声明每个名字：遮住外层的，冲突报错 | 同 | udecl2-hides、udecl2-conflicts、udecl2-after-use、udecl2-switch、udecl2-lambda、udecl2-lambda-variable-between |
| /3 | 在类里：名字成为类的成员 | 异 | udecl3-class（§4.6） |
| /2 | 在命名空间作用域 | 异 | udecl3-namespace（§4.6） |
| [namespace.udecl] | `using E::A;` | 异 | udecl-one-name（§4.6） |

## 留下的问题

- `enum class E { E, F }; using enum E;` 之后单独写 `E`，C++ 是那个名字，Kern 当成类型，报错并说明。枚举和它的名字同名才会遇到。
- `std::hash` 当时不支持枚举，审标准库时加上了（`lib.utility.md`）。`std::to_underlying`、`std::underlying_type_t`、`std::is_enum_v` 在审标准库时加上了（`lib.support.md`）。
