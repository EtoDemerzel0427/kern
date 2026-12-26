// The C++ twins of test/audit/temp-param.kn, for utils/audit.py --cxx.

//--- pre-kinds.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct Box { T v; }; template<typename T> T twice(T x) { return x + x; }
template<typename T> using P = Box<T>; template<typename T> constexpr size_t size_v = sizeof(T);
template<typename T> concept Small = sizeof(T) <= 4;
int main() { P<int32_t> b{4}; std::println("{} {} {} {}", b.v, twice(3), size_v<int64_t>, Small<int64_t>); }

//--- pre-class-keyword.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<class T, class U = T> struct Two { T a; U b; };
int main() { Two<int32_t> t{1, 2}; std::println("{}", t.a + t.b); }

//--- pre-not-in-function.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
int main() { template<typename T> struct A { T v; }; }

//--- pre-fn-not-in-function.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
int main() { template<typename T> T f(T x) { return x; } }

//--- pre-one-declarator.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> constexpr T a = T{1}, b = T{2};
int main() { return 0; }

//--- pre-class-with-declarator.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct A { T v; } a;
int main() { return 0; }

//--- pre-no-duplicate-name.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct A { T v; }; struct A { int32_t v; };
int main() { return 0; }

//--- pre-template-and-variable.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct A { T v; }; constexpr int32_t A = 3;
int main() { return 0; }

//--- pre-template-and-function.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct A { T v; }; void A() {}
int main() { return 0; }

//--- pre-two-class-templates.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct A { T v; }; template<typename T, typename U> struct A { T v; U u; };
int main() { return 0; }

//--- pre-class-template-twice.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct A { T v; }; template<typename T> struct A { T v; };
int main() { return 0; }

//--- pre-alias-template-twice.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> using A = T; template<typename T> using A = T*;
int main() { return 0; }

//--- pre-variable-template-twice.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> constexpr int32_t a = 1; template<typename T> constexpr int32_t a = 2;
int main() { return 0; }

//--- pre-concept-twice.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> concept A = true; template<typename T> concept A = false;
int main() { return 0; }

//--- pre-requires-clause-forms.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> concept Small = sizeof(T) <= 4;
template<typename T> requires Small<T> && true int32_t f(T) { return 1; }
template<typename T> requires (sizeof(T) > 4) int32_t f(T) { return 2; }
template<typename T> requires requires(T t) { t.x; } int32_t g(T) { return 3; }
template<typename T> requires Small<T> || (sizeof(T) == 16) int32_t h(T) { return 4; }
struct X { int32_t x; };
int main() { std::println("{} {} {} {}", f(1), f(1.0), g(X{1}), h(2)); }

//--- pre-requires-needs-parens.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> requires sizeof(T) > 4 int32_t f(T) { return 2; }
int main() { return f(1.0); }

//--- pre-requires-call-needs-parens.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
constexpr bool ok() { return true; }
template<typename T> requires ok() int32_t f(T) { return 2; }
int main() { return f(1.0); }

//--- pre-requires-not-needs-parens.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> concept Small = sizeof(T) <= 4;
template<typename T> requires !Small<T> int32_t f(T) { return 2; }
int main() { return f(1.0); }

//--- pre-requires-literal.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> requires true int32_t f(T) { return 2; }
int main() { std::println("{}", f(1.0)); }

//--- pre-requires-trait-var.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> requires std::is_same_v<T, double> int32_t f(T) { return 2; }
int main() { std::println("{}", f(1.0)); }

//--- pre-requires-static-member.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct Tr { static constexpr bool ok = sizeof(T) == 8; };
template<typename T> requires Tr<T>::ok int32_t f(T) { return 2; }
int main() { std::println("{}", f(1.0)); }

//--- pre-requires-static-member-no.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct Tr { static constexpr bool ok = sizeof(T) == 8; };
template<typename T> requires Tr<T>::ok int32_t f(T) { return 2; }
int main() { return f(1); }

//--- pre-requires-trailing-expr.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> int32_t f(T) requires (sizeof(T) == 8) { return 2; }
int main() { std::println("{}", f(1.0)); }

//--- pre-requires-trailing-needs-parens.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> int32_t f(T) requires sizeof(T) == 8 { return 2; }
int main() { std::println("{}", f(1.0)); }

//--- pre-requires-trailing-nontemplate.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
int32_t f(int32_t) requires true { return 2; }
int main() { return f(1); }

//--- pre-local-class-member-template.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
int main() { struct A { template<typename T> T f(T x) { return x; } }; return A{}.f(0); }

//--- pre-virtual.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { template<typename T> virtual T f(T x) { return x; } };
int main() { return 0; }

//--- pre-empty-params-primary.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<> struct A { int32_t v; };
int main() { return 0; }

//--- pre-template-no-decl.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T>;
int main() { return 0; }

//--- pre-template-namespace.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> namespace a { }
int main() { return 0; }

//--- pre-template-enum.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> enum class E { a };
int main() { return 0; }

//--- pre-template-union.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> union U { T a; int64_t b; };
int main() { U<int32_t> u{.a = 4}; std::println("{} {}", u.a, sizeof(U<int8_t>)); }

//--- pre-main-template.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> int main() { return 0; }

//--- param-type-names.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct A { T v; }; template<class T> struct B { T v; };
int main() { std::println("{}", A<int32_t>{1}.v + B<int32_t>{2}.v); }

//--- param-unnamed.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename> struct A { int32_t v = 3; }; template<typename, int32_t> int32_t f() { return 4; } template<typename...> struct C { int32_t v = 5; };
int main() { std::println("{} {} {}", A<char>{}.v, f<char, 1>(), C<char, bool>{}.v); }

//--- param-unnamed-default.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename = int32_t, int32_t = 7> struct A { int32_t v = 3; };
int main() { std::println("{}", A<>{}.v); }

//--- param-typename-qualified-value.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct Tr { using type = int32_t; };
template<typename T, typename T::type V> int32_t f() { return V; }
int main() { std::println("{}", f<Tr, 6>()); }

//--- param-shadow-global.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct T { int32_t a; }; constexpr int32_t i = 1;
template<class T, T i> int32_t f(T t) { return t + i; }
int main() { std::println("{}", f<int32_t, 5>(2)); }

//--- param-same-name-twice.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T, typename T> struct A { };
int main() { return 0; }

//--- param-constrained.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> concept C1 = sizeof(T) == 4; template<typename T, typename U> concept C3 = sizeof(T) == sizeof(U);
template<C1 T> struct s1 { int32_t v = 1; }; template<C3<char> T> struct s5 { int32_t v = 2; };
int main() { std::println("{} {}", s1<int32_t>{}.v, s5<bool>{}.v); }

//--- param-constrained-no.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> concept C1 = sizeof(T) == 4;
template<C1 T> struct s1 { int32_t v = 1; };
int main() { return s1<char>{}.v; }

//--- param-constrained-pack.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> concept C1 = sizeof(T) == 4;
template<C1... T> struct s2 { size_t v = sizeof...(T); }; template<C1... Ts> size_t f(Ts...) { return sizeof...(Ts); }
int main() { std::println("{} {} {}", s2<int32_t, float>{}.v, s2<>{}.v, f(1, 2.0f)); }

//--- param-constrained-pack-no.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> concept C1 = sizeof(T) == 4;
template<C1... T> struct s2 { int32_t v = sizeof...(T); };
int main() { return s2<int32_t, char>{}.v; }

//--- param-constrained-pack-args.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T, typename U> concept C3 = sizeof(T) == sizeof(U);
template<C3<char>... T> int32_t f(T...) { return 1; } template<typename... T> int32_t f(T...) { return 2; }
int main() { std::println("{} {}", f('a', true), f('a', 1)); }

//--- param-constrained-variadic-concept.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename... Ts> concept C2 = (sizeof...(Ts) < 3);
template<C2 T> struct s3 { int32_t v = 1; };
int main() { std::println("{}", s3<int32_t>{}.v); }

//--- param-constrained-default.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> concept C1 = sizeof(T) == 4;
template<C1 T = int32_t> struct s { T v; };
int main() { s<> x{4}; std::println("{}", x.v); }

//--- param-value-int-kinds.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<int8_t A, int64_t B, bool C, char D> int32_t f() { std::println("{} {} {} {}", A, B, C, D); return 0; }
int main() { return f<-128, 9223372036854775807, true, 'x'>(); }

//--- param-value-enum.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
enum class E { a, b }; template<E e> int32_t f() { return e == E::b ? 1 : 2; }
int main() { std::println("{} {}", f<E::a>(), f<E::b>()); }

//--- param-value-pointer.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
constinit int32_t g = 5;
template<int32_t* P> int32_t f() { return *P; }
int main() { std::println("{}", f<&g>()); }

//--- param-value-reference.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
constinit int32_t g = 5;
template<int32_t& R> int32_t f() { R += 1; return R; }
int main() { std::println("{} {}", f<g>(), g); }

//--- param-value-nullptr.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<int32_t* P> int32_t f() { return P == nullptr ? 1 : 2; }
int main() { std::println("{}", f<nullptr>()); }

//--- param-value-nullptr-t.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<nullptr_t P> int32_t f() { return 1; }
using std::nullptr_t;
int main() { std::println("{}", f<nullptr>()); }

//--- param-value-function-pointer.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
using Fn = int32_t (*)(int32_t); int32_t inc(int32_t x) { return x + 1; }
template<Fn F> int32_t f(int32_t x) { return F(x); }
int main() { std::println("{} {}", f<inc>(1), f<&inc>(2)); }

//--- param-value-member-pointer.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t x; int32_t y; }; using M = int32_t A::*;
template<M P> int32_t get(const A& a) { return a.*P; }
int main() { A a{1, 2}; std::println("{} {}", get<&A::x>(a), get<&A::y>(a)); }

//--- param-value-float.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<double D> double f() { return D * 2.0; }
int main() { std::println("{}", f<1.5>()); }

//--- param-value-class.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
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
template<P p> int32_t f() { return p.x + p.y; }
int main() { std::println("{}", f<P{1, 2}>()); }

//--- param-value-class-string.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<size_t N> struct Str { std::array<char, N> s; };
template<Str<2> s> char f() { return s.s[1]; }
int main() { std::println("{}", f<Str<2>{std::array<char, 2>{'a', 'b'}}>()); }

//--- param-value-class-private.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
class P { int32_t x = 1; public: constexpr P() {} int32_t get() const { return x; } };
template<P p> int32_t f() { return p.get(); }
int main() { return f<P{}>(); }

//--- param-value-auto.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<auto V> auto f() { return V; }
int main() { std::println("{} {} {}", f<3>(), f<'c'>(), f<true>()); }

//--- param-value-auto-class.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<auto V> struct K { static constexpr auto value = V; };
int main() { std::println("{} {}", K<3>::value, K<'a'>::value); static_assert(!std::is_same_v<K<1>, K<true>>); static_assert(std::is_same_v<K<1>, K<2 - 1>>); }

//--- param-value-auto-pack.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<auto... Vs> size_t f() { return sizeof...(Vs); }
int main() { std::println("{}", f<3, 'c', true>()); }

//--- param-value-auto-pointer.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
constinit int32_t g = 3;
template<auto* P> int32_t f() { return *P; }
int main() { std::println("{}", f<&g>()); }

//--- param-value-constrained-auto.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> concept C1 = sizeof(T) == 4;
template<C1 auto V> int32_t f() { return 1; } template<C1 auto... Vs> int32_t g() { return 2; }
int main() { std::println("{} {}", f<3>(), g<1, 2>()); }

//--- param-value-constrained-auto-no.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> concept C1 = sizeof(T) == 4;
template<C1 auto V> int32_t f() { return 1; }
int main() { return f<'a'>(); }

//--- param-value-decltype-auto.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<decltype(auto) V> int32_t f() { return V; }
int main() { std::println("{}", f<3>()); }

//--- param-value-const-ignored.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<const int32_t N> struct A { int32_t v = N; }; 
int main() { A<3> a; static_assert(std::is_same_v<decltype(a), A<3>>); std::println("{}", a.v); }

//--- param-value-assign.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<int32_t N> int32_t f() { N = 3; return N; }
int main() { return f<1>(); }

//--- param-value-increment.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<int32_t N> int32_t f() { ++N; return N; }
int main() { return f<1>(); }

//--- param-value-address.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<int32_t N> int32_t f() { const int32_t* p = &N; return *p; }
int main() { return f<1>(); }

//--- param-value-ref-binds.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
int32_t g(const int32_t& r) { return r; } template<int32_t N> int32_t f() { return g(N); }
int main() { std::println("{}", f<4>()); }

//--- param-value-decltype.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<int32_t N> void f() { static_assert(std::is_same_v<decltype(N), int32_t>); static_assert(std::is_same_v<decltype((N)), int32_t>); }
int main() { f<1>(); }

//--- param-value-void.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<void V> struct A { };
int main() { return 0; }

//--- param-value-of-earlier.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T, T V> T f() { return V; }
int main() { std::println("{} {}", f<int64_t, 5>(), f<char, 'x'>()); }

//--- param-value-of-later.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<T V, typename T> int32_t f() { return 1; }
int main() { return f<1, int32_t>(); }

//--- param-default-chain.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T, typename U = T*, size_t N = sizeof(U)> struct A { static constexpr size_t n = N; };
int main() { std::println("{} {}", A<char>::n, A<char, char>::n); }

//--- param-default-then-none.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T = int32_t, typename U> struct A { };
int main() { return 0; }

//--- param-default-then-pack.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T = int32_t, typename... U> struct A { static constexpr size_t n = sizeof...(U); };
int main() { std::println("{} {}", A<>::n, A<char, char>::n); }

//--- param-default-fn-then-none.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T = int32_t, typename U> size_t f(U x) { return sizeof(T) + sizeof(U); }
int main() { std::println("{}", f('a')); }

//--- param-default-on-pack.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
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

//--- param-default-self.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T = T> struct A { };
int main() { A<> a; return 0; }

//--- param-default-later.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T = U, typename U = int32_t> struct A { };
int main() { return 0; }

//--- param-default-redeclare.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T, typename U = int32_t> struct A; template<typename T, typename U> struct A { U v; };
int main() { A<char> a{4}; std::println("{}", a.v); }

//--- param-default-twice.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T = int32_t> struct A; template<typename T = int32_t> struct A { };
int main() { return 0; }

//--- param-default-greater.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<int32_t i = 3 > 4> struct A { };
int main() { return 0; }

//--- param-default-greater-parens.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<bool i = (3 > 4)> struct A { static constexpr bool v = i; };
int main() { std::println("{}", A<>::v); }

//--- param-default-value-uses-type.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T, T V = T{3}> T f() { return V; }
int main() { std::println("{} {}", f<int32_t>(), f<int8_t>()); }

//--- param-default-only-when-needed.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct No { }; template<typename T, typename U = typename T::type> struct A { int32_t v = 2; };
int main() { A<No, int32_t> a; std::println("{}", a.v); }

//--- param-default-error-when-used.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct No { }; template<typename T, typename U = typename T::type> struct A { int32_t v = 2; };
int main() { A<No> a; return a.v; }

//--- param-default-lambda.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename F = decltype([](int32_t x) { return x + 1; })> int32_t call(int32_t x) { return F{}(x); }
int main() { std::println("{}", call<>(3)); }

//--- param-pack-value-class.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<int32_t... Ns> struct S { static constexpr int32_t sum = (Ns + ... + 0); };
int main() { std::println("{} {}", S<1, 2, 3>::sum, S<>::sum); }

//--- param-pack-not-last-class.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename... Ts, typename U> struct A { };
int main() { return 0; }

//--- param-pack-not-last-fn.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename... Ts, typename U> int32_t f() { return 0; }
int main() { return 0; }

//--- param-pack-not-last-fn-default.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename... Ts, typename U = int32_t> size_t f() { return sizeof...(Ts); }
int main() { std::println("{}", f<char, char>()); }

//--- param-pack-of-types-value.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename... Ts> struct A { template<Ts... Vs> static size_t f() { return sizeof...(Vs); } };
int main() { std::println("{}", A<int32_t, char>::f<1, 'c'>()); }

//--- param-template-template.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct Box { T v; };
template<template<typename> class C, typename T> struct A { C<T> c; };
int main() { A<Box, int32_t> a{{3}}; std::println("{}", a.c.v); }

//--- param-template-template-deduce.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct Box { T v; };
template<template<typename> class C, typename T> T f(const C<T>& c) { return c.v; }
int main() { std::println("{}", f(Box<int32_t>{3})); }

//--- param-not-type.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<int32_t N> struct A { N v; };
int main() { return 0; }

//--- param-type-as-value.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> int32_t f() { return T; }
int main() { return f<int32_t>(); }

//--- param-scope-member-same.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct A { int32_t T; };
int main() { return 0; }

//--- param-name-is-template-name.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename A> struct A { };
int main() { return 0; }

//--- names-first-greater.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<int32_t i> struct X { static constexpr int32_t v = i; };
int main() { std::println("{}", X<((1 > 2) ? 1 : 0)>::v); }

//--- names-greater-ends.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<int32_t i> struct X { static constexpr int32_t v = i; };
int main() { X<1>2> x; return 0; }

//--- names-shift.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<int32_t i> struct X { }; template<class T> struct Y { };
int main() { Y<X<1>> a; Y<X<(6>>1)>> b; return 0; }

//--- names-shift-bad.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<int32_t i> struct X { }; template<class T> struct Y { };
int main() { Y<X<6>>1>> b; return 0; }

//--- names-space-before.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct Box { T v; }; template<typename T> T id(T x) { return x; }
int main() { Box < int32_t > b{id < int32_t > (4)}; std::println("{}", b.v); }

//--- names-less-variable.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
int main() { int32_t f = 1; int32_t g = 5; bool b = f < g; bool c = f < 3 && g > 2; std::println("{} {}", b, c); }

//--- names-local-hides-template.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> int32_t f(T) { return 1; }
int main() { int32_t f = 1; int32_t g = 5; bool c = f < g && g > (2); std::println("{}", c); }

//--- names-member-hides-template.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> int32_t x(T) { return 1; }
struct A { int32_t x; int32_t y; bool b() const { return x < y; } bool c(const A& o) const { return o.x < y && y > (0); } };
int main() { A a{1, 2}; std::println("{} {}", a.b(), a.c(a)); }

//--- names-member-template.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { template<size_t> A* alloc() { return this; } template<size_t N> static size_t adjust() { return N; } };
template<class T> size_t f(T* p) { T* p1 = p->template alloc<200>(); return T::template adjust<100>() + (p1 == p ? 1 : 0); }
int main() { A a; std::println("{}", f(&a)); }

//--- names-member-template-no-keyword.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { template<size_t N> size_t get() { return N; } };
template<class T> size_t f(T& p) { return p.get<200>(); }
int main() { A a; std::println("{}", f(a)); }

//--- names-template-keyword-outside.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { template<typename T> T get() { return T{4}; } };
int main() { A a; std::println("{}", a.template get<int32_t>()); }

//--- names-template-keyword-no-args.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { void f(int32_t) {} template<class U> void f(U) {} };
template<class T> void f(T t) { A a; a.template f<>(t); a.template f(t); }
int main() { f(1); }

//--- names-template-keyword-nontemplate.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t f(int32_t) { return 0; } };
int main() { A a; return a.template f<int32_t>(1); }

//--- names-args-required.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct Box { T v; };
int32_t f(Box b) { return 0; }
int main() { return 0; }

//--- names-empty-args-required.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T = char> struct S { int32_t v = 2; };
int32_t f(S* p) { return 0; }
int main() { return 0; }

//--- names-empty-args.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T = char> struct S { int32_t v = 2; };
int32_t f(S<>* p) { return p->v; }
int main() { S<> s; std::println("{}", f(&s)); }

//--- names-fn-empty-args.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
int32_t f(int32_t) { return 1; } template<typename T> int32_t f(T) { return 2; }
int main() { std::println("{} {}", f(1), f<>(1)); }

//--- names-too-many.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct A { };
int main() { A<int32_t, char> a; return 0; }

//--- names-too-few.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T, typename U> struct A { };
int main() { A<int32_t> a; return 0; }

//--- names-value-for-type.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct A { };
int main() { A<3> a; return 0; }

//--- names-type-for-value.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<int32_t N> struct A { };
int main() { A<int32_t> a; return 0; }

//--- names-not-a-template.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { };
int main() { A<int32_t> a; return 0; }

//--- names-variable-not-a-template.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
int main() { int32_t a = 1; return a<int32_t>; }

//--- names-concept-id.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> concept C = true; static_assert(C<int32_t>);
int main() { bool b = C<char>; std::println("{}", b); }

//--- names-concept-no-args.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> concept C = true;
int main() { return C ? 0 : 1; }

//--- names-concept-as-type.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> concept C = true;
int main() { C<int32_t> x; return 0; }

//--- names-concept-check-in-fn.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> concept C = T{} == 0;
int main() { bool a = C<int32_t>; std::println("{}", a); }

//--- names-constraint-checked.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> concept Big = sizeof(T) > 4; template<Big T> struct S { };
int32_t f(S<int32_t>* p) { return 0; }
int main() { return 0; }

//--- names-constraint-checked-alias.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> concept Big = sizeof(T) > 4; template<Big T> using Ptr = T*;
Ptr<char> p() { return nullptr; }
int main() { return 0; }

//--- names-constraint-checked-variable.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> concept Big = sizeof(T) > 4; template<Big T> constexpr int32_t v = 1;
int main() { return v<char>; }

//--- names-constraint-not-checked-unused.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> concept Big = sizeof(T) > 4; template<Big T> struct S { };
template<typename T> struct X { S<T>* p = nullptr; };
int main() { X<int64_t> x; std::println("{}", x.p == nullptr); }

//--- names-injected.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct A { T v; A* next = nullptr; A clone() const { return A{v}; } static int32_t k(const A& a) { return a.v; } };
int main() { A<int32_t> a{3}; std::println("{}", A<int32_t>::k(a.clone())); }

//--- arg-type-any.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> constexpr int32_t k = 1; class I { };
int main() { std::println("{}", k<void> + k<int32_t&> + k<int32_t(char)> + k<I> + k<const int32_t> + k<int32_t(*)()>); }

//--- arg-type-vs-expression.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<class T> int32_t f() { return 1; } template<int32_t I> int32_t f() { return 2; }
int main() { std::println("{}", f<int32_t()>()); }

//--- arg-value-conversion-bool.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<bool B> struct A { }; A<1> a() { return A<1>{}; }
int main() { return 0; }

//--- arg-value-widening.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<int64_t N> int64_t f() { return N; } constexpr int8_t c = 5;
int main() { std::println("{} {}", f<c>(), f<-3>()); }

//--- arg-value-narrowing.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<int8_t N> int32_t f() { return N; }
int main() { return f<300>(); }

//--- arg-value-narrowing-fits.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<uint8_t N> int32_t f() { return N; } constexpr int32_t c = 200;
int main() { std::println("{}", f<c>()); }

//--- arg-value-unsigned-negative.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<uint32_t N> uint32_t f() { return N; }
int main() { return int32_t(f<-1>()); }

//--- arg-value-not-constant.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<int32_t N> int32_t f() { return N; }
int main() { int32_t x = 3; return f<x>(); }

//--- arg-value-const-local.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<int32_t N> int32_t f() { return N; }
int main() { const int32_t x = 3; constexpr int32_t y = 4; std::println("{} {}", f<x>(), f<y>()); }

//--- arg-value-constexpr-call.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<int32_t N> int32_t f() { return N; } constexpr int32_t sq(int32_t x) { return x * x; }
int main() { std::println("{}", f<sq(5) + 1>()); }

//--- arg-value-char-to-int.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<int32_t N> int32_t f() { return N; }
int main() { return f<'a'>(); }

//--- arg-value-enum-no.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
enum class E { a, b }; template<E e> int32_t f() { return 1; }
int main() { return f<1>(); }

//--- arg-value-braces.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<int32_t N> int32_t f() { return N; }
int main() { std::println("{}", f<int32_t{3}>()); }

//--- arg-value-lambda-call.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<int32_t N> int32_t f() { return N; }
int main() { std::println("{}", f<[] { return 3; }()>()); }

//--- arg-value-shared-overload.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<int32_t N> int32_t f() { return 1; } template<char N> int32_t f() { return 2; }
int main() { std::println("{}", f<'a'>()); }

//--- arg-value-pack-types.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T, T... Is> struct seq { static constexpr size_t n = sizeof...(Is); };
int main() { std::println("{}", seq<int32_t, 1, 2, 3>::n); }

//--- arg-access.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
class A { struct S { int32_t v; }; public: using T = S; };
template<typename T> struct X { T t; };
int main() { A::T s{3}; X<A::T> x{s}; std::println("{}", x.t.v); }

//--- arg-access-private.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
class A { struct S { int32_t v; }; };
template<typename T> struct X { T t; };
int main() { X<A::S>* x = nullptr; return 0; }

//--- arg-local-type.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> int32_t f(T t) { return t.v; }
int main() { struct L { int32_t v; }; std::println("{}", f(L{3})); }

//--- arg-incomplete.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct I; template<typename T> struct P { T* p = nullptr; };
int main() { P<I> p; std::println("{}", p.p == nullptr); }

//--- arg-incomplete-member.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct I; template<typename T> struct P { T v; };
int main() { P<I> p; return 0; }

//--- arg-function-type-member.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct P { T v; };
int main() { P<int32_t()> p; return 0; }

//--- arg-destructor-call.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct A { ~A() { std::println("bye"); } };
int main() { A<int32_t> a; std::println("hi"); }

//--- arg-pack-into-fixed-alias.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename A, typename B> using P = std::pair<A, B>; template<typename... Ts> struct X { P<Ts...> p; };
int main() { X<int32_t, char> x{{1, 'c'}}; std::println("{}", x.p.first); }

//--- arg-pack-into-fixed-class.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename A, typename B> struct P { A a; B b; }; template<typename... Ts> struct X { P<Ts...> p; };
int main() { X<int32_t, char> x{P<int32_t, char>{1, 'c'}}; std::println("{}", x.p.a); }

//--- arg-pack-into-fixed-wrong.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename A, typename B> struct P { A a; B b; }; template<typename... Ts> struct X { P<Ts...> p; };
int main() { X<int32_t> x{{1}}; return 0; }

//--- arg-pack-middle.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename... Ts> struct L { static constexpr size_t n = sizeof...(Ts); }; template<typename... Ts> struct X { using type = L<char, Ts..., bool, Ts...>; };
int main() { std::println("{}", X<int32_t, char>::type::n); }

//--- type-same-values.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename E, int32_t size> struct buffer { };
static_assert(std::is_same_v<buffer<char, 2 * 512>, buffer<char, 1024>>); static_assert(!std::is_same_v<buffer<char, 1>, buffer<char, 2>>);
int main() { return 0; }

//--- type-same-alias.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct A { }; using I = int32_t; template<typename T> using Id = T;
static_assert(std::is_same_v<A<I>, A<int32_t>>); static_assert(std::is_same_v<A<Id<char>>, A<char>>); static_assert(!std::is_same_v<A<const int32_t>, A<int32_t>>);
int main() { return 0; }

//--- type-same-default.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T, typename U = T> struct A { }; static_assert(std::is_same_v<A<char>, A<char, char>>);
int main() { return 0; }

//--- type-same-function-params.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct A { }; static_assert(std::is_same_v<A<void(const int32_t)>, A<void(int32_t)>>);
int main() { return 0; }

//--- type-same-enum.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
enum class E { a = 1, b = 1 }; template<E e> struct A { }; static_assert(std::is_same_v<A<E::a>, A<E::b>>);
int main() { return 0; }

//--- type-same-static-per-instance.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct A { static inline constinit int32_t n = 0; };
int main() { A<int32_t>::n = 3; A<char>::n = 4; std::println("{} {}", A<int32_t>::n, A<char>::n); }

//--- type-same-pointer-value.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
constinit int32_t g = 1; constinit int32_t h = 1; template<int32_t* P> struct A { };
static_assert(std::is_same_v<A<&g>, A<&g>>); static_assert(!std::is_same_v<A<&g>, A<&h>>);
int main() { return 0; }

//--- alias-transparent.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> using V = std::vector<T>; template<typename T> size_t n(const std::vector<T>& v) { return v.size(); }
int main() { V<int32_t> v = {1, 2}; std::println("{}", n(v)); static_assert(std::is_same_v<V<char>, std::vector<char>>); }

//--- alias-recursive.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> using A = A<T>*;
int main() { return 0; }

//--- alias-partial-spec.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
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

//--- alias-value.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<size_t N> using Buf = std::array<char, N>;
int main() { std::println("{}", sizeof(Buf<8>)); }

//--- alias-void.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename...> using void_t = void; template<typename T, typename = void> struct H { static constexpr bool v = false; };
template<typename T> struct H<T, void_t<typename T::type>> { static constexpr bool v = true; };
struct Y { using type = char; }; struct N { };
int main() { std::println("{} {}", H<Y>::v, H<N>::v); }

//--- constr-conjunction-short.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> concept HasV = T::value > 0; struct A { static constexpr int32_t value = 1; };
template<typename T> requires (sizeof(T) > 100) && HasV<T> int32_t f(T) { return 1; } template<typename T> int32_t f(T) { return 2; }
int main() { std::println("{} {}", f(1), f(A{})); }

//--- constr-disjunction-short.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> concept C = sizeof(T) == 4 || T::value;
int main() { std::println("{} {}", C<int32_t>, C<char>); }

//--- constr-atomic-not-bool.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> concept C = sizeof(T);
int main() { return C<int32_t> ? 0 : 1; }

//--- constr-atomic-class-bool.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct B { constexpr operator bool() const { return true; } };
template<typename T> requires (B{}) int32_t f(T) { return 0; }
int main() { return f(1); }

//--- constr-atomic-not-constant.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
constinit bool g = true; template<typename T> requires (g) int32_t f(T) { return 0; }
int main() { return f(1); }

//--- constr-atomic-overflow.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<int32_t N> concept C = 10 / N > 0; 
int main() { std::println("{} {}", C<2>, C<0>); }

//--- constr-atomic-throws-away.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> concept C = T{}.f() == 1; struct A { constexpr int32_t f() const { return 1; } }; struct N { };
int main() { std::println("{} {} {}", C<A>, C<N>, C<int32_t>); }

//--- constr-negation-not-split.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> concept sad = false; template<typename T> int32_t f1(T) requires (!sad<T>) { return 1; } template<typename T> int32_t f1(T) requires (!sad<T>) && true { return 2; }
int main() { return f1(42); }

//--- constr-negation-concept.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> concept sad = false; template<typename T> concept not_sad = !sad<T>;
template<typename T> int32_t f2(T) requires not_sad<T> { return 1; } template<typename T> int32_t f2(T) requires not_sad<T> && true { return 2; }
int main() { std::println("{}", f2(42)); }

//--- constr-negation-substitution.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> concept sad_nested = sizeof(typename T::type) == 1;
template<typename T> int32_t f3(T) requires (!sad_nested<T>) { return 1; }
int main() { std::println("{}", f3(42)); }

//--- constr-negation-direct-substitution.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> int32_t f4(T) requires (!(sizeof(typename T::type) == 1)) { return 1; }
int main() { return f4(42); }

//--- constr-order-by-concept.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> concept C = sizeof(T) >= 1; template<typename T> concept D = C<T> && sizeof(T) >= 4;
template<C T> int32_t f(T) { return 1; } template<D T> int32_t f(T) { return 2; }
int main() { std::println("{} {}", f('a'), f(1)); }

//--- constr-order-unconstrained.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> concept C = true; template<typename T> int32_t f(T) { return 1; } template<C T> int32_t f(T) { return 2; }
int main() { std::println("{}", f(1)); }

//--- constr-order-unrelated.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> concept C = true; template<typename T> concept D = true; template<C T> int32_t f(T) { return 1; } template<D T> int32_t f(T) { return 2; }
int main() { return f(1); }

//--- constr-order-disjunction.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> concept C = true; template<typename T> concept D = true; template<typename T> requires C<T> || D<T> int32_t f(T) { return 1; } template<C T> int32_t f(T) { return 2; }
int main() { std::println("{}", f(1)); }

//--- constr-order-class-spec.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> concept C = true; template<typename T> concept D = C<T> && sizeof(T) == 4;
template<typename T> struct S { static constexpr int32_t v = 0; }; template<C T> struct S<T> { static constexpr int32_t v = 1; }; template<D T> struct S<T> { static constexpr int32_t v = 2; };
int main() { std::println("{} {}", S<char>::v, S<int32_t>::v); }

//--- constr-order-forms-equal.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> concept C = true; template<typename T> concept D = C<T> && true;
template<C T> int32_t f(T) { return 1; } template<typename T> requires D<T> int32_t f(T) { return 2; }
int32_t f2(C auto) { return 1; } int32_t f2(D auto) { return 2; }
int main() { std::println("{} {}", f(1), f2(1)); }

//--- constr-order-members.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> concept C = true; template<typename T> concept D = C<T> && true;
template<typename T> struct S { int32_t f() requires C<T> { return 1; } int32_t f() requires D<T> { return 2; } };
int main() { S<char> s; std::println("{}", s.f()); }

//--- constr-order-member-vs-none.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> concept C = sizeof(T) == 1;
template<typename T> struct S { int32_t f() { return 1; } int32_t f() requires C<T> { return 2; } };
int main() { S<char> s; S<int32_t> t; std::println("{} {}", s.f(), t.f()); }

//--- constr-order-two-params.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T, typename U> concept Same2 = std::is_same_v<T, U>;
template<typename T, typename U> requires Same2<T, U> int32_t f(T, U) { return 1; } template<typename T, typename U> requires Same2<T, U> && Same2<U, T> int32_t f(T, U) { return 2; }
int main() { std::println("{}", f(1, 1)); }

//--- constr-decl-parts-anded.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> concept A = sizeof(T) >= 2; template<typename T> concept B = sizeof(T) <= 4; template<typename T> concept N = sizeof(T) != 3;
template<A T> requires B<T> int32_t f(T) requires N<T> { return 1; } 
int main() { std::println("{}", f(1)); }

//--- constr-decl-parts-each-checked.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> concept A = sizeof(T) >= 2; template<typename T> concept B = sizeof(T) <= 4;
template<A T> requires B<T> int32_t f(T) { return 1; } 
int main() { return f(1.0); }

//--- constr-decl-equivalent-redeclare.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> concept C = true; template<C T> int32_t f(T x); template<C U> int32_t f(U x) { return 3; }
int main() { std::println("{}", f(1)); }

//--- constr-decl-different-requires.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> concept C = true; template<C T> int32_t f(T x) { return 1; } template<typename T> requires C<T> int32_t f(T x) { return 3; }
int main() { return f(1); }

//--- constr-normal-args-mapped.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> concept A = T::value || true; template<typename U> concept B = A<U*>; template<typename V> concept C = B<V&>;
template<typename T> requires B<T> int32_t f() { return 1; }
int main() { return f<int32_t>() - 1; }

//--- constr-normal-invalid-map.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> concept A = true; template<typename U> concept B = A<typename U::type>;
struct Y { using type = char; };
int main() { std::println("{} {}", B<Y>, B<int32_t>); }

//--- constr-concept-recursive.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> concept C = C<T*>;
int main() { return C<int32_t> ? 0 : 1; }

//--- constr-auto-param.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> concept C = sizeof(T) == 4; int32_t f(C auto x, const C auto& y, auto* p) { return x + y + *p; }
int main() { int32_t z = 4; std::println("{}", f(1, 2, &z)); }

//--- constr-auto-param-no.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> concept C = sizeof(T) == 4; int32_t f(C auto x) { return x; }
int main() { return f('a'); }

//--- constr-auto-variable.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> concept C = sizeof(T) == 4;
int main() { C auto x = 3; const C auto& y = x; std::println("{}", x + y); }

//--- constr-auto-variable-no.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> concept C = sizeof(T) == 4;
int main() { C auto x = 'a'; return 0; }

//--- constr-auto-return.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> concept C = sizeof(T) == 4; C auto f() { return 3; }
int main() { std::println("{}", f()); }

//--- constr-auto-return-no.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> concept C = sizeof(T) == 4; C auto f() { return 'a'; }
int main() { return f(); }

//--- constr-class-member-template.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> concept C = sizeof(T) == 4; struct A { template<C T> int32_t f(T) { return 1; } template<typename T> int32_t f(T) { return 2; } };
int main() { A a; std::println("{} {}", a.f(1), a.f('a')); }

//--- constr-member-uses-class.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct S { template<typename U> requires std::is_same_v<T, U> int32_t f(U) { return 1; } template<typename U> int32_t f(U) { return 2; } };
int main() { S<char> s; std::println("{} {}", s.f('a'), s.f(1)); }

//--- constr-friend-op.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> concept Eq = requires(const T& a) { a == a; };
template<typename T> struct W { T v; bool operator==(const W& o) const requires Eq<T> { return v == o.v; } }; struct N { };
int main() { std::println("{} {}", Eq<W<int32_t>>, Eq<W<N>>); }

//--- constr-ctor-requires.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct S { int32_t k; S(int32_t) requires (sizeof(T) == 1) : k{1} {} S(int32_t) requires (sizeof(T) == 4) : k{2} {} };
int main() { std::println("{} {}", S<char>{0}.k, S<int32_t>{0}.k); }

//--- constr-ctor-requires-no.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct S { int32_t k; S(int32_t) requires (sizeof(T) == 1) : k{1} {} };
int main() { return S<int32_t>{0}.k; }

//--- constr-default-ctor-requires.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> concept C = std::is_same_v<T, char>; template<typename T> struct S { T v; S() requires C<T> : v{'d'} {} S(T x) : v{x} {} };
int main() { S<char> s; std::println("{}", s.v); }

//--- constr-function-pointer.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> concept C = sizeof(T) == 4; template<typename T> requires C<T> T f(T x) { return x; } using F = int32_t (*)(int32_t); 
int main() { F p = f; std::println("{}", p(3)); }

//--- constr-function-pointer-no.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> concept C = sizeof(T) == 4; template<typename T> requires C<T> T f(T x) { return x; } using F = char (*)(char);
int main() { F p = f; return 0; }

//--- constr-nested-class-dependent.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> concept HasType = requires { typename T::type; };
template<HasType T> struct U { typename T::type v; }; struct Y { using type = int32_t; };
int main() { U<Y> u{4}; std::println("{} {}", u.v, HasType<char>); }

//--- constr-same-as-order.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> int32_t f(T) { return 0; } template<std::same_as<int32_t> T> int32_t f(T) { return 1; }
int main() { std::println("{} {}", f(1), f('a')); }

//--- constr-convertible.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<std::convertible_to<int64_t> T> int64_t f(T x) { int64_t y = x; return y; }
int main() { std::println("{}", f(int32_t{4})); }

//--- constr-value-param.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<int32_t N> concept Even = N % 2 == 0; template<int32_t N> requires Even<N> int32_t f() { return 1; } template<int32_t N> int32_t f() { return 2; }
int main() { std::println("{} {}", f<2>(), f<3>()); }

//--- constr-pack-fold.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> concept C = sizeof(T) == 4; template<typename... Ts> requires (C<Ts> && ...) int32_t f(Ts...) { return 1; } template<typename... Ts> int32_t f(Ts...) { return 2; }
int main() { std::println("{} {} {}", f(1, 2), f(1, 'a'), f()); }

//--- constr-pack-constrained-vs-fold.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> concept C = sizeof(T) == 4; template<C... Ts> int32_t f(Ts...) { return 1; } template<typename... Ts> int32_t f(Ts...) { return 2; }
int main() { std::println("{} {} {}", f(1, 2), f(1, 'a'), f()); }

//--- constr-auto-pack.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> concept C = sizeof(T) == 4; int32_t f(C auto... xs) { return (xs + ... + 0); }
int main() { std::println("{}", f(1, 2, 3)); }

//--- constr-variable-template.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> concept C = sizeof(T) == 4; template<typename T> constexpr int32_t v = 0; template<C T> constexpr int32_t v<T> = 1;
int main() { std::println("{} {}", v<char>, v<int32_t>); }

//--- constr-alias.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> concept C = sizeof(T) == 4; template<C T> using P = T*; template<typename T> concept HasP = requires { typename P<T>; };
int main() { std::println("{} {}", HasP<int32_t>, HasP<char>); }

//--- constr-class-in-requires.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> concept C = sizeof(T) == 4; template<C T> struct S { }; template<typename T> concept HasS = requires { typename S<T>; };
int main() { std::println("{} {}", HasS<int32_t>, HasS<char>); }

//--- constr-explicit-spec-of-constrained.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> concept C = sizeof(T) == 4; template<C T> struct S { }; template<> struct S<char> { };
int main() { return 0; }

//--- concept-in-class.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { template<typename T> concept C = true; };
int main() { return 0; }

//--- concept-in-function.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
int main() { template<typename T> concept C = true; return 0; }

//--- concept-constrained.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> concept A = true; template<A T> concept B = true;
int main() { return 0; }

//--- concept-requires.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> concept A = true; template<typename T> requires A<T> concept B = true;
int main() { return 0; }

//--- concept-not-template.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
concept A = true;
int main() { return 0; }

//--- concept-specialize.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> concept A = true; template<> concept A<int32_t> = false;
int main() { return 0; }

//--- concept-value-first-param.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<int32_t N> concept A = true; template<A T> int32_t f(T) { return 1; }
int main() { return f(1); }

//--- concept-default-args.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T, typename U = T> concept A = sizeof(T) == sizeof(U); template<A T> int32_t f(T) { return 1; } template<A<char> T> int32_t g(T) { return 2; }
int main() { std::println("{} {} {}", f(1), g(true), A<int32_t>); }

//--- concept-in-if-constexpr.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> concept C = sizeof(T) == 4; template<typename T> int32_t f(T) { if constexpr (C<T>) { return 1; } else if constexpr (requires { typename T::x; }) { return 2; } else { return 3; } }
int main() { std::println("{} {}", f(1), f('a')); }

//--- val-decl-only-used.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> T f(T x);
int main() { return f(1); }

//--- val-decl-only-unevaluated.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> T make();
int main() { std::println("{}", sizeof(make<int64_t>())); static_assert(requires { make<int32_t>() + 1; }); }

//--- val-decl-then-def-fn.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> T f(T x); template<typename T> T f(T x) { return x; }
int main() { return f(0); }

//--- val-alias-recursive.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> using A = A<T>*;
int main() { return 0; }

//--- val-fnptr-call.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
using Fn = int32_t (*)(int32_t); int32_t inc(int32_t x) { return x + 1; } int32_t twice(int32_t x) { return 2 * x; }
template<Fn F> int32_t f(int32_t x) { return F(x); } template<Fn... Fs> int32_t all(int32_t x) { ((x = Fs(x)), ...); return x; }
template<Fn F> struct Holder { static int32_t run(int32_t x) { auto g = F; return g(x) + F(x); } };
int main() { std::println("{} {} {} {}", f<inc>(1), f<&twice>(2), all<inc, twice, inc>(3), Holder<inc>::run(1)); static_assert(!std::is_same_v<Holder<inc>, Holder<twice>>); static_assert(std::is_same_v<Holder<inc>, Holder<&inc>>); }

//--- val-fnptr-constexpr.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
using Fn = int32_t (*)(int32_t); constexpr int32_t inc(int32_t x) { return x + 1; }
template<Fn F> constexpr int32_t v = F(4);
template<Fn F> struct S { static constexpr bool ok = F != nullptr && F(1) == 2; };
int main() { std::println("{} {}", v<inc>, S<inc>::ok); static_assert(S<inc>::ok); }

//--- val-fnptr-overloaded.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
using Fn = int32_t (*)(int32_t); int32_t o(int32_t x) { return x + 1; } int32_t o(double) { return 9; } template<typename T> T id(T x) { return x; }
template<Fn F> int32_t f(int32_t x) { return F(x); }
int main() { std::println("{} {}", f<o>(1), f<id>(5)); }

//--- val-fnptr-auto.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
int32_t inc(int32_t x) { return x + 1; }
template<auto F, typename T> auto call(T x) { return F(x); }
int main() { std::println("{}", call<inc>(1)); }

//--- val-deleter.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct Res { int32_t v; }; void close_res(Res* r) { std::println("close {}", r->v); }
template<typename T, void (*D)(T*)> struct Guard { T* p; ~Guard() { D(p); } };
int main() { Res r{7}; Guard<Res, close_res> g{&r}; std::println("in"); }

//--- val-deleter-auto.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct Res { int32_t v; }; void close_res(Res* r) { std::println("close {}", r->v); }
template<auto D> struct Del { template<typename T> void operator()(T* p) const { D(p); } };
int main() { Res r{7}; Del<close_res> d; d(&r); }

//--- val-class-members.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct P { int32_t x; int32_t y; constexpr int32_t sum() const { return x + y; } constexpr bool operator==(const P&) const = default; };
template<P p> struct S { static constexpr int32_t s = p.sum(); int32_t get() const { const P& r = p; return r.x * 10 + r.y; } static P copy() { return p; } };
int main() { S<P{1, 2}> a; std::println("{} {} {}", a.s, a.get(), S<P{3, 4}>::copy().y); static_assert(std::is_same_v<S<P{1, 2}>, S<P{.x = 1, .y = 2}>>); static_assert(!std::is_same_v<S<P{1, 2}>, S<P{2, 1}>>); }

//--- val-class-address.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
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
template<P p> const P* at() { return &p; }
int main() { std::println("{} {}", at<P{1, 2}>()->y, at<P{1, 2}>() == at<P{1, 2}>()); }

//--- val-class-assign.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct P { int32_t x; }; template<P p> int32_t f() { p.x = 3; return p.x; }
int main() { return f<P{1}>(); }

//--- val-class-decltype.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct P { int32_t x; }; template<P p> void f() { static_assert(std::is_same_v<decltype(p), P>); static_assert(std::is_same_v<decltype((p)), const P&>); }
int main() { f<P{1}>(); }

//--- val-class-zero.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct P { int32_t x = 0; double d = 0.0; }; template<P p> struct S { };
static_assert(std::is_same_v<S<P{}>, S<P{0, 0.0}>>); static_assert(!std::is_same_v<S<P{0, 0.0}>, S<P{0, -0.0}>>);
int main() { return 0; }

//--- val-class-base.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct B { int32_t b; }; struct D : B { int32_t d; };
template<D x> int32_t f() { return x.b * 10 + x.d; }
int main() { std::println("{}", f<D{B{1}, 2}>()); }

//--- val-class-ctor-computed.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct R { int32_t lo; int32_t hi; constexpr R(int32_t a, int32_t b) : lo{a < b ? a : b}, hi{a < b ? b : a} {} };
template<R r> struct In { static bool has(int32_t v) { return r.lo <= v && v < r.hi; } };
int main() { std::println("{} {}", In<R{9, 3}>::has(5), In<R{9, 3}>::has(9)); static_assert(std::is_same_v<In<R{9, 3}>, In<R{3, 9}>>); }

//--- val-class-union.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
union U { int32_t i; char c; constexpr U(int32_t x) : i{x} {} constexpr U(char x) : c{x} {} };
template<U u> struct S { }; static_assert(std::is_same_v<S<U{1}>, S<U{1}>>); static_assert(!std::is_same_v<S<U{1}>, S<U{'a'}>>);
int main() { return 0; }

//--- val-class-mutable.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct P { mutable int32_t x; }; template<P p> struct S { };
int main() { return 0; }

//--- val-class-destructor.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct P { int32_t x; ~P() {} }; template<P p> struct S { };
int main() { return 0; }

//--- val-class-string-member.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct P { std::string s; }; template<P p> struct S { };
int main() { return 0; }

//--- val-class-reference-member.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
constinit int32_t g = 1; struct P { int32_t& r; }; template<P p> int32_t f() { return p.r; }
int main() { std::println("{}", f<P{g}>()); }

//--- val-class-implicit-conversion.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct P { int32_t x; constexpr P(int32_t v) : x{v} {} }; template<P p> int32_t f() { return p.x; }
int main() { std::println("{}", f<4>()); }

//--- val-class-explicit-conversion.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct P { int32_t x; constexpr explicit P(int32_t v) : x{v} {} }; template<P p> int32_t f() { return p.x; }
int main() { return f<4>(); }

//--- val-class-deduce.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct P { int32_t x; }; template<P p> struct S { }; template<P p> int32_t get(S<p>) { return p.x; }
int main() { std::println("{}", get(S<P{6}>{})); }

//--- val-class-spec.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct P { int32_t x; }; template<P p> struct S { static constexpr int32_t v = 0; }; template<> struct S<P{3}> { static constexpr int32_t v = 1; };
int main() { std::println("{} {}", S<P{3}>::v, S<P{4}>::v); }

//--- val-class-not-constant.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct P { int32_t x; }; template<P p> int32_t f() { return p.x; }
int main() { P p{1}; return f<p>(); }

//--- val-class-constexpr-var.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct P { int32_t x; }; template<P p> int32_t f() { return p.x; } constexpr P g{5};
int main() { constexpr P l{6}; std::println("{} {}", f<g>(), f<l>()); }

//--- val-class-lambda-capture.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct P { int32_t x; }; template<P p> int32_t f() { auto g = [] { return p.x; }; auto h = [&] { return p.x + 1; }; return g() + h(); }
int main() { std::println("{}", f<P{5}>()); }

//--- val-lambda-value.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<auto F> int32_t call(int32_t x) { return F(x); }
int main() { std::println("{}", call<[](int32_t x) { return x + 1; }>(3)); }

//--- val-string-literal.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<const char* S> struct A { }; 
using X = A<"abc">;
int main() { A<c"abc"> a; return 0; }

//--- val-string-in-class.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct P { const char* s; }; template<P p> struct A { };
using X = A<P{"abc"}>;
int main() { A<P{c"abc"}> a; return 0; }

//--- val-pointer-member.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct P { int32_t a; int32_t b; }; constinit P g{1, 2}; template<int32_t* p> int32_t f() { return *p; }
int main() { std::println("{} {}", f<&g.a>(), f<&g.b>()); }

//--- val-pointer-array.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
constinit std::array<int32_t, 3> g{1, 2, 3}; template<int32_t* p> int32_t f() { return *p; }
int main() { std::println("{}", f<&g[1]>()); }

//--- val-pointer-static-local.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<int32_t* p> int32_t f() { return ++*p; }
int main() { static int32_t n = 4; std::println("{} {}", f<&n>(), n); }

//--- val-pointer-local.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<int32_t* p> int32_t f() { return ++*p; }
int main() { int32_t n = 4; return f<&n>(); }

//--- val-pointer-const.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
constexpr int32_t g = 5; template<const int32_t* p> int32_t f() { return *p; } constinit int32_t h = 6;
int main() { std::println("{} {}", f<&g>(), f<&h>()); static_assert(!std::is_same_v<decltype(f<&g>), int32_t>); }

//--- val-double-keys.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<double D> struct S { }; static_assert(std::is_same_v<S<1.5>, S<1.50>>); static_assert(std::is_same_v<S<0.1 + 0.2>, S<0.30000000000000004>>); static_assert(!std::is_same_v<S<0.0>, S<-0.0>>);
template<float F> float f() { return F; }
int main() { std::println("{}", f<2.5f>()); }

//--- val-double-from-int.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<double D> double f() { return D; }
int main() { std::println("{}", f<1>()); }

//--- val-auto-partial-spec.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct Is { static constexpr int32_t v = 0; }; template<auto V> struct C { }; template<auto V> struct Is<C<V>> { static constexpr int32_t v = 1; }; template<int32_t N> struct Is<C<N>> { static constexpr int32_t v = 2; };
int main() { std::println("{} {} {}", Is<int32_t>::v, Is<C<'a'>>::v, Is<C<3>>::v); }

//--- val-auto-deduce.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<auto V> struct C { }; template<auto V> auto get(C<V>) { return V; }
int main() { std::println("{} {}", get(C<3>{}), get(C<'x'>{})); }

//--- val-auto-deduce-pack.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<auto... Vs> struct L { }; template<auto... Vs> size_t n(L<Vs...>) { return sizeof...(Vs); }
int main() { std::println("{}", n(L<1, 'a', true>{})); }

//--- val-auto-decltype.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<auto V> void f() { std::println("{} {}", std::is_same_v<decltype(V), char>, sizeof(V)); }
int main() { f<'a'>(); f<int64_t{3}>(); }

//--- val-auto-type.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<auto V> struct C { };
int main() { C<int32_t> c; return 0; }

//--- val-auto-pointer-no.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<auto* P> int32_t f() { return *P; }
int main() { return f<3>(); }

//--- val-auto-const.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<const auto V> int32_t f() { return V; }
int main() { std::println("{}", f<3>()); }

//--- val-auto-default.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<auto V = 5> struct C { static constexpr auto v = V; };
int main() { std::println("{}", C<>::v); }

//--- val-auto-constraint-order.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> concept I4 = sizeof(T) == 4; template<auto V> int32_t f() { return 1; } template<I4 auto V> int32_t f() { return 2; }
int main() { std::println("{} {}", f<'a'>(), f<3>()); }

//--- val-member-pack-values.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T, T... Vs> struct L { }; template<typename T, T... Vs> T sum(L<T, Vs...>) { return (Vs + ... + T{0}); }
int main() { std::println("{}", sum(L<int64_t, 1, 2, 3>{})); }

//--- val-type-param-class-value.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct P { int32_t x; }; template<typename T, T V> struct K { static constexpr T v = V; };
int main() { std::println("{} {}", K<P, P{8}>::v.x, K<double, 2.5>::v); }

//--- val-template-static-member.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { template<size_t N> static size_t f() { return N; } }; template<typename T> size_t g() { return T::template f<3>() + A::f<4>(); }
int main() { std::println("{}", g<A>()); }

//--- val-nested.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct Q { bool b; std::array<int32_t, 3> a; }; struct P { Q q; char c; const int32_t* n; }; constinit int32_t g = 4;
template<P p> int32_t f() { int32_t s = *p.n; for (int32_t v : p.q.a) { s += v; } return p.q.b ? s : -s; }
int main() { constexpr P k{Q{true, std::array<int32_t, 3>{1, 2, 3}}, 'c', &g}; std::println("{}", f<k>()); }

//--- val-fixed.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<size_t N> struct Str { std::array<char, N> s; constexpr size_t size() const { return N; } };
template<Str<3> s> struct Name { static void print() { for (char c : s.s) { std::print("{}", c); } std::println(" {}", s.size()); } };
constexpr Str<3> k{std::array<char, 3>{'a', 'b', 'c'}};
int main() { Name<k>::print(); }

//--- val-this-less.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> struct x { }; struct A { int32_t x = 1; bool f(int32_t y) { return x < y; } bool g(int32_t y) { return x < y && y > 3; } bool h(int32_t y) { return this->x < y; } };
int main() { A a; std::println("{} {} {}", a.f(2), a.g(4), a.h(0)); }

//--- val-unnamed.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename, int32_t = 3> struct U { }; template<typename> int32_t f() { return 4; } template<auto> int32_t g() { return 5; }
int main() { U<char> u; std::println("{} {}", f<int32_t>(), g<'c'>()); static_assert(std::is_same_v<U<char>, U<char, 3>>); }

//--- val-unnamed-deduce-msg.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename> int32_t f() { return 4; }
int main() { return f(); }

//--- val-private-base.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct B { int32_t b; }; struct D : private B { constexpr D() : B{1} {} }; template<D d> struct S { };
int main() { return 0; }

//--- val-incomplete.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<P p> struct S { static constexpr int32_t v = p.x; }; struct P { int32_t x; };
int main() { std::println("{}", S<P{3}>::v); }

//--- val-member-template-class-param.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct P { int32_t x; }; struct W { template<P p> int32_t get() const { return p.x; } template<auto F> int32_t run() const { return F(2); } }; int32_t dbl(int32_t x) { return x * 2; }
int main() { W w; std::println("{} {}", w.get<P{4}>(), w.run<dbl>()); }

//--- val-enum.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
enum class E { a, b }; template<E e> int32_t f() { return e == E::a ? 1 : 2; } template<auto e> int32_t g() { return static_cast<int32_t>(e); }
int main() { std::println("{} {} {}", f<E::a>(), f<E::b>(), g<E::b>()); }

//--- val-overflow.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<uint8_t N> int32_t f() { return N; }
int main() { return f<256>(); }

//--- val-var-template.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct P { int32_t x; }; template<P p> constexpr int32_t v = p.x * 2; template<P p> concept Big = p.x > 5; template<P p> requires Big<p> int32_t f() { return 1; } template<P p> int32_t f() { return 0; }
int main() { std::println("{} {} {}", v<P{4}>, f<P{6}>(), f<P{5}>()); }

//--- val-dependent-type.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T, T* P> T load() { return *P; } constinit int64_t g = 9; constinit double d = 1.5;
int main() { std::println("{} {}", load<int64_t, &g>(), load<double, &d>()); }

//--- val-dependent-bad.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T, T V> struct S { };
int main() { S<std::string, 1> s; return 0; }

//--- val-dependent-bad-sfinae.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T, T V> struct S { }; template<typename T> concept C = requires { typename S<T, T{}>; };
int main() { std::println("{} {}", C<int32_t>, C<std::string>); }

//--- val-switch.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<int32_t N> int32_t f(int32_t x) { switch (x) { case N: return 1; default: return 0; } }
int main() { std::println("{} {}", f<3>(3), f<3>(4)); }

//--- val-virtual.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct B { int32_t x = 2; virtual int32_t f() const { return x; } constexpr B() {} }; template<B b> int32_t g() { const B& r = b; return r.f(); }
int main() { std::println("{}", g<B{}>()); }

//--- val-pack-class.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct P { int32_t x; }; template<P... ps> int32_t sum() { return (ps.x + ... + 0); }
int main() { std::println("{}", sum<P{1}, P{2}, P{3}>()); }

//--- val-address-pair.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct P { int32_t x; int32_t y; }; template<P p> const int32_t* a() { return &p.x; } template<P p> const int32_t* b() { return &p.x; }
int main() { std::println("{} {}", a<P{1, 2}>() == b<P{1, 2}>(), a<P{1, 2}>() == b<P{1, 3}>()); }

//--- val-negative.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<int32_t N> int32_t f() { return N; } template<auto N> auto g() { return N; }
int main() { std::println("{} {}", f<-3>(), g<-4>()); }

//--- val-greater-paren.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<bool B> bool f() { return B; }
int main() { std::println("{} {}", f<(3 > 2)>(), f<(3 < 2)>()); }

//--- val-abbrev-member-args.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t f(auto x) { return x; } }; int32_t g(auto x) { return x; }
int main() { A a; std::println("{} {}", a.f<int32_t>(1), g<int32_t>(2)); }

//--- val-member-lambda-arg.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct W { template<auto F> int32_t run(int32_t x) const { return F(x); } };
int main() { W w; std::println("{}", w.run<[](int32_t x) { int32_t y = x; return y * 3; }>(5)); }

//--- val-member-less-block.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct W { int32_t n; template<auto F> int32_t run(int32_t x) const { return F(x); } }; struct V { int32_t run; };
int main() { V v{2}; if (v.run < 3) { std::println("lt"); } if (bool b = v.run < 3; b) { std::println("lt2"); } for (int32_t i = 0; i < v.run; i++) { std::println("{}", i > 0); } bool c = v.run < 3 && 4 > (2); std::println("{}", c); }

//--- val-member-below.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> int32_t count(T) { return 1; } class C { public: C(int32_t n) : count{n} {} bool less(int32_t y) const { return count < y && y > (3); } private: int32_t count; };
int main() { C c{1}; std::println("{}", c.less(4)); }

//--- val-address-of-member.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct P { int32_t x; int32_t y; std::array<int32_t, 2> a; };
template<P p> struct S { static constexpr const int32_t* q = &p.y; static constexpr const int32_t* r = &p.a[1]; static constexpr const P* w = &p; static const int32_t* other() { return &p.y; } };
constexpr P k{1, 2, std::array<int32_t, 2>{3, 4}};
int main() { std::println("{} {} {} {} {}", *S<k>::q, *S<k>::r, S<k>::w->x, S<k>::other() == S<k>::q, S<k>::r - S<k>::q); static_assert(*S<k>::q == 2 && S<k>::w == S<k>::w); }

//--- val-param-object-as-arg.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct P { int32_t x; int32_t y; }; template<const P* q> int32_t f() { return q->y; } template<const int32_t* q> int32_t g() { return *q; }
template<P p> int32_t both() { return f<&p>() * 10 + g<&p.x>(); }
int main() { std::println("{} {}", both<P{1, 2}>(), both<P{3, 4}>()); }

//--- val-this-pointer.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct P { int32_t x; constexpr const P* self() const { return this; } }; template<P p> bool f() { return p.self() == &p; }
int main() { std::println("{}", f<P{1}>());  }

//--- val-this-static-assert.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct P { int32_t x; constexpr const P* self() const { return this; } }; template<P p> struct S { static_assert(p.self() == &p); static_assert(p.x == 1); };
int main() { S<P{1}> s; return 0; }

//--- val-base-pointer.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct B { int32_t b; }; struct D : B { int32_t d; }; template<D x> const B* base() { return &x; } template<D x> constexpr const B& ref = x;
constexpr D k{B{1}, 2};
int main() { std::println("{} {}", base<k>()->b, ref<k>.b); }

//--- val-floating-member.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct P { float f; double d; bool b; char c; }; template<P p> void show() { std::println("{} {} {} {}", p.f, p.d, p.b, p.c); }
int main() { show<P{1.5f, -0.0, true, 'q'}>(); }

//--- val-recursive-pointer.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct Node { const Node* next; int32_t v; }; constexpr Node a{nullptr, 1}; constexpr Node b{&a, 2};
template<Node n> int32_t sum() { int32_t s = n.v; for (const Node* p = n.next; p != nullptr; p = p->next) { s += p->v; } return s; }
int main() { std::println("{}", sum<Node{&b, 3}>()); }

//--- val-lambda-class.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename F, F f> int32_t call() { return f(3); }
int main() { constexpr auto l = [](int32_t x) { return x * 5; }; std::println("{}", call<decltype(l), l>()); }

//--- val-empty-class.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct Less { constexpr bool operator()(int32_t a, int32_t b) const { return a < b; } }; template<auto C> bool f(int32_t a, int32_t b) { return C(a, b); }
int main() { std::println("{} {}", f<Less{}>(1, 2), f<Less{}>(2, 1)); }

//--- val-optional.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<auto V> int32_t f() { return V.first; }
int main() { std::println("{}", f<std::pair<int32_t, char>{4, 'x'}>()); }

//--- val-lambda-capture-value.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<auto F> int32_t call() { return F(); }
int main() { constexpr int32_t n = 4; constexpr auto l = [n] { return n; }; std::println("{}", call<l>()); }

//--- val-type-names-value.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<size_t N> struct Text { std::array<char, N> c; }; template<size_t N, Text<N> T> char last() { return T.c[N - 1]; } template<size_t N, std::array<int32_t, N> A> struct Sum { static constexpr int32_t v = A[0] + A[N - 1]; };
int main() { constexpr std::array<int32_t, 3> k{1, 2, 3}; std::println("{} {}", last<2, Text<2>{std::array<char, 2>{'a', 'b'}}>(), Sum<3, k>::v); }

//--- val-type-names-value-deduced.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<size_t N> struct Text { std::array<char, N> c; }; template<size_t N, Text<N> T> struct Tag { }; template<size_t N, Text<N> T> size_t len(Tag<N, T>) { return N + T.c.size(); }
int main() { Tag<2, Text<2>{std::array<char, 2>{'a', 'b'}}> t; std::println("{}", len(t)); }

//--- val-auto-as-text.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<size_t N> struct Text { std::array<char, N> c; }; template<auto T> size_t len() { return T.c.size(); }
int main() { std::println("{}", len<Text<2>{std::array<char, 2>{'a', 'b'}}>()); }

//--- val-deduced-class.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<size_t N> struct Text { std::array<char, N> c; }; template<Text T> size_t len() { return T.c.size(); }
int main() { std::println("{}", len<Text<2>{std::array<char, 2>{'a', 'b'}}>()); }

//--- val-concept-auto-pack.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> concept Small = sizeof(T) <= 4; template<Small auto... Vs> size_t n() { return sizeof...(Vs); }
int main() { std::println("{}", n<1, 'a'>()); }

//--- val-concept-auto-pack-no.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T> concept Small = sizeof(T) <= 4; template<Small auto... Vs> size_t n() { return sizeof...(Vs); }
int main() { return n<1, int64_t{1}>() == 2 ? 0 : 1; }

//--- val-args-cast.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<int32_t N> int32_t f() { return N; } struct W { template<int32_t N> int32_t g() const { return N; } };
int main() { W w; constexpr int64_t k = 5; std::println("{} {} {}", f<static_cast<int32_t>(k)>(), w.g<static_cast<int32_t>(k) + 1>(), w.g<std::bit_cast<int32_t>(1.0f) + 1>()); }

//--- val-overload-by-param-type.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<int32_t N> int32_t f() { return 1; } template<char N> int32_t f() { return 2; }
int main() { std::println("{} {}", f<3>(), f<'c'>()); }

//--- val-overload-auto-ambiguous.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<int32_t N> int32_t f() { return 1; } template<auto N> int32_t f() { return 2; }
int main() { std::println("{} {}", f<'c'>(), f<3>()); }

//--- val-auto-type-tells-apart.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<auto V> int32_t next() { static int32_t n = 0; return ++n; } template<auto V> struct C { };
int main() { next<3>(); next<3>(); std::println("{} {}", next<3>(), next<int64_t{3}>()); static_assert(!std::is_same_v<C<3>, C<int64_t{3}>>); static_assert(!std::is_same_v<C<true>, C<1>>); }

//--- val-class-type-tells-apart.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct P { int32_t x; }; struct Q { int32_t x; }; template<auto V> int32_t next() { static int32_t n = 0; return ++n; }
int main() { next<P{1}>(); std::println("{} {}", next<P{1}>(), next<Q{1}>()); }

//--- val-same-declared-twice.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<int32_t N> int32_t f() { return 1; } template<int32_t M> int32_t f() { return 2; }
int main() { return 0; }

//--- val-local-class.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<auto V> int32_t f() { return V.x; }
int main() { struct L { int32_t x; }; std::println("{}", f<L{4}>()); }

//--- val-in-member-of-class-template.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<typename T, T V> struct Outer { template<T W> static auto both() { return V + W; } struct Inner { static T get() { return V; } }; };
int main() { std::println("{} {} {}", Outer<double, 1.5>::both<2.0>(), Outer<int32_t, 1>::both<2>(), Outer<double, 0.25>::Inner::get()); }

//--- val-overload-by-value-type.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct P { int32_t x; }; template<P p> int32_t f() { return p.x; } template<char C> int32_t f() { return 2; } template<double D> int32_t f() { return 3; } template<typename T> int32_t f() { return 4; }
int main() { std::println("{} {} {} {}", f<P{1}>(), f<'c'>(), f<1.5>(), f<P>()); }

//--- val-overload-none-fits.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct P { int32_t x; }; template<P p> int32_t f() { return p.x; } template<char C> int32_t f() { return 2; }
int main() { return f<nullptr>(); }

//--- val-overload-undeclared.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<int32_t N> int32_t f() { return 1; } template<char C> int32_t f() { return 2; }
int main() { return f<nope>(); }

//--- val-overload-not-constant.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template<int32_t N> int32_t f() { return 1; } template<char C> int32_t f() { return 2; }
int main() { int32_t n = 1; return f<n>(); }
