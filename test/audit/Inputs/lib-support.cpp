// The C++ twins of test/audit/lib-support.kn, for utils/audit.py --cxx.

//--- limits-integers.cpp
#include <array>
#include <compare>
#include <cfloat>
#include <climits>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstdio>
#include <functional>
#include <initializer_list>
#include <limits>
#include <memory>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
using std::nullptr_t;
template <typename T> void show() {
    using L = std::numeric_limits<T>;
    std::println("{} {} {} {} {} {} {}", L::is_integer, L::is_signed, L::digits, L::digits10, L::min(), L::max(), L::lowest());
}
int main() {
    show<int8_t>();
    show<int16_t>();
    show<int32_t>();
    show<int64_t>();
    show<uint8_t>();
    show<uint16_t>();
    show<uint32_t>();
    show<uint64_t>();
    show<size_t>();
    show<ptrdiff_t>();
    return 0;
}

//--- limits-floating.cpp
#include <array>
#include <compare>
#include <cfloat>
#include <climits>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstdio>
#include <functional>
#include <initializer_list>
#include <limits>
#include <memory>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
using std::nullptr_t;
template <typename T> void show() {
    using L = std::numeric_limits<T>;
    std::println("{} {} {} {}", L::digits, L::digits10, L::max_digits10, L::is_iec559);
    std::println("{} {} {} {}", L::min_exponent, L::max_exponent, L::min_exponent10, L::max_exponent10);
    std::println("{} {} {} {} {}", L::min(), L::max(), L::lowest(), L::epsilon(), L::denorm_min());
    std::println("{} {} {}", L::infinity(), L::quiet_NaN() == L::quiet_NaN(), L::round_error());
}
int main() {
    show<float>();
    show<double>();
    return 0;
}

//--- limits-not-numbers.cpp
#include <array>
#include <compare>
#include <cfloat>
#include <climits>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstdio>
#include <functional>
#include <initializer_list>
#include <limits>
#include <memory>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
using std::nullptr_t;
struct S {};
int main() {
    std::println("{}", std::numeric_limits<bool>::digits);
    std::println("{}", std::numeric_limits<S>::digits);
    std::println("{}", std::numeric_limits<char>::digits);
    return 0;
}

//--- limits-modulo.cpp
#include <array>
#include <compare>
#include <cfloat>
#include <climits>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstdio>
#include <functional>
#include <initializer_list>
#include <limits>
#include <memory>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
using std::nullptr_t;
static_assert(std::numeric_limits<uint32_t>::is_modulo && std::numeric_limits<int32_t>::is_modulo);
int main() { return 0; }

//--- limits-macros.cpp
#include <array>
#include <compare>
#include <cfloat>
#include <climits>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstdio>
#include <functional>
#include <initializer_list>
#include <limits>
#include <memory>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
using std::nullptr_t;
int main() {
    int32_t a = INT32_MAX;
    size_t b = SIZE_MAX;
    double c = DBL_EPSILON;
    return 0;
}

//--- exit-runs-atexit.cpp
#include <array>
#include <compare>
#include <cfloat>
#include <climits>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstdio>
#include <functional>
#include <initializer_list>
#include <limits>
#include <memory>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
using std::nullptr_t;
struct D {
    int32_t v;
    D(int32_t v) : v{v} {}
    ~D() { std::println("drop {}", v); }
};
void one() { std::println("one"); }
void two() { std::println("two"); }
int main() {
    static D s{1};
    D local{2};
    std::atexit(one);
    std::atexit(two);
    std::exit(3);
}

//--- srcloc-places.cpp
#include <array>
#include <compare>
#include <cfloat>
#include <climits>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstdio>
#include <functional>
#include <initializer_list>
#include <limits>
#include <memory>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
using std::nullptr_t;
struct C {
    std::source_location l;
    C(int32_t a = 0, std::source_location l = std::source_location::current()) : l{l} {}
    void show(int32_t from) const { std::println("{} {}", int32_t(l.line()) - from, l.column()); }
};
struct D { C m; C n{1}; D() : m{2} {} };
struct Agg { int32_t v = 0; std::source_location l = std::source_location::current(); };
C make() { return C{3}; }
void where(int32_t from, std::source_location l = std::source_location::current()) {
    std::println("{} {}", int32_t(l.line()) - from, l.column());
}
int main() {
    int32_t here = int32_t(std::source_location::current().line());
    where(here);
    C a; a.show(here);
    C b{}; b.show(here);
    C c{1}; c.show(here);
    C d = C{1}; d.show(here);
    C{4}.show(here);
    D e; e.m.show(here); e.n.show(here);
    Agg f{}; std::println("{} {}", int32_t(f.l.line()) - here, f.l.column());
    make().show(here);
    auto g = [&] { where(here); };
    g();
    std::source_location none{};
    std::println("{} {} [{}] [{}]", none.line(), none.column(), std::string_view(none.file_name()), std::string_view(none.function_name()));
    return 0;
}

//--- srcloc-function-name.cpp
#include <array>
#include <compare>
#include <cfloat>
#include <climits>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstdio>
#include <functional>
#include <initializer_list>
#include <limits>
#include <memory>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
using std::nullptr_t;
template <typename T> struct Box { void f() { std::println("{}", std::string_view(std::source_location::current().function_name())); } };
int main() {
    std::println("{}", std::string_view(std::source_location::current().function_name()));
    Box<int32_t> b{};
    b.f();
    return 0;
}

//--- initlist-members.cpp
#include <array>
#include <compare>
#include <cfloat>
#include <climits>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstdio>
#include <functional>
#include <initializer_list>
#include <limits>
#include <memory>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
using std::nullptr_t;
struct R {
    int32_t v;
    R(int32_t v) : v{v} {}
    ~R() { std::println("drop {}", v); }
};
int main() {
    {
        std::initializer_list<R> l = {R{1}, R{2}, R{3}};
        std::initializer_list<R> m = l;
        std::println("{} {} {}", m.size(), m.begin() == l.begin(), (m.end() - 1)->v);
    }
    std::initializer_list<int32_t> none{};
    std::println("{} {}", none.size(), none.begin() == none.end());
    static_assert(std::is_same_v<std::initializer_list<int32_t>::value_type, int32_t>);
    static_assert(std::is_same_v<std::initializer_list<int32_t>::iterator, const int32_t*>);
    static_assert(std::is_same_v<std::initializer_list<int32_t>::size_type, size_t>);
    return 0;
}

//--- cmp-named.cpp
#include <array>
#include <compare>
#include <cfloat>
#include <climits>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstdio>
#include <functional>
#include <initializer_list>
#include <limits>
#include <memory>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
using std::nullptr_t;
template <typename C> void show(C c) {
    std::println("{} {} {} {} {} {}", std::is_eq(c), std::is_neq(c), std::is_lt(c), std::is_lteq(c), std::is_gt(c), std::is_gteq(c));
}
int main() {
    double nan = std::numeric_limits<double>::quiet_NaN();
    show(1 <=> 2); show(2 <=> 2); show(3 <=> 2);
    show(1.0 <=> 2.0); show(0.0 <=> -0.0); show(3.0 <=> 2.0); show(nan <=> nan);
    std::println("{} {}", (nan <=> 1.0) == std::partial_ordering::unordered, (2.0 <=> 2.0) == std::partial_ordering::equivalent);
    return 0;
}

//--- cmp-with-zero.cpp
#include <array>
#include <compare>
#include <cfloat>
#include <climits>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstdio>
#include <functional>
#include <initializer_list>
#include <limits>
#include <memory>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
using std::nullptr_t;
int main() {
    bool a = (1 <=> 2) < 0;
    std::partial_ordering p = 1 <=> 2;
    return 0;
}

//--- cmp-weak.cpp
#include <array>
#include <compare>
#include <cfloat>
#include <climits>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstdio>
#include <functional>
#include <initializer_list>
#include <limits>
#include <memory>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
using std::nullptr_t;
std::weak_ordering f();
int main() { return 0; }

//--- cmp-concept.cpp
#include <array>
#include <compare>
#include <cfloat>
#include <climits>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstdio>
#include <functional>
#include <initializer_list>
#include <limits>
#include <memory>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
using std::nullptr_t;
enum class En : uint8_t { a };
struct Emp {};
struct Agg { int32_t a; double b; };
struct NoDef { explicit NoDef(int32_t v) {} };
struct Abs { virtual void f() = 0; };
struct Der : Abs { void f() override {} };
struct Two : Emp { int32_t v = 0; };
struct MoveOnly { MoveOnly() {} MoveOnly(MoveOnly&& o) {} MoveOnly& operator=(MoveOnly&& o) { return *this; } };
struct Fixed { Fixed() {} Fixed(const Fixed&) = delete; Fixed& operator=(const Fixed&) = delete; };
class PrivDtor { ~PrivDtor() {} };
struct Eq { int32_t v; bool operator==(const Eq&) const = default; };
struct Ord { int32_t v; auto operator<=>(const Ord&) const = default; };
struct Half { int32_t v; std::strong_ordering operator<=>(const Half& o) const { return v <=> o.v; } };
union Un { int32_t i; float f; };
struct Fn { double operator()(int32_t x) const { return 1.0; } int32_t& operator()(int32_t& a, int32_t b) const { return a; } };
struct Rv { bool operator()(int32_t x) && { return true; } };
static_assert(std::three_way_comparable<Ord>);
static_assert(std::three_way_comparable<int32_t>);
static_assert(std::three_way_comparable<double>);
static_assert(std::three_way_comparable<std::string>);
static_assert(!std::three_way_comparable<Eq>);
static_assert(!std::three_way_comparable<Agg>);
static_assert(!std::three_way_comparable<Half>);
int main() { return 0; }

//--- same-convertible.cpp
#include <array>
#include <compare>
#include <cfloat>
#include <climits>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstdio>
#include <functional>
#include <initializer_list>
#include <limits>
#include <memory>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
using std::nullptr_t;
enum class En : uint8_t { a };
struct Emp {};
struct Agg { int32_t a; double b; };
struct NoDef { explicit NoDef(int32_t v) {} };
struct Abs { virtual void f() = 0; };
struct Der : Abs { void f() override {} };
struct Two : Emp { int32_t v = 0; };
struct MoveOnly { MoveOnly() {} MoveOnly(MoveOnly&& o) {} MoveOnly& operator=(MoveOnly&& o) { return *this; } };
struct Fixed { Fixed() {} Fixed(const Fixed&) = delete; Fixed& operator=(const Fixed&) = delete; };
class PrivDtor { ~PrivDtor() {} };
struct Eq { int32_t v; bool operator==(const Eq&) const = default; };
struct Ord { int32_t v; auto operator<=>(const Ord&) const = default; };
union Un { int32_t i; float f; };
struct Fn { double operator()(int32_t x) const { return 1.0; } int32_t& operator()(int32_t& a, int32_t b) const { return a; } };
struct Rv { bool operator()(int32_t x) && { return true; } };
static_assert(std::same_as<int32_t, int32_t>);
static_assert(std::convertible_to<int8_t, int32_t>);
static_assert(std::convertible_to<Der*, Abs*>);
static_assert(std::convertible_to<Der&, Abs&>);
static_assert(std::convertible_to<int32_t*, const void*>);
static_assert(std::convertible_to<const char*, std::string>);
static_assert(std::convertible_to<int8_t, int32_t&&>);
static_assert(std::convertible_to<MoveOnly, MoveOnly>);
static_assert(std::convertible_to<void, void>);
static_assert(std::convertible_to<int32_t(int32_t), int32_t(*)(int32_t)>);
static_assert(!std::same_as<int32_t, const int32_t>);
static_assert(!std::same_as<int32_t, int32_t&>);
static_assert(!std::convertible_to<Abs*, Der*>);
static_assert(!std::convertible_to<int32_t, NoDef>);
static_assert(!std::convertible_to<MoveOnly&, MoveOnly>);
static_assert(!std::convertible_to<Fixed, Fixed>);
static_assert(!std::convertible_to<Abs&, Abs>);
static_assert(!std::convertible_to<nullptr_t, std::string>);
static_assert(!std::convertible_to<const int32_t*, int32_t*>);
static_assert(!std::convertible_to<const int32_t&, int32_t&>);
static_assert(!std::convertible_to<int32_t, int32_t&>);
int main() { return 0; }

//--- convertible-narrowing.cpp
#include <array>
#include <compare>
#include <cfloat>
#include <climits>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstdio>
#include <functional>
#include <initializer_list>
#include <limits>
#include <memory>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
using std::nullptr_t;
enum class En : uint8_t { a };
struct Emp {};
struct Agg { int32_t a; double b; };
struct NoDef { explicit NoDef(int32_t v) {} };
struct Abs { virtual void f() = 0; };
struct Der : Abs { void f() override {} };
struct Two : Emp { int32_t v = 0; };
struct MoveOnly { MoveOnly() {} MoveOnly(MoveOnly&& o) {} MoveOnly& operator=(MoveOnly&& o) { return *this; } };
struct Fixed { Fixed() {} Fixed(const Fixed&) = delete; Fixed& operator=(const Fixed&) = delete; };
class PrivDtor { ~PrivDtor() {} };
struct Eq { int32_t v; bool operator==(const Eq&) const = default; };
struct Ord { int32_t v; auto operator<=>(const Ord&) const = default; };
union Un { int32_t i; float f; };
struct Fn { double operator()(int32_t x) const { return 1.0; } int32_t& operator()(int32_t& a, int32_t b) const { return a; } };
struct Rv { bool operator()(int32_t x) && { return true; } };
static_assert(std::convertible_to<int32_t, int8_t>);
static_assert(std::convertible_to<double, float>);
static_assert(std::convertible_to<int32_t, bool>);
static_assert(std::convertible_to<Two, Emp>);
int main() { return 0; }

//--- derived.cpp
#include <array>
#include <compare>
#include <cfloat>
#include <climits>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstdio>
#include <functional>
#include <initializer_list>
#include <limits>
#include <memory>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
using std::nullptr_t;
enum class En : uint8_t { a };
struct Emp {};
struct Agg { int32_t a; double b; };
struct NoDef { explicit NoDef(int32_t v) {} };
struct Abs { virtual void f() = 0; };
struct Der : Abs { void f() override {} };
struct Two : Emp { int32_t v = 0; };
struct Tri : Emp { int32_t w = 0; };
struct Both : Two, Tri {};
struct MoveOnly { MoveOnly() {} MoveOnly(MoveOnly&& o) {} MoveOnly& operator=(MoveOnly&& o) { return *this; } };
struct Fixed { Fixed() {} Fixed(const Fixed&) = delete; Fixed& operator=(const Fixed&) = delete; };
class PrivDtor { ~PrivDtor() {} };
struct Eq { int32_t v; bool operator==(const Eq&) const = default; };
struct Ord { int32_t v; auto operator<=>(const Ord&) const = default; };
union Un { int32_t i; float f; };
struct Fn { double operator()(int32_t x) const { return 1.0; } int32_t& operator()(int32_t& a, int32_t b) const { return a; } };
struct Rv { bool operator()(int32_t x) && { return true; } };
static_assert(std::derived_from<Der, Abs>);
static_assert(std::derived_from<Two, Emp>);
static_assert(std::derived_from<Der, Der>);
static_assert(std::derived_from<const Two, Emp>);
static_assert(std::is_base_of_v<Abs, Der>);
static_assert(std::is_base_of_v<Emp, Emp>);
static_assert(std::is_base_of_v<const Emp, Two>);
static_assert(std::is_base_of_v<Emp, Both>);
static_assert(!std::derived_from<Abs, Der>);
static_assert(!std::derived_from<int32_t, int32_t>);
static_assert(!std::derived_from<Two&, Emp>);
static_assert(!std::derived_from<Both, Emp>);
static_assert(!std::is_base_of_v<Der, Abs>);
static_assert(!std::is_base_of_v<int32_t, int32_t>);
static_assert(!std::is_base_of_v<Un, Un>);
static_assert(!std::is_base_of_v<Eq, Ord>);
int main() { return 0; }

//--- arithmetic.cpp
#include <array>
#include <compare>
#include <cfloat>
#include <climits>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstdio>
#include <functional>
#include <initializer_list>
#include <limits>
#include <memory>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
using std::nullptr_t;
enum class En : uint8_t { a };
struct Emp {};
struct Agg { int32_t a; double b; };
struct NoDef { explicit NoDef(int32_t v) {} };
struct Abs { virtual void f() = 0; };
struct Der : Abs { void f() override {} };
struct Two : Emp { int32_t v = 0; };
struct MoveOnly { MoveOnly() {} MoveOnly(MoveOnly&& o) {} MoveOnly& operator=(MoveOnly&& o) { return *this; } };
struct Fixed { Fixed() {} Fixed(const Fixed&) = delete; Fixed& operator=(const Fixed&) = delete; };
class PrivDtor { ~PrivDtor() {} };
struct Eq { int32_t v; bool operator==(const Eq&) const = default; };
struct Ord { int32_t v; auto operator<=>(const Ord&) const = default; };
union Un { int32_t i; float f; };
struct Fn { double operator()(int32_t x) const { return 1.0; } int32_t& operator()(int32_t& a, int32_t b) const { return a; } };
struct Rv { bool operator()(int32_t x) && { return true; } };
static_assert(std::integral<int8_t>);
static_assert(std::integral<int16_t>);
static_assert(std::integral<int32_t>);
static_assert(std::integral<int64_t>);
static_assert(std::integral<uint8_t>);
static_assert(std::integral<uint16_t>);
static_assert(std::integral<uint32_t>);
static_assert(std::integral<uint64_t>);
static_assert(std::integral<size_t>);
static_assert(std::integral<ptrdiff_t>);
static_assert(std::signed_integral<int8_t>);
static_assert(std::signed_integral<int32_t>);
static_assert(std::signed_integral<ptrdiff_t>);
static_assert(std::unsigned_integral<uint8_t>);
static_assert(std::unsigned_integral<uint64_t>);
static_assert(std::unsigned_integral<size_t>);
static_assert(std::integral<const int32_t>);
static_assert(std::floating_point<float>);
static_assert(std::floating_point<double>);
static_assert(std::floating_point<const double>);
static_assert(!std::integral<double>);
static_assert(!std::integral<int32_t&>);
static_assert(!std::integral<En>);
static_assert(!std::integral<int32_t*>);
static_assert(!std::integral<nullptr_t>);
static_assert(!std::signed_integral<uint32_t>);
static_assert(!std::unsigned_integral<int64_t>);
static_assert(!std::floating_point<int32_t>);
static_assert(!std::floating_point<float&>);
int main() { return 0; }

//--- arithmetic-bool-char.cpp
#include <array>
#include <compare>
#include <cfloat>
#include <climits>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstdio>
#include <functional>
#include <initializer_list>
#include <limits>
#include <memory>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
using std::nullptr_t;
template <std::integral T> T next(T x) { return x; }
static_assert(std::integral<bool>);
static_assert(std::is_arithmetic_v<char>);
int main() {
    next('a');
    return 0;
}

//--- lifetime.cpp
#include <array>
#include <compare>
#include <cfloat>
#include <climits>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstdio>
#include <functional>
#include <initializer_list>
#include <limits>
#include <memory>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
using std::nullptr_t;
enum class En : uint8_t { a };
struct Emp {};
struct Agg { int32_t a; double b; };
struct NoDef { explicit NoDef(int32_t v) {} };
struct Abs { virtual void f() = 0; };
struct Der : Abs { void f() override {} };
struct Two : Emp { int32_t v = 0; };
struct MoveOnly { MoveOnly() {} MoveOnly(MoveOnly&& o) {} MoveOnly& operator=(MoveOnly&& o) { return *this; } };
struct Fixed { Fixed() {} Fixed(const Fixed&) = delete; Fixed& operator=(const Fixed&) = delete; };
class PrivDtor { ~PrivDtor() {} };
struct Eq { int32_t v; bool operator==(const Eq&) const = default; };
struct Ord { int32_t v; auto operator<=>(const Ord&) const = default; };
union Un { int32_t i; float f; };
struct Fn { double operator()(int32_t x) const { return 1.0; } int32_t& operator()(int32_t& a, int32_t b) const { return a; } };
struct Rv { bool operator()(int32_t x) && { return true; } };
static_assert(std::destructible<int32_t>);
static_assert(std::destructible<Abs>);
static_assert(std::destructible<int32_t&>);
static_assert(std::destructible<const Agg>);
static_assert(std::constructible_from<NoDef, int32_t>);
static_assert(std::constructible_from<int32_t>);
static_assert(std::constructible_from<int32_t, int8_t>);
static_assert(std::constructible_from<const int32_t&, int32_t>);
static_assert(std::constructible_from<Agg, int32_t, double>);
static_assert(std::constructible_from<std::string, const char*>);
static_assert(std::constructible_from<std::vector<int32_t>, size_t, int32_t>);
static_assert(!std::destructible<void>);
static_assert(!std::destructible<PrivDtor>);
static_assert(!std::destructible<int32_t(int32_t)>);
static_assert(!std::constructible_from<NoDef>);
static_assert(!std::constructible_from<Abs>);
static_assert(!std::constructible_from<Fixed, Fixed>);
static_assert(!std::constructible_from<PrivDtor>);
static_assert(!std::constructible_from<int32_t, int32_t, int32_t>);
static_assert(!std::constructible_from<En, int32_t>);
static_assert(!std::constructible_from<int32_t&, const int32_t&>);
int main() { return 0; }

//--- default-init.cpp
#include <array>
#include <compare>
#include <cfloat>
#include <climits>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstdio>
#include <functional>
#include <initializer_list>
#include <limits>
#include <memory>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
using std::nullptr_t;
enum class En : uint8_t { a };
struct Emp {};
struct Agg { int32_t a; double b; };
struct NoDef { explicit NoDef(int32_t v) {} };
struct Abs { virtual void f() = 0; };
struct Der : Abs { void f() override {} };
struct Two : Emp { int32_t v = 0; };
struct MoveOnly { MoveOnly() {} MoveOnly(MoveOnly&& o) {} MoveOnly& operator=(MoveOnly&& o) { return *this; } };
struct Fixed { Fixed() {} Fixed(const Fixed&) = delete; Fixed& operator=(const Fixed&) = delete; };
class PrivDtor { ~PrivDtor() {} };
struct Eq { int32_t v; bool operator==(const Eq&) const = default; };
struct Ord { int32_t v; auto operator<=>(const Ord&) const = default; };
union Un { int32_t i; float f; };
struct Fn { double operator()(int32_t x) const { return 1.0; } int32_t& operator()(int32_t& a, int32_t b) const { return a; } };
struct Rv { bool operator()(int32_t x) && { return true; } };
static_assert(std::default_initializable<int32_t>);
static_assert(std::default_initializable<Emp>);
static_assert(std::default_initializable<Agg>);
static_assert(std::default_initializable<MoveOnly>);
static_assert(std::default_initializable<std::string>);
static_assert(std::default_initializable<En>);
static_assert(!std::default_initializable<NoDef>);
static_assert(!std::default_initializable<Abs>);
static_assert(!std::default_initializable<int32_t&>);
static_assert(!std::default_initializable<void>);
static_assert(!std::default_initializable<PrivDtor>);
int main() { return 0; }

//--- default-init-const.cpp
#include <array>
#include <compare>
#include <cfloat>
#include <climits>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstdio>
#include <functional>
#include <initializer_list>
#include <limits>
#include <memory>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
using std::nullptr_t;
enum class En : uint8_t { a };
struct Emp {};
struct Agg { int32_t a; double b; };
struct NoDef { explicit NoDef(int32_t v) {} };
struct Abs { virtual void f() = 0; };
struct Der : Abs { void f() override {} };
struct Two : Emp { int32_t v = 0; };
struct MoveOnly { MoveOnly() {} MoveOnly(MoveOnly&& o) {} MoveOnly& operator=(MoveOnly&& o) { return *this; } };
struct Fixed { Fixed() {} Fixed(const Fixed&) = delete; Fixed& operator=(const Fixed&) = delete; };
class PrivDtor { ~PrivDtor() {} };
struct Eq { int32_t v; bool operator==(const Eq&) const = default; };
struct Ord { int32_t v; auto operator<=>(const Ord&) const = default; };
union Un { int32_t i; float f; };
struct Fn { double operator()(int32_t x) const { return 1.0; } int32_t& operator()(int32_t& a, int32_t b) const { return a; } };
struct Rv { bool operator()(int32_t x) && { return true; } };
static_assert(std::default_initializable<const int32_t>);
int main() { return 0; }

//--- copy-move.cpp
#include <array>
#include <compare>
#include <cfloat>
#include <climits>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstdio>
#include <functional>
#include <initializer_list>
#include <limits>
#include <memory>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
using std::nullptr_t;
enum class En : uint8_t { a };
struct Emp {};
struct Agg { int32_t a; double b; };
struct NoDef { explicit NoDef(int32_t v) {} };
struct Abs { virtual void f() = 0; };
struct Der : Abs { void f() override {} };
struct Two : Emp { int32_t v = 0; };
struct MoveOnly { MoveOnly() {} MoveOnly(MoveOnly&& o) {} MoveOnly& operator=(MoveOnly&& o) { return *this; } };
struct CopyNoMove { CopyNoMove(const CopyNoMove& o) {} CopyNoMove(CopyNoMove&& o) = delete; };
struct Fixed { Fixed() {} Fixed(const Fixed&) = delete; Fixed& operator=(const Fixed&) = delete; };
class PrivDtor { ~PrivDtor() {} };
struct Eq { int32_t v; bool operator==(const Eq&) const = default; };
struct Ord { int32_t v; auto operator<=>(const Ord&) const = default; };
union Un { int32_t i; float f; };
struct Fn { double operator()(int32_t x) const { return 1.0; } int32_t& operator()(int32_t& a, int32_t b) const { return a; } };
struct Rv { bool operator()(int32_t x) && { return true; } };
static_assert(std::move_constructible<int32_t>);
static_assert(std::move_constructible<MoveOnly>);
static_assert(std::move_constructible<int32_t&>);
static_assert(std::move_constructible<std::unique_ptr<int32_t>>);
static_assert(std::copy_constructible<int32_t>);
static_assert(std::copy_constructible<const Agg>);
static_assert(std::copy_constructible<int32_t&>);
static_assert(std::copy_constructible<std::string>);
static_assert(!std::move_constructible<Fixed>);
static_assert(!std::move_constructible<Abs>);
static_assert(!std::move_constructible<void>);
static_assert(!std::move_constructible<CopyNoMove>);
static_assert(!std::copy_constructible<MoveOnly>);
static_assert(!std::copy_constructible<CopyNoMove>);
static_assert(!std::copy_constructible<int32_t&&>);
static_assert(!std::copy_constructible<std::unique_ptr<int32_t>>);
int main() { return 0; }

//--- assign-swap.cpp
#include <array>
#include <compare>
#include <cfloat>
#include <climits>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstdio>
#include <functional>
#include <initializer_list>
#include <limits>
#include <memory>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
using std::nullptr_t;
enum class En : uint8_t { a };
struct Emp {};
struct Agg { int32_t a; double b; };
struct NoDef { explicit NoDef(int32_t v) {} };
struct Abs { virtual void f() = 0; };
struct Der : Abs { void f() override {} };
struct Two : Emp { int32_t v = 0; };
struct MoveOnly { MoveOnly() {} MoveOnly(MoveOnly&& o) {} MoveOnly& operator=(MoveOnly&& o) { return *this; } };
struct Fixed { Fixed() {} Fixed(const Fixed&) = delete; Fixed& operator=(const Fixed&) = delete; };
class PrivDtor { ~PrivDtor() {} };
struct Eq { int32_t v; bool operator==(const Eq&) const = default; };
struct Ord { int32_t v; auto operator<=>(const Ord&) const = default; };
union Un { int32_t i; float f; };
struct Fn { double operator()(int32_t x) const { return 1.0; } int32_t& operator()(int32_t& a, int32_t b) const { return a; } };
struct Rv { bool operator()(int32_t x) && { return true; } };
static_assert(std::assignable_from<int32_t&, int8_t>);
static_assert(std::assignable_from<Eq&, const Eq&>);
static_assert(std::assignable_from<MoveOnly&, MoveOnly>);
static_assert(std::swappable<int32_t>);
static_assert(std::swappable<MoveOnly>);
static_assert(std::swappable<std::string>);
static_assert(!std::assignable_from<int32_t, int32_t>);
static_assert(!std::assignable_from<const int32_t&, int32_t>);
static_assert(!std::assignable_from<MoveOnly&, MoveOnly&>);
static_assert(!std::assignable_from<Eq&, int32_t>);
static_assert(!std::swappable<Fixed>);
static_assert(!std::swappable<const int32_t>);
int main() { return 0; }

//--- objects.cpp
#include <array>
#include <compare>
#include <cfloat>
#include <climits>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstdio>
#include <functional>
#include <initializer_list>
#include <limits>
#include <memory>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
using std::nullptr_t;
enum class En : uint8_t { a };
struct Emp {};
struct Agg { int32_t a; double b; };
struct NoDef { explicit NoDef(int32_t v) {} };
struct Abs { virtual void f() = 0; };
struct Der : Abs { void f() override {} };
struct Two : Emp { int32_t v = 0; };
struct MoveOnly { MoveOnly() {} MoveOnly(MoveOnly&& o) {} MoveOnly& operator=(MoveOnly&& o) { return *this; } };
struct Fixed { Fixed() {} Fixed(const Fixed&) = delete; Fixed& operator=(const Fixed&) = delete; };
class PrivDtor { ~PrivDtor() {} };
struct Eq { int32_t v; bool operator==(const Eq&) const = default; };
struct Ord { int32_t v; auto operator<=>(const Ord&) const = default; };
union Un { int32_t i; float f; };
struct Fn { double operator()(int32_t x) const { return 1.0; } int32_t& operator()(int32_t& a, int32_t b) const { return a; } };
struct Rv { bool operator()(int32_t x) && { return true; } };
static_assert(std::movable<int32_t>);
static_assert(std::movable<MoveOnly>);
static_assert(std::copyable<Agg>);
static_assert(std::semiregular<Agg>);
static_assert(std::regular<Eq>);
static_assert(std::regular<std::string>);
static_assert(std::equality_comparable<Eq>);
static_assert(std::equality_comparable<nullptr_t>);
static_assert(std::totally_ordered<Ord>);
static_assert(std::totally_ordered<double>);
static_assert(!std::movable<Fixed>);
static_assert(!std::movable<int32_t&>);
static_assert(!std::movable<const int32_t>);
static_assert(!std::copyable<MoveOnly>);
static_assert(!std::semiregular<NoDef>);
static_assert(!std::regular<Agg>);
static_assert(!std::equality_comparable<Agg>);
static_assert(!std::equality_comparable<void>);
static_assert(!std::totally_ordered<Eq>);
int main() { return 0; }

//--- callable.cpp
#include <array>
#include <compare>
#include <cfloat>
#include <climits>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstdio>
#include <functional>
#include <initializer_list>
#include <limits>
#include <memory>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
using std::nullptr_t;
enum class En : uint8_t { a };
struct Emp {};
struct Agg { int32_t a; double b; };
struct NoDef { explicit NoDef(int32_t v) {} };
struct Abs { virtual void f() = 0; };
struct Der : Abs { void f() override {} };
struct Two : Emp { int32_t v = 0; };
struct MoveOnly { MoveOnly() {} MoveOnly(MoveOnly&& o) {} MoveOnly& operator=(MoveOnly&& o) { return *this; } };
struct Fixed { Fixed() {} Fixed(const Fixed&) = delete; Fixed& operator=(const Fixed&) = delete; };
class PrivDtor { ~PrivDtor() {} };
struct Eq { int32_t v; bool operator==(const Eq&) const = default; };
struct Ord { int32_t v; auto operator<=>(const Ord&) const = default; };
union Un { int32_t i; float f; };
struct Fn { double operator()(int32_t x) const { return 1.0; } int32_t& operator()(int32_t& a, int32_t b) const { return a; } };
struct Less { bool operator()(int32_t a, int32_t b) const { return a < b; } };
struct Rv { bool operator()(int32_t x) && { return true; } };
static_assert(std::invocable<Fn, int32_t>);
static_assert(std::invocable<const Fn&, int32_t&, int32_t>);
static_assert(std::invocable<int32_t(*)(int32_t), int32_t>);
static_assert(std::invocable<Rv, int32_t>);
static_assert(std::predicate<Rv, int32_t>);
static_assert(std::predicate<bool(*)(const Ord&), Ord>);
static_assert(std::relation<Less, int32_t, int32_t>);
static_assert(std::strict_weak_order<Less, int32_t, int32_t>);
static_assert(std::is_same_v<std::invoke_result_t<Fn, int32_t>, double>);
static_assert(std::is_same_v<std::invoke_result_t<Fn&, int32_t&, int32_t>, int32_t&>);
static_assert(!std::invocable<Fn>);
static_assert(!std::invocable<Fn, std::string>);
static_assert(!std::invocable<Fn, int32_t, int32_t>);
static_assert(!std::invocable<Rv&, int32_t>);
static_assert(!std::invocable<int32_t, int32_t>);
static_assert(!std::predicate<int32_t>);
int main() { return 0; }

//--- concepts-in-use.cpp
#include <array>
#include <compare>
#include <cfloat>
#include <climits>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstdio>
#include <functional>
#include <initializer_list>
#include <limits>
#include <memory>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
using std::nullptr_t;
template <std::integral T> T half(T x) { return x / T(2); }
template <std::floating_point T> T half(T x) { return x / T(2); }
std::string kind(const std::integral auto& x) { return "integer"; }
template <typename T> requires std::is_pointer_v<T> std::string kind(T p) { return "pointer"; }
template <typename T> requires (std::is_enum_v<T>) std::string kind(T e) { return "enum"; }
template <typename T> requires requires(const T& t) { { t.size() } -> std::unsigned_integral; }
std::string kind(const T& t) { return "sized"; }
template <typename T> requires std::is_pointer_v<T> && std::is_const_v<std::remove_pointer_t<T>>
int32_t only(T p) { return 1; }
enum class E { a };
int main() {
    std::integral auto n = half(9);
    int32_t i = 3;
    std::println("{} {} {} {} {} {}", n, half(9.0), kind(&i), kind(E::a), kind(std::string("x")), kind(i));
    const int32_t* p = &i;
    std::println("{}", only(p));
    return 0;
}

//--- arrow-reference.cpp
#include <array>
#include <compare>
#include <cfloat>
#include <climits>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstdio>
#include <functional>
#include <initializer_list>
#include <limits>
#include <memory>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
using std::nullptr_t;
struct P { int32_t x; int32_t get() const { return x; } };
template <typename T> concept Ref = std::is_reference_v<T>;
template <typename T> concept A1 = requires(T v) { { v.x } -> std::integral; };
template <typename T> concept A2 = requires(T v) { { v.get() } -> std::integral; };
template <typename T> concept A3 = requires(T v) { { v.x } -> Ref; };
template <typename T> concept A4 = requires(T v) { { v.x } -> std::assignable_from<int32_t>; };
template <typename T> concept A5 = requires(const T v) { { v.x } -> std::assignable_from<int32_t>; };
template <typename T> concept A6 = requires(T v) { requires std::integral<decltype(v.x)>; };
int main() {
    std::println("{} {} {} {} {} {}", A1<P>, A2<P>, A3<P>, A4<P>, A5<P>, A6<P>);
    return 0;
}

//--- concepts-in-use-errors.cpp
#include <array>
#include <compare>
#include <cfloat>
#include <climits>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstdio>
#include <functional>
#include <initializer_list>
#include <limits>
#include <memory>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
using std::nullptr_t;
template <std::integral T> T half(T x) { return x / T(2); }
template <typename T> requires std::is_pointer_v<T> int32_t deref(T p) { return *p; }
int main() {
    half(1.5);
    deref(1);
    return 0;
}

//--- meta-kinds.cpp
#include <array>
#include <compare>
#include <cfloat>
#include <climits>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstdio>
#include <functional>
#include <initializer_list>
#include <limits>
#include <memory>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
using std::nullptr_t;
enum class En : uint8_t { a };
struct Emp {};
struct Agg { int32_t a; double b; };
struct NoDef { explicit NoDef(int32_t v) {} };
struct Abs { virtual void f() = 0; };
struct Der : Abs { void f() override {} };
struct Two : Emp { int32_t v = 0; };
struct MoveOnly { MoveOnly() {} MoveOnly(MoveOnly&& o) {} MoveOnly& operator=(MoveOnly&& o) { return *this; } };
struct Fixed { Fixed() {} Fixed(const Fixed&) = delete; Fixed& operator=(const Fixed&) = delete; };
class PrivDtor { ~PrivDtor() {} };
struct Eq { int32_t v; bool operator==(const Eq&) const = default; };
struct Ord { int32_t v; auto operator<=>(const Ord&) const = default; };
union Un { int32_t i; float f; };
struct Fn { double operator()(int32_t x) const { return 1.0; } int32_t& operator()(int32_t& a, int32_t b) const { return a; } };
struct Rv { bool operator()(int32_t x) && { return true; } };
static_assert(std::is_void_v<void>);
static_assert(std::is_void_v<const void>);
static_assert(std::is_enum_v<En>);
static_assert(std::is_enum_v<const En>);
static_assert(std::is_class_v<Emp>);
static_assert(std::is_class_v<const std::string>);
static_assert(std::is_union_v<Un>);
static_assert(std::is_pointer_v<int32_t*>);
static_assert(std::is_pointer_v<int32_t* const>);
static_assert(std::is_pointer_v<void*>);
static_assert(std::is_pointer_v<int32_t(*)(int32_t)>);
static_assert(std::is_lvalue_reference_v<int32_t&>);
static_assert(std::is_rvalue_reference_v<int32_t&&>);
static_assert(std::is_reference_v<const Emp&>);
static_assert(std::is_function_v<int32_t(int32_t)>);
static_assert(std::is_function_v<void()>);
static_assert(std::is_object_v<int32_t*>);
static_assert(std::is_object_v<Un>);
static_assert(std::is_arithmetic_v<double>);
static_assert(std::is_arithmetic_v<uint8_t>);
static_assert(!std::is_void_v<int32_t>);
static_assert(!std::is_enum_v<uint8_t>);
static_assert(!std::is_enum_v<En&>);
static_assert(!std::is_class_v<Un>);
static_assert(!std::is_class_v<En>);
static_assert(!std::is_class_v<Emp&>);
static_assert(!std::is_union_v<Emp>);
static_assert(!std::is_pointer_v<nullptr_t>);
static_assert(!std::is_pointer_v<int32_t*&>);
static_assert(!std::is_pointer_v<std::unique_ptr<int32_t>>);
static_assert(!std::is_lvalue_reference_v<int32_t&&>);
static_assert(!std::is_rvalue_reference_v<int32_t>);
static_assert(!std::is_function_v<void(*)()>);
static_assert(!std::is_object_v<int32_t&>);
static_assert(!std::is_object_v<void>);
static_assert(!std::is_object_v<void()>);
static_assert(!std::is_arithmetic_v<int32_t&>);
static_assert(!std::is_arithmetic_v<En>);
int main() { return 0; }

//--- meta-properties.cpp
#include <array>
#include <compare>
#include <cfloat>
#include <climits>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstdio>
#include <functional>
#include <initializer_list>
#include <limits>
#include <memory>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
using std::nullptr_t;
enum class En : uint8_t { a };
struct Emp {};
struct Agg { int32_t a; double b; };
struct NoDef { explicit NoDef(int32_t v) {} };
struct Abs { virtual void f() = 0; };
struct Der : Abs { void f() override {} };
struct Two : Emp { int32_t v = 0; };
struct EmpDer : Emp {};
union EmpU {};
struct MoveOnly { MoveOnly() {} MoveOnly(MoveOnly&& o) {} MoveOnly& operator=(MoveOnly&& o) { return *this; } };
struct Fixed { Fixed() {} Fixed(const Fixed&) = delete; Fixed& operator=(const Fixed&) = delete; };
class PrivDtor { ~PrivDtor() {} };
struct Eq { int32_t v; bool operator==(const Eq&) const = default; };
struct Ord { int32_t v; auto operator<=>(const Ord&) const = default; };
union Un { int32_t i; float f; };
struct Fn { double operator()(int32_t x) const { return 1.0; } int32_t& operator()(int32_t& a, int32_t b) const { return a; } };
struct Rv { bool operator()(int32_t x) && { return true; } };
static_assert(std::is_const_v<const int32_t>);
static_assert(std::is_const_v<int32_t* const>);
static_assert(std::is_trivially_copyable_v<Agg>);
static_assert(std::is_trivially_copyable_v<Un>);
static_assert(std::is_trivially_destructible_v<Agg>);
static_assert(std::is_trivially_destructible_v<int32_t&>);
static_assert(std::is_polymorphic_v<Der>);
static_assert(std::is_abstract_v<Abs>);
static_assert(std::is_empty_v<Emp>);
static_assert(std::is_empty_v<EmpDer>);
static_assert(std::is_empty_v<const Fn>);
static_assert(!std::is_const_v<const int32_t*>);
static_assert(!std::is_const_v<const int32_t&>);
static_assert(!std::is_const_v<int32_t(int32_t)>);
static_assert(!std::is_trivially_copyable_v<std::string>);
static_assert(!std::is_trivially_copyable_v<int32_t&>);
static_assert(!std::is_trivially_copyable_v<int32_t(int32_t)>);
static_assert(!std::is_trivially_destructible_v<PrivDtor>);
static_assert(!std::is_trivially_destructible_v<void>);
static_assert(!std::is_trivially_destructible_v<std::string>);
static_assert(!std::is_polymorphic_v<Agg>);
static_assert(!std::is_abstract_v<Der>);
static_assert(!std::is_empty_v<Two>);
static_assert(!std::is_empty_v<Abs>);
static_assert(!std::is_empty_v<int32_t>);
static_assert(!std::is_empty_v<Un>);
static_assert(!std::is_empty_v<EmpU>);
int main() { return 0; }

//--- meta-before-definition.cpp
#include <array>
#include <compare>
#include <cfloat>
#include <climits>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstdio>
#include <functional>
#include <initializer_list>
#include <limits>
#include <memory>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
using std::nullptr_t;
static_assert(std::is_class_v<Later> && !std::is_empty_v<Later>);
struct Later { int32_t v; };
int main() { return 0; }

//--- meta-transform.cpp
#include <array>
#include <compare>
#include <cfloat>
#include <climits>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstdio>
#include <functional>
#include <initializer_list>
#include <limits>
#include <memory>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
using std::nullptr_t;
enum class En : uint8_t { a };
struct Emp {};
struct Agg { int32_t a; double b; };
struct NoDef { explicit NoDef(int32_t v) {} };
struct Abs { virtual void f() = 0; };
struct Der : Abs { void f() override {} };
struct Two : Emp { int32_t v = 0; };
struct MoveOnly { MoveOnly() {} MoveOnly(MoveOnly&& o) {} MoveOnly& operator=(MoveOnly&& o) { return *this; } };
struct Fixed { Fixed() {} Fixed(const Fixed&) = delete; Fixed& operator=(const Fixed&) = delete; };
class PrivDtor { ~PrivDtor() {} };
struct Eq { int32_t v; bool operator==(const Eq&) const = default; };
struct Ord { int32_t v; auto operator<=>(const Ord&) const = default; };
enum class Wide : int64_t { a = -5 };
union Un { int32_t i; float f; };
struct Fn { double operator()(int32_t x) const { return 1.0; } int32_t& operator()(int32_t& a, int32_t b) const { return a; } };
struct Rv { bool operator()(int32_t x) && { return true; } };
static_assert(std::is_same_v<std::remove_const_t<const int32_t>, int32_t>);
static_assert(std::is_same_v<std::remove_const_t<const int32_t* const>, const int32_t*>);
static_assert(std::is_same_v<std::remove_reference_t<int32_t&&>, int32_t>);
static_assert(std::is_same_v<std::remove_cvref_t<const std::string&>, std::string>);
static_assert(std::is_same_v<std::remove_pointer_t<const char*>, const char>);
static_assert(std::is_same_v<std::remove_pointer_t<int32_t* const>, int32_t>);
static_assert(std::is_same_v<std::remove_pointer_t<int32_t(*)(int8_t)>, int32_t(int8_t)>);
static_assert(std::is_same_v<std::remove_pointer_t<int32_t>, int32_t>);
static_assert(std::is_same_v<std::make_unsigned_t<int8_t>, uint8_t>);
static_assert(std::is_same_v<std::make_signed_t<uint32_t>, int32_t>);
static_assert(std::is_same_v<std::make_signed_t<int64_t>, int64_t>);
static_assert(std::is_same_v<std::make_unsigned_t<ptrdiff_t>, size_t>);
static_assert(std::is_same_v<std::conditional_t<true, int32_t, Emp>, int32_t>);
static_assert(std::is_same_v<std::conditional_t<false, int32_t, const Emp&>, const Emp&>);
static_assert(std::is_same_v<std::underlying_type_t<En>, uint8_t>);
static_assert(std::is_same_v<std::underlying_type_t<Wide>, int64_t>);
static_assert(std::is_same_v<std::type_identity_t<const int32_t&>, const int32_t&>);
static_assert(std::is_same_v<decltype(std::declval<Emp>()), Emp&&>);
static_assert(std::is_same_v<decltype(std::declval<Emp&>()), Emp&>);
static_assert(std::is_same_v<decltype(std::declval<const std::string&>().size()), size_t>);
static_assert(std::is_same_v<decltype(std::to_underlying(Wide::a)), int64_t>);
static_assert((std::to_underlying(Wide::a) == -5));
int main() { return 0; }

//--- meta-wrong-kind.cpp
#include <array>
#include <compare>
#include <cfloat>
#include <climits>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstdio>
#include <functional>
#include <initializer_list>
#include <limits>
#include <memory>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
using std::nullptr_t;
int main() {
    std::to_underlying(3);
    return 0;
}

//--- meta-other-names.cpp
#include <array>
#include <compare>
#include <cfloat>
#include <climits>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstdio>
#include <functional>
#include <initializer_list>
#include <limits>
#include <memory>
#include <print>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
using std::nullptr_t;
enum class En { a };
static_assert(std::is_integral_v<int32_t>);
static_assert(std::is_enum<En>::value);
static_assert(std::is_nothrow_move_constructible_v<int32_t>);
template <typename T, typename = std::enable_if_t<(sizeof(T) > 1)>> void f(T t) {}
std::byte b{};
int main() { return 0; }
