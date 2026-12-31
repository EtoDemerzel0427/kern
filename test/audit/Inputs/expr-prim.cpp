// The C++ twins of test/audit/expr-prim.kn, for utils/audit.py --cxx.

//--- literal1-string-literal-is-not-an-lvalue.cpp
#include <concepts>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <utility>
#include <vector>
int32_t main() {
    auto p = &"abc";
    return 0;
}

//--- this-in-member-function-and-initializer.cpp
#include <concepts>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <utility>
#include <vector>
struct S {
    int32_t a = 3;
    int32_t b = this->a + 1;
    S* self = this;
    int32_t get() const { return this->b; }
};
int32_t main() {
    S s;
    std::println("{} {}", s.get(), s.self == &s);
    return 0;
}

//--- this-in-static-member-function.cpp
#include <cstdint>
struct S {
    static int32_t f() { return this == nullptr ? 0 : 1; }
};
int32_t main() { return 0; }

//--- this-outside-a-class.cpp
#include <cstdint>
int32_t f() { return this == nullptr ? 0 : 1; }
int32_t main() { return 0; }

//--- paren1-same-value-category.cpp
#include <concepts>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <utility>
#include <vector>
int32_t main() {
    int32_t x = 1;
    (x) = 2;
    ((x)) += 3;
    decltype((x)) r = x;
    r = 9;
    std::println("{} {}", x, std::same_as<decltype((x)), int32_t&>);
    return 0;
}

//--- id3-member-without-object-evaluated.cpp
#include <cstdint>
struct S {
    int32_t m = 0;
    static int32_t f() { return m; }
};
int32_t main() {
    int32_t z = S::m;
    return 0;
}

//--- id3-member-without-object-unevaluated.cpp
#include <concepts>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <utility>
#include <vector>
struct S {
    int32_t m = 0;
    static constexpr int32_t k = 5;
    static bool f() { decltype(m) x = 1; return std::same_as<decltype(x), int32_t>; }
};
int32_t main() {
    decltype(S::m) x = 4;
    std::println("{} {} {}", x, std::same_as<decltype((S::m)), int32_t&>, std::same_as<decltype(S::k), const int32_t>);
    std::println("{} {}", S::f(), requires { S::m; });
    return 0;
}

//--- id3-unevaluated-still-checks-access.cpp
#include <cstdint>
struct P {
private:
    int32_t h = 0;
};
int32_t main() {
    decltype(P::h) y = 1;
    return 0;
}

//--- unqual4-implicit-move-on-return.cpp
#include <concepts>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <utility>
#include <vector>
struct M {
    M() {}
    M(const M&) { std::println("copy"); }
    M(M&&) { std::println("move"); }
};
M by_value(M m) { return m; }
M conditional(bool c) { M a; M b; return c ? a : b; }
M by_rvalue_ref(M&& r) { return r; }
int32_t main() {
    by_value(M{});
    conditional(true);
    by_rvalue_ref(M{});
    return 0;
}

//--- qual-static-member-through-class.cpp
#include <concepts>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <utility>
#include <vector>
struct S {
    static constexpr int32_t k = 5;
    int32_t m = 6;
    int32_t get() const { return S::m; }
};
int32_t main() {
    S s;
    std::println("{} {} {}", S::k, s.get(), &S::k == &S::k);
    return 0;
}

//--- qual-base-member-in-member-function.cpp
#include <concepts>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <utility>
#include <vector>
struct B {
    virtual int32_t f() const { return 1; }
    int32_t b = 10;
    std::string s = "hi";
};
struct D : B {
    int32_t b = 20;
    int32_t f() const override { return B::f() + 1 + B::b + D::b; }
    void set() {
        B::b = 5;
        auto l = [this] { return B::b + D::b; };
        std::println("{} {}", l(), B::s);
    }
};
constexpr int32_t at_compile_time() { D d; d.B::b = 1; return d.f(); }
int32_t main() {
    D d;
    std::println("{}", d.f());
    d.set();
    std::println("{}", at_compile_time());
    return 0;
}

//--- qual3-decltype-nested-name.cpp
#include <concepts>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <utility>
#include <vector>
struct S {
    static constexpr int32_t k = 5;
    using type = int32_t;
    struct In { using deep = double; };
};
constexpr S s{};
decltype(s)::type g() { return 3; }
template<int32_t N> int32_t value() { return N; }
int32_t main() {
    S t;
    std::vector<decltype(t)::type> v = {7};
    std::println("{} {} {}", v[0], std::same_as<decltype(t)::type, int32_t>, value<decltype(t)::k>());
    decltype(t)::type a = 3;
    const decltype(t)::type* p = &a;
    decltype(t)::In::deep d = 1.5;
    std::println("{} {} {} {} {}", a, *p, d, decltype(t)::k, g());
    return 0;
}

//--- qual-operator-function-id.cpp
#include <concepts>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <utility>
#include <vector>
struct B {
    int32_t b = 0;
    B& operator=(const B& o) { std::println("B="); b = o.b; return *this; }
};
struct D : B {
    int32_t d = 0;
    D& operator=(const D& o) { B::operator=(o); this->B::operator=(o); d = o.d; return *this; }
};
struct V {
    int32_t x = 0;
    int32_t operator()(int32_t y) const { return x + y; }
};
V operator+(V a, V b) { return V{a.x + b.x}; }
bool operator==(V a, V b) { return a.x == b.x; }
int32_t main() {
    D a;
    D c;
    c.b = 3;
    c.d = 4;
    a = c;
    V v = operator+(V{1}, V{2});
    V* p = &v;
    std::println("{} {} {} {} {} {}", a.b, a.d, v.x, operator==(v, V{3}), v.operator()(4), p->operator()(5));
    return 0;
}

//--- dtor-explicit-call.cpp
#include <concepts>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <utility>
#include <vector>
struct D { ~D() { std::println("~D"); } };
int32_t main() {
    std::optional<D> o;
    o.emplace();
    D* p = &*o;
    p->~D();
    return 0;
}

//--- lambda2-closure-types-are-unique.cpp
#include <concepts>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <utility>
#include <vector>
int32_t main() {
    auto a = [] { return 1; };
    auto b = [] { return 1; };
    decltype(a) c = a;
    std::println("{} {}", std::same_as<decltype(a), decltype(b)>, c());
    return 0;
}

//--- lambda4-specifiers-at-most-once.cpp
#include <cstdint>
int32_t main() {
    auto f = [](int32_t x) constexpr consteval { return x; };
    return 0;
}

//--- lambda-closure8-to-function-pointer.cpp
#include <concepts>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <utility>
#include <vector>
using Unary = int32_t (*)(int32_t);
int32_t main() {
    Unary f = [](int32_t x) { return x + 1; };
    std::println("{}", f(4));
    return 0;
}

//--- lambda-closure9-generic-to-function-pointer.cpp
#include <concepts>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <utility>
#include <vector>
using Unary = int32_t (*)(int32_t);
int32_t main() {
    Unary f = [](auto x) { return x * 2; };
    std::println("{}", f(4));
}

//--- lambda-closure13-default-constructor-and-assignment.cpp
#include <concepts>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <utility>
#include <vector>
int32_t main() {
    auto a = [] { return 1; };
    decltype(a) d;
    d = a;
    int32_t x = 1;
    auto b = [x] { return x; };
    decltype(b) e;
    return 0;
}

//--- lambda-closure5-static-call-operator.cpp
#include <concepts>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <utility>
#include <vector>
int32_t main() {
    auto f = [](int32_t x) static { return x * 3; };
    std::println("{} {}", f(2), decltype(f)::operator()(3));
    return 0;
}

//--- lambda-constexpr-by-default.cpp
#include <cstdint>
constexpr auto square = [](int32_t n) { return n * n; };
static_assert(square(4) == 16);
int32_t main() { return 0; }

//--- lambda-consteval.cpp
#include <cstdint>
int32_t main() {
    int32_t n = 2;
    auto f = [](int32_t x) consteval { return x; };
    return f(n);
}

//--- lambda-requires-clause.cpp
#include <concepts>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <utility>
#include <vector>
template<typename T> concept Int = std::same_as<T, int32_t> || std::same_as<T, int64_t>;
template<typename T> concept Float = std::same_as<T, double>;
template<typename... Fs> struct overloaded : Fs... { using Fs::operator()...; };
int32_t main() {
    auto f = []<typename T>(T x) requires (sizeof(T) == 4) { return x; };
    auto g = [](auto x) -> int32_t requires Int<decltype(x)> { return int32_t(x) + 1; };
    auto h = []<typename T> requires Float<T> (T x) { return x * 2.0; };
    overloaded o{[](auto x) requires Int<decltype(x)> { return 1; },
                 [](auto x) requires Float<decltype(x)> { return 2; }};
    std::println("{} {} {} {} {}", f(3), g(int64_t(4)), h(1.5), o(1), o(1.0));
    return 0;
}

//--- lambda-requires-clause-not-satisfied.cpp
#include <concepts>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <utility>
#include <vector>
template<typename T> concept Int = std::same_as<T, int32_t>;
int32_t main() {
    auto g = [](auto x) requires Int<decltype(x)> { return 1; };
    return g(1.5);
}

//--- lambda-requires-clause-in-template.cpp
#include <concepts>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <utility>
#include <vector>
template<typename T> int32_t pick(T v) {
    auto f = [v]() requires (sizeof(T) == 4) { return 4; };
    auto g = [](auto x) requires (sizeof(T) == sizeof(decltype(x))) { return 1; };
    return f() + g(v);
}
template<typename T> int32_t wide(T v) {
    auto f = [v]() requires (sizeof(T) == 4) { return 4; };
    return f();
}
int32_t main() {
    std::println("{}", pick(int32_t(7)));
    return wide(int64_t(1));
}

//--- lambda-requires-clause-without-template.cpp
#include <cstdint>
int32_t main() {
    auto f = [] requires true { return 1; };
    return 0;
}

//--- lambda-in-default-member-initializer.cpp
#include <concepts>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <utility>
#include <vector>
struct S {
    std::function<int32_t()> f = [] { return 7; };
};
int32_t main() { return 0; }

//--- lambda-in-decltype.cpp
#include <cstdint>
using L = decltype([] { return 1; });
int32_t main() { return 0; }

//--- capture2-redundant-with-default.cpp
#include <cstdint>
int32_t main() {
    int32_t x = 1;
    auto a = [&, &x] { return x; };
    auto b = [=, x] { return x; };
    return 0;
}

//--- capture2-twice.cpp
#include <cstdint>
int32_t main() {
    int32_t x = 1;
    auto a = [x, x] { return x; };
    return 0;
}

//--- capture2-this-with-default.cpp
#include <concepts>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <utility>
#include <vector>
struct S {
    int32_t v = 3;
    int32_t f() {
        auto a = [=, this] { return v; };
        auto b = [&, this] { return v; };
        auto c = [*this]() mutable { v = 9; return v; };
        return a() + b() + c() + v;
    }
};
int32_t main() { S s; std::println("{}", s.f()); return 0; }

//--- capture4-variable-outside-functions.cpp
#include <cstdint>
constinit int32_t g = 1;
int32_t main() {
    auto a = [g] { return g; };
    return 0;
}

//--- capture5-capture-and-parameter.cpp
#include <cstdint>
int32_t main() {
    int32_t x = 1;
    auto a = [x](int32_t x) { return x; };
    return 0;
}

//--- capture6-init-capture-forms.cpp
#include <concepts>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <utility>
#include <vector>
template<typename... Ts> int32_t sum(Ts... xs) {
    auto f = [...ys = xs] { return (ys + ... + 0); };
    return f();
}
int32_t main() {
    int32_t a = 1;
    auto f = [x = a + 1, y = a + 2, &r = a] { r = 10; return x + y; };
    std::unique_ptr<int32_t> p = std::make_unique<int32_t>(5);
    auto g = [q = std::move(p)] { return *q; };
    int32_t first = f();
    std::println("{} {} {} {} {}", first, a, g(), p == nullptr, sum(1, 2, 3));
    return 0;
}

//--- capture6-init-capture-brackets.cpp
#include <cstdint>
template<typename... Ts> int32_t sum(Ts... xs) {
    auto f = [...ys{xs}] { return (ys + ... + 0); };
    return f();
}
int32_t main() {
    int32_t a = 1;
    auto f = [x{a + 1}] { return x; };
    auto g = [x(a + 1)] { return x; };
    auto h = [&r{a}] { return r; };
    return f() + g() + h() + sum(1, 2);
}

//--- capture6-init-capture-one-value.cpp
#include <cstdint>
int32_t main() {
    int32_t a = 1;
    auto f = [x{a, a}] { return x; };
    return 0;
}

//--- capture10-copy-is-made-when-the-lambda-is.cpp
#include <concepts>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <utility>
#include <vector>
int32_t main() {
    int32_t x = 1;
    auto f = [x]() mutable { x += 10; return x; };
    x = 100;
    int32_t a = f();
    int32_t b = f();
    std::println("{} {} {}", a, b, x);
    return 0;
}

//--- capture14-nested-lambda-captures-from-enclosing.cpp
#include <concepts>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <utility>
#include <vector>
int32_t main() {
    int32_t x = 1;
    auto outer = [&] {
        auto inner = [=] { return x + 1; };
        x = 5;
        return inner();
    };
    int32_t r = outer();
    std::println("{} {}", r, x);
    return 0;
}

//--- capture15-initialization-order.cpp
#include <concepts>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <utility>
#include <vector>
int32_t f() { std::println("f"); return 1; }
int32_t main() {
    int32_t a = 0;
    auto l = [x = f(), y = (a = 5)] { return x + y; };
    int32_t r = l();
    std::println("{} {}", r, a);
    return 0;
}

//--- capture-implicit-this.cpp
#include <cstdint>
struct S {
    int32_t v = 3;
    int32_t f() {
        auto a = [=] { return v; };
        return a();
    }
};
int32_t main() { return 0; }

//--- fold2-forms.cpp
#include <concepts>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <utility>
#include <vector>
template<typename... Ts> auto sum(Ts... xs) { return (xs + ...); }
template<typename... Ts> auto lsub(Ts... xs) { return (... - xs); }
template<typename... Ts> auto rsub(Ts... xs) { return (xs - ...); }
template<typename... Ts> bool all(Ts... xs) { return (xs && ...); }
template<typename... Ts> bool any(Ts... xs) { return (... || xs); }
template<typename... Ts> int32_t bsum(Ts... xs) { return (100 - ... - xs); }
template<typename... Ts> void print(Ts... xs) { (std::print("[{}]", xs), ...); std::println(""); }
int32_t main() {
    std::println("{} {} {} {} {} {} {} {}", sum(1, 2, 3), lsub(10, 2, 3), rsub(10, 2, 3), all(), any(), all(true, false), bsum(1, 2), bsum());
    print(1, 2.5, 'c');
    return 0;
}

//--- fold1-operand-is-one-term.cpp
#include <cstdint>
template<typename... Ts> int32_t f(Ts... xs) {
    return (xs * 2 + ...);
}
int32_t main() { return f(1, 2); }

//--- fold3-same-operator.cpp
#include <cstdint>
template<typename... Ts> int32_t f(Ts... xs) {
    return (1 + ... - xs);
}
int32_t main() { return f(1, 2); }

//--- fold-empty-pack.cpp
#include <cstdint>
template<typename... Ts> int32_t sum(Ts... xs) {
    return (xs + ...);
}
int32_t main() { return sum(); }

//--- req-kinds-of-requirements.cpp
#include <concepts>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <utility>
#include <vector>
struct A { using type = int32_t; int32_t n = 0; int32_t size() const { return 3; } };
struct B { int32_t size() const { return 3; } };
template<typename T> concept Sized = requires(const T& t) {
    typename T::type;
    t.size();
    { t.size() } -> std::same_as<int32_t>;
    requires sizeof(T) >= 4;
};
int32_t main() {
    constexpr bool r = requires { 1 + 1; };
    std::println("{} {} {} {}", Sized<A>, Sized<B>, r, requires { requires false; });
    return 0;
}

//--- req2-operands-not-evaluated.cpp
#include <concepts>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <utility>
#include <vector>
int32_t f() { std::println("called"); return 1; }
int32_t main() {
    std::println("{}", requires { f(); });
    return 0;
}

//--- req4-no-default-argument.cpp
#include <cstdint>
template<typename T> concept C = requires(T t = T{}) { t; };
int32_t main() { return 0; }

//--- req4-no-ellipsis.cpp
#include <cstdint>
template<typename T> concept C = requires(T t, ...) { t; };
int32_t main() { return 0; }

//--- req5-invalid-outside-template.cpp
#include <concepts>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <utility>
#include <vector>
struct A { int32_t size() const { return 3; } };
template<typename T> bool has_size() { return requires(T t) { t.size(); }; }
int32_t main() {
    std::println("{} {}", has_size<A>(), has_size<int32_t>());
    std::println("{}", requires(A a) { a.nothing(); });
    return 0;
}

//--- req-compound-noexcept.cpp
#include <cstdint>
template<typename T> concept C = requires(T t) {
    { t.f() } noexcept;
};
int32_t main() { return 0; }
