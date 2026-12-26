# [temp] 审计（四）：模板实参推导、函数模板的次序和重载

对照 N4950 的 13.10 [temp.fct.spec]：写出来的实参 [temp.arg.explicit]、推导 [temp.deduct]（调用、取函数地址、转换运算符、比较次序、声明）、重载决议 [temp.over]，2026-12-26。做法见 `docs/audit-plan.md`。前一块是 `temp.res.md`。这一块做完，[temp] 整章审完。

对照程序在 `test/audit/temp-deduct.kn`（Kern）和 `test/audit/Inputs/temp-deduct.cpp`（C++）。手动对照：

```bash
python3 utils/audit.py --kernc "build/bin/kernc --no-cache" --cxx "clang++ -std=c++23" test/audit/temp-deduct.kn
```

结果：263 个例子，Kern 和 clang 23 一致，或者不一致的地方标明了原因。

类别：**同** = 和 C++ 一样；**异** = 有意不同，spec 里写明了；**无** = 还没实现；**不适用** = Kern 没有这个语言特性。

## 审计中改的

- **通过别名写的函数指针类型能推导了**（§8.6，al-function-\*、conv-function-pointer）。`template<typename R, typename A> using Fn = R(*)(A);` 之后 `template<typename T> f(Fn<T, T>)` 以前推不出 `T`，除非两边的模板参数碰巧同名。Kern 只能这样写函数指针参数（§3.1），所以这个缺口很要紧。原因是展开别名时没有替换函数类型里面的名字；`decltype` 里的名字以前也没有替换，会错当成使用别名的那个模板的参数。
- **泛型 lambda 能转成函数指针**（§6.1，fa-generic-lambda-\*、gl-\*）。以前报"还没有实现"。
- **`x.operator()<T>(…)`**（§8.6，op-\*）：运算符函数的模板实参能写出来了，成员、`S::`、普通的 `operator+<T>(a, b)` 都行。以前是语法错误，所以 `[]<size_t N>() {…}` 这种只能靠写实参调用的 lambda 没法用。
- **比较哪个模板更特殊时，只看这次调用给了实参的参数**（§8.6，po-args-given\*、po-default-arg）。以前参数个数不同就报二义，`f(T)` 和 `f(T*, int32_t = 1)` 用 `f(&v)` 调用时选不出来。
- **值参数说出它的类型**（§8.6，vt-\*、ty-value-type-from-value）：`template<typename T, T N> f(W<N>)`，函数模板和偏特化都行。
- **`std::move(c) = x` 里 `c` 是 `const` 时报错**（cr-assign-move）。以前按位拷贝的类能这样赋值，悄悄改掉常量，是个错误。
- 转不成函数指针的泛型 lambda，报错说的是它的 `operator()` 没有这种类型的实例。

## 有意和 C++ 不同的

- **没有 SFINAE**（§8.2）：sf-\*、dd-invalid-ref-to-void、dd-pointer-to-ref-explicit、rq-\*。推导出来的实参放进签名后不成立是错误，不是少一个候选；要让模板退出就写约束（sf-concept-instead）。代价：概念里调用一个没写约束的模板，参数不合适时是错误，不是"不满足"（rq-sfinae-in-concept），C++ 里能用的探测写法在 Kern 里要由那个模板自己写约束。
- **`{...}` 实参要写出类型**（§3.2），所以 [temp.deduct.call]/1 里从 `{1, 2, 3}` 推导 `initializer_list<T>` 的规则用不上：call-init-list\*。写了类型的见 call-init-list-written。
- **返回类型里的 `const` 不起作用**（§5.2、§6）：cr-decltype、cr-member、cr-ref、cr-operator-assign、call-ref-const-rvalue。`const S make()` 的结果就是一个 `S`。C++ 里它是 `const S`，不能从它移动，`T&` 还能推出 `const S` 绑到临时对象上。
- 按值传给基类的参数不会切掉派生类的部分（§5.7）：call-derived-by-value。引用和指针和 C++ 一样。
- 字符串字面量是 `std::string_view`（§1），推导得到的也是它：call-string-literal。
- 没有模板模板参数（§8.2）：ty-template-template\*。函数模板不能特化、没有显式实例化、没有前向声明：dc-\*。

## clang 和标准不一样的

- `[](auto&& x) {…}` 转成 `void(*)(int32_t&)`（fa-generic-lambda-ref）：[temp.deduct.type]/10 让 `auto&&` 对上 `int32_t&`，clang 不收。clang 对函数模板的 `F f = g;` 是收的。
- `consteval` 的泛型 lambda 转成函数指针（gl-consteval）：立即函数的地址不能留到运行期，clang 收下了。
- `a.template operator()(1)` 后面没有模板实参（op-template-without-args）：[temp.names]/6 不允许，clang 不报。

## 逐条

| 条目 | 规则 | 类别 | 例子和说明 |
|---|---|---|---|
| [temp.arg.explicit]/1～/3 | 写出来的实参：个数、种类、值的转换；不合适就不是候选 | 同 | ex-all、ex-too-many、ex-wrong-kind\*、ex-value-\* |
| /4、/5 | 后面的省掉，用默认的；包推不出来就是空的；`f<>` 只选模板 | 同 | ex-trailing-default、ex-default-pack-empty、ex-pack-then-\*、ex-empty-list、ov-template-args-only-templates |
| /6 | 写出来的参数，实参照常转换 | 同 | ex-implicit-conv-\*、call-conversion-explicit |
| /7、/8 | 构造函数模板写不了实参；`operator()` 可以 | 同 | ex-ctor-template、ex-call-operator、op-\* |
| /9 | 写出来的只是包的开头 | 同 | ex-pack-extended、ty-pack-fixed-explicit |
| [temp.deduct.general]/1～/6 | 先代入写出来的，再推导，再用默认的；参数最外层的 `const` 去掉 | 同 | dd-\*、call-default-template-arg |
| /7～/11 | 代入以后不成立 | 异 | sf-\*、dd-invalid-\*、dd-pointer-to-ref-explicit、rq-\* |
| [temp.deduct.call]/1 | `{…}` 实参；包；包后面还有参数 | 异（`{…}`），其余同 | call-init-list\*、call-pack-\* |
| /2、/3 | 去掉 `const`、引用；转发引用 | 同 | call-value-drops-const、call-ref-\*、call-forwarding、call-const-rref-not-forwarding、call-class-param-not-forwarding |
| /4 | 允许的差别：多一个 `const`，派生类到基类 | 同，按值除外 | call-more-const、call-pointer-to-pointer、call-volatile、call-derived-\*、call-conversion-not-tried |
| /5、/6 | 推不出来的参数用别处的；实参是几个函数 | 同 | call-overloaded-arg\*、call-template-arg\* |
| [temp.deduct.funcaddr] | 按目标类型选函数模板的实例 | 同 | fa-\*、gl-\* |
| [temp.deduct.conv] | 转换运算符模板 | 同 | conv-\* |
| [temp.deduct.partial]/3～/10 | 哪个更特殊：引用、`const`、包 | 同 | po-\* |
| /11、/12 | 结尾的包让步；没用在比较里的参数 | 同 | po-pack-\*、po-args-given-pack-tie、po-explicit-value、po-used-for-return |
| [temp.func.order]/3（13.7.7.3） | 只比给了实参的参数 | 同 | po-args-given\*、po-default-arg |
| [temp.deduct.type]/1～/4 | 各处推出来的要一致；从签名别处推 | 同 | call-conflict-\*、ty-nondeduced-and-deduced |
| /5 | 推不出来的地方：`T::type`、`decltype`、`N + 1`、默认实参、不在最后的包 | 同 | ty-nondeduced-\*、ty-decltype-nondeduced、ty-value-expr\*、ty-pack-not-last、call-default-not-deduced |
| /8 | 能推导的形状 | 同，模板模板参数除外 | ty-cv\*、ty-ref-args、ty-function-type、ty-std-function\*、ty-array-size、ty-alias-arg、al-\*、alias-value-\* |
| /9～/12 | 实参列表、函数参数逐个对；包里的形状 | 同 | ty-nested-pack、ty-pack-\*、al-function-pointer-pack\* |
| /13～/20 | 值参数：类型从值来，类型要相同，`auto` | 同 | vt-\*、ty-value-\* |
| [temp.deduct.decl] | 友元、特化、显式实例化里推导 | 异 | dc-\*；`friend f<>(…)` 见 `temp.decls.md` |
| [temp.over] | 每个模板最多给一个候选；和普通函数一起选 | 同 | ov-\*、po-nontemplate-\* |
