# 代码结构整理计划

2026-12-10 对整个代码库（约 4.1 万行）做了一次结构审查：分前端/驱动、语义分析、Lower/KIR/解释器/后端三块，各自独立阅读，关键结论再写程序复现。这份文档记下结论和整理的计划。

## 结论

不是一堆补丁堆起来的庞然大物。

- 大函数大多是对节点种类或指令种类的 `switch`（`Interp::step` 392 行、`CodeGen::emitInst` 311 行、`parsePrimary` 348 行），本来就该这么大。clang 的 `SemaExpr.cpp` 一个文件就比 Kern 整个 `sema/` 大。
- KIR 是干净的扁平 IR，有真正起作用的校验器；增量编译的依赖图（记录名字查找，再按名字建哈希图）思路是对的；词法、`basic`、`ASTContext`、名字修饰、CMake 都没有问题。
- 代码里写"还没有实现"的地方，绝大多数是 spec 里写明的语言子集限制，不是临时补丁。

问题集中在少数几个**同一件事写了好几遍**的机制上。副本之间已经开始不一致，下面"已经修掉的"几个 bug 都是这样来的：每加一个功能，都要选扩展哪一份，漏了另一份就出错。

## 已经修掉的

审查时复现出来、当场修掉的（每条一个提交）：

1. 编译期虚函数调用自己找覆盖函数、不调整 `this`，覆盖函数在不在开头的基类里时读错对象。改为和虚函数表共用 `findFinalOverrider`（0f0a055）。
2. `const T& r = f().m;` 只保留成员的一份拷贝，成员不能复制时报错；`const Base& r = Derived{};` 在 `Base` 不在开头时地址错。改为整个临时对象活到引用结束（bd284d4）。
3. 命名空间作用域和类里的 `static_assert`（28a6e16）。
4. 诊断：同一个错误报两次（"没检查"和"检查失败"都用空类型表示）；解析出错的声明整个丢掉，后面每次使用都报未声明（d9f2426）。

## 要整理的地方

每一项：现状（带位置），代价，做法，什么时候做。

### A. 和 `constexpr` 剩下的步骤一起做

这几项和接下来要写的代码在同一处，先整理再写新功能，比写完再改省事。

**A1. KIR 里没写明的约定。** 现状：参数的顺序（结果地址、`this`、VTT）在 Lower、解释器、后端各算一遍；`call` 的 `Flags` 是裸的 1 和 2（slot 的已经有名字）；常量模式下 `global` 指令里放的是**局部** `constexpr` 变量，解释器靠 `getLocalConstant` 认出来，后端遇到就会出错。做法：调用约定做成 KIR 的辅助函数；`Flags` 起名字；局部常量单独一条指令或在 Lower 里换成值。时间：第 3 步 lambda 和函数指针之前（那一步要动调用）。
  **已完成。** `kir::Convention` 给出参数顺序，四处都用它（后端的基类版本函数也改成按它生成，不再在完整版本的参数表里插一个）；`call` 和 `ret` 的标记起了名字；局部常量是新指令 `localconst`。校验器多查了三件事：`param` 的序号在函数的参数个数之内，`global` 指的是全局变量，`localconst` 只在常量表达式里。只改结构：测试全过，102 个能运行的测试程序在 `-O0`、`-O2`、`-fpoison-ended-objects` 下输出相同。

**A2. VTT 走旁路传递。** 现状：Lower 在 12 处设置 `PendingVTT`，只有在紧接着的调用的第一个参数恰好是那个地址时才用上，否则悄悄丢掉。做法：像 clang 的 `AggValueSlot` 一样，"作为基类子对象构造、用这个 VTT"跟着初始化的目标一起传。时间：第 3 步虚基类时。
  **已完成。** 实际做法和上面略有不同：没有把"目标"对象穿过所有初始化函数，而是 VTT 作为显式参数交给 `emitCallTo`、`emitConstructorCall`、`emitCopyOrMove`、`emitDestroy`，有虚基类的基类统一由 `emitBaseInit` 初始化。理由：能用上 VTT 的只有构造函数调用，别的初始化写法（函数返回值、`?:` 等）得到的是完整对象，本来就必须先放临时对象再移动，把目标一路传进 `emitAggregate` 也只会到达这些必须物化的地方。原来悄悄丢掉 VTT 的情况是真 bug：`B(makeB())` 在基类的位置构造了一个完整的 `B`，写坏了虚基类，和 clang、gcc 的结果不同；没有析构函数的类析构虚基类时生成了不合法的 KIR。两处都修了（`test/codegen/run-virtual-base-init.kn`）。

**A3. 常量求值有三套。** 现状：AST 上的折叠（`ConstantEval.cpp`）、`Sema::constantValue`（聚合、浮点字面量、`string_view` 特例）、KIR 解释器。折叠器认为 `INT_MIN / -1` 不是常量，注释写"终止程序（spec §4.2）"，而 spec §4.2 规定是回绕，解释器和后端也是回绕；现在靠"折叠失败就交给解释器"掩盖，lambda 和出错模式的路径不交给解释器。做法：折叠器只留查表（字面量、枚举值、模板参数）和出错时的恢复，算术和解释器共用一份。时间：第 5 步（那一步本来就要让有类型错误时也能执行）。

### B. `constexpr` 做完之后、标准审计之前

审计（`docs/audit-plan.md`）会逐条改规则。一条规则有几份副本，每改一条就要改几处，漏一处就是新的不一致，所以这些放在审计之前。

**B1. 按需检查和循环检测写了好几套。** 现状：`checkModule` 分层检查，层次之外的情况靠 7 个以上的等待队列（`PendingSpecializations`、`AwaitingMembers`、`AwaitingAliases`、`AwaitingConstraint`、`AwaitingFriendFunctions`、`WaitingSpecialMembers`……），`decltype` 另有一套"先试算、再重放诊断"；"正在算/有循环"的标记至少 7 个（`VarDecl::Checking`、别名的 `Resolving`、`CompletingClasses` 等），各自报各自的循环错误。代价：每个新的声明种类都要选一层、选一个队列。做法：一个请求引擎（类似 Swift 的 Evaluator、rustc 的 query）：每个属性是一个请求，状态和循环报错只有一套；分层变成"按源码顺序把所有请求都要一遍"。
  **已完成（2026-12-16）。**
  - 引擎是 `Sema::ask(声明, 性质, 怎么算)`，在 `src/sema/SemaRequests.cpp`（机制见 `docs/spec.md` "声明按需定下来"）。状态是声明上每种性质两个位，循环报错在 `reportCycle`。
  - 挂起之所以存在，只是因为函数到第 3 层才按名字登记。现在名字先全部进表，签名按需定，就没有需要等的东西了：全部等待队列、"先试算、再重放诊断"、`CanWait` 和 `Waited`、各自的"正在算"标记都删掉了，没有换成另一种队列。
  - **行为有变化，不是纯整理。** 原来只因为分层才报错的写法现在能用，C++ 也都接受：枚举的底层类型里的 `decltype`；特化的模板实参里调用函数、用到由函数算出的常量和枚举值、问约束。另外修好了几处原来的错误：提前执行的代码用到有默认成员初始化式的类时编译器崩溃；签名里有 `decltype` 的虚函数找不到被覆盖的函数；提前执行的友元函数读不到私有成员；默认成员初始化式绕回自己时崩溃；成员 `sizeof` 装着自己的类时不报错（`test/codegen/run-declaration-order.kn`、`test/sema/values-before-functions.kn`）。
  - 查漏的办法：临时让 `checkModule` 先按随机顺序问一遍所有性质，再跑测试。合法程序在每种顺序下结果都必须相同，有错的程序报的错误也必须相同（两处互相冲突时报在哪一处可以不同）。这样查出一批顺序依赖：用到类之前没有先定下它的构造函数、类包含自己的检查会被跳过、`decltype(后面的成员)` 有时被接受等。这段代码没有留在编译器里。
  - 除了上面说的变化，全部测试的 LLVM IR 与整理前逐字节相同，诊断只多了几条"由哪里实例化"的 note。编译时间多约 2%（`run-flat-map.kn` 0.47 秒到 0.48 秒）。
  - 没有换成请求的：`BodiesChecked`（一个 `Sema` 检查过哪些函数体）和 `ValueParamTypes`（模板值形参的类型，模板形参不是声明）。它们是结果的缓存，没有各自的循环报错。
  - 留下的一个队列是 `EarlyClasses`：声明都定下来之前实例化的类模板，它们的成员和约束最后检查。约束问的可能正是还没定完的类，当场检查会把合法的程序当成循环。

**B2. 检查的上下文是 30 个左右的零散字段。** 现状：`sema/` 里 136 处 `SaveAndRestore`，每个切换上下文的地方各存一部分：`checkBodyElsewhere` 存 6 个，`checkGlobal` 存 11 个，`resolvePending` 存 13 个。做法：合成一个上下文对象，整体切换。和 B1 一起做。
  **已完成（2026-12-16）。** 动手前 `SaveAndRestore` 已经从 136 处涨到约 190 处。
  - 字段收进 `src/sema/CodeContext.h`，分三部分：提问者的要求（`QuestionContext`：`Trap`、`Held`、`CanWait`……）、代码写在哪里（`PlaceContext`：作用域、模块、文件、类）、正在检查的这一段代码（`PieceContext`：`Body`、函数、循环层数、默认代码的状态……）。`Sema` 私有继承它，名字不变。
  - 切换整体进行：`ContextSwitch` 换成一份默认值，离开时换回，调用处只写新代码有什么、从外面带来什么；`PieceSwitch` 只换第三部分（嵌在别的代码里的 lambda、默认实参、默认成员初始化式）。`InstantiationScope`、`ConstraintScope`、`checkGlobal`、`resolvePending`、`checkBodyElsewhere` 都建在它上面。新加的字段不用再去每个切换处补一遍。
  - 剩下约 100 处 `SaveAndRestore` 是同一段代码里临时改一两个字段（进了 `decltype`、开了 `Trap`），不是切换。
  - `Waited`、`ConstraintDepth`、`AliasDepth` 没有收进去：前一个是回给提问者的答案，后两个数的是穿过切换的层数。等待队列属于 B1。
  - 没有和 B1 一起做：它不依赖 B1，而 B1 的"一个请求"正好需要一个能整体切换的上下文。
  - 整理时发现原来确实漏存：类成员类型里的 `decltype` 会让别处的代码看到这个类的成员（`constexpr int32_t limit`，类里也有 `limit`，`decltype(f())` 的默认实参、约束、别名模板、常量都找错名字），合法的程序报错或编译器崩溃；`test/codegen/run-code-context.kn`。另外，约束里第一次用到的实例出错时，"由哪里实例化"的 note 会丢；`test/sema/instantiation-note.kn`。
  - 除这两处外，全部测试的 LLVM IR 和诊断与整理前逐字节相同，编译时间不变。

**B3. 隐式转换的"排名"和"执行"分开写。** 现状：`standardRank` 把 `bindReference` 的引用绑定规则又写了一遍；转换运算符的排名写死成 0 和 2；`literalHint` 不看构造函数模板而 `findUserConversion` 看；平手规则有三份（`resolveOverload`、`findUserConversion` 的 `Beats`、`findDefaultConstructor`）；BodyInfo 只记转换后的类型，Lower 再推一遍是哪种转换。审查还指出 `RecordDecl::getDefaultConstructor` 取第一个无参构造函数、不看约束，可能和 `T x;` 实际选中的不一致，待核实。做法：一个"隐式转换序列"对象，算一次，既用来排名也用来执行，种类记进 BodyInfo；一个"选最佳可行函数"的例程，"能不能"的问题也用它、不报错地跑。
  **已完成（2026-12-18）。**
  - 一个实参怎样变成一个参数，由 `Sema::findConversion` 算一次，得到 `ImplicitConversion`：种类（值、绑定、绑定到临时对象、经过函数、二义、不行）、等级、`T&&`/`const T&` 的决胜位、到基类的距离、经过的函数。重载决议用它排名，`convertTo` 和 `bindReference` 按它执行，引用绑定的规则只剩这一份。`standardRank`、`conversionRank` 原来的实现、`upcastDistance` 删掉了。
  - 平手规则只有一条 `Sema::winsTie`，重载决议、`findUserConversion`、`findDefaultConstructor` 都用它。
  - **行为有变化**，都改成和 C++ 一样（clang、gcc 对比过，`test/codegen/run-conversion-sequences.kn`、`test/sema/conversion-sequences.kn`）。原因都是两份规则不一致：
    - `T&&` 能绑到 `const` 对象上：`f(P&&)` 传 `std::move(常量)` 时排名说能，绑定时悄悄拷贝一份临时对象。现在报错。
    - 有名字的对象转换后绑到 `T&&` 上：排名说不行，所以 `f(const int64_t&)` 和 `f(int64_t&&)` 传 `int32_t` 变量选了前者，只有 `f(int64_t&&)` 时报错。spec §5.2 本来就说可以。现在选后者。
    - 两个转换运算符只差 `const` 时报二义：排名写死成 0 和 2，没有看对象。现在先比对象。
    - `RecordDecl::getDefaultConstructor` 取第一个能不带参数调用的构造函数：`A()` 和 `A(int32_t x = 0)` 都有时，`A a;` 报二义，作为成员默认初始化时却悄悄用第一个。现在都报二义，报错说明原因。
  - 除了新加的测试，全部测试的 LLVM IR 和诊断与整理前逐字节相同。编译时间不变。
  - **和计划不同的两处。** BodyInfo 没有记转换的种类：Lower 的 `emitConversion` 只是按类型挑机器指令（同一个表示、类指针换基类、数值转换），这本来就是它该做的事；Sema 定下的东西（转换后的类型、`BoundBase`、`UserConversion`）原来就记着，不需要再推。`literalHint` 不看构造函数模板也不是不一致：Kern 的整数字面量从参数取类型（§5.2），模板什么类型都接，给不出类型；让它看模板会让 `optional<uint8_t> f() { return 200; }` 失败。

**B4. 模板按写法比较。** 现状：偏序比较打印出来的文本，还要手工删掉 `"const "`（`SemaTemplate.cpp` 的 `textOf`），别名和它代表的类型因此不相等；`sameConstraint` 比较约束的源码文本，用于重复声明的匹配，而排序又用结构化的 `subsumes`，参数改名、多一对括号时两者结论不同。做法：模板参数按（深度、序号）引用，结构化比较。
  **已完成（2026-12-19）。**
  - 模板里写的类型先变成 `Shape`（`src/sema/TemplateShape.cpp`）：模板参数是它的位置；名字是它在写的地方指的声明；别名和别名模板换成它代表的类型，在别名自己的模块里展开；值实参里的表达式是它的记号，参数换成位置。`Shape` 是驻留的，说的一样就是同一个对象，比较是指针比较。偏序（`ShapeMatcher`，原来的 `ReprMatcher`）、"是不是同一个模板"（`haveSameSignature`、`isSameFunctionTemplate`）、偏特化、`sameConstraint`、`subsumes` 的参数映射都用它。`textOf`、手工删 `"const "`、`AliasExpandFn` 一路传参都删掉了；`expandAliasRepr` 只剩模板实参推导在用。
  - `sameConstraint` 和 `subsumes` 的结论一致了：约束按 `&&`、`||` 的结构比，条件按记号比，参数按位置，外面的括号不算。
  - **行为有变化**，都和 gcc 一样，除括号一条外也和 clang 一样（`test/sema/template-sameness.kn`、`test/codegen/run-template-ordering-aliases.kn`）：
    - 参数改了名的约束（`Small<T>` 和 `Small<U>`）、一边写别名一边写原名（`f(T, I)` 和 `f(T, int32_t)`，`f(Ptr<T>)` 和 `f(U*)`）、值实参改了名（`buf<N + 1>` 和 `buf<M + 1>`）、成员模板同样：原来当成两个模板，调用时报二义；现在是重复定义。
    - 约束只差括号或空白（`requires (Small<T>)` 和 `requires Small<T>`）：现在是重复定义，和 gcc 一样；clang 当成两个模板。
    - `template<typename T, typename U>` 的 `f(T, U)` 和 `f(U, T)`：原来被当成重复定义（匹配时允许参数交换着对应），现在是两个模板。这是旧 bug，旧编译器同样报错。
    - 偏序里非模板的别名等于它代表的类型：`w(vector<T>, vector<int32_t>)` 和 `w(T, VI)` 原来报二义，现在选前者。
    - 名字按声明比较，不再按拼写：两个模块里同名的类不再相等。约束的子句各自在自己的模块里拆，`compareConstraints` 不再要求两个模板在同一模块（目前碰不到：不同模块的模板进不了同一个重载集）。
  - 除了新加的测试，全部测试的 LLVM IR 和诊断与整理前逐字节相同；编译时间不变（负载下测的，差别在 ±3% 以内）。
  - **和计划不同的一处。** 参数只记位置，不记深度：成员模板只在实例化后的类里比较，外层类的参数那时已经换成了实参，所以深度总是 0。另外，偏特化"写了两次"仍然用双向匹配判断（两个偏特化接受同样的实参列表），不是逐位置相等，这和原来一样。

**B5. 解析器里还有一个解析器。** 现状：`collectTypeNames`（136 行）和 `collectTemplateNames`（100 行）按 token 扫一遍，自己跟踪花括号作用域、拼 `Outer::Inner`、从基类继承成员类型名；解析器还跟踪局部变量遮蔽、写死标准库的名字（`isBuiltinStdName`）。代价：每种新的声明写法都要教两份，不一致时是解析错，不是诊断。做法：先做一遍只读声明、跳过函数体的骨架解析，从那棵树上得到类型名和模板名。
  **已完成（2026-12-19）。**
  - 两个扫描合成一个 `Parser::skimDeclarations`：一遍走完，花括号作用域只跟踪一份，每个声明连同它所在的类路径和基类记进 `DeclSkeleton`；`namesOf` 从骨架算出类型名和模板名。模块的所有文件先都扫进一个骨架，再一次算名字。
  - 解析器建出类、枚举、别名、模板时检查骨架里有没有它（`checkSkimmed`），没有就报"internal compiler error"，指出名字。两份不一致从此是一条明确的诊断，不是别处的解析错。全部测试（包括 std）没有触发。
  - **行为有变化**，修了三处原来的解析错，都和 clang、gcc 一样（`test/codegen/run-base-member-types.kn`、`test/modules/base-member-types.kn`）：限定名的基类（`struct D : Outer::Inner`）、`final` 后面的基类、偏特化的基类，它们的成员类型原来在派生类里认不出；基类在模块里另一个、后读的文件中时也认不出（原来每个文件扫完就算一次继承）。另外，`template<typename T> struct std::hash<Box<T>>` 原来把 `std` 记成了本模块的模板名，现在不记。
  - 除新加的测试外，全部测试的 LLVM IR 和诊断与整理前逐字节相同。
  - **和计划不同的一处。** 没有让正式的解析器跑一遍"只读声明"的模式：解析器读声明本身就要知道名字（默认实参、初始化式、模板值实参里 `pair<int32_t, int32_t>{}` 的逗号怎么分），而同模块别的文件里的名字这时还不知道，是先有鸡还是先有蛋。所以骨架仍是单独的一个扫描，只读声明开头，其余按括号配对跳过，从不需要理解 `<`；两份不一致由上面的对账报出来。骨架是带类路径的一张表，不是一棵树：用到的只有"在哪个类里"和"基类"，表就够了。局部变量遮蔽类型名是 C++ 本来的规则，`isBuiltinStdName` 是编译器提供的名字，这两件不属于"第二个解析器"，没有动。

**B6. 接口哈希靠截取源码文本。** 现状：依赖图部分是对的；节点内容是声明的源码文本加一串规则（`constexpr` 和推导返回类型的函数带函数体、类外定义的 `constexpr` 成员要扫全部声明找、按指针范围剪掉函数体……）。错的方向现在都是"多重编"，但以后某个功能的含义写在声明范围之外而又没加规则，就会该重编没重编，没有任何提示。另有一条错的依赖边：嵌套类被当成命名空间里的名字（`Shape` 依赖一个不存在的 `Size`，实际是 `Shape::Size`），已核实。`Interface::addType` 是 `forEachUserTypeIn` 的一个更弱的副本（不看函数类型和模板实参）。做法：哈希语义分析的结论的规范序列化（类似 clang 的 `ODRHash`、rustc 的稳定哈希）：解析后的签名类型、布局和成员表、会在编译期执行的函数体的 KIR；类型遍历只用一份。
  **已完成（2026-12-19）。**
  - 节点内容换成语义分析结果的规范文本（`InterfaceWriter::describe*`）：函数是解析后的参数和返回类型（`auto` 是推导出的类型）、`constexpr`/`consteval`、`implicit`、访问权限、`= delete` 等，不含参数名；类是基类和成员（顺序即布局）、成员函数签名、虚函数表、拷贝/移动/析构的结论、嵌套的类、枚举、别名、静态成员；枚举是算出来的值；常量是算出来的值（`ConstValue`）；别名是类型。`run:` 节点是 `constexpr` 函数的 KIR 的哈希（`.kni` 里只写哈希），类外定义的成员经 `getDefinition` 取到，不再扫全部声明。
  - 没有独立语义结果的几样记记号序列（重新词法分析，不含注释和空白）：模板、`concept`、默认实参、默认成员初始值。它们在使用处查到的名字本来就记进使用者的依赖，所以"记号＋查找"就是它们的全部含义。
  - lambda 的类型（常量的类型、推导出的返回类型里）和函数里声明的枚举没有可查的名字，各有一个节点，按类型符号区分；lambda 的节点带上各成员函数的 KIR，因为常量的副本在哪里，`operator()` 就在哪里生成。
  - 类型遍历只剩一份：`forEachTypeDeclIn`（`AST.cpp`），`forEachUserTypeIn` 和接口都用它。嵌套类归到最外层的类，修掉了 `Shape` 依赖不存在的 `Size` 那条边；函数指针类型里的类现在也算。
  - **行为有变化，都是少重编**：只改注释、换行、参数名；推导返回类型的函数改了函数体、类型没变；枚举或常量换了写法、值没变；同模块加了一个和嵌套类同名的顶层类。新测试 `test/modules/interface-semantic.kn`，`deduced-return.kn` 加了一步。该重编的情况逐项核对过（嵌套类成员默认值、类外定义的 `constexpr` 成员、编译期执行过的函数体、同模块常量算出的枚举值和默认实参、静态 `constexpr` 成员、虚函数表、字段顺序、访问权限、别名、字符串常量、常量里的 lambda），新旧编译器都重编，输出正确。原有测试只有检查 `.kni` 文本的 6 个改了期望。
  - **和计划不同的一处。** 计划说"规范序列化"，默认实参和默认成员初始值其实在定义处检查过、有语义树，但这里仍记记号：给表达式树写规范序列化要再加一个覆盖全部表达式种类的递归 `switch`，正是 B7 要消掉的那种重复；而记号加上已记录的名字查找，对表达式来说已经完整。B7 核实后没有加通用遍历（见 B7），这一点维持现状。
  - 代价：接口这一步在编 std 时从约 19 ms 变成约 35 ms（调试版；重新词法分析约 8 ms，打印 KIR 约 10 ms），std 进了缓存以后就没有了。

**B7. 遍历写了很多遍。** 现状：AST 没有子节点遍历接口，Dumper、Sema、Lower 各写自己的递归 `switch`；类的成员分在约 15 个数组里（友元就有 5 个），"一个类的所有成员"至少手写了三遍，各自的取舍不同；Lower 里按成员逐个构造的循环有 5 份（`emitCopyOrMove`、`emitAssign`、`emitSynthesizedCopy`、`emitMemberInits`、`emitInitList`）。做法：生成的 `children()` 或一个递归访问器；一个按源码顺序的成员迭代器；Lower 里一个按构造顺序走的函数。
  **已完成（2026-12-19），范围按核实结果缩小。**
  - **没有加 `children()`。** 核实下来，Dumper、Sema、Lower 里按节点种类的 `switch` 都是分派：每种节点做的事不同（打印、检查、生成代码），不是同一个遍历写了几遍。只做遍历的只有 Sema 里 3 个语句级的查找（找 `break`/`continue`、会不会落到下一个 `case`），各有自己的规则（比如不进循环找 `break`），换成通用接口省不掉什么。没有调用者的接口不加。
  - **成员函数：`RecordDecl::getMemberFunctions`。** 构造函数、析构函数、其余成员函数、类里声明的友元函数，按源码顺序，编译器声明的排在后面；编译器声明的拷贝/移动构造函数（不在 `getConstructors` 里）由参数 `WithCompilerCopies` 明确要不要。替换了 8 处手写的拼接：检查函数体、检查默认实参、算链接时找可达的签名和设置内部链接、`askMembers`、类外定义找声明、`forEachDefinition`、接口、AST 打印；`Sema::forEachMemberFunction` 删掉。按名字查找成员（只看 `getMethods`/`getFriends`）的地方本来就该只看那些，没有动。
  - **Lower：`buildParts`。** 构造一个对象的各部分的统一顺序：先虚基类，再按顺序每个基类和成员（跳过虚基类字段），虚表指针在需要的地方写。`emitMemberInits`、`emitSynthesizedCopy`、`emitCopyOrMove` 的逐成员部分、`emitInitList` 的聚合部分都改用它；数组成员逐元素拷贝/移动的代码合成 `copyOrMoveMember`（B8 以后由 `copyOrMoveOne` 按类型处理），"有虚基类的基类要传 VTT"合成 `vttIfNeeded`。`emitAssign` 不并进来：赋值不写虚表指针，虚基类会经由每个含它的基类各赋一次。这一步生成的 KIR 和之前逐条相同。
  - **行为有变化（都已核对）：**
    - 成员函数按源码顺序处理，所以同一个类里几处报错的先后跟源码一样（原来按"构造函数、成员函数、友元"分组），和 clang 一致；生成的 IR 里函数的排列也随之变了。和整理前对比的 161 个差异里，147 个排序后逐行相同。
    - 有虚基类的类，编译器生成的拷贝/移动构造函数原来漏在"设置内部链接"之外，类不对外可见时其他成员函数是 `internal`、它们却是外部链接；现在一致。排序后剩下的差异里，9 个只差这些函数的 `internal`，另外 5 个是 B3–B5 已知的。

**B8. 数组不是类型。** 现状：数组是字段上的一个标记（`FieldDecl::isArray`，`Decl.h`），只有 `std::array` 的存储用得到。KIR 的 `field` 因此有两种意思（指向成员，或指向数组的第一个元素），布局、后端、解释器（给路径补元素 0）、Lower（7 处、`Cleanup::Count`、`std::array` 的分支）各自特殊处理，共约 30 处。做法：加数组类型，KIR 里显式写出"数组退化成指向首元素的指针"。原来放在 A 部分，理由是"`allocate<T>(n)` 返回的就是数组，`construct_at` 每加一处都要再特殊处理"；做 `allocate` 那一步前先做了实验，编译期的 `allocate`/`construct_at` 原来就能用（解释器的堆内存本来就是元素的数组），这个理由不成立，所以挪到这里，只作为清理。
  **已完成（2026-12-20）。**
  - **AST：`ArrayType`（`T[N]`）。** 存储成员 `T elems_[N]` 的类型定下来以后就是 `T[N]`，和 clang 一样；元素是 `const` 的数组也是 `const` 的。只有这个成员和 `{...}` 后面的数组有这种类型，表达式没有：在类里或经由对象写 `elems_`，得到第一个元素（`T` 的左值）。`FieldDecl::isArray` 只剩"写的时候带了 `[N]`"的意思，用在 Sema 里关于这种写法的规则上（谁能写、报错的说法）；`FieldDecl::getCount` 删掉，个数从类型来。
  - **"成员的类"看穿数组。** `RecordDecl::classOf(F)` 给出成员里的对象的类，数组给元素的类。Sema、布局、`RecordDecl` 自己的性质（要不要析构、能不能平凡拷贝、默认构造、标准布局、会不会包含自己）原来写 `F->getType()->isRecord() ? ...getRecordDecl()`，统一改成它，数组不用再单独想。剥指针、引用的类型遍历（`forEachTypeDeclIn`、`isSoundType`、找可达的类型）也剥数组；`markDestroyUsed`、`checkDestroy` 看元素类型。"这个类的唯一成员是存储"写了 7 遍，合成 `RecordDecl::getArrayStorage`。
  - **KIR：`field` 只有一个意思，新加 `decay`。** `field` 给出成员本身的地址，数组也一样；要元素先 `decay T[N] %a`，即 C++ 的数组到指针转换。`slot` 去掉了"个数"操作数，`{...}` 后面的数组就是一个 `T[N]` 的 `slot`。解释器里 `decay` 在路径后补元素 0，`field` 不再看成员是不是数组；后端的 `decay` 就是原地址。
  - **各处按类型处理。** 布局 `getLayout(T[N])`、后端 `memoryType`、常量（`arrayConstant`）、路径算偏移、TBAA（数组按元素描述，和 clang 一样）、解释器建对象和逐字节转换（`std::bit_cast`）都只看类型。Lower 里 `emitDestroy`、`emitDefaultInit`、`copyOrMoveOne`、`needsDestruction` 自己处理数组，`Cleanup::Count`、`forEachObjectOf`、`copyOrMoveMember` 删掉；逐元素的循环是 `forEachElementOf`、`forEachElementPair`。后端、解释器、布局、Lower 里不再有 `FieldDecl::isArray`。
  - **行为有变化（都已核对）：** `{...}` 后面的数组在 LLVM IR 里从 `alloca T, i64 N` 变成 `alloca [N x T]`（clang 的写法；只有一个元素时原来是 `alloca T`）。和 B7 相比新增的 19 个内容差异都只是这一处；诊断没有变化。KIR 多了 `decay` 指令，所以 `run:` 节点的哈希会变，一次。和 C++ 的小差别：类里 `decltype(elems_)` 是 `T`，C++ 是 `T[N]`，只有标准库能写，标准库没有这样写。

### C. 小的，碰到时顺手做

- `main()` 303 行，混着选项、后端任务、线程池、临时文件清理（7 处）、缓存提交、链接；缓存提交的协议分在 `Compilation` 和 `main` 两处。拆成一个后端构建类，用 RAII 清理。
- Lower 的 `Cleanup` 有 4 个可选字段，按位置初始化（`{Slot, T, {}, 0, {}, Slot}`），改成有名字的构造函数。
- 布局是第一次用到时算、写进 `mutable` 字段，多线程读时靠 `atomic_ref`。语义分析结束时一次算完、冻结。
- spec 的 KIR 一节说后端"约 590 行"、不懂语言规则；现在 1790 行，其中 Itanium 的虚函数表、VTT、thunk 属于 ABI，放在后端是对的，改正这句话。（已改，和 A1 一起。）

### D. 带类型的树

2026-12-23 开始，在分支 `typed-tree-pilot` 上做，做完整了才合进 main。

**原来的结构。** 语义分析把结果写在语法树旁边的 `BodyInfo` 里：每个表达式的类型、转换、选中的函数各占一张表。Lower 同时读语法树和这些表，把同一个表达式再分析一遍。检查器一边决定一边报错，`resolveOverload`、`checkCall`、`convertTo` 因此很长。

**目标。** 语法树（只读）→ 语义分析 → 带类型的树 → Lower → KIR。树上转换、临时对象、选中的函数都是节点，Lower 只看它。检查只管决定，报错的文字单独写（`TypedDiagnostics.cpp`）。spec §15 已按这个结构改写（"语法树和带类型的树"）。

**试点的结论。** 新检查器和旧的一起跑，357,179 个函数体的 KIR 全部相同；重载和转换的报错与旧的逐字一致；速度不是障碍。

**步骤。**

1. 作用域改成一条链。**已完成（2026-12-23）。**
   - 原来 `Scopes` 是一个栈，别处用下标记住其中的位置。检查 lambda 的函数体时把栈的一段搬走、之后再搬回来，下标就指错了作用域：循环里的 lambda 嵌套几层块、各声明一个同名变量，会误报"redefinition"（`test/codegen/run-lambda-scopes.kn`）。
   - 现在 `Scope` 是一个对象，在它声明的地方进入，生命期结束时退出，自己记着外面一层（`src/sema/CodeContext.h`）。`CurScope` 是最里面一层，空就是命名空间作用域。没有下标：要记住一个位置就拿着那一层的指针。
   - "循环体不能重新声明循环自己的变量"原来是另一个栈 `SubstatementScopes`，现在是循环体那一层自己的 `Scope::Statement`。范围 for 借成员变量传给普通 for 的两个值改成了 `checkFor` 的参数。
   - 除了这个 bug，全部测试程序的诊断和 LLVM IR 与改之前相同，检查阶段的指令数少 0.5%–1.8%。
2. 补齐表达式。**已完成（2026-12-23）。** 所有表达式都由新检查器检查、由带类型的树表示，`legacy` 节点删掉了。
   - 剩下的十几种写法只加了 4 种节点：`Builtin`（编译器自己实现的函数）、`Cast`（只有写出来的转换才做的事）、`Sequence`（依次求值）、`Try`。其余都能用已有的节点说清楚：lambda 是闭包类的 `Aggregate`，每个捕获一个成员；`sizeof` 一类、`requires`、`Hashable<T>` 是 `Int`；变量模板是 `Global`；`args...[I]` 就是那个元素。
   - 原来打算先写一座临时的桥，把 `BodyInfo` 翻译成新的树。没有写：`legacy` 节点已经是这座桥。
   - 旧检查器里"查出答案"和"把答案记下来"混在一个函数里的几处拆开了（`findTemplateVariable`、`holdsAsWritten`、`answerTrait`、`findTry`、`checkBitCast`），两个检查器用同一份答案。
   - 比对：2,009,819 个完整表达式全部覆盖，357,226 个函数体的 KIR 全部相同。有错的语句里，两边报错相同的从 513 条升到 583 条；其余留到第 4 步。
   - 比对查出旧代码的一个 bug，已改：给联合体的包成员赋值（`u.alts...[1] = 5`）没有让它成为活动成员，编译期执行时误报"写了不活动的成员"（`test/codegen/run-union-templates.kn`）。
   - 新检查器还从旧记录里取四样东西：包展开成哪些元素、立即函数算出的值、lambda 的闭包类、`construct_at` 的值是否已在编译期算出。它们要到第 4 步才由新检查器自己得出。
3. 语句、变量、初始化式和整个函数体也进树，Lower 只读树。**已完成（2026-12-23）。** 旧的生成代码删掉了，`src/lower` 从 4623 行变成约 2780 行，Lower 不再看语法树。
   - 语句有 9 种节点。`Block` 是唯一的作用域，所以很多写法不用各自处理：`if (T x = f(); x.ok())` 是一个装着两条语句的 `Block`，范围 for 是一个装着几个变量和一个循环的 `Block`，`if constexpr` 只剩选中的那个分支。`while`、`do`、`for` 是同一种 `Loop`。`static_assert`、`using` 这类只对编译器说话的语句不在树里。
   - 一段代码的全部含义放在 `hir::Body` 里：函数的语句、构造函数给各成员的值、默认实参和默认成员值，以及每次使用默认代码时算出的结果。结构化绑定的名字就是一个引用变量，绑定到那个成员；`T x;` 的值是一个 `Default` 节点。
   - 编译期要算的表达式（`constexpr` 变量的值、立即函数的调用、`static_assert`、数组大小等）也先变成树，再生成交给解释器的 KIR。`RunConstant` 和 `Lowerer` 的接口里都没有语法树了。唯一的例外是 `This` 节点记着源码里要用对象的那个表达式，常量里没有对象时，报错要指到那里。
   - 默认代码里的立即调用是按每次使用算的。原来在使用处的作用域里算，旧检查器只查记录，看不出问题；新检查器要按名字查找，于是在 `array` 里把 `source_location::current` 查错了。现在回到写它的地方去算（`Sema::inDefaultCode`）。
   - 比对分两步。删掉旧代码之前，跑全部测试时新旧两条路各生成一遍，414,595 份代码（包括交给解释器的常量）里有 111 份不同：指令不同的只有 5 种，都是临时对象的名字或 `const` 标记；其余是指令记的源码位置不同，指到同一个表达式的另一处。5 种统一后，在相关的测试上重新比过。删掉以后，再和第 1 步之前的编译器比 `test/`（不含 `audit/`）里每个程序的诊断和 LLVM IR：除了前两步修好的两个 bug 和一个临时对象的名字，全部相同。
   - 只在有错的程序里出过问题：文件前面有错时，后面没错的默认值和成员初始化也被当成有错，没有建树，生成代码时崩溃。原因是"这条语句之前有几个错误"没有重新记（`Sema::beginStatement`），已改。
   - 代价：两套检查器还都在跑，编译到 KIR 的指令数在 7 个程序上多 1%–16%，平均 4.6%，到第 4 步删掉旧检查器后再看。
   - 新检查器看不懂一段没有错的代码时，现在直接报"this is a bug of the compiler"，不会悄悄生成错的代码。
4. 旧检查器还独自负责的事搬过来，然后删掉旧检查器、`BodyInfo` 和新旧对比的代码。**已完成（2026-12-23）。**
   - 检查一个表达式现在不改变别的东西，只返回做好的树。用到了哪些函数、捕获了哪些变量、哪些立即调用要在编译期算，等整个表达式定下来以后走一遍树得出来（`TypedUses.cpp`）。原来每一处试探都要记得把"用到了"撤销掉，这类代码都没有了。
   - 生命期检查、编译期求值、重载的报错都改成看带类型的树。临时对象在树上是节点，"引用绑定到了临时对象"直接看得出来，不用再从写法上猜。
   - `BodyInfo` 的十几张表没有了。还要按名字查的几样（变量的类型、闭包类）在 `CodeRecord`，105 行。
   - 比对：和第 1 步之前的编译器比全部测试程序的诊断和 LLVM IR。能编译的程序没有新的差别。报错有 3 处不同，都在有多个错误的地方：同一行两个错误的先后；一个已经报过错的转换不再多报一条；多报了一条确实存在的错误。另外"构造函数在这里被使用"这类注释的位置现在指向创建对象的地方，原来指向实参，有时指到别的函数里。
   - 这份比对不含审计的用例。跑全套测试时，审计用例查出新检查器漏了一条规则：不求值的地方可以不带对象写成员（`sizeof(S::m)`），已补上。
   - 代码量：`src` 里语法树、带类型的树、语义分析、Lower 四块合计，从开始前的 37,736 行变成 36,532 行。
   - 速度：编译到 KIR 的指令数和第 1 步之前比，8 个程序平均少 2.3%（-10.4% 到 +1.0%），内存峰值不变或减少，最多少 26%。第 3 步时两套检查器并存多出来的部分没有了。

### E. 语义分析的状态字段

**已完成（2026-12-23）。** D 做完以后，`Sema` 上还有一批"检查到一半"的状态字段散在 `CodeContext` 外面。先查了每个字段是什么，再定放在哪里，没有一律搬进 `CodeContext`：

| 它是什么 | 放在哪里 | 这次处理的字段 |
|---|---|---|
| 某一次调用的参数或返回值，借字段传递 | 改成真的参数和返回值，字段删掉 | `NotConstant`、`ValueMissing`、`ValueMissingAt`、`DecltypeOfFunction`、`RangeListTy`、`ValueOf`、`ResultVariable`、`SpecializationAsked`、`ReportingValue`、`CopyComputed` |
| 随"在检查哪段代码"变 | `CodeContext`，切换时整体换掉，不会漏 | `Initializing`、`UseLoc` |
| 查有没有绕回自己，或者没完没了，不管中间隔着什么代码 | 留在 `Sema`，集中在"What is under way"一节 | `ConstraintDepth`、`AliasDepth`、`OpenConstraints`、`ConstraintLedToItself`、`Settling`、`AskedWhileSettling` |

- 第一类搬进 `CodeContext` 也能避免漏保存，但仍然是"调用者先设好、被调用者去读"，两者的关系在代码里看不出来。改成参数以后，编译器能检查有没有传。例如算一个表达式的值，现在返回 `Evaluation`：值，或者是哪一部分算不出来。
- 查出一个真的 bug，已改：`int32_t x = h(2);` 检查到一半要先看模板函数 `h` 的返回类型，`h` 里用的全局常量 `x` 被当成正在初始化的那个，误报"used in its own initializer"。原因就是 `Initializing` 没有随代码切换（`test/sema/names-of-other-code.kn`）。
- `PendingImmediates` 有意不放进上下文：默认实参里算不出来的立即调用，要交给使用它的那段代码。
- 比对：和改之前的编译器比 `test/`（不含 `audit/`）和审计时写的出错程序，诊断和 LLVM IR 全部相同。`SaveAndRestore` 从 101 处减到 81 处。

### F. 出错以后哪些代码还能用

**已完成（2026-12-23）。**

**起因。** 程序有错时，没有错的代码仍然要继续检查，编译期也要继续执行，这样一次能报出所有的错。于是要知道哪段代码是坏的。原来靠数错误：检查一段代码之前记下总数，之后总数变了，就算这段代码有错。

**问题。** 检查 A 的中途常常要先看 B（A 用到的类、模板、常量），B 的错也会算到 A 头上，而且只算到第一个碰到它的人头上：

```
template <typename T> struct B { int32_t v; using X = typename T::x; };
constexpr int32_t first() { return B<int32_t>{1}.v; }
constexpr int32_t second() { return B<int32_t>{1}.v; }
static_assert(first() == 9);    // 误报：first 要等它里面的错误改好才能运行
static_assert(second() == 9);   // 正常执行，断言失败
```

两个函数一模一样，结果不同。`HarmlessErrors`、`ErrorsOfNestedBodies`、`UnsoundUses` 都是为了把这笔账算准而逐个加上的。

**`src/sema` 里 27 处 `getNumErrors` 在问什么。**

| 问题 | 处数 | 怎么办 |
|---|---|---|
| 刚才报过错吗，要不要补一条"是从这里来的" | 12 | 问的就是有没有报过，用总数是对的，不动 |
| 算不出值，原因说过没有 | 10 | 改成约定：返回空就是已经说过了，或者是别的错误的后果。补的那句"compiler cannot work out"去掉。约束不满足的那一处（2 处计数）留着：它问的确实是有没有报过 |
| 这段代码是好的吗 | 5 | 换成下面的标记 |

**做法。**

1. **错误记在出错的那段代码上。** `hir::Body` 已经有 `Missing`（"有一部分没做出来"），扩大成"这段代码是坏的"。`error()` 报错时直接标记当前的 `CodeRecord`；检查 B 时已经换成了 B 的，所以不会算到 A 头上，也不会有人忘记标记。
2. **只说"没有值"的错误不标记。** `static_assert` 失败、常量算不出来，用 `valueError`，它从不标记。少了这个值就不行的地方（`case` 的值、模板实参、`if constexpr` 的条件）用 `requireConstant`，算不出来就标记。这样不再需要 `ValueOnly`。
3. **用到坏的东西才跟着坏。** 坏的默认值只影响用到它的构造函数和聚合初始化，不再让整个类失效。类只有在布局不知道时才失效；某个成员函数的签名里类型有错，不影响只读它数据成员的代码。解析器读不懂而丢掉一个成员时仍然整个失效，因为丢掉的可能就是数据成员。
4. **后果不再报错。** 因为别的错误而算不出来时不出声：错误已经报过，改好以后再编译自然会说。现在一个写错的成员函数签名会引出两三条"cannot run until the errors in it ... are fixed"。

可以去掉：`HarmlessErrors`、`ErrorsOfNestedBodies`、`UnsoundUses`、`realErrors`、`ValueOnly`、`HarmlessRAII`、`OtherErrors`、`HeldDiag::Harmless`。

**为什么不加"错误"节点。** 原来的提议是像 Clang 的 `RecoveryExpr` 那样，在树里放一个"这里有错"的节点。看过代码以后不建议现在加：

- 它治不了上面的问题。问题是错误算在谁头上，与树里有没有节点无关。
- 不是所有错误都会在树里留下缺口：函数末尾没有 `return`，树是完整的，仍然不能运行。所以有了节点也还要第 1 条的标记。
- 检查器里"返回空"的意思一直是"错误已经报过"，后面的检查看到空就不出声，和错误节点的作用一样。
- 每个遍历树的地方都要多认识一种节点，得到的好处现在用不上。要做编辑器的补全和跳转时才需要，那时加在 `finish()` 一处开始就行。

**结果。**

- 比对 `test/`（不含 `audit/`）和审计时写的出错程序：没有错的程序 LLVM IR 全部相同。有错的程序有 11 个不同，都是预期的：少了"cannot run until ..."一类的后果，或者像上面的 `first` 那样，被误伤的断言现在正常执行。
- 顺带改了一处同类的问题：枚举项的值算不出来时，编译器从 0 接着编，拿编造的值算的断言又报一次错。现在这样的枚举项没有值，用到它的地方不出声。
- 保险：说"是别的错误的后果"而程序里一个错误都没有时，报编译器 bug，不会悄悄丢掉。
- 新测试 `test/sema/errors-of-other-code.kn`：同样的两段代码结果必须一样；默认值、lambda、常量、枚举、`case` 等各自只影响用到它的代码。

迁移期间标准审计暂停，之后从 9.7 [enum] 继续。

## 做法

- 每一项单独做、单独提交，只改结构、不改行为。不和新功能混在一个提交里。
- 每一项做完：全部测试；`lit --param kernc_flags=-O2` 和 `-fpoison-ended-objects` 各跑一遍，能运行的测试程序输出不变（见 spec 的 KIR 一节）；涉及诊断的，和 clang 对比。
- 做之前先看是否还成立。这份文档写的是 2026-12-10 的状态，行号会变。
