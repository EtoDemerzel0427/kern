# [lex] 审计

对照 N4950 的第 5 章 [lex]（词法），2026-12-21。做法见 `docs/audit-plan.md`。这是按标准顺序审核心语言的第一块。

对照程序在 `test/audit/lex.kn`（Kern）和 `test/audit/Inputs/lex.cpp`（C++）。词法分析器自己的测试在 `test/lex/`。手动对照：

```bash
python3 utils/audit.py --kernc "build/bin/kernc --no-cache" --cxx "clang++ -std=c++23" test/audit/lex.kn
```

结果：49 个例子，Kern 和 clang 23 一致，或者不一致的地方标明了原因。为了能对照续行的例子，`utils/audit.py` 加了 `// expect-error@-1:`，把期望的错误放在别的行上：以 `\` 结尾的行后面不能再写注释。

类别：**同** = 和 C++ 一样；**异** = 有意不同，spec 里写明了；**无** = 还没实现；**不适用** = Kern 没有这个语言特性。

## 审计中改的

**同一段文字，Kern 和 C++ 读出不同的意思**（最要紧的一类，都改成报错）：

- `"\01"`：C++ 里是一个字符 `\x01`（八进制转义），Kern 以前读成 `\0` 后面跟着 `1`。现在报错；`\101`、`\o{...}` 也报错，Kern 没有八进制转义。
- `// 注释 \`：C++ 把下一行接上来，也当成注释；Kern 以前照常编译下一行。现在报错。

**C++ 合法、Kern 以前不支持、补上了的：**

- 文件开头的 UTF-8 BOM，以前报"非 ASCII 字符"，现在忽略。
- 单独的 CR 也结束 `//` 注释，以前注释一直到下一个 LF，把后面的代码也吞掉。
- 简单转义 `\a`、`\b`、`\f`、`\v`、`\?`。
- 通用字符名 `\uHHHH`、`\UHHHHHHHH`、`\u{H...}`，写成 UTF-8；代理码点、超过 U+10FFFF 的报错；字符字面量里超出 ASCII 的报错，和 C++23 一样。
- 十六进制浮点数 `0x1.8p3`（C++17），以前报"整数字面量太大"。顺带把三处各自去掉后缀 `f` 的代码合成 `FloatLiteral::getDigits()`：原来的写法会把十六进制数字里的 `f` 也去掉。

**以前不报错、现在报错的：**

- 浮点字面量超出类型的范围（`1e999`、`1e39f`），以前悄悄得到无穷大。标准说不合法；clang、gcc 只警告，标为 clang-differs。
- `and`、`or`、`not` 等替代记号，以前是普通名字：`int32_t and = 1;` 能编译，C++ 里不行。现在和 C++ 一样是保留字。用作运算符时报一条错，然后当作对应的运算符继续，不连带报错；用在名字的位置时当名字继续。
- `alignas`、`asm`、`thread_local`、`co_await`、`co_return`、`co_yield` 以前是普通名字，现在保留，报错说明 Kern 还没有。

**以前报错、但没说清原因的**（每处现在只报一条错，说明原因）：

- 双字符组 `<%` `%>` `<:` `:>`；`<::` 照 C++ 的规则是 `<` 和 `::`。
- 行末的 `\`（续行）。
- 相邻的字符串字面量 `"a" "b"`。
- 编码前缀 `u8"..."`、`u"..."`、`U'a'`、`L"..."`，原始字符串 `R"(...)"`：前缀和字面量合成一个记号，原始字符串按它的规则找到结尾，后面不再连带报错。
- 用户定义字面量 `"abc"s`、`'a'_c`。
- `\N{...}`、位数不对的 `\u`。
- 名字里的 `$`（clang、gcc 允许，标准不允许）。
- `10u` 以前多报一条"整数太大"，`'ab'` 以前多报一条，都去掉了。
- Kern 的关键字用作名字（`int32_t import = 0;`），以前报"需要变量名"、"需要表达式"，现在说明它是 Kern 的关键字。
- 以 `::` 开头的名字（`::f()`），以前报"需要表达式"，现在说明这还没有实现。这属于后面的 [expr.prim.id.qual]，spec §7.1 记为还没有的。

## 规则表

| 条款 | 规则 | 类别 | 例子 / spec |
|---|---|---|---|
| [lex.separate] | 翻译单元、分开编译 | 异 | 模块代替头文件（§2） |
| [lex.phases]/1 | 源文件是 UTF-8；CR LF、单独的 CR 是换行 | 同 | `test/lex/line-endings.kn`。只用单独的 CR 换行的文件（旧的 Mac OS），报错的行号不对：行号按 LF 数。审计中修了 `//` 注释到单独的 CR 为止 |
| [lex.phases]/2 | 开头的 BOM 删掉 | 同 | `test/lex/byte-order-mark.kn` |
| [lex.phases]/2 | 行末的 `\` 接行 | 异 | phases2-splice-comment、phases2-splice-code（§1） |
| [lex.phases]/3 | 注释换成一个空格 | 同 | comment-markers-inside |
| [lex.phases]/4 | 预处理 | 不适用 | 没有预处理器（§2.5） |
| [lex.phases]/5、6 | 相邻字符串字面量拼接 | 异 | phases6-concatenation（§1） |
| [lex.phases]/7～9 | 记号、翻译、实例化、链接 | 同 | 模块和链接见 §2 |
| [lex.charset]/1、2 | 翻译字符集、通用字符名 `\u` `\U` `\u{}` | 同 | charset-ucn |
| [lex.charset]/3 | `\N{名字}` | 无 | charset-named（§1） |
| [lex.charset]/6 | 通用字符名不能是代理码点、不能超过 U+10FFFF | 同 | charset-surrogate、charset-too-large |
| [lex.charset] | 基本字符集之外的字符只能出现在字面量、注释里 | 同 | 标识符见 [lex.name] |
| [lex.pptoken]/3 | 最长匹配 | 同 | pptoken-maximal-munch、pptoken-munch-ok |
| [lex.pptoken]/3.1 | 原始字符串 | 无 | string-raw |
| [lex.pptoken]/3.2 | `<::` 是 `<` 和 `::` | 同 | 词法上相同（`test/lex/cxx-spellings.kn`）；以 `::` 开头的名字还没有，pptoken-less-colons |
| [lex.pptoken]/3.3、4 | `<` 后面的头文件名，`import`、`module` 指令 | 不适用 | 没有预处理器 |
| [lex.digraph] | 双字符组、替代记号 | 异 | digraph-alternative-tokens、digraph-punctuators（§1） |
| [lex.key]/2 | 替代记号是保留字 | 同 | digraph-reserved |
| [lex.token] | 五种记号；空白分隔 | 同 | |
| [lex.comment] | `/* */` 不嵌套 | 异 | comment-nesting（§1） |
| [lex.comment] | 一种注释里的另一种注释符没有意义 | 同 | comment-markers-inside |
| [lex.header] | 头文件名 | 不适用 | 没有 `#include` |
| [lex.ppnumber] | 预处理数 | 异 | ppnumber-hex-e：Kern 没有预处理数，`0x1e+1` 是三个记号（§1） |
| [lex.name]/1 | 标识符可以用 ASCII 以外的字母 | 异 | name-non-ascii（§1） |
| [lex.name]/1 | `$` 不在标识符里 | 同 | name-dollar（clang 默认允许，clang-differs） |
| [lex.name]/2 | `final`、`override`、`module` 只在特定位置有特殊意义 | 同 | name-contextual |
| [lex.name]/2 | `import` 也是 | 异 | name-import：Kern 的关键字（§1、§2） |
| [lex.name]/3 | 含 `__` 或以 `_大写` 开头的名字保留给实现 | 同 | 不要求诊断，Kern 也不报 |
| [lex.key]/1 | 关键字表 | 异 | key-thread-local（同）、key-implicit（异）；删掉的、还没有的、新增的见 §1 |
| [lex.operators] | 运算符和标点 | 同 | `.*`、`->*` 随成员指针，Kern 没有（不适用）；`#`、`##` 不适用 |
| [lex.icon] | 十进制、十六进制、二进制、分隔符 | 同 | icon-forms、icon-largest |
| [lex.icon] | 八进制 | 异 | icon-octal（§1） |
| [lex.icon]/3 | 后缀；类型由值决定 | 异 | icon-suffix、icon-type-from-value：类型由上下文决定（§1） |
| [lex.icon]/4 | 太大的整数字面量 | 同 | icon-too-large |
| [lex.ccon] | 简单转义、`\x`、`\x{}`、`\0` | 同 | ccon-simple-escapes、ccon-hex |
| [lex.ccon]/8 | `\x` 吃掉后面所有的十六进制数字 | 同 | ccon-hex-out-of-range：两边都拒绝 `"\x41BC"`，Kern 的报错提示写 `\x{}`（§1） |
| [lex.ccon]/8 | 八进制转义 | 异 | ccon-octal、ccon-zero-then-digit（§1） |
| [lex.ccon]/2 | 多字符字面量 `'ab'` | 异 | ccon-multichar：C++ 是有条件支持的 `int`，Kern 报错（§1） |
| [lex.ccon]/3 | 普通字符字面量只能是一个编码单元 | 同 | ccon-non-ascii |
| [lex.ccon]、[lex.string] | 编码前缀 `u8` `u` `U` `L` | 异 | ccon-prefix、string-u8、string-wide（§1、§4.1） |
| [lex.fcon] | 十进制浮点数、指数、`f` 后缀 | 同 | fcon-forms |
| [lex.fcon] | 十六进制浮点数 | 同 | fcon-hex、fcon-hex-needs-exponent |
| [lex.fcon]/2 | `l` 后缀（`long double`） | 异 | fcon-long-double（§4.1） |
| [lex.fcon]/3 | 超出范围不合法 | 同 | fcon-overflow、fcon-overflow-float（clang、gcc 只警告，clang-differs）；fcon-underflow |
| [lex.string] | 转义、UTF-8 文字 | 同 | string-escapes；类型是 `std::string_view`（§1） |
| [lex.string]/4 | 原始字符串 | 无 | string-raw |
| [lex.bool]、[lex.nullptr] | `true`、`false`、`nullptr` | 同 | bool-nullptr |
| [lex.ext] | 用户定义字面量 | 无 | ext-user-defined |

## 实现之间不一致的

- [lex.fcon]/3：`1e999` 超出 `double` 的范围，标准说不合法，clang 23 和 gcc 16 都只警告，得到无穷大。Kern 报错。
- [lex.name]：clang 默认允许名字里有 `$`，标准不允许。Kern 报错。
