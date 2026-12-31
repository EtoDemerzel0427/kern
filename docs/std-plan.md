# 标准库补全（M9）：方案

## 为什么现在做

`lib/std` 现在有容器（`vector`、`string`、`array`、`span`、`unordered_map`）、`optional`、`expected`、`unique_ptr`、`function`、算法，但没有格式化输出：打印一个数只能写 `printf`。这样的库写不了真正的程序。审计（`docs/audit-plan.md`）的标准库部分只审 `lib/std` 里有的组件，所以先补齐再审。

顺序（2026-12-11 和用户商定）：constexpr 计划做完（已完成）→ 本计划 → `docs/refactor-plan.md` 的 B 部分 → 审计。

## 范围

用户指定的：

- `std::format`、`std::print`、`std::println`，格式串在编译期检查，和 C++20/23 一样。
- 有序的映射和集合只做 flat 的版本，用 C++23 的名字：`std::flat_map`、`std::flat_set`（以及 `flat_multimap`、`flat_multiset`）。
- 无序集合 `std::unordered_set`，和现有的 `unordered_map` 一样是开放寻址的表。

一起做的（用户选定）：

- `std::bit_cast` 和 `<bit>`。
- `std::variant` 和 `std::visit`。

为了上面这些必须补的：

- 语言：`consteval` 函数。
- 库：`std::to_chars`，整数和浮点数转成字符串，`format` 要用。

不在这个里程碑里的：`from_chars`、`deque`、`list`、ranges 的 views（2026-12-30 做了，模块 `std.views`，spec §4.5）、`chrono`、线程和原子操作（2026-12-31 做了，spec §11.1）、随机数（2026-12-30 做了）、数学函数（2026-12-30 做了，spec §4.2）。

## 已经定下的设计

### 名字：`flat_map`，不是 `map`

flat 的有序映射是排好序的连续数组。查找是二分，比红黑树快，内存也省；代价是插入和删除要挪动后面的元素，是 O(n)，不是 O(log n)。C++ 程序里一个一个插入大量的键，用 `std::map` 是 O(n log n)，换成 flat 的就是 O(n²)。

如果沿用 `std::map` 这个名字，这样的代码搬过来能编译，但会悄悄变慢。所以用 C++23 的名字 `std::flat_map`，行为和 C++23 一致；写 `std::map`、`std::set` 报错，提示改用 `flat_map`、`flat_set`，并说明插入的代价，以及先收集、排序、再一次建表（`sorted_unique`）的写法。

`unordered_map` 和 `unordered_set` 沿用 C++ 的名字：开放寻址的表插入仍然是均摊 O(1)，和 C++ 的差别只在于表变大以后引用失效（spec §4.5 已写明）。

### 格式串检查：加 `consteval` 函数

C++20 的 `std::format("{:d}", "text")` 在编译期报错，靠的是 `std::format_string<Args...>` 的构造函数是 `consteval` 的：用一个字符串字面量构造它时必须在编译期算，构造函数里检查格式串，检查失败就不是常量，于是报错。

Kern 原来定了不提供 `consteval` 函数（spec §10）。现在加上，因为用户商定的方案是让库自己用 Kern 写出这个检查，和 C++ 一样，用户的代码也能用同样的办法。另外两种做法：一是编译器特殊处理 `std::format_string`，那是只给标准库开的口子；二是只在运行时检查，比 C++ 差。

## 分步

每一步都是实现 → 测试 → 文档 → 单独提交，和之前一样。测试的期望值对照 clang（libc++）和 gcc（libstdc++）：同一个 C++ 程序输出相同；C++ 拒绝的，Kern 也拒绝，原因对得上。

1. **`consteval` 函数**，照 C++23（已完成，见 spec §10）：
   - 调用必须是常量表达式，除非是在另一个 `consteval` 函数里，或者在只在编译期执行的代码里（`if consteval` 的第一个分支、常量的初始值等）。
   - 不能取地址留到运行时。
   - P2564（C++23）：`constexpr` 函数和 lambda 里，在不是常量表达式的地方调用了 `consteval` 函数，它自己就变成 `consteval` 的，而不是报错。
   - `std::is_within_lifetime` 改成按 `consteval` 的规则检查，现在"只在编译期的代码里才能用"这条单独的规则并进去。上一步留下的限制（`static_assert` 里定义的 lambda 中不能用它）随之消失。
   - KIR 和后端不用改：`consteval` 函数永远不生成代码。实际做下来后端改了两处：死掉的 `if consteval` 分支里对立即函数的调用生成 `llvm.trap`、取地址生成空指针；`consteval` 虚函数在虚表里是空指针。
   - 做的时候顺带修的：`= default` 的构造函数在编译期不能执行（"declared but never defined"）；默认成员初始值有错时程序仍被生成，会崩溃，现在这个类标为无效。
   - 留下的：P2280（编译期用不知道值的引用和 `this`）没有实现，见 spec §10 的弱点，作为 1b。

1b. **P2280（C++23）：编译期使用不知道值的引用和 `this`**（2026-12-12 和用户商定加在第 2 步之前；已完成，见 spec §10）：
   - 编译期执行时，引用参数、引用变量、引用捕获、`this`，以及程序里的局部变量和参数（作为对象，不读它的值），都当作"不知道是哪个的对象"：可以取成员、调用不读它的成员函数、取地址、绑定引用；读它的值、写它、通过它调用虚函数（动态类型不知道）、比较它的地址报错，说出是哪一个。
   - 这样 `consteval` 成员函数可以在程序里的对象上调用，带捕获的 lambda 只要不读捕获的值也能在编译期调用，`std::array` 引用参数的 `size()` 是常量。
   - 去掉第 1 步为静态成员调用加的特殊处理（不求对象的值），改成一般规则。
   - 对照 clang 23 和 gcc 16：同样的程序接受和拒绝的地方一样。
   - 做的时候顺带修的：按值的参数和局部变量（P2280 之前 C++ 就允许，Kern 原来也不行）；`constinit` 变量上调用不读它的成员函数；成员之间的指针大小比较（原来只比较数组下标）；`&u.a == &u.b` 原来在编译期算成 `false`，和运行时不一致；编译期执行到指针之间的 `reinterpret_cast` 原来不报错。

1c. **`std::source_location`，默认实参在调用处求值**（2026-12-12 和用户商定；已完成，见 spec §10）：
   - `std::source_location::current()` 由编译器内建，是 `consteval` 函数；成员 `file_name()`、`function_name()`、`line()`、`column()`。写在默认实参和默认成员初始值里时，值是调用处或构造处的位置，和 C++ 一样。spec §2.5 一直说它代替 `__FILE__`、`__LINE__`，现在兑现。
   - 默认实参里的立即调用改成在每个调用处检查和计算（第 1 步是在声明处算一次），去掉 spec §10 记的这条差别。
   - `function_name()` 用 Kern 报错时的名字写法（`b::S::m`）。
   - 跨模块：值只取决于调用方自己的文件，不增加依赖；用 modules 测试确认。
   - 库里的报错（`std::panic`、越界）要不要带调用处位置，改动报错文字，做到时单独和用户商定。2026-12-12 用户同意带上，已完成，见 spec §9：运行时消息前面是调用处的 `文件:行:列: `。为此 `source_location` 改成和 libc++、libstdc++ 一样只有一个指针（指向只读数据里的常量），`operator[]` 按 C++23 可以有默认参数。
   - 实际做下来：调用的列按 clang 的取法（`o.f()` 是成员名，`o()` 是左括号），为此 `CallExpr` 记下左括号的位置。
   - 做的时候顺带修的：类模板实例化的默认成员初始值原来在第一次使用之后才检查；`consteval` 默认构造函数算不出来时，原来报在类名处，现在报在创建对象的地方（`T{...}` 里没给值的成员报在右花括号），和 clang 一样。
   - 留下的：程序里已经有不是"无害"的错误时，后面的默认构造立即调用不再计算，所以一次可能看不到全部这类错误（第 1 步就是这样，没有变）。
   - 跨模块：在别的模块的 `consteval` 函数，调用方在编译期执行它，依赖它的 `run:` 哈希（spec §2.4）。

2. **`std::bit_cast` 和 `<bit>`**（已完成，见 spec §4.2、§10）：
   - `bit_cast` 由编译器内建，和 `std::allocate` 一样。编译期执行时，解释器把带类型的对象拆成字节、再按目标类型组装；含指针、引用、union 的类型在编译期不能 `bit_cast`，和 clang 一样报错。
   - `popcount`、`countl_zero`、`countr_zero`、`bit_width`、`bit_ceil`、`bit_floor`、`has_single_bit`、`rotl`、`rotr`、`byteswap`：运行时用 LLVM 的内建函数（`ctpop`、`ctlz`、`cttz`、`bswap`），编译期由解释器算。
   - 顺带把 spec 里几处"用 `std::bit_cast`（还没有实现）"改掉。
   - 做下来的样子：库里的 `<bit>`（`lib/std/bit.kn`）用四个内建函数 `__builtin_popcountg` 等，名字和 clang 的一样；还加了 `countl_one`、`countr_one`、`std::endian`。`rotl`、`rotr` 用"和位宽 − 1 按位与"的写法，-O2 下是一条 `fshl`，没有 Kern 移位检查留下的分支。`bit_ceil` 放不下时停止程序并报告调用处，C++ 里是 UB。
   - 测试：`<bit>` 的每个函数在 8/16/32/64 位上各取约 10 个值、10 个移位量，和 clang、gcc 的结果逐个相同（运行时 -O0、-O2，以及编译期 1216 个 `static_assert`）；`bit_cast` 在随机生成的 240 对结构（带基类、嵌套类、`std::array`、浮点数）之间，编译期常量和运行时结果都和 clang 相同。
   - 做的时候顺带修的：浮点数常量原来存成 `APFloat::toString` 的文字，NaN 变成 "NaN"，丢了符号和载荷（`bit_cast` 是第一个能做出这种 NaN 的办法），现在 NaN 存全部位；解析器丢掉一条语句后，再报"走到函数末尾没有返回值"的连带错误，现在不报；AST 打印 `__builtin_source_location` 时越界读名字表。

3. **`std::to_chars`**（已完成，见 spec §4.5）：
   - 整数：任意进制，编译期也能用（C++23 里整数的 `to_chars` 是 `constexpr`）。
   - 浮点数的最短表示：能精确读回原值的最短数字串，和 libc++、libstdc++、MSVC 的输出逐字节相同。算法用 Ryu 或 Dragonbox，动手前比较两者的表的大小和速度再定。两者都要 64 位乘 64 位的高半部分，Kern 没有 128 位整数，要么加一个内建函数，要么用 32 位拆开算，也在动手前定。
   - 带精度的 `fixed`、`scientific`、`general`（`{:.3f}`）：要精确的十进制展开。先用大整数算法，结果正确但慢；需要的话以后再换成 Ryu printf 的表。
   - 测试：随机抽取大量 `double` 和 `float`，和 libc++ 的输出逐个比较；最短表示要能读回原值。
   - 定下的两件事：
     - 算法用 Dragonbox。两者的表一样大（`double` 约 10 KB）。按发表的测量它更快；做完后最短形式先是比 libc++ 慢，查清以后比 libc++ 快一些，见下面"速度"和 spec §4.5 的速度表。
     - 高半部分加内建函数 `__builtin_mul_high`（spec §4.2）：一条 i128 乘法，arm64 上是一条 `umulh`；用 32 位拆开算要四次乘法。
   - 做下来的样子：
     - 库是 `lib/std/charconv.kn`，`hex` 格式也做了。所有形式都是 `constexpr`，浮点数在编译期也能用（spec §10），所以第 4 步编译期的 `format` 也能格式化浮点数。
     - 精度：常见的情况（小于 2^64、小数部分不超过 64 位、不超过 17 位数字）用一次 64×64 位乘法得到精确值，在整数上舍入后直接写出。别的用大整数：小数部分用 64 位一段的数乘 10^18，一次出 18 位。`fixed` 一边算一边定小数点的位置；需要的位数少时用 40 字节的缓冲区，不用 800 字节的。
   - 和计划不同的地方：
     - libc++ 和 libstdc++ 有三处输出不一致（NaN、非规格化数的 `hex`、负精度的 `hex`），没法和两家都一样，各选了一家，写在 spec §4.5。
     - `errc` 只有 `value_too_large`。
     - 进制和 `chars_format` 不对时停止程序并报告调用处，C++ 里是 UB。
   - 测试：
     - 全部 2^32 个 `float` 的最短形式和 `general` 形式，和 libc++ 比，只有 NaN 不同（上面选的）。
     - 随机和特殊的 `double`、`float`，每个数测全部格式和 11 种精度，约 90 万行，三方比较，-O0 和 -O2。
     - 整数：8 种类型、35 种进制。
     - 每个结果用正好够的缓冲区和少一个字节的缓冲区各写一次。
     - lit：`test/codegen/run-charconv.kn`、`test/sema/charconv.kn`。
   - 做的时候发现、当场修的：解释器里新加的 `mul.high` 一开始放错了 `switch` 的位置，编译期的加减法都算成了它（lit 有 23 个失败，修好后全过）。
   - 速度（第一次提交以后接着查的）：
     - 第一次提交时最短形式比 libc++ 慢 10% 到 20%，带精度的慢 1.6 到 1.9 倍。
     - 查法：把 Kern 的代码照搬成 C++ 用 clang 编。同一算法 clang 编出来比 libc++ 还快，所以最短形式的差距在 Kern 的代码生成；带精度的 clang 编出来也慢，所以那部分在算法。
     - 找到三个原因，各自修掉：
       - Kern 给 LLVM 的处理器是 `generic`，clang 在 arm64 macOS 上是 `apple-m1`，按 `apple-m5` 调度。这影响所有 Kern 程序，改成和 clang 的默认值一样（spec §15）。
       - 拆开的浮点数先逐字节存到栈上，下一个函数再读回来，处理器等写入完成。改成拆开传。
       - 带精度的数字逐位算成字符，再在字符上舍入。加了 64 位的快路径，在整数上舍入，直接写到输出。
     - 结果：浮点数和 libc++ 差不多或者更快，只有 [0, 1) 里 `double` 的最短形式慢 6%（spec §4.5 的表）。
     - 测试：快路径的边界另外做了约 390 万个结果，和 libc++ 比；全部 2^32 个 `float` 重跑了一遍。
   - 留下的：
     - 整数：`int32_t` 原来慢 30%，是负号的条件跳转，改成无分支以后和 libc++ 持平。`uint64_t` 还慢 10% 到 18%，原因是没有跨模块内联。编译器加上了 ThinLTO（spec §15），库里把进制的分派挪进模板 `to_chars<T>`，十进制的函数小到能被导入。之后整数和浮点数都和 libc++ 持平或更快（spec §4.5 的表）。
     - 快路径以外的带精度形式（很大、很小的数，很高的精度）用大整数，比 libc++ 的 Ryu printf 慢；要快需要它的表（约 100 KB）。第 4.2 步之后换成了 Ryu printf（见第 4 步）。
     - 冷编译 `std` 多约 45 ms（缓存以后没有）。这是用调试版的 kernc 量的；发布版里整个 `std` 的词法分析约 1 ms，多出来的也会小得多。

4. **`std::format`、`std::print`、`std::println`**：
   - `format_string<Args...>` 的 `consteval` 构造函数检查格式串：
     - `{}` 和参数的个数；
     - 自动编号和手动编号不能混用；
     - 每个参数的格式说明，包括填充、对齐、符号、`#`、`0`、宽度、精度、类型，以及用参数给宽度、精度（`{:{}}`）。
     - 报错说出是第几个 `{}`、哪个字符不对。
   - 运行时的部分用类型擦除（`format_args`），避免每个参数类型组合生成一份格式化代码，和 libc++、libstdc++ 一样。
   - 支持的类型：
     - 整数、`bool`、`char`、浮点数；
     - 字符串（`string`、`string_view`、`const char*`）；
     - 指针；
     - C++23 的范围格式（`vector` 打印成 `[1, 2, 3]`、`{:n}` 等）；
     - `pair` 和 `tuple`；
     - 用户类型：特化 `std::formatter<T>`，写 `parse` 和 `format`。
   - 宽度按 C++23 的规则估算显示宽度：东亚宽字符算 2 列，按字素簇计。照标准附的表实现。
   - `format_to` 写到 `std::string` 或输出迭代器；`formatted_size`。
   - `print`、`println` 写标准输出，另有写标准错误的重载。不经过 `printf`。
   - 编译期：整数、字符串和浮点数的格式化在编译期都能用（第 3 步的 `to_chars` 都是 `constexpr`）。
   - 分 5 步做：
     1. 格式串的检查，整数、`bool`、`char`、字符串，`format`、`print`、`println`。**做完了**，见 spec §4.5。和计划不同的地方：
        - `print` 不经过 C 的 stdio，std 自己管标准输出的缓冲（spec §4.5）：终端上每次调用写一次，管道和文件攒满 4 KB。写标准错误是 `std::print(std::stderr, ...)`，`std::stderr` 是 std 自己的对象。和 `printf` 混用不保证先后，所以用 std 的测试都改成了 `std::println`（打印浮点数的 11 个在第 2 步改完）；没有 import std 的语言测试照旧用 `printf`。
        - 报错说出第几个 `{}` 和错在哪里，但位置是整个格式串，不是出错的那个字符。
        - 编译期报错不再列 std 内部的调用（spec §10），折叠表达式的约束说出是哪个元素不成立（spec §8.7），没有候选能接受时每个候选说出原因（spec §6），都是通用的改动。
     2. 浮点数和指针。**做完了**，见 spec §4.5。和计划不同的地方：
        - 指针按 C++26 支持 `P` 和 `0`。`int32_t*` 这样的指针和 C++ 一样不能格式化，报错说要转成 `const void*`。
        - `{:#.3g}` 这类格式 libc++ 有错（把小数点后前面的 0 算成有效数字），Kern 和标准、libstdc++ 一样。
        - `to_chars` 快路径以外的带精度形式（很大、很小的数，很高的精度）原来用大整数，比 libc++ 慢（大数的 `fixed` 86 ns 对 54 ns）。用户同意换成 Ryu printf 和它 102 KB 的表（spec §4.5）。为了不让每个程序都带上这张表，链接时去掉没用到的代码（`-dead_strip`、`--gc-sections`），`format` 里的浮点数经过函数指针格式化（spec §15）。
     3. 显示宽度（东亚宽字符、字素簇）和调试格式 `?`。**做完了**，见 spec §4.5。和计划不同的地方：
        - 数据用 Unicode 17.0（生成器 `utils/gen_unicode_data.py`，和 ICU 78 核对），比两家标准库新。表 18 KB，三级查找。
        - 几处和两家库的结果不同，都是库没照标准或 UAX #29 做，Kern 照标准：libc++ 的 CR LF 算 2 列、拆开控制字符后面的国旗、转义 `'` 和空格后面的组合符号；libstdc++ 拆开韩文音节和后面的组合符号；两家都拆开 Prepend 和后面的国旗，都转义转义后面的肤色修饰符（标准说的是 Grapheme_Extend，肤色修饰符没有这个属性）。
        - 不合法的 UTF-8 按"最大的不合法片段"各算一个 U+FFFD，和 libstdc++ 一样；libc++ 逐个字节算。
        - Kern 的字符串字面量没有 `\u{…}`，`?` 的输出贴不回源码。要不要加是语言的事，另外决定。
     4. 范围、`pair`、`tuple`。**做完了**，见 spec §4.5。和计划不同的地方：
        - std 原来没有 `tuple`，用户同意在这一步加上（`lib/std/tuple.kn`，spec §4.5）：成员包的聚合，`get`、`make_tuple`、`apply`、`tuple_size`、`tuple_element`、`==`、`<=>`。没有 `tie`、`forward_as_tuple`（当时成员不能是引用，第 7 步放开了）、转换构造函数和 `tuple_cat`。`pair` 也补上了 `<=>`、`get`、`tuple_size`。
        - 写 `tuple` 时找到并修了编译器的三个问题（spec §8.5、§8.6）：包展开的模式里用外面的局部变量时编译器崩溃；编译期值的缓存按记录的地址记，同一个模板的第二个实例读到第一个实例的值；实参不是参数里那个类模板的实例时推导没有失败（`get<0>(pair)` 试 `get(tuple<Ts...>&)`，推出空包，返回类型报硬错误）。顺带补上了从基类推导。
        - 当时没有 `format_kind`（变量模板），种类只按 `key_type`、`mapped_type` 看出来。语言有了变量模板后补上了，程序可以特化它，也有了 `string`、`debug_string` 两种。
        - 和两家库对照时发现第 4.1 步的一处：整数的 `c` 在给了对齐时配 `0`，两家都接受，Kern 报错。改成接受。
        - `format_custom_arg` 改成 `constexpr`，范围和 `tuple` 在编译期也能格式化。
     5. 用户的 `formatter<T>`、`format_to`、`formatted_size`。**做完了**，见 spec §4.5。和计划不同的地方：
        - 报错写 `ctx.error("...")`（用户定的）：`format_parse_context`、`format_context` 的 `[[noreturn]]` 成员，消息和库自己的检查一样带字段号和格式串位置。C++ 是 `throw std::format_error`。
        - `format` 和 C++ 一样返回 `format_context::iterator`（用户定的），库里的 formatter 都改了；`formattable` 也检查 `format`。
        - 另外加了：`format_to_n`、`vformat_to`、`format_context::arg` 和 `format_arg::visit`（C++26）、`std::monostate`、`iterator.kn`（`back_inserter`、`output_iterator`）。
        - 修了编译器的三个问题：根模块里的特化不能写 `auto` 返回类型（C++ 的 formatter 例子都这样写）；约束问到返回类型时检查的函数体里，用到的模板实例不生成代码，编译期调用它们报错；别的模块在编译时运行特化的成员函数，依赖记错了名字，改 `parse` 不重编用它的模块。
        - 格式串检查补了一条消息：`parse` 停在 `}` 以外的字符上时，说是哪个字符，原来说"格式串在字段里结束"。

5a. **`overloaded` 要的语言部分**（为 `visit` 插进来的，用户定的）。**做完了**：
   - 类里的 `using Base::f;`，和派生类自己的重载合在一起，同参数的被隐藏（成员函数模板按记号比较），访问权限取 using 声明的；`using Ts::operator()...;`。
   - 基类列表里的展开 `: Ts...`、`: Box<Ts>...`；闭包类型可以做基类；`o.Box<int32_t>::get()` 用实参指定基类。
   - 有基类的聚合（C++17），值先给基类。
   - 聚合的 CTAD 带包（C++20）：最后一个成员或基类是包时剩下的值都归它。顺带 `std::tuple t{1, 2.5}` 也能推导了。
   - 花括号列表末尾可以有逗号。
   - 继承构造函数 `using B::B;` 是审 11.9 时加的。还没有：`using` 带进数据成员、成员类型。见 spec §5.5、§5.7、§8.5、§8.8。

5. **`std::variant` 和 `std::visit`**。**做完了**，见 spec §4.5（`lib/std/variant.kn`）：
   - 存储是 union 加成员包，下标一个字节（256 个选项以内）。所有选项可平凡拷贝时 variant 也是，靠特殊成员函数 `requires` 上的 fold。
   - 接口是 C++26 的，比计划多了 `visit<R>`、成员 `visit`、`hash`、`variant_size`、`variant_alternative_t`、`in_place_index_t`/`in_place_type_t` 构造、`swap`、`<=>`。编译期都能用。
   - 分派量过以后定的：组合数 ≤ 16 写成 `switch`，更多用编译期的函数指针表。表在 12 项以上 LLVM 不再变回 `switch`，`switch` 到 16 项都能内联。和两家库对照（随机数据），1 个 variant 的各种选项数和 libc++、libstdc++ 在同一档；3 个选项比 libstdc++ 快很多（0.55 对 4.1 ns）；两个 4 选项的 variant 比 libstdc++ 慢 0.5–0.8 ns、比 libc++ 快，差在分派以外的代码（16 种改走表时间不变）。
   - 和计划不同的地方：
     - 从值构造选哪个选项，原以为会和 C++ 不同（Kern 的转换规则），对照后一样：C++20 去掉了会丢信息的转换（P0608），Kern 本来就没有这种隐式转换。
     - `std::in_place_type<T>`、`std::in_place_index<I>` 是变量模板，当时没有，后来补上了（还有 `variant_size_v`、`tuple_size_v`）。没有 `initializer_list` 版本的构造函数。
     - `utility.kn` 加了 `index_sequence`、`make_index_sequence`（每次翻倍，递归 log N 层）、`index_sequence_for`、`in_place_t`。后来语言支持了 `template<typename T, T... Is>`，`index_sequence` 改成了 `integer_sequence<size_t, Is...>` 的别名，和 C++ 一样，加了 `make_integer_sequence`。
   - 修了编译器的这些问题（spec §6、§8.5–§8.7、§4.3、§4.4）：
     - 模板实参里的值和 C++ 一样读到第一个不在括号里的 `>`，`==`、`&&`、`?:`、`<<` 和值参数后面的 `<` 不用再加括号。
     - `S::f<3>(x)`：带类名的静态成员函数模板调用可以写模板实参。
     - 以类型名开头的括号（`(sz<T>::value * ... * 1)`、`(Box<T>{x}).v`）被当成 C 风格转换报错。
     - 返回类型写 `Ts...[I]&` 的静态成员函数被当成变量；`Ts...[I]{}`、`Ts...[I](x)` 不能在式子里造值。
     - 特殊成员函数的 `requires` 不接受 fold。
     - lambda 里返回全局变量的引用被当成悬垂引用报错。
     - 派生类实参在 `B&` 和 `const B&` 之间报歧义；基类远近和引用种类的先后和 C++ 不同。
     - 经过别名模板很深的实例化把编译器的栈用完（崩溃），改成栈快用完时换一块新栈，和常量求值器一样。
     - 成员别名用更长的实参写自己的模板时，编译器停不下来（类模板一写出来就做，长度每层翻倍）。改成只被成员别名写到的类不解析自己的别名，等用到再解析。
     - "is used here" 的位置会指到实参或者参数上，note 链绕圈；改成和 clang 一样指调用的名字。
   - 找到、当时没有补的语言部分（spec §6.1、§8.6）：lambda 捕获参数包；偏特化里有两个包；`template<typename T, T... Is>`；友元函数模板。这四个和变量模板后来都补上了，`variant` 随后改成了直接的写法。`variant` 都绕开了，写法和效率不受影响。
   - 测试：`test/codegen/run-std-variant.kn`（输出和 libc++、libstdc++ 编出的同一个程序一样）、`run-std-variant-get.kn`、`test/sema/std-variant.kn`、`test/modules/std-variant.kn`；编译器的修改：`run-template-arg-values.kn`、`run-overload-base-ref.kn`、`run-pack-index-values.kn`、`run-member-alias-growth.kn`、`test/sema/used-here.kn`、`instantiation-depth.kn`。

6. **`std::unordered_set`**。**做完了**，见 spec §4.5（`lib/std/hash_table.kn`、`lib/std/unordered_set.kn`）：
   - 和 `unordered_map` 共用一个开放寻址的表的实现。
   - 现在的表少了 absl 和 Rust 那一步"一次比较一组控制字节"。这次补上，用不依赖 SIMD 指令的 8 字节一组的位运算（absl 的 portable 实现），两个容器都受益。
   - 和 libc++ 的 `unordered_set`、`unordered_map` 做性能对照，计数和计时分开，每个数都重跑。结果在 spec §4.5（`bench/hash-tables/`）：除了表在缓存里时的查找（找到的慢 0.26 ns、找不到的慢 0.12 ns，比的是 libstdc++），各项都比 libc++、libstdc++ 快。

7. **`std::flat_map`、`std::flat_set`、`flat_multimap`、`flat_multiset`**。**做完了**，见 spec §4.5（`lib/std/flat_map.kn`、`flat_set.kn`、`sorted_keys.kn`）：
   - 照 C++23：键和值分别放在两个容器里（默认 `vector`），查找只扫键。
   - 接口：
     - `sorted_unique` / `sorted_equivalent` 标签；
     - `extract()`、`replace()`；
     - 透明比较器的异构查找（`find(string_view)`）。
   - 写 `std::map`、`std::set` 时报错并提示（见上）。
   - 和 libc++ 的 `std::map`、`std::flat_map` 做性能对照。结果在 spec §4.5（`bench/sorted-maps/`）。
   - 为它改了语言：类的成员可以是引用（§4.4），`operator->` 可以接着调下一个（§5.6）。顺带修了两个编译器的错：派生类的初始化列表调不了基类的 protected 构造函数；`= {...}` 调用的构造函数带默认参数时编译器崩溃。

8. **收尾**。**做完了**：
   - spec 的路线图里 M9 标成已完成，补上计划之外加的部分（`tuple`、`source_location`、P2280、几处语言功能）。
   - §10 的 `consteval` 那一条在第 1 步时已经改写；这次核对了一遍，更新了"标准库哪些在编译期能用"。
   - 审计计划的标准库范围列成了表（`docs/audit-plan.md`）。

## 留下的

都不影响这个里程碑，写在 spec 各节的"没有"里：

- `std::tie`、`std::forward_as_tuple`：审标准库时加上了（2026-12-26，`docs/audit/lib.utility.md`）。
- 树形的有序容器：频繁插入又要按顺序遍历的程序，`flat_map` 和 `unordered_map` 都不合适。
- 范围里排除的那些：`list`、`chrono`。
- 线程和原子操作里还没有的：和时间有关的（`sleep_for`、`wait_for`，要先有 `chrono`）、`std::atomic` 的 `wait`、`atomic_ref`、`this_thread::get_id`、`shared_ptr`。

下一步是 `docs/refactor-plan.md` 的 B 部分，然后审计。

## 风险

- 第 3 步的工作量最难估计：最短表示和带精度的格式都要和三家标准库逐字节一致。
- 第 4 步检查格式串的代码量不小，而且每次编译都要在编译期执行它。要量一下包含大量 `format` 调用的程序的编译时间，和 clang 加 libc++ 比。量过了：1000 个调用的文件 Kern 0.61 s，clang 加 libc++ 1.42 s，每个调用约 0.5 ms（spec §4.5）。
