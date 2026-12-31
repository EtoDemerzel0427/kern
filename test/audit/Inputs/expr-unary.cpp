// The C++ twins of test/audit/expr-unary.kn, for utils/audit.py --cxx.

//--- op1-indirection.cpp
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
int main() {
    int32_t x = 5;
    int32_t* p = &x;
    int32_t** pp = &p;
    *p = 6;
    **pp += 1;
    std::println("{} {} {}", x, &*p == p, *&x);
    auto fp = &f;
    std::println("{} {}", (*fp)(1), (**fp)(1));
    const int32_t* c = &x;
    std::println("{} {}", std::same_as<decltype(*p), int32_t&>, std::same_as<decltype(*c), const int32_t&>);
    return 0;
}

//--- op1-indirection-needs-an-object-pointer.cpp
#include <cstdint>
int main() {
    int32_t x = 1;
    *x;
    *nullptr;
    const int32_t* c = &x;
    *c = 2;
    return 0;
}

//--- op1-indirection-through-void.cpp
#include <cstdint>
int main() {
    int32_t x = 1;
    void* v = &x;
    *v;
    return 0;
}

//--- op1-indirection-of-a-lambda.cpp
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
    auto f = [](int32_t x) { return x + 1; };
    std::println("{}", (*f)(1));
    return 0;
}

//--- op3-address.cpp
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
    int32_t a = 1;
    int32_t b = 2;
    static constexpr int32_t k = 3;
};
struct D : S {};
int main() {
    S s;
    const S c;
    D d;
    auto p = &s.b;
    auto q = &c.b;
    auto k = &S::k;
    std::println("{} {} {} {}", *p, *q, *k, *&d.a);
    std::println("{} {}", std::same_as<decltype(p), int32_t*>, std::same_as<decltype(q), const int32_t*>);
    int32_t& r = s.a;
    std::println("{} {}", &r == &s.a, &s.k == &S::k);
    int32_t x = 1;
    std::println("{} {} {}", &++x == &x, &(x = 3) == &x, &(x += 1) == &x);
    std::array<int32_t, 2> a{1, 2};
    std::println("{}", &a[1] - &a[0]);
    return 0;
}

//--- op3-address-of-a-prvalue.cpp
#include <cstdint>
struct S { int32_t a = 1; };
enum class E { A };
int32_t f() { return 1; }
int main() {
    int32_t x = 1;
    &1;
    &f();
    &(x + 1);
    &x++;
    &S{}.a;
    &E::A;
    &nullptr;
    return 0;
}

//--- op3-address-of-a-string-literal.cpp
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
    auto p = &"ab";
    return 0;
}

//--- op3-address-of-a-static-member-function.cpp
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
    static int32_t g() { return 4; }
    static int32_t h(int32_t) { return 1; }
    static int32_t h(char) { return 2; }
};
using F = int32_t(*)(char);
using G = int32_t(*)();
S make() {
    std::println("make");
    return S{};
}
constexpr F K = &S::h;
int main() {
    S s;
    S* p = &s;
    auto a = S::g;
    auto b = &S::g;
    auto c = s.g;
    auto d = &p->g;
    auto e = make().g;
    std::println("{} {} {} {} {} {}", a(), b(), c(), d(), e(), (&S::g)());
    F f = S::h;
    F g = &S::h;
    std::println("{} {} {}", f('a'), g('a'), K('a'));
    std::println("{} {}", std::same_as<decltype(&S::g), G>, a == b);
    return 0;
}

//--- op3-overloaded-static-member-function-through-an-object.cpp
#include <cstdint>
struct S {
    static int32_t h(int32_t) { return 1; }
    static int32_t h(char) { return 2; }
};
using F = int32_t(*)(char);
int main() {
    S s;
    F f = s.h;
    return 0;
}

//--- op3-address-of-a-private-static-member-function.cpp
#include <cstdint>
class C {
    static int32_t g() { return 4; }
public:
    int32_t x = 0;
};
int main() {
    C c;
    auto a = &C::g;
    auto b = c.g;
    return 0;
}

//--- op4-pointer-to-member.cpp
#include <cstdint>
struct S {
    int32_t a = 1;
    int32_t m() { return 5; }
};
int main() {
    auto p = &S::a;
    auto q = &S::m;
    return 0;
}

//--- op4-qualified-name-in-a-member-function.cpp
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
    int32_t a = 1;
    int32_t* f() { return &a; }
    int32_t* g() { return &(S::a); }
};
int main() {
    S s;
    std::println("{} {}", s.f() == &s.a, s.g() == &s.a);
    return 0;
}

//--- op5-overloaded-address.cpp
struct S {
    S* operator&() { return nullptr; }
};
int main() { return 0; }

//--- op6-address-of-an-overloaded-function.cpp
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
int32_t f(int32_t x) { return x; }
int32_t f(char x) { return 100; }
using F = int32_t(*)(char);
int main() {
    F p = &f;
    F q = &(f);
    std::println("{} {}", p('a'), q('a'));
    return 0;
}

//--- op6-which-function-is-not-known.cpp
#include <cstdint>
int32_t f(int32_t x) { return x; }
int32_t f(char x) { return 100; }
int main() {
    auto p = &f;
    return 0;
}

//--- op7-plus.cpp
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
    int32_t x = 1;
    double d = 1.5;
    std::println("{} {} {}", +x, +d, std::same_as<decltype(+x), int32_t>);
    return 0;
}

//--- op7-plus-of-a-pointer.cpp
#include <cstdint>
int32_t f(int32_t x) { return x + 1; }
int main() {
    int32_t x = 1;
    int32_t* p = &x;
    auto q = +p;
    auto g = +f;
    auto h = +[](int32_t v) { return v * 2; };
    return 0;
}

//--- op7-pointer-to-a-lambda.cpp
#include <cstdint>
#include <print>
using U = int32_t(*)(int32_t);
template<typename T> using Unary = T(*)(T);
template<typename T> T on(Unary<T> f, T x) { return f(x); }
int main() {
    U a = [](int32_t v) { return v * 2; };
    auto b = U{[](int32_t v) { return v * 3; }};
    std::println("{} {}", a(4), b(4));
    std::println("{}", on<int32_t>([](int32_t v) { return v * 4; }, 4));
    return 0;
}

//--- op7-plus-of-a-lambda-that-captures.cpp
#include <cstdint>
int main() {
    int32_t x = 1;
    auto h = +[x](int32_t v) { return v * x; };
    return 0;
}

//--- op7-no-promotion.cpp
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
    int8_t a = 5;
    uint8_t u = 200;
    std::println("{} {} {}", sizeof(+a), sizeof(-a), sizeof(~u));
    return 0;
}

//--- op8-minus.cpp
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
    int32_t x = 3;
    uint32_t u = 1;
    double d = 0.0;
    std::println("{} {} {} {}", -x, - -x, -u, -d);
    std::println("{} {}", -2147483648, -x * 2);
    return 0;
}

//--- op8-minus-of-a-pointer.cpp
#include <cstdint>
int main() {
    int32_t x = 0;
    int32_t* p = &x;
    -p;
    -nullptr;
    return 0;
}

//--- op8-minus-of-bool-and-char.cpp
int main() {
    bool b = true;
    char c = 'a';
    -b;
    +c;
    return 0;
}

//--- op9-not.cpp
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
struct B {
    bool v;
    operator bool() const { return v; }
};
int main() {
    B b{true};
    std::optional<int32_t> o;
    std::println("{} {} {} {}", !true, !b, !!b, !o);
    std::println("{}", std::same_as<decltype(!b), bool>);
    return 0;
}

//--- op9-not-of-a-number-or-pointer.cpp
#include <cstdint>
int main() {
    int32_t x = 0;
    int32_t* p = &x;
    !x;
    !p;
    return 0;
}

//--- op10-complement.cpp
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
    int32_t x = 5;
    uint32_t u = 0;
    std::println("{} {} {}", ~x, ~u, ~~x);
    return 0;
}

//--- op10-complement-of-a-float.cpp
#include <cstdint>
int main() {
    ~1.5;
    int32_t x = 0;
    ~&x;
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
struct V {
    int32_t x;
    V operator-() const { return V{-x}; }
    V operator+() const { return *this; }
    int32_t operator*() const { return x * 100; }
    V operator~() const { return V{~x}; }
    bool operator!() const { return x == 0; }
    V& operator++() { ++x; return *this; }
    V& operator--() { --x; return *this; }
};
int main() {
    V v{3};
    std::println("{} {} {} {} {}", (-v).x, (+v).x, *v, (~v).x, !v);
    std::println("{}", (++v).x);
    std::println("{}", (--v).x);
    return 0;
}

//--- op-through-a-conversion-function.cpp
#include <cstdint>
struct W {
    int32_t x;
    operator int32_t() const { return x; }
};
int main() {
    W w{3};
    int32_t y = -w;
    return y;
}

//--- incr1-prefix.cpp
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
    int32_t x = 1;
    ++x = 5;
    ++++x;
    int32_t& r = --x;
    std::println("{} {}", x, &r == &x);
    double d = 1.5;
    --d;
    float f = 1.0f;
    ++f;
    std::println("{} {}", d, f);
    std::array<int32_t, 3> a{1, 2, 3};
    int32_t* p = a.data();
    std::println("{} {}", *++p, -*--p);
    uint8_t u = 255;
    ++u;
    std::println("{}", u);
    return 0;
}

//--- incr1-operand.cpp
#include <cstdint>
struct S {};
enum class E { A };
int main() {
    bool b = true;
    ++b;
    const int32_t c = 1;
    ++c;
    ++5;
    E e = E::A;
    ++e;
    S s;
    ++s;
    int32_t x = 1;
    ++x++;
    return 0;
}

//--- incr2-decrement-of-bool.cpp
int main() {
    bool b = true;
    --b;
    return 0;
}

//--- await-co-await.cpp
int main() {
    co_await 1;
    return 0;
}

//--- sizeof1-type.cpp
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
struct S { int32_t a; char c; };
struct Empty {};
int main() {
    std::println("{} {} {} {}", sizeof(S), sizeof(Empty), sizeof(bool), sizeof(char));
    std::println("{} {}", sizeof(int32_t*), sizeof(std::array<int32_t, 3>));
    return 0;
}

//--- sizeof1-expression.cpp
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
    int32_t a;
    char c;
    static constexpr int64_t k = 2;
    int16_t get() const { return 1; }
    size_t sizes() const { return sizeof a + sizeof(c) + sizeof(*this) + sizeof this->a; }
};
int32_t f() {
    std::println("not called");
    return 1;
}
constexpr S C{1, 'a'};
constexpr size_t K = sizeof(C) + sizeof C.a;
int main() {
    int32_t x = 1;
    int32_t& r = x;
    int32_t* p = nullptr;
    S s{1, 'a'};
    std::println("{} {} {} {}", sizeof(x), sizeof x, sizeof(s.c), sizeof(f()));
    std::println("{} {} {} {}", sizeof r, sizeof p, sizeof *p, sizeof(p[3]));
    std::println("{} {} {} {}", sizeof(S::a), sizeof(S::k), sizeof(S{}), sizeof(s.get()));
    std::println("{} {} {} {}", sizeof x + 1, sizeof -x, sizeof(x) * 2, sizeof (s).c);
    std::println("{} {} {}", sizeof(x++), x, sizeof sizeof x);
    std::println("{} {} {} {}", sizeof 'a', sizeof true, sizeof 1.5, sizeof 1.5f);
    std::println("{} {}", sizeof(int64_t(3)), sizeof(static_cast<int8_t>(3)));
    std::println("{} {}", K, s.sizes());
    std::array<int32_t, sizeof(x)> arr{};
    static_assert(sizeof(x) == 4);
    std::println("{}", arr.size());
    return 0;
}

//--- sizeof1-in-a-template.cpp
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
struct S { int32_t a; char c; };
template<typename T>
size_t one(const T& t) { return sizeof(t) + sizeof t.a; }
template<typename... Ts>
size_t all(Ts... xs) { return (sizeof(xs) + ... + 0); }
int main() {
    std::println("{} {}", one(S{1, 'a'}), all(1, 'a', 2.0));
    return 0;
}

//--- sizeof1-operand.cpp
#include <cstdint>
struct S {
    int32_t a;
    int32_t m() { return 1; }
    static int32_t g() { return 1; }
};
int32_t f(int32_t x) { return x; }
void v() {}
int main() {
    auto fp = f;
    sizeof(S::m);
    sizeof(y);
    return 0;
}

//--- sizeof1-function-or-void.cpp
#include <cstdint>
struct S { static int32_t g() { return 1; } };
int32_t f(int32_t x) { return x; }
void v() {}
int main() {
    auto fp = f;
    sizeof(f);
    sizeof(*fp);
    sizeof(S::g);
    sizeof(v());
    sizeof(void);
    return 0;
}

//--- sizeof1-type-of-a-function.cpp
struct S {};
int main() {
    sizeof(S());
    return 0;
}

//--- sizeof1-type-without-parentheses.cpp
#include <cstdint>
int main() {
    auto a = sizeof int32_t;
    return 0;
}

//--- sizeof1-function-pointer-type.cpp
#include <cstdint>
int main() {
    auto a = sizeof(int32_t(*)(int32_t));
    return a == 8 ? 0 : 1;
}

//--- sizeof1-lambda-does-not-capture.cpp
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
    int32_t m;
    size_t f() const {
        auto l = [] { return sizeof(m) + sizeof(this->m) + sizeof(get()); };
        return l();
    }
    bool g() const {
        auto l = [] { return std::same_as<decltype((m)), const int32_t&>; };
        return l();
    }
    size_t h() {
        auto l = [&] { return sizeof(m); };
        return sizeof(l);
    }
    int16_t get() const { return 1; }
};
template<typename T>
size_t outer(T t) {
    auto l = [](auto y) {
        decltype(t) z = T{};
        return sizeof(t) + sizeof(y) + sizeof(z);
    };
    return l('a');
}
int main() {
    int32_t x = 1;
    auto a = [] { return sizeof(x); };
    auto b = [=] { return sizeof x; };
    auto c = [] { decltype(x) y = 3; return y; };
    auto d = [] { return [] { return sizeof(x); }; };
    auto e = [=] { return sizeof(x) + size_t(x); };
    std::println("{} {} {} {} {}", a(), b(), c(), d()(), e());
    std::println("{} {} {} {}", sizeof(a), sizeof(b), sizeof(d), sizeof(e));
    auto f = [] { return std::same_as<decltype((x)), int32_t&>; };
    auto g = [=] { return std::same_as<decltype((x)), const int32_t&>; };
    auto h = [=] mutable { return std::same_as<decltype((x)), int32_t&>; };
    std::println("{} {} {}", f(), g(), h());
    S s{1};
    std::println("{} {} {} {}", s.f(), s.g(), s.h(), outer(1.5));
    return 0;
}

//--- sizeof1-lambda-still-has-to-capture.cpp
#include <cstdint>
int main() {
    int32_t x = 1;
    auto a = [] { return sizeof(x) + size_t(x); };
    return 0;
}

//--- sizeof1-lambda-pack.cpp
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
template<typename... Ts>
size_t f(Ts... xs) {
    auto l = [] { return (sizeof(xs) + ... + 0); };
    auto m = [=] { return [] { return (sizeof(xs) + ... + 0); }; };
    auto n = [xs...] { return [] { return (sizeof(xs) + ... + 0); }; };
    return l() * 10000 + m()() * 100 + n()() + sizeof(l) + sizeof(m);
}
int main() {
    std::println("{}", f(1, 'a'));
    return 0;
}

//--- sizeof2-reference-and-padding.cpp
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
struct A { int64_t x; char c; };
struct B : A { char d; };
int main() {
    std::println("{} {} {}", sizeof(int32_t&), sizeof(A), sizeof(std::array<A, 2>));
    return 0;
}

//--- sizeof4-pack.cpp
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
template<typename... Ts>
size_t count(Ts... xs) { return sizeof...(Ts) * 10 + sizeof...(xs); }
int main() {
    std::println("{} {}", count(), count(1, 'a', 2.0));
    return 0;
}

//--- sizeof5-type.cpp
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
    int32_t x = 1;
    std::println("{} {}", std::same_as<decltype(sizeof(int32_t)), size_t>, std::same_as<decltype(sizeof x), size_t>);
    return 0;
}

//--- alignof1-type.cpp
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
struct S { int32_t a; char c; };
int main() {
    int64_t x = 1;
    std::println("{} {} {}", alignof(S), alignof(const int64_t&), alignof(std::array<int64_t, 3>));
    std::println("{} {}", alignof(decltype(x)), std::same_as<decltype(alignof(S)), size_t>);
    return 0;
}

//--- alignof1-void.cpp
int main() {
    auto a = alignof(void);
    return 0;
}

//--- alignof1-expression.cpp
#include <cstdint>
int main() {
    int32_t x = 1;
    auto a = alignof(x);
    return 0;
}

//--- noexcept-operator.cpp
int main() {
    bool b = noexcept(1 + 1);
    return 0;
}

//--- new-delete.cpp
#include <cstdint>
int main() {
    int32_t* p = new int32_t(3);
    delete p;
    return 0;
}
