// The C++ twins of test/audit/dcl-attr.kn, for utils/audit.py --cxx.

//--- asm-declaration.cpp
#include <array>
#include <cstdint>
#include <cstdlib>
#include <print>
#include <vector>
asm("");
int main() {
    return 0;
}

//--- link-declare-and-define.cpp
#include <array>
#include <cstdint>
#include <cstdlib>
#include <print>
#include <vector>
extern "C" int32_t abs(int32_t x);
extern "C" int32_t twice(int32_t x) { return 2 * x; }
int main() {
    std::println("{} {}", abs(-3), twice(4));
    return 0;
}

//--- link2-block.cpp
#include <array>
#include <cstdint>
#include <cstdlib>
#include <print>
#include <vector>
extern "C" {
int32_t atoi(const char* s);
}
int main() {
    return 0;
}

//--- link2-other-languages.cpp
#include <array>
#include <cstdint>
#include <cstdlib>
#include <print>
#include <vector>
extern "C++" int32_t f() { return 0; }
int main() {
    return 0;
}

//--- link2-unknown-language.cpp
#include <array>
#include <cstdint>
#include <cstdlib>
#include <print>
#include <vector>
extern "Rust" int32_t f();
extern "" int32_t g();
int main() {
    return 0;
}

//--- link3-variable.cpp
#include <array>
#include <cstdint>
#include <cstdlib>
#include <print>
#include <vector>
extern "C" constinit int32_t shared = 3;
int main() {
    return 0;
}

//--- link4-in-function.cpp
#include <array>
#include <cstdint>
#include <cstdlib>
#include <print>
#include <vector>
int main() {
    extern "C" int32_t abs(int32_t x);
    return 0;
}

//--- link4-in-class.cpp
#include <array>
#include <cstdint>
#include <cstdlib>
#include <print>
#include <vector>
struct S {
    extern "C" int32_t f();
};
int main() {
    return 0;
}

//--- link5-every-declaration.cpp
#include <array>
#include <cstdint>
#include <cstdlib>
#include <print>
#include <vector>
extern "C" int32_t g(int32_t x);
int32_t g(int32_t x) { return x + 1; }
int main() {
    return 0;
}

//--- link5-later.cpp
#include <array>
#include <cstdint>
#include <cstdlib>
#include <print>
#include <vector>
int32_t g(int32_t x);
extern "C" int32_t g(int32_t x) { return x + 1; }
int main() {
    return 0;
}

//--- link5-again.cpp
#include <array>
#include <cstdint>
#include <cstdlib>
#include <print>
#include <vector>
extern "C" int32_t abs(int32_t x);
extern "C" int32_t abs(int32_t y);
int main() {
    std::println("{}", abs(-3));
    return 0;
}

//--- link6-overloaded.cpp
#include <array>
#include <cstdint>
#include <cstdlib>
#include <print>
#include <vector>
extern "C" int32_t f(int32_t x) { return x; }
extern "C" int32_t f(bool b) { return 0; }
int main() {
    return 0;
}

//--- link6-return-type.cpp
#include <array>
#include <cstdint>
#include <cstdlib>
#include <print>
#include <vector>
extern "C" int32_t f(int32_t x);
extern "C" int64_t f(int32_t x);
int main() {
    return 0;
}

//--- link6-beside-a-cxx-overload.cpp
#include <array>
#include <cstdint>
#include <cstdlib>
#include <print>
#include <vector>
extern "C" int32_t f(int32_t x) { return x; }
int32_t f(bool b) { return 0; }
int main() {
    return 0;
}

//--- link7-static.cpp
#include <array>
#include <cstdint>
#include <cstdlib>
#include <print>
#include <vector>
extern "C" static int32_t f() { return 0; }
int main() {
    return 0;
}

//--- link-template.cpp
#include <array>
#include <cstdint>
#include <cstdlib>
#include <print>
#include <vector>
extern "C" template <typename T> int32_t f(T x) { return 0; }
int main() {
    return 0;
}

//--- link-pointers.cpp
#include <array>
#include <cstdint>
#include <cstdlib>
#include <print>
#include <vector>
using Compare = int32_t(*)(const void*, const void*);
extern "C" void qsort(void* base, size_t n, size_t size, Compare compare);
extern "C" int32_t up(const void* a, const void* b) {
    return *static_cast<const int32_t*>(a) - *static_cast<const int32_t*>(b);
}
int main() {
    std::array<int32_t, 3> v{3, 1, 2};
    qsort(v.data(), 3, 4, up);
    std::println("{} {} {}", v[0], v[1], v[2]);
    qsort(v.data(), 3, 4, [](const void* a, const void* b) { return up(b, a); });
    std::println("{} {} {}", v[0], v[1], v[2]);
    return 0;
}

//--- link-class-by-value.cpp
#include <array>
#include <cstdint>
#include <cstdlib>
#include <print>
#include <vector>
struct P { int32_t a; };
extern "C" int32_t f(P p) { return p.a; }
int main() {
    return 0;
}

//--- grammar1-lists.cpp
#include <array>
#include <cstdint>
#include <cstdlib>
#include <print>
#include <vector>
[[nodiscard, deprecated("old")]] int32_t f() { return 1; }
[[nodiscard]] [[deprecated]] int32_t g() { return 2; }
int main() {
    std::println("{}", f() + g());
    return 0;
}

//--- grammar1-empty.cpp
#include <array>
#include <cstdint>
#include <cstdlib>
#include <print>
#include <vector>
[[]] int32_t f() { return 0; }
int main() {
    return f();
}

//--- grammar1-using.cpp
#include <array>
#include <cstdint>
#include <cstdlib>
#include <print>
#include <vector>
[[using gnu: noinline]] int32_t f() { return 0; }
int main() {
    return f();
}

//--- grammar4-twice.cpp
#include <array>
#include <cstdint>
#include <cstdlib>
#include <print>
#include <vector>
[[nodiscard, nodiscard]] int32_t f() { return 0; }
int main() {
    return f();
}

//--- grammar5-behind-name.cpp
#include <array>
#include <cstdint>
#include <cstdlib>
#include <print>
#include <vector>
int main() {
    int32_t x [[deprecated]] = 0;
    return x;
}

//--- grammar5-class.cpp
#include <array>
#include <cstdint>
#include <cstdlib>
#include <print>
#include <vector>
[[nodiscard]] struct S { int32_t v; };
[[nodiscard]] enum class E { A };
[[deprecated]] using T = int32_t;
int main() {
    return 0;
}

//--- grammar5-nothing-to-mark.cpp
#include <array>
#include <cstdint>
#include <cstdlib>
#include <print>
#include <vector>
[[deprecated]] static_assert(true);
struct S {
    friend class T;
};
class T { int32_t v; };
int main() {
    return 0;
}

//--- grammar5-lambda.cpp
#include <array>
#include <cstdint>
#include <cstdlib>
#include <print>
#include <vector>
int main() {
    auto f = [] [[nodiscard]] () { return 0; };
    return 0;
}

//--- grammar6-unknown.cpp
#include <array>
#include <cstdint>
#include <cstdlib>
#include <print>
#include <vector>
[[sparkly]] int32_t f() { return 0; }
[[gnu::noinline]] int32_t g() { return 0; }
[[carries_dependency]] int32_t h() { return 0; }
int main() {
    return f() + g() + h();
}

//--- grammar7-two-brackets.cpp
#include <array>
#include <cstdint>
#include <cstdlib>
#include <print>
#include <vector>
int main() {
    std::array<int32_t, 2> a{4, 5};
    std::println("{}", a[[] { return size_t(1); }()]);
    return 0;
}

//--- align.cpp
#include <array>
#include <cstdint>
#include <cstdlib>
#include <print>
#include <vector>
struct alignas(16) S { int32_t v = 1; };
struct T {
    alignas(8) int32_t v = 1;
};
int main() {
    alignas(8) int32_t x = 0;
    return x;
}

//--- assume.cpp
#include <array>
#include <cstdint>
#include <cstdlib>
#include <print>
#include <vector>
int32_t f(int32_t x) {
    [[assume(x > 0)]];
    return x / 2;
}
int main() {
    return 0;
}

//--- deprecated-uses.cpp
#include <array>
#include <cstdint>
#include <cstdlib>
#include <print>
#include <vector>
struct [[deprecated("use New")]] Old { int32_t v = 3; };
enum class [[deprecated]] Kind { X, Y };
enum class Color { Red, Crimson [[deprecated("use Red")]] = 5 };
using Id [[deprecated]] = int32_t;
[[deprecated]] constexpr int32_t K = 4;
[[deprecated]] constinit int32_t Count = 1;
struct S {
    [[deprecated]] int32_t a = 6;
    [[deprecated]] static constexpr int32_t s = 7;
    [[deprecated]] int32_t f() const { return 8; }
};
template <typename T> struct [[deprecated]] Box { T v; };
template <typename T> [[deprecated("why")]] T same(T x) { return x; }
int main() {
    Old o{};
    Id id = 2;
    S s{};
    Box<int32_t> b{9};
    using Local [[deprecated]] = int32_t;
    Local n = 10;
    std::println("{} {} {} {} {} {}", o.v, int32_t(Kind::Y), int32_t(Color::Crimson), id, K, Count);
    std::println("{} {} {} {} {} {}", s.a, S::s, s.f(), b.v, same(1), n);
    return 0;
}

//--- deprecated1-reason.cpp
#include <array>
#include <cstdint>
#include <cstdlib>
#include <print>
#include <vector>
[[deprecated(1)]] int32_t f() { return 0; }
[[deprecated()]] int32_t g() { return 0; }
int main() {
    return 0;
}

//--- deprecated2-concept.cpp
#include <array>
#include <cstdint>
#include <cstdlib>
#include <print>
#include <vector>
template <typename T>
concept [[deprecated]] C = true;
int main() {
    return 0;
}

//--- deprecated-friend.cpp
#include <array>
#include <cstdint>
#include <cstdlib>
#include <print>
#include <vector>
struct S {
    [[deprecated]] friend int32_t g(const S& s) { return 0; }
};
int main() {
    S s{};
    return g(s);
}

//--- fallthrough.cpp
#include <array>
#include <cstdint>
#include <cstdlib>
#include <print>
#include <vector>
int32_t f(int32_t x) {
    int32_t n = 0;
    switch (x) {
        case 1: n += 1; [[fallthrough]];
        case 2: n += 2; break;
        default: break;
    }
    return n;
}
int main() {
    std::println("{} {} {}", f(1), f(2), f(3));
    return 0;
}

//--- fallthrough1-where.cpp
#include <array>
#include <cstdint>
#include <cstdlib>
#include <print>
#include <vector>
int main() {
    switch (1) {
        case 1: return 0;
        default: break; [[fallthrough]];
    }
    [[fallthrough]];
    return 0;
}

//--- fallthrough1-argument.cpp
#include <array>
#include <cstdint>
#include <cstdlib>
#include <print>
#include <vector>
int main() {
    switch (1) {
        case 1:
            [[fallthrough("why")]];
        default: return 0;
    }
}

//--- likelihood.cpp
#include <array>
#include <cstdint>
#include <cstdlib>
#include <print>
#include <vector>
int32_t f(int32_t x) {
    if (x == 1) [[unlikely]] return 1;
    else if (x == 2) [[likely]] return 2;
    else return 3;
}
int32_t g(int32_t x) {
    switch (x) {
        case 1: [[likely]] case 2: return 5;
        case 3: { return 6; }
        [[unlikely]] case 4: return 7;
        default: return 8;
    }
}
int main() {
    int32_t s = 0;
    for (int32_t i = 0; i < 3; ++i) [[likely]] s += i;
    std::array<int32_t, 2> a{10, 20};
    for (int32_t x : a) [[unlikely]] { s += x; }
    while (s > 30) [[likely]] { --s; }
    std::println("{} {} {} {} {} {} {}", f(1), f(2), f(3), g(1), g(2), g(4), s);
    return 0;
}

//--- likelihood1-arguments.cpp
#include <array>
#include <cstdint>
#include <cstdlib>
#include <print>
#include <vector>
int main() {
    if (true) [[likely(1)]] { return 0; }
    return 1;
}

//--- likelihood1-both.cpp
#include <array>
#include <cstdint>
#include <cstdlib>
#include <print>
#include <vector>
int main() {
    if (true) [[likely]] [[unlikely]] { return 0; }
    return 1;
}

//--- likelihood2-elsewhere.cpp
#include <array>
#include <cstdint>
#include <cstdlib>
#include <print>
#include <vector>
int main() {
    int32_t i = 0;
    [[likely]] i = 1;
    do [[likely]] { ++i; } while (i < 3);
    if constexpr (true) [[likely]] { ++i; }
    if (i > 0) [[likely]] { return 0; } else [[likely]] { return 1; }
}

//--- maybe-unused.cpp
#include <array>
#include <cstdint>
#include <cstdlib>
#include <print>
#include <vector>
struct [[maybe_unused]] S { };
int32_t f([[maybe_unused]] int32_t x) { return 0; }
int main() {
    [[maybe_unused]] int32_t y = 2;
    return f(1);
}

//--- nodiscard-places.cpp
#include <array>
#include <cstdint>
#include <cstdlib>
#include <print>
#include <vector>
struct [[nodiscard("why")]] R { int32_t v = 1; };
enum class [[nodiscard("why")]] E { A };
struct G {
    [[nodiscard]] G(int32_t x) : v{x} {}
    [[nodiscard]] static int32_t s() { return 2; }
    [[nodiscard]] operator int32_t() const { return v; }
    int32_t v;
};
[[nodiscard("look at it")]] int32_t f() { return 3; }
template <typename T> [[nodiscard]] T id(T x) { return x; }
int main() {
    G g{4};
    int32_t n = g;
    static_cast<void>(f());
    std::println("{} {} {} {}", R{}.v, G::s(), n, id(5));
    return 0;
}

//--- nodiscard-not-a-function.cpp
#include <array>
#include <cstdint>
#include <cstdlib>
#include <print>
#include <vector>
[[nodiscard]] constexpr int32_t K = 1;
struct S {
    [[nodiscard]] int32_t a = 0;
};
enum class E { A [[nodiscard]] };
int main() {
    [[nodiscard]] return 0;
}

//--- nodiscard-nothing.cpp
#include <array>
#include <cstdint>
#include <cstdlib>
#include <print>
#include <vector>
[[nodiscard]] void f() {}
int main() {
    return 0;
}

//--- nodiscard2-later.cpp
#include <array>
#include <cstdint>
#include <cstdlib>
#include <print>
#include <vector>
struct S { int32_t f() const; };
[[nodiscard]] int32_t S::f() const { return 0; }
int main() {
    return 0;
}

//--- noreturn.cpp
#include <array>
#include <cstdint>
#include <cstdlib>
#include <print>
#include <vector>
[[noreturn]] void die(int32_t n);
int32_t f(int32_t x) {
    if (x > 0) {
        return x;
    }
    die(x);
}
void die(int32_t n) {
    std::exit(n);
}
int main() {
    return f(1) - 1;
}

//--- noreturn1-later.cpp
#include <array>
#include <cstdint>
#include <cstdlib>
#include <print>
#include <vector>
void die();
[[noreturn]] void die() { while (true) {} }
int main() {
    return 0;
}

//--- noreturn1-argument.cpp
#include <array>
#include <cstdint>
#include <cstdlib>
#include <print>
#include <vector>
[[noreturn("x")]] void die() { while (true) {} }
int main() {
    return 0;
}

//--- noreturn2-returns.cpp
#include <array>
#include <cstdint>
#include <cstdlib>
#include <print>
#include <vector>
[[noreturn]] void f(bool b) {
    if (b) {
        return;
    }
}
int main() {
    return 0;
}

//--- no-unique-address.cpp
#include <array>
#include <cstdint>
#include <cstdlib>
#include <print>
#include <vector>
struct Empty {};
struct A { [[no_unique_address]] Empty e; int32_t v = 1; };
struct B { [[no_unique_address]] Empty e; [[no_unique_address]] Empty f; };
int main() {
    std::println("{} {}", sizeof(A), sizeof(B));
    return 0;
}

//--- no-unique-address1-static.cpp
#include <array>
#include <cstdint>
#include <cstdlib>
#include <print>
#include <vector>
struct Empty {};
struct S {
    [[no_unique_address]] static constexpr Empty e{};
};
[[no_unique_address]] constexpr int32_t K = 1;
int main() {
    return 0;
}
