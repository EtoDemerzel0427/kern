# [temp] 审计（三）：模板里的名字、实例化和特化

对照 N4950 的 13.8 [temp.res]（模板里的名字什么时候查、怎么查）和 13.9 [temp.spec]（什么时候实例化、显式实例化、全特化），2026-12-26。做法见 `docs/audit-plan.md`。前一块是 `temp.decls.md`，偏特化在那里。

对照程序在 `test/audit/temp-res.kn`（Kern）和 `test/audit/Inputs/temp-res.cpp`（C++）。手动对照：

```bash
python3 utils/audit.py --kernc "build/bin/kernc --no-cache" --cxx "clang++ -std=c++23" test/audit/temp-res.kn
```

结果：238 个例子，Kern 和 clang 23 一致，或者不一致的地方标明了原因。

类别：**同** = 和 C++ 一样；**异** = 有意不同，spec 里写明了；**无** = 还没实现；**不适用** = Kern 没有这个语言特性。

## 审计中改的

- **类模板的实例用到里面的东西才做出来**（§8.6，inst-class-\*）。以前写出名字就做，所以 `Bad<int32_t>* p` 会触发 `Bad` 里不成立的 `static_assert`，只声明没定义的模板不能拿来做指针，`struct X { X<T*>* deeper(); }` 停不下来（以前对别名有一条专门的补丁，现在不需要了）。
- **默认成员初始值用到才检查**（§8.6，inst-member-init-\*）。以前 `struct S { T v = T{}; }` 遇到没有默认构造函数的 `T` 就报错，哪怕每次都给了值。
- **增量编译跟着分成两种依赖**（§2.4，`test/modules/named-instances.kn`）：只点名一个实例的模块，不依赖它里面有什么。
- **只能是类型的地方不用写 `typename`**（§4.6，res-typename-optional-\*），C++20 的规则。以前只有别名的右边可以不写。
- **特化和主模板要么都是 union，要么都不是**（§8.3，spec-union-of-struct、spec-partial-union-of-struct）。以前不检查。
- `struct T::type x;` 以前报内部错误，现在说明类型直接写名字（res-typename-elaborated）。
- 报错：显式实例化、单独特化一个成员，以前是看不懂的语法错误，现在说明 Kern 没有这种写法、该怎么写。`p->v` 的类没有定义时只报一条；实例里的错误，note 指到用它的地方，不指到只写了名字的地方。
- 以前每检查完一个函数体，都要把程序里所有类模板的实例扫一遍，看它们的默认初始值查过没有，现在不用了。
- 读模块目录出错（没有权限、系统错误）时如实报出来。以前当成目录是空的，读到一半出错还会漏掉文件。

## 有意和 C++ 不同的

- **没有实例化的模板只检查写法**（§8.6）：res-nondep-undeclared、res-nondep-type-error、res-if-constexpr-dropped-nondep。和模板参数无关的错误，C++ 规定程序不合法，但不要求报；clang 会报，Kern 要等模板被用到。这是 Kern 比 clang 差的地方：写了模板但还没有人用时，里面的错字发现得晚。
- **先后没有影响**（§2）：res-undeclared-after-builtin、res-dep-overload-later-builtin、spec-after-use。C++ 里模板能看到哪些重载，取决于它们写在前面还是后面，内建类型的实参还和类的不一样；Kern 总是看整个模块。
- **基类的成员直接找得到**，不用写 `this->`（§5.7）：dep-base-\*、dep-current-inst-nested-base、local-injected-ctor-init-dep。C++ 在基类依赖模板参数时不去看它，所以 `g()` 会悄悄用外面的 `g`；Kern 用基类的，和不是模板的类一样。
- **模板参数和基类成员同名时，名字指模板参数**（§5.7）：local-member-hides-param、local-base-member-vs-param、local-base-value-vs-param。C++ 看基类依不依赖模板参数，两种结果。
- **基类是类模板的实例时，名字要写全**（§5.7）：local-injected-in-derived\*、base-inject-call-qualified\*。不能通过派生类拿基类的名字（§5.1）：base-inject-through-derived。
- 命名空间作用域的函数的参数也不用写 `typename`（§4.6）：res-typename-param-of-function、res-typename-optional-field-pointer。成员模板前面的 `template` 可以不写：res-template-keyword-missing。
- **没有显式实例化**（§8.6）：expl-inst-\*。
- **类模板的成员不能单独特化**（§8.3）：spec-of-member-fn、spec-of-static-member、spec-of-member-class、spec-of-member-template。函数模板不能特化（§8.2）：spec-fn-inferred。
- 特化不能先声明后定义，成员函数写在类里（§2、§5.1）：spec-declared-only、spec-declared-then-defined、spec-out-of-class-member。
- 写在类模板里的友元函数，每个实例有自己的一个（§5.1）：inst-friend-defined-once。C++ 里两个实例各定义一次同样的函数是重复定义。
- 变量模板的类型和值一起算出来：inst-var-in-decltype。`decltype(bad<int32_t>)` 时 C++ 只看类型，Kern 也会报初始值里的错误。
- 重载决议里有字面量实参时，会去看形参的类有哪些构造函数，所以会把它做出来：inst-unselected-param。C++ 没有规定做不做（[temp.inst]/9）。
- 析构用 `std::destroy_at(p)`，转换用 `T(x)`，不直接写 `p->~T()`、`a.operator T()`：dep-destructor-call、dep-conversion-op。类型不带 `struct` 写：res-typename-elaborated。

## 逐条

| 条目 | 规则 | 类别 | 例子和说明 |
|---|---|---|---|
| [temp.res.general]/1～/3 | `typename` 后面的名字要是类型；找的时候只看类型 | 同 | res-typename-ok、res-typename-not-a-type、res-typename-missing、res-typename-hides-field、res-typename-outside |
| /4、/5 | 哪里不用写 `typename` | 同，见上 | res-typename-optional-\*、res-typename-local-param、res-typename-base、res-typename-init-base、res-typename-template-arg、res-typename-const-local |
| /6～/8 | 没有实例化的模板什么时候算错 | 异 | res-nondep-\*、res-unused-dep-never-valid；`static_assert(false)` 等实例化时才算，同 C++23 |
| [temp.local]/1～/3 | 类里模板的名字就是这个类；带上实参是模板 | 同 | local-injected-\* |
| /4、/5 | 经过基类找到几个不同的实例 | 同 | local-injected-ambiguous\* |
| /6 | 模板参数的名字在它的作用域里不能再用 | 同 | local-param-shadow-local、local-param-shadow-in-body |
| /7～/9 | 模板参数、成员、基类成员，谁遮住谁 | 同，基类除外 | local-param-hides-\*、local-member-named-as-global-type、local-base-\* |
| [temp.dep.general]、[temp.nondep] | 依赖的名字等到实例化，不依赖的当场定下来 | 异 | 都在实例化时查：res-\*-overload-later\* |
| [temp.dep.type] | 当前实例和它的成员 | 同 | dep-current-inst-\* |
| [temp.dep.type]/[class.member.lookup] | 基类依赖模板参数时的查找 | 异 | dep-base-\* |
| [temp.dep.expr]、[temp.dep.constexpr] | 哪些表达式的类型、值依赖参数 | 同 | dep-sizeof-dep、dep-value-in-array、dep-auto-variable、dep-decltype、dep-this-in-trailing |
| [temp.dep.candidate] | 实参依赖查找 | 同 | dep-adl-\*、dep-swap-idiom、point-friend-found |
| [temp.point] | 实例化的位置 | 同 | point-\*；先后没有影响，所以没有"位置不同结果不同"的情况 |
| [temp.inst]/1、/2 | 什么时候做出类；做的时候定下哪些 | 同 | inst-class-\*、inst-sizeof-triggers、inst-member-decl-eager、inst-member-alias-eager |
| /3 | 成员函数、成员类、静态成员、默认初始值、默认实参用到才检查 | 同 | inst-member-\*、inst-static-\*、inst-fn-default-arg-\*、inst-destructor-lazy、inst-friend-body-lazy |
| /4、/5 | 函数定义、变量什么时候实例化 | 同，一处除外 | inst-auto-return-needs-body、inst-var-lazy、inst-var-in-decltype |
| /6、/8 | 常量表达式里用到的函数 | 同 | inst-constexpr-\* |
| /9、/10 | 重载决议不多做；做类是为了找转换时才做 | 同，见上 | inst-pointer-conversion、inst-overload-needs-complete、inst-return-type-not-complete、inst-unselected-\* |
| /11～/13 | 虚函数；默认实参 | 同 | inst-virtual-member\* |
| /16 | 无限递归 | 同 | inst-recursive-\*、inst-x-of-x、inst-class-growing-\*；层数上限报错 |
| /17、/18 | 约束单独实例化 | 同 | 见 `temp.param.md` |
| [temp.explicit] | 显式实例化 | 无 | expl-inst-\* |
| [temp.expl.spec]/1～/5 | 哪些能特化，写在哪里 | 同，成员和函数除外 | spec-\*、spec-no-template、spec-in-function、spec-of-alias-template |
| /6、/7 | 特化要写在第一次用它之前 | 异 | spec-after-use\*；写在哪个模块见 §8.3 |
| /8、/9 | 只声明的特化；特化的名字就是模板的名字 | 异、同 | spec-declared-\*、spec-same-by-alias、spec-same-by-value、spec-friend |
| /10～/14 | 特化的成员和主模板没有关系；`constexpr` 等不继承 | 同 | spec-members-unrelated、spec-static-separate、spec-default-args、spec-not-default-arg-fn、spec-inherits-\* |
| /15～/20 | 嵌套在类模板里的特化 | 异 | spec-of-member-\*；类里的模板见 `temp.decls.md` |
