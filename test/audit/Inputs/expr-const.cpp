// The C++ twins of test/audit/expr-const.kn, for utils/audit.py --cxx.

//--- p2-constinit-non-literal.cpp
#include <print>
struct S {
    int v;
    constexpr S(int x) : v(x) {}
    ~S() {}
};
constinit S s{3};
int main() { std::println("{}", s.v); }

//--- p3-const-local.cpp
#include <array>
#include <print>
int main() {
    const int n = 5;
    static_assert(n == 5);
    std::array<int, n> a{};
    std::println("{}", a.size());
}

//--- p3-const-local-not-constant.cpp
int f(int a) {
    const int n = a;
    static_assert(n == 1);
    return n;
}
int main() { return f(1) - 1; }

//--- p3-plain-local.cpp
int main() {
    int n = 5;
    static_assert(n == 5);
}

//--- p3-const-double-local.cpp
int main() {
    const double d = 1.0;
    static_assert(d == 1.0);
}

//--- p4-string-literal.cpp
#include <print>
#include <string_view>
constexpr std::string_view s = "abc";
static_assert(s[1] == 'b');
int main() { std::println("{}", s); }

//--- p4-extended-temporary.cpp
#include <print>
constexpr const int& r = 5;
static_assert(r == 5);
int main() { std::println("{}", r); }

//--- p4-mutable-member.cpp
struct M { mutable int m; int k; };
constexpr M cm{1, 2};
static_assert(cm.k == 2);
static_assert(cm.m == 1);
int main() {}

//--- p5.1-this.cpp
struct S {
    int v = 1;
    int f() {
        constexpr int a = v;
        return a;
    }
};
int main() { S s{}; return s.f() - 1; }

//--- p5.2-static-local.cpp
constexpr int f() {
    static int n = 0;
    return n;
}
static_assert(f() == 0);
int main() {}

//--- p5.2-static-constexpr-local.cpp
#include <array>
#include <print>
constexpr int f() {
    static constexpr int x = 5;
    static constexpr std::array<int, 2> c = {1, 2};
    return x + c[1];
}
static_assert(f() == 7);
int main() { std::println("{}", f()); }

//--- p5.2-static-const-local.cpp
constexpr int f() {
    static const int x = 5;
    return x;
}
static_assert(f() == 5);
int main() {}

//--- p5.2-static-not-reached.cpp
#include <print>
constexpr int f(bool b) {
    if (b) {
        static int n = 0;
        return ++n;
    }
    return 10;
}
static_assert(f(false) == 10);
int main() { std::println("{} {}", f(true), f(false)); }

//--- p5.3-non-constexpr-call.cpp
int g() { return 1; }
constexpr int f() { return g(); }
static_assert(f() == 1);
int main() {}

//--- p5.3-non-constexpr-not-reached.cpp
#include <print>
int g() { return 1; }
constexpr int f(bool b) { return b ? g() : 2; }
static_assert(f(false) == 2);
int main() { std::println("{}", f(true)); }

//--- p5.4-undefined.cpp
constexpr int h();
static_assert(h() == 1);
int main() {}

//--- p5.6-virtual-unknown.cpp
struct Swim {
    constexpr int phelps() { return 28; }
    virtual constexpr int lochte() { return 12; }
    int coughlin = 12;
};
void splash(Swim& swam) {
    static_assert(swam.phelps() == 28);
    static_assert(Swim{}.lochte() == 12);
    static_assert(swam.lochte() == 12);
}
int main() {}

//--- p5.7-steps.cpp
constexpr int loop() {
    int i = 0;
    while (i >= 0) { i = i + 1; i = i - 1; }
    return i;
}
static_assert(loop() == 0);
int main() {}

//--- p5.7-depth.cpp
constexpr int down(int n) { return n == 0 ? 0 : down(n - 1); }
static_assert(down(100000) == 0);
int main() {}

//--- p5.8-signed-overflow.cpp
#include <print>
constexpr int m = 2147483647;
constexpr int x = m + 1;
int main() { std::println("{}", x); }

//--- p5.8-divide-by-zero.cpp
constexpr int div(int a, int b) { return a / b; }
static_assert(div(1, 0) == 0);
int main() {}

//--- p5.8-int-min-divide.cpp
#include <print>
constexpr int div(int a, int b) { return a / b; }
constexpr int x = div(-2147483647 - 1, -1);
int main() { std::println("{}", x); }

//--- p5.8-shift-width.cpp
constexpr int shl(int a, int b) { return a << b; }
static_assert(shl(1, 32) == 0);
int main() {}

//--- p5.8-shift-negative-amount.cpp
constexpr int shl(int a, int b) { return a << b; }
static_assert(shl(1, -1) == 0);
int main() {}

//--- p5.8-shift-negative-value.cpp
#include <print>
constexpr int shl(int a, int b) { return a << b; }
static_assert(shl(-1, 1) == -2);
static_assert(shl(1, 31) == -2147483647 - 1);
int main() { std::println("{} {}", shl(-1, 1), shl(-3, 2)); }

//--- p5.8-pointer-out-of-range.cpp
#include <array>
constexpr int f(int k) {
    std::array<int, 2> a{};
    int* p = a.data() + k;
    return 0;
}
static_assert(f(2) == 0);
static_assert(f(3) == 0);
int main() {}

//--- p5.8-null-dereference.cpp
constexpr int f(const int* p) { return *p; }
static_assert(f(nullptr) == 0);
int main() {}

//--- p5.8-float-divide-by-zero.cpp
#include <print>
constexpr double div(double a, double b) { return a / b; }
constexpr double x = div(1.0, 0.0);
int main() { std::println("{} {}", x, x == div(1.0, 0.0)); }

//--- p5.8-float-to-int-out-of-range.cpp
#include <print>
constexpr int x = int(1e10);
int main() { std::println("{}", x); }

//--- p5.9-read-constinit.cpp
constinit int g = 1;
static_assert(g == 1);
int main() {}

//--- p5.9-read-within.cpp
#include <print>
constexpr int f() {
    int a = 3;
    int& r = a;
    r = r + 1;
    return a;
}
static_assert(f() == 4);
int main() { std::println("{}", f()); }

//--- p5.10-inactive-member.cpp
union U { int a; float f; };
constexpr float read() {
    U u{};
    u.a = 1;
    return u.f;
}
static_assert(read() == 0.0f);
int main() {}

//--- p5.11-indeterminate.cpp
#include <memory>
constexpr int f() {
    std::allocator<int> al;
    int* p = al.allocate(1);
    int r = *p;
    al.deallocate(p, 1);
    return r;
}
static_assert(f() == 0);
int main() {}

//--- p5.12-mutable-union-copy.cpp
union U { mutable int m; };
constexpr U a{1};
constexpr U b = a;
int main() {}

//--- p5.13-lambda-odr-use.cpp
void g() {
    constexpr int n = 0;
    auto l = [=] {
        constexpr int i = n;
        constexpr int j = *&n;
        return i + j;
    };
}
int main() {}

//--- p5.14-from-void-pointer.cpp
constexpr int f() {
    int x = 1;
    void* p = &x;
    return *static_cast<int*>(p);
}
static_assert(f() == 1);
int main() {}

//--- p5.14-from-void-pointer-wrong-type.cpp
constexpr float f() {
    int x = 1;
    void* p = &x;
    return *static_cast<float*>(p);
}
static_assert(f() == 1.0f);
int main() {}

//--- p5.15-reinterpret-cast.cpp
constexpr unsigned f() {
    int x = 1;
    return *reinterpret_cast<unsigned*>(&x);
}
static_assert(f() == 1);
int main() {}

//--- p5.16-modify-outside.cpp
constinit int g = 0;
constexpr int bump() { return ++g; }
static_assert(bump() == 1);
int main() {}

//--- p5.16-example.cpp
constinit int x = 0;
struct A {
    constexpr A(bool b) : m(b ? 42 : x) {}
    int m;
};
constexpr int v = A(true).m;
constexpr int w = A(false).m;
constexpr int f1(int k) {
    constexpr int x = k;
    return x;
}
constexpr int f2(int k) {
    int x = k;
    return x;
}
constexpr int incr(int& n) { return ++n; }
constexpr int g(int k) {
    constexpr int x = incr(k);
    return x;
}
constexpr int h(int k) {
    int x = incr(k);
    return x;
}
constexpr int y = h(1);
static_assert(y == 2 && v == 42);
int main() {}

//--- p5.17-destroy-outside.cpp
#include <memory>
struct D {
    int v = 1;
    constexpr ~D() {}
};
constinit D gd{};
constexpr bool f() {
    std::destroy_at(&gd);
    return true;
}
static_assert(f());
int main() {}

//--- p5.18-leak.cpp
#include <memory>
constexpr int f() {
    int* p = std::allocator<int>().allocate(1);
    std::construct_at(p, 1);
    return *p;
}
static_assert(f() == 1);
int main() {}

//--- p5.18-balanced.cpp
#include <memory>
#include <print>
constexpr int f() {
    std::allocator<int> al;
    int* p = al.allocate(2);
    std::construct_at(p, 1);
    std::construct_at(p + 1, 2);
    int r = p[0] + p[1];
    std::destroy_at(p);
    std::destroy_at(p + 1);
    al.deallocate(p, 2);
    return r;
}
static_assert(f() == 3);
int main() { std::println("{}", f()); }

//--- p5.21-deallocate-not-allocated.cpp
#include <memory>
constexpr bool f() {
    int x = 1;
    std::allocator<int>().deallocate(&x, 1);
    return true;
}
static_assert(f());
int main() {}

//--- p5.24-unspecified-compare.cpp
constexpr bool f() {
    int a = 1;
    int b = 2;
    return &a < &b;
}
static_assert(f());
int main() {}

//--- p5.24-past-end-equality.cpp
constexpr bool f() {
    int a = 1;
    int b = 2;
    return &a + 1 == &b;
}
static_assert(!f());
int main() {}

//--- p5.24-specified-compare.cpp
#include <print>
struct T { int a; int b; };
constexpr bool f() {
    T t{1, 2};
    return &t.a < &t.b && &t.a + 1 == &t.b;
}
static_assert(f());
int main() { std::println("{}", f()); }

//--- p5.26-dynamic-cast-unknown.cpp
struct B {
    virtual constexpr int k() const { return 1; }
};
constexpr const void* top(const B& b) { return dynamic_cast<const void*>(&b); }
void f(const B& b) {
    static_assert(top(b) != nullptr);
}
int main() {}

//--- p5.26-dynamic-cast-known.cpp
#include <print>
struct B {
    int x = 1;
    virtual constexpr int k() const { return 1; }
};
struct C {
    int y = 2;
    virtual constexpr int j() const { return 2; }
};
struct D : B, C {};
constexpr bool f() {
    D d{};
    const C& c = d;
    return dynamic_cast<const void*>(&c) == static_cast<const void*>(&d);
}
static_assert(f());
int main() { std::println("{}", f()); }

//--- p7-union-copy.cpp
#include <print>
union U { int a; float f; };
constexpr float f() {
    U u{};
    u.f = 2.0f;
    U v = u;
    return v.f;
}
static_assert(f() == 2.0f);
int main() { std::println("{}", f()); }

//--- p8-captured-constant.cpp
#include <print>
constexpr auto olympic_mile() {
    constexpr int ledecky = 1500;
    return [] { return ledecky; };
}
static_assert(olympic_mile()() == 1500);
int main() { std::println("{}", olympic_mile()()); }

//--- p8-unknown-reference.cpp
struct Swim {
    constexpr int phelps() { return 28; }
    int coughlin = 12;
};
constexpr int how_many(Swim& swam) {
    Swim* p = &swam;
    return (p + 1 - 1)->phelps();
}
void splash(Swim& swam) {
    static_assert(swam.phelps() == 28);
    static_assert((&swam)->phelps() == 28);
    Swim* pswam = &swam;
    static_assert(pswam->phelps() == 28);
    static_assert(how_many(swam) == 28);
    static_assert(swam.coughlin == 12);
}
int main() {}

//--- p9-destructor-not-constexpr.cpp
struct N {
    int v;
    constexpr N(int x) : v(x) {}
    ~N() {}
};
constexpr N n{1};
int main() {}

//--- p9-destructor-modifies.cpp
constinit int count = 0;
struct N {
    int v;
    constexpr N(int x) : v(x) {}
    constexpr ~N() { ++count; }
};
constexpr N n{1};
int main() {}

//--- p9-destructor-constexpr.cpp
#include <print>
struct N {
    int v;
    constexpr N(int x) : v(x) {}
    constexpr ~N() { v = 0; }
};
constexpr N n{1};
int main() { std::println("{}", n.v); }

//--- p12-class-to-enumerator.cpp
#include <print>
struct A {
    int v;
    constexpr operator int() const { return v; }
};
enum class E : int { X = A{3} };
template <int N> struct T { static constexpr int value = N; };
static_assert(T<A{4}>::value == 4);
int main() { std::println("{}", int(E::X)); }

//--- p12-narrowing-template-argument.cpp
template <unsigned char N> struct T {};
T<300> t;
int main() {}

//--- p12-fitting-template-argument.cpp
#include <print>
template <unsigned char N> struct T { static constexpr unsigned char value = N; };
constexpr int five = 5;
int main() { std::println("{}", T<five>::value); }

//--- p12-float-template-argument.cpp
template <int N> struct T {};
T<1.0> t;
int main() {}

//--- p12-case-narrowing.cpp
int f(unsigned char c) {
    switch (c) {
    case 300: return 1;
    default: return 0;
    }
}
int main() { return f(1); }

//--- p13-pointer-to-local.cpp
int main() {
    int x = 1;
    constexpr int* p = &x;
}

//--- p13-pointer-to-static-local.cpp
#include <print>
int main() {
    static constinit int x = 1;
    constexpr int* p = &x;
    *p = 4;
    std::println("{}", x);
}

//--- p13-past-end.cpp
#include <array>
#include <print>
constexpr std::array<int, 2> a = {1, 2};
constexpr const int* e = a.data() + 2;
int main() { std::println("{}", e - a.data()); }

//--- p13-immediate-function-pointer.cpp
using Fn = int (*)();
consteval int f() { return 42; }
consteval Fn g() { return f; }
consteval int h(Fn p = g()) { return p(); }
constexpr int r = h();
constexpr Fn e = g();
int main() { return r - 42; }

//--- p13-reference-to-temporary-in-function.cpp
int main() {
    constexpr const int& r = 5;
}

//--- p13-heap-pointer.cpp
#include <memory>
constexpr int* make() {
    int* p = std::allocator<int>().allocate(1);
    std::construct_at(p, 1);
    return p;
}
constexpr int* p = make();
int main() {}

//--- p14-floating-point.cpp
#include <print>
constexpr double c = 1.0 + 0.2 - 0.1 - 0.1;
double run(double one) { return one + 0.2 - 0.1 - 0.1; }
int main() { std::println("{} {}", c == run(1.0), int(c)); }

//--- p18-immediate-escalation.cpp
#include <print>
consteval int id(int i) { return i; }
constexpr char id(char c) { return c; }
template <class T> constexpr int f(T t) { return int(t) + id(t); }
using CharFn = int (*)(char);
using IntFn = int (*)(int);
constinit CharFn a = [](char c) { return int(c) + int(id(c)); };
static_assert(f(3) == 6);
template <class T> constexpr int g(T t) { return t + id(42); }
template <class T, class F> constexpr bool is_not(T t, F f) { return !f(t); }
consteval bool is_even(int i) { return i % 2 == 0; }
static_assert(is_not(5, is_even));
struct A {
    int x;
    int y = id(x);
};
template <class T> constexpr int k(int) { return A{42}.y; }
int main() { std::println("{} {}", g(1), k<int>(0)); }

//--- p18-immediate-address.cpp
consteval int id(int i) { return i; }
using IntFn = int (*)(int);
constinit IntFn b = [](int t) { return t + id(t); };
int main() {}

//--- p18-default-argument-escalation.cpp
consteval int id(int i) { return i; }
constinit int x = 0;
template <class T> constexpr T h(T t = id(x)) { return t; }
template <class T> constexpr T hh() { return h<T>(); }
int main() {
    int i = hh<int>();
    return i;
}

//--- p19-manifestly-constant-evaluated.cpp
#include <print>
constexpr bool ice() {
    if consteval { return true; } else { return false; }
}
template <bool B> struct X { static constexpr bool value = B; };
constexpr int f() {
    int m = ice() ? 13 : 17;
    return m;
}
constexpr bool c = ice();
constinit bool ci = ice();
int main() {
    bool r = ice();
    int p = f();
    if constexpr (ice()) { std::println("if constexpr: true"); }
    std::println("{} {} {} {}", X<ice()>::value, c, ci, r);
    std::println("{} {}", p, f() + 0);
}

//--- p19-const-local.cpp
#include <print>
constexpr bool ice() {
    if consteval { return true; } else { return false; }
}
constexpr int f() {
    const int n = ice() ? 13 : 17;
    return n;
}
int main() { std::println("{}", f()); }

//--- p19-constant-function-call.cpp
#include <print>
constexpr bool ice() {
    if consteval { return true; } else { return false; }
}
constexpr int f() {
    int m = ice() ? 13 : 17;
    return m;
}
int main() {
    constexpr int a = f();
    int b = f();
    std::println("{} {}", a, b);
}

//--- p19-constraint.cpp
#include <print>
constexpr bool ice() {
    if consteval { return true; } else { return false; }
}
template <class T> concept C = ice();
static_assert(C<int>);
int main() { std::println("{}", C<int>); }

//--- p20-needed.cpp
#include <array>
#include <print>
template <class T> constexpr std::size_t sz() { return sizeof(T); }
static_assert(sizeof(std::array<int, sz<long long>()>) == 32);
int main() { std::println("{}", sizeof(std::array<int, sz<short>()>)); }

//--- p4-mutable-member-local.cpp
#include <print>
struct M { mutable int m; int k; };
constexpr int f() {
    constexpr M cm{1, 2};
    cm.m = 5;
    return cm.m;
}
static_assert(f() == 5);
int main() { std::println("{}", f()); }

//--- p4-mutable-member-copy.cpp
struct M { mutable int m; int k; };
constexpr M g{1, 2};
constexpr M h = g;
int main() {}

//--- p5.13-lambda-address.cpp
#include <print>
int main() {
    constexpr int n = 3;
    auto copy = [=] { constexpr int i = n; return &n != nullptr ? *&n + i : 0; };
    auto ref = [&] { return &n; };
    auto nested = [&] { return [&] { return *&n; }(); };
    std::println("{} {} {}", copy(), ref() == &n, nested());
}

//--- p5.13-lambda-address-not-captured.cpp
int main() {
    constexpr int n = 3;
    auto l = [] { return *&n; };
    return l();
}

//--- p5.24-same-address.cpp
#include <array>
#include <print>
struct T { int a; int b; };
struct P { char c; int i; };
struct B1 { int x; };
struct D : B1 { int y; };
constexpr bool f() {
    T t{1, 2};
    P p{'a', 2};
    D d{};
    std::array<std::array<int, 2>, 2> a{};
    return &t.a + 1 == &t.b && static_cast<void*>(&t) == static_cast<void*>(&t.a) &&
           static_cast<void*>(&p.c + 1) != static_cast<void*>(&p.i) &&
           static_cast<void*>(static_cast<B1*>(&d)) == static_cast<void*>(&d) &&
           a[0].data() + 2 == a[1].data();
}
static_assert(f());
int main() { std::println("{}", f()); }

//--- p13-own-address.cpp
#include <print>
struct P {
    const P* self;
    constexpr P() : self(this) {}
};
constexpr P p{};
static_assert(p.self == &p);
int main() { std::println("{}", p.self == &p); }

//--- p15-aggregate-immediate.cpp
#include <print>
consteval int id(int i) { return i; }
struct A {
    int x;
    int y = id(x);
};
int main() { std::println("{}", A{42}.y); }

//--- p15-aggregate-immediate-not-constant.cpp
consteval int id(int i) { return i; }
struct A {
    int x;
    int y = id(x);
};
int f(int n) { return A{n}.y; }
int main() { return f(1); }

//--- p17.2-defaulted-constructor.cpp
#include <print>
consteval int id(int i) { return i; }
struct S { int x = 1; int y = id(x); S() = default; };
struct U { S s; int z = id(s.y) + 1; U() = default; };
int main() {
    S s;
    U u;
    std::println("{} {}", s.y, u.z);
}

//--- p5.5-instantiated-not-suitable.cpp
int plain(int x) { return x; }
template <typename T> constexpr T twice(T x) { return plain(x) * 2; }
int main() {
    constexpr int v = twice(3);
    return twice(4) - 8;
}

//--- p17.3-template-escalates.cpp
#include <print>
consteval int id(int i) { return i; }
template <typename T> constexpr T f(T t) { return t + id(t); }
int main(int argc, char**) {
    constexpr int a = f(4);
    std::println("{}", a);
    return f(argc);
}
