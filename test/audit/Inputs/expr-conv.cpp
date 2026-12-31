// The C++ twins of test/audit/expr-conv.kn, for utils/audit.py --cxx.

//--- pre4-division-by-zero-in-constant.cpp
constexpr int zero = 0;
constexpr int q = 1 / zero;
int main() {}

//--- pre4-division-by-zero-at-run-time.cpp
#include <print>
int divide(int a, int b) { return a / b; }
int main() { std::println("{}", divide(1, 0)); }

//--- pre4-float-to-int-out-of-range.cpp
#include <print>
constexpr int big = int(3.0e10);
int main() { std::println("{}", big); }

//--- lval-categories-of-built-in-operators.cpp
#include <print>
int main() {
    int x = 1;
    ++x = 5;
    int& r = (x = 7);
    int y = 0;
    (true ? x : y) = 9;
    std::println("{} {}", x, r);
}

//--- lval-function-returning-reference.cpp
#include <print>
constinit int store = 0;
int& slot() { return store; }
int main() { slot() = 4; std::println("{}", store); }

//--- lval-scalar-prvalue-not-assignable.cpp
int f() { return 1; }
int main() { f() = 2; }

//--- lval-address-of-xvalue.cpp
#include <utility>
int main() {
    int x = 1;
    int* p = &std::move(x);
}

//--- lval-class-prvalue-assignable.cpp
#include <array>
#include <cstddef>
#include <print>
struct Ref {
    int* p;
    const Ref& operator=(int v) const { *p = v; return *this; }
};
struct Sink { void operator=(int v) && { std::println("sink {}", v); } };
Ref at(std::array<int, 2>& a, std::size_t i) { return Ref{&a[i]}; }
int main() {
    std::array<int, 2> a{};
    at(a, 1) = 7;
    std::println("{}", a[1]);
    Sink{} = 3;
}

//--- lval-class-prvalue-not-assignable.cpp
struct S { int x = 0; };
struct T { int x = 0; T& operator=(const T& o) { x = o.x; return *this; } };
struct Ref {
    int* p;
    const Ref& operator=(int v) const { *p = v; return *this; }
};
S make() { return S{1}; }
int main() {
    S s{3};
    make() = s;
    T t{4};
    T{} = t;
    T{}.operator=(t);
    static_cast<S&&>(s) = s;
    int n = 0;
    Ref r{&n};
    Ref{&n} = r;
}

//--- lval-ref-qualified-assignment.cpp
struct Only { int v = 0; Only& operator=(const Only& o) & { v = o.v; return *this; } };
Only make() { return Only{}; }
int main() {
    Only o;
    make() = o;
}

//--- lval-member-of-temporary.cpp
#include <print>
struct P { int a = 3; int b = 4; };
int main() { std::println("{}", P{}.b); }

//--- type3-composite-pointer-type.cpp
#include <print>
struct B { int b = 1; };
struct D : B { int d = 2; };
int main() {
    D d;
    B b;
    bool c = true;
    B* p = c ? &d : &b;
    const int x = 1;
    int y = 2;
    const int* q = c ? &x : &y;
    void* v = &y;
    void* r = c ? &y : v;
    std::println("{} {} {} {} {}", p->b, *q, r == v, v == &y, &d == p);
}

//--- context1-unevaluated-operand.cpp
#include <print>
int f() { std::println("called"); return 1; }
int main() {
    decltype(f()) x = 2;
    std::println("{}", x);
}

//--- context1-sizeof-expression.cpp
#include <cstddef>
#include <print>
int main() {
    int x = 1;
    std::size_t n = sizeof(++x);
    std::println("{} {}", n, x);
}

//--- conv4-contextual-conversion-to-bool.cpp
int main() {
    int n = 1;
    int* p = &n;
    if (n) {}
    if (p) {}
}

//--- conv-array-string-literal-to-pointer.cpp
int main() { const char* s = "abc"; }

//--- prom1-small-integers-are-not-promoted.cpp
#include <cstdint>
#include <print>
int main() {
    std::int8_t a = 100;
    std::int8_t b = 100;
    std::println("{}", a + b);
}

//--- fpprom-float-to-double.cpp
#include <print>
int main() {
    float f = 0.5f;
    double d = f;
    std::println("{}", d);
}

//--- integral-implicit-narrowing.cpp
#include <cstdint>
int main() {
    std::int64_t big = 5;
    std::int32_t small = 6;
    std::int32_t n = big;
    std::uint32_t u = small;
}

//--- integral-explicit-is-modulo.cpp
#include <cstdint>
#include <print>
int main() {
    int m = 300;
    int neg = -1;
    std::println("{} {} {}", int(std::int8_t(m)), std::uint32_t(neg), int(std::uint8_t(std::uint32_t(511))));
}

//--- integral-explicit-of-literal.cpp
#include <cstdint>
#include <print>
int main() { std::println("{}", std::uint32_t(-1)); }

//--- double-implicit-narrowing.cpp
int main() {
    double d = 0.1;
    float f = d;
}

//--- double-explicit-rounds.cpp
#include <print>
int main() {
    double d = 0.1;
    std::println("{} {}", float(d), double(float(d)) == d);
}

//--- fpint-truncates.cpp
#include <cstdint>
#include <print>
int main() {
    double d = -2.7;
    int n = 16777217;
    std::println("{} {} {}", int(d), int(std::uint8_t(3.9)), float(n));
}

//--- fpint-implicit.cpp
int main() {
    int n = 3;
    double x = 1.5;
    double d = n;
    int back = x;
}

//--- ptr1-zero-as-null-pointer.cpp
int main() { int* p = 0; }

//--- ptr1-nullptr.cpp
#include <print>
int main() {
    int* p = nullptr;
    const char* s = nullptr;
    std::println("{} {}", p == nullptr, s == nullptr);
}

//--- ptr2-to-void-pointer-and-back.cpp
int main() {
    int y = 1;
    void* v = &y;
    int* p = v;
}

//--- ptr3-derived-to-base.cpp
#include <print>
struct B { int b = 1; };
struct M { int m = 2; };
struct D : B, M { int d = 3; };
int main() {
    D d;
    M* m = &d;
    std::println("{}", m->m);
}

//--- ptr3-ambiguous-base.cpp
struct A { int a = 0; };
struct L : A {};
struct R : A {};
struct D : L, R {};
int main() {
    D d;
    A* p = &d;
}

//--- ptr3-private-base.cpp
struct B { int b = 0; };
struct D : private B {};
int main() { D d; }

//--- bool-implicit-conversion.cpp
int main() {
    int x = 1;
    int* p = &x;
    bool b = p;
    bool c = x;
}

//--- arith-different-floating-types.cpp
int main() {
    float f = 1.0f;
    double d = 2.0;
    double r = f + d;
}

//--- arith-same-type-stays.cpp
#include <cstdint>
#include <print>
int main() {
    int a = 2147483647;
    std::int64_t b = 2147483647;
    std::println("{} {}", a * 2, b * 2);
}

//--- arith-scoped-enumeration.cpp
enum class E { A, B };
int main() {
    E e = E::A;
    int n = e + 1;
}
