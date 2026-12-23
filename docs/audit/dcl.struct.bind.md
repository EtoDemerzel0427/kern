# [dcl.struct.bind] 审计：结构化绑定

对照 N4950 9.6 [dcl.struct.bind] 全部条款，2026-12-22。做法见 `docs/audit-plan.md`。

对照程序在 `test/audit/dcl-struct-bind.kn`（Kern）和 `test/audit/Inputs/dcl-struct-bind.cpp`（C++）。手动对照：

```bash
python3 utils/audit.py --kernc "build/bin/kernc --no-cache" --cxx "clang++ -std=c++23" test/audit/dcl-struct-bind.kn
```

结果：50 个例子，Kern 和 clang 23 一致，或者不一致的地方标明了原因。

类别：**同** = 和 C++ 一样；**异** = 有意不同，spec 里写明了；**无** = 还没实现；**不适用** = Kern 没有这个语言特性。

## 审计中改的

- **新增结构化绑定**（spec §3.5），以前只报"还没有实现"。能用在局部变量、`if`/`switch`/`for` 的初始化部分和 range-for 里，模板、lambda、`constexpr` 函数、`static` 变量里也可以。
- 条件里声明变量的提示（`if (T x = f())`），初始值里有花括号时以前认不出来，报的是看不懂的语法错误。现在能认出来。

## 有意和 C++ 不同的

- **只拆成员，不调用 `get<I>`。** C++ 的规则有两套：特化了 `std::tuple_size` 的类走 `get<I>`，别的类拆成员。去掉前一套以后，`auto [a, b] = e;` 只有一个意思。标准库的 `pair`、`tuple`、`array` 不受影响，它们按成员（元素）拆，得到的类型和 C++ 一样。特化了 `std::tuple_size` 的类拿来拆会报错。理由和代价见 spec §3.5。
- **命名空间作用域不能用**：那里只能放常量和 `constinit` 变量（§3.3）。
- **`auto [a, b]{p}`、`auto [a, b](p)` 报错**，和别的 `auto` 变量一样（§3.2）。

## 逐条

| 条款 | 内容 | 类别 | 例子和说明 |
|---|---|---|---|
| [dcl.struct.bind]/1 | 引入一个变量 `e`，`auto`、`auto&`、`auto&&` 加 cv | 同 | general1-copy-and-reference、general1-type、general1-constrained |
| /1 | `e` 的初始化和生存期 | 同 | general1-one-initialization、general1-temporary、general1-no-initializer |
| /1 | 初始化的写法 | 异 | `=` 相同：general1-list、general1-initializers；general1-braces-copy、general1-parentheses（§3.2） |
| /1 | 能出现的语句 | 同 | general1-statements、general1-loop-copies、general1-shadowing、general1-redeclared |
| /1 | `static` | 同 | general1-static |
| /1 | `constexpr`、`constinit` 不允许 | 同 | general1-constexpr |
| /1 | `volatile`、`thread_local` | 不适用 | Kern 没有 |
| /1 | 命名空间作用域 | 异 | general1-namespace-scope（§3.5） |
| /1 | 不能是类成员、参数，一条声明只有一个 | 同 | general1-class-member、general1-parameter、general1-one-declarator |
| /1 | 名字列表的语法 | 同 | general1-grammar、general1-pack；名字上的属性、写在条件里是 C++26 的，clang 提前接受：general1-attribute、general1-condition |
| /2 | 初始值不能用这些名字 | 同 | general2-own-initializer |
| /3 | 拆数组 | 同 | Kern 的数组是 `std::array`，每个名字是一个元素：array3-elements、array3-count |
| /4 | `std::pair`、`std::tuple` | 同 | tuple4-pair-and-tuple、tuple4-count |
| /4 | 用户特化 `std::tuple_size`、写 `get<I>` | 异 | tuple4-own-tuple-size、tuple4-own-partial-tuple-size：报错（§3.5） |
| /5 | 成员都在同一个类里 | 同 | members5-bases、members5-two-classes、members5-static-members |
| /5 | 能访问 | 同 | members5-access、members5-private |
| /5 | 个数相同 | 同 | members5-count |
| /5 | 名字的类型、`const`、`mutable`、引用成员 | 同 | members5-types、members5-const |
| /5 | union、lambda、不是类的类型 | 同 | members5-union、members5-lambda |
| /5 | 不能有匿名 union 成员 | 无 | 匿名 union 还没实现（§4.6），做的时候在这里也要报错 |
| /5 | 位域 | 不适用 | Kern 没有 |
| [expr.prim.lambda.capture]/8 | 捕获这些名字 | 同 | use-capture、use-not-captured |
| [expr.prim.id.unqual]、[class.copy.elision]/3 | `return a;` 是拷贝 | 同 | use-return-copies |
| [expr.const] | 在常量表达式里 | 同 | use-constant-expression、use-not-constant；绑定到静态常量的引用：use-static-reference-constant，异（§10） |
| [temp] | 在模板里 | 同 | use-templates、use-template-parameter-name |
| | 返回对名字的引用 | 异 | use-dangling：对象是局部变量时报错（§4.4） |

## 留下的问题

- 实现匿名 union（§4.6）时，含有它的类拿来拆要报错。
