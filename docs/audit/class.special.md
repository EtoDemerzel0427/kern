# [class] 审计（二）：构造、拷贝、赋值、析构、转换

对照 N4950 的 11.4.4～11.4.8：[special]、[class.ctor]、[class.copy.ctor]、[class.copy.assign]、[class.dtor]、[class.conv]，2026-12-23。做法见 `docs/audit-plan.md`。

对照程序在 `test/audit/class-special.kn`（Kern）和 `test/audit/Inputs/class-special.cpp`（C++）。手动对照：

```bash
python3 utils/audit.py --kernc "build/bin/kernc --no-cache" --cxx "clang++ -std=c++23" test/audit/class-special.kn
```

结果：171 个例子，Kern 和 clang 23 一致，或者不一致的地方标明了原因。

类别：**同** = 和 C++ 一样；**异** = 有意不同，spec 里写明了；**无** = 还没实现；**不适用** = Kern 没有这个语言特性。

## 审计中改的

结果不对的：

- **虚的转换运算符**经过基类的引用转换时，执行的是基类的版本，不是对象自己的（convfct-virtual、convfct-virtual-all、convfct-inherited-virtual）。`p->m` 里虚的 `operator->` 也一样（arrow-virtual）。编译器替程序写的这类调用以前没有标成虚调用。
- **选构造函数还是转换运算符**：以前一边比的是实参，一边比的是结果，本来有歧义的转换悄悄选了转换运算符（conv5-ambiguous、conv5-better-argument）。

- **`-O2` 下编译器崩溃**：从派生类的对象直接访问有虚基类的基类里的成员（`struct L : virtual V { int32_t l; }; struct D : L {};` 的 `d.l = 6`）。给 LLVM 的类型别名信息里，这种类的成员没有描述，访问时却按有描述写（assign-of-a-base-of-a-virtual-base）。

以前不能用的：

- **派生类没有基类的转换运算符**（convfct-inherited 和 convfct-inherited- 开头的几个、convfct-hidden）。
- **类外定义转换运算符**（convfct-outside 开头的几个、convfct-constexpr-outside）。
- **转换运算符模板**（convfct-template- 开头的几个）。
- **`operator=` 模板**写得出来，但是能按字节拷贝的类在 `=` 里不看它（assign1-template-is-not-one、assign1-template-only、assign1-template-and-copy）。
- **`using B::operator=;`** 没有效果（assign8-brought-in-by-using、assign8-using-of-a-template）。
- **`B::operator=(o)`** 在 `B` 的赋值是编译器生成的时候报"没有这个成员"（assign8-called-by-name、assign8-called-by-name-more）。

报错的：

- 两个转换运算符模板只有参数名不同时报重复声明（convfct-template-twice）；用别名写的同一个转换运算符也认得出来（convfct-twice、convfct-outside-type-in-the-class）。
- 构造函数、析构函数里 `return 1;` 说的是"构造函数不能返回值"，不再说"'A' returns 'void'"；按名字调用转换运算符、用 `using` 引入转换运算符，各说各的写法。

## 有意和 C++ 不同的

- **声明了五个特殊成员中的一个，其余的就不生成**（§5.4）。
- **拷贝接受 `const T&`**，不接受 `T&`（§5.4）。
- **本类的对象总是用拷贝、移动构造函数和赋值**，模板不会抢走（§5.4、§8.6）。
- **`using B::operator=;` 不带进 `B` 的拷贝和移动赋值**（§5.7）；把派生类的对象赋给基类的引用（切片）要写明（§5.7）。
- **析构函数不能 `= delete`，不能是纯虚的，不能写 `a.~A()`**（§5.3、§5.7）。
- **转换运算符不按名字调用**，写 `int32_t(a)`（§5.2）。
- **操作数不为内建运算符转换**（§5.6），条件只认 `operator bool`（§5.2）。
- 初始化写 `A b{4}`，不写 `A b(4)`（§3.2）；覆盖要写 `override`（§5.7）。

## clang 和标准不同的

- 同一个转换运算符模板声明两次，clang 不报；[class.mem.general]/3 不允许，g++ 报（convfct-template-twice）。

## 逐条

### [special]

| 条款 | 内容 | 类别 | 例子和说明 |
|---|---|---|---|
| /1 | 编译器生成、用到才定义 | 同 | special1-used-only-when-needed、special1-six-of-them |
| /5、[dcl.fct.def.default] | 可平凡 | 同 | special5-defaulted-late-is-not-trivial；类外 `= default`：异（§5.4） |
| /6 | 只要声明了析构函数或某个拷贝、移动操作 | 异 | 见下面 [class.copy.ctor]/6、[class.copy.assign]/2、4（§5.4） |

### [class.ctor]

| 条款 | 内容 | 类别 | 例子和说明 |
|---|---|---|---|
| general/1 | 声明的样子，没有返回类型 | 同 | ctor1-return-type、ctor1-outside、ctor1-parameters、ctor1-static-virtual-const、ctor-other-class-name |
| general/1、2 | 构造函数没有名字：不能调用、不能取地址 | 同 | ctor1-called-as-a-member、ctor1-address、ctor1-functional-notation-is-a-new-object |
| general/5 | 构造期间对象不是 `const` 的 | 同 | ctor4-const-object-while-made |
| general/7 | `return;` 可以，`return 值;` 不行 | 同 | ctor1-return、ctor1-return-a-value |
| [over] | 重载 | 同 | ctor-overloads、ctor-two-the-same |
| [class.cdtor]/4 | 构造、析构期间的虚调用 | 同 | ctor-virtual-call-inside、dtor-calls-virtual-through-base |
| default/1 | 参数都有默认值也算默认构造函数；有别的构造函数就不生成 | 同 | default1-all-parameters-have-defaults、default1-ambiguous、default1-not-made-beside-another、default1-made-beside-a-template |
| default/2 | 什么时候算被删除 | 同 | default2-deleted-for-a-reference、default2-deleted-for-const、default2-const-with-a-default、default2-member-without、default2-member-private |
| default/4 | 基类、成员按顺序构造 | 同 | default4-order |
| default/5 | `constexpr` | 同 | default5-constexpr |

### [class.copy.ctor]

| 条款 | 内容 | 类别 | 例子和说明 |
|---|---|---|---|
| /1、2 | 多出来的参数有默认值也算 | 同 | copyctor1-extra-parameters、copyctor2-extra-parameters-move |
| /1 | `T(T&)` | 异 | copyctor1-from-non-const（§5.4） |
| /3 | 拷贝和移动都有时选哪个 | 同 | copyctor3-both |
| /5 | 不能按值接受自己；模板不是拷贝构造函数 | 同 | copyctor5-by-value、copyctor5-template-by-value |
| /5 | 转发引用的模板抢走非 `const` 的对象 | 异 | copyctor5-forwarding-template-is-better（§8.6） |
| /6 | 声明了移动，拷贝就没有 | 同 | copyctor6-not-beside-a-move、copyctor6-not-beside-a-move-assignment |
| /6 | 只声明了析构或拷贝赋值，拷贝还在（弃用） | 异 | copyctor6-beside-a-destructor、copyctor6-beside-a-copy-assignment（§5.4） |
| /8 | 没有移动时移动退回到拷贝 | 同 | copyctor8-moves-fall-back-to-copies |
| /10 | 什么时候算被删除 | 同 | copyctor10-deleted-by-a-member、copyctor10-deleted-by-a-base、copyctor10-rvalue-reference-member、copyctor10-defaulted-move-that-cannot |
| /14 | 逐个基类、成员、数组元素拷贝 | 同 | copyctor14-memberwise、copyctor14-members-of-const、copyctor14-reference-member、copyctor-of-a-class-in-itself-by-pointer |
| /15 | union 按字节拷贝 | 同 | copyctor15-union |
| [dcl.init.general]/16.6 | 临时值直接造在目的地 | 同 | elide-constructed-from-a-call、elide-braces、elide-braces-move-only、ctor-from-braces-same-class、ctor-list-of-the-same-class |

### [class.copy.assign]

| 条款 | 内容 | 类别 | 例子和说明 |
|---|---|---|---|
| /1 | 接受 `const T&` 或 `T`，返回类型不限 | 同 | assign1-forms、assign1-other-return-type、assign1-other-types、assign1-static-or-not-a-member |
| /1 | 接受 `T&` | 异 | assign1-non-const-parameter（§5.4） |
| /1 | 模板不是拷贝赋值 | 同 | assign1-template-is-not-one、assign1-template-only |
| /1、[over.match] | 模板抢走非 `const` 的对象 | 异 | assign1-template-and-copy（§5.4） |
| /2 | 生成的版本；返回左值；不能赋给 `const` 对象 | 同（临时对象异，§5.6） | assign2-chain、assign2-const-object、assign2-to-a-temporary、assign-ref-qualified |
| /2 | 声明了移动就没有 | 同 | assign2-not-beside-a-move |
| /2、4 | 声明了拷贝或析构，赋值还在（弃用） | 异 | assign4-not-beside-a-copy、assign1-template-does-not-copy（§5.4） |
| /7 | 什么时候算被删除 | 同 | assign7-deleted-by-members、assign8-called-by-name-wrong |
| /8 | 总是隐藏基类的 | 同 | assign8-hides-the-one-of-the-base、assign8-brought-in-by-using、assign8-using-of-a-template |
| /8 | `using` 带进基类的拷贝赋值 | 异 | assign8-using-does-not-bring-the-copy（§5.7） |
| /12 | 逐个赋值，给自己赋值 | 同 | assign12-memberwise、assign12-to-itself、assign12-move-members、assign-virtual-base、assign-of-a-base-of-a-virtual-base |
| /12 | 按名字调用 | 同 | assign8-called-by-name、assign8-called-by-name-more、assign8-called-by-name-defaulted |
| /13 | union 按字节赋值 | 同 | assign13-union |
| | 切片 | 异 | assign-through-a-base-reference（§5.7） |

### [class.dtor]

| 条款 | 内容 | 类别 | 例子和说明 |
|---|---|---|---|
| /1 | 声明的样子，只有一个，不是模板 | 同 | dtor1-forms、dtor1-two、dtor1-template、dtor1-outside |
| /2 | `const` 对象也析构 | 同 | dtor2-of-a-const-object |
| /4 | `= delete` | 异 | dtor-delete（§5.3） |
| /7 | 成员的析构函数用不了 | 同 | dtor7-deleted-by-a-member（用到才报） |
| /9 | `constexpr` | 同 | dtor-constexpr |
| /13 | `return` 以后成员照样析构 | 同 | dtor-return、dtor-return-a-value |
| /14 | 析构的顺序 | 同 | dtor-order、dtor-order-virtual-bases、dtor-array-and-vector |
| /15 | 虚析构函数 | 同 | dtor-virtual、dtor-override、dtor-override-nothing |
| /15 | 纯虚析构函数 | 异 | dtor-pure（§5.7） |
| /18 | 显式调用 | 异 | dtor-explicit-call（§5.3） |

### [class.conv]

| 条款 | 内容 | 类别 | 例子和说明 |
|---|---|---|---|
| general/1、2 | 在哪些地方转换 | 同 | conv2-where |
| general/4 | 最多一次用户定义的转换 | 同 | conv4-one-user-conversion、conv4-one-user-conversion-by-hand、conv4-one-constructor |
| general/5、[over.match.best] | 歧义，哪个更合适 | 同 | conv5-ambiguous、conv5-better-argument、conv5-two-operators |
| ctor/1 | 转换构造函数，`explicit` | 同（写法相反） | convctor1-explicit、convctor1-explicit-default、convctor1-explicit-several、convctor3-standard-conversions-first；`implicit` 见 §5.2 |
| ctor/1 | 圆括号初始化 | 异 | convctor1-explicit-right（§3.2） |
| ctor/4 | `explicit` 的拷贝构造函数 | 异 | convctor1-explicit-copy（§5.2） |
| fct/1 | 声明的样子 | 同 | convfct1-forms、convfct1-to-array-or-function、convfct1-to-function-pointer、convfct-ref-qualified、convfct-const |
| fct/1 | 按名字调用 | 异 | convfct-called-by-name（§5.2） |
| fct/2 | `explicit` 的转换运算符 | 同 | convfct2-explicit、convfct2-explicit-wrong |
| fct/4 | 转换到自己的类或基类，永远用不到 | 同 | convfct4-to-its-own-class、convfct-template-to-its-own-base |
| fct/5 | 名字是类型，按类型隐藏 | 同 | convfct-name-is-the-type、convfct-twice、convfct-hidden |
| fct/5 | 继承 | 同 | convfct-inherited、convfct-inherited-ambiguous、convfct-inherited-twice、convfct-inherited-from-two、convfct-inherited-virtual-base、convfct-inherited-private、convfct-inherited-switch |
| fct/5 | 条件里用基类的 | 异 | convfct-inherited-uses（只认 `operator bool`，§5.2） |
| fct/6 | 虚函数 | 同 | convfct-virtual、convfct-virtual-other-order、convfct-virtual-all、convfct-inherited-virtual、arrow-virtual；不写 `override`：异，convfct-virtual-without-override（§5.7） |
| [class.mfct]/1 | 类外定义 | 同 | convfct-outside、convfct-outside-not-declared、convfct-outside-twice、convfct-outside-type-in-the-class、convfct-outside-never-defined、convfct-outside-implicit-again、convfct-outside-const-and-not、convfct-constexpr-outside |
| [temp.deduct.conv] | 模板 | 同 | convfct-template、convfct-template-kinds、convfct-template-deduces-part、convfct-template-deduces-part-wrong、convfct-template-reference、convfct-template-explicit、convfct-template-and-plain、convfct-template-inherited、convfct-template-constrained、convfct-template-twice、convfct-template-virtual、convfct-template-in-a-class-template、convfct-template-more-special、convfct-template-pack、convfct-template-condition、convfct-template-other-errors、convfct-template-into-a-class |
| [over.built] | 操作数为内建运算符转换 | 异 | convfct-overloaded-operators（§5.6） |
| [stmt.switch]/2 | `switch` | 同 | convfct-switch-and-index |

## 后来补上的

- 继承构造函数 `using B::B;`，见 `docs/audit/class.init.md`。
