# [dcl.fct.def] 审计：函数定义、`= default`、`= delete`、协程

对照 N4950 9.5 [dcl.fct.def] 全部条款，2026-12-22。做法见 `docs/audit-plan.md`。

对照程序在 `test/audit/dcl-fct-def.kn`（Kern）和 `test/audit/Inputs/dcl-fct-def.cpp`（C++）。手动对照：

```bash
python3 utils/audit.py --kernc "build/bin/kernc --no-cache" --cxx "clang++ -std=c++23" test/audit/dcl-fct-def.kn
```

结果：50 个例子，Kern 和 clang 23 一致，或者不一致的地方标明了原因。

类别：**同** = 和 C++ 一样；**异** = 有意不同，spec 里写明了；**无** = 还没实现；**不适用** = Kern 没有这个语言特性。

## 审计中改的

**漏掉的错误：**

- **拷贝能改掉 `const` 对象。** 用户写的 `T(T&)` 被当作拷贝构造函数，拷贝 `const` 对象时也调用它，它却可以修改那个对象；含有这种成员的类，拷贝也一样，`operator=(T&)` 同理。现在拷贝构造函数和拷贝赋值只能接受 `const T&`，移动的只能接受 `T&&`，别的写法报错（理由见下）。
- **被删除的虚函数覆盖没被删除的，或者反过来**（[class.virtual]/16）：以前到链接时才失败。现在在派生类里报错。两边都删除时以前也链接失败，现在可以。
- **`virtual T& operator=(const T&) = default;`** 以前到链接时才失败，现在报错。
- 类外定义写了 `override`、`final`，以前不报。

**类模板里的 `= default`：**

- `Box(const Box&) = default;` 以前要求每一个 `T` 都能拷贝，`Box<std::unique_ptr<int32_t>>` 一出现就报错，所以一个要写移动操作的类模板没办法同时支持能拷贝和不能拷贝的 `T`。现在和 C++ 一样，编译器写不出来的那个函数算作被删除，用到才报错，并说明是哪个成员的原因；`std::copy_constructible<Box<...>>` 得到 `false`。写不出来的移动操作让位给拷贝，也和 C++ 一样。
- `Box() = default;` 以前在 `T` 没有默认构造函数时，`std::default_initializable<Box<T>>` 说可以，真的创建却报错。现在说不可以。

**报错改好的：**

- `auto f() = delete;` 以前报"没有函数体可以推导返回类型"，C++ 允许，现在也允许。
- 普通函数写了成员初始化列表、`= default`、`= 0`、`override`，函数体写成 `try { ... } catch ...`：以前是"需要分号"加上几条后续错误，现在各报一条，说出原因。
- 类外写 `= default`：以前说"类外只能定义"，而这在 C++ 里正是定义；默认构造函数和析构函数又可以这样写。现在一律说要写在类里。
- 条件里用到被删除的 `operator bool`、类外写 `= delete`：同一个错误报两遍，现在一遍。
- `__func__`、`__FUNCTION__`、`__PRETTY_FUNCTION__`：提示用 `std::source_location`。

## 有意和 C++ 不同的

- **`T(T&)`、`T(const T&&)`、`operator=(T&)`、`operator=(const T&&)` 是错误，包括 `= default` 和 `= delete` 的。** 有了 `T(T&)`，一个类能不能拷贝就取决于对象是不是 `const`，这个性质还会传给所有包含它的类，标准里有一整套规则处理它。它的用途是"拷贝"时拿走对方的东西（`std::auto_ptr`，C++17 删掉了），这件事现在由移动来做；另一个用途是抢在转发构造函数前面，Kern 没有这个问题（§8.6）。`const T&&` 不能拿走任何东西。代价：从 C++ 搬过来的这种类要改写；拷贝时真的要改对方的东西（比如引用计数），把那个成员写成 `mutable` 或者放在指针后面。
- **不在模板里的类，`= default` 写不出来就是错误。** C++ 悄悄把它变成被删除的，clang 只给警告。写 `= default` 是要这个函数，得不到应该马上知道；想删除就写 `= delete`。
- **`= default` 只写在类里。** C++ 在类外写它，是为了让函数留在 `.cpp` 里，不出现在头文件里；Kern 没有头文件。类能不能按字节拷贝要看它是不是编译器写的，从类的定义里就应该看得到。
- **虚的赋值运算符不能 `= default`。** 编译器写的版本只赋值这个类自己的成员，经过基类引用调用时会漏掉派生类的部分。

## 规则表

| 条款 | 规则 | 类别 | 例子 / 说明 |
|---|---|---|---|
| [dcl.fct.def.general]/1 | 函数体的几种形式 | 同 | general1-bodies |
| /1 | 函数 `try` 块 | 不适用 | general1-function-try、general1-try-alone：没有异常（§9） |
| /1 | `override`、`final` 只在类里 | 同 | general1-override-outside（审计中改的） |
| /2 | 只能在命名空间作用域或类里定义 | 同 | general2-only-outside-functions |
| /2 | 参数和返回类型不能是抽象类，被删除的函数除外 | 同 | general2-abstract |
| /2 | 参数和返回类型要完整 | 异 | general2-class-defined-later：类可以在后面定义（§2.2） |
| /4 | 只有构造函数有成员初始化列表 | 同 | general4-initializers |
| /6 | 不用的参数可以没有名字 | 同 | general6-unnamed |
| /7、/8 | `__func__` | 异 | general8-func：没有，用 `std::source_location`（§10）；general8-source-location |
| [dcl.fct.def.default]/1.1 | 哪些函数可以 `= default` | 同 | default1-which、default1-template |
| /1.1 | 比较运算符 | 无 | default1-comparison：审 [class.compare] 时做（§5.6） |
| /1.2 | 不能有默认实参 | 同 | default1-default-argument |
| /2.1 | 可以有引用限定 | 同 | default2-ref-qualified、default2-ref-qualified-temporary |
| /2.2 | 可以写成显式对象参数 | 同 | default2-explicit-object |
| /2.3 | 异常说明可以不同 | 不适用 | 没有 `noexcept` |
| /2.4 | 参数可以是 `T&` | 异 | default2-copy-from-non-const：报错（§5.4） |
| /2.5 | 赋值的返回类型和参数 | 同 | default2-return-type |
| /2.5 | 赋值运算符是 `const` 的 | 异 | default2-const-operator：C++ 算作被删除，Kern 报错（§5.4） |
| /2.6 | 类型对不上的构造函数算作被删除 | 异 | default2-const-is-kept、default2-move-from-const：在声明处就报错（§5.4） |
| /3 | 能 `constexpr` 就是 `constexpr` | 同 | default3-constexpr |
| /5 | 逐个成员处理 | 同 | default5-member-by-member |
| /5 | 写不出来的算作被删除 | 异 | 类模板里相同：default5-in-a-template、default5-in-a-template-used、default5-template-default-constructor、default5-template-default-constructor-used、default5-move-falls-back；别的类报错：default5-cannot-be-written（§5.4） |
| /5 | 在类外写 `= default` | 异 | default5-outside（§5.4） |
| /5 | 访问权限照常 | 同 | default5-private |
| /5 | 虚的赋值运算符 | 异 | default5-virtual-assignment：不能 `= default`（§5.4） |
| /6 | 写在类里的不影响"平凡" | 同 | default5-trivial |
| [dcl.fct.def.delete]/1、/2 | 选中就报错，不求值的地方也一样 | 同 | delete2-call、delete2-not-evaluated、delete2-in-a-concept、delete2-conversion |
| /2 | 不能取地址 | 同 | delete2-address |
| /2 | 虚函数 | 同 | delete2-virtual、delete2-virtual-mismatch（审计中改的） |
| /3 | 只接受一种实参、只能移动的类 | 同 | delete3-only-double、delete3-move-only |
| /3 | 删除 `operator new` | 不适用 | delete3-new：没有 `new` |
| /3 | 删除析构函数 | 异 | delete3-destructor：报错（§6） |
| /4 | 要写在第一个声明上，不能有函数体 | 同 | delete4-not-first、delete4-body |
| /4 | 删除函数模板的特化 | 异 | 函数模板不能特化（§8.3），写重载：delete4-specialization |
| [dcl.fct.def.coroutine] | 协程 | 无 | coroutine1-none：没有协程（§14） |

## 留下的问题

- `= default` 的 `operator==`、`operator<=>`：审 [class.compare] 时做。
