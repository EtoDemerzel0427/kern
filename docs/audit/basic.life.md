# [basic.life] 审计

对照 N4950 的 [basic.life]（6.7.3 生命期），2026-12-21。做法见 `docs/audit-plan.md`。

这一条款大多是在说什么是未定义行为，运行时不能拿输出对照。所以对照的办法是把每种情况放进常量求值：常量表达式里不能有未定义行为（[expr.const]/5.8），Kern 和 C++ 必须都拒绝。有定义的情况在编译期和运行时各执行一次，比较输出。运行时用到已结束对象的情况，靠 lit 的 `-fpoison-ended-objects` 一轮查（spec 的 KIR 一节）。

对照程序在 `test/audit/basic-life.kn`（Kern）和 `test/audit/Inputs/basic-life.cpp`（C++）。对应关系：placement new 是 `std::construct_at`，`p->~T()` 是 `std::destroy_at`，`malloc`/`std::allocator` 是 `std::allocate`（§11）。手动对照：

```bash
python3 utils/audit.py --kernc "build/bin/kernc --no-cache" --cxx "clang++ -std=c++23" test/audit/basic-life.kn
```

结果：33 个例子，Kern 和 clang 23 一致，或者不一致的地方标明了原因。

类别：**同** = 和 C++ 一样；**异** = 有意不同，spec 里写明了；**无** = 还没实现；**不适用** = Kern 没有这个语言特性。

## 审计中改的

- **真 bug**：常量求值里，派生类指针隐式转成偏移为 0 的基类指针（`B* p = &d;`），再经由它读成员，报 "a bug in the compiler"。原因是生成 KIR 时把这种转换当成"地址不变"省掉了，解释器里的指针仍然指向整个派生对象；`static_cast` 回派生类也一样。改成照样生成 `field`、`outer`，带 `keepsnull` 标记：程序里不生成代码、也不判断空指针，解释器里走进基类（`test/codegen/run-base-pointers.kn`）。这个问题和生命期无关，是写 /8.4 的例子时撞上的。
- 对已经结束的对象用 `static_cast` 转换类指针（/6.4），以前不报错。clang 23、gcc 16 也不报，标准说是未定义行为，Kern 改成报错。从指向已结束对象的 `void*` 转换也报错。办法是一条只给解释器看的 KIR 指令 `alive`。
- 对已经结束的对象做 `dynamic_cast<void*>`（/6.5），以前不报错，clang 报。改成报错。
- 在 const 局部变量的存储里 `construct_at` 新对象（/10），以前不报错，clang 报（gcc 不报）。改成报错：`slot` 指令带上 `const` 标记，解释器据此拒绝。

## 规则表

| 段 | 规则 | 类别 | 例子 / spec |
|---|---|---|---|
| 1 | 生命期从存储和初始化都完成时开始；只有存储时没有对象 | 同 | p1-allocated-no-object、p1-construct-begins、p1-own-initializer（§11） |
| 1 | 空初始化（vacuous initialization） | 不适用 | 变量都必须初始化，没有空初始化（§3.2、§5.5） |
| 1 | union 的成员只有被初始化（或 `construct_at`）的那个活着 | 同 | p1-union-member、p1-union-member-ok（§4.6 union） |
| 1 | [allocator.members] 的例外：`allocate` 开始数组的生命期，不开始元素的 | 同 | p1-allocated-no-object（§11） |
| 1.3 | 非类类型的对象被析构时结束 | 同 | p1.3-scalar-destroyed |
| 1.4 | 类类型的对象在析构函数开始时结束；析构函数里仍能用成员 | 同 | p1.4-destroyed、p1.4-in-destructor |
| 1.5 | 存储被释放或被另一个对象占用时结束 | 同 | p1.5-released、p5-reuse-without-destructor |
| 2 | 引用的生命期 | 同 | p2-reference-to-ended；局部引用见 §10 |
| 3、4 | 注：成员和基类的生命期见 [class.base.init]，构造和析构期间见 [class.cdtor] | 同 | p6-static-cast-during-construction；读还没有值的成员见 spec §5.2 |
| 5 | 不调用析构函数而结束生命期（重用、释放存储） | 同 | p5-reuse-without-destructor、p5-release-without-destructor |
| 6 | 生命期之外的指针可以当 `void*` 用 | 同 | p6-void-pointer-ok、p6-implicit-base-ok |
| 6.1 | `delete` 它 | 不适用 | 没有 `delete`；`std::deallocate` 释放存储，不经过对象 |
| 6.2 | 经由它访问非静态成员、调用非静态成员函数 | 同 | p6.2-member-call、p6.2-member-write |
| 6.3 | 隐式转成虚基类的指针 | 同 | p6.3-virtual-base（kern-only：编译期的虚基类是 C++26 的，§10） |
| 6.4 | 用作 `static_cast` 的操作数（转成 `void*` 除外） | 同 | p6.4-static-cast-derived、p6.4-static-cast-base（clang 23、gcc 16 不报，按标准报）、p6.4-static-cast-from-void |
| 6.4 | 从 `void*` 转到还没有对象的存储 | 异 | p6.4-static-cast-from-void-not-made；允许，分配器这样用内存，clang、gcc 在 C++26 里也接受（§11） |
| 6.5 | 用作 `dynamic_cast` 的操作数 | 同 | p6.5-dynamic-cast（Kern 只有 `dynamic_cast<void*>`，§5.7） |
| 6 例 1 | `mutate` 里用 placement new 换成别的类 | 不适用 | 要 `reinterpret_cast` 或从 `void*` 转成别的类，编译期都不能做（[expr.const]/5.14、/5.15）；运行时是未定义行为，同 C++ |
| 7.1、7.2 | 生命期之外的左值：访问对象、调用成员函数 | 同 | p7.1-reference-access、p7-reference-address-ok |
| 7.3 | 绑到虚基类的引用 | 同 | 和 6.3 同一条路（`vbase`），p6.3-virtual-base |
| 7.4 | `dynamic_cast`、`typeid` 的操作数 | 不适用 | 没有引用的 `dynamic_cast`，没有 `typeid`（§5.7） |
| 8 | 透明替换：同类型的新对象占同一块存储，旧名字、指针、引用指向它 | 同 | p8-example、p8-pointer-to-new、p8-member-replaced |
| 8.3 | const 的完整对象不能透明替换 | 同 | 由第 10 段拒绝（p10-const-object） |
| 8.4 | 可能重叠的子对象（基类、`[[no_unique_address]]`）不能透明替换 | 异 | p8.4-base-replaced；Kern 规定也指向新对象，没有 `std::launder`，也不需要（§11）。clang、gcc 的常量求值同样给出新值 |
| 8 注 5 | `std::launder` | 不适用 | 没有，见上一行 |
| 9 | 自动、静态存储期的对象被结束又没换回来，作用域结束时析构是未定义行为 | 同 | p9-not-restored、p9-restored |
| 10 | 在 const 完整对象的存储里创建新对象 | 同 | p10-const-object（clang 报，gcc 16 不报） |
| 10 | `std::destroy_at` 析构 const 对象 | 异 | p10-destroy-const；Kern 不接受 `const T*`，要写 `const_cast`（§11） |
| 11 | "之前""之后"指 happens-before | 不适用 | 编译期只有一个线程；Kern 还没有线程（spec 列在"以后"里） |

## 实现之间不一致的

- /6.4：已结束对象的指针用作 `static_cast`（转到基类或派生类）的操作数，标准说是未定义行为，clang 23 和 gcc 16 的常量求值都不报。Kern 报。
- /10：在 const 局部变量的存储里 `construct_at`，clang 23 报，gcc 16 不报。Kern 报。
- /8.4：换掉基类部分之后经由原来的名字读，标准说是未定义行为，clang 和 gcc 都给出新值。Kern 规定这样做有定义。
