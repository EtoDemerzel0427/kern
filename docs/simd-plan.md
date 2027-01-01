# SIMD 接口：方案

状态：已实现（2026-12-31），现在的规则见 spec §4.5。做的时候改了几处，见最后一节。实验做于同一天，clang 23.1（和 kernc 同一个 LLVM），Apple M2 Pro；x86 只看了生成的指令，没有运行。

## 1. 要解决什么

SIMD 指令一次处理一排数。普通循环由 LLVM 自动变成 SIMD，多数时候够用；不够用时，C++ 程序员可以手写，Kern 现在不行。遇到过两处：

| 哪里 | 现状 |
|---|---|
| Stockfish 的网络计算 | LLVM 没用点积指令。`bench` 2.66 s，草稿里把这一处手写成点积后 1.93 s，手写 SIMD 的 C++ 约 1.5 s |
| `std::unordered_map` 的查找 | absl 在 x86 上用 SSE2 一次看 16 个控制字节，我们用整数运算一次看 8 个（spec §4.5） |

目标：

1. 一份代码在 arm64 和 x86-64 上都能编，结果相同。
2. 生成的指令和手写专用函数的 C++ 一样，或者说得清差在哪。
3. 读起来是普通的算式，不是 `vaddq_s32` 这样的名字。

不做：直接暴露各家 CPU 的专用函数；运行时按 CPU 选代码（整个程序用 `-mcpu=` 定）；长度可变的向量（ARM SVE）；gather/scatter；复数。

## 2. 样子

`import std.simd;`，名字在 `std::simd` 里。不用它的程序不会读到这个模块，编译不受影响。

```cpp
import std;
import std.simd;

using floats = std::simd::vec<float, 4>;

// y[i] += k * x[i]
void axpy(float k, std::span<const float> x, std::span<float> y) {
    size_t i = 0;
    for (; i + 4 <= x.size(); i += 4) {
        floats sum = floats::load(y, i) + k * floats::load(x, i);
        sum.store(y, i);
    }
    for (; i < x.size(); ++i) {
        y[i] += k * x[i];
    }
}
```

Stockfish 的那一处：

```cpp
using sums = std::simd::vec<int32_t, 16>;
// 每个结果加上四个输入乘各自的权重
acc = std::simd::dot_add(acc, inputs, weights);   // vec<uint8_t, 64>、vec<int8_t, 64>
```

哈希表一次看 16 个控制字节：

```cpp
using bytes = std::simd::vec<uint8_t, 16>;
uint64_t found = bytes::load_unchecked(control).equal(bytes(mark)).bits();
```

## 3. 类型

### `vec<T, N>`

N 个 T。T 是整数、`float`、`double`；N 是 2 到 64 之间的 2 的幂，不符合就在编译时报错。

| 写法 | 意思 |
|---|---|
| `V(x)` | N 个都是 x |
| `V v = {1, 2, 3, 4};` | 正好 N 个值，少了多了程序停止（编译期算的是编译错误） |
| `V::load(span, i)` | 从第 i 个开始读 N 个，越界时程序停止 |
| `V::load_partial(span, i)` | 剩下不到 N 个时，缺的是 0 |
| `V::load_unchecked(p)` | 从指针读，不检查 |
| `v.store(...)` | 和三种 `load` 对应 |
| `v[i]`、`v.set(i, x)` | 读、改一个，检查下标 |

- **N 必须写**，没有默认值。C++26 的 `std::simd::vec<float>` 随机器取 4、8 或 16，代码里不小心假定了 4，换台机器才出错。要跟着机器走时写 `vec<float, std::simd::native_lanes<float>>`。
- N 比机器的寄存器大时，编译器拆成几条指令；比寄存器小也行。
- 对齐和 T 一样，读写不要求更高的对齐。

### `mask<T, N>`

比较的结果，每个位置是真或假。只能和同样的 `T`、`N` 配合。

`m & n`、`m | n`、`m ^ n`、`!m`、`m[i]`、`m.any()`、`m.all()`、`m.none()`、`m.count()`、`m.bits()`（第 i 位是第 i 个位置，`uint64_t`）。

带 `T` 是为了速度：CPU 比较 `float` 得到的是 32 位宽的全 0 或全 1。试过三种存法，同一个循环（Mandelbrot，4 个点一起算）整个函数的指令数：

| 存法 | arm64 | x86-64 |
|---|---|---|
| 一个整数，每个位置一位 | 47 | 81 |
| 和元素一样宽（采用） | 33 | 48 |

第三种是每个位置一个字节，没有测这个循环；只做一次比较加选择时，它和采用的一样好。

## 4. 运算

规则照着标量来（spec §4.2）：两边类型相同，不提升，整数回绕，乘加不融合。

| 类别 | 有什么 |
|---|---|
| 算术 | `+ - *`，浮点的 `/`，`-v`，以及 `+=` 这一组；一边可以是标量 `T` |
| 位运算 | `& \| ^ ~`，`<< >>`（移动的位数是一个标量，检查范围） |
| 比较 | `v.equal(w)`、`v.less(w)`、`v.less_equal(w)`、`v.greater(w)`、`v.greater_equal(w)`，得到 `mask` |
| 选择 | `select(m, a, b)`、`min`、`max`、`clamp`、`abs` |
| 浮点 | `sqrt`、`floor`、`ceil`、`trunc`、`round` |
| 合成一个数 | `reduce_add`、`reduce_min`、`reduce_max` |
| 换类型 | `convert<U>(v)`（规则同 `U(x)`）、`convert_saturating<U>(v)`（放不下时取最大或最小值） |
| 换位置 | `permute<I...>(v)`、`low(v)`、`high(v)`、`concat(a, b)`、`interleave(a, b)` |
| 专门的 | `mul_high(a, b)`、`dot_add(acc, a, b)` |

字节不变只换类型用现成的 `std::bit_cast`。

几个要说明的选择：

- **`v == w` 是整个比，得到 `bool`**，和 `std::array` 一样。逐个比写 `v.equal(w)`。C++26 的 `v == w` 得到一排结果，但 spec §5.6 规定 `==` 返回 `bool`、`!=` 是它的反面，为一个类型破例不值得。Rust 也是这样分的（`==` 和 `simd_eq`）。没有 `<`。
- **没有整数除法**。arm64 的 NEON 和 x86-64 都没有这种指令，写出来像一条指令，实际是拆开逐个除。
- **`reduce_add` 对浮点数规定相加的顺序**：前一半加后一半，再对半加。浮点加法换顺序结果会变，规定了才能各平台一致。
- **`dot_add`**：`acc` 的每个数加上四对 8 位数的积。结果对所有输入都精确。C++26 没有它，但它是 Stockfish 差距的主要来源，写成乘和加 LLVM 认不出来。
- **没有 `fma`**，标量也没有，要加就一起加。

## 5. 怎么实现

**只写成库不行。** 用 `std::array` 加逐个元素的循环写，靠 LLVM 合并：加减乘可以，但"比较 16 个字节、得到 16 位"在 arm64 上是 89 条指令，用向量类型是 11 条；x86-64 上是 149 对 8。

所以分两层：

- `lib/std/simd/`：`vec`、`mask` 是普通的类模板，检查、运算符、报错都用 Kern 写。
- 编译器：给它们的存储和一个内建函数 `__builtin_lanes`。存储和 `std::array` 的 `elems_` 一样，是只有标准库能用的写法，不加新的内建类型。内建函数在 KIR 里是一条指令，做哪种运算是它的参数，代码生成时变成 LLVM 的向量运算，解释器逐个元素算，所以编译期也能用。

两件必须在编译器里处理的事，都是实验里看到的：

1. **传参要按向量传。** 现在 16 字节的类拆成两半放进寄存器（spec §15）。内联之后这两半还留着，x86-64 上上面那个循环每轮多出好几条拼接指令。这种类要整个作为一个 LLVM 向量传。
2. **x86 的点积要单独选指令。** LLVM 有一个通用的点积写法，arm64 上正好得到 `sdot`/`usdot`；x86-64 上即使 CPU 有 `vpdpbusd`，LLVM 23 也没有用。代码生成要按 CPU 的特性直接选它，没有这条指令的 CPU 用通用的写法。

## 6. 代价

- `-O0` 下每个运算符是一次函数调用，可能比标量循环还慢（没有测）。C++ 的 `std::simd` 也有这个问题。
- x86-64 默认只按 2003 年的指令集编，向量 16 字节，没有点积。要更快得写 `-mcpu=`，编出的程序在老机器上跑不了。
- 编译器多出一条 KIR 指令、33 种运算，每种都要有解释器、代码生成和测试。
- 手写 SIMD 比循环难读。文档里先说：自动向量化不够时再用。

## 7. 步骤

1. 存储、传参、读写、算术、比较、`mask`、`select`。测试在 arm64 和 x86-64（CI）上都检查结果和关键的指令。
2. 合成一个数、换类型、换位置、`mul_high`、`dot_add`。
3. 用到真实代码里，验证接口够不够：
   - Stockfish 移植：原版手写 SIMD 的地方照样手写，再测 `bench`。目标是追到草稿里的 1.93 s 以内，节点数不变。
   - `std::unordered_map`：试一次看 16 个，用 `bench/hash-tables` 测，更快才换。
4. spec、教程、README。

## 8. 和 C++26 `std::simd` 的差别

| C++26 | Kern | 为什么 |
|---|---|---|
| `vec<T>` 的宽度随机器 | N 必须写 | 换机器不会改变程序的意思 |
| `v == w` 是一排结果 | 是 `bool`，逐个比用 `equal` | spec §5.6 |
| `unchecked_load` 越界是 UB；`partial_load` | `load` 检查，`load_unchecked` 不检查，另有 `load_partial` | 和容器的 `[]`、`unchecked` 一致 |
| 整数可以除 | 不能 | 没有这种指令 |
| 浮点 `reduce` 的顺序不规定 | 规定 | 各平台结果一致 |
| 标量可以隐式变成向量 | 只在算术里可以混写 | 没有隐式转换 |
| 没有点积、取高位乘、饱和转换 | 有 | 真实代码要用 |

## 9. 做完以后

和方案不同的：

- **x86 的点积之外，arm64 的也自己选指令。** LLVM 通用的 `partial.reduce.add` 只保证所有位置的总和；向量比寄存器宽、要拆开时，每个位置上的数会错。测试里 `vec<int32_t, 16>` 的 `dot_add` 就错了。
- **`reduce_add` 的顺序改成对半加**，拆成几个寄存器时正好是寄存器之间先加，少搬数据。
- **比寄存器宽的 `vec` 在热循环里会慢。** LLVM 估计取出宽向量一段的代价太高，循环不展开。所以文档建议热循环用 `native_lanes`。

实测（Apple M2 Pro）：

- Stockfish `bench`：2.55 s 降到 1.88 s，手写 NEON 的 C++ 同时测是 1.52 s。节点数不变，搜索输出和原版逐字相同。手写了两处：各层的点积，和累加器变成第一层输入的那一步。更新累加器那处也试过，没有变快，留着普通循环。
- 哈希表：查找改成一次看 16 个，快 2% 到 24%；插入慢 3% 到 6%，删一个再插一个从慢 8% 到快 12% 不等。数字见 spec §4.5。
- x86-64 的速度没有测，手头没有机器，只在 CI 上检查了结果和生成的指令。
