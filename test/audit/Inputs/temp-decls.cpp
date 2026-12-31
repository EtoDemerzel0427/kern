// The C++ twins of test/audit/temp-decls.kn, for utils/audit.py --cxx.

//--- class-members.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T, size_t N> struct Arr { std::array<T, N> v; size_t size() const { return N; } T& operator[](size_t i) { return v[i]; } };
int main() { Arr<int32_t, 3> a{std::array<int32_t, 3>{1, 2, 3}}; a[1] = 7; std::println("{} {}", a[1], a.size()); }

//--- class-out-of-class-member.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct A { T f(T x); };
template<typename T> T A<T>::f(T x) { return x; }
int main() { return A<int32_t>{}.f(0); }

//--- class-member-type-per-instance.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct A { enum class E { X, Y }; struct I { T v; }; };
int main() { std::println("{} {}", std::is_same_v<A<int32_t>::E, A<char>::E>, sizeof(A<char>::I)); }

//--- class-static-member.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct A { static inline constinit int32_t n = 0; static constexpr size_t s = sizeof(T); };
int main() { A<int32_t>::n = 3; A<char>::n = 4; std::println("{} {} {}", A<int32_t>::n, A<char>::n, A<char>::s); }

//--- class-static-member-array.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct A { static constexpr std::array<T, 2> v{T{1}, T{2}}; };
int main() { std::println("{}", A<int32_t>::v[1]); }

//--- class-injected-name.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct A { T v; A* next; A copy() const { return *this; } A<T> copy2() const { return *this; } bool same(const A& o) const { return v == o.v; } };
int main() { A<int32_t> a{3, nullptr}; std::println("{} {}", a.copy().v, a.same(a.copy2())); }

//--- class-trailing-requires-member.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct A { T v; int32_t f() const requires (sizeof(T) == 1) { return 1; } int32_t f() const requires (sizeof(T) == 4) { return 4; } };
int main() { std::println("{} {}", A<char>{'a'}.f(), A<int32_t>{1}.f()); }

//--- class-trailing-requires-none.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct A { T v; int32_t f() const requires (sizeof(T) == 1) { return 1; } };
int main() { return A<int32_t>{1}.f(); }

//--- class-union-template.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename A, typename B> union U { A a; B b; };
int main() { U<int32_t, char> u{.a = 65}; std::println("{} {}", u.a, sizeof(U<char, double>)); }

//--- mem-template-basic.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct S { int32_t n; template<typename T> T add(T x) const { return x + static_cast<T>(n); } };
int main() { S s{2}; std::println("{} {} {}", s.add(3), s.add(1.5), s.add<int64_t>(4)); }

//--- mem-template-in-template.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct S { T n; template<typename U> auto add(U x) const { return static_cast<U>(n) + x; } };
int main() { S<int32_t> s{2}; std::println("{} {}", s.add(3), s.add(1.5)); }

//--- mem-template-shadow-param.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct S { template<typename T> T f(T x) { return x; } };
int main() { return S<int32_t>{}.f(0); }

//--- mem-template-virtual.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct S { template<typename T> virtual T f(T x) { return x; } };
int main() { return S{}.f(0); }

//--- mem-template-not-override.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct B { virtual int32_t f(int32_t x) { return 1; } }; struct D : B { template<typename T> int32_t f(T x) { return 2; } };
int main() { D d{}; B& b = d; std::println("{} {}", b.f(1), d.f(1)); }

//--- mem-template-destructor.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct S { template<typename T> ~S() {} };
int main() { return 0; }

//--- mem-template-copy-ctor.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct S { int32_t n = 0; S() {} template<typename T> S(const T& x) : n(5) {} };
int main() { S a; S b = a; S c{1}; std::println("{} {}", b.n, c.n); }

//--- mem-template-assign.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct S { int32_t n = 0; template<typename T> S& operator=(const T& x) { n = 5; return *this; } };
int main() { S a{}; S b{3}; a = b; std::println("{}", a.n); a = 2; std::println("{}", a.n); }

//--- mem-template-greedy-ctor.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct S { int32_t n = 0; S() {} S(const S& o) : n(1) {} template<typename T> S(T&& x) : n(5) {} };
int main() { S a; S b{a}; const S c{}; S d{c}; std::println("{} {}", b.n, d.n); }

//--- mem-template-conversion.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct S { template<typename T> operator T() const { return T(7); } };
int main() { int32_t a = S{}; double b = S{}; std::println("{} {}", a, b); }

//--- mem-template-and-plain.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct S { int32_t f(int32_t) { return 1; } template<typename T> int32_t f(T) { return 2; } };
int main() { S s; std::println("{} {} {}", s.f(1), s.f('c'), s.f<>(1)); }

//--- mem-template-local.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
int main() { struct S { template<typename T> T f(T x) { return x; } }; return S{}.f(0); }

//--- mem-template-static.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct S { template<int32_t N> static int32_t f() { return N; } };
int main() { std::println("{}", S::f<3>()); }

//--- mem-template-operator-call.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct S { template<typename... T> size_t operator()(T...) const { return sizeof...(T); } };
int main() { std::println("{}", S{}(1, 'c', 2.0)); }

//--- mem-template-inherited.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct B { template<typename T> int32_t f(T) { return 1; } }; struct D : B { using B::f; int32_t f(char) { return 2; } };
int main() { D d; std::println("{} {}", d.f(1), d.f('c')); }

//--- mem-template-private.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
class S { template<typename T> int32_t f(T) { return 1; } };
int main() { return S{}.f(1); }

//--- mem-template-overload-constraint.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct S { template<typename T> requires (sizeof(T) == 1) int32_t f(T) { return 1; } template<typename T> requires (sizeof(T) == 4) int32_t f(T) { return 4; } };
int main() { S s; std::println("{} {}", s.f('c'), s.f(1)); }

//--- mem-template-same-twice.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct S { template<typename T> int32_t f(T) { return 1; } template<typename U> int32_t f(U) { return 2; } };
int main() { return 0; }

//--- ma-basic.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct S { template<typename T> using P = T*; };
int main() { int32_t x = 3; S::P<int32_t> p = &x; std::println("{}", *p); }

//--- ma-inside.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct S { template<typename T> using V = std::vector<T>; V<int32_t> v; V<char> f() const { return V<char>{{'a'}}; } };
int main() { S s{S::V<int32_t>{{1, 2}}}; std::println("{} {}", s.v.size(), s.f().size()); }

//--- ma-dependent.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct S { template<typename T> using P = T*; };
template<typename A> int32_t f(typename A::template P<int32_t> p) { return *p; }
int main() { int32_t x = 3; std::println("{}", f<S>(&x)); }

//--- ma-of-template.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct S { template<typename U> using R = S<U>; T v; };
int main() { S<int32_t>::R<char> r{'x'}; std::println("{}", r.v); }

//--- ma-rebind-dependent.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct A { using value_type = T; template<typename U> using rebind = A<U>; T v; };
template<typename X> auto f(X x) { using C = typename X::template rebind<char>; return C{'q'}; }
int main() { std::println("{}", f(A<int32_t>{1}).v); }

//--- ma-uses-class-param.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct S { template<typename U> using P = std::pair<T, U>; };
int main() { S<int32_t>::P<char> p{1, 'c'}; std::println("{} {}", p.first, p.second); }

//--- ma-inherited.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct B { template<typename T> using P = T*; }; struct D : B { P<int32_t> p; };
int main() { int32_t x = 4; D d{B{}, &x}; D::P<int32_t> q = d.p; std::println("{}", *q); }

//--- ma-private.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
class S { template<typename T> using P = T*; };
int main() { S::P<int32_t> p = nullptr; return 0; }

//--- ma-constrained.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct S { template<typename T> requires (sizeof(T) == 4) using P = T*; };
int main() { S::P<int32_t> p = nullptr; S::P<char> q = nullptr; return 0; }

//--- ma-in-concept.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct S { template<typename T> using P = T*; }; struct N { };
template<typename T> concept HasP = requires { typename T::template P<int32_t>; };
int main() { std::println("{} {}", HasP<S>, HasP<N>); }

//--- ma-value-param.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct S { template<size_t N> using A = std::array<char, N>; };
int main() { std::println("{}", sizeof(S::A<5>)); }

//--- mv-basic.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct S { template<typename T> static constexpr size_t size = sizeof(T); };
int main() { std::println("{} {}", S::size<char>, S::size<int64_t>); }

//--- mv-uses-class-param.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct S { template<typename U> static constexpr bool same = std::is_same_v<T, U>; };
int main() { std::println("{} {}", S<char>::same<char>, S<char>::same<int32_t>); }

//--- mv-inside.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct S { template<typename T> static constexpr size_t size = sizeof(T); size_t f() const { return size<char> + size<int32_t>; } };
int main() { std::println("{}", S{}.f()); }

//--- mv-dependent.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct S { template<typename T> static constexpr size_t size = sizeof(T); };
template<typename X> size_t f() { return X::template size<int32_t>; }
int main() { std::println("{}", f<S>()); }

//--- mv-specialize-partial.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct S { template<typename T> static constexpr bool ptr = false; template<typename T> static constexpr bool ptr<T*> = true; };
int main() { std::println("{} {}", S::ptr<int32_t>, S::ptr<int32_t*>); }

//--- mv-specialize-full.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct S { template<typename T> static constexpr bool is = false; template<> constexpr bool is<int32_t> = true; };
int main() { std::println("{} {}", S::is<int32_t>, S::is<char>); }

//--- mv-mutable.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct S { template<typename T> static inline constinit int32_t count = 0; };
int main() { S::count<char> = 3; S::count<int32_t> = 4; std::println("{} {}", S::count<char>, S::count<int32_t>); }

//--- mv-not-static.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct S { template<typename T> int32_t v = 0; };
int main() { return 0; }

//--- mc-basic.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct S { template<typename T> struct Box { T v; T get() const { return v; } }; };
int main() { S::Box<int32_t> b{3}; std::println("{}", b.get()); }

//--- mc-in-template.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct S { template<typename U> struct Two { T a; U b; }; Two<char> t; };
int main() { S<int32_t> s{S<int32_t>::Two<char>{1, 'c'}}; S<int32_t>::Two<double> d{2, 1.5}; std::println("{} {} {} {}", s.t.a, s.t.b, d.a, d.b); }

//--- mc-partial.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct S { template<typename T> struct R { static constexpr int32_t v = 0; }; template<typename T> struct R<T*> { static constexpr int32_t v = 1; }; };
int main() { std::println("{} {}", S::R<int32_t>::v, S::R<int32_t*>::v); }

//--- mc-full.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct S { template<typename T> struct R { static constexpr int32_t v = 0; }; template<> struct R<char> { static constexpr int32_t v = 1; }; };
int main() { std::println("{} {}", S::R<int32_t>::v, S::R<char>::v); }

//--- mc-deduce-arg.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct S { template<typename T> struct Box { T v; }; };
template<typename T> T get(S::Box<T> b) { return b.v; }
int main() { std::println("{}", get(S::Box<int32_t>{5})); }

//--- mc-dependent.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct S { template<typename T> struct Box { T v; }; };
template<typename X> int32_t f() { typename X::template Box<int32_t> b{6}; return b.v; }
int main() { std::println("{}", f<S>()); }

//--- mc-ctad.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct S { template<typename T> struct Box { T v; }; };
int main() { S::Box b{5}; std::println("{}", b.v); }

//--- mc-access-outer-private.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
class S { static constexpr int32_t k = 9; public: template<typename T> struct Box { int32_t get() const { return k; } }; };
int main() { std::println("{}", S::Box<char>{}.get()); }

//--- mc-virtual-hierarchy.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct F { struct Base { virtual int32_t call() = 0; virtual ~Base() = default; }; template<typename T> struct Impl : Base { T f; Impl(T g) : f(std::move(g)) {} int32_t call() override { return f(); } }; std::unique_ptr<Base> p; template<typename T> F(T f) : p(std::make_unique<Impl<T>>(std::move(f))) {} };
int main() { int32_t k = 4; F f{[k] { return k + 1; }}; std::println("{}", f.p->call()); }

//--- mc-private.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
class S { template<typename T> struct Box { T v; }; };
int main() { S::Box<int32_t> b{1}; return 0; }

//--- mc-inherited.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct B { template<typename T> struct Box { T v; }; }; struct D : B { Box<int32_t> b; };
int main() { D::Box<char> c{'x'}; std::println("{}", c.v); }

//--- mc-same-name-as-global.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct Box { T a; T b; }; struct S { template<typename T> struct Box { T a; }; Box<char> x; };
int main() { std::println("{} {}", sizeof(S), sizeof(Box<char>)); }

//--- mc-concept-in-class.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct S { template<typename T> concept C = true; };
int main() { return 0; }

//--- mc-nested-of-nested.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct S { template<typename T> struct A { template<typename U> struct B { T t; U u; }; }; };
int main() { S::A<int32_t>::B<char> b{1, 'c'}; std::println("{}{}", b.t, b.u); }

//--- var-pack-basic.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename... T> struct Tup { }; template<typename... T> size_t f(T...) { return sizeof...(T); }
int main() { Tup<> a; Tup<int32_t, char> b; std::println("{} {}", f(), f(1, 'c')); }

//--- var-expand-args.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
int32_t add(int32_t a, int32_t b, int32_t c) { return a + b * c; } template<typename... T> int32_t f(T... x) { return add((x + 1)...); }
int main() { std::println("{}", f(1, 2, 3)); }

//--- var-expand-nested.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename... T> int32_t sum(T... x) { return (x + ... + 0); } template<typename... T> int32_t f(T... x) { return sum(sum(x, sum(x...))...); }
int main() { std::println("{}", f(1, 2)); }

//--- var-expand-two-packs.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename... A> struct With { template<typename... B> static size_t f(std::pair<A, B>... p) { return sizeof...(p); } };
int main() { std::println("{}", With<int32_t, char>::f(std::pair<int32_t, char>{1, 'a'}, std::pair<char, char>{'b', 'c'})); }

//--- var-expand-length-mismatch.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename... A> struct T { }; template<typename... A, typename... B> auto f(T<A...>, T<B...>) { return T<std::pair<A, B>...>{}; }
int main() { f(T<int32_t>{}, T<int32_t, char>{}); }

//--- var-no-pack-in-pattern.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename... T> void f(T... x) { g(5...); }
int main() { f(1); }

//--- var-unexpanded.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename... T> void f(T... x) { int32_t y = x; }
int main() { f(1); }

//--- var-base-list.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename... B> struct All : B... { using B::operator()...; };
template<typename... B> All<B...> all(B... b) { return All<B...>{b...}; }
int main() { auto a = all([](int32_t x) { return x; }, [](std::string_view s) { return 100; }); std::println("{} {}", a(3), a("x")); }

//--- var-base-init.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t a; A(int32_t x) : a(x) {} }; struct B { int32_t b; B(int32_t x) : b(x + 1) {} };
template<typename... X> struct All : X... { All(int32_t v) : X(v)... {} };
int main() { All<A, B> x{4}; std::println("{} {}", x.a, x.b); }

//--- var-init-list.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename... T> int32_t f(T... x) { std::array<int32_t, sizeof...(T)> a{x...}; int32_t s = 0; for (int32_t v : a) { s = s * 10 + v; } return s; }
int main() { std::println("{}", f(1, 2, 3)); }

//--- var-lambda-capture.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename... T> int32_t f(T... x) { auto g = [x...] { return (x + ...); }; return g(); }
int main() { std::println("{}", f(1, 2, 3)); }

//--- var-lambda-init-capture.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename... T> int32_t f(T... x) { auto g = [...y = x + 1] { return (y + ...); }; return g(); }
int main() { std::println("{}", f(1, 2, 3)); }

//--- var-lambda-body.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename... T> int32_t f(T... x) { int32_t n = 0; ([&] { n = n * 10 + x; }(), ...); return n; }
int main() { std::println("{}", f(1, 2, 3)); }

//--- var-lambda-param.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename... T> int32_t f(T... x) { int32_t n = 0; ([&n](T y) { n = n * 10 + y; }(x), ...); return n; }
int main() { std::println("{}", f(1, 2, 3)); }

//--- var-lambda-both.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename... T> int32_t f(T... x) { int32_t n = 0; ([&] { n += x * (x + ...); }(), ...); return n; }
int main() { std::println("{}", f(1, 2, 3)); }

//--- var-lambda-own-name.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename... T> int32_t f(T... x) { int32_t n = 0; ([](int32_t x) { return x; }(1), ...); return n; }
int main() { std::println("{}", f(1, 2, 3)); }

//--- var-template-args.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename... T> size_t f() { return std::tuple_size_v<std::tuple<T..., char, T*...>>; }
int main() { std::println("{}", f<int32_t, char>()); }

//--- var-sizeof-value.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<int32_t... N> constexpr size_t n = sizeof...(N); int main() { std::println("{}", n<1, 2, 3>); }

//--- var-fold-kinds.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename... T> void f(T... x) { std::println("{} {} {} {}", (x + ...), (... + x), (x - ... - 0), (0 - ... - x)); }
int main() { f(1, 2, 3); }

//--- var-fold-empty.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename... T> void f(T... x) { std::println("{} {}", (x && ...), (x || ...)); (x , ...); }
int main() { f(); }

//--- var-fold-empty-plus.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename... T> int32_t f(T... x) { return (x + ...); }
int main() { return f(); }

//--- var-fold-both-packs.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename... T> int32_t f(T... x) { return (x + ... + x); }
int main() { return f(1); }

//--- var-fold-needs-parens.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename... T> int32_t f(T... x) { return (x * 2 + ...); }
int main() { return f(1); }

//--- var-fold-mixed-op.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename... T> int32_t f(T... x) { return (x + ... * 1); }
int main() { return f(1); }

//--- var-fold-order.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
int32_t p(int32_t x) { std::println("{}", x); return x; } template<typename... T> void f(T... x) { (p(x), ...); }
int main() { f(3, 1, 2); }

//--- var-fn-type-pack.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename R, typename... A> using Fn = R (*)(A...); template<typename R, typename... A> size_t f(Fn<R, A...> g) { return sizeof...(A); } int32_t h(int32_t, char) { return 0; }
int main() { std::println("{}", f(&h)); }

//--- var-pack-default.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename... T = int32_t> struct A { };
int main() { return 0; }

//--- var-using-pack.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t f(int32_t) { return 1; } }; struct B { int32_t f(char) { return 2; } };
template<typename... X> struct All : X... { using X::f...; };
int main() { All<A, B> a; std::println("{} {}", a.f(1), a.f('c')); }

//--- var-attribute-pack.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename... T> struct A { static constexpr size_t n = (sizeof(T) + ... + 0); }; int main() { std::println("{}", A<char, int32_t>::n); }

//--- part-pattern-kinds.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct K { static constexpr int32_t v = 0; }; template<typename T> struct K<T*> { static constexpr int32_t v = 1; }; template<typename T> struct K<T&> { static constexpr int32_t v = 2; }; template<typename T, size_t N> struct K<std::array<T, N>> { static constexpr int32_t v = 3; }; template<typename T> struct K<const T> { static constexpr int32_t v = 4; };
int main() { std::println("{}{}{}{}{}", K<char>::v, K<char*>::v, K<char&>::v, K<std::array<char, 2>>::v, K<const char>::v); }

//--- part-most-special.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename A, typename B> struct K { static constexpr int32_t v = 0; }; template<typename A> struct K<A, A> { static constexpr int32_t v = 1; }; template<typename A> struct K<A*, A*> { static constexpr int32_t v = 2; };
int main() { std::println("{}{}{}", K<char, bool>::v, K<char, char>::v, K<char*, char*>::v); }

//--- part-ambiguous.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename A, typename B> struct K { static constexpr int32_t v = 0; }; template<typename A> struct K<A, char> { static constexpr int32_t v = 1; }; template<typename A> struct K<char, A> { static constexpr int32_t v = 2; };
int main() { std::println("{}", K<char, char>::v); }

//--- part-same-as-primary.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename A, typename B> struct K { }; template<typename C, typename D> struct K<C, D> { };
int main() { return 0; }

//--- part-same-but-constrained.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename A> struct K { static constexpr int32_t v = 0; }; template<typename C> requires (sizeof(C) == 1) struct K<C> { static constexpr int32_t v = 1; };
int main() { std::println("{}{}", K<char>::v, K<int32_t>::v); }

//--- part-param-not-deducible.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename A> struct K { }; template<typename C, typename D> struct K<C*> { };
int main() { return 0; }

//--- part-default-arg.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename A> struct K { }; template<typename C = char> struct K<C*> { };
int main() { return 0; }

//--- part-uses-default.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename A, typename B = int32_t> struct K { static constexpr int32_t v = 0; }; template<typename A> struct K<A> { static constexpr int32_t v = 1; };
int main() { std::println("{}{}", K<char>::v, K<char, char>::v); }

//--- part-after-use.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename A> struct K { static constexpr int32_t v = 0; }; constexpr int32_t x = K<char*>::v; template<typename A> struct K<A*> { static constexpr int32_t v = 1; };
int main() { std::println("{}", x); }

//--- part-twice.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename A> struct K { }; template<typename A> struct K<A*> { }; template<typename B> struct K<B*> { };
int main() { return 0; }

//--- part-value-expr.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<int32_t A, int32_t B> struct K { }; template<int32_t A> struct K<A, A + 1> { };
int main() { return 0; }

//--- part-value-type-depends.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T, T V> struct K { }; template<typename T> struct K<T, 1> { };
int main() { return 0; }

//--- part-value.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<int32_t A, int32_t B> struct K { static constexpr int32_t v = 0; }; template<int32_t A> struct K<A, 3> { static constexpr int32_t v = A; }; template<int32_t A> struct K<A, A> { static constexpr int32_t v = -1; };
int main() { std::println("{} {} {}", K<1, 2>::v, K<5, 3>::v, K<7, 7>::v); }

//--- part-pack.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename... T> struct L { static constexpr size_t v = 0; }; template<typename H, typename... T> struct L<H, T...> { static constexpr size_t v = 1 + L<T...>::v; };
int main() { std::println("{}", L<char, char, int32_t>::v); }

//--- part-members-separate.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct K { int32_t a; int32_t f() { return 1; } }; template<typename T> struct K<T*> { int32_t b; };
int main() { K<char*> k{3}; std::println("{}", k.b); return k.f(); }

//--- part-variable.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> constexpr int32_t v = 0; template<typename T> constexpr int32_t v<T*> = 1 + v<T>; template<> constexpr int32_t v<char> = 10;
int main() { std::println("{} {} {}", v<bool>, v<bool**>, v<char*>); }

//--- part-function.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> int32_t f(T) { return 1; } template<typename T> int32_t f<T*>(T*) { return 2; }
int main() { return 0; }

//--- part-alias.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> using A = T; template<typename T> using A<T*> = T;
int main() { return 0; }

//--- fn-overload-two.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> int32_t f(T) { return 1; } template<typename T> int32_t f(T*) { return 2; } template<typename T> int32_t f(const T*) { return 3; }
int main() { int32_t x = 0; const int32_t y = 0; std::println("{}{}{}", f(x), f(&x), f(&y)); }

//--- fn-order-ref.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> int32_t f(T&) { return 1; } template<typename T> int32_t f(const T&) { return 2; } template<typename T> int32_t g(T&&) { return 1; } template<typename T> int32_t g(T&) { return 2; }
int main() { int32_t x = 0; const int32_t y = 0; std::println("{}{}{}{}", f(x), f(y), f(1), g(x)); }

//--- fn-order-value-ref-ambiguous.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> int32_t f(T) { return 1; } template<typename T> int32_t f(T&) { return 2; }
int main() { int32_t x = 0; return f(x); }

//--- fn-order-same-type-params.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T, typename U> int32_t f(T, U) { return 1; } template<typename T> int32_t f(T, T) { return 2; }
int main() { std::println("{}{}", f(1, 2), f(1, 'c')); }

//--- fn-order-cross-ambiguous.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> int32_t f(T, int32_t) { return 1; } template<typename T> int32_t f(int32_t, T) { return 2; }
int main() { return f(1, 2); }

//--- fn-order-pack.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> int32_t f(T) { return 1; } template<typename... T> int32_t f(T...) { return 2; } template<typename T, typename... U> int32_t f(T, U...) { return 3; }
int main() { std::println("{}{}{}", f(1), f(1, 2), f()); }

//--- fn-order-nested.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> int32_t f(T) { return 1; } template<typename T> int32_t f(std::vector<T>) { return 2; } template<typename T> int32_t f(std::vector<std::vector<T>>) { return 3; }
int main() { std::println("{}{}{}", f(1), f(std::vector<int32_t>{}), f(std::vector<std::vector<int32_t>>{})); }

//--- fn-order-default-arg.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> int32_t f(T) { return 1; } template<typename T> int32_t f(T, int32_t x = 1) { return 2; }
int main() { return f(1); }

//--- fn-order-nondeduced.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct I { using type = T; }; template<typename T> int32_t f(T, T) { return 1; } template<typename T> int32_t f(T, typename I<T>::type) { return 2; }
int main() { std::println("{}", f(1, 1)); }

//--- fn-order-return-only.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> T f(int32_t) { return T{1}; } template<typename T> T* f(int32_t) { return nullptr; }
int main() {  }

//--- fn-order-constraint.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> concept A = sizeof(T) > 0; template<typename T> concept B = A<T> && sizeof(T) == 4; template<A T> int32_t f(T) { return 1; } template<B T> int32_t f(T) { return 2; }
int main() { std::println("{}{}", f(1), f('c')); }

//--- fn-order-constraint-swapped-params.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> concept C = true; template<C T, typename U> int32_t f(T, U) { return 1; } template<typename T, C U> int32_t f(U, T) { return 2; }
int main() { return f(1, 2); }

//--- fn-order-member.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct S { template<typename T> int32_t operator+(T) const { return 1; } }; template<typename T> int32_t operator+(S, T*) { return 2; }
int main() { int32_t x = 0; std::println("{}", S{} + &x); }

//--- fn-order-explicit-args.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> int32_t f() { return 1; } template<typename T, typename U = char> int32_t f() { return 2; }
int main() { return f<int32_t>(); }

//--- fn-recursion.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> size_t f(T) { return 1; } template<typename T> size_t f(T* p) { return 1 + f(*p); }
int main() { int32_t x = 0; int32_t* p = &x; std::println("{}", f(&p)); }

//--- fn-explicit-spec.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> int32_t f(T) { return 1; } template<> int32_t f<char>(char) { return 2; }
int main() { return f('c'); }

//--- fn-nontemplate-same-sig.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> int32_t f(T) { return 1; } int32_t f(int32_t) { return 2; }
int main() { std::println("{}{}{}", f(1), f<int32_t>(1), f<>(1)); }

//--- fr-fn-in-template.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> class A { T v; public: A(T x) : v(x) {} friend T get(const A& a) { return a.v; } };
int main() { std::println("{} {}", get(A<int32_t>(3)), get(A<char>('c'))); }

//--- fr-template-fn.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
class A { int32_t v = 4; template<typename T> friend T get(const A& a); };
template<typename T> T get(const A& a) { return static_cast<T>(a.v); }
int main() { std::println("{} {}", get<int32_t>(A{}), get<double>(A{})); }

//--- fr-one-instance.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> T get(const auto& a, int32_t) { return static_cast<T>(a.v); } template<typename T> T get(const auto& a, char) { return static_cast<T>(a.v); }
class A { int32_t v = 4; friend int32_t get<int32_t>(const A& a, char); };
int main() { std::println("{}", get<int32_t>(A{}, 'c')); }

//--- fr-one-instance-only.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> T get(const auto& a) { return static_cast<T>(a.v); }
class A { int32_t v = 4; friend int32_t get<int32_t>(const A& a); };
int main() { std::println("{}", get<int32_t>(A{})); }

//--- fr-one-instance-other.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> T get(const auto& a) { return static_cast<T>(a.v); }
class A { int32_t v = 4; friend int32_t get<int32_t>(const A& a); };
int main() { std::println("{}", get<double>(A{})); }

//--- fr-one-instance-deduced.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> int32_t get(const T& a) { return a.v; }
class A { int32_t v = 4; friend int32_t get<>(const A& a); }; class B { int32_t v = 5; friend int32_t get<B>(const B& a); };
int main() { std::println("{} {}", get(A{}), get(B{})); }

//--- fr-one-instance-in-template.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> int32_t get(const T& a) { return a.v; }
template<typename T> class A { T v = 4; friend int32_t get<>(const A& a); };
int main() { std::println("{}", get(A<int32_t>{})); }

//--- fr-one-instance-none.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> int32_t get(T* a) { return 1; }
class A { int32_t v = 4; friend int32_t get<>(const A& a); };
int main() { return 0; }

//--- fr-class-template.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct P { template<typename U> static int32_t get(const U& a) { return a.v; } };
class A { int32_t v = 4; template<typename T> friend struct P; };
int main() { std::println("{}", P<char>::get(A{})); }

//--- fr-class-instance.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct P { template<typename U> static int32_t get(const U& a) { return a.v; } };
class A { int32_t v = 4; friend struct P<char>; };
int main() { std::println("{}", P<char>::get(A{})); }

//--- fr-class-instance-other.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct P { template<typename U> static int32_t get(const U& a) { return a.v; } };
class A { int32_t v = 4; friend struct P<char>; };
int main() { std::println("{}", P<bool>::get(A{})); }

//--- fr-param.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> class A { int32_t v = 4; friend T; }; struct B { int32_t get(const A<B>& a) { return a.v; } };
int main() { std::println("{}", B{}.get(A<B>{})); }

//--- fr-param-builtin.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> class A { public: int32_t v = 4; friend T; };
int main() { std::println("{}", A<int32_t>{}.v); }

//--- fr-member-of-template.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct P { int32_t get(const auto& a) { return a.v; } };
class A { int32_t v = 4; friend int32_t P<char>::get(const A& a); };
int main() { return 0; }

//--- fr-member-of-instance.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
class A;
template<typename T> struct P { T* p; int32_t get(const T& a) { return a.v; } };
class A { int32_t v = 4; friend int32_t P<A>::get(const A& a); };
int main() { std::println("{}", P<A>{}.get(A{})); }

//--- fr-all-members-of-template.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct P { int32_t get(const T& a) { return a.v; } };
class A { int32_t v = 4; template<typename T> friend int32_t P<T>::get(const T& a); };
int main() { std::println("{}", P<A>{}.get(A{})); }

//--- fr-member-template.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct P { template<typename T> int32_t get(const T& a) { return a.v; } };
class A { int32_t v = 4; template<typename T> friend int32_t P::get(const T& a); };
int main() { std::println("{}", P{}.get(A{})); }

//--- fr-template-defined-in-class.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
class A { int32_t v = 4; template<typename T> friend T get(const A& a, T x) { return a.v + x; } };
int main() { std::println("{}", get(A{}, 3)); }

//--- fr-template-defined-in-template.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> class A { T v; public: A(T x) : v(x) {} template<typename U> friend U get(const A& a, U x) { return a.v + x; } };
int main() { std::println("{} {}", get(A<int32_t>(1), 3), get(A<double>(1.5), 1.0)); }

//--- fr-operator-in-template.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> class A { T v; public: A(T x) : v(x) {} friend A operator+(A a, A b) { return A(a.v + b.v); } T get() const { return v; } };
int main() { std::println("{}", (A<int32_t>(1) + 2).get()); }

//--- fr-template-all-instances.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> class A { T v = T(1); template<typename U> friend class A; public: template<typename U> U from(const A<U>& o) { return o.v; } };
int main() { std::println("{}", A<int32_t>{}.from(A<char>{}) == '\x01'); }

//--- fr-same-class-other-instance.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> class A { T v = 1; public: template<typename U> U from(const A<U>& o) { return o.v; } };
int main() { std::println("{}", A<int32_t>{}.from(A<bool>{})); }

//--- fr-partial-spec.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct P { }; class A { template<typename T> friend struct P<T*>; };
int main() { return 0; }

//--- fr-specializations-too.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct P { }; class A { static constexpr int32_t v = 4; template<typename T> friend struct P; }; template<typename T> struct P<T*> { static constexpr int32_t x = A::v; };
int main() { std::println("{}", P<char*>::x); }

//--- fr-constrained-depends.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> class A { T v; public: A(T x) : v(x) {} friend int32_t f(A a) requires (sizeof(T) == 4) { return 1; } };
int main() { std::println("{}", f(A<int32_t>(1))); }

//--- fr-constrained-out.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> class A { T v; public: A(T x) : v(x) {} friend int32_t f(A a) requires (sizeof(T) == 4) { return 1; } };
int main() { return f(A<char>('c')); }

//--- fr-nontemplate-requires.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { friend int32_t f(A a) requires true { return 1; } };
int main() { return 0; }

//--- fr-injected-in-template.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> class L { T v = 7; friend class It; }; class It { public: int32_t f(const L<int32_t>& l) { return l.v; } };
int main() { std::println("{}", It{}.f(L<int32_t>{})); }

//--- al-equivalent.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> using Vec = std::vector<T>; template<typename T> int32_t f(Vec<T> v) { return static_cast<int32_t>(v.size()); }
int main() { std::println("{} {}", f(std::vector<int32_t>{{1, 2}}), std::is_same_v<Vec<char>, std::vector<char>>); }

//--- al-void-t.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename... T> using Void = void; template<typename T, typename U = void> struct Has { static constexpr bool v = false; }; template<typename T> struct Has<T, Void<typename T::type>> { static constexpr bool v = true; }; struct X { using type = char; };
int main() { std::println("{} {}", Has<X>::v, Has<int32_t>::v); }

//--- al-with-lambda.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> using Fn = T (*)(T); int32_t twice(int32_t x) { return 2 * x; }
int main() { Fn<int32_t> f = twice; std::println("{}", f(4)); }

//--- mc-partial-in-template.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct S { template<typename U, typename V> struct R { static constexpr int32_t v = 0; }; template<typename V> struct R<T, V> { static constexpr int32_t v = 1; }; template<typename V> struct R<char, V*> { static constexpr int32_t v = 2; }; };
int main() { std::println("{} {} {} {}", S<int32_t>::R<int32_t, char>::v, S<int32_t>::R<bool, char>::v, S<bool>::R<char, char*>::v, S<bool>::R<bool, bool>::v); }

//--- mc-full-in-template.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct S { template<typename U> struct R { T v; int32_t f() const { return 0; } }; template<> struct R<char> { T w; int32_t f() const { return 1 + int32_t(sizeof(T)); } }; };
int main() { S<int64_t>::R<char> a{1}; S<int32_t>::R<char> b{1}; S<int32_t>::R<bool> c{1}; std::println("{} {} {}", a.f(), b.f(), c.f()); }

//--- mc-pack-both.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename... Ts> struct Outer { template<typename... Us> struct Inner { std::tuple<Ts..., Us...> t; static constexpr size_t n = sizeof...(Ts) * 10 + sizeof...(Us); size_t sum(Ts... ts, Us... us) const { return (size_t{0} + ... + sizeof(ts)) + (size_t{0} + ... + sizeof(us)); } }; };
int main() { Outer<int32_t, char>::Inner<bool> x{std::tuple<int32_t, char, bool>{1, 'a', true}}; std::println("{} {} {}", x.n, x.sum(1, 'c', false), std::get<2>(x.t)); }

//--- mc-member-template-of-nested.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct S { template<typename U> struct B { template<typename V> int32_t size() const { return int32_t(sizeof(T) * 100 + sizeof(U) * 10 + sizeof(V)); } }; };
int main() { S<int32_t>::B<char> b{}; std::println("{} {}", b.size<int16_t>(), b.size<int64_t>()); }

//--- mc-three-deep.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename A> struct X { template<typename B> struct Y { template<typename C> struct Z { std::tuple<A, B, C> t; }; Z<char> z; }; };
int main() { X<int32_t>::Y<bool>::Z<double> q{std::tuple<int32_t, bool, double>{1, true, 2.5}}; X<int32_t>::Y<bool> y{X<int32_t>::Y<bool>::Z<char>{std::tuple<int32_t, bool, char>{2, false, 'z'}}}; std::println("{} {}", std::get<2>(q.t), std::get<2>(y.z.t)); }

//--- mc-same-type.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct S { template<typename U> struct B {}; };
int main() { std::println("{} {} {}", std::is_same_v<S<int32_t>::B<char>, S<int32_t>::B<char>>, std::is_same_v<S<int32_t>::B<char>, S<bool>::B<char>>, std::is_same_v<S<int32_t>::B<char>, S<int32_t>::B<bool>>); }

//--- mc-injected-name.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct S { template<typename U> struct Node { U v; Node* next = nullptr; Node<char>* other = nullptr; int32_t len() const { return next != nullptr ? 1 + next->len() : 1; } }; };
int main() { S<int32_t>::Node<int32_t> a{1}; S<int32_t>::Node<char> c{'x'}; S<int32_t>::Node<int32_t> b{2, &a, &c}; std::println("{} {}", b.len(), b.other->v); }

//--- mc-outer-name-inside.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct S { T t; template<typename U> struct B { S* owner; S<U>* second; T get() const { return owner->t; } }; };
int main() { S<int32_t> s{4}; S<char> c{'q'}; S<int32_t>::B<char> b{&s, &c}; std::println("{} {}", b.get(), b.second->t); }

//--- mc-static-member.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct S { template<typename U> struct B { static inline constinit int32_t n = 0; B() { ++n; } }; };
int main() { S<int32_t>::B<char> a{}; S<int32_t>::B<char> b{}; S<bool>::B<char> c{}; std::println("{} {}", S<int32_t>::B<char>::n, S<bool>::B<char>::n); }

//--- mc-enum-alias-inside.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct S { template<typename T> struct B { enum class K : uint8_t { a, b }; using V = T; struct In { V v; K k; }; In in; }; };
int main() { S::B<int32_t>::In i{3, S::B<int32_t>::K::b}; S::B<int32_t>::V v = i.v; std::println("{} {}", v, i.k == S::B<int32_t>::K::b); }

//--- mc-operator-friend.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct S { template<typename U> struct B { U v; friend bool operator==(const B& a, const B& b) { return a.v == b.v; } auto operator<=>(const B& o) const { return v <=> o.v; } }; };
int main() { S<int32_t>::B<int32_t> a{1}; S<int32_t>::B<int32_t> b{2}; std::println("{} {}", a == b, a < b); }

//--- mc-constrained.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct S { template<typename U> requires (sizeof(U) <= sizeof(T)) struct B { U v; }; };
int main() { S<int32_t>::B<char> ok{'a'}; S<char>::B<int32_t> bad{1}; return 0; }

//--- mc-default-arg.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct S { template<typename U = T, size_t N = sizeof(T)> struct B { U v; static constexpr size_t n = N; }; };
int main() { S<int64_t>::B<> b{5}; S<int64_t>::B<char> c{'x'}; std::println("{} {} {}", b.v, b.n, c.v); }

//--- mc-forward-only.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct S { template<typename T> struct B; template<typename T> struct B<T*> { T v; }; };
int main() { S::B<int32_t*> b{5}; std::println("{}", b.v); }

//--- mc-forward-only-bad.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct S { template<typename T> struct B; template<typename T> struct B<T*> { T v; }; };
int main() { S::B<int32_t> b{5}; return 0; }

//--- mc-dup.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct S { template<typename T> struct B {}; template<typename T> struct B {}; };
int main() { return 0; }

//--- mc-clash-field.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct S { template<typename T> struct B {}; int32_t B; };
int main() { return 0; }

//--- mc-named-as-class.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct S { template<typename T> struct S {}; };
int main() { return 0; }

//--- mc-shadow-param.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct S { template<typename T> struct B {}; };
int main() { return 0; }

//--- mc-shadow-param-inside.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct S { template<typename U> struct B { int32_t U; }; };
int main() { return 0; }

//--- mc-local.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
int main() { struct L { template<typename T> struct B {}; }; return 0; }

//--- ma-local.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
int main() { struct L { template<typename T> using P = T*; }; return 0; }

//--- mc-no-args.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct S { template<typename T> struct B { T v; }; };
int main() { S::B b; return 0; }

//--- mc-not-template.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct S { struct B { int32_t v; }; template<typename T> struct C {}; };
int main() { S::B<int32_t> b{1}; return 0; }

//--- mc-spec-of-other.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct G {}; struct S { template<> struct G<char> {}; };
int main() { return 0; }

//--- mc-spec-twice.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct S { template<typename T> struct G {}; template<> struct G<char> {}; template<> struct G<char> {}; };
int main() { S::G<char> g{}; return 0; }

//--- mc-deduce-in-template-member.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename X> struct S { template<typename U> struct B { U v; }; template<typename U> static U get(const B<U>& b) { return b.v; } template<typename U> static size_t two(std::vector<B<U>> v) { return v.size() * sizeof(U); } };
int main() { S<char>::B<int32_t> b{8}; std::println("{} {}", S<char>::get(b), S<char>::two(std::vector<S<char>::B<int16_t>>{{S<char>::B<int16_t>{1}}})); }

//--- mc-deduce-of-instance.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename X> struct S { template<typename U> struct B { U v; }; };
template<typename U> U get(const S<char>::B<U>& b) { return b.v; }
int main() { S<char>::B<int32_t> b{8}; std::println("{}", get(b)); }

//--- mc-deduce-dependent.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename X> struct S { template<typename U> struct B { U v; }; };
template<typename X, typename U> U get(const typename S<X>::template B<U>& b) { return b.v; }
int main() { S<char>::B<int32_t> b{8}; std::println("{}", get(b)); }

//--- mc-overload-shape.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct S { template<typename U> struct B { U v; }; template<typename U> using P = U*; };
template<typename U> int32_t f(const S::B<U>& b) { return 1; }
template<typename U> int32_t f(const S::B<U*>& b) { return 2; }
template<typename U> int32_t f(const S::B<S::P<S::P<U>>>& b) { return 3; }
int main() { int32_t x = 1; int32_t* p = &x; std::println("{} {} {}", f(S::B<char>{'a'}), f(S::B<int32_t*>{&x}), f(S::B<int32_t**>{&p})); }

//--- ma-deduce-through.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct S { template<typename U> using V = std::vector<U>; template<typename U> static size_t f(const V<U>& v) { return v.size() + sizeof(U); } };
template<typename U> size_t g(const S::V<U>& v) { return v.size() * sizeof(U); }
int main() { std::vector<int32_t> v{{1, 2, 3}}; std::println("{} {}", S::f(v), g(v)); }

//--- ma-redefinition-through.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct S { template<typename U> using P = U*; };
template<typename U> void g(S::P<U> v) {}
template<typename U> void g(U* v) {}
int main() { return 0; }

//--- ma-chain.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct S { template<typename U> using P = U*; template<typename U> using PP = P<P<U>>; template<typename U> using VP = std::vector<PP<U>>; };
int main() { std::println("{} {}", std::is_same_v<S::PP<char>, char**>, std::is_same_v<S::VP<char>, std::vector<char**>>); }

//--- ma-pack.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename... Ts> struct S { template<typename... Us> using T = std::tuple<Ts..., Us...>; };
int main() { S<int32_t, char>::T<bool> t{1, 'c', true}; std::println("{}", std::tuple_size_v<decltype(t)>); }

//--- ma-self-name.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct S { template<typename U> using P = P<U>*; };
int main() { return 0; }

//--- ma-class-scope-type.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct S { struct In { int32_t v; }; template<typename U> using P = std::pair<In, U>; P<char> p; };
int main() { S::P<bool> q{S::In{3}, true}; std::println("{} {}", q.first.v, q.second); }

//--- ma-swap-in-body.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename Alloc> struct traits { template<typename U> using rebind = typename Alloc::template rebind<U>::other; };
template<typename T> struct A { template<typename U> struct rebind { using other = A<U>; }; T v; };
int main() { traits<A<int32_t>>::rebind<char> x{'k'}; std::println("{}", x.v); }

//--- mv-in-template-spec.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct S { template<typename U> static constexpr int32_t v = 0; template<typename U> static constexpr int32_t v<U*> = 1; template<> constexpr int32_t v<T> = 2; };
int main() { std::println("{} {} {} {}", S<char>::v<char>, S<char>::v<int32_t>, S<char>::v<char*>, S<int32_t>::v<char>); }

//--- mv-through-object.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct S { template<typename U> static constexpr size_t v = sizeof(U); };
int main() { S s; std::println("{}", s.v<char>); }

//--- mv-in-lambda.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct S { template<typename U> static constexpr size_t v = sizeof(U); size_t f() const { auto g = [](auto x) { return v<decltype(x)>; }; return g(1) + g('c'); } };
int main() { std::println("{}", S{}.f()); }

//--- mv-no-args.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct S { template<typename U> static constexpr size_t v = sizeof(U); };
int main() { std::println("{}", S::v); }

//--- mv-private.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
class S { template<typename U> static constexpr size_t v = sizeof(U); };
int main() { std::println("{}", S::v<char>); }

//--- mv-inherited.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct B { template<typename U> static constexpr size_t v = sizeof(U); }; struct D : B { size_t f() const { return v<char>; } };
int main() { std::println("{} {}", D::v<int32_t>, D{}.f()); }

//--- mv-static-in-spec.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct S { template<typename T> static constexpr bool is = false; template<> static constexpr bool is<int32_t> = true; };
int main() { return 0; }

//--- mv-recursive.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct S { template<size_t N> static constexpr size_t fact = N * fact<N - 1>; template<> constexpr size_t fact<0> = 1; };
int main() { std::println("{}", S::fact<5>); }

//--- mc-less-than.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct S { static constexpr int32_t n = 3; template<typename T> struct n2 { }; };
int main() { int32_t x = 4; std::println("{}", S::n < x); }

//--- mc-new-expr.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct S { template<typename T> struct B { T v; B(T x) : v{x} {} T get() const { return v; } static B make(T x) { return B{x}; } }; };
int main() { auto p = std::make_unique<S::B<int32_t>>(4); auto q = S::B<char>::make('m'); std::println("{} {} {}", p->get(), q.get(), S::B<int32_t>{6}.get()); }

//--- mc-throws-in-body.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct S { template<typename T> struct B { T v; void f() { v.nope(); } }; };
int main() { S::B<int32_t> b{1}; b.f(); return 0; }

//--- fr-instance-operator.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> class Box; template<typename T> bool operator==(const Box<T>& a, const Box<T>& b); template<typename T> int32_t operator<=>(const Box<T>& a, const Box<T>& b); template<typename T> int32_t operator+(const Box<T>& a, T b);
template<typename T> class Box { T v; public: Box(T x) : v{x} {} friend bool operator==<T>(const Box& a, const Box& b); friend int32_t operator+ <>(const Box& a, T b); };
template<typename T> bool operator==(const Box<T>& a, const Box<T>& b) { return a.v == b.v; }
template<typename T> int32_t operator+(const Box<T>& a, T b) { return a.v + b; }
int main() { Box<int32_t> a{1}; Box<int32_t> b{2}; std::println("{} {}", a == b, a + 5); }

//--- fr-instance-in-template.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> bool same(const T& a, const T& b) { return a.v == b.v; }
template<typename T> class Box { T v; public: Box(T x) : v{x} {} friend bool same<Box>(const Box& a, const Box& b); };
int main() { Box<int32_t> a{1}; Box<int32_t> b{2}; std::println("{}", same(a, b)); }

//--- fr-instance-member.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct P { template<typename T> T get(const auto& a) const { return a.v; } template<typename T> int32_t one(const T& a) { return a.v; } };
class A { int32_t v = 4; friend int32_t P::get<int32_t>(const A& a) const; friend int32_t P::one(const A& a); };
int main() { std::println("{} {}", P{}.get<int32_t>(A{}), P{}.one(A{})); }

//--- fr-instance-member-other.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct P { template<typename T> T get(const auto& a) const { return a.v; } };
class A { int32_t v = 4; friend int32_t P::get<int32_t>(const A& a) const; };
int main() { std::println("{}", P{}.get<int64_t>(A{})); }

//--- fr-instance-member-const.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct P { template<typename T> T get(const auto& a) const { return a.v; } };
class A { int32_t v = 4; friend int32_t P::get<int32_t>(const A& a); };
int main() { return 0; }

//--- fr-instance-most-special.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> int32_t get(T a) { return 1; }
template<typename T> int32_t get(T* a) { return a->v; }
class A { int32_t v = 4; friend int32_t get<>(A* a); };
int main() { A a{}; std::println("{}", get(&a)); }

//--- fr-instance-body.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> int32_t get(T a) { return 1; }
class A { friend int32_t get<>(A* a) { return 2; } };
int main() { return 0; }

//--- fr-instance-template.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> int32_t get(T a) { return 1; }
class A { template<typename T> friend int32_t get<T>(T a); };
int main() { return 0; }

//--- fr-instance-unused-body.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> int32_t get(T a) { return a.nope(); }
class A { friend int32_t get<>(A* a); };
int main() { return 0; }

//--- fr-instance-not-template.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
int32_t get(int32_t a) { return 1; }
class A { friend int32_t get<int32_t>(int32_t a); };
int main() { return 0; }

//--- mc-two-boxes.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct S { template<typename T> struct Box { T v; }; }; struct U { template<typename T> struct Box { T v; }; };
template<typename T> int32_t f(const S::Box<T>& b) { return 1; } template<typename T> int32_t f(const U::Box<T>& b) { return 2; }
int main() { std::println("{} {}", f(S::Box<char>{'a'}), f(U::Box<char>{'b'})); }

//--- mc-ctad-in-template.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct S { template<typename U> struct Box { T a; U b; Box(T x, U y) : a{x}, b{y} {} }; };
int main() { S<int32_t>::Box b{1, 'c'}; std::println("{} {}", b.a, b.b); }

//--- mc-ctad-inside.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct S { template<typename U> struct Box { T a; U b; Box(T x, U y) : a{x}, b{y} {} }; int32_t f(T t) { Box b{t, true}; return b.b ? 1 : 0; } };
int main() { std::println("{}", S<int32_t>{}.f(1)); }

//--- part-uses-default-2.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename A, typename B = std::vector<A>, int32_t N = 3> struct K { static constexpr int32_t v = 0; }; template<typename A> struct K<A*> { static constexpr int32_t v = 1; }; template<typename A, typename B> struct K<A*, B> { static constexpr int32_t v = 2; }; template<typename A, typename B> struct K<A, B*, 3> { static constexpr int32_t v = 3; };
int main() { std::println("{} {} {} {}", K<char*>::v, K<char*, bool>::v, K<char, bool*>::v, K<char*, char, 4>::v); }

//--- part-uses-default-twice.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename A, typename B = int32_t> struct K { }; template<typename A> struct K<A*> { }; template<typename A> struct K<A*, int32_t> { };
int main() { return 0; }

//--- part-too-few.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename A, typename B, typename C = char> struct K { }; template<typename A> struct K<A*> { };
int main() { return 0; }

//--- part-uses-default-same.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename A, typename B = int32_t> struct K { static constexpr int32_t v = 0; }; template<typename A, typename B = char> struct K<A, B*> { };
int main() { return 0; }

//--- part-order-nondeduced.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct I { using type = T; }; template<typename A, typename B> struct K { static constexpr int32_t v = 0; }; template<typename A> struct K<A, typename I<A>::type> { static constexpr int32_t v = 1; };
int main() { std::println("{} {}", K<char, char>::v, K<char, bool>::v); }

//--- part-order-nondeduced-2.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct I { using type = T; }; template<typename A, typename B> struct K { static constexpr int32_t v = 0; }; template<typename A> struct K<A, typename I<A>::type> { static constexpr int32_t v = 1; }; template<typename A> struct K<A, A> { static constexpr int32_t v = 2; };
int main() { std::println("{}", K<char, char>::v); }

//--- part-value-expr-order.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<int32_t A, int32_t B> struct K { static constexpr int32_t v = 0; }; template<int32_t A> struct K<A, A + 1> { static constexpr int32_t v = 1; }; template<> struct K<3, 4> { static constexpr int32_t v = 2; };
int main() { std::println("{} {} {}", K<1, 2>::v, K<1, 3>::v, K<3, 4>::v); }

//--- fn-order-nondeduced-only.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct I { using type = T; }; template<typename T> int32_t f(typename I<T>::type, int32_t) { return 1; } template<typename T> int32_t f(T, int32_t) { return 2; }
int main() { std::println("{}", f<int32_t>(1, 1)); }

//--- fn-order-member-instance.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename U> struct S { template<typename T> int32_t operator+(T) const { return 1; } template<typename T> int32_t operator-(T*) const { return 1; } }; template<typename U, typename T> int32_t operator+(const S<U>&, T*) { return 2; } template<typename U, typename T> int32_t operator-(const S<U>&, T) { return 2; } template<typename T> int32_t operator*(const S<char>&, T*) { return 3; }
int main() { int32_t x = 0; std::println("{} {} {}", S<int32_t>{} - &x, S<int32_t>{} + 1, S<char>{} * &x); }

//--- fn-order-member-crossed.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename U> struct S { template<typename T> int32_t operator+(T) const { return 1; } }; template<typename U, typename T> int32_t operator+(const S<U>&, T*) { return 2; }
int main() { int32_t x = 0; std::println("{}", S<int32_t>{} + &x); }

//--- fn-order-member-const.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct S { template<typename T> int32_t operator+(T) { return 1; } }; template<typename T> int32_t operator+(const S&, T) { return 2; }
int main() { S s{}; const S c{}; std::println("{} {}", s + 1, c + 1); }

//--- fn-order-member-both.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct S { template<typename T> int32_t f(T) const { return 1; } template<typename T> int32_t f(T*) const { return 2; } template<typename T> int32_t f(std::vector<T>) const { return 3; } };
int main() { int32_t x = 0; std::println("{} {} {}", S{}.f(1), S{}.f(&x), S{}.f(std::vector<char>{})); }

//--- fn-order-member-same.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct S { template<typename T> int32_t operator+(T) const { return 1; } }; template<typename T> int32_t operator+(const S&, T) { return 2; }
int main() { std::println("{}", S{} + 1); }

//--- mc-friend-of-nested.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct S { template<typename T> struct Box { T get(const auto& a) const { return a.v; } }; };
class A { int32_t v = 4; friend struct S::Box<int32_t>; };
int main() { std::println("{}", S::Box<int32_t>{}.get(A{})); }

//--- mc-friend-member-of-nested.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct S { template<typename T> struct Box { T get(const auto& a) const { return a.v; } T one(int32_t x) const { return x; } }; };
class A { int32_t v = 4; friend int32_t S::Box<int32_t>::get(const A& a) const; };
int main() { std::println("{}", S::Box<int32_t>{}.get(A{})); }

//--- mc-friend-template-of-nested.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct S { template<typename T> struct Box { T get(const auto& a) const { return a.v; } }; };
class A { int32_t v = 4; template<typename T> friend struct S::Box; };
int main() { std::println("{}", S::Box<int32_t>{}.get(A{})); }

//--- mc-as-base.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct S { template<typename T> struct Box { T v; }; struct D : Box<int32_t> { char c; }; };
int main() { S::D d{S::Box<int32_t>{3}, 'x'}; std::println("{} {}", d.v, d.c); }

//--- mc-using-name.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct B { protected: template<typename U> struct Box { T a; U b; }; };
template<typename T> struct D : B<T> { using B<T>::Box; };
int main() { return 0; }

//--- mc-hides-base.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct B { template<typename U> struct Box { static constexpr int32_t v = 1; }; }; struct D : B { template<typename U> struct Box { static constexpr int32_t v = 2; }; };
int main() { std::println("{} {}", D::Box<char>::v, B::Box<char>::v); }

//--- mc-ambiguous-bases.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { template<typename U> struct Box { }; }; struct B { template<typename U> struct Box { }; }; struct D : A, B { };
int main() { D::Box<char> b{}; return 0; }

//--- mc-variant-use.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct Tree { template<typename K> struct Node { K key; T value; std::unique_ptr<Node> left; std::unique_ptr<Node> right; void add(K k, T v) { std::unique_ptr<Node>& side = k < key ? left : right; if (side) { side->add(k, v); } else { side = std::make_unique<Node>(k, v); } } int32_t size() const { return 1 + (left ? left->size() : 0) + (right ? right->size() : 0); } Node(K k, T v) : key{k}, value{v} {} }; };
int main() { Tree<double>::Node<int32_t> n{5, 1.0}; n.add(3, 2.0); n.add(8, 3.0); n.add(4, 1.5); std::println("{} {}", n.size(), n.left->right->value); }

//--- mc-format-name.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct S { template<typename U> struct Box { U v; }; };
int main() { S<int32_t>::Box<char> b{'x'}; int32_t n = b; return 0; }

//--- mc-static-assert-inside.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct S { template<typename U> struct Box { static_assert(sizeof(U) < sizeof(T)); U v; }; };
int main() { S<int32_t>::Box<char> b{'x'}; S<char>::Box<int32_t> c{1}; return 0; }

//--- mc-destructors.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct S { template<typename T> struct Guard { T* n; Guard(T* p) : n{p} {} ~Guard() { *n += 1; } }; };
int main() { int32_t x = 0; { S::Guard<int32_t> a{&x}; auto b = std::make_unique<S::Guard<int32_t>>(&x); } std::println("{}", x); }

//--- mc-virtual.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct F { struct Base { virtual int32_t call() const = 0; virtual ~Base() = default; }; template<typename T> struct Impl final : Base { T f; Impl(T g) : f{std::move(g)} {} int32_t call() const override { return f(); } }; };
int main() { std::vector<std::unique_ptr<F::Base>> v; v.push_back(std::make_unique<F::Impl<int32_t(*)()>>(+[] { return 3; })); auto g = [] { return 4; }; v.push_back(std::make_unique<F::Impl<decltype(g)>>(g)); std::println("{} {}", v[0]->call(), v[1]->call()); }

//--- mc-constexpr.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct S { template<size_t N> struct Buf { std::array<T, N> a; constexpr T sum() const { T s{}; for (T x : a) { s += x; } return s; } }; };
constexpr S<int32_t>::Buf<3> b{std::array<int32_t, 3>{1, 2, 3}}; static_assert(b.sum() == 6);
int main() { std::println("{}", b.sum()); }

//--- fr-one-instance-not-that.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> T get(const auto& a, int32_t) { return static_cast<T>(a.v); } template<typename T> T get(const auto& a, char) { return static_cast<T>(a.v); }
class A { int32_t v = 4; friend int32_t get<int32_t>(const A& a, char); };
int main() { std::println("{}", get<int32_t>(A{}, 1)); }

//--- mc-using-name-instead.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct B { protected: template<typename U> struct Box { T a; U b; }; template<typename U> using P = U*; };
template<typename T> struct D : B<T> { template<typename U> using Box = typename B<T>::template Box<U>; template<typename U> using P = typename B<T>::template P<U>; };
int main() { int32_t x = 2; D<int32_t>::Box<char> b{1, 'c'}; D<int32_t>::P<int32_t> p = &x; std::println("{} {}", b.b, *p); }

//--- mc-local-alias.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct S { template<typename T> struct Box { T v; }; };
int main() { using Q = S; typename Q::Box<char> b{'x'}; std::println("{}", b.v); }

//--- mc-local-alias-no-typename.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct S { template<typename T> struct Box { T v; }; };
int main() { using Q = S; Q::Box<char> b{'x'}; return 0; }
