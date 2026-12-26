// The C++ twins of test/audit/temp-res.kn, for utils/audit.py --cxx.

//--- res-typename-needed.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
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
template<typename T> int32_t f() { T::type x = 3; return x; }
int main() { return f<M>(); }

//--- res-typename-ok.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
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
template<typename T> int32_t f() { typename T::type x = 3; return x; }
int main() { std::println("{}", f<M>()); }

//--- res-typename-optional-return.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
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
template<typename T> T::type f() { return 4; }
int main() { std::println("{}", f<M>()); }

//--- res-typename-optional-member.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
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
template<typename T> struct S { T::type v; T::type g(T::type a) const { return a + v; } };
int main() { S<M> s{2}; std::println("{}", s.g(3)); }

//--- res-typename-optional-alias.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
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
template<typename T> using V = T::type;
template<typename T> struct S { using value = T::type; };
int main() { V<M> v = 3; S<M>::value w = 4; std::println("{} {}", v, w); }

//--- res-typename-optional-cast.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct M { using type = int64_t; };
template<typename T> int64_t f(int32_t x) { return static_cast<T::type>(x); }
int main() { std::println("{}", f<M>(4)); }

//--- res-typename-optional-trailing.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct M { using type = int64_t; };
template<typename T> auto f(int32_t x) -> T::type { return x; }
int main() { std::println("{}", f<M>(4)); }

//--- res-typename-optional-new.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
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
template<typename T> int32_t f() { auto p = std::make_unique<typename T::type>(5); return *p; }
int main() { std::println("{}", f<M>()); }

//--- res-typename-optional-default-arg.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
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
template<typename T, typename U = T::type> U f(T) { return U{6}; }
int main() { std::println("{}", f(M{})); }

//--- res-typename-optional-requires-param.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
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
template<typename T> concept C = requires(T::type x) { x + 1; };
int main() { std::println("{} {}", C<M>, C<int32_t>); }

//--- res-typename-param-of-function.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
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
template<typename T> int32_t f(T::type x) { return x; }
int main() { std::println("{}", f<M>(3)); }

//--- res-typename-local-param.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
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
template<typename T> int32_t f() { auto g = [](T::type x) { return x + 1; }; return g(3); }
int main() { std::println("{}", f<M>()); }

//--- res-typename-value-member.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct M { static constexpr int32_t type = 3; };
template<typename T> int32_t f() { return T::type * 2; }
int main() { std::println("{}", f<M>()); }

//--- res-typename-not-a-type.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct M { static constexpr int32_t type = 3; };
template<typename T> int32_t f() { typename T::type x = 1; return x; }
int main() { return f<M>(); }

//--- res-typename-missing.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct M {};
template<typename T> struct S { typename T::type v; };
int main() { S<M> s; return 0; }

//--- res-typename-outside.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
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
int main() { typename M::type x = 3; std::println("{}", x); }

//--- res-typename-unqualified.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> int32_t f() { typename T x = 3; return x; }
int main() { return f<int32_t>(); }

//--- res-typename-elaborated.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct M { struct type { int32_t v = 3; }; };
template<typename T> int32_t f() { struct T::type x; return x.v; }
int main() { std::println("{}", f<M>()); }

//--- res-typename-base.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct M { struct type { int32_t v = 3; }; };
template<typename T> struct D : T::type { };
int main() { std::println("{}", D<M>{}.v); }

//--- res-typename-init-base.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct M { struct type { int32_t v; type(int32_t x) : v(x) {} }; };
template<typename T> struct D : T::type { D() : T::type(8) {} };
int main() { std::println("{}", D<M>{}.v); }

//--- res-typename-hides-field.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { struct X {}; int32_t X; };
template<typename T> int32_t f(T t) { typename T::X x; return 0; }
int main() { return f(A{}); }

//--- res-template-keyword.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct M { template<typename U> U get() const { return U{7}; } };
template<typename T> int32_t f(const T& t) { return t.template get<int32_t>(); }
int main() { std::println("{}", f(M{})); }

//--- res-template-keyword-static.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct M { template<typename U> static U get() { return U{7}; } };
template<typename T> int32_t f() { return T::template get<int32_t>(); }
int main() { std::println("{}", f<M>()); }

//--- res-template-keyword-missing.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct M { template<typename U> U get() const { return U{7}; } };
template<typename T> int32_t f(const T& t) { return t.get<int32_t>(); }
int main() { std::println("{}", f(M{})); }

//--- res-nondep-undeclared.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> int32_t f(T x) { return nosuch(3); }
int main() { return 0; }

//--- res-nondep-undeclared-used.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> int32_t f(T x) { return nosuch(3); }
int main() { return f(1); }

//--- res-nondep-type-error.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct P {};
template<typename T> int32_t f(T x) { P p; return p.nothing; }
int main() { return 0; }

//--- res-nondep-unknown-type.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct A { NoSuch* p; };
int main() { return 0; }

//--- res-nondep-static-assert.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> int32_t f(T x) { static_assert(false, "no"); return 0; }
int main() { std::println("ok"); }

//--- res-nondep-static-assert-used.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> int32_t f(T x) { static_assert(false, "no"); return 0; }
int main() { return f(1); }

//--- res-nondep-if-constexpr-assert.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> int32_t f(T x) { if constexpr (sizeof(T) == 4) { return 4; } else { static_assert(false, "size"); return 0; } }
int main() { std::println("{}", f(1)); }

//--- res-if-constexpr-dropped-dependent.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> int32_t f(T x) { if constexpr (std::is_same_v<T, char>) { return int32_t(x); } else { return int32_t(x.size()); } }
int main() { std::println("{} {}", f('a'), f(std::string{"abc"})); }

//--- res-if-constexpr-dropped-nondep.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> int32_t f(T x) { if constexpr (sizeof(T) == 4) { return 1; } else { return nosuch(1); } }
int main() { std::println("{}", f(1)); }

//--- res-body-syntax.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> int32_t f(T x) { return x +; }
int main() { return 0; }

//--- res-unused-dep-never-valid.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct A { void f() { T* p = 0.5; } };
int main() { A<int32_t> a; std::println("ok"); }

//--- res-undeclared-after.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> int32_t f(T x) { return later(x); }
struct P { int32_t v; };
int32_t later(P p) { return p.v; }
int main() { std::println("{}", f(P{4})); }

//--- res-undeclared-after-builtin.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> int32_t f(T x) { return later(x); }
int32_t later(int32_t p) { return p; }
int main() { std::println("{}", f(4)); }

//--- res-nondep-overload-later.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
int32_t g(double) { return 1; }
template<typename T> int32_t f(T x) { return g(1.5) + g(static_cast<double>(x)); }
int32_t g(float) { return 2; }
int main() { std::println("{}", f(4.0f)); }

//--- res-dep-overload-later-builtin.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
int32_t g(int64_t) { return 1; }
template<typename T> int32_t f(T x) { return g(x); }
int32_t g(int32_t) { return 2; }
int main() { std::println("{}", f(4)); }

//--- res-dep-overload-later-class.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct P { operator int64_t() const { return 1; } };
int32_t g(int64_t) { return 1; }
template<typename T> int32_t f(T x) { return g(x); }
int32_t g(P) { return 2; }
int main() { std::println("{}", f(P{})); }

//--- local-injected-name.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct N { T v; N* next = nullptr; static N make(T x) { return N{x}; } };
int main() { auto n = N<int32_t>::make(3); std::println("{}", n.v); }

//--- local-injected-with-args.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct N { T v; N<double> other() const { return N<double>{static_cast<double>(v) + 0.5}; } };
int main() { std::println("{}", N<int32_t>{3}.other().v); }

//--- local-injected-as-type-arg.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct Box { T t; }; template<typename T> struct N { T v; Box<N> box() const { return Box<N>{*this}; } };
int main() { std::println("{}", N<int32_t>{3}.box().t.v); }

//--- local-injected-in-derived.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct B { T v; }; template<typename T> struct D : B<T> { typename D::B get() const { return *this; } };
int main() { D<int32_t> d{B<int32_t>{3}}; std::println("{}", d.get().v); }

//--- local-injected-in-derived-plain.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct B { T v; }; struct D : B<int32_t> { B get() const { return *this; } };
int main() { D d{B<int32_t>{3}}; std::println("{}", d.get().v); }

//--- local-injected-qualified.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct B { T v; };
int main() { B<int32_t>::B<int32_t> b{4}; std::println("{}", b.v); }

//--- local-injected-ambiguous.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct B { int32_t n = 1; }; struct D : B<int32_t>, B<char> { int32_t f() { B* p = nullptr; return 0; } };
int main() { return D{}.f(); }

//--- local-injected-ambiguous-args.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct B { int32_t n = 1; }; struct D : B<int32_t>, B<char> { int32_t f() { B<char>& p = *this; return p.n; } };
int main() { std::println("{}", D{}.f()); }

//--- local-injected-ctor-init.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct B { T v; B(T x) : v(x) {} }; template<typename T> struct D : B<T> { D() : B<T>(4) {} }; struct E : B<int32_t> { E() : B(5) {} };
int main() { std::println("{} {}", D<int32_t>{}.v, E{}.v); }

//--- local-injected-ctor-init-dep.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct B { T v; B(T x) : v(x) {} }; template<typename T> struct D : B<T> { D() : B(4) {} };
int main() { std::println("{}", D<int32_t>{}.v); }

//--- local-injected-spec.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct S { int32_t v = 0; }; template<> struct S<bool> { int32_t v = 1; S copy() const { return *this; } };
int main() { std::println("{}", S<bool>{}.copy().v); }

//--- local-injected-partial.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct S { int32_t v = 0; }; template<typename T> struct S<T*> { int32_t v = 2; S copy() const { return *this; } S<T> inner() const { return S<T>{}; } };
int main() { std::println("{} {}", S<char*>{}.copy().v, S<char*>{}.inner().v); }

//--- local-member-hides-param.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct A { struct B { int32_t v = 1; }; using T2 = B; }; 
template<typename B> struct D : A<int32_t> { B b; };
int main() { D<char> d{}; std::println("{}", sizeof(d.b)); }

//--- local-base-member-vs-param.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { struct B { int32_t v = 1; }; int32_t Y = 0; };
template<typename B, typename a> struct X : A { B b; a c; };
int main() { X<char, char> x{}; std::println("{} {}", sizeof(x.b), sizeof(x.c)); }

//--- local-param-shadow-local.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T, int32_t i> struct Y { int32_t T; };
int main() { Y<int32_t, 1> y; return 0; }

//--- local-param-shadow-in-body.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T, int32_t i> int32_t f(T t) { int32_t i = 3; return i; }
int main() { return f<int32_t, 2>(1); }

//--- local-param-hides-global.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
using T = char; constexpr int32_t N = 9;
template<typename T, int32_t N> int32_t f() { return int32_t(sizeof(T)) + N; }
int main() { std::println("{}", f<double, 1>()); }

//--- local-param-hides-template-name.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename X> struct X2 { template<typename X2> int32_t f(X2 v) { return int32_t(sizeof(v)); } };
int main() { std::println("{}", X2<char>{}.f(1.0)); }

//--- local-member-named-as-global-type.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct Item { int32_t a = 1; };
template<typename T> struct S { struct Item { T b = 2; }; Item get() { return Item{}; } };
int main() { std::println("{}", S<int32_t>{}.get().b); }

//--- dep-base-type-not-looked.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
using A = double;
template<typename T> struct B { using A = int32_t; };
template<typename T> struct X : B<T> { A a = A(0); };
int main() { X<int32_t> x; std::println("{}", sizeof(x.a)); }

//--- dep-base-function-vs-global.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
int32_t g() { return 1; }
template<typename T> struct B { int32_t g() { return 2; } };
template<typename T> struct X : B<T> { int32_t f() { return g(); } };
int main() { std::println("{}", X<int32_t>{}.f()); }

//--- dep-base-variable-vs-global.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
constexpr int32_t n = 1;
template<typename T> struct B { int32_t n = 2; };
template<typename T> struct X : B<T> { int32_t f() { return n; } };
int main() { std::println("{}", X<int32_t>{}.f()); }

//--- dep-base-this.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
constexpr int32_t n = 1;
template<typename T> struct B { int32_t n = 2; };
template<typename T> struct X : B<T> { int32_t f() { return this->n; } };
int main() { std::println("{}", X<int32_t>{}.f()); }

//--- dep-base-no-this.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct B { int32_t n = 2; };
template<typename T> struct X : B<T> { int32_t f() { return n; } };
int main() { std::println("{}", X<int32_t>{}.f()); }

//--- dep-base-only-in-spec.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
int32_t n() { return 1; }
template<typename T> struct B { }; template<> struct B<char> { int32_t n() { return 2; } };
template<typename T> struct X : B<T> { int32_t f() { return n(); } };
int main() { std::println("{} {}", X<int32_t>{}.f(), X<char>{}.f()); }

//--- dep-base-param.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct M { int32_t v = 4; int32_t get() { return v; } };
template<typename T> struct X : T { int32_t f() { return this->get() + T::v; } };
int main() { std::println("{}", X<M>{}.f()); }

//--- dep-nondep-base.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
constexpr int32_t n = 1;
struct B { int32_t n = 2; };
template<typename T> struct X : B { int32_t f() { return n; } };
int main() { std::println("{}", X<int32_t>{}.f()); }

//--- dep-current-inst-member.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct A { T a; int32_t f() { return A<T>::g() + A::g(); } int32_t g() { return 3; } };
int main() { std::println("{}", A<int32_t>{}.f()); }

//--- dep-current-inst-type.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct A { struct B { T v; }; A<T>::B b; A::B c; typename A<T*>::B* d; };
int main() { A<int32_t> a{{1}, {2}, nullptr}; std::println("{} {}", a.b.v, a.c.v); }

//--- dep-current-inst-nested-base.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct A { struct B { int32_t k = 5; }; struct C : B { int32_t g() { return k; } }; };
int main() { std::println("{}", A<int32_t>::C{}.g()); }

//--- dep-sizeof-dep.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct A { static constexpr size_t n = sizeof(T); std::array<char, sizeof(T) * 2> b; };
int main() { std::println("{} {}", A<double>::n, sizeof(A<double>)); }

//--- dep-value-in-array.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<size_t N> struct A { std::array<int32_t, N + 1> v; };
int main() { std::println("{}", sizeof(A<3>)); }

//--- dep-adl-only-args.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct P { friend int32_t h(P) { return 5; } };
template<typename T> int32_t f(T x) { return h(x); }
int main() { std::println("{}", f(P{})); }

//--- dep-adl-and-ordinary.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
int32_t h(int32_t) { return 1; }
struct P { friend int32_t h(P) { return 5; } };
template<typename T> int32_t f(T x) { return h(x) + h(1); }
int main() { std::println("{}", f(P{})); }

//--- dep-adl-in-operator.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct P { int32_t v; friend P operator+(P a, P b) { return P{a.v + b.v}; } };
template<typename T> T sum(T a, T b) { return a + b; }
int main() { std::println("{}", sum(P{1}, P{2}).v); }

//--- dep-adl-blocked-by-local.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct P { friend int32_t h(P) { return 5; } };
template<typename T> int32_t f(T x) { auto h = [](T) { return 1; }; return h(x); }
int main() { std::println("{}", f(P{})); }

//--- dep-adl-blocked-by-member.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct P { friend int32_t h(P) { return 5; } };
template<typename T> struct S { int32_t h(int32_t) { return 1; } int32_t f(T x) { return h(x); } };
int main() { return S<P>{}.f(P{}); }

//--- dep-adl-qualified.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct P { friend int32_t h(P) { return 5; } };
template<typename T> int32_t f(T x) { return ::h(x); }
int main() { return f(P{}); }

//--- dep-adl-template-id.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct P { template<typename U> friend U h(P) { return U{5}; } };
template<typename T> int32_t f(T x) { return h<int32_t>(x); }
int main() { std::println("{}", f(P{})); }

//--- dep-swap-idiom.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct P { int32_t v; friend void swap(P& a, P& b) { std::println("mine"); int32_t t = a.v; a.v = b.v; b.v = t; } };
template<typename T> void twist(T& a, T& b) { using std::swap; swap(a, b); }
int main() { P a{1}; P b{2}; int32_t c = 3; int32_t d = 4; twist(a, b); twist(c, d); std::println("{} {} {} {}", a.v, b.v, c, d); }

//--- dep-lambda-in-template.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> auto f(T x) { return [=](auto y) { return x + y; }; }
int main() { std::println("{} {}", f(1)(2), f(1.5)(2.0)); }

//--- dep-decltype.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T, typename U> auto add(T a, U b) -> decltype(a + b) { return a + b; }
int main() { std::println("{} {}", add(1, 2), add(1.5, 2.0)); }

//--- dep-this-in-trailing.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct S { T v; auto get() const -> decltype(v) { return v; } auto f() -> decltype(this->v) { return v; } };
int main() { S<int32_t> s{4}; std::println("{} {}", s.get(), s.f()); }

//--- dep-auto-variable.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> int32_t f(T x) { auto y = x; auto z = y.size(); return int32_t(z); }
int main() { std::println("{}", f(std::string{"abc"})); }

//--- dep-member-type-chain.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { struct B { struct C { int32_t v = 3; }; }; };
template<typename T> int32_t f() { typename T::B::C c; return c.v; }
int main() { std::println("{}", f<A>()); }

//--- dep-static-through-param.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { static int32_t g() { return 6; } static constexpr int32_t k = 2; enum class E { X = 4 }; };
template<typename T> int32_t f() { return T::g() + T::k + static_cast<int32_t>(T::E::X); }
int main() { std::println("{}", f<A>()); }

//--- dep-less-than-member.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { static constexpr int32_t k = 2; };
template<typename T> bool f(int32_t x) { return T::k < x && x > 1; }
int main() { std::println("{}", f<A>(4)); }

//--- dep-multiply-or-decl.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { static constexpr int32_t t = 2; };
template<typename T> int32_t f(int32_t p) { return T::t * p; }
int main() { std::println("{}", f<A>(4)); }

//--- dep-call-or-cast.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { using t = double; }; struct B { static int32_t t(int32_t x) { return x + 1; } };
template<typename T> auto f() { return typename T::t(3); } template<typename T> auto g() { return T::t(3); }
int main() { std::println("{} {}", f<A>() / 2.0, g<B>()); }

//--- dep-destructor-call.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> void f(T* p) { p->~T(); }
struct D { ~D() { std::println("d"); } };
int main() { std::optional<int32_t> o; int32_t x = 1; f(&x); std::println("end"); }

//--- dep-explicit-operator.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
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
template<typename T> T f(T a, T b) { return a.operator+(b); }
int main() { std::println("{}", f(A{1}, A{2}).v); }

//--- dep-conversion-op.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { operator int32_t() const { return 7; } };
template<typename T, typename U> U f(const T& a) { return a.operator U(); }
int main() { std::println("{}", f<A, int32_t>(A{})); }

//--- dep-range-for.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename C> int32_t total(const C& c) { int32_t s = 0; for (const auto& x : c) { s += x; } return s; }
int main() { std::println("{} {}", total(std::vector<int32_t>{{1, 2}}), total(std::array<int32_t, 2>{3, 4})); }

//--- dep-structured-binding.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct P { int32_t a; int32_t b; };
template<typename T> int32_t f(const T& t) { auto [x, y] = t; return x * y; }
int main() { std::println("{}", f(P{3, 4})); }

//--- dep-goto-name-rebinding.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> int32_t f(T x) { int32_t r = 0; { T x2 = x; r += int32_t(x2); } { int32_t x2 = 1; r += x2; } return r; }
int main() { std::println("{}", f('\x02')); }

//--- point-class-incomplete-then-complete.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct S { size_t size() const { return sizeof(T); } };
struct N { S<N>* s = nullptr; int32_t v = 1; };
int main() { std::println("{}", S<N>{}.size()); }

//--- point-local-type.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> int32_t f(T x) { return x.g(); }
int main() { struct L { int32_t g() { return 3; } }; std::println("{}", f(L{})); }

//--- point-friend-found.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct S { T v; friend int32_t get(const S& s) { return int32_t(s.v); } };
template<typename T> int32_t f(const T& t) { return get(t); }
int main() { std::println("{}", f(S<char>{'a'})); }

//--- point-default-member-init.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct S { T v = T{}; int32_t n = int32_t(sizeof(T)); };
int main() { std::println("{} {}", S<int64_t>{}.v, S<int64_t>{}.n); }

//--- inst-class-only-when-needed.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct Bad { T v; static_assert(sizeof(T) > 100); };
int main() { Bad<int32_t>* p = nullptr; std::println("{}", p == nullptr); }

//--- inst-class-pointer-param.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct Bad { static_assert(sizeof(T) > 100); };
int32_t f(Bad<int32_t>* p) { return p == nullptr ? 1 : 2; }
int main() { std::println("{}", f(nullptr)); }

//--- inst-class-ref-param.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct Bad { static_assert(sizeof(T) > 100); };
int32_t f(const Bad<int32_t>& p) { return 2; }
int main() { std::println("ok"); }

//--- inst-class-alias.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct Bad { static_assert(sizeof(T) > 100); };
using X = Bad<int32_t>;
int main() { std::println("ok"); }

//--- inst-class-as-arg.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct Bad { static_assert(sizeof(T) > 100); };
template<typename T> struct Tag { int32_t v = 3; };
int main() { std::println("{}", Tag<Bad<int32_t>>{}.v); }

//--- inst-class-is-same.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct Bad { static_assert(sizeof(T) > 100); };
int main() { std::println("{}", std::is_same_v<Bad<int32_t>, Bad<char>>); }

//--- inst-class-value.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct Bad { static_assert(sizeof(T) > 100); };
int main() { Bad<int32_t> b{}; return 0; }

//--- inst-class-decl-return.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct Bad { static_assert(sizeof(T) > 100); };
Bad<int32_t> make();
int main() { std::println("ok"); }

//--- inst-class-incomplete-primary.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct Z;
template<typename T> struct H { Z<T>* p = nullptr; };
int main() { H<int32_t> h; std::println("{}", h.p == nullptr); }

//--- inst-class-incomplete-value.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct Z;
int main() { Z<int32_t> z; return 0; }

//--- inst-class-incomplete-member.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct Z;
template<typename T> struct H { Z<T> z; };
int main() { H<int32_t> h; return 0; }

//--- inst-abstract-array.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { virtual void f() = 0; };
int main() { std::array<A, 2>* p = nullptr; std::println("{}", p == nullptr); }

//--- inst-member-lazy.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct S { T v; int32_t bad() { return v.nothing(); } int32_t good() { return 1; } };
int main() { std::println("{}", S<int32_t>{3}.good()); }

//--- inst-member-used.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct S { T v; int32_t bad() { return v.nothing(); } };
int main() { return S<int32_t>{3}.bad(); }

//--- inst-member-decl-eager.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct S { typename T::type f(); };
int main() { S<int32_t> s; return 0; }

//--- inst-member-default-arg-lazy.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct S { int32_t f(int32_t x = T::nope) { return x; } };
int main() { std::println("{}", S<int32_t>{}.f(3)); }

//--- inst-member-default-arg-used.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct S { int32_t f(int32_t x = T::nope) { return x; } };
int main() { return S<int32_t>{}.f(); }

//--- inst-fn-default-arg-lazy.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct P { int32_t v; P(int32_t x) : v(x) {} };
template<typename T> int32_t f(T a, T b = T{}) { return a.v; }
int main() { std::println("{}", f(P{1}, P{2})); }

//--- inst-fn-default-arg-used.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct P { int32_t v; P(int32_t x) : v(x) {} };
template<typename T> int32_t f(T a, T b = T{}) { return a.v; }
int main() { return f(P{1}); }

//--- inst-member-init-lazy.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct P { int32_t v; P(int32_t x) : v(x) {} };
template<typename T> struct S { T v = T{}; };
int main() { S<P> s{P{4}}; std::println("{}", s.v.v); }

//--- inst-static-member-lazy.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct S { static inline constinit int32_t v = T::nope; int32_t k = 1; };
int main() { std::println("{}", S<int32_t>{}.k); }

//--- inst-static-member-used.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct S { static inline constinit int32_t v = T::nope; int32_t k = 1; };
int main() { return S<int32_t>::v; }

//--- inst-static-constexpr-lazy.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct S { static constexpr int32_t v = T::nope; int32_t k = 1; };
int main() { std::println("{}", S<int32_t>{}.k); }

//--- inst-member-class-lazy.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct S { struct I { typename T::nope x; }; int32_t k = 1; };
int main() { std::println("{}", S<int32_t>{}.k); }

//--- inst-member-class-used.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct S { struct I { typename T::nope x; }; int32_t k = 1; };
int main() { S<int32_t>::I i{}; return 0; }

//--- inst-member-enum-lazy.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct S { enum class E { A = T::nope }; int32_t k = 1; };
int main() { std::println("{}", S<int32_t>{}.k); }

//--- inst-member-template-lazy.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct S { template<typename U> int32_t f(U u) { return T::nope; } int32_t k = 1; };
int main() { std::println("{}", S<int32_t>{}.k); }

//--- inst-member-alias-eager.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct S { using X = typename T::nope; int32_t k = 1; };
int main() { return S<int32_t>{}.k; }

//--- inst-virtual-member.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct B { virtual int32_t f() = 0; virtual ~B() {} };
template<typename T> struct S : B { int32_t f() override { return int32_t(sizeof(T)); } };
int main() { std::unique_ptr<B> b = std::make_unique<S<char>>(); std::println("{}", b->f()); }

//--- inst-virtual-member-bad.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct S { virtual int32_t f() { return T::nope; } virtual ~S() {} };
int main() { S<int32_t> s; return 0; }

//--- inst-destructor-lazy.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct S { T* p; ~S() { p->nope(); } static int32_t g() { return 2; } };
int main() { std::println("{}", S<int32_t>::g()); }

//--- inst-friend-body-lazy.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct S { T v; friend int32_t h(const S& s) { return s.v.nope(); } };
int main() { S<int32_t> s{3}; std::println("{}", s.v); }

//--- inst-friend-defined-once.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct S { T v; friend int32_t h(int32_t a) { return a; } };
int main() { S<int32_t> a{1}; S<char> b{'a'}; return 0; }

//--- inst-overload-needs-complete.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct S { int32_t v = 1; friend int32_t g(const S& s) { return 4; } };
int main() { S<int32_t> s; std::println("{}", g(s)); }

//--- inst-pointer-conversion.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct B { int32_t b = 1; }; template<typename T> struct D : B<T> { };
int32_t g(B<int32_t>* p) { return 1; } int32_t g(const void* p) { return 2; }
int32_t h(D<int32_t>* p) { return g(p); }
int main() { std::println("{}", h(nullptr)); }

//--- inst-recursive-limit.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<int32_t N> struct R { static constexpr int32_t v = R<N + 1>::v; };
int main() { return R<0>::v; }

//--- inst-recursive-fn-limit.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> int32_t f(T* p) { return f(&p); }
int main() { int32_t x = 1; return f(&x); }

//--- inst-recursive-ok.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<int32_t N> struct F { static constexpr int32_t v = N * F<N - 1>::v; }; template<> struct F<0> { static constexpr int32_t v = 1; };
int main() { std::println("{}", F<5>::v); }

//--- inst-x-of-x.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> class X { X<T>* p = nullptr; public: int32_t k = 2; X<T*>* deeper() { return nullptr; } };
int main() { std::println("{}", X<int32_t>{}.k); }

//--- inst-x-by-value.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct X { X<T*> x; };
int main() { X<int32_t>* p = nullptr; std::println("{}", p == nullptr); }

//--- inst-constexpr-for-constant.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> constexpr int32_t f() { return T::value; }
template<typename T> concept C = requires { sizeof(f<T>()); };
int main() { std::println("{}", C<int32_t>); }

//--- inst-constexpr-in-constant.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> constexpr int32_t f(T x) { return int32_t(sizeof(x)) + 1; }
int main() { std::array<int32_t, size_t(f(1.0))> a{}; constexpr int32_t k = f('a'); std::println("{} {}", a.size(), k); }

//--- inst-constexpr-not-constant.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> constexpr int32_t f(T x) { return x.nope(); }
int main() { std::println("{}", sizeof(f(1))); }

//--- inst-auto-return-needs-body.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> auto f(T x) { return x.nope(); }
int main() { return int32_t(sizeof(f(1))); }

//--- inst-statics-separate.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> int32_t next(T) { static int32_t n = 0; n += 1; return n; }
int main() { next(1); next(2); std::println("{} {}", next(3), next('a')); }

//--- inst-virtual-in-template-fn.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct P { virtual T get() const { return T{1}; } virtual ~P() {} }; template<typename T> struct Q : P<T> { T get() const override { return T{2}; } };
template<typename T> T ask(const P<T>& p) { return p.get(); }
int main() { std::println("{} {}", ask(P<int32_t>{}), ask<int32_t>(Q<int32_t>{})); }

//--- inst-noexcept.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> constexpr bool small = sizeof(T) < 4;
int main() { std::println("{} {}", small<char>, small<double>); }

//--- inst-var-lazy.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> constexpr int32_t bad = T::nope;
int main() { std::println("{}", sizeof(int32_t)); }

//--- inst-var-in-decltype.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> constexpr int32_t bad = T::nope;
int main() { decltype(bad<int32_t>) x = 3; std::println("{}", x); }

//--- inst-sizeof-triggers.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct Bad { static_assert(sizeof(T) > 100); };
int main() { return int32_t(sizeof(Bad<int32_t>)); }

//--- inst-requires-member-type.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct Bad { static_assert(sizeof(T) > 100); };
template<typename T> concept C = requires { typename T::type; };
int main() { std::println("{}", C<Bad<int32_t>>); }

//--- inst-return-type-not-complete.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct Bad { static_assert(sizeof(T) > 100); };
template<typename T> Bad<T> f(T x); int32_t f(double) { return 1; }
int main() { std::println("{}", f(1.0)); }

//--- inst-unselected-return.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct Bad { static_assert(sizeof(T) > 100); int32_t v = 1; };
template<typename T> Bad<T> f(T x) { return Bad<T>{}; } int32_t f(int32_t) { return 1; }
int main() { std::println("{}", f(1)); }

//--- inst-unselected-param.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct Bad { static_assert(sizeof(T) > 100); Bad(int32_t x) {} };
template<typename T> int32_t f(T x, Bad<T> b) { return 2; } template<typename T> int32_t f(T x, int32_t b) { return 1; }
int main() { std::println("{}", f(1, 2)); }

//--- expl-inst-class.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct S { T v; T get() const { return v; } };
template struct S<int32_t>;
int main() { std::println("{}", S<int32_t>{3}.get()); }

//--- expl-inst-class-checks-all.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct S { T v; int32_t bad() { return v.nope(); } };
template struct S<int32_t>;
int main() { return 0; }

//--- expl-inst-fn.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> T f(T x) { return x; }
template int32_t f<int32_t>(int32_t); template char f(char);
int main() { std::println("{}", f(3)); }

//--- expl-inst-extern.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct S { T v; T get() const { return v; } };
extern template struct S<int32_t>; template struct S<int32_t>;
int main() { std::println("{}", S<int32_t>{3}.get()); }

//--- expl-inst-var.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> constexpr size_t sz = sizeof(T);
template constexpr size_t sz<int32_t>;
int main() { std::println("{}", sz<int32_t>); }

//--- expl-inst-twice.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct S { T v; };
template struct S<int32_t>; template struct S<int32_t>;
int main() { return 0; }

//--- expl-inst-member.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct S { T v; T get() const { return v; } };
template int32_t S<int32_t>::get() const;
int main() { std::println("{}", S<int32_t>{3}.get()); }

//--- spec-class.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct S { int32_t v = 1; }; template<> struct S<char> { std::string name = "c"; };
int main() { std::println("{} {}", S<int32_t>{}.v, S<char>{}.name); }

//--- spec-declared-only.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct S { int32_t v = 1; }; template<> struct S<char>;
int main() { S<char>* p = nullptr; std::println("{}", p == nullptr); }

//--- spec-declared-only-used.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct S { int32_t v = 1; }; template<> struct S<char>;
int main() { S<char> s; return 0; }

//--- spec-declared-then-defined.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct S { int32_t v = 1; }; template<> struct S<char>; template<> struct S<char> { int32_t v = 2; };
int main() { std::println("{}", S<char>{}.v); }

//--- spec-primary-not-defined.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct S; template<> struct S<char> { int32_t v = 2; };
int main() { std::println("{}", S<char>{}.v); }

//--- spec-no-template.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<> struct S<char> { int32_t v = 2; };
int main() { return 0; }

//--- spec-after-use.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct S { int32_t v = 1; };
int32_t f() { return S<char>{}.v; }
template<> struct S<char> { int32_t v = 2; };
int main() { std::println("{}", f()); }

//--- spec-after-use-in-template.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct S { int32_t v = 1; };
template<typename T> int32_t f() { return S<T>{}.v; }
template<> struct S<char> { int32_t v = 2; };
int main() { std::println("{} {}", f<char>(), f<int32_t>()); }

//--- spec-of-member-fn.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct S { int32_t f() { return 1; } };
template<> int32_t S<char>::f() { return 2; }
int main() { std::println("{} {}", S<char>{}.f(), S<int32_t>{}.f()); }

//--- spec-of-static-member.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct S { static constexpr int32_t v = 1; };
template<> constexpr int32_t S<char>::v = 2;
int main() { std::println("{} {}", S<char>::v, S<int32_t>::v); }

//--- spec-of-member-class.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct S { struct I { int32_t v = 1; }; };
template<> struct S<char>::I { int32_t v = 2; };
int main() { std::println("{} {}", S<char>::I{}.v, S<int32_t>::I{}.v); }

//--- spec-of-member-template.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct S { template<typename U> struct I { int32_t v = 1; }; };
template<> template<> struct S<char>::I<char> { int32_t v = 2; };
int main() { std::println("{} {}", S<char>::I<char>{}.v, S<int32_t>::I<char>{}.v); }

//--- spec-fn-inferred.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> int32_t f(T) { return 1; } template<> int32_t f(char) { return 2; }
int main() { std::println("{} {}", f(1), f('a')); }

//--- spec-var.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> constexpr int32_t v = 1; template<> constexpr int32_t v<char> = 2; template<> constexpr double v<int32_t> = 1.5;
int main() { std::println("{} {} {}", v<double>, v<char>, v<int32_t>); }

//--- spec-var-primary-only-declared.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> constexpr bool ok = false; template<typename T> constexpr bool ok<T*> = true; template<> constexpr bool ok<char*> = false;
int main() { std::println("{} {} {}", ok<char>, ok<int32_t*>, ok<char*>); }

//--- spec-members-unrelated.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct S { int32_t a() { return 1; } }; template<> struct S<char> { int32_t b() { return 2; } };
int main() { return S<char>{}.a(); }

//--- spec-out-of-class-member.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct S { int32_t a() { return 1; } }; template<> struct S<char> { int32_t b(); };
int32_t S<char>::b() { return 2; }
int main() { std::println("{}", S<char>{}.b()); }

//--- spec-out-of-class-member-with-template.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct S { int32_t a() { return 1; } }; template<> struct S<char> { int32_t b(); };
template<> int32_t S<char>::b() { return 2; }
int main() { return S<char>{}.b(); }

//--- spec-default-args.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T, typename U = int32_t> struct S { int32_t v = 1; }; template<> struct S<char> { int32_t v = 2; };
int main() { std::println("{} {} {}", S<char>{}.v, S<char, int32_t>{}.v, S<char, char>{}.v); }

//--- spec-not-default-arg-fn.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct S { int32_t f(int32_t x = 1) { return x; } }; template<> struct S<char> { int32_t f(int32_t x = 2) { return x; } };
int main() { std::println("{} {}", S<char>{}.f(), S<int32_t>{}.f()); }

//--- spec-of-instance-arg.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct Box { T t; }; template<typename T> struct S { int32_t v = 1; }; template<> struct S<Box<char>> { int32_t v = 2; };
int main() { std::println("{} {}", S<Box<char>>{}.v, S<Box<int32_t>>{}.v); }

//--- spec-same-by-alias.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
using C = char; template<typename T> struct S { int32_t v = 1; }; template<> struct S<C> { int32_t v = 2; }; template<> struct S<char> { int32_t v = 3; };
int main() { return 0; }

//--- spec-same-by-value.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<int32_t N> struct S { int32_t v = 1; }; template<> struct S<2 + 1> { int32_t v = 2; };
int main() { std::println("{} {}", S<3>{}.v, S<2>{}.v); }

//--- spec-class-key-mismatch.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct S { int32_t v = 1; }; template<> class S<char> { public: int32_t v = 2; };
int main() { std::println("{}", S<char>{}.v); }

//--- spec-union-of-struct.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct S { int32_t v = 1; }; template<> union S<char> { int32_t v = 2; };
int main() { return S<char>{}.v; }

//--- spec-not-enough-args.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T, typename U> struct S { }; template<> struct S<char> { };
int main() { return 0; }

//--- spec-wrong-kind.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct S { }; template<> struct S<3> { };
int main() { return 0; }

//--- spec-in-function.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct S { };
int main() { template<> struct S<char> { }; return 0; }

//--- spec-constrained-primary.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> requires (sizeof(T) == 1) struct S { }; template<> struct S<int32_t> { };
int main() { return 0; }

//--- spec-constrained-ok.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> requires (sizeof(T) == 1) struct S { int32_t v = 1; }; template<> struct S<char> { int32_t v = 2; };
int main() { std::println("{}", S<char>{}.v); }

//--- spec-of-alias-template.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct S { }; template<typename T> using A = S<T>; template<> struct A<char> { };
int main() { return 0; }

//--- spec-of-partial.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct S { int32_t v = 1; }; template<typename T> struct S<T*> { int32_t v = 2; }; template<> struct S<char*> { int32_t v = 3; };
int main() { std::println("{}{}{}", S<char>{}.v, S<int32_t*>{}.v, S<char*>{}.v); }

//--- spec-inherits-primary.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct S { int32_t v = 1; }; template<> struct S<char> : S<int32_t> { int32_t w = 2; };
int main() { S<char> s; std::println("{} {}", s.v, s.w); }

//--- spec-inherits-itself.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct S { int32_t v = 1; }; template<> struct S<char> : S<char> { int32_t w = 2; };
int main() { return 0; }

//--- spec-friend.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct S { }; template<> struct S<char> { friend int32_t g(S) { return 5; } };
int main() { std::println("{}", g(S<char>{})); }

//--- spec-static-separate.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct S { static inline constinit int32_t n = 0; }; template<> struct S<char> { static inline constinit int32_t n = 7; };
int main() { S<int32_t>::n = 3; std::println("{} {} {}", S<int32_t>::n, S<double>::n, S<char>::n); }

//--- spec-used-in-primary.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<int32_t N> struct Sum { static constexpr int32_t v = N + Sum<N - 1>::v; }; template<> struct Sum<0> { static constexpr int32_t v = 0; };
int main() { std::println("{}", Sum<10>::v); }

//--- spec-fn-overload-instead.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> int32_t f(T) { return 1; } int32_t f(char) { return 2; }
int main() { std::println("{} {} {}", f(1), f('a'), f<char>('a')); }

//--- spec-spec-of-param-name.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct S { T v; }; template<> struct S<char> { T v; };
int main() { return 0; }

//--- spec-deleted.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> int32_t f(T) { return 1; } int32_t f(char) = delete;
int main() { return f('a'); }

//--- base-inject-nontemplate.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct B { int32_t v = 3; }; struct D : B { B* self() { return this; } };
int main() { D d; std::println("{}", d.self()->v); }

//--- base-inject-through-derived.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct B { int32_t v = 3; }; struct D : B { };
int main() { D::B b; std::println("{}", b.v); }

//--- base-inject-self.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct B { int32_t v = 3; };
int main() { B::B* p = nullptr; std::println("{}", p == nullptr); }

//--- base-inject-call-qualified.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct B { int32_t g() const { return 1; } }; struct D : B<char> { int32_t g() const { return 2 + B::g() + B<char>::g(); } };
int main() { std::println("{}", D{}.g()); }

//--- base-inject-call-qualified-dep.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct B { int32_t g() const { return 1; } }; template<typename T> struct D : B<T> { int32_t g() const { return 2 + B<T>::g() + D::B::g(); } };
int main() { std::println("{}", D<char>{}.g()); }

//--- res-typename-optional-field-pointer.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct M { struct type { int32_t v = 4; }; };
template<typename T> T::type* f(T::type* p) { return p; } template<typename T> const T::type& g(const T::type& p) { return p; }
int main() { M::type x{}; std::println("{} {}", f<M>(&x)->v, g<M>(x).v); }

//--- res-typename-optional-conversion.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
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
template<typename T> struct S { operator T::type() const { return 6; } };
int main() { std::println("{}", static_cast<int32_t>(S<M>{})); }

//--- res-typename-optional-template.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct M { template<typename U> struct Box { U v; }; };
template<typename T> struct S { T::template Box<char> b; };
int main() { S<M> s{M::Box<char>{'q'}}; std::println("{}", s.b.v); }

//--- res-typename-template-arg.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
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
template<typename T> size_t f() { std::vector<T::type> v; return v.size(); }
int main() { return int32_t(f<M>()); }

//--- res-typename-const-local.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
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
template<typename T> int32_t f() { const T::type x = 3; return x; }
int main() { return f<M>(); }

//--- inst-member-init-used.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct P { int32_t v; P(int32_t x) : v(x) {} };
template<typename T> struct S { T v = T{}; };
int main() { S<P> s{}; return 0; }

//--- inst-member-init-used-by-ctor.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct P { int32_t v; P(int32_t x) : v(x) {} };
template<typename T> struct S { T v = T{}; int32_t k = 0; S() {} S(int32_t x) : v(x), k(x) {} };
int main() { S<P> a{3}; std::println("{}", a.v.v + a.k); }

//--- inst-member-init-used-by-ctor-bad.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct P { int32_t v; P(int32_t x) : v(x) {} };
template<typename T> struct S { T v = T{}; int32_t k = 0; S(int32_t x) : k(x) {} };
int main() { S<P> a{3}; return a.k; }

//--- inst-member-init-runs.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct S { T a = T{3}; T b = a * 2; std::string s = "x"; };
int main() { S<int32_t> x{}; S<int32_t> y{5}; S<int32_t> z{.b = 1}; std::println("{} {} {} {} {}{}", x.b, y.b, z.a, z.b, x.s, y.s); }

//--- inst-class-named-then-used.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct S { T v = T{2}; int32_t f() const { return int32_t(v) + 1; } };
int32_t g(const S<int32_t>* p) { return p == nullptr ? 0 : p->f(); }
int main() { S<int32_t> s{}; S<int32_t>* p = &s; std::println("{} {}", g(p), g(nullptr)); }

//--- inst-class-in-list.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct Node { T v; std::unique_ptr<Node<T>> next; };
int main() { Node<int32_t> n{1, std::make_unique<Node<int32_t>>(2, nullptr)}; std::println("{}", n.next->v); }

//--- inst-class-growing-alias.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<int32_t N> struct Up { static constexpr int32_t v = N; using next = Up<N + 1>; };
int main() { std::println("{}", Up<0>::next::next::next::v); }

//--- inst-class-growing-function.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<int32_t N> struct Up { static constexpr int32_t v = N; Up<N + 1> next() const { return Up<N + 1>{}; } };
int main() { std::println("{}", Up<0>{}.next().next().v); }

//--- inst-class-nested-in-unused.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct S { struct Bad { static_assert(sizeof(T) > 100); }; Bad* p = nullptr; int32_t k = 3; };
int main() { std::println("{}", S<char>{}.k); }

//--- inst-class-incomplete-asked.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct Z; template<> struct Z<char> { int32_t v = 1; };
template<typename T> concept HasZ = requires { sizeof(Z<T>); }; template<typename T> concept NamesZ = requires { typename Z<T>; };
int main() { std::println("{} {} {} {}", HasZ<int32_t>, HasZ<char>, NamesZ<int32_t>, NamesZ<char>); }

//--- inst-class-incomplete-deref.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct Z;
int main() { Z<int32_t>* p = nullptr; return p->v; }

//--- inst-class-error-through-pointer.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct Bad { static_assert(sizeof(T) > 100); int32_t v = 1; };
int main() { Bad<int32_t>* p = nullptr; return p == nullptr ? 0 : p->v; }

//--- inst-class-base.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct Bad { static_assert(sizeof(T) > 100); };
struct D : Bad<char> { };
int main() { return 0; }

//--- spec-partial-union-of-struct.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> union U { int32_t v = 1; }; template<typename T> struct U<T*> { int32_t v = 2; };
int main() { return U<char*>{}.v; }

//--- local-base-value-vs-param.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t N = 7; };
template<int32_t N> struct D : A { int32_t g() const { return N * 10 + this->N; } };
int main() { std::println("{}", D<1>{}.g()); }

//--- inst-class-constexpr-pointer.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<int32_t N> struct Bad { static_assert(N > 100); };
constexpr Bad<0>* named = nullptr;
int main() { std::println("{}", named == nullptr); }

//--- inst-class-constexpr-pointer-member.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<int32_t N> struct Bad { static_assert(N > 100); };
struct S { static constexpr const Bad<0>* named = nullptr; const Bad<0>* q = named; };
int main() { constexpr S s{}; std::println("{}", s.q == nullptr); }

//--- inst-class-function-pointer.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<int32_t N> struct Bad { static_assert(N > 100); };
Bad<0>* f(Bad<0>* p) { return p; }
int main() { auto g = &f; std::println("{}", g(nullptr) == nullptr); }

//--- inst-class-lambda-capture.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<int32_t N> struct Bad { static_assert(N > 100); };
int main() { Bad<0>* p = nullptr; auto l = [p](Bad<0>* q) { return p == q; }; std::println("{}", l(nullptr)); }

//--- inst-class-cast.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<int32_t N> struct Bad { static_assert(N > 100); };
int main() { Bad<0>* p = nullptr; void* v = p; auto* q = static_cast<Bad<0>*>(v); auto* r = const_cast<const Bad<0>*>(q); std::println("{}", r == nullptr); }

//--- inst-class-smart-pointer.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<int32_t N> struct Bad { static_assert(N > 100); };
struct H { std::unique_ptr<Bad<0>>* p = nullptr; };
int main() { H h{}; std::println("{}", h.p == nullptr); }

//--- inst-class-deduce.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<int32_t N> struct Bad { static_assert(N > 100); };
template<int32_t N> int32_t f(Bad<N>* p) { return N; }
int main() { Bad<4>* p = nullptr; std::println("{}", f(p)); }

//--- inst-class-static-member-fn.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<int32_t N> struct Bad { static_assert(N > 100); static int32_t f() { return 1; } };
int main() { return Bad<0>::f(); }

//--- inst-class-pass-pointer.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<int32_t N> struct Bad { static_assert(N > 100); };
int32_t f(Bad<0>* p) { return 1; }
int32_t g(const void* p) { return 2; }
int main() { Bad<0>* p = nullptr; Bad<0>* q = p; q = p; auto r = q; std::println("{} {} {}", f(p), g(q), r == p); }

//--- inst-member-init-in-requires.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct P { int32_t v; P(int32_t x) : v(x) {} };
template<typename T> struct S { T v = T{}; };
template<typename T> concept Mk = requires { S<T>{}; };
int main() { std::println("{}", Mk<int32_t>); if constexpr (Mk<P>) { std::println("yes"); } return 0; }

//--- inst-member-init-sizeof-given.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct P { int32_t v; P(int32_t x) : v(x) {} };
template<typename T> struct S { T v = T{}; int32_t k = 1; };
int main() { std::println("{} {}", sizeof(S<P>{P{1}}), sizeof(S<P>{.v = P{2}})); }

//--- inst-member-init-union.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct P { int32_t v; P(int32_t x) : v(x) {} };
template<typename T> union S { T v = T{}; int32_t k; };
template<typename T> concept Mk = requires { S<T>{}; };
int main() { std::println("{} {}", Mk<int32_t>, Mk<P>); }

//--- inst-member-init-anonymous-union.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct S { union { T a = T(7); char c; }; };
int main() { S<int32_t> s{}; std::println("{}", s.a); }
