# [class] 审计（八）：默认的比较运算符

对照 N4950 的 11.10 [class.compare]，2026-12-25。做法见 `docs/audit-plan.md`。

对照程序在 `test/audit/class-compare.kn`（Kern）和 `test/audit/Inputs/class-compare.cpp`（C++）。手动对照：

```bash
python3 utils/audit.py --kernc "build/bin/kernc --no-cache" --cxx "clang++ -std=c++23" test/audit/class-compare.kn
```

结果：113 个例子，Kern 和 clang 23 一致，或者不一致的地方标明了原因。跨模块的在 `test/modules/defaulted-comparisons.kn`。

类别：**同** = 和 C++ 一样；**异** = 有意不同，spec 里写明了；**无** = 还没实现；**不适用** = Kern 没有这个语言特性。

## 审计中改的

这一节以前整个没有，这次实现的：

- **`operator==` 和 `operator<=>` 的 `= default`**：成员、友元、按值的参数、显式对象参数，类模板和函数里的类也行。
- **顺带的 `operator==`**：只写了 `= default` 的 `<=>`、没有声明 `==` 的类。
- **`auto` 的返回类型**从成员推导，导出的类也能写。自己写的 `auto operator<=>` 和 `auto operator==` 以前报错，现在也收下（cmp-written-auto），推导出别的类型仍然报错（cmp-written-auto-wrong）。

为了让含这些成员的类能默认排序，补上了：

- **`bool <=> bool`**（ss-bool）。`bool` 仍然没有 `<`（ss-bool-less）。
- `std::vector`、`std::array`、`std::optional` 的 `<=>`（cmp-library）。`optional` 的 `==` 加上了对元素类型的约束，以前元素没有 `==` 时错误报在标准库里面。

审的时候顺带发现的：参数写 `auto` 的构造函数 `S(const auto& x) = default;` 以前被收下，它是模板，现在报错（dcl-fct-def.kn 的 default1-auto-parameter）。

## 有意和 C++ 不同的

- **做不出来的 `= default`，在类模板以外报错**（§5.6）：def2-reference、def2-union、def6-member-without-eq、ss1-strong-of-double、ss1-member-without-order 等。C++ 悄悄当作被删除，clang 只给警告。特殊成员函数也是这样（§5.4）。顺带的 `==` 没有人写，所以仍然是用到才报错（def5-implied-without-eq-unused）。
- **`= default` 写在类里**（§5.4、§5.6）：def1-second-decl、def1-friend-later。
- **`!=`、`<`、`<=`、`>`、`>=` 不能写**，所以没有 [class.compare.secondary]：def1-secondary、sec-not-equal。它们总是由 `==` 和 `<=>` 得来。
- **不用 `==` 和 `<` 拼出 `<=>`**（§5.6）：ss-synth。Kern 里有 `<` 的类型都有 `<=>`。
- **虚的 `= default` 比较，重写它时不用管 `noexcept`**（§6）：def1-virtual、def5-implied-virtual。C++ 里它自动是 `noexcept` 的，重写的函数也必须是。
- **类在写完之前就能用**（§2）：def1-used-in-class、ss2-tree-strong。
- **操作数不会为了内建运算符而转换**（§5.6）：def6-conversion、ss-lambda-member。
- `operator<=>` 只能返回两种 ordering（§5.6）：ss-ret-bool。没有 `weak_ordering`。
- 函数指针没有大小：ss1-function-pointer。C++ 里 `<=>` 也做不出来，差别只是报错的地方。

## 标准没有定的

- `==` 的每一步是不是一个完整表达式：[class.eq]/3 没有说，clang 等到全部比完才销毁临时对象，Kern 每一步之后就销毁（eq3-temporaries）。`<=>` 的两边一样。
- 有虚基类时，同一个虚基类比几次（/6）：结果不受影响（ss-virtual-bases）。

## 逐条

### [class.compare.default]

| 条目 | 规则 | 类别 | 例子和说明 |
|---|---|---|---|
| /1 | 非模板的成员或友元 | 同 | cmp-basic、def1-forms、def1-unnamed-friend-named、def1-member-template、def1-auto-parameter |
| /1.1 | 类的成员或者它的友元；参数是这个类 | 同 | def1-of-another-class、def1-other-class、def1-two-classes、def1-one-parameter-too-many |
| /1.2 | 在类里 `= default`，或者类完整之后 | 异 | 只能在类里：def1-second-decl、def1-friend-later、def1-not-in-a-class |
| /1 | 两个 `const C&` 或者两个 `C`，隐含的对象算第一个 | 同 | def1-by-value-member、def1-mixed-parameters、def1-nonconst-ref、def1-not-const、def1-rvalue-qualified、def1-lref、def1-static |
| /1 | 名字查找和访问检查像在函数体里一样 | 同 | def1-access、def1-private-operator、def1-private-operator-friend |
| /1 | 别的运算符不能 `= default` | 同 | def1-other-op |
| | 成员和友元各一个，用时有歧义 | 同 | def1-member-and-friend、def1-member-and-friend-used |
| | 虚函数 | 异 | def1-virtual：`noexcept` 见上面；ss-override、ss-pure |
| | `requires`、属性、按名字调用 | 同 | def1-requires、def1-nodiscard、def1-by-name、def1-used-in-class |
| /2 | 有引用成员、是 union 或有没有名字的 union：删除 | 异 | 报错：def2-reference、def2-union、def2-anonymous-union；类模板里同 C++：def2-ref-template、def2-ref-template-use、def2-template-members-decide |
| /3、/4 | 隐含 `constexpr` | 同 | def4-constexpr、def4-not-constant、def4-constexpr-loop；`consteval`：def4-consteval、def4-consteval-run；成员的 `==` 是 `consteval` 而外面的不是：def4-consteval-member |
| /5 | 没有声明 `operator==` 时，每个 `<=>` 带来一个 `==` | 同 | def5-implied-equal-first、def5-implied-friend、def5-implied-by-each、def5-implied-in-template |
| /5 | 名字叫 `operator==` 的声明都算，继承来的不算 | 同 | def5-own-eq、def5-own-eq-of-another-type、def5-implied-template-eq、def5-inherited-eq |
| /5 | 自己写的 `<=>` 不带来 `==` | 同 | def5-no-implied |
| /5 | 访问权限、`requires`、`consteval`、`virtual`、属性都跟着 `<=>` | 同 | def5-implied-private、def5-implied-requires、def5-implied-consteval、def5-implied-virtual、def5-implied-nodiscard |
| /5 | 做不出来时是删除的 | 同 | def5-implied-without-eq、def5-implied-without-eq-unused |
| /6 | 基类按顺序，然后成员按顺序，数组逐个元素 | 同 | def6-order、def6-bases-first、def6-array、def6-static、def6-no-unique-address、def6-enum-members、def6-pointer-member、def6-nullptr-function-pointer |
| /6 | 每一步是普通的重载决议 | 同 | def6-inherited-op、def6-implicit-param、def6-mutable-const-members、def6-std-members、def6-std-ordered、ss-map-key、def6-tree、def6-nested-and-local、def6-one-instance-each、ss-explicit-spec |
| /6 | 找不到、有歧义、被删除、不能用：删除 | 异 | 报错：def6-member-without-eq、def6-base-without-eq、def6-ambiguous-operator、def6-deleted-operator、def6-operator-not-const |

### [class.eq]

| 条目 | 规则 | 类别 | 例子和说明 |
|---|---|---|---|
| /1 | 返回 `bool` | 同 | eq1-return-int、ss-noreturn-type |
| /2、/3 | 逐个比，第一个不相等的就停；没有成员是 `true` | 同 | cmp-basic、def6-order；临时对象见上面：eq3-temporaries |

### [class.spaceship]

| 条目 | 规则 | 类别 | 例子和说明 |
|---|---|---|---|
| /1.1 | `a <=> b` 能用就转成返回类型 | 同 | ss2-partial-of-strong；转不了：ss1-strong-of-double（异：报错） |
| /1.2、/1.3 | 没有 `<=>` 时用 `==` 和 `<` 拼 | 异 | ss-synth |
| /2 | `auto` 是各成员结果的共同类型 | 同 | ss-partial-member、ss-deep、ss-negzero、ss-no-std |
| /2 | 占位类型只能是 `auto` | 同 | ss-ret-const-auto、ss-ret-auto-ref |
| /2 | 成员里有自己的 `vector`：`auto` 推导不出来 | 同 | ss2-tree-auto（C++ 当作删除）、ss2-tree-strong（clang 对不完整的类型报错，Kern 可以） |
| /2 | 返回别的类型 | 异 | ss-ret-bool、ss-ret-int |
| /3 | 逐个比，第一个不是 `equal` 的就是结果 | 同 | def6-order、ss3-unordered-stops、cmp-sort |

### [class.compare.secondary]

| 条目 | 规则 | 类别 | 例子和说明 |
|---|---|---|---|
| /1～/3 | `!=` 和四个关系运算符的 `= default` | 异 | 不能写，也不需要：def1-secondary、sec-not-equal |

## 留下的问题

- `a < b` 找不到时，C++ 会把两边倒过来再找一次（`b <=> a`），`==` 也是。审 [over.match.oper] 时做了，见 `over.match.md`。
- `std::unique_ptr`、迭代器等其余的 `<=>`：审标准库时看。
