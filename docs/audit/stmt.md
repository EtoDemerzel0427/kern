# [stmt] 审计：语句

对照 N4950 第 8 章 [stmt.stmt] 全部条款，2026-12-22。做法见 `docs/audit-plan.md`。

对照程序在 `test/audit/stmt.kn`（Kern）和 `test/audit/Inputs/stmt.cpp`（C++）。手动对照：

```bash
python3 utils/audit.py --kernc "build/bin/kernc --no-cache" --cxx "clang++ -std=c++23" test/audit/stmt.kn
```

结果：75 个例子都和 clang 23 对照过，一致，或者不一致的地方标明了原因。

类别：**同** = 和 C++ 一样；**异** = 有意不同，spec 里写明了；**无** = 还没实现；**不适用** = Kern 没有这个语言特性。

## 审计中改的

**漏掉的错误：**

- **`do` 循环骗过了"必须有返回值"的检查。** `int32_t f(bool b) { do { if (b) break; return 1; } while (true); }` 以前能编译，`f(true)` 运行到函数末尾时崩溃。检查只看循环体里有没有 `return`，没有看 `break` 和 `continue` 会不会绕过它。`switch` 里的 `continue`、`[[noreturn]]` 函数用的是同一个检查，一起改了。

**以前报错、现在能写的：**

- `if`、`switch` 开头的初始化语句可以是声明、表达式或者空的：`switch (int32_t n = f(); n)`、`if (k = 5; k > 4)`、`if (; b)`。以前 `if` 只接受声明，`switch` 完全没有。
- `for (init; T x : range)`（C++20）。
- `for (T x : {a, b, c})`：循环一个花括号列表。
- `switch` 的值可以是一个类对象，它有唯一一个能 `implicit` 转换到的整数、`char` 或枚举类型。
- `case 5000000000:` 用在 64 位整数的 `switch` 上，`case 4000000000:` 用在 `uint32_t` 上。以前要写 `int64_t(5000000000)`。
- `for (; true;)` 和 `do ... while (true)` 里面没有 `break` 时，也算不会结束，和 `while (true)` 一样。
- 转换运算符转成 `const` 类型：`operator const int32_t&()`。

**新加的检查：** `case` 直接带的语句里不能再声明 `switch` 括号里的变量，`for (init; T x : range)` 的 `x` 和循环体也不能再声明 `init` 里的变量，和 C++ 一样报重定义。

**报错改好的：**

- `if`、`while`、`switch` 的括号里有错时只报这一条，整条语句不再检查。以前会从括号中间接着往下读，再报两三条。
- 标签（`again:`）说明 Kern 没有标签；`goto again;` 以前报三条。
- `[[likely]]` 这类还没有的属性只报属性本身，后面的语句照常检查。以前 `if (...) [[likely]] { } else { }` 还会在 `else` 上报错。
- 没有 `if` 的 `else`、`case 1 ... 5:`、函数里的 `extern` 声明和 `namespace n = std;`、`for (x : v)`、`for (Foo x : v)` 各有自己的说法。
- `try { } catch (...) { }`、`typedef` 只报一条。

## 规则表

| 条款 | 规则 | 类别 | 例子 / 说明 |
|---|---|---|---|
| [stmt.pre]/1 | 语句按顺序执行 | 同 | |
| /1 | 初始化语句：声明、表达式、空语句 | 同 | if3-init、switch7-init、ranged1-init（审计中改的） |
| /1 | 初始化语句是 `using T = ...;`（C++23） | 无 | if3-alias：函数里还没有类型别名（§3.1） |
| /1 | 语句前面的属性 | 异 | attributes：语句的属性只有 `[[fallthrough]]`；其他的留到审 [dcl.attr] 时 |
| /1 | `try` 块 | 异 | try-block：没有异常（§9） |
| /4、6、7 | 条件是一个声明：`if (T x = f())` | 异 | pre5-declaration-as-condition（§7.2） |
| /5 | 条件转成 `bool` | 同 | pre4-condition-converts、pre5-class-without-bool |
| /5 | 数和指针当条件 | 异 | pre4-number-is-no-condition（§7.1） |
| [stmt.label]/1 | 标签 | 异 | label1-goto、label1-same-name-twice（§7.2） |
| /2 | `case`、`default` 在 `switch` 里 | 同 | label2-case-outside |
| /2 | 在 `switch` 里的循环或块里面 | 异 | label2-case-in-a-loop（§7.3） |
| /3 | 不能跳进 `if constexpr`、`if consteval` 的分支 | 不适用 | 没有办法跳进去 |
| [stmt.expr]/1 | 表达式的值丢掉，副作用在下一条语句之前完成；空语句 | 同 | expr1-values-are-dropped、expr1-temporaries-end |
| [stmt.block]/1、2 | 块是一个作用域 | 同 | block1-scopes、block1-out-of-scope |
| /1 | 块的末尾可以是标签（C++23） | 不适用 | 没有标签 |
| [stmt.select.general]/2 | 语句和它的分支各是一个作用域 | 同 | select2-own-scope（`switch` 的部分是审计中加的） |
| [stmt.if]/1 | `else` 属于最近的 `if` | 同 | if1-dangling-else、if1-else-alone |
| /1 | 经过标签跳进第一个分支 | 不适用 | 没有标签 |
| /2 | `if constexpr`：条件是常量；没选中的分支在模板里不实例化 | 同 | if2-constexpr、if2-not-constant、if2-discarded-is-checked |
| /2 注 1 | 没选中的分支里用到的函数不需要定义 | 同 | if2-discarded-needs-no-definition |
| /2 例 1 | 条件是一个数 | 异 | if2-narrowing（§7.1） |
| /3 | `if (init; cond)` 的变量在两个分支里可见，离开整条语句时析构 | 同 | if3-init-lifetime、if3-init-errors |
| /4～6 | `if consteval`、`if !consteval`，分支要有花括号 | 同 | if5-consteval、if4-consteval-braces |
| [stmt.switch]/1、2 | 整数、`char`、枚举 | 同 | switch2-types、switch2-not-an-integer |
| /2 | 类对象转换成整数或枚举 | 同 | switch2-class、switch2-class-errors（审计中加的） |
| /2 | `bool` | 异 | switch2-bool（§7.3） |
| /2 | `case` 是常量，值不重复 | 同 | switch2-case-values、switch2-enum-cases |
| /2 | 值先提升成 `int` 再和 `case` 比 | 异 | switch2-case-out-of-range：对 `uint8_t` 写 `case 256:` 报错（§7.3） |
| /3 | 最多一个 `default` | 同 | switch3-two-defaults |
| /4 | 嵌套的 `switch` | 同 | switch4-nested |
| /5 | 选中的 `case`；没有就是 `default`；都没有就什么也不做 | 同 | switch5-default-anywhere |
| /5 | 枚举的 `switch` 漏掉一个值 | 异 | switch2-enum-incomplete（§7.3） |
| /6 | 从一个 `case` 走进下一个 | 异 | 要写 `[[fallthrough]]`：switch6-fall-through、switch6-silent-fall-through（§7.3） |
| /6 | `switch` 的体不是花括号，或者第一个 `case` 前面有语句 | 异 | switch6-no-braces、switch6-statement-first（§7.3） |
| /7 | `switch (init; value)` | 同 | switch7-init（审计中加的） |
| GNU 扩展 | `case 1 ... 5:` | 异 | switch6-case-range（§7.3） |
| [stmt.iter.general]/2 | 循环体每次进入、离开一个作用域 | 同 | iter2-body-scope |
| [stmt.while]/1、2 | 先判断再执行 | 同 | pre4-condition-converts、iter2-body-scope |
| /2 注 1 | 条件里声明的变量每次重新创建 | 异 | 条件不能是声明（§7.2） |
| [stmt.do]/1、2 | 先执行再判断；条件在循环体的作用域之外 | 同 | do1-continue、do1-condition-scope |
| [stmt.for]/1 | 展开成 `while`；`continue` 之后执行第三部分 | 同 | for1-order、for1-body-redeclares |
| /2 | 三个部分都可以省略 | 同 | for2-parts-left-out（返回检查是审计中改的） |
| [stmt.ranged]/1 | 展开成的代码；`begin()`、`end()` 是成员函数 | 同 | ranged1-class、ranged1-no-begin、ranged1-redeclare |
| /1 | `for (init; T x : range)` | 同 | ranged1-init（审计中加的） |
| /1 | 花括号列表 | 同 | ranged1-braces、ranged1-braces-errors（审计中加的） |
| /1 | 列表里字面量的类型 | 异 | ranged1-braces-literals：跟着循环变量的类型走（§7.2） |
| /1.3.1 | 数组 | 不适用 | 没有内建数组（§4.5） |
| /1.3.3 | 非成员的 `begin(r)`、`end(r)`，靠 ADL | 异 | ranged1-free-begin（§7.2） |
| /1 注 2、[class.temporary]/7 | 范围表达式里的临时对象活到循环结束 | 同 | ranged1-temporaries |
| /1 | `auto [a, b]` 做循环变量 | 无 | 留到审 [dcl.struct.bind] 时 |
| /2 | 循环变量前面只能写类型，不能是 `static` | 同 | ranged2-variable |
| /2 | 循环变量是 `constexpr` | 异 | ranged2-variable（§7.2）；C++ 里元素是常量时可以，而 `*begin` 几乎不会是常量 |
| [stmt.jump.general]/2 | 离开作用域时按相反的顺序析构 | 同 | jump2-order |
| [stmt.break]/1、[stmt.cont]/1 | 只能在循环（或 `switch`）里；lambda 里面不算 | 同 | break1-outside、do1-continue |
| [stmt.return]/2 | 返回值和返回类型对得上；`return f();` | 同 | return2-operands、return2-void-and-prvalue |
| /2 | `return {a, b};` | 异 | 要写出类型（§3.2），见 `expr.compare.md` |
| /3 | 返回的对象要能析构 | 同 | return3-destructor |
| /4 | 走到有返回值的函数的末尾 | 异 | return4-off-the-end：C++ 是未定义行为，Kern 报错（§6） |
| /5 | 先初始化结果，再析构临时对象，再析构局部变量 | 同 | return5-order |
| [stmt.return.coroutine] | `co_return` | 无 | 没有协程 |
| [stmt.goto]/1 | `goto` | 异 | label1-goto（§7.2） |
| [stmt.dcl]/1 | 里层的声明遮住外层的 | 同 | block1-scopes |
| /1 | 函数里的类型别名、类 | 无 | dcl1-other-declarations；留到审 [dcl.typedef]、[class.local] 时 |
| /1 | 函数里的 `extern` 声明、函数声明、命名空间别名 | 异 | dcl1-other-declarations（§3.1、§2） |
| /2 | 不能跳过变量的初始化 | 同 | dcl2-jump-past-a-variable |
| /2 | 一个 `case` 里的变量在下一个 `case` 里 | 异 | dcl2-each-case-a-scope：每个 `case` 是一个作用域（§7.3） |
| /3、4 | `static` 局部变量第一次执行到时初始化；初始化过才析构 | 同 | dcl3-static；重入见 `basic.exec.md` |
| [stmt.ambig]/1～3 | `T(a);` 是声明还是表达式 | 异 | ambig1-declaration-or-expression、ambig1-expressions：变量名不能加括号，所以总是表达式（§3.1） |

## 留下的问题

- `[[likely]]`、`[[unlikely]]`、`[[maybe_unused]]`、`[[assume]]` 留到审 [dcl.attr] 时。
- 函数里的类型别名和类留到审 [dcl.typedef]、[class.local] 时。
- `std::initializer_list l = {1, 2};`（省略模板实参）还推导不出来，要写 `std::initializer_list<int32_t>`。留到审 [over.match.class.deduct] 时。
- `for (std::integral auto x : v)`：变量的类型还不能写成带约束的 `auto`，普通变量也不行。留到审 [dcl.spec.auto] 时。
