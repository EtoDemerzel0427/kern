// The C++ twins of test/audit/over-over.kn, for utils/audit.py --cxx.

//--- ov-init.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
using Fi = int32_t (*)(int32_t); using Fd = int32_t (*)(double);
int32_t f(int32_t) { return 1; } int32_t f(double) { return 2; }
int main() { Fi p = f; Fd q = &f; Fi r{f}; std::println("{} {} {}", p(0), q(0.0), r(0)); }

//--- ov-assign.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
using Fi = int32_t (*)(int32_t); using Fd = int32_t (*)(double);
int32_t f(int32_t) { return 1; } int32_t f(double) { return 2; }
int main() { Fi p = nullptr; Fd q = nullptr; p = f; q = &f; std::println("{} {}", p(0), q(0.0)); }

//--- ov-param.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
using Fi = int32_t (*)(int32_t); using Fd = int32_t (*)(double);
int32_t f(int32_t) { return 1; } int32_t f(double) { return 2; }
int32_t g(Fi p) { return p(0); } int32_t h(Fd p) { return p(0.0); }
int main() { std::println("{} {} {}", g(f), h(&f), g((&f))); }

//--- ov-param-overloaded.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
using Fi = int32_t (*)(int32_t); using Fd = int32_t (*)(double);
int32_t f(int32_t) { return 1; } int32_t f(int64_t) { return 2; }
int32_t g(Fi p) { return p(0); } int32_t g(Fd p) { return p(0.0); }
int main() { std::println("{} {}", g(f), g(&f)); }

//--- ov-param-overloaded-both.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
using Fi = int32_t (*)(int32_t); using Fd = int32_t (*)(double);
int32_t f(int32_t) { return 1; } int32_t f(double) { return 2; }
int32_t g(Fi p) { return p(0); } int32_t g(Fd p) { return p(0.0); }
int main() { std::println("{}", g(f)); }

//--- ov-param-overloaded-count.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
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
int32_t f(int32_t) { return 1; } int32_t f(double) { return 2; }
int32_t g(Fi p, int32_t n) { return p(n); } int32_t g(Fi p, std::string_view s) { return 7; } int32_t g(int32_t n) { return n; }
int main() { std::println("{} {} {}", g(f, 1), g(f, "a"), g(4)); }

//--- ov-return.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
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
int32_t f(int32_t) { return 1; } int32_t f(double) { return 2; }
Fi get() { return f; } Fi get2() { return &f; }
int main() { std::println("{} {}", get()(0), get2()(0)); }

//--- ov-static-cast.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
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
int32_t f(int32_t) { return 1; } int32_t f(double) { return 2; }
int main() { std::println("{} {}", static_cast<Fi>(f)(0), static_cast<Fi>(&f)(0)); }

//--- ov-functional-cast.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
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
int32_t f(int32_t) { return 1; } int32_t f(double) { return 2; }
int main() { std::println("{} {}", Fi(f)(0), Fi(&f)(0)); }

//--- ov-auto.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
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
int main() { auto p = f; }

//--- ov-auto-single.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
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
int main() { auto p = f; auto q = &f; std::println("{} {}", p(0), q(0)); }

//--- ov-no-match.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
using Fc = int32_t (*)(const char*);
int32_t f(int32_t) { return 1; } int32_t f(double) { return 2; }
int main() { Fc p = f; }

//--- ov-no-match-return-type.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
using Fi = int64_t (*)(int32_t);
int32_t f(int32_t) { return 1; } int32_t f(double) { return 2; }
int main() { Fi p = f; }

//--- ov-exact-type-only.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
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
int32_t f(int32_t&) { return 1; } int32_t f(const int32_t&) { return 2; }
int main() { Fi p = f; }

//--- ov-top-level-const.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
using Fi = int32_t (*)(const int32_t);
int32_t f(const int32_t) { return 1; } int32_t f(double) { return 2; }
int main() { Fi p = f; std::println("{}", p(0)); }

//--- ov-parens.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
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
int32_t f(int32_t) { return 1; } int32_t f(double) { return 2; }
int main() { Fi p = (f); Fi q = &(f); Fi r = (&f); std::println("{} {} {}", p(0), q(0), r(0)); }

//--- ov-ternary.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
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
int32_t f(int32_t) { return 1; } int32_t f(double) { return 2; } int32_t g(int32_t) { return 3; }
int main() { Fi p = true ? f : g; }

//--- ov-ternary-single.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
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
int32_t f(int32_t) { return 1; } int32_t g(int32_t) { return 3; }
int main() { bool b = true; Fi p = b ? f : g; std::println("{}", p(0)); }

//--- ov-compare-equal.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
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
int32_t f(int32_t) { return 1; } int32_t f(double) { return 2; }
int main() { Fi p = f; std::println("{}", p == static_cast<Fi>(f)); }

//--- ov-static-member.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
using Fi = int32_t (*)(int32_t); using Fd = int32_t (*)(double);
struct A { static int32_t f(int32_t) { return 1; } static int32_t f(double) { return 2; } static Fi own() { return f; } };
int main() { Fi p = A::f; Fd q = &A::f; std::println("{} {} {}", p(0), q(0.0), A::own()(0)); }

//--- ov-static-and-member.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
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
struct A { static int32_t f(int32_t) { return 1; } int32_t f(double) { return 2; } };
int main() { Fi p = &A::f; Fi q = A::f; std::println("{} {}", p(0), q(0)); }

//--- ov-static-member-through-object.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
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
struct A { static int32_t f(int32_t) { return 1; } static int32_t f(double) { return 2; } };
int main() { A a; Fi p = a.f; std::println("{}", p(0)); }

//--- ov-static-member-inherited.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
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
struct A { static int32_t f(int32_t) { return 1; } static int32_t f(double) { return 2; } }; struct B : A { };
int main() { Fi p = B::f; std::println("{}", p(0)); }

//--- ov-private-overload.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
using Fi = int32_t (*)(int32_t); using Fd = int32_t (*)(double);
class A { public: static int32_t f(int32_t) { return 1; } private: static int32_t f(double) { return 2; } };
int main() { Fi p = A::f; Fd q = A::f; }

//--- ov-deleted.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
using Fi = int32_t (*)(int32_t); using Fd = int32_t (*)(double);
int32_t f(int32_t) { return 1; } int32_t f(double) = delete;
int main() { Fi p = f; Fd q = f; }

//--- ov-member-init.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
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
int32_t f(int32_t) { return 1; } int32_t f(double) { return 2; }
struct A { Fi p = f; }; struct B { Fi p; B() : p{f} {} }; struct C { Fi p; };
int main() { A a; B b; C c{f}; C d{.p = &f}; std::println("{} {} {} {}", a.p(0), b.p(0), c.p(0), d.p(0)); }

//--- ov-array-init.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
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
int32_t f(int32_t) { return 1; } int32_t f(double) { return 2; } int32_t g(int32_t) { return 3; }
int main() { std::array<Fi, 2> a{f, g}; std::println("{} {}", a[0](0), a[1](0)); }

//--- ov-ctor-param.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
using Fi = int32_t (*)(int32_t); using Fd = int32_t (*)(double);
int32_t f(int32_t) { return 1; } int32_t f(int64_t) { return 2; }
struct A { int32_t v; A(Fi p) : v{p(0)} {} A(Fd p) : v{9} {} A(int32_t n) : v{n} {} };
int main() { A a{f}; std::println("{}", a.v); }

//--- ov-implicit-ctor.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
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
int32_t f(int32_t) { return 1; } int32_t f(int64_t) { return 2; }
struct A { int32_t v; A(Fi p) : v{p(0)} {} };
int32_t g(const A& a) { return a.v; }
int main() { std::println("{}", g(f)); }

//--- ov-std-function.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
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
int main() { std::function<int32_t(int32_t)> g = f; }

//--- ov-std-function-single.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
int32_t f(int32_t n) { return n + 1; }
int main() { std::function<int32_t(int32_t)> g = f; std::println("{}", g(1)); }

//--- ov-tmpl-param-deduce.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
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
template <typename F> int32_t call(F g) { return g(0); }
int main() { std::println("{}", call(f)); }

//--- ov-tmpl-param-deduce-by-one.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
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
int32_t f(int32_t) { return 1; } int32_t f(double) { return 2; }
template <typename T> using Fn = int32_t (*)(T);
template <typename T> int32_t call(T n, Fn<T> g) { return g(n); }
int main() { std::println("{} {}", call(0, f), call(0.5, f)); }

//--- ov-tmpl-param-deduce-set.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
int32_t f(int32_t) { return 1; } int32_t f(int32_t, int32_t) { return 2; }
template <typename T> using Fn = int32_t (*)(T);
template <typename T> int32_t call(Fn<T> g) { return g(T{}); }
int main() { std::println("{}", call(f)); }

//--- ov-tmpl-param-deduce-set-both.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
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
template <typename T> using Fn = int32_t (*)(T);
template <typename T> int32_t call(Fn<T> g) { return g(T{}); }
int main() { std::println("{}", call(f)); }

//--- ov-tmpl-value-arg.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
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
int32_t f(int32_t) { return 1; } int32_t f(double) { return 2; }
template <Fi P> int32_t call() { return P(0); }
int main() { std::println("{} {}", call<f>(), call<&f>()); }

//--- tf-init.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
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
template <typename T> T ident(T x) { return x; }
int main() { Fi p = ident<int32_t>; Fi q = &ident<int32_t>; std::println("{} {}", p(3), q(4)); }

//--- tf-deduce.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
using Fi = int32_t (*)(int32_t); using Fd = double (*)(double);
template <typename T> T ident(T x) { return x; }
int main() { Fi p = ident; Fd q = &ident; Fi r{ident}; std::println("{} {} {}", p(3), q(0.5), r(2)); }

//--- tf-auto-explicit.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template <typename T> T ident(T x) { return x; }
int main() { auto p = ident<int32_t>; auto q = &ident<double>; std::println("{} {}", p(3), q(0.5)); }

//--- tf-auto-not-enough.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template <typename T> T ident(T x) { return x; }
int main() { auto p = ident; }

//--- tf-auto-return-only.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template <typename R, typename T> R conv(T x) { return R(x); }
int main() { auto p = conv<int64_t, int32_t>; std::println("{}", p(3)); }

//--- tf-partly-written.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
using F = int64_t (*)(int32_t);
template <typename R, typename T> R conv(T x) { return R(x); }
int main() { F p = conv<int64_t>; std::println("{}", p(3)); }

//--- tf-param.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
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
template <typename T> T ident(T x) { return x; }
int32_t g(Fi p) { return p(5); }
int main() { std::println("{} {} {}", g(ident), g(&ident), g(ident<int32_t>)); }

//--- tf-param-overloaded.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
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
template <typename T> T ident(T x) { return x; }
int32_t g(Fi p) { return p(5); } int32_t g(int32_t n) { return n; }
int main() { std::println("{} {}", g(ident), g(1)); }

//--- tf-return.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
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
template <typename T> T ident(T x) { return x; }
Fi get() { return ident; } Fi get2() { return ident<int32_t>; }
int main() { std::println("{} {}", get()(3), get2()(4)); }

//--- tf-assign.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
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
template <typename T> T ident(T x) { return x; }
int main() { Fi p = nullptr; p = ident; std::println("{}", p(3)); p = &ident<int32_t>; std::println("{}", p(4)); }

//--- tf-static-cast.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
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
template <typename T> T ident(T x) { return x; }
int main() { std::println("{} {}", static_cast<Fi>(ident)(3), static_cast<Fi>(&ident<int32_t>)(4)); }

//--- tf-fn-beats-template.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
using Fi = int32_t (*)(int32_t); using Fd = int32_t (*)(double);
int32_t f(int32_t) { return 1; } template <typename T> int32_t f(T) { return 2; }
int main() { Fi p = f; Fd q = f; Fi r = f<int32_t>; Fi s = f<>; std::println("{} {} {} {}", p(0), q(0.0), r(0), s(0)); }

//--- tf-more-specialized.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
using Fp = int32_t (*)(int32_t*); using Fi = int32_t (*)(int32_t);
template <typename T> int32_t f(T) { return 1; } template <typename T> int32_t f(T*) { return 2; }
int main() { Fp p = f; Fi q = f; std::println("{} {}", p(nullptr), q(0)); }

//--- tf-constrained.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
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
using Fi = int32_t (*)(int32_t); using Fd = int32_t (*)(double);
template <typename T> int32_t f(T) { return 1; } template <typename T> requires Int<T> int32_t f(T) { return 2; }
int main() { Fi p = f; Fd q = f; std::println("{} {}", p(0), q(0.0)); }

//--- tf-constraint-fails.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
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
using Fd = int32_t (*)(double);
template <typename T> requires Int<T> int32_t f(T) { return 2; }
int main() { Fd q = f; }

//--- tf-ambiguous.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
using F = int32_t (*)(int32_t*, int32_t*);
template <typename T, typename U> int32_t f(T*, U) { return 1; } template <typename T, typename U> int32_t f(T, U*) { return 2; }
int main() { F p = f; }

//--- tf-no-match.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
using F = int32_t (*)(int32_t*);
template <typename T> int32_t f(T, T) { return 1; }
int main() { F p = f; }

//--- tf-return-type-mismatch.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
using F = bool (*)(int32_t);
template <typename T> T ident(T x) { return x; }
int main() { F p = ident; }

//--- tf-auto-return.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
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
template <typename T> auto twice(T x) { return x + x; }
int main() { Fi p = twice<int32_t>; auto q = twice<int32_t>; std::println("{} {}", p(2), q(3)); }

//--- tf-auto-return-deduce.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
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
template <typename T> auto twice(T x) { return x + x; }
int main() { Fi p = twice; std::println("{}", p(2)); }

//--- tf-default-arg.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template <typename T = int32_t> T zero() { return T{}; }
int main() { auto p = zero<>; auto q = zero<double>; std::println("{} {}", p(), q()); }

//--- tf-value-param.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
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
template <int32_t N> int32_t add(int32_t x) { return x + N; }
int main() { Fi p = add<5>; auto q = &add<6>; std::println("{} {}", p(1), q(1)); }

//--- tf-reference-param.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
using F = void (*)(int32_t&);
template <typename T> void inc(T& x) { x += 1; }
int main() { F p = inc; int32_t n = 1; p(n); std::println("{}", n); }

//--- tf-const-ref-param.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
using F = bool (*)(const int32_t&, const int32_t&);
template <typename T> bool less(const T& a, const T& b) { return a < b; }
int main() { F p = less; std::println("{}", p(1, 2)); }

//--- tf-to-template-param.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template <typename T> T ident(T x) { return x; }
template <typename F> int32_t call(F f) { return f(3); }
int main() { std::println("{} {}", call(ident<int32_t>), call(&ident<int32_t>)); }

//--- tf-to-template-param-open.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template <typename T> T ident(T x) { return x; }
template <typename F> int32_t call(F f) { return f(3); }
int main() { std::println("{}", call(ident)); }

//--- tf-template-value-arg.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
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
template <typename T> T ident(T x) { return x; }
template <Fi P> int32_t call() { return P(5); }
int main() { std::println("{} {}", call<ident<int32_t>>(), call<ident>()); }

//--- tf-std-function.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template <typename T> T ident(T x) { return x; }
int main() { std::function<int32_t(int32_t)> f = ident<int32_t>; std::println("{}", f(3)); }

//--- tf-member-static.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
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
struct A { template <typename T> static T ident(T x) { return x; } };
int main() { Fi p = A::ident; Fi q = &A::ident<int32_t>; auto r = A::ident<int32_t>; std::println("{} {} {}", p(1), q(2), r(3)); }

//--- tf-member-static-inside.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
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
struct A { template <typename T> static T ident(T x) { return x; } static Fi get() { return ident; } static Fi get2() { return ident<int32_t>; } };
int main() { std::println("{} {}", A::get()(1), A::get2()(2)); }

//--- tf-static-of-class-template.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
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
template <typename T> struct A { static T ident(T x) { return x; } };
int main() { Fi p = A<int32_t>::ident; auto q = &A<int32_t>::ident; std::println("{} {}", p(1), q(2)); }

//--- tf-in-template.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template <typename T> T ident(T x) { return x; }
template <typename T> T use(T x) { auto p = &ident<T>; return p(x); }
int main() { std::println("{} {}", use(3), use(0.5)); }

//--- tf-in-template-alias.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template <typename T> using Fn = T (*)(T);
template <typename T> T ident(T x) { return x; }
template <typename T> T use(T x) { Fn<T> p = ident<T>; Fn<T> q = ident; return p(q(x)); }
int main() { std::println("{} {}", use(3), use(0.5)); }

//--- tf-compare.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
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
template <typename T> T ident(T x) { return x; }
int main() { Fi p = ident; std::println("{} {}", p == ident<int32_t>, p == &ident<int32_t>); }

//--- tf-call-pointer.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template <typename T> T ident(T x) { return x; }
int main() { std::println("{} {}", (&ident<int32_t>)(3), (&ident)(4)); }

//--- tf-ternary.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template <typename T> T a(T x) { return x; } template <typename T> T b(T x) { return x + x; }
int main() { bool c = false; auto p = c ? a<int32_t> : b<int32_t>; std::println("{}", p(3)); }

//--- tf-specialization.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
using Fi = int32_t (*)(int32_t); using Fd = int32_t (*)(double);
template <typename T> int32_t f(T) { return 1; } template <> int32_t f<int32_t>(int32_t) { return 2; }
int main() { Fi p = f; Fd q = f; std::println("{} {}", p(0), q(0.0)); }

//--- tf-variadic.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
using F = int32_t (*)(int32_t, double);
template <typename... Ts> int32_t count(Ts...) { return int32_t(sizeof...(Ts)); }
int main() { F p = count; F q = count<int32_t, double>; std::println("{} {}", p(1, 0.5), q(1, 0.5)); }

//--- tf-unused-body-error.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template <typename T> int32_t bad(T x) { return x.nothing(); }
int main() { auto p = bad<int32_t>; }

//--- tf-decltype.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template <typename T> T ident(T x) { return x; }
int main() { decltype(&ident<int32_t>) p = ident<int32_t>; std::println("{}", p(3)); }

//--- tf-constexpr.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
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
template <typename T> constexpr T twice(T x) { return x + x; }
constexpr int32_t run(Fi f) { return f(4); }
int main() { constexpr int32_t n = run(twice); static_assert(run(twice<int32_t>) == 8); std::println("{}", n); }

//--- tf-consteval-address.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template <typename T> consteval T twice(T x) { return x + x; }
int main() { auto p = twice<int32_t>; }

//--- tf-std-name.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
using F = const int32_t& (*)(const int32_t&, const int32_t&);
int main() { F p = std::max<int32_t>; std::println("{}", p(1, 2)); }

//--- tf-discard.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template <typename T> T ident(T x) { return x; }
int main() { ident<int32_t>; }

//--- tf-instantiated-once.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template <typename T> int32_t next(T) { static int32_t n = 0; n += 1; return n; }
int main() { auto p = next<int32_t>; next(1); std::println("{} {}", p(0), next(5)); }

//--- tf-bool.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template <typename T> T ident(T x) { return x; }
int main() { auto p = ident<int32_t>; if (p != nullptr) { std::println("set"); } }

//--- oper-member-static.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v = 1; static A operator+(const A& a, const A& b) { return a; } };
int main() { }

//--- oper-static-call.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { static int32_t operator()(int32_t n) { return n + 1; } static int32_t operator[](int32_t n) { return n + 2; } };
int main() { A a; std::println("{} {} {}", a(1), a[1], A::operator()(3)); }

//--- oper-no-class-param.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
int32_t operator+(int32_t a, int32_t b) { return a; }
int main() { }

//--- oper-pointer-param.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { }; bool operator+(A* a, int32_t b) { return true; }
int main() { }

//--- oper-default-argument.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v = 1; }; A operator+(const A& a, int32_t n = 1) { return a; }
int main() { }

//--- oper-default-argument-call.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t operator()(int32_t n = 4) { return n; } int32_t operator[](int32_t a, int32_t b = 5) { return a + b; } };
int main() { A a; std::println("{} {} {}", a(), a(1), a[1]); }

//--- oper-too-many.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { }; A operator+(const A& a, const A& b, const A& c) { return a; }
int main() { }

//--- oper-too-few.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { }; A operator/(const A& a) { return a; }
int main() { }

//--- oper-unary-binary.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v = 1; A operator-() const { return A{-v}; } A operator-(const A& o) const { return A{v - o.v}; } A& operator*(){ return *this; } A operator*(int32_t n) const { return A{v * n}; } };
int main() { A a{3}; A b = -a; A c = a - b; A d = a * 2; A e = *a; std::println("{} {} {} {}", b.v, c.v, d.v, e.v); }

//--- oper-names.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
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
A operator%(const A& a, const A& b) { return A{a.v % b.v}; } A operator^(const A& a, const A& b) { return A{a.v ^ b.v}; }
A operator<<(const A& a, int32_t n) { return A{a.v << n}; } A operator>>(const A& a, int32_t n) { return A{a.v >> n}; }
A operator~(const A& a) { return A{~a.v}; } bool operator!(const A& a) { return a.v == 0; }
A& operator%=(A& a, int32_t n) { a.v %= n; return a; } A& operator<<=(A& a, int32_t n) { a.v <<= n; return a; } A& operator>>=(A& a, int32_t n) { a.v >>= n; return a; }
A& operator^=(A& a, int32_t n) { a.v ^= n; return a; } A& operator|=(A& a, int32_t n) { a.v |= n; return a; } A& operator&=(A& a, int32_t n) { a.v &= n; return a; }
int main() { A a{13}; A b{5}; std::println("{} {} {} {} {} {}", (a % b).v, (a ^ b).v, (a << 1).v, (a >> 1).v, (~a).v, !a); a %= 7; a <<= 3; a >>= 1; a ^= 1; a |= 2; a &= 30; std::println("{}", a.v); }

//--- oper-explicit-call.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v = 1; A operator+(const A& o) const { return A{v + o.v}; } }; A operator-(const A& a, const A& b) { return A{a.v - b.v}; }
int main() { A a{5}; A b{2}; std::println("{} {}", a.operator+(b).v, operator-(a, b).v); }

//--- oper-no-new-names.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t operator**(int32_t n) { return n; } };
int main() { }

//--- oper-dot.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t operator.() { return 1; } };
int main() { }

//--- oper-scope.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { }; int32_t operator::(const A& a, const A& b) { return 1; }
int main() { }

//--- oper-ternary.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t operator?:(int32_t n) { return n; } };
int main() { }

//--- oper-comma.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v; }; A operator,(const A& a, const A& b) { return A{a.v + b.v}; }
int main() { A a{1}; A b{2}; std::println("{}", (a, b).v); }

//--- oper-logical.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { bool v; }; bool operator&&(const A& a, const A& b) { return a.v; }
int main() { A a{true}; A b{false}; std::println("{}", a && b); }

//--- oper-new-delete.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { static void* operator new(size_t n) { return nullptr; } };
int main() { }

//--- oper-assign-nonmember.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { }; A& operator=(A& a, int32_t n) { return a; }
int main() { }

//--- oper-subscript-nonmember.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { }; int32_t operator[](A& a, int32_t n) { return n; }
int main() { }

//--- oper-call-nonmember.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { }; int32_t operator()(A& a, int32_t n) { return n; }
int main() { }

//--- oper-arrow-nonmember.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct B { int32_t v = 1; }; struct A { B* p; }; B* operator->(const A& a) { return a.p; }
int main() { }

//--- oper-compound-value.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v = 1; }; void operator+=(A& a, int32_t n) { a.v += n; }
int main() { A a; a += 2; std::println("{}", a.v); }

//--- oper-assign-hidden-in-derived.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v = 0; A& operator=(int32_t n) { v = n; return *this; } }; struct B : A { };
int main() { B b; b = 3; }

//--- oper-assign-hidden-using.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v = 0; A& operator=(int32_t n) { v = n; return *this; } }; struct B : A { using A::operator=; };
int main() { B b; b = 3; std::println("{}", b.v); }

//--- oper-assign-virtual.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct B { int32_t v = 0; virtual int32_t operator=(int32_t n) { v = n; return v; } virtual B& operator=(const B& b) { std::println("B"); return *this; } };
struct D : B { int32_t operator=(int32_t n) override { std::println("D int"); return n; } D& operator=(const B& b) override { std::println("D from B"); return *this; } };
int main() { D d1; D d2; B& b = d1; b = 99; b = d2; d1 = d2; }

//--- oper-call-many.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t operator()() const { return 0; } int32_t operator()(int32_t a, int32_t b, int32_t c) const { return a + b + c; } template <typename... Ts> size_t operator()(std::string_view s, const Ts&... ts) const { return sizeof...(ts); } };
int main() { A a; std::println("{} {} {}", a(), a(1, 2, 3), a("x", 1, 2.5)); }

//--- oper-subscript-zero.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t operator[]() const { return 7; } int32_t operator[](int32_t a, int32_t b) const { return a * b; } };
int main() { A a; std::println("{} {}", a[], a[3, 4]); }

//--- oper-subscript-pack.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { template <typename... Ts> size_t operator[](Ts... ts) const { return sizeof...(ts); } };
int main() { A a; std::println("{} {}", a[1], a[1, 2, 3]); }

//--- oper-subscript-braces.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct K { int32_t a; int32_t b; }; struct A { int32_t operator[](const K& k) const { return k.a + k.b; } };
int main() { A a; std::println("{}", a[{1, 2}]); }

//--- oper-subscript-on-builtin.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct X { int32_t operator[](int32_t n) { return n; } };
int main() { X x; std::array<int32_t, 3> a = {1, 2, 3}; std::println("{} {}", x[1], a[x[1]]); }

//--- oper-arrow-chain.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct V { int32_t n = 7; }; struct A { V v; V* operator->() { return &v; } }; struct B { A a; A& operator->() { return a; } }; struct C { B b; B& operator->() { return b; } };
int main() { C c; std::println("{} {}", c->n, c.operator->().operator->().operator->()->n); }

//--- oper-arrow-params.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t* operator->(int32_t n) { return nullptr; } };
int main() { }

//--- oper-arrow-returns-int.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t operator->() { return 1; } };
int main() { A a; int32_t n = a->x; }

//--- oper-inc-both.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct X { int32_t v = 0; X& operator++() { v += 1; std::println("pre"); return *this; } X operator++(int32_t) { X o = *this; v += 10; std::println("post"); return o; } };
struct Y { int32_t v = 0; }; Y& operator++(Y& y) { std::println("free pre"); return y; } Y operator++(Y& y, int32_t) { std::println("free post"); return y; }
int main() { X a; Y b; ++a; a++; ++b; b++; a.operator++(); a.operator++(0); operator++(b); operator++(b, 0); std::println("{}", a.v); }

//--- oper-inc-marker-value.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct X { int32_t operator++(int32_t n) { return n; } };
int main() { X a; std::println("{} {}", a++, a.operator++(9)); }

//--- oper-inc-marker-type.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct X { X operator++(int64_t) { return X{}; } };
int main() { }

//--- oper-inc-marker-default.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct X { X operator++(int32_t n = 0) { return X{}; } };
int main() { }

//--- oper-inc-post-only.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct X { X operator++(int32_t) { return X{}; } };
int main() { X x; ++x; }

//--- oper-inc-pre-only.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct X { X& operator++() { return *this; } };
int main() { X x; x++; }

//--- oper-cannot-overload-by-return.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v; }; int32_t operator+(const A& a, const A& b) { return 1; } bool operator+(const A& a, const A& b) { return true; }
int main() { }

//--- oper-plus-does-not-give-compound.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v; A operator+(const A& o) const { return A{v + o.v}; } };
int main() { A a{1}; a += a; }

//--- oper-inc-not-from-plus.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v; A& operator+=(int32_t n) { v += n; return *this; } };
int main() { A a{1}; ++a; }

//--- oper-explicit-object.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v; A operator+(this const A& self, int32_t n) { return A{self.v + n}; } int32_t operator()(this const A& self, int32_t n) { return self.v * n; } int32_t operator[](this const A& self, int32_t n) { return self.v - n; } };
int main() { A a{5}; std::println("{} {} {}", (a + 1).v, a(2), a[3]); }

//--- oper-constexpr.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v; constexpr A operator+(const A& o) const { return A{v + o.v}; } };
int main() { constexpr A a = A{1} + A{2}; static_assert(a.v == 3); std::println("{}", a.v); }

//--- oper-template.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template <typename T> struct V { T v; }; template <typename T, typename U> int64_t operator+(const V<T>& a, const V<U>& b) { return int64_t(a.v) + int64_t(b.v); }
int main() { V<int32_t> a{1}; V<int64_t> b{2}; std::println("{}", a + b); }

//--- oper-address-of-operator.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v; }; int32_t operator+(const A& a, const A& b) { return a.v + b.v; }
using F = int32_t (*)(const A&, const A&);
int main() { F p = operator+; F q = &operator+; std::println("{} {}", p(A{1}, A{2}), q(A{3}, A{4})); }

//--- oper-conversion-call.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v; operator int32_t() const { return v; } };
int main() { A a{3}; std::println("{}", a.operator int32_t()); }

//--- oper-virtual.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct B { virtual int32_t operator()(int32_t n) const { return n; } virtual int32_t operator+(int32_t n) const { return n; } }; struct D : B { int32_t operator()(int32_t n) const override { return n * 2; } int32_t operator+(int32_t n) const override { return n * 3; } };
int main() { D d; const B& b = d; std::println("{} {}", b(2), b + 2); }

//--- oper-enum.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
enum class E : int32_t { A = 1, B = 2 }; E operator|(E a, E b) { return static_cast<E>(static_cast<int32_t>(a) | static_cast<int32_t>(b)); } E& operator|=(E& a, E b) { a = a | b; return a; }
int main() { E e = E::A; e |= E::B; std::println("{}", static_cast<int32_t>(e)); }

//--- oper-shortcircuit-lost.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { bool v; explicit operator bool() const { return v; } };
bool say() { std::println("say"); return true; }
int main() { A a{false}; if (a && say()) { } A b{true}; if (b || say()) { } }

//--- oper-spaceship-nonmember.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v; }; std::strong_ordering operator<=>(const A& a, const A& b) { return a.v <=> b.v; }
int main() { A a{1}; A b{2}; std::println("{} {} {}", a < b, a >= b, a <= b); }

//--- oper-co-await.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { }; int32_t operator co_await(A a) { return 1; }
int main() { }

//--- built-assign-compound-bool.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
int main() { bool b = true; b &= false; std::println("{}", b); }

//--- built-ptr-arith-class-index.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct I { int32_t v; operator int32_t() const { return v; } };
int main() { std::array<int32_t, 3> a = {1, 2, 3}; I i{1}; std::println("{}", a[i]); }

//--- built-not-class.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct B { bool v; explicit operator bool() const { return v; } };
int main() { B b{true}; std::println("{} {} {}", !b, b && b, b || b); }

//--- built-enum-ternary.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
enum class E { A, B };
int main() { bool c = true; E e = c ? E::A : E::B; std::println("{} {}", e == E::A, e < E::B); }

//--- built-function-pointer-compare.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
int32_t f() { return 1; } int32_t g() { return 1; }
int main() { auto p = f; auto q = g; std::println("{} {}", p == f, p != nullptr); }

//--- built-nullptr-compare.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
int main() { std::println("{} {}", nullptr == nullptr, nullptr != nullptr); }

//--- lit-integer.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
constexpr unsigned long long operator""_km(unsigned long long n) { return n * 1000; }
int main() { std::println("{}", 3_km); }

//--- lit-float.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
long double operator""_half(long double d) { return d / 2; }
int main() { std::println("{}", double(3.0_half)); }

//--- lit-string.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
size_t operator""_len(const char* s, size_t n) { return n; }
int main() { std::println("{}", "abc"_len); }

//--- lit-char.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
int32_t operator""_code(char c) { return int32_t(uint8_t(c)); }
int main() { std::println("{}", 'a'_code); }

//--- lit-suffix-unknown.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
int main() { auto n = 3_zz; }

//--- lit-std-s.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
using namespace std::string_literals;
int main() { auto s = "abc"s; std::println("{}", s.size()); }

//--- oper-unary-amp.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v; int32_t operator&() const { return 5; } };
int main() { A a{1}; std::println("{}", &a); }
