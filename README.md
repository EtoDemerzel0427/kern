# Kern

去掉历史包袱的 C++，基于 LLVM 的个人编译器项目。语言规范见 [docs/spec.md](docs/spec.md)。

## 依赖

- LLVM 23（`brew install llvm`）
- CMake ≥ 3.20、Ninja
- lit：装在项目自己的虚拟环境里

```bash
python3 -m venv .venv && .venv/bin/pip install lit
```

## 构建与测试

```bash
cmake -G Ninja -S . -B build
```

```bash
ninja -C build check-kern
```

改了编译器以后，再用这两种方式各跑一遍，也应该全部通过：`-O2`，以及 `-fpoison-ended-objects`（对象结束后把存储填成 0xAA，用来发现结束后还在读的错误）。

```bash
.venv/bin/lit --param kernc_flags=-O2 build/test
```

```bash
.venv/bin/lit --param kernc_flags=-fpoison-ended-objects build/test
```

核对 LLVM IR 或者缓存文件的命令在测试里写 `%plain_kernc`，它不带这些选项；其余写 `%kernc`。

LLVM 不在 Homebrew 默认路径时，配置时加上 `-DLLVM_DIR=<prefix>/lib/cmake/llvm`。

## 移植的库

`ports/tinyxml2/` 是用 Kern 改写的 tinyxml2，它自带的测试也在 `check-kern` 里跑。改了哪些写法、和 C++ 版的对照、还缺什么，见 [ports/tinyxml2/README.md](ports/tinyxml2/README.md)。

`ports/box2d/` 是用 Kern 改写的 Box2D 2.4.2，模拟的结果和 C++ 版逐位相同，见 [ports/box2d/README.md](ports/box2d/README.md)。

`ports/leveldb/` 是用 Kern 改写的 LevelDB，和 C++ 版写出的数据库文件逐字节相同，见 [ports/leveldb/README.md](ports/leveldb/README.md)。

## 用法

```bash
build/bin/kernc hello.kn -o hello    # 编译并链接（链接调用系统的 cc）
build/bin/kernc -O2 hello.kn -o hello
build/bin/kernc -c hello.kn          # 只生成 hello.o
build/bin/kernc myprog -o myprog     # 目录：整个包，根模块是 myprog/*.kn
build/bin/kernc -g hello.kn -o hello # 带调试信息，可以用 lldb 调试
```

`import a.b;` 去 `<包根>/a/b/` 找模块。给的是文件时，包根是文件所在的目录，根模块只有这一个文件；给的是目录时，包根就是它。每个模块生成一个目标文件，最后一起链接。`-c` 只能用于单模块的程序。

目标文件缓存在包根下的 `.kern/` 里。一个模块只有在自己的源码变了、或者它用到的别的模块的某个名字变了的时候才重新编译：改函数体、加一个新函数，import 它的模块都不用重编。规则见 `docs/spec.md` §2.4。

```bash
build/bin/kernc myprog -v -o myprog  # -v：打印每个模块是重新编译了还是用了缓存
build/bin/kernc myprog --no-cache -o myprog
build/bin/kernc myprog --cache-dir /tmp/kc -o myprog
build/bin/kernc myprog -j4 -o myprog # 同时编译 4 个模块；默认是处理器的核数
build/bin/kernc myprog --time-report -o myprog # 打印每个阶段花了多少时间
build/bin/kernc -O2 -fno-strict-aliasing hello.kn -o hello # 优化时不利用严格别名规则（规范 §11）
```

用 lldb 调试时，加载 `lib/lldb/kern.py`，`std::vector`、`std::string` 等就显示成里面装的东西（规范 §15 的"调试信息"）：

```
(lldb) command script import lib/lldb/kern.py
```

查看每个阶段的输出：

| 选项 | 输出 |
|---|---|
| `--dump-tokens` | token 流 |
| `--dump-ast` | 语法分析后的语法树 |
| `--dump-typed-ast` | 带类型的树：语义分析的结果，转换、临时对象、选中的函数都是节点 |
| `--dump-kir` | KIR，Kern 自己的中间表示 |
| `--verify-kir` | 检查编译器生成的 KIR 是否守规则（带断言的构建默认打开） |
| `--emit-llvm` | LLVM IR |

## 进度

已完成：

- M1：函数、局部变量、`if`/`while`/`do`/`for`、表达式、指针、`extern "C"`。
- M2a：`struct`/`class` 的数据成员、访问控制、默认成员初始值、`T{a, b}` 初始化、按值传递和返回、`.` 和 `->`。
- M2b：成员函数（类内定义或类外 `T C::f()` 定义）、`this`、`const` 成员函数、引用（`T&`、`const T&`、`auto&`，用于参数、局部变量和返回值）。
- M2c：构造函数（成员初始化列表、重载、`= default`、类外定义）、析构函数、对象生命周期：局部对象在作用域结束和 `break`/`continue`/`return` 时析构，临时对象在完整表达式结束时析构，成员在析构函数体之后逆序析构。
- M2d：函数和成员函数重载、右值引用和 `std::move`、拷贝/移动构造函数、拷贝/移动赋值、运算符重载（算术、复合赋值、`==`、`[]`、`++`/`--`、一元运算符，成员或非成员）。声明了任何一个特殊成员的类只拥有自己声明的那些，其余的类按成员自动生成。验收程序是一个手写五个特殊成员的 RAII `Buffer`：`test/codegen/run-buffer.kn`。

- M3a：模块。目录 = 模块 = 命名空间，一个模块可以有多个文件，`import a.b;`、`export`、`a::b::name` 限定名，模块循环依赖检查。例子：`test/modules/Inputs/shapes/`。

- M3b：增量编译。每个名字算一个哈希，模块记下自己用到的外部名字，目标文件按模块缓存；没改动的模块不解析，被依赖时只读声明、跳过函数体。例子：`test/modules/incremental.kn`。

- M4a：模板。类模板和函数模板（类型参数）、实参推导、跨模块实例化，以及 `std::allocate`/`deallocate`/`construct_at`/`destroy_at`。验收程序是一个手写的 `vector<T>`：`test/codegen/run-vector.kn`。

- M4c：编译期的部分。`sizeof`/`alignof`、`static_assert`、`if constexpr`、类型 trait（`std::is_trivially_copyable_v` 等三个）、整数常量求值。验收程序是按元素类型选择 `memcpy` 或逐个移动的 `vector<T>`：`test/codegen/run-relocate.kn`。

- M4d：值作为模板参数（`template<typename T, size_t N>`），可以从实参推导。例子：`test/codegen/run-template-values.kn`。

- M4e：类模板的全特化（`template<> struct core::hash<Point> { ... };`），主模板可以只声明不定义。例子：`test/modules/specialize.kn`。

- M4f：函数模板可以重载，也可以和同名的普通函数并存（`test/codegen/run-template-overloads.kn`）；`operator()`（`test/codegen/run-call-operator.kn`）。

- M4g：concepts。`concept`、`requires` 表达式、`requires` 子句；约束不成立的函数模板不算候选，类模板报错并说明原因；三种简写（`template<Key K>`、`Key auto x`、参数表后面的 `requires`）和类模板成员函数的 `requires`；几个约束都成立时选要求更多的那个（`test/codegen/run-concepts.kn`）。

- M4h：类型别名 `using Id = uint64_t;` 和别名模板 `template<typename T> using Twin = pair<T, T>;`，模板实参可以穿过别名模板推导（`test/codegen/run-aliases.kn`）。
- M4i：别的模块调用不到的函数是内部链接，不用写 `static`；哪些调用得到由模块自己算出来（`test/modules/linkage.kn`）。
- M4j：`switch`（整数和 `char`）：不写 `break` 也没写 `[[fallthrough]]` 就报错，每个 case 是一个作用域（`test/codegen/run-switch.kn`）。
- M4k：`enum class`：独立的类型，和整数之间只有显式转换；没有 `default` 的 `switch` 必须覆盖所有名字（`test/codegen/run-enums.kn`）。
- M4l：枚举的其余部分：运算符函数（`operator|` 等）、做模板的值参数（`Tagged<Color::Red>`）、函数里和类里的枚举（`Token::Kind`）、`using enum`（`test/codegen/run-member-enums.kn`）。
- M4b：变参模板：类型包和值包、函数参数包、展开、`sizeof...`、fold 表达式（`test/codegen/run-variadic.kn`）；转发引用、`std::forward`、`make_unique`（`test/codegen/run-forwarding.kn`）；成员包 `Ts... elems;` 和包下标 `...[I]`，`tuple`（`test/codegen/run-tuple.kn`）。
- M5：`union`（`test/codegen/run-unions.kn`）；`implicit` 构造函数、转换运算符、`operator->`（`test/codegen/run-implicit.kn`、`run-conversion-operators.kn`）；标准库成为真正的模块，源码在 `lib/std/`，里面是用 Kern 写的 `optional` 和 `expected`（`test/codegen/run-optional-expected.kn`）；`try`（`test/codegen/run-try.kn`、`run-try-cleanup.kn`）。

- M5 补缺：命名空间作用域的 `constexpr` 常量（`test/codegen/run-constants.kn`，所以有了 `std::nullopt`）；`[[nodiscard]]`、`[[noreturn]]` 和编译器的第一种警告（`test/sema/nodiscard.kn`）；特殊成员函数上的 `requires`，`optional<int32_t>` 因此可平凡拷贝（`test/codegen/run-conditional-members.kn`）；类模板实参推导，`return std::unexpected{e};`（`test/codegen/run-class-deduction.kn`）；`std::panic`（`test/codegen/run-panic.kn`）。

- M6：`std::unique_ptr`、`std::make_unique`、`std::swap`、`std::exchange`（`test/codegen/run-unique-ptr.kn`）；为它们补上的默认模板实参（`run-default-template-args.kn`）、`[[no_unique_address]]`（`run-no-unique-address.kn`）、`nullptr_t`；range-for（`run-range-for.kn`）；`std::vector`（`run-std-vector.kn`，越界检查 `run-std-vector-checks.kn`，对元素的要求 `test/sema/std-vector.kn`）；字符串字面量和 `std::string_view`（`run-string-view.kn`）；`operator<=>`、`std::strong_ordering`（`run-compare.kn`，`test/sema/compare.kn`）；`std::string`（`run-std-string.kn`，越界检查 `run-std-string-checks.kn`）；`std::hash`、`std::pair`、`std::unordered_map`（`run-unordered-map.kn`，`test/sema/unordered-map.kn`）；边界检查的代价实测（`bench/bounds-checks/`，结果在 `docs/cpp-pain-log.md`）。

- M6b：成员函数模板，普通类和类模板里都能写，`auto` 参数的成员函数也是；`emplace_back`、`emplace`、`try_emplace`、`optional::emplace`（`test/codegen/run-member-templates.kn`、`run-std-emplace.kn`，`test/sema/member-templates.kn`，跨模块和增量 `test/modules/member-templates.kn`）。构造函数模板，用于创建、隐式转换、默认构造和 CTAD；`optional` 和 `expected` 有了转换构造函数，`return "abc";` 可以返回 `optional<string>`（`run-constructor-templates.kn`、`run-std-converting.kn`，`test/sema/constructor-templates.kn`，`test/modules/constructor-templates.kn`）。`std::initializer_list` 和 `T x = {a, b, c};`，`vector`、`string`、`unordered_map` 有了列表构造函数（`run-initializer-list.kn`、`run-initializer-list-rules.kn`，`test/sema/initializer-list.kn`）。`std::array<T, N>`（元素的存储由编译器提供，其余是普通类模板）和 `std::span<T>`（`run-std-array.kn`、`run-std-array-rules.kn`、`run-std-array-checks.kn`、`run-std-span.kn`，`test/sema/std-array.kn`、`std-span.kn`，`test/modules/std-array.kn`）。

- M7：返回类型推导 `auto f()`、`auto& f()`、`const auto& f()`（`test/codegen/run-deduced-return.kn`，`test/sema/deduced-return.kn`，跨模块 `test/modules/deduced-return.kn`）。lambda：按值、按引用、默认捕获、初始化捕获、`this` 和 `*this`、`mutable`、泛型 lambda；`[=]` 不隐式捕获 `this`，直接返回按引用捕获局部变量的 lambda 报错（`run-lambda.kn`、`run-lambda-generic.kn`，`test/sema/lambda.kn`，`test/modules/lambda.kn`）。函数指针：`using Fn = R(*)(Args...)`，函数名当值、按目标类型挑重载、经过指针调用、没有捕获的 lambda 转成函数指针，可以传给 C 的 `qsort`（`run-function-pointer.kn`，`test/sema/function-pointer.kn`，`test/kir/function-pointer.kn`，`test/modules/function-pointer.kn`）。类模板偏特化：`function<R(Args...)>`、`hash<T*>`、`List<T, Ts...>`，选最特化的一个，约束参与排序，选不出来报歧义；写在哪里的规则同全特化（`run-partial-specialization.kn`，`test/sema/partial-specialization.kn`，`test/modules/partial-specialize.kn`）。`std::function<R(Args...)>`：函数、lambda、函数对象，16 字节以内放在里面、更大的放堆上；顺带补上 `void`/引用做模板实参、`requires` 表达式的参数包、`return g();`（`run-function.kn`，`test/sema/function.kn`）。算法：照 `std::ranges` 传整个容器，`sort`（pdqsort）、`stable_sort`、`find`、`count_if`、`lower_bound`、`remove_if` 等，可以带比较和投影，条件不满足在调用处报错；顺带让参数和局部变量遮住同名的类型和模板（`run-algorithm.kn`，`test/sema/algorithm.kn`，`test/parse/local-hides-template.kn`）。`decltype(e)`，规则同 C++，类成员的类型和函数签名里也能调用模块里任何地方的函数（先挂起，函数都登记好再解析，绕回自己报错），写在参数后面的返回类型看得到参数和 `this`；`decltype(auto)`、`decltype(x){}` 造值、函数体里 `decltype([]{})`（`run-decltype.kn`、`run-decltype-order.kn`、`run-decltype-auto.kn`，`test/sema/decltype.kn`，`test/modules/decltype.kn`）；成员函数的 `&`/`&&` 引用限定（`run-ref-qualifiers.kn`，`test/sema/ref-qualifiers.kn`）；`optional`/`expected` 的 `transform`、`and_then`、`or_else`、`transform_error`，函数不合要求在调用处报错（`run-optional-monadic.kn`，`test/sema/optional-monadic.kn`）。
- 类的基础（M7 之后）：类里的别名 `using value_type = T;`，`C::value_type`、`typename T::value_type`；`std::remove_cvref_t` 等类型特征；标准库容器的成员类型（`run-member-alias.kn`，`test/sema/member-alias.kn`，`test/modules/decltype.kn`）。
- 嵌套类：类里的 `struct`/`class`/`union`，`Outer::Inner`，类模板里的 `Node`/`iterator` 每个实例各一份，可访问外层私有成员，类外定义 `Outer::Inner::f`（`run-nested-class.kn`，`test/sema/nested-class.kn`，`test/modules/nested-classes.kn`）。
- 静态成员：`static` 成员函数（`C::f()`、`o.f()`、函数指针、类外定义、模板），`static constexpr` 数据成员（`run-static-members.kn`，`test/sema/static-members.kn`，`test/modules/static-members.kn`）。
- `mutable` 数据成员：const 对象和 `const` 成员函数里也能改；含 `mutable` 成员的常量不放只读内存（`run-mutable.kn`，`test/sema/mutable.kn`）。
- `friend`：类里定义的友元函数（按实参和操作数找到，类模板每个实例一个）、命名空间函数、友元类、类模板的所有实例（`run-friends.kn`，`test/sema/friends.kn`，`test/modules/friends.kn`）。
- `constinit` 变量：命名空间作用域和 `static constinit` 数据成员，编译时算出第一个值，整个程序一个对象（`run-constinit.kn`，`test/sema/constinit.kn`，`test/modules/constinit.kn`）。
- 函数里的 `static` 局部变量：第一次执行到时初始化，线程安全（不依赖 C++ 运行库，用 pthread），初始化中又执行到自己时报错停止；初始值算得出来时不用守卫；程序退出时逆序析构；lambda 不捕获直接用（`run-static-locals.kn`、`run-static-local-threads.kn`，`test/sema/static-locals.kn`，`test/kir/static-locals.kn`，`test/modules/static-locals.kn`）。
- 默认参数：每次省略都在调用处重新求值，只写在第一个声明上，全有默认值的构造函数就是默认构造函数，模板实例用到才检查，跨模块可以用没导出的名字（`run-default-args.kn`，`test/sema/default-args.kn`，`test/modules/default-args.kn`）。
- `= delete`：任何函数都能删，参加重载决议、选中报错；删掉的移动构造不退回拷贝（`run-deleted-functions.kn`，`test/sema/deleted-functions.kn`）。委托构造 `T() : T{0} {}`，绕回自己报错（`run-delegating-constructors.kn`，`test/sema/delegating-constructors.kn`）。
- M8 继承和虚函数：public 基类，多重继承和 C++ 一样，每个基类都可以有数据（`struct Pipe : Resource, IReader, IWriter`，通过任何一个基类的指针调用、析构、`unique_ptr<IReader>` 释放都对；`test/codegen/run-interfaces.kn`、`run-multiple-bases.kn`）；同一个类出现多次时按 C++ 的规则报歧义（`test/sema/virtual-bases.kn`）；虚继承：菱形里共用一个虚基类，由整个对象的构造函数构造，构造期间的虚调用、拷贝、赋值、模板、跨模块都和 clang 输出一致（`run-virtual-bases*.kn`，`test/kir/virtual-bases.kn`，`test/modules/virtual-bases.kn`）；协变返回可以经过任何基类（`run-covariant.kn`）；类的布局和 clang 完全相同：表指针在偏移 0，主基类共用它，非 POD 基类末尾的填充放派生类的成员，空基类不占空间，`sizeof` 和各个偏移都一样（`run-layout.kn`、`run-layout-virtual.kn`）；基类成员可见、同名隐藏、protected 只能经派生类对象访问；`Base{...}` 写在初始化列表最前面，类模板基类只写模板名；`Derived*`/`Derived&` 隐式转成基类，近的基类优先；`static_cast` 向下转换（指针和引用）；`dynamic_cast<void*>`；按值切片报错，要切片写 `Base{d}`（`run-inheritance.kn`，`test/sema/inheritance.kn`，`test/parse/class-errors.kn`，`test/modules/inheritance.kn`）。虚函数：覆盖必须写 `override`，析构函数自动是虚的，抽象类不能有对象，构造/析构期间按当前类分派，`s.Shape::f()` 不经过虚函数表，`unique_ptr<Derived>` 转 `unique_ptr<Base>`（`run-virtual.kn`，`run-pure-virtual.kn`，`test/sema/virtual.kn`，`test/parse/virtual-errors.kn`，`test/kir/virtual.kn`，`test/modules/virtual.kn`）。
- 编译期执行 `constexpr` 函数（方案和进度见 `docs/constexpr-plan.md`）：语法和声明检查（`test/sema/constexpr-functions.kn`、`test/codegen/run-constexpr-functions.kn`）；KIR 解释器，`static_assert(fib(10) == 55)`、`std::array<int32_t, square(4)>`、常量和 `constinit` 的值、`case`、模板实参都能调用 `constexpr` 函数，报错带调用栈（`test/codegen/run-constexpr-eval.kn`，`test/sema/constexpr-eval-errors.kn`，跨模块和增量 `test/modules/constexpr.kn`）。

- M9 标准库补全（方案和进度见 `docs/std-plan.md`）：`consteval` 函数、`std::source_location`；`std::bit_cast` 和 `<bit>`；`to_chars`；`format`、`print`、`println`，格式串在编译期检查；`tuple`、`variant` 和 `visit`；`unordered_set`；`flat_map`、`flat_set` 和 multi 版本。和 libc++、libstdc++ 的速度对照在 `docs/spec.md` §4.5。

- 线程和原子操作（spec §11.1）：`std::atomic`、`std::thread`、`std::mutex`、`std::condition_variable`（`run-atomic.kn`、`run-threads.kn`，`test/sema/atomic-errors.kn`）。

还没有的：`= default` 的 `operator<=>`、转换运算符模板、`[[maybe_unused]]`/`[[deprecated]]`、`-Werror`。里程碑见 `docs/spec.md` §15。

接下来：整理代码结构（`docs/refactor-plan.md` 的 B 部分），然后对照 C++ 标准逐条审计（`docs/audit-plan.md`）。

## 目录

| 目录 | 内容 |
|---|---|
| `docs/` | 语言规范、`cpp-pain-log.md` |
| `src/basic/` | 各阶段共用的基础设施：报错（`DiagnosticEngine`）、token 种类表 |
| `src/lex/` | 词法分析器 |
| `src/ast/` | 语法树节点（`Decl`、`Stmt`、`Expr`、`TypeRepr`）、分配节点的 `ASTContext`、打印语法树的 `ASTDumper`、生成模块接口文本的 `Interface`、对象里每一份基类和最终覆盖函数的 `Subobjects` |
| `src/parse/` | 语法分析器：手写的递归下降，把 token 数组变成语法树 |
| `src/sema/` | 语义分析：名字查找、类型检查、隐式转换。只读语法树，把每个函数体变成一棵带类型的树 |
| `src/hir/` | 带类型的树：程序是什么意思。语义分析做出它，`src/lower/` 只读它。`kernc --dump-typed-ast` 打印它 |
| `src/kir/` | KIR：Kern 自己的中间表示，每个函数一个控制流图，语言自动做的事（析构、拷贝、转换）都是显式的指令。`kernc --dump-kir` 打印它 |
| `src/lower/` | 把检查过的函数体翻译成 KIR，一次一个函数，语义分析每检查完一个就调用它 |
| `src/codegen/` | 把 KIR 直译成 LLVM IR；优化和生成目标文件交给 LLVM |
| `lib/std/` | 标准库，用 Kern 写的普通模块（`import std;`）。编译器在自己旁边的 `lib/kern/std` 找它，构建目录里那是指向这里的链接；`--std-dir` 可以指到别处 |
| `src/driver/` | `kernc` 命令行入口；`Compilation` 按 import 加载模块树，判断哪些模块要重新编译 |
| `test/` | lit 测试，每个测试是一个 `.kn` 文件，用 `// RUN:` 和 `// CHECK:` 写在注释里 |

## 约定

- 编译器本身用 C++20 编写，和 LLVM 一样不用异常和 RTTI（`-fno-exceptions -fno-rtti`）。
- 每个功能都要配 lit 测试，包括报错信息。
