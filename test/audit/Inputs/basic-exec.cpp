// The C++ twins of test/audit/basic-exec.kn, for utils/audit.py --cxx.

//--- exec9-full-expression-before-the-next.cpp
#include <print>
struct Noisy { int n; ~Noisy() { std::println("~{}", n); } };
int value(const Noisy& a) { return a.n; }
int main() {
    int a = value(Noisy{1});
    std::println("next {}", a);
}

//--- exec10-operands-left-to-right.cpp
#include <print>
int f() { std::println("f"); return 1; }
int g() { std::println("g"); return 2; }
int main() { std::println("{}", f() + g()); }

//--- exec10-modified-and-read-in-one-expression.cpp
#include <print>
int main() {
    int i = 1;
    int r = i++ * 10 + i;
    std::println("{}", r);
}

//--- exec11-arguments-before-the-body.cpp
#include <print>
int f() { std::println("f"); return 1; }
int g() { std::println("g"); return 2; }
int sum(int a, int b) { std::println("body"); return a + b; }
int main() { std::println("{}", sum(f(), g())); }

//--- exec11-callee-before-arguments.cpp
#include <print>
using Fn = int(*)(int);
int twice(int x) { return x * 2; }
Fn pick() { std::println("pick"); return twice; }
int arg() { std::println("arg"); return 4; }
struct S { int add(int x) const { return x + 1; } };
S object() { std::println("object"); return S{}; }
int main() {
    std::println("{}", pick()(arg()));
    std::println("{}", object().add(arg()));
}

//--- exec-shift-left-to-right.cpp
#include <print>
unsigned f() { std::println("f"); return 1; }
unsigned g() { std::println("g"); return 2; }
int main() { std::println("{}", f() << g()); }

//--- exec-assignment-right-first.cpp
#include <array>
#include <cstddef>
#include <print>
std::size_t f() { std::println("f"); return 0; }
int g() { std::println("g"); return 5; }
int main() {
    std::array<int, 2> a{};
    a[f()] = g();
}

//--- exec-assignment-sees-size-before-insert.cpp
#include <cstddef>
#include <print>
#include <unordered_map>
int main() {
    std::unordered_map<int, std::size_t> m;
    m[7] = m.size();
    std::println("{}", m[7]);
}

//--- exec-compound-assignment-right-first.cpp
#include <array>
#include <cstddef>
#include <print>
constinit int x = 0;
int bump() { x = 10; return 1; }
std::size_t f() { std::println("f"); return 0; }
int g() { std::println("g"); return 5; }
int main() {
    x += bump();
    std::array<int, 1> a{};
    a[f()] += g();
    std::println("{} {}", x, a[0]);
}

//--- exec-overloaded-assignment-right-first.cpp
#include <array>
#include <print>
struct V {
    int v = 0;
    V& operator=(const V& o) { std::println("assign"); v = o.v; return *this; }
    V& operator+=(int x) { v += x; return *this; }
};
struct P { int a; int b; };
V& pick(std::array<V, 1>& a) { std::println("pick"); return a[0]; }
V make() { std::println("make"); return V{7}; }
int g() { std::println("g"); return 5; }
P& pickP(std::array<P, 1>& a) { std::println("pickP"); return a[0]; }
P makeP() { std::println("makeP"); return P{1, 2}; }
int main() {
    std::array<V, 1> vs{};
    pick(vs) = make();
    pick(vs) += g();
    std::array<P, 1> ps{};
    pickP(ps) = makeP();
    std::println("{} {}", vs[0].v, ps[0].b);
}

//--- exec-assignment-order-at-compile-time.cpp
#include <array>
#include <cstddef>
#include <print>
constexpr int order() {
    std::array<int, 2> a{};
    std::size_t i = 0;
    a[i] = int(i = 1);
    int y = 0;
    y += (y = 5);
    return a[1] * 100 + y;
}
static_assert(order() == 110);
int main() { std::println("{}", order()); }

//--- main1-only-one-entry.cpp
#include <print>
struct S { int main() const { return 4; } };
int main() { S s; std::println("{}", s.main()); }

//--- main2-program-arguments.cpp
#include <print>
int main(int argc, char** argv) {
    std::println("{} {}", argc, argv[argc] == nullptr);
}

//--- main2-environment-parameter.cpp
#include <print>
int main(int argc, const char** argv, char** envp) {
    std::println("{}", argc);
}

//--- main2-wrong-parameter.cpp
int main(double d) { return 0; }

//--- main2-returns-int.cpp
void main() {}

//--- main2-overloaded.cpp
int main() { return 0; }
int main(int argc, char** argv) { return 1; }

//--- main3-used.cpp
int main();
int again() { return main(); }
int main() { return 0; }

//--- main3-deleted.cpp
int main() = delete;

//--- main3-constexpr.cpp
constexpr int main() { return 0; }

//--- main3-template.cpp
template <typename T>
int main() { return 0; }
int main() { return 0; }

//--- main3-variable.cpp
constexpr int main = 1;

//--- main3-c-linkage.cpp
extern "C" int main() { return 0; }

//--- main4-exit-skips-automatic-objects.cpp
#include <cstdlib>
#include <print>
struct Noisy { int n; constexpr Noisy(int n) : n{n} {} ~Noisy() { std::println("~{}", n); } };
constinit Noisy global{9};
int main() {
    Noisy local{1};
    std::println("exit");
    std::exit(3);
}

//--- main5-return-then-exit.cpp
#include <print>
struct Noisy { int n; constexpr Noisy(int n) : n{n} {} ~Noisy() { std::println("~{}", n); } };
constinit Noisy global{9};
int main() {
    Noisy local{1};
    return 4;
}

//--- main5-flowing-off-the-end.cpp
#include <print>
int main() {
    std::println("done");
}

//--- static2-constant-initialization.cpp
#include <print>
constexpr int square(int x) { return x * x; }
constinit int table_size = square(6);
int main() { std::println("{}", table_size); }

//--- dynamic1-initialization-at-run-time.cpp
int read_config() { return 4; }
int setting = read_config();
int main() { return setting; }

//--- dynamic-static-local-instead.cpp
#include <print>
int read_config() { std::println("read"); return 4; }
int setting() {
    static int value = read_config();
    return value;
}
int main() {
    std::println("start");
    std::println("{} {}", setting(), setting());
}

//--- term3-reverse-order-of-construction.cpp
#include <print>
struct Noisy { int n; constexpr Noisy(int n) : n{n} {} ~Noisy() { std::println("~{}", n); } };
constinit Noisy a{1};
constinit Noisy b{2};
Noisy& local() { static Noisy s{3}; return s; }
int main() {
    Noisy m{4};
    local();
}

//--- term5-atexit-after-construction.cpp
#include <cstdlib>
#include <print>
struct Noisy { int n; constexpr Noisy(int n) : n{n} {} ~Noisy() { std::println("~{}", n); } };
constinit Noisy global{9};
void bye() { std::println("bye"); }
int main() {
    std::atexit(bye);
}

//--- term7-abort-runs-no-destructors.cpp
#include <cstdlib>
#include <print>
struct Noisy { int n; constexpr Noisy(int n) : n{n} {} ~Noisy() { std::println("~{}", n); } };
constinit Noisy global{9};
void bye() { std::println("bye"); }
int main() {
    std::atexit(bye);
    Noisy local{1};
    std::abort();
}
