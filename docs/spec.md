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
| 数组 | C 数组，会退化成指针 | 只有 `array<T, N>`；标准容器的 `[]` 一律做边界检查，不检查要显式写 `unchecked(i)`，没有全局开关 | §4.5 |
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
| 模板 | SFINAE、偏特化、模板模板参数 | 只用 concepts；只有全特化 | §8 |
| 继承 | 多重继承、虚继承 | 只有单继承；`override` 必须写；有虚函数的类，析构函数自动是虚的 | §5.7 |
| RTTI | `typeid`、`dynamic_cast` | v0 没有 | §5.7 |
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

**相对 C++ 删掉的关键字：** `goto`、`register`、`volatile`、`typedef`、`throw`、`catch`、`noexcept`、`typeid`、`dynamic_cast`、`inline`、`explicit`、`new`、`int`、`long`、`short`、`signed`、`unsigned`、`wchar_t`、`char16_t`、`char32_t`、`char8_t`、`NULL`（本来就不是关键字，这里一并列出）。编译器遇到这些词会报错，并提示对应的 Kern 写法。完整的关键字表见 `src/basic/TokenKinds.def`。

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

- 一个模块就是一个编译单元，编译器一次读入整个目录。
- 编译完生成**模块接口文件**（`.kni`，格式由编译器自己定），里面有导出的声明，以及模板和小函数的函数体（以 KIR 形式存放，见 §15）。
- 编译器根据 import 图自己决定编译顺序和增量重编，不需要 CMake。
- 代价：改一个文件，整个模块都要重编。缓解办法是把模块拆小。

### 2.5 预处理器的替代品

| C++ 里用预处理器做的事 | Kern |
|---|---|
| `#include`、include guard | `import` |
| `#define N 16` | `constexpr size_t N = 16;` |
| 函数式宏 | 函数模板，由编译器决定是否内联 |
| `#ifdef _WIN32` | 函数体里写 `if constexpr (std::target::os == std::os::macos)`。v0 不支持按平台切换整个声明 |
| `__FILE__`、`__LINE__` | `std::source_location`（C++20），可以作为默认参数 |
| `assert` 宏 | 内建的 `assert(cond)`，自动带上源码位置 |
| X-macro | 等以后有了反射再说 |

### 2.6 目前实现到哪里（M3a）

M3a 做完的是语言这一侧，规则以这里为准：

- **名字查找**。不带限定的名字只在当前模块里找，包括根模块的名字：子模块里写 `helper()` 找不到根模块的 `helper`。其他模块的名字必须写全，`geom::area(p)`、`geom::Point p;`，而且当前文件要 `import geom;`。用全名指当前模块自己的名字不需要 import。
- **import 是按文件算的**。同一个模块的 `a.kn` import 了 `geom`，`b.kn` 里用 `geom::` 还是要自己再写一遍。
- **export**。类和函数前面可以加 `export`。别的模块用到没有导出的名字时，报的是 "'lib::hidden' is not exported"，而不是 "找不到"。类外定义的成员函数不能写 `export`，它跟着类走。导出一个类就导出了它的全部成员，成员的可见性由 `public`/`private` 决定。
- **重载**。`geom::area(x)` 只在 `geom` 导出的 `area` 里做重载决议，没有 ADL（§6）。
- **输入方式**。`kernc dir` 把 `dir` 当包根，根模块是 `dir/*.kn`；`kernc file.kn` 把 `file.kn` 所在目录当包根，但根模块只有这一个文件（这样一个目录里可以放很多互不相干的单文件程序）。两种方式下 `import a.b;` 都去 `<包根>/a/b/` 找。
- **诊断**。import 的目录不存在、目录里没有 `.kn` 文件、模块循环依赖（报出完整的环：`a -> b -> c -> a`）、import 自己、import 不在文件开头，都有专门的报错。

还没有做的：

- `import std;` 能写，但什么也不做。`std::move` 仍然是解析器认识的内建名字，要等模板（M4）和 `core`/`std` 包（M6）。
- `export import`、`namespace h = net::http;`、`using`：解析器认得，报 "not implemented yet"。
- `kern.toml`：还不需要，包根由命令行参数决定。
- `.kni` 和增量编译（M3b）：现在每次构建都把用到的所有模块从源码重新解析、检查一遍，只是每个模块各自生成一个目标文件。
- 没有导出的函数目前仍然是外部链接，符号名里带模块名所以不会冲突；改成内部链接放到 M3b 和 `.kni` 一起做。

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
- **函数指针类型只能用 `using` 起别名**：`using Callback = void(*)(int32_t);`。不能直接写在变量或参数声明里。
- C 风格的数组声明符 `int32_t a[10];` 不存在，用 `array<int32_t, 10>`（§4.5）。

### 3.2 初始化：三种写法，各管一件事

```cpp
auto s = std::string("hi");         // ① 用一个表达式初始化（拷贝或移动）
std::string t{"hi"};                // ② 直接调用构造函数
std::vector<int32_t> v = {1, 2, 3};     // ③ 列表初始化
Point p{.x = 1.0, .y = 2.0};        // ② 聚合类型用指定初始化
```

- ① `T x = expr;`：拷贝或移动初始化。如果 `expr` 的类型不是 `T`，只允许无损拓宽（§4.2）和 `implicit` 构造函数（§5.2）这两种转换。
- ② `T x{args...};`：直接调用构造函数。**不会**优先匹配 `initializer_list`，所以 `std::vector<int32_t> v{10};` 就是"10 个元素"。没有用户构造函数的聚合类型可以按位置初始化，也可以用 C++20 的指定初始化。
- ③ `T x = {elems...};`：只会匹配接受 `std::initializer_list<E>` 的构造函数，以及 `array<T, N>`。
- **`T x(args);` 这种写法不存在**，所以没有 most vexing parse。
- `auto x = {1, 2};` 和 `auto x{1};` 不允许，避免 C++ 里推导出 `initializer_list` 的意外。

**必须初始化：** 标量（整数、浮点、bool、char、指针、枚举）声明时必须有初始值。类类型可以不写初始值，此时调用默认构造函数；如果没有默认构造函数就报错。

C++ 对应：C++26 把读取未初始化变量改成了"错误行为"（erroneous behavior），Kern 更进一步，在编译期直接禁止。

### 3.3 全局变量

- 命名空间作用域的变量必须是 `constexpr`，或者是用常量初始化的 `constinit` 变量（C++20）。
- 需要在运行时初始化的全局状态，用函数内的 `static` 局部变量（初始化是线程安全的，和 C++ 一样），或者在 `main` 里创建后显式传递。

C++ 对应：这样一来，不同翻译单元之间全局变量初始化顺序不确定的问题（static initialization order fiasco）就不存在了。

### 3.4 解析方式

C++ 的文法有歧义，不是任何固定 k 的 LL(k)。Kern 接受这一点，和 clang 一样，**解析器边解析边查符号表**：

1. **预扫描**：先扫一遍本模块所有文件的顶层声明，记下哪些名字是类型、哪些是模板；import 进来的名字从 `.kni` 里读。
2. **正式解析**：遇到 `a * b;` 或 `a < b > c` 这类写法，查 `a` 是不是类型或模板，再决定怎么解析。
3. 依赖名字和 C++ 一样，必须写 `typename` / `template` 消歧义。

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

### 4.3 指针

- `T*`、`const T*`，空指针只有 `nullptr`，`0` 不能当空指针用。
- 指针算术和 `p[i]` 和 C++ 一样，**不做检查**。
- 没有 C 风格转换 `(T)x`。要转换就用 `static_cast`、`reinterpret_cast`、`const_cast`，或者 `std::bit_cast`。
- `T(x)` 这种函数式写法，对数值类型表示显式数值转换，对类类型表示调用构造函数。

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
- 转发引用（模板里的 `T&&`）和引用折叠暂时照搬 C++ 规则，见 §16 第 3 条。

### 4.5 数组

- **没有 C 数组。** `array<T, N>` 是语言内建的值类型，可以拷贝、可以按值返回，**不会退化成指针**，写法和 `std::array` 一样。
- `std::span<T>` 和 C++20 的 `std::span` 一样。
#### 边界检查

```cpp
std::vector<int32_t> v = {1, 2, 3};
int32_t a = v[1];              // 检查，越界就 panic
int32_t b = v.unchecked(1);    // 不检查，越界是 UB

for (const auto& x : v) { }    // range-for 不需要逐个元素检查
```

- `array`、`span`、`vector`、`string`、`string_view` 的 `operator[]` **总是检查边界**，越界就 panic（§9）。`front()`、`back()` 在容器为空时同样 panic。
- **不检查的版本是 `unchecked(i)` 成员函数**，生成的代码和裸指针下标完全一样，越界是 UB。用一个有名字的函数，是为了让"这里有意不检查"在代码里看得见，也方便用 grep 找出所有这样的地方。
- **没有全局关闭检查的开关**：没有编译选项，也没有宏。否则同一份代码，越界在 debug 下是 panic、在 release 下是 UB，这正是 C++ 现在的问题。要去掉某处检查的开销，就在那里写 `unchecked`。
- 指针下标 `p[i]` 和迭代器解引用不检查，和 C++ 一样。
- 没有 `at()`：在 C++ 里，它和 `operator[]` 的区别是越界时抛 `std::out_of_range`，而 Kern 没有异常。

**和零开销原则的关系：** 零开销原则要求"用了的东西，手写也不会更快"，它不规定默认行为。只要 `unchecked` 本身零开销，这一条就满足。Kern 只是把默认行为从不检查改成了检查。

**C++ 对应：** C++26 采纳了标准库 hardening，让这些前提条件可以检查，但开不开由实现决定，通常是一个构建选项。Kern 规定一律检查。Google 2024 年报告说，在生产环境中给 C++ 代码打开 libc++ hardening，平均性能开销约 0.3%，因为 LLVM 能消掉大部分检查，比如 `i < v.size()` 循环里的那些。

**代价：** 如果 LLVM 消不掉某个循环里的检查，这个循环可能就没法向量化。等 M6 写出 `vector` 之后要实测一下，结果记到 `cpp-pain-log.md`。

### 4.6 枚举与 union

```cpp
enum class Color : uint8_t { Red, Green, Blue };
```

- **只有 `enum class`**，单独写 `enum` 是语法错误。
- 保留 `union`，按 C++11 的 unrestricted union 处理，主要给库作者用（`std::optional`、`std::expected`、`std::variant` 都靠它实现）。读取非活跃成员是 UB；类型双关请用 `std::bit_cast`。
- 没有位域。

### 4.7 其他

- 类型别名只能用 `using`，没有 `typedef`。
- 可以用 `auto` 推导类型；v0 没有 `decltype`（§14）。
- 字符串：`std::string_view` 和 `std::string`，和 C++ 一样。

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
- `public`、`private`、`protected`、`friend`、`static` 成员、`mutable`、嵌套类型、`this` 指针，全部和 C++ 一样。
- 成员函数的 `const` 限定和 `&`/`&&` 引用限定，和 C++ 一样。
- 成员函数可以写在类里，也可以在类外定义。因为没有头文件，类外定义只是代码组织上的选择，可以写在同一模块的任何文件里。
- 成员函数必须先在类里声明。类外的 `T C::f(...)` 只能是定义，签名（参数类型、返回类型、`const`）要和类里的声明完全一致，并且只能定义一次。
- 在成员函数里直接写成员的名字，就是 `this->成员`；名字查找的顺序是局部变量、本类成员、外层。`const` 成员函数里 `this` 的类型是 `const C*`，所以不能改成员，也不能调用非 `const` 的成员函数。
- 访问控制按类算，不按对象算：`C` 的成员函数可以访问任何一个 `C` 对象的私有成员。

### 5.2 构造函数

- 写法和 C++ 一样，包括成员初始化列表、委托构造、`= default`、`= delete`。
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

### 5.3 析构函数

- `~T()`，和 C++ 一样。因为没有异常，所有函数天然都不会抛出，也就没有 `noexcept` 这个关键字。
- 析构顺序和 C++ 一样：局部变量按声明的逆序析构；一个对象先执行析构函数体，再按声明的逆序析构各个成员，最后是基类。
- 临时对象的生命周期按 C++23 的规则，包括 range-for 的修正（P2718）：临时对象活到所在完整表达式结束，按创建的逆序析构；直接绑定到局部 `const T&` 的临时对象活到引用的作用域结束。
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
- 类不能拷贝（或移动、赋值）时，报错信息会说明原因：是它自己声明了特殊成员，还是哪个成员不支持。

### 5.5 聚合类型

- 没有用户声明的构造函数、所有非静态成员都是 public、没有基类和虚函数的类是**聚合类型**，可以用 `T{a, b}` 或 `T{.x = a, .y = b}` 初始化。
- 成员可以有默认初始值：`double y = 0.0;` 或 `Point origin{1, 2};`。
- `T{a, b}` 按声明顺序初始化成员。列表比成员少时，剩下的成员用自己的默认初始值，没有默认初始值的清零，和 C++ 一样。所以 `T{}` 总是合法的。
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

- 操作数里有类对象时，`a + b` 就是对运算符函数的调用。`a` 所属类里名叫 `operator+` 的成员函数，和所有名叫 `operator+` 的非成员函数，放在一起按 §6 的规则选一个，和 C++ 一样。
- 没有类对象参与的运算不受影响：非成员运算符函数至少要有一个类类型的参数。
- 操作数的个数由运算符决定，写错报错。`=` 和 `[]` 必须是成员函数。
- **`!=` 不能重载**：`a != b` 永远是 `!(a == b)`，所以 `operator==` 必须返回 `bool`。C++20 也会从 `==` 生成 `!=`，但仍然允许另写一个不一致的 `operator!=`。
- `a += b` 调用 `operator+=`，不会从 `operator+` 生成，和 C++ 一样。
- 一元 `&` 对类对象照常取地址。
- 赋值只能对左值做：`T{1} = a;` 报错。C++ 允许对临时的类对象赋值。
- 运算符函数的求值顺序也是从左到右（§7.1）。C++17 规定赋值类运算符先算右边。
- 暂时没有的：`operator<=>`（以及由它生成的 `<`、`<=`、`>`、`>=`，要等标准库里的 `std::strong_ordering`）、`operator()`、`operator->`、转换运算符。

### 5.7 继承（M8 实现）

- **只有单继承**，而且只能是 public 继承。没有多重继承、虚继承、private/protected 继承。
- `virtual`、纯虚函数 `= 0`、`final`，和 C++ 一样。
- 覆盖基类虚函数时**必须写 `override`**，不写就报错。
- **有虚函数的类，析构函数自动是虚的。**
- **不能把派生类对象按值转换成基类对象**（对象切片），报错。派生类指针或引用转成基类指针或引用是允许的。
- v0 没有 RTTI，所以没有 `typeid` 和 `dynamic_cast`。需要的时候用 LLVM 那种手写 `kind` 字段的做法。

---

## 6. 函数

- 写法和 C++ 一样：返回类型写在前面，或者用尾置返回类型。
- 支持默认参数和函数重载。
- **重载决议简化为三个等级**：
  1. 精确匹配（包括加 `const`、引用绑定）；
  2. 无损拓宽，或者派生类指针/引用转成基类；
  3. 一次 `implicit` 用户定义转换。

  最佳候选的判定和 C++ 一样：每个参数都不比其他候选差，并且至少有一个参数更好。找不到就报歧义错误。
- 同为精确匹配时，有三条决胜规则，都和 C++ 一样：对象不是 `const` 时，`T&` 参数优先于 `const T&`；实参是右值时，`T&&` 优先于 `const T&`（移动就是这样胜过拷贝的）；在非 `const` 对象上调用成员函数时，非 `const` 的版本优先。`const` 对象只能调用 `const` 成员函数。
- 整数字面量本身没有类型（§1），在重载里它只可能传给数值类型的参数。这样筛完只剩一个候选，或者所有候选在这个位置的参数类型相同时，字面量取这个类型；否则按 `int32_t` 参加比较。
- 同名函数的参数表必须不同（成员函数还可以只差一个 `const`）。只有返回类型不同是错误。`extern "C"` 函数不能重载。
- 默认参数还没实现。
- 没有 C 风格变参，`extern "C"` 声明除外。传给 `...` 的实参按 C 的调用约定提升：比 32 位窄的整数、`bool`、`char` 提升为 `int32_t`，`float` 提升为 `double`。
- **有返回值的函数，每条执行路径都必须以 `return` 结束**，否则是编译错误。在 C++ 里走到函数末尾是 UB。检查只看语句结构，不看条件的值，唯一的例外是 `while (true)` 和 `for (;;)`：里面没有 `break` 就认为不会结束。`main` 保留 C++ 的特例，走到末尾等于 `return 0`。
- 没有 `inline` 关键字。模块内没有 ODR 问题，跨模块的内联由编译器根据 `.kni` 里的函数体决定。
- 命名空间作用域的 `static`（内部链接）去掉了，因为不 `export` 就已经是模块私有的。
- 保留属性 `[[nodiscard]]`、`[[maybe_unused]]`、`[[fallthrough]]`、`[[deprecated]]`。
- lambda 在 M7 实现，语法和 C++ 一样。

---

## 7. 语句与表达式

### 7.1 表达式

- 运算符和优先级都和 C++ 一样，保留 `++`、`--` 和三元运算符。
- **没有逗号运算符**，逗号只做分隔符。
- **求值顺序全部从左到右**，包括函数参数和二元运算的两个操作数。
- **条件必须是 `bool`**：`if (p)`、`while (n)` 都不允许，要写 `if (p != nullptr)`、`while (n != 0)`。`!` 也只能作用于 `bool`，`!p`（`p` 是指针）不允许。
- **赋值不能直接作为条件**：`if (a = b)` 报错。其他地方赋值仍然是表达式，`a = b = c` 可以用。
- `sizeof(T)`、`alignof(T)` 和 C++ 一样。
- `c ? a : b` 的两个分支必须是同一类型（指针和 `nullptr` 除外），结果总是右值。C++ 在两个分支都是同类型左值时结果是左值，Kern 不支持 `(c ? a : b) = 1`。

### 7.2 控制流

- `if`、`if (init; cond)`、`if constexpr`、`while`、`do-while`、C 风格 `for`、range-for `for (auto& x : v)`，都和 C++ 一样。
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
- 实现方式是单态化。相同的实例化在不同模块里会合并（LLVM 的 `linkonce_odr`）。

### 8.2 去掉的部分

| 去掉 | 替代 |
|---|---|
| SFINAE：签名替换失败时不报错，而是把这个候选移除 | 替换失败直接报错。要按条件启用候选，用 `requires` |
| `std::enable_if` | `requires` |
| 偏特化 | `if constexpr` + concepts，见 §16 第 4 条 |
| 函数模板特化 | 重载 |
| 模板模板参数 | 暂不支持 |
| 递归模板元编程 | `constexpr` 函数（§10） |

### 8.3 全特化（customization point）

```cpp
// core 里：主模板只声明、不定义
export template<typename T> struct hash;

// 用户模块里
template<> struct std::hash<Point> {
    uint64_t operator()(const Point& p) const { ... }
};
```

- 只允许**类模板的全特化**，写法和 C++ 一样。
- **特化只能写在两个地方**：主模板所在的模块，或者某个模板实参类型所在的模块。编译器在组装最终程序时，如果发现同一个特化出现了两次，就报错。
- 按这条规则，凡是能写出 `hash<Point>` 的地方，一定已经 import 了 `Point` 所在的模块，所以一定能看到这个特化。

C++ 对应：在 C++ 里，两个翻译单元写出不同的特化，或者有的看到了特化、有的没看到，都是 ODR 违规，属于不要求诊断的 UB。

### 8.4 类型 trait

- `std::is_trivially_copyable_v<T>`、`std::is_same_v<A, B>` 等名字和 C++ 一样，但由编译器内建实现，不是靠特化写出来的。

### 8.5 变参模板（M4b）

- `template<typename... Ts>`、`Ts... args`、`args...` 展开、`sizeof...(Ts)`，和 C++ 一样。
- fold 表达式以后再做。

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

---

## 10. 编译期计算

- `constexpr` 变量和函数、`constinit`、`static_assert`，和 C++ 一样。
- 编译期函数调用要等 KIR 解释器做出来（M6 之后）。目标是：只要不做 I/O、不 `reinterpret_cast`，任何函数都能在编译期执行。不需要像 C++ 那样，每个标准版本放宽一点限制。
- 不提供 `consteval`。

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

- `std::unique_ptr` 在 M6 实现。`std::shared_ptr` 要等有了原子操作。
- 对象生命周期的规则和 C++ 一样：`construct_at` 开始生命周期，`destroy_at` 结束生命周期。在未构造的内存上读取对象是 UB。

---

## 12. 与 C 互操作

```cpp
extern "C" int32_t printf(const char* fmt, ...);
extern "C" void* malloc(size_t n);

export extern "C" int32_t kern_add(int32_t a, int32_t b) { return a + b; }
```

- `extern "C"` 声明的函数按 C ABI 调用，只有这种声明可以带 `...`。
- `export extern "C"` 定义的函数按 C ABI 导出，名字不做修饰。
- 类的布局按成员声明顺序；只要成员类型兼容，就能和 C 结构体对应上。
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
| `int32_t a[10];` | C 数组会退化 | `array<int32_t, 10> a{};` |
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
- **M8**：单继承和虚函数
- **以后**：fold 表达式、`decltype`、反射、偏特化（§16 第 4 条）、线程与原子操作、`shared_ptr`、协程（暂不打算做）、调试信息（DWARF）、LSP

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
               → 预扫描顶层声明（收集本模块的类型名）
               → 解析文件开头的 import，递归加载它们指向的模块
               → 解析（知道本模块和 import 进来的模块里哪些名字是类型）
               → 语义分析（整个模块一起，分层：类名 → 类的成员 → 函数签名 → 函数体）→ 带类型的 AST
               → LLVM IR（一个 Kern 模块对应一个 LLVM 模块）→ 目标文件
全部目标文件 → 链接
```

**KIR 推迟了。** 原计划在 AST 和 LLVM IR 之间加一层 Kern 自己的中间 IR，用来插入析构、管理临时对象的生命周期、做编译期求值、存进 `.kni`。实现 M2c 时发现前两件事不需要它：Kern 没有异常，对象只会在源码里看得见的位置销毁（作用域结束、`break`/`continue`/`return`、完整表达式结束），代码生成器维护一个待析构对象的栈，在这些位置直接生成析构调用就够了，clang 也是在 AST 到 LLVM IR 这一步做的。KIR 留到真正有第二个使用者的时候再引入。原来以为 M3 就需要它（把函数体存进 `.kni`），做 M3a 时发现也不需要：没有模板的时候，跨模块只需要声明，函数体留在各自的目标文件里。真正需要把函数体带出模块的是模板实例化（M4）和跨模块内联，之后是编译期解释执行（M6 之后）。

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
| 类型 | `k` 是 `const`，`r` 是 `T&`，`x` 是 `T&&`，`p` 是指针，后面跟内建类型的代码或"长度 + 类名"（其他模块的类前面带模块名，见下） | `rk3Vec` 是 `const Vec&` |

所以 `int32_t fib(int32_t)` 是 `_K3fib.i32`，`int32_t Vec::dot(const Vec&) const` 是 `_K3Vec3dotK.rk3Vec`，`Vec::operator+=(const Vec&)` 是 `_K3VecopL.rk3Vec`，`Res` 的移动构造函数是 `_K3ResC.x3Res`。返回类型不参与，因为重载不能只靠返回类型区分。`extern "C"` 函数和 `main` 用原名。

根模块以外的模块，在 `_K` 后面加上模块名：`N`、各段的"长度 + 名字"、`_`。模块 `geom.math` 里的 `int32_t square(int32_t)` 是 `_KN4geom4math_6square.i32`。参数类型里的类名也带模块，`geom::Point` 写成 `N4geom_5Point`，因为两个模块可以各有一个同名的类，函数可以在它们之间重载（`test/modules/overload.kn`）。LLVM IR 里的结构体类型名是 `%geom.Point`。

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
| M3b | §2.4：`.kni`、增量编译、非导出函数改内部链接、`export import`、命名空间别名、`using` | 改一个模块的函数体，依赖它的模块不重编 |
| M4 | §8.1–8.4、§11、§7.3；引入 KIR（模板的函数体要跨模块） | 用 Kern 写出 `vector<T>`，用 `construct_at`/`destroy_at` 管理元素 |
| M4b | §8.5 | `tuple`、变参 `print`、`make_unique` |
| M5 | §4.6 的 union、§9 | 用 Kern 写出 `optional`、`expected`，`try` 可用 |
| M6 | `std` | `string`、`vector`、`unordered_map`（通过特化 `hash` 支持用户类型）、`unique_ptr` 都用 Kern 写 |
| M7 | lambda | `std::sort(v, [](const auto& a, const auto& b) { return a < b; })` |
| M8 | §5.7 | 虚函数和 vtable |

---

## 16. 待定问题

1. **整数溢出**：回绕（当前），还是 debug 构建 trap、release 构建回绕？
2. **`try` 的错误类型转换**：能不能把 `expected<T, E1>` 的错误自动转成 `E2`？如果允许，就需要一个 `implicit` 转换，否则就要求类型完全一致（当前）。
3. **转发引用**：C++ 里模板参数的 `T&&` 一会儿是右值引用、一会儿是转发引用，要看上下文。要不要给转发引用一个单独的写法？
4. **偏特化**：`if constexpr` + concepts 能不能覆盖实际需要？等写到 `std` 再决定。
5. **从期望类型推导模板参数**：比如 `std::vector<int32_t> v = std::vector();`。目前只支持 C++17 的类模板参数推导（CTAD）的子集，还是什么都不支持？
6. **全特化的冲突检测时机**：现在是在组装最终程序时报错，能不能在编译模块时就提前发现？
7. **panic 时要不要运行析构函数**：现在是直接 abort，代价是文件缓冲区不会被刷新。
8. **`char` 传给 C 函数时的扩展方式**：Kern 的 `char` 没有符号，按零扩展传递；而 C 的 `char` 在 x86-64 和 Apple arm64 上有符号。传 ≥ 0x80 的值给按值接收 `char` 的 C 函数时，对方看到的高位可能不对。
