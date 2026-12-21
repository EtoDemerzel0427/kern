# [dcl.constexpr]、[dcl.constinit] 审计

对照 N4950 的 [dcl.constexpr]（9.2.6 `constexpr` 和 `consteval`）和紧跟着的 [dcl.constinit]（9.2.7 `constinit`），2026-12-20。做法见 `docs/audit-plan.md`。

对照程序在 `test/audit/dcl-constexpr.kn`（Kern）和 `test/audit/Inputs/dcl-constexpr.cpp`（C++），例子名以段号开头，`ci` 开头的是 [dcl.constinit]。lit 只跑 Kern 一边；两边对照要手动跑：

```bash
python3 utils/audit.py --kernc "build/bin/kernc --no-cache" --cxx "clang++ -std=c++23" test/audit/dcl-constexpr.kn
```

结果：55 个例子，Kern 和 clang 23 一致，或者不一致的地方标明了原因（`differs:` 是 Kern 有意不同，`clang-differs:` 是 clang 和标准不一致）。

类别：**同** = 和 C++ 一样；**异** = 有意不同，spec 里写明了；**无** = 还没实现，写进了 spec；**不适用** = Kern 没有这个语言特性。

## 审计中改的

- `constexpr S s;`（不写初始值）的类没有构造函数、析构函数是 `constexpr` 的时候，算不出值，只报一句 "cannot work out the value"（/6）。原因是这种写法没有初始值表达式，编译器只会把成员的默认值直接拼成常量，类需要析构时就放弃了，没有去执行。改成执行默认构造和编译期析构，命名空间、函数里、`static` 局部变量三处都是；析构函数不是常量时说出原因。
- `constexpr struct S {...};`、`constexpr enum class E {...};` 只报 "expected a type"，后面的类也没有声明，用到它的地方再报一串错（/1）。改成说明 `constexpr` 只能写在变量和函数上，类照常声明。命名空间、类里、函数里都是。
- 参数写 `constexpr`（/1 注 2）、`constinit`、`consteval`、`static` 只报 "expected a type"，函数也没有声明，调用处再报 "undeclared name"。改成说明参数每次调用时才得到值，函数照常声明。
- 函数里的 `constinit int32_t x = 1;` 报错后不声明 `x`，用到它的地方再报 "undeclared name"。改成报错后仍然声明这个变量。
- 给 `constexpr` 变量赋值，报错没说是哪个变量（/6）。改成 "cannot assign to a const object: 'X' is constexpr, a constant"，`const` 变量是 "'x' is declared const"。
- 类里声明 `consteval`、类外定义不写的，报错说的是 "has to say 'constexpr' too"（/1）。改成说 `consteval`。
- 不属于这两条、顺带发现的：函数里的类（[class.local]）还没有实现，以前只报 "expected an expression"。改成说明还没实现，跳过整个类，写进了 spec §5.1。

## 规则表

### [dcl.constexpr]

| 段 | 规则 | 类别 | 例子 / spec |
|---|---|---|---|
| 1 | `constexpr` 只能用在变量的定义、函数的声明上，不能用在类、枚举上 | 同 | p1-type-declaration、p1-enum-declaration、p1-local-type-declaration、p1-member-type-declaration（§10） |
| 1 | `consteval` 只能用在函数上 | 同 | p1-consteval-variable（§10） |
| 1 | 非静态数据成员不能 `constexpr` | 同 | p1-non-static-member（§10） |
| 1 | 只用在定义上：`extern constexpr int memsz;` 是错误 | 不适用 | p1-extern；Kern 没有变量的 `extern` 声明，只有 `extern "C"` 函数（§12），报的是这个 |
| 1 | `constexpr`、`consteval` 的函数和静态数据成员是 inline 的 | 同 | p1-static-member-inline；整个程序一个对象（§3.3、§5.1） |
| 1 | 一个函数的每个声明都写同一个说明符 | 同 | p1-member-mismatch、p1-consteval-mismatch、p1-member-out-of-class（§10） |
| 1 注 1 | 函数模板的显式特化可以和模板不同 | 不适用 | 函数模板不能特化，写重载（§8.3） |
| 1 注 2 | 参数不能 `constexpr` | 同 | p1-parameter |
| 1 例 1 | 构造函数调用的 `square` 定义在后面：`small(2)` 不是常量，`large(4)` 是 | 异 | p1-pixel-example；模块里不讲声明顺序，`small` 也算得出来（§2.2）。`T x(args)` 写成 `T x{args}`（§3.2） |
| 2 | `consteval` 函数是立即函数 | 同 | p2-consteval-constructor、p2-consteval-constructor-constant、p2-consteval-lambda（§10） |
| 2 | 析构函数不能 `consteval` | 同 | p2-consteval-destructor（§10） |
| 2 | 分配函数、释放函数不能 `consteval` | 不适用 | 没有 `operator new`、`operator delete`，内存是 `std::allocate`（§11） |
| 3.1 | 协程不是 constexpr-suitable | 不适用 | 没有协程 |
| 3.2 | 有虚基类的类，构造函数、析构函数不能 `constexpr` | 异 | p3-virtual-base；和 C++26 一样可以（P3533，§10）。gcc 16 在 C++2c 模式下也可以 |
| 3 例 2 | 循环、给参数赋值、`--x`、没执行到的 `static` 局部变量 | 同 | p3-examples、p3-static-local、p3-static-local-reached |
| 3 例 2 | 没初始化的变量（`struct { int a; } s; return s.a;`） | 异 | p3-uninit；每个变量都必须初始化，在声明处报错（§3.2、§5.5）。C++ 接受这个函数，只在编译期执行到时报错 |
| 3 | C++23 起不要求参数、变量是字面类型，不要求存在常量调用 | 同 | p3-non-literal、p3-never-constant |
| 4 | 编译期和运行时的结果相同 | 同 / 异 | p4-same-result；Kern 两边一样。clang、gcc 运行时把 `a * b + c` 融合成 fma，编译期不融合，结果不同（标准允许）；Kern 不融合（§4.2） |
| 4 注 4 | 问自己在哪里执行的函数（`if consteval`）两边不同 | 同 | p4-if-consteval |
| 4.2 | 常量表达式里不做拷贝消除 | 同 | p4-copy-elision-constant |
| 4.2 | 运行时可以做拷贝消除（NRVO） | 异 | p4-copy-elision-runtime；Kern 没有 NRVO，运行时也移动一次，和编译期一样（§5.4） |
| 5 | `constexpr` 不属于函数类型：同参数的非 `constexpr` 函数是重定义 | 同 | p5-redefinition、p5-type |
| 6 | `constexpr` 对象是 `const` 的 | 同 | p6-const、p6-const-local、p6-const-type |
| 6 | 必须初始化 | 同 | p6-initializer-missing、p6-local-initializer-missing、p1-static-member-no-initializer；有默认成员值时 `constexpr T x;` 可以（p6-default-member-values）。`= {...}` 写成 `x{...}`（§3.2） |
| 6 | 初始化是常量表达式 | 同 | p6-non-constexpr-constructor；规则见 [expr.const] 的审计 |
| 6 | 常量析构：对象和 constexpr 引用绑定的临时对象 | 同 | p6-non-constexpr-destructor、p6-local-non-constexpr-destructor、p6-destructor-not-constant、p6-reference-temporary、p6-reference-temporary-ok、p6-default-construction、p6-default-construction-not-constant、p6-constant-destruction-mutable（§3.3、§10） |
| 6 | 字面类型 | 同 | 不单独检查类型：初始化和析构要能在编译期执行，规则等价（p6-non-constexpr-constructor、p6-non-constexpr-destructor） |

### [dcl.constinit]

| 段 | 规则 | 类别 | 例子 / spec |
|---|---|---|---|
| 1 | 只能用在静态存储期的变量上 | 同 | ci1-local、ci1-static-local、ci1-member、ci1-non-static-member、ci1-function、ci1-parameter（§3.3） |
| 1 | 线程存储期（`thread_local`） | 不适用 | 没有 `thread_local` |
| 1 | 写在初始化的那个声明上 | 不适用 | 变量只有一个声明 |
| 2 | 动态初始化是错误 | 同 | ci2-example、ci2-example-ok（§3.3） |
| [dcl.spec]/2 | 不能和 `constexpr` 一起写 | 同 | ci1-constinit-constexpr |

## 实现之间不一致的

- /6：`constexpr` 引用绑定的临时对象有非平凡的 `constexpr` 析构函数（p6-reference-temporary-ok），clang 23 报 "not yet supported"，gcc 16 接受。Kern 接受。
- /4：同一个 `constexpr` 函数，clang（默认 `-ffp-contract=on`）和 gcc（-O2）在运行时把乘加融合成 fma，编译期不融合，两个结果不等。标准允许这样（[expr.pre]/6），但和 /4 "结果相同" 的意图相反。Kern 两边都不融合。
