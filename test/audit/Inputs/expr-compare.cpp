// The C++ twins of test/audit/expr-compare.kn, for utils/audit.py --cxx.

//--- spaceship4-numbers-and-enums.cpp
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
enum class E : uint8_t { A, B };
int main() {
    int32_t a = 1;
    uint32_t u = 4294967295;
    double n = 0.0;
    n = n / n;
    static_assert(std::same_as<decltype(a <=> 2), std::strong_ordering>);
    static_assert(std::same_as<decltype(n <=> 2.0), std::partial_ordering>);
    std::println("{} {}", (a <=> 2) == std::strong_ordering::less, (a <=> 1) == std::strong_ordering::equal);
    std::println("{} {}", (E::B <=> E::A) == std::strong_ordering::greater, std::is_gt(u <=> uint32_t(1)));
    std::println("{} {}", ('a' <=> 'b') == std::strong_ordering::less, std::is_lt(1.0 <=> 2.0));
    std::println("{} {}", (n <=> n) == std::partial_ordering::unordered, std::is_eq(-0.0 <=> 0.0));
    return 0;
}

//--- spaceship6-pointers.cpp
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
struct A { int32_t a; };
struct B { int32_t b; };
struct D : A, B {};
int main() {
    std::array<int32_t, 3> xs{1, 2, 3};
    int32_t* p = xs.data();
    const int32_t* q = p + 1;
    D d{A{1}, B{2}};
    B* b = &d;
    D* whole = &d;
    void* v = whole;
    static_assert(std::same_as<decltype(p <=> q), std::strong_ordering>);
    std::println("{} {} {}", std::is_lt(p <=> q), std::is_gt(q <=> p), std::is_eq(p <=> p));
    std::println("{} {}", std::is_eq(b <=> whole), std::is_eq(whole <=> v));
    return 0;
}

//--- spaceship3-bool.cpp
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
    auto a = true <=> 1;
    return 0;
}

//--- spaceship4-two-bools.cpp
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
    auto a = true <=> false;
    return 0;
}

//--- spaceship7-operands.cpp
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
enum class F { A };
struct S { int32_t v; };
int32_t g() { return 1; }
int main() {
    int32_t x = 1;
    int32_t* p = &x;
    double* q = nullptr;
    S s{1};
    auto a = E::A <=> F::A;
    auto b = E::A <=> 0;
    auto c = p <=> nullptr;
    auto d = nullptr <=> nullptr;
    auto e = &g <=> &g;
    auto f = p <=> q;
    auto h = s <=> s;
    auto i = (x <=> 1) <=> 2;
    return 0;
}

//--- spaceship8-without-std.cpp
#include <cstdint>
int main() {
    int32_t a = 1;
    auto r = a <=> 2;
    return 0;
}

//--- spaceship1-precedence.cpp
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
    int32_t a = 1;
    std::println("{}", a << 1 <=> 2 == std::strong_ordering::equal);
    std::println("{}", a + 1 <=> a == std::strong_ordering::greater);
    return 0;
}

//--- rel2-numbers.cpp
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
enum class E { A, B };
int main() {
    double n = 0.0;
    n = n / n;
    uint8_t u = 200;
    static_assert(std::same_as<decltype(u < 1), bool>);
    std::println("{} {} {} {}", 1 < 2, 2 <= 2, 1 > 2, 1 >= 2);
    std::println("{} {} {} {}", n < 1.0, n > 1.0, n <= n, n >= n);
    std::println("{} {} {}", E::A < E::B, 'a' >= 'b', u > 100);
    return 0;
}

//--- rel1-chain.cpp
#include <cstdint>
int main() {
    int32_t a = 1;
    bool b = 0 < a < 3;
    return 0;
}

//--- rel3-operands.cpp
#include <cstdint>
enum class E { A };
enum class F { A };
int32_t g() { return 1; }
int main() {
    int32_t x = 1;
    int32_t* p = &x;
    double* q = nullptr;
    bool a = p < q;
    bool b = p < nullptr;
    bool c = nullptr <= nullptr;
    bool d = E::A < F::A;
    bool e = E::A >= 1;
    bool f = p > 0;
    return 0;
}

//--- rel3-functions-and-bool.cpp
#include <cstdint>
int32_t g() { return 1; }
int main() {
    bool a = &g <= &g;
    bool b = false < true;
    return 0;
}

//--- rel4-pointers.cpp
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
struct A { int32_t a; };
struct B { int32_t b; };
struct D : A, B { int32_t d; int32_t e; };
int main() {
    std::array<int32_t, 3> xs{1, 2, 3};
    int32_t* p = xs.data();
    const int32_t* q = p + 2;
    D d{A{1}, B{2}, 3, 4};
    B* b = &d;
    int32_t* null = nullptr;
    std::println("{} {} {} {}", p < q, q > p, p >= q, p + 3 > q);
    std::println("{} {}", &d.d < &d.e, &d.e <= &d.d);
    std::println("{} {} {}", b <= &d, b < &d, null <= null);
    return 0;
}

//--- rel4-constant.cpp
#include <cstdint>
struct P { int32_t a; int32_t b; };
constexpr P s{1, 2};
constexpr int32_t x = 1;
constexpr int32_t y = 2;
static_assert(&s.a < &s.b);
static_assert(&x != &y);
constexpr bool c = &x < &y;
int main() { return 0; }

//--- eq3-pointers.cpp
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
struct A { int32_t a; };
struct B { int32_t b; };
struct D : A, B {};
int32_t f() { return 1; }
int32_t g() { return 2; }
int main() {
    D d{A{1}, B{2}};
    D* whole = &d;
    B* b = whole;
    const B* cb = b;
    void* v = whole;
    std::println("{} {} {}", b == whole, cb == whole, v == whole);
    D* none = nullptr;
    B* no_b = nullptr;
    std::println("{} {} {}", none == no_b, nullptr != b, nullptr == nullptr);
    auto fp = &f;
    std::println("{} {} {}", fp == f, fp != g, fp == nullptr);
    return 0;
}

//--- type4-composite-pointer.cpp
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
struct A { int32_t a; };
struct B { int32_t b; };
struct D : A, B {};
int main() {
    const D d{A{1}, B{2}};
    B b{3};
    B* pb = &b;
    std::println("{} {}", &d == pb, &d != pb);
    int32_t x = 1;
    int32_t* p = &x;
    const int32_t* cp = &x;
    int32_t** pp = &p;
    const int32_t** cpp = &cp;
    std::println("{} {}", pp == cpp, **(true ? pp : cpp));
    static_assert(std::same_as<decltype(true ? pp : cpp), const int32_t* const*>);
    static_assert(std::same_as<decltype(true ? &d : pb), const B*>);
    const void* v = &d;
    static_assert(std::same_as<decltype(true ? v : p), const void*>);
    return 0;
}

//--- eq2-operands.cpp
#include <cstdint>
enum class E { A };
enum class F { A };
struct S { int32_t v; };
struct T {};
int32_t f() { return 1; }
int32_t g(int32_t x) { return x; }
int main() {
    int32_t x = 1;
    int32_t* p = &x;
    double* q = nullptr;
    S s{1};
    T* t = nullptr;
    void* v = nullptr;
    bool a = p == q;
    bool b = &f == &g;
    bool c = E::A == F::A;
    bool d = E::A == 0;
    bool e = &s == t;
    bool h = s == s;
    bool i = p == x;
    return 0;
}

//--- eq7-numbers.cpp
#include <cstdint>
int main() {
    int32_t x = 1;
    uint32_t u = 1;
    int32_t* p = &x;
    bool a = x == u;
    bool b = x == 1.0;
    bool c = true == 1;
    bool d = 'a' == 97;
    bool e = p == 0;
    return 0;
}

//--- bit1-values.cpp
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
    uint32_t a = 0xF0F0;
    uint32_t b = 0xFF00;
    int32_t n = -1;
    int32_t m = 6;
    std::println("{:x} {:x} {:x}", a & b, a ^ b, a | b);
    std::println("{} {} {}", n & m, n ^ m, n | m);
    std::println("{} {}", 1 | 6 ^ 3 & 2, (1 | 6) ^ 3);
    return 0;
}

//--- bit1-operands.cpp
#include <cstdint>
enum class E { A };
int main() {
    double d = 1.0;
    int32_t x = 1;
    auto a = d & d;
    auto b = E::A | E::A;
    auto c = &x ^ x;
    return 0;
}

//--- bit1-bool-and-char.cpp
#include <cstdint>
int main() {
    bool b = true;
    int32_t x = 1;
    auto a = b & b;
    auto c = 'a' | 'b';
    auto d = x & 2 == 2;
    b |= b;
    return 0;
}

//--- log1-short-circuit.cpp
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
struct Flag {
    bool on;
    operator bool() const { return on; }
};
bool t(int32_t n, bool r) {
    std::print("{} ", n);
    return r;
}
int main() {
    bool a = t(1, false) && t(2, true);
    bool b = t(3, true) || t(4, true);
    bool c = t(5, true) || t(6, true) && t(7, false);
    std::println("{} {} {}", a, b, c);
    std::println("{} {}", Flag{true} && Flag{false}, Flag{false} || true);
    static_assert(std::same_as<decltype(Flag{true} && Flag{true}), bool>);
    return 0;
}

//--- log1-numbers-and-pointers.cpp
#include <cstdint>
int main() {
    int32_t x = 1;
    int32_t* p = &x;
    bool a = x && true;
    bool b = p || false;
    return 0;
}

//--- cond1-grouping.cpp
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
int32_t f(int32_t x) {
    std::print("{} ", x);
    return x;
}
int main() {
    bool c = false;
    int32_t x = 5;
    int32_t y = 6;
    c ? x : y = 11;
    (c ? x : y) += 1;
    std::println("{} {}", x, y);
    std::println("{}", c ? 1 : !c ? 2 : 3);
    std::println("{}", f(1) > 0 ? f(2) : f(3));
    return 0;
}

//--- cond2-void.cpp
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
void a() { std::print("a "); }
void b() { std::print("b "); }
void f(bool c) { return c ? a() : b(); }
int main() {
    bool c = false;
    c ? a() : b();
    f(true);
    static_assert(std::same_as<decltype(c ? a() : b()), void>);
    std::println("");
    return 0;
}

//--- cond2-void-and-a-value.cpp
void a() {}
int main() {
    bool c = false;
    c ? a() : 1;
    return 0;
}

//--- cond4-const.cpp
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
struct S { int32_t v; };
int main() {
    bool c = true;
    S a{1};
    const S b{2};
    const S& r = c ? a : b;
    a.v = 7;
    int32_t i = 1;
    const int32_t j = 2;
    std::println("{} {}", r.v, &(c ? i : j) == &i);
    static_assert(std::same_as<decltype((c ? i : j)), const int32_t&>);
    static_assert(std::same_as<decltype((c ? a : b)), const S&>);
    static_assert(std::same_as<decltype(c ? S{1} : b), const S>);
    static_assert(std::same_as<decltype(c ? std::move(a) : std::move(b)), const S&&>);
    return 0;
}

//--- cond4-base.cpp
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
struct A { int32_t a; };
struct B { int32_t b; };
struct D : A, B {};
struct Shape {
    virtual int32_t sides() const { return 0; }
    virtual ~Shape() = default;
};
struct Square : Shape {
    int32_t sides() const override { return 4; }
};
constexpr int32_t pick(bool c) {
    D d{A{1}, B{2}};
    B b{4};
    return (c ? d : b).b;
}
int main() {
    bool c = true;
    D d{A{1}, B{2}};
    B b{4};
    B& r = c ? d : b;
    r.b = 9;
    static_assert(std::same_as<decltype((c ? d : b)), B&>);
    static_assert(pick(true) == 2 && pick(false) == 4);
    Square q{};
    Shape s{};
    std::println("{} {} {}", d.b, (c ? q : s).sides(), (c ? s : q).sides());
    static_assert(std::same_as<decltype(c ? std::move(b) : std::move(d)), B&&>);
    return 0;
}

//--- cond4-slicing.cpp
#include <cstdint>
struct B { int32_t b; };
struct D : B {};
int main() {
    bool c = true;
    D d{B{1}};
    B b = c ? d : B{2};
    return b.b;
}

//--- cond4-class-conversion.cpp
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
struct M {
    int32_t v;
    M(int32_t x) : v{x} {}
};
struct N {
    int32_t v;
    operator int32_t() const { return v; }
};
int main() {
    bool c = false;
    M m{3};
    int32_t i = 4;
    N n{5};
    M a = c ? m : i;
    M b = c ? 8 : m;
    int32_t d = c ? i : n;
    std::println("{} {} {}", a.v, b.v, d);
    static_assert(std::same_as<decltype(c ? m : i), M>);
    static_assert(std::same_as<decltype(c ? n : i), int32_t>);
    std::string s = "abc";
    std::string t = c ? s : "def";
    std::string u = c ? "x" : s;
    std::optional<int32_t> o = c ? std::optional<int32_t>{1} : std::nullopt;
    std::println("{} {} {}", t, u, o.has_value());
    return 0;
}

//--- cond4-both-ways.cpp
#include <cstdint>
struct A;
struct B {
    int32_t v;
    B(int32_t x) : v{x} {}
    B(const A& a);
};
struct A {
    int32_t v;
    A(int32_t x) : v{x} {}
    A(const B& b) : v{b.v} {}
};
B::B(const A& a) : v{a.v} {}
struct C { int32_t v; };
int main() {
    bool c = true;
    A a{1};
    B b{2};
    C d{3};
    (c ? a : b).v;
    (c ? a : d).v;
    return 0;
}

//--- cond5-given-up.cpp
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
    S(int32_t x) : v{x} {}
    S(const S& o) : v{o.v} { std::print("copy "); }
    S(S&& o) : v{o.v} { std::print("move "); }
};
int main() {
    bool c = true;
    S a{1};
    S b{2};
    S&& x = c ? std::move(a) : std::move(b);
    std::println("{}", &x == &a);
    S r = c ? std::move(a) : std::move(b);
    S q = c ? a : S{3};
    S p = c ? S{4} : S{5};
    S o = c ? std::move(a) : b;
    std::println("{}", r.v + q.v + p.v + o.v);
    static_assert(std::same_as<decltype(c ? std::move(a) : std::move(b)), S&&>);
    static_assert(std::same_as<decltype(c ? std::move(a) : b), S>);
    return 0;
}

//--- cond5-extended-temporary.cpp
#include <cstdint>
#include <print>
#include <utility>
struct T {
    int32_t v;
    T(int32_t x) : v{x} {}
    ~T() { std::print("~{} ", v); }
};
int main() {
    T b{1};
    for (int32_t i = 0; i < 2; ++i) {
        const T& r = i == 0 ? static_cast<T&&>(T{4}) : std::move(b);
        std::println("{}", r.v);
    }
    return 0;
}

//--- cond6-copy-that-is-deleted.cpp
#include <cstdint>
struct S {
    int32_t v;
    S(int32_t x) : v{x} {}
    S(const S&) = delete;
};
int main() {
    bool c = true;
    S a{1};
    return (c ? a : S{2}).v;
}

//--- cond7-pointers.cpp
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
int32_t f(int32_t x) { return x + 1; }
int32_t g(int32_t x) { return x + 2; }
int main() {
    bool c = false;
    int32_t x = 1;
    const int32_t* q = &x;
    auto p = c ? nullptr : &x;
    std::println("{} {}", *p, (c ? &f : g)(1));
    static_assert(std::same_as<decltype(c ? &x : q), const int32_t*>);
    static_assert(std::same_as<decltype(c ? nullptr : nullptr), decltype(nullptr)>);
    int32_t* n = c ? nullptr : nullptr;
    std::println("{}", n == nullptr);
    return 0;
}

//--- cond7-different-types.cpp
#include <cstdint>
enum class E { X };
enum class F { X };
struct A { int32_t v; };
int main() {
    bool c = true;
    A a{1};
    int32_t i = 1;
    double d = 1.0;
    int32_t* p = &i;
    double* q = &d;
    auto x1 = c ? a : i;
    auto x2 = c ? E::X : F::X;
    auto x3 = c ? p : q;
    auto x4 = c ? i : p;
    auto x5 = c ? E::X : 1;
    return 0;
}

//--- cond7-numbers.cpp
#include <cstdint>
int main() {
    bool c = true;
    int32_t i = 1;
    double d = 1.0;
    auto x1 = c ? i : d;
    auto x2 = c ? i : int64_t(1);
    auto x3 = c ? true : 1;
    auto x4 = i ? 1 : 2;
    return 0;
}

//--- cond1-temporaries.cpp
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
struct T {
    int32_t v;
    T(int32_t x) : v{x} {}
    ~T() { std::print("~{} ", v); }
};
int main() {
    bool c = false;
    std::println("{}", (c ? T{1} : T{2}).v);
    const T& r = c ? T{3} : T{4};
    std::println("{}", r.v);
    return 0;
}

//--- cond-returned-reference.cpp
#include <cstdint>
constexpr int32_t kept = 1;
const int32_t& f(bool c) {
    const int32_t local = 1;
    return c ? kept : local;
}
const int32_t& g(bool c, const int32_t& a) { return c ? kept : a; }
int main() { return 0; }

//--- yield1-co-yield.cpp
#include <cstdint>
int32_t f(int32_t x) {
    co_yield x;
    return 1;
}
int main() { return 0; }

//--- throw1-throw.cpp
#include <cstdint>
int32_t f(int32_t x) {
    if (x > 5)
        throw 5;
    return x > 0 ? x : throw x;
}
int32_t g() {
    throw;
}
int main() { return 0; }

//--- ass1-result.cpp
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
    int32_t a = 0;
    int32_t b = 0;
    a = b = 3;
    (a = 4) = 5;
    (a += 1) *= 2;
    std::println("{} {}", a, b);
    a = 10;
    a -= 3;
    a *= 2;
    a /= 3;
    a %= 3;
    a |= 8;
    a &= 12;
    a ^= 5;
    a <<= 2;
    a >>= 1;
    std::println("{}", a);
    static_assert(std::same_as<decltype(a = 1), int32_t&>);
    static_assert(std::same_as<decltype(a += 1), int32_t&>);
    a = 1;
    a += a += 2;
    std::println("{}", a);
    return 0;
}

//--- ass1-order.cpp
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
size_t at(size_t i) {
    std::print("at{} ", i);
    return i;
}
int32_t value(int32_t x) {
    std::print("value{} ", x);
    return x;
}
int main() {
    std::array<int32_t, 3> xs{1, 2, 3};
    xs[at(0)] = value(7);
    xs[at(1)] += value(8);
    std::println("{} {}", xs[0], xs[1]);
    int32_t i = 1;
    i = i++ + 1;
    std::println("{}", i);
    return 0;
}

//--- ass1-left-operand.cpp
#include <cstdint>
struct K { const int32_t c; };
int32_t f() { return 1; }
int main() {
    const int32_t c = 1;
    int32_t a = 1;
    K k{1};
    K k2{2};
    c = 2;
    c += 2;
    5 = a;
    f() = 2;
    a + 1 = 2;
    k = k2;
    f = f;
    return 0;
}

//--- ass3-conversions.cpp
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
struct M {
    int32_t v;
    M(int32_t x) : v{x} {}
};
struct B { int32_t b; };
struct D : B {};
int main() {
    int64_t w = 1;
    int32_t n = 2;
    w = n;
    M m{1};
    m = 5;
    D d{B{3}};
    B* b = nullptr;
    b = &d;
    const int32_t* p = nullptr;
    p = &n;
    double x = 0.0;
    x = 1.5f;
    std::println("{} {} {} {} {}", w, m.v, b->b, *p, x);
    p = nullptr;
    std::println("{}", p == nullptr);
    return 0;
}

//--- ass3-no-conversion.cpp
#include <cstdint>
enum class E { A };
struct S { int32_t v; };
int main() {
    int32_t a = 1;
    int32_t* p = &a;
    const int32_t* q = &a;
    E e = E::A;
    S s{1};
    a = p;
    p = q;
    e = 0;
    a = E::A;
    s = 1;
    return 0;
}

//--- ass3-narrowing.cpp
#include <cstdint>
int main() {
    int32_t a = 1;
    bool b = true;
    uint8_t u = 1;
    a = 1.5;
    b = 2;
    u = a;
    u += a;
    return 0;
}

//--- ass6-compound.cpp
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
    uint8_t u = 250;
    u += 10;
    uint32_t w = 1;
    w -= 2;
    double d = 1.0;
    d /= 4.0;
    d += 1.5f;
    std::array<int32_t, 3> xs{1, 2, 3};
    int32_t* p = xs.data();
    p += 2;
    p -= 1;
    int64_t n = 1;
    p += n;
    std::println("{} {} {} {}", u, w, d, *p);
    return 0;
}

//--- ass6-operands.cpp
#include <cstdint>
enum class E { A };
int main() {
    int32_t a = 1;
    int32_t* p = &a;
    void* v = p;
    E e = E::A;
    p *= 2;
    p += p;
    p += 1.0;
    e += 1;
    a <<= 1.0;
    return 0;
}

//--- ass8-braces.cpp
#include <cstdint>
struct P { int32_t x; int32_t y; };
int main() {
    int32_t a = 1;
    P p{1, 2};
    a = {5};
    a = {};
    p = {3, 4};
    p = P{3, 4};
    return 0;
}

//--- comma1-operator.cpp
#include <cstdint>
int32_t g() { return 1; }
int main() {
    int32_t a = 1;
    int32_t b = 2;
    a = 1, b = 2;
    int32_t c = (g(), b);
    for (int32_t i = 0; i < 3; ++i, ++a)
        c += i;
    if (g(), b == 2)
        c += 1;
    return g(), c;
}

//--- comma2-two-variables-in-a-for.cpp
#include <cstdint>
int main() {
    int32_t n = 0;
    for (int32_t i = 0, j = 9; i < j; ++i, --j) {
        n += i + j;
    }
    return n;
}

//--- comma2-separators.cpp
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
int32_t sum(int32_t a, int32_t b) { return a + b; }
template <typename... T> void show(T... xs) { (std::print("{} ", xs), ...); }
int main() {
    std::array<int32_t, 2> xs{1, 2};
    show(sum(1, 2), xs[1]);
    std::println("");
    return 0;
}
