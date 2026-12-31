# [cpp] 审计：代替预处理器的写法

对照 N4950 第 15 章 [cpp]，2026-12-26。做法见 `docs/audit-plan.md`。这一章审完，核心语言（[lex] 到 [cpp]）全部审完。

Kern 没有预处理器（§2.5）。要审两件事：写了指令时的报错，以及 spec 里列出的替代写法是不是真的能用。

对照程序在 `test/audit/cpp.kn`（Kern）和 `test/audit/Inputs/cpp.cpp`（C++）。手动对照：

```bash
python3 utils/audit.py --kernc "build/bin/kernc --no-cache" --cxx "clang++ -std=c++23" test/audit/cpp.kn
```

结果：13 个例子，Kern 和 clang 23 一致，或者不一致的地方标明了原因。

类别：**同** = 和 C++ 一样；**异** = 有意不同，spec 里写明了；**无** = 还没实现；**不适用** = Kern 没有这个语言特性。

## 审计中改的

- **`std::target` 和 `assert` 以前只写在 spec 里，没有实现。** 现在都有了（§2.5，cond-target、assert-\*）。
  - spec 原来写的是"内建的 `assert(cond)`"，改成了标准库里的普通函数 `std::assert`：不用多一个关键字，能写进命名空间，和 `std::panic` 放在一起。条件的原文由 `__builtin_argument_text` 给出，宏能打印的它也能打印。
- **每条指令只报一次，并且说出 Kern 的写法**（pre1-directives、include、cond、error）。以前 `#` 报一次，后面的内容当成代码又报一串；多行的宏每行都报。
- `__FILE__`、`__LINE__`、`__DATE__`、`__APPLE__`、`NDEBUG`、`assert` 这些名字，报错里说出对应的写法（predefined、assert-bool）。

## 有意和 C++ 不同的

- 没有指令和宏（§2.5）。
- **`std::assert` 总是检查**，没有 `NDEBUG`；能关掉的是 `std::debug_assert`。
- 条件必须是 `bool`（§7.1）：`assert(p)` 写成 `std::assert(p != nullptr)`；`assert(p && "说明")` 写成第二个参数（assert-bool）。
- **没有 `__DATE__`、`__TIME__`**：同样的代码编译出同样的程序，缓存才说得通。

## 比 C++ 弱的地方

- `if constexpr` 只能写在函数里，没选中的分支里名字和类型也要对。按平台换掉整个声明、换一组成员，现在做不到。
- 没有 X-macro 的替代品，要等反射。
- 只能编译给自己所在的机器，所以 `std::target` 也只有这一种答案。

## 逐条

| 条目 | 规则 | 类别 | 例子和说明 |
|---|---|---|---|
| [cpp.pre] | 指令从一行开头的 `#`（或 `%:`）到行尾，`\` 接下一行 | 异 | pre1-directives |
| [cpp.cond] | `#if`、`#ifdef`、`defined`、`__has_include` | 异 | cond、cond-target：`if constexpr` 加 `std::target` |
| [cpp.include] | `#include` | 异 | include、include-c-function：`import`，C 函数自己声明 |
| [cpp.module]、[cpp.import] | `module`、`import` 指令 | 异 | `import` 是普通的声明，见 `module.md` |
| [cpp.replace] | 宏、`#`、`##`、`__VA_ARGS__` | 异 | replace-value：`constexpr`、模板、别名；`#` 的一个用处见 `std::assert`；`##` 没有对应的写法 |
| [cpp.line]、[cpp.error]、[cpp.null] | `#line`、`#error`、`#warning`、`#` | 异 | error、error-static-assert、pre1-directives |
| [cpp.pragma]、[cpp.pragma.op] | `#pragma`、`_Pragma` | 异 | pre1-directives、error |
| [cpp.predefined] | `__FILE__`、`__LINE__`、`__cplusplus` 这些 | 异 | predefined：`std::source_location`（§10） |
| [assertions.assert] | `assert` | 异 | assert-\*：不成立时停止程序、在常量表达式里能用，都和 C++ 一样；不会关掉 |
