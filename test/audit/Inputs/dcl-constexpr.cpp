// The C++ twins of test/audit/dcl-constexpr.kn, for utils/audit.py --cxx.

//--- p1-type-declaration.cpp
constexpr struct Pixel { int x; };
int main() {}

//--- p1-parameter.cpp
int next(constexpr int x) { return x + 1; }
int main() { return next(1) - 2; }

//--- p1-extern.cpp
extern constexpr int memsz;
int main() {}

//--- p1-consteval-variable.cpp
consteval int n = 1;
int main() {}

//--- p1-member-mismatch.cpp
struct S {
    constexpr int f() const;
};
int S::f() const { return 1; }
int main() { return S{}.f() - 1; }

//--- p1-member-out-of-class.cpp
#include <print>
struct S {
    int v;
    constexpr int f() const;
};
constexpr int S::f() const { return v * 2; }
static_assert(S{3}.f() == 6);
int main() { std::println("{}", S{4}.f()); }

//--- p1-static-member-inline.cpp
#include <print>
struct S { static constexpr int N = 7; };
const int* p() { return &S::N; }
int main() { std::println("{} {}", *p(), p() == &S::N); }

//--- p1-pixel-example.cpp
#include <print>
constexpr void square(int& x);
struct Pixel {
    int x;
    int y;
    constexpr Pixel(int a);
};
constexpr Pixel::Pixel(int a) : x(a), y(x) { square(x); }
constexpr Pixel small(2);
constexpr void square(int& x) { x *= x; }
constexpr Pixel large(4);
int main() { std::println("{} {} {}", small.x, small.y, large.x); }

//--- p2-consteval-destructor.cpp
struct S {
    consteval ~S() {}
};
int main() {}

//--- p2-consteval-constructor.cpp
struct S {
    int v;
    consteval S(int x) : v(x) {}
};
int f(int a) {
    S s{a};
    return s.v;
}
int main() { return f(0); }

//--- p2-consteval-constructor-constant.cpp
#include <print>
struct S {
    int v;
    consteval S(int x) : v(x * 2) {}
};
int main() { S s{21}; std::println("{}", s.v); }

//--- p3-virtual-base.cpp
#include <print>
struct V { int v; constexpr V(int x) : v(x) {} };
struct D : virtual V { constexpr D() : V(5) {} };
int main() { D d; std::println("{}", d.v); }

//--- p3-examples.cpp
#include <print>
constexpr int square(int x) { return x * x; }
constexpr long long long_max() { return 2147483647; }
constexpr int iabs(int x) {
    if (x < 0)
        x = -x;
    return x;
}
constexpr int prev(int x) { return --x; }
constexpr int g(int x, int n) {
    int r = 1;
    while (--n > 0) r *= x;
    return r;
}
static_assert(square(5) == 25);
static_assert(long_max() == 2147483647);
static_assert(iabs(-3) == 3);
static_assert(prev(3) == 2);
constexpr int G = g(2, 5);
int main() { std::println("{}", G); }

//--- p3-static-local.cpp
#include <print>
constexpr int constant_non_42(int n) {
    if (n == 42) {
        static int value = n;
        return value;
    }
    return n;
}
static_assert(constant_non_42(1) == 1);
int main() { std::println("{}", constant_non_42(42)); }

//--- p3-static-local-reached.cpp
constexpr int constant_non_42(int n) {
    if (n == 42) {
        static int value = n;
        return value;
    }
    return n;
}
static_assert(constant_non_42(42) == 42);
int main() {}

//--- p3-uninit.cpp
constexpr int uninit() {
    struct { int a; } s;
    return s.a;
}
int main() {}

//--- p3-never-constant.cpp
#include <print>
int g() { return 3; }
constexpr int f() { return g(); }
int main() { std::println("{}", f()); }

//--- p3-non-literal.cpp
#include <print>
struct N {
    int v;
    N(int x) : v(x) {}
    ~N() {}
};
constexpr int get(const N& n) { return n.v; }
constexpr int make(int x) { if (x < 0) { N n{x}; return n.v; } return x; }
static_assert(make(3) == 3);
int main() { std::println("{} {}", get(N{4}), make(-1)); }

//--- p4-same-result.cpp
#include <print>
constexpr double mix(double x, int n) {
    double r = x;
    for (int i = 0; i < n; i++) r = r * 1.5 + 0.1;
    return r;
}
constexpr double C = mix(0.3, 20);
int main(int argc, char**) {
    double d = mix(0.3, 19 + argc);
    std::println("{}", C == d);
}

//--- p4-if-consteval.cpp
#include <print>
constexpr int where() {
    if consteval { return 1; } else { return 2; }
}
constexpr int C = where();
int main() { std::println("{} {}", C, where()); }

//--- p4-copy-elision-constant.cpp
#include <print>
struct T {
    int copies = 0;
    constexpr T() {}
    constexpr T(const T& o) : copies(o.copies + 1) {}
    constexpr T(T&& o) : copies(o.copies + 1) {}
};
constexpr T make() { T t; return t; }
constexpr T C = make();
int main() { std::println("{}", C.copies); }

//--- p4-copy-elision-runtime.cpp
#include <print>
struct T {
    int copies = 0;
    constexpr T() {}
    constexpr T(const T& o) : copies(o.copies + 1) {}
    constexpr T(T&& o) : copies(o.copies + 1) {}
};
constexpr T make() { T t; return t; }
int main() { T t = make(); std::println("{}", t.copies); }

//--- p5-redefinition.cpp
constexpr int bar(int x, int y) { return x + y + x * y; }
int bar(int x, int y) { return x * 2 + 3 * y; }
int main() {}

//--- p5-type.cpp
#include <print>
#include <type_traits>
constexpr int twice(int x) { return x * 2; }
using Fn = int(*)(int);
int main() {
    Fn f = twice;
    std::println("{} {}", f(4), std::is_same_v<decltype(&twice), Fn>);
}

//--- p6-const.cpp
constexpr int X = 1;
int main() { X = 2; }

//--- p6-const-local.cpp
int main() {
    constexpr int x = 1;
    x = 2;
}

//--- p6-const-type.cpp
#include <print>
#include <type_traits>
constexpr int X = 1;
int main() {
    constexpr double d = 2.0;
    std::println("{} {}", std::is_same_v<decltype(X), const int>, std::is_same_v<decltype(d), const double>);
}

//--- p6-initializer-missing.cpp
struct Pixel { int x; int y; };
constexpr Pixel ur = { 1294, 1024 };
constexpr Pixel origin;
int main() {}

//--- p6-default-member-values.cpp
#include <print>
struct Pixel { int x = 1; int y = 2; };
constexpr Pixel origin;
int main() { std::println("{} {}", origin.x, origin.y); }

//--- p6-local-initializer-missing.cpp
int main() {
    constexpr int x;
}

//--- p6-non-constexpr-constructor.cpp
struct S {
    int v;
    S(int x) : v(x) {}
};
constexpr S s{1};
int main() {}

//--- p6-non-constexpr-destructor.cpp
struct S {
    int v;
    constexpr S(int x) : v(x) {}
    ~S() {}
};
constexpr S s{1};
int main() {}

//--- p6-local-non-constexpr-destructor.cpp
struct S {
    int v;
    constexpr S(int x) : v(x) {}
    ~S() {}
};
int main() {
    constexpr S s{1};
    return s.v - 1;
}

//--- p6-destructor-not-constant.cpp
int hits() { return 1; }
struct S {
    int v;
    constexpr S(int x) : v(x) {}
    constexpr ~S() { if (v > 0) hits(); }
};
constexpr S a{0};
constexpr S b{1};
int main() { return a.v; }

//--- p6-reference-temporary.cpp
struct S {
    int v;
    constexpr S(int x) : v(x) {}
    ~S() {}
};
constexpr const S& r = S{1};
int main() {}

//--- p6-reference-temporary-ok.cpp
#include <print>
struct S {
    int v;
    constexpr S(int x) : v(x) {}
    constexpr ~S() {}
};
constexpr const S& r = S{5};
int main() { std::println("{}", r.v); }

//--- p6-constant-destruction-mutable.cpp
struct S {
    mutable int m = 0;
    constexpr ~S() {}
};
constexpr S s;
int main() { return s.m; }

//--- ci1-local.cpp
int main() {
    constinit int x = 1;
    return x - 1;
}

//--- ci1-static-local.cpp
#include <print>
int count() { static constinit int n = 0; return ++n; }
int main() { count(); std::println("{}", count()); }

//--- ci1-member.cpp
#include <print>
struct S { static constinit inline int n = 3; };
int main() { S::n++; std::println("{}", S::n); }

//--- ci1-non-static-member.cpp
struct S { constinit int n = 3; };
int main() {}

//--- ci1-function.cpp
constinit int f() { return 1; }
int main() {}

//--- ci2-example.cpp
const char* g() { return "dynamic initialization"; }
constexpr const char* f(bool p) { return p ? "constant initializer" : g(); }
constinit const char* c = f(true);
constinit const char* d = f(false);
int main() {}

//--- ci2-example-ok.cpp
#include <print>
const char* g() { return "dynamic initialization"; }
constexpr const char* f(bool p) { return p ? "constant initializer" : g(); }
constinit const char* c = f(true);
int main() { std::println("{}", c); }

//--- p1-enum-declaration.cpp
constexpr enum class Color { Red };
int main() { return int(Color::Red); }

//--- p1-local-type-declaration.cpp
int main() {
    constexpr enum class E { A };
    return int(E::A);
}

//--- p1-member-type-declaration.cpp
struct Outer {
    constexpr struct Inner { int x; };
    Inner i{0};
};
int main() { return Outer{}.i.x; }

//--- p1-non-static-member.cpp
struct S {
    constexpr int n = 1;
};
int main() {}

//--- p1-static-member-no-initializer.cpp
struct S {
    static constexpr int n;
};
int main() {}

//--- p1-consteval-mismatch.cpp
struct S {
    consteval int f() const;
};
int S::f() const { return 1; }
int main() {}

//--- p2-consteval-lambda.cpp
#include <print>
int main(int argc, char**) {
    auto sq = [](int x) consteval { return x * x; };
    std::println("{}", sq(5));
    return sq(argc) - 1;
}

//--- ci1-constinit-constexpr.cpp
constinit constexpr int n = 1;
int main() {}

//--- ci1-parameter.cpp
int f(constinit int x) { return x; }
int main() { return f(0); }

//--- p6-default-construction.cpp
#include <print>
struct S {
    int v = 2;
    constexpr ~S() {}
};
constexpr S g;
int main() {
    constexpr S l;
    static constexpr S st;
    static constinit S ci;
    ci.v++;
    std::println("{} {} {} {}", g.v, l.v, st.v, ci.v);
}

//--- p6-default-construction-not-constant.cpp
int hits() { return 1; }
struct B {
    int v = 1;
    constexpr ~B() { if (v > 0) hits(); }
};
constexpr B b;
int main() {
    constexpr B l;
    static constinit B c;
    return c.v - 1;
}
