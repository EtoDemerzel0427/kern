// The C++ twins of test/audit/dcl-init.kn, for utils/audit.py --cxx.

//--- general1-parenthesized.cpp
#include <cstdint>
struct A { int32_t x; int32_t y; };
int main() {
    int32_t c(3);
    A a(1, 2);
    return 0;
}

//--- general1-functional-is-the-same.cpp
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
#include <type_traits>
#include <typeinfo>
#include <unordered_map>
#include <utility>
#include <vector>
struct A { int32_t x; int32_t y = 7; };
int main() {
    auto a = A(1, 2);
    auto b = A(1);
    auto c = A();
    std::println("{} {} {} {} {}", a.y, b.y, c.x, int32_t(), int32_t{});
}

//--- general5-extern-in-a-block.cpp
#include <cstdint>
int main() {
    extern int32_t x = 3;
    return 0;
}

//--- general6-zero.cpp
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
#include <type_traits>
#include <typeinfo>
#include <unordered_map>
#include <utility>
#include <vector>
struct A { int32_t x; double d; bool b; int32_t* p; A* q; };
struct N { std::string s; A a; std::array<int32_t, 3> r; };
struct V { int32_t k; virtual int32_t f() { return k; } };
struct P {
    int32_t g() const { return k; }
private:
    int32_t k;
};
enum class E { a, b };
int main() {
    A a{};
    N n{};
    auto t = N();
    V v{};
    P p{};
    E e{};
    const char* s{};
    std::array<A, 2> z{};
    std::println("{} {} {} {} {}", a.x, a.d, a.b, a.p == nullptr, a.q == nullptr);
    std::println("{} {} {} {} {}", n.a.x, n.r[2], t.r[1], v.f(), p.g());
    std::println("{} {} {}", e == E::a, s == nullptr, z[1].x);
}

//--- general7-left-without-a-value.cpp
#include <cstdint>
struct A { int32_t x; };
struct C { A a; };
int main() {
    A a;
    C c;
    int32_t k;
    int32_t* q;
    return 0;
}

//--- general8-const-default.cpp
#include <cstdint>
struct A { int32_t x = 1; int32_t y = 2; };
struct B { int32_t x; B() : x{4} {} };
struct C { B b; };
struct D { };
struct E : public A { };
struct F { D d; };
int main() {
    const A a;
    const B b;
    const C c;
    const D d;
    const E e;
    const F f;
    return a.x + b.x + c.b.x + e.y - 11;
}

//--- general8-const-needs-values.cpp
#include <cstdint>
struct A { int32_t x; };
int main() {
    const A a;
    const int32_t k;
    return 0;
}

//--- general9-constructor-that-is-provided.cpp
#include <cstdint>
struct A { int32_t x = 5; A() {} };
struct B { A a; int32_t n; };
int main() {
    B b{};
    return b.a.x + b.n - 5;
}

//--- general10-references.cpp
#include <cstdint>
struct R { int32_t& r; };
struct Q { R r; };
int main() {
    R a{};
    Q q{};
    R b;
    int32_t& z{};
    int32_t& w;
    auto g = R();
    return 0;
}

//--- general16-no-copy-of-a-temporary.cpp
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
#include <type_traits>
#include <typeinfo>
#include <unordered_map>
#include <utility>
#include <vector>
struct S {
    int32_t v;
    S(int32_t x) : v{x} {}
    S(const S&) = delete;
};
struct T { operator S() const { return S(9); } };
S make(int32_t k) { return k; }
int main() {
    S s = 3;
    S t = T{};
    S w = S(S(S(4)));
    std::println("{} {} {} {}", s.v, t.v, w.v, make(8).v);
}

//--- general16-explicit-constructor.cpp
#include <cstdint>
struct U { int32_t v; explicit U(int32_t x) : v{x} {} };
int main() {
    U u{5};
    U bad = 5;
    return 0;
}

//--- general16-narrowing-in-parentheses.cpp
#include <cstdint>
struct A { int32_t x; };
int main() {
    auto b = A(1.5);
    return 0;
}

//--- general16-deleted-conversion.cpp
#include <cstdint>
struct N {
    N(int32_t x) {}
    N(bool b) = delete;
};
int main() {
    N a = 1;
    N n = false;
    return 0;
}

//--- general16-nullptr-to-bool.cpp
int main() {
    bool b{nullptr};
    return 0;
}

//--- general21-same-member-twice.cpp
#include <cstdint>
struct A { int32_t x; int32_t y; };
int main() {
    A a{.x = 1, .x = 2};
    return 0;
}

//--- aggr1-not-an-aggregate.cpp
#include <cstdint>
struct A { A() {} int32_t x = 1; };
struct B { virtual int32_t f() { return 1; } int32_t x = 1; };
struct C {
    int32_t x = 1;
private:
    int32_t y = 1;
};
struct E { E() = default; int32_t x = 1; };
int main() {
    A a{1};
    B b{1};
    C c{1};
    E e{1};
    return 0;
}

//--- aggr3-designated.cpp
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
#include <type_traits>
#include <typeinfo>
#include <unordered_map>
#include <utility>
#include <vector>
int32_t p(int32_t x) {
    std::println("p{}", x);
    return x;
}
struct Base { int32_t b = 8; };
struct A : public Base {
    int32_t x;
    std::string s;
    int32_t y = x + 1;
    int32_t z;
};
A make() { return A{.x = 5, .z = 6}; }
struct Pair { int32_t j; int32_t k; };
constexpr Pair q{.k = 3};
static_assert(q.j == 0 && q.k == 3);
constinit Pair g{.k = 4,};
struct Holder {
    Pair inner{.j = 6};
    Pair other;
    Holder() : other{.k = 7} {}
};
int main() {
    A a{.x = p(1), .s = "hi", .z = p(2)};
    std::println("{} {} {} {} {}", a.b, a.x, a.s, a.y, a.z);
    A b = A{.y = 4};
    std::println("{} [{}] {} {}", b.x, b.s, b.y, b.z);
    std::println("{} {} {} {}", make().y, make().z, g.j, g.k);
    Holder h;
    std::println("{} {} {} {}", h.inner.j, h.inner.k, h.other.j, h.other.k);
}

//--- aggr3-designated-template.cpp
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
#include <type_traits>
#include <typeinfo>
#include <unordered_map>
#include <utility>
#include <vector>
template <typename T>
struct Box { T a; T b; int32_t n = 3; };
template <typename T>
Box<T> make(T v) { return Box<T>{.b = v}; }
int main() {
    auto x = Box{.a = 1.5, .b = 2.5};
    std::println("{} {} {} {}", x.b, x.n, make(4).b, make(2.5).a);
}

//--- aggr3-designated-wrong.cpp
#include <cstdint>
struct Base { int32_t b = 8; };
struct A : public Base { int32_t x; int32_t y; };
struct C { int32_t x; C(int32_t k) : x{k} {} };
struct R { int32_t n; int32_t& r; };
struct P {
    int32_t a;
private:
    int32_t b = 1;
};
int main() {
    A c{.q = 1};
    A d{.b = 1};
    A e{.x = 1.5};
    C i{.x = 1};
    int32_t j{.x = 1};
    R k{.n = 1};
    P m{.a = 1};
    return 0;
}

//--- aggr3-designated-order.cpp
#include <cstdint>
struct A { int32_t x; int32_t y; };
int main() {
    A a{.y = 2, .x = 1};
    return 0;
}

//--- aggr3-designated-mixed.cpp
#include <cstdint>
struct A { int32_t x; int32_t y; };
int main() {
    A h{.x = 1, 2};
    return 0;
}

//--- aggr4-designated-braces.cpp
#include <cstdint>
struct A { int32_t x; int32_t y; };
int main() {
    A n{.x{1}};
    return 0;
}

//--- aggr4-nested.cpp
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
#include <type_traits>
#include <typeinfo>
#include <unordered_map>
#include <utility>
#include <vector>
struct A {
    int32_t x;
    struct B { int32_t i; int32_t j; };
    B b;
};
struct base1 { int32_t b1; int32_t b2 = 42; };
struct base2 { int32_t b3; base2() : b3{42} {} };
struct derived : public base1, public base2 { int32_t d; };
int main() {
    A a{1, A::B{2, 3}};
    std::println("{} {} {}", a.x, a.b.i, a.b.j);
    derived d1{base1{1, 2}, base2{}, 4};
    derived d2{base1{}, base2{}, 4};
    std::println("{} {} {} {}", d1.b1, d1.b2, d1.b3, d1.d);
    std::println("{} {} {} {}", d2.b1, d2.b2, d2.b3, d2.d);
}

//--- aggr4-nested-without-a-type.cpp
#include <cstdint>
struct B { int32_t i; int32_t j; };
struct A { int32_t x; B b; };
int main() {
    A a{1, {2, 3}};
    return 0;
}

//--- aggr5-left-out.cpp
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
#include <type_traits>
#include <typeinfo>
#include <unordered_map>
#include <utility>
#include <vector>
struct S { int32_t a; const char* b; int32_t c; char d = b[a]; };
struct D { D(int32_t x) {} };
struct H { int32_t n; std::vector<int32_t> v; };
int main() {
    S ss{1, "asdf"};
    H h{4};
    std::println("{} {} {}", ss.c, ss.d, h.v.size());
}

//--- aggr5-left-out-wrong.cpp
#include <cstdint>
struct D { D(int32_t x) {} };
struct H { int32_t n; D d; };
int main() {
    H h{4};
    H i{.n = 4};
    return 0;
}

//--- aggr7-order.cpp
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
#include <type_traits>
#include <typeinfo>
#include <unordered_map>
#include <utility>
#include <vector>
int32_t p(int32_t x) {
    std::println("{}", x);
    return x;
}
struct A { int32_t a; int32_t b; int32_t c = p(9); };
struct C { C(int32_t a, int32_t b, int32_t c) {} };
int main() {
    A a{p(1), p(2)};
    C c{p(3), p(4), p(5)};
    std::vector<int32_t> v = {p(6), p(7)};
}

//--- aggr9-destructor.cpp
#include <cstdint>
struct P {
protected:
    ~P() {}
};
struct Q : public P { int32_t n; };
int main() {
    Q r{};
    return 0;
}

//--- aggr11-static-member.cpp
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
#include <type_traits>
#include <typeinfo>
#include <unordered_map>
#include <utility>
#include <vector>
struct A { int32_t i; inline static constinit int32_t s = 9; int32_t j; };
int main() {
    A a{1, 2};
    std::println("{} {}", a.j, A::s);
}

//--- aggr12-too-many.cpp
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
#include <type_traits>
#include <typeinfo>
#include <unordered_map>
#include <utility>
#include <vector>
struct P { int32_t x; int32_t y; };
int main() {
    P p{1, 2, 3};
    std::array<int32_t, 3> a = {1, 2, 3, 4};
    return 0;
}

//--- aggr13-default-needs-itself.cpp
#include <cstdint>
struct B {
    int32_t n = B{}.n;
};
int main() { return 0; }

//--- aggr13-default-needs-itself-for-another-member.cpp
#include <cstdint>
struct K {
    int32_t z = 1;
    int32_t y = K{2}.z;
};
int main() { return 0; }

//--- aggr13-default-given.cpp
#include <cstdint>
struct C { int32_t k = 1; int32_t j = C{.j = 5}.j; };
int main() {
    C c{};
    return c.j - 5;
}

//--- aggr14-empty-member.cpp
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
#include <type_traits>
#include <typeinfo>
#include <unordered_map>
#include <utility>
#include <vector>
struct S { };
struct A { S s1; int32_t i1; S s2; int32_t i2; S s3; int32_t i3; };
int main() {
    S s;
    A a{S{}, 0, s, 5};
    std::println("{} {}", a.i2, a.i3);
}

//--- aggr16-brace-elision.cpp
#include <cstdint>
struct P { int32_t x; int32_t y; };
struct Q { P a; P b; };
int main() {
    Q q{1, 2, 3, 4};
    return 0;
}

//--- aggr20-union.cpp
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
#include <type_traits>
#include <typeinfo>
#include <unordered_map>
#include <utility>
#include <vector>
union U { int32_t a; double d; const char* b; };
constexpr U k{.d = 1.5};
static_assert(k.d == 1.5);
int main() {
    U a{1};
    U b = a;
    U f{.d = 2.5};
    U g = U{.b = nullptr};
    std::println("{} {} {}", b.a, f.d, g.b == nullptr);
}

//--- aggr20-union-wrong.cpp
#include <cstdint>
union U { int32_t a; double d; };
int main() {
    U c = 1;
    U d{0, 1.5};
    U e{1.5};
    U g{.a = 1, .d = 1.5};
    return 0;
}

//--- string1-char-array.cpp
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
#include <type_traits>
#include <typeinfo>
#include <unordered_map>
#include <utility>
#include <vector>
int main() {
    std::array<char, 4> a{"ab"};
    return 0;
}

//--- ref3-missing.cpp
#include <cstdint>
int main() {
    int32_t& r;
    return 0;
}

//--- ref5-lvalue.cpp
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
#include <type_traits>
#include <typeinfo>
#include <unordered_map>
#include <utility>
#include <vector>
struct A { int32_t n = 1; };
struct B : public A {
    int32_t v = 5;
    operator int32_t&() { return v; }
};
template <typename T>
struct Ref {
    T* p;
    operator T&() const { return *p; }
};
void add(int32_t& x) { x += 1; }
void add(double& x) { x += 1.0; }
int main() {
    B b;
    A& ra = b;
    const A& rca = b;
    int32_t& ir = b;
    ir = 9;
    add(b);
    std::string s = "a";
    Ref<std::string> r{&s};
    std::string& t = r;
    t += "b";
    std::println("{} {} {} {}", ra.n, rca.n, b.v, s);
}

//--- ref5-lvalue-wrong.cpp
#include <cstdint>
struct Y {
    int32_t k = 1;
    operator const int32_t&() const { return k; }
};
int main() {
    const double cd = 1.0;
    int32_t i = 2;
    Y y;
    double& rd2 = 2.0;
    double& rd3 = i;
    double& rd4 = cd;
    int32_t& c = y;
    return 0;
}

//--- ref5-rvalue.cpp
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
#include <type_traits>
#include <typeinfo>
#include <unordered_map>
#include <utility>
#include <vector>
struct A { int32_t n = 1; };
struct B : public A { };
B f() { return B{}; }
struct X { operator B() { return B{}; } };
int main() {
    const A& a = f();
    A&& r = f();
    X x;
    B&& z = x;
    int32_t i = 42;
    int32_t&& rr = static_cast<int32_t&&>(i);
    rr = 1;
    std::println("{} {} {} {}", a.n, r.n, z.n, i);
}

//--- ref5-rvalue-to-a-base.cpp
#include <cstdint>
struct A { int32_t n = 1; };
struct B : public A { };
struct X { operator B() { return B{}; } };
int main() {
    X x;
    const A& q = x;
    return 0;
}

//--- ref5-rvalue-wrong.cpp
#include <cstdint>
struct Banana { int32_t n = 1; };
struct Alaska {
    Banana b;
    operator Banana&() { return b; }
};
struct X {
    int32_t k = 1;
    operator int32_t&() { return k; }
};
int main() {
    double d = 2.0;
    X x;
    double&& r = d;
    Banana&& b = Alaska{};
    int32_t&& i = x;
    return 0;
}

//--- ref5-const-temporary.cpp
#include <cstdint>
struct Banana { int32_t n = 1; };
const Banana make() { return Banana{}; }
int main() {
    Banana&& b = make();
    b.n = 3;
    return b.n - 3;
}

//--- ref5-widened.cpp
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
#include <type_traits>
#include <typeinfo>
#include <unordered_map>
#include <utility>
#include <vector>
int main() {
    int32_t i = 2;
    const int64_t& l = i;
    int64_t&& m = i;
    i = 4;
    m = 7;
    std::println("{} {} {}", i, l, m);
}

//--- ref5-list.cpp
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
#include <type_traits>
#include <typeinfo>
#include <unordered_map>
#include <utility>
#include <vector>
struct A { int32_t x; int32_t y; };
int main() {
    const std::vector<int32_t>& v = {1, 2};
    std::println("{}", v.size());
}

//--- list1-places.cpp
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
#include <type_traits>
#include <typeinfo>
#include <unordered_map>
#include <utility>
#include <vector>
struct A { int32_t x; int32_t y; };
void f(A a) {}
A g() {
    return {1, 2};
}
int main() {
    f({1, 2});
    A a{};
    a = {3, 4};
    a = {};
    return 0;
}

//--- list1-list-expression.cpp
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
#include <type_traits>
#include <typeinfo>
#include <unordered_map>
#include <utility>
#include <vector>
size_t count(const std::vector<int32_t>& v) { return v.size(); }
std::vector<std::string> names() { return std::vector<std::string>{{"a", "b", "z"}}; }
struct S {
    std::vector<int32_t> v;
    std::string s{{'x', 'y'}};
    S(int32_t a) : v{{a, 2, 3}} {}
};
int main() {
    std::println("{} {}", count(std::vector<int32_t>{{1, 2, 3}}), names().size());
    std::vector<int32_t> w{{3, 5}};
    w = std::vector<int32_t>{{4, 5, 6, 7}};
    S s{7};
    std::println("{} {} {}", w.size(), s.v[0], s.s);
    std::array<int32_t, 3> a{{1, 2, 3}};
    std::println("{}", a[2]);
}

//--- list1-list-of-two-strings.cpp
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
#include <type_traits>
#include <typeinfo>
#include <unordered_map>
#include <utility>
#include <vector>
int main() {
    std::vector<std::string> v = std::vector<std::string>{{"a", "b"}};
    std::println("{} {}", v.size(), v[1]);
}

//--- list1-list-expression-wrong.cpp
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
#include <type_traits>
#include <typeinfo>
#include <unordered_map>
#include <utility>
#include <vector>
struct P { int32_t x; };
int main() {
    P p{{1}};
    std::vector<int32_t> v{1, 2, 3};
    return 0;
}

//--- list1-two-braces-for-a-number.cpp
#include <cstdint>
int main() {
    int32_t i{{1}};
    return 0;
}

//--- list1-initializer-list-of-a-list.cpp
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
#include <type_traits>
#include <typeinfo>
#include <unordered_map>
#include <utility>
#include <vector>
int main() {
    std::initializer_list<int32_t> l{{1, 2}};
    return 0;
}

//--- list3-aggregate-after-equals.cpp
#include <cstdint>
struct A { int32_t x; int32_t y; };
int main() {
    A a = {1, 2};
    A b = {.x = 1};
    int32_t c = {1};
    return 0;
}

//--- list3-same-class.cpp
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
#include <type_traits>
#include <typeinfo>
#include <unordered_map>
#include <utility>
#include <vector>
struct A { int32_t x; };
struct D : public A { int32_t y; };
struct H { A a; };
int main() {
    A a{3};
    A b{a};
    D d{a, 4};
    A c{d};
    H h{a};
    std::println("{} {} {} {}", b.x, d.x, c.x, h.a.x);
}

//--- list3-empty.cpp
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
#include <type_traits>
#include <typeinfo>
#include <unordered_map>
#include <utility>
#include <vector>
struct S {
    int32_t w;
    S(std::initializer_list<int32_t> l) : w{3} {}
    S() : w{1} {}
};
int main() {
    S t{};
    S u = {1};
    std::vector<int32_t> v = {};
    std::println("{} {} {}", t.w, u.w, v.size());
}

//--- list3-empty-after-equals.cpp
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
#include <type_traits>
#include <typeinfo>
#include <unordered_map>
#include <utility>
#include <vector>
struct S {
    int32_t w;
    S(std::initializer_list<int32_t> l) : w{3} {}
    S() : w{1} {}
};
int main() {
    S s = {};
    std::println("{}", s.w);
}

//--- list3-best-constructor.cpp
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
#include <type_traits>
#include <typeinfo>
#include <unordered_map>
#include <utility>
#include <vector>
struct S {
    int32_t w;
    S(std::initializer_list<double> l) : w{1} {}
    S(std::initializer_list<int32_t> l) : w{2} {}
};
int main() {
    S s = {1.0, 2.0};
    S t = {1, 2};
    std::println("{} {}", s.w, t.w);
}

//--- list3-direct-does-not-prefer-lists.cpp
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
#include <type_traits>
#include <typeinfo>
#include <unordered_map>
#include <utility>
#include <vector>
int main() {
    std::vector<int32_t> v{3, 5};
    std::println("{}", v.size());
}

//--- list3-inside-a-list.cpp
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
#include <type_traits>
#include <typeinfo>
#include <unordered_map>
#include <utility>
#include <vector>
struct P { int32_t x; int32_t y = 9; };
struct Q { P p; std::vector<int32_t> v; };
int main() {
    std::vector<std::vector<int32_t>> v = {{3, 5}, {2}, {}};
    std::println("{} {} {}", v[0].size(), v[1].size(), v[2].size());
    std::vector<std::string> s = {{'a', 'b'}, "z", {}};
    std::println("{} {} [{}]", s[0], s[1], s[2]);
    std::vector<Q> q = {{{1, 2}, {3, 4}}, {{5}, {}}, {}};
    std::println("{} {} {} {} {}", q[0].p.y, q[0].v.size(), q[1].p.x, q[1].p.y, q[2].p.y);
    std::unordered_map<std::string, P> m = {{"a", {1, 2}}, {"b", {.x = 4}}};
    std::println("{} {}", m["a"].y, m["b"].y);
    std::vector<P> d = {{.x = 1}, {.x = 2, .y = 3}};
    std::println("{} {}", d[0].y, d[1].y);
}

//--- list3-inside-a-list-constructor.cpp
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
#include <type_traits>
#include <typeinfo>
#include <unordered_map>
#include <utility>
#include <vector>
struct K { int32_t n; explicit K(int32_t x) : n{x} {} };
int main() {
    std::vector<K> v = {{1}, K{2}};
    return 0;
}

//--- list3-inside-a-list-two-arguments.cpp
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
#include <type_traits>
#include <typeinfo>
#include <unordered_map>
#include <utility>
#include <vector>
struct K { int32_t n; K(int32_t x, int32_t y) : n{x + y} {} };
int main() {
    std::vector<K> v = {{1, 2}};
    return 0;
}

//--- list3-enum.cpp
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
#include <type_traits>
#include <typeinfo>
#include <unordered_map>
#include <utility>
#include <vector>
enum class H : uint32_t { Invalid = 0 };
int main() {
    H a = H(42);
    std::println("{}", static_cast<uint32_t>(a));
    H h{42};
}

//--- list3-enum-wrong.cpp
#include <cstdint>
enum class H : uint8_t { Invalid = 0 };
struct A { H b; };
void f(H h) {}
int main() {
    H c = {42};
    H e{-1};
    H k = 42;
    H z{1.5};
    f(42);
    return 0;
}

//--- list3-scalars.cpp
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
#include <type_traits>
#include <typeinfo>
#include <unordered_map>
#include <utility>
#include <vector>
int main() {
    int32_t j{1};
    int32_t k{};
    int32_t** pp{};
    std::println("{} {} {}", j, k, pp == nullptr);
}

//--- list5-initializer-list.cpp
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
#include <type_traits>
#include <typeinfo>
#include <unordered_map>
#include <utility>
#include <vector>
struct X {
    size_t n;
    X(std::initializer_list<double> v) : n{v.size()} {}
};
int main() {
    std::initializer_list<int32_t> i3 = {1, 2, 3};
    X x = {1.0, 2.0};
    int32_t sum = 0;
    for (int32_t v : i3) {
        sum += v;
    }
    std::println("{} {}", sum, x.n);
}

//--- list6-member-initializer-list.cpp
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
#include <type_traits>
#include <typeinfo>
#include <unordered_map>
#include <utility>
#include <vector>
struct A {
    std::initializer_list<int32_t> i4;
    A() : i4{{1, 2, 3}} {}
};
int main() { return 0; }

//--- list7-narrowing.cpp
#include <cstdint>
int main() {
    int32_t x = 999;
    const int32_t y = 999;
    int8_t c2{x};
    int8_t c3{y};
    uint8_t uc2{-1};
    uint32_t u1{-1};
    int32_t ii{2.0};
    float f1{x};
    return 0;
}

//--- list7-narrowing-everywhere.cpp
#include <cstdint>
int main() {
    int32_t x = 999;
    int8_t c1 = x;
    return 0;
}

//--- list7-constants.cpp
#include <cstdint>
int main() {
    const int32_t z = 99;
    int8_t c4{z};
    float f2{7};
    return 0;
}
