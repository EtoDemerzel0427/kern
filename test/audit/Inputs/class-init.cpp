// The C++ twins of test/audit/class-init.kn, for utils/audit.py --cxx.

//--- init1-default-ctor.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t n = 3; A() { n += 1; } };
int main() { A a; A b{}; std::unique_ptr<A> p = std::make_unique<A>(); std::println("{} {} {}", a.n, b.n, p->n); }

//--- init1-array-elements-in-order.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t n; A(int32_t x) : n{x} { std::println("A {}", x); } ~A() { std::println("~A {}", n); } };
int main() { std::array<A, 3> a = {1, 2, 3}; std::println("-"); }

//--- init1-array-default.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { A() { std::println("A"); } };
int main() { std::array<A, 2> a; }

//--- init1-array-no-default.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { A(int32_t x) {} };
int main() { std::array<A, 2> a = {1}; }

//--- expl1-parentheses.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct C { double re; double im; C(double r) : re{r}, im{0.0} {} C(double r, double i) : re{r}, im{i} {} };
int main() { C a = C(1.0); C b = C(1.0, 2.0); C c{3.0}; C d = b; std::println("{} {} {} {}", a.re, b.im, c.re, d.im); }

//--- expl1-equals-needs-implicit.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct C { double re; explicit C(double r) : re{r} {} };
int main() { C a = 1.0; }

//--- expl1-equals-implicit.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct C { double re; C(double r) : re{r} {} };
double f(C c) { return c.re; }
int main() { C a = 1.0; std::println("{} {}", a.re, f(2.5)); }

//--- expl1-operator-no-default.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct C { C(int32_t n) {} };
int main() { C c; }

//--- expl2-aggregate-of-classes.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct C { double re; C(double r) : re{r} {} C() : re{-1.0} {} };
struct X { int32_t i; C c; float f = 0.0f; };
int main() { X x = {99, 77.7}; X y{1, C{}}; std::println("{} {} {}", x.i, x.c.re, y.c.re); }

//--- expl2-aggregate-explicit-element.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct C { double re; explicit C(double r) : re{r} {} };
struct X { int32_t i; C c; };
int main() { X x = {99, 77.7}; }

//--- mem1-forms.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v; A(int32_t x) : v(x) {} };
struct D : A { int32_t a; int32_t b; D(int32_t x) : A(x), a{x + 1}, b(x + 2) {} };
int main() { D d{1}; std::println("{} {} {}", d.v, d.a, d.b); }

//--- mem2-unknown-name.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v; A() : v{1}, w{2} {} };
int main() {}

//--- mem2-name-of-class-elsewhere.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct B { int32_t v = 1; };
struct A { A() : B{} {} };
int main() {}

//--- mem2-indirect-base.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v = 1; };
struct B : A {};
struct C : B { C() : A{} {} };
int main() {}

//--- mem2-alias-of-base.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v; A(int32_t x) : v{x} {} };
using global_A = A;
struct B : A { B() : global_A{3} {} };
int main() { B b; std::println("{}", b.v); }

//--- mem2-member-hides-base.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v = 1; };
struct B : A { int32_t A2 = 0; B() : A{5}, A2{3} {} };
int main() { B b; std::println("{} {}", b.v, b.A2); }

//--- mem2-scope-of-class.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { struct K { int32_t k; }; K m; A() : m{K{4}} {} };
int main() { A a; std::println("{}", a.m.k); }

//--- mem2-static-member.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { static inline constinit int32_t s = 0; A() : s{1} {} };
int main() {}

//--- mem3-virtual-and-direct.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { A() {} };
struct B : virtual A {};
struct C : A, B { C() : A{} {} };
int main() { C c; }

//--- mem5-twice.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v; A() : v{1}, v{2} {} };
int main() {}

//--- mem5-base-twice.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct B { int32_t v; B(int32_t x) : v{x} {} };
struct A : B { A() : B{1}, B{2} {} };
int main() {}

//--- mem6-delegate-alone.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v; A(int32_t x) : v{x} {} A() : A{1}, v{2} {} };
int main() {}

//--- mem6-delegate-chain.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v; A() : A{1} { std::println("()"); } A(int32_t x) : A{x, 2} { std::println("(int)"); } A(int32_t x, int32_t y) : v{x + y} { std::println("(int, int)"); } };
int main() { A a; std::println("{}", a.v); }

//--- mem6-delegate-circle.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { A(int32_t x) : A{true} {} A(bool b) : A{1} {} };
int main() {}

//--- mem6-delegate-to-itself.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { A(int32_t x) : A{x} {} };
int main() {}

//--- mem7-narrowing.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int8_t v; A(int32_t x) : v{x} {} };
int main() {}

//--- mem7-empty-parentheses.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v; double d; std::string s; A() : v(), d{}, s() {} };
int main() { A a; std::println("{} {} '{}'", a.v, a.d, a.s); }

//--- mem7-explicit-allowed.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct E { int32_t n; explicit E(int32_t x) : n{x} {} };
struct A { E e; A() : e{4} {} };
int main() { A a; std::println("{}", a.e.n); }

//--- mem8-const-member.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { const int32_t c; A(int32_t x) : c{x} {} };
int main() { A a{3}; std::println("{}", a.c); }

//--- mem8-const-member-missing.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { const int32_t c; A() {} };
int main() {}

//--- mem8-reference-member-missing.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t& c; A() {} };
int main() {}

//--- mem8-reference-to-temporary.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { const int32_t& c; A() : c{42} {} };
int main() {}

//--- mem9-default-member-init.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t i = 5; int32_t j = i + 1; A() {} A(int32_t x) : i{x} {} };
int main() { A a; A b{9}; std::println("{} {} {} {}", a.i, a.j, b.i, b.j); }

//--- mem9-reference-default-temporary.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { const int32_t& v = 42; A() {} };
int main() {}

//--- mem9-class-default-ctor.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct M { M() { std::println("M"); } };
struct A { M m; A() { std::println("A"); } };
int main() { A a; }

//--- mem9-member-no-default.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct M { M(int32_t x) {} };
struct A { M m; A() {} };
int main() {}

//--- mem9-scalar-left-out.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v; A() {} };
int main() { A a; }

//--- mem9-anonymous-union.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { union { int32_t a; float b; }; int32_t c = 1; A() {} A(int32_t x) : a{x} {} };
int main() { A a; A b{4}; std::println("{} {}", a.c, b.a); }

//--- mem9-union-default.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
union U { int32_t a = 7; float b; U() {} U(float f) : b{f} {} };
int main() { U u; U v{2.5f}; std::println("{} {}", u.a, v.b); }

//--- mem10-init-overrides-default.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
int32_t f() { std::println("f"); return 1; }
struct A { int32_t i = f(); A(int32_t x) : i{x} {} A() {} };
int main() { A a{3}; std::println("{}", a.i); A b; }

//--- mem11-virtual-base-destroyed.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct N { std::string_view s; N(std::string_view x) : s{x} { std::println("{}", s); } ~N() { std::println("~{}", s); } };
struct V : N { V() : N{"V"} {} };
struct A : virtual V { N n{"A"}; };
struct B : virtual V { N n{"B"}; };
struct C : A, B { N m{"C"}; C() { std::println("body"); } };
int main() { C c; }

//--- mem13-order.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct N { N(std::string_view s) { std::println("{}", s); } };
struct B1 : N { B1() : N{"B1"} {} };
struct B2 : N { B2() : N{"B2"} {} };
struct D : B1, B2 { N x; N y{"y"}; N z; D() : B1{}, B2{}, x{"x"}, z{"z"} { std::println("body"); } };
int main() { D d; }

//--- mem13-order-written-otherwise.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t a; int32_t b; A() : b{1}, a{2} {} };
int main() { A a; std::println("{} {}", a.a, a.b); }

//--- mem15-names-parameter-and-member.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v; int32_t w; A(int32_t v) : v{v}, w{this->v + v} {} };
int main() { A a{2}; std::println("{} {}", a.v, a.w); }

//--- mem16-member-function-called.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v; int32_t w; int32_t twice() const { return v * 2; } A(int32_t x) : v{x}, w{twice()} {} };
int main() { A a{2}; std::println("{}", a.w); }

//--- mem18-pack.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct X { int32_t x; X(int32_t n) : x{n} {} };
struct Y { int32_t y; Y(int32_t n) : y{n} {} };
template <typename... Ts> struct D : Ts... { D(int32_t n) : Ts{n}... {} };
int main() { D<X, Y> d{3}; std::println("{} {}", d.x, d.y); }

//--- mem18-pack-values.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct X { int32_t x; X(int32_t n) : x{n} {} };
struct Y { int32_t y; Y(int32_t n) : y{n} {} };
template <typename... Ts> struct D : Ts... { D(const Ts&... ts) : Ts{ts}... {} };
int main() { D<X, Y> d{X{1}, Y{2}}; std::println("{} {}", d.x, d.y); }

//--- mem-temporaries-end-each.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct T { int32_t n; T(int32_t x) : n{x} { std::println("T {}", n); } ~T() { std::println("~T {}", n); } };
struct A { int32_t a; int32_t b; A() : a{T{1}.n}, b{T{2}.n} { std::println("body"); } };
int main() { A a; }

//--- mem-return-in-constructor.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t n; A(bool b) : n{1} { if (b) { return; } n = 2; } };
int main() { A a{true}; A b{false}; std::println("{} {}", a.n, b.n); }

//--- cd1-base-pointer-before.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct X { int32_t i = 0; };
struct Y : X { Y() {} };
struct A { int32_t a = 0; };
struct B : A { int32_t j = 1; Y y; int32_t* p = &y.i; A* pa = this; };
int main() { B b; std::println("{} {}", b.p == &b.y.i, b.pa == &b); }

//--- cd2-value-not-from-this.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct C { int32_t c; C() : c{0} { no_opt(this); } static void no_opt(C* p) { p->c = 100; } };
int main() { C c; std::println("{}", c.c); }

//--- cd4-virtual-in-constructor.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct V { virtual void f() { std::println("V::f"); } virtual void g() { std::println("V::g"); } };
struct A : virtual V { void f() override { std::println("A::f"); } };
struct B : virtual V { void g() override { std::println("B::g"); } B(V* v, A* a) { f(); g(); v->g(); a->f(); } };
struct D : A, B { void f() override { std::println("D::f"); } void g() override { std::println("D::g"); } D() : B{this, this} {} };
int main() { D d; }

//--- cd4-virtual-in-destructor.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { virtual void f() { std::println("A::f"); } virtual ~A() { f(); } };
struct B : A { void f() override { std::println("B::f"); } ~B() { f(); } };
struct C : B { void f() override { std::println("C::f"); } };
int main() { C c; }

//--- cd4-virtual-in-member-init.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { virtual int32_t f() { return 1; } };
struct B : A { int32_t f() override { return 2; } int32_t n; int32_t m = f(); B() : n{f()} {} };
struct C : B { int32_t f() override { return 3; } };
int main() { C c; std::println("{} {}", c.n, c.m); }

//--- cd4-pure-called.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { virtual void f() = 0; A() { g(); } void g() { std::println("g"); } };
struct B : A { void f() override {} };
int main() { B b; }

//--- cd6-dynamic-cast-void.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct V { virtual void f() {} };
struct A : V { A() { std::println("{}", dynamic_cast<void*>(this) == this); } };
struct P { virtual void g() {} int32_t n = 0; };
struct B : P, A { };
int main() { B b; }

//--- ce1-return-value.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct T { T() { std::println("T"); } T(const T&) { std::println("copy"); } T(T&&) { std::println("move"); } ~T() { std::println("~T"); } };
T f() { return T{}; }
int main() { T t = f(); T u = T{T{}}; }

//--- ce1-immovable.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct T { int32_t n; T(int32_t x) : n{x} {} T(const T&) = delete; };
T f(int32_t x) { return T{x}; }
T g() { return f(4); }
int main() { T t = g(); std::println("{}", t.n); }

//--- ce1-nrvo.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct T { int32_t n = 1; T() { std::println("T"); } T(const T& o) : n{o.n} { std::println("copy"); } T(T&& o) : n{o.n} { std::println("move"); } };
T f() { T t; t.n = 5; return t; }
int main() { T t = f(); std::println("{}", t.n); }

//--- ce1-nrvo-paths.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct T { int32_t n; T(int32_t n) : n{n} { std::println("make {}", n); } T(const T& o) : n{o.n} { std::println("copy {}", n); } T(T&& o) : n{o.n} { std::println("move {}", n); } ~T() { std::println("end {}", n); } };
T one() { T t{1}; t.n = 5; return t; }
T same(bool b) { T t{2}; if (b) { t.n = 7; return t; } t.n = 8; return (t); }
T two(bool b) { T a{3}; T b2{4}; if (b) { return a; } return b2; }
T early(bool b) { if (b) { return T{5}; } T t{6}; return t; }
T late(bool b) { T t{7}; if (b) { return T{8}; } return t; }
T param(T p) { return p; }
T constant() { const T t{9}; return t; }
T scopes(bool b) { if (b) { T x{10}; return x; } else { T y{11}; return y; } }
T loop(int32_t k) { for (int32_t i = 0; i < 3; i += 1) { T t{i}; if (i == k) { return t; } } return T{99}; }
T other() { T a{20}; T t{21}; T c{22}; return t; }
T nested() { T t = other(); t.n += 1; return t; }
int main() {
    one(); same(true); same(false); std::println("--");
    two(true); std::println("-- early"); early(true); early(false); std::println("-- late"); late(true); late(false);
    std::println("-- param"); param(T{12}); std::println("-- const"); constant(); scopes(true); scopes(false);
    std::println("-- loop"); loop(1); loop(7); std::println("-- other"); T n = nested(); std::println("{}", n.n);
    return 0;
}

//--- ce1-nrvo-immovable.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct Lock { int32_t id = 0; Lock() = default; Lock(const Lock&) = delete; Lock& operator=(const Lock&) = delete; ~Lock() { std::println("unlock {}", id); } };
Lock make() { Lock l; l.id = 3; return l; }
int main() { Lock l = make(); std::println("{}", l.id); return 0; }

//--- ce1-nrvo-immovable-moved.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct Lock { int32_t id = 0; Lock() = default; Lock(const Lock&) = delete; };
Lock make(bool b) { Lock l; if (b) { return Lock{}; } return l; }
int main() { return make(true).id; }

//--- ce1-nrvo-address.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct S { S* self = nullptr; std::string text; ~S() {} S() = default; S(const S&) = default; };
S make() { S s; s.self = &s; s.text = "a text that is long enough"; return s; }
int main() { S s = make(); std::println("{} {}", s.self == &s, s.text); return 0; }

//--- ce1-nrvo-destructor-changes-it.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct T { int32_t n; T(int32_t n) : n{n} {} T(T&& o) : n{o.n} { std::println("move"); } };
struct Set { T& t; ~Set() { t.n = 50; } };
T make() { T t{1}; Set s{t}; return t; }
int main() { std::println("{}", make().n); return 0; }

//--- ce1-nrvo-constant.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct T { int32_t n; int32_t moved = 0; constexpr T(int32_t n) : n{n} {} constexpr T(T&& o) : n{o.n}, moved{o.moved + 1} {} constexpr ~T() {} };
constexpr T one() { T t{1}; t.n = 5; return t; }
constexpr T loop(int32_t k) { for (int32_t i = 0; i < 3; i += 1) { T t{i}; if (i == k) { return t; } } return T{99}; }
constexpr std::string text() { std::string s; for (int32_t i = 0; i < 40; i += 1) { s.push_back('a'); } return s; }
static_assert(one().n == 5 && one().moved == 0);
static_assert(loop(1).n == 1 && loop(9).n == 99 && loop(1).moved == 0);
static_assert(text().size() == 40);
constexpr T kept = loop(2);
int main() { std::println("{} {} {}", kept.n, kept.moved, one().moved); return 0; }

//--- ce1-nrvo-constant-ended.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct T { int32_t n; constexpr T(int32_t n) : n{n} {} };
constexpr T make() { const T* p = nullptr; { T t{1}; p = &t; if (p == nullptr) { return t; } } int32_t k = p->n; return T{k}; }
constexpr T bad = make();
int main() { return 0; }

//--- ce1-nrvo-into-members.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct T { int32_t n; T(int32_t n) : n{n} {} T(T&& o) : n{o.n} { std::println("move"); } ~T() { std::println("end {}", n); } };
T make(int32_t n) { T t{n}; std::println("in"); return t; }
struct Base { T t; Base() : t{make(3)} {} };
struct Sub : T { int32_t k; Sub() : T{make(4)}, k{9} {} };
union U { T t; int32_t i; U() : t{make(5)} {} ~U() { std::destroy_at(&t); } };
int main() { Base b; Sub s; U u; std::vector<T> v; v.push_back(make(6)); auto f = [] { T t{7}; return t; }; T g = f(); std::println("{} {} {} {}", b.t.n, s.n, s.k, u.t.n); return 0; }

//--- ce1-nrvo-if-constexpr.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template <typename T> T made(T from, bool b) { T t{from}; if constexpr (sizeof(T) > 4) { if (b) { return T{}; } } return t; }
struct M { int64_t a = 0; M() = default; M(int64_t a) : a{a} {} M(const M& o) : a{o.a} { std::println("copy"); } };
struct N { int32_t a = 0; N() = default; N(int32_t a) : a{a} {} N(const N& o) : a{o.a} { std::println("copy n"); } };
int main() { std::println("{}", made(M{4}, false).a); std::println("{}", made(N{5}, false).a); return 0; }

//--- ce1-nrvo-empty-member.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct E { bool operator==(const E&) const = default; };
E make(bool b) { E e; E f; if (b) { e = f; } return e; }
struct S { int32_t n; [[no_unique_address]] E e; S() : n{0x01020304}, e{make(true)} {} };
int main() { S s; std::println("{} {}", s.n, sizeof(S)); return 0; }

//--- ce1-nrvo-tail-padding.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int64_t a = 0; int8_t b = 0; A() = default; A(int64_t a) : a{a} {} };
A make() { A t{5}; A u{6}; t = u; t.b = 3; return t; }
struct D : A { int8_t c; D() : A{make()}, c{9} {} };
struct F { [[no_unique_address]] A a; int8_t c; F() : a{make()}, c{8} {} };
int main() { D d; F f; std::println("{} {} {} {} {} {}", d.a, d.b, d.c, f.a.a, f.a.b, f.c); return 0; }

//--- ce1-nrvo-virtual-base.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct V { int32_t v = 1; };
struct B : virtual V { int32_t b = 2; B() = default; B(const B& o) : V{o}, b{o.b} { std::println("copy"); } virtual int32_t f() const { return b; } };
B make() { B t; t.v = 7; t.b = 8; return t; }
struct D : B { D() : B{make()} {} int32_t f() const override { return 100; } };
int main() { D d; std::println("{} {} {}", d.v, d.b, d.f()); B b = make(); std::println("{} {} {}", b.v, b.b, b.f()); return 0; }

//--- ce1-nrvo-switch.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct T { int32_t n; T(int32_t n) : n{n} { std::println("make {}", n); } T(T&& o) : n{o.n} { std::println("move"); } ~T() { std::println("end {}", n); } };
T pick(int32_t k) { switch (k) { case 0: { T a{1}; return a; } case 1: { T b{2}; if (b.n == 3) { return b; } break; } default: break; } T c{4}; while (true) { T d{5}; if (k == 9) { break; } T e{6}; return c; } return c; }
int main() { pick(0); std::println("-"); pick(1); std::println("-"); pick(2); std::println("-"); pick(9); return 0; }

//--- ce1-nrvo-recursive.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct T { int32_t n; T(int32_t n) : n{n} {} T(T&& o) : n{o.n} { std::println("move"); } };
T count(int32_t k) { if (k == 0) { return T{0}; } T t = count(k - 1); t.n += k; return t; }
int main() { std::println("{}", count(10).n); return 0; }

//--- ce1-nrvo-assigned-to-its-argument.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct P { int32_t x; int32_t y; };
P swapped(const P& p) { P r{0, 0}; r.x = p.y; r.y = p.x; return r; }
int main() { P p{1, 2}; p = swapped(p); std::println("{} {}", p.x, p.y); std::vector<P> v{{P{3, 4}}}; v[0] = swapped(v[0]); std::println("{} {}", v[0].x, v[0].y); return 0; }

//--- ce1-nrvo-lambdas.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct T { int32_t n; T(int32_t n) : n{n} {} T(const T& o) : n{o.n} { std::println("copy"); } T(T&& o) : n{o.n} { std::println("move"); } };
int main() { T out{3}; auto f = [out] { return out; }; auto g = [&out] { return out; }; auto h = [](int32_t n) { T t{n}; auto add = [&t] { t.n += 1; }; add(); return t; }; std::println("{} {} {}", f().n, g().n, h(4).n); return 0; }

//--- ce1-nrvo-not-a-variable.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct T { int32_t n; T(int32_t n) : n{n} {} T(const T& o) : n{o.n} { std::println("copy"); } T(T&& o) : n{o.n} { std::println("move"); } };
struct Two { T a; T b; };
T first() { Two w{T{1}, T{2}}; auto [a, b] = Two{T{3}, T{4}}; return a; }
T bound() { T&& r = T{5}; return r; }
T held() { static T s{6}; return s; }
int main() { std::println("{}", first().n); std::println("{}", bound().n); std::println("{}", held().n); return 0; }

//--- ce1-nrvo-another-type.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t a = 1; A() = default; A(const A& o) : a{o.a} { std::println("copy"); } A(A&& o) : a{o.a} { std::println("move"); } };
std::optional<A> wrap() { A a; a.a = 2; return a; }
int main() { std::println("{}", wrap()->a); return 0; }

//--- ce1-nrvo-deduced.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct T { int32_t n; T(int32_t n) : n{n} {} T(T&& o) : n{o.n} { std::println("move"); } };
auto f() { T t{1}; return t; }
decltype(auto) g() { T t{2}; return t; }
const T h() { T t{3}; return t; }
int main() { std::println("{} {} {}", f().n, g().n, h().n); return 0; }

//--- ce1-nrvo-operators.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct T { int32_t n; T(int32_t n) : n{n} {} T(T&& o) : n{o.n} { std::println("move"); } T plus(int32_t k) const { T t{n}; t.n += k; return t; } friend T operator+(const T& a, const T& b) { T t{a.n}; t.n += b.n; return t; } virtual ~T() { std::println("end {}", n); } };
int main() { T a{1}; std::println("{}", (a.plus(2) + a).n); T b = a.plus(5) + a.plus(6); std::println("{}", b.n); return 0; }

//--- ce1-nrvo-loop-again.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct T { std::string s; T(std::string_view c) : s{c} {} };
T make(int32_t k) { while (true) { T t{"some long text that is on the heap"}; if (k > 3) { return t; } k += 1; } }
int main() { std::println("{}", make(0).s); return 0; }

//--- ce1-parameter.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct T { T() {} T(const T&) { std::println("copy"); } T(T&&) { std::println("move"); } };
T f(T t) { return t; }
int main() { T t = f(T{}); }

//--- ce1-global-not-moved.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct T { T() {} T(const T&) { std::println("copy"); } T(T&&) { std::println("move"); } };
T f() { static T t; return t; }
int main() { T t = f(); }

//--- ce3-return-local-moves.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
std::unique_ptr<int32_t> f() { std::unique_ptr<int32_t> p = std::make_unique<int32_t>(3); return p; }
std::optional<std::unique_ptr<int32_t>> g() { std::unique_ptr<int32_t> p = std::make_unique<int32_t>(4); return p; }
int main() { std::println("{} {}", *f(), **g()); }

//--- ce3-const-local-copies.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct T { T() {} T(const T&) { std::println("copy"); } T(T&&) { std::println("move"); } };
T f(bool b) { const T t; T u; if (b) { return t; } return u; }
int main() { T t = f(true); }

//--- ce3-rvalue-reference-parameter.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct T { T() {} T(const T&) { std::println("copy"); } T(T&&) { std::println("move"); } };
T f(T&& t) { return t; }
int main() { T t = f(T{}); }

//--- ce3-immovable-local.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct T { T() {} T(const T&) = delete; };
T f() { T t; return t; }
int main() { f(); }

//--- ce3-parenthesized.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct T { T() {} T(const T&) { std::println("copy"); } T(T&&) { std::println("move"); } };
T f(T t) { return (t); }
int main() { T t = f(T{}); }

//--- ce3-base-local.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct B { int32_t n = 1; B() {} B(const B&) { std::println("copy"); } B(B&&) { std::println("move"); } };
struct D : B { };
B f() { D d; return B{d}; }
int main() { B b = f(); }

//--- ce3-conversion.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct W { std::string s; W(std::string&& x) : s{std::move(x)} { std::println("&&"); } W(const std::string& x) : s{x} { std::println("const&"); } };
W f() { std::string s{"a"}; return s; }
int main() { W w = f(); std::println("{}", w.s); }

//--- ce3-lambda.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct T { T() {} T(const T&) { std::println("copy"); } T(T&&) { std::println("move"); } };
int main() { auto f = [] { T t; return t; }; T a = f(); T b; auto g = [b] { return b; }; T c = g(); }

//--- ip-pack-with-other-base.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct O { O(int32_t x) { std::println("O {}", x); } };
struct X { X(int32_t n) { std::println("X {}", n); } };
struct Y { Y(std::string_view n) { std::println("Y {}", n); } };
template <typename... Ts> struct D : O, Ts... { int32_t m; template <typename... Us> D(int32_t x, const Us&... us) : O{x}, Ts{us}..., m{x} {} };
int main() { D<X, Y> d{7, 1, "a"}; D<> e{8}; std::println("{} {}", d.m, e.m); }

//--- ip-pack-template-base.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template <typename T> struct Box { T v; Box(T x) : v{x} {} };
template <typename... Ts> struct D : Box<Ts>... { D(Ts... ts) : Box<Ts>{ts}... {} };
int main() { D<int32_t, double> d{1, 2.5}; std::println("{} {}", d.Box<int32_t>::v, d.Box<double>::v); }

//--- ip-pack-no-dots.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct X { X(int32_t n) {} };
template <typename... Ts> struct D : Ts... { D(int32_t n) : Ts{n} {} };
int main() { D<X> d{1}; }

//--- ip-pack-lengths.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct X { X(int32_t n) {} };
template <typename... Ts> struct D : Ts... { template <typename... Us> D(Us... us) : Ts{us}... {} };
int main() { D<X> d{1, 2}; }

//--- ip-not-a-pack.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct X { X(int32_t n) {} };
struct D : X { D(int32_t n) : X{n}... {} };
int main() { D d{1}; }

//--- ip-pack-empty-values.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct X { X() { std::println("X"); } };
struct Y { Y() { std::println("Y"); } };
template <typename... Ts> struct D : Ts... { D() : Ts{}... {} };
int main() { D<X, Y> d; }

//--- mem16-member-function-before-bases.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v; A(int32_t x) : v{x} {} };
struct B : A { int32_t j; int32_t f() { return 4; } B() : A{f()}, j{f()} {} };
int main() { B b; }

//--- mem16-member-function-static.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v; A(int32_t x) : v{x} {} };
struct B : A { static int32_t f() { return 4; } B() : A{f()} {} };
int main() { B b; std::println("{}", b.v); }

//--- cd1-member-before-construction.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct X { int32_t i = 1; };
struct A { int32_t v; A(int32_t* p) : v{0} {} };
struct B : A { X x; B() : A{&x.i} {} };
int main() { B b; std::println("{}", b.v); }

//--- cd3-convert-to-base-before.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A {};
struct C : A {};
struct X { X(A* p) {} };
struct E : C, X { E() : X{this} {} };
int main() { E e; }

//--- inh-attributes.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { [[deprecated("old")]] A(int32_t x) {} [[nodiscard]] A(bool b) {} };
struct D : A { using A::A; };
int main() { D d{1}; }

//--- inh-ctad.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template <typename T> struct A { T v; A(T x) : v{x} {} };
template <typename T> struct D : A<T> { using A<T>::A; };
int main() { D d{4}; std::println("{}", d.v); }

//--- inh-ctad-own.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template <typename T> struct A { T v; A(T x) : v{x} {} };
template <typename T> struct D : A<T> { using A<T>::A; D(T x, T y) : A<T>{x + y} {} };
int main() { D d{4, 5}; std::println("{}", d.v); }

//--- inh-escalated.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
consteval int32_t sq(int32_t x) { return x * x; }
template <typename T> struct A { T v; constexpr A(T x) : v{sq(x)} {} };
struct D : A<int32_t> { using A<int32_t>::A; };
int main() { D d{4}; std::println("{}", d.v); }

//--- inh-escalated-not-constant.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
consteval int32_t sq(int32_t x) { return x * x; }
template <typename T> struct A { T v; constexpr A(T x) : v{sq(x)} {} };
struct D : A<int32_t> { using A<int32_t>::A; };
int main() { int32_t n = 4; D d{n}; }

//--- inh-source-location.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { uint32_t line; A(int32_t x, std::source_location l = std::source_location::current()) : line{l.line()} {} };
struct D : A { using A::A; };
int main() {
    D d{4};
    A a{4};
    std::println("{}", a.line - d.line);
}

//--- inh-constant-global.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v; constexpr A(int32_t x) : v{x} {} };
struct D : A { using A::A; std::string s = "abc"; };
constinit D d{4};
int main() { d.v += 1; std::println("{} {}", d.v, d.s); }

//--- inh-many-forms.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v; A(int32_t x) : v{x} {} };
struct D : A { using A::A; };
struct H { D d; std::array<D, 2> a; };
int32_t f(const D& d) { return d.v; }
int main() { H h{1, std::array<D, 2>{2, 3}}; std::vector<D> v = {4, 5}; D x = true ? D{6} : D{7}; std::println("{} {} {} {} {}", h.d.v, h.a[1].v, v[1].v, x.v, f(8)); }

//--- mem16-function-of-made-base.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v = 3; int32_t f() const { return v; } };
struct C { int32_t c; C(int32_t x) : c{x} {} };
struct D : A, C { D() : A{}, C{f()} {} };
int main() { D d; std::println("{}", d.c); }

//--- mem16-function-of-unmade-base.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v; A(int32_t x) : v{x} {} int32_t f() const { return v; } };
struct D : A { D() : A{f()} {} };
int main() { D d; }

//--- mem16-function-on-other-object.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v; A(int32_t x) : v{x} {} int32_t f() const { return v; } };
struct D : A { D() : A{A{4}.f()} {} D(const D& o) : A{o.f() + 1} {} };
int main() { D d; D e{d}; std::println("{}", e.v); }

//--- ip-pack-virtual.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct X { X() {} X(int32_t n) { std::println("X {}", n); } };
struct Y { Y() {} Y(int32_t n) { std::println("Y {}", n); } };
template <typename... Ts> struct D : virtual Ts... { D(int32_t n) : Ts{n}... {} };
int main() { D<X, Y> d{1}; }

//--- ip-pack-wrong-order.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct X { X() {} X(int32_t n) {} };
struct Y { Y() {} Y(int32_t n) {} };
template <typename... Ts> struct D : Ts... { D(int32_t n) : Y{n}, X{n} {} };
int main() { D<X, Y> d{1}; }

//--- ip-pack-bad-value.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct X { X(int32_t n) {} };
struct Y { Y(std::string_view n) {} };
template <typename... Ts> struct D : Ts... { D(int32_t n) : Ts{n}... {} };
int main() { D<X, Y> d{1}; }

//--- mem8-virtual-base-of-abstract.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct V { int32_t v; V(int32_t x) : v{x} {} };
struct A : virtual V { virtual void f() = 0; A() {} };
struct B : A { B() : V{4} {} void f() override {} };
int main() { B b; std::println("{}", b.v); }

//--- mem7-virtual-base-only-most-derived.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct V { int32_t v; V(int32_t x) : v{x} { std::println("V {}", x); } };
struct A : virtual V { A(int32_t x) : V{x} {} };
struct B : A { B() : V{1}, A{2} {} };
int main() { B b; A a{3}; }

//--- mem2-inherited-member.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v = 0; };
struct B : A { B() : v{1} {} };
int main() {}

//--- mem7-list-of-elements.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { std::vector<int32_t> v; std::array<int32_t, 2> a; A() : v{{1, 2, 3}}, a{4, 5} {} };
int main() { A x; std::println("{} {}", x.v.size(), x.a[1]); }

//--- mem7-parentheses-count.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { std::vector<int32_t> v; A() : v(3, 7) {} };
int main() { A x; std::println("{} {}", x.v.size(), x.v[2]); }

//--- mem7-aggregate-member.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct P { int32_t x; int32_t y; };
struct A { P p; P q; A() : p{1, 2}, q{.x = 3, .y = 4} {} };
int main() { A a; std::println("{} {}", a.p.y, a.q.x); }

//--- mem-reference-member.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t& r; A(int32_t& x) : r{x} {} };
int main() { int32_t n = 1; A a{n}; a.r = 5; std::println("{}", n); }

//--- mem-constexpr.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct B { int32_t b; constexpr B(int32_t x) : b{x} {} };
struct A : B { int32_t v; constexpr A(int32_t x) : A{x, 1} { v += 10; } constexpr A(int32_t x, int32_t y) : B{y}, v{x} {} };
constexpr A a{5};
static_assert(a.v == 15 && a.b == 1);
int main() {}

//--- mem-delegate-private.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
class A { public: A() : A{1} {} int32_t v; private: A(int32_t x) : v{x} {} };
int main() { A a; std::println("{}", a.v); }

//--- mem-delegate-template.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v; template <typename T> A(T a, T b) : v{static_cast<int32_t>(a + b)} {} A(double x) : A{x, x} {} };
int main() { A a{1.5}; std::println("{}", a.v); }

//--- mem-list-in-destructor.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v = 1; ~A() : v{2} {} };
int main() {}

//--- mem-list-in-function.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v = 1; void f() : v{2} {} };
int main() {}

//--- mem-defined-outside.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct B { int32_t b; B(int32_t x); };
struct A : B { int32_t v; A(int32_t x); };
B::B(int32_t x) : b{x} {}
A::A(int32_t x) : B{x + 1}, v{x} {}
int main() { A a{1}; std::println("{} {}", a.b, a.v); }

//--- mem-self-read.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v; A() : v{v} {} };
int main() {}

//--- cd-virtual-in-constexpr.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t seen; constexpr A() : seen{0} { seen = f(); } constexpr virtual int32_t f() const { return 1; } };
struct B : A { constexpr B() {} constexpr int32_t f() const override { return 2; } };
constexpr B b;
static_assert(b.seen == 1 && b.f() == 2);
int main() {}

//--- cd4-through-other-function.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { A() { call(*this); } virtual ~A() = default; virtual int32_t f() const { return 1; } static void call(const A& a) { std::println("{}", a.f()); } };
struct B : A { B() { call(*this); } int32_t f() const override { return 2; } };
struct C : B { int32_t f() const override { return 3; } };
int main() { C c; A::call(c); }

//--- cd6-dynamic-cast-to-derived.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { virtual void f() {} };
template <typename T> void look(A* a) { std::println("{}", dynamic_cast<T*>(a) != nullptr); }
struct C : A { C() { look<C>(this); } };
struct D : C { D() { look<D>(this); look<C>(this); } };
int main() { D d; }

//--- cd-lambda-in-constructor.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v; std::function<int32_t()> f; A(int32_t x) : v{x}, f{[this] { return v; }} {} };
int main() { A a{4}; a.v = 6; std::println("{}", a.f()); }

//--- ce1-throw-away.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct T { T() { std::println("T"); } T(T&&) { std::println("move"); } ~T() { std::println("~T"); } };
void f(T t) { std::println("f"); }
T g() { return T{}; }
int main() { f(g()); f(T{}); g(); std::println("end"); }

//--- ce1-conditional.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct T { int32_t n; T(int32_t x) : n{x} {} T(T&& o) : n{o.n} { std::println("move"); } };
T f(bool b) { return b ? T{1} : T{2}; }
int main() { T t = f(false); std::println("{}", t.n); }

//--- ce1-member-of-aggregate.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct T { int32_t n; T(int32_t x) : n{x} {} T(const T&) = delete; };
struct P { T a; T b; };
T f(int32_t x) { return T{x}; }
P g() { return P{f(1), T{2}}; }
int main() { P p = g(); std::println("{} {}", p.a.n, p.b.n); }

//--- ce2-constexpr.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct T { int32_t moves = 0; constexpr T() {} constexpr T(T&& o) : moves{o.moves + 1} {} };
constexpr T f() { return T{}; }
constexpr T t = f();
static_assert(t.moves == 0);
int main() {}

//--- ce3-member-not-moved.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct T { T() {} T(const T&) { std::println("copy"); } T(T&&) { std::println("move"); } };
struct H { T t; T get() { return t; } };
T f() { H h; return h.t; }
int main() { H h; T a = h.get(); T b = f(); }

//--- ce3-reference-return.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
int32_t& f(int32_t&& x) { return x; }
int main() {}

//--- ce3-to-base.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct B { B() {} B(const B&) { std::println("copy"); } B(B&&) { std::println("move"); } };
struct D : B {};
B f() { D d; return d; }
int main() { B b = f(); }

//--- ce3-loop-local.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct T { int32_t n; T(int32_t x) : n{x} {} T(T&& o) : n{o.n + 100} {} ~T() { std::println("~{}", n); } };
T f() { for (int32_t i = 0; i < 3; ++i) { T t{i}; if (i == 1) { return t; } } return T{9}; }
int main() { T t = f(); std::println("got"); }

//--- inh1-basic.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct B { int32_t n; B(int32_t x) : n{x} {} B(int32_t x, int32_t y) : n{x * y} {} };
struct D : B { using B::B; int32_t m = 7; };
int main() { D a{3}; D b{4, 5}; D c = 6; std::println("{} {} {} {}", a.n, b.n, c.n, c.m); }

//--- inh1-standard-example.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct B1 { int32_t v; B1(int32_t x) : v{x} { std::println("B1 {}", x); } };
int32_t get() { std::println("get"); return 5; }
struct D1 : B1 { using B1::B1; int32_t x = 0; int32_t y = get(); };
int main() { D1 d{6}; std::println("{} {} {}", d.v, d.x, d.y); }

//--- inh1-default-of-derived-missing.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct B1 { B1(int32_t x) {} };
struct D1 : B1 { using B1::B1; int32_t x = 0; };
int main() { D1 e; }

//--- inh1-member-without-default.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct B1 { B1(int32_t x) {} };
struct R { R(int32_t x) {} };
struct D2 : B1 { using B1::B1; R r; };
int main() { D2 f{1}; }

//--- inh1-reference-member.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct B1 { B1(int32_t x) {} };
struct D2 : B1 { using B1::B1; int32_t& r; };
int main() { D2 f{1}; }

//--- inh1-scalar-member.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct B1 { B1(int32_t x) {} };
struct D2 : B1 { using B1::B1; int32_t r; };
int main() { D2 f{1}; }

//--- inh1-other-base-default.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { A(int32_t x) { std::println("A {}", x); } };
struct M { M() { std::println("M"); } ~M() { std::println("~M"); } };
struct N { N() { std::println("N"); } ~N() { std::println("~N"); } };
struct D : A, M { using A::A; N n; ~D() { std::println("~D"); } };
int main() { D d{1}; }

//--- inh1-other-base-no-default.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { A(int32_t x) {} };
struct M { M(bool b) {} };
struct D : A, M { using A::A; };
int main() { D d{1}; }

//--- inh1-virtual-standard.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { A(int32_t x) { std::println("A {}", x); } };
struct B : A { using A::A; };
struct V1 : virtual B { using B::B; int32_t p = 1; };
struct V2 : virtual B { using B::B; int32_t q = 2; };
struct D2 : V1, V2 { using V1::V1; using V2::V2; };
int main() { D2 d{3}; std::println("{} {}", d.p, d.q); V1 v{9}; }

//--- inh2-several-subobjects.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t n; A(int32_t x) : n{x} {} };
struct B1 : A { using A::A; };
struct B2 : A { using A::A; };
struct D : B1, B2 { using B1::B1; using B2::B2; };
int main() { D d{1}; }

//--- inh2-same-base-one-using.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t n; A(int32_t x) : n{x} {} A() : n{-1} {} };
struct B1 : A { using A::A; };
struct B2 : A { using A::A; };
struct D : B1, B2 { using B1::B1; };
int main() { D d{1}; std::println("{} {}", d.B1::n, d.B2::n); }

//--- inh-two-bases-overload.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { A() {} A(int32_t x) { std::println("A int"); } };
struct B { B() {} B(std::string_view x) { std::println("B sv"); } };
struct D : A, B { using A::A; using B::B; };
int main() { D a{1}; D b{"x"}; }

//--- inh-two-bases-ambiguous.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { A() {} A(int32_t x) {} };
struct B { B() {} B(int32_t x) {} };
struct D : A, B { using A::A; using B::B; };
int main() { D a{1}; }

//--- inh-two-bases-own-resolves.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { A() {} A(int32_t x) { std::println("A"); } };
struct B { B() {} B(int32_t x) { std::println("B"); } };
struct D : A, B { using A::A; using B::B; D(int32_t x) : A{x}, B{x} { std::println("D"); } };
int main() { D a{1}; }

//--- inh-own-hides.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { A(int32_t x) { std::println("A int"); } A(bool b) { std::println("A bool"); } };
struct D : A { using A::A; D(int32_t x) : A{x > 0} { std::println("D"); } };
int main() { D a{1}; D b{true}; }

//--- inh-chain.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { A(int32_t x) { std::println("A {}", x); } };
struct M : A { using A::A; int32_t m = 2; };
struct D : M { using M::M; int32_t d = 3; };
int main() { D x{1}; std::println("{} {}", x.m, x.d); }

//--- inh-chain-not-direct.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { A(int32_t x) {} };
struct M : A { using A::A; };
struct D : M { using A::A; };
int main() { D x{1}; }

//--- inh-chain-private-link.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { A(int32_t x) {} };
struct M : A { M() : A{1} {} };
struct D : M { using M::M; };
int main() { D x{1}; }

//--- inh-by-value-not-copied.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct P { P() { std::println("P"); } P(const P& o) { std::println("copy"); } P(P&& o) { std::println("move"); } ~P() { std::println("~P"); } };
struct A { A(P p, int32_t n) { std::println("A {}", n); } };
struct M : A { using A::A; };
struct D : M { using M::M; };
int main() { D x{P{}, 4}; std::println("end"); }

//--- inh-by-value-lvalue.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct P { P() { std::println("P"); } P(const P& o) { std::println("copy"); } P(P&& o) { std::println("move"); } ~P() { std::println("~P"); } };
struct A { A(P p) { std::println("A"); } };
struct D : A { using A::A; ~D() { std::println("~D"); } };
int main() { P p; D x{p}; D y{std::move(p)}; std::println("end"); }

//--- inh-reference-params.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t& r; std::unique_ptr<int32_t> p; A(int32_t& x, std::unique_ptr<int32_t>&& q) : r{x}, p{std::move(q)} {} };
struct D : A { using A::A; };
int main() { int32_t n = 1; D d{n, std::make_unique<int32_t>(5)}; d.r = 8; std::println("{} {}", n, *d.p); }

//--- inh-param-changed.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v; std::string s; A(int32_t x, std::string t) : v{0}, s{} { x += 1; t += "!"; v = x; s = std::move(t); } };
struct D : A { using A::A; };
int main() { D d{1, std::string{"ab"}}; std::println("{} {}", d.v, d.s); }

//--- inh-default-args.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
int32_t next() { static int32_t n = 0; n += 1; return n; }
struct A { int32_t a; int32_t b; A(int32_t x, int32_t y = next()) : a{x}, b{y} {} };
struct D : A { using A::A; };
int main() { D d{1}; D e{2}; D f{3, 9}; std::println("{} {} {}", d.b, e.b, f.b); }

//--- inh-explicit.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { explicit A(int32_t x) {} };
struct D : A { using A::A; };
int main() { D d = 1; }

//--- inh-implicit-argument.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v; A(int32_t x) : v{x} {} };
struct D : A { using A::A; };
int32_t f(D d) { return d.v; }
D g() { return 4; }
int main() { std::println("{} {}", f(3), g().v); }

//--- inh-default-of-base-with-own.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v; A() : v{5} {} A(int32_t x) : v{x} {} };
struct D : A { using A::A; D(int32_t a, int32_t b) : A{a + b} {} int32_t m = 1; };
int main() { D d; D e{1, 2}; D f{}; std::println("{} {} {}", d.v, e.v, f.v); }

//--- inh-default-of-base-default-arg.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v; A(int32_t x = 6) : v{x} {} };
struct D : A { using A::A; };
struct E : A { using A::A; E(bool a, bool b) : A{1} {} };
int main() { D d; E e; D f{1}; E g{2}; std::println("{} {} {} {}", d.v, e.v, f.v, g.v); }

//--- inh-default-deleted-in-derived.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { A() {} A(int32_t x) {} };
struct D : A { using A::A; D() = delete; };
int main() { D a{1}; D d; }

//--- inh-default-of-member.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v; A() : v{5} {} A(int32_t x) : v{x} {} };
struct D : A { using A::A; D(int32_t a, int32_t b) : A{a + b} {} };
struct H { D d; };
struct K : D { K() {} };
int main() { H h; K k; std::println("{} {}", h.d.v, k.v); }

//--- inh-not-aggregate.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t x = 0; };
struct D : A { using A::A; int32_t y = 0; };
int main() { D d{1, 2}; }

//--- inh-of-aggregate-default.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t x = 3; };
struct D : A { using A::A; int32_t y = 4; };
int main() { D d; D e{}; std::println("{} {}", d.x, e.y); }

//--- inh-copy-from-base.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { A(int32_t x) {} };
struct D : A { using A::A; };
int main() { A a{1}; D d{a}; }

//--- inh-copy-from-base-template.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { A(int32_t x) {} template <typename T> A(const T& t) { std::println("T"); } };
struct D : A { using A::A; };
int main() { A a{1}; D d{a}; }

//--- inh-copy-with-more.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v; A(int32_t x) : v{x} {} A(const A& o, int32_t n) : v{o.v + n} {} };
struct D : A { using A::A; };
int main() { A a{1}; D d{a, 5}; std::println("{}", d.v); }

//--- inh-copy-with-default-arg.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v; A(int32_t x) : v{x} {} A(const A& o, int32_t n = 2) : v{o.v + n} {} };
struct D : A { using A::A; };
int main() { D a{1}; D d{a, 5}; D e{a}; std::println("{} {}", d.v, e.v); }

//--- inh-copy-itself.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v; A(int32_t x) : v{x} {} };
struct D : A { using A::A; };
int main() { D a{1}; D d{a}; D e = std::move(a); std::println("{} {}", d.v, e.v); }

//--- inh-template-base.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template <typename T> struct A { T v; A(T x) : v{std::move(x)} {} };
template <typename T> struct D : A<T> { using A<T>::A; int32_t m = 1; };
int main() { D<int32_t> d{1}; D<std::string> e{std::string{"s"}}; std::println("{} {} {}", d.v, e.v, e.m); }

//--- inh-template-base-parameter.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v; A(int32_t x) : v{x} {} };
template <typename T> struct Mixin : T { using T::T; int32_t twice() const { return this->v * 2; } };
int main() { Mixin<A> d{4}; std::println("{}", d.twice()); }

//--- inh-through-alias.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v; A(int32_t x) : v{x} {} };
using Base = A;
struct D : Base { using Base::Base; };
struct E : Base { using Base::A; };
int main() { D d{4}; E e{5}; std::println("{} {}", d.v, e.v); }

//--- inh-template-with-arguments-name.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template <typename T> struct A { T v; A(T x) : v{x} {} };
struct D : A<int32_t> { using A<int32_t>::A; };
struct E : A<int32_t> { using A::A; };
int main() { D d{4}; E e{5}; std::println("{} {}", d.v, e.v); }

//--- inh-pack.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t a; A() : a{0} {} A(int32_t x) : a{x} {} };
struct B { bool b; B() : b{false} {} B(bool x) : b{x} {} };
template <typename... Ts> struct D : Ts... { using Ts::Ts...; };
int main() { D<A, B> d{4}; D<A, B> e{true}; std::println("{} {} {}", d.a, d.b, e.b); }

//--- inh-constructor-template.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { size_t n; template <typename... Ts> A(const Ts&... xs) : n{sizeof...(Ts)} {} };
struct D : A { using A::A; int32_t m = 3; };
int main() { D d{1, 2.5, 'c'}; D e{1, 2}; std::println("{} {} {}", d.n, e.n, e.m); }

//--- inh-constructor-template-own-first.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { template <typename T> A(T x) { std::println("A"); } A() {} };
struct D : A { using A::A; template <typename T> D(T x) { std::println("D"); } };
int main() { D d{1}; }

//--- inh-function-beats-template.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { A() {} A(int32_t x) { std::println("A"); } };
struct D : A { using A::A; template <typename T> D(T x) { std::println("D"); } };
int main() { D d{1}; D e{true}; }

//--- inh-nearer-with-default.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { A() {} A(int32_t x, int32_t y = 0) { std::println("A"); } };
struct D : A { using A::A; D(int32_t x) { std::println("D"); } };
int main() { D d{1}; D e{1, 2}; }

//--- inh-requires.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template <typename T> struct A { A(T x) requires (sizeof(T) == 4) { std::println("4"); } A(T x) requires (sizeof(T) == 8) { std::println("8"); } };
template <typename T> struct D : A<T> { using A<T>::A; };
int main() { D<int32_t> d{1}; D<int64_t> e{2}; }

//--- inh-requires-none.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template <typename T> struct A { A(T x) requires (sizeof(T) == 4) {} };
template <typename T> struct D : A<T> { using A<T>::A; };
int main() { D<int64_t> e{int64_t{2}}; }

//--- inh-constexpr.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v; constexpr A(int32_t x) : v{x * 2} {} };
struct D : A { using A::A; int32_t m = v + 1; };
constexpr D d{4};
static_assert(d.v == 8 && d.m == 9);
constexpr size_t f(int32_t n) { D x{n}; return static_cast<size_t>(x.m); }
int main() { std::array<int32_t, f(1)> a{}; std::println("{}", a.size()); }

//--- inh-not-constexpr.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v; A(int32_t x) : v{x * 2} {} };
struct D : A { using A::A; };
constexpr D d{4};
int main() {}

//--- inh-constexpr-member-is-not.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
int32_t get() { return 3; }
struct A { int32_t v; constexpr A(int32_t x) : v{x * 2} {} };
struct D : A { using A::A; int32_t m = get(); };
constexpr D d{4};
int main() {}

//--- inh-consteval.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v; consteval A(int32_t x) : v{x * 2} {} };
struct D : A { using A::A; };
int main() { D d{4}; std::println("{}", d.v); }

//--- inh-consteval-not-constant.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v; consteval A(int32_t x) : v{x * 2} {} };
struct D : A { using A::A; };
int main() { int32_t n = 4; D d{n}; }

//--- inh-deleted.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { A(int32_t x) = delete; A(double x) {} };
struct D : A { using A::A; };
int main() { D d{1}; }

//--- inh-private-using.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { A(int32_t x) { std::println("A"); } };
class D : public A { using A::A; };
int main() { D d{1}; }

//--- inh-protected.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
class A { protected: A(int32_t x) {} public: A() {} };
class D : public A { public: using A::A; };
int main() { D d{1}; }

//--- inh-protected-inside.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
class A { protected: A(int32_t x) { std::println("A"); } };
class D : public A { public: using A::A; static D make() { return D{1}; } };
int main() { D d = D::make(); }

//--- inh-private.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
class A { A(int32_t x) {} public: A() {} };
class D : public A { public: using A::A; static D make() { return D{1}; } };
int main() { D::make(); }

//--- inh-private-friend.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
class A { A(int32_t x) { std::println("A"); } friend int main(); };
class D : public A { public: using A::A; };
int main() { D d{1}; }

//--- inh-initializer-list.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { size_t n; A(std::initializer_list<int32_t> l) : n{l.size()} {} };
struct D : A { using A::A; int32_t m = 2; };
int main() { D d = {1, 2, 3}; std::println("{} {}", d.n, d.m); }

//--- inh-vector.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct V : std::vector<int32_t> { using std::vector<int32_t>::vector; int64_t sum() const { int64_t s = 0; for (int32_t x : *this) { s += x; } return s; } };
int main() { V v = {1, 2, 3}; V w; w.push_back(4); std::println("{} {} {}", v.sum(), w.sum(), v.size()); }

//--- inh-derived-again.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v; A(int32_t x) : v{x} { std::println("A"); } };
struct D : A { using A::A; int32_t m = 2; ~D() { std::println("~D"); } };
struct E : D { E() : D{7} { std::println("E {} {}", v, m); } };
int main() { E e; }

//--- inh-delegate.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v; A(int32_t x) : v{x} {} };
struct D : A { using A::A; int32_t m = 2; D(bool b) : D{b ? 10 : 20} { m = 5; } };
int main() { D d{true}; std::println("{} {}", d.v, d.m); }

//--- inh-virtual-base-of-base.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct V { int32_t v; V() : v{1} { std::println("V"); } V(int32_t x) : v{x} { std::println("V {}", x); } virtual ~V() = default; };
struct A : virtual V { int32_t a; A(int32_t x) : V{100}, a{x} { std::println("A {}", x); } };
struct D : A { using A::A; int32_t d = 3; };
struct E : D { using D::D; };
int main() { D x{5}; E y{6}; std::println("{} {} {} {}", x.v, x.a, y.v, y.a); }

//--- inh-virtual-base-no-default.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct V { V(int32_t x) {} };
struct A : virtual V { A(int32_t x) : V{100} {} };
struct D : A { using A::A; };
int main() { D x{5}; }

//--- inh-virtual-diamond-values.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t n; A(int32_t x) : n{x} { std::println("A {}", x); } };
struct B : A { using A::A; std::string s = "b"; };
struct V1 : virtual B { using B::B; int32_t p = n + 1; };
struct V2 : virtual B { using B::B; int32_t q = n + 2; };
struct D : V1, V2 { using V1::V1; using V2::V2; std::string t = "d"; };
struct E : D { E() : B{20}, D{30} {} };
int main() { D d{3}; E e; std::println("{} {} {} {} {} {}", d.p, d.q, d.s, d.t, e.p, e.n); B& b = d; std::println("{}", b.n); }

//--- inh-virtual-function-during.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { A(int32_t x) { f(); } virtual void f() const { std::println("A::f"); } virtual ~A() = default; };
struct M { M() {} };
struct D : A { using A::A; void f() const override { std::println("D::f"); } int32_t m = g(); int32_t g() const { f(); return 1; } };
int main() { D d{1}; const A& a = d; a.f(); }

//--- inh-abstract.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { A(int32_t x) {} virtual void f() const = 0; };
struct D : A { using A::A; };
int main() { D d{1}; }

//--- inh-abstract-implemented.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v; A(int32_t x) : v{x} {} virtual int32_t f() const = 0; virtual ~A() = default; };
struct D : A { using A::A; int32_t f() const override { return v; } };
int main() { std::unique_ptr<A> p = std::make_unique<D>(9); std::println("{}", p->f()); }

//--- inh-local-class.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v; A(int32_t x) : v{x} {} };
int main() { struct D : A { using A::A; int32_t m = 3; }; D d{1}; std::println("{} {}", d.v, d.m); }

//--- inh-template-member-without-value.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template <typename T> struct A { A(T x) {} };
template <typename T> struct D : A<T> { using A<T>::A; T& r; D(T& x, bool b) : A<T>{x}, r{x} {} };
int main() { int32_t n = 1; D<int32_t> d{n, true}; std::println("{}", d.r); }

//--- inh-template-member-without-value-used.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template <typename T> struct A { A(T x, T y) {} };
template <typename T> struct D : A<T> { using A<T>::A; T& r; D(T& x) : A<T>{x, x}, r{x} {} };
int main() { D<int32_t> d{1, 2}; }

//--- inh-twice.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { A(int32_t x) {} };
struct D : A { using A::A; using A::A; };
int main() {}

//--- inh-two-constructions.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct T { std::string n; T(std::string_view s) : n{s} {} T(const T&) = delete; ~T() { std::println("~{}", n); } };
struct A { A(const T& t) { std::println("A {}", t.n); } };
struct D : A { using A::A; };
int main() { D d{T{"x"}}; std::println("end"); }

//--- inh-operator-new-like.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v; A(int32_t x, int32_t y) : v{x + y} {} };
struct D : A { using A::A; };
int main() { std::vector<D> v; v.emplace_back(1, 2); v.push_back(D{3, 4}); std::println("{} {}", v[0].v, v[1].v); }

//--- inh-traits.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { A(int32_t x) {} A(int32_t x, bool y) = delete; };
struct D : A { using A::A; };
int main() { std::println("{} {} {}", requires { D{1}; }, requires { D{1, true}; }, requires { D{}; }); }

//--- inh-of-type-in-class.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { struct K { int32_t k = 1; }; A(K x) { std::println("{}", x.k); } };
struct D : A { using A::A; };
int main() { D d{A::K{4}}; }

//--- inh-destroyed-members.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct M { int32_t n; M(int32_t x) : n{x} { std::println("M {}", x); } ~M() { std::println("~M {}", n); } };
struct A { M a; A(int32_t x) : a{x} {} };
struct D : A { using A::A; M d{2}; };
int main() { D d{1}; std::println("end"); }

//--- inh-not-a-base.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { A(int32_t x) {} };
struct D { using A::A; };
int main() {}

//--- inh-return.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v; A(int32_t x) : v{x} { std::println("A"); } A(const A&) = delete; };
struct D : A { using A::A; };
D f() { return D{3}; }
int main() { D d = f(); std::println("{}", d.v); }

//--- inh-nearer-only-for-the-same-types.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { A(int32_t x) {} };
struct D : A { using A::A; D(int32_t& x) : A{x} {} };
int main() { int32_t n = 1; D d{n}; }

//--- inh-try-optional.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v; A(int32_t x) : v{x} {} };
struct D : A { using A::A; };
std::optional<D> f(bool b) { if (b) { return D{2}; } return std::nullopt; }
int main() { std::println("{}", f(true)->v); }

//--- inh-empty-base-class.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { A(int32_t x) { std::println("{}", x); } };
struct D : A { using A::A; };
int main() { D d{1}; std::println("{} {}", sizeof(D), sizeof(A)); }

//--- inh-many-parameters.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { double s; A(int8_t a, float b, bool c, const std::string& d, std::string e, int64_t* p, char f) : s{double(a) + double(b) + (c ? 1.0 : 0.0) + double(d.size()) + double(e.size()) + double(*p)} { *p = 0; std::println("{}", f); } };
struct M : A { using A::A; };
struct D : M { using M::M; };
int main() { int64_t n = 100; std::string s{"abc"}; D d{int8_t(1), 2.5f, true, s, std::string{"xy"}, &n, 'q'}; std::println("{} {}", d.s, n); }

//--- inh-virtual-by-value.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct P { int32_t n; P(int32_t x) : n{x} {} P(const P& o) : n{o.n} { std::println("copy"); } P(P&& o) : n{o.n} { std::println("move"); } ~P() { std::println("~P"); } };
struct V { int32_t v; V(P p) : v{p.n} { std::println("V"); } };
struct A : virtual V { using V::V; };
struct B : virtual V { using V::V; };
struct D : A, B { using A::A; using B::B; };
int main() { D d{P{3}}; std::println("{}", d.v); }

//--- inh-of-virtual-and-direct.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct R { int32_t r; R() : r{0} {} R(int32_t x) : r{x} { std::println("R {}", x); } };
struct A : virtual R { int32_t a; A(int32_t x, int32_t y) : R{x}, a{y} {} };
struct D : A { using A::A; using R2 = R; };
struct E : D, virtual R { using D::D; E(bool b) : R{8}, D{1, 2} {} };
int main() { E e{3, 4}; std::println("{} {}", e.r, e.a); E f{true}; std::println("{} {}", f.r, f.a); }

//--- inh-requires-hides.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template <typename T> struct A { A(T x) { std::println("A"); } };
template <typename T> struct D : A<T> { using A<T>::A; D(T x) requires (sizeof(T) == 8) : A<T>{x} { std::println("D"); } };
int main() { D<int32_t> d{1}; D<int64_t> e{int64_t{2}}; }

//--- inh-copy-of-derived-from-derived.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v; A(int32_t x) : v{x} {} template <typename T> A(T&& t) requires (!std::is_same_v<std::remove_cvref_t<T>, A>) : v{-1} { std::println("T"); } };
struct D : A { using A::A; };
int main() { D d{1}; D e{d}; const D& c = d; D f{c}; D g{std::move(e)}; std::println("{} {}", f.v, g.v); }

//--- inh-convert-base-value.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v; A(int32_t x) : v{x} {} };
struct D : A { using A::A; };
void f(D d) { std::println("{}", d.v); }
int main() { A a{3}; f(a); }

//--- inh-nested-default-init.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { std::string s; A(std::string x) : s{std::move(x)} {} };
struct D : A { using A::A; std::string t = s + "!"; std::string_view u = t; };
int main() { D d{std::string{"hello"}}; std::println("{} {} {}", d.s, d.t, d.u); }

//--- inh-early-read-in-default.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v; A(int32_t x) : v{x} {} };
struct D : A { using A::A; int32_t a = b; int32_t b = 1; };
int main() { D d{1}; }

//--- inh-union-member.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v; A(int32_t x) : v{x} {} };
struct D : A { using A::A; union { int32_t i; float f = 2.5f; }; };
int main() { D d{1}; std::println("{}", d.f); }

//--- inh-class-in-class.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct Out { struct A { int32_t v; A(int32_t x) : v{x} {} }; struct D : A { using A::A; }; };
int main() { Out::D d{6}; std::println("{}", d.v); }

//--- inh-interleaved-using-method.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v; A(int32_t x) : v{x} {} int32_t f(int32_t x) const { return x + v; } };
struct D : A { using A::A; using A::f; int32_t f(bool b) const { return b ? 1 : 0; } };
int main() { D d{6}; std::println("{} {}", d.f(1), d.f(true)); }

//--- inh-name-of-base-still-usable.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v; A(int32_t x) : v{x} {} };
struct D : A { using A::A; A make() const { return A{v + 1}; } };
int main() { D d{6}; A a = d.make(); A b{4}; std::println("{} {}", a.v, b.v); }

//--- inh-private-hides-nothing.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v; A(int32_t x) : v{x} {} };
class D : public A { public: using A::A; private: D(int32_t x, int32_t y) : A{x + y} {} };
int main() { D d{6, 1}; }

//--- ce3-rvalue-return.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
int32_t&& f(int32_t&& x) { return x; }
int main() { std::println("{}", f(3)); }

//--- ce3-rvalue-return-of-value.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
int32_t&& f(int32_t x) { return x; }
int main() {}

//--- ce3-lvalue-return.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
int32_t& f(int32_t&& x) { return x; }
int main() {}

//--- ce3-lvalue-return-paren.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
int32_t& f(int32_t&& x) { return (x); }
int main() {}

//--- ce3-const-lvalue-return.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
const int32_t& f(int32_t&& x) { return x; }
int main() { std::println("{}", f(3)); }

//--- ce3-lvalue-return-local-reference.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
int32_t& f(int32_t& y) { int32_t&& x = std::move(y); return x; }
int main() {}

//--- ce3-lvalue-return-member.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct P { int32_t n; };
int32_t& f(P&& x) { return x.n; }
int main() { std::println("{}", f(P{3})); }

//--- ce3-decltype-auto.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
decltype(auto) f(int32_t&& x) { return x; }
decltype(auto) g(int32_t&& x) { return (x); }
int main() { static_assert(std::is_same_v<decltype(f(1)), int32_t&&>); static_assert(std::is_same_v<decltype(g(1)), int32_t&&>); }

//--- ce3-auto-refref.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
auto&& f(int32_t&& x) { return x; }
int main() { static_assert(std::is_same_v<decltype(f(1)), int32_t&&>); }

//--- ce3-lvalue-return-template.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template <typename T> T& f(T&& x) { return x; }
int main() { int32_t n = 1; std::println("{}", f(n)); }

//--- ce3-lvalue-return-template-rvalue.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template <typename T> std::remove_reference_t<T>& f(T&& x) { return x; }
int main() { std::println("{}", f(3)); }

//--- ce3-lvalue-return-cast.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
int32_t& f(int32_t&& x) { return static_cast<int32_t&>(x); }
int main() { std::println("{}", f(3)); }

//--- ce3-lvalue-return-lambda.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
int main() { auto f = [](int32_t&& x) -> int32_t& { return x; }; }

//--- ce3-lambda-captured-local.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct T { T() {} T(const T&) { std::println("copy"); } T(T&&) { std::println("move"); } };
int main() { T t; auto f = [&] { return t; }; T u = f(); }

//--- ce3-static-local-reference.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct T { T() {} T(const T&) { std::println("copy"); } T(T&&) { std::println("move"); } };
T f(T& r) { T& t = r; return t; }
int main() { T t; T u = f(t); }

//--- ce3-lvalue-return-of-value.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
int32_t& f(int32_t x) { return x; }
const int32_t& g(int32_t x) { return x; }
int main() {}

//--- ce3-converted-by-rvalue-operator.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct W { operator int32_t() && { return 1; } operator int32_t() const& { return 2; } };
int32_t f() { W w; return w; }
int32_t g() { W w; return static_cast<int32_t>(w); }
int main() { std::println("{} {}", f(), g()); }

//--- ce3-auto-return.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
auto f(int32_t x) { return x; }
auto g(std::string s) { return s; }
auto* h(int32_t* p) { return p; }
int main() { std::println("{} {} {}", f(1), g(std::string{"a"}), h(nullptr) == nullptr); }
