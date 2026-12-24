// The C++ twins of test/audit/class-special.kn, for utils/audit.py --cxx.

//--- special1-used-only-when-needed.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct NoCopy { NoCopy() {} NoCopy(const NoCopy&) = delete; };
struct Holds { NoCopy n{}; int32_t v = 3; };
int main() { Holds h{}; std::println("{}", h.v); return 0; }

//--- special1-six-of-them.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct T {
    std::string s = "t";
    T() { std::println("make"); }
    T(const T& o) : s{o.s} { std::println("copy"); }
    T(T&& o) : s{std::move(o.s)} { std::println("move"); }
    T& operator=(const T& o) { s = o.s; std::println("copy="); return *this; }
    T& operator=(T&& o) { s = std::move(o.s); std::println("move="); return *this; }
    ~T() { std::println("gone"); }
};
struct Holds { T t{}; };
int main() {
    Holds a{};
    Holds b = a;
    Holds c = std::move(a);
    b = c;
    b = std::move(c);
    return 0;
}

//--- special5-defaulted-late-is-not-trivial.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { A(); A(const A&) = default; int32_t v = 0; };
A::A() {}
int main() { std::println("{}", std::is_trivially_copyable_v<A>); return 0; }

//--- ctor1-return-type.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { void A() {} };
int main() { return 0; }

//--- ctor1-outside.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v; A(int32_t v); A(); };
A::A(int32_t v) : v{v} {}
A::A() : A{7} {}
int main() { std::println("{} {}", A{}.v, A{2}.v); return 0; }

//--- ctor1-static-virtual-const.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { static A() {} };
struct B { virtual B() {} };
struct C { C() const {} };
struct D { D() & {} };
int main() { return 0; }

//--- ctor1-parameters.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v = 0; A(int32_t a, int32_t b = 2, int32_t c = 3) : v{a * 100 + b * 10 + c} {} };
int main() { std::println("{} {} {}", A(1).v, A(1, 5).v, A{1, 5, 6}.v); return 0; }

//--- ctor1-called-as-a-member.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { A() {} A(int32_t v) {} void f() { this->A(1); } };
int main() { A a{}; a.A(); a.A::A(); A::A(); return 0; }

//--- ctor1-functional-notation-is-a-new-object.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v = 5; A(int32_t v) : v{v} {} A() { A(1); } };
int main() { std::println("{}", A{}.v); return 0; }

//--- ctor1-return.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v = 1; A(bool b) { if (b) { return; } v = 2; } };
int main() { std::println("{} {}", A{true}.v, A{false}.v); return 0; }

//--- ctor1-return-a-value.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { A() { return 1; } };
int main() { return 0; }

//--- ctor1-address.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { A() {} };
int main() { auto p = &A::A; return 0; }

//--- ctor4-const-object-while-made.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v = 1; A() { v = 2; set(); } void set() { v = v + 1; } ~A() { v = 0; std::println("gone {}", v); } };
int main() { const A a{}; std::println("{}", a.v); return 0; }

//--- ctor-overloads.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A {
    int32_t k = 0;
    A(int32_t) : k{1} {}
    A(double) : k{2} {}
    A(std::string_view) : k{3} {}
    A(int32_t, int32_t) : k{4} {}
    A(std::initializer_list<int32_t>) : k{5} {}
};
int main() { std::println("{} {} {} {}", A(1).k, A(1.5).k, A("x").k, A(1, 2).k); return 0; }

//--- ctor-two-the-same.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { A(int32_t a) {} A(int32_t b) {} };
int main() { return 0; }

//--- ctor-other-class-name.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { B() {} };
int main() { return 0; }

//--- ctor-virtual-call-inside.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { A() { std::println("A {}", name()); } virtual std::string_view name() const { return "a"; } virtual ~A() { std::println("~A {}", name()); } };
struct B : A { B() { std::println("B {}", name()); } std::string_view name() const override { return "b"; } ~B() { std::println("~B {}", name()); } };
int main() { B b{}; return 0; }

//--- default1-all-parameters-have-defaults.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v; A(int32_t v = 9) : v{v} {} };
struct H { A a; };
int main() { A a{}; A b; H h{}; std::println("{} {} {}", a.v, b.v, h.a.v); return 0; }

//--- default1-ambiguous.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { A() {} A(int32_t v = 9) {} };
int main() { A a{}; return 0; }

//--- default1-not-made-beside-another.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v; A(int32_t v) : v{v} {} };
int main() { A a{}; A b; return 0; }

//--- default1-made-beside-a-template.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v = 1; template <typename T> A(T x) {} };
int main() { A a{}; return 0; }

//--- default2-deleted-for-a-reference.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t& r; };
struct B { int32_t& r; B() = default; };
int main() { A a{}; B b{}; return 0; }

//--- default2-deleted-for-const.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { const int32_t c; A() = default; };
int main() { A a{}; return 0; }

//--- default2-const-with-a-default.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { const int32_t c = 4; A() = default; };
int main() { A a{}; std::println("{}", a.c); return 0; }

//--- default2-member-without.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct M { M(int32_t) {} };
struct A { M m; };
struct B : M {};
int main() { A a{}; B b{}; return 0; }

//--- default2-member-private.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
class M { M() {} };
struct A { M m; };
int main() { A a{}; return 0; }

//--- default4-order.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct P { P(std::string_view s) { std::println("{}", s); } };
struct X { P p{"x"}; };
struct Y { P p{"y"}; };
struct A : X, Y { P a{"a"}; P b{"b"}; A() : b{"B"} { std::println("body"); } };
int main() { A a{}; return 0; }

//--- default5-constexpr.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v = 3; constexpr A() = default; };
struct B { int32_t v = 4; constexpr B() {} };
constexpr A a{};
constexpr B b{};
static_assert(a.v + b.v == 7, "both");
int main() { return 0; }

//--- copyctor1-extra-parameters.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v = 1; A() {} A(const A& o, int32_t k = 5) : v{o.v + k} {} };
int main() { A a{}; A b = a; A c{a, 1}; std::println("{} {}", b.v, c.v); return 0; }

//--- copyctor2-extra-parameters-move.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v = 1; A() {} A(A&& o, int32_t k = 5) : v{o.v + k} { o.v = 0; } };
int main() { A a{}; A b = std::move(a); std::println("{} {}", b.v, a.v); return 0; }

//--- copyctor1-from-non-const.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v = 1; A() {} A(A& o) : v{o.v} { o.v = 0; } };
int main() { A a{}; A b{a}; std::println("{} {}", b.v, a.v); return 0; }

//--- copyctor3-both.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v = 1; A() {} A(const A&) : v{2} {} A(A&&) : v{3} {} };
A make() { return A{}; }
const A& pass(const A& a) { return a; }
int main() { A a{}; A b{a}; A c{std::move(a)}; A d = make(); A e = pass(a); const A k{}; A f = std::move(k); std::println("{} {} {} {} {}", b.v, c.v, d.v, e.v, f.v); return 0; }

//--- copyctor5-by-value.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { A() {} A(A a) {} };
int main() { return 0; }

//--- copyctor5-template-by-value.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v = 1; A() {} template <typename T> A(T t) : v{2} {} };
int main() { A a{}; A b{a}; std::println("{}", b.v); return 0; }

//--- copyctor5-forwarding-template-is-better.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v = 1; A() {} template <typename T> A(T&& t) : v{2} {} };
int main() { A a{}; const A k{}; A b{a}; A c{k}; A d{std::move(a)}; std::println("{} {} {}", b.v, c.v, d.v); return 0; }

//--- copyctor6-not-beside-a-move.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { A() {} A(A&&) {} };
int main() { A a{}; A b = a; return 0; }

//--- copyctor6-not-beside-a-move-assignment.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { A() {} A& operator=(A&&) { return *this; } };
int main() { A a{}; A b = a; A c = std::move(a); return 0; }

//--- copyctor6-beside-a-destructor.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v = 1; ~A() {} };
int main() { A a{}; A b = a; std::println("{}", b.v); return 0; }

//--- copyctor6-beside-a-copy-assignment.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v = 1; A& operator=(const A&) { return *this; } };
int main() { A a{}; A b = a; std::println("{}", b.v); return 0; }

//--- copyctor8-moves-fall-back-to-copies.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct C { int32_t n = 0; C() {} C(const C& o) : n{o.n + 1} {} };
struct H { C c{}; };
int main() { H a{}; H b = std::move(a); std::println("{}", b.c.n); return 0; }

//--- copyctor10-deleted-by-a-member.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct M { M() {} M(const M&) = delete; M(M&&) {} };
struct A { M m{}; };
int main() { A a{}; A b = std::move(a); A c = b; return 0; }

//--- copyctor10-deleted-by-a-base.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct M { M() {} M(const M&) = delete; };
struct A : M {};
int main() { A a{}; A c = a; return 0; }

//--- copyctor10-rvalue-reference-member.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t&& r; };
int main() { A a{4}; A b = a; return 0; }

//--- copyctor10-defaulted-move-that-cannot.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct M { int32_t n = 0; M() {} M(const M& o) : n{o.n + 1} {} M(M&&) = delete; };
template <typename T> struct A { T m{}; A() {} A(const A&) = default; A(A&&) = default; };
int main() { A<M> a{}; A<M> b = std::move(a); std::println("{}", b.m.n); return 0; }

//--- copyctor14-memberwise.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct N { std::string_view s; N(std::string_view s) : s{s} {} N(const N& o) : s{o.s} { std::println("{}", s); } };
struct B1 { N n{"b1"}; };
struct B2 { N n{"b2"}; };
struct A : B1, B2 { N x{"x"}; std::array<N, 2> y{N{"y0"}, N{"y1"}}; int32_t z = 6; };
int main() { A a{}; A b = a; std::println("{}", b.z); return 0; }

//--- copyctor14-members-of-const.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { const int32_t c = 2; std::string s = "k"; };
int main() { A a{}; A b = a; A d = std::move(a); std::println("{} {} {}", b.c, d.s, a.s.size()); return 0; }

//--- copyctor14-reference-member.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t& r; };
int main() { int32_t v = 1; A a{v}; A b = a; b.r = 5; std::println("{} {}", v, a.r); return 0; }

//--- copyctor15-union.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
union U { int32_t a; double b; };
int main() { U u{.b = 2.5}; U w = u; std::println("{}", w.b); return 0; }

//--- copyctor-of-a-class-in-itself-by-pointer.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { A* self = nullptr; A() { self = this; } };
int main() { A a{}; A b = a; std::println("{} {}", b.self == &a, a.self == &a); return 0; }

//--- assign1-forms.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v = 0; A& operator=(const A& o) { v = o.v + 1; return *this; } };
struct B { int32_t v = 0; B() = default; B(const B&) = default; B& operator=(B o) { v = o.v + 2; return *this; } };
int main() { A a{}; A a2{5}; a = a2; B b{}; B b2{}; b2.v = 5; b = b2; b = B{}; std::println("{} {}", a.v, b.v); return 0; }

//--- assign1-template-is-not-one.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v = 1; template <typename T> A& operator=(const T& o) { v = 9; return *this; } };
int main() { A a{}; A b{4}; a = b; std::println("{}", a.v); a = 3; std::println("{}", a.v); return 0; }

//--- assign1-non-const-parameter.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v = 1; A& operator=(A& o) { o.v = 0; return *this; } };
int main() { A a{}; A b{}; a = b; std::println("{}", b.v); return 0; }

//--- assign1-other-return-type.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v = 1; void operator=(const A& o) { v = o.v; } };
int main() { A a{}; A b{3}; a = b; std::println("{}", a.v); return 0; }

//--- assign1-other-types.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v = 1; A& operator=(int32_t x) { v = x; return *this; } A& operator=(std::string_view s) { v = int32_t(s.size()); return *this; } };
int main() { A a{}; a = 5; std::println("{}", a.v); a = "abc"; std::println("{}", a.v); A b{}; b = a; std::println("{}", b.v); return 0; }

//--- assign1-static-or-not-a-member.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v = 1; static A& operator=(const A& o); };
struct B { int32_t v = 1; };
B& operator=(B& a, const B& b) { return a; }
int main() { return 0; }

//--- assign2-chain.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v = 1; };
int main() { A a{}; A b{}; A c{7}; a = b = c; (a = b).v = 9; std::println("{} {}", a.v, b.v); return 0; }

//--- assign2-const-object.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v = 1; };
int main() { const A a{}; A b{}; a = b; return 0; }

//--- assign2-to-a-temporary.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v = 1; };
int main() { A b{}; A{} = b; return 0; }

//--- assign2-not-beside-a-move.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v = 1; A() {} A(A&&) {} };
int main() { A a{}; A b{}; a = b; return 0; }

//--- assign4-not-beside-a-copy.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t n = 0; A() {} A(const A& o) {} };
int main() { A a{}; A b{}; b.n = 4; a = b; std::println("{}", a.n); return 0; }

//--- assign7-deleted-by-members.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { const int32_t c = 1; };
struct B { int32_t& r; };
struct M { M() {} M& operator=(const M&) = delete; };
struct C { M m{}; };
struct D : M {};
int main() {
    A a{}; A a2{}; a = a2;
    int32_t v = 0; B b{v}; B b2{v}; b = b2;
    C c{}; C c2{}; c = c2;
    D d{}; D d2{}; d = d2;
    return 0;
}

//--- assign8-hides-the-one-of-the-base.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct B { int32_t v = 1; B& operator=(int32_t x) { v = x; return *this; } };
struct D : B { };
int main() { D d{}; d = 5; return 0; }

//--- assign8-brought-in-by-using.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct B { int32_t v = 1; B& operator=(int32_t x) { v = x; return *this; } };
struct D : B { using B::operator=; };
int main() { D d{}; d = 5; std::println("{}", d.v); return 0; }

//--- assign12-memberwise.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct N { std::string_view s; N(std::string_view s) : s{s} {} N(const N&) = default; N& operator=(const N& o) { std::println("{} = {}", s, o.s); s = o.s; return *this; } };
struct B1 { N n{"b1"}; };
struct A : B1 { N x{"x"}; std::array<N, 2> y{N{"y0"}, N{"y1"}}; };
int main() { A a{}; A b{}; b.x.s = "X"; a = b; return 0; }

//--- assign12-to-itself.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { std::string s = "long enough not to fit inside the object"; std::vector<int32_t> v = {1, 2}; };
int main() { A a{}; A& r = a; a = r; std::println("{} {}", a.s, a.v.size()); return 0; }

//--- assign12-move-members.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { std::string s = "text"; std::vector<int32_t> v = {1, 2}; };
int main() { A a{}; A b{}; b = std::move(a); std::println("{} {} {}", b.s, a.v.size(), b.v.size()); return 0; }

//--- assign13-union.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
union U { int32_t a; double b; };
int main() { U u{.b = 2.5}; U w{.a = 1}; w = u; std::println("{}", w.b); return 0; }

//--- assign-virtual-base.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct V { int32_t v = 0; };
struct L : virtual V {};
struct R : virtual V {};
struct D : L, R {};
int main() { D a{}; D b{}; a.v = 4; b = a; std::println("{}", b.v); return 0; }

//--- assign-through-a-base-reference.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct B { int32_t v = 1; };
struct D : B { int32_t w = 2; };
int main() { D a{}; D b{}; b.v = 5; b.w = 6; B& r = a; r = b; std::println("{} {}", a.v, a.w); return 0; }

//--- assign-ref-qualified.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v = 1; A() = default; A(const A&) = default; A& operator=(const A&) & = default; };
int main() { A a{}; A b{}; a = b; A{} = b; return 0; }

//--- dtor1-forms.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { ~A(int32_t x) {} };
struct B { ~B() const {} };
struct C { static ~C() {} };
struct D { int32_t ~D() {} };
struct E { ~F() {} };
int main() { return 0; }

//--- dtor1-two.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { ~A() {} ~A() {} };
int main() { return 0; }

//--- dtor1-template.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { template <typename T> ~A() {} };
int main() { return 0; }

//--- dtor1-outside.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v = 2; ~A(); };
A::~A() { std::println("gone {}", v); }
int main() { A a{}; return 0; }

//--- dtor2-of-a-const-object.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { ~A() { std::println("gone"); } };
int main() { const A a{}; return 0; }

//--- dtor-return.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct M { ~M() { std::println("m"); } };
struct A { bool b; M m{}; ~A() { if (b) { std::println("early"); return; } std::println("late"); } };
int main() { A a{true}; A b{false}; return 0; }

//--- dtor-return-a-value.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { ~A() { return 1; } };
int main() { return 0; }

//--- dtor-order.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct N { std::string_view s; ~N() { std::println("{}", s); } };
struct B1 { N n{"b1"}; };
struct B2 { N n{"b2"}; };
struct A : B1, B2 { N x{"x"}; N y{"y"}; ~A() { std::println("body"); } };
int main() { A a{}; return 0; }

//--- dtor-order-virtual-bases.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct N { std::string_view s; ~N() { std::println("{}", s); } };
struct V { N n{"v"}; };
struct L : virtual V { N n{"l"}; };
struct R : virtual V { N n{"r"}; };
struct D : L, R { N n{"d"}; ~D() { std::println("body"); } };
int main() { D d{}; return 0; }

//--- dtor7-deleted-by-a-member.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
class M { ~M() {} };
struct A { M m; A(); };
int main() { return 0; }

//--- dtor-delete.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { ~A() = delete; };
int main() { return 0; }

//--- dtor-virtual.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct B { virtual ~B() { std::println("b"); } };
struct D : B { ~D() { std::println("d"); } };
int main() { std::unique_ptr<B> p = std::make_unique<D>(); return 0; }

//--- dtor-override.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct B { virtual ~B() {} };
struct D : B { ~D() override { std::println("d"); } };
struct E : B { ~E() final {} };
int main() { D d{}; return 0; }

//--- dtor-override-nothing.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct D { ~D() override {} };
int main() { return 0; }

//--- dtor-pure.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct B { virtual ~B() = 0; };
B::~B() { std::println("b"); }
struct D : B { ~D() { std::println("d"); } };
int main() { D d{}; return 0; }

//--- dtor-explicit-call.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { ~A() { std::println("gone"); } };
int main() { A a{}; a.~A(); return 0; }

//--- dtor-constexpr.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t* p; constexpr A(int32_t* p) : p{p} {} constexpr ~A() { *p += 1; } };
constexpr int32_t f() { int32_t n = 0; { A a{&n}; A b{&n}; } return n; }
static_assert(f() == 2, "both destroyed");
int main() { return 0; }

//--- dtor-calls-virtual-through-base.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { virtual int32_t k() const { return 1; } virtual ~A() { std::println("{}", k()); } };
struct B : A { int32_t k() const override { return 2; } ~B() { std::println("{}", k()); } };
struct C final : B { int32_t k() const override { return 3; } ~C() { std::println("{}", k()); } };
int main() { C c{}; return 0; }

//--- dtor-array-and-vector.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct N { int32_t v; ~N() { std::println("{}", v); } };
int main() { std::array<N, 3> a{N{1}, N{2}, N{3}}; return 0; }

//--- conv2-where.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct M { int32_t v; M(int32_t v) : v{v} {} operator bool() const { return v != 0; } };
int32_t take(M m) { return m.v; }
M give() { return 4; }
int main() { M a = 1; a = 2; bool b = a; std::println("{} {} {} {} {}", a.v, b, take(3), give().v, a ? 1 : 0); return 0; }

//--- conv4-one-user-conversion.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct X { operator int32_t() const { return 1; } };
struct Y { operator X() const { return X{}; } };
int main() { Y a{}; int32_t b = a; return 0; }

//--- conv4-one-user-conversion-by-hand.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct X { operator int32_t() const { return 6; } };
struct Y { operator X() const { return X{}; } };
int main() { Y a{}; int32_t c = X(a); std::println("{}", c); return 0; }

//--- conv4-one-constructor.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { A(int32_t) {} };
struct B { B(A) {} };
void f(B) {}
int main() { f(1); B b = 2; return 0; }

//--- conv5-two-operators.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { operator int32_t() const { return 1; } operator int64_t() const { return 2; } };
int main() { A a{}; int32_t i = a; int64_t l = a; std::println("{} {}", i, l); double d = a; return 0; }

//--- convctor1-explicit.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v; explicit A(int32_t v) : v{v} {} };
void f(A a) {}
A g() { return 1; }
int main() { A a = 1; f(2); a = 3; A b(4); A c{5}; A d = A(6); return b.v + c.v - 9 + d.v - 6; }

//--- convctor1-explicit-right.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v; explicit A(int32_t v) : v{v} {} };
int main() { A b(4); A c{5}; A d = A(6); A e = static_cast<A>(7); std::println("{} {} {} {}", b.v, c.v, d.v, e.v); return 0; }

//--- convctor1-explicit-default.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { explicit A() {} };
int main() { A a = {}; return 0; }

//--- convctor1-explicit-several.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { explicit A(int32_t, int32_t) {} };
int main() { A a = {1, 2}; return 0; }

//--- convctor1-explicit-copy.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { A() {} explicit A(const A&) {} };
void f(A a) {}
int main() { A a{}; A b{a}; f(a); return 0; }

//--- convctor3-standard-conversions-first.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int64_t v; A(int64_t v) : v{v} {} };
int main() { int32_t i = 4; A a = i; std::println("{}", a.v); return 0; }

//--- convfct1-forms.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t operator int32_t() { return 1; } };
struct B { operator int32_t(int32_t x) { return x; } };
struct C { static operator int32_t() { return 1; } };
struct D { operator void() {} };
struct E { operator auto() const { return 5; } };
operator int32_t() { return 1; }
int main() { return 0; }

//--- convfct1-to-array-or-function.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { using F = int32_t(); operator F() { } };
int main() { return 0; }

//--- convfct1-to-function-pointer.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
int32_t twice(int32_t x) { return x * 2; }
struct A { using F = int32_t (*)(int32_t); operator F() const { return twice; } };
int main() { A a{}; A::F f = a; std::println("{}", f(4)); return 0; }

//--- convfct2-explicit.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { explicit operator int32_t() const { return 3; } explicit operator bool() const { return true; } };
int main() { A a{}; std::println("{} {} {}", int32_t(a), static_cast<int32_t>(a), a ? 1 : 2); if (a && !false) { std::println("yes"); } return 0; }

//--- convfct2-explicit-wrong.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { explicit operator int32_t() const { return 3; } explicit operator bool() const { return true; } };
void f(int32_t x) {}
int main() { A a{}; int32_t i = a; bool b = a; f(a); return 0; }

//--- convfct4-to-its-own-class.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct B {};
struct A : B { operator A() const { return A{}; } operator const A&() const { return *this; } operator B() const { return B{}; } };
int main() { return 0; }

//--- convfct-name-is-the-type.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v = 1; operator int32_t*() { return &v; } operator const char*() const { return nullptr; } };
int main() { A a{}; int32_t* p = a; *p = 7; std::println("{}", a.v); return 0; }

//--- convfct-called-by-name.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { operator int32_t() const { return 8; } };
int main() { A a{}; std::println("{}", a.operator int32_t()); return 0; }

//--- convfct-inherited.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct B { operator int32_t() const { return 5; } };
struct D : B {};
struct E : B { operator int32_t() const { return 6; } };
struct F : B { operator bool() const { return true; } };
int main() { D d{}; E e{}; F f{}; int32_t a = d; int32_t b = e; int32_t c = f; std::println("{} {} {}", a, b, c); return 0; }

//--- convfct-virtual.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct B { virtual operator int32_t() const { return 5; } virtual ~B() = default; };
struct D : B { operator int32_t() const override { return 6; } };
int main() { D d{}; const B& b = d; int32_t n = b; std::println("{}", n); return 0; }

//--- convfct-virtual-other-order.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct B { virtual operator int32_t() const { return 5; } virtual ~B() = default; };
int main() { B b{}; int32_t n = b; std::println("{}", n); return 0; }

//--- convfct-outside.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v = 4; operator int32_t() const; operator std::string() const; operator int32_t*(); };
A::operator int32_t() const { return v; }
A::operator std::string() const { return std::string("four"); }
A::operator int32_t*() { return &v; }
int main() { A a{}; int32_t n = a; int32_t* p = a; std::println("{} {} {}", n, std::string(a), *p); return 0; }

//--- convfct-outside-not-declared.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v = 4; operator int32_t() const; };
A::operator int64_t() const { return v; }
A::operator int32_t() { return v; }
int main() { return 0; }

//--- convfct-outside-twice.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { operator int32_t() const; };
A::operator int32_t() const { return 1; }
A::operator int32_t() const { return 2; }
int main() { return 0; }

//--- convfct-outside-type-in-the-class.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { using N = int32_t; struct In { int32_t w = 5; }; operator N() const; operator In() const; };
A::operator N() const { return 1; }
A::operator In() const { return In{}; }
struct O { struct I { operator int32_t() const; }; };
O::I::operator int32_t() const { return 3; }
int main() { A a{}; A::In i = a; O::I o{}; int32_t n = o; std::println("{} {} {}", int32_t(a), i.w, n); return 0; }

//--- convfct-outside-never-defined.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { operator int32_t() const; };
int main() { A a{}; int32_t n = a; return n; }

//--- convfct-outside-implicit-again.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { operator int32_t() const; };
A::operator int32_t() const { return 1; }
int main() { return 0; }

//--- convfct-overloaded-operators.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v; operator int32_t() const { return v; } };
int main() { A a{3}; A b{4}; std::println("{} {} {}", a + b, a < b, -a); return 0; }

//--- convfct-switch-and-index.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v; operator int32_t() const { return v; } };
int main() { A a{1}; switch (a) { case 1: std::println("one"); break; default: break; } return 0; }

//--- convfct-const.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { operator int32_t() { return 1; } operator int32_t() const { return 2; } };
int main() { A a{}; const A c{}; int32_t x = a; int32_t y = c; std::println("{} {}", x, y); return 0; }

//--- convfct-ref-qualified.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { std::string s = "abc"; operator std::string() const& { return s; } operator std::string() && { return std::string("moved"); } };
int main() { A a{}; std::string x = a; std::string y = std::move(a); std::println("{} {}", x, y); return 0; }

//--- convfct-template.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { template <typename T> operator T() const { return T(7); } };
int main() { A a{}; int32_t i = a; double d = a; std::println("{} {}", i, d); return 0; }

//--- elide-constructed-from-a-call.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { A() {} A(const A&) { std::println("copy"); } A(A&&) { std::println("move"); } };
A make() { return A{}; }
struct H { A a; };
int main() { A a = make(); A c = A(make()); H h{make()}; return 0; }

//--- elide-braces.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { A() {} A(const A&) { std::println("copy"); } A(A&&) { std::println("move"); } };
A make() { return A{}; }
int main() { A a{make()}; A b = A{make()}; A c = A{A{}}; return 0; }

//--- elide-braces-move-only.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { A() {} A(A&&) { std::println("move"); } };
A make() { return A{}; }
int main() { A b = A{make()}; return 0; }

//--- ctor-from-braces-same-class.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v = 1; A() {} A(const A& o) : v{o.v + 1} {} };
int main() { A a{}; A b{a}; A c = A{a}; A d = A(a); std::println("{} {} {}", b.v, c.v, d.v); return 0; }

//--- assign1-template-and-copy.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A {
    std::string s = "a";
    template <typename T> A& operator=(T&& t) { s = "template"; return *this; }
};
int main() { A a{}; A b{}; b.s = "b"; const A c{}; a = b; std::println("{}", a.s); a = c; std::println("{}", a.s); a = 1; std::println("{}", a.s); a = std::move(b); std::println("{}", a.s); return 0; }

//--- assign1-template-only.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v = 1; template <typename T> requires std::same_as<T, bool> A& operator=(T t) { v = 2; return *this; } };
int main() { A a{}; a = true; std::println("{}", a.v); a = 3; return 0; }

//--- assign1-template-does-not-copy.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { A() {} ~A() {} template <typename T> A& operator=(const T& t) { return *this; } };
int main() { A a{}; A b{}; a = 1; a = b; return 0; }

//--- assign8-using-does-not-bring-the-copy.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct B { int32_t v = 1; B& operator=(int32_t x) { v = x; return *this; } };
struct D : B { using B::operator=; int32_t w = 1; };
int main() { D d{}; D e{}; e.v = 4; e.w = 5; d = e; std::println("{} {}", d.v, d.w); B b{}; d = b; return 0; }

//--- assign8-using-of-a-template.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct B { int32_t v = 1; template <typename T> B& operator=(const T& x) { v = 9; return *this; } };
struct D : B { using B::operator=; int32_t w = 1; };
struct E : B { int32_t w = 1; };
int main() { D d{}; D e{}; e.w = 5; d = e; std::println("{} {}", d.v, d.w); d = 2.5; std::println("{}", d.v); E x{}; x = 2.5; return 0; }

//--- assign8-called-by-name.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct B { int32_t v = 1; };
struct D : B { int32_t w = 2; D& operator=(const D& o) { B::operator=(o); w = o.w; return *this; } };
int main() { D a{}; D b{}; b.v = 5; b.w = 6; a.operator=(b); std::println("{} {}", a.v, a.w); return 0; }

//--- convfct-hidden.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct X { operator int32_t() const { return 1; } };
struct Y : X { operator char() const { return 'y'; } };
struct Z : Y { using I = int32_t; operator I() const { return 3; } };
int main() { Z z{}; int32_t i = z; char c = z; std::println("{} {}", i, c); return 0; }

//--- convfct-inherited-ambiguous.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct X { operator int32_t() const { return 1; } };
struct Y : X { operator char() const { return 'y'; } };
int main() { Y y{}; double d = y; return 0; }

//--- convfct-inherited-twice.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct V { operator int32_t() const { return 1; } };
struct L : V {};
struct R : V {};
struct D : L, R {};
int main() { D d{}; int32_t i = d; return 0; }

//--- convfct-inherited-from-two.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct L { operator int32_t() const { return 1; } };
struct R { operator int32_t() const { return 2; } };
struct D : L, R {};
int main() { D d{}; int32_t i = d; return 0; }

//--- convfct-inherited-virtual-base.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct V { int32_t v = 4; operator int32_t() const { return v; } };
struct L : virtual V {};
struct R : virtual V {};
struct D : L, R {};
int main() { D d{}; d.v = 6; int32_t i = d; std::println("{}", i); return 0; }

//--- convfct-inherited-private.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
class B { operator int32_t() const { return 1; } };
struct D : B {};
int main() { D d{}; int32_t i = d; return 0; }

//--- convfct-virtual-all.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct B { virtual operator bool() const { return false; } virtual operator int32_t() const = 0; virtual ~B() = default; };
struct D : B { using N = int32_t; operator bool() const override { return true; } operator N() const override { return 7; } };
int main() { D d{}; const B& b = d; int32_t n = b; std::println("{} {} {}", n, b ? 1 : 0, int32_t(b)); return 0; }

//--- convfct-virtual-without-override.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct B { virtual operator int32_t() const { return 5; } virtual ~B() = default; };
struct D : B { operator int32_t() const { return 6; } };
int main() { D d{}; const B& b = d; int32_t n = b; std::println("{}", n); return 0; }

//--- arrow-virtual.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct P { int32_t v; };
struct B { P a{1}; virtual const P* operator->() const { return &a; } virtual ~B() = default; };
struct D : B { P b{2}; const P* operator->() const override { return &b; } };
int main() { D d{}; const B& b = d; std::println("{}", b->v); return 0; }

//--- convfct-twice.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { using N = int32_t; operator int32_t() const { return 1; } operator N() const { return 2; } };
int main() { return 0; }

//--- convfct-template-kinds.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct X { int32_t v = 3; };
struct Any {
    template <typename T> operator T() const { return T{}; }
};
struct Three { int32_t a; std::string b; X c; };
int32_t f(X x) { return x.v; }
int main() {
    Any a{};
    X x = a;
    Three t{a, a, a};
    std::println("{} {} [{}] {} {}", x.v, t.a, t.b, t.c.v, f(a));
    return 0;
}

//--- convfct-template-deduces-part.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct E {
    template <typename T> operator std::vector<T>() const { return std::vector<T>(); }
    template <typename T> operator T*() const { return nullptr; }
};
int main() { E e{}; std::vector<double> v = e; int32_t* p = e; std::println("{} {}", v.size(), p == nullptr); return 0; }

//--- convfct-template-deduces-part-wrong.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct E { template <typename T> operator std::vector<T>() const { return std::vector<T>(); } };
int main() { E e{}; int32_t p = e; return 0; }

//--- convfct-template-reference.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { mutable int32_t v = 1; template <typename T> requires std::same_as<T, int32_t> operator T&() const { return v; } };
int main() { A a{}; int32_t& r = a; r = 8; std::println("{}", a.v); bool& b = a; return 0; }

//--- convfct-template-explicit.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { template <typename T> explicit operator T() const { return T(3); } };
int main() { A a{}; std::println("{}", int64_t(a)); int32_t n = a; return 0; }

//--- convfct-template-and-plain.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { operator int32_t() const { return 1; } template <typename T> operator T() const { return T(2); } };
int main() { A a{}; int32_t i = a; int64_t l = a; std::println("{} {}", i, l); return 0; }

//--- convfct-template-inherited.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct B { template <typename T> operator T() const { return T(2); } };
struct D : B {};
int main() { D d{}; int64_t l = d; std::println("{}", l); return 0; }

//--- convfct-template-constrained.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template <typename T> concept Small = sizeof(T) <= 4;
struct A { template <Small T> operator T() const { return T(2); } };
int main() { A a{}; int32_t l = a; std::println("{}", l); int64_t m = a; return 0; }

//--- convfct-template-twice.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { template <typename T> operator T() const { return T(2); } template <typename U> operator U() const { return U(3); } };
int main() { return 0; }

//--- convfct-template-virtual.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { template <typename T> virtual operator T() const { return T(2); } };
int main() { return 0; }

//--- convfct-template-in-a-class-template.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template <typename U> struct Box { U u; template <typename T> operator Box<T>() const { return Box<T>{T(u)}; } };
int main() { Box<int32_t> b{4}; Box<double> d = b; std::println("{}", d.u); return 0; }

//--- convfct-constexpr-outside.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { constexpr operator int32_t() const; };
constexpr A::operator int32_t() const { return 4; }
int main() { constexpr A a{}; constexpr int32_t n = a; static_assert(n == 4, "four"); return 0; }

//--- convfct-outside-const-and-not.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { operator int32_t() const; operator int32_t(); };
A::operator int32_t() const { return 1; }
A::operator int32_t() { return 2; }
int main() { A a{}; const A c{}; int32_t x = a; int32_t y = c; std::println("{} {}", x, y); return 0; }

//--- ctor-list-of-the-same-class.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v = 1; A() {} A(const A&) : v{2} {} };
struct F { operator A() const { return A{}; } };
int main() { F f{}; A a = A(f); A b{f}; std::println("{} {}", a.v, b.v); return 0; }

//--- conv5-ambiguous.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template <typename T> struct To { To() {} To(const T&) {} };
struct B { operator To<B>() const { return To<B>{}; } };
int main() { B b{}; To<B> t = b; return 0; }

//--- assign8-called-by-name-more.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct M { M() = default; M(const M&) = default; M& operator=(const M&) { std::println("m"); return *this; } };
struct B { M m{}; int32_t v = 1; };
struct D : B {
    std::string s = "d";
    D() = default;
    D(const D&) = default;
    D(D&&) = default;
    D& operator=(const D& o) { this->B::operator=(o); s = o.s; return *this; }
    D& operator=(D&& o) { B::operator=(std::move(o)); s = std::move(o.s); return *this; }
};
int main() { D a{}; D b{}; b.v = 7; b.s = "b"; a = b; std::println("{} {}", a.v, a.s); a = D{}; std::println("{} {}", a.v, a.s); B x{}; B y{}; x.v = 3; (y.operator=(x)).v += 1; std::println("{}", y.v); return 0; }

//--- assign8-called-by-name-wrong.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct B { const int32_t v = 1; };
struct D : B { D& operator=(const D& o) { B::operator=(o); return *this; } };
int main() { const std::string s = "a"; s.operator=(s); D d{}; return 0; }

//--- assign8-called-by-name-defaulted.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct B { int32_t v = 1; B() = default; B(const B&) = default; B& operator=(const B&) = default; };
struct D : B { D() = default; D(const D&) = default; D& operator=(const D& o) { B::operator=(o); return *this; } };
int main() { D a{}; D b{}; b.v = 8; a = b; std::println("{}", a.v); return 0; }

//--- assign-of-a-base-of-a-virtual-base.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct V { int32_t v = 1; };
struct L : virtual V { int32_t l = 2; };
struct D : L { D() = default; D(const D&) = default; D& operator=(const D& o) { L::operator=(o); return *this; } };
int main() { D a{}; D b{}; b.v = 5; b.l = 6; a = b; std::println("{} {}", a.v, a.l); return 0; }

//--- convfct-inherited-uses.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct B { int32_t v = 2; explicit operator bool() const { return v == 2; } operator int32_t&() { return v; } };
struct D : B {};
void f(int32_t& r) { r = 5; }
int main() { D d{}; if (d) { std::println("true"); } f(d); std::println("{} {}", d.v, d ? 1 : 0); return 0; }

//--- convfct-inherited-switch.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct B { enum class K { a, b }; K k = K::b; operator K() const { return k; } };
struct D : B {};
int main() { D d{}; switch (d) { case B::K::a: std::println("a"); break; case B::K::b: std::println("b"); break; } return 0; }

//--- convfct-inherited-virtual.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct B { virtual operator int32_t() const { return 1; } virtual ~B() = default; };
struct D : B { operator int32_t() const override { return 2; } };
struct E : D {};
int main() { E e{}; int32_t a = e; const B& b = e; int32_t c = b; std::println("{} {}", a, c); return 0; }

//--- convfct-template-more-special.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { template <typename T> operator T() const { return T(); } template <typename T> operator T*() const { std::println("pointer"); return nullptr; } };
int main() { A a{}; int32_t* p = a; int32_t n = a; std::println("{} {}", n, p == nullptr); return 0; }

//--- convfct-template-pack.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { template <typename... Ts> operator std::tuple<Ts...>() const { std::println("{}", sizeof...(Ts)); return std::tuple<Ts...>(); } };
int main() { A a{}; std::tuple<int32_t, char, bool> t = a; return 0; }

//--- convfct-template-condition.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { template <typename T> requires std::same_as<T, bool> explicit operator T() const { return true; } };
int main() { A a{}; if (a) { std::println("yes"); } return 0; }

//--- convfct-template-to-its-own-base.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct B { int32_t v = 1; };
struct A : B { template <typename T> operator T() const { return T{5}; } };
int main() { A a{}; const B& b = a; std::println("{}", b.v); return 0; }

//--- convfct-template-other-errors.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { template <typename T> operator T() const { return T("x"); } };
int main() { A a{}; int32_t n = a; return 0; }

//--- convfct-template-into-a-class.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct X { int32_t v = 1; X() {} X(const X& o) : v{o.v + 10} {} X(int32_t n) : v{n} {} };
struct A { template <typename T> operator T() const { return T(); } };
int main() { A a{}; X x = a; std::println("{}", x.v); return 0; }

//--- conv5-better-argument.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template <typename T> struct To { int32_t v = 0; To() {} To(const T&) : v{1} {} };
struct B { operator To<B>() { return To<B>{}; } };
int main() { B b{}; To<B> t = b; const B c{}; To<B> u = c; std::println("{} {}", t.v, u.v); return 0; }
