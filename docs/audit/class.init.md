# [class] 审计（七）：初始化、继承构造函数、构造和析构期间、省略拷贝

对照 N4950 的 11.9 [class.init]，2026-12-24。做法见 `docs/audit-plan.md`。

对照程序在 `test/audit/class-init.kn`（Kern）和 `test/audit/Inputs/class-init.cpp`（C++）。手动对照：

```bash
python3 utils/audit.py --kernc "build/bin/kernc --no-cache" --cxx "clang++ -std=c++23" test/audit/class-init.kn
```

结果：253 个例子，Kern 和 clang 23 一致，或者不一致的地方标明了原因。跨模块的在 `test/modules/inherited-constructors.kn`，调用纯虚函数时终止在 `test/codegen/run-pure-virtual.kn`。

类别：**同** = 和 C++ 一样；**异** = 有意不同，spec 里写明了；**无** = 还没实现；**不适用** = Kern 没有这个语言特性。

## 审计中改的

实现了以前没有的：

- **继承构造函数** `using B::B;`（inh*）。以前派生类要把构造函数一个个写出来。规则和 C++17 起的一样：重载决议看的是基类的构造函数本身，选中以后参数直接交给基类，不多拷贝一次（inh-by-value-not-copied、inh-virtual-by-value）。
- **初始化列表里展开基类的包** `Ts{vs}...`（ip-pack-*、mem18-*）。以前只有成员包可以。
- **`return x;`，`x` 是 `T&&` 参数或变量时算右值**（C++23，P2266）：函数返回 `T&&` 时以前要写 `std::move(x)`（ce3-rvalue-return、ce3-decltype-auto、ce3-auto-refref）；返回 `T&` 时以前收下，得到的引用常常是悬垂的，现在报错（ce3-lvalue-return*）。返回类型不是类、要经过 `&&` 的转换运算符时也按右值选（ce3-converted-by-rvalue-operator）。

以前漏报：

- 基类的初始值里调用这个对象的成员函数，而函数所在的类还没有构造好（mem16-member-function-before-bases、mem16-function-of-unmade-base）。C++ 里是未定义行为，和"读还没有值的成员"一样报错。调用已经构造好的基类的函数、静态成员函数不受影响（mem16-function-of-made-base、mem16-member-function-static）。
- 一个类既是直接基类，又是另一个基类的虚基类，初始化列表里的名字说不清是哪一个（mem3-virtual-and-direct）。

报错信息：两个基类的次序写反时，说"它写在最前面"，现在说要按基类列表里的次序（ip-pack-wrong-order）。

## 有意和 C++ 不同的

- **构造函数必须让每个成员都有值**（§5.2）：mem9-scalar-left-out、inh1-scalar-member。C++ 里漏掉的数是没有初始化的。继承来的构造函数也一样，有成员得不到值时在 `using B::B;` 处报错。
- **初始化列表的次序和初始化的次序一致**（§5.2、§5.7）：mem13-order-written-otherwise、ip-pack-wrong-order。
- **读还没有值的成员是错误**（§5.2）：mem-self-read、inh-early-read-in-default、mem16-*。
- **`return t;` 什么时候不移动是规则，不由编译器决定**（§5.4，2026-12-25 改的，以前总是移动一次）：ce1-nrvo-immovable、ce1-nrvo-constant。所以类型不必能移动，编译期执行时也省掉；C++ 要求能移动，编译期不许省。
- **对象不会隐式变成它的基类部分**（§5.7）：ce3-to-base。
- **不返回局部变量的引用**（§4.4）：ce3-rvalue-return-of-value。
- `X x = {...};` 只调用接受列表的构造函数（§3.2）：expl2-aggregate-of-classes。
- 没有 RTTI（§5.7），所以没有构造期间的 `typeid`、`dynamic_cast<T*>`：cd6-dynamic-cast-to-derived。
- 没有异常，所以没有 [class.base.init]/12～14 里"构造到一半抛出异常"的规则，[class.copy.elision] 里 `throw` 的部分也没有。

## 还没实现的

- **从继承来的构造函数推导类模板的实参**（C++23，P2582）：`struct D : A<T> { using A<T>::A; }; D d{4};`。写 `D<int32_t> d{4};`。clang 23 也没有：inh-ctad。类自己的构造函数能推导，不受影响：inh-ctad-own。

## 逐条

### [class.init.general]、[class.expl.init]

| 条款 | 内容 | 类别 | 例子和说明 |
|---|---|---|---|
| general/1 | 没有初始值时用默认构造函数 | 同 | init1-default-ctor、expl1-operator-no-default |
| general/2～3 | 数组的元素按下标的次序构造 | 同 | init1-array-* |
| expl.init/1 | 圆括号、`=` 的写法；`=` 要能隐式转换 | 同 | expl1-* |
| expl.init/2 | 聚合的成员是类 | 同 | expl2-aggregate-explicit-element；`= {...}` 见"有意不同" |

### [class.base.init]

| 条款 | 内容 | 类别 | 例子和说明 |
|---|---|---|---|
| /1 | 写法 | 同 | mem1-forms、mem-defined-outside、mem-list-in-destructor、mem-list-in-function |
| /2 | 名字先在构造函数的类里找；要是成员、直接基类或虚基类 | 同 | mem2-* |
| /3 | 既是直接基类又是虚基类 | 同 | mem3-virtual-and-direct（审计中改的） |
| /5 | 一个成员或基类只写一次 | 同 | mem5-* |
| /6 | 委托构造只能单独写，不能绕回自己 | 同 | mem6-*、mem-delegate-* |
| /7 | 值按直接初始化的规则；虚基类只由最外层的类构造 | 同 | mem7-* |
| /8～9 | 没写的用默认初始值、默认构造函数；引用、`const` 成员必须有 | 同 | mem8-*、mem9-*；数也必须有，见"有意不同" |
| /10 | 引用成员不能绑到临时值 | 同 | mem8-reference-to-temporary、mem9-reference-default-temporary |
| /10～11 | 列表里写了就不用默认初始值 | 同 | mem10-init-overrides-default |
| /13 | 次序：虚基类、基类、成员、函数体 | 同 | mem11-virtual-base-destroyed、mem13-order、mem-temporaries-end-each；写法上的次序见"有意不同" |
| /15 | 名字在构造函数的作用域里找 | 同 | mem15-names-parameter-and-member、mem-reference-member |
| /16 | 基类都构造好以后可以调用成员函数 | 同 | mem16-*；之前调用是错误 |
| /17 | 包展开 | 同 | mem18-*、ip-*（审计中改的） |

### [class.inhctor.init]，连同 [namespace.udecl] 里继承构造函数的部分

| 条款 | 内容 | 类别 | 例子和说明 |
|---|---|---|---|
| inhctor/1 | 别的基类和成员按默认的方式构造，不能的话是错误 | 同 | inh1-*、inh-default-*、inh-template-member-without-value*、inh-nested-default-init |
| inhctor/1 | 参数交给基类，不拷贝 | 同 | inh-by-value-*、inh-reference-params、inh-param-changed、inh-many-parameters |
| inhctor/1 | 虚基类 | 同 | inh1-virtual-standard、inh-virtual-*、inh-of-virtual-and-direct |
| inhctor/2 | 对象里有几个 `B` 时不能用 | 同 | inh2-* |
| namespace.udecl/3 | 只能是直接基类 | 同 | inh-chain*、inh-not-a-base |
| namespace.udecl/10～11 | 和自己的构造函数一起选；参数相同的隐藏基类的 | 同 | inh-own-hides、inh-two-*、inh-requires*、inh-private-hides-nothing、inh-constructor-template* |
| namespace.udecl/19 | 权限看基类里的构造函数，不看 `using` 写在哪一段 | 同 | inh-private*、inh-protected* |
| [over.match.funcs.general]/8 | 不从 `B` 的对象经过继承的构造函数做 `D` | 同 | inh-copy-*、inh-convert-base-value |
| [over.match.best.general]/2.8 | 参数类型都相同时，派生类的更好 | 同 | inh-nearer-with-default；参数类型不同时仍有歧义，clang 没有查类型：inh-nearer-only-for-the-same-types |
| [class.default.ctor] | 不影响编译器生成默认构造函数 | 同 | inh-default-of-*、inh1-default-of-derived-missing |
| [dcl.init.aggr]/1 | 有 `using B::B;` 的类不是聚合 | 同 | inh-not-aggregate、inh-of-aggregate-default |
| 属性和说明符 | `constexpr`、`consteval`、`= delete`、`requires`、`implicit`、`[[deprecated]]` 跟着基类的 | 同 | inh-constexpr*、inh-consteval*、inh-escalated*、inh-deleted、inh-explicit、inh-attributes |

### [class.cdtor]

| 条款 | 内容 | 类别 | 例子和说明 |
|---|---|---|---|
| /1～3 | 构造之前用成员、基类 | 同 | cd1-*、cd3-convert-to-base-before；取地址可以，读是错误，见 §5.2 |
| /2 | 构造期间不经过 `this` 得到的值不确定 | 同 | cd2-value-not-from-this；Kern 里就是当时的值 |
| /4 | 构造、析构期间调用虚函数 | 同 | cd4-*、cd-virtual-in-constexpr、inh-virtual-function-during；调用纯虚函数时终止 |
| /5～6 | 构造期间的 `typeid`、`dynamic_cast` | 异 | cd6-*；转到 `void*` 和 C++ 一样 |

### [class.copy.elision]

| 条款 | 内容 | 类别 | 例子和说明 |
|---|---|---|---|
| [dcl.init.general]/16.6.1 | 用同类型的临时值初始化，对象直接造在目的地 | 同 | ce1-return-value、ce1-immovable、ce1-throw-away、ce1-conditional、ce1-member-of-aggregate |
| /1.1 | 返回局部变量时可以省掉移动 | 同 / 异 | 运行时和 clang 省得一样：ce1-nrvo*、ce3-lambda、ce3-loop-local；Kern 是保证的：ce1-nrvo-immovable、ce1-nrvo-constant |
| /1 | 参数、静态变量、成员不能省 | 同 | ce1-parameter、ce1-global-not-moved、ce3-member-not-moved |
| /2 | 常量求值时不省 | 同 | ce2-constexpr |
| [expr.prim.id.unqual]/4 | `return` 局部变量、参数、右值引用时算右值 | 同 | ce3-*（右值引用是审计中改的） |

## 说明

- 继承构造函数的实现：派生类用到哪个，编译器才给它写一个转交的函数，没有用到的不占代码。它只是转交参数，`-O2` 下会被内联掉。
- `using B::B;` 之后，`B` 新加的构造函数派生类自动就有。基类是有很多构造函数的标准容器时，这可能不是本意；这一点和 C++ 一样。
