// The C++ twins of test/audit/dcl-decl.kn, for utils/audit.py --cxx.

//--- general1-c-declarators.cpp
#include <cstdint>
int32_t f(int32_t x) { return x; }
struct S {
    int32_t (*cb)(int32_t);
};
int32_t apply(int32_t (*g)(int32_t), int32_t x) { return g(x); }
int32_t (*pick(int32_t x))(int32_t) { return nullptr; }
int main() {
    int32_t (*fp)(int32_t) = &f;
    int32_t (x) = 3;
    int32_t a[3] = {1, 2, 3};
    int32_t (*pa)[3];
    return 0;
}

//--- general1-type-first.cpp
#include <cstdint>
int32_t f(int32_t x) { return x; }
int32_t(*)(int32_t) gp() { return &f; }
int32_t[3] ga() {}
void g(int32_t(*)(int32_t) p) {}
void h(int32_t[3] a) {}
int main() {
    int32_t(*)(int32_t) p = &f;
    int32_t[3] a;
    return 0;
}

//--- general4-trailing-requires.cpp
#include <cstdint>
template <typename T> auto f(T a) -> bool requires (sizeof(T) == 4) { return true; }
template <typename T> struct S {
    int32_t g() requires (sizeof(T) == 4) { return 1; }
    int32_t g() requires (sizeof(T) == 8) { return 2; }
};
int main() {
    return f(1) && S<int32_t>{}.g() == 1 && S<int64_t>{}.g() == 2 ? 0 : 1;
}

//--- general4-requires-where.cpp
#include <cstdint>
void f1(int32_t a) requires true {}
template <typename T> auto f3(T a) requires true -> bool { return true; }
using P = void(*)() requires true;
int main() {
    return 0;
}

//--- name1-abstract.cpp
#include <array>
#include <concepts>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <typeinfo>
#include <utility>
#include <vector>
int32_t inc(int32_t x) { return x + 1; }
int32_t unnamed(int32_t(*)(int32_t)) { return 3; }
auto pick() -> int32_t(*)(int32_t) { return &inc; }
template <typename T = int32_t(*)(int32_t)> struct Holds { T t; };
int main() {
    using Fp = int32_t(*)(int32_t);
    static_assert(sizeof(int32_t(*)(int32_t)) == 8);
    static_assert(std::is_same_v<int32_t(*)(int32_t), Fp>);
    static_assert(std::is_same_v<int32_t(**)(int32_t), Fp*>);
    static_assert(std::is_same_v<int32_t(*&)(int32_t), Fp&>);
    static_assert(std::is_same_v<int32_t(*const)(int32_t), const Fp>);
    std::println("{} {} {}", unnamed(inc), pick()(4), static_cast<int32_t(*)(int32_t)>(inc)(6));
    Holds<> h{inc};
    std::println("{}", h.t(9));
    return 0;
}

//--- ambig1-declaration-or-cast.cpp
#include <cstdint>
struct S {
    S(int32_t x) {}
};
struct E {};
int main() {
    double a = 1.0;
    S x(int32_t(a));
    E e();
    return 0;
}

//--- ambig2-type-or-expression.cpp
#include <array>
#include <concepts>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <typeinfo>
#include <utility>
#include <vector>
template <typename T> struct X {};
template <int32_t N> struct Y {};
int main() {
    X<int32_t()> a{};
    Y<int32_t(1)> d{};
    int8_t v = 1;
    size_t n = sizeof(int32_t(v));
    int32_t k = (int32_t(v)) + 1;
    std::println("{} {}", n, k);
    return 0;
}

//--- ambig2-the-type-wins.cpp
#include <cstdint>
template <typename T> struct X {};
template <int32_t N> struct Y {};
int main() {
    X<int32_t(1)> b{};
    Y<int32_t()> c{};
    size_t n = sizeof(int32_t());
    return 0;
}

//--- ptr1-const.cpp
#include <array>
#include <concepts>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <typeinfo>
#include <utility>
#include <vector>
int main() {
    const int32_t ci = 10;
    const int32_t* pc = &ci;
    const int32_t* const cpc = pc;
    const int32_t** ppc = &pc;
    int32_t i = 1;
    int32_t* p = &i;
    int32_t* const cp = &i;
    int32_t const* const c3 = &ci;
    i = ci;
    *cp = ci;
    pc++;
    pc = cpc;
    pc = p;
    ppc = &pc;
    std::println("{} {} {} {}", i, *pc, **ppc, *c3);
    return 0;
}

//--- ptr1-const-wrong.cpp
#include <cstdint>
int main() {
    const int32_t ci = 10;
    const int32_t* pc = &ci;
    const int32_t* const cpc = pc;
    const int32_t** ppc = &pc;
    int32_t i = 1;
    int32_t* p = &i;
    int32_t* const cp = &i;
    ci = 1;
    ci++;
    *pc = 2;
    cp = &i;
    cpc++;
    p = pc;
    ppc = &p;
    return 0;
}

//--- ptr4-to-a-reference.cpp
#include <array>
#include <concepts>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <typeinfo>
#include <utility>
#include <vector>
using A = int32_t&;
template <typename T> struct B { T* p; T* q; };
int main() {
    int32_t i = 0;
    A* p = &i;
    B<int32_t&> b{};
    return 0;
}

//--- ref1-example-1.cpp
#include <array>
#include <concepts>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <typeinfo>
#include <utility>
#include <vector>
constinit std::array<int32_t, 20> v = {};
void f(double& a) { a += 3.14; }
int32_t& g(int32_t i) { return v[static_cast<size_t>(i)]; }
struct Link {
    Link* next = nullptr;
};
constinit Link* first = nullptr;
void h(Link*& p) {
    p->next = first;
    first = p;
    p = nullptr;
}
int main() {
    double d = 0.0;
    f(d);
    g(3) = 7;
    Link one;
    Link* q = &one;
    h(q);
    std::println("{} {} {} {}", d, v[3], q == nullptr, first == &one);
    first = nullptr;
    return 0;
}

//--- ref5-wrong.cpp
#include <array>
#include <concepts>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <typeinfo>
#include <utility>
#include <vector>
using A = int32_t&;
using V = void;
int main() {
    const A aref = 3;
    int32_t i = 0;
    int32_t& n;
    V& v = i;
    int32_t&* pr = &i;
    int32_t& const cr = i;
    std::array<int32_t, 2>& & rr = i;
    return 0;
}

//--- ref6-collapsing.cpp
#include <array>
#include <concepts>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <typeinfo>
#include <utility>
#include <vector>
template <typename T> int32_t f(T& x) { return 1; }
template <typename T> bool g(T&& x) { return std::is_same_v<T, int32_t&>; }
int main() {
    int32_t i = 1;
    using L = int32_t&;
    using R = int32_t&&;
    L& r1 = i;
    const L& r2 = i;
    const L&& r3 = i;
    R& r4 = i;
    R&& r5 = 5;
    decltype(r2)& r6 = i;
    decltype(r2)&& r7 = i;
    static_assert(std::is_same_v<decltype(r1), int32_t&>);
    static_assert(std::is_same_v<decltype(r2), int32_t&>);
    static_assert(std::is_same_v<decltype(r3), int32_t&>);
    static_assert(std::is_same_v<decltype(r4), int32_t&>);
    static_assert(std::is_same_v<decltype(r5), int32_t&&>);
    static_assert(std::is_same_v<decltype(r6), int32_t&>);
    static_assert(std::is_same_v<decltype(r7), int32_t&>);
    std::println("{} {} {}", f<int32_t&>(i), g(i), g(1));
    return 0;
}

//--- mptr1.cpp
#include <cstdint>
struct X {
    int32_t a;
    void f(int32_t x) {}
};
using P = int32_t X::*;
int main() {
    return 0;
}

//--- array1-std-array.cpp
#include <array>
#include <concepts>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <typeinfo>
#include <utility>
#include <vector>
int main() {
    std::array<int32_t, 0> z = {};
    std::array<std::array<std::array<int32_t, 7>, 5>, 3> x3 = {};
    x3[1][2][3] = 4;
    const std::array<int32_t, 5> ca = {1, 2, 3, 4, 5};
    static_assert(std::is_same_v<decltype(ca[0]), const int32_t&>);
    static_assert(sizeof(x3) == 3 * 5 * 7 * 4);
    std::println("{} {} {}", z.size(), x3[1][2][3], ca[4]);
    return 0;
}

//--- array1-size-wrong.cpp
#include <array>
#include <concepts>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <typeinfo>
#include <utility>
#include <vector>
int main() {
    int32_t n = 3;
    std::array<int32_t, static_cast<size_t>(n)> d = {};
    std::array<int32_t, -1> e = {};
    return 0;
}

//--- fct2-trailing-return.cpp
#include <array>
#include <concepts>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <typeinfo>
#include <utility>
#include <vector>
auto a() -> int32_t { return 1; }
auto b(int32_t x) -> int32_t(*)(int32_t) {
    return [](int32_t y) { return y + 1; };
}
auto c(int32_t& x) -> int32_t& { return x; }
template <typename T, typename U> auto add(T t, U u) -> decltype(t + u) { return t + u; }
struct S {
    int32_t n;
    auto get() const -> const int32_t& { return n; }
    auto set(int32_t v) -> void;
};
auto S::set(int32_t v) -> void { n = v; }
auto same(int32_t x) -> auto { return x; }
int main() {
    int32_t v = 2;
    c(v) = 5;
    S s{1};
    s.set(9);
    std::println("{} {} {} {} {} {}", a(), b(0)(1), v, add(1, 2), s.get(), same(3));
    return 0;
}

//--- fct2-trailing-needs-auto.cpp
#include <cstdint>
int32_t a() -> int32_t { return 1; }
auto* b() -> int32_t* { return nullptr; }
const auto c() -> int32_t { return 1; }
decltype(auto) e() -> int32_t { return 1; }
int main() {
    return 0;
}

//--- fct4-void.cpp
#include <cstdint>
using V = void;
void f(void x) {}
void g(int32_t, void) {}
void h(const void) {}
template <typename T> void t(T) {}
int main() {
    t<void>();
    return 0;
}

//--- fct4-void-list.cpp
#include <cstdint>
int32_t f(void) { return 1; }
int main() {
    return 0;
}

//--- fct4-variadic.cpp
#include <array>
#include <concepts>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <typeinfo>
#include <utility>
#include <vector>
int main() {
    std::array<char, 32> text = {};
    int32_t n = snprintf(text.data(), 32, "%d-%s", 42, "x");
    std::println("{} {}", n, text[1]);
    return 0;
}

//--- fct4-variadic-c-only.cpp
#include <cstdint>
int main() {
    auto l = [](int32_t n, ...) { return n; };
    return 0;
}

//--- fct5-parameter-types.cpp
#include <array>
#include <concepts>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <typeinfo>
#include <utility>
#include <vector>
void f(int32_t x);
struct S {
    void m(int32_t a) const;
};
void f(const int32_t x) { std::println("{}", x); }
void S::m(const int32_t a) const { std::println("{}", a); }
int32_t pointed(const int32_t p, const int32_t* q) { return p + *q; }
int main() {
    f(1);
    S{}.m(2);
    static_assert(std::is_same_v<decltype(f), void(int32_t)>);
    static_assert(std::is_same_v<int32_t(int32_t), int32_t(const int32_t)>);
    static_assert(!std::is_same_v<int32_t(int32_t), int32_t(int32_t&)>);
    static_assert(std::is_same_v<int32_t(*)(const int32_t p, decltype(p)*), int32_t(*)(int32_t, const int32_t*)>);
    int32_t n = 4;
    int32_t r = static_cast<int32_t(*)(const int32_t p, decltype(p)*)>(pointed)(3, &n);
    std::println("{}", r);
    return 0;
}

//--- fct5-same-function.cpp
#include <cstdint>
void f(char*) {}
void f(char* const p) {}
void g(int32_t) {}
void g(const int32_t) {}
int main() {
    return 0;
}

//--- fct5-earlier-parameters.cpp
#include <array>
#include <concepts>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <typeinfo>
#include <utility>
#include <vector>
auto f(int32_t a, decltype(a) b) { return a + b; }
template <typename T> void g(T a, decltype(a) b = T{}) { std::println("{} {}", a, b); }
int main() {
    std::println("{}", f(1, 2));
    g(3);
    g(2.5, 1.5);
    auto l = [](auto x, decltype(x) y) { return x + y; };
    std::println("{}", l(3, 4));
    return 0;
}

//--- fct6-explicit-object.cpp
#include <array>
#include <concepts>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <typeinfo>
#include <utility>
#include <vector>
struct C {
    int32_t n;
    int32_t f(this C& self) { return self.n; }
    int32_t f(this const C& self) { return self.n * 10; }
    int32_t f(this C&& self) { return self.n * 100; }
    template <typename Self> auto&& g(this Self&& self, int32_t k) { return self.n; }
    void h(this C self) { self.n = 7; }
    int32_t all() { return f() + this->f(); }
    int32_t all() const { return f(); }
    int32_t defined(this const C& self, int32_t k = 5);
    int32_t many(this auto const& self, auto... xs) { return self.n + (xs + ... + 0); }
};
int32_t C::defined(this const C& self, int32_t k) { return self.n + k; }
struct D : public C {
    int32_t m = 8;
};
int main() {
    C c{4};
    const C k{5};
    c.h();
    c.g(42) += 1;
    C* p = &c;
    std::println("{} {} {} {}", c.f(), k.f(), C{6}.f(), p->f());
    std::println("{} {} {} {}", c.all(), k.all(), c.defined(), c.many(1, 2));
    D d{C{1}, 2};
    d.g(0) = 3;
    std::println("{} {}", d.f(), std::is_same_v<decltype(d.g(0)), int32_t&>);
    return 0;
}

//--- fct6-derived-self.cpp
#include <array>
#include <concepts>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <typeinfo>
#include <utility>
#include <vector>
struct Shape {
    template <typename Self> int32_t twice(this const Self& self) { return self.area() * 2; }
    template <typename Self> Self& named(this Self& self, std::string s) {
        self.name = std::move(s);
        return self;
    }
    std::string name;
};
struct Square : public Shape {
    int32_t side = 3;
    int32_t area() const { return side * side; }
};
int main() {
    Square s;
    s.named("sq").side = 5;
    std::println("{} {}", s.name, s.twice());
    return 0;
}

//--- fct6-operators.cpp
#include <array>
#include <concepts>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <typeinfo>
#include <utility>
#include <vector>
struct P {
    int32_t v = 1;
};
struct H {
    P p;
    H() = default;
    H(const H&) = default;
    P* operator->(this H& self) { return &self.p; }
    const P* operator->(this const H& self) { return &self.p; }
    operator int32_t(this const H& self) { return self.p.v; }
    H& operator=(this H& self, const H& o) {
        self.p.v = o.p.v + 100;
        return self;
    }
    H& operator+=(this H& self, int32_t k) {
        self.p.v += k;
        return self;
    }
    H& operator++(this H& self) {
        self.p.v += 1;
        return self;
    }
    int32_t operator()(this const H& self, int32_t k) { return self.p.v * k; }
    int32_t operator[](this const H& self, int32_t i, int32_t j) { return self.p.v + i + j; }
    bool operator!(this const H& self) { return self.p.v == 0; }
};
struct Out {
    H h;
};
int main() {
    H h;
    h->v = 5;
    const H c;
    int32_t x = h;
    std::println("{} {} {}", x, c->v, h->v);
    H g;
    g = h;
    g += 2;
    ++g;
    std::println("{} {} {} {}", g->v, g(2), g[1, 2], !g);
    Out a;
    Out b;
    a = b;
    std::println("{}", a.h->v);
    return 0;
}

//--- fct6-copies-and-moves.cpp
#include <array>
#include <concepts>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <typeinfo>
#include <utility>
#include <vector>
struct L {
    std::string s;
    L(std::string v) : s(std::move(v)) {}
    L(const L& o) : s(o.s + "+copy") {}
    L(L&& o) : s(std::move(o.s)) { o.s = "gone"; }
    ~L() { std::println("~{}", s); }
    void by_value(this L self) { std::println("in {}", self.s); }
    std::string take(this L&& self) { return std::move(self.s); }
};
int main() {
    L l{"a"};
    l.by_value();
    std::move(l).by_value();
    L{"t"}.by_value();
    std::println("end");
    return 0;
}

//--- fct6-through-bases.cpp
#include <array>
#include <concepts>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <typeinfo>
#include <utility>
#include <vector>
struct V {
    int32_t v = 7;
    int32_t get(this const V& self) { return self.v; }
    virtual ~V() = default;
};
struct L : public virtual V {
    int32_t l = 1;
};
struct R : public virtual V {
    int32_t r = 2;
};
struct M : public L, public R {
    int32_t sum(this const M& self) { return self.get() + self.l + self.r; }
    int32_t inside() const { return get() + 1; }
};
int main() {
    M m;
    std::println("{} {} {}", m.get(), m.sum(), m.inside());
    return 0;
}

//--- fct6-by-value-from-derived.cpp
#include <cstdint>
struct B {
    int32_t n = 1;
    int32_t f(this B self) { return self.n; }
};
struct D : public B {
    int32_t m = 2;
};
int main() {
    D d;
    return d.f();
}

//--- fct6-address.cpp
#include <array>
#include <concepts>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <typeinfo>
#include <utility>
#include <vector>
struct C {
    int32_t n = 3;
    int32_t f(this const C& self, int32_t k) { return self.n * k; }
};
int main() {
    auto p = &C::f;
    static_assert(std::is_same_v<decltype(p), int32_t(*)(const C&, int32_t)>);
    C c;
    std::println("{}", p(c, 5));
    return 0;
}

//--- fct6-address-wrong.cpp
#include <cstdint>
struct C {
    int32_t n = 3;
    int32_t f(this const C& self) { return self.n; }
};
int main() {
    auto p = C::f;
    int32_t x = C::f();
    return 0;
}

//--- fct6-lambdas.cpp
#include <array>
#include <concepts>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <typeinfo>
#include <utility>
#include <vector>
struct T {
    int32_t n = 5;
    int32_t go() {
        auto f = [this](this auto self, int32_t k) -> int32_t {
            if (k == 0) {
                return n;
            }
            return self(k - 1) + n;
        };
        return f(2);
    }
};
int main() {
    auto fib = [](this auto self, int32_t n) -> int32_t { return n < 2 ? n : self(n - 1) + self(n - 2); };
    int32_t x = 3;
    auto c = [x](this const auto& self) { return std::is_same_v<decltype((x)), const int32_t&>; };
    auto d = [x](this auto& self) {
        x += 1;
        return x;
    };
    d();
    std::vector<int32_t> out;
    auto down = [&out](this const auto& self, int32_t n) -> void {
        if (n != 0) {
            out.push_back(n);
            self(n - 1);
        }
    };
    down(4);
    std::println("{} {} {} {} {}", fib(10), c(), d(), out.size(), T{}.go());
    std::function<int32_t(int32_t)> fac = [](this auto self, int32_t n) -> int32_t {
        return n <= 1 ? 1 : n * self(n - 1);
    };
    std::println("{}", fac(5));
    return 0;
}

//--- fct6-lambdas-wrong.cpp
#include <cstdint>
int main() {
    int32_t x = 3;
    auto a = [x](this const auto& self) { x = 1; };
    a();
    auto b = [](this auto self) mutable {};
    auto c = [](this auto self) static {};
    return 0;
}

//--- fct6-lambda-other-type.cpp
#include <cstdint>
int main() {
    int32_t x = 3;
    auto i = [x](this int32_t s) { return x; };
    return i();
}

//--- fct6-while-compiling.cpp
#include <cstdint>
struct V {
    int32_t x = 3;
    constexpr int32_t twice(this V self) { return self.x * 2; }
    consteval int32_t now(this const V& self) { return self.x; }
};
constexpr int32_t K = V{4}.twice();
static_assert(K == 8);
static_assert(V{5}.now() == 5);
static_assert([](this auto self, int32_t n) -> int32_t { return n == 0 ? 1 : n * self(n - 1); }(5) == 120);
int main() {
    return 0;
}

//--- fct6-where.cpp
#include <cstdint>
struct S {
    int32_t n = 0;
    void a(int32_t x, this S& self) {}
    static void b(this S& self) {}
    virtual void c(this S& self) {}
    void d(this S& self) const {}
    S(this const S& self) {}
    void f(this S& self = 1) {}
};
void g(this int32_t x) {}
int main() {
    return 0;
}

//--- fct6-no-this.cpp
#include <cstdint>
struct S {
    int32_t n = 0;
    int32_t a(this S& self) { return n; }
    int32_t b(this S& self) { return this->n; }
    int32_t c(this S& self) { return a(); }
};
int main() {
    const S c;
    c.a();
    S{}.a();
    return 0;
}

//--- fct6-same-signature.cpp
#include <cstdint>
struct S {
    void k(this S& self) {}
    void k() {}
    void s(this S& self, int32_t x) {}
    static void s(int32_t x) {}
    void m(this S&& self) {}
    void m() & {}
};
struct B {
    virtual void f() {}
};
struct D : public B {
    void f(this D& self) {}
};
int main() {
    return 0;
}

//--- fct7-function-type-uses.cpp
#include <array>
#include <concepts>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <typeinfo>
#include <utility>
#include <vector>
using F = int32_t(int32_t);
int32_t sq(int32_t x) { return x * x; }
F* gp() { return &sq; }
int32_t apply(F* f, int32_t x) { return f(x); }
int main() {
    std::println("{} {}", gp()(3), apply(sq, 4));
    return 0;
}

//--- fct7-function-type-wrong.cpp
#include <cstdint>
using F = int32_t(int32_t);
F r1() {}
template <typename T> struct Two {
    T a;
    T b;
};
constexpr size_t N = sizeof(Two<F>);
int main() {
    return 0;
}

//--- fct7-cv-function-type.cpp
#include <cstdint>
using FIC = int32_t(int32_t) const;
using FR = int32_t(int32_t) &;
int main() {
    return 0;
}

//--- fct11-function-by-alias.cpp
using F = void();
F fv;
int main() {
    return 0;
}

//--- fct13-types-defined-there.cpp
#include <cstdint>
void f(struct T { int32_t a; } t) {}
enum class E { A } g() { return E::A; }
struct Q { int32_t a; } h() { return Q{1}; }
int main() {
    return 0;
}

//--- fct14-noexcept.cpp
void f() noexcept {}
using P = void(*)() noexcept;
int main() {
    return 0;
}

//--- fct17-parameter-names.cpp
#include <cstdint>
int32_t f(int32_t, double, const int32_t&) { return 1; }
int32_t g(int32_t a, int32_t a) { return a; }
int main() {
    return f(1, 2.0, 3);
}

//--- fct22-abbreviated.cpp
#include <array>
#include <concepts>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <typeinfo>
#include <utility>
#include <vector>
template <typename T> concept C1 = sizeof(T) == 4;
template <typename T> concept C2 = sizeof(T) == 8;
void g1(const C1 auto* p, C2 auto& q) { std::println("g1 {} {}", *p, q); }
void g2(C1 auto&... xs) { std::println("g2 {}", sizeof...(xs)); }
template <typename T, C1 U> void g(T x, U y, C2 auto z) { std::println("g {} {} {}", x, y, z); }
int main() {
    int32_t a = 1;
    double d = 2.5;
    const double e = 3.5;
    g1(&a, d);
    g1(&a, e);
    g2(a, a);
    g(1.5, a, d);
    g<int64_t, int32_t, double>(1, 2, 3.5);
    return 0;
}

//--- fct22-auto-inside.cpp
#include <array>
#include <concepts>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <typeinfo>
#include <utility>
#include <vector>
void f(std::vector<auto> v) {}
void h(decltype(auto) x) {}
int main() {
    return 0;
}

//--- fct23-packs.cpp
#include <array>
#include <concepts>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <typeinfo>
#include <utility>
#include <vector>
template <typename... Ts> int32_t f(Ts...) { return static_cast<int32_t>(sizeof...(Ts)); }
template <typename T> using Fn = T(*)(int32_t, int32_t);
template <typename... T> int32_t g(Fn<T>... t) { return static_cast<int32_t>(sizeof...(t)); }
int32_t h(auto...) { return 1; }
int32_t add(int32_t a, int32_t b) { return a + b; }
double subtract(int32_t a, int32_t b) { return static_cast<double>(a - b); }
int main() {
    std::println("{} {} {}", f(1, 2), g(add, subtract), h(1));
    return 0;
}

//--- fct23-packs-wrong.cpp
#include <cstdint>
void f(int32_t... x) {}
int main() {
    return 0;
}

//--- default1-example-1.cpp
#include <array>
#include <concepts>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <typeinfo>
#include <utility>
#include <vector>
constinit int32_t ga = 1;
int32_t f(int32_t x) { return x * 10; }
int32_t g(int32_t x = f(ga)) { return x; }
void point(int32_t = 3, int32_t = 4);
void point(int32_t x, int32_t y) { std::println("{} {}", x, y); }
int main() {
    point(1, 2);
    point(1);
    point();
    ga = 2;
    {
        int32_t ga = 3;
        std::println("{}", g());
    }
    return 0;
}

//--- default3-order.cpp
#include <cstdint>
int32_t f(int32_t a = 1, int32_t b) { return b; }
template <typename... T> int32_t g(int32_t n, T... x = 1) { return n; }
int main() {
    return 0;
}

//--- default3-pack-after.cpp
#include <cstdint>
template <typename... T> struct C {
    int32_t f(int32_t n = 0, T... x) { return n; }
};
int main() {
    C<int32_t> c{};
    return c.f(0, 1);
}

//--- default4-twice.cpp
#include <cstdint>
void g(int32_t a = 1);
void g(int32_t a = 1) {}
struct C {
    void f(int32_t i = 3);
};
void C::f(int32_t i = 3) {}
int main() {
    return 0;
}

//--- default4-added-later.cpp
#include <cstdint>
struct C {
    void g(int32_t i, int32_t j = 99);
};
void C::g(int32_t i = 88, int32_t j) {}
int main() {
    return 0;
}

//--- default5-type.cpp
#include <cstdint>
struct S {
    explicit S(int32_t x) {}
};
void h(int32_t& r = 5) {}
void i(const int32_t& r = 5) {}
void j(int32_t x = nope) {}
void k(S s = 1) {}
int main() {
    return 0;
}

//--- default7-local-variable.cpp
#include <cstdint>
int main() {
    int32_t i = 1;
    auto m = [](int32_t x = i) { return x; };
    return 0;
}

//--- default8-this.cpp
struct A {
    void f(A* p = this) {}
};
int main() {
    return 0;
}

//--- default9-parameter.cpp
#include <cstdint>
constinit int32_t a = 1;
int32_t f(int32_t a, int32_t b = a) { return b; }
int main() {
    return 0;
}

//--- default9-not-evaluated.cpp
#include <array>
#include <concepts>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <typeinfo>
#include <utility>
#include <vector>
constinit double a = 1.0;
size_t f(int32_t a, size_t b = sizeof(a)) { return b; }
struct X {
    int32_t a = 0;
    inline static constinit int32_t b = 4;
    size_t m4(size_t n = sizeof(a)) { return n; }
    int32_t m2(int32_t i = b) { return i; }
    int32_t m5(int32_t n = X{3}.a) { return n; }
};
int main() {
    std::println("{} {} {} {}", f(1), X{}.m4(), X{}.m2(), X{}.m5());
    return 0;
}

//--- default9-member.cpp
#include <cstdint>
constinit int32_t a = 1;
struct X {
    int32_t a = 2;
    int32_t k() { return a; }
    int32_t m1(int32_t i = a) { return i; }
    int32_t m2(int32_t i = k()) { return i; }
};
int main() {
    return 0;
}

//--- default9-access.cpp
#include <cstdint>
class C {
    static constexpr int32_t K = 3;

public:
    static int32_t f(int32_t x = K) { return x; }
};
int32_t h(int32_t x = C::K) { return x; }
int main() {
    return C::f();
}

//--- default9-function-pointer.cpp
#include <cstdint>
int32_t f(int32_t x = 0) { return x; }
using A = int32_t(*)(int32_t);
using B = int32_t(*)();
int main() {
    A p = &f;
    p();
    B q = &f;
    return 0;
}

//--- default9-function-type.cpp
#include <cstdint>
using D = int32_t(*)(int32_t x = 1);
int main() {
    return 0;
}

//--- default10-virtual.cpp
#include <array>
#include <concepts>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <typeinfo>
#include <utility>
#include <vector>
struct A {
    virtual void f(int32_t a = 7) { std::println("A{}", a); }
    virtual ~A() = default;
};
struct B : public A {
    void f(int32_t a) override { std::println("B{}", a); }
};
int main() {
    B b;
    A* pa = &b;
    pa->f();
    return 0;
}

//--- default10-not-inherited.cpp
#include <cstdint>
struct A {
    virtual void f(int32_t a = 7) {}
};
struct B : public A {
    void f(int32_t a) override {}
};
int main() {
    B b;
    b.f();
    return 0;
}
