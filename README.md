# Kern

去掉历史包袱的 C++，基于 LLVM 的个人编译器项目。语言规范见 [docs/spec.md](docs/spec.md)。

## 依赖

- LLVM 23（`brew install llvm`）
- CMake ≥ 3.20、Ninja
- lit：装在项目自己的虚拟环境里

```bash
python3 -m venv .venv && .venv/bin/pip install lit
```

## 构建与测试

```bash
cmake -G Ninja -S . -B build
```

```bash
ninja -C build check-kern
```

LLVM 不在 Homebrew 默认路径时，配置时加上 `-DLLVM_DIR=<prefix>/lib/cmake/llvm`。

## 目录

| 目录 | 内容 |
|---|---|
| `docs/` | 语言规范、`cpp-pain-log.md` |
| `src/basic/` | 各阶段共用的基础设施：报错（`DiagnosticEngine`）、token 种类表 |
| `src/lex/` | 词法分析器 |
| `src/ast/` | 语法树节点（`Decl`、`Stmt`、`Expr`、`TypeRepr`）、分配节点的 `ASTContext`、打印语法树的 `ASTDumper` |
| `src/parse/` | 语法分析器：手写的递归下降，把 token 数组变成语法树 |
| `src/driver/` | `kernc` 命令行入口。`kernc --dump-tokens file.kn` 打印 token 流，`kernc --dump-ast file.kn` 打印语法树 |
| `test/` | lit 测试，每个测试是一个 `.kn` 文件，用 `// RUN:` 和 `// CHECK:` 写在注释里 |

## 约定

- 编译器本身用 C++20 编写，和 LLVM 一样不用异常和 RTTI（`-fno-exceptions -fno-rtti`）。
- 每个功能都要配 lit 测试，包括报错信息。
