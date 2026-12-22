// The C++ twins of test/audit/basic-types.kn, for utils/audit.py --cxx.

//--- mem1-byte-is-eight-bits.cpp
#include <print>
int main() { std::println("{} {} {}", sizeof(char), sizeof(unsigned char), sizeof(bool)); }

//--- mem3-bit-field.cpp
struct S { unsigned a : 3; unsigned b : 5; };
int main() {}

//--- obj2-subobjects-inside-the-object.cpp
#include <array>
#include <print>
struct B { int b = 1; };
struct D : B { int x = 2; std::array<int, 2> a{}; };
int main() {
    D d;
    const unsigned char* lo = reinterpret_cast<const unsigned char*>(&d);
    const unsigned char* hi = lo + sizeof(D);
    const unsigned char* m = reinterpret_cast<const unsigned char*>(&d.a[1]);
    const unsigned char* b = reinterpret_cast<const unsigned char*>(static_cast<B*>(&d));
    std::println("{} {}", lo <= m && m < hi, b == lo);
}

//--- obj8-empty-class-has-size-one.cpp
#include <print>
struct E {};
int main() { std::println("{}", sizeof(E)); }

//--- obj8-empty-base-takes-no-space.cpp
#include <print>
struct E {};
struct D : E { int x = 0; };
int main() { std::println("{}", sizeof(D)); }

//--- obj8-no-unique-address.cpp
#include <print>
struct E {};
struct S { [[no_unique_address]] E e; int x = 0; };
int main() { std::println("{}", sizeof(S)); }

//--- obj9-two-objects-of-one-type-differ.cpp
#include <print>
struct E {};
struct D : E { E e; };
int main() {
    D d;
    const E* base = &d;
    std::println("{} {}", sizeof(D), base != &d.e);
}

//--- obj9-distinct-complete-objects.cpp
#include <print>
struct E {};
int main() {
    E a;
    E b;
    std::println("{}", &a != &b);
}

//--- indet1-scalar-without-initializer.cpp
int main() { int x; }

//--- indet1-member-without-initializer.cpp
struct P { int x; };
int main() { P p; }

//--- stc-static-local-initialized-once.cpp
#include <print>
int next() {
    static int n = 0;
    n += 1;
    return n;
}
int main() { next(); next(); std::println("{}", next()); }

//--- stc-static-destroyed-at-exit.cpp
#include <print>
struct Noisy { int n; constexpr Noisy(int n) : n{n} {} ~Noisy() { std::println("~{}", n); } };
constinit Noisy unused{1};
int main() { std::println("main"); }

//--- stc-automatic-destroyed-in-reverse.cpp
#include <print>
struct Noisy { int n; ~Noisy() { std::println("~{}", n); } };
int main() {
    Noisy a{1};
    {
        Noisy b{2};
        Noisy c{3};
    }
    std::println("end");
}

//--- stc-thread-local.cpp
int counter() {
    thread_local int n = 0;
    return n;
}
int main() { return counter(); }

//--- stc-dynamic-storage.cpp
#include <print>
struct Noisy { int n; ~Noisy() { std::println("~{}", n); } };
int main() {
    Noisy* p = new Noisy{7};
    std::println("{}", p->n);
    delete p;
}

//--- stc-replace-operator-new.cpp
#include <cstddef>
#include <cstdlib>
#include <new>
void* operator new(std::size_t n) { if (void* p = std::malloc(n)) return p; throw std::bad_alloc{}; }
int main() {}

//--- stc-replace-operator-delete.cpp
struct S {
    void operator delete(void* p) {}
};
int main() {}

//--- align1-fundamental-alignments.cpp
#include <print>
struct S { char c; long long x; };
int main() {
    std::println("{} {} {} {} {}", alignof(char), alignof(short), alignof(double), alignof(void*), alignof(S));
    std::println("{}", sizeof(S));
}

//--- align-alignas.cpp
struct alignas(16) V { float x; };
int main() {}

//--- temp4-destroyed-at-end-of-full-expression.cpp
#include <print>
struct Noisy { int n; ~Noisy() { std::println("~{}", n); } };
int value(const Noisy& a) { return a.n; }
int main() {
    std::println("{}", value(Noisy{1}));
    std::println("after");
}

//--- temp8-reverse-order-of-construction.cpp
#include <print>
struct Noisy { int n; ~Noisy() { std::println("~{}", n); } };
int sum(const Noisy& a, const Noisy& b) { return a.n + b.n; }
int main() {
    int s = sum(Noisy{1}, Noisy{2});
    std::println("{}", s);
}

//--- temp6-reference-extends-lifetime.cpp
#include <print>
struct Noisy { int n; ~Noisy() { std::println("~{}", n); } };
int main() {
    const Noisy& r = Noisy{1};
    std::println("use {}", r.n);
}

//--- temp6-member-of-temporary-extends-whole.cpp
#include <print>
struct Noisy { int n = 4; ~Noisy() { std::println("~{}", n); } };
int main() {
    const int& r = Noisy{}.n;
    std::println("use {}", r);
}

//--- temp6-extended-through-parentheses-and-conditional.cpp
#include <print>
struct Noisy { int n; ~Noisy() { std::println("~{}", n); } };
struct Ref { const int& m; };
int main() {
    const Noisy& a = (Noisy{1});
    bool c = true;
    const Noisy& b = c ? Noisy{2} : Noisy{3};
    const Ref& r = Ref{4};
    std::println("use {} {} {}", a.n, b.n, r.m);
}

//--- temp6-static-reference-to-object-with-reference-member.cpp
struct Ref { const int& m; };
int four() { return 4; }
int main() {
    static const Ref& r = Ref{four()};
    return r.m;
}

//--- temp6-extended-through-cast.cpp
#include <print>
struct Noisy { int n = 3; ~Noisy() { std::println("~{}", n); } };
struct Derived : Noisy {};
int main() {
    const Noisy& r = static_cast<const Noisy&>(Noisy{1});
    Noisy&& c = const_cast<Noisy&&>(Noisy{2});
    Noisy&& b = static_cast<Noisy&&>(Derived{});
    std::println("use {} {} {}", r.n, c.n, b.n);
}

//--- temp6-reference-parameter-until-end-of-call.cpp
#include <print>
const int& same(const int& x) { return x; }
int main() {
    int y = same(5) + 1;
    std::println("{}", y);
}

//--- temp6-returned-temporary-not-extended.cpp
const int& dangle() {
    return 5;
}
int main() {}

//--- temp7-range-for-initializer.cpp
#include <print>
#include <vector>
struct Holder {
    std::vector<int> v = {1, 2};
    ~Holder() { std::println("~Holder"); }
    const std::vector<int>& items() const { return v; }
};
Holder make() { return Holder{}; }
int main() {
    for (int x : make().items())
        std::println("{}", x);
}

//--- types2-copy-bytes-of-trivially-copyable.cpp
#include <cstddef>
#include <print>
#include <type_traits>
struct P { int x; double y; };
int main() {
    P a{3, 2.5};
    P b{};
    const unsigned char* from = reinterpret_cast<const unsigned char*>(&a);
    unsigned char* to = reinterpret_cast<unsigned char*>(&b);
    for (std::size_t i = 0; i < sizeof(P); ++i)
        to[i] = from[i];
    std::println("{} {} {}", b.x, b.y, std::is_trivially_copyable_v<P>);
}

//--- types2-user-copy-is-not-trivial.cpp
#include <print>
#include <type_traits>
struct S { int x; S(const S& o) : x{o.x} {} S(int x) : x{x} {} };
int main() { std::println("{}", std::is_trivially_copyable_v<S>); }

//--- types4-padding.cpp
#include <print>
struct S { char c; int x; };
struct T { int x; char c; };
int main() { std::println("{} {}", sizeof(S), sizeof(T)); }

//--- types5-incomplete-class.cpp
struct S;
int main() {}

//--- types5-void-cannot-be-completed.cpp
#include <cstddef>
int main() { std::size_t n = sizeof(void); }

//--- types5-variable-of-type-void.cpp
int main() { void v; }

//--- types10-literal-type-for-constexpr.cpp
struct S { int x; ~S() {} };
constexpr S s{1};
int main() {}

//--- fund-fixed-widths.cpp
#include <cstddef>
#include <cstdint>
#include <print>
int main() {
    std::println("{} {} {} {} {} {}", sizeof(std::int8_t), sizeof(std::int16_t), sizeof(std::int32_t), sizeof(std::int64_t), sizeof(std::size_t), sizeof(std::ptrdiff_t));
}

//--- fund-int-and-long.cpp
int main() { int x = 1; }

//--- fund-std-qualified-fixed-width.cpp
#include <cstddef>
#include <cstdint>
std::size_t f(std::size_t n) { return n; }
int main() {
    std::int32_t x = 1;
    return x;
}

//--- fund2-unsigned-arithmetic-wraps.cpp
#include <cstdint>
#include <print>
int main() {
    std::uint8_t a = 255;
    std::uint32_t sum = a + std::uint8_t(1);
    std::println("{}", sum);
}

//--- fund4-signed-overflow-in-constant.cpp
#include <print>
constexpr int top = 2147483647;
constexpr int m = top + 1;
int main() { std::println("{}", m); }

//--- fund7-character-types-are-distinct.cpp
#include <print>
int kind(char) { return 0; }
int kind(signed char) { return 1; }
int kind(unsigned char) { return 2; }
int main() {
    std::println("{} {} {}", kind('a'), kind((signed char)1), kind((unsigned char)1));
}

//--- fund7-char-arithmetic.cpp
int main() {
    char c = 'a';
    char d = c + 1;
}

//--- fund8-wide-character-types.cpp
int main() { char16_t c = 1; }

//--- fund10-bool-is-not-an-integer.cpp
int main() {
    int n = true;
    return n;
}

//--- fund12-double-is-ieee.cpp
#include <print>
int main() { std::println("{} {} {}", sizeof(float), sizeof(double), 0.1 + 0.2 == 0.3); }

//--- fund12-long-double.cpp
int main() { long double x = 1.0; }

//--- fund14-discarded-void-expression.cpp
#include <print>
int f() { std::println("f"); return 1; }
int main() { static_cast<void>(f()); }

//--- fund15-nullptr-type.cpp
#include <cstddef>
#include <print>
int pick(int*) { return 1; }
int pick(std::nullptr_t) { return 2; }
int main() {
    std::nullptr_t n = nullptr;
    int* p = n;
    std::println("{} {} {}", sizeof(std::nullptr_t), pick(n), p == nullptr);
}

//--- extfp-float16.cpp
#include <stdfloat>
int main() { std::float16_t h = 1.0; }

//--- comp4-object-and-first-member.cpp
#include <print>
struct S { int x; int y; };
int main() {
    S s{4, 5};
    int* p = reinterpret_cast<int*>(&s);
    *p = 9;
    std::println("{}", s.x);
}

//--- comp4-union-and-member.cpp
#include <print>
union U { int i; float f; };
int main() {
    U u{};
    u.i = 3;
    std::println("{}", *reinterpret_cast<int*>(&u) + (static_cast<void*>(&u) == static_cast<void*>(&u.f) ? 1 : 0));
}

//--- comp6-void-pointer-round-trip.cpp
#include <print>
int main() {
    double d = 1.5;
    void* v = &d;
    double* back = static_cast<double*>(v);
    std::println("{}", *back);
}

//--- comp1-pointer-to-member.cpp
struct S { int x; };
int main() { int S::* p = &S::x; }

//--- comp-pointer-past-the-end.cpp
#include <array>
#include <print>
int main() {
    std::array<int, 3> a{1, 2, 3};
    int* p = a.data();
    int n = 0;
    for (int* q = p; q != p + 3; ++q)
        n += *q;
    std::println("{}", n);
}

//--- cv1-const-object.cpp
int main() {
    const int x = 1;
    x = 2;
}

//--- cv1-volatile.cpp
int main() { volatile int x = 1; }

//--- cv3-const-array-elements.cpp
#include <array>
int main() {
    const std::array<int, 2> a{1, 2};
    a[0] = 3;
}

//--- cv5-adding-const-through-a-pointer.cpp
int main() {
    int x = 1;
    int* p = &x;
    const int* q = p;
    int* r = q;
}

//--- cv5-const-below-a-const-level.cpp
#include <print>
int main() {
    int x = 1;
    int* p = &x;
    int** pp = &p;
    const int* const* q = pp;
    const int* const* const* r = &pp;
    std::println("{} {}", **q, ***r);
    const int** bad = pp;
}

//--- rank-mixed-widths.cpp
#include <cstdint>
int main() {
    std::int32_t a = 1;
    std::int64_t b = 2;
    std::int64_t c = a + b;
}

//--- rank-signed-and-unsigned-compare.cpp
int main() {
    int a = -1;
    unsigned b = 1;
    bool lt = a < b;
}
