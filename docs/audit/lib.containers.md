# 标准库审计 4：容器

对照 N4950 第 24 章 [containers] 里 Kern 有的部分：`vector`、`array`、`span`、`unordered_map`、`unordered_set`、`flat_map`、`flat_set` 和它们的 multi 版本，加上 `initializer_list` 和 `reverse_iterator`，2026-12-28。做法见 `docs/audit-plan.md`。

对照程序在 `test/audit/lib-containers.kn`（Kern）和 `test/audit/Inputs/lib-containers.cpp`（C++）。手动对照：

```bash
python3 utils/audit.py --kernc "build/bin/kernc --no-cache" --cxx "clang++ -std=c++23" test/audit/lib-containers.kn
```

结果：55 个例子，Kern 和 clang 23 一致，或者不一致的地方标明了原因。另外随机改 `vector` 42000 次、改三种哈希表 108000 次，很多次的实参就是容器自己的元素，和 libc++ 的结果相同（`test/codegen/run-std-container-edits.kn`），在 `libgmalloc` 和 `leaks` 下也没有问题。

类别：**同** = 和 C++ 一样；**异** = 有意不同，spec 里写明了；**无** = 还没实现；**不适用** = Kern 没有这个语言特性。

## 审计中改的

错误：

- **`m[m[3]] = 1` 在表扩容时读已经释放的内存**（table-own-entries）。键是对表里某个值的引用，表先扩容，再用键造新元素。`m.try_emplace(k, m.at(j))` 同样。现在先分配新表，把新元素直接造在里面，再搬旧元素，和 `vector` 一样，也没有多一次移动。
- **`m.erase(m.end())` 往表外面写**（table-erase-end）。`m.erase(m.find(k))` 而 `k` 不在时就是这样。现在停止程序，报告调用处。C++ 里是 UB。
- **`m.reserve(很大的数)` 乘法绕回去**，得到一张很小的表，不报错（table-too-long）。`vector` 的同类情况原来停止程序但不说原因，现在有消息。
- **有状态的 hash 丢了**：赋值、移动、交换表时 hash 对象留在原地，之后就找不到元素；而且没有构造函数能给出这个对象（table-hash-object）。
- `flat_map`、`flat_set` 的 `erase(end())` 报错指向库里面，现在指向调用处。

编译器的错误，都是写这些成员时碰到的：

- `T x{args...};` 的 `T` 是标量时报错，包是空的时候编译器崩溃（`test/codegen/run-literal-overloads.kn`）。
- `v.insert(pos, 3, v[0])` 报"字面量不能转成 `size_t`"：字面量的类型是照所有重载定的，包括其他实参明显不合适的那些。规则改了，见 spec §6。
- `std::erase_if(v, 写错的函数)` 报"`vector` 不能传给 `std::string&`"：模板都排除以后只剩 `string` 的那个，就怪到它头上。现在说 `vector` 那个模板为什么不行。`m[k]` 的几个重载因为同一个原因不能用时，原因直接写在错误里。
- `std::vector<int32_t> v{1, 2, 3};` 原来说"没有接受 3 个参数的构造函数"，现在说元素要写成 `= {...}` 或 `{{...}}`。`std::greater<int32_t>` 说明它不是模板。

慢的：

- 拷贝哈希表原来是逐个重新插入，现在元素留在原位，控制字节整块拷贝：放 100 万个再拷贝两次，总共少执行一半的指令。
- `string` 键的表用字面量或 `string_view` 查找不再造 `string`。
- 改了扩容的次序以后，整数键的插入少执行四分之一的指令，`m[k] += 1` 和查找不变。

新加的：

- `vector`：`append_range`、`insert_range`、`assign_range`、`{std::from_range, r}`、`{first, last}`、`insert(pos, n, v)`、`insert(pos, first, last)`、`emplace`、`assign(n, v)`、`std::erase`、`std::erase_if`。`string` 有前两样里的 `append_range` 和 `from_range`。
- `rbegin`/`rend`：所有有顺序的容器，还有 `std::reverse_iterator`。
- `unordered_map`、`unordered_set`：给出 hash 对象的构造、`hash_function`、`insert_range`、从范围构造、`std::erase_if`、用别的类型查找，迭代器有默认构造、后置 `++`、成员类型，`iterator` 能转成 `const_iterator`。
- `span{first, last}`、`as_bytes`、`as_writable_bytes`。
- C++ 有、Kern 没有的名字，报错里说写什么（other-names）。

## 审计之后补的

`std::deque`、`std::queue`、`std::priority_queue` 和堆的算法，这是审计时这一块最大的缺口。对照程序在 `test/audit/lib-queues.kn` 和 `test/audit/Inputs/lib-queues.cpp`，29 个例子。做法和速度见 spec §4.5。

- `sort` 和 `stable_sort` 不再要求元素连续存放，能排 `deque`。`vector` 的排序执行的指令数没有变。
- `reverse_iterator` 加减的数可以是任何整数类型，和指针一样；原来 `v.rbegin() + n` 的 `n` 是 `size_t` 时报错。
- 随机测试查出过一个错误：两块内存恰好相邻时，"最后一块的末尾"和"另一块的开头"地址相同，遍历会提前停。现在末尾用空指针表示，例子是 deque-full-blocks。

## 有意和 C++ 不同的

- **`T{...}` 调用构造函数，`= {...}` 和 `T{{...}}` 是元素**（vector-braces）：`vector<int32_t>{3, 5}` 是三个 5。
- **`[]` 检查**，没有 `at`；`span` 的 `first`、`subspan`，`vector` 的 `pop_back`、`erase(end())` 也检查。
- **放进一段元素用范围**。迭代器对只在连续的元素上留了两个：`vector{first, last}` 和 `insert(pos, first, last)`。
- **哈希表是开放寻址的**（spec §4.5），插入后引用和迭代器都可能失效。C++ 里 `m[b] = m[a]` 是对的，Kern 里表扩容时右边的引用悬空（own-elements-gone 是正确的写法）。没有桶的接口、`merge`、`extract`；放进去的值必须能移动。
- **`std::hash<std::string>` 能算任何文字**（table-text-keys），C++ 要自己写透明的 hash 和相等。
- `std::array<int32_t, 3> a;` 报错，变量都要有值；`array` 的花括号只写一层（array-made）。
- 没有 `std::map`、`std::set`、`std::list`、`std::stack`，报错里说用什么。
- `deque`、`queue`、`priority_queue` 空的时候再取，程序停止（queue-pop-empty、priority-queue-top-empty）；编译期能用（deque-constexpr），C++ 要到 C++26；`deque` 的元素类型可以还没定义完（deque-of-itself）。
- 没有分配器和 `KeyEqual`。
- `vector<bool>` 不是特化。

## 比 C++ 弱的地方

- `priority_queue` 的 `top()` 是 `const` 的，只能移动的元素（`unique_ptr`）拿不出来。C++ 也一样。
- 只放几个元素的 `deque` 也占 4096 字节。libc++ 也一样。
- 需要大量交替插入又按序遍历的程序没有合适的容器（没有树）。
- `vector<vector<int32_t>> v; v.emplace_back(3);` 不行，要写 `size_t(3)`（vector-emplace-count）。
- `span` 没有静态长度，也不能从容器推导模板实参（span-deduce、span-extent）。
- 没有 `unordered_multimap`、`unordered_multiset`、`mdspan`；`unordered_map` 没有 `equal_range` 和一段的 `erase`。
- 拷贝一个元素不能拷贝的 `vector`，错误报在库里，note 指回用户的那一行。
- `array` 多写一层花括号时，报错说的是"不能从一个值造"，没有说去掉一层。

## 逐条

| 条目 | 规则 | 类别 | 例子和说明 |
|---|---|---|---|
| [container.reqmts]、[sequence.reqmts] | 容器共有的 | 同，范围代替迭代器对 | vector-change、vector-own-elements、vector-ranges |
| [container.alloc.reqmts] | 分配器 | 不适用 | |
| [associative.reqmts] | 有序容器 | `flat_` 版本，见下 | other-names |
| [unord.req] | 哈希容器共有的 | 异，开放寻址 | table-use、table-own-entries、table-errors、table-erase-end |
| [container.node] | 节点句柄 | 不适用，没有节点 | |
| [array.overview]、[array.cons] | `array` | 同，元素都有值 | array-use、array-elements、array-made |
| [array.members]、[array.special]、[array.tuple]、[array.zero] | | 同 | array-use、array-compare、array-index、array-errors |
| [array.creation] | `to_array` | 异，写 `std::array a = {...}` | array-made |
| [deque] | `deque` | 同，空的和越界的会停止程序 | deque-made、deque-ends、deque-middle、deque-ranges、deque-own-elements、deque-references、deque-moves、deque-pinned、deque-iterators、deque-full-blocks、deque-erasure |
| [forward.list]、[list] | | 不做 | other-names |
| [vector.cons]、[vector.capacity]、[vector.data]、[vector.modifiers]、[vector.erasure] | `vector` | 同 | vector-made、vector-ask、vector-copies、vector-moved-elements、vector-erase、vector-constexpr |
| [vector.bool] | | 不适用 | vector-ask |
| [associative.map]、[associative.set] | `map`、`set` | 不做，用 `flat_map`、`unordered_map` | other-names |
| [unord.map.cnstr]、[unord.map.elem]、[unord.map.modifiers]、[unord.map.erasure] | `unordered_map` | 同，除了上面列的 | table-insert、table-insert-moves、table-ranges、table-erase、table-try-emplace、table-hash-object、table-text-keys |
| [unord.set] | `unordered_set` | 同上 | set-use、table-keys |
| [unord.multimap]、[unord.multiset] | | 无 | other-names |
| [stack] | | 不做，用 `vector` | other-names |
| [queue]、[priority.queue] | `queue`、`priority_queue` | 同，`C` 和 `Compare` 有约束 | queue-use、queue-walk、queue-errors、priority-queue-use、priority-queue-moved、priority-queue-errors |
| [alg.heap.operations]（第 27 章） | 堆的算法 | 同，不返回迭代器 | heap-use、heap-of-deque |
| [flat.map]、[flat.multimap]、[flat.set]、[flat.multiset] | | 同，比较器不是模板 | flat-map-use、flat-set-use、flat-compare-template、flat-erase-end、flat-at |
| [span.cons]、[span.sub]、[span.elem]、[span.iterators] | `span` | 同，越界时停止程序 | span-use、span-errors、span-first |
| [span.deduct]、[span.overview] 的静态长度 | | 无 | span-deduce、span-extent |
| [span.objectrep] | `as_bytes` | 同，给出 `uint8_t` | span-bytes |
| [mdspan] | | 无 | |
| [reverse.iterators] | `reverse_iterator` | 同 | reverse-iterator |
| [support.initlist] | `initializer_list` | 同 | list-of-values |
