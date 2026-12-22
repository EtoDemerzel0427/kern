// The C++ twins of test/audit/expr-binary.kn, for utils/audit.py --cxx.

//--- cast1-cast-notation.cpp
#include <cstdint>
int main() {
    double d = 1.5;
    const int32_t c = 1;
    int32_t a = (int32_t)d;
    int32_t* p = (int32_t*)&c;
    (void)a;
    return 0;
}

//--- cast2-parentheses-that-are-not-casts.cpp
#include <array>
#include <concepts>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <typeinfo>
#include <utility>
#include <vector>
struct S {
    int32_t v;
    int32_t operator()(int32_t x) { return x + v; }
};
template <typename T> constexpr int32_t three = 3;
int32_t next(int32_t x) { return x + 1; }
int main() {
    int32_t a = 5;
    int32_t b = 2;
    int32_t* p = &a;
    std::println("{} {} {} {}", (a) - b, (a) + b, (a) * b, (b) * *p);
    std::println("{} {}", (next)(3), (S{4})(5));
    std::println("{} {}", (int32_t(a)) + 1, (int32_t{7}) - 1);
    std::println("{} {}", (three<int32_t>) - 1, (sizeof(int32_t)) - 1);
    return 0;
}

//--- mptr2-pointer-to-member.cpp
#include <cstdint>
struct S {
    int32_t a;
    int32_t f() { return a; }
};
int main() {
    S s{1};
    S* p = &s;
    auto m = &S::a;
    s.*m = 2;
    p->*m = 3;
    return 0;
}

//--- mptr1-overloaded-arrow-star.cpp
#include <cstdint>
struct S {
    int32_t operator->*(int32_t x) { return x; }
};
int main() { return 0; }

//--- mul1-grouping.cpp
#include <array>
#include <concepts>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <typeinfo>
#include <utility>
#include <vector>
int main() {
    int32_t a = 100;
    int32_t b = 10;
    int32_t c = 3;
    std::println("{} {} {}", a / b / c, a / b * c, a % b * c);
    std::println("{} {} {}", a - b - c, a - (b - c), a + b * c - c);
    std::println("{} {}", c << 2 << 1, a >> 2 >> 1);
    std::println("{} {}", c << 1 + 2, (c << 1) + 2);
    return 0;
}

//--- mul2-operands.cpp
#include <array>
#include <concepts>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <typeinfo>
#include <utility>
#include <vector>
enum class E { A };
int main() {
    double d = 1.5;
    int32_t x = 3;
    auto a = d % d;
    auto b = x % d;
    auto c = &x * x;
    auto e = E::A * x;
    auto f = nullptr * x;
    return 0;
}

//--- mul2-bool-and-char.cpp
int main() {
    bool b = true;
    char c = 'a';
    auto x = b * b;
    auto y = c * 2;
    return 0;
}

//--- mul4-quotient-and-remainder.cpp
#include <array>
#include <concepts>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <typeinfo>
#include <utility>
#include <vector>
int main() {
    int32_t a = -7;
    int32_t b = 2;
    std::println("{} {} {} {}", a / b, a % b, -a / -b, -a % -b);
    std::println("{}", (a / b) * b + a % b);
    uint32_t u = 4000000000;
    uint32_t v = 7;
    std::println("{} {}", u / v, u % v);
    double x = 7.0;
    std::println("{}", x / 2.0);
    return 0;
}

//--- mul4-remainder-by-zero.cpp
#include <cstdint>
int32_t rest(int32_t a, int32_t b) { return a % b; }
int main() { return rest(5, 0); }

//--- mul4-floating-division-by-zero.cpp
#include <array>
#include <concepts>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <typeinfo>
#include <utility>
#include <vector>
double div(double a, double b) { return a / b; }
int main() {
    std::println("{} {}", div(1.0, 0.0), div(-1.0, 0.0));
    return 0;
}

//--- mul4-constant.cpp
#include <cstdint>
constexpr int32_t zero = 0;
constexpr int32_t a = 5 % zero;
int main() { return 0; }

//--- mul4-constant-quotient-that-does-not-fit.cpp
#include <cstdint>
constexpr int32_t low = -2147483648;
constexpr int32_t minus = -1;
constexpr int32_t a = low / minus;
static_assert(a == low);
int main() { return 0; }

//--- add1-operands.cpp
#include <cstdint>
struct B { int32_t x; };
struct D : B { int32_t y; };
enum class E { A };
int32_t g() { return 1; }
void f(B* b, D* d, int32_t* p, double* q, int32_t** pp, const int32_t* const* cpp) {
    auto a1 = b - d;
    auto a2 = p - q;
    auto a3 = p + p;
    auto a4 = 1 - p;
    auto a5 = p + 1.0;
    auto a6 = p + E::A;
    auto a7 = p - nullptr;
    auto a8 = nullptr + 1;
    auto a9 = nullptr - nullptr;
    auto b1 = E::A + 1;
}
int main() { return 0; }

//--- add1-pointers-to-void-and-functions.cpp
#include <cstdint>
int32_t g() { return 1; }
void f(void* v) {
    auto a = v + 1;
    auto b = v - v;
    auto c = g + 1;
    auto d = g - g;
}
int main() { return 0; }

//--- add1-pointer-and-bool-or-char.cpp
#include <cstdint>
void f(int32_t* p) {
    auto a = p + true;
    auto b = p + 'a';
}
int main() { return 0; }

//--- add1-char-arithmetic.cpp
int main() {
    char c = 'a';
    auto a = c + 1;
    auto b = c - 'a';
    return 0;
}

//--- add3-numbers.cpp
#include <array>
#include <concepts>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <typeinfo>
#include <utility>
#include <vector>
int main() {
    uint32_t u = 0;
    std::println("{} {}", u - 1, u + 4294967295);
    double d = 0.1;
    std::println("{} {}", d + 0.2, d - 0.3);
    const int32_t c = 3;
    const int32_t& r = c;
    static_assert(std::same_as<decltype(c + r), int32_t>);
    std::println("{}", c + r);
    return 0;
}

//--- add4-pointer-and-integer.cpp
#include <array>
#include <concepts>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <typeinfo>
#include <utility>
#include <vector>
int main() {
    std::array<int32_t, 5> a{1, 2, 3, 4, 5};
    int32_t* p = a.data();
    const int32_t* e = p + 5;
    int8_t minus = -1;
    uint8_t three = 3;
    uint32_t one = 1;
    size_t two = 2;
    int64_t minus_two = -2;
    std::println("{} {} {} {}", *(p + 1), *(2 + p), *(e - 1), *(p + two));
    std::println("{} {} {} {}", *(e + minus), *(e - one), *(e + minus_two), *(three + p));
    static_assert(std::same_as<decltype(p + two), int32_t*>);
    static_assert(std::same_as<decltype(two + e), const int32_t*>);
    p += 2;
    p -= minus;
    std::println("{} {}", *p, *(p - (1 + 1)));
    return 0;
}

//--- add4-null-and-single-objects.cpp
#include <array>
#include <concepts>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <typeinfo>
#include <utility>
#include <vector>
int main() {
    int32_t* n = nullptr;
    int32_t zero = 0;
    std::println("{} {} {}", n + zero == nullptr, n - zero == nullptr, n - n);
    int32_t x = 3;
    int32_t* q = &x + 1;
    std::println("{} {}", q - &x, *(q - 1));
    return 0;
}

//--- add4-out-of-the-array-in-a-constant.cpp
#include <array>
#include <concepts>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <typeinfo>
#include <utility>
#include <vector>
constexpr std::array<int32_t, 3> a{1, 2, 3};
constexpr int32_t one = 1;
constexpr const int32_t* null = nullptr;
constexpr const int32_t* end = a.data() + 3;
constexpr const int32_t* after = &one + 1;
constexpr const int32_t* still = null + 0;
constexpr const int32_t* b1 = a.data() + 4;
constexpr const int32_t* b2 = a.data() - 1;
constexpr const int32_t* b3 = &one + 2;
constexpr const int32_t* b4 = null + 1;
int main() { return 0; }

//--- add4-from-member-to-member.cpp
#include <cstdint>
struct S { int32_t x; int32_t y; };
constexpr S s{1, 2};
constexpr int32_t y = *(&s.x + 1);
int main() { return 0; }

//--- add5-pointer-difference.cpp
#include <array>
#include <concepts>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <typeinfo>
#include <utility>
#include <vector>
struct Three { int8_t a; int8_t b; int8_t c; };
struct Empty {};
struct Shape {
    int32_t id;
    virtual int32_t area() = 0;
    virtual ~Shape() = default;
};
struct Square : Shape { int32_t area() override { return id; } };
int main() {
    std::array<int32_t, 5> a{1, 2, 3, 4, 5};
    int32_t* p = a.data();
    const int32_t* e = p + 5;
    std::println("{} {}", e - p, p - e);
    static_assert(std::same_as<decltype(p - e), ptrdiff_t>);
    std::array<Three, 7> t{};
    std::println("{}", (t.data() + 7) - t.data());
    std::array<Empty, 4> m{};
    std::println("{}", (m.data() + 4) - m.data());
    Square q{};
    Shape* s = &q;
    std::println("{}", (s + 1) - s);
    int32_t** pp = &p;
    std::println("{}", (pp + 1) - pp);
    return 0;
}

//--- add5-different-objects-in-a-constant.cpp
#include <cstdint>
constexpr int32_t a = 1;
constexpr int32_t b = 2;
constexpr ptrdiff_t same = &a - &a;
constexpr ptrdiff_t d = &a - &b;
int main() { return 0; }

//--- shift1-operands.cpp
#include <cstdint>
enum class E { A };
int main() {
    int32_t x = 1;
    double d = 1.0;
    auto a = x << d;
    auto b = d >> x;
    auto c = x << E::A;
    auto e = &x << 1;
    return 0;
}

//--- shift1-bool-and-char.cpp
#include <cstdint>
int main() {
    bool b = true;
    int32_t x = 1;
    auto a = b << x;
    auto c = x << b;
    auto d = 'a' << x;
    return 0;
}

//--- shift1-type-of-the-result.cpp
#include <array>
#include <concepts>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <typeinfo>
#include <utility>
#include <vector>
int main() {
    uint8_t n8 = 10;
    int64_t n64 = 10;
    int32_t x = 1;
    int64_t y = 1;
    static_assert(std::same_as<decltype(x << n64), int32_t>);
    static_assert(std::same_as<decltype(y << n8), int64_t>);
    static_assert(std::same_as<decltype(1 << n64), int32_t>);
    static_assert(std::same_as<decltype(1 << n8), int32_t>);
    std::println("{} {} {} {}", x << n8, y << n64, 1 << n8, 1 << n64);
    x <<= n64;
    y <<= n8;
    std::println("{} {}", x, y);
    return 0;
}

//--- shift1-no-promotion.cpp
#include <array>
#include <concepts>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <typeinfo>
#include <utility>
#include <vector>
int main() {
    uint8_t u = 200;
    int8_t i = 64;
    std::println("{} {}", u << 1, i << 1);
    return 0;
}

//--- shift1-amount-out-of-range.cpp
#include <cstdint>
int32_t shift(int32_t x, int32_t n) { return x << n; }
int main() { return shift(1, 32); }

//--- shift1-negative-amount.cpp
#include <cstdint>
int32_t shift(int32_t x, int32_t n) { return x >> n; }
int main() { return shift(1, -1); }

//--- shift1-amount-wider-than-the-operand.cpp
#include <cstdint>
uint32_t shift(uint32_t x, uint64_t n) { return x << n; }
int main() { return int32_t(shift(1, 4294967297)); }

//--- shift1-constant.cpp
#include <cstdint>
constexpr int32_t one = 1;
constexpr int32_t width = 32;
constexpr int32_t a = one << width;
constexpr int32_t b = one >> width;
constexpr int32_t c = one << -one;
int main() { return 0; }

//--- shift2-value.cpp
#include <array>
#include <concepts>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <typeinfo>
#include <utility>
#include <vector>
int main() {
    int32_t x = -5;
    std::println("{} {} {}", x << 2, x >> 1, x >> 31);
    int32_t big = 1073741825;
    std::println("{} {}", big << 1, big << 2);
    uint32_t u = 4294967291;
    std::println("{} {}", u << 2, u >> 1);
    constexpr int32_t top = 1 << 31;
    constexpr int32_t neg = -1 << 3;
    std::println("{} {}", top, neg);
    return 0;
}

//--- shift4-order.cpp
#include <array>
#include <concepts>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <typeinfo>
#include <utility>
#include <vector>
int32_t f(int32_t x) { std::print("{} ", x); return x; }
int main() {
    std::println("{}", f(1) << f(3));
    std::println("{}", f(9) >> f(1));
    int32_t i = 1;
    std::println("{}", i++ << i);
    return 0;
}

//--- shift1-closing-angle-brackets.cpp
#include <array>
#include <concepts>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <typeinfo>
#include <utility>
#include <vector>
template <int32_t N> struct Num { static constexpr int32_t v = N; };
template <typename T> struct Box { T t; };
int main() {
    Box<Box<Num<(16 >> 2)>>> b{};
    std::println("{} {} {}", decltype(b.t.t)::v, Num<1 << 4>::v, sizeof(b));
    return 0;
}

//--- op-overloaded.cpp
#include <array>
#include <concepts>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <typeinfo>
#include <utility>
#include <vector>
struct Pt {
    int32_t x;
    int32_t y;
    friend Pt operator+(Pt a, Pt b) { return Pt{a.x + b.x, a.y + b.y}; }
    friend Pt operator*(int32_t k, Pt p) { return Pt{k * p.x, k * p.y}; }
    friend Pt operator*(Pt p, int32_t k) { return k * p; }
    Pt operator<<(int32_t n) const { return Pt{x << n, y << n}; }
    int32_t operator%(int32_t n) const { return x % n; }
};
int main() {
    Pt a{1, 2};
    Pt b{3, 4};
    Pt c = a + 2 * b * (1 + 2) << 1;
    std::println("{} {} {}", c.x, c.y, c % 5);
    return 0;
}

//--- op-deleted-friend.cpp
#include <cstdint>
struct Id {
    int32_t v;
    friend Id operator-(Id a, Id b) = delete;
};
int main() {
    Id a{1};
    auto b = a - a;
    return 0;
}

//--- literal-arithmetic.cpp
#include <array>
#include <concepts>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <typeinfo>
#include <utility>
#include <vector>
int32_t half(uint64_t x) { return int32_t(x >> 32); }
int main() {
    uint64_t m = 0xffffffffffff;
    size_t s = 3;
    uint8_t n = 5;
    std::vector<int32_t> v{};
    v.reserve(4 * 1024);
    v.push_back(7);
    std::println("{} {} {}", m & (1 + 2), m & ~1, m & ~(1 << n));
    std::println("{} {} {}", s < 2 * 2, 1 << 3 == s, true ? s : 1 + 1);
    std::println("{} {}", v[1 - 1], half(1 << n));
    std::println("{}", (2 * 3) * s);
    return 0;
}

//--- literal-arithmetic-in-a-wider-type.cpp
#include <array>
#include <concepts>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <typeinfo>
#include <utility>
#include <vector>
int main() {
    int32_t n = 40;
    int64_t a = 1 << n;
    uint64_t b = 60 * 60 * 24 * 365 * 1000;
    uint64_t c = 1;
    c |= 1 << n;
    std::println("{} {} {}", a, b, c);
    return 0;
}

//--- literal-arithmetic-that-does-not-fit.cpp
#include <cstdint>
int main() {
    uint8_t a = 100 * 3;
    int32_t b = 2147483647 + 1;
    uint32_t c = 3 - 5;
    int32_t d = 1 << 32;
    return 0;
}
