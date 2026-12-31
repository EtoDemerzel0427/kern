# Box2D 的 Kern 版

[Box2D](https://github.com/erincatto/box2d) 2.4.2（提交 `411acc3`）改写成 Kern，是第二个移植到 Kern 的真实 C++ 库。这是改过的版本，不是原软件；许可证是 MIT，见 `LICENSE.txt`。

| 文件 | 原来的文件 |
|---|---|
| `box2d/b2_*.kn` | 同名的 `include/box2d/*.h` 和 `src/*/*.cpp`，两个合成一个，文件开头写着是哪两个 |
| `main.kn` | `unit-test/` 里的单元测试，加上新写的场景 |
| `expected.txt`、`expected_dump.inl` | 同样的测试程序用 C++ 写、链接原来的库，得到的输出 |

`b2_api.h`、`b2_types.h`、`box2d.h` 没有对应的文件。整个库是一个模块：`b2Body`、`b2World`、`b2Contact` 这些类互相引用，而模块之间不能循环导入。类、函数和成员的名字，算法和内存布局都照原样，注释也留着。

## 改了什么

绝大部分改写是用脚本按固定的规则做的，剩下的照着编译错误改，意思不变：

- 每个声明只写一个名字；成员和局部变量都有初值；`T x(a, b);` 写成 `T x{a, b};`。
- 指针和 `nullptr` 比较、标志位和 `0` 比较，不再直接当条件。
- 固定长度的数组是 `std::array`，下标带检查。下标是 `int32_t` 时要写成 `a[size_t(i)]`。原来靠数组退化成指针的地方写 `.data()`。
- 放对象进分配来的内存用 `std::construct_at`，结束它用 `std::destroy_at`。
- 有名字的 `enum` 是 `enum class`，写 `b2BodyType::b2_dynamicBody`、`b2Shape::Type::e_circle`。没有名字的标志位枚举是整数常量，写法不变。
- `b2DynamicTree` 和 `b2BroadPhase` 的模板成员函数写在类里面。
- `b2StackAllocator` 的 100 KB 缓冲和 `b2GrowableStack` 的数组放在 union 里，和原来一样不清零。
- 函数指针类型是 `Fn` 而不是 `Fn*`。去掉别的平台的分支。`b2DEBUG` 是一个常量，`b2Assert` 是一个函数。

用起来和原来不一样的地方：

- `b2Dump` 的格式串是 `std::format` 的写法。Kern 不能定义 `...` 函数。没有 `b2Log`。
- `b2Vec2`、`b2Mat22`、`b2Transform` 这些类型默认是零，原来没有初值。
- `b2_defaultFilter` 之类的全局变量在编译时算好，程序启动时不运行代码。

## 和 C++ 版对照

- 单元测试的 36 项检查全部通过。
- 场景：20 层的金字塔；90 个圆和多边形落在链形地面上，中途删掉三分之一并移动原点；十种关节带着马达、限位和弹簧；高速子弹；区域查询、射线、距离、形状扫掠；六种模型的绳子；画出和 `Dump`。每个场景输出全部位置和速度的逐位哈希，和 C++ 版**逐位相同**。
- `-O2`、`-fpoison-ended-objects`、打开 `b2DEBUG` 时输出也一样，`leaks` 没有查到泄漏。
- C++ 版要用 `-ffp-contract=off -fno-builtin` 编译。Kern 不把乘和加合成一条指令；clang 还会把挨着的 `sinf` 和 `cosf` 合成一次 `__sincosf_stret`，结果的末位和分开算不同。
- `expected.txt` 里的数取决于 C 库的 `sinf` 和 `cosf`，换一个系统末位可能不同。现在的是 macOS 上的。

速度（Apple M2 Pro，用户态 CPU 时间，跑 5 次取最快，都是 `-O2`、不合成乘加；秒）：

| 场景 | Kern | clang 23 | GCC 16 |
|---|---|---|---|
| 40 层金字塔，600 步 | 0.809 | 0.807 | 0.887 |
| 各种形状落地，20 遍 | 1.103 | 1.057 | 1.253 |
| 各种关节，40 遍 | 0.182 | 0.184 | 0.221 |
| 查询、射线、扫掠，100 遍 | 0.020 | 0.020 | 0.025 |
| 绳子，20 遍 | 0.132 | 0.132 | 0.135 |

和 clang 差不多，只有第二个场景慢 4% 到 5%。原因是 `b2Rot::Set` 里的 `sinf` 和 `cosf`：clang 把它们合成一次 `__sincosf_stret`，Kern 分开调用（理由见 spec §4.2）。不让 clang 合成（`-fno-builtin-sinf -fno-builtin-cosf`），它在这个场景里比 Kern 慢 2%。`sqrtf` 是函数调用还是一条指令，量不出差别。Kern 的下标检查一直开着，在这些场景里看不出开销。

Linux 上还没有和 C++ 版对照过，结果和 macOS 也不全一样：IEEE 754 规定了加减乘除和开方的每一位，没有规定 `sin`、`cos`、`atan2`、`exp`，两边的 C 库各有各的写法，最后一位可能不同，模拟每一步又接着上一步算，差别就越来越大。金字塔、子弹、查询这几个场景碰巧不受影响，逐位相同，测试在 Linux 上只比这些。验证过差别只来自这里（2026-12-31）：把这四个函数换成只用加减乘除写的版本，macOS、Linux ARM、Linux x86-64 上所有场景的结果逐位相同。

## 移植时发现的

编译器的两个错误，已经改正：

1. 别名里提到一个类，类的成员又用这个别名声明（`b2ContactCreateFcn` 和 `b2Contact`），误报"别名指向自己"。
2. 函数模板里的 lambda 转成函数指针，两个模块用到同一个实例时，链接报符号重复。例如两个模块都用 `std::format` 格式化 `float`。

写起来不方便的地方：

1. **容器的下标只收 `size_t`。** Box2D 用 `int32_t` 做下标，所以有 156 处 `size_t(i)`。考虑过让下标收任何整数，决定不改：有符号转无符号要写出来是 Kern 的规则，负数转过去也会被越界检查拦住。
2. **标准库没有数学函数。** 移植时先声明成 `extern "C"`，后来标准库加上了（spec §4.2），现在用的是 `std::sqrt`、`std::sin` 这些，结果不变。
3. **`int32_t` 的常量不能直接当 `std::array` 的长度**，要写 `size_t(b2_maxPolygonVertices)`，尽管编译器知道它的值放得下。
