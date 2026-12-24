# [class] 审计（四）：没有名字的 union、函数里的类

对照 N4950 的 11.5.2 [class.union.anon] 和 11.6 [class.local]，2026-12-24。做法见 `docs/audit-plan.md`。11.5 的其余部分见 `docs/audit/class.union.md`。

对照程序在 `test/audit/class-local.kn`（Kern）和 `test/audit/Inputs/class-local.cpp`（C++）。手动对照：

```bash
python3 utils/audit.py --kernc "build/bin/kernc --no-cache" --cxx "clang++ -std=c++23" test/audit/class-local.kn
```

结果：222 个例子，Kern 和 clang 23 一致，或者不一致的地方标明了原因。跨模块的在 `test/modules/local-classes.kn`。

类别：**同** = 和 C++ 一样；**异** = 有意不同，spec 里写明了；**无** = 还没实现；**不适用** = Kern 没有这个语言特性。

## 审计中加的

这两样以前都没有，写了只报"还没实现"：

- **没有名字的 union**，在类里和函数里（§4.6）。`optional`、`variant` 这类"一个标志加一块存储"的类，不用再给 union 取名字，也不用多写一层 `u.`。
- **函数里的类**（§5.1），在函数、成员函数、lambda、模板的函数体里。

## 有意和 C++ 不同的

- **函数里没有名字的 union 必须有一个成员有默认值**（§3.2）：anon-fn-uninit。类里的不要求，`Value v;` 没有放任何成员时和别的没有初始值的成员一样报错（anon-uninit）。
- **没有 `static` 的、也没有命名空间作用域的匿名 union**（§4.6）：anon-fn-static、anon-namespace-static。给它一个名字，再声明变量。
- **类里的名字不分先后**（§5.1）：函数里的类也一样，返回 `auto` 的成员函数可以在定义前用（local-deduced-order）。类本身在函数里仍然要先定义后使用。
- **函数里的类没有前置声明**（§5.1）：local-forward、local-friend-class。所以一个类也不能把后面才定义的局部类写成友元（local-friend-class3）。两个互相指着的类，写成一个类里的两个嵌套类，那里不分先后（local-mutual-nested）。
- **空的 `union { };`** 是错误：什么都没声明（anon-fn-empty）。
- 定义类的同时声明变量 `struct A { ... } a;` 是禁用的写法（§13）：local-elaborated、anon-fn-declarator。

## 逐条

### [class.union.anon]

| 条款 | 内容 | 类别 | 例子和说明 |
|---|---|---|---|
| 1 | 成员名字进入外层作用域，像外层的成员或变量一样用 | 同 | anon-basic、anon-ctor、anon-designated、anon-access-ok、anon-base、anon-ctad、anon-constexpr；anon-fn-basic、anon-fn-address、anon-fn-loop、anon-fn-template |
| 1 | 名字不能和外层的别的名字重复 | 同 | anon-name-clash、anon-name-clash-two、anon-name-clash-fn、anon-name-of-class、anon-fn-redecl、anon-fn-redecl-after、anon-fn-param-hide |
| 1 | 只能有非静态数据成员、`static_assert` 和匿名 union；没有函数、类型、`private` | 同 | anon-function、anon-static、anon-private、anon-nested-type、anon-nested-enum、anon-static-assert、anon-nested、anon-fn-method、anon-fn-private |
| 2 | 命名空间作用域的要写 `static` | 异 | anon-namespace、anon-namespace-static（§4.6） |
| 3 | 后面声明了变量的不是匿名 union | 不适用 | anon-declarator、anon-fn-declarator（§13） |
| 4 | 变体成员最多一个有默认值 | 同 | anon-default、anon-default-two、anon-ctor-default |
| [class.dtor]/7、[class.copy.ctor]/10 | 变体成员有不平凡的析构、拷贝时，外层类的是 deleted | 同 | anon-no-dtor、anon-default-dtor（在定义处报，§4.6）、anon-copy、anon-copy-user、anon-copy-trivial、anon-fn-string |
| [expr.prim.lambda.capture]/8 | 不能捕获匿名 union 的成员；`[&i = i]` 可以 | 同 | anon-fn-capture-ref、anon-fn-capture-explicit、anon-fn-capture-init |
| [class.union.general]/5 | `m = x` 换成员，经过指针不换 | 同 | anon-constexpr、anon-constexpr-inactive、anon-fn-constexpr、anon-fn-constexpr-bad |
| [dcl.struct.bind]/5 | 不能拆有匿名 union 的类 | 同 | anon-binding |

### [class.local]

| 条款 | 内容 | 类别 | 例子和说明 |
|---|---|---|---|
| 1 | 名字在它所在的块里 | 同 | local-basic、local-scope-end、local-before-decl、local-shadow-class、local-redefinition、local-same-name-two-blocks |
| 1 | 能用外面的类型、枚举、静态变量、常量 | 同 | local-static-local、local-constexpr-local、local-uses-other-local、local-using-enum、local-using-ns、local-binding-static、local-in-lambda-static |
| 1 | 不能 odr-use 外面的自动变量；`sizeof`、`decltype` 可以 | 同 | local-auto-var、local-param、local-binding-auto、local-uneval、local-in-lambda-capture-use、local-lambda-inside-captures-outer、local-lambda-inside-default-capture；local-param 见下面"实现之间不一致的" |
| 1 | 访问权限和所在的函数一样 | 同 | local-access-owner、local-access-friend、local-derived-owner-protected、local-private-dtor、local-outside-access |
| 2 | 所在的函数对它没有特别的访问权限 | 同 | local-private-member-out |
| 2 | 成员函数在类里定义 | 同 | local-out-of-class、local-out-of-class-used |
| 3 | 局部类里的嵌套类；局部类的成员函数里再写局部类 | 同 | local-nested、local-nested-local |
| 4 | 没有静态数据成员、没有成员模板、没有带函数体的友元 | 同 | local-static-member、local-static-member-var、local-member-template、local-member-auto、local-friend-def；静态成员函数可以有（local-static-method） |
| [temp.pre]/6 | 自己不能是模板 | 同 | local-template-itself |
| [temp.inst]/2 | 函数模板的每个实例各有一个，和函数一起实例化，成员函数体也在内 | 同 | local-template-fn、local-template-distinct、local-template-owner、local-pack、local-virtual-in-template、local-template-unused-body-error、local-in-generic-lambda |
| [dcl.fct.default]/8 | 默认实参不能用局部变量 | 同 | local-default-arg-class-static、local-default-arg-local |
| [class.mfct.non.static] | 没有外层对象的 `this` | 同 | local-owner-member、local-owner-method、local-this-in-local |

## 实现之间不一致的

- local-param：`int f(int x) { struct L { int y = x; }; ... }`，默认值用了外面函数的参数。标准不允许（[class.local]/1），gcc 16 报错，clang 23 收下。Kern 报错。
- anon-default：匿名 union 成员的默认值用外层类的成员（`int n = 4; union { int a = n * 2; float b; };`）。标准允许，gcc 16 能编译，clang 23 报错。Kern 能编译。

## 还没有的

- lambda 的默认实参不能用函数里的 `constexpr` 变量（local-default-arg-lambda-constexpr），C++ 可以。这是 lambda 原来就有的缺口，局部类的可以（local-default-arg-class-constexpr）。
