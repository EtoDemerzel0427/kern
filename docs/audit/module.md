# [module] 审计：模块

对照 N4950 第 10 章 [module] 全部条款，2026-12-23。做法见 `docs/audit-plan.md`。

对照程序在 `test/audit/module.kn`（Kern）和 `test/audit/Inputs/module.cpp`（C++）。这一章的例子要几个文件，`utils/audit.py` 为此加了 `//--- 例子/路径` 的写法。手动对照：

```bash
python3 utils/audit.py --kernc "build/bin/kernc --no-cache" --cxx "clang++ -std=c++23" test/audit/module.kn
```

结果：61 个例子，Kern 和 clang 23 一致，或者不一致的地方标明了原因。

类别：**同** = 和 C++ 一样；**异** = 有意不同，spec 里写明了；**无** = 还没实现；**不适用** = Kern 没有这个语言特性。

## 审计中改的

- **类型和导入的模块同名，现在报错。** `a::b::f` 里的 `b` 又是模块 `a` 的类、又是模块 `a.b` 时，以前不报错，悄悄用类的那个（unit1-class-and-module、unit1-name-of-a-module）。没导出的类反过来会挡住同名的子模块，也修了（unit-class-of-a-module-not-visible）。
- **自己的类型能放进别的模块的模板了，运算符不必导出**（ctx1-operators-of-the-argument、ctx3-hidden-operator-in-a-template）。以前根模块的 `operator+` 也要写 `export`，报错里模块名还是空的。
- **函数的声明和定义在两个文件里时，不再看文件名的先后。** 以前文件名排在前面的算"第一次声明"，定义在 `a.kn`、声明在 `b.kn`，声明上的默认实参和属性就报错（if6-attributes-in-another-file）。
- **`export` 只写在定义上、声明上没写，报错**，和 C++ 一样，以前接受（if6-exported-later）。
- **特化上的 `export` 报错**，以前接受但没有作用。标准库里写了五十多处，都去掉了。
- **约束里的概念名拼错、没导出，模板没人用也报错**（constraint-names），以前不报。
- 报错说清楚了的：`export { ... }`、写错位置或写两遍的 `export`、`export module a;`、分区、`import <vector>;`、`import a::b;`、`import` 上的属性。

## 有意和 C++ 不同的

- **目录就是模块，也是命名空间**，没有模块声明、分区、全局模块片段、私有模块片段（§2.1）。
- **`import` 只对写它的文件有效**（§2.6）；C++ 的实现单元自动有接口单元导入的东西。
- **`import` 总在文件开头**；C++ 只要求模块单元这样。
- **没有 `export { ... }`**，每个声明各写各的（§2.2）。
- **没导出的运算符在所有模板里都看得见**（§5.6）；C++ 要看实例化是从哪个模块来的。

## 逐条

| 条款 | 内容 | 类别 | 例子和说明 |
|---|---|---|---|
| [module.unit]/1 | 模块声明 | 异 | unit1-declaration（§2.1） |
| /1 | 名字里的点没有含义 | 同 | unit1-dotted、unit1-parent-is-not-imported |
| /1 | 名字里不能有关键字 | 同 | unit1-keyword |
| /1 | `std` 留给标准库 | 同 | unit1-reserved-std：`import std;` 总是标准库 |
| /2～/5 | 接口单元、实现单元、分区 | 异 | unit1-several-files、unit1-partition（§2.1） |
| /7 | 声明属于哪个模块 | 同 | if8-same-name-in-two-modules、if8-defined-elsewhere；`extern "C"` 见 `docs/audit/dcl.attr.md` |
| [basic.scope.scope] | 命名空间和类型同名 | 同 | unit1-class-and-module、unit1-name-of-a-module、unit-type-and-own-module |
| | 命名空间和函数同名 | 异 | unit1-function-named-as-a-module（§2.1） |
| [module.interface]/1 | 能导出什么 | 同 | if1-kinds、if1-extern-c |
| /1 | `export { ... }` | 异 | if1-block（§2.2） |
| /1 | 只能写在命名空间作用域，写在最前面一次 | 同 | if1-in-class、if1-in-function、if1-twice、if1-order-of-specifiers |
| /1、/3 | 特化不能导出 | 同 | if1-specialization、if1-partial-specialization：gcc 也拒绝，clang 接受 |
| /3 | `static_assert` | 异 | if1-static-assert（§2.2） |
| /3 | 内部链接的不能导出 | 同 | if1-static |
| /5 | 导出没导出的类型的别名 | 同 | if5-alias-of-a-hidden-type |
| /6 | 重复声明时，第一次说了算 | 同 | if6-later-declaration、if6-exported-later、if6-exported-later-in-another-file |
| /7 | 导出了的能用，没导出的不能 | 同 | if1-not-exported、if7-hidden-return-type |
| [module.import]/1 | `import` 写在别的声明之前 | 异 | im1-after-a-declaration；写在函数里报错，同：im1-in-a-function |
| /1 | 属性 | 异 | im2-attribute：不能写 |
| /2 | 导入，重复导入 | 同 | im2-twice、im2-missing、im2-with-colons、im-name-without-module |
| /5 | 头文件单元 | 不适用 | im3-header-unit |
| /7 | `export import` | 同 | im7-reexport、im7-reexport-of-a-reexport、im7-reexport-not-passed-on；缓存见 `test/modules/reexport.kn` |
| /7 | 导入不传递 | 同 | im7-not-transitive |
| /8 | 实现单元自动有接口的导入 | 异 | im8-each-file（§2.6） |
| /9、/10 | 不能导入自己，不能循环 | 同 | im9-itself、im10-cycle |
| [module.global.frag] | 全局模块片段 | 不适用 | frag-global |
| [module.private.frag] | 私有模块片段 | 不适用 | frag-private：改函数体本来就不会让别的模块重编（§2.4） |
| [module.context] | 模板里的名字、实参的运算符 | 同 | ctx1-hidden-helper、ctx1-operators-of-the-argument、ctx3-hidden-operator-in-a-template |
| | 别的模块从外面用 | 异 | ctx3-hidden-operator-asked-from-outside（§5.6） |
| [module.reach] | 没导入、没导出的类，能拿到对象就能用 | 同 | reach-not-imported-class、if7-hidden-return-type |
| | 没导出的运算符不能直接用 | 同 | reach-hidden-operator |
| [basic.start.main] | 别的模块里的 `main` 是普通函数 | 同 | main-in-a-module、main-exported |
