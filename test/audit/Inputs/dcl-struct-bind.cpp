// The C++ twins of test/audit/dcl-struct-bind.kn, for utils/audit.py --cxx.

//--- general1-copy-and-reference.cpp
#include <array>
#include <concepts>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <initializer_list>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <string_view>
#include <source_location>
#include <type_traits>
#include <typeinfo>
#include <unordered_map>
#include <utility>
#include <vector>
struct P {
    int32_t a = 1;
    double b = 2.5;
};
int main() {
    P p{};
    auto [a, b] = p;
    a = 5;
    std::println("{} {} {}", a, b, p.a);
    auto& [c, d] = p;
    c = 7;
    std::println("{} {}", p.a, &c == &p.a);
    const auto& [e, f] = p;
    d = 0.5;
    std::println("{} {}", e, f);
    auto&& [g, h] = p;
    g = 8;
    std::println("{} {}", p.a, h);
    return 0;
}

//--- general1-one-initialization.cpp
#include <array>
#include <concepts>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <initializer_list>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <string_view>
#include <source_location>
#include <type_traits>
#include <typeinfo>
#include <unordered_map>
#include <utility>
#include <vector>
struct Noisy {
    int32_t v;
    Noisy(int32_t x) : v{x} { std::println("make {}", v); }
    Noisy(const Noisy& o) : v{o.v} { std::println("copy {}", v); }
    Noisy(Noisy&& o) : v{o.v} { std::println("move {}", v); }
    ~Noisy() { std::println("drop {}", v); }
};
struct Two {
    Noisy x;
    Noisy y;
};
Two make() { return Two{1, 2}; }
int main() {
    {
        auto [x, y] = make();
        std::println("use {}", y.v);
    }
    {
        const auto& [x, y] = make();
        std::println("use {}", y.v);
    }
    {
        auto&& [x, y] = make();
        std::println("use {}", x.v);
    }
    Two t = make();
    auto [x, y] = t;
    return 0;
}

//--- general1-statements.cpp
#include <array>
#include <concepts>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <initializer_list>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <string_view>
#include <source_location>
#include <type_traits>
#include <typeinfo>
#include <unordered_map>
#include <utility>
#include <vector>
int main() {
    std::unordered_map<int32_t, int32_t> m{};
    if (auto [it, ok] = m.insert(std::pair<const int32_t, int32_t>{1, 2}); ok) {
        std::println("in {}", it->second);
    }
    for (auto& [k, v] : m) {
        v += k;
    }
    for (const auto& [k, v] : m) {
        std::println("{}={}", k, v);
    }
    for (auto [i, j] = std::pair<int32_t, int32_t>{0, 3}; i < j; ++i) {
        std::print("{} ", i);
    }
    std::println("");
    switch (auto [a, b] = std::pair<int32_t, bool>{2, true}; a) {
    case 2:
        std::println("two {}", b);
        break;
    default:
        break;
    }
    std::vector<std::pair<int32_t, std::string>> vs{{{1, "a"}, {2, "b"}}};
    for (auto&& [i, s] : vs) {
        i *= 2;
        s += "!";
    }
    for (int32_t n = 0; auto [i, s] : vs) {
        std::println("{} {} {}", n, i, s);
        ++n;
    }
    return 0;
}

//--- general1-loop-copies.cpp
#include <array>
#include <concepts>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <initializer_list>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <string_view>
#include <source_location>
#include <type_traits>
#include <typeinfo>
#include <unordered_map>
#include <utility>
#include <vector>
struct Loop {
    int32_t i;
    std::string s;
    ~Loop() { std::print("~{} ", i); }
};
int main() {
    for (int32_t k = 0; k < 3; ++k) {
        auto [i, s] = Loop{k, "s"};
        if (k == 1) {
            continue;
        }
        std::print("{} ", i);
    }
    std::println("");
    return 0;
}

//--- general1-type.cpp
#include <cstdint>
struct P {
    int32_t a = 1;
    int32_t b = 2;
};
int main() {
    P p{};
    P [a, b] = p;
    auto* [c, d] = &p;
    decltype(auto) [e, f] = p;
    return a + b + c + d + e + f;
}

//--- general1-constrained.cpp
#include <array>
#include <concepts>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <initializer_list>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <string_view>
#include <source_location>
#include <type_traits>
#include <typeinfo>
#include <unordered_map>
#include <utility>
#include <vector>
struct P {
    int32_t a = 1;
    int32_t b = 2;
};
int main() {
    P p{};
    std::copyable auto [a, b] = p;
    return a + b;
}

//--- general1-constexpr.cpp
#include <cstdint>
struct P {
    int32_t a = 1;
    int32_t b = 2;
};
int main() {
    constexpr auto [a, b] = P{};
    static constinit auto [c, d] = P{};
    return a + b + c + d;
}

//--- general1-static.cpp
#include <array>
#include <concepts>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <initializer_list>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <string_view>
#include <source_location>
#include <type_traits>
#include <typeinfo>
#include <unordered_map>
#include <utility>
#include <vector>
struct P {
    int32_t a = 1;
    std::string s = "x";
};
P& other() {
    static P p{};
    return p;
}
P mk() {
    std::println("mk");
    return P{};
}
int32_t next() {
    static auto [n, s] = mk();
    static auto& [q, w] = other();
    s += "y";
    q += 1;
    auto f = [] {
        n += 1;
        return n + int32_t(s.size()) + q;
    };
    auto g = [] {
        auto h = [] { return n * 10; };
        return h();
    };
    auto k = [](auto z) {
        static_assert(std::is_same_v<decltype(n), int32_t>);
        return n + z;
    };
    return f() + g() + k(1);
}
int32_t& ref() {
    static auto [n, s] = P{};
    return n;
}
int main() {
    std::println("{}", next());
    std::println("{}", next());
    ref() = 5;
    std::println("{}", ref());
    return 0;
}

//--- general1-namespace-scope.cpp
#include <cstdint>
struct P {
    int32_t a = 1;
    int32_t b = 2;
};
P mk() { return P{}; }
auto [ga, gb] = mk();
int main() {
    return 0;
}

//--- general1-class-member.cpp
#include <cstdint>
struct P {
    int32_t a = 1;
    int32_t b = 2;
};
struct M {
    auto [a, b] = P{};
    int32_t z = 1;
};
int main() {
    return 0;
}

//--- general1-initializers.cpp
#include <cstdint>
struct P {
    int32_t a = 1;
    int32_t b = 2;
};
int main() {
    P p{};
    auto& [a, b]{p};
    a = 3;
    return p.a - 3;
}

//--- general1-no-initializer.cpp
int main() {
    auto [a, b];
    auto& [c, d];
    return 0;
}

//--- general1-list.cpp
int main() {
    auto [a, b] = {1, 2};
    const auto& [c, d] = {1, 2};
    return a + b + c + d;
}

//--- general1-braces-copy.cpp
#include <cstdint>
struct P {
    int32_t a = 1;
    int32_t b = 2;
};
int main() {
    P p{};
    auto [a, b]{p};
    return a + b - 3;
}

//--- general1-parentheses.cpp
#include <cstdint>
struct P {
    int32_t a = 1;
    int32_t b = 2;
};
int main() {
    P p{};
    auto [a, b](p);
    return a + b - 3;
}

//--- general1-temporary.cpp
#include <cstdint>
struct P {
    int32_t a = 1;
    int32_t b = 2;
};
P mk() { return P{}; }
int main() {
    auto& [a, b] = mk();
    return a + b;
}

//--- general1-grammar.cpp
#include <cstdint>
struct P {
    int32_t a = 1;
    int32_t b = 2;
};
int main() {
    P p{};
    auto [] = p;
    auto [a, 3] = p;
    auto [c d] = p;
    return 0;
}

//--- general1-pack.cpp
#include <cstdint>
struct P {
    int32_t a = 1;
    int32_t b = 2;
};
int main() {
    P p{};
    auto [...xs] = p;
    return 0;
}

//--- general1-attribute.cpp
#include <cstdint>
struct P {
    int32_t a = 1;
    int32_t b = 2;
};
int main() {
    P p{};
    auto [a [[maybe_unused]], b] = p;
    return b - 2;
}

//--- general1-one-declarator.cpp
#include <cstdint>
struct P {
    int32_t a = 1;
    int32_t b = 2;
};
int main() {
    P p{};
    auto [a, b] = p, [c, d] = p;
    return 0;
}

//--- general1-parameter.cpp
#include <array>
#include <concepts>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <initializer_list>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <string_view>
#include <source_location>
#include <type_traits>
#include <typeinfo>
#include <unordered_map>
#include <utility>
#include <vector>
void f(auto [a, b]) {}
int main() {
    auto l = [](const auto& [a, b]) { return a; };
    return 0;
}

//--- general1-condition.cpp
#include <cstdint>
struct P {
    int32_t a = 1;
    int32_t b = 2;
    operator bool() const { return a < b; }
};
int main() {
    P p{};
    if (auto [a, b] = p) {
        return a + b - 3;
    }
    return 1;
}

//--- general1-redeclared.cpp
#include <cstdint>
struct P {
    int32_t a = 1;
    int32_t b = 2;
};
int main() {
    P p{};
    auto [a, a] = p;
    auto [p, q] = P{};
    return 0;
}

//--- general1-shadowing.cpp
#include <array>
#include <concepts>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <initializer_list>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <string_view>
#include <source_location>
#include <type_traits>
#include <typeinfo>
#include <unordered_map>
#include <utility>
#include <vector>
int main() {
    auto [i, j] = std::pair<int32_t, int32_t>{1, 2};
    {
        auto [i, j] = std::pair<int32_t, int32_t>{3, 4};
        std::println("{}", i + j);
    }
    std::println("{}", i + j);
    return 0;
}

//--- general2-own-initializer.cpp
#include <cstdint>
struct P {
    int32_t a = 1;
    int32_t b = 2;
};
P pick(int32_t x) { return P{x, x}; }
int main() {
    int32_t b = 1;
    auto [a, c] = pick(a);
    {
        auto [d, b] = pick(b);
    }
    return b;
}

//--- array3-elements.cpp
#include <array>
#include <concepts>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <initializer_list>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <string_view>
#include <source_location>
#include <type_traits>
#include <typeinfo>
#include <unordered_map>
#include <utility>
#include <vector>
constexpr int32_t sum(std::array<int32_t, 3> a) {
    auto& [x, y, z] = a;
    x = 10;
    int32_t s = 0;
    for (int32_t i : a) {
        s += i;
    }
    return s + y * z;
}
static_assert(sum(std::array<int32_t, 3>{1, 2, 3}) == 21);
int main() {
    std::array<std::array<int32_t, 2>, 2> aa{};
    auto& [r0, r1] = aa;
    auto& [r10, r11] = r1;
    r11 = 5;
    r0[0] = 3;
    std::println("{} {} {}", aa[0][0], aa[1][0], aa[1][1]);
    const std::array<std::string, 2> ss{"a", "b"};
    auto [s, t] = ss;
    s += t;
    std::println("{} {}", s, ss[0]);
    const auto& [u, v] = ss;
    static_assert(std::is_same_v<decltype(u), const std::string>);
    std::println("{}", &v == &ss[1]);
    return 0;
}

//--- array3-count.cpp
#include <array>
#include <concepts>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <initializer_list>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <string_view>
#include <source_location>
#include <type_traits>
#include <typeinfo>
#include <unordered_map>
#include <utility>
#include <vector>
int main() {
    std::array<int32_t, 2> a{};
    auto [x] = a;
    auto [p, q, r] = a;
    std::array<int32_t, 0> z{};
    auto [w] = z;
    return 0;
}

//--- tuple4-pair-and-tuple.cpp
#include <array>
#include <concepts>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <initializer_list>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <string_view>
#include <source_location>
#include <type_traits>
#include <typeinfo>
#include <unordered_map>
#include <utility>
#include <vector>
int main() {
    std::tuple<int32_t, std::string, double> t{1, "hi", 2.5};
    auto& [a, b, c] = t;
    b += "!";
    std::println("{} {} {}", a, std::get<1>(t), c);
    static_assert(std::is_same_v<decltype(b), std::string>);
    const auto [d, e, f] = t;
    static_assert(std::is_same_v<decltype(e), const std::string>);
    int32_t n = 3;
    std::pair<int32_t&, const int32_t> p{n, 4};
    auto [r, k] = p;
    r = 9;
    static_assert(std::is_same_v<decltype(r), int32_t&>);
    static_assert(std::is_same_v<decltype(k), const int32_t>);
    std::println("{} {} {}", n, k, e);
    auto [u, v] = std::pair<std::unique_ptr<int32_t>, int32_t>{
        std::make_unique<int32_t>(4), 5};
    std::unique_ptr<int32_t> w = std::move(u);
    std::println("{} {} {}", *w, u == nullptr, v);
    return 0;
}

//--- tuple4-count.cpp
#include <array>
#include <concepts>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <initializer_list>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <string_view>
#include <source_location>
#include <type_traits>
#include <typeinfo>
#include <unordered_map>
#include <utility>
#include <vector>
int main() {
    auto [a, b, c] = std::pair<int32_t, int32_t>{1, 2};
    auto [d] = std::tuple<int32_t, bool>{1, true};
    return 0;
}

//--- tuple4-own-tuple-size.cpp
#include <array>
#include <concepts>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <initializer_list>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <string_view>
#include <source_location>
#include <type_traits>
#include <typeinfo>
#include <unordered_map>
#include <utility>
#include <vector>
struct Celsius {
    int32_t tenths = 215;
    template <size_t I>
    int32_t get() const { return I == 0 ? tenths / 10 : tenths % 10; }
};
template <>
struct std::tuple_size<Celsius> {
    static constexpr size_t value = 2;
};
template <size_t I>
struct std::tuple_element<I, Celsius> {
    using type = int32_t;
};
int main() {
    auto [whole, part] = Celsius{};
    std::println("{} {}", whole, part);
    return 0;
}

//--- tuple4-own-partial-tuple-size.cpp
#include <array>
#include <concepts>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <initializer_list>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <string_view>
#include <source_location>
#include <type_traits>
#include <typeinfo>
#include <unordered_map>
#include <utility>
#include <vector>
template <typename T>
struct Box {
    T t;
};
template <typename T>
struct std::tuple_size<Box<T>> {
    static constexpr size_t value = 1;
};
int main() {
    const auto [t] = Box<int32_t>{1};
    return 0;
}

//--- members5-count.cpp
#include <cstdint>
struct P {
    int32_t a = 1;
    int32_t b = 2;
};
struct Empty {};
int main() {
    P p{};
    auto [a, b, c] = p;
    auto [d] = p;
    auto [e] = Empty{};
    return a + b + c + d + e;
}

//--- members5-bases.cpp
#include <array>
#include <concepts>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <initializer_list>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <string_view>
#include <source_location>
#include <type_traits>
#include <typeinfo>
#include <unordered_map>
#include <utility>
#include <vector>
struct A {
    int32_t a = 1;
    std::string s = "s";
    virtual ~A() = default;
};
struct B1 : virtual A {};
struct B2 : virtual A {};
struct D : B1, B2 {};
struct Tag {};
struct V {
    int32_t a = 1;
    std::string s = "s";
};
struct T : Tag, V {};
int main() {
    D d{};
    auto& [a, s] = d;
    s = "zz";
    A& r = d;
    std::println("{} {}", a, r.s);
    T t{};
    auto [x, y] = t;
    std::println("{} {}", x, y);
    return 0;
}

//--- members5-two-classes.cpp
#include <cstdint>
struct A {
    int32_t x = 1;
};
struct B : A {
    int32_t y = 1;
};
struct C1 : A {};
struct C2 : A {};
struct C : C1, C2 {};
int main() {
    auto [a, b] = B{};
    auto [c] = C{};
    return 0;
}

//--- members5-access.cpp
#include <array>
#include <concepts>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <initializer_list>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <string_view>
#include <source_location>
#include <type_traits>
#include <typeinfo>
#include <unordered_map>
#include <utility>
#include <vector>
class C {
public:
    C() {}
    int32_t sum() const {
        const auto& [a, b] = *this;
        return a + b;
    }
    friend int32_t product(const C& c);

private:
    int32_t a = 3;

protected:
    int32_t b = 4;
};
int32_t product(const C& c) {
    auto [a, b] = c;
    return a * b;
}
int main() {
    std::println("{} {}", C{}.sum(), product(C{}));
    return 0;
}

//--- members5-private.cpp
#include <array>
#include <concepts>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <initializer_list>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <string_view>
#include <source_location>
#include <type_traits>
#include <typeinfo>
#include <unordered_map>
#include <utility>
#include <vector>
class C {
public:
    C() {}

private:
    int32_t a = 3;
};
int main() {
    auto [a] = C{};
    auto [b] = std::vector<int32_t>{};
    return 0;
}

//--- members5-static-members.cpp
#include <array>
#include <concepts>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <initializer_list>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <string_view>
#include <source_location>
#include <type_traits>
#include <typeinfo>
#include <unordered_map>
#include <utility>
#include <vector>
struct S {
    static constexpr int32_t k = 5;
    int32_t a = 1;
    using T = int32_t;
};
int main() {
    auto [a] = S{};
    std::println("{}", a);
    return 0;
}

//--- members5-types.cpp
#include <array>
#include <concepts>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <initializer_list>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <string_view>
#include <source_location>
#include <type_traits>
#include <typeinfo>
#include <unordered_map>
#include <utility>
#include <vector>
struct M {
    mutable int32_t m = 1;
    int32_t n = 2;
    int32_t& r;
    int32_t* p;
    int32_t&& x;
};
int main() {
    int32_t n = 9;
    int32_t k = 6;
    const M m{1, 2, n, &n, std::move(k)};
    auto& [a, b, c, d, e] = m;
    static_assert(std::is_same_v<decltype(a), int32_t>);
    static_assert(std::is_same_v<decltype(b), const int32_t>);
    static_assert(std::is_same_v<decltype(c), int32_t&>);
    static_assert(std::is_same_v<decltype(d), int32_t* const>);
    static_assert(std::is_same_v<decltype(e), int32_t&&>);
    static_assert(std::is_same_v<decltype((b)), const int32_t&>);
    static_assert(std::is_same_v<decltype((e)), int32_t&>);
    static_assert(sizeof(a) == 4);
    a = 4;
    c = 11;
    e += 1;
    std::println("{} {} {} {}", m.m, n, *d, k);
    return 0;
}

//--- members5-const.cpp
#include <cstdint>
struct P {
    int32_t a = 1;
    int32_t b = 2;
};
struct Q {
    const int32_t a = 1;
    int32_t b = 2;
};
int main() {
    const auto [a, b] = P{};
    a = 5;
    auto [c, d] = Q{};
    c = 5;
    d = 6;
    const P p{};
    auto& [e, f] = p;
    f = 1;
    return 0;
}

//--- members5-union.cpp
#include <cstdint>
union U {
    int32_t a;
    float b;
};
int main() {
    auto [a, b] = U{1};
    return a - 1;
}

//--- members5-lambda.cpp
int main() {
    auto l = [q = 1] { return q; };
    auto [a] = l;
    auto [b, c] = 5;
    return 0;
}

//--- use-capture.cpp
#include <array>
#include <concepts>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <initializer_list>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <string_view>
#include <source_location>
#include <type_traits>
#include <typeinfo>
#include <unordered_map>
#include <utility>
#include <vector>
struct P {
    int32_t a = 5;
    int32_t b = 7;
};
int main() {
    P p{};
    auto [a, x] = p;
    auto& [c, d] = p;
    auto copy = [a, &c, y = x] { return a + c + y; };
    a = 100;
    c = 1;
    std::println("{}", copy());
    auto all = [&] {
        a = 3;
        return [&] {
            c = 4;
            return a + c;
        };
    };
    std::println("{} {} {}", all()(), a, p.a);
    auto held = [=]() mutable {
        static_assert(std::is_same_v<decltype(x), int32_t>);
        x = 0;
        return x + a;
    };
    std::println("{} {}", held(), x);
    return 0;
}

//--- use-not-captured.cpp
#include <cstdint>
struct P {
    int32_t a = 5;
    int32_t b = 7;
};
int main() {
    auto [a, b] = P{};
    auto f = [b] { return a + b; };
    return 0;
}

//--- use-return-copies.cpp
#include <array>
#include <concepts>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <initializer_list>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <string_view>
#include <source_location>
#include <type_traits>
#include <typeinfo>
#include <unordered_map>
#include <utility>
#include <vector>
struct Noisy {
    int32_t v = 1;
    Noisy() {}
    Noisy(const Noisy& o) : v{o.v} { std::println("copy"); }
    Noisy(Noisy&& o) : v{o.v} { std::println("move"); }
};
struct Two {
    Noisy x;
    int32_t y = 0;
};
Noisy first() {
    auto [x, y] = Two{};
    return x;
}
Noisy second() {
    auto [x, y] = std::pair<Noisy, int32_t>{};
    return x;
}
Noisy moved() {
    auto [x, y] = Two{};
    return std::move(x);
}
int main() {
    first();
    second();
    moved();
    return 0;
}

//--- use-dangling.cpp
#include <cstdint>
struct P {
    int32_t a = 5;
    int32_t b = 7;
};
int32_t& bad() {
    auto [a, b] = P{};
    return a;
}
auto lam() {
    auto [a, b] = P{};
    return [&] { return a; };
}
int32_t& good(P& p) {
    auto& [a, b] = p;
    return a;
}
int main() {
    P p{};
    return good(p) - 5;
}

//--- use-templates.cpp
#include <array>
#include <concepts>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <initializer_list>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <string_view>
#include <source_location>
#include <type_traits>
#include <typeinfo>
#include <unordered_map>
#include <utility>
#include <vector>
template <typename T>
auto first(const T& t) {
    auto& [a, b] = t;
    return a;
}
template <typename... Ts>
int32_t fold(Ts... ts) {
    int32_t s = 0;
    auto f = [&](auto p) {
        auto [a, b] = p;
        s += a * b;
    };
    (f(ts), ...);
    return s;
}
struct P {
    int32_t a = 2;
    int32_t b = 3;
};
auto element(const P& p) -> decltype(auto) {
    auto& [a, b] = p;
    return (a);
}
int main() {
    std::println("{} {}", first(std::pair<int32_t, bool>{3, true}),
                 first(std::array<std::string, 2>{"a", "b"}));
    std::println("{}", fold(P{}, std::pair<int32_t, int32_t>{3, 4}));
    P p{};
    std::println("{}", &element(p) == &p.a);
    return 0;
}

//--- use-template-parameter-name.cpp
#include <cstdint>
struct P {
    int32_t a = 2;
    int32_t b = 3;
};
template <typename T>
int32_t f() {
    auto [T, b] = P{};
    return b;
}
int main() {
    return 0;
}

//--- use-constant-expression.cpp
#include <array>
#include <concepts>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <initializer_list>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <string_view>
#include <source_location>
#include <type_traits>
#include <typeinfo>
#include <unordered_map>
#include <utility>
#include <vector>
constexpr auto make() { return std::tuple{1, 'c', 2.5}; }
consteval int32_t compute() {
    auto [a, b] = std::pair<int32_t, int32_t>{4, 5};
    b++;
    auto f = [&a, b] { return a * b; };
    return f();
}
static_assert(compute() == 24);
int main() {
    constexpr auto t = make();
    auto& [a, b, c] = t;
    std::println("{} {} {}", a, b, c);
    return 0;
}

//--- use-not-constant.cpp
#include <cstdint>
struct P {
    int32_t a = 2;
    int32_t b = 3;
};
int main() {
    const auto [a, b] = P{};
    static_assert(a == 2);
    return 0;
}

//--- use-static-reference-constant.cpp
#include <cstdint>
struct P {
    int32_t a = 2;
    int32_t b = 3;
};
int main() {
    static constexpr P p{};
    auto& [a, b] = p;
    static_assert(a == 2);
    return 0;
}
