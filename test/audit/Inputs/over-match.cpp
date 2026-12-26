// The C++ twins of test/audit/over-match.kn, for utils/audit.py --cxx.

//--- call-ordinary.cpp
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
int32_t f(int32_t) { return 1; } int32_t f(double) { return 2; } int32_t f(std::string_view) { return 3; }
int main() { std::println("{} {} {}", f(1), f(1.5), f("x")); }

//--- call-parenthesized.cpp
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
int32_t f(int32_t) { return 1; } int32_t f(double) { return 2; }
int main() { std::println("{} {}", (f)(1), ((f))(1.5)); }

//--- call-addressed.cpp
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
int32_t f(int32_t) { return 1; } int32_t f(double) { return 2; }
int main() { std::println("{} {}", (&f)(1), (&f)(1.5)); }

//--- call-addressed-single.cpp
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
int32_t f(int32_t) { return 1; }
int main() { std::println("{} {}", (&f)(1), (*f)(2)); }

//--- call-conditional.cpp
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
int32_t f(int32_t) { return 1; } int32_t g(int32_t) { return 2; }
int main() { bool b = true; std::println("{} {}", (b ? f : g)(1), (b ? g : f)(1)); }

//--- call-hidden-by-block.cpp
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
int32_t f(int32_t) { return 1; }
int main() { auto f = [](double) { return 2; }; std::println("{}", f(1.0)); }

//--- call-member-hides-function.cpp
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
int32_t f(const char*) { return 1; }
struct S { int32_t f(int32_t) { return 2; } int32_t g() { return f("x"); } };
int main() { S s; std::println("{}", s.g()); }

//--- call-member-implicit-this-const.cpp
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
struct S { int32_t f() { return 1; } int32_t f() const { return 2; } int32_t g() { return f(); } int32_t h() const { return f(); } };
int main() { S s; std::println("{} {}", s.g(), s.h()); }

//--- call-static-and-not.cpp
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
struct S { static int32_t f(int32_t) { return 1; } int32_t f(double) { return 2; } };
int main() { S s; std::println("{} {} {}", s.f(1), s.f(1.0), S::f(1)); }

//--- call-static-ambiguous-object.cpp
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
struct S { static int32_t f(S&, int32_t) { return 1; } int32_t f(const S&, int32_t) const { return 2; } };
int main() { S s; std::println("{}", s.f(s, 1)); }

//--- obj-call.cpp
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
struct S { int32_t operator()(int32_t) { return 1; } int32_t operator()(int32_t) const { return 2; } int32_t operator()(double) const { return 3; } };
int main() { S s; const S c; std::println("{} {} {}", s(1), c(1), s(1.5)); }

//--- obj-surrogate.cpp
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
using F = int32_t(*)(int32_t);
int32_t f(int32_t x) { return x + 1; }
struct S { operator F() const { return f; } };
int main() { S s; std::println("{}", s(1)); }

//--- obj-surrogate-explicit.cpp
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
using F = int32_t(*)(int32_t);
int32_t f(int32_t x) { return x + 1; }
struct S { operator F() const { return f; } };
int main() { S s; std::println("{}", F(s)(1)); }

//--- obj-surrogate-and-operator.cpp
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
using F = int32_t(*)(double);
int32_t f(double x) { return 9; }
struct S { operator F() const { return f; } int32_t operator()(int32_t) const { return 1; } };
int main() { S s; std::println("{}", s(1)); }

//--- obj-lambda-captureless.cpp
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
int main() { auto l = [](int32_t a) { return a; }; std::println("{}", l(3)); }

//--- viable-defaults.cpp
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
int32_t f(int32_t) { return 1; } int32_t f(double, int32_t = 0) { return 2; }
int main() { std::println("{} {} {}", f(1), f(1.0), f(1.0, 2)); }

//--- viable-defaults-ambiguous.cpp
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
int32_t f(int32_t) { return 1; } int32_t f(int32_t, int32_t = 0) { return 2; }
int main() { std::println("{}", f(1)); }

//--- viable-constraint.cpp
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
template <typename T> int32_t f(T) requires (sizeof(T) == 4) { return 1; } template <typename T> int32_t f(T) requires (sizeof(T) == 8) { return 2; }
int main() { std::println("{} {}", f(1), f(1.0)); }

//--- viable-nonconst-ref-temporary.cpp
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
int32_t f(int32_t&) { return 1; } int32_t f(double) { return 2; }
int main() { double d = 1.0; std::println("{}", f(d)); }

//--- viable-nonconst-ref-literal.cpp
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
struct T {}; int32_t f(T&) { return 1; } int32_t f(const T&) { return 2; }
int main() { T t; std::println("{} {}", f(t), f(T{})); }

//--- best-each-argument.cpp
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
int32_t f(int32_t, double) { return 1; } int32_t f(double, int32_t) { return 2; }
int main() { int32_t i = 1; std::println("{}", f(i, i)); }

//--- best-one-better.cpp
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
int32_t f(int32_t, int64_t) { return 1; } int32_t f(int64_t, int64_t) { return 2; }
int main() { int32_t i = 1; std::println("{}", f(i, i)); }

//--- best-not-template.cpp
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
int32_t f(int32_t) { return 1; } template <typename T> int32_t f(T) { return 2; }
int main() { std::println("{} {} {}", f(1), f(1.0), f<>(1)); }

//--- best-template-better-conversion.cpp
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
int32_t f(int64_t) { return 1; } template <typename T> int32_t f(T) { return 2; }
int main() { int32_t i = 1; std::println("{}", f(i)); }

//--- best-more-specialized.cpp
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
template <typename T> int32_t f(T) { return 1; } template <typename T> int32_t f(T*) { return 2; } template <typename T> int32_t f(const T*) { return 3; }
int main() { int32_t i = 1; const int32_t c = 2; std::println("{} {} {}", f(i), f(&i), f(&c)); }

//--- best-more-constrained.cpp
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
template <typename T> concept A = sizeof(T) >= 1; template <typename T> concept B = A<T> && sizeof(T) >= 8;
template <A T> int32_t f(T) { return 1; } template <B T> int32_t f(T) { return 2; }
int main() { std::println("{} {}", f(1), f(1.0)); }

//--- best-more-constrained-member.cpp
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
template <typename T> concept A = sizeof(T) >= 1; template <typename T> concept B = A<T> && sizeof(T) >= 8;
template <typename T> struct S { int32_t f() requires A<T> { return 1; } int32_t f() requires B<T> { return 2; } int32_t f() { return 0; } };
int main() { S<int32_t> a; S<double> b; std::println("{} {}", a.f(), b.f()); }

//--- best-constrained-unordered.cpp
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
template <typename T> concept A = sizeof(T) >= 1; template <typename T> concept B = sizeof(T) >= 2;
template <A T> int32_t f(T) { return 1; } template <B T> int32_t f(T) { return 2; }
int main() { std::println("{}", f(1)); }

//--- best-constrained-different-params.cpp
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
template <typename T> concept A = sizeof(T) >= 1;
template <A T> int32_t f(T, int32_t) { return 1; } template <typename T> int32_t f(T, T) { return 2; }
int main() { std::println("{}", f(1, 2)); }

//--- best-ambiguous-base-pointers.cpp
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
struct A {}; struct B : A {}; struct C : B {};
int32_t f(A*) { return 1; } int32_t f(B*) { return 2; } int32_t f(const void*) { return 3; }
int main() { C c; std::println("{}", f(&c)); }

//--- best-user-conversion-result.cpp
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
struct A { operator int32_t() const { return 1; } operator double() const { return 2.0; } };
int main() { A a; int32_t i = a; double d = a; std::println("{} {}", i, d); }

//--- best-user-conversion-result-2.cpp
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
struct A { operator int32_t() const { return 1; } operator double() const { return 2.0; } };
int main() { A a; int64_t i = a; std::println("{}", i); }

//--- ics-ambiguous-is-user.cpp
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
struct A { A() {} A(B&) {} }; struct B { operator A() { return A(); } };
int32_t f(A) { return 1; }
int main() { B b; std::println("{}", f(b)); }

//--- ics-ambiguous-and-exact.cpp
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
struct A {}; struct B { B() {} B(const A&) {} }; struct C { C(const A&) {} };
int32_t f(B) { return 1; } int32_t f(C) { return 2; } int32_t f(A) { return 3; }
int main() { A a; std::println("{}", f(a)); }

//--- ics-user-conversions-ambiguous.cpp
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
struct A {}; struct B { B(const A&) {} }; struct C { C(const A&) {} };
int32_t f(B) { return 1; } int32_t f(C) { return 2; }
int main() { A a; std::println("{}", f(a)); }

//--- ics-standard-over-user.cpp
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
struct A { A(int32_t) {} }; int32_t f(A) { return 1; } int32_t f(int64_t) { return 2; }
int main() { int32_t i = 1; std::println("{}", f(i)); }

//--- ics-user-over-ellipsis.cpp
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
struct A { A(int32_t) {} }; int32_t f(A) { return 1; }
int main() { std::println("{}", f(3)); }

//--- ics-base-by-value-is-conversion.cpp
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
struct A {}; struct B : A {}; int32_t f(const A&) { return 1; } int32_t f(const B&) { return 2; }
int main() { B b; std::println("{}", f(b)); }

//--- ics-same-user-conversion-second.cpp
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
struct A { operator int32_t() const { return 1; } };
int32_t f(int32_t) { return 1; } int32_t f(int64_t) { return 2; }
int main() { A a; std::println("{}", f(a)); }

//--- ics-same-user-conversion-second-ref.cpp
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
struct A { operator int32_t() const { return 1; } };
int32_t f(const int64_t&) { return 1; } int32_t f(const int32_t&) { return 2; }
int main() { A a; std::println("{}", f(a)); }

//--- ics-same-user-conversion-rvalue-ref.cpp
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
struct A { operator int32_t() const { return 1; } };
int32_t f(const int32_t&) { return 1; } int32_t f(int32_t&&) { return 2; }
int main() { A a; std::println("{}", f(a)); }

//--- ics-one-constructor-two-classes-base.cpp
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
struct T {}; struct A { A() {} A(const T&) {} }; struct B : A { B(const T&) {} };
int32_t f(const A&) { return 1; } int32_t f(const B&) { return 2; }
int main() { T t; std::println("{}", f(t)); }

//--- ics-user-conversion-to-derived.cpp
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
struct A {}; struct B : A {}; struct C { operator B() const { return B{}; } };
int32_t f(const A&) { return 1; }
int main() { C c; std::println("{}", f(c)); }

//--- ics-user-conversion-to-derived-ref.cpp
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
struct A { int32_t x; }; struct B : A {}; constinit B g{}; struct C { operator B&() const { return g; } };
int32_t f(A& a) { return a.x; }
int main() { g.x = 4; C c; std::println("{}", f(c)); }

//--- rank-ref-kinds.cpp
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
struct T {}; int32_t f(T&) { return 1; } int32_t f(const T&) { return 2; } int32_t f(T&&) { return 3; } int32_t f(const T&&) { return 4; }
int main() { T t; const T c; std::println("{} {} {} {}", f(t), f(c), f(T{}), f(std::move(c))); }

//--- rank-value-and-ref.cpp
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
struct T {}; int32_t f(T) { return 1; } int32_t f(const T&) { return 2; }
int main() { T t; std::println("{}", f(t)); }

//--- rank-value-and-rvalue-ref.cpp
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
int32_t f(int32_t) { return 1; } int32_t f(int32_t&&) { return 2; }
int main() { int32_t i = 0; std::println("{}", f(i)); }

//--- rank-value-and-rvalue-ref-2.cpp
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
int32_t f(int32_t) { return 1; } int32_t f(int32_t&&) { return 2; }
int main() { std::println("{}", f(3)); }

//--- rank-pointer-const.cpp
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
int32_t f(int32_t*) { return 1; } int32_t f(const int32_t*) { return 2; }
int main() { int32_t i = 0; const int32_t c = 0; std::println("{} {}", f(&i), f(&c)); }

//--- rank-pointer-pointer-const.cpp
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
int32_t f(int32_t* const*) { return 1; } int32_t f(const int32_t* const*) { return 2; }
int main() { int32_t i = 0; int32_t* p = &i; std::println("{}", f(&p)); }

//--- rank-nullptr.cpp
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
int32_t f(int32_t*) { return 1; } int32_t f(nullptr_t) { return 2; }
int main() { std::println("{}", f(nullptr)); }

//--- rank-nullptr-two-pointers.cpp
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
int32_t f(int32_t*) { return 1; } int32_t f(double*) { return 2; }
int main() { std::println("{}", f(nullptr)); }

//--- rank-pointer-const-ref.cpp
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
int32_t f(int32_t* const&) { return 1; } int32_t f(const int32_t* const&) { return 2; }
int main() { int32_t i = 0; int32_t* p = &i; std::println("{}", f(p)); }

//--- rank-pointer-const-ref-one.cpp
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
int32_t f(const int32_t* const&) { return 2; }
int main() { int32_t i = 0; int32_t* p = &i; std::println("{} {}", f(p), f(&i)); }

//--- rank-void-pointer.cpp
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
struct A {}; int32_t f(void*) { return 1; } int32_t f(const void*) { return 2; }
int main() { A a; const A c; std::println("{} {}", f(&a), f(&c)); }

//--- rank-base-of-pointer-const.cpp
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
struct A {}; struct B : A {}; int32_t f(const A*) { return 1; } int32_t f(A*) { return 2; }
int main() { B b; std::println("{}", f(&b)); }

//--- rank-member-ref-qualifiers.cpp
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
struct S { int32_t f() & { return 1; } int32_t f() const& { return 2; } int32_t f() && { return 3; } int32_t f() const&& { return 4; } };
int main() { S s; const S c; std::println("{} {} {} {}", s.f(), c.f(), S{}.f(), std::move(c).f()); }

//--- rank-widening-choice.cpp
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
int32_t f(int64_t) { return 1; } int32_t f(double) { return 2; }
int main() { int32_t i = 1; std::println("{}", f(i)); }

//--- rank-widening-nearest.cpp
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
int32_t f(int32_t) { return 1; } int32_t f(int64_t) { return 2; }
int main() { int8_t i = 1; std::println("{}", f(i)); }

//--- rank-enum.cpp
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
enum class E { A }; int32_t f(E) { return 1; } int32_t f(int32_t) { return 2; }
int main() { std::println("{} {}", f(E::A), f(0)); }

//--- rank-string-literal.cpp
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
int32_t f(const char*) { return 1; } int32_t f(std::string_view) { return 2; }
int main() { std::println("{}", f("x")); }

//--- rank-string-and-view.cpp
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
int32_t f(const std::string&) { return 1; } int32_t f(std::string_view) { return 2; }
int main() { std::println("{}", f("x")); }

//--- rank-function-name.cpp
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
int32_t g(int32_t x) { return x; }
using P = int32_t(*)(int32_t); using Q = double(*)(double); int32_t f(P p) { return 1; } int32_t f(Q p) { return 2; }
int main() { std::println("{}", f(g)); }

//--- rank-overloaded-function-name.cpp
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
int32_t g(int32_t x) { return x; } char g(char x) { return x; }
using P = int32_t(*)(int32_t); using Q = double(*)(double); int32_t f(P p) { return 1; } int32_t f(Q p) { return 2; }
int main() { std::println("{}", f(g)); }

//--- rank-template-array.cpp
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
template <typename T, size_t N> size_t f(const std::array<T, N>&) { return N; } template <typename T> size_t f(const T&) { return 0; }
int main() { std::array<int32_t, 3> a{}; std::println("{} {}", f(a), f(1)); }

//--- rank-template-forwarding.cpp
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
template <typename T> int32_t f(T&&) { return 1; } template <typename T> int32_t f(const T&) { return 2; }
int main() { int32_t i = 0; const int32_t c = 0; std::println("{} {} {}", f(i), f(c), f(1)); }

//--- rank-template-value-ref.cpp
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
template <typename T> int32_t f(T) { return 1; } template <typename T> int32_t f(T&) { return 2; }
int main() { int32_t i = 0; std::println("{}", f(i)); }

//--- deleted-chosen.cpp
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
int32_t f(int32_t) { return 1; } int32_t f(double) = delete;
int main() { std::println("{}", f(1)); std::println("{}", f(1.0)); }

//--- private-chosen.cpp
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
struct S { int32_t f(int32_t) { return 1; } private: int32_t f(double) { return 2; } };
int main() { S s; std::println("{}", s.f(1)); std::println("{}", s.f(1.0)); }

//--- narrow-argument.cpp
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
int32_t f(int32_t) { return 1; } int32_t f(const char*) { return 2; }
int main() { int64_t x = 1; std::println("{}", f(x)); }

//--- op-reversed-equal-member.cpp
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
struct N { int32_t v; N(int32_t v) : v{v} {} bool operator==(const N& o) const { return v == o.v; } };
int main() { N n{4}; std::println("{} {} {} {}", 4 == n, n == 4, 5 != n, n != 5); }

//--- op-reversed-equal-other-type.cpp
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
struct N { int32_t v; bool operator==(int32_t o) const { return v == o; } };
int main() { N n{4}; std::println("{} {} {}", 4 == n, n == 4, 4 != n); }

//--- op-reversed-equal-free.cpp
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
struct A { int32_t v; }; struct B { int32_t v; };
bool operator==(const A& a, const B& b) { return a.v == b.v; }
int main() { A a{1}; B b{1}; std::println("{} {} {} {}", a == b, b == a, a != b, b != a); }

//--- op-reversed-order-member.cpp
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
struct N { int32_t v; std::strong_ordering operator<=>(int32_t o) const { return v <=> o; } };
int main() { N n{4}; std::println("{} {} {} {} {}", 3 < n, 4 <= n, 5 > n, 4 >= n, n < 5); std::println("{} {}", std::is_lt(3 <=> n), std::is_gt(3 <=> n)); }

//--- op-reversed-order-partial.cpp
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
struct N { double v; std::partial_ordering operator<=>(double o) const { return v <=> o; } };
int main() { double z = 0.0; N n{z / z}; N m{1.0}; std::println("{} {} {} {}", 3.0 < n, 3.0 >= n, 3.0 > m, 0.5 > m); std::println("{} {} {}", std::is_lt(0.5 <=> m), std::is_gt(0.5 <=> m), std::is_neq(0.5 <=> n)); }

//--- op-written-better-than-reversed.cpp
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
struct A { int32_t v; }; struct B { int32_t v; };
bool operator==(const A& a, const B& b) { std::println("ab"); return true; }
bool operator==(const B& b, const A& a) { std::println("ba"); return true; }
int main() { A a{1}; B b{1}; bool x = a == b; bool y = b == a; bool z = a != b; bool w = b != a; }

//--- op-reversed-better-conversion.cpp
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
struct S { S(const char*) {} S(int32_t) {} };
bool operator==(const S&, const S&) { std::println("ss"); return true; }
bool operator==(const S&, int32_t) { std::println("si"); return true; }
int main() { S s{1}; bool a = 3 == s; bool b = s == 3; }

//--- op-reversed-nonconst-member.cpp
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
struct A { int32_t v; bool operator==(const A& o) { std::println("{} {}", v, o.v); return v == o.v; } };
int main() { A a{1}; A b{2}; bool x = a == b; bool y = b == a; }

//--- op-reversed-derived.cpp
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
struct A { int32_t v; bool operator==(const A& o) const { std::println("{} {}", v, o.v); return v == o.v; } };
struct B : A { };
int main() { A a{1}; B b{}; b.v = 2; bool x = a == b; bool y = b == a; }

//--- op-reversed-derived-member.cpp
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
struct A { int32_t v; };
struct B : A { bool operator==(const A& o) const { std::println("{} {}", v, o.v); return v == o.v; } };
int main() { A a{1}; B b{}; b.v = 2; bool x = a == b; bool y = b == a; }

//--- op-reversed-derived-both.cpp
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
struct A { int32_t v; bool operator==(const A& o) const { std::println("A {} {}", v, o.v); return v == o.v; } };
struct B : A { bool operator==(const A& o) const { std::println("B {} {}", v, o.v); return v == o.v; } };
int main() { A a{1}; B b{}; b.v = 2; bool x = a == b; bool y = b == a; }

//--- op-reversed-template.cpp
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
template <typename T> struct W { T v; }; template <typename T> bool operator==(const W<T>& w, const T& t) { return w.v == t; }
int main() { W<int32_t> w{3}; std::println("{} {}", w == 3, 3 == w); }

//--- op-reversed-friend.cpp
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
struct W { int32_t v; friend bool operator==(const W& w, int32_t t) { return w.v == t; } };
int main() { W w{3}; std::println("{} {} {}", w == 3, 3 == w, 3 != w); }

//--- op-reversed-hidden-friend-order.cpp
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
struct W { int32_t v; friend std::strong_ordering operator<=>(const W& w, int32_t t) { return w.v <=> t; } };
int main() { W w{3}; std::println("{} {} {}", w < 4, 4 < w, 4 > w); }

//--- op-reversed-order-evaluation.cpp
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
struct W { int32_t v; bool operator==(int32_t t) const { std::println("op"); return v == t; } };
int32_t a() { std::println("a"); return 1; } W b() { std::println("b"); return W{1}; }
int main() { std::println("{}", a() == b()); }

//--- op-reversed-not-others.cpp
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
struct W { int32_t v; int32_t operator+(int32_t t) const { return v + t; } };
int main() { W w{3}; std::println("{}", 4 + w); }

//--- op-reversed-deleted.cpp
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
struct W { int32_t v; bool operator==(int32_t t) const = delete; };
int main() { W w{3}; std::println("{}", 4 == w); }

//--- op-reversed-access.cpp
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
struct W { int32_t v; private: bool operator==(int32_t t) const { return true; } };
int main() { W w{3}; std::println("{}", 4 == w); }

//--- op-reversed-defaulted.cpp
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
struct B { int32_t v; B(int32_t v) : v{v} {} bool operator==(const B&) const = default; auto operator<=>(const B&) const = default; };
int main() { B b{3}; std::println("{} {} {}", 3 == b, 2 < b, 3 < b); }

//--- op-reversed-concept.cpp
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
struct W { int32_t v; bool operator==(int32_t t) const { return v == t; } }; struct U {};
template <typename T, typename U> concept Eq = requires(const T& t, const U& u) { t == u; u == t; t != u; u != t; };
int main() { std::println("{} {}", Eq<W, int32_t>, Eq<U, int32_t>); }

//--- op-reversed-constexpr.cpp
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
struct W { int32_t v; constexpr bool operator==(int32_t t) const { return v == t; } constexpr std::strong_ordering operator<=>(int32_t t) const { return v <=> t; } };
static_assert(3 == W{3}); static_assert(2 < W{3}); static_assert((2 <=> W{3}) == std::strong_ordering::less);
int main() { std::println("ok"); }

//--- op-reversed-ref-args.cpp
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
struct T { int32_t v; T(int32_t v) : v{v} {} T(const T& o) : v{o.v} { std::println("copy"); } T(T&& o) : v{o.v} { std::println("move"); } };
struct W { int32_t v; bool operator==(T t) const { return v == t.v; } };
int main() { W w{1}; T t{1}; bool a = t == w; bool b = T{1} == w; bool c = std::move(t) == w; }

//--- op-member-and-free.cpp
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
struct A { int32_t operator+(int32_t) const { return 1; } }; int32_t operator+(const A&, double) { return 2; }
int main() { A a; std::println("{} {}", a + 1, a + 1.0); }

//--- op-member-and-free-ambiguous.cpp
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
struct A { int32_t operator+(int32_t) const { return 1; } }; int32_t operator+(const A&, int32_t) { return 2; }
int main() { A a; std::println("{}", a + 1); }

//--- op-member-nonconst-and-free.cpp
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
struct A { int32_t operator+(int32_t) { return 1; } }; int32_t operator+(const A&, int32_t) { return 2; }
int main() { A a; const A c; std::println("{} {}", a + 1, c + 1); }

//--- op-left-member-no-conversion.cpp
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
struct A { A(int32_t) {} int32_t operator+(const A&) const { return 1; } };
int main() { A a{1}; std::println("{}", 1 + a); }

//--- op-block-declaration-ignored.cpp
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
struct A {}; int32_t operator+(A, A) { return 1; }
struct B { int32_t operator+(int32_t) { return 9; } int32_t f() { A a; return a + a; } };
int main() { B b; std::println("{}", b.f()); }

//--- op-named-in-member.cpp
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
struct A {}; void operator+(A, A) {}
struct B { void operator+(B) {} void f() { A a; operator+(a, a); } };
int main() { B b; b.f(); }

//--- op-enum-overload.cpp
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
enum class E { A, B }; int32_t operator+(E, E) { return 7; }
int main() { std::println("{}", E::A + E::B); }

//--- op-enum-equal-replaced.cpp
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
enum class E { A, B }; bool operator==(E, E) { return true; }
int main() { std::println("{}", E::A == E::B); }

//--- op-enum-equal-reversed.cpp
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
enum class E { A, B }; bool operator==(E e, int32_t i) { return static_cast<int32_t>(e) == i; }
int main() { std::println("{} {} {}", E::B == 1, 1 == E::B, 1 != E::B); }

//--- op-enum-order-other-type.cpp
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
enum class E { A, B }; std::strong_ordering operator<=>(E e, int32_t i) { return static_cast<int32_t>(e) <=> i; }
int main() { std::println("{} {}", E::B < 2, 0 < E::B); }

//--- op-address-and-comma.cpp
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
struct S { int32_t v; }; int main() { S s{3}; S* p = &s; std::println("{}", p->v); }

//--- op-assign-braces.cpp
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
struct S { int32_t a; int32_t b; }; int main() { S s{1, 2}; s = {3, 4}; std::println("{} {}", s.a, s.b); }

//--- op-arrow-chain.cpp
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
struct T { int32_t m = 5; }; struct P { T* t; T* operator->() { return t; } }; struct Q { P p; P& operator->() { return p; } };
int main() { T t; Q q{P{&t}}; std::println("{}", q->m); }

//--- op-builtin-for-class-conversion.cpp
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
struct W { operator int32_t() const { return 3; } };
int main() { W w; std::println("{}", w + 1); }

//--- op-overload-conversion-beats-builtin.cpp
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
struct A { operator int32_t() const { return 3; } }; int32_t operator+(const A&, const A&) { return 8; }
int main() { A a; std::println("{}", a + a); }

//--- op-shift-stream.cpp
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
struct O { }; O& operator<<(O& o, int32_t i) { std::println("{}", i); return o; } O& operator<<(O& o, const char* s) { std::println("s"); return o; }
int main() { O o; o << 1 << 2; }

//--- op-subscript-overloads.cpp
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
struct S { int32_t operator[](int32_t) const { return 1; } int32_t operator[](const char*) const { return 2; } int32_t operator[](int32_t, int32_t) const { return 3; } int32_t operator[]() const { return 4; } };
int main() { S s; std::println("{} {} {}", s[1], s[1, 2], s[]); }

//--- op-not-overload.cpp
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
struct S { int32_t operator!() const { return 5; } }; int main() { S s; std::println("{}", !s); }

//--- op-rewritten-returns-nonbool.cpp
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
struct S { int32_t operator==(const S&) const { return 5; } }; int main() { S s; std::println("{}", s != s); }

//--- op-order-returns-int.cpp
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
struct S { int32_t operator<=>(const S&) const { return 5; } }; int main() { S s; std::println("{}", s < s); }

//--- op-less-ordering-used-by-equal.cpp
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
struct S { std::strong_ordering operator<=>(const S&) const { return std::strong_ordering::equal; } }; int main() { S s; std::println("{}", s == s); }

//--- ctor-direct-explicit.cpp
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
struct A { explicit A(int32_t) { std::println("int"); } A(double) { std::println("double"); } };
int main() { A a{1}; A b{1.0}; A c = 1.0; }

//--- ctor-copy-init-skips-explicit.cpp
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
struct A { explicit A(int32_t) { std::println("int"); } A(int64_t) { std::println("long"); } };
int main() { int32_t i = 1; A c = i; }

//--- ctor-overload-most.cpp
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
struct A { A(int32_t, int64_t) { std::println("1"); } A(int32_t, int32_t) { std::println("2"); } };
int main() { int32_t i = 1; int64_t l = 2; A a{i, i}; A b{i, l}; }

//--- copy-init-derived-conversion.cpp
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
struct X { int32_t v; X(int32_t v) : v{v} {} }; struct Y { operator X() const { return X{3}; } };
int main() { Y y; X x = y; X z{y}; X w{y}; std::println("{} {} {}", x.v, z.v, w.v); }

//--- copy-init-two-ways.cpp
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
struct Y { }; struct X { X(const Y&) { std::println("ctor"); } };
int main() { Y y; X x = y; X z{y}; }

//--- conv-const-object.cpp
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
struct Y { operator int32_t() { return 1; } operator int32_t() const { return 2; } };
int main() { Y y; const Y c; int32_t a = y; int32_t b = c; std::println("{} {}", a, b); }

//--- conv-ref-qualified.cpp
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
struct Y { operator int32_t() & { return 1; } operator int32_t() && { return 2; } };
int main() { Y y; int32_t a = y; int32_t b = Y{}; std::println("{} {}", a, b); }

//--- conv-explicit-direct.cpp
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
struct Y { explicit operator int32_t() const { return 1; } operator int64_t() const { return 2; } };
int main() { Y y; int64_t a = y; std::println("{} {}", a, int32_t(y)); }

//--- ref-init-conversion-lvalue-first.cpp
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
struct T { int32_t v; }; struct Y { T t{1}; operator T&() { std::println("ref"); return t; } operator const T&() const { std::println("cref"); return t; } };
int main() { Y y; const T& r = y; T& q = y; const Y c; const T& s = c; }

//--- ref-init-rvalue-conversion.cpp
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
struct T { int32_t v; }; struct Y { operator T() const { return T{3}; } };
int32_t f(T&& t) { return t.v; } int32_t f(const T& t) { return -t.v; }
int main() { Y y; std::println("{}", f(y)); const T& r = y; T&& q = y; std::println("{} {}", r.v, q.v); }

//--- ref-init-const-of-base.cpp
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
struct A { int32_t v; }; struct B : A { }; int32_t f(const A& a) { return a.v; } int32_t f(A&& a) { return -a.v; }
int main() { B b{}; b.v = 2; std::println("{} {}", f(b), f(B{A{3}})); }

//--- list-init-overload.cpp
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
struct A { A(std::initializer_list<int32_t> l) { std::println("list {}", l.size()); } A(int32_t, int32_t) { std::println("two"); } };
int main() { A a{{1, 2}}; A b{1, 2}; }

//--- list-init-empty-default.cpp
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
struct A { A() { std::println("default"); } A(std::initializer_list<int32_t> l) { std::println("list {}", l.size()); } };
int main() { A a{}; }

//--- list-init-falls-to-others.cpp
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
struct A { A(std::initializer_list<int32_t> l) { std::println("list {}", l.size()); } A(const char*, int32_t) { std::println("two"); } };
int main() { const char* s = nullptr; A a{s, 2}; }

//--- list-init-explicit-chosen.cpp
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
struct A { explicit A(int32_t) { std::println("int"); } A(int64_t) { std::println("long"); } };
A f() { int32_t i = 1; return {i}; }
int main() { A a = f(); }

//--- list-init-argument.cpp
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
struct A { int32_t a; int32_t b; }; int32_t f(A a) { return a.a + a.b; }
int main() { std::println("{}", f({1, 2})); }

//--- conv-derived-choices.cpp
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
struct A { int32_t x; }; struct B : A { }; struct D : B { }; struct C { D d{}; operator D() const { return d; } };
int32_t f(const A&) { return 1; } int32_t f(const B&) { return 2; }
int main() { C c; c.d.x = 5; std::println("{}", f(c)); const A& a = c; std::println("{}", a.x); B&& b = c; std::println("{}", b.x); }

//--- conv-derived-ref-rvalue.cpp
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
struct A { int32_t x; }; struct B : A { }; struct C { B b{}; operator B&() { return b; } };
int main() { C c; A&& r = c; }

//--- conv-derived-ref-binds-direct.cpp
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
struct A { int32_t x; }; struct B : A { }; struct C { B b{}; operator B&() { return b; } };
int main() { C c; A& a = c; const A& k = c; c.b.x = 7; std::println("{} {}", a.x, k.x); }

//--- conv-derived-temporary-lifetime.cpp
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
struct A { int32_t x = 3; ~A() { std::println("~A"); } }; struct B : A { B() {} ~B() { std::println("~B"); } }; struct C { operator B() const { return B{}; } };
int32_t f(const A& a) { return a.x; }
int main() { C c; std::println("{}", f(c)); const A& r = c; std::println("end"); }

//--- conv-derived-by-value.cpp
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
struct A { int32_t x = 3; }; struct B : A { }; struct C { operator B() const { return B{}; } };
int main() { C c; A a = c; std::println("{}", a.x); }

//--- rev-explicit-object.cpp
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
struct W { int32_t v; bool operator==(this const W& w, int32_t t) { return w.v == t; } };
int main() { W w{3}; std::println("{} {}", 3 == w, 4 != w); }

//--- rev-inherited.cpp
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
struct B { int32_t v = 3; bool operator==(int32_t t) const { return v == t; } }; struct D : B { };
int main() { D d; std::println("{} {}", 3 == d, 4 == d); }

//--- rev-ambiguous-bases.cpp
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
struct A { bool operator==(int32_t) const { return true; } }; struct B { bool operator==(int32_t) const { return true; } }; struct C : A, B {};
int main() { C c; std::println("{}", 4 == c); }

//--- rev-virtual.cpp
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
struct B { virtual bool operator==(int32_t) const { return false; } }; struct D : B { bool operator==(int32_t) const override { return true; } };
int main() { D d; const B& b = d; std::println("{}", 4 == b); }

//--- rev-nonconst-member-const-object.cpp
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
struct W { bool operator==(int32_t) { return true; } };
int main() { const W w; std::println("{}", 4 == w); }

//--- rev-const-one-side.cpp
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
struct A { int32_t v; }; bool operator==(A& a, const A& b) { std::println("{} {}", a.v, b.v); return true; }
int main() { const A c{1}; A a{2}; bool x = c == a; bool y = a == c; bool z = a == a; }

//--- rev-template-and-function.cpp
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
struct A { }; struct B { }; template <typename T> bool operator==(const T&, const B&) { std::println("t"); return true; } bool operator==(const B&, const A&) { std::println("f"); return true; }
int main() { A a; B b; bool x = a == b; }

//--- rev-two-templates.cpp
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
template <typename T> struct W { T v; }; struct Z {};
template <typename T> bool operator==(const W<T>&, const Z&) { std::println("wz"); return true; }
template <typename T> bool operator==(const T&, const W<Z>&) { std::println("tw"); return true; }
int main() { W<Z> w; Z z; bool a = z == w; }

//--- rev-ordering-lt-both.cpp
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
struct A { int32_t v; std::strong_ordering operator<=>(const A& o) const { std::println("{} {}", v, o.v); return v <=> o.v; } };
int main() { A a{1}; A b{2}; std::println("{} {}", a < b, a > b); }

//--- rev-literal-adapts.cpp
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
struct W { int64_t v; bool operator==(uint8_t t) const { return v == int64_t(t); } };
int main() { W w{200}; std::println("{}", 200 == w); }

//--- rev-literal-too-big.cpp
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
struct W { int64_t v; bool operator==(uint8_t t) const { return v == int64_t(t); } };
int main() { W w{200}; std::println("{}", 300 == w); }

//--- rev-destruction-order.cpp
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
struct T { int32_t v; T(int32_t v) : v{v} {} ~T() { std::println("~{}", v); } }; struct W { int32_t v; W(int32_t v) : v{v} {} ~W() { std::println("~w{}", v); } bool operator==(const T& t) const { return v == t.v; } };
int main() { bool b = T{1} == W{1}; std::println("{}", b); }

//--- rev-nullptr.cpp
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
struct P { int32_t* p = nullptr; bool operator==(nullptr_t) const { return p == nullptr; } };
int main() { P p; std::println("{} {}", nullptr == p, nullptr != p); }

//--- rev-unique-ptr.cpp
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
int main() { std::unique_ptr<int32_t> p; std::println("{} {}", nullptr == p, p == nullptr); std::optional<int32_t> o{3}; std::println("{} {} {}", 3 == o, 2 < o, std::nullopt == o); std::string s{"ab"}; std::println("{} {}", "ab" == s, "aa" < s); }

//--- rev-self-recursion.cpp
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
struct A { int32_t v; }; bool operator==(const A& a, int32_t i) { return i == a.v; } bool operator==(int32_t i, const A& a) { return a == i; }
int main() { A a{1}; std::println("{} {}", a == 1, 1 == a); }

//--- fn-explicit-empty-args.cpp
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
int32_t f(int32_t) { return 1; } struct S { int32_t g(int32_t) { return 1; } template <typename T> int32_t g(T) { return 2; } };
template <typename T> int32_t f(T) { return 2; }
int main() { S s; std::println("{} {} {} {}", f(1), f<>(1), s.g(1), s.g<>(1)); }

//--- fn-explicit-empty-no-template.cpp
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
int32_t f(int32_t) { return 1; }
int main() { std::println("{}", f<>(1)); }

//--- addr-static-members.cpp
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
struct S { static int32_t f(int32_t) { return 1; } static int32_t f(double) { return 2; } };
int main() { std::println("{} {}", (&S::f)(1), (&S::f)(2.0)); }

//--- addr-overloaded-variadic.cpp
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
int32_t f(int32_t, int32_t = 4) { return 1; } int32_t f(double) { return 2; }
int main() { std::println("{}", (&f)(2)); }

//--- addr-overloaded-none.cpp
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
int32_t f(int32_t) { return 1; } int32_t f(double) { return 2; }
int main() { std::println("{}", (&f)(nullptr)); }

//--- rank-explicit-object-vs-implicit.cpp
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
struct S { int32_t f(this S& s) { return 1; } int32_t f() const { return 2; } };
int main() { S s; const S c; std::println("{} {}", s.f(), c.f()); }

//--- rank-explicit-by-value.cpp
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
struct S { int32_t f(this S s, int32_t) { return 1; } int32_t f(double) const { return 2; } };
int main() { S s; std::println("{} {}", s.f(1), s.f(1.0)); }

//--- rank-ctor-value-and-ref.cpp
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
struct T {}; struct A { A(T) { std::println("v"); } A(const T&) { std::println("r"); } };
int main() { T t; A a{t}; }

//--- rank-template-value-constref.cpp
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
template <typename T> int32_t f(T) { return 1; } template <typename T> int32_t f(const T&) { return 2; }
int main() { int32_t i = 0; std::println("{}", f(i)); }

//--- rank-function-value-template-ref.cpp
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
struct T {}; int32_t f(T) { return 1; } template <typename U> int32_t f(const U&) { return 2; }
int main() { T t; std::println("{} {}", f(t), f(T{})); }

//--- rank-two-args-value-ref.cpp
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
struct T {}; int32_t f(T, int32_t) { return 1; } int32_t f(const T&, int64_t) { return 2; }
int main() { T t; int32_t i = 0; int64_t l = 0; std::println("{} {}", f(t, i), f(t, l)); }

//--- rank-two-args-const-worse.cpp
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
struct T {}; int32_t f(const T&, int32_t) { return 1; } int32_t f(T&, int64_t) { return 2; }
int main() { T t; int32_t i = 0; std::println("{}", f(t, i)); }

//--- rank-conversion-functions-const-pointer.cpp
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
struct A { int32_t v = 1; operator int32_t*() { return &v; } operator const int32_t*() { return nullptr; } };
int main() { A a; const int32_t* p = a; int32_t* q = a; std::println("{} {}", p == nullptr, q == nullptr); }

//--- op-base-member-and-free.cpp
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
struct A { int32_t operator+(int32_t) { return 1; } }; struct B : A {}; int32_t operator+(B&, int32_t) { return 2; }
int main() { B b; std::println("{}", b + 1); }

//--- op-using-member-and-free.cpp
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
struct A { int32_t operator+(int32_t) { return 1; } }; struct B : A { using A::operator+; int32_t operator+(double) { return 3; } }; int32_t operator+(const B&, int32_t) { return 2; }
int main() { B b; std::println("{} {}", b + 1, b + 1.0); }

//--- op-explicit-object-base.cpp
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
struct A { int32_t operator+(this A&, int32_t) { return 1; } }; struct B : A {}; int32_t operator+(B&, int32_t) { return 2; }
int main() { B b; std::println("{}", b + 1); }

//--- op-same-template-deduction-base.cpp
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
template <typename T> struct A { }; struct B : A<int32_t> { };  template <typename T> bool operator==(const A<T>&, const A<T>&) { std::println("t"); return true; }
int main() { A<int32_t> a; B b; bool x = a == b; bool y = b == a; bool z = b == b; }

//--- rank-const-pointer-and-void.cpp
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
int32_t f(const int32_t*) { return 1; } int32_t f(void*) { return 2; }
int main() { int32_t i = 0; std::println("{}", f(&i)); }

//--- rank-const-pointer-and-const-void.cpp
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
int32_t f(const int32_t*) { return 1; } int32_t f(const void*) { return 2; }
int main() { int32_t i = 0; int8_t b = 0; std::println("{} {}", f(&i), f(&b)); }

//--- rank-const-pointer-and-base.cpp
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
struct A {}; struct B : A {}; int32_t f(const B*) { return 1; } int32_t f(A*) { return 2; }
int main() { B b; std::println("{}", f(&b)); }

//--- rank-const-pointer-ref-and-value.cpp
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
int32_t f(const int32_t* const&) { return 1; } int32_t f(const void*) { return 2; }
int main() { int32_t i = 0; std::println("{}", f(&i)); }

//--- rank-const-pointer-second-argument.cpp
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
int32_t f(const int32_t*, int64_t) { return 1; } int32_t f(void*, int32_t) { return 2; }
int main() { int32_t i = 0; int32_t n = 1; std::println("{}", f(&i, n)); }

//--- rank-const-pointer-template.cpp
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
int32_t f(const int32_t*) { return 1; } template <typename T> int32_t f(T*) { return 2; }
int main() { int32_t i = 0; const int32_t c = 0; std::println("{} {}", f(&i), f(&c)); }

//--- rank-pointer-to-derived-chain.cpp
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
struct A {}; struct B : A {}; struct C : B {}; int32_t f(const A*) { return 1; } int32_t f(const B*) { return 2; }
int main() { C c; std::println("{}", f(&c)); }

//--- rank-pointer-user-conversion.cpp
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
struct P { P(const int32_t*) {} }; int32_t f(P) { return 1; } int32_t f(const void*) { return 2; }
int main() { int32_t i = 0; std::println("{}", f(&i)); }

//--- rank-same-constructor-two-bases.cpp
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
struct A { }; struct B : A { B(int32_t) {} }; int32_t f(const A&) { return 1; } int32_t f(const B&) { return 2; }
int main() { std::println("{}", f(3)); }

//--- rank-lambda-pointer-and-template.cpp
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
using F = int32_t(*)(int32_t); int32_t f(F) { return 1; } template <typename T> int32_t f(T) { return 2; }
int main() { std::println("{}", f([](int32_t x) { return x; })); }

//--- rank-lambda-pointer-two.cpp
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
using F = int32_t(*)(int32_t); using G = double(*)(double); int32_t f(F) { return 1; } int32_t f(G) { return 2; }
int main() { std::println("{}", f([](int32_t x) { return x; })); }

//--- rank-ref-to-function-pointer.cpp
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
using F = int32_t(*)(int32_t); int32_t g(int32_t x) { return x; } int32_t f(const F&) { return 1; } int32_t f(F&&) { return 2; }
int main() { F p = g; std::println("{} {}", f(p), f(g)); }

//--- rank-optional-and-value.cpp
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
int32_t f(int32_t) { return 1; } int32_t f(std::optional<int32_t>) { return 2; }
int main() { std::println("{} {}", f(3), f(std::nullopt)); }

//--- rank-optional-inner.cpp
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
int32_t f(std::optional<int32_t>) { return 1; } int32_t f(std::optional<const char*>) { return 2; }
int main() { std::println("{}", f(3)); }

//--- rank-binding-const-temporary-widened.cpp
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
int32_t f(const int64_t&) { return 1; } int32_t f(int64_t&&) { return 2; } int32_t f(int64_t&) { return 3; }
int main() { int32_t i = 0; int64_t l = 0; std::println("{} {} {}", f(i), f(l), f(int64_t(1))); }

//--- rank-enum-to-user.cpp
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
enum class E { A }; struct S { S(E) {} }; int32_t f(S) { return 1; } int32_t f(int32_t) { return 2; }
int main() { std::println("{}", f(E::A)); }

//--- viable-pack-and-fixed.cpp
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
int32_t f(int32_t) { return 1; } template <typename... Ts> int32_t f(Ts...) { return 2; } template <typename T, typename... Ts> int32_t f(T, Ts...) { return 3; }
int main() { std::println("{} {} {}", f(1), f(), f(1, 2)); }

//--- viable-constraint-hides-better.cpp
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
template <typename T> int32_t f(const T&) { return 1; } template <typename T> int32_t f(T&&) requires (sizeof(T) > 100) { return 2; }
int main() { int32_t i = 0; std::println("{}", f(i)); }

//--- viable-too-few.cpp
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
int32_t f(int32_t, int32_t) { return 1; } int32_t f(int32_t, int32_t, int32_t) { return 2; }
int main() { std::println("{}", f(1)); }

//--- viable-return-type-ignored.cpp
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
int64_t f(int32_t) { return 1; } int32_t f(int64_t) { return 2; }
int main() { int32_t i = 0; int32_t r = f(i); }

//--- best-explicit-args-one-of-two.cpp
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
template <typename T> int32_t f(T) { return 1; } template <typename T, typename U> int32_t f(U) { return 2; }
int main() { std::println("{}", f<int32_t>(1.0)); }

//--- best-default-template-args.cpp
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
template <typename T, typename U = int32_t> int32_t f(T) { return 1; } template <typename T> int32_t f(T*) { return 2; }
int main() { int32_t i = 0; std::println("{} {}", f(i), f(&i)); }

//--- ctor-inherited-tie.cpp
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
struct A { A(int32_t) { std::println("A"); } }; struct B : A { using A::A; B(int32_t v) : A(v) { std::println("B"); } };
int main() { B b{1}; }

//--- ctor-copy-elided-for-template.cpp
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
struct A { int32_t v; A(int32_t v) : v{v} {} A(const A& o) : v{o.v} { std::println("copy"); } template <typename T> A(T&& t) : v{0} { std::println("t"); } };
int main() { const A a{1}; A b{a}; }

//--- rev-order-template.cpp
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
template <typename T> struct W { T v; }; template <typename T> auto operator<=>(const W<T>& w, const T& t) { return w.v <=> t; }
int main() { W<int32_t> w{3}; std::println("{} {}", w < 4, 4 < w); }

//--- rev-constrained.cpp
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
struct W { int32_t v; template <typename T> bool operator==(const T& t) const requires (sizeof(T) == 4) { return v == t; } };
int main() { W w{3}; std::println("{}", 3 == w); }

//--- rev-constrained-out.cpp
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
struct W { int32_t v; template <typename T> bool operator==(const T& t) const requires (sizeof(T) == 4) { return v == t; } };
int main() { W w{3}; double d = 1.0; std::println("{}", d == w); }

//--- rev-two-classes-both-members.cpp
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
struct B;
struct A { bool operator==(const B&) const { std::println("A"); return true; } }; struct B { bool operator==(const A&) const { std::println("B"); return true; } };
int main() { A a; B b; bool x = a == b; bool y = b == a; }

//--- rev-two-classes-one-const.cpp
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
struct B;
struct A { bool operator==(const B&) { std::println("A"); return true; } }; struct B { bool operator==(const A&) const { std::println("B"); return true; } };
int main() { A a; B b; const A c; bool x = a == b; bool y = b == a; bool z = c == b; }

//--- rev-condition.cpp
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
struct W { int32_t v; bool operator==(int32_t t) const { return v == t; } };
int main() { W w{3}; if (3 == w && !(4 == w)) { std::println("yes"); } int32_t n = 5 != w ? 1 : 2; std::println("{}", n); }

//--- rev-sizeof.cpp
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
struct W { int32_t v; bool operator==(int32_t t) const { return v == t; } std::partial_ordering operator<=>(double) const { return std::partial_ordering::unordered; } };
int main() { W w{3}; std::println("{} {}", sizeof(3 == w), std::same_as<decltype(3.0 <=> w), std::partial_ordering>); }

//--- rev-converted-argument.cpp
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
struct S { std::string s; bool operator==(std::string_view v) const { return std::string_view(s) == v; } };
int main() { S s{std::string("ab")}; std::string t{"ab"}; std::println("{} {} {}", "ab" == s, t == s, "x" != s); }

//--- op-reversed-when-in-doubt.cpp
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
struct A { }; struct B { B(const A&) {} B() {} };
bool operator==(const A&, const B&) { std::println("ab"); return true; }
int main() { A a; B b; bool x = a == a; bool y = b == a; }

//--- op-reversed-doubt-written.cpp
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
struct A { bool operator==(const A&) { return true; } };
int main() { A a; A b; const A c; std::println("{} {}", a == b, a == c); }

//--- op-reversed-doubt-converting.cpp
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
struct I { int32_t v; I(int32_t v) : v{v} {} }; struct J { int32_t v; J(int32_t v) : v{v} {} };
bool operator==(const I&, int64_t) { std::println("i"); return true; } bool operator==(int32_t, const I&) { std::println("j"); return true; }
int main() { I i{1}; int32_t n = 1; bool x = i == n; bool y = n == i; }
