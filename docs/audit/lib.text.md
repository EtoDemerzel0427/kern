# 标准库审计 3：`<bit>`、`<charconv>`、`<format>`、`<print>`、`string`、`string_view`

对照 N4950 第 22 章 [utilities] 的后半、第 23 章 [strings] 里 Kern 有的部分，2026-12-28。做法见 `docs/audit-plan.md`。

对照程序在 `test/audit/lib-text.kn`（Kern）和 `test/audit/Inputs/lib-text.cpp`（C++）。手动对照：

```bash
python3 utils/audit.py --kernc "build/bin/kernc --no-cache" --cxx "clang++ -std=c++23" test/audit/lib-text.kn
```

结果：48 个例子，Kern 和 clang 23 一致，或者不一致的地方标明了原因。另外用随机的操作对照了三项：`string` 的 16 种修改 40 万次、16 种查找 20 万轮，和 libc++ 的结果相同；`from_chars` 见 spec §4.5。`format` 做的时候已经用几万条随机格式和两家标准库对照过（spec §4.5），这次只查了接口。

类别：**同** = 和 C++ 一样；**异** = 有意不同，spec 里写明了；**无** = 还没实现；**不适用** = Kern 没有这个语言特性。

## 审计中改的

错误：

- **`s.reserve(size_t(0) - 1)` 会写坏内存**（string-too-long）。`count + 1` 绕回 0，分配到的是 0 个字节，而 `capacity()` 说放得下 2^63 个字符。`resize`、`string{n, c}` 同样。现在停止程序，报告调用处。
- **没有内存时继续往空指针上写**（string-no-memory）。`std::allocate` 不看 `malloc` 的结果；`string` 写的地方离空指针可以很远，不一定会崩溃。现在 `allocate` 自己停止程序。
- `std::to_string(int8_t(3))`、`int16_t` 报"有歧义"（string-to-string）。
- **多次 `format_to` 到同一个 `vector<char>` 是平方时间**：每次刚好扩到够用。现在翻倍。
- `vformat(f, make_format_args(a))` 要写成 `make_format_args(a).get()` 才行（format-vformat）；`make_format_args` 接受临时对象，存下来以后再用就是悬空的（format-temporaries）。
- `const char* p = "x";` 的报错本来有一句"写 `c"..."`"，被前面的分支挡住了，从来没有出现过。

慢的：

- `find` 一个位置一个位置地比较，在长串里找一个字符或一小段，执行的指令是 libc++ 的 17 倍。现在用 `memchr`，一样多。

新加的：

- **`from_chars`**，整数和浮点数。以前标准库里没有办法把文字变成数。
- `string`：`replace`、`assign`、`append(n, c)`、`insert(pos, n, c)`、按位置指针的 `insert`、`erase`、`replace`、`shrink_to_fit`、`resize_and_overwrite`、右值上的 `substr`、`std::erase`、`std::erase_if`、从两个指针或指针加个数构造、`'c' + s` 和右边是右值的 `+`、浮点数的 `to_string`。
- `string` 和 `string_view`：`rfind(string_view)`、`find_first_of`、`find_last_of`、`find_first_not_of`、`find_last_not_of`、`starts_with(char)`、`ends_with(char)`。
- C++ 有、Kern 不要的名字，报错里说写什么（text-other-names）；`string` 传给 `const char*` 时说写 `.c_str()`。

## 有意和 C++ 不同的

- **查找返回 `optional`**，没有 `npos`（string-find）。
- **`[]` 总是检查，`s[s.size()]` 越界**（string-index-end），没有 `at`。
- **取一段总是写 `substr`**，没有"串、位置、个数"和"指针、个数"的那些重载（§4.5 说了原因）。
- `string_view` 隐式转成 `string`（string-from-view），`s + v` 也行。
- 字符不是数，`s += 100`、`s = 65` 不行，C++ 接受（string-char）；`popcount('a')`、`to_chars` 一个 `char` 也不行。
- 字符串字面量知道自己的长度，`"ab\0cd"` 是 5 个字符（string-literal-zero）。
- `to_string(1.5)` 是 `1.5`，C++26 的规则（string-to-string）。
- 只有一种文字，`char` 的 UTF-8：没有 `basic_string`、`wstring`、`u8string`，没有 `char_traits`、分配器、locale。
- 没有异常：`length_error`、`out_of_range`、`format_error` 的地方停止程序，格式串写在代码里时是编译错误。formatter 里写 `ctx.error(...)`。
- `formattable<T>` 只有一个参数。只有一种 `format_context`，所以 `format` 的参数写成 `std::format_context&` 的 formatter 也能用在 `vector<T>` 里，C++ 里要写成模板。
- `from_chars`、`to_chars` 的浮点数和 `format` 在编译期也能用。

## 比 C++ 弱的地方

- **没有读标准输入的函数**：没有 `cin`、`getline`。C++ 的在 [iostreams]，不在这一块，但是写程序会碰到。
- 从范围构造 `string`、`append_range`、`rbegin` 在审容器时加了（`docs/audit/lib.containers.md`）；`cbegin` 不加，写 `std::as_const(s).begin()`。
- 没有 `copy`、`max_size`、`"..."s`、`"..."sv`。
- `s += {'a', 'b'}` 不行，花括号不能做实参（§3.2）。
- 没有内存时停止程序，但是没有消息。
- `println("{}", x)` 的 `x` 不能格式化时，主要的一句是"没有合适的重载"，原因在 note 里；`format` 的直接说原因。

## 逐条

| 条目 | 规则 | 类别 | 例子和说明 |
|---|---|---|---|
| [bit.cast]、[bit.byteswap] | `bit_cast`、`byteswap` | 同 | bit-cast、bit-errors |
| [bit.pow.two]、[bit.rotate]、[bit.count]、[bit.endian] | | 同；`bit_ceil` 放不下时停止程序，C++ 是 UB | bit-counts、bit-errors |
| [charconv.syn] | `chars_format`、结果类型 | 同，加 C++26 的 `operator bool` | |
| [charconv.to.chars] | `to_chars` | 同，没有 `char` 的 | to-chars；和两家标准库的核对见 spec §4.5 |
| [charconv.from.chars] | `from_chars` | 同 | from-chars-integers、from-chars-floating、from-chars-too-large：libc++ 超出范围时改了值，和标准不符 |
| [format.string.general]、[format.string.std] | 格式串 | 同 | format-arguments、format-integers、format-text、format-floating、format-pointers、format-string-errors |
| [format.string.escaped] | `?` | 同 | format-text |
| [format.fmt.string] | `format_string` | 同 | format-types |
| [format.functions] | `format`、`format_to`、`format_to_n`、`formatted_size`、`vformat` | 同，没有 `wchar_t` 和 locale 的 | format-to、format-vformat |
| [format.formatter.spec]、[formatter.requirements] | `formatter` | 同 | format-user、format-types |
| [format.formattable] | `formattable` | 异，一个参数 | |
| [format.parse.ctx]、[format.context] | | 同，报错用 `ctx.error` | spec §4.5 |
| [format.range]、[format.tuple] | 范围、`pair`、`tuple`、`range_formatter` | 同 | format-ranges、format-range-formatter |
| [format.arg]、[format.arg.store] | `format_arg`、`make_format_args` | 同；`visit` 看到的整数总是 64 位 | format-vformat、format-temporaries |
| [format.error] | `format_error` | 不适用 | text-other-names |
| [print.fun] | `print`、`println` | 同，`stdout`、`stderr` 是 std 自己的，没有 `FILE*` 和 `vprint_unicode` | format-arguments；`test/codegen/run-print.kn` |
| [char.traits] | `char_traits` | 不适用 | |
| [string.view.cons] | 构造 | 同，没有从范围的 | view、string-parts-made、view-errors |
| [string.view.access]、[string.view.modifiers]、[string.view.ops] | | 同，`compare`、`copy`、成员 `swap` 没有 | view |
| [string.view.find] | 查找 | 异，`optional` | string-find |
| [string.view.comparison]、[string.view.hash] | | 同 | string-compare、string-hash |
| [string.view.literals]、[basic.string.literals] | `sv`、`s` | 无 | 字面量本来就是 `string_view` |
| [string.require] | 长度的限制 | 同，停止程序 | string-too-long |
| [string.cons] | 构造、赋值 | 同，除了上面说的重载 | string-made、string-made-braces、string-parts-made、string-from-view、string-errors |
| [string.iterators]、[string.capacity]、[string.access] | | 同，下标检查 | string-access、string-made、string-index-end |
| [string.append]、[string.op.append]、[string.assign]、[string.insert]、[string.erase]、[string.replace] | 修改 | 同，除了上面说的重载 | string-append、string-assign、string-insert、string-erase、string-replace、string-char |
| [string.swap]、[string.copy] | | 同；`copy` 无 | |
| [string.find]、[string.substr]、[string.compare]、[string.starts.with]、[string.ends.with]、[string.contains] | | 查找异，`compare` 异，其余同 | string-find、string-substr、string-ask |
| [string.op.plus]、[string.cmp] | `+`、比较 | 同 | string-append、string-compare |
| [string.io] | `<<`、`>>`、`getline` | 无 | |
| [string.erasure] | `erase`、`erase_if` | 同 | string-erase |
| [string.conversions] | `to_string`、`stoi` 等 | 异 | string-to-string、text-other-names |
| [basic.string.hash] | `hash` | 同 | string-hash |
| [c.strings] | `strlen`、`memcpy` 等 | 异 | 要用时自己写 `extern "C"` 声明（§12） |
