# Learning Kern

[中文](tutorial.md)

In this tutorial you write a small program, `logstat`. It reads the access log of a website and counts how often each page was requested. On the way you use most of what everyday Kern consists of.

You should know some C++. Classes, templates, references and destructors work in Kern as they do there, so they are not explained from the start; the text stops only where Kern is different.

The tests of the compiler run the code on this page and compare what it prints. The finished program is in [examples/logstat](../examples/logstat/).

## Getting ready

Install `kernc` as the [README](../README.md#install) says. Homebrew puts it in your `PATH`; if you unpacked the package yourself, run this in its directory:

```bash unchecked
export PATH="$PWD/bin:$PATH"
```

Then create a file `hello.kn` in an empty directory:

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

Kern has no `#include`. `import std;` brings in the whole standard library, which is compiled the first time you use it and comes from a cache after that. Integer types say how wide they are. There is no `int`, so `main` returns an `int32_t`.

`println` takes the format strings of C++23. They are checked while compiling: if the braces do not match the arguments, the program does not compile.

## Reading one line

Each line of the log has a method, a path, a status and a number of bytes, with a space between them:

```text unchecked
GET /style.css 200 5120
```

The first job is to take a line apart. A line may be wrong, so this can fail, and the return type has to say so. Create `parse.kn`:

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

**An error is a return value.** Kern has no exceptions. A function that can fail returns a `std::expected<T, E>`, which holds either the result, a `T`, or the error, an `E`. When it succeeds it returns the result as usual; when it fails it returns `std::unexpected(error)`.

**`try` hands the error to the caller.** `try next_field(line)` gives you the result. If there is an error instead, the current function returns that error at once, and its local variables are destroyed as usual. Six things can fail in `parse_request`, and all six are handled this way. If you leave out `try` and ignore what the function returns, the compiler warns you.

**"Not found" is a return value too.** `find` returns a `std::optional<size_t>`; there is no `npos`. `value_or` says what to use when nothing was found. Here that is the end of the line, because no space follows the last field.

**A conversion that can lose something has to be written.** `status` is an `int64_t`, and an `int32_t` may not hold it, so the code says `int32_t(status)`. Without that you get an error:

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

The other direction, from `int32_t` to `int64_t`, loses nothing and needs no conversion. You also cannot add or compare integers of two different types; convert one of them first.

**Objects are made with braces.** `std::string{path}` makes a string from a `string_view`. Variables are declared the same way: `std::string s{path};`. The form `std::string s(path);` does not exist. Every variable needs an initial value; for zero, write `int32_t n{};`.

## Splitting it into modules

The program is about to grow, so the part that reads a line gets a place of its own. In Kern a directory is a module. Its name is the name of the module and of the namespace:

```text unchecked
logstat/
  main.kn          the main program
  log/             the module log
    request.kn     reads one line
    summary.kn     counts
```

Move everything in `parse.kn` except `main` to `logstat/log/request.kn`, and change two things.

First, put `export` in front of what other modules need:

```cpp part=examples/logstat/log/request.kn
export struct Request {
    std::string path;
    int32_t status;
    int64_t bytes;
};

export enum class ParseError { missing_field, bad_number };
```

`next_field` and `parse_number` stay without it, so other modules cannot see them. Files in the same directory see each other without an import. The order of declarations does not matter either, so there are no header files and no forward declarations.

Second, make the three functions `constexpr`, so that they can be called while compiling. `parse_request` becomes:

```cpp part=examples/logstat/log/request.kn
export constexpr std::expected<Request, ParseError> parse_request(std::string_view line) {
```

Now you can write tests next to the functions. If a result is wrong, the program does not compile:

```cpp part=examples/logstat/log/request.kn
static_assert(parse_request("GET /a.html 200 5120")->bytes == 5120);
static_assert(parse_request("GET /a.html 200").error() == ParseError::missing_field);
static_assert(parse_request("GET /a.html ok 5120").error() == ParseError::bad_number);
```

## Counting

`logstat/log/summary.kn` has a class that keeps the number of requests and bytes for each page:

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

Most of this is ordinary C++. Two things are different:

- **Algorithms take the container itself**: `std::sort(all, ...)`, not `all.begin(), all.end()`.
- **The reference that `counts_[...]` returns is no longer valid after the next insertion.** An insertion can move the elements of Kern's `unordered_map`, which it never does in C++. Here the reference is used at once, so all is well. If you need to remember an element for longer, keep its key, not a reference.

## Reading a file

The main program is `logstat/main.kn`:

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

`std::io_result<T>` is a `std::expected<T, std::io_error>`. The functions of the standard library that read and write files return it. Opening the file can fail, and so can reading each line, so both have a `try`. The file belongs to `in` and is closed when the function returns.

The two kinds of errors are treated differently. If the file cannot be opened, there is nothing left to do, so `try` passes the error on and `main` reports it. If one line is wrong, the program skips it and goes on, so the code looks at the result itself and has no `try`.

`main` cannot use `try`, because it has no caller that could take the error.

Create a log, `access.log`:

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

To compile, name the directory. You do not list the files, and there is no build script: `kernc` follows the imports.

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

If the file does not exist:

```bash
./logstat.out nothing.log
```

```text
error: cannot open 'nothing.log': No such file or directory
```

What was compiled is kept in `logstat/.kern/`, and next time only the modules that a change affects are compiled again. With `-v`, `kernc` tells you which ones those are.

## When the program is wrong

An index out of range stops the program and says where it happened:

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

This check is always on; `-O2` does not remove it. Dividing an integer by zero also stops the program. An integer that overflows wraps around, which is not undefined behavior in Kern.

Write down what you assume with `std::assert(condition)`, which is always checked too. If a check is too slow for a hot loop, use `std::debug_assert`, and leave those checks out of a release with `-fno-debug-assert`.

**Kern does not check how long pointers and references stay valid.** The following are undefined behavior, as in C++, and the compiler mostly does not warn you:

- using a reference to an object that no longer exists;
- using a `string_view` after its string has changed or been destroyed;
- going past the end of what a raw pointer points to.

So store text in a `std::string`, as `Request::path` does, and use `string_view` for parameters and for a quick look at a part of a string. To put an object on the heap, use `std::make_unique<T>(...)`; it is freed when the `unique_ptr` is destroyed. There is no `new`, and no `shared_ptr`.

Compile with `-g` to use a debugger, and with `-O2` for speed.

## Templates and constraints

Templates are written as in C++20. A concept says what a type has to offer. This function needs elements that can be compared:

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

Nobody has said how to compare two `Point`s. The error points at the call, not into the template, and says what is missing:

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

Add the line `auto operator<=>(const Point& other) const = default;` to `Point`, and points are compared member by member.

## Calling C functions

Kern does not read C headers. You declare the functions you need yourself:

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

`c"..."` is a string for C: it ends in a `\0`, and its type is `const char*`. An ordinary `"..."` is a `std::string_view` and cannot be passed to a C function.

The compiler cannot tell whether your declaration is right, so check it against the manual of the function.

## Coming from C++

| In C++ | In Kern |
|---|---|
| `int`, `unsigned`, `long` | `int32_t`, `uint32_t`, `int64_t` |
| `std::string s(text);` | `std::string s{text};` |
| `int x;` | `int32_t x{};` |
| `if (v.size())`, `if (p)` | `if (!v.empty())`, `if (p != nullptr)` |
| `for (int i = 0; i < v.size(); i++)` | `for (size_t i = 0; i < v.size(); i++)` |
| `(int)x` | `int32_t(x)` |
| `std::sort(v.begin(), v.end())` | `std::sort(v)` |
| `s.find(c) != std::string::npos` | `s.find(c).has_value()`, or `s.contains(c)` |
| `std::map`, `std::set` | `std::flat_map`, `std::flat_set`, or `std::unordered_map` if the order does not matter |
| `std::cout << x << "\n"` | `std::println("{}", x)` |
| `throw`, `catch` | return a `std::expected`, and pass errors on with `try` |
| SIMD intrinsics such as `_mm_add_ps`, `vaddq_f32` | `import std.simd;`, and `+` on a `std::simd::vec<float, 4>` |
| `new T(...)` | `std::make_unique<T>(...)` |
| `#define N 10` | `constexpr int32_t N = 10;` |
| `#ifdef __APPLE__` | `if constexpr (std::target::os == std::os::macos)` |
| `Name(std::string s)`, which converts implicitly | `implicit Name(std::string s)` |

Most of what is on the left does not compile, and the error tells you what to write instead.

## Where to go next

- [examples/words.kn](../examples/words.kn) prints the most frequent words of a file, all in one source file.
- [spec.md](spec.md) has all the rules with the reasons for them, in Chinese. The list of every difference from C++ is its §0.1.
- [ports/](../ports/) has four programs and libraries ported from C++, to see what larger Kern programs look like.
