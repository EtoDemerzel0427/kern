// The C++ twins of test/audit/temp-deduct.kn, for utils/audit.py --cxx.

//--- ex-all.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename X, typename Y> X cast(Y y) { return X(y); }
int main() { std::println("{} {}", cast<int32_t, char>('a'), cast<int64_t>(int32_t(3))); }

//--- ex-not-deduced.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename X, typename Y> X cast(Y y) { return X(y); }
int main() { int32_t v = cast(3); return v; }

//--- ex-trailing-default.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename X, typename Y = char, typename Z = Y> size_t f() { return sizeof(X) * 100 + sizeof(Y) * 10 + sizeof(Z); }
int main() { std::println("{} {} {}", f<int32_t>(), f<int32_t, int32_t>(), f<int32_t, double, char>()); }

//--- ex-default-pack-empty.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename X, typename... Y> size_t f(X x) { return sizeof...(Y); }
int main() { std::println("{} {} {}", f(1), f<int32_t>(1), f<int32_t, char, bool>(1)); }

//--- ex-pack-extended.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename... T> size_t f(T... t) { return (sizeof(t) + ... + 0); }
int main() { std::println("{} {}", f<int64_t, int64_t>(int32_t(1), int32_t(2), int32_t(3)), f<int64_t>(int32_t(1), 'a')); }

//--- ex-too-many.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> int32_t f(T x) { return 1; }
int main() { return f<int32_t, char>(1); }

//--- ex-wrong-kind.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T, int32_t N> int32_t f(T x) { return N; }
int main() { return f<int32_t, char>(1); }

//--- ex-wrong-kind-other.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> int32_t f(int32_t) { return 1; } template<int32_t N> int32_t f(int32_t) { return 2; }
int main() { std::println("{} {}", f<int32_t>(0), f<7>(0)); }

//--- ex-value-conversion.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<int64_t N> int64_t f() { return N; } template<uint8_t N> int32_t g() { return N; }
int main() { std::println("{} {}", f<3>(), g<200>()); }

//--- ex-value-too-big.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<uint8_t N> int32_t g() { return N; }
int main() { return g<300>(); }

//--- ex-value-too-big-other.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<uint8_t N> int32_t g() { return 1; } template<int32_t N> int32_t g() { return 2; }
int main() { std::println("{}", g<300>()); }

//--- ex-value-both-fit.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<uint8_t N> int32_t g() { return 1; } template<int32_t N> int32_t g() { return 2; }
int main() { return g<30>(); }

//--- ex-implicit-conv-explicit.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> size_t f(T x, T y) { return sizeof(x); }
int main() { std::println("{}", f<int64_t>(int32_t(1), int64_t(2))); }

//--- ex-implicit-conv-class.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct S { operator int32_t() const { return 5; } };
template<typename T> T f(T x) { return x; }
int main() { std::println("{}", f<int32_t>(S{})); }

//--- ex-no-conv-deduced.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct S { operator int32_t() const { return 5; } };
template<typename T> T f(T x, std::type_identity_t<T> y) { return x + y; } 
int main() { std::println("{}", f(1, S{})); }

//--- ex-ctor-template.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { size_t n; template<typename T> A(T x) : n(sizeof(x)) {} };
int main() { std::println("{} {}", A(1.0).n, A('a').n); }

//--- ex-call-operator.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { template<typename T> size_t operator()(int32_t) const { return sizeof(T); } };
int main() { std::println("{}", A{}.operator()<double>(1)); }

//--- ex-lambda.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
int main() { auto l = []<typename T>(int32_t) { return sizeof(T); }; std::println("{}", l.operator()<double>(1)); }

//--- ex-adl-visible.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { template<int32_t N> friend int32_t g(A) { return N; } };
int main() { std::println("{}", g<3>(A{})); }

//--- ex-empty-list.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> int32_t f(T x) { return 1; } int32_t f(int32_t x) { return 2; }
int main() { std::println("{} {}", f<>(1), f(1)); }

//--- ex-skip-middle.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename A, typename B, typename C> size_t f(B b) { return sizeof(A) + sizeof(B) + sizeof(C); }
int main() { return int32_t(f<int32_t>(1)); }

//--- ex-pack-then-type.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename... T, typename U> size_t f(U u, T... t) { return sizeof...(T) * 10 + sizeof(U); }
int main() { std::println("{}", f(1.0, 'a', 'b')); }

//--- ex-pack-then-default.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename... T, typename U = char> size_t f(T... t) { return sizeof...(T) * 10 + sizeof(U); }
int main() { std::println("{}", f(1.0, 'a', 'b')); }

//--- dd-general-param-const.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> size_t f(const T x) { return sizeof(T) + (std::is_same_v<T, int32_t> ? 100 : 0); }
int main() { const int32_t c = 3; std::println("{}", f(c)); }

//--- dd-general-explicit-const.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> bool f(T x) { return std::is_same_v<T, const int32_t>; }
int main() { std::println("{} {}", f<const int32_t>(1), f(1)); }

//--- dd-explicit-ref.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> void f(T x) { x += 1; }
int main() { int32_t v = 1; f<int32_t&>(v); f(v); std::println("{}", v); }

//--- dd-invalid-void.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> int32_t f(T x) { return 1; } int32_t f() { return 2; }
int main() { return f<void>(); }

//--- dd-invalid-ref-to-void.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> int32_t f(T& x) { return 1; } template<typename T> int32_t f(T* x) { return 2; }
int main() { std::println("{}", f<void>(nullptr)); }

//--- dd-pointer-to-ref-explicit.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> int32_t f(T* x) { return 1; } template<typename T> int32_t f(T x) { return 2; }
int main() { int32_t v = 0; std::println("{}", f<int32_t&>(v)); }

//--- sf-member-type.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct M { using type = int32_t; };
template<typename T> int32_t f(typename T::type) { return 1; } template<typename T> int32_t f(T) { return 2; }
int main() { std::println("{} {}", f<M>(3), f<int32_t>(3)); }

//--- sf-return-type.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct M { using type = int32_t; };
template<typename T> typename T::type f(T) { return 1; } int32_t f(int64_t) { return 2; }
int main() { std::println("{} {}", f(M{}), f(int32_t(3))); }

//--- sf-decltype.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct M { int32_t size() const { return 4; } };
template<typename T> auto f(const T& t, int32_t) -> decltype(t.size()) { return t.size(); } template<typename T> int32_t f(const T&, int64_t) { return 2; }
int main() { std::println("{} {}", f(M{}, 0), f(3, 0)); }

//--- sf-default-arg.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct M { using type = int32_t; };
template<typename T, typename = typename T::type> int32_t f(T) { return 1; } template<typename T> int32_t f(const T&) { return 2; }
int main() { std::println("{} {}", f(M{}), f(3)); }

//--- sf-only-one.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> typename T::type f(T) { return 1; }
int main() { return f(3); }

//--- sf-concept-instead.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct M { using type = int32_t; };
template<typename T> requires requires { typename T::type; } typename T::type f(T) { return 1; } template<typename T> int32_t f(T) { return 2; }
int main() { std::println("{} {}", f(M{}), f(3)); }

//--- sf-body-is-hard.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> auto f(T x) { return x.nope(); } template<typename T> int32_t f(const T* x) { return 2; }
int main() { std::println("{}", sizeof(f(3))); }

//--- sf-order-lexical.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct X { using type = T; static_assert(sizeof(T) < 100); };
template<typename T> int32_t f(T, typename X<T>::type) { return 1; }
int main() { std::println("{}", f(3, 4)); }

//--- call-value-drops-const.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> bool f(T) { return std::is_same_v<T, int32_t>; }
int main() { const int32_t c = 1; const int32_t& r = c; std::println("{} {}", f(c), f(r)); }

//--- call-pointer-keeps-const.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> bool f(T) { return std::is_same_v<T, const int32_t*>; }
int main() { int32_t v = 1; const int32_t* const p = &v; std::println("{}", f(p)); }

//--- call-ref-keeps-const.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> bool f(T&) { return std::is_same_v<T, const int32_t>; }
int main() { const int32_t c = 1; int32_t v = 1; std::println("{} {}", f(c), f(v)); }

//--- call-ref-rvalue.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> int32_t f(T& x) { return x; }
int main() { return f(1); }

//--- call-ref-const-rvalue.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct S { int32_t v = 3; }; const S make() { return S{}; }
template<typename T> int32_t f(T& x) { return x.v; }
int main() { return f(make()); }

//--- call-forwarding.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> int32_t f(T&&) { return std::is_same_v<T, int32_t&> ? 1 : std::is_same_v<T, const int32_t&> ? 2 : std::is_same_v<T, int32_t> ? 3 : 4; }
int main() { int32_t v = 1; const int32_t c = 1; std::println("{} {} {} {}", f(v), f(c), f(1), f(std::move(c))); }

//--- call-const-rref-not-forwarding.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> int32_t f(const T&&) { return 1; }
int main() { int32_t v = 1; return f(v); }

//--- call-class-param-not-forwarding.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct S { int32_t f(T&&) { return 1; } template<typename U> int32_t g(T&&, U&&) { return 2; } };
int main() { int32_t v = 1; std::println("{}", S<int32_t>{}.g(1, v)); return S<int32_t>{}.f(v); }

//--- call-more-const.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> bool f(const T&) { return std::is_same_v<T, int32_t>; } template<typename T> bool g(const T*) { return std::is_same_v<T, int32_t>; }
int main() { int32_t v = 1; std::println("{} {}", f(v), g(&v)); }

//--- call-derived-to-base.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct B { int32_t v = 1; }; struct D : B<char> {};
template<typename T> size_t f(const B<T>&) { return sizeof(T); } template<typename T> size_t g(B<T>*) { return sizeof(T); }
int main() { D d; std::println("{} {}", f(d), g(&d)); }

//--- call-derived-exact-first.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct B { int32_t v = 1; }; template<typename T> struct D : B<char> {}; template<> struct B<double> : B<int32_t> {};
template<typename T> size_t f(const B<T>&) { return sizeof(T); }
int main() { std::println("{}", f(B<double>{})); }

//--- call-derived-ambiguous.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct B { int32_t v = 1; }; struct D : B<char>, B<int32_t> {};
template<typename T> size_t f(const B<T>&) { return sizeof(T); }
int main() { return int32_t(f(D{})); }

//--- call-derived-nearest.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct B { }; struct D : B<char> { }; template<typename T> struct E : B<int32_t> { }; template<typename T> int32_t f(const B<T>&) { return 1; } template<typename T> int32_t f(const E<T>&) { return 2; }
int main() { std::println("{} {}", f(D{}), f(E<char>{})); }

//--- call-derived-private.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct B { }; class D : B<char> {};
template<typename T> size_t f(const B<T>&) { return sizeof(T); }
int main() { return int32_t(f(D{})); }

//--- call-no-conversion.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> T max2(T a, T b) { return a > b ? a : b; }
int main() { return max2(1, 'a'); }

//--- call-conflict-const-ok.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> bool f(T a, T b) { return std::is_same_v<T, int32_t>; }
int main() { const int32_t c = 1; int32_t v = 2; std::println("{}", f(c, v)); }

//--- call-conflict-ref.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> int32_t f(T& a, T& b) { return 1; }
int main() { const int32_t c = 1; int32_t v = 2; return f(c, v); }

//--- call-nondeduced-param-converts.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> T f(T a, int64_t b) { return T(a + T(b)); }
int main() { std::println("{}", f(1, int32_t(3))); }

//--- call-init-list.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> size_t f(std::initializer_list<T> l) { return l.size() * sizeof(T); }
int main() { std::println("{}", f({1, 2, 3})); }

//--- call-init-list-mixed.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> size_t f(std::initializer_list<T> l) { return l.size(); }
int main() { return int32_t(f({1, 'a'})); }

//--- call-init-list-empty.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> size_t f(std::initializer_list<T> l) { return l.size(); }
int main() { return int32_t(f({})); }

//--- call-init-list-plain.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> int32_t f(T x) { return 1; }
int main() { return f({1, 2}); }

//--- call-init-list-nested.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> size_t f(std::initializer_list<std::initializer_list<T>> l) { return l.size() * sizeof(T); }
int main() { std::println("{}", f({{1, 2}, {3}})); }

//--- call-init-list-of-pair.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> size_t f(std::initializer_list<std::pair<T, T>> l) { return l.size() * sizeof(T); }
int main() { return int32_t(f({{1, 2}, {3, 4}})); }

//--- call-init-list-other-arg.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> size_t f(std::vector<T> v, T x) { return v.size() * sizeof(T); }
int main() { std::println("{}", f({1, 2, 3}, 4)); }

//--- call-init-list-explicit.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> int32_t f(T x) { return x.a + x.b; } struct P { int32_t a; int32_t b; };
int main() { std::println("{}", f<P>({1, 2})); }

//--- call-init-list-pack.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename... T> size_t f(std::initializer_list<T>... l) { return (l.size() + ... + 0); }
int main() { std::println("{}", f({1, 2}, {'a'})); }

//--- call-init-list-twice.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> size_t f(std::initializer_list<T> a, T b) { return a.size() * sizeof(T); }
int main() { std::println("{}", f({1, 2}, 3)); }

//--- call-init-list-conflict.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> size_t f(std::initializer_list<T> a, T b) { return a.size(); }
int main() { return int32_t(f({1, 2}, 'a')); }

//--- call-init-list-const-ref.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> size_t f(const std::initializer_list<T>& l) { return l.size() * sizeof(T); }
int main() { std::println("{}", f({1.5, 2.5})); }

//--- call-pack-deduce.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename... T> size_t f(const T&... t) { return (sizeof(T) + ... + size_t(0)); }
int main() { std::println("{} {}", f(), f(1, 'a', 2.0)); }

//--- call-pack-refs.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename... T> int32_t f(T&&... t) { return ((std::is_same_v<T, int32_t&> ? 1 : 0) + ... + 0); }
int main() { int32_t v = 1; std::println("{}", f(v, 2, v)); }

//--- call-pack-not-last.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename... T> size_t f(T... t, int32_t last) { return sizeof...(T); }
int main() { std::println("{} {}", f(1), f<char, char>('a', 'b', 1)); }

//--- call-pack-same.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename... T> size_t f(std::tuple<T...>, std::tuple<T...>) { return sizeof...(T); }
int main() { std::println("{}", f(std::tuple<int32_t, char>{1, 'a'}, std::tuple<int32_t, char>{2, 'b'})); }

//--- call-pack-different.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename... T> size_t f(std::tuple<T...>, std::tuple<T...>) { return sizeof...(T); }
int main() { return int32_t(f(std::tuple<int32_t, char>{1, 'a'}, std::tuple<int32_t>{2})); }

//--- call-pack-two.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename... T, typename... U> size_t f(std::tuple<T...>, std::tuple<U...>) { return sizeof...(T) * 10 + sizeof...(U); }
int main() { std::println("{}", f(std::tuple<int32_t, char>{1, 'a'}, std::tuple<int32_t>{2})); }

//--- call-pack-pairs.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename... T, typename... U> size_t f(std::pair<T, U>... p) { return (sizeof(T) + ... + 0) * 100 + (sizeof(U) + ... + 0); }
int main() { std::println("{}", f(std::pair<int32_t, char>{1, 'a'}, std::pair<char, double>{'a', 1.0})); }

//--- call-function-arg.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename R, typename A> using Fn = R (*)(A); int32_t h(char c) { return 1; }
template<typename R, typename A> size_t f(Fn<R, A> p) { return sizeof(R) * 10 + sizeof(A); } template<typename T> bool g(T p) { return std::is_same_v<T, int32_t (*)(char)>; }
int main() { std::println("{} {} {}", f(h), f(&h), g(h)); }

//--- call-overloaded-arg.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename R, typename A> using Fn = R (*)(A); int32_t h(char c) { return 1; } int32_t h(int32_t a, int32_t b) { return 2; }
template<typename R, typename A> size_t f(Fn<R, A> p) { return sizeof(R) * 10 + sizeof(A); }
int main() { std::println("{}", f(&h)); }

//--- call-overloaded-arg-two.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename R, typename A> using Fn = R (*)(A); int32_t h(char c) { return 1; } int32_t h(int32_t a) { return 2; }
template<typename R, typename A> size_t f(Fn<R, A> p) { return sizeof(R) * 10 + sizeof(A); }
int main() { return int32_t(f(&h)); }

//--- call-overloaded-arg-other-decides.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename R, typename A> using Fn = R (*)(A); int32_t h(char c) { return 1; } int32_t h(int32_t a) { return 2; }
template<typename A> int32_t f(Fn<int32_t, A> p, A a) { return p(a); }
int main() { std::println("{} {}", f(&h, 'a'), f(&h, 1)); }

//--- call-template-arg.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename R, typename A> using Fn = R (*)(A); template<typename T> int32_t h(T c) { return 1; }
template<typename A> int32_t f(Fn<int32_t, A> p) { return 1; }
int main() { return f(&h); }

//--- call-template-arg-explicit.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename R, typename A> using Fn = R (*)(A); template<typename T> int32_t h(T c) { return int32_t(sizeof(T)); }
template<typename A> int32_t f(Fn<int32_t, A> p, A a) { return p(a); }
int main() { std::println("{} {}", f(&h<char>, 'a'), f(h<double>, 1.0)); }

//--- call-pointer-from-class.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct S { operator int32_t*() const { return nullptr; } };
template<typename T> int32_t f(T* p) { return 1; }
int main() { return f(S{}); }

//--- call-nullptr.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> int32_t f(T* p) { return 1; }
int main() { return f(nullptr); }

//--- call-nullptr-plain.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> bool f(T p) { return std::is_same_v<T, nullptr_t>; }
int main() { std::println("{}", f(nullptr)); }

//--- call-default-arg-not-deduced.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> int32_t f(T x = 5) { return x; }
int main() { std::println("{}", f<int32_t>()); return f(); }

//--- call-auto-param.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
size_t f(auto a, const auto& b, auto&&... c) { return sizeof(a) + sizeof(b) + sizeof...(c); }
int main() { std::println("{}", f('a', 1.0, 1, 2, 3)); }

//--- call-string-literal.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> size_t f(const T& s) { return sizeof(T); }
int main() { std::println("{}", f("ab") == sizeof(std::string_view)); }

//--- call-class-member-of-param.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> int32_t f(std::vector<T>& v, const T& x) { v.push_back(x); return int32_t(v.size()); }
int main() { std::vector<std::string> v; std::println("{}", f(v, std::string{"a"})); }

//--- fa-return-type.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> T zero(int32_t) { return T(0); } using F = double (*)(int32_t);
int main() { F f = zero; F g = &zero; std::println("{} {}", f(1), g(2)); }

//--- fa-param.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> int32_t f(T* x) { return int32_t(sizeof(T)); } using F = int32_t (*)(double*);
int main() { F g = f; std::println("{}", g(nullptr)); }

//--- fa-no-match.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> int32_t f(T* x) { return 1; } using F = int32_t (*)(double);
int main() { F g = f; return 0; }

//--- fa-const-param-type.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> int32_t f(const T x) { return int32_t(sizeof(T)); } using F = int32_t (*)(double);
int main() { F g = f; std::println("{}", g(1.0)); }

//--- fa-auto-return.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> auto f(T x) { return x; } using F = int32_t (*)(int32_t); 
int main() { F g = f; std::println("{}", g(3)); }

//--- fa-auto-return-other.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> auto f(T x) { return x; } using F = int64_t (*)(int32_t); 
int main() { F g = f; return 0; }

//--- fa-pack.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename... T> size_t f(T... x) { return sizeof...(T); } using F = size_t (*)(int32_t, char);
int main() { F g = f; std::println("{}", g(3, 'a')); }

//--- fa-more-special.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> int32_t f(T) { return 1; } template<typename T> int32_t f(T*) { return 2; } using F = int32_t (*)(char*);
int main() { F g = f; std::println("{}", g(nullptr)); }

//--- fa-constrained.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> requires (sizeof(T) == 1) int32_t f(T) { return 1; } template<typename T> int32_t f(T) { return 2; } using F = int32_t (*)(char); using G = int32_t (*)(double);
int main() { F a = f; G b = f; std::println("{} {}", a('a'), b(1.0)); }

//--- fa-explicit-one.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> int32_t f(T) { return int32_t(sizeof(T)); }
int main() { auto g = f<double>; auto h = &f<char>; std::println("{} {}", g(1.0), h('a')); }

//--- fa-explicit-partial.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T, typename U> int32_t f(U) { return int32_t(sizeof(T) * 10 + sizeof(U)); } using F = int32_t (*)(char);
int main() { F g = f<double>; std::println("{}", g('a')); }

//--- fa-static-cast.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> int32_t f(T) { return int32_t(sizeof(T)); } using F = int32_t (*)(double);
int main() { std::println("{}", static_cast<F>(f)(1.0)); }

//--- fa-static-member.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct S { template<typename T> static int32_t f(T) { return int32_t(sizeof(T)); } }; using F = int32_t (*)(double);
int main() { F g = &S::f; F h = S::f<double>; std::println("{} {}", g(1.0), h(1.0)); }

//--- fa-return-statement.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> int32_t f(T) { return int32_t(sizeof(T)); } using F = int32_t (*)(double);
F get() { return f; }
int main() { std::println("{}", get()(1.0)); }

//--- fa-argument.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> int32_t f(T) { return int32_t(sizeof(T)); } using F = int32_t (*)(double);
int32_t call(F g) { return g(2.0); }
int main() { std::println("{}", call(f)); }

//--- fa-generic-lambda.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
using F = int32_t (*)(int32_t);
int main() { F f = [](auto x) { return x * 2; }; std::println("{}", f(4)); }

//--- fa-generic-lambda-return.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
using F = double (*)(int32_t); using G = int32_t (*)(int32_t);
int main() { auto l = [](auto x) { return x * 2; }; F f = l; return 0; }

//--- fa-generic-lambda-explicit-return.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
using F = int64_t (*)(int32_t); using G = int32_t (*)(char);
int main() { auto l = []<typename T>(T x) -> int64_t { return int64_t(sizeof(T)); }; F f = l; std::println("{}", f(3)); }

//--- fa-generic-lambda-argument.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
using F = int32_t (*)(int32_t); int32_t call(F f, int32_t x) { return f(x); }
int main() { std::println("{}", call([](auto x) { return x + 1; }, 4)); }

//--- fa-generic-lambda-capture.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
using F = int32_t (*)(int32_t);
int main() { int32_t k = 1; F f = [k](auto x) { return x + k; }; return 0; }

//--- fa-generic-lambda-constrained.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
using F = int32_t (*)(char); using G = int32_t (*)(double); template<typename T> concept Small = sizeof(T) == 1;
int main() { auto l = [](Small auto x) { return 1; }; F f = l; std::println("{} {} {}", f('a'), std::convertible_to<decltype(l), F>, std::convertible_to<decltype(l), G>); }

//--- fa-generic-lambda-pack.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
using F = size_t (*)(int32_t, char);
int main() { F f = [](auto... x) { return sizeof...(x); }; std::println("{}", f(1, 'a')); }

//--- fa-generic-lambda-static-cast.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
using F = int32_t (*)(int32_t);
int main() { auto f = static_cast<F>([](auto x) { return x; }); std::println("{}", f(9)); }

//--- fa-generic-lambda-static.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
using F = int32_t (*)(int32_t);
int main() { F f = [](auto x) static { return x; }; std::println("{}", f(9)); }

//--- fa-generic-lambda-ref.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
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
int main() { F f = [](auto& x) { x += 1; }; int32_t v = 1; f(v); F g = [](auto&& x) { x += 5; }; g(v); std::println("{}", v); }

//--- fa-generic-lambda-choice.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
using F = int32_t (*)(int32_t); using G = int32_t (*)(double); int32_t call(F f) { return 1; } int32_t call(int32_t x) { return 2; }
int main() { std::println("{}", call([](auto x) { return x; })); }

//--- fa-generic-lambda-ambiguous.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
using F = void (*)(int32_t); using G = void (*)(double); int32_t call(F f) { return 1; } int32_t call(G x) { return 2; }
int main() { return call([](auto x) { }); }

//--- fa-generic-lambda-constexpr.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
using F = int32_t (*)(int32_t);
int main() { constexpr F f = [](auto x) { return x * 2; }; static_assert(f(4) == 8); std::println("{}", f(4)); }

//--- fa-generic-lambda-unevaluated.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
using F = int32_t (*)(int32_t);
int main() { std::println("{}", std::convertible_to<decltype([](auto x) { return x; }), F>); }

//--- fa-lambda-call-through.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
using F = int32_t (*)(int32_t);
int main() { auto l = [](auto x) { return x; }; F a = l; F b = l; std::println("{} {}", a == b, (*a)(3)); }

//--- fa-generic-lambda-deduce-param.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename R, typename A> using Fn = R (*)(A); template<typename R> R run(Fn<R, int32_t> f) { return f(3); }
int main() { return run([](auto x) { return x; }); }

//--- fa-generic-lambda-explicit-param.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename R, typename A> using Fn = R (*)(A); template<typename R> R run(Fn<R, int32_t> f) { return f(3); }
int main() { std::println("{}", run<int32_t>([](auto x) { return x; })); }

//--- conv-value.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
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
int main() { int32_t a = S{}; double b = S{}; const char c = S{}; std::println("{} {} {}", a, b, int32_t(c)); }

//--- conv-const-ref-target.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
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
int32_t f(const int32_t& x) { return x; }
int main() { std::println("{}", f(S{})); }

//--- conv-pointer.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct S { template<typename T> operator T*() const { return nullptr; } };
int main() { int32_t* a = S{}; const int32_t* b = S{}; std::println("{} {}", a == nullptr, b == nullptr); }

//--- conv-pointer-to-const.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct S { template<typename T> operator const T*() const { return nullptr; } };
int main() { const int32_t* b = S{}; std::println("{}", b == nullptr); }

//--- conv-ref.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> constinit T v = T(1); struct S { template<typename T> operator T&() const { return v<T>; } };
int main() { int32_t& a = S{}; a = 5; int32_t b = S{}; std::println("{} {}", a, b); }

//--- conv-class.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct S { template<typename T> operator std::vector<T>() const { return std::vector<T>(3); } };
int main() { std::vector<char> v = S{}; std::println("{}", v.size()); }

//--- conv-no-match.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct S { template<typename T> operator std::vector<T>() const { return {}; } };
int main() { int32_t v = S{}; return v; }

//--- conv-more-special.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> constinit T v = T(1); struct S { template<typename T> operator T() const { return T(); } template<typename T> operator T*() const { return &v<T>; } };
int main() { int32_t* p = S{}; std::println("{}", p != nullptr); }

//--- conv-function-pointer.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename R, typename A> using Fn = R (*)(A); template<typename T> T id(T x) { return x; }
struct S { template<typename T> operator Fn<T, T>() const { return &id<T>; } };
int main() { Fn<int32_t, int32_t> f = S{}; std::println("{}", f(3)); }

//--- conv-value-param.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<size_t N> struct Ar { size_t n = N; }; struct S { template<size_t N> operator Ar<N>() const { return Ar<N>{}; } };
int main() { Ar<4> a = S{}; std::println("{}", a.n); }

//--- conv-explicit-template.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct S { template<typename T> explicit operator T() const { return T(7); } };
int main() { std::println("{}", static_cast<int32_t>(S{})); int32_t a = S{}; return a; }

//--- conv-constrained.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct S { template<typename T> requires (sizeof(T) == 4) operator T() const { return T(7); } };
int main() { int32_t a = S{}; std::println("{} {}", a, std::convertible_to<S, char>); }

//--- conv-bool-condition.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct S { template<typename T> operator T() const { return T(1); } };
int main() { if (S{}) { std::println("yes"); } }

//--- po-pointer.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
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
int main() { const int32_t c = 1; int32_t v = 1; std::println("{} {} {}", f(v), f(&v), f(&c)); }

//--- po-ref-const.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> int32_t f(T&) { return 1; } template<typename T> int32_t f(const T&) { return 2; }
int main() { const int32_t c = 1; int32_t v = 1; std::println("{} {} {}", f(v), f(c), f(3)); }

//--- po-lvalue-vs-forward.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> int32_t f(T&) { return 1; } template<typename T> int32_t f(T&&) { return 2; }
int main() { const int32_t c = 1; int32_t v = 1; std::println("{} {} {}", f(v), f(c), f(3)); }

//--- po-pack-vs-none.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename... T> int32_t f(T...) { return 1; } template<typename T> int32_t f(T) { return 2; } template<typename T, typename... U> int32_t f(T, U...) { return 3; }
int main() { std::println("{} {} {}", f(), f(1), f(1, 2)); }

//--- po-pack-types.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T, typename... U> int32_t f(T, U*...) { return 1; } template<typename T> int32_t f(T) { return 2; } template<typename... T> int32_t f(T*...) { return 3; }
int main() { int32_t v = 1; std::println("{} {} {}", f(v), f(v, &v), f()); }

//--- po-default-arg.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> int32_t f(T) { return 1; } template<typename T> int32_t f(T*, int32_t = 1) { return 2; }
int main() { int32_t v = 1; std::println("{}", f(&v)); }

//--- po-explicit-value.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> int32_t g(T = T()) { return 1; } template<typename T> T h(int32_t) { return T(4); } template<typename T, typename U> T h(U) { return T(5); }
int main() { std::println("{} {}", g<int32_t>(), h<int32_t>(1)); }

//--- po-used-for-return.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> T f(int32_t) { return T(1); } template<typename T, typename U> T f(U) { return T(2); }
int main() { std::println("{}", f<int32_t>(1)); }

//--- po-class-template.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct A { }; template<typename T> int32_t f(T) { return 1; } template<typename T> int32_t f(A<T>) { return 2; } template<typename T> int32_t f(A<A<T>>) { return 3; }
int main() { std::println("{} {} {}", f(1), f(A<char>{}), f(A<A<char>>{})); }

//--- po-value-vs-value.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T, size_t N> int32_t f(const std::array<T, N>&) { return 1; } template<typename T> int32_t f(const std::array<T, 3>&) { return 2; } template<size_t N> int32_t f(const std::array<char, N>&) { return 3; }
int main() { std::println("{} {} {}", f(std::array<int32_t, 2>{}), f(std::array<int32_t, 3>{}), f(std::array<char, 2>{})); }

//--- po-value-vs-value-ambiguous.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> int32_t f(const std::array<T, 3>&) { return 2; } template<size_t N> int32_t f(const std::array<char, N>&) { return 3; }
int main() { return f(std::array<char, 3>{}); }

//--- po-two-params-cross.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> int32_t f(T, T*) { return 1; } template<typename T> int32_t f(T, int32_t*) { return 2; }
int main() { int32_t v = 1; return f(v, &v); }

//--- po-by-value-and-ref.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> int32_t f(T) { return 1; } template<typename T> int32_t f(const T&) { return 2; }
int main() { const int32_t c = 1; return f(c); }

//--- po-forward-vs-value-const-ref.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> int32_t f(const T&) { return 1; } template<typename T> int32_t f(T&&) { return 2; }
int main() { const int32_t c = 1; std::println("{} {}", f(c), f(std::move(c))); }

//--- po-nontemplate-first.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> int32_t f(T) { return 1; } int32_t f(int32_t) { return 2; } int32_t f(double) { return 3; }
int main() { std::println("{} {} {}", f(1), f('a'), f(1.0)); }

//--- po-nontemplate-conversion.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> int32_t f(T, T) { return 1; } int32_t f(int64_t, int64_t) { return 2; }
int main() { std::println("{} {}", f(1, 2), f(int32_t(1), int64_t(2))); }

//--- po-tuple-pack.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename... T> int32_t f(std::tuple<T...>) { return 1; } template<typename T, typename... U> int32_t f(std::tuple<T, U...>) { return 2; } template<typename T> int32_t f(std::tuple<T>) { return 3; }
int main() { std::println("{} {} {}", f(std::tuple<>{}), f(std::tuple<int32_t>{1}), f(std::tuple<int32_t, char>{1, 'a'})); }

//--- po-function-type.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> int32_t f(T) { return 1; } template<typename R, typename A> using Fn = R (*)(A); template<typename R, typename A> int32_t f(Fn<R, A>) { return 2; } template<typename A> int32_t f(Fn<int32_t, A>) { return 3; } int32_t a(char) { return 1; } bool b(char) { return true; }
int main() { std::println("{} {}", f(&a), f(&b)); }

//--- ty-cv.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct W { }; template<typename T> size_t f(W<const T>) { return sizeof(T); } template<typename T> bool g(W<T>) { return std::is_same_v<T, const char>; }
int main() { std::println("{} {}", f(W<const char>{}), g(W<const char>{})); }

//--- ty-cv-mismatch.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct W { }; template<typename T> size_t f(W<const T>) { return sizeof(T); }
int main() { return int32_t(f(W<char>{})); }

//--- ty-ref-args.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct W { }; template<typename T> int32_t f(W<T&>) { return 1; } template<typename T> int32_t f(W<T&&>) { return 2; } template<typename T> int32_t f(W<T>) { return 3; }
int main() { std::println("{} {} {}", f(W<char&>{}), f(W<char&&>{}), f(W<char>{})); }

//--- ty-function-type.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct W { }; template<typename R, typename... A> size_t f(W<R(A...)>) { return sizeof(R) * 10 + sizeof...(A); }
int main() { std::println("{}", f(W<int32_t(char, double)>{})); }

//--- ty-std-function.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename R, typename A> R f(const std::function<R(A)>& g, A a) { return g(a); }
int main() { std::function<int32_t(char)> g = [](char c) { return 5; }; std::println("{}", f(g, 'a')); }

//--- ty-std-function-lambda.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename R, typename A> R f(const std::function<R(A)>& g, A a) { return g(a); }
int main() { return f([](char c) { return 5; }, 'a'); }

//--- ty-template-template.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<template<typename> typename C, typename T> size_t f(C<T>) { return sizeof(T); } template<typename T> struct W { };
int main() { std::println("{}", f(W<double>{})); }

//--- ty-template-template-pack.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<template<typename...> typename C, typename... T> size_t f(const C<T...>&) { return sizeof...(T); }
int main() { std::println("{} {}", f(std::tuple<char, bool, double>{'a', true, 1.0}), f(std::pair<char, char>{'a', 'b'})); }

//--- ty-value-type-must-match.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<int32_t N> struct W { }; template<int64_t N> int32_t f(W<N>) { return 1; }
int main() { return f(W<3>{}); }

//--- ty-value-auto.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<auto N> struct W { }; template<auto N> auto f(W<N>) { return N; }
int main() { std::println("{} {}", f(W<3>{}), f(W<'c'>{})); }

//--- ty-value-type-deduced.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T, T N> struct W { }; template<typename T, T N> bool f(W<T, N>) { return std::is_same_v<T, char>; }
int main() { std::println("{}", f(W<char, 'c'>{})); }

//--- ty-value-type-from-value.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<int64_t N> struct W { }; template<typename T, T N> size_t f(W<N>) { return sizeof(T); }
int main() { std::println("{}", f(W<3>{})); }

//--- ty-value-expr.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<size_t N> struct W { }; template<size_t N> size_t f(W<N + 1>) { return N; }
int main() { return int32_t(f(W<3>{})); }

//--- ty-value-expr-other.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<size_t N> struct W { }; template<size_t N> size_t f(W<N>, W<N + 1>) { return N; }
int main() { std::println("{}", f(W<3>{}, W<4>{})); return int32_t(f(W<3>{}, W<5>{})); }

//--- ty-array-size.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T, size_t N> size_t f(const std::array<T, N>& a) { return N * sizeof(T); }
int main() { std::println("{}", f(std::array{1, 2, 3})); }

//--- ty-nondeduced-nested.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct W { using type = T; struct I { }; }; template<typename T> int32_t f(typename W<T>::I) { return 1; }
int main() { return f(W<char>::I{}); }

//--- ty-nondeduced-and-deduced.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct W { using type = T; }; template<typename T> size_t f(typename W<T>::type a, T b) { return sizeof(T); }
int main() { std::println("{}", f(3, int64_t(4))); }

//--- ty-decltype-nondeduced.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> size_t f(T a, decltype(a) b) { return sizeof(b); }
int main() { std::println("{}", f(int64_t(3), int32_t(4))); }

//--- ty-nested-pack.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename... T> struct L { }; template<typename... A, typename... B> size_t f(L<L<A...>, L<B...>>) { return sizeof...(A) * 10 + sizeof...(B); }
int main() { std::println("{}", f(L<L<int32_t, char>, L<bool>>{})); }

//--- ty-pack-not-last.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename... T> struct L { }; template<typename... A> size_t f(L<A..., int32_t>) { return sizeof...(A); }
int main() { return int32_t(f(L<char, int32_t>{})); }

//--- ty-pack-pattern.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename... T> struct L { }; template<typename... A> size_t f(L<A*...>) { return (sizeof(A) + ... + size_t(0)); }
int main() { std::println("{}", f(L<char*, int32_t*>{})); }

//--- ty-pack-pattern-mismatch.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename... T> struct L { }; template<typename... A> size_t f(L<A*...>) { return 0; }
int main() { return int32_t(f(L<char*, int32_t>{})); }

//--- ty-pack-values.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<int32_t... N> struct L { }; template<int32_t F, int32_t... N> int32_t f(L<F, N...>) { return F * 100 + (N + ... + 0); }
int main() { std::println("{}", f(L<4, 5, 6>{})); }

//--- ty-pack-fixed-explicit.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename... T> int32_t f(std::tuple<T...>) { return int32_t(sizeof...(T)); }
int main() { std::println("{}", f<int32_t>(std::tuple<int32_t, char>{1, 'a'})); return f<char>(std::tuple<int32_t, char>{1, 'a'}); }

//--- ty-explicit-object.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct S { template<typename Self> int32_t f(this Self&& s) { return std::is_same_v<Self, S&> ? 1 : std::is_same_v<Self, const S&> ? 2 : 3; } };
int main() { S s; const S c; std::println("{} {} {}", s.f(), c.f(), S{}.f()); }

//--- ty-alias-arg.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> using P = std::pair<T, T>; template<typename T> size_t f(P<T>) { return sizeof(T); }
int main() { std::println("{}", f(std::pair<char, char>{'a', 'b'})); return int32_t(f(std::pair<char, bool>{'a', true})); }

//--- ty-deduce-through-derived-pack.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename... T> struct L { }; struct D : L<int32_t, char> { }; template<typename... T> size_t f(const L<T...>&) { return sizeof...(T); }
int main() { std::println("{}", f(D{})); }

//--- ov-args-each-template.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> T mx(T a, T b) { return a > b ? a : b; } int32_t mx(int32_t a, char b) { return 7; }
int main() { std::println("{} {} {}", mx(1, 2), mx('a', 'b'), mx(1, 'b')); }

//--- ov-template-only-if-deduced.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct B { }; template<typename T> struct D : B<T> { }; template<typename T> int32_t f(B<T>&) { return 1; } int32_t g(B<int32_t>& b, D<int32_t>& d) { return f(b) + f(d); }
int main() { B<int32_t> b; D<int32_t> d; std::println("{}", g(b, d)); }

//--- ov-declared-not-defined.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> int32_t f(T); int main() { return f(1); }

//--- ov-signature-made-for-all.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct Bad { static_assert(sizeof(T) > 100); using type = T; }; template<typename T> typename Bad<T>::type f(T*) { return 1; } template<typename T> int32_t f(T) { return 2; }
int main() { std::println("{}", f(3)); }

//--- rq-sfinae-in-concept.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct M { using type = int32_t; }; template<typename T> typename T::type f(T) { return 1; } template<typename T> concept C = requires(T t) { f(t); };
int main() { std::println("{} {}", C<M>, C<int32_t>); }

//--- rq-explicit-in-concept.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> int32_t f(T* p) { return 1; } template<typename T> concept C = requires { f<T>(nullptr); };
int main() { std::println("{} {}", C<int32_t>, C<int32_t&>); }

//--- rq-constraint-before-signature.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> requires (sizeof(T) == 1) typename T::type f(T) { return 1; } template<typename T> int32_t f(T) { return 2; }
int main() { std::println("{}", f(3)); }

//--- op-explicit.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { template<typename T> size_t operator()(T x) const { return sizeof(T); } template<typename T> T operator+(int32_t x) const { return T(x); } };
int main() { A a; const A* p = &a; auto l = []<typename T>(T x) { return sizeof(T); }; std::println("{} {} {} {} {}", A{}.operator()<int64_t>(1), p->operator()<char>('a'), a.template operator()<int64_t>(1), l.operator()<int64_t>(1), a.operator+<double>(3)); }

//--- op-explicit-base.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { template<typename T> size_t operator()(T x) const { return sizeof(T); } }; struct B : A { };
int main() { B b; std::println("{}", b.A::operator()<int64_t>(1)); }

//--- op-explicit-this.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { template<typename T> size_t operator()() const { return sizeof(T); } size_t g() const { return this->operator()<double>() + (*this).operator()<char>(); } };
int main() { std::println("{}", A{}.g()); }

//--- op-explicit-no-params.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
int main() { auto l = []<size_t N>() { return N; }; std::println("{}", l.operator()<4>()); auto m = []<typename... T>() { return sizeof...(T); }; std::println("{}", m.template operator()<int32_t, char>()); }

//--- op-explicit-in-template.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename F> size_t call(F f) { return f.template operator()<double>() + f.template operator()<char>(); }
int main() { std::println("{}", call([]<typename T>() { return sizeof(T); })); }

//--- op-free-explicit.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v; }; template<typename T> int32_t operator+(A a, T b) { return a.v + int32_t(sizeof(T)); }
int main() { std::println("{}", operator+<int64_t>(A{1}, 2)); }

//--- po-args-given.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> int32_t f(T, int32_t = 1) { return 1; } template<typename T> int32_t f(T*, double = 1.0) { return 2; }
int main() { int32_t v = 1; std::println("{} {}", f(&v), f(v)); }

//--- po-args-given-pack.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> int32_t f(T, int32_t = 1) { return 1; } template<typename T, typename... U> int32_t f(T*, U...) { return 2; }
int main() { int32_t v = 1; std::println("{} {}", f(&v), f(v)); }

//--- po-args-given-same.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> int32_t f(T) { return 1; } template<typename T> int32_t f(T, int32_t = 1) { return 2; }
int main() { return f(1); }

//--- po-args-given-pack-tie.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> int32_t f(T, int32_t = 1) { return 1; } template<typename T, typename... U> int32_t f(T, U...) { return 2; }
int main() { std::println("{} {}", f(1), f(1, 2)); }

//--- po-args-given-member.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct S { template<typename T> int32_t f(T) const { return 1; } template<typename T> int32_t f(T*, int32_t = 1) const { return 2; } template<typename T> static int32_t g(T) { return 1; } template<typename T> static int32_t g(T*, int32_t = 1) { return 2; } int32_t h(int32_t* p) const { return f(p) * 10 + g(p); } };
int main() { int32_t v = 1; std::println("{} {} {} {}", S{}.f(&v), S::g(&v), S{}.g(&v), S{}.h(&v)); }

//--- po-args-given-ctor.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct S { int32_t k; template<typename T> S(T) : k(1) { } template<typename T> S(T*, int32_t = 1) : k(2) { } };
int main() { int32_t v = 1; std::println("{} {}", S{&v}.k, S{v}.k); }

//--- po-args-given-nondeduced.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct I { using type = T; }; template<typename T> int32_t f(T*, typename I<T>::type = T()) { return 1; } template<typename T> int32_t f(T) { return 2; }
int main() { int32_t v = 1; std::println("{} {}", f(&v), f(v)); }

//--- vt-conflict.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<int64_t N> struct W { }; template<typename T, T N> size_t f(W<N>, T) { return sizeof(T); }
int main() { std::println("{}", f(W<3>{}, int64_t(1))); return int32_t(f(W<3>{}, 1)); }

//--- vt-pack.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<int64_t... N> struct W { }; template<typename T, T... N> size_t f(W<N...>) { return sizeof(T) * 10 + sizeof...(N); }
int main() { std::println("{}", f(W<3, 4, 5>{})); }

//--- vt-partial.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<char N> struct W { }; template<typename T> struct P { static constexpr int32_t k = 1; }; template<typename T, T N> struct P<W<N>> { static constexpr int32_t k = int32_t(sizeof(T)) + 10; };
int main() { std::println("{} {}", P<W<'a'>>::k, P<int32_t>::k); }

//--- vt-array.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T, typename U, U N> size_t f(const std::array<T, N>& a) { return sizeof(U) * 10 + N; }
int main() { std::println("{}", f(std::array{1, 2, 3})); }

//--- gl-immediate.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
consteval int32_t sq(int32_t x) { return x * x; } using F = int32_t (*)(int32_t);
int main() { F f = [](auto x) { return sq(x); }; return f(2); }

//--- gl-immediate-constant.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
consteval int32_t sq(int32_t x) { return x * x; } using F = int32_t (*)(int32_t);
consteval int32_t g() { F f = [](auto x) { return sq(x); }; return f(3); }
int main() { std::println("{}", g()); }

//--- gl-consteval.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
using F = int32_t (*)(int32_t);
int main() { F f = [](auto x) consteval { return x; }; return f(2); }

//--- gl-mutable.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
using F = int32_t (*)(int32_t);
int main() { F f = [](auto x) mutable { x += 1; return x; }; std::println("{}", f(2)); }

//--- gl-derived.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
using F = int32_t (*)(int32_t); template<typename... T> struct Ov : T... { using T::operator()...; };
int main() { auto a = [](auto x) { return x * 2; }; Ov<decltype(a)> o{a}; F f = o; std::println("{}", f(2)); }

//--- gl-derived-two.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
using F = int32_t (*)(int32_t); struct X { }; template<typename... T> struct Ov : T... { using T::operator()...; };
int main() { auto a = [](auto x) requires (sizeof(x) == 4) { return x * 2; }; auto b = [](char x) { return 1; }; Ov<decltype(a), decltype(b)> o{a, b}; F f = o; std::println("{}", f(2)); }

//--- gl-in-template.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> using F = T (*)(T); template<typename T> F<T> make() { return [](auto x) { return T(x + T(1)); }; }
int main() { std::println("{} {}", make<int32_t>()(2), make<double>()(2.5)); }

//--- gl-static-local.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
using F = int32_t (*)(int32_t);
template<typename T> constinit int32_t n = 0;
int main() { auto l = [](auto x) { n<decltype(x)> += 1; return n<decltype(x)> * 10 + int32_t(sizeof(x)); }; F f = l; int32_t a = f(1); int32_t b = l(1); int32_t c = l('a'); std::println("{} {} {}", a, b, c); }

//--- gl-explicit-this.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
using F = int32_t (*)(int32_t);
int main() { F f = [](this auto self, auto x) { return x; }; return f(1); }

//--- gl-auto-param-param.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
using F = int32_t (*)(int32_t); int32_t apply(F f) { return f(4); }
int main() { auto l = [](auto x) -> decltype(x) { return x; }; std::println("{} {}", apply(l), l(3.5)); bool b = static_cast<F>(l) == static_cast<F>(l); std::println("{}", b); }

//--- gl-two-types.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
using F = int32_t (*)(int32_t); using G = double (*)(double);
int main() { auto l = [](auto x) { return x + x; }; F f = l; G g = l; std::println("{} {}", f(2), g(1.5)); }

//--- gl-bad-body.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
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
int main() { F f = [](auto x) { return x.y; }; return 0; }

//--- gl-global.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
using F = int32_t (*)(int32_t); constexpr auto l = [](auto x) { return x * 3; }; constexpr F table = l;
int main() { static_assert(table(2) == 6); std::println("{}", table(3)); }

//--- gl-named.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
int main() { auto l = [](auto x) { return x * 3; }; std::println("{}", l.operator()<int32_t>(4)); }

//--- gl-assign.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
using F = int32_t (*)(int32_t);
int main() { F f = nullptr; f = [](auto x) { return x * 3; }; std::println("{} {}", f(3), f != nullptr); }

//--- gl-ternary.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
using F = int32_t (*)(int32_t);
int main() { bool b = true; F f = b ? F([](auto x) { return x; }) : F([](auto x) { return x * 2; }); std::println("{}", f(3)); }

//--- gl-function-ptr-overload.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
using F = int32_t (*)(int32_t); using G = int32_t (*)(int32_t, int32_t); int32_t g(F f) { return f(1); } int32_t g(G f) { return f(1, 2); }
int main() { std::println("{} {}", g([](auto x) { return x; }), g([](auto x, auto y) { return x + y; })); }

//--- al-function-pointer.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename R, typename A> using Fn = R (*)(A); int32_t id(int32_t x) { return x; } template<typename T> T f(Fn<T, T> g, T x) { return g(x); } template<typename U> size_t h(Fn<int32_t, U> g) { return sizeof(U); }
int main() { std::println("{} {}", f(&id, 3), h(&id)); }

//--- al-function-pointer-pack.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename R, typename... A> using Fn = R (*)(A...); int32_t id(int32_t x, char c) { return x; } template<typename T, typename... U> size_t f(Fn<T, U...> g) { return sizeof(T) * 10 + sizeof...(U); } template<typename T, typename... U> size_t h(Fn<T, U*...> g) { return sizeof...(U); } void z(char* a, bool* b) { }
int main() { std::println("{} {}", f(&id), h(&z)); }

//--- al-function-pointer-pack-fixed.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename R, typename... A> using Fn = R (*)(A...); int32_t id(int32_t x, char c) { return x; } template<typename T> size_t f(Fn<T, T, char> g) { return sizeof(T); }
int main() { std::println("{}", f(&id)); }

//--- al-function-type.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename R, typename... A> using Sig = R(A...); template<typename T> int32_t f(const std::function<Sig<T, T>>& g) { return g(4); }
int main() { std::function<int32_t(int32_t)> g = [](int32_t x) { return x + 1; }; std::println("{}", f(g)); }

//--- al-function-conflict.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename R, typename A> using Fn = R (*)(A); int32_t id(char x) { return 1; } template<typename T> T f(Fn<T, T> g) { return T(); }
int main() { return f(&id); }

//--- al-function-nondeduced.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct I { using type = T; }; template<typename R, typename A> using Fn = R (*)(typename I<A>::type); int32_t id(int32_t x) { return x; } template<typename T, typename U> T f(Fn<T, U> g, U x) { return g(x); }
int main() { std::println("{}", f(&id, 3)); }

//--- al-function-order.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename R, typename A> using Fn = R (*)(A); int32_t id(int32_t x) { return x; } template<typename T> int32_t f(T) { return 1; } template<typename T, typename U> int32_t f(Fn<T, U>) { return 2; } template<typename U> int32_t f(Fn<U, U>) { return 3; } int32_t g(char) { return 1; }
int main() { std::println("{} {} {}", f(1), f(&id), f(&g)); }

//--- al-function-decltype.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename A> using Fn = decltype(A()) (*)(A); int32_t id(int32_t x) { return x; } template<typename T> int32_t f(Fn<T> g, T x) { return g(x); }
int main() { std::println("{}", f(&id, 3)); }

//--- al-function-same-name.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename U, typename T> using Fn = T (*)(U); int32_t id(char x) { return 7; } template<typename T, typename U> size_t f(Fn<T, U> g) { return sizeof(T) * 10 + sizeof(U); }
int main() { std::println("{}", f(&id)); }

//--- op-qualified-explicit.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { template<typename T> static size_t operator()(T x) { return sizeof(T); } }; using F = size_t (*)(char);
int main() { F f = &A::operator()<char>; std::println("{} {}", A::operator()<double>(1.0), f('a')); }

//--- op-explicit-in-template-short.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename F> size_t call(F f) { return f.operator()<char>(); }
int main() { std::println("{}", call([]<typename T>() { return sizeof(T); })); }

//--- op-template-without-args.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { template<typename T> size_t operator()(T x) const { return sizeof(T); } };
int main() { return int32_t(A{}.template operator()(1)); }

//--- cr-xvalue.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct S { int32_t v = 3; }; template<typename T> int32_t f(T& x) { return std::is_same_v<T, const S> ? 1 : 2; }
int main() { const S s; std::println("{}", f(std::move(s))); }

//--- cr-decltype.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct S { int32_t v = 3; }; const S make() { return S{}; } template<typename T> bool f(T&& x) { return std::is_same_v<T, const S>; }
int main() { std::println("{} {}", std::is_same_v<decltype(make()), const S>, f(make())); }

//--- cr-member.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct S { int32_t v = 3; int32_t g() { return 1; } int32_t g() const { return 2; } }; const S make() { return S{}; }
int main() { std::println("{}", make().g()); }

//--- cr-ref.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct S { int32_t v = 3; }; const S make() { return S{}; } template<typename T> int32_t f(T& x) { return std::is_same_v<T, const S> ? 1 : 2; }
int main() { std::println("{}", f(make())); }

//--- vt-partial-two.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<int32_t N> struct W { }; template<typename T> struct P { static constexpr int32_t k = 1; }; template<typename T, T N> struct P<W<N>> { static constexpr int32_t k = 2; }; template<int32_t N> struct P<std::pair<W<N>, W<N>>> { static constexpr int32_t k = 3; }; template<typename T, T N, typename U> struct P<std::pair<W<N>, U>> { static constexpr int32_t k = 4; };
int main() { std::println("{} {} {}", P<W<1>>::k, P<std::pair<W<1>, W<1>>>::k, P<std::pair<W<1>, W<2>>>::k); }

//--- cr-int-ref.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
const int32_t make() { return 3; } template<typename T> int32_t f(T& x) { return x; }
int main() { return f(make()); }

//--- cr-operator-assign.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct S { int32_t v = 3; const S operator+(const S& o) const { return S{v + o.v}; } }; 
int main() { S a; S b; (a + b) = a; return 0; }

//--- cr-assign-move.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct S { int32_t v = 3; };
int main() { const S s; S t; std::move(s) = t; return 0; }

//--- cr-assign-temp.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct S { int32_t v = 3; }; S make() { return S{}; }
int main() { S t; make() = t; S{} = t; std::println("{}", t.v); }

//--- call-derived-by-value.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct B { int32_t v = 1; }; struct D : B<char> {}; template<typename T> size_t h(B<T>) { return sizeof(T); }
int main() { D d; std::println("{}", h(d)); }

//--- call-init-list-written.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> size_t f(std::initializer_list<T> l) { return l.size() * sizeof(T); } template<typename T> size_t g(std::vector<T> v, T x) { return v.size() * sizeof(T); } struct P { int32_t a; int32_t b; }; template<typename T> int32_t h(T x) { return x.a + x.b; }
int main() { std::initializer_list<int32_t> l = {1, 2, 3}; std::println("{} {} {}", f(l), g(std::vector<char>{{'a', 'b'}}, 'c'), h(P{1, 2})); }

//--- call-overloaded-arg-other-first.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename R, typename A> using Fn = R (*)(A); int32_t h(char c) { return 1; } int32_t h(int32_t a) { return 2; }
template<typename A> int32_t f(A a, Fn<int32_t, A> p) { return p(a); }
int main() { std::println("{} {}", f('a', &h), f(1, h)); }

//--- call-template-arg-other-decides.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename R, typename A> using Fn = R (*)(A); template<typename T> int32_t h(T c) { return int32_t(sizeof(T)); }
template<typename A> int32_t f(Fn<int32_t, A> p, A a) { return p(a); }
int main() { std::println("{} {}", f(&h, 'a'), f(h, 1.0)); }

//--- call-const-pointer.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> int32_t f(const T* p) { return std::is_same_v<T, int32_t> ? 1 : 2; } template<typename T> int32_t g(T* const p) { return std::is_same_v<T, const int32_t> ? 1 : 2; } template<typename T> int32_t h(const T* const& p) { return 3; }
int main() { int32_t v = 1; const int32_t* c = &v; std::println("{} {} {} {} {}", f(&v), f(c), g(&v), g(c), h(&v)); }

//--- call-pointer-to-pointer.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> int32_t f(T** p) { return std::is_same_v<T, const char> ? 1 : 2; }
int main() { const char* c = nullptr; char* d = nullptr; std::println("{} {}", f(&c), f(&d)); }

//--- call-volatile.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> int32_t f(const T** p) { return 1; }
int main() { int32_t v = 1; int32_t* p = &v; return f(&p); }

//--- call-derived-pointer-const.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct B { }; struct D : B<char> { }; template<typename T> size_t f(const B<T>* p) { return sizeof(T); }
int main() { const D d; D e; std::println("{} {}", f(&d), f(&e)); }

//--- call-derived-two.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct B { }; struct D : B<char>, B<int32_t> { }; template<typename T> size_t f(const B<T>& p) { return sizeof(T); }
int main() { return int32_t(f(D{})); }

//--- call-conversion-not-tried.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct S { operator std::vector<int32_t>() const { return std::vector<int32_t>{}; } }; template<typename T> int32_t f(const std::vector<T>&) { return 1; }
int main() { return f(S{}); }

//--- call-conversion-explicit.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct S { operator std::vector<int32_t>() const { return std::vector<int32_t>{}; } }; template<typename T> int32_t f(const std::vector<T>&) { return 1; }
int main() { std::println("{}", f<int32_t>(S{})); }

//--- call-conversion-nondeduced-param.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> int32_t f(T a, int64_t b) { return int32_t(sizeof(T)) + int32_t(b); }
int main() { std::println("{}", f('a', int32_t(3))); }

//--- call-default-not-deduced.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> int32_t f(T a = 1) { return 1; }
int main() { return f(); }

//--- call-default-template-arg.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T = char> size_t f(T a = 'a') { return sizeof(T); }
int main() { std::println("{} {} {}", f(), f(1), f<double>(2.0)); }

//--- call-bitfield-enum.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
enum class E : uint8_t { A }; template<typename T> size_t f(T x) { return sizeof(T); }
int main() { std::println("{}", f(E::A)); }

//--- dc-friend-specialization.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> class A; template<typename T> int32_t peek(const A<T>& a) { return a.v; } template<typename T> class A { int32_t v = 4; friend int32_t peek<>(const A<T>&); };
int main() { std::println("{}", peek(A<int32_t>{})); }

//--- dc-specialization.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> int32_t f(T*) { return 1; } template<typename T> int32_t f(T) { return 2; } template<> int32_t f(int32_t*) { return 3; } template<> int32_t f<char>(char) { return 4; }
int main() { int32_t v = 1; std::println("{} {} {}", f(&v), f('a'), f(2.0)); }

//--- dc-explicit-instantiation.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> int32_t f(T) { return 1; } template int32_t f(int32_t); template int32_t f<char>(char);
int main() { std::println("{}", f(1)); }

//--- ov-over-mixed.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> int32_t f(T, T) { return 1; } int32_t f(double, double) { return 2; }
int main() { std::println("{} {}", f(1.0, 2.0), f('a', 'b')); }

//--- ov-template-args-only-templates.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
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
int main() { std::println("{} {} {}", f(1), f<>(1), f<int32_t>(1)); }

//--- ov-fail-explains.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> requires (sizeof(T) == 1) int32_t f(T) { return 1; } template<typename T> int32_t f(T*, T) { return 2; }
int main() { return f(1); }

//--- alias-value-param.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T, size_t N> using Arr = std::array<T, N>; template<typename T, size_t N> using Twice = std::array<T, N * 2>; template<typename U, size_t M> size_t f(const Arr<U, M>&) { return M; }
int main() { std::println("{} {}", f(std::array<char, 5>{}), f(Twice<char, 3>{})); }

//--- alias-value-expr.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T, size_t N> using Twice = std::array<T, N * 2>; template<typename U, size_t M> size_t f(const Twice<U, M>&) { return M; }
int main() { return int32_t(f(std::array<char, 4>{})); }

//--- po-pack-types-ambiguous.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T, typename... U> int32_t f(T, U*...) { return 1; } template<typename... T> int32_t f(T*...) { return 3; }
int main() { int32_t v = 1; return f(&v, &v); }
