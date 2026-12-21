# [expr] 审计（一）：表达式的性质和标准转换

对照 N4950 的 7.1～7.4：[expr.pre]、[expr.prop]（值类别、类型、上下文）、[conv]（标准转换）、[expr.arith.conv]（常用算术转换），2026-12-21。做法见 `docs/audit-plan.md`。

第 7 章分几块审：

1. 7.1～7.4（这一块）
2. 7.5 基本表达式（[expr.prim]，包括 lambda、`requires`）
3. 7.6 复合表达式，分几次：后缀、一元、类型转换、算术和移位、比较、条件和赋值
4. 7.7 [expr.const] 已经审过（`docs/audit/expr.const.md`）

对照程序在 `test/audit/expr-conv.kn`（Kern）和 `test/audit/Inputs/expr-conv.cpp`（C++）。手动对照：

```bash
python3 utils/audit.py --kernc "build/bin/kernc --no-cache" --cxx "clang++ -std=c++23" test/audit/expr-conv.kn
```

结果：34 个例子，Kern 和 clang 23 一致，或者不一致的地方标明了原因。

类别：**同** = 和 C++ 一样；**异** = 有意不同，spec 里写明了；**无** = 还没实现；**不适用** = Kern 没有这个语言特性。

## 审计中改的

**以前报错、现在和 C++ 一样的：**

- 给临时的类对象赋值：`make() = s;`、`T{} = t;`、`at(a, i) = 7;`（`at` 返回一个代理对象，`operator=` 写穿过去）。以前 spec §5.6 规定"赋值只能对左值做"，这些都报错。这条规定挡住的是写错的代码，代价是代理对象（`vector<bool>` 的元素引用、`std::tie` 一类返回引用的元组）写不出来，而 C++ 已经有挡住它的办法：把 `operator=` 声明成 `&`。所以改成和 C++ 一样。内置类型和成员的赋值仍然要左值（`f() = 2;`、`make().x = 5;` 报错），和 C++ 一样。
  - 编译器生成的赋值对临时对象也能用：降级时左边是纯右值就先把它造出来，再赋值，编译期求值也一样。

**报错更准确的：**

- `int32_t back = d;`（`d` 是 `double`）以前的报错说"只有保留每个值的转换是隐式的"，`double d = n;`（`n` 是 `int32_t`）也这么说，可 `int32_t` 的每个值 `double` 都放得下。现在说"整数和浮点数之间从不隐式转换"，整数转浮点的再加一句"即使每个值都放得下"。
- `struct D : private B {};` 以前报完"只有 public 继承"就丢掉整个类，后面每次用 `D` 再报一个"'D' 不是可用的类型"。现在报一次，然后按 public 继承接着检查。`class D : B` 漏写 `public` 也是。

## 规则表

### [expr.pre]

| 条款 | 规则 | 类别 | 例子 / spec |
|---|---|---|---|
| /1、2 | 表达式；运算符可以重载，重载后按函数调用的规则 | 同 | §5.6 |
| /3 | 重载不改变语法、优先级和结合性 | 同 | §5.6 |
| /4 | 结果没有数学定义或超出类型的范围是 UB | 异 | 整数回绕（§4.2）；除以零：pre4-division-by-zero-in-constant（编译期报错，和 C++ 一样）、pre4-division-by-zero-at-run-time（运行时 trap）；浮点转整数饱和：pre4-float-to-int-out-of-range |
| /5 | 只有真正满足结合律、交换律时才能重新组合 | 同 | 回绕的整数运算满足结合律；浮点不重组，不融合（§4.2） |
| /6 | 浮点表达式可以用更高的精度算 | 异 | 不用：编译期和运行时结果相同，不融合乘加（§4.2、§10） |

### [basic.lval]

| 条款 | 规则 | 类别 | 例子 / spec |
|---|---|---|---|
| /1～3 | 左值、亡值、纯右值；泛左值、右值 | 同 | lval-categories-of-built-in-operators：`++x`、赋值、两边都是左值的 `?:` 是左值 |
| /4 | 亡值：`std::move`、返回右值引用的调用、右值的成员 | 同 | lval-address-of-xvalue：`&std::move(x)` 报错；lval-function-returning-reference |
| /5 | 纯右值初始化一个对象 | 同 | 直接在目的地构造（§5.4） |
| /6 | 需要纯右值时做左值到右值、数组到指针、函数到指针的转换 | 同 | 没有 C 数组（§1） |
| /7 | 需要泛左值时把纯右值实体化成临时对象 | 同 | lval-member-of-temporary、lval-class-prvalue-assignable |
| /9 | 纯右值的类型完整；类的纯右值不能是抽象类 | 同 | 抽象类不能构造（§5.7） |
| /10 | `const` 的左值和函数不能修改 | 同 | lval-scalar-prvalue-not-assignable；`const` 对象赋值报错（§4.4） |
| /11 | 通过不相似的类型访问对象是 UB（严格别名） | 异 | Kern 没有 `reinterpret_cast`，换类型读字节用 `std::bit_cast`（§4.2） |
| [over.match.oper]（相关） | 临时的类对象可以被赋值，`operator= &` 不行 | 同 | lval-class-prvalue-assignable、lval-ref-qualified-assignment（§5.6）。审计中改的，见上面 |

### [expr.type]、[expr.context]

| 条款 | 规则 | 类别 | 例子 / spec |
|---|---|---|---|
| [expr.type]/1 | 引用类型的表达式按被引用的类型算 | 同 | |
| [expr.type]/2 | 非类类型的纯右值去掉 `const` | 同 | |
| [expr.type]/3 | 复合指针类型：基类、更 `const` 的、`void*`、`nullptr` | 同 | type3-composite-pointer-type；成员指针不适用（没有成员指针，§4.3） |
| [expr.context]/1 | 不求值的操作数 | 同（`sizeof` 无） | context1-unevaluated-operand；`sizeof(表达式)` 还没有：context1-sizeof-expression（§7.1） |
| [expr.context]/2 | 丢弃值表达式 | 同 | `[[nodiscard]]` 的返回值被丢掉时警告，`void(...)` 表示有意丢掉 |

### [conv]

| 条款 | 规则 | 类别 | 例子 / spec |
|---|---|---|---|
| [conv.general]/1～3 | 标准转换序列；`T t = E;` 合法才能隐式转换 | 同 | 隐式转换的范围比 C++ 小，见下面各条 |
| [conv.general]/4 | 条件按上下文转成 `bool` | 异 | 条件必须是 `bool`：conv4-contextual-conversion-to-bool（§7.1） |
| [conv.general]/5 | 按上下文转成特定类型（`switch`、`delete`） | 同 | 类的转换运算符要标 `implicit` 才在这些地方用（§5.2） |
| [conv.lval] | 左值到右值 | 同 | 读未初始化的对象：不允许不初始化（§4.4） |
| [conv.array] | 数组到指针 | 不适用 | 没有 C 数组；字符串字面量是 `std::string_view`：conv-array-string-literal-to-pointer（§1） |
| [conv.func] | 函数到指针 | 同 | 函数名转成函数指针（§6） |
| [conv.rval] | 临时对象实体化 | 同 | lval-member-of-temporary |
| [conv.qual] | 加 `const` 的指针转换 | 同 | 6.7～6.8 审计中改过（`docs/audit/basic.types.md`）；type3-composite-pointer-type |
| [conv.prom] | 整数提升 | 异 | 没有提升：prom1-small-integers-are-not-promoted（§4.2）；没有位域，只有 `enum class`（§4.6） |
| [conv.fpprom] | `float` 转 `double` | 同 | fpprom-float-to-double |
| [conv.integral]/1、3 | 整数之间隐式转换，结果按 2^N 取模 | 异（隐式），同（结果） | 只有不丢值的才隐式：integral-implicit-narrowing（§4.2）；显式转换取模：integral-explicit-is-modulo；字面量必须放得下：integral-explicit-of-literal（§1） |
| [conv.integral]/2 | `bool` 转整数 | 异 | 显式写：`int32_t(b)`（§4.2） |
| [conv.double] | 浮点之间转换，舍入 | 异（隐式），同（结果） | `double` 转 `float` 要显式：double-implicit-narrowing；舍入：double-explicit-rounds |
| [conv.fpint]/1 | 浮点转整数，截断；超出范围 UB | 同（截断），异（超出范围饱和） | fpint-truncates、pre4-float-to-int-out-of-range |
| [conv.fpint]/2 | 整数转浮点，放不下时舍入 | 同 | fpint-truncates |
| [conv.fpint] | 两个方向都是隐式的 | 异 | 都要显式写：fpint-implicit（§4.2） |
| [conv.ptr]/1 | 空指针常量：`0` 或 `nullptr` | 异（`0`） | 只有 `nullptr`：ptr1-zero-as-null-pointer、ptr1-nullptr（§4.3） |
| [conv.ptr]/2 | 对象指针转 `void*` | 同 | ptr2-to-void-pointer-and-back：转回来要显式，和 C++ 一样 |
| [conv.ptr]/3 | 派生类指针转基类指针；基类要无歧义、可访问 | 同 | ptr3-derived-to-base（第二个基类，地址要调整）、ptr3-ambiguous-base；只有 public 继承：ptr3-private-base（§5.7） |
| [conv.mem] | 成员指针的转换 | 不适用 | 没有成员指针（§4.3） |
| [conv.fctptr] | `noexcept` 函数指针转普通函数指针 | 不适用 | 没有异常，没有 `noexcept`（§9） |
| [conv.bool] | 算术、指针转 `bool` | 异 | 要写比较：bool-implicit-conversion（§4.2） |

### [expr.arith.conv]

| 条款 | 规则 | 类别 | 例子 / spec |
|---|---|---|---|
| /1.1 | 有作用域的枚举不转换 | 同 | arith-scoped-enumeration |
| /1.2、1.3 | 不同的浮点类型转成更大的 | 异 | 两边必须同类型：arith-different-floating-types（§4.2） |
| /1.4、1.5 | 整数先提升，再按秩和符号转成共同类型 | 异 | 不提升，两边必须同类型（§4.2）；同类型时结果就是这个类型：arith-same-type-stays（C++ 的 `int` 溢出是 UB，clang 给出相同的 `-2`） |
| /2 | 无作用域的枚举和别的枚举、浮点的运算（已弃用） | 不适用 | 只有 `enum class`（§4.6） |
