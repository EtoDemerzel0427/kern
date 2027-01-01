# Kern 入门

[English](tutorial.en.md)

这篇教程带你写一个小程序 `logstat`：读一份网站的访问记录，数出每个页面被访问了多少次。写的过程中会用到 Kern 的大部分日常功能。

读者应该会一点 C++。Kern 的类、模板、引用、析构函数和 C++ 一样，这里不从头讲，只在不一样的地方停下来说明。

文中的代码和输出都由测试运行过。写完的程序在 [examples/logstat](../examples/logstat/)。

## 准备

先按 [README](../README.zh-CN.md#安装) 装好 `kernc`。用 Homebrew 装的已经在 `PATH` 里；自己解压的，在解压出来的目录里执行：

```bash unchecked
export PATH="$PWD/bin:$PATH"
```

然后找一个空目录，新建 `hello.kn`：

```cpp hello.kn
import std;

int32_t main() {
    std::println("hello, {}", "Kern");
    return 0;
}
```

```bash
kernc hello.kn -o hello
./hello
```

```text
hello, Kern
```

Kern 没有 `#include`。`import std;` 导入整个标准库；标准库只在第一次用时编译，之后从缓存里取。整数类型都写明宽度，没有 `int`，所以 `main` 返回 `int32_t`。

`println` 的格式写法和 C++23 的一样，格式串在编译时检查：花括号的个数和参数对不上，程序编译不过。

## 读懂一行

访问记录的每一行是方法、路径、状态码和字节数，中间用空格隔开：

```text unchecked
GET /style.css 200 5120
```

第一件事是把一行拆成这几个值。行的内容可能不对，所以拆分会失败，返回类型要表示这一点。新建 `parse.kn`：

```cpp parse.kn
import std;

struct Request {
    std::string path;
    int32_t status;
    int64_t bytes;
};

enum class ParseError { missing_field, bad_number };

/// Takes the text up to the next space off the front of rest.
std::expected<std::string_view, ParseError> next_field(std::string_view& rest) {
    size_t end = rest.find(' ').value_or(rest.size());
    if (end == 0) {
        return std::unexpected(ParseError::missing_field);
    }
    std::string_view field = rest.substr(0, end);
    rest.remove_prefix(std::min(end + 1, rest.size()));
    return field;
}

std::expected<int64_t, ParseError> parse_number(std::string_view text) {
    int64_t value = 0;
    const char* end = text.data() + text.size();
    std::from_chars_result result = std::from_chars(text.data(), end, value);
    if (!result || result.ptr != end) {
        return std::unexpected(ParseError::bad_number);
    }
    return value;
}

std::expected<Request, ParseError> parse_request(std::string_view line) {
    try next_field(line);  // the method
    std::string_view path = try next_field(line);
    int64_t status = try parse_number(try next_field(line));
    int64_t bytes = try parse_number(try next_field(line));
    return Request{std::string{path}, int32_t(status), bytes};
}

int32_t main() {
    for (std::string_view line : {"GET /style.css 200 5120", "GET /missing 404 -"}) {
        std::expected<Request, ParseError> request = parse_request(line);
        if (request) {
            std::println("{}: {} bytes", request->path, request->bytes);
        } else {
            std::println("cannot read: {}", line);
        }
    }
    return 0;
}
```

```bash
kernc parse.kn -o parse
./parse
```

```text
/style.css: 5120 bytes
cannot read: GET /missing 404 -
```

**错误是返回值。** Kern 没有异常。会失败的函数返回 `std::expected<T, E>`，里面要么是结果 `T`，要么是错误 `E`。成功时直接 `return` 结果，失败时返回 `std::unexpected(错误)`。

**`try` 把错误交给调用者。** `try next_field(line)` 取出结果；如果是错误，当前函数马上返回这个错误，局部变量照常析构。`parse_request` 里有六处可能失败，都是这样处理的。如果不写 `try`，也不看返回值，编译器会给出警告。

**找不到也是返回值。** `find` 返回 `std::optional<size_t>`，没有 C++ 的 `npos`。`value_or` 给出找不到时用的值：最后一个字段后面没有空格，就取到行尾。

**会丢信息的转换要写出来。** `status` 是 `int64_t`，放进 `int32_t` 可能丢掉高位，所以要写 `int32_t(status)`。漏写会报错：

```cpp narrow.kn
int32_t main() {
    int64_t status = 200;
    int32_t code = status;
    return code;
}
```

```bash
kernc narrow.kn -o narrow
```

```text
narrow.kn:3:20: error: cannot initialize a variable of type 'int32_t' with a value of type 'int64_t'; only conversions that keep every value happen implicitly, so write this one out: 'int32_t(...)'
    int32_t code = status;
                   ^~~~~~
```

反过来，`int32_t` 放进 `int64_t` 不会丢东西，不用写。两个不同类型的整数也不能直接相加或比较，要先转成同一种。

**构造对象用花括号。** `std::string{path}` 从一段 `string_view` 造一个字符串。声明变量时也是这样：`std::string s{path};`。没有 `std::string s(path);` 这种写法。变量必须有初始值，要零就写 `int32_t n{};`。

## 拆成模块

程序要长大了，把读一行的部分单独放。Kern 里一个目录就是一个模块，目录名就是模块名，也是命名空间的名字：

```text unchecked
logstat/
  main.kn          主程序
  log/             模块 log
    request.kn     读懂一行
    summary.kn     统计
```

把 `parse.kn` 里除了 `main` 以外的内容搬进 `logstat/log/request.kn`，再做两处改动。

第一，给别的模块要用的声明加上 `export`：

```cpp part=examples/logstat/log/request.kn
export struct Request {
    std::string path;
    int32_t status;
    int64_t bytes;
};

export enum class ParseError { missing_field, bad_number };
```

`next_field` 和 `parse_number` 不加，外面就看不见它们。同一个目录下的文件互相看得见，不用导入。声明的先后也没有关系，所以没有头文件，也不用提前声明。

第二，给三个函数加上 `constexpr`，这样编译时就能调用它们。`parse_request` 变成：

```cpp part=examples/logstat/log/request.kn
export constexpr std::expected<Request, ParseError> parse_request(std::string_view line) {
```

好处是可以把测试写在函数旁边，结果不对就编译不过：

```cpp part=examples/logstat/log/request.kn
static_assert(parse_request("GET /a.html 200 5120")->bytes == 5120);
static_assert(parse_request("GET /a.html 200").error() == ParseError::missing_field);
static_assert(parse_request("GET /a.html ok 5120").error() == ParseError::bad_number);
```

## 统计

`logstat/log/summary.kn` 里是一个类，记下每个页面的次数和字节数：

```cpp part=examples/logstat/log/summary.kn
import std;

export struct PathCount {
    std::string path;
    int64_t requests = 0;
    int64_t bytes = 0;
};

/// Counts the requests of each path.
export class Summary {
public:
    void add(const Request& request) {
        PathCount& count = counts_[request.path];
        count.path = request.path;
        count.requests += 1;
        count.bytes += request.bytes;
        if (request.status >= 400) {
            failed_ += 1;
        }
    }

    int64_t failed() const { return failed_; }

    /// The paths with the most requests, at most n of them.
    std::vector<PathCount> top(size_t n) const {
        std::vector<PathCount> all;
        for (const auto& [path, count] : counts_) {
            all.push_back(count);
        }
        std::sort(all, [](const PathCount& a, const PathCount& b) {
            return a.requests != b.requests ? a.requests > b.requests : a.path < b.path;
        });
        if (all.size() > n) {
            all.resize(n);
        }
        return all;
    }

private:
    std::unordered_map<std::string, PathCount> counts_;
    int64_t failed_ = 0;
};
```

大部分和 C++ 一样，要留意两处：

- **算法直接接受容器**：`std::sort(all, ...)`，不写 `all.begin(), all.end()`。
- **`counts_[...]` 返回的引用，下次插入后就失效了。** Kern 的 `unordered_map` 插入时可能移动已有的元素，C++ 的不会。这里拿到引用后马上用完，没有问题；如果要一直留着，就存键，不要存引用。

## 读文件

主程序 `logstat/main.kn`：

```cpp part=examples/logstat/main.kn
import std;
import log;

std::io_result<log::Summary> read_log(std::string_view path) {
    std::buffered_reader in{try std::file::open(path)};
    log::Summary summary;
    std::string line;
    for (int32_t number = 1; try in.read_line(line); number += 1) {
        std::expected<log::Request, log::ParseError> request = log::parse_request(line);
        if (request) {
            summary.add(*request);
        } else {
            std::println(std::stderr, "{}:{}: skipped: {}", path, number, line);
        }
    }
    return summary;
}

int32_t main(int32_t argc, const char** argv) {
    if (argc != 2) {
        std::println(std::stderr, "usage: logstat FILE");
        return 2;
    }
    std::io_result<log::Summary> summary = read_log(argv[1]);
    if (!summary) {
        std::println(std::stderr, "error: {}", summary.error());
        return 1;
    }
    for (const log::PathCount& count : summary->top(3)) {
        std::println("{:>4} {:>8}  {}", count.requests, count.bytes, count.path);
    }
    std::println("{} failed", summary->failed());
    return 0;
}
```

`std::io_result<T>` 是 `std::expected<T, std::io_error>`，标准库里读写文件的函数都返回它。打开文件和读每一行都可能失败，所以都写了 `try`。文件由 `in` 拥有，函数返回时自动关闭。

这里对两种错误的处理不同。文件打不开，后面都做不了，就用 `try` 交给 `main` 报告；某一行写得不对，跳过它继续，所以不用 `try`，自己判断。

`main` 里不能写 `try`，它没有调用者可以接收错误。

准备一份记录 `access.log`：

```text unchecked
GET / 200 1043
GET /style.css 200 5120
GET /docs/start 200 8210
GET / 200 1043
POST /login 403 87
GET /docs/start 200 8210
GET /missing 404 -
GET / 200 1043
GET /missing 404 312
```

编译时给出目录，不用列出文件，也不用写构建脚本。`kernc` 顺着 `import` 自己找：

<!-- before: cp -R "$EXAMPLES/logstat" . && cp logstat/access.log . -->
```bash
kernc logstat -o logstat.out
./logstat.out access.log
```

```text
access.log:7: skipped: GET /missing 404 -
   3     3129  /
   2    16420  /docs/start
   1       87  /login
2 failed
```

文件不存在时：

```bash
./logstat.out nothing.log
```

```text
error: cannot open 'nothing.log': No such file or directory
```

编译结果缓存在 `logstat/.kern/` 里，下次只重新编译受影响的模块。加 `-v` 可以看到每个模块有没有重新编译。

## 程序写错的时候

下标越界会让程序停下来，并说出位置：

```cpp month.kn
import std;

int32_t main() {
    std::vector<int32_t> days = {31, 28, 31};
    size_t month = 3;
    std::println("{}", days[month]);
    return 0;
}
```

```bash
kernc month.kn -o month
./month
```

```text
month.kn:6:28: std::vector: index 3 is out of range, the size is 3
```

这个检查总是开着，`-O2` 也不会去掉。整数除以零也会停下来。整数溢出则按补码回绕，不是未定义行为。

你自己的假设可以用 `std::assert(条件)` 写出来，它同样总是检查。放在很热的循环里嫌慢，就用 `std::debug_assert`，发布时加 `-fno-debug-assert` 关掉。

**Kern 不检查指针和引用的寿命。** 下面这些在 Kern 里和 C++ 里一样，是未定义行为，编译器大多不会提醒：

- 引用指向的对象已经没有了；
- `string_view` 指向的字符串已经改了或者析构了；
- 裸指针越界。

所以保存数据时用 `std::string`，像 `Request::path` 那样；`string_view` 只用来传参数和临时查看。在堆上放一个对象，用 `std::make_unique<T>(...)`，它在 `unique_ptr` 析构时释放。没有 `new`，也没有 `shared_ptr`。

要用调试器，编译时加 `-g`。要跑得快，加 `-O2`。

## 模板和约束

模板的写法和 C++20 一样。对类型的要求写成 concept，比如这个函数要求元素能比较大小：

```cpp largest.kn
import std;

template <std::totally_ordered T>
const T& largest(const std::vector<T>& values) {
    std::assert(!values.empty());
    size_t best = 0;
    for (size_t i = 1; i < values.size(); i += 1) {
        if (values[best] < values[i]) {
            best = i;
        }
    }
    return values[best];
}

struct Point {
    int32_t x;
    int32_t y;
};

int32_t main() {
    std::vector<int32_t> bytes = {1043, 5120, 87};
    std::println("{}", largest(bytes));
    std::vector<Point> points = {{1, 2}, {3, 4}};
    largest(points);
    return 0;
}
```

`Point` 没有定义怎么比较，错误指在调用的地方，不在模板里面，并说出缺什么：

```bash
kernc largest.kn -o largest
```

```text
largest.kn:24:5: error: the constraint of 'largest' is not satisfied: 'Point' does not satisfy 'totally_ordered', because 'Point' does not satisfy 'equality_comparable', because 'a == b' is not valid: operator '==' cannot be applied to 'Point' and 'Point': no 'operator==' is declared for them
    largest(points);
    ^~~~~~~~~~~~~~~
largest.kn:4:10: note: 'largest' is declared here
const T& largest(const std::vector<T>& values) {
         ^
```

给 `Point` 加一行 `auto operator<=>(const Point& other) const = default;`，就能按成员依次比较了。

## 调用 C 函数

Kern 不读 C 的头文件，要用的函数自己声明一次：

```cpp top.kn
import std;

extern "C" const char* getenv(const char* name);

int32_t main() {
    const char* top = getenv(c"LOGSTAT_TOP");
    if (top == nullptr) {
        std::println("LOGSTAT_TOP is not set");
    } else {
        std::println("LOGSTAT_TOP is {}", top);
    }
    return 0;
}
```

```bash
kernc top.kn -o top
./top
LOGSTAT_TOP=5 ./top
```

```text
LOGSTAT_TOP is not set
LOGSTAT_TOP is 5
```

`c"..."` 是给 C 用的字符串，末尾带 `\0`，类型是 `const char*`。普通的 `"..."` 是 `std::string_view`，不能直接传给 C 函数。

声明写错了，编译器查不出来，和在 C 里写错声明一样，要对着手册核对。

## 从 C++ 过来常改的地方

| C++ 里写 | Kern 里写 |
|---|---|
| `int`、`unsigned`、`long` | `int32_t`、`uint32_t`、`int64_t` |
| `std::string s(text);` | `std::string s{text};` |
| `int x;` | `int32_t x{};` |
| `if (v.size())`、`if (p)` | `if (!v.empty())`、`if (p != nullptr)` |
| `for (int i = 0; i < v.size(); i++)` | `for (size_t i = 0; i < v.size(); i++)` |
| `(int)x` | `int32_t(x)` |
| `std::sort(v.begin(), v.end())` | `std::sort(v)` |
| `s.find(c) != std::string::npos` | `s.find(c).has_value()`，或者 `s.contains(c)` |
| `std::map`、`std::set` | `std::flat_map`、`std::flat_set`；不需要顺序就用 `std::unordered_map` |
| `std::cout << x << "\n"` | `std::println("{}", x)` |
| `throw`、`catch` | 返回 `std::expected`，用 `try` 往上交 |
| `_mm_add_ps`、`vaddq_f32` 这类 SIMD 函数 | `import std.simd;`，`std::simd::vec<float, 4>` 直接用 `+` |
| `new T(...)` | `std::make_unique<T>(...)` |
| `#define N 10` | `constexpr int32_t N = 10;` |
| `#ifdef __APPLE__` | `if constexpr (std::target::os == std::os::macos)` |
| `Name(std::string s)` 允许隐式转换 | 要写 `implicit Name(std::string s)` |

左边的写法大多编译不过，报错会说出右边的写法。

## 接下来

- [examples/words.kn](../examples/words.kn)：统计一个文件里出现最多的词，一个文件就写完。
- [spec.md](spec.md)：完整的规则，每条都写了理由。开头的 §0.1 列出和 C++ 的所有不同。
- [ports/](../ports/)：四个从 C++ 移植过来的程序和库，可以看较大的 Kern 程序怎么写。
