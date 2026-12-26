// The C++ twins of test/audit/class-compare.kn, for utils/audit.py --cxx.

//--- cmp-basic.cpp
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
enum class Color : uint8_t { red, green, blue };
struct P { int32_t x; int32_t y; auto operator<=>(const P&) const = default; };
struct Q { bool a; char c; Color k; const int32_t* p; std::string s; bool operator==(const Q&) const = default; };
struct D { int32_t i; double d; auto operator<=>(const D&) const = default; };
struct E { bool operator==(const E&) const = default; };
struct F { std::strong_ordering operator<=>(const F&) const = default; };
struct B { bool b; int32_t n; auto operator<=>(const B&) const = default; };
constexpr P c1{1, 2};
constexpr P c2{1, 3};
static_assert(c1 == c1 && c1 != c2 && c1 < c2 && c2 >= c1);
int main() {
    P a{1, 2}; P b{1, 3}; P c{2, 0};
    std::println("{} {} {} {} {}", a == b, a < b, b < c, a <= a, c > a);
    int32_t n = 1;
    Q q1{true, 'x', Color::red, &n, std::string{"hi"}}; Q q2 = q1;
    std::println("{}", q1 == q2); q2.s += "!"; std::println("{} {}", q1 == q2, q1 != q2);
    D d1{1, 2.0}; D d2{1, 0.0 / 0.0};
    std::println("{} {} {} {}", d1 < d2, d1 > d2, d1 == d2, d2 == d2);
    static_assert(std::is_same_v<decltype(d1 <=> d2), std::partial_ordering>);
    static_assert(std::is_same_v<decltype(a <=> b), std::strong_ordering>);
    E e1{}; E e2{}; F f1{}; F f2{};
    std::println("{} {} {} {}", e1 == e2, f1 == f2, f1 < f2, f1 <= f2);
    B b1{false, 9}; B b2{true, 1};
    std::println("{} {}", b1 < b2, b1 == b2);
    return 0;
}

//--- cmp-library.cpp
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
int main() {
    std::vector<int32_t> a{{1, 2}}; std::vector<int32_t> b{{1, 2, 0}}; std::vector<int32_t> c{{1, 3}};
    std::println("{} {} {} {}", a < b, b < c, c > a, a <= a);
    std::optional<int32_t> n; std::optional<int32_t> one = 1; std::optional<int32_t> two = 2;
    std::println("{} {} {} {}", n < one, one < two, n >= n, two < n);
    std::array<double, 2> x = {1.0, 2.0}; std::array<double, 2> y = {1.0, 3.0};
    std::println("{} {}", x < y, x > y);
    static_assert(std::is_same_v<decltype(x <=> y), std::partial_ordering>);
    std::vector<std::vector<bool>> d; std::println("{}", d == d);
    return 0;
}

//--- cmp-sort.cpp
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
namespace std { template <typename R> void sort(R& r) { std::ranges::sort(r); } }
struct V { int32_t major; int32_t minor; std::string tag; auto operator<=>(const V&) const = default; };
int main() {
    std::vector<V> v{{V{2, 0, "b"}, V{1, 9, "z"}, V{2, 0, "a"}}};
    std::sort(v);
    for (const V& x : v) { std::println("{}.{}{}", x.major, x.minor, x.tag); }
    return 0;
}

//--- cmp-written-auto.cpp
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
struct P { double x; auto operator<=>(const P& o) const { return x <=> o.x; } auto operator==(const P& o) const { return x == o.x; } };
int main() { std::println("{} {}", P{1.0} < P{2.0}, P{1.0} != P{2.0}); return 0; }

//--- cmp-written-auto-wrong.cpp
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
struct P { int32_t x; auto operator<=>(const P& o) const { return x - o.x; } };
struct Q { int32_t x; auto operator==(const Q& o) const { return x; } };
int main() { return 0; }

//--- def1-access.cpp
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
class A { public: A(int32_t n) : n_{n} {} bool operator==(const A&) const = default; private: int32_t n_; };
int main() { return A{1} == A{1} ? 0 : 1; }

//--- def1-auto-parameter.cpp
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
struct O { int32_t n; bool operator==(const auto&) const = default; };
int main() { return 0; }

//--- def1-by-name.cpp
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
struct P { int32_t x; auto operator<=>(const P&) const = default; };
int main() {
    P a{1}; P b{2};
    std::println("{} {} {}", a.operator==(b), a.operator<=>(b) == std::strong_ordering::less, (a <=> b) == std::strong_ordering::less);
    return 0;
}

//--- def1-by-value-member.cpp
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
struct F { int32_t n; bool operator==(F) const = default; };
int main() { return 0; }

//--- def1-forms.cpp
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
struct P { int32_t x; int32_t y; friend bool operator==(const P&, const P&) = default; friend auto operator<=>(const P&, const P&) = default; };
struct V { int32_t x; friend bool operator==(V, V) = default; };
struct W { int32_t x; friend auto operator<=>(W, W) = default; };
struct X { int32_t x; bool operator==(this const X&, const X&) = default; };
struct Y { int32_t x; bool operator==(this Y, Y) = default; };
int main() {
    std::println("{} {}", P{1, 2} == P{1, 2}, P{1, 2} < P{1, 1});
    std::println("{} {} {}", V{1} == V{1}, W{1} == W{2}, W{1} < W{2});
    std::println("{} {}", X{1} == X{1}, Y{1} != Y{2});
    return 0;
}

//--- def1-friend-later.cpp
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
struct T { int32_t n; friend bool operator==(const T&, const T&); };
bool operator==(const T&, const T&) = default;
int main() { return 0; }

//--- def1-lref.cpp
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
struct A { int32_t n; bool operator==(const A&) const & = default; };
int main() { return A{1} == A{1} ? 0 : 1; }

//--- def1-member-and-friend.cpp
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
struct P { int32_t x; bool operator==(const P&) const = default; friend bool operator==(const P&, const P&) = default; };
int main() { return 0; }

//--- def1-member-and-friend-used.cpp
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
struct P { int32_t x; bool operator==(const P&) const = default; friend bool operator==(const P&, const P&) = default; };
int main() { return P{1} == P{1} ? 0 : 1; }

//--- def1-member-template.cpp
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
struct N { int32_t n; template <typename T> bool operator==(const T&) const = default; };
int main() { return 0; }

//--- def1-mixed-parameters.cpp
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
struct M { int32_t n; friend bool operator==(const M&, M) = default; };
int main() { return 0; }

//--- def1-nodiscard.cpp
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
struct P { int32_t x; [[nodiscard]] bool operator==(const P&) const = default; };
int main() { P{1} == P{1}; return 0; }

//--- def1-nonconst-ref.cpp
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
struct A { int32_t n; bool operator==(A&) const = default; };
int main() { return 0; }

//--- def1-not-const.cpp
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
struct G { int32_t n; bool operator==(const G&) = default; };
int main() { return 0; }

//--- def1-not-in-a-class.cpp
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
struct T { int32_t n; };
bool operator==(const T&, const T&) = default;
int main() { return 0; }

//--- def1-of-another-class.cpp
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
struct J { int32_t n; };
struct L { int32_t n; bool operator==(const J&) const = default; };
int main() { return 0; }

//--- def1-one-parameter-too-many.cpp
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
struct T { int32_t n; bool operator==(const T&, const T&) const = default; };
int main() { return 0; }

//--- def1-other-class.cpp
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
struct A { int32_t n; };
struct B { int32_t n; friend bool operator==(const A&, const A&) = default; };
int main() { return 0; }

//--- def1-other-op.cpp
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
struct A { int32_t n; bool operator+(const A&) const = default; };
int main() { return 0; }

//--- def1-private-operator.cpp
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
class M { public: M(int32_t n) : n_{n} {} private: int32_t n_; bool operator==(const M&) const = default; };
struct P { M m; bool operator==(const P&) const = default; };
int main() { return 0; }

//--- def1-private-operator-friend.cpp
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
class M { public: M(int32_t n) : n_{n} {} private: int32_t n_; bool operator==(const M&) const = default; friend struct Q; };
struct Q { M m; bool operator==(const Q&) const = default; };
int main() { return Q{M{1}} == Q{M{1}} ? 0 : 1; }

//--- def1-requires.cpp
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
template <typename T> struct Box { T v; bool operator==(const Box&) const requires std::equality_comparable<T> = default; };
struct No { int32_t n; };
int main() { std::println("{} {}", Box<int32_t>{1} == Box<int32_t>{2}, std::equality_comparable<Box<No>>); return 0; }

//--- def1-rvalue-qualified.cpp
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
struct H { int32_t n; bool operator==(const H&) const && = default; };
int main() { return 0; }

//--- def1-second-decl.cpp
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
struct A { int32_t n; bool operator==(const A&) const; };
bool A::operator==(const A&) const = default;
int main() { return A{1} == A{1} ? 0 : 1; }

//--- def1-secondary.cpp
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
struct A { int32_t n; bool operator==(const A&) const = default; bool operator!=(const A&) const = default; };
struct B { int32_t n; auto operator<=>(const B&) const = default; bool operator<(const B&) const = default; };
int main() { return 0; }

//--- def1-static.cpp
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
struct A { int32_t n; static bool operator==(const A&, const A&) = default; };
int main() { return 0; }

//--- def1-two-classes.cpp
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
struct A { int32_t n; };
struct B { int32_t n; friend bool operator==(const A&, const B&) = default; };
int main() { return 0; }

//--- def1-unnamed-friend-named.cpp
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
struct A { int32_t n; friend auto operator<=>(const A& a, const A& b) = default; };
int main() { return A{1} < A{2} ? 0 : 1; }

//--- def1-used-in-class.cpp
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
struct P { int32_t x; bool operator==(const P&) const = default; bool same(const P& o) const { return *this == o; } };
struct Q { static constexpr bool same = true; int32_t x; auto operator<=>(const Q&) const = default; decltype(Q{1} == Q{2}) f() const { return true; } };
int main() { return P{1}.same(P{1}) && Q{1}.f() ? 0 : 1; }

//--- def1-virtual.cpp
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
struct B { int32_t n; B(int32_t n) : n{n} {} virtual bool operator==(const B&) const = default; };
struct D : B { int32_t m; D(int32_t n, int32_t m) : B{n}, m{m} {} bool operator==(const B& o) const override { return false; } };
int main() {
    B a{1}; B b{1}; D d{1, 2}; const B& r = d;
    std::println("{} {} {}", a == b, a == r, r == a);
    return 0;
}

//--- def2-anonymous-union.cpp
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
struct C { union { int32_t i; float f; }; bool operator==(const C&) const = default; };
int main() { return 0; }

//--- def2-ref-template.cpp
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
template <typename T> struct R { T r; bool operator==(const R&) const = default; };
int main() { int32_t n = 1; R<int32_t&> a{n}; std::println("{}", a.r); return 0; }

//--- def2-ref-template-use.cpp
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
template <typename T> struct R { T r; bool operator==(const R&) const = default; };
int main() { int32_t n = 1; R<int32_t&> a{n}; return a == a ? 0 : 1; }

//--- def2-reference.cpp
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
struct B { int32_t& r; bool operator==(const B&) const = default; };
int main() { return 0; }

//--- def2-template-members-decide.cpp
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
template <typename T> struct Box { T v; bool operator==(const Box&) const = default; auto operator<=>(const Box&) const = default; };
struct No { int32_t n; };
template <typename T> concept Eq = requires(const T& a, const T& b) { a == b; };
template <typename T> concept Lt = requires(const T& a, const T& b) { a < b; };
struct OnlyEq { int32_t n; bool operator==(const OnlyEq&) const = default; };
static_assert(Eq<Box<int32_t>> && Lt<Box<int32_t>>);
static_assert(!Eq<Box<No>> && !Lt<Box<No>>);
static_assert(Eq<Box<OnlyEq>> && !Lt<Box<OnlyEq>>);
static_assert(Eq<Box<Box<double>>>);
int main() {
    std::println("{} {}", Box<int32_t>{1} == Box<int32_t>{1}, Box<double>{1.0} < Box<double>{2.0});
    Box<No> n{No{1}};
    return n.v.n - 1;
}

//--- def2-union.cpp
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
union U { int32_t i; float f; bool operator==(const U&) const = default; };
int main() { return 0; }

//--- def4-consteval.cpp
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
struct P { int32_t x; consteval bool operator==(const P&) const = default; };
constexpr P a{1}; constexpr P b{2};
int main() { bool e = a == b; std::println("{}", e); P c{3}; return 0; }

//--- def4-consteval-member.cpp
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
struct M { int32_t x; consteval bool operator==(const M&) const = default; };
struct P { M m; bool operator==(const P&) const = default; };
int main() { return 0; }

//--- def4-consteval-run.cpp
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
struct P { int32_t x; consteval bool operator==(const P&) const = default; };
int main() { P c{3}; P d{4}; bool e = c == d; return 0; }

//--- def4-constexpr.cpp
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
struct M { int32_t n; bool operator==(const M& o) const { return n == o.n; } };
struct P { M m; bool operator==(const P&) const = default; };
int main() { return P{M{1}} == P{M{1}} ? 0 : 1; }

//--- def4-constexpr-loop.cpp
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
struct P { int32_t x; int32_t y; auto operator<=>(const P&) const = default; };
constexpr int32_t best() { P top{0, 0}; for (int32_t i = 0; i < 5; i += 1) { P p{i % 3, i}; if (p > top) { top = p; } } return top.y; }
static_assert(best() == 2);
int main() { return 0; }

//--- def4-not-constant.cpp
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
struct M { int32_t n; bool operator==(const M& o) const { return n == o.n; } };
struct P { M m; bool operator==(const P&) const = default; };
static_assert(P{M{1}} == P{M{1}});
int main() { return 0; }

//--- def5-implied-by-each.cpp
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
struct A { int32_t n; auto operator<=>(const A&) const = default; friend auto operator<=>(const A&, const A&) = default; };
int main() { return A{1} == A{1} ? 0 : 1; }

//--- def5-implied-consteval.cpp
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
struct P { int32_t x; consteval auto operator<=>(const P&) const = default; };
int main() { static_assert(P{1} == P{1}); P a{1}; return a == a ? 0 : 1; }

//--- def5-implied-equal-first.cpp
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
struct S { int32_t n; std::string s; auto operator<=>(const S&) const = default; };
int main() { S a{1, "abc"}; S b{1, "abd"}; std::println("{} {} {} {} {}", a == b, a != b, a < b, a > b, a <= b); return 0; }

//--- def5-implied-friend.cpp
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
struct P { int32_t x; friend auto operator<=>(const P&, const P&) = default; };
struct W { P p; W(int32_t n) : p{n} {} operator P() const { return p; } };
int main() { std::println("{} {}", P{1} == P{1}, W{1} == P{1}); return 0; }

//--- def5-implied-in-template.cpp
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
template <typename T> struct B { T x; auto operator<=>(const B&) const = default; };
struct M { int32_t n; std::strong_ordering operator<=>(const M& o) const { return n <=> o.n; } };
template <typename T> concept Eq = requires(const T& a) { a == a; };
template <typename T> concept Lt = requires(const T& a) { a < a; };
int main() { std::println("{} {} {} {}", Eq<B<int32_t>>, Lt<B<int32_t>>, Eq<B<M>>, Lt<B<M>>); return 0; }

//--- def5-implied-nodiscard.cpp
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
struct P { int32_t x; [[nodiscard]] auto operator<=>(const P&) const = default; };
int main() { P a{1}; std::println("{}", a <= a); return 0; }

//--- def5-implied-private.cpp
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
class M { public: int32_t n = 0; private: auto operator<=>(const M&) const = default; };
int main() { M a{}; bool b = a == a; return 0; }

//--- def5-implied-requires.cpp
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
template <typename T> struct B { T x; std::strong_ordering operator<=>(const B&) const requires (sizeof(T) > 1) = default; };
template <typename T> concept Eq = requires(T a) { a == a; };
int main() { std::println("{} {}", Eq<B<int32_t>>, Eq<B<char>>); return 0; }

//--- def5-implied-template-eq.cpp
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
struct P { int32_t x; auto operator<=>(const P&) const = default; template <typename T> bool operator==(const T&) const { return true; } };
int main() { std::println("{}", P{1} == P{2}); return 0; }

//--- def5-implied-virtual.cpp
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
struct B { int32_t n; B(int32_t n) : n{n} {} virtual std::strong_ordering operator<=>(const B&) const = default; };
struct D : B { D(int32_t n) : B{n} {} bool operator==(const B& o) const override { return false; } };
int main() { B a{1}; D d{1}; const B& r = d; std::println("{} {} {}", a == a, r == a, r < a); return 0; }

//--- def5-implied-without-eq.cpp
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
struct M { int32_t n; std::strong_ordering operator<=>(const M& o) const { return n <=> o.n; } };
struct A { M m; auto operator<=>(const A&) const = default; };
int main() {
    A a{M{1}}; A b{M{2}};
    std::println("{}", a < b);
    bool e = a == b;
    return 0;
}

//--- def5-implied-without-eq-unused.cpp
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
struct M { int32_t n; std::strong_ordering operator<=>(const M& o) const { return n <=> o.n; } };
struct A { M m; auto operator<=>(const A&) const = default; };
int main() {
    std::println("{}", A{M{1}} < A{M{2}});
    return 0;
}

//--- def5-inherited-eq.cpp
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
struct B { int32_t b = 0; bool operator==(const B&) const { return true; } std::strong_ordering operator<=>(const B&) const { return std::strong_ordering::equal; } };
struct P : B { int32_t x; P(int32_t x) : x{x} {} auto operator<=>(const P&) const = default; };
int main() { std::println("{} {}", P{1} == P{2}, P{1} == P{1}); return 0; }

//--- def5-no-implied.cpp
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
struct P { int32_t x; std::strong_ordering operator<=>(const P& o) const { return x <=> o.x; } };
int main() { return P{1} == P{1} ? 0 : 1; }

//--- def5-own-eq.cpp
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
struct P { int32_t x; bool operator==(const P& o) const { return true; } auto operator<=>(const P&) const = default; };
int main() { std::println("{} {}", P{1} == P{2}, P{1} <= P{2}); return 0; }

//--- def5-own-eq-of-another-type.cpp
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
struct P { int32_t x; bool operator==(int32_t o) const { return x == o; } auto operator<=>(const P&) const = default; };
int main() { bool b = P{1} == P{2}; return 0; }

//--- def6-ambiguous-operator.cpp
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
struct M { int32_t n; bool operator==(const M& o) const { return true; } friend bool operator==(const M& a, const M& b) { return true; } };
struct Q { M p; bool operator==(const Q&) const = default; };
int main() { return 0; }

//--- def6-array.cpp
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
struct P { std::array<std::array<int32_t, 2>, 2> a; auto operator<=>(const P&) const = default; };
int main() { P x{}; P y{}; y.a[1][1] = 1; std::println("{} {}", x < y, x == y); return 0; }

//--- def6-base-without-eq.cpp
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
struct Empty {};
struct P : Empty { int32_t n = 0; bool operator==(const P&) const = default; };
int main() { return 0; }

//--- def6-bases-first.cpp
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
struct A { int32_t a; bool operator==(const A&) const = default; auto operator<=>(const A&) const = default; };
struct B { int32_t b; auto operator<=>(const B&) const = default; };
struct C : A, B { int32_t c; C(int32_t x, int32_t y, int32_t z) : A{x}, B{y}, c{z} {} auto operator<=>(const C&) const = default; };
struct VB { int32_t v = 0; auto operator<=>(const VB&) const = default; };
struct L : virtual VB { int32_t l = 0; auto operator<=>(const L&) const = default; };
int main() {
    std::println("{} {} {}", C{1, 2, 3} < C{1, 2, 4}, C{1, 3, 3} < C{1, 2, 4}, C{1, 2, 3} == C{1, 2, 3});
    L l1{}; L l2{}; l2.v = 4;
    std::println("{} {}", l1 == l2, l1 < l2);
    return 0;
}

//--- def6-conversion.cpp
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
struct M { int32_t n; operator int32_t() const { return n; } };
struct P { M m; bool operator==(const P&) const = default; };
int main() { return 0; }

//--- def6-deleted-operator.cpp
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
struct P { int32_t x; bool operator==(const P&) const = delete; };
struct Q { P p; bool operator==(const Q&) const = default; };
int main() { return 0; }

//--- def6-enum-members.cpp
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
enum class C : int8_t { a = -1, b = 0 };
struct S { C c; auto operator<=>(const S&) const = default; };
int main() { std::println("{} {}", S{C::a} < S{C::b}, S{C::a} == S{C::a}); return 0; }

//--- def6-implicit-param.cpp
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
struct M { int32_t n; M(int32_t n) : n{n} {} };
bool operator==(M a, M b) { return a.n == b.n; }
struct P { M m; bool operator==(const P&) const = default; };
int main() { return P{M{1}} == P{M{1}} ? 0 : 1; }

//--- def6-inherited-op.cpp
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
struct B { int32_t b = 0; bool operator==(const B&) const = default; };
struct D : B { int32_t d = 0; };
struct P { D d; bool operator==(const P&) const = default; };
int main() { P x{}; P y{}; y.d.d = 7; std::println("{}", x == y); y.d.b = 1; std::println("{}", x == y); return 0; }

//--- def6-member-without-eq.cpp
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
struct No { int32_t n; };
struct A { No n; bool operator==(const A&) const = default; };
int main() { return 0; }

//--- def6-mutable-const-members.cpp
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
struct P { mutable int32_t m; const int32_t c; bool operator==(const P&) const = default; };
int main() { return P{1, 2} == P{1, 2} ? 0 : 1; }

//--- def6-nested-and-local.cpp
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
template <typename T> struct Out { struct In { T v; auto operator<=>(const In&) const = default; }; In i; bool operator==(const Out&) const = default; };
int main() {
    struct L { int32_t a; std::string s; auto operator<=>(const L&) const = default; };
    std::println("{} {}", L{1, "a"} < L{1, "b"}, L{1, "a"} == L{1, "a"});
    Out<int32_t> x{Out<int32_t>::In{3}}; std::println("{}", x == x);
    return 0;
}

//--- def6-no-unique-address.cpp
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
struct S { [[no_unique_address]] E e; int32_t n; bool operator==(const S&) const = default; };
int main() { std::println("{} {}", S{E{}, 1} == S{E{}, 1}, S{E{}, 1} == S{E{}, 2}); return 0; }

//--- def6-nullptr-function-pointer.cpp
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
using Fn = void(*)();
struct Q { decltype(nullptr) p; Fn f; bool operator==(const Q&) const = default; };
int main() { return Q{nullptr, nullptr} == Q{nullptr, nullptr} ? 0 : 1; }

//--- def6-one-instance-each.cpp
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
template <typename T> struct B { T x; int32_t y; friend bool operator==(const B&, const B&) = default; };
int main() { std::println("{} {}", B<int32_t>{1, 2} == B<int32_t>{1, 2}, B<bool>{true, 2} == B<bool>{false, 2}); return 0; }

//--- def6-operator-not-const.cpp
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
struct M { int32_t n; bool operator==(const M& o) { return n == o.n; } };
struct P { M m; bool operator==(const P&) const = default; };
int main() { return 0; }

//--- def6-order.cpp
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
struct T { int32_t n; bool operator==(const T& o) const { std::println("eq {}", n); return n == o.n; }
  std::strong_ordering operator<=>(const T& o) const { std::println("cmp {}", n); return n <=> o.n; } };
struct S { T a; T b; T c; bool operator==(const S&) const = default; auto operator<=>(const S&) const = default; };
int main() {
    S x{T{1}, T{2}, T{3}}; S y{T{1}, T{5}, T{3}};
    std::println("{}", x == y); std::println("{}", x < y); std::println("{}", x == x);
    return 0;
}

//--- def6-pointer-member.cpp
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
struct L { int32_t x; const L* next; auto operator<=>(const L&) const = default; };
int main() { L a{1, nullptr}; L b{1, &a}; std::println("{} {}", a == b, a < b); return 0; }

//--- def6-static.cpp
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
struct P { static inline constinit int32_t s = 0; int32_t n; bool operator==(const P&) const = default; };
int main() { return P{1} == P{1} ? 0 : 1; }

//--- def6-std-members.cpp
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
struct S { std::vector<int32_t> v; std::optional<int32_t> o; std::array<int32_t, 3> a; std::pair<int32_t, char> p; std::string s; std::string_view w; bool operator==(const S&) const = default; };
int main() {
    S a{std::vector<int32_t>{{1, 2}}, 3, std::array<int32_t, 3>{1, 2, 3}, std::pair<int32_t, char>{1, 'c'}, "s", "w"}; S b = a;
    bool same = a == b; b.a[2] = 0; std::println("{} {}", same, a == b); return 0;
}

//--- def6-std-ordered.cpp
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
struct S { std::vector<int32_t> v; std::optional<int32_t> o; std::array<int32_t, 3> a; auto operator<=>(const S&) const = default; };
int main() {
    S a{std::vector<int32_t>{{1, 2}}, 3, std::array<int32_t, 3>{1, 2, 3}}; S b = a; b.a[2] = 0;
    std::println("{} {}", a < b, a > b); b = a; b.o = std::optional<int32_t>{}; std::println("{} {}", a < b, a > b);
    b = a; b.v.push_back(0); std::println("{} {} {}", a < b, a > b, a == b); return 0;
}

//--- def6-tree.cpp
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
struct Node { int32_t n; std::vector<Node> kids; bool operator==(const Node&) const = default; };
int main() {
    Node a{1, std::vector<Node>{}}; a.kids.push_back(Node{2, std::vector<Node>{}}); Node b = a;
    std::println("{}", a == b); b.kids[0].n = 3; std::println("{}", a == b);
    return 0;
}

//--- eq1-return-int.cpp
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
struct I { int32_t n; int32_t operator==(const I&) const = default; };
int main() { return 0; }

//--- eq3-temporaries.cpp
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
struct Loud { int32_t n; Loud(int32_t n) : n{n} {} Loud(const Loud& o) : n{o.n} { std::println("copy {}", n); } ~Loud() { std::println("gone {}", n); }
  friend bool operator==(Loud a, Loud b) { return a.n == b.n; }
  friend std::strong_ordering operator<=>(Loud a, Loud b) { return a.n <=> b.n; } };
struct S { Loud a; Loud b; bool operator==(const S&) const = default; auto operator<=>(const S&) const = default; };
int main() {
    S x{Loud{1}, Loud{2}}; S y{Loud{1}, Loud{5}};
    std::println("{}", x == y); std::println("{}", x < y);
    return 0;
}

//--- ss-bool.cpp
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
int main() { bool a = false; bool b = true; std::println("{} {}", (a <=> b) == std::strong_ordering::less, (b <=> a) == std::strong_ordering::greater); return 0; }

//--- ss-bool-less.cpp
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
int main() { bool a = false; bool b = true; return a < b ? 1 : 0; }

//--- ss-deep.cpp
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
template <typename T> struct Pair { T a; T b; auto operator<=>(const Pair&) const = default; };
int main() { Pair<Pair<double>> x{Pair<double>{1.0, 2.0}, Pair<double>{3.0, 4.0}}; std::println("{} {}", x == x, x < x); static_assert(std::is_same_v<decltype(x <=> x), std::partial_ordering>); return 0; }

//--- ss-explicit-spec.cpp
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
template <typename T> struct Box { T v; auto operator<=>(const Box&) const = default; };
template <> struct Box<bool> { int32_t v; bool operator==(const Box&) const = default; };
int main() { std::println("{} {}", Box<bool>{1} == Box<bool>{1}, Box<char>{'a'} < Box<char>{'b'}); return 0; }

//--- ss-lambda-member.cpp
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
template <typename F> struct P { F f; bool operator==(const P&) const = default; };
template <typename T> concept Eq = requires(T a) { a == a; };
int main() { auto f = [](int32_t n) { return n; }; P<decltype(f)> p{f}; std::println("{} {}", Eq<P<decltype(f)>>, p.f(1)); return 0; }

//--- ss-map-key.cpp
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
struct K { int32_t a; std::string b; bool operator==(const K&) const = default; };
int main() { std::vector<K> v{{K{1, "x"}, K{2, "y"}}}; std::println("{}", v == v); return 0; }

//--- ss-negzero.cpp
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
struct P { double f; auto operator<=>(const P&) const = default; };
int main() { std::println("{} {}", P{0.0} == P{-0.0}, P{0.0} < P{-0.0}); return 0; }

//--- ss-no-std.cpp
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
struct P { int32_t n; int32_t m; bool operator==(const P&) const = default; };
int main() { return P{1, 2} == P{1, 2} ? 0 : 1; }

//--- ss-noreturn-type.cpp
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
struct P { int32_t n; auto operator==(const P&) const = default; };
int main() { return 0; }

//--- ss-override.cpp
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
struct B { int32_t b = 0; virtual bool operator==(const B&) const { return true; } };
struct D : B { bool operator==(const B&) const override = default; };
int main() { return 0; }

//--- ss-partial-member.cpp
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
struct P { float f; int32_t n; auto operator<=>(const P&) const = default; };
int main() { P nan{0.0f / 0.0f, 1}; P one{1.0f, 1}; std::println("{} {} {} {}", nan < one, nan >= one, one <= one, nan == nan); return 0; }

//--- ss-pure.cpp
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
struct B { virtual bool operator==(const B&) const = 0; };
struct D : B { int32_t n = 0; bool operator==(const D&) const = default; bool operator==(const B&) const override { return false; } };
int main() { return 0; }

//--- ss-ret-auto-ref.cpp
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
struct P { int32_t n; auto& operator<=>(const P&) const = default; };
int main() { return 0; }

//--- ss-ret-bool.cpp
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
struct P { int32_t n; bool operator<=>(const P&) const = default; };
int main() { return 0; }

//--- ss-ret-const-auto.cpp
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
struct J { int32_t n; const auto operator<=>(const J&) const = default; };
int main() { return 0; }

//--- ss-ret-int.cpp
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
struct K { int32_t n; int32_t operator<=>(const K&) const = default; };
int main() { return 0; }

//--- ss-synth.cpp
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
struct M { int32_t n; bool operator==(const M&) const = default; bool less(const M& o) const { return n < o.n; } };
struct P { M m; std::strong_ordering operator<=>(const P&) const = default; };
int main() { return 0; }

//--- ss-virtual-bases.cpp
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
struct V { int32_t v = 0; auto operator<=>(const V&) const = default; };
struct A : virtual V { auto operator<=>(const A&) const = default; };
struct B : virtual V { auto operator<=>(const B&) const = default; };
struct D : A, B { int32_t d = 0; auto operator<=>(const D&) const = default; };
int main() { D x{}; D y{}; std::println("{}", x == y); y.v = 1; std::println("{} {}", x == y, x < y); return 0; }

//--- ss1-function-pointer.cpp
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
using Fn = void(*)();
struct Q { Fn f; auto operator<=>(const Q&) const = default; };
int main() { return 0; }

//--- ss1-member-without-order.cpp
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
struct No { int32_t n; };
struct E { No n; auto operator<=>(const E&) const = default; };
int main() { return 0; }

//--- ss1-strong-of-double.cpp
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
struct D { double d; std::strong_ordering operator<=>(const D&) const = default; };
int main() { return 0; }

//--- ss2-partial-of-strong.cpp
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
struct D { int32_t i; std::partial_ordering operator<=>(const D&) const = default; };
int main() { static_assert(std::is_same_v<decltype(D{1} <=> D{2}), std::partial_ordering>); std::println("{} {}", D{1} < D{2}, D{2} == D{2}); return 0; }

//--- ss2-tree-auto.cpp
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
struct Node { int32_t n; std::vector<Node> kids; auto operator<=>(const Node&) const = default; };
int main() { return 0; }

//--- ss2-tree-strong.cpp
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
struct Node { int32_t n; std::vector<Node> kids; std::strong_ordering operator<=>(const Node&) const = default; };
int main() { Node a{1, std::vector<Node>{}}; a.kids.push_back(Node{2, std::vector<Node>{}}); Node b = a; b.kids[0].n = 3;
  std::println("{} {} {}", a < b, a > b, a == b); return 0; }

//--- ss3-unordered-stops.cpp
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
struct M { int32_t n; std::partial_ordering operator<=>(const M& o) const { return std::partial_ordering::unordered; } bool operator==(const M&) const = default; };
struct Q { int32_t k; M m; int32_t z; auto operator<=>(const Q&) const = default; };
int main() { Q a{1, M{1}, 2}; std::println("{} {} {}", a < a, a <= a, a == a); return 0; }

//--- sec-not-equal.cpp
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
struct A { int32_t n; bool operator==(const A&) const = default; bool operator!=(const A&) const = default; };
int main() { return 0; }
