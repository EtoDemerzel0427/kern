// The C++ twins of test/audit/basic-names.kn, for utils/audit.py --cxx.

//--- def2-declaration-then-definition.cpp
#include <print>
int twice(int x);
int twice(int x) { return x * 2; }
int main() { std::println("{}", twice(4)); }

//--- def2-static-member-defined-outside.cpp
#include <print>
struct S { static int n; };
int S::n = 3;
int main() { std::println("{}", S::n); }

//--- def2-static-constinit-member.cpp
#include <print>
struct S { static inline int n = 4; };
int main() { S::n += 1; std::println("{}", S::n); }

//--- def2-inline-static-member.cpp
#include <print>
struct S { static inline int n = 4; };
int main() { std::println("{}", S::n); }

//--- def5-object-of-abstract-class.cpp
struct B { virtual int f() const = 0; };
int main() { B b; }

//--- def5-class-contains-itself.cpp
struct S { S inner; };
int main() {}

//--- odr2-function-twice.cpp
int f() { return 1; }
int f() { return 2; }
int main() {}

//--- odr2-class-twice.cpp
struct S { int a; };
struct S { int b; };
int main() {}

//--- odr2-variable-twice.cpp
constexpr int n = 1;
constexpr int n = 2;
int main() {}

//--- odr11-used-never-defined.cpp
int f(int x);
int main() { return f(1); }

//--- odr11-unevaluated-needs-no-definition.cpp
#include <print>
long long f(int x);
int main() {
    decltype(f(1)) v = 5;
    std::println("{} {}", sizeof(decltype(f(1))), v);
}

//--- odr10-lambda-uses-local-without-capture.cpp
int main() {
    int x = 1;
    auto f = [] { return x + 1; };
    return f();
}

//--- odr5-lambda-reads-constant-without-capture.cpp
#include <print>
int main() {
    constexpr int x = 41;
    auto f = [] { return x + 1; };
    std::println("{}", f());
}

//--- odr5-lambda-takes-address-of-constant.cpp
int main() {
    constexpr int x = 41;
    auto f = [] { return &x; };
}

//--- scope5-variable-twice-in-block.cpp
int main() {
    int a = 1;
    int a = 2;
    return a;
}

//--- scope5-function-and-variable.cpp
int g() { return 1; }
constexpr int g = 2;
int main() {}

//--- scope4-overloads-by-return-type.cpp
int f(int x) { return x; }
long long f(int x) { return x; }
int main() {}

//--- scope4-overloads-by-parameters.cpp
#include <print>
int f(int x) { return 1; }
int f(long long x) { return 2; }
int main() { std::println("{} {}", f(1), f(1LL)); }

//--- scope3-member-overloads-by-ref-qualifier.cpp
#include <print>
struct S {
    int f() & { return 1; }
    int f() && { return 2; }
};
int main() { S s; std::println("{} {}", s.f(), S{}.f()); }

//--- scope4-class-and-variable.cpp
struct S { int v; };
constexpr int S = 1;
int main() {}

//--- pdecl1-own-initializer.cpp
int main() {
    int x = 12;
    {
        int x = x;
        return x;
    }
}

//--- pdecl2-outer-name-until-locus.cpp
#include <array>
#include <print>
constexpr std::size_t n = 2;
int main() {
    std::array<int, n> n{};
    std::println("{}", n.size());
}

//--- pdecl3-class-name-in-own-body.cpp
#include <print>
struct Node {
    int v;
    Node* next;
};
int main() {
    Node b{2, nullptr};
    Node a{1, &b};
    std::println("{}", a.next->v);
}

//--- pdecl5-enumerator-and-outer-constant.cpp
#include <print>
constexpr int x = 12;
enum class E { x = x, y = 3 };
int main() { std::println("{}", int(E::x)); }

//--- pdecl5-enumerator-uses-earlier.cpp
#include <print>
enum class E { a = 1, b = a + 1 };
int main() { std::println("{}", int(E::b)); }

//--- pdecl6-member-enum-in-member-type.cpp
#include <array>
#include <print>
struct X {
    enum class E { z = 16 };
    std::array<int, std::size_t(E::z)> b;
};
int main() { X x{}; std::println("{}", x.b.size()); }

//--- pdecl8-injected-class-name.cpp
#include <print>
template<typename T> struct Box {
    T v;
    Box twice() const { return Box{v + v}; }
};
int main() { std::println("{}", Box<int>{4}.twice().v); }

//--- pdecl10-structured-binding.cpp
#include <print>
#include <utility>
int main() {
    std::pair<int, int> p{1, 2};
    int a = 3;
    {
        auto [x, a] = p;
        std::println("{} {}", x, a);
    }
    std::println("{}", a);
}

//--- pdecl11-range-for-same-name.cpp
#include <array>
#include <print>
int main() {
    std::array<int, 3> v{1, 2, 3};
    int sum = 0;
    for (int v : v) sum += v;
    std::println("{}", sum);
}

//--- pdecl12-template-parameter-default-uses-earlier.cpp
#include <cstddef>
#include <print>
template<typename T, std::size_t N = sizeof(T)> std::size_t size_of() { return N; }
int main() { std::println("{}", size_of<long long>()); }

//--- pdecl13-concept-uses-itself.cpp
template<typename T> concept C = sizeof(T) > 1 && C<T>;
int main() {}

//--- block2-parameter-redeclared-in-body.cpp
int f(int x) {
    int x = 1;
    return x;
}
int main() { return f(0); }

//--- block2-init-redeclared-in-branch.cpp
int main() {
    if (int b = 1; b > 0) {
        int b = 2;
        return b;
    } else {
        int b = 3;
        return b;
    }
}

//--- block2-range-for-redeclared-in-body.cpp
#include <array>
int main() {
    std::array<int, 2> v{1, 2};
    for (int x : v) { { int x = 0; } }
    for (int x : v) {
        int x = 1;
    }
}

//--- stmt-condition-declaration.cpp
bool f() { return true; }
int main() {
    if (bool b = f()) {
        return b ? 0 : 1;
    }
    return 1;
}

//--- block2-for-init-redeclared-in-body.cpp
int main() {
    for (int i = 0; i < 1; ++i) {
        int i = 5;
    }
}

//--- block2-nested-block-hides.cpp
#include <print>
int main() {
    int x = 1;
    {
        int x = 2;
        std::println("{}", x);
    }
    std::println("{}", x);
}

//--- param1-default-argument-uses-parameter.cpp
int f(int a, int b = a) { return a + b; }
int main() {}

//--- lambda-capture-and-parameter-same-name.cpp
int main() {
    int x = 1;
    auto f = [x](int x) { return x; };
}

//--- class-member-used-before-declared.cpp
#include <print>
struct S {
    int get() const { return v + w; }
    int v = 1;
    int w = v + 1;
};
int main() { S s; std::println("{}", s.get()); }

//--- class-alias-used-before-declared.cpp
#include <print>
struct S {
    using A = B;
    using B = int;
    A a = 1;
};
int main() { S s; std::println("{}", s.a); }

//--- class-member-changes-meaning.cpp
using T = int;
struct S {
    T a = 1;
    using T = long long;
};
int main() {}

//--- temp-parameter-redeclared.cpp
template<typename T> struct S {
    int T;
};
int main() {}

//--- namespace-use-before-declaration.cpp
#include <print>
int f() { return g() + 1; }
int g() { return 1; }
int main() { std::println("{}", f()); }

//--- member-lookup-ambiguous.cpp
struct A { int x = 1; };
struct B { int x = 2; };
struct C : A, B {};
int main() {
    C c;
    return c.x;
}

//--- member-lookup-hides-base-overloads.cpp
struct A { int f(int x) { return x; } };
struct B : A { int f() { return 0; } };
int main() {
    B b;
    return b.f(1);
}

//--- member-lookup-static-through-two-paths.cpp
#include <print>
struct V { static int f() { return 7; } };
struct L : V {};
struct R : V {};
struct D : L, R {};
int main() { D d; std::println("{}", d.f()); }

//--- member-lookup-virtual-base-dominance.cpp
#include <print>
struct V { int f() { return 1; } };
struct B : virtual V { int f() { return 2; } };
struct C : virtual V {};
struct D : B, C {};
int main() { D d; std::println("{}", d.f()); }

//--- member-lookup-base-qualified.cpp
#include <print>
struct B { virtual int f() const { return 1; } };
struct D : B { int f() const override { return 2; } };
int main() {
    D d;
    const B& b = d;
    std::println("{} {}", b.f(), d.B::f());
}

//--- unqual-member-hides-namespace-function.cpp
#include <print>
int f() { return 1; }
struct S {
    int f() { return 2; }
    int g() { return f() * 10 + ::f(); }
};
int main() { S s; std::println("{}", s.g()); }

//--- unqual-local-hides-function.cpp
int f() { return 1; }
int main() {
    int f = 2;
    return f();
}

//--- unqual-base-member-before-namespace.cpp
#include <print>
int f() { return 1; }
struct B { int f() { return 2; } };
struct D : B { int g() { return f(); } };
int main() { D d; std::println("{}", d.g()); }

//--- argdep-hidden-friend.cpp
#include <print>
struct S { int v; friend int get(S s) { return s.v; } };
int main() { std::println("{}", get(S{3})); }

//--- argdep-hidden-friend-without-argument.cpp
struct S { friend int make() { return 1; } };
int main() { return make(); }

//--- qual1-variable-ignored-before-colons.cpp
#include <print>
struct S { static int v() { return 1; } };
int main() {
    int S = 5;
    std::println("{} {}", S, S::v());
}

//--- link-extern-c.cpp
#include <print>
extern "C" int abs(int x);
int main() { std::println("{}", abs(-5)); }

//--- link3-static-function.cpp
static int f() { return 1; }
int main() { return f() - 1; }

//--- link6-block-scope-function-declaration.cpp
#include <print>
int g(int x) { return x + 1; }
int main() {
    int g(int);
    std::println("{}", g(1));
}
