# 文件、标准输入和时间：方案

状态：已实现（2026-12-31），规则以 spec §4.5 为准。原型和测量做于 2026-12-31（Apple M2 Pro，macOS）。

## 1. 要解决什么

现在的标准库只能往标准输出写。读一个文件、读键盘输入、量一段代码的时间，都要自己声明系统函数。LevelDB 的移植为此抄了一个 `posix.kn`。目标：

1. 常见的事一行写完，出错时不会被忽略，错误信息直接能看。
2. 程序不用声明系统函数，不用知道 macOS 和 Linux 的区别。
3. 不比 C++ 慢。

不做：异步 IO、网络、内存映射、文件锁、Windows、时区数据库。

## 2. C++ 的问题，和这里怎么办

| C++ | 问题 | Kern |
|---|---|---|
| `std::ifstream f(p);` | 打不开也不报错，要自己查状态 | `open` 返回 `expected`，不看结果有警告 |
| `while (std::getline(f, s))` | 读到结尾和读出错都是 `false`，分不清 | 出错走 `try`，`false` 只表示读完了 |
| `fopen(p, "rb")` | 打开方式是字符串，写错了运行时才知道 | 每种打开方式一个函数 |
| `errno`、`error_code` | 只有一个数，不知道是哪个文件 | 错误里有操作和路径 |
| `duration_cast<microseconds>(b - a).count()` | 每种单位一个模板类型，转换啰嗦 | 只有一个 `duration` 类型，`.microseconds()` |

## 3. 错误：`std::io_error`

所有会失败的操作都返回 `std::io_result<T>`，它是 `std::expected<T, std::io_error>` 的别名。错误类型只有一种，因为 `try` 要求错误类型完全相同（spec §9）。

```cpp
export class io_error {
  public:
    enum class kind { not_found, permission_denied, already_exists, is_a_directory,
                      not_a_directory, not_empty, no_space, invalid_path, other };
    kind reason() const;            // 程序拿来判断
    int32_t system_code() const;    // 系统原来的 errno
    std::string_view path() const;  // 没有路径时是空的，比如标准输入
};
```

`std::println("{}", error)` 打印 `cannot open 'a.txt': No such file or directory`。

- 错误对象只有一个指针大（8 字节），内容在堆上，只有出错时才分配。这样 `io_result<bool>` 是 16 字节，正常路径不为错误付钱。
- 路径里有 `\0` 时直接报 `invalid_path`。C 的函数会在那里截断，打开另一个文件。

## 4. 读写文件

### 4.1 整个文件

```cpp
std::string text = try std::read_file("a.txt");
try std::write_file("b.txt", text);     // 没有就建，有就清空
try std::append_file("log.txt", line);
```

### 4.2 打开的文件：`std::file`

```cpp
std::file f = try std::file::open("a.txt");        // 只读，必须存在
std::file f = try std::file::create("b.txt");      // 只写，没有就建，有就清空
std::file f = try std::file::create_new("c.txt");  // 只写，已经存在是错误
std::file f = try std::file::append("log.txt");    // 每次都写在末尾
std::file f = try std::file::open_read_write("d"); // 读写，必须存在
```

| 成员 | 作用 |
|---|---|
| `read(std::span<char>)` → `io_result<size_t>` | 读一次，可能不满；0 是读完了 |
| `write(std::string_view)` → `io_result<void>` | 全部写完才返回 |
| `read_at`、`write_at` | 指定位置，不移动当前位置，可以多个线程同时用 |
| `seek`、`position`、`size` | |
| `sync()` | 等数据真正到磁盘。macOS 上用 `F_FULLFSYNC`，`fsync` 在那里不保证 |
| `close()` → `io_result<void>` | 关闭并报告错误 |

- 不能拷贝，可以移动；析构时关闭。
- `file` 没有缓冲，每次调用就是一次系统调用。
- 被信号打断（`EINTR`）时库里自己重试。macOS 一次读写不能超过 2 GB，库里分段。

### 4.3 缓冲

```cpp
std::io_result<size_t> count_lines(std::string_view path) {
    std::buffered_reader in{try std::file::open(path)};
    std::string line;
    size_t n = 0;
    while (try in.read_line(line)) {
        n += 1;
    }
    return n;
}
```

- `read_line` 把一行放进 `line`，返回有没有读到。Kern 的条件里不能声明变量（§7.1），所以不返回 `optional`；反复用同一个 `string` 也省掉每行一次分配。
- 行末的 `\n` 去掉，前面有 `\r` 也去掉。最后一行没有 `\n` 也算一行。要原样的内容用 `read_file` 或 `read`。
- 缓冲类拿走文件的所有权，所以不会出现文件先关、缓冲还在的情况。缓冲 64 KB。
- 不检查 UTF-8，`std::string` 本来就只是字节。

写的一边是 `std::buffered_writer`：`write(text)`、`print("{}", x)`、`println(...)`、`flush()`、`close()`。

**析构时缓冲里还有内容怎么办。** 析构函数会写出去，但失败了没法报告：Kern 的析构函数不能返回错误。选择是：

| 做法 | 问题 |
|---|---|
| 写出去，忽略错误（Rust，**选这个**） | 磁盘满时可能丢数据而不知道 |
| 不写，直接丢（Go） | 忘记 `flush` 就丢数据，更糟 |
| 停止程序 | 因为别的错误提前返回时也会停，掩盖原来的错误 |

所以文档和例子里，写文件都以 `try out.close();` 结尾。这是这个设计的一个弱点，编译器现在不会提醒。

### 4.4 标准输入

```cpp
std::string name;
std::print("name? ");
if (try std::stdin.read_line(name)) { ... }
```

和 `std::stdout` 对应，全程序共用一个缓冲，带锁。标准输出是管道时提示会留在缓冲里，所以读标准输入之前先写出标准输出。

### 4.5 文件系统，放在单独的模块 `std.fs`

`exists`、`is_directory`、`remove`、`rename`、`create_directory`、`create_directories`、`remove_directory`、`list_directory`（名字列表，已排序）。`remove` 只删文件，`remove_directory` 只删空目录，**不提供递归删除**，等有人需要再说。

路径就是 `std::string_view`，没有 `path` 类；`std::fs::join(a, b)`、`file_name`、`extension`、`parent` 四个函数处理字符串。

## 5. 时间

### 5.1 三种需要，三种东西

| 用途 | 类型 | macOS | Linux |
|---|---|---|---|
| 量时间、超时 | `std::instant` | `CLOCK_UPTIME_RAW` | `CLOCK_MONOTONIC` |
| 现在几点 | `std::system_time` | `CLOCK_REALTIME` | 同左 |
| 极短的测量 | `std::cpu_ticks()` | 计数器 `CNTVCT_EL0` | x86 是 `rdtsc`，ARM 同左 |

`instant` 和 `system_time` 是不同的类型，不能相减。系统改时间时 `system_time` 会跳，拿它量时间是常见的错误，这里编译不过。

```cpp
std::instant start = std::instant::now();
work();
std::println("{}", start.elapsed());   // 1.25ms
```

### 5.2 `std::duration`

一个 `int64_t` 的纳秒数，最长约 292 年。

- 做出来：`std::seconds(2)`、`std::milliseconds(5)`、`std::microseconds(n)`、`std::nanoseconds(n)`。没有 `5ms` 这种字面量，因为 Kern 没有用户定义字面量。
- 取出来：`.nanoseconds()`、`.microseconds()`、`.milliseconds()`、`.seconds()` 是整数，向零取整；`.as_seconds()` 是 `double`。
- 运算：加、减、比较、乘除整数、两个相除得到整数。**溢出时停止程序**：整数在 Kern 里回绕，但超时时间回绕成负数会让程序悄悄做错事。
- 不能和整数混用，`sleep(5)` 编译不过。

为什么不像 `chrono` 那样把单位放进类型：好处是可以用 32 位存毫秒、精度可以选；代价是每个接口都要写成模板，或者到处转换。Go 和 Rust 都只用一个类型。

`std::sleep(d)`。`condition_variable` 加 `wait_for(lock, d)`。

### 5.3 日期

`std::system_time` 里是从 1970 年起的纳秒数，可以表示 1678 到 2262 年。`t.utc()` 和 `t.local()` 得到 `std::date_time`（年、月、日、时、分、秒、纳秒、和 UTC 差多少），可以用 `{:%Y-%m-%d %H:%M:%S}` 格式化，默认格式是 ISO 8601。解析日期、别的时区先不做。

### 5.4 `rdtsc`

测量（一次调用，纳秒，两百万次的平均，七轮取最快）：

| | |
|---|---|
| 直接读计数器 | 0.3 |
| 先 `isb`（等前面的指令做完）再读 | 9.6 |
| `clock_gettime(CLOCK_UPTIME_RAW)` | 14.1 |
| `clock_gettime(CLOCK_MONOTONIC)` | 18.7 |

- 0.3 纳秒不是真的只花 0.3 纳秒：CPU 把它和别的指令一起乱序执行，所以量到的位置也不准。要准就得等，等了以后和系统时钟只差几纳秒。
- 这台机器的计数器是 24 MHz，约 42 纳秒跳一下，单次测量比这更短的代码没有意义。
- x86 的数字还没有量，要等 Linux 的 CI；共享的 CI 机器量不准，只能看量级。

接口：

```cpp
uint64_t a = std::cpu_ticks();          // 只读计数器，不等前面的指令
uint64_t b = std::cpu_ticks_ordered();  // x86: lfence; rdtsc    ARM: isb; mrs
std::duration d = std::ticks_to_duration(b - a);
```

- 编译器加一个内部函数，生成 LLVM 的 `llvm.readcyclecounter`。查过 LLVM 23：x86 上是 `rdtsc`，两种 ARM 系统上都是 `CNTVCT_EL0`。
- 换算的频率：ARM 直接读 `CNTFRQ_EL0`；x86 第一次用时和系统时钟对照约 10 毫秒算出来，所以延迟敏感的程序应该在启动时先调用一次。
- 名字叫 ticks 不叫 cycles：现在的计数器频率固定，不等于 CPU 的周期数。
- 一般程序用 `instant`。文档里要写明 `cpu_ticks` 的前提：计数器频率不变，各个核心同步。新的机器都满足，有些虚拟机不满足。

## 6. `main` 和 `try`：不改

`main` 仍然返回 `int32_t`，里面不能用 `try`。`try` 只是"出错就 `return std::unexpected{...}`"的简写，而 `main` 外面没有人处理错误，传出去没有意义。错误到了 `main` 就在那里用 `if` 处理。考虑过让 `main` 返回 `expected`、加一个只在函数内部起作用的 `catch`，都不做（2026-12-31 和用户商定）。

## 7. 实现

- `lib/std/os.kn`（不导出）：系统函数、常量、结构体布局，macOS 和 Linux 各一份，用 `if constexpr (target::os == ...)` 选。测试里用一个 C 程序打印真实的常量、大小和偏移，和这里逐个比较，两个系统的 CI 都跑。
- 不需要结构体的地方就不用：大小用 `lseek`，不用 `stat`。
- 程序自己也声明了 `open`、`read` 的，传参方式相同就没有冲突（§12），LevelDB 移植里的那些属于这种。
- 顺序：①`io_error`、`file`、整个文件的读写；②缓冲和标准输入；③`duration`、`instant`、`sleep`、`wait_for`；④`cpu_ticks`；⑤`system_time` 和日期；⑥`std.fs`。每步带测试和 spec。

原型已经验证：上面 `count_lines` 的写法能编译。读一个 300 万行、122 MB 的文件（已经在内存里），用户态时间：

| | 秒 |
|---|---|
| Kern 原型 | 0.06 |
| C++ `std::getline` | 0.13 |
| C `getline` | 0.11 |

验收标准：

- 每种错误都有测试：文件不存在、没有权限、是目录、路径里有 `\0`；磁盘满在 Linux 上用 `/dev/full`。
- 逐行读不慢于 C 的 `getline`；`instant::now()` 不比直接调用 `clock_gettime` 慢 1 纳秒以上。
- 用这些接口重写 LevelDB 移植里的计时部分，确认够用。`env_posix.kn` 本身保留，它要文件锁和内存映射。
