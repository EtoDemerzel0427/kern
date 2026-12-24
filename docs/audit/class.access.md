# [class] 审计（六）：访问控制、友元

对照 N4950 的 11.8 [class.access]，2026-12-24。做法见 `docs/audit-plan.md`。

对照程序在 `test/audit/class-access.kn`（Kern）和 `test/audit/Inputs/class-access.cpp`（C++）。手动对照：

```bash
python3 utils/audit.py --kernc "build/bin/kernc --no-cache" --cxx "clang++ -std=c++23" test/audit/class-access.kn
```

结果：246 个例子，Kern 和 clang 23 一致，或者不一致的地方标明了原因。跨模块的在 `test/modules/friend-members.kn`。

类别：**同** = 和 C++ 一样；**异** = 有意不同，spec 里写明了；**无** = 还没实现；**不适用** = Kern 没有这个语言特性。

## 审计中改的

实现了一项以前没有的：

- **别的类的成员函数作友元** `friend R C::f(...);`，包括构造函数、析构函数、转换函数、运算符、嵌套类和别的模块的类、类模板的实例、成员函数模板（fr5-member-*、fm-*）。

结果错误或漏报：

- **偏特化的实参里有私有类型时，选错了模板**：`template <typename T> struct Tr<Pair<T, A::P>>`，`P` 是 `A` 的私有类型，这个偏特化被悄悄跳过，用了主模板（arg-partial-specialization）。全特化则是误报私有（gen-specialization-argument）。
- **派生类里写基类的一个私有类型的名字，被悄悄跳过**，用了外面的同名类型。C++ 是先找到再查权限，现在报错（spec5-private-type-hides、type-private-of-base）。
- 在派生类里给一个基类对象赋值，用的是 protected 的 `operator=`，以前收下（prot1-assign-other-base）。
- `friend virtual`、`friend class 别名;`、`friend class T;`（`T` 是模板参数）、把 union 写成 `friend class U;`、`template <...> friend class X;` 的模板参数或约束和 `X` 不一样，以前都收下（fr-virtual、fr3-class-key-alias、fc-key-of-a-template-parameter、fc-union-as-class、fr-template-class-wrong-head、fc-template-parameter-count、fc-template-constraint-missing）。

以前误报：

- 派生类的友元用 protected 成员，也包括友元函数里的 lambda、友元函数模板（prot1-friend-of-derived、prot1-friend-of-derived-further、prot1-friend-template-of-derived、prot1-friend-lambda、prot1-crtp-friend）。
- 通过另一个类的对象用 protected 的静态成员（prot1-static-any）。
- 派生类里 `private: using B::h;` 之后，`d.B::h()` 报私有（base-using-private）；经过虚基类的另一条路也是（paths1-virtual-base）。
- 友元函数的参数类型、返回类型、默认参数里用授权类的私有成员（gen6-friend-return-type、gen8-default-argument-friend、arg-*）。
- 类模板是友元时，它的全特化不算友元（fc-template-partial-specialization-too、ft-class-specialization-nested）。
- 类模板里的 `friend T;`，`T` 是 `int32_t` 时报错，现在不起作用（fr3-template-parameter-int）。
- 一个类里两个友元函数参数相同、`requires` 子句不同，报重复（fr-requires）。
- 友元函数模板的声明里用了类的成员类型时，找不到命名空间里的同一个模板（arg-friend-template-signature、friend-template-aliases、friend-template-global-alias）。
- `&D::s` 不能指 `using` 从基类引进来的静态成员函数（using-static-value、using-static-private）。

按实参找友元函数的范围：以前漏了实参的基类、枚举所在的类、函数类型里的类，又多找了更外层的类。现在和 [basic.lookup.argdep]/3 一样（fr-derived-*、fr-enum-argument、fr-function-pointer-argument、fr-nested-twice-argument）。

## 有意和 C++ 不同的

- **只有 public 继承**（§5.7），所以没有 private 继承带来的规则：spec5-hidden-name。
- **嵌套类在它的类里面定义，类型不写前置声明**（§5.1）：prot1-nested-is-derived、nest1-forward-outside、spec4-redeclare-nested。
- **友元类必须是已有的类**（§5.1）：fr3-unknown-class、fr11-local-class。C++ 的 `friend class Nobody;` 会顺便声明一个类，名字写错了也没有报错。
- **`friend E;`，`E` 是枚举之类不是类的类型，报错**（§5.1）：fc-enum。C++ 忽略它。
- **没有函数模板的全特化**（§8.3）：ft-explicit-specialization。
- `friend Ts...;` 是 C++26 的，没有：fr3-variadic。
- 没有指向成员的指针、`noexcept`（§3.1、§6）：prot1-pointer-to-member、fr5-member-noexcept。

## 还没实现的

- **函数模板的一个实例作友元** `friend void f<int32_t>(int32_t);`：fr-template-one-instance。属于 [temp.friend]，审第 13 章时做。
- **`= default` 的友元比较运算符**：属于 11.10，这里没有放例子。

## 逐条

### [class.access.general]、[class.access.spec]

| 条款 | 内容 | 类别 | 例子和说明 |
|---|---|---|---|
| general/1 | private、protected、public | 同 | gen1-three-kinds |
| general/2 | 成员函数能用类能用的一切；局部类、嵌套类也是 | 同 | gen2-member-uses-private、gen3-local-class、gen-lambda-member、gen-static-members |
| general/3 | `class` 默认 private，`struct`、`union` 默认 public | 同 | gen1-private-by-default、spec1-struct、spec1-union |
| general/4 | 查的是名字；先重载决议，再查权限；别名查的是别名 | 同 | gen4-*、gen-sfinae-overload、gen-address-of-member、gen-pointer-arrow、gen-unevaluated、gen-template-argument |
| general/5～6 | 隐式调用的构造、转换、运算符、析构也查 | 同 | gen5-*、gen-aggregate、gen-designated；析构函数见 `docs/audit/class.special.md` |
| general/6～8 | 声明里的名字，等知道声明的是谁再查 | 同 | gen6-*、gen7-*、arg-* |
| general/9 | 默认参数在写它的地方查 | 同 | gen8-*、fm-default-argument-*、gen9-template-default-argument |
| general/10 | 结构化绑定、默认成员初始化、`requires` | 同 | gen-structured-binding、gen-default-member-init、gen-requires、gen-template-body |
| [temp.spec.general]/6 | 特化的实参不查 | 同 | gen-specialization-argument、arg-partial-specialization；特化的内容照查：arg-specialization-body |
| spec/1～3 | 访问说明符的写法，次数、先后不限 | 同 | spec1-*、spec-colon-missing |
| spec/4 | 重复声明的权限要一样 | 不适用 | 成员类型只声明一次：spec4-redeclare-nested |
| spec/5 | 派生类里基类的名字先找到，再查权限 | 同 | spec5-*、type-protected-of-base、type-private-of-base、type-private-of-base-outer |

### [class.access.base]、[class.protected]、[class.access.virt]、[class.paths]

| 条款 | 内容 | 类别 | 例子和说明 |
|---|---|---|---|
| base/1～3 | private、protected 继承 | 异 | spec5-hidden-name |
| base/4～5 | 权限看从哪个类说起 | 同 | base-*、using-private-in-further-class、using-static-private |
| base/5 | 派生类的友元能用 protected 成员，要从派生类说起 | 同 | prot1-friend-of-derived*、prot-static-value；`d.B::v` 是从 `B` 说起的，不行，clang 收下：prot-qualified-object |
| protected/1 | 非静态的 protected 成员，对象要是自己的类 | 同 | prot1-*、prot-qualified-in-member、prot-operator*、prot-conversion、prot-unevaluated |
| virt/1 | 虚函数的权限看名字，不看最后调到谁 | 同 | virt1-* |
| paths/1 | 几条路里有一条能用就行 | 同 | paths1-virtual-base |

### [class.friend]、[class.access.nest]

| 条款 | 内容 | 类别 | 例子和说明 |
|---|---|---|---|
| friend/1～2 | 友元不是成员；友元类能用什么 | 同 | fr1-example、fr2-*、fr-main、fr-declared-twice、fr-const-member-write |
| friend/3 | `friend class X;`、`friend T;` | 同 | fr3-*、fc-*；不是类的类型见"有意不同" |
| friend/4 | 只有写出来的那个重载 | 同 | fr4-overloads |
| friend/5 | 别的类的成员函数 | 同 | fr5-*、fm-*（审计中改的） |
| friend/6～7 | 在类里定义友元函数 | 同 | fr6-*、fr7-*、fr-constexpr、fr-variables、fr-in-union、fr-attribute；局部类里不行，见 `docs/audit/class.local.md` |
| friend/8 | 不能写存储说明符、`virtual` | 同 | fr8-storage-class、fr5-member-static-written、fr-virtual、fm-virtual |
| friend/9 | 写在哪个访问说明符下面都一样；声明里的名字先在那个成员的类里找 | 同 | fr9-access-specifier-no-effect、fm-names-of-the-class、fm-template-names-*；用授权类的私有类型，clang 报错：fm-names-of-the-grantor |
| friend/10 | 不继承，不传递 | 同 | fr10-* |
| friend/11 | 局部类的友元 | 异 | fr11-local-class |
| nest/1 | 嵌套类能用外层类的私有成员，反过来不行 | 同 | nest1-nested-accesses-outer、nest1-deep、nest1-nested-base-of-outer；更多在 `docs/audit/class.static.md` |
| [basic.lookup.argdep]/3 | 按实参找友元函数 | 同 | fr-*-argument*、fr-hidden-*、fr-member-hides、fr-swap |
| [temp.friend] | 模板作友元 | 同 | fr-template-class-*、fc-template-*、ft-*、friend-template-*、fm-template-*；一个实例见"还没实现的" |

## 说明

- `friend int32_t T::g(int32_t);`（`T` 是模板参数）：`T` 没有这个成员时，Kern 在实例化时报错，clang 不查（fm-template-parameter-class-missing）。
- 友元函数在同一个模块里找不到声明时，以前就报错（C++ 到链接才报），友元成员函数也一样。
