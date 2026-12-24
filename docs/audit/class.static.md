# [class] 审计（三）：静态成员、位域、嵌套类

对照 N4950 的 11.4.9～11.4.12：[class.static]、[class.bit]、[class.free]、[class.nest]、[class.nested.type]，以及 6.5.2 [class.member.lookup] 里和静态成员、成员类型有关的部分，2026-12-23。做法见 `docs/audit-plan.md`。

对照程序在 `test/audit/class-static.kn`（Kern）和 `test/audit/Inputs/class-static.cpp`（C++）。手动对照：

```bash
python3 utils/audit.py --kernc "build/bin/kernc --no-cache" --cxx "clang++ -std=c++23" test/audit/class-static.kn
```

结果：113 个例子，Kern 和 clang 23 一致，或者不一致的地方标明了原因。Kern 的 `static constinit` 在 C++ 里写成 `static inline constinit`。

类别：**同** = 和 C++ 一样；**异** = 有意不同，spec 里写明了；**无** = 还没实现；**不适用** = Kern 没有这个语言特性。

## 审计中改的

结果不对的：

- **嵌套类继承外层类时编译器卡死**：`struct E { struct I : E {}; };`。`I` 有 `E` 的全部成员类型，`I` 自己也在内，所以 `E::I::I`、`E::I::I::I`……没有尽头，解析前收集类型名时停不下来。两个类互相嵌套、互相继承也一样（nest-derives- 开头的几个、nest-many-derived-in-one、nest-shadowed-names-in-a-circle、`test/modules/nested-in-a-circle.kn`）。
- **两个基类有同名的静态成员、静态函数、成员类型时，悄悄用第一个基类的**。以前只有非静态成员报歧义。运算符也是：`c + 1`、`c(1)`、`c[1]`、`*c`、`c == 1` 只看第一个基类，所以由 lambda 拼成的类忘了写 `using Fs::operator()...;` 时，`b(1)` 可能调用参数是 `double` 的那个，尽管后面有参数是 `int32_t` 的（lookup- 开头的几个）。
- **`A::f(i)` 只在静态函数里选**：还有一个更合适的非静态 `f` 时，悄悄调用不那么合适的静态函数，和 `a.f(i)` 调用的不是同一个。现在和 C++ 一样，全部一起选，选中非静态的就报错（mfct-best-needs-an-object、mfct-explicit-object-competes、static-mfct-overload-needs-an-object）。

以前不能用的：

- 嵌套类里 `sizeof(x)`、`decltype(x)`，`x` 是外层类的数据成员（nest1-sizeof-a-member、nest1-decltype-and-sizeof）。

报错的：

- 没有名字的位域 `uint32_t : 5;` 说"没有位域"，以前说"缺成员名"（bit2-without-a-name）。
- `static const int32_t n = 5;` 报错之后按常量继续检查，后面拿它当常量用不再跟着报错（static-data4-const-without-constexpr、static-data4-const-is-a-constant）。
- 构造函数的初始化列表里写静态成员，说明它是静态的，以前说"没有这个成员"（static-data-in-the-initializer-list）。

## 有意和 C++ 不同的

- **静态数据成员写 `static constinit` 或 `static constexpr`，值写在类里**，不在类外定义（§5.1）。所以类型可以是这个类自己：`static constinit A first{4};`（static-data2-its-own-class-with-a-value），C++ 要在类外定义。
- **类里的名字不分先后**，类型在定义前就能用（§5.1）：嵌套类可以继承外层类、可以有外层类的成员；不需要也不接受前置声明 `struct I;`，不能在类外定义 `struct E::I { ... };`（nest2-defined-later、nest2-uses-a-later-one）。
- **外层类里可以用嵌套类成员的默认值**：`struct A { struct Options { int32_t size = 4; }; A(const Options& o = Options{}); };`。C++ 不允许，要把 `Options` 移到外面（nest-aggregate-argument、nest-default-initializer-in-the-outer）。
- **没有位域**（§4.6），用掩码和移位（bit3-by-hand）。
- **没有 `new`、`delete`**，类也没有自己的 `operator new`（§11）；没有 `thread_local`（§1）。

## 逐条

### [class.static]

| 条款 | 内容 | 类别 | 例子和说明 |
|---|---|---|---|
| general/1 | `C::s`、`o.s`、`p->s`，`o` 照样求值 | 同 | static1-named-in-every-way、static1-through-a-null-pointer-type、static-data-in-a-union |
| general/2 | 定义里的名字先在类里找 | 同 | static1-same-names-in-the-definition、static-data-as-a-default-argument |
| general/3 | 访问控制 | 同 | static-data3-private、static-data3-protected、static-data3-private-in-the-initializer（C++ 不能在类里调用这个类的 `constexpr` 函数求常量） |
| mfct/1 | 类外定义不写 `static` | 同 | static-mfct-outside、static-mfct-static-again-outside |
| mfct/2 | 没有 `this`；不能是 `const`、`&`、`virtual`；不能和同参数的非静态函数并存 | 同 | static-mfct-no-this、static-mfct-with-an-object、static-mfct-qualifiers、static-mfct-volatile、static-mfct-same-as-not-static |
| [over.call.func]/3 | `A::f(x)` 时静态和非静态的一起选 | 同 | mfct-best-needs-an-object、mfct-static-one-is-better、mfct-explicit-object-competes、static-mfct-overloads、static-mfct-overload-needs-an-object |
| [over.over] | 当值用是普通函数指针 | 同 | static-mfct-pointer |
| [over.oper] | 只有 `()` 和 `[]` 可以是静态的 | 同 | static-mfct-operators、static-mfct-other-operators |
| data/1 | 不是对象的一部分；不能是 `mutable`；经过 `const` 对象也能改 | 同 | static-data1-one-object、static-data1-const-object、static-data1-mutable、static-data-designated、static-data-in-the-initializer-list |
| data/1 | `thread_local` | 不适用 | static-data-thread-local（§1） |
| data/2、3 | 类里声明、类外定义 | 异 | static1-forms、static-data1-only-declared、static-data1-defined-outside、static-data2-its-own-class、static-data2-its-own-class-with-a-value（§5.1） |
| data/2 | 指向自己这个类的指针 | 同 | static-data2-pointer-to-its-own-class |
| data/4 | 常量 | 同 | 写 `static constexpr`：static-data4-const-changed、static-data4-address、static-data-constexpr-without-a-value、static-data-used-as-a-size、static-data-auto；只写 `static const` 报错（§5.1）：static-data4-const-without-constexpr、static-data4-const-is-a-constant |
| data/6 | 初始化和销毁和命名空间作用域的变量一样 | 同 | static-data-constinit-not-a-constant、static-data-with-destructor、static-data-reference；互相用到、绕圈：static-data-order（C++ 要先声明）、static-data-cycle |
| [temp.static] | 类模板每个实例一份 | 同 | static-data-of-a-template |

### [class.bit]、[class.free]

| 条款 | 内容 | 类别 | 例子和说明 |
|---|---|---|---|
| bit/1～4 | 位域 | 不适用 | bit1-field、bit1-with-a-value、bit2-without-a-name；代替的写法：bit3-by-hand（§4.6） |
| free/1～9 | 类自己的 `operator new`、`operator delete` | 不适用 | free1-operator-new、free1-operator-new-not-static、free-new-and-delete（§11） |
| free/5 | 经过基类指针释放，用虚析构函数 | 同 | free-virtual-destructor |

### [class.nest]、[class.nested.type]

| 条款 | 内容 | 类别 | 例子和说明 |
|---|---|---|---|
| nest/1 | 名字在外层类的作用域里 | 同 | nest1-example、nest1-example-uses、nest1-not-found-outside、nest1-same-name-in-two、nest1-hides-the-outer-type、nest1-deep-named-as-the-outer、nest-union-and-enum、nest-inherited、nest-through-an-object |
| nest/1 | 没有外层类的对象；外层类也不多出一个成员 | 同 | nest1-example-wrong、nest1-no-objects-inside |
| [expr.prim.id.general]/3 | 不求值的地方可以写外层类的数据成员 | 同 | nest1-sizeof-a-member、nest1-decltype-and-sizeof、nest1-private-sizeof |
| [class.mem]/21 | 成员类型不能和类同名 | 同 | nest1-named-as-the-outer |
| nest/2 | 成员在类外定义 | 同 | nest2-members-outside、nest2-types-in-front |
| nest/2、3 | 前置声明、在类外定义嵌套类 | 异 | nest2-defined-later、nest2-uses-a-later-one（§5.1） |
| [class.derived]/2、[class.mem]/8 | 嵌套类用到外层类时外层类还不完整 | 异 | 不分先后（§5.1）：nest-contains-the-outer、nest-derives-inside、nest-derives-from-the-outer-twice、nest-derives-in-each-other、nest-derives-in-a-template、nest-shadowed-names-in-a-circle、nest-many-derived-in-one、nest-default-initializer-in-the-outer、nest-aggregate-argument。真的绕圈时报错：nest-contains-in-a-circle、nest-derives-and-is-a-member、nest-derives-from-the-outer、nest-derives-from-itself |
| nest/4 | 嵌套类里定义的友元 | 同 | nest4-friend-of-a-nested；对外层类的访问权见下面 |
| [class.access.nest] | 嵌套类能用外层类的私有成员，反过来不行 | 同 | nest-access-to-outer、nest-private、nest-outer-does-not-see-private |
| [temp.mem.class] | 类模板里的嵌套类 | 同 | nest-in-a-template（`T{{...}}` 的意思不同，§3.2） |
| nested.type/1 | 成员类型和别的成员一样查找、一样受访问控制 | 同 | type1-same-rules、type1-private |

`E::I::J::I::J` 这样在圈里绕第二次的名字，要写 `typename E::I::J::I::J`（nest-derives-from-the-outer-twice）。

### [class.member.lookup]

| 条款 | 内容 | 类别 | 例子和说明 |
|---|---|---|---|
| /4～6 | 两个基类都有这个名字，派生类没有声明：有歧义，不管是什么成员 | 同 | lookup-static-in-two-bases、lookup-static-functions-in-two-bases、lookup-static-template-in-two-bases、lookup-types-in-two-bases、lookup-operators-in-two-bases、lookup-operators-without-using、lookup-comparison-in-two-bases、lookup-in-two-bases-of-the-outer、static-data-in-two-bases；约束里是不满足：lookup-in-a-constraint |
| /4 | 派生类的声明隐藏基类的；`using` 把几个合在一起 | 同 | static-data-hidden-in-derived、lookup-using-chooses、lookup-operators-with-using |
| /5 | 同一个类在对象里出现几次，静态成员只有一个 | 同 | static-data-in-one-base-twice |
| /6 | 两个别名是同一个类型 | 同 | lookup-same-type-in-two-bases、lookup-same-type-in-two-of-three。clang 不算歧义，g++ 算；Kern 和 clang 一样 |

## 编译器和标准不同的

- **嵌套类里定义的友元函数能不能用外层类的私有成员**。[class.nest]/4 说没有特别的访问权，clang 和 g++ 都让它用，Kern 和它们一样：它写在外层类的花括号里，外层类的作者看得见（nest4-friend-inside）。嵌套类里只声明、定义在外面的友元不行，三家一样（nest4-friend-outside）。
