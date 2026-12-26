# [temp] 审计（一）：模板参数、实参、约束、什么算同一个

对照 N4950 的 13.1 [temp.pre]、13.2 [temp.param]、13.3 [temp.names]、13.4 [temp.arg]、13.5 [temp.constr]、13.6 [temp.type]，以及 13.7.8 [temp.alias]、13.7.9 [temp.concept] 里和参数有关的部分，2026-12-26。第 13 章分四块审：这一块；13.7 模板声明；13.8～13.9 名字查找、实例化、特化；13.10 推导。做法见 `docs/audit-plan.md`。

对照程序在 `test/audit/temp-param.kn`（Kern）和 `test/audit/Inputs/temp-param.cpp`（C++）。手动对照：

```bash
python3 utils/audit.py --kernc "build/bin/kernc --no-cache" --cxx "clang++ -std=c++23" test/audit/temp-param.kn
```

结果：336 个例子，Kern 和 clang 23 一致，或者不一致的地方标明了原因。

类别：**同** = 和 C++ 一样；**异** = 有意不同，spec 里写明了；**无** = 还没实现；**不适用** = Kern 没有这个语言特性。

## 审计中改的

- **值参数的类型改成一条规则**（§8.1）：凡是能逐个成员比较的常量都可以。以前是一张清单（整数、`bool`、`char`、枚举）。新增浮点数、指针、函数指针、`nullptr_t`、类、`auto`、`auto*`、带约束的 `auto`，以及它们的包。类类型的参数是全程序唯一的一个 `const` 对象：不同模块、`-O2` 下地址也相同（`test/modules/template-value-objects.kn`）。
- **没有名字的模板参数**、**带约束的包** `template<Small... Ts>`、值参数的类型里用前面的值参数（`template<size_t N, Text<N> T>`）。
- **写出来的值实参不合适时，排除这个候选**（val-overload-by-param-type、val-overload-by-value-type）：`f<'c'>()` 有 `int32_t N` 和 `char N` 两个模板时选后者。以前直接报错，不看另一个。
- **`<` 是小于号还是模板实参**：`x < y` 里 `x` 是这个类的数据成员时是小于号，哪怕有全局模板叫 `x`（names-member-hides-template、val-member-below、val-this-less）；`o.x < y` 只和成员模板的名字冲突；`o.f<P{1}>()`、`o.f<[](int32_t x) { ... }>()`、`o.f<static_cast<int32_t>(k)>()` 能读；`T::template f<3>()` 能写。
- **只有声明的函数模板**可以用在不求值的地方，调用时由编译器报错；以前到链接才失败（val-decl-only-used、val-decl-only-unevaluated）。
- 新的报错：别名模板用到自己、参数和模板同名、`requires` 子句里缺括号、模板写了两次、模板模板参数。

## 有意和 C++ 不同的

- **引用不能是值参数，用指针**（§8.1）：param-value-reference、val-class-reference-member。
- **没有模板模板参数**（§8.2）：param-template-template、param-template-template-deduce。
- **模板只写一次**，没有先声明后定义，也没有类的前向声明（§2）：param-default-redeclare、constr-decl-equivalent-redeclare、val-decl-then-def-fn、arg-incomplete。反过来，类可以在定义前面用：val-incomplete。
- **实参的转换和别处一样**（§4.2）：不看值是不是正好放得下，`bool`、`char` 和数之间不转换：arg-value-conversion-bool、arg-value-narrowing-fits、arg-value-char-to-int、arg-value-shared-overload、val-overload-by-param-type。
- `const` 局部变量不是常量，`constexpr` 的才是（§10）：arg-value-const-local。
- 有虚函数的类不能是值参数的类型，因为它的析构函数自动是虚的（§5.7）：val-virtual。
- 函数指针类型先起名字再用（§8.1）：val-deleter。没有指向成员的指针（§4.3）：param-value-member-pointer。
- 写不出来又推不出来的参数，在声明的地方就报错（§8.5）：param-pack-not-last-fn。
- `.` 后面不需要写 `template`（§8.6）：names-member-template-no-keyword。相应的代价：别的类有同名的成员模板时，`v.run < 3 && 4 > (2)` 会被读成模板实参，报错提示加括号：val-member-less-block。
- 给 concept 的实参本身不成立时，concept 不成立（§8.7）：constr-normal-invalid-map。标准说这种程序不合法但不要求报错，clang 当它成立。

## 逐条

| 条目 | 规则 | 类别 | 例子和说明 |
|---|---|---|---|
| [temp.pre]/1～/4 | 哪些声明可以是模板 | 同 | pre-kinds、pre-not-in-function、pre-one-declarator、pre-template-no-decl、pre-template-enum、pre-template-union、pre-virtual、pre-main-template |
| /5 | 同一个名字不能再给别的东西 | 同 | pre-no-duplicate-name、pre-template-and-variable、pre-template-and-function、pre-two-class-templates |
| /9 | `requires` 子句里哪些要加括号 | 同 | pre-requires-* |
| [temp.param]/1～/3 | 参数的写法、没有名字的参数 | 同 | param-type-names、param-unnamed、val-unnamed；用不上的 `typename T::x N` 是值：param-typename-qualified-value |
| /4 | 约束写在参数前面，包也可以 | 同 | param-constrained-*、val-concept-auto-pack |
| /6、/7 | 值参数的类型 | 同，引用、虚函数除外 | param-value-*、val-class-*、val-pointer-*、val-double-keys |
| /8 | 参数是值，不能赋值；类类型的是 `const` 对象 | 同 | param-value-assign、param-value-address、val-class-address、val-address-of-member、val-this-pointer |
| /9～/14 | 默认实参的顺序、范围、什么时候算 | 同 | param-default-* |
| /17 | 包的位置 | 同，见上 | param-pack-* |
| /11 | 模板模板参数 | 异 | param-template-template |
| /17 | 一包值，类型是另一个包 `template<Ts... Vs>` | 无 | param-pack-of-types-value，`auto... Vs` 可以代替 |
| [temp.names]/3、/4 | `<` 和 `>` 怎么读 | 同 | names-*、val-greater-paren、val-args-cast、val-member-lambda-arg |
| /5 | `template` 消歧义符 | 异 | 可写可不写：names-member-template、val-template-static-member |
| /8、/9 | 约束在写出 `A<T>` 时检查；concept 写成表达式 | 同 | names-constraint-*、names-concept-* |
| [temp.arg]/1～/3 | 类型对类型，值对值，访问权限 | 同 | names-value-for-type、names-type-for-value、arg-access、arg-access-private、arg-type-vs-expression |
| [temp.arg.type] | 任何类型都行 | 同 | arg-type-any、arg-local-type、arg-function-type-member |
| [temp.arg.nontype]/2 | 转换后的常量表达式 | 异 | arg-value-*、val-class-implicit-conversion |
| /3 | 指针不能指向字符串字面量、临时对象 | 同 | val-string-literal、val-string-in-class、val-pointer-local；可以指向成员、元素、`static` 局部变量、别的参数对象：val-pointer-*、val-param-object-as-arg |
| /4 | 重载的函数名按参数的类型挑 | 同 | val-fnptr-overloaded |
| [temp.arg.explicit]/3 | 写出来的实参不合适，不是候选 | 同 | val-overload-* |
| [temp.constr.op]、[temp.constr.atomic] | 合取、析取短路；原子约束是 `bool` | 同 | constr-conjunction-short、constr-disjunction-short、constr-atomic-*、constr-negation-* |
| [temp.constr.decl] | 一个声明的几处约束合在一起 | 同 | constr-decl-* |
| [temp.constr.normal]、[temp.constr.order] | 展开 concept，比较谁更强 | 同 | constr-normal-*、constr-order-*、val-auto-constraint-order |
| [temp.type]/1、/2 | 什么时候是同一个 | 同 | type-same-*、val-class-zero、val-class-union、val-double-keys、val-auto-type-tells-apart |
| [temp.alias] | 别名透明，不能用自己 | 同 | alias-*、val-alias-recursive。类里的别名模板在下一块 |
| [temp.concept] | 只能在模块的最外层，不能有约束、不能特化、不能递归 | 同 | concept-*、constr-concept-recursive |

## 留下的问题

- **`template<Text T>`**，`Text` 是类模板，由实参推出它的参数：没有实现（val-deduced-class）。`template<auto T>` 能做同样的事，只是不检查是不是 `Text`。
- `template<decltype(auto) V>` 没有：和 `auto` 的区别只在引用，而 Kern 没有引用的值参数。
- 默认模板实参里 `decltype` 中的 lambda（param-default-lambda），见 `expr.prim.md`。
- 类里的别名模板、变量模板、类模板：已经实现，见 `temp.decls.md`。
