# [expr] 审计（六）：比较、按位、逻辑、`?:`、赋值、逗号

对照 N4950 的 7.6.8～7.6.20：[expr.spaceship]、[expr.rel]、[expr.eq]、[expr.bit.and]、[expr.xor]、[expr.or]、[expr.log.and]、[expr.log.or]、[expr.cond]、[expr.yield]、[expr.throw]、[expr.ass]、[expr.comma]，2026-12-22。做法见 `docs/audit-plan.md`，第 7 章的分块见 `docs/audit/expr.conv.md`。7.7 [expr.const] 最早审过，所以第 7 章到这里审完。

对照程序在 `test/audit/expr-compare.kn`（Kern）和 `test/audit/Inputs/expr-compare.cpp`（C++）。手动对照：

```bash
python3 utils/audit.py --kernc "build/bin/kernc --no-cache" --cxx "clang++ -std=c++23" test/audit/expr-compare.kn
```

结果：52 个例子都和 clang 23 对照过，一致，或者不一致的地方标明了原因。

类别：**同** = 和 C++ 一样；**异** = 有意不同，spec 里写明了；**无** = 还没实现；**不适用** = Kern 没有这个语言特性。

## 审计中改的

**结果不对的：**

- **`c ? a : b` 一个是 `const`、一个不是时，结果是拷贝。** C++ 里它是 `const` 左值，指的是选中的那个对象。以前 `const S& r = c ? a : b;` 绑到临时对象上，之后改 `a`，`r` 看不到，不报错。
- **`c ? std::move(a) : std::move(b)` 被当成临时对象。** C++ 里它仍然是右值引用，指原来的对象；`S&& x = c ? std::move(a) : std::move(b);` 以前绑到一个移动出来的新对象上，`a` 被掏空了。
- **`(c ? a : S{2}).v` 不检查 `S` 能不能拷贝。** 拷贝构造函数是 `= delete` 的类也照样拷贝了。
- **`const T& r = (f().m);`**，成员访问外面多一层括号，临时对象在语句结束时就析构了，`r` 悬空。不加括号的本来就对（[class.temporary]/6）。
- **`p < nullptr`、`nullptr < nullptr` 能编译。** C++ 不允许，空指针没有先后。

**以前报错、现在能写的：**

- `?:` 的两个分支：派生类对象和基类对象（结果指的是其中的基类部分）；一个能用 `implicit` 的函数转换成另一个的类型（`c ? name : "none"`、`c ? opt : std::nullopt`、`c ? n : 1`）；都是 `void`（`c ? f() : g();`）；都是 `nullptr`。
- `<=>` 比较两个不同类型的指针（`const T*` 和 `T*`、派生类和基类、`void*`）。`==` 和 `<` 本来就可以。
- 两个指针谁都不是共同类型的情况：`const D*` 和 `B*`、`int32_t**` 和 `const int32_t**`、`const void*` 和 `int32_t*`。比较和 `?:` 都按 C++ 的 composite pointer type 算（[expr.type]/4）。

**新加的检查：** `return c ? local : other;` 返回引用时，局部变量在哪个分支里都报错，和 `return local;` 一样。

**报错改好的：**

- 逗号运算符：`a = 1, b = 2;`、`(a, b)`、`for (...; ++i, ++j)`、`if (f(), x)`、`return a, b;` 各报一条，说出改法。以前是"需要分号"加"需要表达式"两条，不提逗号运算符。
- `for` 的括号里有错时，整个循环不再检查。以前 `for (int32_t i = 0, j = 9; ...)` 报完声明以后，还会对 `i`、`j` 的每次使用报"没有声明"。
- `x = {1, 2}`、`f({})`、`return {a, b};` 说明要写出类型，以前是"需要表达式"。
- `throw x;`、`co_yield x;`、`co_return x;` 只报一条。以前后面还有"需要分号"、"没有返回值"、"不认识的类型名"。

## 规则表

| 条款 | 规则 | 类别 | 例子 / 说明 |
|---|---|---|---|
| [expr.spaceship]/1 | 优先级在移位和关系运算之间 | 同 | spaceship1-precedence |
| /3 | 一个是 `bool`、一个不是时报错 | 同 | spaceship3-bool |
| /4 | 两个 `bool` 也能比 | 异 | spaceship4-two-bools（§3.1） |
| /4、5 | 整数、浮点数、枚举；NaN 是 `unordered` | 同 | spaceship4-numbers-and-enums；两边要同类型（§4.2） |
| /6 | 指针先转成共同类型 | 同 | spaceship6-pointers（审计中改的） |
| /7 | 其他类型报错；`nullptr` 和函数没有先后 | 同 | spaceship7-operands |
| /8 | 结果的类型在标准库里，没有导入就报错 | 同 | spaceship8-without-std；是枚举，不是类（§5.6） |
| [expr.rel]/1 | `a < b < c` 是 `(a < b) < c` | 异 | rel1-chain：`bool` 不能和数比较（§3.1）；clang 也当成错误 |
| /2、6 | 数、枚举；结果是 `bool` | 同 | rel2-numbers |
| /3 | 操作数要能转成同一类型 | 同 | rel3-operands（`p < nullptr` 是审计中改的） |
| /3、5 | 函数指针、`bool` 的先后 | 异 | rel3-functions-and-bool（§4.3、§3.1） |
| /4、5 | 数组元素按下标、成员按声明顺序；派生类和基类的指针 | 同 | rel4-pointers |
| /4.3 | 不同对象的指针先后没有规定，所以不是常量 | 同 | rel4-constant |
| /1、[expr.eq]/1 | 两个数组比较的是地址（已废弃） | 不适用 | 没有内建数组（§4.5） |
| [expr.eq]/2、3 | 指针、函数指针、`nullptr`；转成共同类型 | 同 | eq3-pointers、type4-composite-pointer（审计中改的） |
| /2、3 | 没有共同类型时报错 | 同 | eq2-operands |
| /4 | 成员指针 | 无 | 没有成员指针（§4.3） |
| /5、7 | 不同类型的数、`bool` 和数、`char` 和数、指针和 `0` | 异 | eq7-numbers（§4.2、§3.1、§4.3） |
| [expr.bit.and]/1、[expr.xor]/1、[expr.or]/1 | 整数的按位运算，三者的优先级 | 同 | bit1-values、bit1-operands |
| 同上 | `bool`、`char` 当数字用 | 异 | bit1-bool-and-char（§3.1） |
| [expr.log.and]/1、2，[expr.log.or]/1、2 | 从左到右，左边定了结果就不算右边；类对象转成 `bool` | 同 | log1-short-circuit |
| 同上 | 数和指针转成 `bool` | 异 | log1-numbers-and-pointers（§7.1） |
| [expr.cond]/1 | 从右到左结合；只算选中的分支 | 同 | cond1-grouping、cond1-temporaries |
| /1 | 条件转成 `bool` | 异 | 只收 `bool` 和能转成它的类（§7.1）：cond7-numbers |
| /2.1 | 一个分支是 `throw` | 异 | 没有异常（§9）：throw1-throw |
| /2.2 | 两个分支都是 `void`；只有一个是时报错 | 同 | cond2-void（审计中改的）、cond2-void-and-a-value |
| /3 | 位域 | 无 | 没有位域 |
| /4.1、/5 | 只差 `const` 的两个左值；派生类和基类的左值 | 同 | cond4-const、cond4-base（审计中改的） |
| /4.2、/5 | 两个右值引用 | 同 | cond5-given-up（审计中改的） |
| [class.temporary]/6 | 分支里的临时对象绑到引用上，活得和引用一样久 | 同 | cond5-extended-temporary（审计中加的）；clang 对派生类的临时对象会切片拷贝，提前析构，Kern 和 gcc 按标准做 |
| /4.3.2 | 切片出基类部分 | 异 | cond4-slicing（§5.7） |
| /4.3.3 | 一边隐式转换成另一边的类型 | 同 | cond4-class-conversion（审计中改的）；字符串字面量是 `string_view`，跟着另一个分支走（§7.1） |
| /4 | 两边能互相转换，或者都不能时报错 | 同 | cond4-both-ways、cond7-different-types |
| /6 | 两个不同的类各自转换成同一个内建类型 | 无 | 和类对象用内建运算符是一回事，留到审 [over] 时，见"留下的问题" |
| /7.1 | 新的值由选中的分支初始化 | 同 | cond5-given-up、cond6-copy-that-is-deleted（审计中改的） |
| /7.2 | 常用算术转换 | 异 | cond7-numbers（§4.2） |
| /7.3、7.5 | 指针取共同类型；`nullptr` | 同 | cond7-pointers、type4-composite-pointer |
| /7.4 | 成员指针 | 无 | 没有成员指针（§4.3） |
| [expr.yield]/1 | `co_yield` | 无 | yield1-co-yield：没有协程 |
| [expr.throw]/1～4 | `throw` | 异 | throw1-throw：没有异常（§9） |
| [expr.ass]/1、2 | 结果是左值，从右到左结合 | 同 | ass1-result |
| /1 | 先算右边再算左边 | 同 | ass1-order |
| /1 | 左边是能修改的左值 | 同 | ass1-left-operand；类对象的赋值是函数调用，临时对象也可以，和 C++ 一样 |
| /3 | 右边隐式转换成左边的类型 | 同 | ass3-conversions、ass3-no-conversion |
| /3 | 会丢值的转换 | 异 | ass3-narrowing（§4.2） |
| /4 | 位域 | 无 | 没有位域 |
| /5 | `volatile` | 异 | 没有 `volatile`（§1） |
| /6 | 复合赋值，左边只算一次 | 同 | ass6-compound、ass1-order、ass6-operands |
| /7 | 两边重叠的对象 | 同 | 不检查，和 C++ 一样；`union` 的成员见 `class.union.md` |
| /8 | `x = {v}`、`x += {v}` | 异 | ass8-braces（§3.2）：写 `x = T{v}` |
| [expr.comma]/1 | 逗号运算符 | 异 | comma1-operator（§7.1） |
| /2 | 实参、初始值列表、fold 里的逗号 | 同 | comma2-separators |
| [dcl.pre]/1 | 一条声明里几个变量 | 异 | comma2-two-variables-in-a-for（§3.1） |

## 留下的问题

- 类对象经过转换函数使用内建运算符（`w < 1`、`c ? w1 : w2` 里两个类各自转成 `int32_t`）还没有，和一元、算术运算符一起留到审 [over] 时，见 `expr.unary.md`。
- `int32_t (*fp)() = &f;` 这种 C++ 写法的函数指针变量报的是"没有声明的名字 `fp`"，没有说 Kern 的写法。留到审 [dcl.decl] 时。
