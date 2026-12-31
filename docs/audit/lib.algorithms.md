# 标准库审计 5：迭代器、范围、算法

对照 N4950 第 25 章 [iterators]、第 26 章 [ranges]、第 27 章 [algorithms] 里 Kern 有的部分，2026-12-28。做法见 `docs/audit-plan.md`。堆的算法在上一块审过（`docs/audit/lib.containers.md`），这次只核对了改动。

对照程序在 `test/audit/lib-algorithms.kn`（Kern）和 `test/audit/Inputs/lib-algorithms.cpp`（C++，算法用 `std::ranges` 的版本）。手动对照：

```bash
python3 utils/audit.py --kernc "build/bin/kernc --no-cache" --cxx "clang++ -std=c++23" test/audit/lib-algorithms.kn
```

结果：31 个例子，Kern 和 clang 23 一致，或者不一致的地方标明了原因。

2026-12-29 补了常用算法和 `front_inserter`、`inserter`，例子在 `test/audit/lib-algorithms-more.kn`，31 个，Kern 和 clang 23 一致，或者标明了原因。其中 `random` 用 1500 组随机数据比较两边的结果。C++ 的写法要传 `w.begin()`、返回 `subrange`，对照时由 `test/audit/Inputs/whole-ranges.h` 换算，所以要多一个 `-I`：

```bash
python3 utils/audit.py --kernc "build/bin/kernc --no-cache" --cxx "clang++ -std=c++23 -Itest/audit/Inputs" test/audit/lib-algorithms-more.kn
```

2026-12-30 补了折叠、前缀和、`gcd`/`lcm`/`midpoint`、随机数和剩下的算法，例子在 `test/audit/lib-algorithms-rest.kn`。`random` 用 3000 组随机数据比较两边的结果，`chance` 数每种排列、每种选法出现的次数。把上面那条命令的文件名换掉就能对照，和 clang 23（libc++）全部一致，或者标明了原因。和 g++ 16 只有 scans 不同：libstdc++ 不带初值的 `inclusive_scan` 把输入里的第一个字符串搬空了，看来是它的错误。

类别：**同** = 和 C++ 一样；**异** = 有意不同，spec 里写明了；**无** = 还没实现；**不适用** = Kern 没有这个语言特性。

## 审计中改的

错误：

- **`sort` 的比较写成 `<=` 时读写数组外面**（sort-no-order）。1000 个相等的数就会崩溃；用 `<` 排有 NaN 的 `double` 也有可能。C++ 里是 UB，同一个程序用 libc++ 编译出来会死循环。现在顺序不定，但元素一个不少，也不越界。
- **`*it` 给出值的容器不能用**（made-on-the-spot、sentinel）。`std::count_if(flat_map, …)`、`any_of`、`for_each`、`fold_left` 都报错，而且报在库里面：循环写的是 `auto&`。
- **照 C++ 的要求写的随机访问迭代器不能排序、不能二分**（by-number）。算法用 `size_t` 当下标，而这种迭代器收 `ptrdiff_t`。`flat_map` 自己的迭代器也因此不能用 `lower_bound`。
- `reverse_iterator` 要求底下的迭代器有 `operator->`，没有就报错（by-number）。
- 按 `T&` 收元素的比较和投影不能用来 `sort`（sort-by-reference）。
- `equal` 在两边长度不同时也逐个比较，C++ 要求不比（equal-sizes）。

报错：

- `find`、`count`、`contains`、`equal`、`min`、`max`、`lower_bound`、`binary_search`、`for_each`、`fold_left`、`fill` 没有写全约束，元素没有 `==` 或 `<` 时错误报在库里面。现在都报在调用的地方（errors）。`std::range` 原来不看迭代器能不能用，现在看。
- 编译器：算法都有几个参数个数不同的重载，出错时说的是"没有重载接受这些参数"，原因在后面的 note 里。现在只有一个重载接受这么多参数时，错误直接说它为什么不行（spec §6）。所有这样的重载都受益，不只是标准库。
- `std::ranges::sort(v)` 原来建议 `import std.ranges;`，现在说算法就在 `std` 里；`std::is_sorted` 原来建议写 `std::is_sorted_v`。`next`、`distance`、`begin`、`accumulate` 这些说写什么（other-names）。

放宽和新加的：

- 返回迭代器的算法接受临时的 `span` 和 `string_view`（temporaries），自己的类可以声明 `enable_borrowed_range`（temporaries-own）。
- `reverse`、`remove_if`、`fill` 不再要求随机访问（step-by-step）。
- 投影：`contains`、`for_each`、`binary_search`、`min`、`max` 也接受；`equal` 接受比较和两个投影（projections、equal-forms）。
- `std::equal_to`。
- `flat_map` 的迭代器加减的数可以是任何整数类型，和指针一样。

速度（和改之前比，100 万个元素）：`int32_t` 排序 22.1 → 22.5 ms，自定义比较的结构、`string`、`stable_sort`、堆、二分都在 2% 以内。第一版在分区的每次扫描里都检查边界，自定义比较慢 9%，后来只留下开头那次扫描的：其他的扫描一定会停在已经比较过的元素上。

## 有意和 C++ 不同的

- **传整个容器，不传一对迭代器**，名字在 `std::` 里。
- **指向临时 `vector` 的迭代器拿不到**（temporaries-gone），C++ 给出 `std::ranges::dangling`。
- **只能一步一步走的迭代器不能二分**（step-by-step-search）：C++ 可以，每次走到中间，走的步数比从头找还多。
- 二分的比较只要一个方向能调用（bounds-one-way）。
- `fold_left` 的结果是初值的类型，装不下时报错（fold-type）；C++ 是 `f` 的结果的类型。`count` 给出 `size_t`；`for_each` 给出函数；`remove_if` 给出新的末尾，不是 `subrange`。
- `output_iterator` 只要求 `*it = v`、`++it`、`*it++ = v`，不要求 `difference_type`。
- 没有 `iterator_traits` 和迭代器的分类标签：要求直接写成能做什么。只有一个例外：只能走一遍的迭代器写 `using iterator_concept = std::input_iterator_tag;`，要回头看的算法就不收它（`test/sema/views-errors.kn`）。不写的话区分不开，结果不对。

- **结果可以直接写进一段范围**，`std::copy(v, w)`，装不下时停止（copy-over、no-room 四个）。C++ 只收 `w.begin()`，写出界是 UB。输出迭代器的写法也有，和 C++ 一样。
- 写到别处的算法返回写完的位置；`unique`、`remove`、`partition`、`rotate`、`search`、`find_last` 给出一个位置，不是 `subrange`。
- C++ 里是 UB 的这几种，程序停止并报出位置：空范围的 `min`/`max`/`minmax`、`clamp` 的下界大于上界、给 `nth_element` 这些的位置不在范围里（min-of-none、clamp-crossed、nth-elsewhere）。
- `inserter` 也能用于 `unordered_set`，位置不起作用，和 C++ 一样。

## 比 C++ 弱的地方

- 不设的名字：`move(v, out)`、`copy_backward`、`reverse_copy`、`rotate_copy`、`replace_copy`、`remove_copy`、带 `_n` 的（`search_n` 有）、`partial_sum`、`reduce`、`transform_reduce`。都有别的写法，报错里说（other-names）。
- 没有的：`fold_left_with_iter`、并行的版本。随机数只有 `mt19937`、`mt19937_64`、`random_device` 和 `uniform_int_distribution`，没有别的引擎和分布。
- `is_permutation` 对整数和字符以外的类型最坏是个数的平方，和 C++ 一样。
- `sample` 不收只能走一遍的范围。
- 视图里没有 `lazy_split`、`istream`、`adjacent_transform`；`join`、`concat`、`cartesian_product` 不能倒着走；不收成员指针。
- `filter` 每次 `begin()` 都从头找第一个元素（C++ 记着，但因此不能当 const 遍历）。
- `search` 逐个位置试，最坏是两边长度的乘积，没有 `boyer_moore_searcher`。
- 裸指针当目标时（`std::copy(v, w.begin())`）写出界不检查。
- `stable_sort` 排整数比 libc++ 慢一倍多，libc++ 用基数排序。
- 传临时 `vector` 的报错说的是"不满足 `borrowed_range`"，没有直接说它是临时的。
- `sort` 的比较对同样两个元素前后回答不一样时（用随机数打乱），仍然可能越界。

## 逐条

| 条目 | 规则 | 类别 | 例子和说明 |
|---|---|---|---|
| [iterator.requirements]、[iterator.concepts] | 迭代器的要求 | 异，直接写成能做什么 | made-on-the-spot、step-by-step、by-number |
| [iterator.concept.sentinel] | 末尾是另一个类型 | 同 | sentinel |
| [iterator.concept.output] | `output_iterator` | 异，要求少 | back-inserter |
| [iterator.primitives]、[iterator.range] | `next`、`distance`、`begin(v)` | 不做，报错说写什么 | other-names |
| [reverse.iterators] | `reverse_iterator` | 同 | reverse-iterators、by-number |
| [back.insert.iterator] | `back_inserter` | 同 | back-inserter |
| [front.insert.iterator]、[insert.iterator] | `front_inserter`、`inserter` | 同 | inserters |
| [move.iterators]、[iterators.common]、[iterators.counted] | | 无 | |
| [stream.iterators] | | 不适用，没有流 | |
| [range.range]、[range.dangling] | `range`、`borrowed_range` | 同，`dangling` 是错误 | temporaries、temporaries-own、temporaries-gone |
| [range.refinements] 其他的 | `forward_range`、`bidirectional_range`、`sized_range`、`common_range`、`view` | 同，没有 `input_range`、`contiguous_range`、`viewable_range` 这几个名字 | lib-views |
| [range.utility] | `view_interface`、`subrange`、`to` | 异，`to` 写完整的类型；`[]`、`front` 有检查 | lib-views 的 slices、combine |
| [range.factories]、[range.adaptors] | 视图和 `\|` | 异，见 spec §4.5 | `test/audit/lib-views.kn`：和 libstdc++ 16 对照，differs 是不同的 |
| [algorithms.requirements] | 比较、投影、约束 | 同 | projections、sort-by-reference、errors、at-compile-time |
| [algorithms.parallel] | 并行的版本 | 无 | |
| [alg.all.of]、[alg.any.of]、[alg.none.of] | | 同 | quantifiers-empty、projections |
| [alg.contains] | `contains` | 同，没有 `contains_subrange` | find-family |
| [alg.foreach] | `for_each` | 异，只给出函数 | for-each-state |
| [alg.find] | `find`、`find_if`、`find_if_not` | 同 | find-family、temporaries |
| [alg.count] | `count`、`count_if` | 异，给出 `size_t` | projections、hash-table |
| [alg.equal] | `equal` | 同 | equal-forms、equal-sizes |
| [alg.fold] | `fold_left`、`fold_right`、`fold_left_first`、`fold_right_last` | 异，初值或元素的类型 | fold、fold-type、folds |
| [alg.fill] | `fill` | 同，没有返回值 | step-by-step、at-compile-time |
| [alg.remove] | `remove_if` | 异，给出新的末尾 | remove、sort-moves-only |
| [alg.reverse] | `reverse` | 同，没有返回值 | step-by-step |
| [alg.sort]、[stable.sort] | `sort`、`stable_sort` | 同，没有返回值；比较不是次序时有保证 | sort-orders、sort-moves-only、sort-no-order |
| [alg.lower.bound]、[alg.upper.bound]、[alg.binary.search] | | 异，要随机访问；比较一个方向就行 | bounds、bounds-one-way、step-by-step-search |
| [alg.min.max] | 两个值的 `min`、`max`、`minmax`（给出值），`min_element`、`max_element` | 同，没有列表的 `min`、`max` | ties |
| [alg.heap.operations] | 堆 | 同，不返回迭代器 | by-number、`lib-queues.kn` |
| [alg.copy]、[alg.transform] | `copy`、`copy_if`、`transform` | 异，也收一段范围 | copy-append、copy-over、transform、transform-unknown-length |
| [alg.replace]、[alg.generate]、[numeric.ops.iota]、[alg.swap] | | 同，没有返回值 | replace |
| [alg.unique]、[alg.remove] 的 `remove` | | 异，给出新的末尾 | remove-unique |
| [alg.partitions] | | 异，给出后一半的开头 | partition |
| [alg.rotate]、[alg.permutation.generators] | | 同 | rotate、permutations |
| [alg.nth.element]、[partial.sort]、[is.sorted] | | 同 | nth-element、sorted-questions、moves-only |
| [alg.min.max] 的范围、[alg.clamp] | `min`、`max`、`minmax`、`minmax_element`、`clamp` | 异，空的时候停止 | min-max、min-of-none、clamp-crossed |
| [alg.search]、[alg.find.last]、[alg.find.first.of]、[alg.adjacent.find] | | 同 | search |
| [mismatch]、[alg.starts.with]、[alg.ends.with]、[alg.lex.comparison] | | 同 | side-by-side |
| [alg.merge]、[alg.set.operations]、[equal.range] | | 同 | sorted-sets、sets-stable |
| 全部 | 随机数据、编译期 | 同 | random、at-compile-time |
| [alg.shift] | `shift_left`、`shift_right` | 异，给出一个位置 | shifts |
| [alg.is.permutation]、[alg.find.end]、[alg.search] 的 `search_n` | | 同，`find_end` 给出一个位置 | permutation-of、searches |
| [alg.unique]、[alg.partitions]、[partial.sort.copy] 的 `_copy` | | 同 | copies、one-pass |
| [partial.sum]、[inclusive.scan]、[exclusive.scan]、[adjacent.difference] | | 异，收一段范围，没有 `partial_sum` | scans、scan-wide |
| [numeric.ops.gcd]、[numeric.ops.lcm]、[numeric.ops.midpoint] | | 异，两个类型要一样，装不下时停止 | numbers、gcd-of-the-lowest、gcd-too-large、lcm-too-large |
| [alg.random.shuffle]、[alg.random.sample] | | 同，结果是定下来的 | chance、same-everywhere |
| [rand.predef]、[rand.device]、[rand.dist.uni.int] | | 同，其他的引擎和分布没有 | generators、chance |
| [c.math] | 常用的数学函数 | 异，不收整数，不设 `errno`，没有带后缀的名字；没有的见 spec §4.2 | `run-cmath.kn`、`cmath-errors.kn` |
| [alg.move]、[alg.copy] 的 `copy_backward` | | 不做，报错说写什么 | move-elements、other-names |
| [range.cmp]、[func.identity] | `less`、`greater`、`equal_to`、`identity` | 同，其他的写 lambda | function-objects |
