# [expr] 审计（三）：后缀表达式

对照 N4950 的 7.6.1（[expr.post]）：下标、函数调用、`T(x)`、成员访问、`x++`、`dynamic_cast`、`typeid`、`static_cast`、`reinterpret_cast`、`const_cast`，2026-12-21。做法见 `docs/audit-plan.md`，第 7 章的分块见 `docs/audit/expr.conv.md`。

对照程序在 `test/audit/expr-post.kn`（Kern）和 `test/audit/Inputs/expr-post.cpp`（C++）。手动对照：

```bash
python3 utils/audit.py --kernc "build/bin/kernc --no-cache" --cxx "clang++ -std=c++23" test/audit/expr-post.kn
```

结果：63 个例子，Kern 和 clang 23 一致，或者不一致的地方标明了原因。

类别：**同** = 和 C++ 一样；**异** = 有意不同，spec 里写明了；**无** = 还没实现；**不适用** = Kern 没有这个语言特性。

## 审计中改的

**错误的代码和崩溃：**

- **对空指针做 `dynamic_cast<void*>`，程序段错误。** 生成的代码先读虚函数表，再判断是不是空。现在先判断，空指针得到空指针（[expr.dynamic.cast]/6）。编译期求值本来就是对的。
- **`static_cast<S&&>(make())`，编译器崩溃。** 语义检查放过了临时对象，降级时却要它已经有地址。现在临时对象照样造出来，并且用它初始化引用变量时活得和引用一样久。

- **`const Ref& r = Ref{4};`，`Ref` 里有引用成员**：`4` 所在的临时对象在这一句结束时就没了，`r.m` 读到的是别的值。现在它和 `r` 活得一样久（[class.temporary]/6）。例子本来就在 `test/audit/basic-types.kn` 里，不优化时碰巧读到 4，`-O2` 和 `-fpoison-ended-objects` 下才错。`static const Ref& r = Ref{f()};` 有同样的问题，现在和 `static const Ref r = ...` 一样报"还没有实现"。
- **`T(x)`，`x` 是 `T` 类型的临时对象**：直接就是这个对象，不需要拷贝构造函数（[dcl.init.general]/16.6.1）。以前拷贝被删除时报错。

**以前报错、现在和 C++ 一样的：**

- **多个下标**（C++23）：`o[i, j]`、`o[]`、`o[xs...]`，`operator[]` 可以有任意个参数，也可以是 `static` 的。以前是 spec 里写着"还没有"的一条。
- **引用的 `const_cast`**：`const_cast<T&>(cr)`、`const_cast<T&&>(cr)`，以前一律报错，而且报的是 `static_cast` 的规则。指针的 `const_cast` 以前只能改最外面一层，现在每一层都行。
- **引用的 `reinterpret_cast`**：`reinterpret_cast<uint32_t&>(x)`；整数、枚举转成自己的类型也可以。
- **`static_cast` 到引用，操作数是临时对象**：`static_cast<const S&>(S{})`、`static_cast<const double&>(f)`。以前 `docs/audit/basic.types.md` 记成"异"，现在改成"同"。
- **`static_cast<S>(x)`，`S` 是类**：和 `S(x)` 一样创建对象。以前只有 `x` 的类有转换运算符时才行，用构造函数的都报错，所以模板里的 `static_cast<T>(x)` 换成类就不能用。
- **`T()`**：`int32_t()`、`void()`。以前在模板里写 `T()` 可以，直接写内置类型的名字不行。
- **`auto(x)`、`auto{x}`**（C++23）。
- **指针显式转成 `bool`**：`bool(p)`、`static_cast<bool>(p)`。

**类型给错的：**

- 临时对象的标量成员是 xvalue（[expr.ref]/6）：`decltype((make().n))` 是 `int32_t&&`，以前是 `int32_t`。类类型的成员本来就对。

**以前不报错、现在报错的：**

- `reinterpret_cast<uint8_t**>(pp)`，`pp` 是 `const int32_t**`：去掉了里面一层的 `const`，C++ 也不允许。以前只检查最外面一层。
- 返回局部变量的成员（`return s.n;`）、返回转换过的局部变量（`return static_cast<T&&>(s);`）的引用。§4.4 本来就规定直接看得出来的悬垂引用报错，漏了这两种。

## 规则表

### [expr.sub]、[expr.call]

| 条款 | 规则 | 类别 | 例子 / spec |
|---|---|---|---|
| [expr.sub]/1 | 下标可以有零个或多个，用来调用类的 `operator[]`；对象先求值 | 同 | sub1-any-number-of-indices、sub1-default-arguments、sub1-static-operator、sub1-wrong-number、sub1-order（审计中改的） |
| [expr.sub]/1、[expr.call]/1 | 实参可以是 `{...}` | 无 | sub1-braced-argument（§3.2） |
| [expr.sub]/2 | `p[i]` 是 `*(p + i)`，只有一个下标 | 同 | sub2-pointer、sub2-pointer-one-index |
| [expr.sub]/2 | `i[p]` | 异 | sub2-index-on-the-left：指针写在左边（§4.3） |
| [expr.call]/1 | 被调用的是函数或函数指针 | 同 | call1-pointer-to-function |
| /2 | 虚函数调用最终覆盖的那个，除非名字带限定 | 同 | call2-virtual |
| /3 | 没有隐式声明 | 同 | call3-undeclared |
| /4 | 类型是写出来的那个函数的返回类型 | 同 | call4-covariant-result |
| /5 | 经过类型不对的函数指针调用是 UB | 同 | 不检查 |
| /6、/9 | 形参用实参初始化 | 同 | call6-by-value-and-by-reference |
| /7 | 被调用者先于实参求值；实参之间的顺序 C++ 不规定 | 同（实参的顺序更严） | call7-callee-first；Kern 从左到右（§7.1） |
| /8 | 结果来自 `return` | 同 | §4.4 |
| /10 | 默认实参、实参个数 | 同 | call10-number-of-arguments |
| /11 | C 的 `...`：`float` 变 `double`，小整数变 `int` | 同（类对象报错） | call11-c-variadic；C++ 里传类对象是有条件支持 |
| /12 | 可以递归，`main` 除外 | 同 | call13-main |
| /13 | 返回 `T&` 是左值，`T&&` 是 xvalue，其余是纯右值 | 同 | call14-value-category |

### [expr.type.conv]、[expr.ref]、[expr.post.incr]

| 条款 | 规则 | 类别 | 例子 / spec |
|---|---|---|---|
| [expr.type.conv]/1 | `auto(x)`、`auto{x}`；类模板实参推导 | 同 | type-conv1-auto、type-conv1-auto-one-value（审计中改的）；§8.8 |
| /2 | `T(x)` 是转换，`T{x}` 是初始化；`T()`、`void()` | 同 | type-conv2-empty（审计中改的）、type-conv2-cast-and-braces、type-conv2-more-than-one-value |
| [expr.ref]/1 | 对象表达式总是求值，静态成员也一样；`x.template f<T>()` | 同 | ref1-object-is-evaluated-for-a-static-member、ref1-template-keyword |
| /2～4 | `.` 用于对象，`->` 用于指针；要是类类型 | 同 | ref2-dot-and-arrow、ref4-class-type |
| /5 | 位域 | 不适用 | 没有位域 |
| /6 | 结果的类型和值类别；引用成员、静态成员是左值；`mutable` | 同 | ref6-value-category（审计中改的）、ref6-returned-member-of-a-local（§4.4） |
| /7 | 成员所在的基类有歧义 | 同 | ref7-ambiguous-base |
| /8 | 对象的类型和表达式的不相似是 UB | 同 | §11 |
| [expr.post.incr]/1、2 | 结果是原来的值；操作数是可修改的左值，不能是 `bool` | 同 | incr1-value-is-the-old-one、incr1-operand |

### [expr.dynamic.cast]、[expr.typeid]

| 条款 | 规则 | 类别 | 例子 / spec |
|---|---|---|---|
| [expr.dynamic.cast]/6、7 | 转成 `void*` 得到整个对象；空指针得到空指针 | 同 | dyn7-to-void-pointer（空指针是审计中改的） |
| /3～5、8、9 | 转成同一类型、基类、派生类；失败时的结果 | 异 | dyn4-up-and-down：转成基类本来就是隐式的，转成派生类需要 RTTI（§5.7） |
| [expr.typeid] | `typeid` | 异 | typeid1（§5.7） |

### [expr.static.cast]

| 条款 | 规则 | 类别 | 例子 / spec |
|---|---|---|---|
| /1 | 转成 `T&` 是左值，`T&&` 是 xvalue | 同 | static1-to-reference |
| /2、12 | 基类转派生类；不能从虚基类转，不能去掉 `const` | 同 | static2-down-to-derived、static2-not-down |
| /3 | 左值转成 `T&&` | 同 | static1-to-reference |
| /4 | 能写 `T t(E);` 就能转；`T` 是引用时可以指向临时对象 | 同 | static4-to-reference-of-a-temporary（审计中改的）、static4-to-reference-of-a-temporary-runs、static4-returned-cast-of-a-local、static4-overloaded-function、static4-pointer-to-bool（审计中改的） |
| /4 | `static_cast<S>(x)` 用 `S` 的构造函数 | 同 | static4-explicit-constructor、static4-no-constructor（审计中改的） |
| /5 | 别的都不行 | 同 | static5-nothing-else |
| /6 | 转成 `void` | 同 | static6-to-void |
| /7、11 | 标准转换反过来 | 同 | static7-numbers |
| /9、10 | 枚举和整数之间 | 同 | static9-enums-and-integers |
| /9、10 | 枚举和浮点、枚举和枚举之间 | 异 | static10-enums-and-others：先转成整数（§4.6） |
| /13 | 成员指针 | 不适用 | 没有成员指针 |
| /14 | `void*` 转回对象指针 | 同 | static14-void-pointer、static14-void-pointer-const |

### [expr.reinterpret.cast]、[expr.const.cast]

| 条款 | 规则 | 类别 | 例子 / spec |
|---|---|---|---|
| [expr.reinterpret.cast]/2 | 不能去掉 `const`；可以转成自己的类型 | 同 | reinterpret2-own-type、reinterpret2-not（审计中改的） |
| /4、5 | 指针和足够大的整数之间 | 同（只认 64 位整数） | reinterpret4-pointer-and-integer、reinterpret4-round-trip |
| /5 | 枚举转成指针 | 异 | 先转成整数（§4.6） |
| /6、8 | 函数指针之间、函数指针和对象指针之间 | 同 | reinterpret6-functions |
| /7、9 | 对象指针之间；`nullptr` 不行 | 同 | reinterpret2-not |
| /10 | 成员指针 | 不适用 | 没有成员指针 |
| /11 | 引用：`*reinterpret_cast<T*>(&x)` | 同 | reinterpret11-reference（审计中改的） |
| [expr.const.cast]/3 | 指针，每一层的 `const` 都能改 | 同 | const3-pointers（审计中改的）、const3-nothing-else |
| /4 | 引用；类的临时对象可以转成 `T&&` | 同 | const4-references（审计中改的） |
| /6 | 写一个本来就是 `const` 的对象是 UB | 同 | 编译期求值时报错（§10） |

编译期求值里这些写法（`reinterpret_cast` 除外）见 casts-compile-time。

## 留下的问题

- 实参写成 `{...}`（`f({1, 2})`、`o[{1, 2}]`）：重载决议要给花括号列表排转换的先后（[over.ics.list]），审 [over] 和 [dcl.init.list] 时做。
