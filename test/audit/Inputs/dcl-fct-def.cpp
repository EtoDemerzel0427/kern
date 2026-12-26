// The C++ twins of test/audit/dcl-fct-def.kn, for utils/audit.py --cxx.

//--- general1-bodies.cpp
#include <array>
#include <concepts>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <initializer_list>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <string_view>
#include <source_location>
#include <type_traits>
#include <typeinfo>
#include <unordered_map>
#include <utility>
#include <vector>
int32_t largest(int32_t a, int32_t b, int32_t c) {
    int32_t m = (a > b) ? a : b;
    return (m > c) ? m : c;
}
auto half(double x) -> double { return x / 2.0; }
struct S {
    int32_t v;
    S(int32_t x) : v{x} {}
    int32_t get() const;
};
int32_t S::get() const { return v; }
int main() {
    S s{4};
    std::println("{} {} {}", largest(1, 5, 3), half(3.0), s.get());
    return 0;
}

//--- general1-function-try.cpp
#include <cstdint>
struct S {
    int32_t x;
    S() try : x{1} {} catch (int32_t e) {}
};
int32_t f() try { return 1; } catch (int32_t e) { return 2; }
int main() {
    return f();
}

//--- general1-try-alone.cpp
#include <cstdint>
int32_t f() try { return 1; }
int main() {
    return f();
}

//--- general1-override-outside.cpp
struct B { virtual void f() {} };
struct D : B { void f() override; };
void D::f() override {}
void g() override {}
void h() final;
int main() {
    return 0;
}

//--- general2-only-outside-functions.cpp
#include <cstdint>
int main() {
    int32_t inner(int32_t x) { return x; }
    return 0;
}

//--- general2-abstract.cpp
struct A { virtual void f() = 0; };
A declared();
void deleted(A a) = delete;
void defined(A a) {}
int main() {
    return 0;
}

//--- general2-class-defined-later.cpp
#include <cstdint>
int32_t get(S s) { return s.v; }
struct S { int32_t v = 3; };
int main() {
    return get(S{});
}

//--- general4-initializers.cpp
#include <cstdint>
int32_t f() : x{1} { return 1; }
struct S {
    int32_t x = 0;
    void g() : x{1} {}
};
int main() {
    return 0;
}

//--- general6-unnamed.cpp
#include <cstdint>
int32_t second(int32_t, int32_t b) { return b; }
int main() {
    return second(1, 2);
}

//--- general8-func.cpp
#include <array>
#include <concepts>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <initializer_list>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <string_view>
#include <source_location>
#include <type_traits>
#include <typeinfo>
#include <unordered_map>
#include <utility>
#include <vector>
void f() {
    std::println("{}", __func__);
}
int main() {
    f();
    return 0;
}

//--- default1-which.cpp
#include <cstdint>
int32_t f() = default;
struct S {
    int32_t x = 0;
    void g() = default;
    S(int32_t a) = default;
    bool operator!() const = default;
    S& operator+=(const S&) = default;
};
int main() {
    return 0;
}

//--- default1-default-argument.cpp
#include <cstdint>
struct S {
    S(int32_t a = 0) = default;
};
struct T {
    T() = default;
    T(const T&, int32_t n = 0) = default;
};
int main() {
    return 0;
}

//--- default1-comparison.cpp
#include <cstdint>
struct P {
    int32_t x = 1;
    bool operator==(const P&) const = default;
};
int main() {
    P a;
    P b;
    return a == b ? 0 : 1;
}

//--- default1-auto-parameter.cpp
struct S {
    int n = 0;
    S(const auto& x) = default;
};
int main() {
    return 0;
}

//--- default1-template.cpp
#include <cstdint>
struct S {
    int32_t x = 1;
    template<typename T> S(T) = default;
};
int main() {
    return 0;
}

//--- default2-return-type.cpp
struct A { void operator=(const A&) = default; };
struct B { B operator=(const B&) = default; };
struct C { C& operator=(C) = default; };
struct D { auto operator=(const D&) = default; };
int main() {
    return 0;
}

//--- default2-const-operator.cpp
struct A { A& operator=(const A&) const = default; };
int main() {
    return 0;
}

//--- default2-ref-qualified.cpp
#include <cstdint>
struct S {
    int32_t x = 3;
    S() = default;
    S(const S&) = default;
    S& operator=(const S&) & = default;
};
int main() {
    S a;
    S b;
    a.x = 5;
    b = a;
    return b.x;
}

//--- default2-ref-qualified-temporary.cpp
#include <cstdint>
struct S {
    int32_t x = 3;
    S() = default;
    S(const S&) = default;
    S& operator=(const S&) & = default;
};
int main() {
    S a;
    S{} = a;
    return 0;
}

//--- default2-explicit-object.cpp
#include <cstdint>
struct S {
    int32_t x = 3;
    S() = default;
    S(const S&) = default;
    S& operator=(this S& self, const S&) = default;
};
int main() {
    S a;
    S b;
    a.x = 5;
    b = a;
    return b.x;
}

//--- default2-copy-from-non-const.cpp
#include <cstdint>
struct S {
    int32_t x = 0;
    S() = default;
    S(S&) = default;
    S& operator=(S&) = default;
};
int main() {
    return 0;
}

//--- default2-const-is-kept.cpp
#include <cstdint>
struct Thief {
    int32_t x = 1;
    Thief() = default;
    Thief(Thief& o) : x{o.x} { o.x = 0; }
};
struct Holder {
    Thief t;
    Holder() = default;
    Holder(const Holder&) = default;
};
int main() {
    const Holder a;
    Holder b = a;
    return a.t.x;
}

//--- default2-move-from-const.cpp
#include <cstdint>
struct S {
    int32_t x = 0;
    S() = default;
    S(const S&&) = default;
};
int main() {
    S a;
    S b = static_cast<S&&>(a);
    return 0;
}

//--- default3-constexpr.cpp
#include <cstdint>
struct S {
    int32_t x = 7;
    S() = default;
    S(const S&) = default;
};
constexpr S a;
constexpr S b = a;
static_assert(b.x == 7);
int main() {
    return 0;
}

//--- default5-member-by-member.cpp
#include <array>
#include <concepts>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <initializer_list>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <string_view>
#include <source_location>
#include <type_traits>
#include <typeinfo>
#include <unordered_map>
#include <utility>
#include <vector>
struct Loud {
    int32_t n;
    Loud(int32_t x) : n{x} {}
    Loud(const Loud& o) : n{o.n} { std::println("copy {}", n); }
    Loud(Loud&& o) : n{o.n} { std::println("move {}", n); }
    Loud& operator=(const Loud& o) { n = o.n; std::println("assign {}", n); return *this; }
    Loud& operator=(Loud&& o) { n = o.n; std::println("move-assign {}", n); return *this; }
    ~Loud() { std::println("end {}", n); }
};
struct Two {
    Loud a{1};
    Loud b{2};
    Two() = default;
    Two(const Two&) = default;
    Two(Two&&) = default;
    Two& operator=(const Two&) = default;
    Two& operator=(Two&&) = default;
    ~Two() = default;
};
int main() {
    Two x;
    Two y = x;
    Two z = std::move(x);
    y = z;
    z = std::move(y);
    return 0;
}

//--- default5-cannot-be-written.cpp
#include <array>
#include <concepts>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <initializer_list>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <string_view>
#include <source_location>
#include <type_traits>
#include <typeinfo>
#include <unordered_map>
#include <utility>
#include <vector>
struct A {
    std::unique_ptr<int32_t> p;
    A() = default;
    A(const A&) = default;
};
struct B {
    int32_t& r;
    B(int32_t& x) : r{x} {}
    B(const B&) = default;
    B& operator=(const B&) = default;
};
struct C {
    const int32_t k = 1;
    C() = default;
    C& operator=(C&&) = default;
};
struct D {
    int32_t& r;
    D() = default;
};
int main() {
    return 0;
}

//--- default5-in-a-template.cpp
#include <array>
#include <concepts>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <initializer_list>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <string_view>
#include <source_location>
#include <type_traits>
#include <typeinfo>
#include <unordered_map>
#include <utility>
#include <vector>
template<typename T>
struct Box {
    T v;
    Box(T x) : v{std::move(x)} {}
    Box(const Box&) = default;
    Box(Box&&) = default;
    Box& operator=(const Box&) = default;
    Box& operator=(Box&&) = default;
};
struct Holder { Box<std::unique_ptr<int32_t>> b; };
int main() {
    Box<std::unique_ptr<int32_t>> a{std::make_unique<int32_t>(3)};
    Box<std::unique_ptr<int32_t>> b = std::move(a);
    a = std::move(b);
    Box<std::string> s{"text"};
    Box<std::string> t = s;
    std::println("{} {}", *a.v, t.v);
    std::println("{}", std::copy_constructible<Box<std::string>>);
    std::println("{}", std::copy_constructible<Box<std::unique_ptr<int32_t>>>);
    std::println("{}", std::move_constructible<Box<std::unique_ptr<int32_t>>>);
    std::println("{}", std::copy_constructible<Holder>);
    return 0;
}

//--- default5-in-a-template-used.cpp
#include <array>
#include <concepts>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <initializer_list>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <string_view>
#include <source_location>
#include <type_traits>
#include <typeinfo>
#include <unordered_map>
#include <utility>
#include <vector>
template<typename T>
struct Box {
    T v;
    Box(T x) : v{std::move(x)} {}
    Box(const Box&) = default;
    Box& operator=(const Box&) = default;
};
int main() {
    Box<std::unique_ptr<int32_t>> a{nullptr};
    Box<std::unique_ptr<int32_t>> b = a;
    Box<std::unique_ptr<int32_t>> c{a};
    a = a;
    return 0;
}

//--- default5-template-default-constructor.cpp
#include <array>
#include <concepts>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <initializer_list>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <string_view>
#include <source_location>
#include <type_traits>
#include <typeinfo>
#include <unordered_map>
#include <utility>
#include <vector>
struct N { int32_t v; N(int32_t x) : v{x} {} };
template<typename T>
struct Box {
    T v;
    Box() = default;
    Box(T x) : v{x} {}
};
template<typename T> struct Derived : T { Derived() = default; };
template<typename T> struct Outer {
    struct Inner { T v; Inner() = default; };
};
int main() {
    Box<N> b{N{3}};
    std::println("{} {}", std::default_initializable<Box<N>>, std::default_initializable<Box<std::string>>);
    std::println("{} {}", std::default_initializable<Derived<N>>, std::default_initializable<Outer<N>::Inner>);
    return b.v.v;
}

//--- default5-template-default-constructor-used.cpp
#include <cstdint>
struct N { int32_t v; N(int32_t x) : v{x} {} };
template<typename T> struct Box { T v; Box() = default; };
template<typename T> struct Derived : virtual T { Derived() = default; };
int main() {
    Box<N> b;
    Derived<N> d;
    return 0;
}

//--- default5-move-falls-back.cpp
#include <array>
#include <concepts>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <initializer_list>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <string_view>
#include <source_location>
#include <type_traits>
#include <typeinfo>
#include <unordered_map>
#include <utility>
#include <vector>
struct CopyOnly {
    int32_t x = 5;
    CopyOnly() = default;
    CopyOnly(const CopyOnly&) = default;
    CopyOnly(CopyOnly&&) = delete;
};
template<typename T>
struct Box {
    T v;
    Box() = default;
    Box(const Box&) = default;
    Box(Box&&) = default;
};
int main() {
    Box<CopyOnly> a;
    Box<CopyOnly> b = std::move(a);
    return b.v.x;
}

//--- default5-outside.cpp
#include <cstdint>
struct S {
    int32_t x = 3;
    S();
    S(const S&);
    S& operator=(const S&);
    ~S();
};
S::S() = default;
S::S(const S&) = default;
S& S::operator=(const S&) = default;
S::~S() = default;
int main() {
    S a;
    S b = a;
    b = a;
    return 0;
}

//--- default5-private.cpp
#include <cstdint>
struct S {
    static S make() { return S{}; }
private:
    int32_t x = 1;
    S() = default;
    S(const S&) = default;
};
int main() {
    S a = S::make();
    S b;
    S c = a;
    return 0;
}

//--- default5-virtual-assignment.cpp
#include <cstdint>
struct B {
    int32_t x = 0;
    B() = default;
    B(const B&) = default;
    virtual ~B() = default;
    virtual B& operator=(const B&) = default;
};
int main() {
    B a;
    B b;
    b = a;
    return b.x;
}

//--- default5-trivial.cpp
#include <array>
#include <concepts>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <initializer_list>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <string_view>
#include <source_location>
#include <type_traits>
#include <typeinfo>
#include <unordered_map>
#include <utility>
#include <vector>
struct A {
    int32_t x = 0;
    A() = default;
    A(const A&) = default;
    A& operator=(const A&) = default;
    ~A() = default;
};
struct B {
    int32_t x = 0;
    B() = default;
    B(const B& o) : x{o.x} {}
};
int main() {
    std::println("{} {}", std::is_trivially_copyable_v<A>, std::is_trivially_copyable_v<B>);
    return 0;
}

//--- delete2-call.cpp
#include <cstdint>
int32_t half(int32_t x) { return x / 2; }
int32_t half(double) = delete;
struct S {
    void g() = delete;
    auto h() = delete;
};
int main() {
    S s;
    s.g();
    s.h();
    half(2);
    return half(2.5);
}

//--- delete2-address.cpp
#include <cstdint>
using F = int32_t(*)(int32_t);
using G = int32_t(*)(double);
int32_t f(int32_t x) { return x; }
int32_t f(double) = delete;
int main() {
    F p = &f;
    G q = &f;
    return p(0);
}

//--- delete2-not-evaluated.cpp
#include <cstddef>
#include <cstdint>
void f(int32_t) = delete;
int32_t g() = delete;
struct S { S() = delete; };
int main() {
    using T = decltype(f(1));
    std::size_t n = sizeof(g());
    using U = decltype(S());
    return 0;
}

//--- delete2-in-a-concept.cpp
#include <array>
#include <concepts>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <initializer_list>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <string_view>
#include <source_location>
#include <type_traits>
#include <typeinfo>
#include <unordered_map>
#include <utility>
#include <vector>
void f(int32_t) = delete;
void f(double) {}
template<typename T> concept Takes = requires(T t) { f(t); };
int main() {
    std::println("{} {}", Takes<int32_t>, Takes<double>);
    return 0;
}

//--- delete2-conversion.cpp
#include <cstdint>
struct S {
    operator bool() const = delete;
    operator int32_t() const { return 4; }
};
int main() {
    S s;
    if (s) {
        return 1;
    }
    return s;
}

//--- delete2-virtual.cpp
#include <cstdint>
struct B {
    virtual int32_t f() = delete;
    virtual int32_t g() { return 3; }
};
struct D : B {
    int32_t f() override = delete;
    int32_t g() override { return 4; }
};
int main() {
    D d;
    B& b = d;
    return b.g();
}

//--- delete2-virtual-mismatch.cpp
struct B {
    virtual void f() = delete;
    virtual void g() {}
};
struct D : B {
    void f() override {}
    void g() override = delete;
};
int main() {
    return 0;
}

//--- delete3-only-double.cpp
struct OnlyDouble {
    double d;
    OnlyDouble() = delete;
    template<typename T> OnlyDouble(T) = delete;
    OnlyDouble(double x) : d{x} {}
};
int main() {
    OnlyDouble a{1.5};
    OnlyDouble b{1};
    OnlyDouble c;
    return 0;
}

//--- delete3-move-only.cpp
#include <array>
#include <concepts>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <initializer_list>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <string_view>
#include <source_location>
#include <type_traits>
#include <typeinfo>
#include <unordered_map>
#include <utility>
#include <vector>
struct MoveOnly {
    int32_t v = 6;
    MoveOnly() = default;
    MoveOnly(const MoveOnly&) = delete;
    MoveOnly(MoveOnly&&) = default;
    MoveOnly& operator=(const MoveOnly&) = delete;
    MoveOnly& operator=(MoveOnly&&) = default;
    ~MoveOnly() = default;
};
int main() {
    MoveOnly p;
    MoveOnly q = std::move(p);
    p = std::move(q);
    MoveOnly r = p;
    return p.v;
}

//--- delete3-new.cpp
#include <cstddef>
struct S {
    void* operator new(std::size_t n) = delete;
};
int main() {
    return 0;
}

//--- delete3-destructor.cpp
struct S {
    ~S() = delete;
};
int main() {
    return 0;
}

//--- delete4-not-first.cpp
struct S {
    S();
    void f();
};
S::S() = delete;
void S::f() = delete;
void g();
void g() = delete;
int main() {
    return 0;
}

//--- delete4-body.cpp
void f() = delete;
void f() {}
int main() {
    return 0;
}

//--- delete4-specialization.cpp
#include <cstdint>
template<typename T> int32_t f(T x) { return 1; }
int32_t f(double) = delete;
int main() {
    f(1);
    return f(1.0);
}

//--- coroutine1-none.cpp
struct Task {};
Task f() { co_return; }
Task g() { co_yield 1; }
int main() {
    return 0;
}
