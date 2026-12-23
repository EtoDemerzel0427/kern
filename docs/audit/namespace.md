# [basic.namespace]、[namespace.udecl] 审计：命名空间和 using 声明

对照 N4950 9.8 [basic.namespace]、9.9 [namespace.udecl] 全部条款，2026-12-23。做法见 `docs/audit-plan.md`。

对照程序在 `test/audit/namespace.kn`（Kern）和 `test/audit/Inputs/namespace.cpp`（C++）。手动对照：

```bash
python3 utils/audit.py --kernc "build/bin/kernc --no-cache" --cxx "clang++ -std=c++23" test/audit/namespace.kn
```

结果：30 个例子，Kern 和 clang 23 一致，或者不一致的地方标明了原因。

类别：**同** = 和 C++ 一样；**异** = 有意不同，spec 里写明了；**无** = 还没实现；**不适用** = Kern 没有这个语言特性。

## 审计中改的

- **`using A::f;` 现在检查访问权限**：`f` 的每个重载在写 using 声明的地方都要能访问。以前不查，派生类能把基类私有的函数变成公有的（member17-private、member17-through-a-using）。
- **同一个名字带进来两次**报错，以前不报（member8-twice）。
- 报错说清楚了的：命名空间别名、`using std::x;`、`using namespace` 都说明还没实现、现在该怎么写；`using B::T;` 说明成员类型本来就继承过来了；`using A::f, B::g;`。

## 有意和 C++ 不同的

- **没有 `namespace` 声明**，目录就是命名空间（§2.1）。没有名字的命名空间也用不着，不 `export` 的就是模块私有的；`inline namespace` 是给库分版本用的，也没有。
- **类里的 using 声明只带进成员函数**（§5.7）。C++ 还可以用它改数据成员的访问权限，或者带进成员类型；后者本来就能直接用。

## 还没有的

- **命名空间别名、`using std::println;`、`using namespace std;`**：里程碑 M3c。在那之前别的模块的名字都要写全。
- **继承构造函数 `using B::B;`**。派生类要把构造函数一个个写出来，这是现在比 C++ 麻烦的地方。

## 逐条

| 条款 | 内容 | 类别 | 例子和说明 |
|---|---|---|---|
| [namespace.def] | 定义命名空间：有名字的、嵌套的、`inline`、没有名字的 | 异 | def-named、def-nested、def-inline、def-unnamed（§2.1、§2.2） |
| [namespace.def]/2 | 只能写在命名空间作用域 | 同 | def-in-function |
| [namespace.def.general]/4～8 | 分几处定义，成员在外面定义 | 不适用 | 一个目录里的所有文件是一个命名空间 |
| [namespace.alias] | 命名空间别名 | 无 | alias（§2.6） |
| [namespace.udir] | `using namespace` | 无 | udir（§2.6） |
| [basic.lookup.qual] | `::f` | 同 | global-qualified |
| [namespace.udecl]/1 | 类里：带进来所有重载，包括隔了一层的基类的 | 同 | member1-overloads、member1-cv-ref、member1-virtual、member1-indirect-base |
| /1 | 包展开 | 同 | member1-pack |
| /1 | 一条写几个 | 异 | member1-list（§13） |
| /1、/2 | 继承构造函数 | 无 | member2-inheriting-constructors（§5.7） |
| /3 | 必须是基类的名字，而且要有 | 同 | member3-not-a-base、member3-no-such-member |
| /4 | 不能是析构函数 | 同 | member4-destructor |
| /5 | 不能带模板实参；可以是成员模板 | 同 | member5-template-arguments、member5-template |
| /6、/7 | 在命名空间作用域、在函数里 | 无 | udecl-namespace（§2.6） |
| /8 | 不能重复 | 同 | member8-twice |
| /9 | 类的成员只能在类里带进来 | 同 | member9-outside-class |
| /10～/13 | 和同名的声明冲突 | 无 | 只对 `using std::x;` 有意义 |
| /14 | 派生类里参数相同的隐藏基类的 | 同 | member1-overloads、member1-cv-ref |
| /15、/16 | 重载决议时当作派生类的成员 | 同 | member1-indirect-base |
| /17 | 每个重载都要能访问 | 同 | member17-private、member17-through-a-using、member17-friend |
| /19 | 名字的访问权限是 using 声明的 | 同 | member19-access |
| /1 | 数据成员、成员类型 | 异 | member-data、member-type、member-type-is-inherited（§5.7） |
| [enum.udecl] | `using E::A;` | 异 | 见 `docs/audit/enum.md` |
