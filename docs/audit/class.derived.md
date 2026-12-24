# [class] 审计（五）：继承、虚函数、抽象类

对照 N4950 的 11.7 [class.derived]，2026-12-24。做法见 `docs/audit-plan.md`。

对照程序在 `test/audit/class-derived.kn`（Kern）和 `test/audit/Inputs/class-derived.cpp`（C++）。手动对照：

```bash
python3 utils/audit.py --kernc "build/bin/kernc --no-cache" --cxx "clang++ -std=c++23" test/audit/class-derived.kn
```

结果：201 个例子，Kern 和 clang 23 一致，或者不一致的地方标明了原因。跨模块的在 `test/modules/base-names.kn`。

类别：**同** = 和 C++ 一样；**异** = 有意不同，spec 里写明了；**无** = 还没实现；**不适用** = Kern 没有这个语言特性。

## 审计中改的

- **结果错误**：`struct C : A, B`，`A` 和 `B` 各有一份 `L`。在 `C` 的成员函数里写 `B::n = 6`、`B::set(6)`，改的是 `A` 里的那一份。原因是 `B::n` 找到成员 `L::n` 之后，丢了"经过 `B`"这个信息，从 `C` 到 `L` 走了第一条路。对象写明的 `c.B::n`、`this->B::n` 一直是对的（dup-call-through、dup-this-arrow、dup-virtual、dup-constexpr、dup-template 等）。
- 同样的类里写 `L::n`、`L::get()` 有歧义，以前收下，现在报错（dup-virtual-ambiguous-call、dup-sizeof、mi-direct-and-indirect-used）。
- `[&]` 的 lambda 里只写了 `Base::f()` 或 `Base::m` 时，没有自动捕获 `this`（cap-base-call、cap-template-base、cap-pack）。
- 静态成员函数的 `[&]` lambda 里调用非静态的成员函数，报的是"编译器的错误"，现在说明没有对象（cap-static-bare、cap-static-function）。
- 基类在别的模块里时，派生类里写 `Shape::area()` 报"`Shape` 不是模块"。现在在派生类里基类用自己的名字就行（name-of-base-*，`test/modules/base-names.kn`）。
- 虚函数带 `requires` 子句，以前收下，现在报错（requires-override、requires-virtual）。
- `virtual ~B() final` 在没有基类的类里以前报错，现在可以写（dtor-final、dtor-final-alone）。
- 直接调用没有函数体的纯虚函数，以前到链接才失败，现在编译时报错（abs-pure-not-defined-called、pure-qualified-object）。
- 同一个直接基类写了两次时，除了错误还有两条多余的警告，去掉了（derived-same-direct-twice）。
- `o.Out::A::f()`、`o.geom::Shape::f()`，类名有几层或者带模块名，以前是语法错误，现在可以写（object-nested-qualifier）。
- 派生类的函数挡住了基类的重载、调用因此失败时，多一条 note 指出被挡住的那个，并建议 `using`（virt-hidden-by-args）。

## 有意和 C++ 不同的

- **只有 public 继承**（§5.7）：derived-private、derived-protected、derived-class-default。
- **覆盖必须写 `override`**（§5.7）：virt-implicit-override、virt-virtual-again-no-override、virt-template-class-missing-override。
- **不隐式切片**（§5.7）：slice、derived-conversions。
- **初始化列表里基类按构造的顺序写**（§5.7）：mi-order-init-list。
- **没有纯虚析构函数，析构函数不能是 deleted**（§5.7、§5.4）：dtor-pure、dtor-deleted。
- **有虚函数的类，析构函数自动是虚的**（§5.7）：dtor-virtual-no-override。
- **没有 RTTI 和指向成员的指针**：virt-dynamic-cast、virt-member-pointer。
- **`[=]` 不捕获 `this`**（§6）：cap-base-copy。
- 类模板的成员函数在类里定义（§8.1）：pure-template-defined。

## 逐条

### [class.derived.general]、[class.mi]

| 条款 | 内容 | 类别 | 例子和说明 |
|---|---|---|---|
| general/1 | 基类的写法、`virtual` 和访问说明符的先后 | 同 | derived-example、mi-virtual-keyword-order、mi-virtual-twice-keyword、derived-pack |
| general/1、[class.access.base] | private、protected 继承 | 异 | derived-private、derived-protected、derived-class-default |
| general/2 | 基类是一个完整的、不是 union、不是 `final` 的类；可以是别名、`decltype`、模板参数 | 同 | derived-from-non-class、derived-from-int-alias、derived-from-union、derived-from-final、derived-from-param、derived-from-param-int、derived-from-decltype、derived-crtp、derived-const-base |
| general/5 | 基类子对象的布局 | 同 | derived-layout、derived-layout-tail（§5.7 和 clang 一致） |
| [class.pre]/2 | 在派生类里能直接写基类的名字 | 同 | name-of-base-nested、name-of-base-hidden；类外面的 `B::A` 不能写（异，§5.1）：name-of-base-is-member、name-of-base-through；基类是类模板的实例时没有，见 §5.7 |
| mi/2 | 构造顺序是写的顺序 | 同 | mi-order；初始化列表的顺序见"有意不同" |
| mi/3 | 同一个直接基类不能写两次；间接的可以有几份 | 同 | derived-same-direct-twice、derived-same-through-alias、derived-pack-same、mi-indirect-twice、mi-direct-and-indirect |
| mi/4～5 | 每个非虚的各有一份，用 `A::m` 指明；虚基类共用一份 | 同 | dup-*、mi-indirect-twice-ambiguous、mi-same-three-way、mi-virtual-one、mi-virtual-and-not |
| [class.base.init]/7、13 | 虚基类由整个对象的构造函数构造，最先 | 同 | mi-virtual-order、mi-virtual-init-ignored、mi-virtual-no-init |
| [expr.static.cast]/11 | 往下转 | 同 | mi-cast-down、mi-cast-down-ambiguous、mi-cast-down-virtual |

### [class.virtual]

| 条款 | 内容 | 类别 | 例子和说明 |
|---|---|---|---|
| 1 | 有虚函数的类是多态的，按对象的类选函数 | 同 | virt-poly、virt-three-levels、virt-operator、virt-overload-set |
| 2 | 同名、同参数、同 cv、同引用限定的函数覆盖基类的 | 同 | virt-hides-not-overrides、virt-const-differs、virt-param-top-const、virt-ref-qualifier、virt-nested-param-type；要写 `override` |
| 2 | 每个虚函数只有一个最终覆盖 | 同 | virt-no-unique-final、virt-dominance、virt-two-copies、virt-two-copies-one-override、virt-siblings、virt-using-other |
| 3 | 派生类里的同名函数隐藏基类的 | 同 | virt-hidden-call、virt-hidden-overload |
| 4 | 覆盖 `final` 的函数是错误 | 同 | final-function、final-function-hidden、final-other-signature、final-pure |
| 5 | 写了 `override` 却没有覆盖 | 同 | override-nothing、override-no-base、override-misspelt、virt-const-differs-override |
| 6 | 虚函数不能有 requires 子句 | 同 | requires-virtual、requires-override |
| 7 | 覆盖函数的参数里可以有派生类自己 | 同 | virt-nested-param-type |
| 8～9 | 协变返回 | 同 | return-covariant-*、virt-covariant-mi；多一层指针、指针对引用、类型不相关、不完整的都报错 |
| 10～11 | 不能是静态的、模板、构造函数、非成员 | 同 | virtual-static、virtual-free、virtual-constructor、virtual-template、virtual-template-same-name |
| 12 | 虚函数要有定义，除非是纯虚的 | 同 | virtual-not-defined |
| 13 | 覆盖函数的访问权限可以不同，按静态类型检查 | 同 | virt-private-override |
| 15 | 带类名的调用不走虚表 | 同 | qualified-call、cap-base-call |
| 16 | deleted 的只能覆盖 deleted 的 | 同 | deleted-both、deleted-one、deleted-other |
| 17 | `consteval` 的只能覆盖 `consteval` 的；`constexpr` 不限 | 同 | consteval-one、constexpr-virtual、constexpr-overrides-plain |
| [dcl.fct.default]/10 | 默认实参按静态类型 | 同 | virtual-default-args、virtual-default-args-missing、virtual-default-args-differ |

### [class.abstract]

| 条款 | 内容 | 类别 | 例子和说明 |
|---|---|---|---|
| 1 | `= 0` 只能写在虚函数上，不能同时写函数体 | 同 | abs-pure-not-virtual、abs-pure-one、abs-pure-body-inline |
| 2 | 抽象类没有自己的对象；可以有指针和引用 | 同 | abs-variable、abs-member、abs-uses、abs-pointer-ref、abs-vector-of、abs-sfinae-param、abs-new-through-template |
| 2 | 纯虚函数可以在类外定义，用 `A::f()` 调用 | 同 | abs-pure-with-body、pure-defined-later；没有定义的见上 |
| 3 | 参数、返回值不能是抽象类 | 同 | abs-param、abs-return、abs-cast、abs-function-type、abs-lambda-param |
| 4 | 继承来的纯虚函数没有覆盖时仍是抽象类 | 同 | abs-inherited、abs-inherited-complete |
| 5 | 可以用纯虚函数覆盖不是纯虚的 | 同 | abs-pure-overrides、abs-pure-overrides-object |
| 6 | 构造、析构时调用纯虚函数是未定义行为 | 异 | 打印消息后终止（§5.7）；ctor-calls-virtual、ctor-virtual-base-calls 是有函数体的情况 |

## 还没有的

- `std::is_abstract_v`（abs-trait），留给标准库的审计。
- `std::array<A, 2>*`，`A` 是抽象类：Kern 写到这个类型就实例化 `array`，报错；C++ 只有指针时不实例化。这是模板实例化时机的问题，留给第 13 章（[temp.inst]/2）。
- 有些错误报在标准库的代码里（`std::make_unique<A>()`、`std::array<A, 2>`，`A` 是抽象类），审计脚本只认例子自己的行，所以没有收进例子；手动试过，都报错。
- 基类是别的模块的类模板的实例时，不能只写模板名 `Box::get()`，要写 `ds::Box<int32_t>::get()`。
