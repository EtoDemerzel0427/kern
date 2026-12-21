// The C++ twins of test/audit/expr-post.kn, for utils/audit.py --cxx.

//--- sub2-pointer.cpp
#include <array>
#include <concepts>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <memory>
#include <print>
#include <string>
#include <type_traits>
#include <typeinfo>
#include <utility>
#include <vector>
int main() {
    std::array<int32_t, 3> a{1, 2, 3};
    int32_t* p = a.data() + 1;
    p[0] = 5;
    std::println("{} {} {}", p[int8_t(-1)], p[0], p[uint64_t(1)]);
    std::println("{}", std::same_as<decltype((p[0])), int32_t&>);
    return 0;
}

//--- sub2-index-on-the-left.cpp
#include <cstdint>
int main() {
    int32_t x = 1;
    int32_t* p = &x;
    return 0[p];
}

//--- sub2-pointer-one-index.cpp
#include <cstdint>
int main() {
    int32_t x = 1;
    int32_t* p = &x;
    p[];
    void* v = p;
    v[0];
    return 0;
}

//--- sub1-any-number-of-indices.cpp
#include <array>
#include <concepts>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <memory>
#include <print>
#include <string>
#include <type_traits>
#include <typeinfo>
#include <utility>
#include <vector>
struct Grid {
    int32_t operator[]() const { return 0; }
    int32_t operator[](int32_t i) const { return i; }
    int32_t operator[](int32_t i, int32_t j) const { return i * 10 + j; }
};
struct Sum {
    template<typename... T> int32_t operator[](T... xs) const { return (0 + ... + xs); }
};
template<typename... T> int32_t at(T... i) { return Grid{}[i...]; }
int main() {
    Grid g;
    std::println("{} {} {} {}", g[], g[7], g[1, 2], at(3, 4));
    std::println("{} {}", Sum{}[], Sum{}[1, 2, 3]);
    return 0;
}

//--- sub1-default-arguments.cpp
#include <array>
#include <concepts>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <memory>
#include <print>
#include <string>
#include <type_traits>
#include <typeinfo>
#include <utility>
#include <vector>
struct S { int32_t operator[](int32_t i = 1, int32_t j = 5) const { return i * 10 + j; } };
int main() {
    S s;
    std::println("{} {} {}", s[], s[2], s[2, 3]);
    return 0;
}

//--- sub1-static-operator.cpp
#include <array>
#include <concepts>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <memory>
#include <print>
#include <string>
#include <type_traits>
#include <typeinfo>
#include <utility>
#include <vector>
struct S { static int32_t operator[](int32_t i, int32_t j) { return i + j; } };
S make() { std::println("make"); return S{}; }
int main() {
    S s;
    std::println("{} {}", s[1, 2], S::operator[](3, 4));
    std::println("{}", make()[5, 6]);
    return 0;
}

//--- sub1-wrong-number.cpp
#include <cstdint>
struct S { int32_t operator[](int32_t i, int32_t j) const { return i + j; } };
int main() {
    S s;
    return s[1];
}

//--- sub1-braced-argument.cpp
#include <cstdint>
struct P { int32_t x = 0; int32_t y = 0; };
int32_t sum(P p) { return p.x + p.y; }
int main() {
    return sum({1, 2});
}

//--- sub1-order.cpp
#include <array>
#include <concepts>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <memory>
#include <print>
#include <string>
#include <type_traits>
#include <typeinfo>
#include <utility>
#include <vector>
int32_t say(int32_t i) { std::print("{} ", i); return i; }
struct S {
    int32_t v = 1;
    int32_t operator[](int32_t i, int32_t j) const { return v; }
};
S make() { std::print("object "); return S{}; }
int main() {
    std::println("{}", make()[say(1), say(2)]);
    return 0;
}

//--- call1-pointer-to-function.cpp
#include <array>
#include <concepts>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <memory>
#include <print>
#include <string>
#include <type_traits>
#include <typeinfo>
#include <utility>
#include <vector>
using F = int32_t (*)(int32_t);
int32_t twice(int32_t x) { return 2 * x; }
int main() {
    F f = twice;
    std::println("{} {} {}", f(1), (*f)(2), (&twice)(3));
    return 0;
}

//--- call2-virtual.cpp
#include <array>
#include <concepts>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <memory>
#include <print>
#include <string>
#include <type_traits>
#include <typeinfo>
#include <utility>
#include <vector>
struct A { virtual int32_t f() { return 1; } };
struct B : A { int32_t f() override { return 2; } };
int main() {
    B b;
    A& a = b;
    std::println("{} {}", a.f(), a.A::f());
    return 0;
}

//--- call3-undeclared.cpp
int main() {
    return nothing(3);
}

//--- call4-covariant-result.cpp
#include <array>
#include <concepts>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <memory>
#include <print>
#include <string>
#include <type_traits>
#include <typeinfo>
#include <utility>
#include <vector>
struct A { int32_t a = 1; virtual A* self() { return this; } };
struct M { int32_t m = 5; virtual void unused() {} };
struct B : M, A { int32_t b = 2; B* self() override { return this; } };
int main() {
    B b;
    A* a = &b;
    std::println("{} {}", a->self()->a, b.self()->b);
    std::println("{}", std::same_as<decltype(a->self()), A*>);
    return 0;
}

//--- call6-by-value-and-by-reference.cpp
#include <array>
#include <concepts>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <memory>
#include <print>
#include <string>
#include <type_traits>
#include <typeinfo>
#include <utility>
#include <vector>
void f(int32_t x, int32_t& y) { x = 9; y = 9; }
int main() {
    int32_t a = 1;
    int32_t b = 1;
    f(a, b);
    std::println("{} {}", a, b);
    return 0;
}

//--- call7-callee-first.cpp
#include <array>
#include <concepts>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <memory>
#include <print>
#include <string>
#include <type_traits>
#include <typeinfo>
#include <utility>
#include <vector>
using F = void (*)(int32_t);
void f(int32_t a) { std::println("call {}", a); }
F pick() { std::print("pick "); return f; }
int32_t say(int32_t i) { std::print("arg "); return i; }
int main() {
    pick()(say(1));
    return 0;
}

//--- call10-number-of-arguments.cpp
#include <cstdint>
int32_t f(int32_t a, int32_t b = 2) { return a + b; }
int main() {
    f();
    f(1, 2, 3);
    return f(1);
}

//--- call11-c-variadic.cpp
#include <array>
#include <concepts>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <memory>
#include <print>
#include <string>
#include <type_traits>
#include <typeinfo>
#include <utility>
#include <vector>
int main() {
    std::array<char, 32> buf{};
    snprintf(buf.data(), 32, "%.1f %d %d", 1.5f, int8_t(3), true);
    std::println("{} {} {}", buf[0], buf[4], buf[6]);
    return 0;
}

//--- call13-main.cpp
int main() {
    return main();
}

//--- call14-value-category.cpp
#include <array>
#include <concepts>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <memory>
#include <print>
#include <string>
#include <type_traits>
#include <typeinfo>
#include <utility>
#include <vector>
int32_t value() { return 0; }
int32_t& left(int32_t& r) { return r; }
int32_t&& right(int32_t& r) { return std::move(r); }
int main() {
    int32_t x = 0;
    std::println("{} {} {}", std::same_as<decltype((value())), int32_t>,
                 std::same_as<decltype((left(x))), int32_t&>,
                 std::same_as<decltype((right(x))), int32_t&&>);
    return 0;
}

//--- type-conv2-empty.cpp
#include <array>
#include <concepts>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <memory>
#include <print>
#include <string>
#include <type_traits>
#include <typeinfo>
#include <utility>
#include <vector>
struct P { int32_t x = 4; };
template<typename T> T make() { return T(); }
void nothing() { return void(); }
int main() {
    std::println("{} {} {} {}", int32_t(), double{}, bool(), P().x);
    std::println("{} {}", make<int32_t>(), make<P>().x);
    make<void>();
    nothing();
    void{};
    return 0;
}

//--- type-conv1-auto.cpp
#include <array>
#include <concepts>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <memory>
#include <print>
#include <string>
#include <type_traits>
#include <typeinfo>
#include <utility>
#include <vector>
struct Counted {
    int32_t copies = 0;
    Counted() {}
    Counted(const Counted& o) : copies(o.copies + 1) {}
};
int main() {
    const Counted c;
    const int32_t n = 3;
    const int32_t& r = n;
    std::println("{} {}", auto(c).copies, auto{c}.copies);
    std::println("{} {}", auto(r), std::same_as<decltype(auto(r)), int32_t>);
    std::println("{}", auto(Counted()).copies);
    return 0;
}

//--- type-conv1-auto-one-value.cpp
int main() {
    return auto(1, 2);
}

//--- type-conv2-cast-and-braces.cpp
#include <array>
#include <concepts>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <memory>
#include <print>
#include <string>
#include <type_traits>
#include <typeinfo>
#include <utility>
#include <vector>
int main() {
    double d = 2.9;
    std::println("{}", int32_t(d));
    int32_t n = int32_t{d};
    return 0;
}

//--- type-conv2-more-than-one-value.cpp
#include <cstdint>
int main() {
    return int32_t(1, 2);
}

//--- ref2-dot-and-arrow.cpp
#include <cstdint>
struct S { int32_t a = 1; };
int main() {
    S s;
    S* p = &s;
    int32_t x = s->a;
    return p.a;
}

//--- ref4-class-type.cpp
#include <cstdint>
int main() {
    int32_t x = 1;
    return x.y;
}

//--- ref6-value-category.cpp
#include <array>
#include <concepts>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <memory>
#include <print>
#include <string>
#include <type_traits>
#include <typeinfo>
#include <utility>
#include <vector>
struct S {
    int32_t& r;
    int32_t n = 0;
    mutable int32_t m = 2;
    static constexpr int32_t k = 7;
};
S make(int32_t& x) { return S{x}; }
int main() {
    int32_t x = 5;
    const S s{x};
    s.r = 6;
    s.m = 9;
    std::println("{} {} {}", x, s.m, s.k);
    std::println("{} {} {}", std::same_as<decltype((make(x).r)), int32_t&>,
                 std::same_as<decltype((make(x).n)), int32_t&&>,
                 std::same_as<decltype((make(x).k)), const int32_t&>);
    std::println("{} {}", std::same_as<decltype((s.n)), const int32_t&>,
                 std::same_as<decltype((s.m)), int32_t&>);
    return 0;
}

//--- ref1-object-is-evaluated-for-a-static-member.cpp
#include <array>
#include <concepts>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <memory>
#include <print>
#include <string>
#include <type_traits>
#include <typeinfo>
#include <utility>
#include <vector>
struct S { static int32_t f() { return 8; } static constexpr int32_t k = 3; };
S make() { std::print("make "); return S{}; }
int main() {
    std::println("{}", make().f());
    std::println("{}", make().k);
    return 0;
}

//--- ref7-ambiguous-base.cpp
#include <cstdint>
struct A { int32_t a = 1; };
struct B : A {};
struct C : A {};
struct D : B, C {};
int main() {
    D d;
    return d.a;
}

//--- ref1-template-keyword.cpp
#include <array>
#include <concepts>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <memory>
#include <print>
#include <string>
#include <type_traits>
#include <typeinfo>
#include <utility>
#include <vector>
struct S { template<typename T> T get() { return T(3); } };
template<typename X> int32_t f(X x) { return x.template get<int32_t>(); }
int main() {
    std::println("{}", f(S{}));
    return 0;
}

//--- incr1-value-is-the-old-one.cpp
#include <array>
#include <concepts>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <memory>
#include <print>
#include <string>
#include <type_traits>
#include <typeinfo>
#include <utility>
#include <vector>
int main() {
    int32_t x = 1;
    int32_t old = x++;
    int32_t older = x--;
    std::println("{} {} {}", x, old, older);
    double d = 1.5;
    d++;
    std::array<int32_t, 2> a{4, 5};
    int32_t* p = a.data();
    int32_t first = *p++;
    std::println("{} {} {}", d, first, *p);
    std::println("{}", std::same_as<decltype(x++), int32_t>);
    return 0;
}

//--- incr1-operand.cpp
#include <cstdint>
using F = void (*)();
void f() {}
int main() {
    const int32_t c = 1;
    c++;
    bool b = true;
    b++;
    int32_t x = 1;
    x++++;
    F p = f;
    p++;
    return 0;
}

//--- dyn7-to-void-pointer.cpp
#include <array>
#include <concepts>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <memory>
#include <print>
#include <string>
#include <type_traits>
#include <typeinfo>
#include <utility>
#include <vector>
struct A { int32_t a = 1; virtual ~A() {} };
struct I { int32_t i = 1; virtual ~I() {} };
struct B : A, I { int32_t b = 2; };
int main() {
    B b;
    I* p = &b;
    I* null = nullptr;
    std::println("{} {}", dynamic_cast<void*>(p) == &b,
                 dynamic_cast<const void*>(p) == &b);
    std::println("{}", dynamic_cast<void*>(null) == nullptr);
    return 0;
}

//--- dyn4-up-and-down.cpp
struct A { virtual ~A() {} };
struct B : A {};
int main() {
    B b;
    A* a = &b;
    A* up = dynamic_cast<A*>(&b);
    B* back = dynamic_cast<B*>(a);
    return 0;
}

//--- typeid1.cpp
#include <array>
#include <concepts>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <memory>
#include <print>
#include <string>
#include <type_traits>
#include <typeinfo>
#include <utility>
#include <vector>
int main() {
    int32_t x = 1;
    typeid(x);
    return 0;
}

//--- static1-to-reference.cpp
#include <array>
#include <concepts>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <memory>
#include <print>
#include <string>
#include <type_traits>
#include <typeinfo>
#include <utility>
#include <vector>
int32_t which(int32_t& r) { return 1; }
int32_t which(int32_t&& r) { return 2; }
int main() {
    int32_t x = 3;
    std::println("{} {}", which(static_cast<int32_t&>(x)), which(static_cast<int32_t&&>(x)));
    const int32_t& c = static_cast<const int32_t&>(x);
    std::println("{}", &c == &x);
    return 0;
}

//--- static2-down-to-derived.cpp
#include <array>
#include <concepts>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <memory>
#include <print>
#include <string>
#include <type_traits>
#include <typeinfo>
#include <utility>
#include <vector>
struct A { int32_t a = 1; };
struct M { int32_t m = 5; };
struct D : A, M { int32_t d = 2; };
int main() {
    D d;
    M& m = d;
    M* p = &d;
    M* null = nullptr;
    std::println("{} {} {}", static_cast<D&>(m).d, static_cast<D*>(p)->d,
                 static_cast<D*>(null) == nullptr);
    return 0;
}

//--- static2-not-down.cpp
#include <cstdint>
struct A { int32_t a = 1; };
struct V : virtual A {};
struct D : A {};
int main() {
    V v;
    A* a = &v;
    V* back = static_cast<V*>(a);
    const A* c = a;
    D* d = static_cast<D*>(c);
    D&& t = static_cast<D&&>(A{});
    return 0;
}

//--- static4-to-reference-of-a-temporary.cpp
#include <array>
#include <concepts>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <memory>
#include <print>
#include <string>
#include <type_traits>
#include <typeinfo>
#include <utility>
#include <vector>
struct S { std::string s = "a string long enough to be on the heap"; };
int main() {
    std::println("{}", static_cast<S&&>(S{}).s);
    const double& d = static_cast<const double&>(2.5f);
    int32_t&& n = static_cast<int32_t&&>(7);
    n += 1;
    std::println("{} {}", d, n);
    int32_t& bad = static_cast<int32_t&>(3);
    return 0;
}

//--- static4-to-reference-of-a-temporary-runs.cpp
#include <array>
#include <concepts>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <memory>
#include <print>
#include <string>
#include <type_traits>
#include <typeinfo>
#include <utility>
#include <vector>
struct S { std::string s = "a string long enough to be on the heap"; };
int main() {
    std::println("{}", static_cast<S&&>(S{}).s);
    const double& d = static_cast<const double&>(2.5f);
    int32_t&& n = static_cast<int32_t&&>(7);
    n += 1;
    std::println("{} {}", d, n);
    return 0;
}

//--- static4-explicit-constructor.cpp
#include <array>
#include <concepts>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <memory>
#include <print>
#include <string>
#include <type_traits>
#include <typeinfo>
#include <utility>
#include <vector>
struct S { int64_t v; S(uint8_t x) : v(x) {} };
struct T { int32_t v; template<typename U> T(U x) : v(int32_t(x) + 1) {} };
struct A { int32_t a = 1; };
struct D : A { D() { a = 6; } };
struct Pinned { int32_t v; Pinned(int32_t x) : v(x) {} Pinned(const Pinned&) = delete; };
template<typename To, typename From> To convert(const From& f) { return static_cast<To>(f); }
constexpr int64_t f() { return static_cast<int64_t>(convert<A>(D{}).a); }
int main() {
    std::println("{} {}", static_cast<S>(3).v, static_cast<T>(2.5).v);
    std::println("{} {}", f(), static_cast<Pinned>(Pinned(4)).v);
    std::string s = "text";
    std::string moved = static_cast<std::string>(std::move(s));
    std::println("[{}] [{}] {}", s, moved, convert<std::string>(moved).size());
    return 0;
}

//--- static4-no-constructor.cpp
#include <cstdint>
struct S { int32_t v; S(int32_t x, int32_t y) : v(x) {} };
int main() {
    return static_cast<S>(3).v;
}

//--- static4-overloaded-function.cpp
#include <array>
#include <concepts>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <memory>
#include <print>
#include <string>
#include <type_traits>
#include <typeinfo>
#include <utility>
#include <vector>
int32_t f(int32_t x) { return 1; }
int32_t f(double x) { return 2; }
using D = int32_t (*)(double);
int main() {
    std::println("{}", static_cast<D>(f)(1.0));
    return 0;
}

//--- static6-to-void.cpp
#include <array>
#include <concepts>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <memory>
#include <print>
#include <string>
#include <type_traits>
#include <typeinfo>
#include <utility>
#include <vector>
int32_t f() { std::println("f"); return 1; }
int main() {
    static_cast<void>(f());
    return 0;
}

//--- static7-numbers.cpp
#include <array>
#include <concepts>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <memory>
#include <print>
#include <string>
#include <type_traits>
#include <typeinfo>
#include <utility>
#include <vector>
int main() {
    int32_t x = 300;
    double d = -2.9;
    int64_t n = -1;
    std::println("{} {} {} {}", static_cast<uint8_t>(x), static_cast<int32_t>(d),
                 static_cast<uint32_t>(n), static_cast<bool>(d));
    std::println("{}", static_cast<float>(0.1) == 0.1f);
    return 0;
}

//--- static4-pointer-to-bool.cpp
#include <array>
#include <concepts>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <memory>
#include <print>
#include <string>
#include <type_traits>
#include <typeinfo>
#include <utility>
#include <vector>
using F = void (*)();
void f() {}
int main() {
    int32_t x = 1;
    int32_t* p = &x;
    int32_t* null = nullptr;
    F fp = f;
    std::println("{} {} {}", static_cast<bool>(p), bool(null), bool(fp));
    return 0;
}

//--- static9-enums-and-integers.cpp
#include <array>
#include <concepts>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <memory>
#include <print>
#include <string>
#include <type_traits>
#include <typeinfo>
#include <utility>
#include <vector>
enum class E : uint8_t { A, B, C };
int main() {
    std::println("{} {}", static_cast<int32_t>(E::C), static_cast<E>(1) == E::B);
    return 0;
}

//--- static10-enums-and-others.cpp
enum class E { A, B };
enum class F { X, Y };
int main() {
    double d = static_cast<double>(E::B);
    E e = static_cast<E>(1.9);
    F f = static_cast<F>(E::B);
    return 0;
}

//--- static14-void-pointer.cpp
#include <array>
#include <concepts>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <memory>
#include <print>
#include <string>
#include <type_traits>
#include <typeinfo>
#include <utility>
#include <vector>
int main() {
    int32_t x = 1;
    void* v = &x;
    const void* c = v;
    std::println("{} {}", *static_cast<int32_t*>(v), *static_cast<const int32_t*>(c));
    return 0;
}

//--- static14-void-pointer-const.cpp
#include <cstdint>
int main() {
    int32_t x = 1;
    const void* c = &x;
    int32_t* p = static_cast<int32_t*>(c);
    return 0;
}

//--- static5-nothing-else.cpp
#include <cstdint>
int main() {
    int32_t x = 1;
    float* f = static_cast<float*>(&x);
    int64_t n = static_cast<int64_t>(&x);
    int64_t& r = static_cast<int64_t&>(x);
    return 0;
}

//--- reinterpret4-pointer-and-integer.cpp
#include <array>
#include <concepts>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <memory>
#include <print>
#include <string>
#include <type_traits>
#include <typeinfo>
#include <utility>
#include <vector>
int main() {
    int32_t x = 1;
    int32_t* p = &x;
    uint64_t n = reinterpret_cast<uint64_t>(p);
    std::println("{}", reinterpret_cast<int32_t*>(n) == p);
    int32_t small = reinterpret_cast<int32_t>(p);
    return 0;
}

//--- reinterpret4-round-trip.cpp
#include <array>
#include <concepts>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <memory>
#include <print>
#include <string>
#include <type_traits>
#include <typeinfo>
#include <utility>
#include <vector>
int main() {
    int32_t x = 1;
    int32_t* p = &x;
    uint64_t n = reinterpret_cast<uint64_t>(p);
    std::println("{}", reinterpret_cast<int32_t*>(n) == p);
    return 0;
}

//--- reinterpret2-own-type.cpp
#include <array>
#include <concepts>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <memory>
#include <print>
#include <string>
#include <type_traits>
#include <typeinfo>
#include <utility>
#include <vector>
enum class E { A, B };
int main() {
    int32_t x = 4;
    E e = E::B;
    std::println("{} {}", reinterpret_cast<int32_t>(x), reinterpret_cast<E>(e) == E::B);
    return 0;
}

//--- reinterpret6-functions.cpp
#include <array>
#include <concepts>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <memory>
#include <print>
#include <string>
#include <type_traits>
#include <typeinfo>
#include <utility>
#include <vector>
int32_t f(int32_t x) { return x + 1; }
using F = int32_t (*)(int32_t);
using G = void (*)();
int main() {
    G g = reinterpret_cast<G>(f);
    void* v = reinterpret_cast<void*>(f);
    std::println("{} {}", reinterpret_cast<F>(g)(1), reinterpret_cast<F>(v)(2));
    return 0;
}

//--- reinterpret11-reference.cpp
#include <array>
#include <concepts>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <memory>
#include <print>
#include <string>
#include <type_traits>
#include <typeinfo>
#include <utility>
#include <vector>
int main() {
    int32_t x = 1;
    uint32_t& u = reinterpret_cast<uint32_t&>(x);
    u = 7;
    std::println("{} {}", x, reinterpret_cast<uint32_t&&>(x));
    std::println("{}", reinterpret_cast<uint8_t*>(&x) == &reinterpret_cast<uint8_t&>(x));
    return 0;
}

//--- reinterpret2-not.cpp
#include <cstdint>
int main() {
    const int32_t x = 1;
    uint8_t* p = reinterpret_cast<uint8_t*>(&x);
    uint32_t& u = reinterpret_cast<uint32_t&>(x);
    const int32_t* q = &x;
    uint8_t** pp = reinterpret_cast<uint8_t**>(&q);
    double d = 1.0;
    int64_t n = reinterpret_cast<int64_t>(d);
    int32_t* z = reinterpret_cast<int32_t*>(nullptr);
    uint32_t&& t = reinterpret_cast<uint32_t&&>(5);
    return 0;
}

//--- const3-pointers.cpp
#include <array>
#include <concepts>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <memory>
#include <print>
#include <string>
#include <type_traits>
#include <typeinfo>
#include <utility>
#include <vector>
int main() {
    int32_t x = 1;
    const int32_t* p = &x;
    *const_cast<int32_t*>(p) = 2;
    int32_t* q = &x;
    const int32_t* const* pp = const_cast<const int32_t* const*>(&q);
    std::println("{} {}", x, **const_cast<int32_t**>(pp));
    return 0;
}

//--- const4-references.cpp
#include <array>
#include <concepts>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <memory>
#include <print>
#include <string>
#include <type_traits>
#include <typeinfo>
#include <utility>
#include <vector>
struct S { int32_t v = 3; };
int main() {
    std::string s = "text";
    const std::string& c = s;
    const_cast<std::string&>(c) += "!";
    std::string taken = const_cast<std::string&&>(c);
    std::println("[{}] [{}] {}", s, taken, const_cast<S&&>(S{}).v);
    return 0;
}

//--- const3-nothing-else.cpp
#include <cstdint>
int main() {
    const int32_t x = 1;
    float* p = const_cast<float*>(&x);
    int32_t n = const_cast<int32_t>(x);
    int32_t& r = const_cast<int32_t&>(3);
    int32_t&& t = const_cast<int32_t&&>(3);
    return 0;
}

//--- casts-compile-time.cpp
#include <array>
#include <concepts>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <memory>
#include <print>
#include <string>
#include <type_traits>
#include <typeinfo>
#include <utility>
#include <vector>
struct S { int32_t v = 3; constexpr int32_t operator[](int32_t a, int32_t b) const { return a * b + v; } };
struct A { virtual ~A() {} };
constexpr int32_t f() {
    int32_t x = 4;
    const int32_t& c = x;
    const_cast<int32_t&>(c) = 6;
    int32_t&& t = static_cast<int32_t&&>(2);
    A* null = nullptr;
    return S{}[2, x] + auto(t) + int32_t() + (bool(&x) ? 100 : 0)
        + (dynamic_cast<void*>(null) == nullptr ? 1000 : 0);
}
static_assert(f() == 1117);
int main() {
    std::println("{}", f());
    return 0;
}

//--- static4-returned-cast-of-a-local.cpp
#include <array>
#include <concepts>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <memory>
#include <print>
#include <string>
#include <type_traits>
#include <typeinfo>
#include <utility>
#include <vector>
std::string&& f() {
    std::string s = "a";
    return static_cast<std::string&&>(s);
}
const std::string& g() {
    return static_cast<const std::string&>(std::string("x"));
}
int main() { return 0; }

//--- ref6-returned-member-of-a-local.cpp
#include <cstdint>
struct S { int32_t n = 3; };
int32_t& f() {
    S s;
    return s.n;
}
int32_t&& g() {
    return S{}.n;
}
int main() { return 0; }
