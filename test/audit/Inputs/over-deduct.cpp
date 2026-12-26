// The C++ twins of test/audit/over-deduct.kn, for utils/audit.py --cxx.

//--- ct-basic.cpp
#include <algorithm>
#include <array>
#include <compare>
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
int main() { A a{1}; A b{2.5}; auto c = A(3); auto d = A{true}; A e = A(4); static_assert(std::same_as<decltype(a), A<int32_t>>); static_assert(std::same_as<decltype(b), A<double>>); std::println("{} {} {} {} {}", a.v, b.v, c.v, d.v, e.v); }

//--- ct-copy-init.cpp
#include <algorithm>
#include <array>
#include <compare>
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
int main() { A a = 1; static_assert(std::same_as<decltype(a), A<int32_t>>); std::println("{}", a.v); }

//--- ct-copy-init-explicit.cpp
#include <algorithm>
#include <array>
#include <compare>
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
template <typename T> struct A { T v; explicit A(T x) : v{x} {} };
int main() { A a = 1; }

//--- ct-std-example-1.cpp
#include <algorithm>
#include <array>
#include <compare>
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
template <typename T> struct A { A(T) { } };
template <typename T> struct B { T* p; B(T* x) : p{x} {} };
int main() { int32_t n = 1; B b{&n}; static_assert(std::same_as<decltype(b), B<int32_t>>); A a{b}; static_assert(std::same_as<decltype(a), A<B<int32_t>>>); }

//--- ct-more-specialized-ctor.cpp
#include <algorithm>
#include <array>
#include <compare>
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
template <typename T> struct Box { T v; };
template <typename T> struct E { int32_t w; E(const T&) : w{1} {} E(const Box<T>&) : w{2} {} };
int main() { Box<int32_t> b{1}; E e{b}; static_assert(std::same_as<decltype(e), E<int32_t>>); std::println("{}", e.w); E f{3}; std::println("{}", f.w); }

//--- ct-pointer-ctor.cpp
#include <algorithm>
#include <array>
#include <compare>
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
template <typename T> struct A { int32_t w; A(T) : w{1} {} A(T*) : w{2} {} };
int main() { int32_t n = 0; A a{&n}; static_assert(std::same_as<decltype(a), A<int32_t>>); std::println("{}", a.w); }

//--- ct-literal-choice.cpp
#include <algorithm>
#include <array>
#include <compare>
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
template <typename T> struct A { int32_t w; A(T, int64_t) : w{1} {} A(int32_t, T) : w{2} {} };
int main() { A a{1, int64_t(2)}; }

//--- ct-exact-over-conversion.cpp
#include <algorithm>
#include <array>
#include <compare>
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
template <typename T> struct A { int32_t w; A(T, int64_t) : w{1} {} A(T, int32_t) : w{2} {} };
int main() { A a{1.5, 2}; static_assert(std::same_as<decltype(a), A<double>>); std::println("{}", a.w); }

//--- ct-nondeduced-conversion.cpp
#include <algorithm>
#include <array>
#include <compare>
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
template <typename T> struct A { T v; int64_t n; A(T x, int64_t y) : v{x}, n{y} {} };
int main() { int32_t k = 5; A a{1.5, k}; std::println("{} {}", a.v, a.n); }

//--- ct-not-viable-ctor-dropped.cpp
#include <algorithm>
#include <array>
#include <compare>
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
template <typename T> struct A { int32_t w; A(T, const char*) : w{1} {} A(int32_t, T) : w{2} {} };
int main() { A a{1, 2.5}; static_assert(std::same_as<decltype(a), A<double>>); std::println("{}", a.w); }

//--- ct-array-of-ambiguous.cpp
#include <algorithm>
#include <array>
#include <compare>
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
template <typename T, typename U> struct A { int32_t w; A(T, U*) : w{1} {} A(T*, U) : w{2} {} };
int main() { int32_t n = 0; A a{&n, &n}; }

//--- ct-copy.cpp
#include <algorithm>
#include <array>
#include <compare>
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
int main() { A a{1}; A b{a}; A c{a}; A d = a; auto e = A(a); static_assert(std::same_as<decltype(b), A<int32_t>>); static_assert(std::same_as<decltype(c), A<int32_t>>); static_assert(std::same_as<decltype(d), A<int32_t>>); static_assert(std::same_as<decltype(e), A<int32_t>>); std::println("{}", d.v); }

//--- ct-copy-derived.cpp
#include <algorithm>
#include <array>
#include <compare>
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
template <typename T> struct A { T v; A(T x) : v{x} {} }; struct D : A<int32_t> { D() : A<int32_t>(4) {} };
int main() { D d; A a{d}; std::println("{} {}", std::same_as<decltype(a), A<int32_t>>, std::same_as<decltype(a), A<D>>); }

//--- ct-copy-const.cpp
#include <algorithm>
#include <array>
#include <compare>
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
int main() { const A a{1}; A b{a}; b.v = 2; static_assert(std::same_as<decltype(b), A<int32_t>>); std::println("{}", b.v); }

//--- ct-copy-move.cpp
#include <algorithm>
#include <array>
#include <compare>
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
int main() { A a{std::string("x")}; A b{std::move(a)}; static_assert(std::same_as<decltype(b), A<std::string>>); std::println("{}", b.v); }

//--- ct-aggregate-copy.cpp
#include <algorithm>
#include <array>
#include <compare>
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
template <typename T> struct A { T v; };
int main() { A<int32_t> a{1}; A b{a}; static_assert(std::same_as<decltype(b), A<int32_t>>); std::println("{}", b.v); }

//--- ct-aggregate.cpp
#include <algorithm>
#include <array>
#include <compare>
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
template <typename T, typename U> struct P { T a; U b; };
int main() { P p{1, 2.5}; P q{true, 'c'}; static_assert(std::same_as<decltype(p), P<int32_t, double>>); static_assert(std::same_as<decltype(q), P<bool, char>>); std::println("{} {}", p.b, q.a); }

//--- ct-aggregate-parens.cpp
#include <algorithm>
#include <array>
#include <compare>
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
template <typename T, typename U> struct P { T a; U b; };
int main() { P p{1, 2.5}; static_assert(std::same_as<decltype(p), P<int32_t, double>>); std::println("{}", p.b); }

//--- ct-aggregate-designated.cpp
#include <algorithm>
#include <array>
#include <compare>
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
template <typename T> struct A { T x; T y; };
int main() { A a{.x = 1, .y = 2}; std::println("{}", a.y); }

//--- ct-aggregate-default-member.cpp
#include <algorithm>
#include <array>
#include <compare>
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
template <typename T> struct A { T x; int32_t n = 5; };
int main() { A a{1.5}; std::println("{} {}", a.x, a.n); }

//--- ct-aggregate-nested-braces.cpp
#include <algorithm>
#include <array>
#include <compare>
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
template <typename T> struct A { T x; T y; }; template <typename T> struct C { A<T> a; T b; };
int main() { C c{A<int32_t>{1, 2}, 3}; static_assert(std::same_as<decltype(c), C<int32_t>>); std::println("{}", c.b); }

//--- ct-aggregate-nested-list.cpp
#include <algorithm>
#include <array>
#include <compare>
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
template <typename T> struct S { T x; T y; };
int main() { struct R { }; S s{{1}, 2}; std::println("{}", s.y); }

//--- ct-aggregate-brace-elision.cpp
#include <algorithm>
#include <array>
#include <compare>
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
template <typename T> struct A { T x; T y; }; template <typename T> struct C { A<int32_t> a; T b; };
int main() { C c{1, 2, 3.5}; static_assert(std::same_as<decltype(c), C<double>>); std::println("{}", c.b); }

//--- ct-aggregate-inconsistent.cpp
#include <algorithm>
#include <array>
#include <compare>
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
template <typename T> struct A { T x; T y; };
int main() { A a{1, 2.5}; }

//--- ct-aggregate-dependent-elision.cpp
#include <algorithm>
#include <array>
#include <compare>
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
template <typename T> struct A { T x; T y; }; template <typename T> struct D { A<T> a; T b; };
int main() { D d{1, 2, 3}; }

//--- ct-aggregate-base.cpp
#include <algorithm>
#include <array>
#include <compare>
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
template <typename T> struct B { T b; }; template <typename T> struct D : B<T> { T d; };
int main() { D d{B<int32_t>{1}, 2}; static_assert(std::same_as<decltype(d), D<int32_t>>); std::println("{}", d.b); }

//--- ct-aggregate-with-other-ctor.cpp
#include <algorithm>
#include <array>
#include <compare>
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
template <typename T> struct A { T v; A() : v{} {} A(int32_t, T x) : v{x} {} };
int main() { A a{1, 2.5}; std::println("{}", a.v); }

//--- ct-default-args.cpp
#include <algorithm>
#include <array>
#include <compare>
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
template <typename T = int32_t> struct A { T v{}; };
int main() { A a; A b{}; auto c = A{}; A<> d; static_assert(std::same_as<decltype(a), A<int32_t>>); static_assert(std::same_as<decltype(b), A<int32_t>>); std::println("{} {}", c.v, d.v); }

//--- ct-default-args-ctor.cpp
#include <algorithm>
#include <array>
#include <compare>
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
template <typename T, typename U = int64_t> struct A { T v; U u; A(T x) : v{x}, u{7} {} };
int main() { A a{1}; static_assert(std::same_as<decltype(a), A<int32_t, int64_t>>); std::println("{}", a.u); }

//--- ct-default-ctor-params.cpp
#include <algorithm>
#include <array>
#include <compare>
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
template <typename T> struct A { T v; int32_t n; A(T x, int32_t k = 9) : v{x}, n{k} {} };
int main() { A a{1.5}; A b{2.5, 3}; std::println("{} {}", a.n, b.n); }

//--- ct-default-dependent.cpp
#include <algorithm>
#include <array>
#include <compare>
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
template <typename T, typename U = T> struct A { T v; U u; A(T x) : v{x}, u{x} {} };
int main() { A a{3}; static_assert(std::same_as<decltype(a), A<int32_t, int32_t>>); std::println("{}", a.u); }

//--- ct-nothing-to-deduce.cpp
#include <algorithm>
#include <array>
#include <compare>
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
template <typename T> struct A { T v{}; };
int main() { A a; }

//--- ct-value-param.cpp
#include <algorithm>
#include <array>
#include <compare>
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
template <int32_t N> struct Tag { }; template <int32_t N> struct A { int32_t v; A(Tag<N>) : v{N} {} };
int main() { A a{Tag<6>{}}; std::println("{}", a.v); }

//--- ct-value-param-default.cpp
#include <algorithm>
#include <array>
#include <compare>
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
template <typename T, int32_t N = 3> struct A { T v; A(T x) : v{x} {} int32_t n() { return N; } };
int main() { A a{1}; std::println("{}", a.n()); }

//--- ct-std-example-array-elision.cpp
#include <algorithm>
#include <array>
#include <compare>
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
template <typename T, size_t N> struct A { T array[N]; };
int main() { A a{{1, 2, 3}}; static_assert(std::same_as<decltype(a), A<int32_t, 3>>); }

//--- ct-forwarding.cpp
#include <algorithm>
#include <array>
#include <compare>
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
template <typename T> struct A { A(T&&) { } };
int main() { int32_t n = 1; A a{n}; }

//--- ct-forwarding-rvalue.cpp
#include <algorithm>
#include <array>
#include <compare>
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
template <typename T> struct A { T v; A(T&& x) : v{x} {} };
int main() { A a{5}; std::println("{}", a.v); }

//--- ct-std-example-forward.cpp
#include <algorithm>
#include <array>
#include <compare>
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
template <typename T> struct A { int32_t w; template <typename U> A(T&&, U&&, int32_t*) : w{1} {} A(T&&, int32_t*) : w{2} {} };
int main() { int32_t i = 0; int32_t* ip = &i; A a{0, 0, ip}; static_assert(std::same_as<decltype(a), A<int32_t>>); A b{i, 0, ip}; }

//--- ct-const-ref.cpp
#include <algorithm>
#include <array>
#include <compare>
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
template <typename T> struct A { T v; A(const T& x) : v{x} {} };
int main() { const std::string s{"a"}; A a{s}; static_assert(std::same_as<decltype(a), A<std::string>>); std::println("{}", a.v); }

//--- ct-ref-and-rref.cpp
#include <algorithm>
#include <array>
#include <compare>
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
template <typename T> struct A { int32_t w; A(const T&) : w{1} {} A(T&&) : w{2} {} };
int main() { std::string s{"a"}; A a{s}; A b{std::string{"b"}}; std::println("{} {}", a.w, b.w); }

//--- ct-nonconst-ref.cpp
#include <algorithm>
#include <array>
#include <compare>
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
template <typename T> struct A { T* p; A(T& x) : p{&x} {} };
int main() { int32_t n = 1; const int32_t c = 2; A a{n}; A b{c}; static_assert(std::same_as<decltype(b), A<const int32_t>>); std::println("{} {}", *a.p, *b.p); }

//--- ct-string-literal.cpp
#include <algorithm>
#include <array>
#include <compare>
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
int main() { A a{"abc"}; std::println("{}", a.v); }

//--- ct-ctor-template.cpp
#include <algorithm>
#include <array>
#include <compare>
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
template <typename T> struct A { T v; template <typename U> A(T x, U) : v{x} {} };
int main() { A a{1, 2.5}; std::println("{}", a.v); }

//--- ct-ctor-template-vs-plain.cpp
#include <algorithm>
#include <array>
#include <compare>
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
template <typename T> struct A { int32_t w; A(T, int32_t) : w{1} {} template <typename U> A(T, U) : w{2} {} };
int main() { A a{1.5, 2}; A b{1.5, true}; std::println("{} {}", a.w, b.w); }

//--- ct-ctor-template-only-own.cpp
#include <algorithm>
#include <array>
#include <compare>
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
template <typename T> struct A { template <typename U> A(U) { } };
int main() { A a{1}; }

//--- ct-class-requires.cpp
#include <algorithm>
#include <array>
#include <compare>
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
template <typename T> concept Int = std::same_as<T, int32_t>; template <typename T> concept Fl = std::same_as<T, double>;
template <typename T> requires Int<T> struct A { T v; A(T x) : v{x} {} };
int main() { A a{1}; A b{2.5}; }

//--- ct-ctor-requires.cpp
#include <algorithm>
#include <array>
#include <compare>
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
template <typename T> struct A { T v; A(T x) requires std::same_as<T, int32_t> : v{x} {} A(T x) requires std::same_as<T, double> : v{x} {} };
int main() { A a{1}; A b{2.5}; std::println("{} {}", a.v, b.v); A c{'c'}; }

//--- ct-ctor-requires-more.cpp
#include <algorithm>
#include <array>
#include <compare>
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
template <typename T> concept Int = std::same_as<T, int32_t>; template <typename T> concept Fl = std::same_as<T, double>;
template <typename T> struct A { int32_t w; A(T) : w{1} {} A(T) requires Fl<T> : w{2} {} };
int main() { A a{1}; A b{2.5}; std::println("{} {}", a.w, b.w); }

//--- ct-deleted-ctor.cpp
#include <algorithm>
#include <array>
#include <compare>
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
template <typename T> struct A { A(T) = delete; A(T, int32_t) {} };
int main() { A a{1}; }

//--- ct-private-ctor.cpp
#include <algorithm>
#include <array>
#include <compare>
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
template <typename T> class A { A(T) {} public: A(T, int32_t) {} };
int main() { A a{1}; }

//--- ct-variadic-ctor.cpp
#include <algorithm>
#include <array>
#include <compare>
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
template <typename... Ts> struct A { size_t n; A(Ts...) : n{sizeof...(Ts)} {} };
int main() { A a{1, 2.5, true}; static_assert(std::same_as<decltype(a), A<int32_t, double, bool>>); A b{1}; std::println("{} {}", a.n, b.n); }

//--- ct-variadic-ctor-const-ref.cpp
#include <algorithm>
#include <array>
#include <compare>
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
template <typename... Ts> struct A { size_t n; A(const Ts&...) : n{sizeof...(Ts)} {} };
int main() { int32_t k = 1; A a{k, std::string{"x"}}; static_assert(std::same_as<decltype(a), A<int32_t, std::string>>); std::println("{}", a.n); }

//--- ct-variadic-ctor-head.cpp
#include <algorithm>
#include <array>
#include <compare>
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
template <typename T, typename... Ts> struct A { size_t n; A(T, Ts...) : n{sizeof...(Ts)} {} };
int main() { A a{1, 2.5, true}; A b{1}; static_assert(std::same_as<decltype(b), A<int32_t>>); std::println("{} {}", a.n, b.n); }

//--- ct-variadic-ctor-empty.cpp
#include <algorithm>
#include <array>
#include <compare>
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
template <typename... Ts> struct A { size_t n; A(Ts...) : n{sizeof...(Ts)} {} };
int main() { A a{}; A b; static_assert(std::same_as<decltype(a), A<>>); std::println("{} {}", a.n, b.n); }

//--- ct-variadic-ctor-forward.cpp
#include <algorithm>
#include <array>
#include <compare>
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
template <typename T> struct A { T v; template <typename... Us> A(T x, Us&&... us) : v{x} {} };
int main() { A a{1, 2.5, true}; std::println("{}", a.v); }

//--- ct-variadic-tuple.cpp
#include <algorithm>
#include <array>
#include <compare>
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
int main() { std::tuple t{1, 2.5, true}; std::tuple u{1}; static_assert(std::same_as<decltype(t), std::tuple<int32_t, double, bool>>); std::println("{} {}", std::get<1>(t), std::get<0>(u)); }

//--- ct-pack-values.cpp
#include <algorithm>
#include <array>
#include <compare>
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
template <int32_t... Is> struct Seq { }; template <int32_t... Is> struct A { int32_t n; A(Seq<Is...>) : n{(0 + ... + Is)} {} };
int main() { A a{Seq<1, 2, 3>{}}; std::println("{}", a.n); }

//--- ct-pair.cpp
#include <algorithm>
#include <array>
#include <compare>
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
int main() { std::pair p{1, 2.5}; std::pair q{p}; static_assert(std::same_as<decltype(q), std::pair<int32_t, double>>); std::println("{}", q.second); }

//--- ct-vector-list.cpp
#include <algorithm>
#include <array>
#include <compare>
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
int main() { std::vector v = {1, 2, 3}; static_assert(std::same_as<decltype(v), std::vector<int32_t>>); std::println("{}", v.size()); }

//--- ct-vector-braces.cpp
#include <algorithm>
#include <array>
#include <compare>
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
int main() { std::vector v{1, 2, 3}; std::println("{}", v.size()); }

//--- ct-vector-copy.cpp
#include <algorithm>
#include <array>
#include <compare>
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
int main() { std::vector v = {1, 2, 3}; std::vector w = v; auto x = std::vector(v); static_assert(std::same_as<decltype(x), std::vector<int32_t>>); std::println("{} {}", w.size(), x.size()); }

//--- ct-vector-iterators.cpp
#include <algorithm>
#include <array>
#include <compare>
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
int main() { std::vector v = {1, 2, 3}; auto w = std::vector(v.begin(), v.end()); static_assert(std::same_as<decltype(w), std::vector<int32_t>>); std::println("{}", w.size()); }

//--- ct-vector-count.cpp
#include <algorithm>
#include <array>
#include <compare>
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
int main() { auto v = std::vector(3, 1.5); static_assert(std::same_as<decltype(v), std::vector<double>>); std::println("{}", v.size()); }

//--- ct-initializer-list.cpp
#include <algorithm>
#include <array>
#include <compare>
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
int main() { std::initializer_list l = {1, 2}; static_assert(std::same_as<decltype(l), std::initializer_list<int32_t>>); std::println("{}", l.size()); }

//--- ct-initializer-list-braces.cpp
#include <algorithm>
#include <array>
#include <compare>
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
int main() { std::initializer_list l{1, 2}; std::println("{}", l.size()); }

//--- ct-list-ctor-preferred.cpp
#include <algorithm>
#include <array>
#include <compare>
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
template <typename T> struct A { int32_t w; A(std::initializer_list<T>) : w{1} {} A(T, T) : w{2} {} };
int main() { A a = {1, 2}; A b{1, 2}; std::println("{} {}", a.w, b.w); }

//--- ct-list-one-instance.cpp
#include <algorithm>
#include <array>
#include <compare>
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
int main() { std::vector v = {1, 2}; std::vector w = {v, v}; static_assert(std::same_as<decltype(w), std::vector<std::vector<int32_t>>>); std::println("{}", w.size()); }

//--- ct-list-mixed.cpp
#include <algorithm>
#include <array>
#include <compare>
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
int main() { std::vector v = {1, 2.5}; }

//--- ct-span.cpp
#include <algorithm>
#include <array>
#include <compare>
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
int main() { std::array<int32_t, 3> a = {1, 2, 3}; std::span s{a}; std::println("{}", s.size()); }

//--- ct-unique-ptr.cpp
#include <algorithm>
#include <array>
#include <compare>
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
int main() { int32_t* p = nullptr; std::unique_ptr u{p}; }

//--- ct-optional.cpp
#include <algorithm>
#include <array>
#include <compare>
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
int main() { std::optional o{5}; std::optional p = o; static_assert(std::same_as<decltype(p), std::optional<int32_t>>); std::println("{}", *p); }

//--- ct-optional-copy-init.cpp
#include <algorithm>
#include <array>
#include <compare>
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
int main() { std::optional o = 5; std::println("{}", *o); }

//--- ct-function.cpp
#include <algorithm>
#include <array>
#include <compare>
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
int32_t f(int32_t n) { return n; }
int main() { std::function g = f; std::println("{}", g(2)); }

//--- ct-function-lambda.cpp
#include <algorithm>
#include <array>
#include <compare>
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
int main() { std::function g = [](int32_t n) { return n + 1; }; std::println("{}", g(2)); }

//--- ct-overloaded.cpp
#include <algorithm>
#include <array>
#include <compare>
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
template <typename... Ts> struct over : Ts... { using Ts::operator()...; };
int main() { over o{[](int32_t) { return 1; }, [](double) { return 2; }}; std::println("{} {}", o(1), o(1.5)); }

//--- ct-lambda-member.cpp
#include <algorithm>
#include <array>
#include <compare>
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
template <typename F> struct Defer { F f; Defer(F g) : f{g} {} ~Defer() { f(); } };
int main() { Defer d{[] { std::println("bye"); }}; std::println("hi"); }

//--- ct-alias-template.cpp
#include <algorithm>
#include <array>
#include <compare>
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
template <typename T> struct A { T v; A(T x) : v{x} {} }; template <typename T> using B = A<T>;
int main() { B b{3}; static_assert(std::same_as<decltype(b), A<int32_t>>); std::println("{}", b.v); }

//--- ct-alias-template-partial.cpp
#include <algorithm>
#include <array>
#include <compare>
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
template <typename T, typename U> struct A { T t; U u; A(T x, U y) : t{x}, u{y} {} }; template <typename T> using B = A<T, bool>;
int main() { B b{3, true}; static_assert(std::same_as<decltype(b), A<int32_t, bool>>); std::println("{}", b.t); }

//--- ct-guide.cpp
#include <algorithm>
#include <array>
#include <compare>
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
template <typename T> struct A { T v; A(T x) : v{x} {} }; A(bool) -> A<int32_t>;
int main() { A a{true}; std::println("{}", a.v); }

//--- ct-guide-aggregate.cpp
#include <algorithm>
#include <array>
#include <compare>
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
template <typename T> struct A { T v; }; template <typename T> A(T) -> A<T>;
int main() { A a{1}; std::println("{}", a.v); }

//--- ct-functional-cast.cpp
#include <algorithm>
#include <array>
#include <compare>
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
template <typename T> struct A { T v; A(T x) : v{x} {} int32_t twice() { return v * 2; } };
int main() { std::println("{} {}", A(3).twice(), A{4}.twice()); }

//--- ct-return.cpp
#include <algorithm>
#include <array>
#include <compare>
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
template <typename T> struct A { T v; A(T x) : v{x} {} }; auto f(int32_t n) { return A(n); }
int main() { std::println("{}", f(2).v); }

//--- ct-param-not-allowed.cpp
#include <algorithm>
#include <array>
#include <compare>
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
template <typename T> struct A { T v; }; int32_t f(A a) { return 1; }
int main() { }

//--- ct-member-not-allowed.cpp
#include <algorithm>
#include <array>
#include <compare>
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
template <typename T> struct A { T v; }; struct B { A a{1}; };
int main() { }

//--- ct-pointer-not-allowed.cpp
#include <algorithm>
#include <array>
#include <compare>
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
template <typename T> struct A { T v; };
int main() { A<int32_t> a{1}; A* p = &a; }

//--- ct-const-var.cpp
#include <algorithm>
#include <array>
#include <compare>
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
int main() { const A a{1}; constexpr int32_t k = 2; static_assert(std::same_as<decltype(a), const A<int32_t>>); std::println("{}", a.v); }

//--- ct-static-global.cpp
#include <algorithm>
#include <array>
#include <compare>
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
template <typename T> struct A { T v; constexpr A(T x) : v{x} {} };
constexpr A g{5}; static_assert(std::same_as<decltype(g), const A<int32_t>>);
int main() { static A s{6}; std::println("{} {}", g.v, s.v); }

//--- ct-multi-declarators.cpp
#include <algorithm>
#include <array>
#include <compare>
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
int main() { A a{1}; A b{2}; std::println("{} {}", a.v, b.v); }

//--- ct-multi-declarators-differ.cpp
#include <algorithm>
#include <array>
#include <compare>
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
int main() { A a{1}; a = A{2.5}; }

//--- ct-inside-class.cpp
#include <algorithm>
#include <array>
#include <compare>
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
template <typename T> struct A { T v; A(T x) : v{x} {} A same() { return A(v); } auto other() { return A<double>(2.5); } };
int main() { A a{1}; std::println("{} {}", a.same().v, a.other().v); }

//--- ct-new.cpp
#include <algorithm>
#include <array>
#include <compare>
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
int main() { auto p = new A(5); std::println("{}", p->v); delete p; }

//--- ct-partial-spec-ignored.cpp
#include <algorithm>
#include <array>
#include <compare>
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
template <typename T> struct A { int32_t w; A(T) : w{1} {} }; template <typename T> struct A<T*> { int32_t w; A(T*) : w{2} {} };
int main() { int32_t n = 0; A a{&n}; static_assert(std::same_as<decltype(a), A<int32_t*>>); std::println("{}", a.w); }

//--- ct-spec-ctor-ignored.cpp
#include <algorithm>
#include <array>
#include <compare>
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
template <typename T> struct A { A(T) {} }; template <> struct A<bool> { A(int32_t, int32_t) {} };
int main() { A a{1, 2}; }

//--- ct-member-class-type.cpp
#include <algorithm>
#include <array>
#include <compare>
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
template <typename T> struct A { struct In { T v; }; A(In) {} };
int main() { A<int32_t>::In i{1}; A a{i}; }

//--- ct-nested-template.cpp
#include <algorithm>
#include <array>
#include <compare>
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
template <typename T> struct A { T v; A(T x) : v{x} {} }; template <typename T> struct W { A<T> a; W(A<T> x) : a{x} {} };
int main() { W w{A(3)}; static_assert(std::same_as<decltype(w), W<int32_t>>); std::println("{}", w.a.v); }

//--- ct-in-template.cpp
#include <algorithm>
#include <array>
#include <compare>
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
template <typename T> auto wrap(T x) { return A{x}; }
int main() { auto w = wrap(wrap(1)); static_assert(std::same_as<decltype(w), A<int32_t>>); }

//--- ct-range.cpp
#include <algorithm>
#include <array>
#include <compare>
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
int main() { std::vector<int32_t> v = {1, 2}; for (int32_t n : v) { A a{n}; std::println("{}", a.v); } }

//--- ct-function-arg.cpp
#include <algorithm>
#include <array>
#include <compare>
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
template <typename T> struct A { T v; A(T x) : v{x} {} }; int32_t g(const A<int32_t>& a) { return a.v; }
int main() { std::println("{}", g(A(7))); }

//--- ct-structured.cpp
#include <algorithm>
#include <array>
#include <compare>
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
template <typename T, typename U> struct P { T a; U b; };
int main() { auto [x, y] = P{1, 2.5}; std::println("{} {}", x, y); }

//--- ct-implicit-only-copy-init.cpp
#include <algorithm>
#include <array>
#include <compare>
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
template <typename T> struct A { int32_t w; A(T) : w{1} {} explicit A(T*) : w{2} {} };
int main() { int32_t n = 0; A a = 1; std::println("{}", a.w); A b{&n}; std::println("{}", b.w); }

//--- ct-explicit-chosen-copy-init.cpp
#include <algorithm>
#include <array>
#include <compare>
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
template <typename T> struct A { int32_t w; A(T) : w{1} {} explicit A(T*) : w{2} {} };
int main() { int32_t n = 0; A a = &n; std::println("{} {}", a.w, std::same_as<decltype(a), A<int32_t*>>); }

//--- ct-overloaded-arg.cpp
#include <algorithm>
#include <array>
#include <compare>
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
using Fi = int32_t (*)(int32_t);
int32_t f(int32_t) { return 1; } int32_t f(double) { return 2; } template <typename T> struct A { T v; int32_t r; A(T x, Fi g) : v{x}, r{g(0)} {} };
int main() { A a{1, f}; std::println("{}", a.r); }

//--- ct-braces-arg.cpp
#include <algorithm>
#include <array>
#include <compare>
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
struct K { int32_t a; int32_t b; }; template <typename T> struct A { T v; int32_t r; A(T x, K k) : v{x}, r{k.a + k.b} {} };
int main() { A a{1, {2, 3}}; std::println("{}", a.r); }

//--- ct-inherited-ctors.cpp
#include <algorithm>
#include <array>
#include <compare>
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
template <typename T> struct B { T v; B(T x) : v{x} {} }; template <typename T> struct D : B<T> { using B<T>::B; };
int main() { D d{1}; }

//--- ct-local-hides.cpp
#include <algorithm>
#include <array>
#include <compare>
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
int main() { int32_t A = 3; std::println("{}", A); }

//--- ct-member-type-param.cpp
#include <algorithm>
#include <array>
#include <compare>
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
template <typename T> struct A { using value_type = T; value_type v; A(T x, value_type y) : v{y} {} };
int main() { A a{1, 2}; std::println("{}", a.v); }

//--- ct-class-pack-and-more.cpp
#include <algorithm>
#include <array>
#include <compare>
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
template <typename T, typename... R> struct A { int32_t n; A(T, R...) : n{int32_t(sizeof...(R))} {} };
int main() { A a{1, 2.5, 'c'}; A b{1}; static_assert(std::same_as<decltype(a), A<int32_t, double, char>>); std::println("{} {}", a.n, b.n); }

//--- ct-copy-over-forward.cpp
#include <algorithm>
#include <array>
#include <compare>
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
template <typename T> struct A { T v; A(const A&) = default; A(A&&) = default; A(T x) : v{x} {} };
int main() { A a{1}; A b{a}; A c{std::move(a)}; std::println("{}", c.v); }

//--- ct-injected-pointer.cpp
#include <algorithm>
#include <array>
#include <compare>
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
template <typename T> struct A { T v; A(A<T>* p) : v{p->v} {} A(T x) : v{x} {} };
int main() { A a{1}; A b{&a}; std::println("{}", std::same_as<decltype(b), A<int32_t>>); }

//--- ct-injected-in-static.cpp
#include <algorithm>
#include <array>
#include <compare>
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
template <typename T> struct A { T v; static A make(T x) { A r{x}; return r; } A() : v{} {} A(T x) : v{x} {} };
int main() { auto a = A<int32_t>::make(3); std::println("{}", a.v); }

//--- ct-ctor-over-ctor-template.cpp
#include <algorithm>
#include <array>
#include <compare>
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
template <typename T> struct A { int32_t w; A(T, int32_t) : w{1} {} template <typename U> A(T, U) : w{2} {} };
int main() { A a{1, 2}; A b{1, 2.5}; std::println("{} {}", a.w, b.w); }

//--- ct-own-params-unknown.cpp
#include <algorithm>
#include <array>
#include <compare>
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
template <typename T, typename U> struct A { T t; U u; template <typename X, typename Y> A(std::pair<X, Y> p) requires std::same_as<X, T> && std::same_as<Y, U> : t{p.first}, u{p.second} {} };
int main() { A a{std::pair{1, 2}}; }

//--- ct-class-pack.cpp
#include <algorithm>
#include <array>
#include <compare>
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
template <typename... Ts> struct A { int32_t n; A(Ts... xs) : n{int32_t(sizeof...(Ts))} {} };
int main() { A a{1, 2.5}; A b{a}; A c{a, a}; A d{}; std::println("{} {} {} {}", a.n, b.n, c.n, d.n); }

//--- ct-overload-set.cpp
#include <algorithm>
#include <array>
#include <compare>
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
template <typename... Ts> struct O : Ts... { using Ts::operator()...; };
int main() { O o{[](int32_t x) { return 1; }, [](double x) { return 2; }}; std::println("{} {}", o(1), o(1.5)); }

//--- ct-in-expression.cpp
#include <algorithm>
#include <array>
#include <compare>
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
template <typename T> struct A { T v; A(T x) : v{x} {} friend bool operator==(const A& a, const A& b) { return a.v == b.v; } };
int main() { std::println("{}", A{1} == A{1}); }

//--- ct-union.cpp
#include <algorithm>
#include <array>
#include <compare>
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
template <typename T> union U { T a; int64_t b; };
int main() { U u{.a = 1.5}; static_assert(std::same_as<decltype(u), U<double>>); }

//--- ct-nested-array.cpp
#include <algorithm>
#include <array>
#include <compare>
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
template <typename T, size_t N> struct A { std::array<T, N> d; };
int main() { A a{std::array{1, 2, 3}}; static_assert(std::same_as<decltype(a), A<int32_t, 3>>); }

//--- ct-elided.cpp
#include <algorithm>
#include <array>
#include <compare>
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
template <typename T> struct A { T v; A(T x) : v{x} {} ~A() { std::println("~"); } A(const A& o) : v{o.v} { std::println("copy"); } A(A&& o) : v{o.v} { std::println("move"); } };
A<int32_t> mk() { return A<int32_t>{1}; }
int main() { A a = mk(); A b{mk()}; }

//--- ct-list-of-members.cpp
#include <algorithm>
#include <array>
#include <compare>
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
template <typename T> struct P { T a; };
int main() { P<int32_t> a = {1}; P b = {a}; static_assert(std::same_as<decltype(b), P<int32_t>>); }
