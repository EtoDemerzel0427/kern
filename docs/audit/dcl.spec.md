# [dcl.pre]、[dcl.spec] 审计：声明的一般规则和说明符

对照 N4950 9.1 [dcl.pre] 和 9.2 [dcl.spec] 全部条款，2026-12-22。9.2.6 [dcl.constexpr]、9.2.7 [dcl.constinit] 之前审过，见 `dcl.constexpr.md`。做法见 `docs/audit-plan.md`。

对照程序在 `test/audit/dcl-spec.kn`（Kern）和 `test/audit/Inputs/dcl-spec.cpp`（C++）。手动对照：

```bash
python3 utils/audit.py --kernc "build/bin/kernc --no-cache" --cxx "clang++ -std=c++23" test/audit/dcl-spec.kn
```

结果：71 个例子里 70 个和 clang 23 对照过，一致，或者不一致的地方标明了原因；剩下 1 个是 Kern 自己的 `implicit`，没有 C++ 的对应。

类别：**同** = 和 C++ 一样；**异** = 有意不同，spec 里写明了；**无** = 还没实现；**不适用** = Kern 没有这个语言特性。

## 审计中改的

**漏掉的错误：**

- **虚函数的返回类型写成 `auto`**：`virtual auto f() { return 1; }` 以前能编译。覆盖它的函数要有同样的返回类型，而返回类型来自函数体，C++ 不允许。隐式覆盖基类虚函数的 `auto f()` 也一样。

**以前报错、现在能写的：**

- **函数里的类型别名**：`using T = int32_t;` 可以写在函数体的任何一个块、lambda 里，也可以是 `if`、`switch`、`for` 括号里的第一条语句（C++23）。
- **`auto*`**：`auto* p = &x;`、`const auto*`、`auto**`、`auto*&`，变量、循环变量和返回类型都可以。
- **带概念的 `auto`**：`Small auto x = f();`、`const Same<int32_t> auto& y = x;`、`Ref decltype(auto) z = (x);`，变量、循环变量、返回类型、lambda 的返回类型。以前只有函数参数可以。
- **`auto... xs`** 和 `Small auto... xs` 做参数包。
- **`auto&&` 做返回类型**，按转发引用推导。
- **说明符的顺序**：`const static`、`constinit static`、`int32_t constexpr x`。以前只认一种顺序，其他的报 "expected a type"。
- **参数相同、`requires` 子句不同的两个构造函数**。以前报重复，普通的成员函数没有这个问题。这是 `explicit(条件)` 在 Kern 里的替代写法。

**报错改好的：**

- 说明符写了两次说写了两次。以前是 "expected a type"。
- `struct S s;`、`enum E e;` 说去掉前面的词，声明照常检查。以前说"函数里的类没有实现"或者"缺 `{`"。
- `mutable`、`virtual`、`implicit`、`extern`、`friend` 写在不该写的地方，说明这个词是给谁用的。
- `explicit(条件)` 报一条，并说明替代写法。以前连着报好几条。
- `auto int32_t x`、`decltype()`、`decltype(int32_t)`、`using D = struct {...};`、函数里的 `template` 各有自己的说法。
- 词法分析已经报过的词（`char8_t`），解析器不在同一个位置再报一次。

## 规则表

| 条款 | 规则 | 类别 | 例子 / 说明 |
|---|---|---|---|
| [dcl.pre]/1 | 一条声明里有几个名字 | 异 | pre1-one-name（§3.1） |
| /1、[dcl.struct.bind] | 结构化绑定 | 同 | 见 `docs/audit/dcl.struct.bind.md` |
| /1 | `asm` 声明 | 无 | 关键字保留着，写了报错（§1） |
| /3、/12 | 属性 | — | 留到审 [dcl.attr] 时 |
| /5 | 没有名字的声明只能是类或枚举，而且要引入名字 | 同 | pre5-names-nothing |
| /5 | `struct S { } s;` | 异 | 一条声明不能既定义类又声明变量（§13） |
| /7 | 不能有 `void` 类型的对象 | 同 | pre7-void-object |
| /7 | 变量声明成函数类型 | 同 | 见 `basic.types.md` |
| /9 | 没有类型的声明只能是构造、析构、转换函数 | 同 | type2-one-type |
| /10 | `static_assert` 在命名空间、类、函数里，带不带说明 | 同 | pre10-static-assert、pre10-static-assert-fails |
| /10 | 模板里的 `static_assert(false)` 实例化时才失败 | 同 | pre10-false-in-a-template-not-used |
| /10 | 条件是一个数：`static_assert(sizeof(int32_t))` | 异 | pre10-number-as-condition：数不当条件用（§4.1、§7.1） |
| /11 | 空声明 | 同 | pre11-empty |
| [dcl.spec.general]/1 | 说明符不分先后，可以在类型后面 | 同 | spec1-any-order（审计中改的） |
| /2 | 每个说明符最多写一次 | 同 | spec2-written-twice、spec2-const-twice；clang 对这些只警告 |
| /2 | `constexpr`、`consteval`、`constinit` 最多一个 | 同 | spec2-one-of-three |
| /2 | `long long` | 不适用 | 整数类型的名字带位数（§4.1） |
| /3 | 前面已经有类型时，后面的类型名是被声明的名字 | 同 | spec3-alias-or-name、spec3-name-missing |
| [dcl.stc]/3 | `thread_local` | 无 | stc3-thread-local（§14） |
| /4 | `static` 不能用在参数和块里的函数声明上 | 同 | stc4-static |
| /4、/6 | 命名空间作用域的 `static`，和它决定的链接 | 异 | stc4-namespace-static：不导出就是模块私有的（§2.2） |
| /5 | `extern` 不能用在成员和参数上 | 同 | stc5-extern |
| /5、/7 | `extern` 变量 | 异 | stc5-extern-variable：声明不分先后，别的模块的变量用 `import`（§2.2） |
| /8 | `mutable` 只能用在非静态数据成员上，类型不能是 `const` 或引用 | 同 | stc8-mutable、stc8-mutable-where |
| /9 | `mutable` 成员在 `const` 对象里也能改 | 同 | stc8-mutable、cv1-example-1 |
| [dcl.fct.spec]/2 | `virtual` 只能用在类里的非静态成员函数上 | 同 | fct2-virtual-where |
| /3 | `explicit` | 异 | fct3-explicit：默认就是，反过来写 `implicit`（§5.2） |
| /4 | `explicit(条件)` | 异 | fct4-explicit-condition、fct4-implicit-condition、fct4-implicit-by-type：写两个构造函数，用 `requires` 分开（§5.2） |
| [dcl.typedef]/1、2 | 别名是同一个类型的另一个名字；命名空间、类、函数里都能声明 | 同 | typedef1-aliases、typedef1-in-a-function、typedef1-scope（函数里的是审计中加的） |
| /1 | `typedef` | 异 | typedef1-typedef（§13） |
| /1 | `B::Item`，`B` 是别名 | 异 | typedef1-aliases：要写 `typename B::Item`（§4.6） |
| /2 | 别名的右边不能提到它自己 | 同 | typedef1-scope |
| /2 | 别名右边定义一个类 | 异 | typedef2-type-in-an-alias（§4.7） |
| /1、[basic.scope.scope]/4 | 同一个作用域里再声明成同一个类型 | 异 | typedef3-same-type-again：报重定义（§4.7） |
| /4、5 | 没有名字的类用 `typedef` 的名字做链接 | 不适用 | 没有 `typedef`，类都有名字 |
| [stmt.pre]/1、[dcl.typedef] | 初始化语句是别名 | 同 | typedef1-in-a-header |
| [dcl.friend] | `friend` | 同 | friend1、friend1-outside；细节留到审 [class.friend] 时 |
| [dcl.inline] | `inline` | 异 | inline、inline5-in-a-function：没有头文件，不需要它放宽重复定义的规则（§1） |
| [dcl.type.general]/2、3 | 一条声明里最多一个类型，至少一个 | 同 | type2-one-type |
| [dcl.type.cv]/1 | `const` 对象要有初始值；可以从 `const` 的路径看一个不是 `const` 的对象 | 同 | cv1-const-needs-a-value、cv1-example-1 |
| /4 | 改 `const` 对象 | 同 | cv4-modifying-const |
| /5、6 | `volatile` | 异 | cv5-volatile：用 `std::volatile_load`、`std::volatile_store`（§1） |
| [dcl.type.simple]/1、2 | 类型的名字 | 异 | simple1-names（§4.1） |
| /3 | 占位的 `auto`、省略实参的类模板名 | 同 | 见下面 |
| [dcl.type.elab] | `struct S s;`、`enum E e;` | 异 | elab1-keyword-in-front（§3.1） |
| [dcl.type.decltype]/1 | 名字和成员按声明的类型，别的表达式按值类别 | 同 | decltype1-example-1、decltype1-operand |
| /1 | 操作数不求值，要是一个表达式 | 同 | decltype1-operand、decltype1-needs-an-expression |
| /1.1 | 结构化绑定的 `decltype` | 同 | members5-types、tuple4-pair-and-tuple，见 `docs/audit/dcl.struct.bind.md` |
| /2 | 操作数是函数调用时不造临时对象，不需要析构函数 | 不适用 | decltype2-destructor：析构函数不能删除（§5.3） |
| [dcl.spec.auto.general]/1、3、4 | `auto`、`decltype(auto)`、`auto*` 用在变量上 | 同 | auto2-example-1、auto2-pointers、auto2-not-a-pointer、auto2-const-auto-function（`auto*` 是审计中加的） |
| /5 | 参数里的 `auto`、`auto...` | 同 | auto3-packs、auto3-pack-constraint（包是审计中加的） |
| /1、[dcl.type.auto.deduct]/5 | 前面的概念要成立 | 同 | auto3-constrained、auto3-constraint-fails、auto3-trailing（审计中加的） |
| /6 | 不能用在别的地方：数据成员、转换 | 同 | auto5-where |
| /7 | 一条声明里几个变量推出的类型要一样 | 不适用 | 一条声明一个名字 |
| /8 | 几个 `return` 推出的类型要一样 | 同 | auto8-returns-agree |
| /9 | 没有 `return` 时是 `void`，`auto*`、`auto&` 报错 | 同 | auto9-return-nothing |
| /11 | 类型知道之前不能用；第一个 `return` 之后可以递归 | 同 | auto11-recursion、auto11-not-known-yet |
| /12 | 用到函数模板时才推返回类型 | 同 | auto12-template-address；取函数模板的地址还没有 |
| /13 | 重新声明时占位符要一样 | 不适用 | 函数只声明一次（§3.1） |
| /10 | 导出的函数用 `auto` 做返回类型 | 异 | 要写出来（§6） |
| /14 | 虚函数的返回类型不能推导 | 同 | auto14-virtual（审计中改的） |
| [dcl.type.auto.deduct]/3 | `auto x = {1, 2};`、`auto x{3};` | 异 | deduct3-lists、deduct3-lists-wrong（§3.2） |
| /3、4 | `auto`、`auto&&`、`decltype(auto)` 各推出什么 | 同 | deduct4-example-3、deduct4-forwarding-return |
| /4 | `decltype(auto)` 要单独写 | 同 | deduct4-plain-only |
| [dcl.type.class.deduct]/1、2 | 省略类模板的实参：变量、`T{...}` | 同 | class1-arguments-left-out |
| /1 | 不能加 `*`、`&`，不能用在参数和返回类型上 | 同 | class1-no-declarator-operators |

## 留下的问题

- 省略类模板实参时，构造函数的参数是包的（`template <typename... Ts> struct A { A(Ts...); };`）、`std::initializer_list l = {1, 2};`、别名模板还推导不出来，也没有推导指引。留到审 [over.match.class.deduct] 时。
- 取函数模板的地址（`Fn p = &f;`）留到审 [over.over] 时。
- `[[maybe_unused]]` 这些属性留到审 [dcl.attr] 时。
