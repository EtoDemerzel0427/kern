# [basic.namespace]、[namespace.udecl] 审计：命名空间和 using 声明

对照 N4950 9.8 [basic.namespace]、9.9 [namespace.udecl] 全部条款，2026-12-23。做法见 `docs/audit-plan.md`。

对照程序在 `test/audit/namespace.kn`（Kern）和 `test/audit/Inputs/namespace.cpp`（C++）。手动对照：

```bash
python3 utils/audit.py --kernc "build/bin/kernc --no-cache" --cxx "clang++ -std=c++23" test/audit/namespace.kn
```

结果：69 个例子，Kern 和 clang 23 一致，或者不一致的地方标明了原因。

类别：**同** = 和 C++ 一样；**异** = 有意不同，spec 里写明了；**无** = 还没实现；**不适用** = Kern 没有这个语言特性。

## 审计中改的

- **`using A::f;` 现在检查访问权限**：`f` 的每个重载在写 using 声明的地方都要能访问。以前不查，派生类能把基类私有的函数变成公有的（member17-private、member17-through-a-using）。
- **同一个名字带进来两次**报错，以前不报（member8-twice）。
- 报错说清楚了的：`using B::T;` 说明成员类型本来就继承过来了；`using A::f, B::g;`。

## M3c 补上的

审计时命名空间别名、`using std::x;`、`using namespace`、`export import` 都还没有，之后做完了（§2.6）。顺带修的：

- **基类是别的模块的类时，它的成员类型能直接写名字**：`struct D : geom::P { Q q; };`，以前说不认识 `Q`（udecl-kinds）。
- **`template <std::convertible_to<int32_t> T>`**，`std::same_as` 也是：以前报"不是 concept"，只能写在 `requires` 里（udecl-std-constraint）。

## 有意和 C++ 不同的

- **没有 `namespace` 声明**，目录就是命名空间（§2.1）。没有名字的命名空间也用不着，不 `export` 的就是模块私有的；`inline namespace` 是给库分版本用的，也没有。
- **命名空间别名只对写它的文件有效**，不能导出（alias-each-file）。C++ 里它是命名空间的成员。
- **`using namespace` 只能写在函数里**（udir-at-namespace-scope）。
- **`using geom::operator+;` 报错**：运算符按操作数找，不用带（udecl-operator）。
- **`std::move` 这类编译器提供的函数不参加重载**：本模块有自己的 `move` 时不能 `using std::move;`（udecl-own-move）。
- **`using ::f;` 写在命名空间作用域报错**，因为没有作用（udecl-own）；C++ 接受。
- **类里的 using 声明只带进成员函数**（§5.7）。C++ 还可以用它改数据成员的访问权限，或者带进成员类型；后者本来就能直接用。

## 还没有的

- **继承构造函数 `using B::B;`**。派生类要把构造函数一个个写出来，这是现在比 C++ 麻烦的地方。

## 逐条

| 条款 | 内容 | 类别 | 例子和说明 |
|---|---|---|---|
| [namespace.def] | 定义命名空间：有名字的、嵌套的、`inline`、没有名字的 | 异 | def-named、def-nested、def-inline、def-unnamed（§2.1、§2.2） |
| [namespace.def]/2 | 只能写在命名空间作用域 | 同 | def-in-function |
| [namespace.def.general]/4～8 | 分几处定义，成员在外面定义 | 不适用 | 一个目录里的所有文件是一个命名空间 |
| [namespace.alias] | 命名空间别名，在文件里和函数里 | 同 | alias、alias-block、alias-of-nothing |
| [namespace.alias]/3 | 同一个作用域里不能改指别的命名空间 | 同 | alias-another-target |
| [namespace.alias]/4 | 不能和别的东西同名 | 同 | alias-named-as-a-type |
| | 不能写在类里 | 同 | alias-in-class |
| | 别名在整个命名空间里有效 | 异 | alias-each-file（§2.6） |
| [namespace.udir]/1 | `using namespace` 写在函数里 | 同 | udir、udir-block、udir-lambda、udir-of-nothing、udir-hidden |
| /1 | 写在命名空间作用域 | 异 | udir-at-namespace-scope（§2.6） |
| /2、/3 | 名字当作在外层命名空间里找到 | 同 | udir3-local-names-first |
| /6 | 函数一起重载；参数相同时调用二义 | 同 | udir2-overloads、udir6-same-function |
| /6 | 两个不同的东西同名，用到才报错 | 同 | udir6-two-things、udir6-not-used |
| [basic.lookup.qual] | `::f` | 同 | global-qualified |
| [namespace.udecl]/1 | 类里：带进来所有重载，包括隔了一层的基类的 | 同 | member1-overloads、member1-cv-ref、member1-virtual、member1-indirect-base |
| /1 | 包展开 | 同 | member1-pack |
| /1 | 一条写几个 | 异 | member1-list（§13） |
| /1、/2 | 继承构造函数 | 无 | member2-inheriting-constructors（§5.7） |
| /3 | 必须是基类的名字，而且要有 | 同 | member3-not-a-base、member3-no-such-member |
| /4 | 不能是析构函数 | 同 | member4-destructor |
| /5 | 不能带模板实参；可以是成员模板 | 同 | member5-template-arguments、member5-template |
| /1 | 在命名空间作用域、在函数里，能带进来什么 | 同 | udecl、udecl-kinds、udecl-lambda、udecl-block-hides、udecl-member-comes-first、udecl-named-as-in-std |
| /1 | 运算符；一条写几个；本模块自己的名字 | 异 | udecl-operator、udecl1-several、udecl-own（§2.6） |
| /3 | 名字要有，要看得见 | 同 | udecl3-hidden |
| /7 | 不能是命名空间 | 同 | udecl7-namespace |
| [module.interface]/5 | `export using` | 同 | udecl-exported、udecl-not-exported |
| [temp.expl.spec] | 靠 using 声明省掉命名空间来特化 | 异 | udecl-specialize：gcc 拒绝，clang 在全局命名空间里接受（§2.6） |
| [class.mfct] | 靠 using 声明在别处定义成员函数 | 同 | udecl-define-member |
| /8 | 类里不能重复；命名空间作用域和函数里可以 | 同 | member8-twice、udecl8-twice |
| /9 | 类的成员只能在类里带进来 | 同 | member9-outside-class |
| /10～/13 | 和同名的声明冲突；函数一起重载 | 同 | udecl10-clash、udecl10-clash-of-two、udecl11-same-parameters、udecl11-two-modules、udecl-overloads |
| /14 | 派生类里参数相同的隐藏基类的 | 同 | member1-overloads、member1-cv-ref |
| /15、/16 | 重载决议时当作派生类的成员 | 同 | member1-indirect-base |
| /17 | 每个重载都要能访问 | 同 | member17-private、member17-through-a-using、member17-friend |
| /19 | 名字的访问权限是 using 声明的 | 同 | member19-access |
| /1 | 数据成员、成员类型 | 异 | member-data、member-type、member-type-is-inherited（§5.7） |
| [enum.udecl] | `using E::A;` | 异 | udecl9-enumerator；见 `docs/audit/enum.md` |
