# [expr.const] 审计

对照 N4950 的 [expr.const]（7.7 常量表达式），2026-12-20。做法见 `docs/audit-plan.md`。

对照程序在 `test/audit/expr-const.kn`（Kern）和 `test/audit/Inputs/expr-const.cpp`（C++），每段一个或几个例子，例子名以段号开头。lit 只跑 Kern 一边，检查输出和报错；两边对照要手动跑：

```bash
python3 utils/audit.py --kernc "build/bin/kernc --no-cache" --cxx "clang++ -std=c++23" test/audit/expr-const.kn
```

结果：86 个例子，Kern 和 clang 23 一致，或者不一致的地方标明了原因（`differs:` 是 Kern 有意不同，`clang-differs:` 是 clang 和标准不一致，gcc 16 和标准一致）。

类别：**同** = 和 C++ 一样；**异** = 有意不同，spec 里写明了；**无** = 还没实现，写进了 spec；**不适用** = Kern 没有这个语言特性。

## 审计中改的

审计发现、当场改掉的：

- 常量的 `mutable` 成员能在常量表达式里读，拷贝带 `mutable` 成员的常量也不报错（/4.8、/5.12）。改成报错，和 clang 一样。
- 一个对象里不同路径到同一个地址的指针（成员末尾之后和下一个成员、对象和第一个成员、二维数组两行之间）比较相等时报"未规定"，实际上是规定了的（[expr.eq]）。改成按布局算地址。
- lambda 里对 `constexpr` 局部变量取地址（`&n`）没有当成 odr-use，`[=]` 不捕获它（/5.13）。改成和 C++ 一样捕获。
- 枚举的值、模板实参是有 `implicit` 转换运算符的类时，值没有经过转换（/12.1），`T<A{4}>` 这样写成花括号的实参读不出来。都改了。
- 常量的值是立即函数的地址时，报错没说出是哪个函数（/13）。
- `const` 的局部变量用在常量表达式里，报错没有说明原因。加了注释 "'n' is const, not constexpr"。
- 默认成员初始值不能用本类的成员和 `this`（/15 的例子要用到）。改成和 C++ 一样能用，同时把读还没有值的成员定为错误（spec §5.2）。
- 构造函数把 `this` 存下来的常量（`constexpr P p{};`，`self(this)`）算不出值（/13.3）。改成 `this` 就是这个常量的地址。
- 默认成员初始值里的立即调用用到对象的成员时，`= default` 的构造函数、编译器写的构造函数不会升级成立即函数（/17.2），聚合初始化也不会整个变成立即调用（/15），都报错。改成和标准一样。

## 规则表

| 段 | 规则 | 类别 | 例子 / spec |
|---|---|---|---|
| 1 | 常量表达式能在翻译时求值 | 同 | 全部例子 |
| 2 | 常量初始化的对象：constexpr 构造函数可以初始化析构函数不是 constexpr 的类的 `constinit` 对象 | 同 | p2-constinit-non-literal |
| 3 | 可能是常量的变量：`constexpr`，或 `const` 的整数、枚举、引用 | 异 | p3-const-local、p3-const-double-local；只有 `constexpr` 的（§10、§3.3） |
| 4 | 能用在常量表达式里的变量和对象 | 同 / 异 | p3-const-local-not-constant、p3-plain-local；`const` 的同 3（§10） |
| 4.5 | 模板参数对象（类类型的值参数） | 无 | 类类型的模板值参数还没有（§8） |
| 4.6 | 字符串字面量 | 同 | p4-string-literal |
| 4.7 | 绑到 constexpr 引用上、生命期延长的临时对象 | 同 | p4-extended-temporary |
| 4.8 | 只有非 `mutable` 的子对象 | 同 | p4-mutable-member、p4-mutable-member-copy、p4-mutable-member-local（§10） |
| 5.1 | 在不是正在求值的 constexpr 函数里用 `this` | 同 | p5.1-this |
| 5.2 | 经过不能用在常量表达式里的 `static`、`thread_local` 变量的声明 | 同 / 异 | p5.2-static-local、p5.2-static-constexpr-local、p5.2-static-not-reached；`static const` 的同 3（p5.2-static-const-local） |
| 5.3 | 调用不是 constexpr 的函数 | 同 | p5.3-non-constexpr-call、p5.3-non-constexpr-not-reached |
| 5.4 | 调用声明了但没定义的 constexpr 函数 | 同 | p5.4-undefined |
| 5.5 | 调用不满足 constexpr 要求的实例化 | 同 | p5.5-instantiated-not-suitable |
| 5.6 | 动态类型 constexpr-unknown 的虚调用 | 同 | p5.6-virtual-unknown |
| 5.7 | 超出实现的限制 | 同 | p5.7-steps、p5.7-depth（`-fconstexpr-steps`、`-fconstexpr-depth`，§10） |
| 5.8 | 未定义行为：除以零、移位越界、指针越界、空指针 | 同 | p5.8-divide-by-zero、p5.8-shift-*、p5.8-pointer-out-of-range、p5.8-null-dereference |
| 5.8 | 有符号溢出、`INT_MIN / -1` | 异 | p5.8-signed-overflow、p5.8-int-min-divide；Kern 回绕（§4.2） |
| 5.8 | 浮点数除以零 | 异 | p5.8-float-divide-by-zero；IEEE 754 的无穷大（§4.2） |
| 5.8 | 浮点数转整数超出范围 | 异 | p5.8-float-to-int-out-of-range；饱和（§4.2） |
| 5.8 | 负数左移（C++20 起有定义） | 同 | p5.8-shift-negative-value |
| 5.9 | 读不能用在常量表达式里、也不是这次计算里创建的对象 | 同 | p5.9-read-constinit、p5.9-read-within |
| 5.10 | 读 union 不是当前成员的成员 | 同 | p5.10-inactive-member |
| 5.11 | 读没有值的对象 | 同 | p5.11-indeterminate；Kern 只有 `std::allocate` 的内存会这样，别的对象都必须初始化（§3.2） |
| 5.12 | 拷贝当前成员是 `mutable` 的 union | 同 | p5.12-mutable-union-copy |
| 5.13 | lambda 里 odr-use 外层函数的变量 | 同 | p5.13-lambda-odr-use、p5.13-lambda-address、p5.13-lambda-address-not-captured（§6.1）。clang 23 接受标准例子里的 `*&n`，gcc 16 和标准一样拒绝，Kern 拒绝 |
| 5.14 | 从 `void*` 转成对象指针 | 异 | p5.14-from-void-pointer；指向的确实是 `T` 时允许，和 C++26 P2738 一样（§10）。类型不对：同（p5.14-from-void-pointer-wrong-type） |
| 5.15 | `reinterpret_cast` | 同 | p5.15-reinterpret-cast |
| 5.16 | 改生命期不是在这次计算里开始的对象 | 同 | p5.16-modify-outside、p5.16-example |
| 5.17 | 析构生命期不是在这次计算里开始的对象 | 同 | p5.17-destroy-outside |
| 5.18–5.21 | 分配了不释放、释放不是这次分配的 | 同 | p5.18-leak、p5.18-balanced、p5.21-deallocate-not-allocated（§10、§11） |
| 5.22、5.23 | `co_await`、`co_yield` | 不适用 | 没有协程 |
| 5.24 | 结果未规定的比较 | 同 | p5.24-unspecified-compare、p5.24-past-end-equality、p5.24-specified-compare、p5.24-same-address（§10） |
| 5.25 | `throw` | 不适用 | 没有异常（§9） |
| 5.26 | 动态类型 constexpr-unknown 的 `dynamic_cast` | 同 | p5.26-dynamic-cast-unknown、p5.26-dynamic-cast-known |
| 5.26 | `typeid` | 不适用 | 没有 RTTI 的 `typeid` |
| 5.27 | `asm` | 不适用 | 没有内联汇编 |
| 5.28、5.32 | `va_arg`、`va_start` | 不适用 | 只有 `extern "C"` 的变参声明，Kern 函数不能是变参（§6） |
| 5.29 | 不是常量的库调用 | 同 | 标准库的检查失败时报运行时会打印的那句话（§10） |
| 5.30 | `goto` | 不适用 | 没有 `goto`（§7.2） |
| 5.31 | 库里的未定义行为 | 同 | 由实现决定；Kern 的库检查到时报错（§10） |
| 5.33 | 带假设的语句 `[[assume]]` | 无 | 没有 `[[assume]]`，报"未知的属性"（§6） |
| 6 | `std::allocator` 的成员、`construct_at` 只算里面的构造 | 同 | p5.18-balanced、p5.11-indeterminate（Kern 的是 `std::allocate`，§11） |
| 7 | 拷贝 union 拷贝当前成员 | 同 | p7-union-copy |
| 8 | constexpr-unknown 的引用和 `*this`：能做什么 | 同 | p8-captured-constant、p8-unknown-reference |
| 9 | 常量析构 | 同 | p9-destructor-not-constexpr、p9-destructor-modifies、p9-destructor-constexpr |
| 10 | 整数常量表达式 | 同 | 数组长度、`case`、枚举的值（各条款的测试） |
| 11 | 字面类型的类隐式转成整数 | 同 | p12-class-to-enumerator。Kern 没有位域和 `alignas`，例子里的两处没有对应 |
| 12 | 转换后的常量表达式：用户定义转换、不收窄、不能浮点转整数 | 同 | p12-class-to-enumerator、p12-narrowing-template-argument、p12-float-template-argument（§8） |
| 12.7 | 值放得下的收窄（`char` 参数给 `300 - 200`）、整数提升 | 异 | p12-fitting-template-argument、p12-case-narrowing；Kern 不看值，也没有整数提升（§4.2） |
| 13 | 常量的值：不能指向局部变量、分配的内存、立即函数；可以指向静态对象、末尾之后、自己 | 同 | p13-pointer-to-local、p13-pointer-to-static-local、p13-past-end、p13-heap-pointer、p13-immediate-function-pointer、p13-reference-to-temporary-in-function、p13-own-address（§3.3、§10） |
| 13（不确定值） | 值里有不确定的成员 | 不适用 | 每个成员都必须初始化（§5.2） |
| 14 | 编译期和运行时的浮点结果 | 同 | p14-floating-point；Kern 规定两边一样（§10） |
| 15 | 立即函数上下文、立即调用 | 同 | p18-*（§10 `consteval`） |
| 15 | 用到含立即调用的默认成员初始值的聚合初始化本身是立即调用 | 同 | p15-aggregate-immediate、p15-aggregate-immediate-not-constant（§10）。clang 23 没有实现，gcc 16 只在值全部来自默认值时算得出来；Kern 按标准 |
| 16–18 | 立即升级（P2564） | 同 | p17.3-template-escalates、p18-immediate-escalation、p18-immediate-address、p18-default-argument-escalation（§10） |
| 17.2 | 默认的特殊成员函数升级 | 同 | p17.2-defaulted-constructor：`= default` 的和编译器写的构造函数（§10） |
| 19 | 明显常量求值的地方，`std::is_constant_evaluated()` | 同 | p19-manifestly-constant-evaluated、p19-constant-function-call、p19-constraint |
| 19.5 | 能用在常量表达式里的变量的初始值 | 异 | p19-const-local；`const` 变量不算（§10） |
| 20 | 常量表达式里命名的 constexpr 函数模板在那里实例化 | 同 | p20-needed |

## 实现之间不一致的

- /5.13 标准例子里的 `*&n`：clang 23 接受，gcc 16 拒绝。标准说取地址是 odr-use，Kern 按标准拒绝。
- /15：clang 23 拒绝 `A{42}`，gcc 16 只接受 `T t{}` 这种值全部来自默认值的。Kern 按标准都接受。
