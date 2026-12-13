# Kern 语言规范 v0.2（草案）

> Kern 是工作代号，随时可改。源文件扩展名暂定 `.kn`。
> v0.2 按"路线 B"重写：语法和语义尽量贴近 C++，只在去掉历史包袱的地方偏离。

## 0. 总原则

**Kern 就是 C++，只是去掉了设计上的历史包袱。** 一段 Kern 代码，C++ 程序员应该一眼就能读懂。偏离 C++ 的地方只限于下面三类：

1. **C 兼容带来的包袱**：预处理器、头文件、C 数组退化、整数提升、隐式窄化、C 风格转换、声明符语法。
2. **C++ 自己已经打过补丁的地方**：只保留补丁之后的版本。比如有了 `enum class` 就不要 `enum`，有了 concepts 就不要 SFINAE，有了 `std::expected` 就不要异常。
3. **语法歧义**：歧义的写法**直接禁止**，而不是费力去消歧（§3.4、§13）。

除此之外的一切（构造函数、析构函数、拷贝和移动、`const`、成员函数、访问控制、模板、运算符重载、标准库的名字）都照 C++ 来。

**非目标：**

- 能编译现有的 C++ 代码，或者和 C++ 互操作（只支持 C ABI）。
- 内存安全保证。悬垂引用、use-after-free 和 C++ 一样是 UB。
- 跨编译器版本的稳定 ABI。

**怎么用这份文档：** 每一节都标出它和 C++ 的差别。实现过程中，凡是"去掉了某个包袱，结果发现非得把它请回来"的情况，都记到 `docs/cpp-pain-log.md`。

### 0.1 偏离 C++ 的完整清单

| 方面 | C++ | Kern | 节 |
|---|---|---|---|
| 代码组织 | 预处理器 + 头文件 + C++20 模块 | 只有模块，模块名 = 目录路径 = 命名空间 | §2 |
| 基本类型 | `int`/`long` 等宽度依赖平台，`int64_t` 在不同平台上是不同类型的 typedef | 只保留 `int32_t`、`uint8_t`、`size_t` 这类固定宽度的名字，并且都是内建类型；删掉 `int`/`long`/`short`/`unsigned` | §4.1 |
| 算术 | 整数提升、有符号/无符号混用、隐式窄化 | 没有提升；混合类型运算报错；只允许无损的隐式拓宽 | §4.2 |
| 有符号溢出 | UB | 补码回绕 | §4.2 |
| 数组 | C 数组，会退化成指针 | 只有 `std::array<T, N>`；标准容器的 `[]` 一律做边界检查，不检查要显式写 `unchecked(i)`，没有全局开关 | §4.5 |
| 转换 | C 风格转换，单参数构造函数默认可隐式转换 | 没有 C 风格转换；构造函数默认 explicit，要隐式转换须标 `implicit` | §4.3、§5.2 |
| 初始化 | `()`、`{}`、`=`，加上 `initializer_list` 的优先级规则 | `T x = e;`、`T x{args};`、`T x = {list};` 各管一件事 | §3.2 |
| 未初始化变量 | 允许 | 标量必须初始化 | §3.2 |
| 全局变量 | 动态初始化，初始化顺序问题（static initialization order fiasco） | 只允许常量初始化（`constinit`） | §3.3 |
| 特殊成员函数 | 自动生成规则复杂，有一部分已被弃用 | 声明了五个特殊成员中的任何一个，其余不再自动生成 | §5.4 |
| `switch` | 默认 fallthrough | 不写 `break` 又没写 `[[fallthrough]]` 就报错 | §7.3 |
| 条件 | 整数、指针可以隐式转成 bool | 条件必须是 `bool` | §7.1 |
| 求值顺序 | 部分未规定 | 全部从左到右 | §7.1 |
| 异常 | 有 | 没有，用 `std::expected` + `try` 表达式 | §9 |
| `new`/`delete` | 关键字 | 库函数（`std::construct_at` 等） | §11 |
| 模板 | SFINAE、模板模板参数 | 只用 concepts；全特化和类模板偏特化 | §8 |
| 继承 | private/protected 继承、RTTI | 多重继承和虚继承和 C++ 一样；`override` 必须写；有虚函数的类，析构函数自动是虚的 | §5.7 |
| RTTI | `typeid`、`dynamic_cast` | v0 没有；只有不需要 RTTI 的 `dynamic_cast<void*>` | §5.7 |
| 返回引用 | 可以返回局部变量或临时值的引用，得到悬垂引用 | 报错 | §4.4 |
| 运算符重载 | `!=` 可以单独重载，可以和 `==` 不一致；临时对象可以被赋值 | `!=` 永远是 `!(a == b)`，不能单独重载；赋值只能对左值做 | §5.6 |

---

## 1. 词法

- 源文件是 UTF-8。标识符只能用 ASCII。
- 注释：`//` 和 `/* */`，块注释**可以嵌套**。
- 没有三字符组、双字符组、续行符，也没有任何预处理指令。
- 数字字面量：`123`、`0x1F`、`0b1010`、`1'000'000`（和 C++14 一样用 `'` 做分隔符，必须夹在两个数字中间）、`1.5`、`.5`、`2.`、`1e-9`、`1.5f`。
- **没有八进制字面量**：带前导零的整数（`010`）是错误。在 C 和 C++ 里它等于 8。
- 整数字面量**没有后缀**：类型取上下文期望的类型，没有期望类型时整数默认 `int32_t`。二元运算里，字面量取另一个操作数的类型：`x + 1` 里的 `1` 和 `x` 同类型。`-128` 作为整体判断是否超出范围。浮点字面量默认 `double`，带 `f` 后缀的是 `float`。字面量超出目标类型的范围是编译错误。
- 字符字面量 `'a'` 的类型是 `char`（§4.1），里面只能有一个 ASCII 字符或一个转义。
- 转义序列：`\n`、`\t`、`\r`、`\0`、`\\`、`\'`、`\"`，以及两种十六进制转义：
  - `\xH`、`\xHH`：一到两位十六进制数字，和 C++ 的常见写法一样。C++ 规定 `\x` 会吃掉后面所有的十六进制数字，所以 `"\x41BC"` 在 C++ 里是一个超出范围的转义。Kern 遇到第三位数字直接报错，不给同一段文本另一种含义。
  - `\x{H...}`：C++23 的带花括号写法，没有上面的歧义，`"\x{41}BC"` 就是 `A` 后面跟着 `BC`。
- 字符串字面量 `"..."` 的类型是 `std::string_view`，没有末尾的 `\0`。`c"..."` 的类型是 `const char*`，带末尾 `\0`，用于 C 互操作。
  - 用 `"..."` 的文件要 `import std;`，否则报错并提示加上。编译器按名字找标准库里的 `string_view`，直接填它的两个成员（字符的地址、个数），不经过构造函数；所以 `constexpr std::string_view Name = "kern";` 可以写在命名空间作用域。
  - `"..."` 不会转换成 `const char*`：`puts("text")` 报错，提示写 `c"text"`。反方向可以，`string_view` 有一个 `implicit` 的构造函数接受 `const char*`（数到 `\0` 为止）。
  - 相邻的两个字面量不会拼接，C++ 会。

**相对 C++ 删掉的关键字：** `goto`、`register`、`volatile`、`typedef`、`throw`、`catch`、`noexcept`、`typeid`、`inline`、`explicit`、`new`、`int`、`long`、`short`、`signed`、`unsigned`、`wchar_t`、`char16_t`、`char32_t`、`char8_t`、`NULL`（本来就不是关键字，这里一并列出）。编译器遇到这些词会报错，并提示对应的 Kern 写法。完整的关键字表见 `src/basic/TokenKinds.def`。

`volatile` 的唯一正当用途是内存映射 I/O，改成内建函数 `std::volatile_load(p)` / `std::volatile_store(p, v)`。

**新增或改变含义的关键字：** `import`、`export`（§2）；`implicit`（§5.2）；`try`（含义变了，见 §9）。

---

## 2. 模块

### 2.1 模块 = 目录 = 命名空间

- 一个**模块**就是一个目录下的所有 `.kn` 文件，不递归进子目录。文件本身不写模块声明。
- 模块名由它相对包根的路径决定：`<root>/net/http/` 就是模块 `net.http`。
- **每个模块自动就是同名的命名空间**：模块 `net.http` 里的声明都在命名空间 `net::http` 里。包根目录本身是一个模块，对应全局命名空间，`main` 写在这里。
- **没有 `namespace` 声明**，但可以用 `namespace h = net::http;` 起别名。

C++ 对应：C++20 里模块名和命名空间是两套互不相干的东西，模块名也和文件路径无关，所以构建系统必须先扫描所有源文件，才能知道依赖关系（P1689）。Kern 把三者统一起来，编译器看到 `import` 就知道去哪个目录找。

### 2.2 import 与 export

```cpp
import std;
import net.http;

export int32_t fetch_status(std::string_view url) {
    auto resp = net::http::get(url);
    return resp.status();
}
```

- `import` 只能写在文件开头，只对当前文件生效。
- `export` 加在声明前面，表示导出给其他模块，写法和 C++20 一样。没有 `export` 的声明只在模块内可见。
- `export import a.b;` 表示把 `a.b` 转发导出，和 C++20 一样。
- `using net::http::get;` 可以在任何作用域使用。`using namespace` 只能用在函数体内部。
- 模块之间**不能有循环依赖**。
- 模块内的声明**与声明顺序无关**，不需要前向声明。

### 2.3 包

- **包**是一个带 `kern.toml` 的目录树，它的根目录就是包根。v0 只支持一个用户包，外加编译器自带的 `core` 和 `std`。
- `core` 里放语言本身依赖的东西：`std::expected`、`std::optional`、`std::move`、`std::forward`、类型 trait、目标平台信息。它对编译器总是可见。`std` 通过 `export import` 转发 `core` 的内容。
- `core` 是"模块 = 命名空间"规则的唯一例外：它的声明放在命名空间 `std` 里，这样用户只需要认识 `std::`。

### 2.4 编译模型

- 一个模块就是一个编译单元，编译器一次读入整个目录，生成一个目标文件。
- 编译器根据 import 图自己决定编译顺序和增量重编，不需要 CMake。
- 代价：改一个文件，整个模块都要重编。缓解办法是把模块拆小。

**按名字算依赖。** 一个模块依赖别的模块，是通过一个个名字：`geom::area`、`geom::Point`。编译器记下的就是这个粒度。

- **每个名字有一个哈希。** 模块检查完以后，它在命名空间作用域声明的每个名字（不管有没有导出）得到一个哈希，覆盖"用这个名字的代码可能依赖的全部东西"：
  - 这个名字自己的声明：同名的所有函数的签名（调用时要在它们中间做重载决议）；或者类的完整定义，去掉成员函数的函数体；或者模板的全文，包括函数体，因为模板的代码是在使用它的模块里生成的。
  - 声明里提到的类，不管有没有导出，一直追下去。`export Token make();` 的调用方要知道 `Token` 多大、有没有析构函数，即使它写不出 `Token` 这个名字。
  - 类的默认成员初始值用到的名字。`int32_t n = seed();` 是在创建对象的那个模块里求值的，所以 `seed` 的签名算在这个类里。
  - 追到别的模块的名字时，算进去的是那个名字在那个模块里的哈希。`mid::Box` 里有一个 `base::Vec` 成员，`Box` 的哈希就包含 `base::Vec` 的哈希；用 `Box` 的模块没有 import `base`，`Vec` 的布局变了它照样会重编。
- **每个模块记下自己用了哪些名字。** 语义分析每次到某个模块的命名空间作用域去查一个名字，就记一笔（模块，名字）。Kern 里不带限定的名字只在本模块里找，没有 `using`，没有 ADL，所以"代码依赖哪些外部名字"恰好就是这些查找，不会漏。唯一按实参找的是类里定义的友元函数（§5.1），它写在类里，属于类的接口，用到这个类就已经依赖它了。查了但没找到的也记，哈希记为"没有"：以后有人声明了这个名字，也算变化。
- **模板实例化出来的代码有自己的一份记录。** `vector<int32_t>::push` 的函数体查了哪些名字，记在这个实例化函数上，不记在碰巧第一个检查它的模块上。一个模块的依赖是它自己的记录，加上它用到的所有实例化的记录。所以模板函数体里调用了本模块一个不导出的函数，这个函数的签名变了，重编的是用到这个实例化的模块，别的不动。

- **`constexpr` 函数的名字有两个哈希。** 名字自己的哈希只有签名，和别的函数一样；另一个是 `run:名字`，覆盖 `constexpr` 函数的函数体（类就是所有 `constexpr` 成员函数的函数体，包括写在类外面的和嵌套类的），以及这些函数体查过的名字，本模块的名字也算。函数体查过什么，单独记在这个函数上（同时也记进模块）。解释器每执行到一个函数，就给正在编译的代码记一笔 `run:名字`。所以只在运行时调用它的模块只依赖签名，在编译期执行过它的模块还依赖函数体。函数体读到的常量也是这样连上的：它是函数体查过的名字，常量的哈希包含它的初始值，初始值又执行了函数的话，还有那些函数的 `run:` 哈希。

**一个模块需要重新编译，当且仅当它自己的源码变了，或者它用到的某个外部名字的哈希变了。** 所以：

| 改动 | 重编 |
|---|---|
| 改函数体 | 只有这个模块（-O1 及以上，把这个函数内联过去的模块还要重新生成代码，但不重新解析和检查，见 §15 的 ThinLTO） |
| 加一个函数、加一个类（原来没有这个名字） | 只有这个模块 |
| 改一个函数的签名，或者给它加一个重载 | 这个模块，加上用到这个名字的模块 |
| 改一个类的成员 | 这个模块，加上直接或间接用到这个类的模块 |
| 改模板的函数体 | 这个模块，加上用到这个模板的模块 |
| 改 `constexpr` 函数的函数体，或者它用到的东西 | 这个模块，加上在编译期执行过它的模块（§10） |

clang 的头文件模型是文件粒度：改一个头文件，包含它的所有文件都重编。C++20 模块是模块粒度：接口单元变了，import 它的都重编。这里是名字粒度，做法接近 Rust 的增量编译和 Swift 的细粒度依赖，区别是 Kern 的名字查找规则简单，记录"查了什么"就够了，不需要把编译器改写成查询系统。

**构建缓存。** 缓存放在包根下的 `.kern/` 里，每个优化级别一个子目录，每个模块三个文件：

| 文件 | 内容 |
|---|---|
| `geom.o` | 目标文件。-O1 及以上是 `geom.bc`，给 ThinLTO 读的 LLVM bitcode，最后的目标文件在子目录 `lto/` 里（§15） |
| `geom.stamp` | 生成这个目标文件时的情况：编译器的版本、源码的哈希、import 了哪些模块、用到的每个外部名字当时的哈希、自己每个名字的哈希 |
| `geom.kni` | 给人看的：每个名字的哈希、声明、它还牵连到哪些名字。编译器不读它 |

构建时从根模块开始，对每个模块：

1. 读入源文件，算哈希，和 stamp 比。
2. 一样的话，再看 stamp 里记的每个外部名字，现在的哈希是不是还和当时一样（那个模块如果也是最新的，它的名字的哈希直接从它的 stamp 里读）。都一样，这个模块就是**最新的**：不解析，直接用缓存里的目标文件。
3. 否则从源码编译。它 import 的模块如果是最新的，这时才解析，而且**只读声明、跳过函数体**。

所以什么都没改的时候，编译器只是把源文件读一遍算哈希，然后链接。

**和原来设想的区别。** 原计划是把接口存成二进制的 `.kni`，下次直接读它，不再碰源码。现在没有这样做：最新的模块需要它的声明时，还是从源码读，只是跳过函数体。理由：

- 不需要序列化格式。AST 每加一种节点，不用同步改读写两边的代码。
- 报错位置永远指向源码。`note: 'Hidden' is declared here` 不会指到一个生成的文件里。
- 不导出的名字还在，所以"这个名字存在但没有导出"这种报错，冷构建和热构建是一样的。
- 模板的函数体要给 import 它的模块用。从源码读的话，只要不跳过模板的函数体就行，不需要另一种存储形式（M4a 就是这样做的，见 §8.6）。

代价：

- 重编一个模块时，它依赖的所有模块（传递闭包）的源码都要重新做词法分析。词法分析很快，但它和依赖的代码量成正比，而读二进制接口只和声明的数量成正比。代码量很大以后可能要补一个二进制缓存。
- 没有源码就不能用一个库。v0 只支持一个用户包，这不是问题。

**哈希是保守的**：声明的部分直接截取源码，所以改声明里的注释、给参数改名、改构造函数的成员初始化列表，都会被当成变了。多重编不会出错，少重编才会。另外两处还是粗的：给一个名字加重载，所有用这个名字的模块都重编，哪怕它们的调用选中的还是原来那个函数；类是一个整体，加一个没人调用的成员函数，用到这个类的模块也都重编。反过来，返回类型要推导的成员函数（`auto f()`）的函数体算在类的哈希里，因为调用方要从它得到返回类型。

### 2.5 预处理器的替代品

| C++ 里用预处理器做的事 | Kern |
|---|---|
| `#include`、include guard | `import` |
| `#define N 16` | `constexpr size_t N = 16;` |
| 函数式宏 | 函数模板，由编译器决定是否内联 |
| `#ifdef _WIN32` | 函数体里写 `if constexpr (std::target::os == std::os::macos)`。v0 不支持按平台切换整个声明 |
| `__FILE__`、`__LINE__` | `std::source_location`（C++20），作为默认实参或默认成员初始值时是使用处的位置（§10） |
| `assert` 宏 | 内建的 `assert(cond)`，自动带上源码位置 |
| X-macro | 等以后有了反射再说 |

### 2.6 目前实现到哪里（M3a、M3b、M4a）

语言这一侧的规则以这里为准：

- **名字查找**。不带限定的名字只在当前模块里找，包括根模块的名字：子模块里写 `helper()` 找不到根模块的 `helper`。其他模块的名字必须写全，`geom::area(p)`、`geom::Point p;`，而且当前文件要 `import geom;`。用全名指当前模块自己的名字不需要 import。
- **import 是按文件算的**。同一个模块的 `a.kn` import 了 `geom`，`b.kn` 里用 `geom::` 还是要自己再写一遍。
- **export**。类和函数前面可以加 `export`。别的模块用到没有导出的名字时，报的是 "'lib::hidden' is not exported"，而不是 "找不到"。类外定义的成员函数不能写 `export`，它跟着类走。导出一个类就导出了它的全部成员，成员的可见性由 `public`/`private` 决定。
- **重载**。`geom::area(x)` 只在 `geom` 导出的 `area` 里做重载决议，没有 ADL（§6）。运算符是例外，它没有地方写 `geom::`，按操作数找，见 §5.6。类里定义的友元函数也按实参找，和 C++ 一样（§5.1）。
- **构建缓存**（§2.4）。只在生成可执行文件时使用；`-c`、`--emit-llvm`、`--dump-*` 总是从源码处理所有模块。`--no-cache` 关掉，`--cache-dir <目录>` 换位置，`-v` 打印每个模块是重新编译了还是直接用了缓存。给的是单个文件时，根模块不进缓存（一个目录里可以有很多这样的文件），它 import 的模块照常缓存。
- **输入方式**。`kernc dir` 把 `dir` 当包根，根模块是 `dir/*.kn`；`kernc file.kn` 把 `file.kn` 所在目录当包根，但根模块只有这一个文件（这样一个目录里可以放很多互不相干的单文件程序）。两种方式下 `import a.b;` 都去 `<包根>/a/b/` 找。
- **模板**。模板前面可以加 `export`，别的模块写 `ds::Box<int32_t>`、`ds::twice(x)` 来用。模板在使用它的模块里实例化，但函数体里的名字按模板所在模块的含义查找，所以模板可以调用自己模块里没有导出的函数。导出的模板整个进接口：改它的函数体，import 它的模块都要重编（`test/modules/templates.kn`）。一个模块只要导出了模板，它的全部声明都算进接口，因为模板的函数体可能用到其中任何一个。
- **诊断**。import 的目录不存在、目录里没有 `.kn` 文件、模块循环依赖（报出完整的环：`a -> b -> c -> a`）、import 自己、import 不在文件开头，都有专门的报错。

还没有做的：

- 标准库目前只有 `optional` 和 `expected`（§9）。`std::move`、`std::forward`、§11 的四个内存函数和几个类型 trait 仍然是解析器认识的内建名字，不写 `import std;` 也能用；别的 `std::` 名字都要先 `import std;`。
- `export import`、`namespace h = net::http;`、`using`：解析器认得，报 "not implemented yet"。
- `kern.toml`：还不需要，包根由命令行参数决定。
- 链接结果的缓存：还没有做。

### 2.7 链接（M4i）

别的模块调用不到的函数是内部链接：符号留在本模块的目标文件里，优化器可以把每个调用都内联掉，然后把函数删掉。C++ 里要写 `static` 或者匿名命名空间才有这个效果（C++20 模块里不导出的函数是"模块链接"，符号仍然对外可见）；Kern 里不写 `export` 就是。

别的模块调用一个函数只有两条路：按名字调用，这需要 `export`；或者编译了一段本模块写的代码，那段代码里调用了它。第二种代码只有两类：模板（在使用它的模块里实例化），和默认成员初始值（在创建对象的模块里求值）。隐式生成的构造、拷贝、析构没有函数体，是在使用的地方按成员展开的，所以"拿得到某个类的对象"也算一条路。

规则由模块自己算出来，不看谁用了它。原因是增量编译：没有变化的模块不会重新处理，它的目标文件不能取决于别的模块今天有没有实例化某个模板。

- **留外部链接的函数**：`main`、`extern "C"`、导出的函数；名字在本模块的某个模板或默认成员初始值里出现过的函数。
- **够得着的类**：导出的类、特化、名字在上面那些代码里出现过的类、导出的（或名字出现过的）别名指向的类；再加上从这些出发能到的类：够得着的类的字段类型、它的成员函数的签名、留外部链接的函数的签名，指针、引用、模板实参都往里看。够得着的类的成员函数全部留外部链接。
- 其余的都是内部链接。根模块没有人 import，所以它的模板和初始值不算，除了 `main` 和写了 `export` 的函数以外都是内部链接。
- 由模板实例化出来的函数不变，仍然是每个用到的模块一份、链接器留一份（§8.1）。

```cpp
int32_t helper(int32_t x) { return x * 2; }            // 内部：只有 api 调用
export int32_t api(int32_t x) { return helper(x) + 1; }

int32_t bump(int32_t x) { return x + 1; }              // 外部：模板体里写了 bump
export template<typename T> T bumped(T x) { return bump(x); }

struct Part { ~Part(); };
struct Hidden { Part part; int32_t get() const; };     // 外部：make 返回它
Hidden make(int32_t id);                               // 外部：模板体里写了 make
export template<typename T> int32_t run(T id) { auto h = make(id); return h.get(); }
// Part::~Part 也是外部：实例化 run 的模块销毁 h 时直接调用它
```

"名字出现过"是按记号算的，不是按语义：模板里一个叫 `count` 的局部变量会让本模块叫 `count` 的函数留外部链接。这样做是因为模板体在定义的地方不做名字查找（查到哪个重载取决于实参），而按记号算不会漏。代价只是少数函数本可以内部却留了外部。运算符函数在用的地方没有名字（写的是 `+`），所以只要模块里有模板或默认成员初始值，没导出的非成员运算符函数就全部留外部链接，这一条比需要的粗。

规则算错的后果是链接时找不到符号。驱动程序在生成每个模块的代码之前检查一遍：如果要调用别的模块的内部链接函数，直接报内部错误并说出是哪个函数、哪两个模块，不留给链接器。

测量（`test/codegen/run-*.kn` 全部 27 个程序，`-O2`）：优化后留下的函数从 164 个降到 27 个，机器码从 15108 字节降到 9872 字节。这些都是单文件程序，除 `main` 外全是内部链接，属于最有利的情况；多模块的测试输入里是 48 个降到 41 个。编译时间没有测。

测试：`test/modules/linkage.kn`。

---

## 3. 声明

### 3.1 写法：和 C++ 一样，类型在前

```cpp
int32_t add(int32_t a, int32_t b) { return a + b; }
auto mul(int32_t a, int32_t b) -> int32_t { return a * b; }

int32_t n = 10;
const auto& name = person.name();
constexpr size_t N = 16;
```

为了让解析简单，有几条限制：

- **一条声明只声明一个名字**。`int32_t a = 1, b = 2;` 和 `int32_t a, *b;` 都不允许，所以 `*` 和 `&` 总是属于类型。
- **不能把声明符括起来**，比如 `int32_t (x) = 1;` 和 `T(x);`。所以 `T(x);` 总是表达式。
- **函数指针类型只能用 `using` 起别名**：`using Callback = void(*)(int32_t);`。不能直接写在变量或参数声明里。函数类型 `R(Args...)` 还可以做模板实参（`std::function<int32_t(int32_t)>`）。见 §4.3。
- C 风格的数组声明符 `int32_t a[10];` 不存在，用 `std::array<int32_t, 10>`（§4.5）。

### 3.2 初始化：三种写法，各管一件事

```cpp
auto s = std::string("hi");         // ① 用一个表达式初始化（拷贝或移动）
std::string t{"hi"};                // ② 直接调用构造函数
std::vector<int32_t> v = {1, 2, 3};     // ③ 列表初始化
Point p{.x = 1.0, .y = 2.0};        // ② 聚合类型用指定初始化
```

- ① `T x = expr;`：拷贝或移动初始化。如果 `expr` 的类型不是 `T`，只允许无损拓宽（§4.2）和 `implicit` 构造函数（§5.2）这两种转换。
- ② `T x{args...};`：直接调用构造函数。**不会**优先匹配 `initializer_list`，所以 `std::vector<int32_t> v{10};` 就是"10 个元素"。没有用户构造函数的聚合类型可以按位置初始化，也可以用 C++20 的指定初始化。
- ③ `T x = {elems...};`：只会匹配接受 `std::initializer_list<E>` 的构造函数，以及 `std::array<T, N>`（给它的元素赋初值，见 §4.5）。
- **`T x(args);` 这种写法不存在**，所以没有 most vexing parse。
- `auto x = {1, 2};` 和 `auto x{1};` 不允许，避免 C++ 里推导出 `initializer_list` 的意外。

**③ 的细节（M6b）。**

```cpp
std::vector<std::string> names = {"ab", "cde"};
std::unordered_map<std::string, int32_t> m = {{"a", 1}, {"b", 2}};
std::vector w = {1.5, 2.5};                    // vector<double>
struct Bag { std::vector<int32_t> items = {4, 5, 6}; };
```

- 写在声明的 `=` 后面：局部变量和成员的默认值。类型由声明给出；`T` 必须有且只有用这种方式能选中的一个接受 `std::initializer_list<E>` 的构造函数（按值、`const&` 或 `&&` 接受）。没有就报错，并提示用 `x{...}` 调用别的构造函数或给聚合的成员赋值。`Point p = {1, 2};` 在 C++ 里是聚合初始化，在 Kern 里是错误，因为 ③ 只管列表。
- 有几个列表构造函数时，和 C++ 一样，列表对一个构造函数有多合适，取决于最不合适的那个元素对元素类型有多合适；一样合适就报二义。
- 每个元素按 `E e = 元素;` 创建（所以只有 §4.2 的无损转换和 `implicit` 构造函数）。元素本身写成 `{...}` 时是 `E{...}`：`{{"a", 1}, {"b", 2}}` 里每个 `{...}` 是一个 `pair<const string, int32_t>{...}`。
- `std::initializer_list<E>`（`lib/std/initializer_list.kn`）和 C++ 一样：只有 `size()`、`begin()`、`end()`，元素是 `const`，拷贝列表不拷贝元素。所以列表构造函数**拷贝**元素：`vector<string> v = {"ab"}` 先造一个 `string`，再拷进 vector；只能移动的类型（`unique_ptr`）不能这样放进容器。考虑过让元素可以移走（后备数组是编译器的临时对象），没有采用：列表是视图，同一组元素可能被两个构造函数先后读到，前一个移走以后后一个读到的是空值，不报错；C++ 让元素是 `const` 正是为了这个。
- 元素放在栈上的一个数组里，和别的临时对象一样在完整表达式结束时析构，最后一个先析构。声明成 `std::initializer_list<E> l = {...};`（或 `const std::initializer_list<E>&`）的变量让数组活到变量的作用域结束，和 C++ 一样。成员的类型是 `std::initializer_list` 时不能用 `= {...}` 给默认值：对象造好时元素已经没了。C++ 允许写，结果是悬空。元素里的 `try` 提前返回时，已经造好的元素会析构。
- 类模板实参推导：`std::vector w = {1.5, 2.5};` 从元素推出列表构造函数里的 `T`，元素的类型必须一致。元素写成 `{...}` 时推不出来。
- 和 C++ 不同：C++ 让编译器可以把全是常量的数组放进只读数据段；Kern 现在总是在栈上造。`T x = {};` 在 C++ 里优先调用默认构造函数，在 Kern 里调用列表构造函数，传一个空列表（对标准库的容器结果一样）。`{...}` 不能写在函数实参、`return` 和赋值里（C++ 可以，比如 `f({1, 2})`）。列表构造函数不能是构造函数模板。

**必须初始化：** 标量（整数、浮点、bool、char、指针、枚举）声明时必须有初始值。类类型可以不写初始值，此时调用默认构造函数；如果没有默认构造函数就报错。

C++ 对应：C++26 把读取未初始化变量改成了"错误行为"（erroneous behavior），Kern 更进一步，在编译期直接禁止。

### 3.3 全局变量

- 命名空间作用域的变量必须是 `constexpr`，或者是用常量初始化的 `constinit` 变量（C++20）。
- 需要在运行时初始化的全局状态，用函数内的 `static` 局部变量（初始化是线程安全的，和 C++ 一样），或者在 `main` 里创建后显式传递。

C++ 对应：这样一来，不同翻译单元之间全局变量初始化顺序不确定的问题（static initialization order fiasco）就不存在了。

**目前实现到哪里。** `constexpr` 常量、`constinit` 变量和函数里的 `static` 局部变量都有；类的 `static constexpr`、`static constinit` 数据成员和前两种是一回事（§5.1）。不写 `constexpr` 或 `constinit` 的 `int32_t x = 0;` 报错并说明该写哪个。

- 常量是只读数据段里的一个对象：有地址（`&Origin` 是 `const Point*`），可以绑到 `const T&` 上，不能修改。
- 值在编译时算出来，可以调用 `constexpr` 函数（§10）：`constexpr Point Q = make(5);`、`constexpr double Half = 1.0 / 2.0;`。结果可以是整数、`bool`、`char`、枚举、浮点数、`nullptr`、函数指针（§3.1）、lambda 的闭包对象（§6.1），以及**任意的类**，它的每个成员又是这些值，没写的成员取默认值或者零。类可以有 `constexpr` 构造函数，可以有虚函数（常量的数据里就是指向虚函数表的指针，`const Shape& r = Sq;` 调用的是 `Sq` 的函数）和虚基类。
- 值也可以是**地址**，只要指向的对象和程序活得一样长：别的常量和它们的成员、基类部分（包括自己：`constexpr Node n{1, &n};`，两个常量也可以互相指）、`constinit` 变量（`constexpr int32_t* p = &hits;`，能改的是变量，不是这个地址）、函数里的 `static` 变量、字符串字面量里的任一位置（`c"hello" + 1`），也可以是对象末尾之后的地址。指向局部变量的地址不行，报错并提示加 `static`。
- **需要析构的类也可以做常量**，和 C++ 一样（[expr.const] 的 constant destruction）：编译器算出值以后，接着在编译时把它析构一次。析构函数要是 `constexpr` 的；析构时改常量、调用不是 `constexpr` 的函数、留下没释放的内存，都报错（"destroying it while compiling ..."）。程序运行时从不析构常量，函数里的 `constexpr` 局部变量也一样，和 clang、gcc 一样。
- 还不支持的结果：`std::optional` 这类库里的类（库函数还没标 `constexpr`，见 `docs/constexpr-plan.md` 第 4 步）。
- 常量之间可以互相引用，**和声明的先后无关**，也可以跨模块（`cfg::Count`，要 `export`）。编译器在第一次用到一个常量时才去算它；算的过程中又要用到自己，就报"依赖自身"。
- 整数类的常量可以用在一切需要常量的地方：模板实参、`static_assert`、`case`、别的常量的初始值。
- **引用**也可以是 `constexpr` 或 `constinit`，在命名空间作用域、类里、函数里的 `static`，和 C++ 一样：`constexpr const Pair& RP = P;`、`constexpr const int32_t& RB = P.b;`、`constinit int32_t& RG = hits;`。它的值是所绑对象的地址，规则和上面的地址一样；数据段里放的就是这个地址。
  - 绑到临时对象上（`constexpr const int32_t& RT = 5;`）时，临时对象活到程序结束，放在数据段里（符号是引用的符号加 `.temp`）。整个绑到 `const T&` 上的临时对象是 `const` 的，它的值也是常量，`static_assert(RT == 5)` 可以读；经由成员绑定的（`= Pair{7, 8}.b`）不是 `const`，只有地址是常量，读它报错，和 C++ 一样（[expr.const] 的 "usable in constant expressions"，clang、gcc 都报）。`constexpr` 引用绑到临时对象上时必须是 `const T&`。
  - 函数里不是 `static` 的 `constexpr` 引用可以绑到和程序活得一样长的对象上，不能绑到临时对象上：每次执行都是一个新的临时对象，clang 也报错。程序运行时它和普通引用一样绑定。
- 实现：每个用到常量的模块都在自己的目标文件里放一份（LLVM 的 `linkonce_odr constant`），链接器留一份。用到常量的模块依赖它的声明：改了值，这些模块重编，没用到的不动（`test/modules/constants.kn`）。

**`constinit` 变量。**

```cpp
constinit int32_t hits = 0;              // 可以改的全局变量
export constinit Stats stats{};          // 别的模块用 geo::stats
class Log { public: static constinit int32_t lines = 0; };
```

- 第一个值的规则和常量完全一样：编译时算出来，能写的值也一样。程序开始时它就已经是这个值，`main` 之前不运行任何代码，没有初始化顺序问题。必须有初始值，`constinit int32_t x{};` 是零。
- 它是变量，不是常量，和 C++ 一样：类型不带 `const`，可以赋值、取地址、绑到 `T&` 上；**不能用在需要常量的地方**（`constexpr` 的初始值、`static_assert`、模板实参、另一个 `constinit` 的初始值），报错时指出是哪个 `constinit` 变量。在常量里可以用它的地址，可以在它上面调用不读它的成员函数（`g.capacity()`），读它、写它、通过它调用虚函数报错，和 C++ 一样（§10）。编译器也不会把它当成已知值折叠，每次都从内存读。
- 整个程序只有一个对象：每个用到它的模块都放一份（`linkonce_odr global`，可写的数据段），链接器留一份，和 C++ 的 `inline` 变量一样。几个模块改的是同一个对象（`test/modules/constinit.kn`）。改了初始值，用到它的模块重编。
- 不能用在普通的局部变量（函数里要写 `static constinit`，见下面）、非静态数据成员、函数上，`constexpr constinit` 也不行，都报错并说明。
- 没有加锁：多个线程同时改它是数据竞争，和 C++ 一样。
- **需要析构的类可以是 `constinit` 变量**，和 C++ 一样：它不在编译时析构，而在程序退出时（`main` 返回或调用 `exit` 之后）析构；`constinit` 引用绑定的、需要析构的临时对象也是。`std::panic` 不析构（§16 第 7 条）。顺序：
  - 函数里的 `static` 变量先析构：它们在 `main` 开始之后才构造。
  - 一个模块的变量在它 import 的模块的变量之前析构；每个模块只登记一次，不管被几个模块 import。
  - 同一个模块里，一个变量在它的值指向的变量之前析构（经由任意多个别的常量间接指向的也算）；此外按写的顺序，后写的先析构。
  - 类模板实例的 `static` 成员整个程序析构一次，和用到它的第一个模块（import 得最深的那个）一起，在这个模块自己的变量之后。
  - 和 C++ 的差别：C++ 里不同翻译单元之间的顺序不确定，同一个翻译单元里严格按声明的逆序，不看谁指向谁。`constinit Loud First{"first", &Second};` 写在 `Second` 前面，gcc 先析构 `Second`，`First` 的析构函数再用它就是在用已经结束的对象；Kern 先析构 `First`。模板 `static` 成员的顺序 C++ 不规定，gcc 先析构它。另外，clang 23 还不支持 `constinit` 引用绑到需要析构的临时对象上（"not yet supported"），gcc 和 Kern 支持。
  - 实现：KIR 里每个变量的析构是一个退出函数，和 `static` 局部变量的一样（`global` 指令带 `temporary` 标记时指引用绑定的临时对象）。后端给每个模块生成一个登记函数（`_KN<模块>_.exit`，根模块是 `_K.exit`）：一个标志保证只执行一次，先调用它 import 的模块的登记函数，再用 `atexit` 按上面的顺序登记自己的变量；`main` 一开始调用根模块的。每个模块都有登记函数，哪怕是空的，所以缓存里的目标文件和重新编译的可以混用。模板 `static` 成员由每个用到它的模块登记，一个 `linkonce_odr` 的标志（`<符号>.registered`）保证只登记一次（`test/codegen/run-constinit-exit.kn`、`test/modules/constinit-exit.kn`）。

**函数里的 `static` 局部变量。**

```cpp
const Config& config() {
    static Config c = load_config();   // 第一次执行到这里时初始化
    return c;
}
```

- 整个程序只有一个对象，函数模板的每个实例各有一个。第一次执行到声明时初始化，初始值可以用参数、可以调用函数，所以 `main` 之前仍然不运行任何代码。
- 初始化是线程安全的，和 C++ 一样：几个线程同时第一次执行到这里，只有一个线程执行初始值，别的线程等它做完再往下走，看到的是初始化好的对象。初始化好以后，每次经过声明只多一次原子读（acquire）和一次比较。
- 还没初始化完又执行到同一个声明（初始值直接或间接调用了这个函数自己），程序打印 `kern: a static local variable is used in its own initialization` 后停止。C++ 里这是未定义行为，常见的运行库在这里一直等下去，程序卡死。
- 初始值是编译器算得出来的值（规则和 `constinit` 一样）时，程序开始时它就已经是这个值，声明处什么都不做，也没有守卫变量。`static constinit` 要求必须这样，算不出来报错。`static const` 和 `static constexpr` 的这种值放在只读数据段。
- 需要析构的对象在程序退出时（`main` 返回之后）析构，按构造完成的逆序，用 C 库的 `atexit` 登记，和 C++ 一样。`std::panic` 直接终止程序，不析构（§16 第 7 条）。`static constexpr` 的对象不析构：它在编译时已经析构过（§3.3）。
- 引用也可以：`static T& r = x;` 第一次执行到时绑定，存的是地址；绑定到临时对象（`static const T& r = T{1};`）时，临时对象活到程序结束。`static constexpr` 和 `static constinit` 的引用在程序开始时就已绑好（常量引用，见上），没有守卫。
- lambda 用外层函数的 `static` 变量不用捕获，和 C++ 一样；写进捕获列表报错。返回它的引用不报错，因为函数返回后它还在；`return x;` 是拷贝，不会被当成 `std::move(x)`。
- `for (static int32_t i = 0; ...)` 可以写，和 C++ 一样；范围 for 的变量不能是 `static`。
- 实现：对象和守卫变量都是全局变量。守卫是一个指针宽度的整数：0 是还没初始化，1 是初始化好了，别的值是正在初始化它的线程。符号名是函数的符号、变量在函数里的序号和名字（`_KZ4mainE0_4temp`，守卫是后面加 `.guard`）。只有本模块调用得到的函数（§2.7），它们是内部链接；函数模板的实例、lambda 和别的模块调用得到的函数里的是 `linkonce_odr`，每个用到的模块放一份，链接器留一份，几个模块用的是同一个对象（`test/modules/static-locals.kn`）。
- 慢路径不用 C++ 运行库的 `__cxa_guard_acquire`，因为 Kern 程序不链接 C++ 运行库。每个目标文件里放一份 `linkonce_odr` 的 `__kern_static_begin` 和 `__kern_static_done`，用整个程序共用的一个 pthread 互斥量和一个条件变量，做法和 libc++abi 一样；锁只在初始化期间用。在 KIR 里是 `static`、`static.begin`、`static.done`、`atexit` 四条指令，析构放在函数附带的"退出函数"里（`test/kir/static-locals.kn`）。
- 还没有：`static std::initializer_list`（元素在函数的栈上，活不到程序结束，报错）。不写 `constexpr`、`constinit` 的引用总是在第一次执行到时绑定，哪怕它绑定的是全局对象；C++ 编译器会把这种情况做成静态初始化，Kern 这里多一次守卫检查。

### 3.4 解析方式

C++ 的文法有歧义，不是任何固定 k 的 LL(k)。Kern 接受这一点，和 clang 一样，**解析器边解析边查符号表**：

1. **预扫描**：先扫一遍本模块所有文件的顶层声明，记下哪些名字是类型、哪些是模板；import 进来的模块在这之前已经加载完，它有哪些类型是已知的。
2. **正式解析**：遇到 `a * b;` 或 `a < b > c` 这类写法，查 `a` 是不是类型或模板，再决定怎么解析。
3. 依赖名字的类型和 C++ 一样，必须写 `typename`。`template` 消歧义可以写但不需要：成员后面的 `<`（`o.f<T>(x)`）也按名字判断，`f` 是某个看得见的模板的名字就是模板实参（§8.6 末尾）。
4. **参数和局部变量遮住同名的类型和模板**，和 C++ 一样：函数有个参数叫 `count`，`count < n` 就是比较，哪怕 `std::count` 是看得见的函数模板；有个局部变量叫 `less`，`less(a, b)` 调用的是这个变量，不是创建 `std::less`。解析器记着当前作用域里的参数和局部变量名，出了作用域就忘掉。类的数据成员还没有这样处理：成员和某个模板同名时，成员函数里的 `name < x` 仍然当成模板实参，要写 `this->name < x`。

再加上 §3.1 的限制，C++ 里最麻烦的那几种歧义（most vexing parse、`T(x);`、C 风格转换 `(T)x` 和 `(a) - b`）都不存在了。剩下的情况要靠试探解析处理，可以参考 clang 的 `lib/Parse/ParseTentative.cpp`。

---

## 4. 类型

### 4.1 基本类型

只保留 C++ 里宽度固定的那些名字（`<cstdint>` 的名字加上 `float`/`double`/`bool`/`char`），宽度依赖平台的类型全部删掉：

| 类型 | 宽度 | 和 C++ 的差别 |
|---|---|---|
| `int8_t` `int16_t` `int32_t` `int64_t` | 8/16/32/64 位有符号 | 是内建类型，不是 typedef |
| `uint8_t` `uint16_t` `uint32_t` `uint64_t` | 8/16/32/64 位无符号 | 是内建类型，不是 typedef |
| `size_t` `ptrdiff_t` | 指针宽度 | 是内建类型，不需要 import |
| `float` `double` | IEEE 754 的 32/64 位 | C++ 不保证是 IEEE 754，Kern 保证 |
| `bool` | 1 字节 | 一样 |
| `char` | 8 位，一个 UTF-8 编码单元 | 和 `int8_t`、`uint8_t` 都不是同一个类型，没有符号问题 |
| `void` | — | 一样 |
| `nullptr_t` | 指针宽度 | `nullptr` 的类型。是内建类型，C++ 里是 `std::nullptr_t` |

**删掉的类型：** `int`、`long`、`short`、`long long`、`signed`/`unsigned` 修饰符、`signed char`、`unsigned char`、`wchar_t`、`char8_t`、`char16_t`、`char32_t`、`long double`。

为什么这样定：

- **问题不在名字，而在宽度依赖平台，以及 typedef 在不同平台上指向不同的类型。** C++ 的 `int64_t` 在 Linux 上是 `long`，在 macOS 上是 `long long`，于是重载和模板特化在不同平台上表现不同。Kern 里每种宽度只有一个内建类型，这个问题就不存在了。
- **`int`、`long` 这些宽度依赖平台的名字全部删掉。** `int` 在 C++ 里只保证至少 16 位；`long` 在 Linux/macOS 上是 64 位、在 Windows 上是 32 位。与其给它们重新规定宽度、让同一个名字在两门语言里含义不同，不如直接删掉，统一写 `int32_t`、`int64_t`。
- **`char` 和 `int8_t`/`uint8_t` 是不同的类型。** 在 C++ 里，`uint8_t` 通常就是 `unsigned char`，所以 `std::cout << uint8_t(65)` 打印出来是 `A`；而且 `char` 有没有符号由平台决定。在 Kern 里，`uint8_t` 打印出来是 `65`，`char` 只用来表示文本，只能比较，不能做算术，要算术先转成 `uint8_t`。

### 4.2 算术与转换

- **没有整数提升**：`uint8_t + uint8_t` 的结果是 `uint8_t`。
- **二元运算的两个操作数必须是同一类型**：`int32_t + int64_t` 报错，有符号数和无符号数比较也报错。
- **隐式转换只允许无损拓宽**，而且只发生在初始化、赋值、传参、返回这几个地方：`int32_t→int64_t`、`uint8_t→uint32_t`、`uint32_t→int64_t`、`float→double`。其他转换（窄化、整数和浮点互转、整数转 `bool`）一律显式写 `int32_t(x)` 或 `static_cast<int32_t>(x)`。
- **有符号和无符号整数都按补码回绕**，行为有定义（相当于 `-fwrapv`）。代价：失去 LLVM `nsw` 的一部分优化，见 §16 第 1 条。
- **复合赋值是赋值**：`a op= b` 先把 `b` 按赋值规则转成 `a` 的类型，再做运算。所以 `int64_t s; s += i32;` 可以（无损拓宽），`int32_t n; n += i64;` 报错（窄化）。移位 `<<=`、`>>=` 和指针的 `p += n` 本来就不要求两边同类型，不受影响。
- 除以零、移位量 ≥ 位宽（包括负的移位量）：运行时 trap。
- `INT_MIN / -1` 按回绕处理，结果是 `INT_MIN`；`INT_MIN % -1` 是 `0`。在 C++ 里这两个都是 UB。
- **浮点转整数是饱和的**：超出目标范围的值取目标类型的最大或最小值，NaN 转成 `0`。在 C++ 里超出范围是 UB。
- **`std::bit_cast<To>(from)`**（C++20）：做一个 `To`，字节和 `from` 的一样，比如 `std::bit_cast<uint64_t>(1.0)` 是 `0x3ff0000000000000`。两个类型都要能平凡拷贝（§5.4），大小要相同，否则报错，报错里写出两边各几个字节。它是编译器认得的名字，不需要 `import std;`，和 `std::allocate` 一样（§11）。运行时就是 `memcpy`，-O2 下两个标量之间是一条 LLVM `bitcast`。编译期执行时的规则见 §10。
- **`<bit>`**（C++20、C++23）：`popcount`、`countl_zero`、`countr_zero`、`countl_one`、`countr_one`、`bit_width`、`bit_floor`、`bit_ceil`、`has_single_bit`、`rotl`、`rotr`、`byteswap`，还有 `std::endian`。结果和 libc++、libstdc++ 逐个相同。
  - 和 C++ 一样只接受无符号整数类型（`uint8_t` 到 `uint64_t`、`size_t`），`byteswap` 接受所有整数类型。Kern 的 `bool`、`char` 不是整数类型，所以都不接受。
  - 计数用编译器的内建函数 `__builtin_popcountg`、`__builtin_clzg`、`__builtin_ctzg`、`__builtin_bswapg`，名字和 clang 的一样，生成一条 LLVM 指令（`ctpop`、`ctlz`、`cttz`、`bswap`）。和 clang 不同的是，0 的前导零、末尾零个数是位宽；clang 只有一个参数的形式对 0 没有定义。
  - `rotl`、`rotr` 移动的位数可以是负数或者超过位宽，生成一条循环移位指令（LLVM `fshl`）。写法是先把位数和"位宽 − 1"按位与，这样两个移位都小于位宽，Kern 的移位检查（上面"移位量 ≥ 位宽"那条）在 -O2 下就去掉了。
  - `bit_ceil` 的结果放不下（`bit_ceil(uint32_t(0x80000001))`）时停止程序，报告调用的位置（§9），C++ 里这是 UB。
  - `std::endian::native` 是 `little`：Kern 支持的目标都是小端的。
- **`__builtin_mul_high(a, b)`**：两个同类型的无符号整数相乘，取两倍宽的积的高一半，`uint64_t` 就是 128 位积的高 64 位。Kern 没有 128 位整数类型，`std::to_chars`（§4.5）用它。生成一条 i128 乘法，arm64 上是一条 `umulh`，编译期也能算。参数有符号或者类型不同时报错。

### 4.3 指针

- `T*`、`const T*`，空指针只有 `nullptr`，`0` 不能当空指针用。
- 指针算术和 `p[i]` 和 C++ 一样，**不做检查**。
- 没有 C 风格转换 `(T)x`。要转换就用 `static_cast`、`reinterpret_cast`、`const_cast`，或者 `std::bit_cast`。
- `reinterpret_cast` 只改指针的类型，不改那块内存里放的是什么。通过转换出来的指针读写，要守严格别名规则（§11），否则是 UB。想把一个值的各个字节当成另一种类型来看，用 `std::bit_cast`（§4.2）。
- `T(x)` 这种函数式写法，对数值类型表示显式数值转换，对类类型表示调用构造函数。

**指向函数的指针**（M7）：

```cpp
using Unary = int32_t(*)(int32_t);
using Cmp = int32_t(*)(const void*, const void*);
extern "C" void qsort(void* base, size_t n, size_t size, Cmp cmp);

int32_t square(int32_t x) { return x * x; }
Unary f = square;               // 和 &square 一样
f(3); (*f)(3);                  // 两种调法都行
qsort(v.data(), v.size(), 4, [](const void* a, const void* b) { ... });
```

- **函数类型** `R(A, B)`、`R(A, ...)` 只能出现在三个地方：别名的右边、模板实参、`*` 前面（`using Sig = int32_t(int32_t); using P = Sig*;`）。变量、参数、返回值、类的成员都不能是函数类型，报错时给出对应的指针类型。参数类型最外层的 `const` 不算（`void(const int32_t)` 就是 `void(int32_t)`），参数名可以写也可以不写，`R(Args...)` 可以展开参数包。`R(void)` 不允许，没有参数写 `R()`。模板实参里 `int32_t(Color::Red)`、`int32_t(Grid<4>::Kind::X)` 是转换，不是函数类型：括号里的类型名后面跟着 `::` 和一个解析器不知道是类型的名字，就当作值，和 C++ 按名字查找区分的结果一样。
- **函数名当值用**，得到指向它的指针，前面写不写 `&` 都一样；`*fp` 得到的还是这个指针，所以 `(*fp)(x)` 就是 `fp(x)`，和 C++ 一样。重载的名字按目标类型挑：初始化、赋值、`return`、传给只有一个候选的函数的参数时，挑类型和目标指针所指类型完全相同的那个；没有目标类型（`auto p = over;`）或者没有对得上的，报错并列出各个候选的类型。返回类型要推导的 `auto` 函数先检查函数体。
- **能做的运算**：调用、`==`、`!=`、和 `nullptr` 比较、赋值、拷贝。不能做算术、`++`、下标、`<` 这类比较（函数之间没有先后），不能转成 `void*`（`static_cast` 也不行；`reinterpret_cast` 可以，给 `dlsym` 这类 C 接口用）。条件里要写 `fp != nullptr`（§7.1）。
- **没有捕获的 lambda 能隐式转成函数指针**（§6.1）。转换走的是 lambda 的转换运算符，和 C++ 一样算一次用户定义转换（§5.2）。
- 函数指针类型可以导出、做模板实参、放进 `std::vector` 和 `std::optional`。指向没有导出的函数的指针可以交给别的模块调用。
- **函数指针可以做常量**（§3.3、§10）：`constexpr Unary P = square;`、`constinit Unary F = square;`、类的成员（`constexpr Entry E{c"sq", square};`），也可以是编译期调用函数算出来的、lambda 转成的。指向不是 `constexpr` 的函数也行，只是编译期不能经由它调用。别的模块用到一个常量时拿的是它的值的一份拷贝（§3.3），所以常量指向的函数即使没有导出也保留外部符号；指向模板实例或 lambda 的 `operator()` 时，那个函数在拷贝所在的模块生成，和模板代码一样。别的模块的常量能直接调用：`ops::table(3)`（`test/modules/constexpr-lambda.kn`）。
- **还没有**：成员函数当值用（C++ 的 `&C::f` 和指向成员的指针，Kern 没有这类类型；报错提示改用 `[this](...) { return f(...); }`）；函数模板当值用（`Unary p = ident<int32_t>;`、按目标类型推导）；泛型 lambda 转成函数指针；调用参数多于一个候选的函数时，重载名字按参数类型挑。

实现上，函数名当值是一条 KIR 指令 `function`（被指函数的地址），经过指针的调用是 `call.indirect`，带上函数类型；调用约定和按名字调用完全相同（§15 的类类型调用约定），所以两边的参数属性（窄整数的符号扩展等）也一样。测试：`test/codegen/run-function-pointer.kn`、`test/sema/function-pointer.kn`、`test/kir/function-pointer.kn`，跨模块和增量：`test/modules/function-pointer.kn`。

### 4.4 引用

- `T&`、`const T&`、`T&&`，规则和 C++ 一样。
- 引用在声明处绑定一次，之后不能改绑。`T&` 只能绑定到类型相同、且不是 `const` 的对象；`const T&` 还可以绑定到临时值，或者能无损转换成 `T` 的值，这时值先放进一个临时对象，引用指向这个临时对象。所以 `const int64_t& r = x;`（`x` 是 `int32_t`）里的 `r` 指向的是 `x` 的一份拷贝，不是 `x` 本身，这一点和 C++ 相同。
- `auto&` 按初始值的类型推导，保留 `const`；`const auto&` 再加上 `const`。
- **不能返回指向临时值、局部变量或按值参数的引用**，报错。C++ 接受这种写法（最多给个警告），调用方拿到的是悬垂引用。这只拦住能直接看出来的情况，经过别的引用或指针转一手的悬垂仍然是 UB（§0）。
- 值类别只分**左值和右值**两种：C++ 的 prvalue 和 xvalue 在规范里统一称为右值，`std::move(x)` 产生右值。
- `T&&` 只能绑定到右值：临时值，或者 `std::move(x)`。把一个有名字的对象传给 `T&&` 报错，提示写 `std::move`。和 C++ 一样，有名字的 `T&&` 变量本身是左值，要再传下去得再写一次 `std::move`。
- `std::move` 目前是编译器内建的（标准库在 M6），用法和 C++ 相同。对 `const` 对象 `std::move` 得到的仍然是 `const`，所以之后发生的是拷贝，和 C++ 一样。
- `auto&&` 留到模板（M4）一起做。
- **类的成员不能是引用类型**。C++ 的引用成员会让拷贝赋值失效，Kern 直接禁止，需要时用指针。
- 转发引用（函数模板里的 `T&&`）和引用折叠照搬 C++ 规则，见 §8.5；`std::forward` 和 `std::move` 一样是内建的。

### 4.5 数组

- **没有 C 数组。** 定长数组是 `std::array<T, N>`：一个值，可以拷贝、赋值、按值传递和返回，**不会退化成指针**，写法和 C++ 的 `std::array` 一样。
- 看一段连续元素用 `std::span<T>`（只读是 `std::span<const T>`），和 C++20 的 `std::span` 一样，没有静态长度（见下）。

#### `std::array<T, N>`（M6b）

```cpp
std::array<int32_t, 3> a = {1, 2, 3};
std::array<int32_t, 5> zeros{};
std::array b = {1.5, 2.5};                       // array<double, 2>
constexpr std::array<int64_t, 3> weights = {1, 10, 100};
std::array<std::array<int32_t, 2>, 2> grid = {{1, 2}, {3, 4}};

template <typename T, size_t N>
size_t count(const std::array<T, N>& a) { return N; }
```

- 源码在 `lib/std/array.kn`，是标准库里的类模板，需要 `import std;`，和 C++ 要 `#include <array>` 一样。成员函数都用普通的 Kern 写：`size`、`empty`、`data`、`[]`、`unchecked`、`front`、`back`、`begin`/`end`（迭代器是指针）、`fill`、`swap`、`==`（要求 `std::equality_comparable<T>`）。`[]`、`front`、`back` 检查（`std::array: index 3 is out of range, the size is 3`）。
- **元素的存储是编译器提供的**：类里唯一的成员写成 `T elems_[N];`，这种写法只有标准库能用，别处写会报 "C arrays are not part of Kern"。编译器把它当作 N 个依次排列的 `T`：逐个创建、拷贝、移动、赋值，析构时最后一个先析构；元素可平凡拷贝时整个 `array` 也可平凡拷贝（拷贝是一次 `memcpy`）。在标准库外面写 `a.elems_` 报错，提示用 `data()`、`[]` 或 range-for。
- 设计上考虑过把 `array` 做成新的一种内建类型（规范原来就是这么写的，不需要 `std::`）。没有采用：那样成员函数、模板实参推导、符号名、模块接口都要在编译器里各写一遍；现在只有存储是特殊的，其余都是现成的类模板机制，比如 `const std::array<T, N>&` 推导 `N` 不需要任何新代码。
- **初始化**：`std::array` 没有构造函数，是聚合。`a{1, 2, 3}` 和 `a = {1, 2, 3}` 都按顺序给元素赋值，值少于 N 时其余元素按没有值的方式创建（数字为零，类用默认构造函数，没有就报错），多于 N 在编译时报错。`= {...}` 里写成 `{...}` 的元素是 `E{...}`，和列表一样。`std::array<int32_t, 3> a;` 报错，提示写 `a{}`：Kern 的变量都要有值（§3.2），C++ 在这里留下的是不确定的值。
- **类模板实参推导**：`std::array a{1, 2, 3}` 和 `std::array a = {1, 2, 3}` 是 `array<int32_t, 3>`，和 C++ 的推导指引一样，元素类型必须一致。
- 可以做命名空间作用域的 `constexpr` 常量（查表用），放在只读数据段里。还不能在常量表达式里读元素，因为还没有 `constexpr` 函数。
- `array<T, 0>` 占一个字节，`front()`、`back()` 报错。
- 和 C++ 的差别：没有 `at`（§4.5 开头说过）、`rbegin`/`rend`、`<=>`、`std::get<I>`、`to_array`；没有结构化绑定。

#### `std::span<T>`（M6b）

```cpp
int64_t sum(std::span<const int32_t> xs);
std::vector<int32_t> v = {1, 2, 3};
std::array<int32_t, 2> a = {4, 5};
sum(v); sum(a); sum(make_vector());           // 都可以
std::span<int32_t> s = v;
sum(s.subspan(1, 2));
```

- 源码在 `lib/std/span.kn`：一个指针和一个元素个数。可以从指针加个数构造，也可以从任何 `data()` 给出 `T*`、`size()` 给出 `size_t` 的对象隐式构造（`std::vector`、`std::array`、另一个 `span`），这个构造函数是构造函数模板，条件写在 `requires` 上。
- 和 C++ 一样，能改元素的 `span<T>` 只能从有名字的对象（或另一个 `span`）构造；`span<const T>` 也接受临时对象，所以 `sum(make_vector())` 可以写。从临时对象造 `span<T>` 时报错会说明原因。`std::span<const int32_t> s = make_vector();` 得到的是悬空的视图，和 C++、和 `string_view` 一样，Kern 现在不查。
- 成员：`size`、`size_bytes`、`empty`、`data`、`[]`、`unchecked`、`front`、`back`、`begin`/`end`、`first(n)`、`last(n)`、`subspan(offset)`、`subspan(offset, count)`。`[]`、`front`、`back`、`first`、`last`、`subspan` 都检查，C++ 里后三个越界是 UB。
- 和 C++ 的差别：**没有静态长度** `span<T, N>`。C++ 靠偏特化让静态长度的 `span` 只存一个指针。Kern 写 `span` 时还没有偏特化，现在有了（§8.3），但 `span<T, N>` 还没写；要编译期长度就传 `std::array<T, N>&`。没有类模板实参推导（`std::span s = v;` 要写成 `std::span<int32_t> s = v;`），C++ 靠推导指引，Kern 没有。没有 `as_bytes`。
#### 边界检查

```cpp
std::vector<int32_t> v = {1, 2, 3};
int32_t a = v[1];              // 检查，越界就 panic
int32_t b = v.unchecked(1);    // 不检查，越界是 UB

for (const auto& x : v) { }    // range-for 不需要逐个元素检查
```

- `array`、`span`、`vector`、`string`、`string_view` 的 `operator[]` **总是检查边界**，越界就 panic（§9），报告写 `v[i]` 的位置。`front()`、`back()` 在容器为空时同样 panic。
- **不检查的版本是 `unchecked(i)` 成员函数**，生成的代码和裸指针下标完全一样，越界是 UB。用一个有名字的函数，是为了让"这里有意不检查"在代码里看得见，也方便用 grep 找出所有这样的地方。
- **没有全局关闭检查的开关**：没有编译选项，也没有宏。否则同一份代码，越界在 debug 下是 panic、在 release 下是 UB，这正是 C++ 现在的问题。要去掉某处检查的开销，就在那里写 `unchecked`。
- 指针下标 `p[i]` 和迭代器解引用不检查，和 C++ 一样。
- 没有 `at()`：在 C++ 里，它和 `operator[]` 的区别是越界时抛 `std::out_of_range`，而 Kern 没有异常。

**和零开销原则的关系：** 零开销原则要求"用了的东西，手写也不会更快"，它不规定默认行为。只要 `unchecked` 本身零开销，这一条就满足。Kern 只是把默认行为从不检查改成了检查。

**C++ 对应：** C++26 采纳了标准库 hardening，让这些前提条件可以检查，但开不开由实现决定，通常是一个构建选项。Kern 规定一律检查。Google 2024 年报告说，在生产环境中给 C++ 代码打开 libc++ hardening，平均性能开销约 0.3%，因为 LLVM 能消掉大部分检查，比如 `i < v.size()` 循环里的那些。

**代价**（M6 实测，过程和数字在 `cpp-pain-log.md`，程序在 `bench/bounds-checks/`）：下标被循环条件管住的循环（`for (i < v.size()) ... v[i]`），检查被 LLVM 消掉，没有代价。循环条件管不住的检查（同一个循环里的 `b[i]`）还在，但测的那个循环仍然向量化了。下标来自数据的循环（`v[idx[i]]`）检查消不掉：数据在缓存里时慢 2% 左右，数据远大于缓存时慢 11% 到 14%，和打开加固模式的 libc++ 一样。这种地方确认过下标之后写 `unchecked(i)`。

#### `std::string_view` 和 `std::string`（M6）

源码在 `lib/std/string_view.kn` 和 `lib/std/string.kn`。字符是 UTF-8 的字节，`size()` 是字节数。

- **`string_view`**：一个指针加一个长度，16 字节，不拥有字符，末尾没有 `\0`。有 `size`、`empty`、`data`、`[]`、`unchecked`、`front`、`back`、`begin`/`end`、`==`、`<=>`（按字节的无符号值比，再比长度）、`substr`、`remove_prefix`、`remove_suffix`、`starts_with`、`ends_with`、`contains`、`find`、`rfind`。可以从 `const char*` 隐式转换过来（数到 `\0`）。
- **`string`**：24 字节。不超过 23 个字符的串放在对象自己里面，更长的放在堆上；末尾总是留着一个 `\0`，所以 `c_str()` 不花时间。最后一个字节区分两种情况：在对象里时它是 `23 - size`（长度 23 时它正好是 `\0`），在堆上时它是容量的最高字节，最高位置 1。这是 folly `fbstring` 的布局。libc++ 同样是 24 字节，放 22 个字符；libstdc++ 是 32 字节，放 15 个字符，对象里总有一个指向字符的指针，`data()` 不用判断，代价是对象更大、移动时要修指针。两种情况是一个 union 的两个成员（堆上的三个成员；`std::array<char, 24>`）。程序通过 `char*` 读最后一个字节来区分；编译期执行（§10）时内存里是带类型的对象，不能按字节读，用 `std::is_within_lifetime` 问现在放的是哪个成员。所以编译期短串也放在对象里，可以做常量：`constexpr std::string name = "Kern";`，最多 23 个字符（libc++ 22 个，libstdc++ 15 个）。
  - **代价**：`data()`、`size()`、`[]` 每次都要先判断在不在堆上。只支持小端机器（Kern 目前只生成 arm64 和 x86-64）。
  - 有的成员：`string_view` 的那些，加上 `capacity`、`c_str`、`push_back`、`pop_back`、`append`、`+=`、`insert`、`erase`、`clear`、`reserve`、`resize`、`swap`、`substr`（返回 `string`），非成员的 `+`，以及 `std::to_string`（整数）。
  - `s.append(s)`、`s.insert(0, s)`、`s = std::string_view(s).substr(2)` 这种实参是自己的字符的调用是对的。
- **转换**：`string_view` 和 `const char*` 到 `string` 是隐式的（要分配内存，但 `void f(const std::string&)` 能直接接 `f("abc")`，这是 §5.2 的例子）；`string` 到 `string_view` 是隐式的（不拷贝字符）；`string` 到 `const char*` 要写 `s.c_str()`。
- `string` 的 `==` 和 `<=>` 的参数是 `string_view`，所以 `s == "abc"`、`s1 < s2`、`"abc" == s` 都不产生临时的 `string`。
- **`find` 返回 `std::optional<size_t>`**，不是 C++ 的"位置或者 `npos`"。C++ 里忘了和 `npos` 比较，拿到的是一个极大的下标；这里不解开 `optional` 就拿不到位置。
- `[]`、`front`、`back`、`pop_back` 检查，`substr`、`insert`、`erase`、`remove_prefix`、`remove_suffix` 的位置也检查，失败时的处理和 `vector` 一样。
- 和 C++ 的差别：没有 `basic_string` 模板、`wstring`、`u8string`、分配器和 `char_traits`；没有 `npos`；没有 `replace`、`find_first_of` 这一族、`compare`、`rfind(string_view)`、流的 `<<`；`to_string` 没有浮点数的版本；没有 `"..."s` 和 `"..."sv` 后缀。

#### `std::to_chars`（M9）

源码在 `lib/std/charconv.kn`。接口和 C++17、C++23 的 `<charconv>` 一样：`std::to_chars(first, last, value, ...)` 把数写进 `[first, last)`，返回 `to_chars_result{ptr, ec}`；放不下时返回 `{last, errc::value_too_large}`，`[first, last)` 里的内容不确定。每个形式都是 `constexpr`，编译期也能用（C++23 只有整数的是，见 §10）。

- **整数**：所有整数类型，进制 2 到 36，9 以后的数字用 `a` 到 `z`，负数前面加 `-`。进制不在这个范围时停止程序，报告调用处（§9），C++ 里这是 UB。`bool` 和 `char` 在 Kern 里不是整数（§4.1），没有 `to_chars`；C++ 删掉了 `bool` 的，有 `char` 的。
- **浮点数**（`float`、`double`），不带精度：写能精确读回原值的最短数字串。同样短的有几个时，取离原值最近的；一样近时，取末位是偶数的。
  - 不给格式时，在 `fixed` 和 `scientific` 里取短的，一样长取 `fixed`。`general` 在指数是 -4 到 5 时用 `fixed`：C 的 `%g` 不给精度时，精度是 6。
  - `fixed` 下，数字串在小数点前以 0 结尾时，写的是这个数的精确值，这是 C++ 的规定：`1e23` 写成 `99999999999999991611392`。
  - 算法是 Dragonbox（Junekey Jeon，2020）。它得到的数字和 Ryu（libc++、libstdc++、MSVC 用的）相同，表一样大，`double` 约 10 KB。
- **浮点数，带精度**：和 `printf` 的 `%.*e`、`%.*f`、`%.*g`、`%.*a`（不带 `0x`）一样，从精确的十进制值舍入，正好一半时取偶数：`0.125` 保留两位是 `0.12`。
  - 精度是负数时当作没给，和 `printf` 一样：保留 6 位，`hex` 写最短的。
  - 常见的情况走一条 64 位的快路径：数小于 2^64、小数部分不超过 64 位（`double` 里约 0.0002 以上、2^64 以下的数），要的位数不超过 17。这时用一次 64×64 位乘法算出这个数乘 10^j 的整数部分 q（17 或 18 位）和剩下的小数位，两者合起来是精确值，在整数上舍入，再一次写出字符。
  - 别的情况（很大、很小的数，很高的精度）用大整数逐段算出精确的数字，在文本上舍入。结果都对；这条路比 libc++ 用的 Ryu printf 的表慢，表约 100 KB，Kern 没有用。
  - `chars_format` 不是四个值之一时停止程序，报告调用处。
- **和 libc++、libstdc++ 逐字节相同**，测试确认的范围：
  - 全部 2^32 个 `float` 的最短形式和 `general` 形式，和 libc++ 比；
  - 随机的和特殊的 `double`、`float`（非规格化数、2 的幂、正好一半的值、很大和很小的数），每个数测全部格式和 11 种精度，共约 90 万行，-O0 和 -O2 都比；
  - 整数：8 种类型、35 种进制，各取约 3000 个值；
  - 每个结果用正好够的缓冲区写一次、少一个字节再写一次；
  - 快路径的边界（正好一半、进位成 10 的幂、17 位和 18 位的交界、2^64 附近的整数）：约 6.5 万个数，每个数 3 种格式、精度 0 到 19，共约 390 万个结果，和 libc++ 比。
- **libc++ 和 libstdc++ 不一致的三处**，Kern 各选了一家：
  - NaN 写 `nan`、`-nan`，和 libstdc++ 一样；libc++ 照 MSVC 写 `nan(snan)`、`-nan(ind)`。
  - 非规格化数不带精度的 `hex` 写 `0.0000000000001p-1022`，和 libc++ 一样，也和两家带精度时的写法一样；libstdc++ 不带精度时写 `1p-1074`。
  - `hex` 的精度是负数时写最短的，和 libstdc++、和 C 对 `printf` 的规定一样；libc++ 补满 13 位。
  - 后两条合在一起，非规格化数在负精度的 `hex` 下写出的和两家都不同。
- **`errc` 只有 `value_too_large`**，`errc{}` 是没有错。C++ 的 `std::errc` 在 `<system_error>` 里，值是平台的 errno。`to_chars_result` 有 `==`，还有 C++26 的 `operator bool`。
- **速度**（-O2，Apple M2 Pro，每次调用的纳秒数，同一组输入，五轮交替运行，各取最快的一次。"不跨模块内联"是 `-fno-lto`，见 §15）：

  | | libc++ | libstdc++ | Kern | Kern，不跨模块内联 |
  |---|---|---|---|---|
  | `double` 最短（随机的位） | 31.4 | 31.4 | 25.8 | 29.7 |
  | `double` 最短（[0, 1) 里的数） | 22.6 | 28.7 | 22.9 | 23.8 |
  | `float` 最短（随机的位） | 29.9 | 28.7 | 24.3 | 26.5 |
  | `fixed`，精度 2（0 到 10 万，两位小数） | 35.1 | 36.0 | 29.3 | 33.2 |
  | `scientific`，精度 17（[0, 1) 里的数） | 38.7 | 41.6 | 36.1 | 39.3 |
  | `general`，精度 6（[0, 1) 里的数） | 28.5 | 30.7 | 24.3 | 26.7 |
  | `uint64_t`，十进制（1 到 20 位） | 11.9 | 12.7 | 12.0 | 13.1 |
  | `int32_t`，十进制（正负各半） | 7.8 | 12.0 | 6.3 | 7.4 |
  | `uint64_t`，十六进制 | 9.3 | 8.6 | 8.0 | 9.8 |

  - 每一项都和 libc++ 持平或更快：[0, 1) 里 `double` 的最短形式慢 1%、`uint64_t` 十进制慢 0.1 ns，都在两次测量之间的波动以内；其余快 7% 到 19%。
  - 跨模块内联（§15 的 ThinLTO）让每一项快 1 到 4 ns：`to_chars` 的入口和它调用的 std 函数内联进了调用处，和 libc++ 的头文件一样。没有它时 `uint64_t` 慢 10% 左右。把 Kern 的写法照搬成 C++，clang 禁止内联时慢的也是这么多。
  - 为此库里改了一处：进制的分派原来在 std 的 `unsigned_to_chars` 里，这个函数太大，导入不了；现在分派写在模板 `to_chars<T>` 里，十进制的 `decimal_to_chars` 小到能被导入（§15）。
  - 快路径以外的带精度形式（大数、小数、高精度）没有单独量，它们用大整数，会比 libc++ 慢。
  - 原来慢的三个原因：
    - Kern 告诉 LLVM 的处理器是 `generic`（§15，已经改成和 clang 一样）。同样的代码，clang 用 `generic` 编出来也慢同样多：调度模型不同，嵌套的 `?:` 留成了条件跳转，没有变成 `csel`，随机输入下常常预测错。
    - 拆开的浮点数（`binary_parts`，几个 `bool` 加整数）先逐个字节存到栈上，再在下一个函数里读回来，处理器要等这些写入完成，不能直接从写入转发。现在拆开传。
    - 负号用条件跳转决定写不写，随机符号下一半预测错（整数也是，`int32_t` 原来 10.2 ns）。现在无条件写 `-`，按符号决定指针前不前进。
    - 带精度的数字先一位一位地算成字符，再在字符上舍入，位数少的时候这些开销是主要的。现在有上面的快路径。
  - 都是同一份代码用 clang 编译做对照查出来的：把 Kern 的代码照搬成 C++，clang 编出来的快多少，就是 Kern 的代码生成差多少，剩下的是算法本身。

#### `std::format`、`std::print`、`std::println`（M9）

源码在 `lib/std/format.kn`。接口和 C++23 一样：`std::format(fmt, args...)` 返回 `std::string`，`std::print`、`std::println` 写标准输出，`std::print(std::stderr, ...)` 写标准错误，还有类型擦除的 `vformat`、`vprint` 和 `make_format_args`。`format` 是 `constexpr` 的，编译期也能用（`static_assert(std::format("{:>5}", 42) == "   42")`），C++ 里不行。

```
std::println("{:>8}|{:#x}|{}", name, flags, ok);     // "   kern|0x1f|true"
std::string s = std::format("{0}-{0}-{1:+}", "a", 3); // "a-a-+3"
```

- **格式串在编译期检查**，和 C++20 一样靠 `consteval`：参数的类型是 `std::format_string<Args...>`，它的 `consteval` 构造函数读格式串，调用每个参数的 `formatter<T>::parse`，第一个错误就是编译错误。查的东西和 libc++、libstdc++ 一样：`{}` 和参数的个数、自动编号和手动编号不能混用、每个参数的格式说明（填充、对齐、符号、`#`、`0`、宽度、精度、类型、`L`），以及给宽度、精度的参数（`{:{}}`）是不是整数。报错说出是第几个 `{}`、错在哪里：

  ```
  main.kn:5:18: error: ... std::format: replacement field 1: 'd' is not a type for a string
      std::println("{:d}", s);
                   ^~~~~~
  main.kn:5:18: note: in the call 'basic_format_string::basic_format_string(...)'
  ```

  只有一条 note，因为停在库里的错误不列库内部的调用（§10）。没有 `formatter` 的类型不满足 `std::formattable`，报在调用处：`'Point' does not satisfy 'formattable'`。
  - 代价：位置是整个格式串，不是串里出错的那个字符。clang、gcc 也是这样。
  - 编译时间：1000 个 `format` 调用的文件（每个 1 到 4 个参数），发布版 kernc -O0 编译 0.61 s，同样的 C++ 用 clang 加 libc++ 1.42 s；不用 `format` 的同样大小的程序 Kern 是 0.09 s，所以每个调用约 0.5 ms。
- **运行时只有格式串检查不了的错误**：用参数给的宽度、精度不在 0 到 2147483647 之间，`c` 格式的整数不在 0 到 255 之间。Kern 没有异常，这时停止程序，报告格式串的位置（`main.kn:5:18: std::format: the width from argument 1 is not from 0 to 2147483647`），C++ 抛 `std::format_error`。出错的那次调用一个字符也不写，和 C++ 一样。
- **类型**：所有整数类型（包括 `size_t`、`ptrdiff_t`）、`bool`、`char`、字符串（`string_view`、`string`、`const char*`、`char*`）。浮点数、指针、范围、`pair`/`tuple`、用户写的 `formatter<T>` 是后面的步骤（`docs/std-plan.md` 第 4 步）。
- **实现**：
  - 参数擦除成 `format_arg`（种类加一个 16 字节的 union：整数、`bool`、`char`、`string_view`，或者其他类型的地址加格式化它的函数），走格式串的代码只有一份，不随参数类型的组合重复生成，和 libc++、libstdc++ 一样。
  - `format` 的文字先进对象里 256 字节的缓冲，满了才交给 `std::string`，虚函数调用每 256 字节一次，不是每个字符一次。

- **输出**（`lib/std/io.kn`）：std 自己管标准输出的缓冲，用系统调用 `write` 写出去，不经过 C 的 stdio。
  - 输出到终端时，每次 `print` 调用写一次：不带换行的提示（`print("name: ")`）马上就能看到，不用手动刷；终端显示本来就慢，多出来的系统调用看不出来。
  - 输出到管道或文件时，攒在 4 KB 的缓冲里，满了才写。另外三个时候也写：程序退出时（`atexit`，`main` 返回或调用 `exit`）；标准库停止程序之前（越界、`std::panic`、格式错误），先写出已经打印的内容，再写错误信息；调用 `std::stdout.flush()` 时。
  - 一次调用的文字先在调用自己的缓冲里做好（长的放进一个 `std::string`），再加锁整段放进标准输出的缓冲。所以几个线程同时打印，每次调用的文字不会被拆开；格式化时不拿着锁，格式化代码里再调用 `print` 也不会死锁。锁是 pthread 互斥量，每次调用一次，C 的 `printf` 每次也要锁一次 `FILE`。
  - 标准错误不攒，每次调用写一次。
  - 退出时写完缓冲以后，改成每次调用直接写，所以之后才运行的析构函数打印的东西也不会丢。标准输出的对象从不析构。
  - `std::stdout`、`std::stderr` 是 std 自己的对象，不是 C 的 `FILE*`；写法和 C++23 的 `std::print(stderr, ...)` 一样。C++26 的 `std::println()` 打印一个空行。
  - **和 C 的 `printf` 混用时不保证先后**：两边各有各的缓冲。和 Rust 一样，用 std 的程序都用 `std::print`。`printf` 只是普通的 C 函数（§12）。
  - 和别的做法比：C++ 的 `print` 写进 C 的 stdio；Rust 也自己管缓冲，但输出到管道时也每行写一次，打印多的时候慢；Go 每次调用写一次，不攒。
  - 写失败（比如磁盘满）时剩下的丢掉，和 C 的 stdio 一样；被信号打断的 `write` 不重试，C 的 stdio 也不重试。
  - 速度（一千万次 `println` 写到文件，-O2，5 轮交错取最快，机器上有别的负载；秒）：

    | | libc++ | libstdc++ | C `printf` | Kern |
    |---|---|---|---|---|
    | `println("{}", i)` | 0.595 | 0.576 | 0.632 | 0.345 |
    | `println("item {:>8} has {} ok={}", ...)` | 2.027 | 2.365 | 1.557 | 1.193 |

    libc++ 每次调用先格式化成一个 `std::string`，再交给 C 的 `fwrite`（`<print>`），多一次分配和一次复制，还要锁 `FILE`。
- **和 C++ 不同的地方**：
  - `c` 格式的整数取 0 到 255，和平台无关，因为 Kern 的 `char` 没有符号（§4.1）。macOS 上的 libc++ 取 -128 到 127，它的 `char` 有符号。
  - `c` 格式配符号、`#`、`0` 是错误。标准允许，libstdc++ 忽略它们，libc++ 报错；对字符它们没有意义，所以和 libc++ 一样。
  - `L` 对数、`bool`、`char` 接受，什么也不变：Kern 没有 locale，C++ 默认的 "C" locale 下它也什么都不变。对字符串是错误，和两家标准库一样。
  - 宽度暂时按码点数算，每个 1 列；调试格式 `?` 还没有。东亚宽字符、字素簇和 `?` 在第 4.3 步。
- **和 libc++ 逐条对照**：随机生成格式说明（填充、对齐、符号、`#`、`0`、宽度、精度、类型、`L`、用参数给宽度精度、各种参数类型），同一批在 Kern 和 clang + libc++ 里编译、运行，比较接受与否和输出。4 批合法格式各 4000 条（-O0、-O2 都有），接受与否 0 处不同，输出的 1 万 2 千多条 0 处不同；混入错误格式的批次里，不同只有上面列出的几处。libc++ 和 libstdc++ 不一致的 17 条里，Kern 有 15 条和 libc++ 一样（都是 `c` 配符号、`#`、`0`）；2 条和 libstdc++ 一样：`bool` 配 `{:0>0L}`，标准不允许 `bool` 用 `0`，libc++ 在有对齐时放过了；另一条带 `?`，Kern 还没做。
- **速度**（ns 每次调用，发布版，-O2，一百万次，三轮取最快；数越小越好）：

  | | libc++ | libstdc++ | Kern |
  |---|---|---|---|
  | `"{}"`，`int32_t` | 32.1 | 25.2 | 32.9 |
  | `"{:>12}\|{:#x}"` | 105.5 | 120.0 | 78.6 |
  | `"user {} has {} items, ok={}"` | 121.7 | 139.2 | 113.5 |
  | `"{:<16}"`，字符串 | 45.4 | 160.9 | 41.9 |

  - 单个 `{}` 和 libc++ 持平，比 libstdc++ 慢 7 ns：libstdc++ 对整个格式串就是 `"{}"` 的情况走专门的快路径。
  - 第一版慢得多（`"{}"` 56 ns）：每个字符经过一次虚函数调用，`format_arg` 给每种值各留一个字段，没有宽度也要数一遍码点。改成上面的缓冲、union 和没有宽度就直接写。
- 测试：`test/codegen/run-format.kn`（期望的输出是 libc++ 和 libstdc++ 对同一段 C++ 的输出，两家一致；编译期的 `format`；-O0 和 -O2）、`test/codegen/run-print.kn`（缓冲、退出时写出、停止程序前写出、标准错误、超过缓冲的一次调用、4 个线程各 2000 行没有一行被拆开）、`test/codegen/run-format-fail.kn`（运行时的错误）、`test/sema/format-errors.kn`（每种错误一条，没有库内部的 note）。

#### `std::hash` 和 `std::unordered_map<K, V, H>`（M6）

源码在 `lib/std/hash.kn` 和 `lib/std/unordered_map.kn`。

- **`std::hash<T>`** 是只声明不定义的类模板，每个能做键的类型有一个全特化，里面是 `size_t operator()(const T&) const`。库里有的：整数类型、`bool`、`char`、`std::string`、`std::string_view`。自己的类型在自己的模块里写特化（§8.3 的规则就是为这个定的）：

  ```cpp
  template <> struct std::hash<Point> {
      size_t operator()(const Point& p) const {
          return std::hash_combine(std::hash<int32_t>{}(p.x), std::hash<int32_t>{}(p.y));
      }
  };
  ```

  - 整数的 `hash` 就是这个数本身，和 libstdc++、libc++ 一样。`unordered_map` 在用之前会再混一次（乘一个常数再折叠），所以 `hash` 写得分布不好也不会让表退化。字符串用 `std::hash_bytes`，每次读 8 个字节。
  - `std` 还没有 `hash<T*>`、`hash<pair<A, B>>`、`hash<vector<T>>`：写 `hash` 时 Kern 还没有偏特化，现在有了（§8.3），这几个还没补。枚举要自己写特化。
  - `hash` 的结果每次运行都一样，没有随机种子：键由外部输入决定时，可以被人构造出大量冲突。C++ 的标准库也是这样，Rust 的 `HashMap` 默认用带随机种子的 SipHash。
- **`unordered_map` 是开放寻址的表，不是 C++ 的"每个元素一个节点、桶里挂链表"。** 元素（`std::pair<const K, V>`）连续放在一块内存里，另有一块内存给每个位置一个字节：空、已删除，或者这个位置上的键的 hash 的 7 位。查找从 hash 指定的位置开始往后逐个看这些字节，7 位相同才去比较键，遇到"空"就是没有。最多装到 7/8 满，再多就把容量翻倍。这是 `absl::flat_hash_map` 和 Rust `HashMap` 的做法，少了它们一次比较一组字节（SSE2/NEON）的那一步。
  - **为什么不照 C++ 做**：C++ 标准保证指向元素的引用在元素被删之前一直有效，还规定了桶的接口，这两条把实现钉死在节点上，代价是每次插入一次分配、每次查找多追一次指针。Kern 不给这个保证。
  - **代价**：表扩容之后，之前拿到的引用、指针、迭代器都失效（插入可能引起扩容），和 `vector` 一样；C++ 里 `auto& v = m[a]; m[b] = 1; v = 2;` 是对的，Kern 里是错的，而且编译器查不出来。没有 `bucket_count`、`load_factor`、`max_load_factor`、`extract`、`merge`。删除留下"已删除"标记，要等下一次重建才清掉。
  - 两块内存分开分配，没有合成一块；没有按组比较。这两处是可以再做的优化，不影响接口。
- 有的成员：默认构造、拷贝、移动、赋值、`size`、`empty`、`[]`（没有就插入 `V{}`，要求 `std::default_initializable<V>`）、`at`（没有就 panic；C++ 抛 `out_of_range`）、`contains`、`count`、`find`、`insert(key, value)`、`insert(pair)`、`insert_or_assign`、`erase(key)`、`erase(iterator)`（返回下一个元素的位置）、`clear`、`reserve`、`swap`、`begin`/`end`。遍历的顺序没有规定。
- `K` 必须能用 `==` 比较，这是写在类模板上的约束，`std::unordered_map<NoEq, int32_t>` 在写出这个类型的地方报错。`hash<K>` 没有特化时，报错指向第三个模板参数的默认值被用到的地方。
- 元素里的键是 `const` 的：`for (auto& e : m) { e.first = 3; }` 报错。表自己在重建时要把键移到新位置，这一处用了 `const_cast`，移完紧接着就销毁旧元素。
- `emplace(args...)` 先用实参造出一个条目 `pair<const K, V>{args...}`，再看键在不在，所以键已经在的时候也造了一次，和 C++ 一样。`try_emplace(key, args...)` 先查键，键不在时才用 `args` 造值，值直接造在表里，不经过临时对象的移动；键在的时候什么也不造，`args` 原样留着。值写成 `V{args...}`，所以聚合也能这样放进去。
- 和 C++ 的差别（除了上面的）：没有第四个模板参数 `KeyEqual` 和分配器；没有用另一种类型查找（`m.find("abc")` 对 `string` 键会先造一个 `string`）；没有 `unordered_set`、`unordered_multimap`；没有 `==`；没有结构化绑定，遍历时写 `e.first`、`e.second`。
- `std::pair<A, B>`（`lib/std/utility.kn`）：两个公开成员 `first`、`second`，`==`，`std::make_pair`。没有 `<=>`、没有从别的 `pair` 类型转换。后者现在写得出来（构造函数模板），但没有写：`pair` 是聚合，`pair<const K, V>{key, V{args...}}` 把值直接造在成员里，`try_emplace` 靠这一点做到不移动；加了构造函数它就不是聚合了，值要先造成临时对象再移进去。C++ 的 `pair` 不是聚合，`try_emplace` 用 `piecewise_construct` 绕过去。

#### `std::vector<T>`（M6）

源码在 `lib/std/vector.kn`，用 Kern 写的普通类模板。三个成员：指针、元素个数、容量，24 字节。

- 有的成员：默认构造、`vector{n}`（n 个 `T{}`）、`vector{n, value}`、拷贝和移动、赋值、`size`、`capacity`、`empty`、`data`、`[]`、`unchecked`、`front`、`back`、`begin`/`end`（迭代器就是指针）、`push_back`（拷贝和移动两个版本）、`pop_back`、`reserve`、`shrink_to_fit`、`clear`、`resize`（两个版本）、`insert`、`erase`（一个位置或一段）、`swap`、`==`。
- 检查的有 `[]`、`front`、`back`、`pop_back`，以及 `insert`、`erase` 的位置。失败时往标准错误写一行（`std::vector: index 5 is out of range, the size is 3`）然后 `abort()`。迭代器是指针，和指针一样不检查，扩容之后失效。
- **扩容**：容量翻倍。元素可平凡拷贝时用 `memcpy` 搬，否则逐个移动构造再析构。C++ 的 `vector` 在元素的移动构造函数可能抛异常时改用拷贝（`move_if_noexcept`），Kern 没有异常，一律移动。
- `v.push_back(v[0])`、`v.insert(pos, v[i])`、`v.resize(n, v[0])` 这种实参是自己的元素的调用是对的：扩容时先造新元素，再搬旧元素。
- **对元素类型的要求写在成员函数的 `requires` 上**，不满足时在调用的地方报错：`resize(n)` 要求 `std::default_initializable<T>`，拷贝版的 `push_back`、`insert`、`resize(n, value)`、`vector{n, value}` 要求 `std::copy_constructible<T>`，`==` 要求 `std::equality_comparable<T>`。C++ 的 `vector` 没有这些约束，错误报在标准库内部。这四个 concept 在 `lib/std/concepts.kn`。
- 拷贝构造函数和拷贝赋值没有约束，和 C++ 一样，原因是 `struct Node { std::vector<Node> children; };`：判断 `Node` 能不能拷贝要先知道 `vector<Node>` 能不能拷贝，如果后者又去问 `Node`，就绕回来了。所以拷贝一个元素不能拷贝的 `vector` 时，错误报在库的函数体里，后面的 note 指回用户的那一行（§8.6）。
- `v.push_back("text")`（`v` 是 `vector<string>`）调用的是 `push_back(T&&)`：实参要先转换成一个临时对象时，`T&&` 的参数比 `const T&` 的更合适，和不需要转换的临时对象一样（§6）。
- `emplace_back(args...)` 把新元素直接造在它的位置上，返回它的引用。实参可以引用 vector 自己的元素（`v.emplace_back(v[0])`），扩容时新元素在旧元素搬走之前造好，和 `push_back` 一样。
- 和 C++ 的差别：没有分配器参数；没有 `emplace(pos, args...)`；没有 `assign`、`rbegin`/`rend`、`<`；没有 `vector<bool>` 的特化，`vector<bool>` 就是一个 `bool` 的数组。

#### 算法（M7）

```cpp
std::sort(v);                                              // 用 <
std::sort(v, [](const auto& a, const auto& b) { return a > b; });
std::stable_sort(people, std::less{}, [](const Person& p) { return p.age; });
int32_t* it = std::find(v, 7);
size_t n = std::count_if(v, [](int32_t x) { return x % 2 == 0; });
auto end = std::remove_if(v, is_bad);
v.erase(end, v.end());
```

- 源码在 `lib/std/algorithm.kn`，用法照 C++20 的 `std::ranges`：**传整个容器，不传一对迭代器**，可以带比较（默认 `std::less{}`）和投影（默认 `std::identity{}`）。容器是任何有 `begin()`/`end()` 的类型（concept `std::range`），`vector`、`array`、`span`、`string` 都是。
- 有这些：`all_of`、`any_of`、`none_of`、`count`、`count_if`、`equal`、`for_each`、`fold_left`、`find`、`find_if`、`find_if_not`、`contains`、`min_element`、`max_element`、两个值的 `min`/`max`、有序范围上的 `lower_bound`、`upper_bound`、`binary_search`、会改元素的 `fill`、`reverse`、`remove_if`、`sort`、`stable_sort`。
- **条件写在 `requires` 上**，不满足时在调用的地方报错，并说明是哪一条：对 `const vector` 排序是 "cannot assign to a const object"，元素没有 `<` 是 "'a < b' is not valid"，比较函数只收一个参数是 "'operator()' takes 1 argument, but 2 were given"。`std::less` 本身也有约束，和 `std::ranges::less` 一样。C++ 的 `std::sort(v.begin(), v.end())` 没有约束，错误报在 libstdc++ 内部几十行深的地方；`std::ranges::sort` 和这里一样。
- `sort` 是 pdqsort（pattern-defeating quicksort，Orson Peters），libc++ 的 `std::sort`、Rust 的 `sort_unstable`、Go 的 `sort.Sort` 都是它：三数取中（大于 128 个元素时九数取中）选枢轴；分区时发现这一段本来就有序，就用一次最多挪 8 步的插入排序收尾，所以有序和几乎有序的输入是 O(n)；枢轴等于这一段前面那个元素时，把所有和它相等的一次分到左边，k 种不同值的输入是 O(n log k)；分得很偏就打乱几个元素，偏了 log2(n) 次就改用堆排序，最坏 O(n log n)。用默认的 `std::less`、元素可平凡拷贝时，分区不在比较结果上分支（BlockQuicksort），随机顺序下不会有一半的分支预测失败，这一条和 libc++ 一样只对默认比较开：自定义的比较可能有副作用或者很贵，按块先比再换不划算。
- `stable_sort` 是归并排序，缓冲区和范围一样大（`std::allocate`），每层归并每个元素只搬一次，128 个以内的可平凡拷贝元素用插入排序。相等的元素保持原来的顺序。分配不到内存时程序停止；libstdc++ 这时退回 O(n log² n) 的原地归并。
- 量过（Apple M2 Pro，`-O2`，500 万个随机 `int32_t`）：`std::sort` 约 120 ms，libc++ 约 110 ms；元素是 8 字节的结构、自定义比较时两边都在 270–300 ms。`stable_sort` 排 `int32_t` 约 240 ms，libc++ 约 115 ms：libc++ 对默认比较的整数改用基数排序，Kern 没有做；结构加自定义比较时两边一样（约 270 ms）。原来的内省排序（libstdc++ 的做法）排 `int32_t` 要 300 ms，和照抄到 C++ 里的同一份代码一样快，慢在算法不在编译器，所以换成了 pdqsort。
- 和 C++ 的差别：
  - 名字在 `std::` 里，不在 `std::ranges::`。Kern 没有旧的迭代器对版本，用不着分开。
  - `sort` 和 `stable_sort` 要求元素在内存里连续存放（`begin()` 给出指针），标准库里能随机访问的容器都是这样；C++ 只要求随机访问迭代器，`std::deque` 也能排。
  - `find`、`find_if`、`min_element` 这些返回迭代器的只接受左值容器：`std::find(make(), 3)` 报错，因为返回的迭代器指向一个马上销毁的临时对象。C++ 接受，返回 `std::ranges::dangling`，用的时候才报错。
  - `count` 返回 `size_t`，C++ 是有符号的 `difference_type`。`fold_left` 返回初值的类型 `T`，C++ 返回 `T` 和 `f` 结果的公共类型。`for_each` 返回 `f`，C++ 返回 `{迭代器, f}`。
  - 没有 `transform`、`copy`、`unique`、`partition`、`nth_element`、视图和 `|` 管道：输出迭代器和视图需要迭代器 concept 的整套体系，Kern 还没有。

### 4.6 枚举与 union

```cpp
enum class Color : uint8_t { Red, Green, Blue };
```

- **只有 `enum class`**，单独写 `enum` 是语法错误。
- 保留 `union`，按 C++11 的 unrestricted union 处理，主要给库作者用（`std::optional`、`std::expected`、`std::variant` 都靠它实现）。读取非活跃成员是 UB；类型双关请用 `std::bit_cast`。
- 没有位域。

**目前实现到哪里（M4k、M4l、M5）**。`enum class` 和 `union` 都已经实现，`union` 的细节在本节最后。

```cpp
export enum class Color : uint8_t { Red, Green = 5, Blue, };   // 6
enum class Level : int8_t { Low = -1, Mid, High = int8_t(Color::Blue) + 1 };

Color c = Color::Blue;
int32_t n = int32_t(c);            // 转成整数要写出来
Color d = Color(n);                // 反过来也是
```

- **写法**。`enum class 名字 : 整数类型 { ... };`，`: 类型` 可以不写，默认是 `int32_t`。最后一个名字后面可以有逗号。可以写在命名空间作用域（可以 `export`）、类里面和函数里面。没有前置声明：命名空间作用域里本来就不讲声明顺序。
- **值**。不写就是前一个加一，第一个是 0。写出来的值是整数常量表达式。花括号里面，前面的名字可以直接写，在那里它们是底层类型的整数，和 C++ 一样：`All = Read | Write | Exec`、`Next = All + 1`；写成 `Perm::Read` 也一样是整数。也可以用别的枚举、别的模块的枚举（要转成整数：`High = int8_t(Color::Blue) + 1`）。值必须是底层类型能表示的；"前一个加一"超出范围也报错，不回绕。两个名字可以是同一个值，名字不能重复。
- **值可以调用函数**（§10）：`constexpr` 函数、成员函数、构造函数、函数模板、别的模块的函数，也可以直接写 lambda（`Cyan = [](int32_t x) { return x - 1; }(4)`，它只在编译时执行）。函数写在哪里都行，包括写在枚举后面、和枚举在同一个类里的 `static` 成员函数。值在第一次用到时才算；类成员的类型、函数签名在函数登记好之前就要用到它时，那条声明先挂起（§4.7）。和 C++ 的差别都来自"声明顺序无关"（§2）：C++ 要求函数在枚举之前定义好，类里的枚举不能调用这个类自己的函数（那时类还不完整，clang、gcc 都报错）。会报错的情况：
  - 函数在执行时读同一个枚举里还没算出的名字（`A = later()`，`later` 读 `Order::B`），报在函数里读的地方。函数体只检查一次，所以即使那一处在这次执行里走不到也报错。
  - 绕回自己：函数签名用到这个值，值又调用这个函数（"the signature of 'f' depends on itself"）；类成员的类型用到这个值，值又要这个类的 `sizeof`。
  - 特化的模板实参里用到它（§8.3）：特化在函数登记之前就要定下来，不能挂起，报错指出用到的地方。
  - 执行出错（除以零、调用不是 `constexpr` 的函数）和别的常量一样报出经过的调用，不影响别的值继续算。
- **名字写在类型后面**：`Color::Red`，别的模块写 `gfx::Color::Red`。类型可以是别名，也可以是模板参数（`T::A`，实例化时 `T` 必须是枚举）。
- **是一个独立的类型**。`f(Color)` 和 `f(uint8_t)` 是两个重载，符号名里是枚举的名字。`sizeof`、对齐、传参方式和底层类型一样。
- **不和别的类型互相隐式转换**，包括它自己的底层类型。显式转换只有和整数之间的：`int32_t(c)`、`Color(n)`、`static_cast`。转成 `bool`、`char`、浮点要先转成整数。`Color{2}` 不行，花括号是初始化，不是转换。
- **能做的运算**：同一个枚举之间的六种比较（按值比），赋值、拷贝、`?:`。没有内置的算术和位运算。
- **其余的运算靠运算符函数**（§5.6）。枚举没有成员，所以都是非成员函数，写在枚举所在的模块：

  ```cpp
  export enum class Perm : uint8_t { None = 0, Read = 1, Write = 2, Exec = 4 };
  export Perm operator|(Perm a, Perm b) { return Perm(uint8_t(a) | uint8_t(b)); }
  export Perm& operator|=(Perm& a, Perm b) { a = a | b; return a; }
  export bool operator!(Perm a) { return a == Perm::None; }
  ```

  一元的、二元的、复合赋值（`|=`、`+=`）、`++`/`--` 都可以写；`=` 必须是成员函数，所以枚举的赋值改不了。两个同类型枚举之间的 `==` 是语言自带的，不能再写一个；`operator==(Perm, uint8_t)` 这种和别的类型比的可以写。`<` 这四个等 `operator<=>`。操作数里有枚举、又不是自带的比较时，表达式就是对运算符函数的调用，按操作数所在的模块找，找不到报错。C++ 里位标志枚举要写同样的一组函数，区别只在 Kern 规定了它们写在哪个模块。
- **不能直接传给 C 的可变参数函数**（`printf`）：那边没有类型说明该按什么读，要先转成整数。
- **`switch`**（§7.3）。`case` 的值必须是同一个枚举的。没有 `default` 时每个名字都要有 `case`，缺了报错并列出缺的名字；这样以后给枚举加名字，所有没写 `default` 的 `switch` 都会报错，而不是悄悄什么也不做。
- **一个值不是任何名字时**（`Color(77)`，转换不检查）：有 `default` 的走 `default`；没有 `default` 的 `switch` 在那里停止程序（trap）。所以写全了的 `switch` 后面不需要再写 `return`，编译器知道走不到那里。C++ 里这种情况是从 `switch` 后面继续执行，函数没有返回值就是未定义行为，GCC 因此对写全了的 `switch` 也报"可能走到函数末尾"的警告。
- **模块**。整个枚举都算进模块的接口：名字、写出来的值、底层类型，以及算值的时候用到的别的模块的名字。改一个值，用到它的模块都重编。值调用的函数（包括没有 `export` 的）函数体变了，也一样（`test/modules/enum-values-calling.kn`）。
- **可以做模板的值参数**：`template<Color C> struct Tagged`，用的时候写 `Tagged<Color::Red>`，细节见 §8.6。
- **函数里的枚举**。写在函数体的任何一个块里，从声明处到块结束是一个类型，和局部变量一样先声明后使用；内层块可以再声明一个同名的。它的值可以用函数里前面的 `constexpr` 变量和模板参数（`enum class Width { Bytes = int32_t(sizeof(T)) }`）。函数模板里的枚举，每个实例化出来的函数各有一个，是不同的类型，值也可以不同。两个函数里同名的枚举也是不同的类型，作为模板实参时符号名里带着所在函数的符号和它在函数里的序号：`tag<Kind>` 是 `_K3tagIZ12_K5other.i32E0_4KindE...`。
- **`using enum Color;`** 写在函数里：从这里到块结束，`Color` 的名字可以直接写（`Red`）。写在 `switch` 的花括号里、第一个 `case` 前面时，对所有 `case` 有效：

  ```cpp
  switch (c) {
      using enum Color;
      case Red:   return c"red";
      case Green: return c"green";
      case Blue:  return c"blue";
  }
  ```

  带进来的名字和局部变量遵守同样的规则：内层块可以遮住外层的，同一个块里和已有的名字重复报错（同一个枚举 `using` 两次不算）。它们是常量，不能赋值、不能取地址。只能写在函数里：写在命名空间作用域等于把名字给了整个模块，写在类里是让它们成为类的成员，这两种都没有做。
- **类里的枚举**。

  ```cpp
  struct Token {
      enum class Kind : uint8_t { Ident, Number, Plus, End };
      Kind kind = Kind::End;            // 类里面直接写 Kind
      Kind next() const;
  };
  Token::Kind Token::next() const {     // 返回类型写在 "Token::" 前面，要写全
      return kind == Kind::End ? Kind::Ident : Kind::End;   // 函数体里又是直接写
  }
  Token::Kind k = Token::Kind::Plus;    // 类外面：Token::Kind
  ```

  - 类里面（成员的类型、默认值、成员函数的签名和函数体）直接写 `Kind`，并且不讲先后，和别的成员一样。类外面写 `Token::Kind`，别的模块写 `lex::Token::Kind`。
  - 它是类的成员：受 `public`/`private` 管，检查的是"能不能写出这个名字"。私有枚举类型的值可以从公有成员函数返回，外面用 `auto` 接，和 C++ 一样。不能和别的成员、和类本身重名。
  - 类外定义成员函数时，写在 `Token::` 前面的返回类型不在类的作用域里，`Kind Token::next()` 里的 `Kind` 是命名空间作用域的那个（没有就报错）；参数、函数体、写在后面的返回类型（`auto Token::next() const -> Kind`）都在类里面。这是 C++ 的规则。
  - **类模板里的枚举**，每个实例化出来的类各有一个：`Box<int32_t>::Kind` 和 `Box<int64_t>::Kind` 是两个类型，可以重载。值可以用模板参数（`enum class Size { Bytes = sizeof(T) }`）。值是用到的时候才算的：某组实参下算不出值的枚举，只要没人用它的名字，不妨碍这个类的其他部分，和 C++ 一样。底层类型在类实例化时就确定。
  - 特化里可以有自己的枚举，和主模板的无关。
  - **`typename`**。解析器读类型的时候不做名字查找，它只知道本模块和导入模块里写出来的类各有哪些成员类型。所以 `T::Kind`（`T` 是模板参数）和 `Alias::Kind`（`Alias` 是别名）作为类型出现时要写 `typename T::Kind`，否则报错并提示这样写。两种情况不用写：后面跟着 `::` 的（`T::Kind::Plus`，只能是类型）；别名的右边（`using KindOf = T::Kind;`，那里只能是类型，这是 C++20 的规则）。C++ 对 `Alias::Kind` 不要求 `typename`，Kern 多要求了这一处。
  - 函数模板的参数写成 `typename C::Kind` 时不参与推导（很多类都可以有一个叫 `Kind` 的成员），`C` 要显式给：`code<Token>(k)`。
  - 符号名里是 `M`、类、枚举名：`over(Token::Kind)` 是 `_K4over.M5Token4Kind`，和 `over(Token, Kind)` 的 `_K4over.5Token.4Kind` 分得开。
  - 模块：枚举是类的一部分。用到 `lex::Token::Kind` 就依赖 `Token`；改一个值，用到这个类的模块都重编；只改成员函数体，只重编自己。
- **还没有的**：类里和命名空间作用域的 `using enum`；类里嵌套的类。

实现上枚举只存在到语义分析为止：KIR 和后端看到的是底层整数类型。别名分析（TBAA）也按底层类型算，所以通过 `reinterpret_cast` 得到的 `uint8_t*` 读一个 `Color` 是有定义的。

测试：`test/codegen/run-enums.kn`、`test/sema/enums.kn`、`test/parse/enums.kn`、`test/parse/enums-not-yet.kn`、`test/modules/enums.kn`；运算符函数：`test/codegen/run-enum-operators.kn`、`test/sema/enum-operators.kn`、`test/modules/enum-operators.kn`；模板值参数：`test/codegen/run-enum-template-values.kn`、`test/sema/enum-template-values.kn`、`test/modules/enum-template-values.kn`；函数里的枚举和 `using enum`：`test/codegen/run-local-enums.kn`、`test/sema/local-enums.kn`；类里的枚举：`test/codegen/run-member-enums.kn`、`test/sema/member-enums.kn`、`test/modules/member-enums.kn`。

#### union（M5）

```cpp
union Number { int64_t i; double d; };          // 都是数值：按字节拷贝

template <typename T>
union Storage {                                  // optional<T> 的存储
    T value;
    Storage() {}                                 // 一个成员都不放
    ~Storage() {}                                // 什么都不做：外面的类知道里面有没有 T
};
```

- **所有成员从同一个地址开始**，大小是最大的成员（向上取到对齐的倍数），对齐是成员里最严的。默认访问权限是 `public`。可以有构造函数、析构函数、成员函数；可以是模板，可以特化；成员可以是成员包（`Ts... alts;`，每个元素都从头开始，这就是 `variant` 的存储）。
- **编译器不记录现在放的是哪个成员。** 读一个不是最后写入的成员是 UB，编译器不检查。换成员用 `std::construct_at(&u.value, ...)` 和 `std::destroy_at(&u.value)`（§11）。
- **编译期执行时（§10）记录**，规则和 C++ 一样，读写不是当前成员的成员都报错，和 clang 一样（`test/sema/constexpr-union.kn`）。换成员的只有三种：初始化一个成员（构造函数、`U{x}`）、`std::construct_at`、赋值 `u.m = x`。赋值只在 `m` 的类型有平凡的默认构造函数时才换（标量、没有构造函数和默认值的类），而且只看左边的成员访问：`u.s.k = x`、`p->m = x`（就是 `(*p).m`）、成员函数里的 `m = x`（就是 `this->m`）都换；先取了地址、再通过指针写（`float* f = &u.f; *f = 1;`）不换，报错。C++20 [class.union]/6。
- 常量可以是 union，或者含有 union：值是它放着的成员的值，其余的字节是零（`test/codegen/run-constexpr-union.kn`）。成员被 `std::destroy_at` 结束以后，这一部分没有值，不能做常量，报错指出是哪个成员（`h.i`），和 clang 一样。
- **创建时放的是哪个成员**：
  - 没有构造函数的 union：`U{x}` 把 `x` 给第一个成员；`U{}` 先把所有字节清零，然后如果有成员写了默认值就用那个默认值，否则第一个成员按它的类型默认创建。`U{a, b}` 是错误。
  - 最多一个成员可以有默认值，有默认值的那个就是新对象里放的成员。
  - `U u;`（不写初始值）要求有一个成员有默认值，或者有无参构造函数，否则报错。C++ 里这样的 `u` 是未初始化的。
  - 构造函数的初始化列表只能初始化一个成员。一个都不写、又没有成员有默认值时，新的 union 不放任何成员，和 C++ 一样（[class.union]/2）：运行时它的字节没有初始化，读哪个成员都是 UB；编译期读哪个成员都报错，和 clang 一样。之后 `std::construct_at` 或者赋值 `u.m = x`（规则见上）放进一个成员。`optional`、`expected` 的存储就是这样写的，不需要占位成员。这样的 union 做常量时，字节都是零。
- **编译器只会对 union 做一件事：拷贝它的字节。** 所以：
  - 所有成员都能按字节拷贝（没有自己的特殊成员函数）的 union，拷贝、移动、赋值都是复制字节，不需要析构。
  - 只要有一个成员不能按字节拷贝，这个 union 就只有它自己声明的那些操作：不写拷贝构造函数就不能拷贝，`= default` 是错误。
  - 只要有一个成员需要析构，这个 union 就必须写一个带函数体的析构函数，否则在定义处（模板是实例化处）报错。union 的析构函数执行完以后不会去析构任何成员，要析构哪个成员由函数体自己决定，通常是什么都不做，交给包着它的类。
  - C++ 的规则是同一个意思，区别在报错时机：C++ 把这些操作定为 deleted，用到才报错；Kern 对析构函数在定义时就报，因为一个不能销毁的 union 没有用处。
- **union 作为成员**：包着它的类按普通规则办，union 不能拷贝时这个类也不能自动拷贝，要自己写。
- **别名规则（§11）**：通过 union 的成员读写，按"可能和任何读写重叠"处理，不参与按类型的别名优化。先 `u.value = 1`，再通过一个 `int64_t*` 写，再读 `u.value`，读到的是后写的值。clang 也是这样做的。
- **还没有的**：没有名字的 union（成员直接成为外层类的名字）；指定成员的初始化 `U{.d = 1.0}`，所以没有构造函数的 union 只能从第一个成员开始，要从别的成员开始得写构造函数。
- 实现：`RecordDecl` 多了一个种类（`struct`/`class`/`union`）。KIR 里取 union 的成员还是 `field` 指令；LLVM IR 里 union 是一个大小和对齐正确的整数数组，`field` 就是原地址。

测试：`test/codegen/run-unions.kn`、`run-union-templates.kn`、`ir-unions.kn`，`test/sema/unions.kn`、`test/parse/unions.kn`，跨模块：`test/modules/unions.kn`。

### 4.7 其他

- 类型别名只能用 `using`，没有 `typedef`。细节见下面"类型别名"。
- 可以用 `auto` 推导类型，也可以用 `decltype`（M7，见下面）。
- 字符串：`std::string_view` 和 `std::string`，和 C++ 一样。细节见 §4.5 的 `std::string`。

**`decltype(e)`（M7）。** 表达式 `e` 的类型，`e` 不求值。规则和 C++ 一样：

```cpp
int32_t a = 3;
int32_t& r = a;
decltype(a) b = 4;             // int32_t：名字本身，按它声明的类型
decltype(r) r2 = a;            // int32_t&
decltype((a)) r3 = b;          // int32_t&：加了括号就是一般的表达式，左值给 T&
decltype(std::move(a)) x = ... // int32_t&&：xvalue 给 T&&
decltype(a + 1) c = 0;         // int32_t：prvalue 给 T
std::optional<decltype(f(v))> o;
```

- 不加括号的变量名、参数名、成员访问（`decltype(p.y)`）给声明的类型，引用也保留；别的表达式按值类别给 `T&`、`T&&` 或 `T`。前面可以加 `const`，后面可以跟 `*`、`&`。
- 在类里、成员函数外面，`decltype(...)` 可以用前面声明的成员，和 C++ 一样：`struct Box { int32_t v; decltype(v) w; decltype(double(v) + 1.5) d; };`。那里没有对象，`this` 不能用；用后面才声明的成员报错。
- 写在参数后面的返回类型能看到参数，成员函数的还能看到别的成员和 `this`，和 C++ 一样：`auto add(A a, B b) -> decltype(a + b)`、`auto call(F f, Ts... args) -> decltype(f(args...))`、`auto self() -> decltype(*this)`。写在前面的返回类型看不到参数。
- **用在哪里**：变量的类型、函数签名、类成员的类型、别名、模板实参，模板和非模板都可以，操作数可以调用模块里任何地方的函数：

```cpp
struct Pair {
    decltype(make_first()) first = 0;   // make_first 写在后面
    decltype(twice(first)) third = 0;
};
int64_t make_first() { return 7; }
auto twice(int64_t x) -> decltype(x * 2) { return x * 2; }
```

  模块按层检查（§2），类成员的类型和函数签名本来在函数都登记好之前就要定下来，而 `decltype(f(x))` 要做重载决议。所以这样的声明**先挂起**：别的函数都登记好以后再解析，解析时要用到的另一个挂起的东西当场解析（上面 `third` 要用 `twice`，`twice` 的签名就在那时解析）。规则和 C++ 对齐：
  - 函数在自己的签名里看不到自己，和 C++ "签名结束才算声明"一样：`auto over(double) -> decltype(over(1))` 用的是另一个重载。签名绕回自己（直接的或者经过别的函数）报错："the signature of 'f' depends on itself"。
  - 类的成员类型还没定完时，用这个类的对象（`struct T { decltype(T{}.n) m; int32_t n; };`）报错，相当于 C++ 里类还不完整。指针和 `decltype` 直接问的函数调用不算，这两样 C++ 也允许类不完整。
  - 一个类的成员类型挂起了，它的拷贝、移动、析构（§5.4）也等这些成员定下来再定；装着它的类同样。
  - 还不能挂起、只能报错的地方：`enum` 的底层类型、特化的模板实参。这些在更早的层里就要定下来。
  - 调用函数的值也这样挂起（§10）：类成员的类型、函数签名、别名、基类里用到的常量、枚举的值、直接写的模板值实参（`Arr<square(5)>`），值里有函数调用、要构造类的对象、要执行代码，或者检查时出错（可能是还没登记的函数），用到它的声明就挂起，等函数登记好再算。约束（`Flag<Small<Point>>`，§8.7）同样。
- `decltype(...)` 可以直接造值，和 `T{...}`、`T(...)` 一样：`decltype(x){}`、`decltype(x)(y)`、`decltype(c)::Green`。
- `decltype(auto)`：类型按 `decltype` 的规则从初始值或者 `return` 的表达式推出来，和 C++ 一样。`decltype(auto) x = (a);` 是 `int32_t&`，`decltype(auto) f() { return g(); }` 把 `g()` 的引用原样转发出去。它必须是整个类型，不能加 `const`、`*`、`&`；变量要写成 `= 值`。返回对局部变量的引用照样报错。lambda 可以写 `-> decltype(auto)`。
- lambda 里 `decltype(x)` 给的是被捕获的变量声明的类型，和 C++ 一样：按引用捕获的 `int32_t a` 给 `int32_t`，按值捕获的 `int32_t& r` 给 `int32_t&`，`&m = a` 给 `int32_t&`。
- 操作数可以是 lambda（C++20）：每个 lambda 的类型都独一无二，`decltype([] {})` 和另一个 `decltype([] {})` 不同。没有捕获的闭包可以不给值直接造出来、可以赋值（C++20 也是这样），所以 `decltype([](int32_t v) { return v * 2; }) twice; twice(4);` 可以用；有捕获的闭包只能由 lambda 表达式造出来或者拷贝，`decltype(l){5}` 报错。
- 和 C++ 的差别：
  - lambda 当操作数只能写在函数体里和常量的声明里（§6.1）。写在别名、类成员、函数签名里报错：闭包类型的符号名由它所在的函数或常量决定，这些地方两者都没有，要另起一套命名。
  - `decltype(sizeof(T))` 写在 `T` 自己的成员类型里不报错（结果是 `size_t`，值不会算）；C++ 会说 `T` 还不完整。
- 实现：`DecltypeTypeRepr` 存着表达式（`decltype(auto)` 时为空）；解析类型时在不求值的状态下检查它（和 `requires` 表达式用的是同一套），在函数体里时结果记在函数体的记录里，在签名里时记在一份临时记录里。挂起：解析成员类型和签名时允许挂起，碰到本模块的函数还没登记完就记下这条声明，期间的诊断先扣住，挂起了就丢掉（解析时会重新报）。名字查找、`Functions` 查找、表达式的类型是类（或者指向类）、类型名出现在不求值的表达式里，这几处会把挂起的东西当场解析。模块接口按源码文本记，改了 `decltype` 里调用的函数的返回类型，用到它的模块会重编（`test/modules/decltype.kn`）。

**类型别名。**

```cpp
using Id = uint64_t;
using PointPtr = const Point*;
export using Item = core::Thing;

template <typename T> using Twin = pair<T, T>;
template <typename T> using BoxedTwin = box<Twin<T>>;   // 别名模板可以用别的别名模板
template <Small T>    using SmallBox = box<T>;          // 可以有约束（§8.7）
```

- 别名是类型的另一个名字，不是新类型：`Id` 和 `uint64_t` 在重载、转换、模板实参推导、符号名里都是同一个类型。参数类型分别写 `Twin<int32_t>` 和 `pair<int32_t, int32_t>` 的两个函数是重复定义。
- 和命名空间作用域的其他声明一样，不分先后：`using Later = Earlier;` 可以写在 `Earlier` 前面。别名绕回自己是错误。
- 可以 `export`。不导出的别名在别的模块里不能用。
- 别名前面的 `const` 作用在整个类型上：`Ptr<T>` 是 `T*` 时，`const Ptr<Point>` 是 `Point* const`，不是 `const Point*`。和 C++ 一样。
- **别名模板**带上实参就代表那个类型，不产生任何东西。函数模板的参数类型写成别名模板时，模板实参能穿过它推导出来：`template<typename T> T first(const Twin<T>& p)` 用 `pair<int32_t, int32_t>` 调用，推出 `T = int32_t`。别名模板不能特化，和 C++ 一样。
- 没有被使用的别名也会检查它代表的类型；别名模板和其他模板一样，用到才检查。

实现上两种别名不一样。不是模板的别名只解析一次，结果记在声明上；解析时查找过的名字既算这个别名的依赖，也算它所在模块的依赖，所以 `core::Thing` 变了以后，写了 `using Item = core::Thing;` 的模块和用到 `Item` 的模块都会重编，后者不需要导入 `core`（§2.4）。别名模板每用一次就把它代表的类型重新解析一次，不留记录，查找算在使用者头上。类模板的实例本身是有缓存的，所以重复的只有名字查找。

**类里的别名（成员类型）。** 和 C++ 一样：

```cpp
template <typename T> class vector {
public:
    using value_type = T;
    using pointer = value_type*;   // 类里可以只写名字
};
template <typename C> typename C::value_type sum(const C& c);
std::vector<int32_t>::iterator it = v.begin();
```

- 类里、类外的成员函数里可以只写名字；类外写 `Class::Name`，模板参数后面写 `typename T::Name`（§4.6 的规则）。受访问控制：`private` 的别名在类外不能用。
- 名字不能和类的其他成员相同，也不能和类同名。和命名空间作用域的别名一样不分先后，绕回自己报错，没被用到的也检查。
- 类模板的每个实例各有一份，`Box<int32_t>::value_type` 和 `Box<bool>::value_type` 是不同的类型；别名里的错误在实例化时针对这组实参报告，和 C++ 一样。右边可以用 `decltype`（§4.7 的挂起对它同样有效）。
- 有了它，类型特征就能照 C++ 的写法写：`std::remove_reference_t`、`std::remove_const_t`、`std::remove_cvref_t`（`lib/std/type_traits.kn`，主模板加偏特化，`type` 成员）。标准库容器有 C++ 的成员类型：`value_type`、`size_type`、`reference`、`pointer`、`iterator`、`const_iterator` 等，`unordered_map` 有 `key_type`、`mapped_type`，`expected` 有 `error_type`。
- 还没有的：类里的别名模板（`template<class U> using rebind = ...;`）；函数里的 `using`；`using a::b;` 和 `using namespace`。

和 §8.6 "更特殊"的规则有一处交互：那条规则比的是写法，`f(Twin<T>)` 和 `f(pair<T, T>)` 在它看来是两个不同的模板，调用时报二义，不会被认成重复定义。

---

## 5. 类

### 5.1 定义

```cpp
export class Buffer {
public:
    Buffer(size_t n) : data_(std::allocate<int32_t>(n)), size_(n) {}
    ~Buffer() { std::deallocate(data_, size_); }

    Buffer(Buffer&& o) : data_(o.data_), size_(o.size_) {
        o.data_ = nullptr;
        o.size_ = 0;
    }
    Buffer& operator=(Buffer&& o);

    size_t size() const { return size_; }

private:
    int32_t* data_;
    size_t size_;
};

// 在类外定义成员函数：可以写在同一模块的任何一个文件里
Buffer& Buffer::operator=(Buffer&& o) { ... }
```

- `class` 和 `struct` 都有，唯一区别是默认访问权限，和 C++ 一样。
- `public`、`private`、`protected` 和 `this` 指针，和 C++ 一样。
- 成员函数的 `const` 限定和 `&`/`&&` 引用限定，和 C++ 一样（引用限定 M7 实现）：`f() &` 只能在左值上调用，`f() &&` 只能在右值（临时对象、`std::move(o)`）上调用，`f() const&` 两种都行。右值上 `&&` 的比 `const&` 的更合适，和 `T&&` 参数比 `const T&` 参数更合适是同一条规则。同名、同参数的成员函数要么都有引用限定，要么都没有，否则报错（C++ 也是这样）。在 `&` 的上面用临时对象、在 `&&` 的上面用还要用的对象，报错并说明原因。函数体里 `*this` 总是左值。转换运算符和 `operator->` 也看引用限定。
- 成员函数可以写在类里，也可以在类外定义。因为没有头文件，类外定义只是代码组织上的选择，可以写在同一模块的任何文件里。
- 成员函数必须先在类里声明。类外的 `T C::f(...)` 只能是定义，签名（参数类型、返回类型、`const`）要和类里的声明完全一致，并且只能定义一次。
- 在成员函数里直接写成员的名字，就是 `this->成员`；名字查找的顺序是局部变量、本类成员、外层。`const` 成员函数里 `this` 的类型是 `const C*`，所以不能改成员，也不能调用非 `const` 的成员函数。
- 访问控制按类算，不按对象算：`C` 的成员函数可以访问任何一个 `C` 对象的私有成员。
- **`friend`**：和 C++ 一样，友元不是成员，`public`/`private` 写在它前面不起作用。

  ```cpp
  class Point {
      friend bool operator==(const Point& a, const Point& b) { return a.x_ == b.x_; }
      friend int32_t peek(const Point& p);   // 命名空间作用域的那个函数
      friend class Inspector;                // Inspector 的成员函数、它里面声明的类
      template <typename U> friend class Box; // 由 Box 造出来的每个类
      int32_t x_;
  };
  ```

  - **类里定义的友元函数**（C++ 叫 hidden friend）是一个独立的非成员函数：没有 `this`，在里面用非静态成员、`this` 或捕获 `this` 都报错并说明；能直接用类里的名字（成员类型、静态成员）。它**只能通过调用的实参找到**，和 C++ 的 ADL 对 hidden friend 的规则一样：实参的类、这些类所在的外层类、类模板实参里的类，它们的友元都是候选，和同名的命名空间函数一起做重载决议。运算符按操作数找（§5.6），所以 `a == b` 也能找到它。直接写名字（`auto f = sum;`）或者实参里没有这个类，报"未声明"并附一条说明它是哪个类的友元。类模板里的友元函数，每个实例各有一个（非模板）函数，由用到它的模块生成。
  - **只有声明的友元函数** `friend R f(...);` 给同一模块命名空间作用域里参数和返回类型都相同的 `f` 访问权。找不到就报错（C++ 要到链接才报）；类里定义的友元和命名空间作用域里同参数的函数并存也报错（C++ 会把它们当成同一个函数定义了两次）。
  - **友元类** `friend class X;`、`friend X;`：`X` 的成员函数、默认成员初始化、成员类型，以及 `X` 里声明的类都有访问权（C++11 起）。它在类的成员类型、别名解析之前就确定，所以 `X` 的数据成员可以是授权类的私有成员类型。`template <typename U> friend class X;` 让由类模板 `X` 造出来的所有类都是友元。
  - 还没有实现：友元函数模板（`template <typename T> friend void f(T);`、`friend void f(auto)`）、别的类的成员函数作为友元（`friend void Other::f();`）、`= default` 的友元比较运算符。都报错并说明。
  - 符号名：类里定义的友元跟在类后面，加 `F` 和同名的静态成员函数区分。
- **`mutable` 数据成员**：和 C++ 一样，const 对象的 `mutable` 成员仍然能改，`const` 成员函数里也一样，常用来做缓存和计数。只能用在非静态数据成员上，不能同时是 `const`（报错并说明）。类里有 `mutable` 成员（包括成员的成员）的 `constexpr` 常量不放进只读内存，和 clang 一样，否则改它会崩。
- **静态成员**：

  ```cpp
  class Counter {
  public:
      static constexpr int32_t limit = 3;           // 类的常量
      static Counter make(int32_t v);               // 没有对象的成员函数
      static int32_t clamp(int32_t v) { return v > limit ? limit : v; }
  };
  Counter c = Counter::make(7);
  int32_t (*f)(int32_t) = Counter::clamp;           // 指向它的就是普通函数指针
  ```

  - 静态成员函数没有 `this`，和 C++ 一样：`C::f(...)`、`o.f(...)`（`o` 照样求值，只是不传进去）、类里直接写 `f(...)`。在它里面用非静态成员、`this`，或在 lambda 里捕获 `this`，都报错并说明原因；没有对象的地方调用非静态成员函数也一样（静态成员函数里、嵌套类里、`C::f()` 写在没有 `C` 的 `this` 的地方）。有 `this` 的地方写 `C::g()` 调用非静态的 `g`，和 C++ 一样作用在 `*this` 上。
  - 可以在类外定义（`static` 只写在类里的声明上），可以是模板，可以和非静态的同名重载；参数相同的一个静态、一个非静态报错（C++ 也不允许）。不能是构造函数、析构函数、转换运算符，不能带 `const`、`&`、`&&`。运算符只有 `static operator()`（C++23）；别的静态运算符还没有实现。
  - **静态数据成员是 `static constexpr`（常量）或 `static constinit`（变量）**。它和命名空间作用域的变量是一回事，§3.3 的规则照样适用：值在编译时算出，常量放在只读数据里，`constinit` 变量放在可写数据里、整个程序一个对象。只写 `static int32_t count;` 报错并说明该写哪个。用法：`C::N`、类里直接写 `N`、`o.N`（`o` 照样求值）；常量能用在常量表达式里（`std::array<int32_t, C::N>`、`static_assert`），`constinit` 变量不能。
  - 访问控制照常。嵌套类里可以直接用外层类的静态成员。类模板的每个实例各有一份：`Buf<int32_t, 4>::extent` 是 4。
  - 符号名：静态成员函数和成员函数一样跟在类后面，只是没有 `this` 参数；常量是类后面加名字和 `.const`，`linkonce_odr`。
- **嵌套类**：类里可以写 `struct`/`class`/`union`，和 C++ 一样。

  ```cpp
  template <typename T> class List {
      struct Node { T value; std::unique_ptr<Node> next; };  // 私有的成员类型
      std::unique_ptr<Node> head_;
  public:
      class iterator { /* 用 Node*，可以访问 List 的私有成员 */ };
      iterator begin();
  };
  List<int32_t>::iterator it = l.begin();
  ```

  - 它是外层类的成员类型：类里（包括嵌套类自己里面）直接写名字，类外写 `Outer::Inner`，模板参数后面写 `typename T::iterator`。受访问控制，`private` 的在类外不能用。名字不能和外层类的其他成员相同，也不能和外层类同名。
  - 和类里的其他名字一样不分先后：`Node* head;` 可以写在 `struct Node` 前面。
  - 嵌套类是外层类的成员，所以它的成员函数可以访问外层类的私有成员（C++11 的规则）。它看得见外层类的成员类型（枚举、别名、别的嵌套类），但没有外层类的对象：在它的成员函数里直接写外层类的数据成员或成员函数，报错并说明要通过一个对象来用，和 C++ 一样。
  - 成员函数可以在类外定义：`int32_t Outer::Inner::f() const { ... }`，构造函数是 `Outer::Inner::Inner(...)`。
  - 类模板里的嵌套类不是模板，但每个实例各有一份：`List<int32_t>::iterator` 和 `List<double>::iterator` 是不同的类型。它看得见模板参数，类名 `List` 在里面指的是 `List<T>`。成员函数和外层类的一样，用到才检查、才生成。
  - 符号名里嵌套类跟在外层类后面：`int32_t geo::Shape::Size::area() const` 是 `_KN3geo_5Shape4Size4areaK`，作参数类型时是 `M` 加外层类再加名字，和类里的枚举一样。
  - 还没有的：类里的类模板（`template<class U> struct X` 写在类里）；类模板的成员（包括嵌套类的成员）在类外定义（Kern 本来就要求类模板的成员函数写在类里）；嵌套类的前置声明 `struct Inner;`（Kern 不需要前置声明）。
- **`[[no_unique_address]]`** 写在数据成员前面，和 C++20 一样，布局和 clang 相同（§5.7）。成员的类型是没有数据的类时（没有成员，或者成员全都是这样不占空间的成员），它不占空间：`struct Owner { T* p; [[no_unique_address]] D d; };` 在 `D` 没有数据时和一个指针一样大，`std::unique_ptr` 的删除器就是这样放的。它放在偏移 0；那里已经有一个同类的对象时（两个同类对象不能在同一个地址），放到已有数据之后。成员的类型有数据时，后面的成员可以放进它末尾的填充里（规则和基类一样，见 §5.7）。拷贝、赋值一个空的成员不读写任何字节，构造函数和析构函数照常调用。单独的一个空类对象仍然占一个字节。和 C++ 的差别：C++ 允许实现忽略这个属性（MSVC 就忽略，要写 `[[msvc::no_unique_address]]`），Kern 规定一定生效。

### 5.2 构造函数

- 写法和 C++ 一样，包括成员初始化列表、`= default` 和 `= delete`（§6）。
- **委托构造**和 C++ 一样：`T() : T{0} {}` 或 `T() : T(0) {}`，把对象交给另一个构造函数创建，选哪个构造函数和写 `T{0}` 时一样。被委托的构造函数初始化全部成员，所以初始化列表里只能有这一项，写了别的成员报错；它执行完，对象就算创建好了，再执行委托者自己的函数体。类外定义的构造函数、类模板的构造函数都可以委托。
  - 构造函数绕一圈委托回自己（`A(int) : A{true}`、`A(bool) : A{1}`）是编译错误。标准说这种程序非良构但不要求诊断；clang 同样报错（`-Wdelegating-ctor-cycles`，默认是错误），GCC 不报，运行时无限递归。
  - 初始化列表里还可以写基类（§5.7）：`Circle() : Shape{1}, r{2} {}`。
- **成员初始化列表的顺序必须和成员声明顺序一致**，否则报错（相当于把 `-Wreorder` 当成错误）。列表里 `m{a}` 和 `m(a)` 两种写法都接受，意思相同。
- **构造函数必须让每个成员都有值**：成员要么出现在初始化列表里，要么有默认初始值，要么是能默认构造的类类型，否则报错。这是 §3.2"标量必须初始化"在构造函数上的延伸，C++ 里漏掉的成员是未初始化的。
- 成员的初始化顺序是声明顺序。每个成员的值依次取自：初始化列表、默认初始值、成员类型的默认构造函数。
- 有构造函数的类只能通过构造函数创建：`T x{args};`、`T{args}`、`T(args)` 都是调用构造函数，`T x;` 等于 `T x{};`，调用无参构造函数，没有就报错。
- 构造函数可以重载，按 §6 的规则选择。
- `T() = default;` 生成一个函数体为空的无参构造函数，成员按上面的顺序取值。
- **构造函数不能失败。** 可能失败的构造写成静态工厂函数，返回 `std::expected<T, E>`（§9）。LLVM 自己的代码就是这么写的。
- **构造函数默认就是 explicit 的**，所以 `explicit` 关键字被删掉了。要支持隐式转换，单参数构造函数要标 `implicit`：

```cpp
class string {
public:
    implicit string(std::string_view sv);   // 允许 f("abc") 传给 const string& 参数
};
```

- 转换运算符 `operator T()` 也默认是 explicit 的，要隐式转换就标 `implicit`。
- 每次隐式转换**最多经过一次**用户定义的转换。

**目前实现到哪里（M5）**。两种都已经实现：

- `implicit` 只能写在接受一个实参的构造函数前面（多出来的参数都要有默认参数，和 C++ 一样：`implicit Num(int32_t v, int32_t scale = 10)`），或者转换运算符前面。
- 隐式转换发生在需要某个类型的值的地方：初始化、传参、`return`、赋值的右边。先试内建的转换（§4.2）；不行时才找 `implicit` 的构造函数（目标是类）和 `implicit` 的转换运算符（源是类）。实参到构造函数的参数只能再经过内建转换，所以两个 `implicit` 不会连起来用。
- 候选不止一个时选实参匹配得最好的，一样好就报歧义，让程序把转换写出来。
- 传给 `const T&` 和 `T&&` 参数也可以转换，引用绑到转换出来的临时对象上；`T&` 不行。
- 整数字面量：`optional<uint8_t> f() { return 200; }` 里 200 按构造函数的参数类型 `uint8_t` 检查。类有多个接受整数的 `implicit` 构造函数、参数类型又不同时，字面量按 `int32_t` 算。
- `return local;` 里 `local` 即使不是返回类型，交给 `implicit` 构造函数时也按右值算（C++ 同）。
- **转换运算符**写成 `operator T() const { ... }`，只能在类里面，没有参数，前面不写返回类型，`T` 不能是 `void`。
- **语言自己要 `bool` 的地方**（`if`、`while`、`for`、`?:` 的条件，`!`、`&&`、`||` 的操作数），有 `operator bool` 的类对象直接能用，不需要标 `implicit`。C++ 把这叫 contextual conversion，规则相同。只认 `operator bool` 本身：能转成整数的类不能当条件用。
- 写出来的转换 `bool(x)`、`int32_t{x}`、`static_cast<T>(x)` 可以用没标 `implicit` 的转换运算符。
- 类型不对的时候，如果目标类有一个没标 `implicit` 的构造函数、或者源类有一个没标 `implicit` 的转换运算符刚好能用，报错里会说出来。
- 编译器里，转换不是语法树上的新节点，而是记在表达式旁边的一条记录（"这个表达式用在哪里时要先交给哪个函数"），`--dump-typed-ast` 显示成 `UserConversionExpr`。

- 显式转成**类**类型也一样：`Meters(f)`、`Meters{f}`、`Meters m{f};` 在 `Feet` 有 `operator Meters()` 时调用它，不需要标 `implicit`。规则是先看有没有办法直接从 `f` 造出一个 `Meters`（`Meters` 的某个单参数构造函数接受 `f`，或者 `Meters` 没有构造函数而第一个成员能用 `f` 初始化），有就用它，没有才用转换运算符。C++ 里 `Meters(f)` 可以、`Meters{f}` 对聚合类型不行；Kern 的圆括号和花括号在这里本来就是一个意思（§3.2），所以两种都可以。
- 不变的是：没标 `implicit` 的转换运算符不会帮实参去凑构造函数的参数。`Named(f)` 里 `Named` 只有 `Named(Meters)` 时仍然是错误，和 C++ 一样。

还没有的：类外定义转换运算符。

### 5.3 析构函数

- `~T()`，和 C++ 一样。因为没有异常，所有函数天然都不会抛出，也就没有 `noexcept` 这个关键字。
- 析构顺序和 C++ 一样：局部变量按声明的逆序析构；一个对象先执行析构函数体，再按声明的逆序析构各个成员，最后是基类。
- 临时对象的生命周期按 C++23 的规则，包括 range-for 的修正（P2718）：临时对象活到所在完整表达式结束，按创建的逆序析构；直接绑定到局部 `const T&` 的临时对象活到引用的作用域结束；引用绑的是临时对象的成员或基类（`const Note& r = make().b;`、`const Base& r = Derived{};`）时也一样，活下来的是整个临时对象，析构的也是它（[class.temporary]/6，`test/codegen/run-reference-temporaries.kn`）。成员不需要能复制。
- 按值传递的参数对象属于调用方：它是调用方的临时对象，在调用所在的完整表达式结束时由调用方析构，被调用的函数不析构自己的参数。（C++ 把这一点留给各平台的 ABI 决定。）
- 没有声明析构函数的类，如果有成员需要析构，对象销毁时按声明的逆序析构这些成员。
- `~T() = default;` 算作声明了析构函数，所以这个类也按 §5.4 失去自动生成的拷贝和移动。

### 5.4 拷贝与移动

语义和 C++ 一样：默认按成员拷贝；`std::move(x)` 把 `x` 转成右值；移动构造和移动赋值可以自定义；被移走的对象仍然有效（具体状态由类型自己决定），作用域结束时照常析构。

**只有自动生成的规则被简化了：**

- 用户一个特殊成员都没声明（拷贝构造、拷贝赋值、移动构造、移动赋值、析构）：编译器生成全部五个，前提是所有成员都支持对应操作。这就是 rule of zero。
- 用户声明了其中**任何一个**：其余几个**都不再自动生成**，需要的话自己写或者用 `= default`。

C++ 对应：在 C++ 里，只声明析构函数时，拷贝操作仍然会自动生成（这一行为已被弃用），而 RAII 类型这样被拷贝，往往就是二次释放。Kern 里这种类型默认既不能拷贝也不能移动，代价是要多写几行 `= default`。

- 使用已被移走的对象只给**警告**（和 clang-tidy 的 `bugprone-use-after-move` 一样），不报错，因为它不一定是错的。（警告还没实现。）

**什么时候拷贝，什么时候移动**，和 C++ 一样：

- 用一个有名字的对象去初始化新对象（`T b = a;`、`T b{a};`、按值传参、按值返回成员）是拷贝，调用拷贝构造函数 `T(const T&)`。
- 用 `std::move(a)` 去初始化是移动，调用移动构造函数 `T(T&&)`。类没有移动构造函数时退回到拷贝。
- 用临时值去初始化（`T b = T{1};`、`T b = f();`、`return T{1};`）既不拷贝也不移动，新对象直接在目的地构造。这一条 C++17 起也是保证的。
- `return local;` 返回的是局部变量、按值参数或 `T&&` 参数时，自动当作 `return std::move(local);`，因为这个对象马上就没用了。没有 NRVO，所以这里一定会调用一次移动（或拷贝）构造函数；C++ 的编译器通常会把它也省掉。
- 赋值 `a = b` 调用 `operator=`：`b` 是有名字的对象时选拷贝赋值 `operator=(const T&)`，是右值时选移动赋值 `operator=(T&&)`，没有移动赋值就退回到拷贝赋值。

**编译器生成的版本**（rule of zero 生成的，或者写了 `= default` 的）按声明顺序逐个成员处理：类类型的成员调用它自己的对应操作，其他成员直接复制。它们没有对应的函数，在使用的地方展开。所有成员都是数值、指针，并且没有声明任何特殊成员的类，拷贝和赋值就是一次内存复制。

- 含有 `const` 成员的类没有自动生成的赋值运算符，和 C++ 一样。
- 某个成员不支持某个操作时，外层的类也就没有这个操作；`= default` 这样的操作则直接报错。
- **`= delete` 的特殊成员**算作"用户声明了"，所以其余的也不再生成，这一点和 C++ 一样：`T(const T&) = delete; T(T&&) = default;` 就是只能移动的类型。被删除的拷贝构造让拷贝报"拷贝构造函数被删除"并指向声明；被删除的移动构造**不会退回到拷贝**，`std::move(a)` 初始化直接报错，和 C++ 选中被删除的函数报错一样。成员的拷贝被删除，外层类也不能拷贝。
- 类不能拷贝（或移动、赋值）时，报错信息会说明原因：是它自己声明了特殊成员，还是哪个成员不支持。

### 5.5 聚合类型

- 没有用户声明的构造函数（构造函数模板也算）、所有非静态成员都是 public、没有基类和虚函数的类是**聚合类型**，可以用 `T{a, b}` 或 `T{.x = a, .y = b}` 初始化。
- 成员可以有默认初始值：`double y = 0.0;` 或 `Point origin{1, 2};`。
- `T{a, b}` 按声明顺序初始化成员。列表比成员少时，剩下的成员用自己的默认初始值，没有默认初始值的清零，和 C++ 一样。所以 `T{}` 总是合法的。
- 没有构造函数、但有非 public 成员、有基类或者有虚函数的类不是聚合类型，不能列出值，报错并提示写构造函数；`T{}` 仍然可以，意思同上（C++ 的值初始化）。
- `T{x}` 里的 `x` 本身就是 `T` 时，是拷贝（或移动）`x`，不是用 `x` 初始化第一个成员，和 C++ 一样。
- `T x;`（不写初始值）要求每个成员都有默认初始值，否则报错。这是 §3.2"标量必须初始化"在类上的延伸：C++ 里 `Point p;` 会留下未初始化的成员。
- 含有 `const` 成员的类不能赋值，和 C++ 一样。
- 聚合类型里没给值、也没有默认初始值的类类型成员，用它的默认构造函数创建；没有默认构造函数就报错。

### 5.6 运算符重载

- 可重载的运算符和 C++ 一样，包括 `->`、一元 `*`、`[]`、`()`、`++`/`--`。
- `<`、`<=`、`>`、`>=` 由 `operator<=>` 生成，`!=` 由 `operator==` 生成，和 C++20 一样。
- **不能重载**：`&&`、`||`、`,`、一元 `&`、`->*`。

写法和 C++ 一样：运算符函数就是名字叫 `operator+` 的函数，可以是成员函数（左操作数是 `*this`），也可以是非成员函数（两个操作数都是参数）。

```cpp
struct Vec {
    int32_t x;
    int32_t y;
    Vec operator+(const Vec& o) const { return Vec{x + o.x, y + o.y}; }
    Vec& operator+=(const Vec& o) { x += o.x; y += o.y; return *this; }
    bool operator==(const Vec& o) const { return x == o.x && y == o.y; }
    int32_t& operator[](size_t i);
    Vec& operator++();           // ++v
    Vec operator++(int32_t);     // v++，多出来的参数只是个记号
};
Vec operator*(int32_t k, const Vec& v);   // 2 * v
```

- 操作数里有类对象或枚举值时，`a + b` 就是对运算符函数的调用（枚举自带的只有同类型之间的比较，见 §4.6）。`a` 所属类里名叫 `operator+` 的成员函数，和按下一条找到的名叫 `operator+` 的非成员函数，放在一起按 §6 的规则选一个，和 C++ 一样。
- **非成员运算符函数按操作数找，不按表达式写在哪个模块找。** 候选是这些模块里导出的同名函数：每个操作数的类型里出现的类和枚举所在的模块。"出现"和 §8.3 是同一个定义：类型本身、指针指向的、模板实参里的，任意深度；由模板实例化出来的类算模板所在的模块。本模块自己的运算符不需要导出。使用的地方不需要 import 那个模块：能拿到这个类型的对象，就能用它的运算符，和成员函数一样。
- **运算符函数只能写在它的某个参数的类型里出现的类或枚举所在的模块。** `geom` 可以写 `operator+(const Point&, const Point&)`、`operator*(int32_t, const Point&)`、`operator==(const core::box<Point>&, const core::box<Point>&)`；别的模块不能给 `geom::Point` 补一个 `operator+`。
- 这两条合起来的结果：`a + b` 在整个程序里只有一个含义，写在别的模块的模板体里也一样。两个模块要各写一份 `operator+(A::X, B::Y)`，就得各自叫得出对方的类，也就是互相 import，而模块不允许循环依赖。
- **运算符函数可以是模板**：`template<typename T> bool operator==(const vector<T>& a, const vector<T>& b)`。它和别的运算符函数一样按操作数找，和同名的函数、模板一起按 §8.6 的规则选（普通函数优先，然后是更特殊的模板）。位置规则对模板是按写法检查的：某个参数里要写出本模块的一个类或类模板。`template<typename T> T operator+(const T&, const T&)` 不行，它没有说明是给哪个模块的类用的，按操作数也找不到它。运算符的其他规则里依赖类型的那些（`operator==` 返回 `bool`、后缀形式的标记参数是 `int32_t`）在实例化时检查。
- 代价：不能给别人的类型补运算符。第三方的类没有 `operator==`，就只能写一个具名函数。
- C++ 对应：C++ 靠 ADL 到实参类型的命名空间里找，同时也看表达式所在的作用域，所以谁都可以给别人的类型加运算符，但加在自己命名空间里的那个在别处的模板里找不到；两个翻译单元各加一份不同的是 ODR 违规。Rust 的孤儿规则和这里是同一个思路。
- 内置类型之间的运算不受影响：非成员运算符函数至少要有一个类类型或枚举类型的参数。
- 操作数的个数由运算符决定，写错报错。`=` 和 `[]` 必须是成员函数。
- **`!=` 不能重载**：`a != b` 永远是 `!(a == b)`，所以 `operator==` 必须返回 `bool`。C++20 也会从 `==` 生成 `!=`，但仍然允许另写一个不一致的 `operator!=`。
- `a += b` 调用 `operator+=`，不会从 `operator+` 生成，和 C++ 一样。
- 一元 `&` 对类对象照常取地址。
- 赋值只能对左值做：`T{1} = a;` 报错。C++ 允许对临时的类对象赋值。
- 运算符函数的求值顺序也是从左到右（§7.1）。C++17 规定赋值类运算符先算右边。
- **`operator()`**：只能是成员函数，参数个数不限，可以重载。`o(x)` 里的 `o` 可以是任何表达式（变量、数据成员 `h.add(1)`、函数的返回值 `make()(1)`、临时对象 `Add{3}(4)`），先求值 `o`，再求值实参。同一个类里成员函数和数据成员不能同名，所以 `o.f(x)` 不会有两种读法。
- **`operator->`**（M5）：只能是没有参数的成员函数，返回一个指针。`p->m` 是 `(p.operator->())->m`。可以有 `const` 和非 `const` 两个版本，按对象选。C++ 允许 `operator->` 返回另一个有 `operator->` 的对象然后接着调，Kern 只接受指针。
- 转换运算符见 §5.2。
- **`operator<=>`**（M6）：类的大小比较只写这一个。它必须返回 `std::strong_ordering` 或 `std::partial_ordering`。`a < b`、`a <= b`、`a > b`、`a >= b` 都是先调用 `a <=> b` 再看结果，`operator<` 这四个不能自己写。`==` 不从 `<=>` 生成，要另写 `operator==`，和 C++ 对自己写的 `operator<=>` 的规定一样。
  - 内置类型也有 `<=>`：两个同类型的整数、`char`、指针、同一个枚举得到 `std::strong_ordering`，两个同类型的浮点数得到 `std::partial_ordering`（有一个是 NaN 时是 `unordered`，这时四个关系运算全是 `false`）。`bool` 没有 `<=>`，和它没有 `<` 一样。
  - **两个结果类型是标准库里的枚举**（`lib/std/compare.kn`），存成 `int8_t`：`less` 是 -1，`equal`（`partial_ordering` 里叫 `equivalent`）是 0，`greater` 是 1，`unordered` 是 2。编译器按名字找它们，所以用 `<=>` 的文件要 `import std;`。C++ 里它们是类，值是静态成员，并且可以和字面量 `0` 比较（`(a <=> b) < 0`）。Kern 里写 `c == std::strong_ordering::less`，或者 `std::is_lt(c)`、`is_lteq`、`is_gt`、`is_gteq`、`is_eq`、`is_neq`；因为是枚举，也可以 `switch`。`strong_ordering` 不会隐式转换成 `partial_ordering`。
  - 和 C++ 的差别：没有 `= default` 的 `operator<=>` 和 `operator==`（按成员逐个比较）；不会把 `a < b` 反过来试 `b <=> a`，所以左操作数需要转换、而 `operator<=>` 是右操作数的成员函数时找不到，这时把 `operator<=>` 写成非成员函数。

### 5.7 继承（M8）

- **只能是 public 继承**：`struct Circle : Shape` 或 `class Circle : public Shape`。没有 private/protected 继承，写了报错。`class` 里不写 `public` 也报错：C++ 在 `class` 里默认是 private 继承，Kern 没有，当成 public 会改变代码的意思。虚继承写 `virtual Shape` 或 `virtual public Shape`（`public virtual` 也行）。
- **多个基类和 C++ 一样**：`struct Pipe : Resource, IReader, IWriter`，每个基类都可以有数据。
  - **同一个类可以在基类里出现多次**。不是虚继承时，对象里就有几份：`struct D : L, R`，`L` 和 `R` 都继承 `X`，`D` 里有两个 `X`。这时 `d.x`、`d.get()`、`D*` 转 `X*` 都有歧义，报错，和 C++ 一样；写 `d.L::x`，或者先转成 `L*` 再转。静态成员、成员类型、枚举值在每一份里都一样，不算歧义。`struct Twice : IWide, IShape`（`IWide` 也继承 `IShape`）可以写，但直接基类 `IShape` 永远取不到，给一个警告，和 clang 一样。
  - **虚继承**：`struct L : virtual V`、`struct R : virtual V`、`struct D : L, R`，`D` 里只有一个 `V`，`L` 和 `R` 共用它，`d.v`、`D*` 转 `V*` 都没有歧义。和 C++ 一样，虚基类由**整个对象**的构造函数构造，最先构造、最后析构：`D() : V{3} {}` 里的 `V{3}` 生效，`L`、`R` 构造函数里写的 `V{...}` 这时不执行；只有单独创建 `L` 对象时才执行。所以每个构造函数都要能构造它所有的虚基类（直接的和间接的），没写就用默认构造函数，没有就报错；抽象类不会是整个对象，可以不写。初始化列表里虚基类写在最前面，按它们被构造的顺序。
  - 两个基类有同名成员、派生类自己没有声明时，用到这个名字报**有歧义**，和 C++ 一样；写 `o.IName::id()` 选一个，或者在派生类里声明它。规则就是 C++ 的成员查找：一个类里的声明隐藏它的基类（包括经过虚继承的）里的同名声明。一个函数可以同时覆盖两个接口里同名同参数的虚函数。
  - 一个基类里的函数**不会**覆盖另一个基类里同名同参数的纯虚函数（两者没有关系，和 C++ 一样），这时类仍然是抽象类，要在派生类里覆盖。
  - 虚基类的一个虚函数被两个类分别覆盖（`A : virtual V`、`B : virtual V` 都覆盖 `V::f`），而 `struct AB : A, B` 自己不覆盖时，`AB` 里没有唯一的最终覆盖函数，报错，和 C++ 一样。
- **布局**：和 clang 在同一个平台上给同样的类的布局完全一样（Itanium C++ ABI），`sizeof`、`alignof` 和每个成员、每个基类的偏移都相同（`test/codegen/run-layout.kn` 对照了 21 个类）。规则（`src/ast/RecordLayout.h`）：
  - 有表指针的类（§5.7 虚函数）把它放在偏移 0。**主基类**也在偏移 0，和派生类共用这个指针：它是第一个有表指针的非虚基类；没有的话，是一个只有表指针、没有别的数据的虚基类（"几乎为空"），按基类的顺序深度优先找，跳过已经是某个基类的主基类的那些。所以 `struct C : Data, IShape`（`IShape` 有虚函数，`Data` 没有）里 `IShape` 在开头，`Data` 在它后面。
  - 然后是其余的非虚基类和自己的成员，按声明顺序，各自放在"到目前为止的数据"之后第一个满足对齐的位置。作为基类时，一个类只占它的数据那么多（**dsize**），末尾的填充可以放派生类的成员：`struct A { int64_t x; int32_t y = 0; }; struct B : A { int32_t z; };` 里 `z` 在偏移 12，`sizeof(B)` 是 16。例外是 POD 类：苹果 arm64 上是平凡且标准布局的类（C++11 的 POD），别的平台是 C++03 的 POD（没有用户写的构造函数，没有基类，成员都是 public），和 C 结构体一样不出借末尾填充，这样 C 的 `memcpy` 整个拷贝不会出问题。上面的 `A` 因为成员有默认值，构造函数不平凡，所以不是 POD。
  - 空类（没有表指针、没有数据）做基类或者 `[[no_unique_address]]` 成员时不占空间，放在偏移 0；那里已经有一个同类的对象时往后挪，因为两个同类对象不能在同一个地址：`struct F : E { E e; int32_t x; }` 里成员 `e` 在偏移 1，`x` 在 4，`sizeof(F)` 是 8。
  - 最后是虚基类，每个一份，按基类的顺序深度优先排列。虚基类也能放进前面的末尾填充，空的虚基类不占空间。
  - 拷贝和清零一个类的对象只写它的 dsize 个字节：这个对象可能是一个基类或者 `[[no_unique_address]]` 成员，末尾的填充里是别的成员。
  - 所以 `Circle*` 和指向主基类（以及偏移 0 处的其他基类）的指针是同一个地址；指向别的基类时地址要加上它的偏移，空指针转换后仍是空指针。虚基类的位置取决于整个对象的类（`L` 单独存在时 `V` 紧跟在 `L` 后面，在 `D` 里就在 `R` 后面），所以通过 `L*` 找 `V` 要读虚函数表里记的偏移。这些转换都由编译器完成，和 C++ 一样。
  - LLVM 类型按这些偏移生成，空隙用字节数组填，LLVM 自己的对齐规则放不到那个位置时用 packed 结构体，和 clang 的做法一样（`test/codegen/run-layout-virtual.kn`）。
- **名字查找和 C++ 一样**：基类的成员（数据成员、成员函数、静态成员、成员类型）也是派生类的成员。派生类里声明了同名成员，就把基类里所有同名的都**隐藏**，包括重载。只有赋值运算符例外：每个类都有自己的赋值运算符（写了的或自动生成的），不会用到基类的。
  - 基类是类模板的实例时（`template<typename T> struct Labeled : Box<T>`），基类的成员不用写 `this->` 就能用。C++ 要求写 `this->get()` 或 `typename Box<T>::value_type`，因为它在实例化之前就要检查模板；Kern 的模板在实例化时才检查，这时基类已经确定了，所以直接找得到。基类是模板参数本身（`template<typename B> struct Mixin : B`）时，基类的成员类型仍然要写 `typename B::X`：解析器靠名字判断哪些是类型，不知道 `B` 里有什么。
  - 基类在另一个模块里时，成员类型要带上类名写（`geom::Shape::Kind`），原因同上。
- **访问控制**：protected 成员可以在派生类的成员函数里用，但和 C++ 一样，只能通过派生类自己类型的对象（`this`、或者另一个 `Circle`）访问，不能访问任意一个 `Shape` 的 protected 成员。private 成员派生类不能访问。
- **构造和析构**：基类最先构造、最后析构，和 C++ 一样（虚基类见上面）。构造函数的初始化列表里用基类的名字初始化它，必须写在最前面：`Circle(int32_t r) : Shape{"circle"}, radius{r} {}`。基类来自类模板时，只写模板名也可以（`Labeled(T x) : Box{x} {}`）。没写基类时，用它的默认构造函数，没有就报错。基类来自别的模块、解析器不认识它的名字时，同样可以写 `Shape{...}`：基类的名字在派生类里可见，和 C++ 一样。
- **特殊成员函数**：自动生成的拷贝、移动、赋值、析构把基类当成第一个成员处理，§5.4 的规则不变。有虚基类时自动生成的拷贝也先拷贝虚基类；自动生成的赋值和 clang 一样，经过几个基类就给共用的虚基类赋值几次（C++ 允许）。
- **有基类的类不是聚合类型**（§5.5）：`Circle{1, 2}` 分不清哪些值给基类，报错，要写构造函数。`Circle{}` 可以，每个成员（包括基类的）都用默认值或清零。
  - 有虚基类的类更进一步：它的对象只能由构造函数创建（构造函数要知道自己是不是在构造整个对象）。没写构造函数时，如果每个成员和虚基类都能不带参数地构造，编译器生成默认构造函数，`T x;`、`T x{}` 调用它；否则这两种写法都报错，说明是哪个成员或虚基类不行。
- **转换**：
  - `Circle*` 隐式转成 `Shape*`，`Circle&` 绑定到 `Shape&`、`const Shape&`。临时的 `Circle` 也能绑定到 `const Shape&` 或 `Shape&&`，整个临时对象活到引用结束，析构时析构的是 `Circle`。
  - 重载决议里这种转换和 C++ 一样是"转换"一级，并且**越近的基类越好**：`f(const Named&)` 和 `f(const Shape&)` 都能接受 `Square` 时选后者；转成基类指针比转成 `void*` 好。
  - 反方向用 `static_cast<Circle*>(shape)` 或 `static_cast<Circle&>(shape)`，和 C++ 一样**不检查**对象是不是真的 `Circle`，这是程序员的承诺。引用的 `static_cast` 只用于类和它的基类之间（或者同一类型、加 `const`、转成 `T&&`），对象必须已经存在。从虚基类往下转（`static_cast<L*>(v)`，`V` 是 `L` 的虚基类）报错，和 C++ 一样：`V` 在对象里的位置取决于整个对象的类，只看 `L` 算不出来。
  - **对象切片要明写**：把 `Circle` 按值当成 `Shape` 用（`Shape s = circle;`、按值传参、按值返回、`shape = circle;`）报错，因为结果只有 `Shape` 那一部分，常常不是本意。确实要的话写 `Shape{circle}`，拷贝其中的 `Shape` 部分。C++ 里这些都静默编译通过。
- v0 没有 RTTI，所以没有 `typeid`，`dynamic_cast` 只能转到 `void*`：`dynamic_cast<void*>(p)` 得到 `p` 所在的整个对象的起点（`p` 指向有虚函数的类，可能是对象中间的一个接口）。这和 C++ 一样，只需要虚函数表里记录的偏移，不需要类型信息。标准库的 `default_delete` 用它找到要释放的地址（§11）。其他的 `dynamic_cast` 报错，需要判断类型时用 LLVM 那种手写 `kind` 字段的做法。
- **虚函数**：`virtual`、纯虚函数 `= 0`、类和函数上的 `final` 和 C++ 一样。通过基类的指针或引用调用，执行的是对象实际所属类的那个函数。
  - **覆盖基类的虚函数必须写 `override`**（或 `final`），不写报错。C++ 里不写也算覆盖，这样基类改了签名，派生类的函数会悄悄变成一个新函数；反过来，基类新加一个虚函数，可能悄悄把派生类里一个同名函数变成覆盖。写了 `override` 却没有可覆盖的函数，也报错。析构函数不用写。
  - **有虚函数的类，析构函数自动是虚的**，没写析构函数的也一样。所以 `std::unique_ptr<Shape>`、`std::destroy_at(shape)` 析构的总是对象实际的类。C++ 里忘了 `virtual ~Shape()` 是未定义行为。
  - 覆盖函数的返回类型和基类的一样，或者是协变的：基类返回 `Shape*`/`Shape&`，覆盖函数可以返回 `Circle*`/`Circle&`。`Shape` 可以是 `Circle` 的任何一个基类，包括不在开头的和虚基类，和 C++ 一样；`Shape` 在 `Circle` 里有不止一份时报错。
  - 有纯虚函数（包括继承来、没有覆盖的）的类是**抽象类**，不能创建它的对象：变量、成员、按值的参数和返回值、`T{...}`、`std::construct_at` 都报错。作为别的类的基类可以。
  - **构造和析构期间**，对象是正在构造或析构的那个类，和 C++ 一样：`Shape` 的构造函数里调用虚函数，执行的是 `Shape` 的版本，不是 `Circle` 的。调用的是纯虚函数时，程序打印一条消息后终止（C++ 是未定义行为）。
  - `Shape::area()`、`s.Shape::area()` 这种带类名的调用不经过虚函数表，直接调用那个类的函数，和 C++ 一样。`s.X::f()` 里的 `X` 必须是对象的类或它的基类；基类是类模板的实例时只写模板名（`this->Source::next()`）。
  - 不能是虚函数的：构造函数、静态成员函数、成员函数模板（每个实例都要在表里占一个位置，但做表的时候不知道会有哪些实例）。union 不能有虚函数。纯虚析构函数不支持：有纯虚函数的类本来就是抽象类，它的析构函数总要有函数体。
- **实现**：和 C++ 的通常做法（Itanium ABI）一样，每个有虚函数或虚基类的对象里有一个指针，指向它的类的虚函数表。这个指针在对象的偏移 0；派生类和主基类（见上面的布局）共用这一个指针，所以单继承时 `sizeof` 只多 8 字节。构造函数仍然在所有基类构造完之后、构造自己的成员之前把它改成指向本类的表。表里第 0 项是析构函数，之后依次是主基类的表（被覆盖的项换成覆盖函数）、本类新加的虚函数（包括只覆盖了其他基类的函数的那些，这样通过派生类调用时也能找到）。表前面一个字记录这个指针离整个对象的起点有多远，`dynamic_cast<void*>` 读它；再往前，每个虚基类一个字，记录它离这个指针多远。
  - 主基类是虚基类时，它只在这个类自己的完整对象里（或者没有别的类先占用它时）和这个类共用指针；在更大的对象里它可能在别处，有自己的指针。所以它像其他虚基类一样有自己的表和 VTT 项，两者在同一个地址时，写进去的是共用它的那个类的表，那张表的开头就是它的表。
  - 对象里每个不是主基类的、有表指针的基类（包括虚基类）都有自己的表指针，指向派生类为它生成的一张表：布局是那个基类自己的表，内容是这个对象里最终覆盖它们的函数（`src/ast/Subobjects.h` 按 C++ 的规则对每一份基类分别算）。这些函数要的 `this` 是覆盖它的那个类的地址，不是这个基类的地址，所以表里放的是调整 `this` 再跳过去的小函数（thunk）。每个类的表是为它自己的完整对象生成的，调整量都是常数，不需要 Itanium 的"vcall offset"。
  - 构造函数在所有基类构造完、成员构造前，把对象里所有的表指针都设成本类的；析构函数在开始时也这样做。
  - 有虚基类的类，每个构造函数和析构函数生成两个版本（Itanium 的 C1/C2、D1/D2）：构造整个对象的版本构造和析构虚基类；作为别的对象的基类时用的版本不碰虚基类，多一个参数，指向 **VTT**。这时虚基类在对象里的位置不是它自己的类决定的，所以构造期间要用的表（"`L` 在 `D` 里"的构造表：`L` 的函数，`D` 的偏移）由整个对象的类生成，放在 VTT 里一层层传下去。KIR 里这两个版本分别是 `func f` 和 `func f base`，后者调用时写成 `call base`（`test/kir/virtual-bases.kn`）。
  - 所以有虚基类的基类只能由构造函数的"基类版本"构造。初始化列表里写 `B(...)`、`B{...}`，调用 `B` 的构造函数（拷贝、移动构造函数绑定到那个对象，是临时值的话绑定到临时对象）。别的写法得到的 `B` 值（函数返回的 `B`、`c ? B{1} : B{2}`、转换运算符）是一个完整的对象，带着它自己的虚基类，不能直接放进基类的位置，所以先放在临时对象里，再用移动构造函数移进来，和 gcc、clang 一样（CWG2403）。没有虚基类的基类仍然直接在原地构造（C++17 的保证），和 gcc 一样；clang 这时也先放临时对象再移动，所以移动构造函数有副作用时两者的输出不同。
  - 没有自己的析构函数的类（没有虚函数、没写析构函数）也按析构函数的顺序析构：成员倒序，整个对象最后再倒序析构虚基类，作为别的对象的基类时不碰虚基类（`test/codegen/run-virtual-base-init.kn`）。
  - 协变返回：返回类型的基类不在开头（或者是虚基类）时，表里放的 thunk 在调用之后把结果转成基类的指针或引用（空指针保持空，虚基类读表里的偏移）。
  - 每个用到这个类的模块都生成一份表（`linkonce_odr`），链接器保留一份。有虚函数的类不可平凡拷贝（拷贝要重新设置表指针）。

---

## 6. 函数

- 写法和 C++ 一样：返回类型写在前面，或者用尾置返回类型。
- **返回类型可以从函数体推导**（M7）：`auto f()`、`auto& f()`、`const auto& f()`，规则和 C++14 一样。第一条带值的 `return` 定下类型（`auto` 去掉 `const` 和引用；`auto&` 保留 `const`），以后每条 `return` 推出的类型都必须相同，否则报错；没有带值的 `return` 时是 `void`。函数可以在推出类型之后递归调用自己，之前调用报错。`return nullptr;` 推不出类型。
  - 调用的地方需要知道类型时，被调用的函数体会被提前检查，所以函数写在调用之后也可以（Kern 的声明本来就不分先后）。
  - **导出的普通函数、导出的类的成员函数不能这样写**，要写出返回类型：别的模块只看声明，类型来自函数体，就等于把函数体变成了接口的一部分，改函数体就要重编所有用户。模板（包括类模板的成员、成员函数模板）、没导出的函数、lambda 可以。和 C++ 不同的地方只有这一条。
  - 没导出的 `auto` 函数可以被导出模板的函数体调用；模板在别的模块里实例化时，在那里检查这个函数体以得到类型（不生成代码），它的函数体也算进模块的接口哈希，改了函数体用户会重编（`test/modules/deduced-return.kn`）。
  - 推导返回类型的成员函数要在类里定义；`auto&&` 返回还没有做。
- 支持默认参数（见下面）和函数重载。
- **重载决议简化为三个等级**：
  1. 精确匹配（包括加 `const`、引用绑定）；
  2. 无损拓宽，或者派生类指针/引用转成基类；
  3. 一次 `implicit` 用户定义转换。

  最佳候选的判定和 C++ 一样：每个参数都不比其他候选差，并且至少有一个参数更好。找不到就报歧义错误。
- 没有候选能接受时，每个候选一条 note，说出原因：参数个数不对时说它接受几个（"candidate: 'h(int32_t)': it takes 1 argument"），否则说哪个实参转换不过去（"argument 1 has type 'const char*', which does not convert to 'int32_t'"，运算符说 operand），因为约束不成立而不是候选的模板说是哪个约束。clang 也是每个候选说一个原因。有模板因为约束被排除时，错误不说"没有接受 N 个实参的重载"，因为那些模板可能正好接受 N 个（`test/sema/overloads.kn`、`operators.kn`）。
- 同为精确匹配时，有三条决胜规则，都和 C++ 一样：对象不是 `const` 时，`T&` 参数优先于 `const T&`；实参是右值时，`T&&` 优先于 `const T&`（移动就是这样胜过拷贝的）；在非 `const` 对象上调用成员函数时，非 `const` 的版本优先。`const` 对象只能调用 `const` 成员函数。
- 实参要先转换（数值变宽，或者经过 `implicit` 的构造函数、转换运算符）才能绑定到引用时，绑定的是转换出来的临时对象。这时 `T&&` 也优先于 `const T&`，和 C++ 一样（[over.ics.rank]/3.2.3）：`void f(const string&); void f(string&&);`，`f("text")` 调用第二个。
- 整数字面量本身没有类型（§1），在重载里它只可能传给数值类型的参数。这样筛完只剩一个候选，或者所有候选在这个位置的参数类型相同时，字面量取这个类型；否则按 `int32_t` 参加比较。
- 同名函数的参数表必须不同（成员函数还可以只差一个 `const`）。只有返回类型不同是错误。`extern "C"` 函数不能重载。
- 模板实参推导完以后，传给"不是模板参数"的那些参数的整数字面量照样取参数的类型：`template<typename T> T f(T a, uint8_t b)` 可以写 `f(x, 6)`。
- **默认参数**和 C++ 一样：`int32_t parse(std::string_view s, int32_t base = 10);`，调用时可以从后往前省略有默认值的实参。
  - 每次省略都在**调用的地方重新求值**，在给出的实参之后求值；它造出的临时对象活到调用所在的完整表达式结束。默认值里的名字在函数声明的地方查找（成员函数在类的作用域里），和调用处 import 了什么无关；看不到前面的参数、局部变量和 `this`，和 C++ 一样。
  - 有默认值的参数后面的参数也都要有默认值（参数包除外，参数包本身不能有默认值）。
  - **默认值只写在第一个声明上**：先声明后定义时、成员函数在类外定义时，定义上再写默认值报错。C++ 允许后面的声明再补默认值，同一个函数在不同位置能省略的实参就不一样，Kern 不这样做。
  - 所有参数都有默认值的构造函数也是默认构造函数，`T x;`、`std::array<T, N>`、成员的默认初始化都会用它。
  - 只有 `operator()` 和 `operator[]` 可以有默认参数，其他运算符总是拿到全部操作数，和 C++23 一样。`o[i]` 只有一个下标（C++23 的多下标 `o[i, j]` 还没有），所以 `operator[]` 下标之后的参数都要有默认参数，用处是标准库的检查带上调用处的 `std::source_location`（§10）。
  - `T(const T&, int32_t n = 0)` 也是拷贝构造函数（移动构造同理），和 C++ 一样：每次拷贝，包括成员逐个拷贝和容器里的拷贝，都传入默认值。`= default` 的拷贝/移动构造函数不能有多余的参数。
  - 默认参数不属于函数类型：经过函数指针调用要给全部实参。模板实参不从默认值推导（`template<typename T> T pick(T a, T b = T{})`，`pick(3)` 里 `T` 从 `a` 推出）。
  - 函数模板的实例（包括类模板的成员）在调用第一次省略某个实参时才检查那个默认值，所以对某些类型无效的默认值，只要不省略就不报错，和 C++ 一样。普通函数的默认值和函数一起检查。默认值调用自己（`int32_t f(int32_t n = f())`）报错。
  - 跨模块：默认值在调用方的模块里求值，所以它可以用定义模块里没有导出的函数和常量；这些名字跟默认值一起算进模块的接口，改了默认值，调用方会重编（`test/modules/default-args.kn`）。
  - 默认值里不能写 lambda（§6.1）。
- **`= delete`** 和 C++ 一样，可以写在任何函数上，包括普通函数、成员函数、构造函数、运算符和函数模板：被删除的函数照常参加重载决议，选中它就报错，并指向声明。典型用法是 `int32_t half(double) = delete;` 挡住会隐式转换的调用，以及删掉拷贝操作（§5.4）。取被删除函数的地址也报错。`= delete` 只能写在第一个声明上，被删除的函数不能有函数体。析构函数不能 `= delete`：Kern 的对象生命周期结束时总要析构。
- 没有 C 风格变参，`extern "C"` 声明除外。传给 `...` 的实参按 C 的调用约定提升：比 32 位窄的整数、`bool`、`char` 提升为 `int32_t`，`float` 提升为 `double`。
- **有返回值的函数，每条执行路径都必须以 `return` 结束**，否则是编译错误。在 C++ 里走到函数末尾是 UB。检查只看语句结构，不看条件的值，例外有两个：`while (true)` 和 `for (;;)` 里面没有 `break` 就认为不会结束；调用 `[[noreturn]]` 函数的语句（`std::panic(...);`）之后也不会继续。`main` 保留 C++ 的特例，走到末尾等于 `return 0`。函数体里有解析器读不懂、丢掉的语句时不做这个检查，`[[noreturn]]` 函数的检查也一样：丢掉的可能正是 `return`，再报一个"走到末尾"只是重复同一个错误。
- 没有 `inline` 关键字。模块内没有 ODR 问题，跨模块的内联由编译器决定：-O1 及以上用 ThinLTO，按整个程序的调用图决定把哪些函数内联到别的模块里（§15）。
- 命名空间作用域的 `static`（内部链接）去掉了，因为不 `export` 就已经是模块私有的。
- 保留属性 `[[nodiscard]]`、`[[noreturn]]`、`[[no_unique_address]]`、`[[maybe_unused]]`、`[[fallthrough]]`、`[[deprecated]]`。已经实现的是前两个、`[[no_unique_address]]`（§5.1）和 `[[fallthrough]]`（§7.3）：
  - **`[[nodiscard]]`** 写在函数前面（`export`、`template<...>` 之后，返回类型之前），或者写在类的 `struct`/`class` 关键字后面：`struct [[nodiscard]] Status { ... };`。位置和 C++ 一样。函数必须有返回值。
  - 一条表达式语句（以及 `for` 的第三部分）把这样的值丢掉时，编译器给**警告**，程序照样编译。对函数：调用的结果被丢掉。对类：一个刚算出来的这种类型的值被丢掉，也就是某个函数或运算符按值返回的；写一个变量的名字、或者 `Status{2};` 这样自己造一个不算。括号不改变结果，`?:` 的两个分支也算。
  - **确实不要这个值就写 `void(f());`**。`void(e)` 和 `static_cast<void>(e)` 对 `e` 求值然后丢掉，这是它们唯一的用途。
  - 警告是编译器的第一种警告。它在检查函数体时给出，所以没有重编的模块（§2.4 的缓存）不会再报一遍，和 make 下的 C++ 一样。模板里的同一处只报一次，不管实例化了多少个。还没有 `-Werror`。
  - **`[[noreturn]]`** 写在函数前面，包括 `extern "C"` 声明：`[[noreturn]] extern "C" void abort();`。函数的返回类型必须是 `void`。和 C++ 不同的是 Kern **检查它说的是不是真的**：函数体里不能有 `return`，也不能走到末尾（判断方法和"有返回值的函数必须 return"是同一个），否则是错误。C++ 里 `[[noreturn]]` 函数返回了是 UB。`extern "C"` 的声明没有函数体，只能相信。
  - 构造函数、析构函数、转换运算符前面不能写属性；属性不能带参数（`[[nodiscard("原因")]]`）。

### 6.1 lambda（M7）

写法和 C++ 一样：`[捕获](参数) mutable -> T { 函数体 }`。`mutable`、`constexpr`、`static` 可以按任意顺序写，各写一次（C++23）。`constexpr` 写不写都一样：lambda 本来就能在编译期调用（§10）。`static` 只能用在什么都没捕获、不是 `mutable` 的 lambda 上（和 C++ 一样，否则报错）；这样的 lambda 不写也是 `static` 的（见下面的实现），写了以后泛型的也是。没有参数可以省掉 `()`；没写 `-> T` 时返回类型从函数体推导，规则同上面的 `auto f()`。参数里有 `auto`（`[](const auto& a, const auto& b)`）或者写了 `[]<typename T>(T x)` 就是泛型 lambda。

- **闭包类型**：每个 lambda 表达式是一个自己的类的对象。捕获的变量是它的成员；`operator()` 是 `const` 的，写了 `mutable` 才不是，所以不可变 lambda 里给按值捕获的变量赋值报错。泛型 lambda 的 `operator()` 是成员函数模板，调用时实例化。函数模板里的 lambda，每个实例化各有一个闭包类型。
- **捕获**：`x`（拷贝）、`&x`（引用）、`x = e` 和 `&x = e`（用 `e` 初始化的成员，`x = std::move(p)` 把只能移动的对象放进去）、`this`、`*this`（对象的拷贝），开头可以写默认捕获 `[=]` 或 `[&]`，后面再跟单独的捕获。规则和 C++ 一样：同一个名字捕获两次、`[=, x]`、`[&, &x]` 报错；命名空间作用域的常量不用捕获；按值捕获不能拷贝的对象报错，提示改成引用或者 `x = std::move(x)`；lambda 里的 lambda 捕获的是外层 lambda 捕获的东西。
- **`constexpr` 局部变量**（整数、`bool`、`char`、枚举）在 lambda 里直接当常量用，不用捕获，和 C++ 一样（用它的值不算 odr-use）。
- **捕获了东西的闭包不能赋值**，可以拷贝、移动（成员都能的话），和 C++ 一样；什么都没捕获的可以赋值。
- 模板里的 lambda，参数可以用外层的参数包：`[](void* p, Args... args)`，参数个数跟着包走。
- **什么都没捕获的 lambda 能隐式转成函数指针**（§4.3），类型由 `operator()` 的参数和返回类型决定：`using Unary = int32_t(*)(int32_t);` 之后可以写 `Unary f = [](int32_t x) { return x + 1; };`。捕获了东西的、参数类型对不上的，报错时说明原因。编译期也能转（§10）。
- **函数之外的 lambda**：可以写在命名空间作用域和类的 `static` 成员的 `constexpr`、`constinit` 变量的声明里（`constexpr auto twice = [](int32_t x) { return x * 2; };`、`constexpr Unary P = [](int32_t x) { ... };`），以及命名空间作用域和类里的 `static_assert` 里、枚举的值里（§4.6），和 C++ 一样。周围没有局部变量，所以不能有默认捕获 `[=]`、`[&]`，不能捕获 `this`（C++ 也报错），常量不用捕获；初始化捕获 `[k = 5]` 可以，闭包对象就是一个有成员的类的常量。类模板的 `static` 成员里的，每个实例化各有一个闭包类型（`test/codegen/run-constexpr-lambda.kn`、`test/sema/lambda-outside-functions.kn`）。

**和 C++ 不同的地方：**

- **`[=]` 不隐式捕获 `this`**。C++ 里 `[=]` 看起来是"全拷贝"，实际只拷贝了 `this` 指针，对象死了 lambda 就悬空了；C++20 已经把这种用法标为废弃。Kern 里在 `[=]` 的 lambda 里用成员或 `this` 报错，提示写 `[=, this]`（指针）或 `[=, *this]`（拷贝对象）。`[&]` 照旧隐式捕获 `this`。
- **直接返回按引用捕获了局部变量的 lambda 报错**：`return [&] { return local; };`、`return [&p] {...};`（`p` 是按值的参数）。函数返回后这些变量就没了，C++ 照样编译，调用时读的是死掉的对象。只查 `return` 后面直接写的 lambda（转成 `std::function` 返回的也查）；先放进变量再返回的查不出来。捕获的是引用变量（`int32_t& r`）不报错，它引用的东西可能还活着。
- 隐式捕获哪些变量，是在检查函数体之前从函数体里出现的名字定下来的（泛型 lambda 的函数体要等调用时才检查，所以只能这样）。结果和 C++ 一样，只有一处会多捕获：名字只出现在 `requires` 表达式里（不求值）也会被捕获。
- **还没有**：捕获参数包（`[args...]`、`[...xs = std::move(xs)]`）；`x{e}`、`x(e)` 形式的初始化捕获（写 `x = e`）；lambda 上的 `requires` 子句；默认成员初始化、默认参数里的 lambda；泛型 lambda 转成函数指针。

实现上，lambda 每被检查一次就造一个闭包类型（类名 `lambda`）：先算出捕获，建好成员，再在 lambda 所在的地方检查 `operator()` 的函数体（泛型的除外），函数体只看得到外层函数外面的名字（模板参数等）和自己的成员，看不到外层的局部变量。按引用捕获的成员是指针，用的时候自动解引用。符号名是外层函数的符号加上 lambda 在其中的序号（`_KZ4mainE0_6lambdaocl...`，和函数里的枚举一样）。什么都没捕获的 lambda 的 `operator()` 是 `static` 的（C++23 允许 `static operator()`，Kern 对这种 lambda 自动这样做），调用时不传对象，函数指针直接指向它；转换运算符由编译器生成，函数体就是"返回 `operator()` 的地址"，不需要 C++ 实现里常见的转发函数。普通函数里的 lambda 的 `operator()` 是内部链接；模板代码里的（包括泛型 lambda 的实例化）每个用到的模块各生成一份，链接时留一份。别的模块的 `auto` 函数为了推导返回类型在本模块检查时，里面的 lambda 的 `operator()` 也在本模块生成。函数之外的 lambda，符号名里换成常量的符号（`_KZ10_K1L.constE0_6lambdaocl...`，Itanium C++ ABI 也是按变量命名），`operator()` 和模板代码一样在每个用到它的模块生成一份：别的模块拷贝常量时也要用它。序号按声明数：每个顶层声明、类的每个成员从 0 开始。`static_assert` 和枚举的值里的 lambda 只在编译期执行，不进程序。

测试：`test/codegen/run-lambda.kn`、`run-lambda-generic.kn`，`test/sema/lambda.kn`，`test/parse/lambda.kn`，跨模块和缓存：`test/modules/lambda.kn`。

**`std::function<R(Args...)>`（M7，`lib/std/functional.kn`）**：把任何能用 `Args` 调用、结果能转成 `R` 的对象装进一个类型。写法和 C++ 一样，就是一个偏特化（§8.3）：`template<typename R, typename... Args> class function<R(Args...)>`。

- 能从函数名、函数指针、lambda（捕获了东西的也行）、有 `operator()` 的对象构造（`implicit`），要求能拷贝；`R` 是 `void` 时结果直接丢掉。`mutable` lambda 也行：`operator()` 是 `const` 的，但它调用的是存下来的那个对象本身，和 C++ 一样。
- 有默认构造、`nullptr`、拷贝、移动、从可调用对象赋值、`= nullptr`、`()`、`operator bool`、`== nullptr`、`swap`。从空函数指针（以及任何和 `nullptr` 相等的对象，比如别的签名的空 `std::function`）构造得到空的，和 C++ 一样。
- 构造不了时，报错会说是哪一条不满足：`'NoCall' has no 'operator()'`、`a function of type 'int32_t(int32_t, int32_t)' takes 2 arguments, but 1 was given`。
- 存放：16 字节以内、对齐不超过 8 的对象直接放在 `function` 里面（函数指针、捕获一两个指针的 lambda），更大的放在堆上，和 libstdc++ 一样；`sizeof(std::function<...>)` 是 32 字节（16 字节放对象或指针，一个调用函数的指针，一个负责拷贝、移动、销毁的指针）。两个指针都指向模板里没捕获东西的 lambda 转成的函数，每种被存放的类型一对。存放区是一个 `union`，所以在里面造别的类型的对象不违反别名规则（§11）。
- 和 C++ 的差别：调用空的 `std::function` 是 `std::panic`（C++ 抛 `std::bad_function_call`，Kern 没有异常）；没有 `target()`、`target_type()`（没有 RTTI）；不支持只能移动的对象（C++23 的 `std::move_only_function` 也还没有）。
- 实现这个类型顺带补上的语言部分：`void` 和引用能做任何模板的实参（§8.1）；`requires` 表达式的参数可以是参数包（`requires(F& f, Args&&... args)`，§8.7）；上面说的 lambda 用外层参数包；`return g();`（§7）。
- 测试：`test/codegen/run-function.kn`、`run-function-empty.kn`，`test/sema/function.kn`。

---

## 7. 语句与表达式

### 7.1 表达式

- 运算符和优先级都和 C++ 一样，保留 `++`、`--` 和三元运算符。
- **没有逗号运算符**，逗号只做分隔符。
- **求值顺序全部从左到右**，包括函数参数和二元运算的两个操作数。
- **条件必须是 `bool`**：`if (p)`、`while (n)` 都不允许，要写 `if (p != nullptr)`、`while (n != 0)`。`!` 也只能作用于 `bool`，`!p`（`p` 是指针）不允许。
- **赋值不能直接作为条件**：`if (a = b)` 报错。其他地方赋值仍然是表达式，`a = b = c` 可以用。
- `sizeof(T)`、`alignof(T)` 和 C++ 一样，类型是 `size_t`，类的布局和 clang 给的相同（§5.7）；没有成员的类占 1 个字节。目前只能写类型，`sizeof(表达式)` 还没有实现。
- `c ? a : b` 的两个分支必须是同一类型（指针和 `nullptr` 除外）。两个分支都是同一类型的左值时结果是左值，否则是右值，和 C++ 一样。`const T& max(const T& a, const T& b) { return a < b ? b : a; }` 靠的就是这一条：结果如果是右值，返回的就是临时对象的引用。
- `T(x)` 在 `T` 不是类类型时是显式转换，等于 `static_cast<T>(x)`。模板里写 `T(1)`，`T` 是 `double` 或者是一个有构造函数的类都能用。

### 7.2 控制流

- `if`、`if (init; cond)`、`if constexpr`、`while`、`do-while`、C 风格 `for`、range-for `for (auto& x : v)`，都和 C++ 一样。
- 返回 `void` 的函数里可以写 `return g();`，只要 `g()` 也是 `void`，和 C++ 一样。泛型代码靠它把调用的结果原样交出去，不用区分有没有返回值。
- **range-for** 的含义和 C++ 的定义一样，就是下面这段代码，编译器也是照这样展开的（`--dump-ast` 能看到）：

  ```cpp
  auto&& range = v;                 // 三个变量的名字程序里写不出来
  auto begin = range.begin();
  auto end = range.end();
  for (; begin != end; ++begin) { auto& x = *begin; ... }
  ```

  - `v` 必须是有成员函数 `begin()` 和 `end()` 的类。迭代器可以是指针，也可以是有 `*`、`++`、`==` 的类；`begin()` 和 `end()` 的返回类型可以不同（C++17 起）。C++ 还接受 C 数组和非成员的 `begin(v)`/`end(v)`（靠 ADL），Kern 两样都没有。
  - `v` 是 `const` 时调用的是 `const` 的 `begin()`，元素也就是 `const` 的：`for (auto& x : c)` 里的 `x` 改不了。
  - `v` 这个表达式里的临时对象都活到循环结束（C++23，P2718），所以 `for (auto x : f().items())` 没有悬垂引用。提前 `break`、`return` 时它们照常析构。
  - 循环变量不能是 `constexpr`。还没有 C++20 的 `for (init; x : v)`。
- 局部变量可以写 `auto&& r = e;`：`e` 是还在用的对象时 `r` 是它的普通引用，是一个值时 `r` 是右值引用，这个值活到 `r` 的作用域结束。
- **没有 `goto`。**

### 7.3 switch

```cpp
switch (c) {
    case Color::Red:   paint(1); break;
    case Color::Green: [[fallthrough]];
    case Color::Blue:  paint(2); break;
}
```

- 每个非空的 `case` 必须以 `break`、`return`、`continue`、panic 结束，或者写明 `[[fallthrough]]`，否则报错。
- 对 `enum class` 做 `switch` 时，如果没有 `default`，就必须覆盖所有枚举值，否则报错。
- 只能对整数、`char` 和 `enum class` 做 `switch`。

**目前实现到哪里（M4j、M4k）**。三种 `switch` 都已经实现；以 panic 结尾还没有（要等标准库）。枚举的部分见 §4.6，其余细节：

- **连着写的标签共用后面的语句**：`case 1: case 2: f(); break;`。标签后面什么都没有、直接是下一个标签，不算"非空的 case"，不需要 `[[fallthrough]]`。
- **"结束"是按结构判断的**，和"函数是否一定返回"用同一套分析：最后是 `break`/`return`/`continue`，或者 `if`/`else` 两边都结束，或者不会结束的循环。不看条件的值。
- **最后一个 case 也要结束**，不能靠"后面没有了"。这样以后在它后面再加一个 case 不会改变它的含义。最后一个 case 里写 `[[fallthrough]]` 是错误。
- **`[[fallthrough]];` 只能是一个 case 的最后一条语句**。写在别处（`if` 里面、语句中间）报错。
- **每个 case 的语句是一个作用域**。`case 1: int32_t v = 1; break; case 2: return v;` 里第二个 `v` 是未声明的名字。C++ 里这是"跳过了变量的初始化"的错误，要自己加花括号；这里不存在一个 case 从别的对象的生命期中间开始的情况，`[[fallthrough]]` 之前本 case 的局部对象先析构。
- **case 的值是常量表达式**，可以用模板的值参数和 `sizeof`。它的类别要和 `switch` 的值一样（整数对整数，`char` 对 `char`），宽度不要求一样，但值必须是那个类型能表示的：对 `uint8_t` 写 `case 256:` 或 `case -1:` 报错，而不是像 C++ 那样悄悄截断成永远匹配不上或者匹配到别的值。同一个值出现两次报错；在模板里是实例化时才知道值，那时报。
- **`case`/`default` 只能直接写在 `switch` 的花括号里**，不能在里面的循环或块里（Duff's device）。`default` 最多一个，位置不限。
- **`break` 离开 `switch`，`continue` 作用于外面的循环**，和 C++ 一样。两者要析构的局部对象范围不同。
- `switch (init; cond)` 还没有。`bool` 不能 `switch`，报错里建议用 `if`。
- 生成的代码：KIR 里是一条 `switch` 指令，LLVM IR 里也是一条，用跳转表、二分还是比较链由 LLVM 决定。

测试：`test/codegen/run-switch.kn`、`test/sema/switch.kn`、`test/parse/switch.kn`、`test/kir/switch.kn`。

---

## 8. 模板

### 8.1 和 C++ 一样的部分

```cpp
template<typename T>
concept Ordered = requires(const T& a, const T& b) {
    { a < b } -> std::same_as<bool>;
};

template<Ordered T>
const T& max(const T& a, const T& b) { return a < b ? b : a; }

template<typename T>
class vector { ... };

auto m = max<int32_t>(1, 2);
void f(Ordered auto x);
```

- 类模板、函数模板、别名模板、变量模板。
- concepts、`requires` 子句、`requires` 表达式、简写的 `auto` 参数。
- 非类型模板参数：整数、`bool`、`enum class`。
- `if constexpr`、`static_assert`。
- 依赖名字的 `typename` 和 `template` 消歧义符。
- **任何类型都能做模板实参**，包括 `void`、引用和函数类型，和 C++ 一样。模板拿它做了不允许的事（`T v;` 而 `T = void`），在模板里那一行报错，再加一条注释指出这个实例化是在哪里用到的。`std::vector<void>` 因此会报一串错（每个用到 `T&` 的成员各一条），这和 clang 差不多；C++ 标准库靠 concepts 先挡住，Kern 的 `std` 目前没有这样挡。
- **默认模板实参**：`template<typename T, typename D = default_delete<T>>`、`template<typename T, size_t N = 16>`。默认值可以用它前面的参数；有默认值的参数后面的参数也都要有（参数包除外，参数包不能有默认值）。类模板和别名模板少写的实参取默认值，`unique_ptr<Node>` 和 `unique_ptr<Node, default_delete<Node>>` 是同一个类。函数模板里，从实参推不出来的参数取默认值：`template<typename T, typename U = T> T exchange(T& obj, U&& value)` 用 `exchange(p, nullptr)` 调用时 `U` 是 `T`。默认值在模板所在的模块里解析，和使用的地方 import 了什么无关。全部参数都有默认值时仍然要写 `<>`：`buf<> b;`。
- 实现方式是单态化。相同的实例化在不同模块里会合并（LLVM 的 `linkonce_odr`）。

### 8.2 去掉的部分

| 去掉 | 替代 |
|---|---|
| SFINAE：签名替换失败时不报错，而是把这个候选移除 | 替换失败直接报错。要按条件启用候选，用 `requires` |
| `std::enable_if` | `requires` |
| 函数模板特化 | 重载 |
| 模板模板参数 | 暂不支持 |
| 递归模板元编程 | `constexpr` 函数（§10） |

### 8.3 全特化（customization point）和偏特化

```cpp
// core 里：主模板只声明、不定义
export template<typename T> struct hash;

// 用户模块里
template<> struct std::hash<Point> {
    uint64_t operator()(const Point& p) const { ... }
};
```

- 只允许**类模板的全特化**，写法和 C++ 一样。函数模板不能特化，需要时写重载。
- 主模板可以只声明不定义（`template<typename T> struct hash;`）。这时每个用到的 `hash<X>` 都要有特化，否则报错。
- **特化只能写在两个地方**：主模板所在的模块，或者实参里出现的某个类或枚举所在的模块（`gfx` 里可以写 `hash<Color>`）。"出现"不限于直接作为实参：穿过指针、穿过别的模板的实参都算，本模块的类模板实例化出来的类也算。`geom` 里可以写 `hash<Point>`、`hash<Point*>`、`hash<core::pair<Point, Point>>`、`hash<Line<int32_t>>`（`Line` 是 `geom` 的模板）；不能写 `hash<int32_t>`，也不能写 `hash<core::pair<int32_t, int32_t>>`。
- 这条规则保证两件事。凡是能写出 `hash<pair<Point, Point>>` 的地方，一定叫得出 `Point`，也就读过 `Point` 所在的模块，所以一定能看到这个特化。两个模块要各写一份同样的特化，就得各自叫得出对方的一个类，也就是互相 import，而模块之间不允许循环依赖。同一个特化写了两次，或者写在它已经被用过之后，都在语义分析时报错。
- 同一个模块里特化的先后顺序没有影响：一个特化的实参用到了另一个特化的类（`hash<box<Point>>` 和 `box<Point>`），后者写在后面也可以。
- 特化是它所在模块的一个普通的类：成员函数在那个模块里编译一次，别的模块调用它们。名字仍然按模板算，`geom` 里写的那个特化叫 `core::hash<geom::Point>`。
- 在特化内部，模板的名字单独写就是这个类自己（`hash* next;`），和 C++ 一样。
- 增量编译：特化算作"让它能写在这里"的那个名字的一部分，上例里是 `geom` 的 `Point`（写在主模板的模块里时是模板的名字；实参里有本模块的几个类时取第一个）。用到这个特化的代码本来就依赖实参里的每个名字。改特化的成员函数体，只重编它所在的模块；改它的成员或者成员函数的签名，用到这个名字的模块重编。

C++ 对应：在 C++ 里，两个翻译单元写出不同的特化，或者有的看到了特化、有的没看到，都是 ODR 违规，属于不要求诊断的 UB。

**类模板偏特化（M7）**：写法、含义都和 C++ 一样。

```cpp
template<typename F> class function;                       // 主模板只声明
template<typename R, typename... Args>
class function<R(Args...)> { ... };                        // 拆开函数类型

template<typename T> struct hash<T*> { ... };              // 所有指针
template<typename T> struct hash<geom::Box<T>> { ... };    // 写在 Box 的模块里
template<typename T, typename... Ts> struct List<T, Ts...> { T head; List<Ts...> rest; };
template<typename T> requires Small<T> struct C<T*> { ... };
```

- 用到 `X<args>` 时，先找全特化；没有的话，对每个偏特化像函数模板一样从实参推导出它自己的参数（能穿过指针、引用、`const`、别的模板的实参、函数类型的返回类型和参数），再把推导结果代回尖括号里，得到的必须**正好**是 `args`；有 `requires` 的还要满足它。都不合适就用主模板。
- 引用要种类相同才匹配：`X<U&&>` 不匹配 `X<int32_t&>`。尖括号里的 `U&&` 不是转发引用，那条规则只对函数参数成立，和 C++ 一样（M7 之前这里会把 `U` 推成 `int32_t&`、再折叠成 `int32_t&`，错误地匹配上）。
- 合适的不止一个时，选**最特化**的：它能接受的实参别的都能接受，反过来不行（`hash<const T*>` 比 `hash<T*>` 特化）。两个能接受的实参一样时，约束更强的那个胜出（和函数模板的规则一样，§8.7）。选不出来就报"有歧义"，列出所有合适的偏特化。`P<T, int32_t>` 和 `P<int32_t, T>` 遇到 `P<int32_t, int32_t>` 就是这样，和 C++ 一样。
- 声明时检查：主模板必须是类模板；实参个数、类型/值和主模板的参数对得上（包展开只能对主模板的参数包）；偏特化的每个参数都必须出现在实参里能推导的位置（C++ [temp.class.spec]/8）；和主模板一模一样（`template<typename T> struct box<T>`，没有 `requires`）报错；同样的实参、同样的约束写两次报错；偏特化必须有定义。
- **写在哪里**的规则和全特化一样：主模板所在的模块，或者实参里出现的某个本模块的类、类模板、枚举所在的模块（按写出的名字找，因为偏特化的实参里有还不知道是什么的参数）。所以 `geom` 里能写 `hash<Box<T>>`，不能写 `hash<T*>`。理由也一样：能写出 `hash<geom::Box<int32_t>>` 的代码一定读过 `geom`。由此还能推出：偏特化不可能在它适用的类已经被用过之后才出现，所以不用像全特化那样检查。
- 从偏特化做出来的类，名字、修饰名都按主模板算（`hash<geom::Box<int32_t>>` 还是 `core::hash<...>`），代码是偏特化里写的那份，名字在偏特化所在的模块里查找。和主模板的实例化一样，它在用到它的模块里编译（`linkonce_odr`），不像全特化那样只在一个模块里编译一次：它的代码依赖推导出的参数。
- 增量编译：偏特化的全文算作"让它能写在这里"的那个名字的一部分（同全特化），从偏特化做出来的类还依赖这个名字。改偏特化的任何地方，它所在的模块和用到它的模块重编。
- 值参数只能从单独写的参数名推导：`Arr<T, N>` 能推出 `N`，`Arr<T, N + 1>` 不行，和 C++ 一样。
- 和 C++ 的差别：成员函数要写在类里面（类模板的成员函数目前都是这样）。

### 8.4 类型 trait

- `std::is_trivially_copyable_v<T>`、`std::is_same_v<A, B>` 等名字和 C++ 一样，但由编译器内建实现，不是靠特化写出来的。
- 已经有的四个：`std::is_trivially_copyable_v<T>`、`std::is_trivially_destructible_v<T>`、`std::is_same_v<A, B>`、`std::is_polymorphic_v<T>`（类有没有虚函数，自己的或基类的），不需要 `import std;`。concept `std::same_as<A, B>` 和 `std::convertible_to<From, To>` 也是内建的。`convertible_to` 和 C++ 一样问的是 `To x = <From 类型的值>;` 行不行，包括 `To` 的 `implicit` 构造函数（含构造函数模板）和 `From` 的 `implicit` 转换运算符。
- "可平凡拷贝"的定义和 C++ 一样：类有的每个拷贝/移动操作都是编译器生成的（没声明，或者写了 `= default`），至少有一个，析构函数也是编译器生成的，并且每个成员都满足同样的条件。只写了 `~T() = default;` 的类按 §5.4 没有任何拷贝/移动操作，所以不算；它仍然是可平凡析构的。

### 8.5 变参模板（M4b）

```cpp
void print() { printf(c"\n"); }
template<typename T, typename... Ts>
void print(T first, Ts... rest) {     // 递归：每次拿掉第一个
    show(first);
    print(rest...);
}

template<typename... Ts>
void line(const Ts&... args) {
    (show(args), ...);                // fold：对每个元素做一遍
}

template<typename... Ts>
int64_t sum(Ts... xs) { return (int64_t(xs) + ... + 0); }
```

写法和含义都和 C++ 一样。已经有的（第一步）：

- **类型包** `template<typename... Ts>` 和**值包** `template<int32_t... Ns>`，函数模板、类模板、别名模板都能用。包可以是空的：`print()` 之外，`Maker<>`、`types<>()` 也可以写。
- **函数参数包** `Ts... args`。类型里可以带修饰：`const Ts&... args`、`Ts*... ps`、`Box<Ts>... bs`。
- **展开** `pattern...`，出现在三个地方：函数调用和构造的实参（`f(args...)`、`Point{args...}`、`std::construct_at(p, args...)`）、模板实参（`tuple<Ts...>`、`types<Box<Ts>..., bool>`）、函数参数的类型。`...` 前面是一整个式子，里面每出现一次包的名字，就换成当前这个元素：`f(g(args) * 2 ...)` 对每个元素调一次 `g`。一个式子里有两个包（`Ts` 和 `args`）时一起往前走。展开可以嵌套，里面的 `...` 在外面每个元素里完整地展开一遍。
- **`sizeof...(Ts)`**、`sizeof...(args)`：包里有几个元素，类型是 `size_t`，是常量表达式。
- **fold 表达式**，四种写法和 C++ 一样，括号不能省：`(args + ...)`、`(... + args)`、`(args + ... + init)`、`(init + ... + args)`。哪一边写了包的名字，哪一边就是被展开的。`(f(args), ...)` 是逗号 fold，按顺序对每个元素求值，整个式子的类型是 `void`；Kern 没有逗号运算符，逗号只能这样用。空包时只有 `&&`（得到 `true`）和 `||`（得到 `false`）有值，其余要写初值，否则在实例化时报错。fold 也可以写在 `requires` 子句里：`requires (Small<Ts> && ...)`。
- **推导**：函数参数包从它对应的那些实参推导，一个实参一个元素；包前面的参数照常推导。显式实参可以只给包的前几个，剩下的推导：`conv<int64_t, int32_t>(7, 8)`。`Box<Ts>... bs` 这样的写法逐个实参匹配。
- **选候选**：两个函数模板都能用时，没有包的那个更特化，和 C++ 一样。`pick(T)` 和 `pick(T, Ts...)` 对 `pick(1)` 选前者。
- 类模板带包时可以全特化（`template<> struct Count<bool>`），规则同 §8.3。

**限制**（都在解析时报错）：

- 一个模板只能有一个包，并且必须是最后一个模板参数；函数参数包必须是最后一个函数参数。C++ 允许函数模板的包后面还有能推导出来的参数，以及函数参数包不在最后（这时它不参与推导），这两种都很少用，Kern 不支持。
- `auto... args` 还没有，要写成 `template<typename... Ts>` 加 `Ts... args`。
- 带约束的包（`template<Small... Ts>`）还没有，约束写成 `requires (Small<Ts> && ...)`。
- 展开只能出现在上面三个地方，外加成员包的初始化（`elems{vs}...`，见下面）。基类列表、`using` 声明里的展开没有。lambda 捕获里的展开还没有（§6.1）。

**和 C++ 不同的地方：**

- 没写 `...` 就用了包（`return xs;`）在实例化时才报错，C++ 在模板定义处就报。`...` 前面的式子里既没有包的名字、也没有别的名字或成员访问（`take(1...)`）时在解析时报错；有别的名字时（`take(n...)`）要到实例化才报，原因见下面"成员包"。
- 值包的实参同样没有隐式的窄化转换，`total<1, true>()` 在参数是 `int32_t...` 时报错。
- 逗号 fold 不会碰到重载的 `operator,`：Kern 不能重载逗号。

**实现：**

- 包的实参和其他模板实参存在同一个列表里，包的元素排在最后。模板的实例按这个列表区分，所以 `print<int32_t, bool>` 不管是 `(T, U)` 来的还是 `(T, Ts...)` 来的都各是各的。符号名里包的元素写在 `J` 和 `E` 之间：`5printIi32Jf64pkcbEE`，空包是 `JE`。
- 函数模板实例化时，参数包按元素个数变成那么多个普通参数，每个有自己的类型。
- 模板的函数体只有一份语法树，各个实例共用，每个实例的分析结果记在各自的表里（§8.6）。展开让同一个式子在同一个实例里也有了几份结果：`show(args)` 对 `int32_t` 和对 `const char*` 选的是不同的重载。所以每个元素有自己的一张小表，展开在这个实例里记成"N 个（式子，第几个元素，表）"，后面的重载决议、常量求值和生成代码都按这 N 个来，语法树不复制。带运算符的 fold 用这些元素拼成一串二元运算，再走普通的二元运算检查，所以重载的运算符和类型转换的规则对 fold 自动成立。
- 每个元素的小表从语法树的内存池里分配，和它所在的实例一样不释放。实例很多、包很长时这是一笔内存开销，目前没有量过。

#### 转发引用和 `std::forward`

```cpp
template<typename T, typename... Args>
unique_ptr<T> make_unique(Args&&... args) {
    T* p = std::allocate<T>(1);
    std::construct_at(p, std::forward<Args>(args)...);
    return unique_ptr<T>{p};
}
```

规则和 C++ 完全一样（§16 第 3 条考虑过给它一个单独的写法，最后没有这么做，理由见那里）：

- 函数模板的参数类型正好是 `T&&`，而 `T` 是**这个函数模板自己的**类型参数时，它是转发引用，什么实参都收。实参是还在用的对象（左值）、类型是 `X` 时，推导出 `T = X&`（`const` 对象是 `const X&`）；实参是右值时 `T = X`。
- **引用折叠**：`T` 代表 `X&` 时，`T&` 和 `T&&` 都是 `X&`；`T` 代表 `X&&` 时 `T&` 是 `X&`、`T&&` 是 `X&&`。`const T` 在 `T` 是引用时就是 `T`。所以上面的参数在 `T = X&` 时类型是 `X&`，在 `T = X` 时是 `X&&`。
- `const T&&`、`Box<T>&&`、类模板的成员函数里写的 `T&&`（`T` 是类的参数）都不是转发引用，只收右值，和 C++ 一样。
- 有名字的参数是左值，直接往下传就成了左值（§4.4）。`std::forward<T>(x)` 把 `x` 按 `T&&` 传下去：`T` 是 `X&` 时是左值，否则是右值。它不生成代码。检查两件事：`x` 的类型就是 `T` 去掉引用之后的类型（不能去掉 `const`）；`T` 是 `X&` 时 `x` 必须是左值。
- 选候选：`const T&` 比 `T&&` 更特化，和 C++ 一样（[temp.deduct.partial]/9）。不过更常见的情况轮不到这条：实参是没有 `const` 的左值时，`T&&` 推导成 `X&` 是完全匹配，`const T&` 要加 `const`，前者直接赢。这是 C++ 里"转发引用的重载太贪心"的来源，Kern 一样有。
- **引用可以做模板实参**（`T = X&` 就是），可以显式写 `relay<Res&>(r)`。类模板和别名模板也一样，和 C++ 一样到用的地方才报错：`Box<T>` 有一个 `T v;` 成员时，`Box<X&>` 在成员那里报"类的成员不能是引用"（§4.4），并指出 `Box<X&>` 是在哪里用到的。函数体里 `T v = x;` 是引用，`sizeof(T)` 是 `X` 的大小，`T*` 和 `std::allocate<T>` 报错（没有指向引用的指针）。
- 符号名：`T&&` 折叠成 `X&` 的参数前面多写一个 `x`（`4overIr3ResE.xr3Res`）。不这样的话，`over(T&&)` 在 `T = Res&` 时的实例和 `over(const T&)` 被显式写成 `over<Res&>` 时的实例，实参和参数类型都一样，符号名会相同，链接时被当成同一个函数合并。C++ 的符号名里写的是模板声明的签名，没有这个问题。

没有做的：`auto&&` 变量（§4.4）。`operator->` 是 M5 才有的，那个测试里的 `unique_ptr` 还在用 `get()`。

#### 成员包和包下标：`tuple`

```cpp
template<typename... Ts>
struct tuple {
    Ts... elems;                                  // 成员包
    tuple(const Ts&... vs) : elems{vs}... {}      // 逐个初始化
    bool operator==(const tuple& o) const { return ((elems == o.elems) && ...); }
};

template<size_t I, typename... Ts>
Ts...[I]& get(tuple<Ts...>& t) { return t.elems...[I]; }   // 包下标

template<typename F, typename... Ts>
int64_t apply(F f, const tuple<Ts...>& t) { return f(t.elems...); }
```

C++ 的 `std::tuple` 靠偏特化加递归继承实现（`tuple<T, Ts...>` 继承 `tuple<Ts...>`），`get<I>` 靠递归模板一层层剥。Kern 写 `tuple` 时没有偏特化（M7 才加上，§8.3），也没有继承，所以用两个更直接的东西：

- **包下标** `pack...[I]`：取包的第 `I` 个元素，`I` 是常量表达式（任何整数类型，不能是负数），越界报错。类型包、函数参数包、值包、成员包都能用：`Ts...[0]`、`args...[1]`、`Ns...[sizeof...(Ns) - 1]`、`t.elems...[I]`。这是 C++26 的写法（P2662），含义相同。`Ts...[I]` 是类型，可以出现在任何写类型的地方。
- **成员包** `Ts... elems;`：类模板里的一个声明，实例化时变成和包一样多的成员，依次排列，`tuple<int32_t, double, const char*>` 的布局就是 `{ i32, double, ptr }`。**这不是标准 C++**：C++26 没有成员包，只有提案（P3115）。这是 Kern 唯一超出 C++ 的地方，理由是不这样就得为了 `tuple` 把偏特化加回来。

成员包的规则：

- 类型里要有模板的包（`Ts... elems;`、`Box<Ts>... boxes;`）。一个类可以有几个成员包。不能有默认值（还没做），所以有成员包的类要么是聚合（`tuple<int32_t, bool>{1, true}` 按顺序给每个成员），要么在构造函数里初始化。
- 构造函数的初始化列表里写 `elems{vs}...`：成员包的每个元素用花括号里的东西初始化，里面的包（`vs`）取同一个位置的元素。长度不一样报错。只写 `elems{vs}` 不带 `...` 报错。
- 在类里面 `elems` 就是一个包，用法和函数参数包一样：`f(elems...)`、`(elems + ...)`、`sizeof...(elems)`、`elems...[I]`。
- 在类外面通过对象用：`t.elems...`、`p->elems...`、`(show(t.elems), ...)`、`t.elems...[I]`。两个对象的成员包可以一起展开（`a.elems * b.elems`），长度要相同。不展开也不取下标就用（`return t.elems;`）报错。
- 拷贝、移动、析构、`==` 之外的其他操作都不用特别处理：实例化之后它们就是普通成员，编译器生成的拷贝和析构照常逐个成员进行。

推导：`tuple<Ts...>` 这样的参数类型从实参 `tuple<int32_t, bool>` 一次推导出整个包（`Box<Ts>...` 包在别的模板里也可以：`tuple<Box<Ts>...>`）。两个实参推导出的包不一样时报错。

**实现上和别的包不一样的一点**：`Ts`、`args` 是不是包，解析器读到模板头和参数表时就知道了。`t.elems` 是不是包取决于 `t` 的类型，解析器不知道，另一个模块里的类更不知道。所以解析器把 `...` 前面式子里出现的每个名字和每个成员访问都记下来交给语义分析，语义分析对每个成员访问先看对象的类型，再看那个成员是不是成员包。代价有两个：

- `take(n...)` 这样 `...` 前面根本没有包的写法，以前在解析时就报错，现在只有前面连名字和成员访问都没有时（`take(1...)`）才在解析时报，其余的要到实例化时才报。
- 一个成员访问的对象部分会被多看一遍（静默地，只为了知道类型）。对象部分本身用到了正在展开的包时（`ts.elems`，`ts` 是包），这一遍看不出类型，于是不当作成员包；所以"一组 tuple 各自的成员包"不能一次展开两层，要写成对每个 `ts` 取下标（`(ts.elems...[0] + ...)`）或者分两个函数。

没有做的：成员包的默认值；结构化绑定。成员函数模板（§8.6 末尾）有了以后，`get` 可以写成成员 `t.get<I>()`，成员包就可以是 `private`；上面的例子还是非成员的 `get<I>(t)`。

### 8.6 目前实现到哪里（M4a）

已经有的：

- 类模板和函数模板。参数是类型（`typename T` 或 `class T`），或者是值（`size_t N`、`bool Flag`）：值的类型只能是整数类型、`bool`、`char` 或 `enum class`。
- 值实参是常量表达式（§10）：`Ring<int32_t, 4>`、`Ring<int32_t, two * 4>`。和 C++ 一样，实参在第一个 `>` 处结束，比较和移位要加括号：`Ring<int32_t, (16 >> 2)>`。值相同的实参得到同一个类，不管是怎么写出来的。实参要能隐式转换成参数的类型，`Ring<int32_t, -1>` 在参数是 `size_t` 时报错。
- **值参数的类型可以是 `enum class`**：`template<Color C> struct Tagged`、`template<gfx::Color C> ...`，也可以写成别名。实参是这个枚举的常量表达式：一个名字（`Tagged<Color::Red>`），或者转换过来的整数（`Tagged<Color(6)>`，值不要求是某个名字）。和别处一样没有隐式转换，`Tagged<1>` 报错。值相同就是同一个类，`Tagged<Color(5)>` 和 `Tagged<Color::Green>` 在 `Green` 是 5 时是同一个。模板里 `C` 是这个枚举的常量，可以用在 `switch`、`if constexpr` 和 `case` 里。符号名里是枚举的名字加上存储的数：`6TaggedIL5Color5EE`。报错信息里写名字（`Tagged<Color::Green>`），没有对应名字的值写成 `Tagged<Color(7)>`。参数的类型按模板所在的模块解释，使用它的模块不需要 import 那个枚举所在的模块。类类型的值参数没有。
- 值参数也能从实参推导：`template<typename T, size_t N> size_t bytes(const Ring<T, N>& r)`。和 C++ 一样，只有直接写参数名（`N`）的位置参与推导，`N + 1` 不参与；参数的类型要和被匹配的那个值的类型相同。
- 实例化的嵌套深度上限是 512。超过时报错，通常是模板用不断变化的实参实例化自己（C++ 编译器也有这个上限，默认 900 到 1024）。
- 显式实参 `max<int32_t>(1, 2)`、`Box<Point>`、`vector<vector<int32_t>>`（`>>` 会被拆成两个 `>`）。
- 函数模板的实参推导：从 `T`、`const T&`、`T&&`、`T*`、`Box<T>` 这些形状的参数类型推出 `T`。同一个 `T` 推出两个不同的类型时报错。可以只写前几个实参，剩下的推导。
- **函数模板可以重载**：一个名字可以同时有几个函数模板和几个普通函数，调用时在它们中间选。
  - 每个模板先按实参推导；推导不出来的不算候选。推导出来的，用它的实例和普通函数一起按 §6 的规则比较。
  - 实参对两个候选一样合适时，再比两条，和 C++ 一样：普通函数优先于模板的实例；两个都是模板的实例时，选**更特殊**的那个模板。模板 A 比 B 更特殊，是指能传给 A 的实参都能传给 B，反过来不行：`f(T*)` 比 `f(const T&)` 特殊，`f(const vector<T>&)` 比 `f(const T&)` 特殊，`f(T, T)` 比 `f(T, U)` 特殊，`f(const T&)` 比 `f(T&)` 特殊。分不出来就报二义。
  - 整数字面量在推导时按它自己的类型算（`f(5)` 推出 `T = int32_t`），传给普通函数时仍然取参数的类型（§6）：`g(size_t)` 和 `g(T*)` 并存时 `g(5)` 调用前者。
  - 写了显式实参的调用（`f<int32_t>(x)`）只在模板里选，实参的个数或者种类（类型还是值）对不上的模板不算候选。
  - 两个模板的模板参数表和函数参数表除了名字以外完全一样，是重复定义。只有返回类型不同也是。
  - 和 C++ 不同的两处。**没有 SFINAE**（§8.2）：推导成功以后，签名里的类型如果不成立，是错误，不是"少一个候选"。**"更特殊"比的是写法**，不是解析之后的类型：同一个类型在两个模板里一个写别名、一个写原名（`IntVec` 和 `vector<int32_t>`）时，C++ 能认出它们相同，这里认不出，分不出来就报二义，不会选错。
  - 跨模块：`lib::show(x)` 在 `lib` 导出的函数和函数模板里选。
- 类模板的成员函数只在用到时才实例化，和 C++ 一样。`vector<Unique>` 的 `Unique` 不能拷贝，只要不调用需要拷贝的成员就能用。
- 跨模块使用（§2.6）。同一个实例化在几个模块里各有一份，链接时合并（`linkonce_odr`）。
- 验收程序：`test/codegen/run-vector.kn`，一个手写的 `vector<T>`，扩容时移动元素，析构次数对得上。

实现方式和 clang 不同，这里记下来：

- **实例化是把同一棵树再分析一遍。** 模板只解析一次。实例化时新建的只有声明的签名：类或函数本身、参数、数据成员、成员函数的壳。类型的写法、函数体、默认成员初始化式都和模板共用同一棵树，语义分析在"`T` 是 `int32_t` 的别名"这样一个作用域里检查它，结果写进这个实例化自己的记录（§15"语法树和分析结果分开存"）。clang 的做法是给模板建一棵带依赖类型的树，实例化时用 `TreeTransform` 把它整棵改写一遍，这要求每种 AST 节点都有一份改写代码，每个实例化也都有一棵自己的树。这里不需要这些，新加一种语句或表达式，模板里自动就能用。代价见下面三条。
- **模板里的错误要等实例化才报。** 没有被实例化的模板只检查语法，`T` 无关的错误（比如调用一个不存在的函数）也不会报。C++ 的两阶段查找会在定义处报出这一类错误。concepts 已经有了（§8.7），但定义处仍然不按约束检查函数体，原因见那一节。
- **哪些函数"被用到了"由语义分析记录。** 类模板实例化时只处理数据成员和成员函数的签名，函数体等用到才检查。语义分析每确定一次"这里调用的是哪个函数"，就把它记下来：写出来的调用，以及语言自己插入的调用（拷贝、移动、默认构造、赋值、析构）。模块的函数体都检查完之后，再按先后顺序检查这些被用到的模板函数体，它们用到的函数接着排在后面。所以模板函数体里的错误和其他错误在同一轮报出来，每条后面带一句 "in the instantiation of ... requested here"。这份登记不能改成从 KIR 的调用指令读：有错误的函数体不生成 KIR，它用到的模板函数就会漏检，那里的错误要等到下一次编译才报。KIR 的调用关系只在没有错误之后用，用来汇总一个模块要生成哪些实例化函数；汇总时遇到一个没检查过的实例化函数直接报内部错误，这说明语义分析漏记了一处使用，是编译器的 bug。
- **模板的函数体总要解析。** 一个模块只需要提供声明时（它自己不用重编，§2.4），普通函数体跳过不解析，但模板的函数体要解析，因为别的模块实例化时要用这棵树。

还没有的：

- concepts 已经有了，见 §8.7。
- 变量模板。别名模板见 §4.7，成员函数模板见本节末尾。
- 值参数的类型不能是前面的类型参数（`template<typename T, T v>`，还没有实现）。
- §8.3 的全特化已经有了。
- 类模板的成员函数只能在类内定义，不能写 `template<typename T> T Box<T>::get() { ... }`。
- 类模板实参推导（CTAD）：`Box b{1};` 不行，要写 `Box<int32_t> b{1};`。
- 依赖名字的 `typename`：成员类型是类里的枚举和别名，写法见 §4.6（`typename T::Kind`、`typename C::value_type`）。`o.template f<T>(x)` 可以写，但不需要（§8.6 末尾）。
- 有些报错消息里实例化出来的类只写了模板名（`'Box' has no member`）。
- 类模板的成员函数体出错时，后面的 note 指向用到这个成员函数的地方（`'Box<S>::doubled' is used here`）。那个地方如果又在另一个模板函数体里，就接着往外指，直到不是模板的代码，最多 8 层。所以 `std::vector` 内部的报错能一路指回用户写的那一行。函数模板仍然是 "in the instantiation of ... requested here"。
- `--dump-typed-ast` 只打印模块自己的声明，不打印实例化出来的类和函数。

#### 成员函数模板（M6b）

```cpp
template<typename T>
class vector {
public:
    template<typename... Args>
    T& emplace_back(Args&&... args) { ... }
};

struct Log {
    template<typename T> void add(const T& v) { ... }
    void show(const auto& v) { ... }      // 也是成员模板，参数没有名字
};

v.emplace_back(3, 'x');                   // Args 从实参推导
h.get<int8_t>();                          // 写出模板实参
```

写法和含义和 C++ 一样：

- 普通的类和类模板里都可以写。参数类型写 `auto` 的成员函数也是成员模板（§8.7 的简写）。
- 在类模板里，成员模板既能用自己的参数，也能用类的参数：签名、函数体、默认模板实参、`requires` 子句里都可以写 `T`（`template<typename U = T> requires Small<U>`）。`Args&&` 里 `Args` 是成员模板自己的参数，所以是转发引用；写成 `T&&` 而 `T` 是类的参数时只收右值，和 C++ 一样。参数包可以是成员模板自己的（`Args&&... args`），也可以是类的（`template<typename F> int32_t call(F f, Ts... rest)`），后者的长度由类决定，不从实参推导。
- 成员模板的参数不能和类的参数同名（C++ 也不允许）。
- 调用：`o.f(x)`、`p->f(x)`，在成员函数里直接写 `f(x)`。同名的普通成员函数和成员模板一起参加重载决议，规则和函数模板一样：每个模板先推导，推导不出来的不算候选；实参对两个候选一样合适时普通函数优先，两个都是模板时选更特殊的。运算符和 `operator()` 也可以是成员模板，`a == b` 和 `f(x)` 照常找得到它们。
- 写出模板实参：`o.f<int32_t>(x)`。解析器不知道 `o` 的类型，所以按名字决定 `.f` 后面的 `<` 是不是模板实参：`f` 是本文件或者导入的模块里某个模板的名字，后面又读得成模板实参，就是；否则是小于号。C++ 在 `o` 的类型依赖模板参数时要求写 `o.template f<int32_t>(x)`，Kern 不要求，写了也可以。代价：数据成员和某个模板同名时，`o.x < a > (b)` 这样连着比较的写法会被读成调用；Kern 里 `bool` 不能和数比大小，这种写法几乎不会是有意的。给不是模板的成员函数写模板实参报错。
- 实例化和函数模板一样：在调用它的模块里做，符号是 `linkonce_odr`。类模板的每个实例各有一份成员模板（`vector<int32_t>::emplace_back` 和 `vector<string>::emplace_back` 的实例分开记），语法树共用。符号名依次是类、名字、模板实参、参数：`ds::Slot<Point>::emplace<int32_t, int32_t>(int32_t&&, int32_t&&)` 是 `_KN2ds_4SlotI5PointE7emplaceIJi32i32EE.xi32.xi32`。成员模板的函数体里调用的私有成员函数、没有导出的函数，别的模块因此也要调用得到，它们的符号保留（§2.7，`test/modules/member-templates.kn`）。
- 增量编译（§2.4）：成员模板的函数体由调用它的模块编译，所以算类的接口：改它会让用到这个类的模块重编，不是模板的类也一样。普通成员函数的函数体不算。
- 函数体里的错误后面跟着 "'Log::add' is used here"，一路指回调用的地方，和类模板的成员函数一样。

#### 构造函数模板（M6b）

```cpp
template<typename T>
class optional {
public:
    template <typename U> requires std::convertible_to<U, T>
    implicit optional(U&& value) { ... }
};
struct Sum {
    Sum(const auto& a, const auto& b) { ... }   // 也是构造函数模板
};

std::optional<std::string> name() { return "abc"; }   // string_view 转成 string，一次转换
```

构造函数也可以是模板，写法同上（`template<...>` 或者 `auto` 参数），含义和 C++ 一样：

- **创建**：`T{args}` 和 `T x{args};` 在构造函数和构造函数模板里一起选，规则和成员模板一样（推导不出来、约束不成立的模板不算候选；一样合适时非模板优先，两个模板选更特殊的）。模板实参只能推导，没有地方写出来，和 C++ 一样。
- **隐式转换**：标了 `implicit` 的构造函数模板参与隐式转换（§5.2），模板实参从被转换的值推导。一样合适时非模板优先：`implicit Tie(int32_t)` 和 `template<typename U> implicit Tie(U)` 并存时，传 `5` 用前者，传 `int8_t` 用后者（模板推出 `U = int8_t` 是精确匹配，前者要提升）。
- **默认构造**：只有一个参数包的构造函数模板（`template<typename... A> T(A... a)`）在没有实参时就是默认构造函数，`T x;`、`T{}`、聚合里没给值的成员都用它。
- **聚合**：声明了构造函数模板的类有构造函数，所以不是聚合（§5.5），和 C++20 一样；它也不再有编译器生成的默认构造函数。
- **拷贝和移动**：构造函数模板从来不是拷贝或移动构造函数，所以不影响编译器生成它们（§5.4），也不影响"可平凡拷贝"。不能写 `= default`。
- **CTAD**（§8.8）：构造函数模板也是推导类模板实参的一种方式。类的参数和它自己的参数一起推导，自己的参数推出来以后丢掉；它的 `requires` 子句对推出来的实参不成立时，这种方式不算。`template<typename U> Box(T t, U n)` 让 `Box b{int64_t(4), 3};` 推出 `Box<int64_t>`。带参数包的构造函数（模板或不是）不参加 CTAD，和以前一样。
- 符号名在 `C` 后面加模板实参，免得和参数相同的普通构造函数重名：`ds::Meter` 从 `int8_t` 的构造函数是 `_KN2ds_5MeterCIi8E.i8`。实例化、`linkonce_odr`、增量编译和函数体里报错的 note 都和成员模板一样（`test/modules/constructor-templates.kn`）。

**和 C++ 不同的一处：拷贝和移动总是用拷贝和移动构造函数。** C++ 里 `template<typename U> Box(U&& u)` 遇到一个非 `const` 的 `Box` 左值时推出 `Box(Box&)`，比 `Box(const Box&)` 更合适，于是 `Box c{b};` 调用的是模板而不是拷贝构造函数——这是 C++ 里有名的陷阱，标准库为此在每个这样的模板上加约束（`!is_same_v<remove_cvref_t<U>, Box>`）。Kern 的隐式拷贝和移动（传参、返回、`T x = y;`）本来就直接用拷贝和移动构造函数（§5.4），所以 `T{x}` 里的 `x` 是 `T` 本身时，构造函数模板推出来的实例不算候选，行为和隐式拷贝一致，不需要那条约束。

还没有的：

- 转换运算符模板（`template<typename T> operator T()`）。
- 在类外定义成员模板（`template<typename T> template<typename U> void Box<T>::f(U)`）：和类模板的成员函数一样，只能写在类里。
- 成员模板的特化（Kern 没有函数模板特化，§8.2）、成员变量模板、类里的类模板。

### 8.7 Concepts（M4g）

写法和 C++20 一样：

```cpp
template <typename T>
concept Equal = requires(const T& a, const T& b) {
    { a == b } -> std::same_as<bool>;
};
template <typename T>
concept Hashable = requires(const T& v) {
    typename hash<T>;
    { hash<T>{}(v) } -> std::convertible_to<uint64_t>;
};
template <typename T>
concept Key = Equal<T> && Hashable<T>;

template <typename K, typename V> requires Key<K>
struct Slot { K key; V value; };

template <typename T> requires Key<T>
int32_t describe(const T& v) { return 1; }
template <typename T> requires (!Key<T>)
int32_t describe(const T& v) { return 0; }
```

- **concept** 是一个有名字的条件，参数是模板参数，值是 `bool`。`Key<Point>` 是一个常量表达式，可以用在 `static_assert`、`if constexpr` 和任何要 `bool` 的地方。concept 可以 `export`。
- **`requires` 表达式**问"这些写法对不对"，值是 `bool`，不生成任何代码。括号里的参数只是给某个类型的对象起名字，可以是参数包：`requires(F& f, Args&&... args) { f(std::forward<Args>(args)...); }`。花括号里有四种要求：
  - `a + b;`：这个表达式合法。
  - `typename hash<T>;`：这个类型存在。
  - `{ a == b } -> std::same_as<bool>;`：表达式合法，并且它的类型满足箭头后面的 concept。和 C++ 一样，"它的类型"是 `decltype((a == b))`：表达式是左值时是引用类型，所以 `{ v.x } -> std::same_as<int32_t&>`。箭头后面可以是程序自己的 concept（`{ v.x } -> Small`，这时比的是去掉引用和 `const` 的类型），或者编译器内建的 `std::same_as<T>`、`std::convertible_to<T>`（标准库写出来以前由编译器提供）。
  - `requires Small<T>;`：另一个约束成立。
- **`requires` 子句**写在模板参数表后面。里面用 `&&`、`||`、括号把 concept、`requires` 表达式和别的 `bool` 常量表达式连起来；和 C++ 一样，不加括号时只能写这几样，`requires (sizeof(T) > 4)` 要括号。
- `&&` 和 `||` 从左到右，左边已经能决定结果时不看右边。右边可以是对这个类型根本不成立的写法。

**三种简写**，和 C++ 一样，都由解析器改写成 `requires` 子句：

```cpp
template <Key K, std::convertible_to<K> U>   // requires Key<K> && std::convertible_to<U, K>
struct Slot { ... };

int32_t tag_of(const Key auto& v);            // template<typename A> requires Key<A>  int32_t tag_of(const A& v);
int32_t count(const auto& a, const auto& b);  // 两个 auto 是两个模板参数

template <typename T>
T twice(T v) requires requires { v + v; };    // 写在参数表后面，可以用参数的名字
```

- `template <Key K>`：concept 写在 `typename` 的位置，问的是这个参数。concept 有更多参数时把后面的写出来，可以用前面的模板参数。
- 参数类型写 `auto`（前面可以有 concept）：函数变成模板，每个 `auto` 是一个没有名字的模板参数，排在写出来的模板参数后面。调用时可以写显式实参：`count<Point, int32_t>(p, i)`。成员函数和构造函数也可以这样写，它们就成了成员模板和构造函数模板（§8.6 末尾）。
- 参数表后面的 `requires`：对函数模板，和前面的 `requires` 子句合在一起（用 `&&`），区别只是这里能用函数参数的名字。
- **类模板的成员函数**后面的 `requires` 要求的是类的模板实参：

  ```cpp
  template <typename T> struct Cell {
      T v;
      bool same(const Cell& o) const requires Equal<T> { return v == o.v; }
      int32_t width() const requires Small<T>    { return 4; }
      int32_t width() const requires (!Small<T>) { return 8; }
  };
  ```

  `Cell<Opaque>` 可以用，只是不能调用 `same`：调用时这个成员不算候选，报错说明是哪个约束不成立。两个成员只有约束不同时是两个重载，哪个约束成立就调用哪个。

**什么时候检查。** 只在使用的地方检查，模板定义的地方不检查（见下面"和 C++ 不同的地方"）。

- 函数模板：实参推导成功之后检查约束，不成立的模板**不算候选**。所以两个模板可以名字、参数都一样，只是约束不同，上面的两个 `describe` 就是。约束的写法也一样才算重复定义。
- 类模板：第一次用到 `Slot<K, V>` 时检查，不成立是错误。
- 全特化：`template <> struct Slot<Tag, int32_t>` 的实参也要满足主模板的约束。

**不成立和出错的区别。** 检查约束时，`requires` 表达式里的写法不合法，结果是"不成立"，不报错。但检查过程中如果要实例化别的类模板，**实例化内部**的错误是真的错误：`requires { typename Bad<T>; }` 里 `Bad<T>` 的某个成员的类型不成立，报的是 `Bad` 里面的错，不会当作"`Bad<T>` 不存在"。这和 C++ 一样（只有"直接上下文"里的失败算不成立）。函数模板的函数体不会因为被 `requires` 提到而实例化：`requires { f(v); }` 只看 `f` 能不能这样调用，函数体里的错不影响结果，也是和 C++ 一样的。约束本身不是 `bool`、concept 绕回自己，也是错误。

**报错。** 约束不成立时，一路说到最里面不成立的那一个写法：

```
error: the constraint of 'same' is not satisfied: 'Opaque' does not satisfy 'Key',
       because 'Opaque' does not satisfy 'Equal', because 'a == b' is not valid:
       operator '==' cannot be applied to 'Opaque' and 'Opaque': no 'operator==' is declared for them
```

一个名字的几个模板都因为约束被排除时，每个模板一条 note，各说各的原因。

折叠表达式的约束 `(C<Args> && ...)`、`(sizeof(Ts) == 4 && ...)` 一个元素一个元素地查，和折叠一样短路，原因说出第一个不成立的元素：`'Point' does not satisfy 'formattable', because ...`；不是 concept 的写法后面加上是哪个元素，`'sizeof(Ts) == 4' is false, for 'Ts' = 'double'`。`||` 的折叠没有一个成立时说 `no element of '(...)' holds`。clang 也说出是哪个元素（`test/sema/variadic.kn`）。

**名字在哪里找。** concept 里的名字按 concept 所在的模块查找：`ds` 模块写的 `Hashable` 里的 `hash<T>` 是 `ds::hash`，不管是谁在问。运算符按操作数的类型找（§5.6），特化按实参的类找（§8.3），所以别的模块给自己的类型写的 `operator==` 和 `hash` 特化都能被看到，不需要 ADL。模板要求的 concept 不必导出：`export` 的模板可以用模块内部的 concept 做约束。

**和 C++ 不同的地方：**

- **定义处不检查。** C++ 也不检查（"concepts lite"）：模板体里用了约束没提到的操作，要到实例化才报错。Rust 的 trait 和 Swift 的 protocol 在定义处检查，换来的是模板体里只能用约束声明过的操作。这里选和 C++ 一样，原因是 §8.6 的实现方式：模板体是在"`T` 是某个具体类型"的作用域里检查的，没有"只知道 `T` 满足某个 concept"的类型。代价是约束写漏了不会被发现，直到有人用一个不满足的类型去实例化。
- **不记住结果。** 同一个 `Key<Point>` 每问一次算一次。C++ 编译器会缓存，并且规定同一个约束在程序的不同位置结果不同是 ill-formed, no diagnostic required。这里不缓存有两个原因：结果确实可能随位置变（见下一条）；增量编译要知道每个模块的每次检查查找过哪些名字（§2.4），缓存会把这些查找记到第一个问的模块头上。代价是编译时间，约束嵌套很深的程序里会看得出来；等 `std` 写出来再量。
- **类成员和函数签名的声明里，约束等函数都登记好再问。** 约束成立与否取决于模块里有哪些函数（`a == b` 要找 `operator==`），而声明类成员、函数签名时，模块的函数还没有声明完。所以 `struct Early { Flag<Small<Point>> f; };` 这样的声明先挂起（§4.7），函数都登记好以后再解析；成员的类型要在带 `requires` 的偏特化里挑一个（`Pick<int32_t>`，`template<typename T> requires Small<T> struct Pick<T>`）时也一样。成员的类型是受约束的类模板的实例（`struct Table { Slot<Point, int32_t> first; };`）也没有问题：这个约束推迟到模块的函数都声明完再检查，全特化的也是。代价是这种情况下约束的错误排在别的声明错误后面。还是错误的：特化的模板实参里问约束（`template<> struct Flag<Small<Point>>`），特化在更早的层里就要定下来，不能挂起（`test/sema/concepts.kn`）。
- **`std::same_as` 只有内建的这一个用法**（箭头后面，和表达式里的 `std::same_as<A, B>`）。

**增量编译。** 检查约束时查找过的名字记在提问的代码头上，包括没找到的：`main` 问过 `Key<geom::Tag>`，结果是否定的，因为 `geom` 里没有 `Tag` 的 `operator==`；`geom` 加上它以后 `main` 要重编。类模板实例的约束只检查一次，查找过的名字记在这个实例上，每个用到它的模块都算依赖。`test/modules/concepts.kn`。

- **约束里写了不是 concept 的名字是错误**，不是"不成立"：`template <NoSuch T>`。约束不成立只会让候选少一个，名字写错如果也按不成立算，这个模板就悄悄地永远不被选中。不过因为定义处不检查，这个错误也要等到有人用这个模板时才报。

**约束都成立时选哪个。** 两个函数模板对实参一样合适、也分不出谁更特殊（§8.6）时，如果它们的模板参数表和函数参数表相同，选**要求更多**的那个。类模板的两个成员函数参数相同、只有 `requires` 不同时也一样。没有约束的算要求最少：

```cpp
template <typename T>                   int32_t rank(const T& v);   // (0)
template <typename T> requires Small<T> int32_t rank(const T& v);   // (1)
template <typename T> requires Small<T> && Key<T>
                                        int32_t rank(const T& v);   // (2)
rank(point);   // Point 又小又是 Key：三个都成立，调用 (2)
```

"A 要求得比 B 多"的判断和 C++ 一样（subsumption），只看约束的写法，不看具体类型：

1. 把约束拆成条件。`&&` 和 `||` 拆开，concept 换成它的定义接着拆，拆到不能再拆的（一个 `requires` 表达式、一个比较、一个 `!`）算一个**条件**。
2. 两个条件相同，当且仅当它们是源码里的同一处，并且问的是同一个模板参数。模板参数按位置对应，名字不同没关系（`template<typename T>` 的 `Small<T>` 和 `template<typename U>` 的 `Small<U>` 是同一个条件）；`Small<A>` 和 `Small<B>` 不是。
3. A 的要求包含 B 的要求：A 成立的每一种方式里，B 要求的每一项都至少有一个条件在其中。`Small<T>` 包含 `Small<T> || Key<T>`，反过来不包含。
4. A 包含 B、B 不包含 A，就选 A。互相包含或者互不包含，是二义。

由第 2 条得出两个和 C++ 一样的后果：

- **条件要起了名字才能比。** `requires (sizeof(T) <= 4)` 和 `requires (sizeof(T) <= 4) && Equal<T>` 里的两个 `sizeof(T) <= 4` 是源码里的两处，算两个条件，所以后者并不"要求更多"，调用是二义。写成 concept `Small<T>` 就能比。
- **`!` 不拆。** `!Small<T>` 是一个条件，和 `Small<T>` 没有关系。

顺序上，"更特殊"先于"要求更多"：`f(T, T)` 和 `f(T, U)` 之间选前者，不管各自的约束是什么。只有两个模板接受的实参完全一样时才比约束。

比 C++ 保守的一处：concept 的实参里出现的类型按写法比较（和 §8.6 的"更特殊"一样），所以两个不同模块里的模板不比约束，一律当作分不出来。结果是多报二义，不会选错。拆出来的子句超过 4096 条时（`||` 很多的约束会指数增长）也当作分不出来。

**还没有的：**

- 普通构造函数后面的 `requires`（"`T` 满足某个条件时才有这个构造函数"）。析构函数、拷贝和移动操作后面的已经有了，见下面。
- `requires` 子句里的名字要已经声明过：解析器要知道 `Name<` 后面是模板实参还是小于号，而它只认得本文件和导入模块里声明的模板名。

**特殊成员函数上的 `requires`。** 类模板的析构函数、拷贝构造、移动构造、拷贝赋值、移动赋值后面可以写 `requires`。条件不成立时，这个函数**不是这个实例的成员**；如果五个都因此不在了，这个类就和什么都没写一样，由编译器生成（§5.4）。`std::optional` 就是这样写的：

```cpp
optional(const optional& other) requires (!std::is_trivially_copyable_v<T>) { ... }
~optional() requires (!std::is_trivially_destructible_v<T>) { ... }
```

于是 `optional<int32_t>` 没有自己的拷贝构造函数和析构函数，是可平凡拷贝的，拷贝就是拷贝字节，放进 `vector` 可以走 `memcpy`；`optional<string>` 有。C++20 达到同样的效果靠的是"同一个特殊成员函数声明多个、带不同约束、选最受约束的那个"，Kern 一个类里每种特殊成员函数只能有一个，所以规则是"不成立就没有"。

限制：这里的条件**只能由类型 trait、`sizeof`、字面量和运算符组成**，不能出现 concept、函数调用或别的名字。原因是 Kern 在声明任何函数之前就要定下每个类怎么拷贝、要不要析构（类的布局和调用约定都取决于它），那时候还不能做重载决议，而 concept 里的 `requires` 表达式需要。C++ 没有这个限制。另外条件不能问这个类自己能不能拷贝（那正是它在决定的事），这样写会报错。

### 8.8 类模板实参推导

创建对象时类模板可以不写实参，由初始值推出来（C++17 的 CTAD 的子集，§16 第 5 条）：

```cpp
Box b{3};                        // Box<int32_t>
Pair p{1, true};                 // Pair<int32_t, bool>
auto q = Box{4};
return std::unexpected{err};     // std::unexpected<ParseError>
```

- 能这样写的地方：变量声明 `Name x{...};`、`Name x = ...;`，和表达式 `Name{...}`、`Name(...)`。别的地方（参数类型、返回类型、成员类型、`Box<Box>`、`Box*`）必须写全。
- 推导的依据：类模板有构造函数时，拿每个参数个数相符的构造函数的参数类型去对初始值的类型，方法和函数模板的实参推导完全一样（§8.6）；没有构造函数时，拿前几个成员的类型去对。所有模板参数都推出来了的才算数。
- 只有一个初始值、而它本身就是这个模板的某个实例时，结果就是它的类型：`Box copy{q};` 是拷贝，不是 `Box<Box<int32_t>>`。和 C++ 一样。
- 推出来的结果不止一种就报错，要程序写出实参。**这比 C++ 保守**：C++ 会在几个构造函数之间做重载决议（比如 `Either(const T&)` 和 `Either(const Box<T>&)` 之间选后者），Kern 不选。
- 没有推导指引（deduction guide）；有参数包的类模板不能推导；显式特化里的构造函数不参与。
- 整数字面量先按自己的类型（`int32_t`）参加推导；推导完以后，成员或参数的类型不是模板参数的，字面量再取那个类型（`Tagged t{x, 200};` 里第二个成员是 `uint8_t` 时没问题）。

---

## 9. 错误处理

```cpp
std::expected<int32_t, ParseError> parse(std::string_view s);

std::expected<int32_t, ParseError> sum(std::string_view a, std::string_view b) {
    int32_t x = try parse(a);
    int32_t y = try parse(b);
    return x + y;
}

class File {
public:
    static std::expected<File, IoError> open(std::string_view path);
private:
    File(int32_t fd) : fd_(fd) {}
    int32_t fd_;
};
```

- **没有异常**：没有 `throw`、`catch`、`noexcept`，也没有 function-try-block。
- **`try` 的含义变了**：`try e` 是一个前缀表达式，`e` 必须是 `std::expected<T, E>` 或 `std::optional<T>`。
  - 如果有值，结果就是那个值。
  - 如果是错误，从当前函数返回 `std::unexpected(e.error())`；如果是 `optional`，返回 `std::nullopt`。当前函数的返回类型必须是错误类型完全相同的 `expected`，或者是 `optional`。
  - 和 `return` 一样，提前返回时会正常析构局部变量。
- `std::expected` 和 `std::optional` 的接口和 C++23 一样，而且**自带 `[[nodiscard]]`**。从 `T` 构造它们的构造函数标了 `implicit`，所以可以直接 `return x + y;`。
- **不可恢复的错误调用 `std::panic(msg)`**：打印消息后 `abort()`，不展开栈，也不运行析构函数。越界访问、除以零、内存分配失败、`assert` 失败都走这条路。

代码生成：所有函数都标 LLVM 的 `nounwind`，没有 landing pad，也没有 unwind 表。

**目前实现到哪里（M5）**。`try`、`std::optional`、`std::expected`、`std::unexpected`、`std::nullopt`、`std::panic` 都已经实现。`optional` 和 `expected` 标了 `[[nodiscard]]`（§6）：调用一个返回 `expected` 的函数而不看结果会有警告，`void(f());` 表示有意不看。

`std::panic(c"消息")` 往标准错误写 `main.kn:12:5: panic: 消息` 然后 `abort()`，前面是调用它的位置。它是 `[[noreturn]]` 的，所以可以放在有返回值的函数的最后（§6）。越界访问、除以零这些现在还是各走各的（trap），没有统一到 `panic`。编译期执行（§10）时调用 `std::panic` 是一个错误，内容就是那条消息（"computing it panics: 消息"），并列出经过的调用；标准库自己停止程序的地方（越界、空的 `optional` 的 `value()`）也一样，报的是运行时会打印的那句话。

位置：标准库的检查和 `std::panic` 在运行时报告的位置是调用方的，比如 `main.kn:12:10: std::vector: index 5 is out of range, the size is 3`，`12:10` 是写 `v[i]` 的地方，不是库里检查的那一行。做法是这些函数多一个参数 `std::source_location at = std::source_location::current()`（§10），在每个调用处算，和 Rust 的 `#[track_caller]` 一样。程序自己的函数也可以这样接一个位置再传下去：`void must(bool ok, const char* why, std::source_location at = std::source_location::current()) { if (!ok) std::panic(why, at); }` 报的是 `must` 的调用方。传 `std::source_location{}` 不报位置。编译期执行时报错本来就指出调用的地方，消息里不再加位置，"in the call" 的注释里也不列这个参数。

停止程序之前，标准库先把 `std::print` 攒着的标准输出写出去，再写错误信息，所以输出到文件或管道时，已经打印的内容排在错误之前，不会丢（§4.5）。C 的 `printf` 的缓冲不归 std 管：macOS 的 `abort` 会写出它，glibc 的不会。
- 带位置的：`array`、`span`、`vector`、`string`、`string_view` 的 `[]`、`front`、`back`，`span` 的 `first`、`last`、`subspan`，`string`、`string_view` 的 `substr`、`insert`、`erase`、`remove_prefix`、`remove_suffix`、`pop_back`，`vector` 的 `pop_back`、`insert`、`erase`，`optional`、`expected` 的 `value()`，`unordered_map` 的 `at`，`std::panic`。
- 不带位置的：调用空的 `std::function`。位置参数要写在参数包 `Args...` 后面，Kern 还不支持参数包后面再有参数（C++ 可以，因为这里的 `Args` 是类的模板参数，不用推导）。
- 代价：-O2 下检查是内联的，位置只出现在越界的分支里，循环照样向量化，生成的代码不变。-O0 下每个调用多传一个参数；Kern 现在的调用约定里类对象都经内存传递，所以是一次 8 字节的拷贝加一个指针。编译时每个调用处要算一次位置，在调试版的编译器上，3000 个 `v[i]` 的函数从 0.63 秒变成 0.91 秒。


`try`：

- 是前缀运算符，优先级和别的一元运算符一样：`try f() + 1` 是 `(try f()) + 1`。
- 操作数是 `expected<T, E>` 时，当前函数必须返回 `expected<U, E>`，`E` 完全相同，`U` 随意。操作数是 `optional<T>` 时，当前函数必须返回某个 `optional<U>`。两种不能混：`optional` 没有错误可以交给 `expected`，`expected` 的错误也不会被悄悄丢掉变成空的 `optional`。构造函数、析构函数和成员的默认值里不能用。
- 结果是操作数里面的那个值本身，不是拷贝。操作数是临时对象时（最常见的 `try f()`），结果是右值，`T x = try f();` 发生一次移动；操作数是有名字的对象时，结果是左值，取值是拷贝，错误也是拷贝出去的，对象本身不变。想从有名字的对象里拿走就写 `try std::move(e)`。
- 没有值时，先构造返回值（`expected` 的情况是 `std::unexpected<E>(e.error())` 再转成返回类型，错误在临时对象里时用移动），然后按建立的相反顺序析构：这条表达式里已经建好的临时对象、已经求值的按值实参、还没建完的聚合对象里已经建好的成员（`Pair{try a(), try b()}` 里 `b()` 失败时的第一个成员），最后是局部变量。
- 值的类型是引用到操作数里面的，所以 `const T& r = try f();` 和 C++ 的 `const T& r = *f();` 一样是悬垂引用。写 `T r = try f();`。

标准库是用 Kern 写的普通模块，源码在编译器仓库的 `lib/std/`。编译器在自己所在目录旁边的 `lib/kern/std` 找它，`--std-dir` 可以指到别处。它和程序的其他模块一样编译、一样缓存（`std.o`）。

编译器按名字认识 `std` 模块里的 `optional`、`expected`、`unexpected` 三个类模板，`try` 用到它们的这些成员（clang 对 `std::initializer_list` 和协程的 promise 类型也是这样约定的）：

| 成员 | 用途 |
|---|---|
| `bool has_value() const` | 有没有值 |
| `T& operator*()`、`const T& operator*() const` | 值 |
| `E& error()`、`const E& error() const` | 错误（`expected`） |
| `unexpected(E&&)`、`unexpected(const E&)` | 把错误包起来 |
| `expected(unexpected<E>&&)` | 失败时的返回值 |
| `optional()` | 失败时的返回值（空） |

**组合操作（M7）**，和 C++23 一样：

```cpp
std::optional<int32_t> port = parse(text).and_then(check_range).transform([](int32_t p) { return p + 1; });
std::expected<Config, std::string> c = load(path).transform_error(describe).or_else(use_default);
```

- `optional`：`transform(f)` 有值时是 `optional{f(值)}`，否则是空的 `optional<f 的结果类型>`；`and_then(f)` 有值时是 `f(值)`（`f` 必须返回某个 `optional`），否则是那个类型的空值；`or_else(f)` 有值时是自己，否则是 `f()`（必须返回同样的 `optional<T>`）。
- `expected`：`transform`、`and_then` 同上，错误原样带过去（`and_then` 的 `f` 必须返回错误类型相同的 `expected`）；`transform_error(f)` 把错误换成 `f(错误)`；`or_else(f)` 出错时是 `f(错误)`（必须返回值类型相同的 `expected`），否则原样。
- `f` 只在有东西给它时才调用。在左值上调用时 `f` 拿到的是里面的值本身，在右值上（`std::move(o).transform(f)`）值移给 `f`，靠成员函数的 `&`/`&&` 重载（§5.1）。
- `f` 不合要求时在调用的地方报错，说清楚哪一条不满足：参数个数不对、`and_then` 的 `f` 返回的不是 `optional`、错误类型不同、`transform` 的 `f` 返回引用（`optional` 装的是对象，C++23 也不允许）。C++ 的标准库在函数体里用 `static_assert` 报，错误出现在库的内部。
- 返回类型靠 `decltype(f(value))`（§4.7）。没有值时返回 `std::remove_cvref_t<decltype(f(value))>{}`，和 C++ 的写法一样。

`optional<T>` 现在有：默认构造（空）、从 `nullopt_t` 和从 `T` 的 `implicit` 构造、拷贝和移动、赋值、`has_value`、`operator bool`、`*`、`->`、`value()`、`value_or`、`reset`、`emplace`、`==`。`expected<T, E>` 有：从 `T` 和从 `unexpected<E>` 的 `implicit` 构造、拷贝和移动、赋值、`has_value`、`operator bool`、`*`、`->`、`value()`、`error()`、`value_or`、`==`。`value()` 在没有值时往标准错误写一行然后 `abort()`。

和 C++23 的差别，都是因为语言还缺东西：

- 从能转换成 `T` 的值构造（`return "abc";` 返回 `optional<string>`）由一个构造函数模板 `template<typename U> requires std::convertible_to<U, T> implicit optional(U&&)` 负责，和 C++ 一样只有一次转换；`expected` 也有。和 C++ 的差别：C++ 的这个构造函数在 `U` 不能隐式转成 `T` 时仍然存在，只是变成 `explicit`；Kern 没有条件 `explicit`，所以这时没有它，要写 `optional<T>{T{u}}`。
- 没有 `expected<void, E>`（需要偏特化，M7 有了，还没写）、和 `T` 或 `nullopt` 直接比较的 `==`、`swap`。`expected` 没有 `emplace`。
- `constexpr std::optional<int32_t> x;` 这样的常量写不出来（§3.3：有构造函数的类不能做常量）。
- `T` 可平凡拷贝时 `optional<T>` 也可平凡拷贝，这一点和 C++ 一样（§8.7 末尾）；但 C++ 还分别看拷贝构造、移动构造、赋值各自是否平凡，Kern 的库只用了"整体可平凡拷贝"和"可平凡析构"两个条件。

---

## 10. 编译期计算

- `constexpr` 变量和函数、`constinit`、`static_assert`，和 C++ 一样。命名空间作用域的 `constexpr` 常量和 `constinit` 变量见 §3.3。`constexpr` 可以写在普通函数、成员函数（包括 `static`、`virtual` 的）、构造函数、析构函数、函数模板上；一个函数的每个声明都要写或者都不写 `constexpr`，`main` 不能是 `constexpr`。
- 需要常量的地方（`static_assert`、`constexpr` 变量、`constinit` 变量的第一个值、模板实参、`case`、`if constexpr`）都可以调用 `constexpr` 函数：`static_assert(fib(10) == 55);`、`std::array<int32_t, square(4)>`。运行时会终止程序的运算（除以零、移位超出位宽）在编译期没有值，用在需要常量的地方会报错。溢出按回绕算，和运行时一样；浮点数转整数也和运行时一样饱和（NaN 是 0）。
- 编译期调用：函数要写 `constexpr` 才能在常量里调用，和 C++ 一样。lambda、编译器生成的特殊成员函数和 `= default` 的不用写。函数体里能写什么一次放开：除了 I/O 和指针之间的 `reinterpret_cast`（KIR 里是一条 `reinterpret` 指令，程序里什么都不做，解释器执行到它报错，和 clang 一样），运行时能写的都能写，不需要像 C++ 那样每个标准版本放宽一点限制。**只看实际执行到的代码**（C++23 P2448 的做法）：`constexpr` 函数里有 `puts`，只要这次没执行到，就照样能在编译期算；执行到了才报错。
- 怎么算：先把常量表达式变成 KIR，再由解释器执行（`src/kir/Interp.cpp`）。解释器里的内存是带类型的对象，所以读未初始化的值、越界、用生命周期已经结束的对象、读不是当前成员的联合体成员、用空指针、分配了不释放，都能查出来并报错。和 clang 一样有上限：`-fconstexpr-steps=N`（默认 1048576，按进入的基本块计数）、`-fconstexpr-depth=N`（调用深度，默认 512）。报错指出停在哪里，并列出所在的每一层调用（"in the call 'fib(3)'"），多于 `-fconstexpr-backtrace-limit=N`（默认 10，0 是全部）层时省略中间的。
  - 停在标准库报的错（`std` 的 `fail`，比如 `vector` 越界、格式串不对）上时，消息已经说清楚了，不再指出库里停在哪一行，也不列 std 内部互相调用的那几层，只列调用方不在 std 里的调用，通常就是用户代码里调用库的那一处。`std::format("{:d}", "x")` 因此是一个错误加一条 "in the call 'basic_format_string::basic_format_string(...)'"。clang、gcc 列出库内部的每一层（libc++ 的格式串错误是 5 条 note，消息在最里面一条的源码行里）。用户代码自己调用 `std::panic` 时照样指出停在哪里（`test/sema/constexpr-std-errors.kn`）。
- 生命期和 C++ 一样（[basic.life]）：局部变量到作用域结束为止，临时对象到完整表达式结束为止，绑到局部引用上的临时对象（包括 `const int32_t& r = 5;`、`const int32_t& m = make().b;`）和引用一样长。循环每转一圈，里面的变量都是新的对象。之后再经由留下来的地址去读写，报"reads 'x' after its lifetime ended"，并指出变量在哪里声明、临时对象在哪里创建。常量的值不能是指向这次计算里的局部变量的地址。比较"某个对象末尾之后的地址"和另一个对象的地址是否相等，C++ 没有规定结果，所以也报错（`test/sema/constexpr-lifetime.kn`）。指针的大小比较照 C++ [expr.rel]：同一个数组里按下标；同一个对象（不是 union）的成员和其中的东西按成员声明的先后，不占空间的成员除外；对象在它末尾之后的地址前面；别的（包括不同的基类、不同的对象）C++ 没有规定，报错。union 的成员从同一个地址开始，`&u.a == &u.b` 是 `true`，和运行时一样（`test/codegen/run-unknown-references.kn`）。
- 一个常量出错不影响别的：算不出值的常量照样有类型，`static_assert` 失败也不破坏语法树，所以后面的常量照样计算、照样报错，一次能看到所有这类错误（`test/sema/constexpr-eval-errors.kn`）。程序里有别的错误（类型不对、名字找不到）时也照样计算，和 C++ 一样：没有错误的函数体照样变成 KIR、照样执行，`static_assert` 照样报失败，常量照样有值。不执行的只有"不完整"的代码：函数体自己有错误；解析器读不懂、丢掉了其中一部分的函数体；用到了被错误弄坏的东西，比如成员类型写错的类（解析器丢掉了那个成员，这个类就不是写出来的样子，不能布局也不能构造）、签名有错的函数。语义分析在报过一个错误之后不再为它引起的连带问题报错，所以这种代码自己可能没有错误，要单独认出来：表达式没有类型、类型里有坏掉的类、转换的目标是坏掉的类，都算；构造函数和析构函数还要看整个类，因为它们会经过默认成员初始值和成员的析构函数。执行到这样的函数时报 "calls 'f', which cannot run until the errors in it, or in what it uses, are fixed"。同样的程序，gcc 对这一处不报，clang 报"控制流到达了函数末尾"，指的是它替换进去的错误表达式（`test/sema/constexpr-other-errors.kn`、`test/sema/constexpr-body-errors.kn`）。
- 函数指针和 lambda 在编译期都能用：经由指针调用、比较、lambda 转成函数指针、捕获（引用捕获的是地址，变量结束后再用报错）、泛型和递归的 lambda；常量的值可以是函数指针（§3.1），可以在常量、`static_assert` 和枚举的值里直接写 lambda（§6.1）。经由指针调用不是 `constexpr` 的函数、调用空指针，和 clang 一样报错（`test/codegen/run-constexpr-lambda.kn`、`test/sema/constexpr-lambda.kn`）。
- 函数里的 `constexpr` 局部变量，值在编译时算出，运行时直接存这个值，不再调用一遍。类类型的值在只读数据段里放一份（`__const.<函数>.<变量>`，和 clang 一样），执行到声明时拷贝进变量；变量不在运行时析构，它在编译时已经析构过。KIR 里这是 `constobject` 指令，函数模板的每个实例各有自己的值。
- 增量编译：一个模块在编译期执行了别的模块的函数，就把这些函数（包括间接调用到的、没有 `export` 的）记进依赖。依赖的是"执行它"：函数体，加上函数体用到的名字，包括没有 `export` 的常量和别的模块的常量。只在运行时调用它的模块只依赖签名。所以改一个 `constexpr` 函数的函数体，或者它读的常量，重编的是在编译期执行过它的模块；只调用它的模块不重编（`test/modules/constexpr.kn`、`test/modules/constexpr-run.kn`）。§2.4 说的是怎样做到的。
- `static_assert(条件);` 和 `static_assert(条件, "说明");` 可以写在函数体里、命名空间作用域和类里，和 C++ 一样（`test/sema/static-assert-scopes.kn`）。和 C++ 的差别都来自"声明顺序无关"（§2）：
  - 命名空间作用域的在模块的常量都算完之后检查，所以可以用写在它后面的常量和函数。它不属于接口，`export static_assert` 报错；它查到的名字记进模块的依赖，别的模块里它用到的常量变了，这个模块重新编译（`test/modules/static-assert.kn`）。
  - 类里的在类完整之后检查，和默认成员初始值一起，所以可以写 `static_assert(sizeof(Point) == 8);`。C++ 里类在自己的定义里还不完整，这样写是错的。
  - 类模板里的，每个用到的实例化各检查一次，失败时注释指出是哪里用到的；没人用的模板不检查，和 C++ 一样。
- `if constexpr (条件)`：条件必须是常量，只有被选中的分支生成代码。在模板的实例化里，没被选中的分支不做语义检查，所以可以写对这组模板实参不成立的代码；在模板之外，两个分支都要检查。和 C++ 的差别：C++ 在模板里只对"依赖模板参数的条件"跳过检查，Kern 的模板在实例化之前本来就不检查（§8.6），所以实例化里一律跳过。判断"函数会不会不返回值就结束"（§6）时只看被选中的分支。
- 虚基类可以在编译期用，和 C++26 一样（P3533；gcc 16 实现了一部分，clang 23 还没有）：构造、析构、通过虚基类调用虚函数、构造期间按正在构造的类调用、转换、`destroy_at` 都和运行时的结果相同（`test/codegen/run-constexpr-virtual-bases.kn`）。有虚基类的类也能做常量（§3.3），数据里的虚基类部分放在整个对象的末尾，位置和运行时构造的一样（`test/codegen/run-constant-values.kn`）。
- 常量的值是任意的类和地址、常量引用、需要析构的常量和 `constinit` 变量，见 §3.3（`test/codegen/run-constant-values.kn`、`test/codegen/run-constant-references.kn`、`test/sema/constant-values.kn`）。
- **标准库在编译期能用**，范围和 C++20/23 一样：`array`、`vector`、`string`、`string_view`、`span`、`optional`、`expected`、`unique_ptr`、`pair`、比较、算法（包括 `sort`；`stable_sort` 在 C++ 里要到 C++26 才是 `constexpr`，Kern 现在就是）。`function`、`hash`、`unordered_map` 不是，和 C++ 一样。可以在编译期建表、排序、拆分拼接字符串，结果放进常量；堆上的内存不能留到运行时（§3.3），所以 `constexpr std::vector<int32_t> v = {1, 2};` 报错，算出来的数、`std::array`、放得进对象的短字符串可以做常量（`test/codegen/run-constexpr-std.kn`、`test/sema/constexpr-std-errors.kn`，跨模块：`test/modules/constexpr-std.kn`）。
  - 越界、空的 `optional` 的 `value()`、`std::panic`：报错内容是运行时会打印的那句话（§9），比如 "computing it stops the program: std::vector: index 5 is out of range, the size is 3"，再列出经过的调用。同样的 C++，clang、gcc 只说调用了不是 `constexpr` 的函数（`__throw_bad_optional_access`、`__glibcxx_assert_fail`），或者 clang 加 libc++ 说读了数组末尾之后的元素。
  - 库在编译期和运行时走的路有几处不同，都靠 `if consteval`：`vector` 和 `string` 在运行时按字节搬可以平凡拷贝的元素（`memcpy`、`memmove`），编译期一个一个搬；`string_view` 的比较在运行时用 `memcmp`；`string` 在编译期用 `std::is_within_lifetime` 判断短串还是长串（§4.5）。
- **`if consteval { ... } else { ... }`**，和 C++23 一样：第一个分支在编译期执行，另一个在程序里执行；`if !consteval` 反过来。两个分支都要写花括号，没有条件，`else` 后面也只能是花括号（不能 `else if`），这几条和 C++ 一样，写错了报错并说明。两个分支都做语义检查。KIR 里它是一条 `consteval` 指令，解释器里是 `true`，生成代码时是 `false`，所以一个函数只有一份 KIR；LLVM 把程序里用不到的分支删掉（`test/codegen/run-if-consteval.kn`、`test/sema/if-consteval.kn`、`test/kir/if-consteval.kn`）。
- **`std::is_within_lifetime(p)`**（C++26，P2641）：`p` 处的对象是不是在生命期里。union 的成员只有放着的那个是；`std::allocate` 得到的内存在 `construct_at` 之前、`destroy_at` 之后都不是。只有编译器知道哪些对象存在，所以它和 C++26 一样是 `consteval` 函数，按下面 `consteval` 的规则检查：可以在 `if consteval` 的编译期分支、常量的初始值、`static_assert` 等只在编译期执行的代码里用，在别的 `consteval` 函数里用；在 `constexpr` 函数模板的实例化或 lambda 里用，那个函数变成立即函数（P2564）。空指针、指向末尾之后的指针报错，和 clang 一样。用处是像 `string` 那样，在 union 里放两种表示、运行时按字节区分的类：`optional<bool>` 可以用一个字节，"没有值"是 2（`test/codegen/run-if-consteval.kn`）。不需要 `import std;`，和 `std::allocate` 一样是编译器认得的名字（§11）。
- 编译期执行的调用可以嵌套到 `-fconstexpr-depth` 允许的深度（`test/sema/constexpr-depth.kn`）。解释器每嵌套一层调用要用一段编译器自己的栈，用到一定量时换到一个新的 8 MB 栈上接着执行，和 clang 的做法一样。
- 枚举的值可以调用函数（§4.6）。Kern 的声明不分先后（§2），编译器分层处理：先定类和枚举，再定类成员的类型和函数签名，然后才登记好所有函数。枚举的值、常量、模板的值实参在用到时才算，用到它们的类成员类型、函数签名、别名在函数登记好之前就要定下来；值里有函数调用、要构造类的对象或者要执行代码时，这条声明先挂起，等函数登记好再算（§4.7），所以函数写在哪里都行，`struct Board { Grid<int32_t(Size::Medium)> g; };` 可以写在 `Size` 和它调用的函数前面。值在第一次用到时算，之后都用这个结果；它调用的函数的函数体在那时检查，只检查一次。不能挂起的地方是特化的模板实参，在那里用到这样的值报错，指出用到的地方。结果和 clang、gcc 按 C++ 的顺序写出来的同一个程序相同（`test/codegen/run-enum-values-calling.kn`、`test/sema/enum-values-calling.kn`、`test/sema/values-before-functions.kn`、`test/modules/enum-values-calling.kn`）。
- **`consteval` 函数**，和 C++23 一样（M9 第 1 步）：`consteval int32_t sq(int32_t x) { return x * x; }` 的每次调用都在编译期算，程序里没有它的代码。用处是在编译期检查参数，比如格式串（`std::format` 用的办法）：构造函数是 `consteval` 的，检查失败时调用不是常量，报错。
  - **立即调用**：在立即函数上下文之外调用立即函数，这个调用必须是常量，编译器在检查函数体时算出它的值，程序里用这个值。立即函数上下文是：另一个立即函数的函数体、只在编译期执行的代码（`if consteval` 的编译期分支、常量和 `constexpr` 变量的初始值、`static_assert`、模板实参、枚举的值）、不求值的操作数（`sizeof`、`decltype`）。算不出来时报错，说出原因，比如参数 "'n' is a parameter, which only exists when the function is called"，并指出这个调用。嵌套的调用 `sq(sq(n))` 只报最外层一次；`sq(sq(2))` 是常量。
  - 隐式的调用也算：`consteval` 的转换构造函数（`implicit consteval`）、`consteval` 的默认构造函数（`Seed s;`、作为成员或数组元素默认构造；值在函数里算一次，每个对象拷贝它）、`consteval` 的拷贝构造函数（拷贝常量可以，拷贝参数报错）、`consteval` 的 `operator=`、默认成员初始值、默认实参里的调用。
  - **地址**：立即函数没有代码，不能取地址留到程序里：`Fn p = sq;` 报错；立即调用的结果指向立即函数也报错。在立即调用的实参里可以取，比如 `apply(sq, 5)`，整个调用在编译期算。
  - **P2564（C++23）**：lambda 的 `operator()` 和 `constexpr` 函数模板的实例化里，在不是常量的地方调用了立即函数（比如用了参数），它自己就变成立即函数，而不是报错；这样 `constexpr T twice(T x) { return sq(x) * 2; }` 可以写。调用它的地方再按立即调用检查，报错时注释说出它为什么是立即函数（"'twice' is an immediate function because of this: …"）。普通 `constexpr` 函数（不是模板、不是 lambda）里这样写报错，和 C++ 一样。lambda 变成立即函数时，它到函数指针的转换也是。
  - 声明规则，和 clang 一样报错：变量不能 `consteval`（常量写 `constexpr`）；`consteval constexpr` 不能一起写；析构函数不能 `consteval`；`main` 不能；同一个函数的声明要么都写 `consteval`，要么都不写；虚函数的覆盖和被覆盖的函数要么都是 `consteval`，要么都不是。`consteval` 虚函数在虚表里的位置是空指针：通过基类调用它也是立即调用，在编译期按编译器自己的表派发。
  - 生成代码时跳过立即函数。死掉的 `if consteval` 编译期分支里对它的调用生成 `llvm.trap`，取地址生成空指针，这些分支在程序里不会执行（`nm` 看不到立即函数）。
  - 跨模块：调用另一个模块的 `consteval` 函数，调用方在编译期执行它，依赖它的 `run:` 哈希（§2.4），改它的函数体或它用到的常量会重新编译调用方，只调用那个模块别的函数的模块不重新编译（`test/modules/consteval-run.kn`）。
  - **默认实参和默认成员初始值里的立即调用在每次使用时算**，和 C++ 一样（CWG2631，C++23 按缺陷修正处理）：声明处只检查，不算；每个用到默认实参的调用、每个用到默认成员初始值的构造各算一次。算不出来时错误报在使用处，注释说是哪个默认实参或成员（"in the default argument of 'a' of 'f', which this call uses"），每处使用报一次；没有调用用到的默认实参不算，也不报错。clang、gcc 也是这样。
    - "使用处"和 clang 一致。调用：`o.f()` 是成员名的位置，调用对象的 `o()` 是左括号，`o[i]` 是左方括号，别的是调用表达式的开头。默认实参里又用到别的默认实参，仍然算外层那个调用的；函数体里的代码属于函数自己。默认成员初始值：经过用户写的构造函数，是构造函数名的位置；没有构造函数的类默认构造，是类名的位置（C++ 里那是编译器写的构造函数），错误报在创建对象的地方，注释指向类；`T{...}` 里没给值的成员是右花括号的位置；`std::array` 的元素在数组的位置。
    - 实现：声明处检查默认代码时，把要在使用处算的东西记下来（`BodyInfo` 的 per-use 记录）。每次使用，把声明处的记录复制一份，按使用处重新算，存进使用它的函数的记录里，键是（使用处的位置，参数或成员）；生成代码时按同样的位置取出来。两边算出的位置必须相同，调试版里取不到会断言失败。
- **`std::bit_cast` 在编译期**：解释器里的对象带类型，不是字节（见上面 `string` 那条），所以 `bit_cast` 先把值按 `From` 的布局拆成字节（小端），再按 `To` 的布局组装。规则和 C++ 的 [bit.cast] 一样，报错的情况和 clang 一样：
  - 两边的类型里有指针或者 union（成员里有也算），报错，说出是哪个成员。地址在编译期还不知道；union 的字节 C++ 不允许在编译期拆。
  - 目标里的一个值要用到填充字节，或者来源里没有值的成员的字节，报错，说出是来源的第几个字节。只有 `uint8_t` 可以从这样的字节得到，得到的这个字节也没有值，读它才报错（C++ 允许 `unsigned char` 和 `std::byte`）。
  - `bool` 只能从 0 和 1 得到。
  - 结果可以做常量。浮点数常量在编译器里存成能读回原值的文字，NaN 存它的全部位，`bit_cast` 得到的 NaN 的符号和载荷在常量里、在生成的代码里都不变（`test/codegen/run-bit.kn`）。
- **`std::to_chars` 在编译期**（§4.5）：整数和浮点数的每个形式都能在编译期执行，C++23 只允许整数的。`std::bit_cast` 和 `__builtin_mul_high` 解释器都能算。步数很少：`0.1` 的最短形式约 270 步，保留 17 位的 `scientific` 约 420 步，要 20 位（走大整数）约 860 步，默认上限是 1048576 步。
- **`std::source_location`**（C++20）：`std::source_location::current()` 是 `consteval` 函数，它的默认实参是编译器内建的 `__builtin_source_location()`，和 libc++、libstdc++ 的写法一样。成员有 `file_name()`、`function_name()`、`line()`、`column()`，默认构造的对象是空串和 0。写在默认实参或默认成员初始值里时，按上一条得到使用处的位置，常见用法是日志函数 `void log(std::string_view msg, std::source_location at = std::source_location::current())`；标准库的检查也这样报告调用处（§9）。
  - 表示：和 libc++、libstdc++ 一样，`source_location` 只有一个指针，指向编译器在只读数据里放的常量 `{文件, 函数, 行, 列}`（`std::source_place`），所以传它只传一个指针。这个常量是"没有名字的常量对象"（`ConstValue::Object`）：编译期执行时它是解释器里的只读对象，可以放进常量（`constexpr std::source_location here = ...;`）；生成代码时每处位置一个私有常量，文件名的字符串在一个模块里只放一份。
  - 行和列与 clang 相同；gcc 的行相同，列的取法不一样。`function_name()` 用 Kern 报错时的名字：`b::S::m`、`twice<int32_t>`、`V::operator+`、`V::~V`、`main::(lambda)`，编译器写的构造函数是 `Point::Point`，命名空间作用域里是空串。clang、gcc 给出完整签名（`int main()`），C++ 标准没有规定格式。
  - 跨模块：值只取决于使用它的文件。别的模块里的默认实参用的是调用方的位置，不增加依赖；被调用的模块改了、行号变了，只重新编译它自己（`test/modules/source-location.kn`）。
  - 测试：`test/codegen/run-source-location.kn`（和 clang 编译同一程序对照行列，-O0 和 -O2）、`test/sema/default-immediate.kn`（和 clang 拒绝同样 10 处）。
  - 测试：`test/sema/consteval.kn`（和 clang 拒绝同样 14 处）、`test/codegen/run-consteval.kn`（格式串检查、隐式调用、P2564，-O0 和 -O2，生成的代码里没有立即函数）、`test/codegen/run-consteval-virtual.kn`、`test/sema/if-consteval.kn`、`test/modules/consteval-run.kn`。
- **常量里可以用程序里的对象，只要不用它的值**，和 C++23 一样（P2280，C++ 当作缺陷修正，适用于所有版本）。函数里的常量表达式可以写参数、局部变量、引用绑定的对象和 `this`：取成员、在上面调用不读它的成员函数、取地址、绑引用都行，比如引用参数 `const std::array<int32_t, 7>& a` 的 `a.size()` 可以做模板实参，`consteval` 成员函数可以在程序里的对象上调用，带捕获的 lambda 只要不读捕获的值就能在编译期调用。解释器里它们是"不知道值的对象"（KIR 的 `unknown` 指令）：结构和类型都在，值不在。
  - 报错，并说出是哪个对象、为什么不知道：读它（"computing it reads 'n', a parameter, which only exists when the function is called"；引用说 "the object 'r' refers to, which is only known when the function is called"；还有 `'*this'`）、写它、给出它的地址做常量的值、通过它调用虚函数（它真正是哪个类不知道，C++ 规定的；对 `final` 类和局部变量也一样，clang 同样报错，gcc 不报）、把引用或 `this` 绑定的对象转成派生类、找它的虚基类。
  - 地址比较：同一个对象里的照常比较（`&s.v == &s.v`、`&s.v < &s.arr[0]`）；引用或 `this` 绑定的对象可能是任何一个对象，和别的对象、和 `nullptr` 比较报错。按值的参数和局部变量是确定的对象，可以和别的对象比较。这些和 clang 一致；gcc 更严，同一个对象里的比较也报错。
  - 和 clang 的差别：在不是 `constexpr` 的成员函数里，常量表达式通过 `this` 调用成员函数（`constexpr int32_t c = capacity();`），P2280 允许，gcc 接受，Kern 接受；clang 23 还不接受。
  - 指针参数不在 P2280 里：`p->k()` 要读 `p` 的值，报错，和 C++ 一样。
  - 测试：`test/sema/unknown-references.kn`（除上面那一处，和 clang 拒绝同样的地方）、`test/codegen/run-unknown-references.kn`（输出和 gcc 相同，-O0 和 -O2）。
- 报"不是常量"时说出原因：参数和局部变量说 "computing it reads 'n', a parameter, which only exists when the function is called"、"a variable of the program, which only exists when it runs"，并指出声明的地方，和 clang 的 "read of variable whose value is not known" 相当。

---

## 11. 内存

**没有 `new`/`delete` 关键字**，对应的能力都由库函数提供，而且基本都沿用 C++ 已有的库名：

| C++ | Kern |
|---|---|
| `operator new(n)` / `operator delete(p)` | `std::allocate<T>(n)` / `std::deallocate(p, n)` |
| placement new：`new (p) T(args...)` | `std::construct_at(p, args...)`（C++20 已有） |
| 显式析构：`p->~T()` | `std::destroy_at(p)`（C++17 已有） |
| `new T(args)` | `std::make_unique<T>(args...)` |
| 全局替换 `operator new` | 链接期可替换的符号 `__kern_alloc` / `__kern_free`，默认调用 libc 的 `malloc`/`free` |
| 为某个类重载 `operator new` | 不支持。需要的话，把分配器作为模板参数传入 |

- 目前（M4a）这四个函数是编译器内建的：解析器认得 `std::allocate`、`std::deallocate`、`std::construct_at`、`std::destroy_at` 这四个名字，不需要 `import std;`。`allocate<T>(n)` 直接调用 `malloc(n * sizeof(T))`，乘法溢出时终止程序；`deallocate` 直接调用 `free`。`__kern_alloc`/`__kern_free` 要等有运行时库（M6）。`construct_at(p, args...)` 按 `T{args...}` 的规则在 `p` 处构造；`destroy_at(p)` 调用析构函数，`T` 没有析构函数时什么也不做。
- **`std::unique_ptr<T, D>`**（`lib/std/memory.kn`）：接口和 C++ 一样，`D` 默认是 `std::default_delete<T>`。有默认构造、从 `nullptr` 的 `implicit` 构造、从 `T*` 的构造（不是 `implicit`，要写 `std::unique_ptr<T>{p}`）、带删除器的构造、移动构造和移动赋值、`= nullptr`、`*`、`->`、`get`、`get_deleter`、`operator bool`、`release`（标了 `[[nodiscard]]`）、`reset`、`swap`、`==`。它声明了移动构造函数而没有声明拷贝构造函数，按 §5.4 就不能拷贝，不需要写 `= delete`（写了效果一样，只是报错信息会直接说拷贝构造函数被删除）。没有数据的删除器不占空间（§5.1），所以 `unique_ptr<T>` 和 `T*` 一样大。`std::make_unique<T>(args...)` 也在这个文件里。`unique_ptr<Circle>` 可以隐式转成 `unique_ptr<Shape>`（`std::unique_ptr<Shape> p = std::make_unique<Circle>(1);`），删除器也随之转换；`Shape` 的析构函数是虚的（§5.7），所以析构的是 `Circle`。`Shape` 是接口、不在 `Circle` 开头时也一样：`default_delete` 先用 `dynamic_cast<void*>` 找到整个对象的起点，再析构、释放（C++ 靠编译器生成的"deleting destructor"做同一件事）。
- 和 C++ 的差别：没有 `unique_ptr<T[]>`（需要偏特化，M7 有了，还没写；先用 `std::vector`）；`unique_ptr<void, D>` 写不出来（`void` 现在能做模板实参了，但成员都随类一起声明，`T& operator*()` 在 `T = void` 时声明不出来；C++ 用 `add_lvalue_reference_t<T>` 绕过）；没有 `<`（等 `operator<=>`）。
- `std::swap(a, b)` 和 `std::exchange(obj, value)` 在 `lib/std/utility.kn`。`std::shared_ptr` 要等有了原子操作。
- 对象生命周期的规则和 C++ 一样：`construct_at` 开始生命周期，`destroy_at` 结束生命周期。在未构造的内存上读取对象是 UB。
- 编译期执行（§10）时这些规则都会检查，和 clang 一样：`allocate` 得到的内存里没有对象，`construct_at` 之前读写都报错，`int32_t` 也一样（`*p = 3;`）。C++20 在运行时让 `malloc` 来的内存自动有 `int` 这类对象（P0593），常量求值不适用，clang 也报错。`destroy_at` 之后读写、调用成员函数、再次析构都报错，作用域结束时析构一个已经 `destroy_at` 过的变量也是；存储还在，可以再 `construct_at`。对有虚函数的类，`destroy_at` 结束的是整个对象（析构函数是虚的）。没释放的内存报错并指出分配的位置（`test/sema/constexpr-allocate.kn`、`test/codegen/run-constexpr-allocate.kn`）。`deallocate(p, n)` 的 `n` 和分配时不同也报错：C++ 要求 `n` 等于 `allocate` 时给的数（[allocator.members]），库函数的前提不满足时常量求值可以报也可以不报（[expr.const]/5），clang 和 gcc 不报，Kern 报。运行时不检查，和 C++ 一样。
- **严格别名规则**，和 C++ 的一样：一块内存里放的是什么类型的对象，就只能按那个类型读写，否则是 UB。例外有三条：
  - `char`、`int8_t`、`uint8_t` 可以读写任何对象的字节。
  - 同样大小的有符号和无符号整数可以互相读写，比如通过 `uint32_t*` 读一个 `int32_t`。
  - 指针和引用不分指向什么，算同一种类型：通过 `void**` 读一个 `int32_t*` 是允许的。这一条比 C++ 宽，C++ 里是 UB。

  类的成员按它自己的类型算：通过 `int32_t*` 读写某个对象的 `int32_t` 成员是允许的。
- 有这条规则，是为了让优化器知道哪些读写互不相干。例如 `vector<int32_t>` 往元素里写一个 `int32_t` 之后，它的三个指针成员不可能被改掉，不用从内存里重新读。没有这条规则，循环里每写一个元素都要重读一遍。代价是 `*reinterpret_cast<float*>(&i)` 这种写法成了 UB，而且编译器不报错：它查不出一个指针实际指向什么。Rust、Swift、Zig 没有这条规则，它们靠别的信息（Rust 的 `&mut` 独占）得到同样的优化；Kern 的指针和引用同 C++，没有那些信息。
- `-O1` 及以上，编译器按这条规则给每次读写标上类型（LLVM 的 TBAA）。`-fno-strict-aliasing` 关掉它：这时按别的类型读写不会被优化掉，但语言上仍然是 UB。`-O0` 不做这项优化。
- 通过 `union`（§4.6）的成员读写，按"可能和任何读写重叠"处理，不标类型。

---

## 12. 与 C 互操作

```cpp
extern "C" int32_t printf(const char* fmt, ...);
extern "C" void* malloc(size_t n);

export extern "C" int32_t kern_add(int32_t a, int32_t b) { return a + b; }
```

- `extern "C"` 声明的函数按 C ABI 调用，只有这种声明可以带 `...`。
- `export extern "C"` 定义的函数按 C ABI 导出，名字不做修饰。
- 类的布局和 clang 相同（§5.7）。没有基类和虚函数的 POD 类按成员声明顺序排列，只要成员类型兼容，就能和 C 结构体对应上。
- 普通 Kern 函数的名字修饰方案由编译器自己定。

---

## 13. 禁用的写法汇总

这些都是 C++ 里合法、Kern 里报错的写法，并附上对应的替代写法。

| C++ 写法 | 原因 | Kern 写法 |
|---|---|---|
| `#include`、`#define`、`#ifdef` | 预处理器 | §2.5 |
| `T x(args);` | most vexing parse | `T x{args};` |
| `T(x);` 当声明 | 和函数式转换有歧义 | 本来就是声明的话，写 `T x;` |
| `int32_t a, *b;` | 声明符语法 | 一条声明只写一个名字 |
| `void (*f)(int32_t);` | 声明符语法 | `using F = void(*)(int32_t); F f = ...;` |
| `int32_t a[10];` | C 数组会退化 | `std::array<int32_t, 10> a{};` |
| `(T)x` | C 风格转换 | `static_cast<T>(x)` 或 `T(x)` |
| `enum E { A };` | 无作用域，可隐式转整数 | `enum class E { A };` |
| `typedef` | 被 `using` 取代 | `using` |
| `int32_t x;` | 未初始化 | `int32_t x = 0;` |
| `if (ptr)`、`!n` | 隐式转 bool | `ptr != nullptr`、`n == 0` |
| `if (a = b)` | 赋值当条件 | 先赋值，再单独写条件 |
| `a, b` | 逗号运算符 | 拆成两条语句 |
| `goto` | — | 结构化控制流 |
| `0` / `NULL` 当空指针 | — | `nullptr` |
| `throw` / `catch` | 没有异常 | `std::expected` + `try` |
| `new` / `delete` | — | §11 |
| 只用 `std::enable_if` 区分的重载 | SFINAE | `requires` |

---

## 14. 推迟到以后的功能

- **M7**：lambda
- **以后**：反射、线程与原子操作、`shared_ptr`、协程（暂不打算做）、调试信息（DWARF）、LSP

---

## 15. 实现

- **实现语言**：C++20。
- **后端**：LLVM，固定一个大版本。目前本机是 LLVM 23（Homebrew 安装），升级时集中处理 API 变化。
- **构建**：CMake + Ninja，只用于构建编译器本身。
- **测试**：LLVM 的 `lit` + `FileCheck`。每个测试是一个 `.kn` 文件，在注释里写期望的输出或诊断信息。
- **流水线**：

```
对每个模块（先依赖，后自己；根模块最后）：
  模块的所有文件 → 词法分析
               → 预扫描顶层声明（收集本模块的类型名和模板名）
               → 解析文件开头的 import，递归加载它们指向的模块
               → 解析（知道本模块和 import 进来的模块里哪些名字是类型、哪些是模板）
               → 语义分析（整个模块一起，分层：类名 → 类的成员 → 函数签名
                           → 挂起的声明（decltype、调用函数的值，§4.7）→ 函数体
                           → 用到的模板函数体）
                 每检查完一个函数体，立刻生成它的 KIR（一个控制流图）
               → 每个名字的哈希，用到的外部名字（§2.4）
对每个要生成代码的模块（前端全部做完之后，几个模块同时做）：
  它自己的函数的 KIR，加上沿着调用能到的模板实例化函数的 KIR
               → LLVM IR（一个 Kern 模块对应一个 LLVM 模块）→ 目标文件，存进缓存
                 -O1 及以上：→ ThinLTO 链接前的优化 → 带摘要的 bitcode，存进缓存
-O1 及以上：全部 bitcode → ThinLTO（每个模块导入别的模块里值得内联的函数，
            再优化、生成目标文件，几个模块同时做，结果按模块缓存）
全部目标文件 → 链接

缓存里的目标文件还能用的模块（§2.4）跳过上面所有步骤；别的模块需要它的声明时，
它只走到语义分析的"函数签名"这一层，解析时跳过普通函数的函数体（模板的要解析，§8.6）。
```

### KIR

语法树和 LLVM IR 之间有一层 Kern 自己的中间表示（`src/kir/`）。`kernc --dump-kir` 打印它。

```
func _K3use.b {
...
for.body.2:
  %15 = slot Res 'inner'
  %16 = load int32_t %7
  call _K3ResC.i32(%15, %16)
  %18 = load bool %2
  branch %18, if.then.5, if.end.6
if.then.5:
  call _K3ResD(%15)          ← break 之前析构 inner
  jump for.end.4
```

它的位置是：程序的含义已经完全写出来，和目标机器有关的事一件还没定。

- **语言自动做的事都是指令。** 作用域结束时的析构、按值传参时的拷贝、临时对象在完整表达式结束时的析构、编译器生成的拷贝逐成员展开，全部按发生的顺序出现。这些规则只在"语法树 → KIR"这一步（`src/lower/`）实现一次。
- **指令的含义是语言规定的含义。** `div` 在除数为零时终止程序、`INT_MIN / -1` 回绕（§4.2）；`shl` 在移位数越界时终止；`allocate` 在字节数溢出时终止。怎样用目标机器的除法做出这个效果是后端的事。所以读 KIR 的任何程序（后端、以后的常量求值解释器）看到的是同一个程序。
- **类型是 Kern 的类型。** `uint8_t` 和 `char` 在这里是两种类型，`bool` 在内存里占几位由后端决定。
- **一个函数是几个连续数组**：指令、基本块、类型表、操作数表，互相用 32 位下标引用，不用指针。
- **对象的生命期是指令。** `slot` 给出整个调用期间都在的存储，执行到它时其中的对象开始，执行到 `end` 时结束：变量在作用域结束时，临时对象在完整表达式结束时（`slot` 标着 `temporary`）。规则：一块存储只能在执行到它的 `slot` 之后、执行到它的 `end` 之前读写；`end` 之后要等再次执行到 `slot` 才能再用。这是程序运行时的规则，不是写法上的：校验器允许在函数的任何地方用一个 `slot`，因为一个指令有没有在 `end` 之后执行，要看走了哪条路。标着 `zeroed` 的 `slot`（析构标记等）从调用开始就在用，没有 `end`，不受这条规则约束。`begin` 和 `finish` 是已有存储里的对象的开始和结束（`construct_at`；`destroy_at` 在析构函数之后），存储不变（`test/kir/object-lifetime.kn`）。`activate` 是 `u.m = x` 让 `m` 成为 union 放着的成员（在两边都算完之后、写入之前）；只有初始化、`begin` 和 `activate` 会换成员，普通的写入不会。后端不为它们生成代码（不是 `alloca`，没有 `lifetime` 标记可用）；解释器用它们查出生命期之外的使用，`-fpoison-ended-objects` 下 `finish` 也把对象自己的字节填成 0xAA（不含尾部填充，那里可能放着外面对象的成员）。
  - 编译期的解释器按这条规则查出悬空的地址（§10）。
  - `-O1` 及以上，后端把 `slot` 和 `end` 变成 LLVM 的 `llvm.lifetime.start`/`end`（`zeroed` 的不加），生命期不重叠的对象可以共用栈空间，和 clang 一样（`test/codegen/ir-lifetime-markers.kn`）。LLVM 对这两个标记的要求正是上面的规则：对象结束后真的去读写它才是未定义行为。所以 Lower 如果在 `end` 之后还用了这块存储，`-O0` 下看不出来，优化后却可能生成错误的代码。
  - 查这种错误靠运行：隐藏的调试选项 `-fpoison-ended-objects` 让 `end` 把存储填成 0xAA（并且不生成 `lifetime` 标记），结束后还在读的地方输出就会变。`lit` 的 `--param kernc_flags="..."` 给每个测试的 `kernc` 加上参数，可以用 `-O2`、`-fpoison-ended-objects` 把整套测试跑一遍；测试里能运行的程序在 `-O0`/`-O1`/`-O2`/`-O3` 和加上这个选项之后输出都相同。

- **调用约定只写一处。** 函数被调用时拿到的值的顺序（类类型结果的地址、`this`、基类版本的 VTT、参数）由 `kir::Convention` 给出，Lower、解释器、校验器、后端都从这里取，不各算各的。`call` 的标记有名字（`CallVirtual`、`CallBaseVariant`）。常量表达式里用到外层函数的局部 `constexpr` 变量是单独一条指令 `localconst`，只能出现在常量表达式里（校验器检查），`global` 只指程序的全局变量（带 `temporary` 标记时是常量引用绑定的临时对象）。类类型的局部常量是 `constobject`：一个只读对象的地址，值在函数附带的常量表里。

**校验。** `src/kir/Verify.cpp` 检查一个函数是否守 KIR 的规则：每个基本块恰好以一条跳转、分支或返回结束；一条指令用到的值在到达它的每条路径上都已经算出来；操作数的种类和指令要求的一致；调用传的值和被调函数的签名对得上。违反规则一定是编译器自己的错，不是被编译程序的错。带断言的构建（测试用的就是）默认每个函数都校验，发布构建用 `--verify-kir` 打开。

后端（`src/codegen/`）只做直译，不再知道任何语言规则，约 1950 行，大部分是 Itanium ABI 的虚函数表、VTT 和 thunk：这些属于目标平台的约定，放在后端是对的。

**目标处理器和 clang 不加 `-march`、`-mtune` 时一样**（`kern::defaultTargetCPU`）：arm64 macOS 上为 Apple M1 生成代码（所有 Apple 芯片的 Mac 都能跑），按 `apple-m5` 调度；x86-64 macOS 是 `penryn`，x86-64 Linux 是 `x86-64`，arm64 Linux 是 `generic`。每个函数带 `"target-cpu"` 和 `"tune-cpu"` 属性，和 clang 的一样，因为 LLVM 的优化和代码生成按函数问这两个值。以前 Kern 给的是 `generic`：同一段代码比 clang 编的慢，`std::to_chars` 的最短形式慢了约 4 ns（§4.5）。测试：`test/codegen/ir-target-cpu.kn`、`ir-target-cpu-apple.kn`。

**跨模块内联：ThinLTO。** 一个模块调用另一个模块的函数，模块分开编译的话只能是一次调用，看不到函数体。-O1 及以上生成可执行文件时，Kern 用 LLVM 的 ThinLTO，和 `clang -flto=thin` 是同一套机制：

- 每个模块不直接生成目标文件，而是做完 ThinLTO"链接前"的那部分优化，写成带摘要的 bitcode（`.kern/O2/geom.bc`）。摘要记着每个函数有多大、调用了谁。
- 链接之前，kernc 在自己的进程里跑 ThinLTO（`kern::thinLink`）：读所有模块的摘要，给每个模块挑出别的模块里值得内联的函数导入进来（"链接前"优化之后不超过 100 条指令，和 clang 的默认值一样），再做剩下的优化、生成目标文件，几个模块同时做。然后照旧交给 `cc` 链接。
- 告诉 LTO 每个符号的情况，相当于链接器的那一步：除了 C 库，整个程序都在这里。同名的定义取第一个（模板实例化每个用到的模块各有一份）。Kern 自己的名字（`_K` 开头）程序外面看不到，LTO 可以把它们改成内部的、删掉不再被调用的。`main` 和 `extern "C"` 函数可能被 C 代码调用，留着。导入的函数调用了它所在模块的内部函数（§2.7）的话，ThinLTO 自己把那个函数改成外部可见。
- 增量编译：前端和 §2.4 一样，改一个函数体只重新编译这个模块。ThinLTO 的结果按模块缓存在 `.kern/O2/lto/`，键包括这个模块的 bitcode 和它导入的每个函数所在模块的哈希。所以一个被内联到别处的函数体改了，内联了它的模块要重新生成代码，但不重新解析和检查；没有导入它的模块直接用缓存。
- **为什么不把函数体导出给 import 它的模块**（像 C++ 头文件里的函数，或 Rust 的 `#[inline]`）：那样导入方的前端要检查、生成这些函数体，改了函数体，导入方的前端也要重编，§2.4 那张表就不成立了；还得另定规则挑哪些函数导出。ThinLTO 按整个程序的调用图挑，不动前端的依赖模型。
- 代价：
  - 每次链接 ThinLTO 都要看一遍所有模块的摘要，没变的模块从缓存取目标文件。
  - 被导入的函数在导入它的每个模块里各编译一次。
  - 导出的函数即使每个调用都被内联了，也还留在程序里：它的模块单独生成代码，不知道别处都内联了。clang 也是这样，要靠链接器的 `-dead_strip`（Linux 上是 `--gc-sections`）删掉，Kern 还没有传这个选项。
  - 编译时间（发布版的 kernc，上面那个 `to_chars` 的测速程序，用 `std`，-O2，三轮取最快）：

    | | ThinLTO | `-fno-lto` |
    |---|---|---|
    | 冷构建 | 0.30 s | 0.27 s |
    | 什么都没改 | 0.08 s | 0.10 s |
    | 改根模块的代码 | 0.13 s | 0.10 s |
    | 改 `std` 里一个被内联到根模块的函数体 | 0.29 s | 0.28 s |

    冷构建多约 10%。改了根模块，它要在 ThinLTO 里再生成一次代码，多约 30 ms。什么都没改的时候反而快一点：ThinLTO 删掉了不再被调用的函数，链接的东西少。改的东西如果在"链接前"的优化里就消失了（没用到的变量、`+ 0`），bitcode 不变，ThinLTO 直接用缓存。
  - `-c`、`--emit-llvm` 和 -O0 不用 ThinLTO。`-fno-lto` 关掉它，每个模块单独优化，缓存在 `O2-no-lto` 里。
- 库要配合：一个函数要能被导入，它在自己模块的"链接前"优化之后要足够小。`to_chars` 原来把三种进制写在一个 `unsigned_to_chars` 里，有 127 条指令，导入不了。现在进制的分派写在模板 `to_chars<T>` 里：它在调用方的模块里实例化，进制通常是常量 10，分派被优化掉，剩下的 `decimal_to_chars` 被导入、内联。libc++ 把十进制单独写成一个函数，也是这个道理。
- 效果见 §4.5 的速度表：整数和浮点数的 `to_chars` 都和 libc++ 持平或更快。
- 测试：`test/modules/thinlto.kn`（函数被内联进去了；改了被内联的函数体以后，结果是新的；缓存）、`test/driver/time-report.kn`。

### 语法树和分析结果分开存

函数体的语法树在解析完以后不再改变。语义分析查出来的东西记在树的旁边，每个函数体一份（`src/ast/BodyInfo.h`）：

| 记的是什么 | 例子 |
|---|---|
| 每个表达式的类型、是不是左值 | `a + b` 是 `int32_t` |
| 在使用它的地方被隐式转换成什么类型 | `int64_t x = i;` 里的 `i` 转成 `int64_t` |
| 名字、成员、调用、运算符、`T{...}` 各自指向哪个声明 | `v.push_back(1)` 调的是哪个函数 |
| 字面量的值、字符串解码后的字节 | `'\n'` 是 10 |
| `return local;` 里的 `local` 按移动处理 | |
| 局部变量的类型，`T x{a, b};` 折成的 `T{a, b}` | `auto x = f();` 的 `x` 是什么类型 |
| 构造函数初始化列表每一项对应的成员 | |

表达式在解析时按顺序编号，一个函数里的表达式编号连续，所以这份记录是一个按编号下标访问的数组；局部变量同样按函数内的序号存。语法树上没有"隐式转换"这种节点，`--dump-typed-ast` 里的 `ImplicitCastExpr` 和隐式的 `MoveExpr` 是打印时按记录补出来的。

这样分开是为了让同一棵树能被分析多次：模板的函数体只有一棵树，每个实例化是这棵树的又一份记录。clang 的做法是把结果写回树上，所以实例化一次就要把整棵树复制一遍（`TreeTransform`）。

**为什么先检查、后生成 KIR，而不是边检查边生成。** 子表达式该往哪里生成，要等重载决议之后才知道。`f(T{1, 2})` 里的 `T{1, 2}` 保证直接构造在实参的位置上（§5.4），但 `f` 有重载时要先知道实参类型才能选出 `f`，选出来才知道参数是 `T`、`const T&` 还是 `T&&`。所以每个函数体走两遍：第一遍定类型、选函数，写这份记录；第二遍（`src/lower/`）按目标位置生成指令。这两遍按函数紧挨着做：检查完一个没有错误的函数体，立刻生成它的 KIR，记录随即清空给下一个函数用。带类型的结果不长期占内存，模板的每个实例化留下的只有 KIR；只有 `--dump-typed-ast` 会把记录留下来。一个实例化函数的 KIR 全程序只生成一次，用到它的模块共用。

**为什么不用 MLIR。** MLIR 是 LLVM 里用来定义多层 IR 的框架，ClangIR 建在它上面。它的每个操作是堆上单独分配、带 use 链表的对象；KIR 一条指令是数组里的 24 字节，可以直接算哈希、落盘、解释执行，这三件事后面都要用。Kern 在语法树和 LLVM IR 之间只有一层，用不上 MLIR 逐层下降的长处。它值得要的部分（校验器、文本解析、结构化的作用域）在 KIR 里自己做。

写在声明上的只有签名：参数类型、返回类型、成员类型、类的特殊成员函数。模板的每个实例化有自己的一份声明（§8.6），所以这些不妨碍函数体的树共用。

**历史。** 最初计划有 KIR，M2c 和 M3 两次以"眼下不需要"推迟了，代码生成器直接从语法树生成 LLVM IR，这是 clang 的结构。M4a 做完模板以后重新审视：语义分析和代码生成器各自要知道一遍"哪些函数被用到"，模板只能靠重新解析 token 来实例化，常量求值没有地方落脚，这些都是缺这一层的后果，于是补上了。重新解析后来换成了共用一棵树（§8.6）。

**还没有做完的部分**（按顺序）：

1. （已完成）模板实例化共用模板的树，只新建声明的签名；"检查"和"生成 KIR"按函数紧挨着做。
2. （改了方案）原计划是"哪些函数被用到"从 KIR 的调用指令读，删掉语义分析的登记。登记必须留着，原因见 §8.6；删掉的是生成 KIR 那一步里重复的一份。
3. 按名字的接口哈希已完成（§2.4）。还剩：实例化函数全程序只生成一次机器码（现在 KIR 只有一份，但每个用到它的模块各生成一份 LLVM 函数，链接时合并）。并行编译已完成，见下面"并行"一段。
4. 和 clang 的对比已完成，见下面"和 clang 的对比"。结论：语法树不改成数组存储。


**并行。** 前端是单线程的，后端按模块并行。所有模块都检查完、没有错误之后，语法树和 KIR 不再有人写；每个要编译的模块是一个任务，有自己的 `LLVMContext` 和 `TargetMachine`，在线程池里从 KIR 生成 LLVM IR、优化、写目标文件。`-j<N>` 指定同时做几个，默认是处理器的核数。输出和 `-j1` 逐字节相同：`-v`、`--dump-kir`、`--emit-llvm` 的内容按模块顺序拼起来，不按完成顺序。

这样分的依据是测量：30 个模块、每个 400 个函数的程序，`-O0` 下前端（到 KIR 为止）约 0.1 秒，后端约 0.5 秒。12 核机器上总时间从 0.65 秒降到 0.23 秒，剩下的是前端和链接。代价是内存：同时在内存里的 LLVM 模块变多，峰值从 102 MB 涨到约 160 MB，CPU 时间合计也多了一半（0.63 秒到 0.98 秒）。

没有做成"一个模块检查完就交给后端，前端接着做下一个"。那样前端还在往共用的表里加东西（类型、模板的实例化）时后端已经在读，每一处共用的数据都要加锁或者证明不冲突，而能省下的最多是前端那 0.1 秒里的一部分。前端本身并行（clang 和 rustc 都没有做到）要等前端在总时间里占到值得的比例再考虑。

**和 clang 的对比。** 两个程序，各写一份 Kern 和一份等价的 C++（每个模块一个 `.h` 加一个 `.cpp`，`-std=c++20 -fwrapv`），同一台 12 核机器，clang 和 kernc 用同一个 LLVM 23：

- A：30 个模块，每个 400 个小函数，共 1.7 MB 源码，没有模板。
- B：一个模块导出手写的 `vector<T>`，30 个模块各 40 个函数使用它。

| 编译时间（秒） | clang 逐个文件 | clang 12 个进程 | kernc `-j1` | kernc 默认 |
|---|---|---|---|---|
| A，`-O0` | 1.90 | 0.32 | 0.66 | 0.22 |
| A，`-O2` | 4.42 | 0.64 | 2.75 | 0.56 |
| B，`-O0` | 2.02 | 0.33 | 0.20 | 0.09 |
| B，`-O2` | 4.73 | 0.68 | 2.80 | 0.45 |

读这张表要注意三点：

- clang 每个文件起一个进程，空文件也要 0.03 秒，31 个文件就是 0.9 秒左右；B 里每个 `.cpp` 都要重新解析 `vector` 的头文件和它包含的 `<utility>`，只做语法检查就要 1.67 秒。`-O0` 下 kernc 的优势主要来自这两处：一个进程，模板只解析一次。
- `-O2` 下时间花在 LLVM 的优化和指令选择上。单线程比 clang 逐个文件快的那部分，A 里大致就是 clang 起进程和重复解析头文件的时间。
- 峰值内存 kernc 更高：它一个进程装下整个程序（A：`-j1` 107 MB，并行 164 MB），clang 每个进程 35 到 55 MB。

**生成的代码一度比 clang 慢，原因是缺别名信息。** B 的程序循环 10 万次，`-O0` 下 kernc 的版本 1.19 秒、clang 的 1.30 秒。`-O2` 下最初 kernc 0.42 秒、clang 0.27 秒。差别只在一个地方：clang 把 `vector` 的拷贝构造函数内联进了调用者，kernc 的没有，LLVM 给它算的内联代价是 225，阈值也是 225，差一点。没内联，两个 `vector` 就留在栈上，后面的优化都做不了。代价多出来的 40 来自两处：

- `std::allocate` 检查"个数 × 大小"会不会溢出（§11），对照的 C++ 程序直接写的 `malloc(n * sizeof(T))`，没有检查。这一处占 30。给 C++ 版本补上同样的检查后，clang 的代价是 215，仍然内联，运行时间 0.28 秒。真实的 C++ 代码里 `new T[n]` 和 `std::allocator` 也有这个检查，所以原来的对照程序对 Kern 不公平。
- kernc 生成的 LLVM IR 里没有"不同类型的读写互不相干"的信息（TBAA）。clang 有，因为 C++ 有严格别名规则。这一处占 10。给 clang 加上 `-fno-strict-aliasing`（并保留上面的检查），它的代价也是 225，也不内联，运行时间 0.41 秒，和 kernc 一样。

溢出检查是语言要的，不会去掉。严格别名规则后来加进了语言（§11），kernc 在 `-O1` 及以上生成 TBAA。加了之后，同一个程序 `-O2` 下运行 0.27 秒，带检查的 clang 是 0.28 秒；`-fno-strict-aliasing` 下还是 0.40 秒。上面表里 B 的 `-O2` 编译时间也是加了之后的数字，之前是 4.10 和 0.63 秒：函数内联之后变小了，后面的优化和指令选择要处理的代码少。A 没有模板，也没有这类循环，编译时间不变。

另外试过给函数加 `nounwind`、把目标 CPU 设成和 clang 一样、给引用参数加"非空、可解引用"，对这个程序都没有影响。这个结果是个阈值附近的现象：换一个程序，TBAA 带来的差别可能小得多。

**时间花在哪**（`--time-report`，程序 A，`-O0`，`-j1`，毫秒）：

| 阶段 | 时间 |
|---|---|
| 读源码、算哈希 | 8 |
| 词法分析 | 9 |
| 语法分析 | 9 |
| 检查 | 16 |
| 生成 KIR | 22 |
| 每个名字的哈希 | 11 |
| KIR 到 LLVM IR | 59 |
| LLVM 生成目标文件 | 456 |
| 链接 | 42 |

前端一共 75 毫秒，占 11%。**语法树不改成数组存储**：会因此变快的只有语法分析和检查，合计 25 毫秒，不到总时间的 4%，就算快一倍也只省 12 毫秒。"先检查、后生成 KIR"多走的那一遍是 22 毫秒，3%。要让编译更快，该看的是后端那 500 毫秒。

**模块在驱动器里的组织。** `Compilation`（`src/driver/`）负责加载模块树：按 import 递归加载，用一个栈检测循环依赖，结果是一个依赖在前的模块列表。所有模块的 AST 放在同一个 `ASTContext` 里，所以跨模块引用就是普通的指针：`geom::area` 解析出来的 `FunctionDecl` 和 `geom` 模块自己用的是同一个对象。代码生成时每个模块用一个新的 `LLVMContext`，引用到别的模块的函数就生成一个 `declare`，由链接器接上。这也是以后并行编译各模块的前提：模块之间在 LLVM 这一层没有共享状态。

### 类类型的调用约定

Kern 函数之间传递类对象时，实参是指向调用方所做拷贝的指针，返回值写进调用方提供的内存（隐藏的第一个参数）。小对象不走寄存器，换来的是实现简单。`extern "C"` 函数暂时不能按值收发类对象，那需要实现各平台的 C 调用约定。

成员函数就是多一个参数的普通函数：`this` 指针排在参数表最前面（如果有隐藏的返回值指针，排在它后面）。`o.f(a)` 传 `&o`，`p->f(a)` 传 `p`。引用类型的参数和返回值传的是对象的地址。

构造函数也是成员函数，`this` 指向一块还没有对象的内存。`T x{a};` 直接在 `x` 的栈槽上调用构造函数，`return T{a};` 直接在调用方提供的内存上调用，中间没有临时对象和拷贝。

符号名是 `_K`、类名（如果是成员）、函数名、参数类型依次拼起来，名字都写成"长度 + 名字"：

| 部分 | 写法 | 例子 |
|---|---|---|
| 函数名 | 长度 + 名字；构造函数是 `C`，析构函数是 `D`；运算符是 `o` 加两个字母（沿用 Itanium C++ ABI 的代码，`pl` 是 `+`，`aS` 是 `=`，`ix` 是 `[]`） | `3dot`、`C`、`opl` |
| `const` 成员函数 | 函数名后面加 `K` | `3dotK` |
| 每个参数 | `.` 加类型 | `.i32` |
| 类型 | `k` 是 `const`，`r` 是 `T&`，`x` 是 `T&&`，`p` 是指针，后面跟内建类型的代码或"长度 + 类名"（其他模块的类前面带模块名，见下）；函数类型是 `F`、返回类型、每个参数 `.` 加类型、`...` 写 `z`、`E` | `rk3Vec` 是 `const Vec&`，`pFi32.i32E` 是 `int32_t(*)(int32_t)` |

所以 `int32_t fib(int32_t)` 是 `_K3fib.i32`，`int32_t Vec::dot(const Vec&) const` 是 `_K3Vec3dotK.rk3Vec`，`Vec::operator+=(const Vec&)` 是 `_K3VecopL.rk3Vec`，`Res` 的移动构造函数是 `_K3ResC.x3Res`。返回类型不参与，因为重载不能只靠返回类型区分。`extern "C"` 函数和 `main` 用原名。

根模块以外的模块，在 `_K` 后面加上模块名：`N`、各段的"长度 + 名字"、`_`。模块 `geom.math` 里的 `int32_t square(int32_t)` 是 `_KN4geom4math_6square.i32`。参数类型里的类名也带模块，`geom::Point` 写成 `N4geom_5Point`，因为两个模块可以各有一个同名的类，函数可以在它们之间重载（`test/modules/overload.kn`）。LLVM IR 里的结构体类型名是 `%geom.Point`。

模板的实例化在名字后面加 `I`、各个实参的类型代码、`E`：`Box<int32_t>::get() const` 是 `_K3BoxIi32E3getK`，`pass<int64_t>(int64_t)` 是 `_K4passIi64E.i64`，`ds` 模块的 `twice<int32_t>(const int32_t&)` 是 `_KN2ds_5twiceIi32E.rki32`。模块名是模板所在的模块，不是实例化它的模块，这样几个模块里的同一个实例化才是同一个符号。它们的链接方式是 `linkonce_odr`。结构体类型名是 `%"Box<int32_t>"`。 由模板实例化出来的运算符函数同样带实参：`ds` 的 `operator+<int32_t>` 是 `_KN2ds_oplIi32E...`，和参数相同的普通运算符函数不是同一个符号。

编译器生成的拷贝、移动、赋值没有符号：它们在使用处展开成逐成员的操作。

### 里程碑

| 阶段 | 覆盖 | 验收 |
|---|---|---|
| M1（已完成） | §1、§3（不含类）、§4.1–4.3、§6（无重载）、§7.1–7.2、§12 的 `extern "C"` 声明 | 编译 fib，用 `printf` 打印 |
| M2a（已完成） | §5.1 的数据成员和访问控制、§5.5 | `struct` 按值传递、返回、赋值，成员访问 |
| M2b（已完成） | §5.1 的成员函数、`this`、§4.4 引用 | 给 `Point` 写成员函数，按 `const T&` 传参 |
| M2c（已完成） | §5.2–5.3 构造和析构 | 局部对象离开作用域时析构，次数对得上 |
| M2d（已完成） | §5.4 拷贝和移动、§5.6、§6 的重载（委托构造、`= delete`、`implicit`、默认参数、`operator<=>`、`operator()`、`operator->` 留到用得上它们的阶段） | 自己写一个 RAII 的 `Buffer`，拷贝和移动语义正确：`test/codegen/run-buffer.kn` |
| M3a（已完成） | §2.1–2.2 的语言部分，细节见 §2.6 | 多模块、多文件的程序：`test/modules/Inputs/shapes/` |
| M3b（已完成） | §2.4：接口哈希、构建缓存、增量编译 | 改一个模块的函数体，依赖它的模块不重编：`test/modules/incremental.kn` |
| M3c | `export import`、命名空间别名、`using`（等 `std` 需要它们时再做，不挡 M4） | `std` 转发 `core` |
| M4a（已完成） | §8.1 的类模板和函数模板（只有类型参数）、实参推导、§11 的四个内存函数，细节见 §8.6 | 用 Kern 写出 `vector<T>`，用 `construct_at`/`destroy_at` 管理元素：`test/codegen/run-vector.kn` |
| M4c（已完成） | `if constexpr`、`static_assert`、`sizeof`/`alignof`、§8.4 的三个 trait、整数的常量求值（§10） | `vector<T>` 对可平凡拷贝的 `T` 用 `memcpy` 扩容：`test/codegen/run-relocate.kn` |
| M4d（已完成） | §8.1 的非类型模板参数：值实参、推导、实例化深度上限 | 固定容量的 `Ring<T, N>`：`test/codegen/run-template-values.kn` |
| M4e（已完成） | §8.3：类模板的全特化、只声明不定义的主模板 | 每个类型在自己的模块里特化 `hash`：`test/modules/specialize.kn` |
| M4f（已完成） | 函数模板的重载（§8.6）、`operator()`、非成员运算符按操作数查找、运算符函数模板（§5.6） | `test/codegen/run-template-overloads.kn`；`hash<Point>` 用 `h(p)` 调用：`test/modules/specialize.kn`；`test/modules/operators.kn`、`test/modules/operator-templates.kn` |
| M4g（已完成） | concepts（§8.7）：`concept`、`requires` 表达式、`requires` 子句和三种简写、成员函数的 `requires`、按约束的包含关系选候选 | `test/codegen/run-concepts.kn`；跨模块：`test/modules/concepts.kn` |
| M4h（已完成） | 类型别名和别名模板（§4.7） | `test/codegen/run-aliases.kn`；跨模块和增量：`test/modules/aliases.kn` |
| M4i（已完成） | 没有导出的函数是内部链接（§2.7） | `test/modules/linkage.kn` |
| M4j（已完成） | 整数和 `char` 的 `switch`（§7.3） | `test/codegen/run-switch.kn`、`test/sema/switch.kn` |
| M4k（已完成） | `enum class`（§4.6），对枚举的 `switch` 和穷尽检查（§7.3） | `test/codegen/run-enums.kn`、`test/sema/enums.kn`；跨模块和增量：`test/modules/enums.kn` |
| M4l（已完成） | 枚举的其余部分（§4.6）：运算符函数、做模板的值参数、函数里和类里的枚举、`using enum` | `test/codegen/run-enum-operators.kn`、`run-enum-template-values.kn`、`run-local-enums.kn`、`run-member-enums.kn`，以及 `test/sema`、`test/modules` 下同名的测试 |
| M4b（已完成） | §8.5：类型包和值包、函数参数包、展开、`sizeof...`、fold、推导；转发引用、引用折叠、`std::forward`；成员包和包下标 | 变参 `print`：`test/codegen/run-variadic.kn`、`run-variadic-templates.kn`、`run-variadic-objects.kn`，`test/sema/variadic.kn`，跨模块：`test/modules/variadic.kn`。`make_unique`：`test/codegen/run-forwarding.kn`、`test/sema/forwarding.kn`。`tuple`：`test/codegen/run-tuple.kn`、`run-member-packs.kn`、`test/sema/member-packs.kn`，跨模块：`test/modules/tuple.kn` |
| M5 补缺（已完成） | §3.3 的 `constexpr` 常量、§6 的 `[[nodiscard]]`/`[[noreturn]]` 和警告、§8.7 特殊成员函数上的 `requires`、§8.8、§5.2 显式转成类类型、`std::nullopt`、`std::panic` | `test/codegen/run-constants.kn`、`run-conditional-members.kn`、`run-class-deduction.kn`、`run-conversion-to-class.kn`、`run-panic.kn`；`test/sema/constants.kn`、`nodiscard.kn`、`attributes.kn`、`conditional-members.kn`、`class-deduction.kn`；跨模块：`test/modules/constants.kn` |
| M5（已完成） | §4.6 的 union、§9；为此补上的 §5.2 `implicit` 构造函数和转换运算符、§5.6 `operator->`、可以 import 的 `std` 模块 | `optional`、`expected` 用 Kern 写在 `lib/std/`：`test/codegen/run-optional-expected.kn`。`try`：`test/codegen/run-try.kn`、`run-try-cleanup.kn`、`test/sema/try.kn`，跨模块和增量：`test/modules/try.kn`。union：`test/codegen/run-unions.kn`。转换：`test/codegen/run-implicit.kn`、`run-conversion-operators.kn` |
| M6（已完成） | `std`：`string`、`vector`、`unordered_map`（通过特化 `hash` 支持用户类型）、`unique_ptr` 都用 Kern 写（§4.5、§11）；为此补上的模板参数默认值、`[[no_unique_address]]`、range-for（§7.2）、字符串字面量（§1）、`operator<=>`（§5.6） | `lib/std/` 下的 `memory.kn`、`vector.kn`、`string_view.kn`、`string.kn`、`hash.kn`、`unordered_map.kn`、`compare.kn`；`test/codegen/run-unique-ptr.kn`、`run-std-vector.kn`、`run-std-string.kn`、`run-unordered-map.kn`、`run-range-for.kn`、`run-compare.kn`；边界检查的代价：`bench/bounds-checks/` |
| M6b | 标准库还缺的三个语言特性：成员函数模板和构造函数模板（§8.6 末尾，**已完成**：`emplace_back`、`emplace`、`try_emplace`、`optional::emplace`，`optional` 和 `expected` 的转换构造函数；`optional::transform` 要推导返回类型，不在这里）；`std::initializer_list` 和 `T x = {a, b, c};`（§3.2 的 ③，**已完成**：`vector`、`string`、`unordered_map` 的列表构造函数）；`std::array<T, N>` 和 `std::span`（§4.5，**已完成**） | `std::vector<std::string> v = {"a", "b"}; v.emplace_back(3, 'x');`。成员函数模板：`test/codegen/run-member-templates.kn`、`run-std-emplace.kn`、`test/sema/member-templates.kn`，跨模块和增量：`test/modules/member-templates.kn`。构造函数模板：`test/codegen/run-constructor-templates.kn`、`run-std-converting.kn`、`test/sema/constructor-templates.kn`、`test/modules/constructor-templates.kn`。列表：`test/codegen/run-initializer-list.kn`、`run-initializer-list-rules.kn`、`test/sema/initializer-list.kn`。`array` 和 `span`：`test/codegen/run-std-array.kn`、`run-std-array-rules.kn`、`run-std-array-checks.kn`、`run-std-span.kn`、`test/sema/std-array.kn`、`std-span.kn`、`test/modules/std-array.kn` |
| M7（已完成） | 返回类型推导（§6，**已完成**）、lambda（§6.1，**已完成**）、函数指针（§4.3，**已完成**）、类模板偏特化（§8.3，**已完成**）、`std::function`（§6.1，**已完成**）、算法（§4.5，**已完成**）、`decltype`（§4.7，**已完成**）、成员函数的引用限定（§5.1，**已完成**）、`optional`/`expected` 的 `transform`、`and_then`、`or_else`、`transform_error`（§9，**已完成**） | `std::sort(v, [](const auto& a, const auto& b) { return a < b; })`。返回类型推导：`test/codegen/run-deduced-return.kn`、`test/sema/deduced-return.kn`、`test/modules/deduced-return.kn`。lambda：`test/codegen/run-lambda.kn`、`run-lambda-generic.kn`、`test/sema/lambda.kn`、`test/parse/lambda.kn`、`test/modules/lambda.kn`。函数指针：`test/codegen/run-function-pointer.kn`、`test/sema/function-pointer.kn`、`test/kir/function-pointer.kn`、`test/modules/function-pointer.kn`。偏特化：`test/codegen/run-partial-specialization.kn`、`test/sema/partial-specialization.kn`、`test/parse/partial-specialization.kn`、`test/modules/partial-specialize.kn`。`std::function`：`test/codegen/run-function.kn`、`run-function-empty.kn`、`test/sema/function.kn`。算法：`test/codegen/run-algorithm.kn`、`test/sema/algorithm.kn`、`test/parse/local-hides-template.kn`。`decltype`：`test/codegen/run-decltype.kn`、`run-decltype-order.kn`、`run-decltype-auto.kn`、`test/sema/decltype.kn`、`test/modules/decltype.kn`。引用限定：`test/codegen/run-ref-qualifiers.kn`、`test/sema/ref-qualifiers.kn`。组合操作：`test/codegen/run-optional-monadic.kn`、`test/sema/optional-monadic.kn` |
| 类的基础（已完成，M7 之后） | 成员类型别名、嵌套类、静态成员、`mutable`、`friend`（§5）；`constinit`、函数里的 `static` 局部变量（§3.3）；默认参数、`= delete`（§6）、委托构造（§5.2） | `test/codegen/run-static-members.kn`、`run-mutable.kn`、`run-friends.kn`、`run-constinit.kn`、`run-static-locals.kn`、`run-static-local-threads.kn`、`run-default-args.kn`、`run-deleted-functions.kn`、`run-delegating-constructors.kn`；`test/sema` 和 `test/modules` 下同名的测试；`test/kir/static-locals.kn` |
| M8（已完成） | 继承（§5.7）：多重继承（每个基类都可以有数据，同一个类可以出现多次，C++ 的歧义规则）、虚继承（共用的虚基类、两个版本的构造和析构函数、VTT 和构造表）；布局、名字查找、隐藏和歧义、protected、构造和析构顺序、向上和向下转换（指针和引用）、显式切片、`dynamic_cast<void*>`；虚函数：`override`/`final`、纯虚函数和抽象类、自动的虚析构函数、协变返回、构造和析构期间的调用、带类名的非虚调用；`unique_ptr<Derived>` 转 `unique_ptr<Base>` | `std::vector<std::unique_ptr<Shape>>`。继承：`test/codegen/run-inheritance.kn`、`test/sema/inheritance.kn`、`test/parse/class-errors.kn`、`test/modules/inheritance.kn`。虚函数：`test/codegen/run-virtual.kn`、`run-pure-virtual.kn`、`test/sema/virtual.kn`、`test/parse/virtual-errors.kn`、`test/kir/virtual.kn`，跨模块和增量：`test/modules/virtual.kn`。接口：`test/codegen/run-interfaces.kn`、`test/sema/interfaces.kn`、`test/kir/interfaces.kn`、`test/modules/interfaces.kn`。多重继承和虚继承：`test/codegen/run-multiple-bases.kn`、`run-virtual-bases.kn`、`run-virtual-bases-copy.kn`、`run-virtual-bases-nested.kn`、`run-covariant.kn`、`test/sema/virtual-bases.kn`、`test/kir/virtual-bases.kn`、`test/modules/virtual-bases.kn`。和 clang 相同的布局：`test/codegen/run-layout.kn`、`run-layout-virtual.kn` |
| M9（计划中） | 标准库补全：`consteval` 函数、`bit_cast` 和 `<bit>`、`to_chars`、`format`/`print`、`variant`、`unordered_set`、`flat_map`/`flat_set`（`docs/std-plan.md`） | `std::println("{} {:>8.3f}", name, x)`，格式串在编译期检查 |

---

## 16. 待定问题

1. **整数溢出**：回绕（当前），还是 debug 构建 trap、release 构建回绕？
2. **`try` 的错误类型转换**：能不能把 `expected<T, E1>` 的错误自动转成 `E2`？如果允许，就需要一个 `implicit` 转换，否则就要求类型完全一致（当前）。
3. ~~转发引用要不要一个单独的写法~~：已定，照搬 C++（§8.5）。单独的写法能消除"`T&&` 一会儿是右值引用、一会儿是转发引用"的混乱，但 `Args&&...` 加 `std::forward<Args>(args)...` 是每个 C++ 程序员都认识的写法，Kern 的目标是 C++ 的子集而不是另一门语言，换写法的代价比混乱本身大。
4. **偏特化**：已决定，M7 加上了类模板偏特化（§8.3）。直接原因是 `std::function<R(Args...)>` 要拆开函数类型，`if constexpr` + concepts 做不到；`expected<void, E>`、`unique_ptr<T[]>` 也要它。`tuple` 仍然用成员包和包下标（§8.5），不改回递归继承。函数模板仍然不能特化（用重载）。
5. ~~从期望类型推导模板参数~~：已定，做 C++17 的类模板实参推导的子集，从初始值推（§8.8）。从期望类型推（`std::vector<int32_t> v = std::vector();`）不做，C++ 也没有。
6. ~~全特化的冲突检测时机~~：已定。前端在一个进程里按依赖顺序检查所有模块（不用重编的模块也会读它的声明），所以重复的特化在语义分析时就能发现，不用等到链接。
7. **panic 时要不要运行析构函数**：现在是直接 abort，代价是文件缓冲区不会被刷新。
8. **`char` 传给 C 函数时的扩展方式**：Kern 的 `char` 没有符号，按零扩展传递；而 C 的 `char` 在 x86-64 和 Apple arm64 上有符号。传 ≥ 0x80 的值给按值接收 `char` 的 C 函数时，对方看到的高位可能不对。
