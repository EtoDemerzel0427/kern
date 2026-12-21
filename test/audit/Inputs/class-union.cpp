// The C++ twins of test/audit/class-union.kn, for utils/audit.py --cxx.

//--- p2-active-member.cpp
#include <print>
union U { int a; float f; };
constexpr int f() {
    U u{3};
    u.f = 1.5f;
    u.a = 7;
    return u.a;
}
static_assert(f() == 7);
int main() { std::println("{}", f()); }

//--- p2-inactive-read.cpp
union U { int a; float f; };
constexpr int f() {
    U u{3};
    u.f = 1.5f;
    return u.a;
}
static_assert(f() == 3);
int main() {}

//--- p2-common-initial-sequence.cpp
struct P { int kind; int x; };
struct Q { int kind; float y; };
union U { P p; Q q; };
constexpr int f() {
    U u{P{1, 2}};
    return u.q.kind;
}
static_assert(f() == 1);
int main() {}

//--- p2-common-initial-sequence-runtime.cpp
#include <print>
struct P { int kind; int x; };
struct Q { int kind; float y; };
union U { P p; Q q; };
int main() {
    U u{P{1, 2}};
    std::println("{}", u.q.kind);
}

//--- p3-size-address.cpp
#include <array>
#include <cstdint>
#include <print>
union U { int8_t c; int64_t i; double d; };
union V { std::array<int8_t, 3> c; int16_t s; };
int main() {
    U u{1};
    std::println("{} {} {} {}", sizeof(U), alignof(U), static_cast<void*>(&u.c) == static_cast<void*>(&u.d), sizeof(V));
}

//--- p3-same-address-constant.cpp
#include <print>
union U { int a; float f; };
constexpr bool f() {
    U u{1};
    return static_cast<void*>(&u.a) == static_cast<void*>(&u.f);
}
static_assert(f());
int main() { std::println("{}", f()); }

//--- p4-member-functions.cpp
#include <print>
union U {
    int i;
    float f;
    constexpr U(int x) : i(x) {}
    constexpr int get() const { return i * 2; }
    constexpr ~U() {}
};
static_assert(U{4}.get() == 8);
int main() { U u{5}; std::println("{}", u.get()); }

//--- p4-virtual.cpp
union U {
    int i;
    virtual int f() { return 0; }
};
int main() {}

//--- p4-base.cpp
struct B { int b; };
union U : B { int i; };
int main() {}

//--- p4-as-base.cpp
union U { int i; };
struct D : U { int d; };
int main() {}

//--- p4-reference-member.cpp
union U {
    int& r;
    int i;
};
int main() {}

//--- p4-deleted-destructor.cpp
#include <string>
union U {
    int i;
    std::string s;
};
int main() {}

//--- p4-deleted-copy.cpp
#include <string>
union U {
    int i;
    std::string s;
    U() : i(0) {}
    ~U() {}
};
int main() {
    U a;
    U b = a;
    return b.i;
}

//--- p4-user-provided.cpp
#include <print>
#include <string>
union U {
    int i;
    std::string s;
    U() : i(1) {}
    ~U() {}
};
int main() { U u; std::println("{}", u.i); }

//--- p5-example.cpp
#include <array>
#include <print>
union A { int x; std::array<int, 4> y; };
struct B { A a; };
union C { B b; int k; constexpr C() {} };
constexpr int f() {
    C c;
    c.b.a.y = std::array<int, 4>{};
    c.b.a.y[3] = 4;
    return c.b.a.y[3];
}
static_assert(f() == 4);
int main() { std::println("{}", f()); }

//--- p5-array-subscript.cpp
#include <array>
union A { int x; std::array<int, 4> y; };
struct B { A a; };
union C { B b; int k; constexpr C() {} };
constexpr int f() {
    C c;
    c.b.a.y[3] = 4;
    return c.b.a.y[3];
}
static_assert(f() == 4);
int main() {}

//--- p5-nested.cpp
#include <print>
union A { int x; int z; };
struct B { A a; int w; };
union C { B b; int k; constexpr C() : k(9) {} };
constexpr int f() {
    C c;
    c.b.a.z = 4;
    return c.b.a.z;
}
static_assert(f() == 4);
int main() { std::println("{}", f()); }

//--- p5-const-member.cpp
struct X { const int a; int b; };
union Y { X x; int k; };
constexpr int g() {
    Y y{X{1, 2}};
    int n = y.x.a;
    y.k = 4;
    y.x.b = n;
    return y.x.b;
}
static_assert(g() == 1);
int main() {}

//--- p5-const-member-ok.cpp
#include <print>
struct X { const int a; int b; };
union Y { X x; int k; };
constexpr int g() {
    Y y{X{1, 2}};
    int n = y.x.a;
    y.k = 4;
    return y.k + n;
}
static_assert(g() == 5);
int main() { std::println("{}", g()); }

//--- p5-non-trivial-member.cpp
struct M { int v; constexpr M() : v(1) {} };
union U { int i; M m; };
constexpr int f() {
    U u{0};
    u.m.v = 3;
    return u.m.v;
}
static_assert(f() == 3);
int main() {}

//--- p5-through-pointer.cpp
union U { int i; float f; };
constexpr float f() {
    U u{0};
    float* p = &u.f;
    *p = 1.0f;
    return u.f;
}
static_assert(f() == 1.0f);
int main() {}

//--- p6-switch.cpp
#include <memory>
#include <print>
struct M { int v; constexpr M(int x) : v(x) {} constexpr ~M() {} };
struct N { int w; constexpr N() : w(8) {} constexpr ~N() {} };
union U {
    M m;
    N n;
    constexpr U() : m(3) {}
    constexpr ~U() {}
};
constexpr int f() {
    U u;
    int before = u.m.v;
    std::destroy_at(&u.m);
    std::construct_at(&u.n);
    int after = u.n.w;
    std::destroy_at(&u.n);
    return before * 10 + after;
}
static_assert(f() == 38);
int main() { std::println("{}", f()); }

//--- anon1-local.cpp
int main() {
    union { int a; float f; };
    a = 1;
    return a - 1;
}

//--- anon1-member.cpp
struct S {
    int kind;
    union { int i; float f; };
};
int main() { S s{0, {1}}; return s.i - 1; }

//--- anon4-two-defaults.cpp
union U {
    int x = 0;
    int y = 1;
};
int main() {}

//--- anon4-one-default.cpp
#include <print>
union U {
    int x;
    int y = 5;
};
int main() { U u; std::println("{}", u.y); }
