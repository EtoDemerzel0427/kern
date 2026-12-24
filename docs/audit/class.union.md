# [class.union] 审计

对照 N4950 的 [class.union]（11.5 union），2026-12-21。做法见 `docs/audit-plan.md`。

和 [basic.life] 一样，未定义的情况放进常量求值里对照：读写不是当前成员的成员，常量求值必须报错（[expr.const]/5.10）。有定义的情况在编译期和运行时各执行一次，比较输出。

对照程序在 `test/audit/class-union.kn`（Kern）和 `test/audit/Inputs/class-union.cpp`（C++）。Kern 没有内建数组，例子里的 `int y[4]` 写成 `std::array`。手动对照：

```bash
python3 utils/audit.py --kernc "build/bin/kernc --no-cache" --cxx "clang++ -std=c++23" test/audit/class-union.kn
```

结果：24 个例子（匿名 union 的在 `class-local.kn`），Kern 和 clang 23 一致，或者不一致的地方标明了原因。

类别：**同** = 和 C++ 一样；**异** = 有意不同，spec 里写明了；**无** = 还没实现；**不适用** = Kern 没有这个语言特性。

## 审计中改的

- 有 const 成员（又没有默认值）的类，按 C++ 没有平凡的默认构造函数（[class.default.ctor]/2，构造函数是 deleted）。Kern 以前判断"赋值 `u.x.b = n` 能不能让 `u.x` 成为当前成员"时漏了这一条，把标准例 2 里的未定义行为当成有定义，编译期算出了值。现在和标准、gcc 16 一样报错（p5-const-member）。clang 23 不报，标为 clang-differs。只改了这一处判断；布局用的"是不是 POD"判断不变，clang 在布局上也把这样的类当 POD（尾部填充照样复用）。
- 函数里写没有名字的 union，以前报 "a class inside a function is not implemented yet"，说的不是真正的原因（换到命名空间里也不行）。现在和类里一样报 "a union needs a name; ... is not implemented"。
- `union U { ... } u;`（定义类的同时声明变量）以前连报三条错，没有一条说出原因。Kern 一条声明只写一个名字（spec §13），这种写法本来就不收；现在只报一条 "a class definition declares no variable"，并给出替代写法，类照样保留（`test/parse/unions.kn`）。

## 规则表

### [class.union.general]

| 段 | 规则 | 类别 | 例子 / spec |
|---|---|---|---|
| 1 | union 是用 `union` 定义的类 | 同 | §4.6 union |
| 2 | 生命期内的成员是当前成员，最多一个 | 同 | p2-active-member、p2-inactive-read（§4.6、§10） |
| 2 注 1 | 共同的开头可以经由另一个成员读 | 同 | p2-common-initial-sequence-runtime；编译期报错，clang 也报（[expr.const]/5.10），p2-common-initial-sequence |
| 3 | 大小够放最大的成员；每个成员像单独放在一个类里那样摆 | 同 | p3-size-address |
| 3 注 2 | 所有成员地址相同，和 union 本身 pointer-interconvertible | 同 | p3-size-address、p3-same-address-constant；`reinterpret_cast` 编译期不能用（[expr.const]/5.15） |
| 4 | 可以有成员函数、构造函数、析构函数 | 同 | p4-member-functions、p4-user-provided |
| 4 | 不能有虚函数 | 同 | p4-virtual |
| 4 | 不能有基类，不能做基类 | 同 | p4-base、p4-as-base |
| 4 | 不能有引用成员 | 同 | p4-reference-member |
| 4 注 3 | 成员有不平凡的特殊成员函数时，union 的对应函数是 deleted | 同 | p4-deleted-copy：用到拷贝时报错 |
| 4 注 3 | 同上，析构函数 | 异 | p4-deleted-destructor：Kern 在 union 定义处就报，C++ 用到才报；一个不能销毁的 union 没有用处（§4.6） |
| 5 | 赋值 `A.B = x` 让 union 成员开始生命期（S(E) 的规则） | 同 | p5-example、p5-nested（§4.6） |
| 5.1 | 只对标量、有平凡默认构造函数（没 deleted）的类、它们的数组 | 同 | p5-non-trivial-member；p5-const-member（审计中修，clang 不报） |
| 5.2 | 内建下标 `A[B]` 也算；重载的 `operator[]` 不算 | 同 | p5-array-subscript：`std::array` 的 `operator[]` 不是内建下标，两边都报错。Kern 没有内建数组，所以这一条在 Kern 里没有成立的情况 |
| 5 | 经由指针赋值不算 | 同 | p5-through-pointer |
| 5 例 2 | `g()`：const 成员使 `X` 的默认构造函数 deleted | 同 | p5-const-member、p5-const-member-ok |
| 6 | 其余情况只能用 placement new 换成员 | 同 | p6-switch：`std::destroy_at` + `std::construct_at`（§11） |

### [class.union.anon]

| 段 | 规则 | 类别 | 例子 / spec |
|---|---|---|---|
| 1 | 匿名 union：成员名字进入外层作用域 | 同 | `test/audit/class-local.kn` 的 anon-* 和 anon-fn-*（§4.6），审 11.6 时实现，对照见 `docs/audit/class.local.md` |
| 2 | 命名空间里的匿名 union 要 `static` | 异 | 没有：给它一个名字，再声明变量（§4.6） |
| 3 | 声明了对象的 union 不是匿名 union | 不适用 | 定义类的同时声明变量是禁用的写法（§13）；在命名空间里定义有名字的 union 再声明变量，和 C++ 一样 |
| 3 注 2 | 没有构造函数的 union 的初始化见 [dcl.init.aggr] | 同 | `U{x}` 给第一个成员，`U{.d = x}` 给别的成员（审 [dcl.init] 时加的） |
| 4 | 最多一个变体成员有默认值 | 同 | anon4-two-defaults、anon4-one-default |
| 4 | union-like 类（有匿名 union 成员的类）的变体成员 | 同 | anon-default、anon-default-two |

## 实现之间不一致的

- /5 例 2：`y.k = 4; y.x.b = n;`，标准说 `X` 的默认构造函数是 deleted，`y.x` 不会开始生命期，是未定义行为。gcc 16 的常量求值报错，clang 23 不报、算出值。Kern 报。
