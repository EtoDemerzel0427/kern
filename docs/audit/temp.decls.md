# [temp] 审计（二）：模板声明

对照 N4950 的 13.7：[temp.class]（类模板和它的成员）、[temp.mem]（成员模板）、[temp.variadic]（变参模板）、[temp.friend]（友元）、[temp.spec.partial]（偏特化）、[temp.fct]（函数模板的重载和哪个更特殊）、[temp.alias] 的其余部分，2026-12-26。做法见 `docs/audit-plan.md`。前一块是 `temp.param.md`。

对照程序在 `test/audit/temp-decls.kn`（Kern）和 `test/audit/Inputs/temp-decls.cpp`（C++）。手动对照：

```bash
python3 utils/audit.py --kernc "build/bin/kernc --no-cache" --cxx "clang++ -std=c++23" test/audit/temp-decls.kn
```

结果：246 个例子，Kern 和 clang 23 一致，或者不一致的地方标明了原因。

类别：**同** = 和 C++ 一样；**异** = 有意不同，spec 里写明了；**无** = 还没实现；**不适用** = Kern 没有这个语言特性。

## 审计中改的

- **类里的类模板、别名模板、变量模板**（§8.6，ma-\*、mv-\*、mc-\*），连同写在类里的偏特化和全特化。以前只有成员函数能是模板。三种都走命名空间作用域那一套代码，类里的只是多记一个"在哪个类里"。跨模块和增量编译见 `test/modules/nested-templates.kn`。
- **函数模板的一个实例作友元**（§5.1，fr-one-instance\*、fr-instance-\*），包括 `friend bool operator==<T>(...)` 和成员函数模板的实例。`template<typename T> friend struct S::Box;` 也可以了。
- **偏特化可以少写有默认值的实参**（part-uses-default\*）。以前报"实参太少"。
- **`K<const T>` 不再匹配引用**（part-pattern-kinds）：以前 `K<char&>` 在 `K<T&>` 和 `K<const T>` 之间报有歧义。
- **推导按模板认，不按名字认**（mc-two-boxes）：参数写 `U::Box<T>` 时，`S::Box<char>` 的对象不再被当成它的实例。两个模块里同名的类模板也有这个问题。
- **哪个函数模板更特殊**，补了两条：推不出来的位置不影响比较（fn-order-nondeduced\*）；成员运算符和非成员运算符比较时，对象算第一个参数（fn-order-member\*）。以前这两种都报有歧义。
- 报错：函数模板写成偏特化（part-function）、偏特化的参数带默认值（part-default-arg）。

## 有意和 C++ 不同的

- 类模板的成员函数写在类里（§5.1）：class-out-of-class-member。类里的模板、它的特化也是。
- 拷贝一个非 `const` 的左值总是用拷贝构造函数，不会选中更合适的 `template<typename T> S(T&&)`（§8.6）：mem-template-greedy-ctor。
- 只有返回类型不同的两个函数模板是重复定义（§8.6）：fn-order-return-only。C++ 允许声明，但普通的调用选不出来。
- 函数模板不能特化，写重载（§8.2）：fn-explicit-spec。
- 同一个模块里先后没有影响，所以偏特化可以写在用它的代码后面（§2）：part-after-use。C++ 里这样写不合法，但不要求报错。
- `template<typename T, T V> struct K; template<typename T> struct K<T, 1>`：C++ 不允许，因为 `1` 的类型要看 `T`。Kern 在实参定下来以后才比较，没有这个困难：part-value-type-depends。
- 不能一次把某个类模板所有实例的同一个成员函数写成友元：fr-all-members-of-template。
- 类里的 `using Base::Name;` 只带成员函数，基类里的模板写别名模板：mc-using-name、mc-using-name-instead。
- 函数里的别名后面的成员类型要写 `typename`（§4.6）：mc-local-alias-no-typename。

clang 不对的一处：mv-static-in-spec，`template<> static constexpr bool v<char>`，[dcl.stc]/1 不允许写 `static`，clang 不报。

## 逐条

| 条目 | 规则 | 类别 | 例子和说明 |
|---|---|---|---|
| [temp.decls.general]/1～/3 | 特化和模板是不同的声明，默认实参和约束单独实例化 | 同 | class-trailing-requires-\* |
| [temp.class.general]、[temp.mem.func] | 类模板的成员；类外定义 | 同，类外定义除外 | class-\*、class-out-of-class-member |
| [temp.deduct.guide] | 推导指引 | 异 | 见 `over.deduct.md` |
| [temp.mem.class]、[temp.mem.enum] | 成员类、成员枚举，每个实例各有一份 | 同 | class-member-type-per-instance、mc-enum-alias-inside |
| [temp.static] | 静态数据成员 | 同 | class-static-member\*、mc-static-member |
| [temp.mem]/1～/4 | 成员模板：类、别名、变量、函数；局部类不能有；析构函数不能是 | 同 | mem-template-\*、ma-\*、mv-\*、mc-\* |
| /5 | 成员函数模板不能是虚函数，也不覆盖基类的虚函数 | 同 | mem-template-virtual、mem-template-not-override |
| /6～/8 | 转换函数模板 | 同 | mem-template-conversion |
| [temp.variadic]/1～/8 | 包、展开、长度要一致、哪里能展开 | 同 | var-pack-\*、var-expand-\*、var-base-\*、var-lambda-\*、var-using-pack；属性里没有包展开：var-attribute-pack。lambda 的函数体、参数类型里的包由外面的 `...` 展开（/6）：var-lambda-body、var-lambda-param、var-lambda-both、var-lambda-own-name，这一条审计时漏了，2026-12-30 补上 |
| /9～/11 | `sizeof...`、折叠表达式、空包 | 同 | var-sizeof-value、var-fold-\* |
| [temp.friend]/1～/3 | 函数、函数模板、实例、类模板作友元；类里定义 | 同 | fr-\*、fr-instance-\*、mc-friend-\* |
| /4 | 友元模板的特化也是友元 | 同 | fr-specializations-too、fr-template-all-instances |
| /5、/6 | 类模板的成员作友元 | 同，一次点名所有实例除外 | fr-member-of-instance、fr-all-members-of-template |
| /7、/8 | 偏特化不能作友元；声明实例时不能有默认参数 | 同 | fr-partial-spec、fr-instance-body |
| /9 | 约束依赖类的参数的友元 | 同 | fr-constrained-\*、fr-nontemplate-requires |
| [temp.spec.partial.general] | 写法、写在哪里、哪些实参不行 | 同，见上 | part-\* |
| [temp.spec.partial.match]、[temp.spec.partial.order] | 哪个合适，哪个更特殊 | 同 | part-most-special、part-ambiguous、part-order-\*、part-value-expr-order |
| [temp.spec.partial.member] | 偏特化的成员是它自己的 | 同 | part-members-separate |
| [temp.over.link] | 两个声明什么时候是同一个模板 | 同 | mem-template-same-twice、ma-redefinition-through；只有返回类型不同见上 |
| [temp.func.order] | 哪个函数模板更特殊 | 同 | fn-order-\*、mc-overload-shape |
| [temp.alias] | 类里的别名模板 | 同 | ma-\*、al-\* |

## 留下的问题

- **`using Q = S; Q::Box<char> b{...};`** 在函数里要写 `typename Q::Box<char>`：解析器不跟着函数里的别名去找类的成员。普通的成员类型一直是这样，不是这次引入的。
- 派生类里 `using Base::Box;` 不能带进类型和模板。放宽访问权限要写一个别名模板，比 C++ 啰嗦一点。
