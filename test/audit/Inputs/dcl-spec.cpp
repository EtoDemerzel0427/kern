// The C++ twins of test/audit/dcl-spec.kn, for utils/audit.py --cxx.

//--- pre1-one-name.cpp
#include <cstdint>
int main() {
    int32_t a = 1, b = 2;
    return 0;
}

//--- pre5-names-nothing.cpp
#include <cstdint>
struct S {};
static int32_t;
struct { int32_t a; };
enum class {};
int main() {
    return 0;
}

//--- pre7-void-object.cpp
void* p() { return nullptr; }
int main() {
    void x;
    return 0;
}

//--- pre10-static-assert.cpp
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
constexpr int32_t square(int32_t x) { return x * x; }
static_assert(square(3) == 9);
static_assert(square(3) == 9, "with a text");
struct S {
    static_assert(sizeof(int32_t) == 4);
    int32_t a = 1;
    static_assert(true);
};
template <typename T> int32_t f(T t) {
    if constexpr (sizeof(T) == sizeof(int32_t)) {
        return 1;
    } else {
        static_assert(sizeof(T) == 0, "must be int-sized");
    }
    return 0;
}
int main() {
    static_assert(sizeof(char) == 1);
    std::println("{} {}", f(0), S{}.a);
    return 0;
}

//--- pre10-static-assert-fails.cpp
#include <cstdint>
static_assert(1 == 2);
static_assert(1 == 2, "the text");
template <typename T> int32_t f(T t) {
    if constexpr (sizeof(T) == sizeof(int32_t)) {
        return 1;
    } else {
        static_assert(false, "must be int-sized");
    }
    return 0;
}
int main() {
    int32_t n = 1;
    static_assert(n == 1);
    f('c');
    return 0;
}

//--- pre10-false-in-a-template-not-used.cpp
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
template <typename T> int32_t f(T t) {
    static_assert(false, "never");
    return 0;
}
int main() {
    std::println("ok");
    return 0;
}

//--- pre10-number-as-condition.cpp
#include <cstdint>
static_assert(sizeof(int32_t));
int main() {
    return 0;
}

//--- pre11-empty.cpp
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
;
struct S { int32_t a = 3;; };
;;
int main() {
    ;
    std::println("{}", S{}.a);
    return 0;
}

//--- spec1-any-order.cpp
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
const constexpr int32_t a = 1;
constexpr int32_t b = 2;
const constinit int32_t c = 3;
constexpr const int32_t d = 4;
struct S {
    constexpr static int32_t n = 5;
    const static constexpr int32_t m = 6;
    static constexpr int32_t k = 7;
    constexpr virtual int32_t f() const { return v; }
    constexpr int32_t g() const { return v + 1; }
    static int32_t h() { return 10; }
    mutable int32_t i = 11;
    int32_t v = 8;
};
constexpr int32_t twice(int32_t x) { return 2 * x; }
int main() {
    const static int32_t s = 12;
    constinit static int32_t t = 13;
    static int32_t u = 14;
    static int32_t const w = 15;
    constexpr auto x = 16;
    static auto y = 17;
    const S o;
    o.i += 1;
    static_assert(twice(b) == 4 && x == 16);
    std::println("{} {} {} {}", a, b, c, d);
    std::println("{} {} {} {} {} {} {}", S::n, S::m, S::k, o.f(), o.g(), S::h(), o.i);
    std::println("{} {} {} {} {} {}", s, t, u, w, x, y);
    return 0;
}

//--- spec1-behind-the-type.cpp
#include <cstdint>
int32_t constexpr b = 2;
struct S {
    int32_t static constexpr k = 7;
    int32_t constexpr g() const { return 1; }
    int32_t static h() { return 10; }
    int32_t mutable i = 11;
};
int32_t constexpr twice(int32_t x) { return 2 * x; }
int main() {
    int32_t static u = 14;
    int32_t const static w = 15;
    auto constexpr x = 16;
    return 0;
}

//--- spec2-written-twice.cpp
#include <cstdint>
constexpr constexpr int32_t b = 1;
constexpr static constexpr int32_t f() { return 1; }
struct S {
    static static int32_t f() { return 1; }
    virtual virtual int32_t g() { return 1; }
    mutable mutable int32_t m = 0;
};
int main() {
    static static int32_t s = 1;
    return 0;
}

//--- spec2-const-twice.cpp
#include <cstdint>
int main() {
    const const int32_t a = 1;
    const int32_t const b = 1;
    return 0;
}

//--- spec2-one-of-three.cpp
#include <cstdint>
constexpr constinit int32_t c = 1;
constexpr consteval int32_t f() { return 1; }
int main() {
    return 0;
}

//--- spec3-alias-or-name.cpp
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
using Pc = char*;
void f(const Pc p) { *p = 'b'; } // the pointer is const, not the char
int32_t g(const int32_t Pc) { return Pc; }
int main() {
    char c = 'a';
    f(&c);
    static_assert(std::is_same_v<const Pc, char* const>);
    static_assert(!std::is_same_v<const Pc, const char*>);
    std::println("{} {}", c, g(4));
    return 0;
}

//--- spec3-name-missing.cpp
using Pc = char*;
int main() {
    static Pc;
    return 0;
}

//--- stc3-thread-local.cpp
#include <cstdint>
int main() {
    thread_local int32_t n = 1;
    return n - 1;
}

//--- stc4-static.cpp
#include <cstdint>
void f(static int32_t a) { }
int main() {
    static int32_t g();
    return 0;
}

//--- stc4-namespace-static.cpp
#include <cstdint>
static int32_t f() { return 1; }
static constinit int32_t n = 1;
int main() {
    return f() - n;
}

//--- stc5-extern.cpp
#include <cstdint>
void f(extern int32_t a) { }
struct S {
    extern int32_t n;
};
int main() {
    return 0;
}

//--- stc5-extern-variable.cpp
int main() {
    return 0;
}

//--- stc8-mutable.cpp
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
struct X {
    mutable const int32_t* p = nullptr;
    mutable int32_t n = 1;
};
constexpr int32_t one = 1;
int main() {
    const X x;
    x.p = &one;
    x.n = 5;
    std::println("{} {}", *x.p, x.n);
    return 0;
}

//--- stc8-mutable-where.cpp
#include <cstdint>
struct X {
    mutable int32_t* const q;
    mutable const int32_t c = 1;
    mutable int32_t& r;
    mutable int32_t f() { return 1; }
    static mutable int32_t s;

};
mutable constinit int32_t g = 1;
void h(mutable int32_t a) { }
int main() {
    mutable int32_t v = 1;
    return 0;
}

//--- fct2-virtual-where.cpp
#include <cstdint>
struct S {
    virtual int32_t n = 1;
    virtual static int32_t f() { return 1; }
    virtual S() { }
};
virtual int32_t g() { return 1; }
void h(virtual int32_t a) { }
int main() {
    virtual int32_t v = 1;
    return 0;
}

//--- fct3-explicit.cpp
#include <cstdint>
struct S {
    explicit S(int32_t) {}
};
int main() {
    return 0;
}

//--- fct4-explicit-condition.cpp
template <typename T> struct Box {
    explicit(sizeof(T) > 4) Box(T x) : v{x} {}
    T v;
};
int main() {
    return 0;
}

//--- fct4-implicit-by-type.cpp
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
template <typename T> struct Box {
    Box(T x) requires (sizeof(T) <= 4) : v{x} {}
    explicit Box(T x) requires (sizeof(T) > 4) : v{x} {}
    T v;
};
int main() {
    Box<int32_t> a = 1;
    Box<double> b{2.5};
    static_assert(std::convertible_to<int32_t, Box<int32_t>>);
    static_assert(!std::convertible_to<double, Box<double>>);
    std::println("{} {}", a.v, b.v);
    return 0;
}

//--- typedef1-aliases.cpp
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
using Klicks = int32_t;
using Pointer = const Klicks*;
using Callback = int32_t(*)(int32_t);
struct Box {
    using Item = Klicks;
    Item v;
    static int32_t make() { return 4; }
};
int32_t inc(int32_t x) { return x + 1; }
int main() {
    Klicks distance = 5;
    Pointer p = &distance;
    Callback f = &inc;
    using B = Box;
    B b{f(*p)};
    typename B::Item i = b.v;
    static_assert(std::is_same_v<Klicks, int32_t>);
    std::println("{} {} {}", i, B::make(), B{3}.v);
    return 0;
}

//--- typedef1-in-a-function.cpp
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
enum class Color { Red, Green };
using Out = int64_t;
template <typename T> T twice(T x) {
    using U = T;
    using Ref = U&;
    U y = x;
    Ref r = y;
    r += x;
    return y;
}
int32_t five() { return 5; }
int main() {
    using T = int32_t;
    using P = const T*;
    using C = Color;
    using V = std::vector<T>;
    using Fn = int32_t(*)();
    using Out = bool;
    T x = 3;
    P p = &x;
    C c = C::Green;
    V v = {1, 2, 3};
    Fn fn = &five;
    Out o = true;
    static_assert(std::is_same_v<decltype(o), bool>);
    {
        using T = double;
        T d = T(7) / 2.0;
        std::println("{}", d);
    }
    {
        int32_t T = 9; // hides the type
        std::println("{}", T + 1);
    }
    T again = T{4};
    auto l = [](int32_t a) {
        using R = int64_t;
        R r = a;
        return r;
    };
    static_assert(std::is_same_v<decltype(l(1)), int64_t>);
    std::println("{} {} {} {} {} {}", *p, c == C::Green, v.size(), fn(), again, l(6));
    std::println("{} {}", twice(4), twice(1.5));
    return 0;
}

//--- typedef1-in-a-header.cpp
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
    if (using W = int32_t; W(5) > 3) {
        W z = 1;
        std::print("{} ", z);
    } else {
        W z = 2;
        std::print("{} ", z);
    }
    for (using I = int32_t; I(1) == 1;) {
        I i = 3;
        std::print("{} ", i);
        break;
    }
    switch (using S = int32_t; S{2}) {
    case 2: {
        S s = 4;
        std::println("{}", s);
        break;
    }
    default:
        break;
    }
    return 0;
}

//--- typedef1-scope.cpp
#include <cstdint>
int main() {
    { using T = int32_t; }
    T x = 1;
    if (using K = int32_t; true) { K k = 1; }
    K k = 1;
    using U = int32_t;
    using U = int64_t;
    using V = Missing;
    V v = 1;
    using W = auto;
    using I = int32_t;
    int32_t I = 2;
    using Q = Q;
    return 0;
}

//--- typedef3-same-type-again.cpp
#include <cstdint>
using A = int32_t;
using A = int32_t;
int main() {
    using B = int32_t;
    using B = int32_t;
    return 0;
}

//--- typedef1-typedef.cpp
#include <cstdint>
typedef int32_t T;
int main() {
    return 0;
}

//--- typedef2-type-in-an-alias.cpp
#include <cstdint>
using D = struct { int32_t a; };
int main() {
    return 0;
}

//--- friend1.cpp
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
class A {
    int32_t n = 1;
    friend int32_t read(const A& a);
    friend class B;
    friend struct C;
};
int32_t read(const A& a) { return a.n; }
class B {
public:
    static int32_t get(const A& a) { return a.n + 1; }
};
struct C {
    static int32_t get(const A& a) { return a.n + 2; }
};
int main() {
    A a;
    std::println("{} {} {}", read(a), B::get(a), C::get(a));
    return 0;
}

//--- friend1-outside.cpp
#include <cstdint>
struct S {};
friend int32_t f() { return 1; }
int main() {
    friend int32_t g();
    return 0;
}

//--- inline.cpp
#include <cstdint>
inline int32_t f() { return 1; }
inline constexpr int32_t n = 1;
int main() {
    return f() - n;
}

//--- inline5-in-a-function.cpp
#include <cstdint>
int main() {
    inline int32_t f = 1;
    return 0;
}

//--- type2-one-type.cpp
#include <cstdint>
int main() {
    auto int32_t r = 1;
    int32_t auto s = 1;
    int32_t double t = 1;



    const u = 1;
    return 0;
}

//--- cv1-example-1.cpp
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
struct X {
    mutable int32_t i = 1;
    int32_t j = 2;
};
struct Y {
    X x;
};
int main() {
    int32_t i = 2;
    const int32_t* cip = &i;
    int32_t* ip = const_cast<int32_t*>(cip);
    *ip = 4;
    const Y y;
    y.x.i++;
    Y* p = const_cast<Y*>(&y);
    p->x.i = 99;
    std::println("{} {}", i, y.x.i);
    return 0;
}

//--- cv4-modifying-const.cpp
#include <cstdint>
struct X {
    mutable int32_t i = 1;
    int32_t j = 2;
};
struct Y {
    X x;
};
int main() {
    const int32_t ci = 3;
    ci = 4;
    int32_t i = 2;
    const int32_t* cip = &i;
    *cip = 4;
    int32_t* iq = cip;
    const Y y;
    y.x.j++;
    return 0;
}

//--- cv1-const-needs-a-value.cpp
#include <cstdint>
int main() {
    const int32_t n;
    return 0;
}

//--- cv5-volatile.cpp
#include <cstdint>
int main() {
    volatile int32_t n = 1;
    return 0;
}

//--- simple1-names.cpp
int main() {
    int a = 1;
    unsigned int b = 1;
    char8_t c = 1;
    return 0;
}

//--- elab1-keyword-in-front.cpp
#include <cstdint>
enum class E { a, b };
struct S { int32_t n = 1; };
void f(struct S s, const class S& t) { }
struct M {
    enum E e = E::a;
};
int main() {
    enum E x = E::a;
    struct S s;
    class S* p = &s;
    return p->n - 1;
}

//--- decltype1-example-1.cpp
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
struct A { double x; };
const int32_t&& foo() { static const int32_t n = 17; return std::move(n); }
int main() {
    int32_t i = 1;
    A o{2.5};
    const A* a = &o;
    static_assert(std::is_same_v<decltype(foo()), const int32_t&&>);
    decltype(i) x2 = 3;
    decltype(a->x) x3 = 4.5;
    decltype((a->x)) x4 = x3;
    static_assert(std::is_same_v<decltype(x2), int32_t>);
    static_assert(std::is_same_v<decltype(x3), double>);
    static_assert(std::is_same_v<decltype(x4), const double&>);
    static_assert(std::is_same_v<decltype((i)), int32_t&>);
    static_assert(std::is_same_v<decltype(std::move(i)), int32_t&&>);
    static_assert(std::is_same_v<decltype(i + 1), int32_t>);
    static_assert(std::is_same_v<decltype(A::x), double>);
    const decltype(i) c = 5;
    decltype(i)* p = &i;
    std::println("{} {} {} {}", x2, x4, c, *p);
    return 0;
}

//--- decltype1-operand.cpp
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
constinit int32_t calls = 0;
int32_t count() { return ++calls; }
struct Inner { using type = int32_t; };
int main() {
    decltype(count()) n = 1;
    Inner s;
    decltype(s)::type m = 2;
    static_assert(std::is_same_v<decltype(m), int32_t>);
    std::println("{} {} {}", n, m, calls);
    return 0;
}

//--- decltype1-needs-an-expression.cpp
#include <cstdint>
int main() {
    decltype() a = 1;
    decltype(int32_t) b = 1;
    return 0;
}

//--- decltype2-destructor.cpp
template <typename T> struct A {
    ~A() = delete;
};
int main() {
    return 0;
}

//--- auto2-example-1.cpp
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
auto f() -> int32_t { return 1; }
auto g() { return 0.0; }
int main() {
    auto x = 5;
    const auto* v = &x;
    const auto u = 6;
    static auto y = 0.0;
    static_assert(std::is_same_v<decltype(x), int32_t>);
    static_assert(std::is_same_v<decltype(v), const int32_t*>);
    static_assert(std::is_same_v<decltype(u), const int32_t>);
    static_assert(std::is_same_v<decltype(y), double>);
    static_assert(std::is_same_v<decltype(g()), double>);
    std::println("{} {} {}", *v, u, f());
    return 0;
}

//--- auto2-pointers.cpp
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
int32_t add(int32_t a) { return a + 1; }
auto* first(int32_t* p) { return p; }
const auto* view(int32_t* p) { return p; }
auto** twice(int32_t** p) { return p; }
auto*& same(int32_t*& p) { return p; }
int main() {
    int32_t x = 5;
    const int32_t c = 6;
    int32_t* px = &x;
    auto* p = &x;
    *p = 7;
    auto* r = &c;
    auto** pp = &px;
    auto* const k = &x;
    const auto* const* kk = &px;
    auto*& ref = px;
    auto* const& cref = px;
    auto* f = &add;
    static_assert(std::is_same_v<decltype(p), int32_t*>);
    static_assert(std::is_same_v<decltype(r), const int32_t*>);
    static_assert(std::is_same_v<decltype(pp), int32_t**>);
    static_assert(std::is_same_v<decltype(k), int32_t* const>);
    static_assert(std::is_same_v<decltype(kk), const int32_t* const*>);
    static_assert(std::is_same_v<decltype(ref), int32_t*&>);
    static_assert(std::is_same_v<decltype(cref), int32_t* const&>);
    static_assert(std::is_same_v<decltype(first(p)), int32_t*>);
    static_assert(std::is_same_v<decltype(view(p)), const int32_t*>);
    static_assert(std::is_same_v<decltype(twice(pp)), int32_t**>);
    static_assert(std::is_same_v<decltype(same(px)), int32_t*&>);
    std::println("{} {} {} {} {} {}", x, *r, **pp, *k, **kk, f(1));
    int32_t other = 3;
    ref = &other;
    std::println("{} {}", *px, *cref);
    auto lam = [](auto* a) -> auto* { return a; };
    std::println("{}", *lam(&x));
    return 0;
}

//--- auto2-not-a-pointer.cpp
#include <cstdint>
int32_t f1(int32_t a) { return a; }
int main() {
    int32_t x = 5;
    int32_t* px = &x;
    int32_t* const cp = &x;
    auto* a = x;
    auto* b = nullptr;
    auto** c = &x;
    auto** d = &cp;
    const auto** e = &px;
    auto*& h = cp;
    auto*&& i = px;
    auto* k;
    return 0;
}

//--- auto2-const-auto-function.cpp
#include <cstdint>
int32_t f1(int32_t a) { return a; }
int main() {
    const auto* g = &f1;
    return 0;
}

//--- auto3-constrained.cpp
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
template <typename T> concept Small = sizeof(T) <= 4;
template <typename T, typename U> concept Same = std::is_same_v<T, U>;
template <typename T> concept Ref = std::is_same_v<T, int32_t&>;
Small auto half(Small auto x) { return x; }
Same<int64_t> auto wide(int64_t x) { return x; }
Ref decltype(auto) refer(int32_t& x) { return (x); }
struct S {
    int32_t v;
    Small auto get() const { return v; }
};
constexpr Small auto limit = 8;
int main() {
    Small auto x = 3;
    const Small auto& r = x;
    Small auto* p = &x;
    Same<int32_t> auto y = 4;
    Same<int32_t&> auto&& fr = x;
    Same<int32_t> auto&& fv = 5;
    Ref decltype(auto) z = (x);
    constexpr Small auto c = 7;
    std::vector<int32_t> v = {1, 2};
    for (Small auto e : v) std::print("{} ", e);
    for (Small auto i = 0; i != 2; ++i) std::print("{} ", i);
    auto l = [](Small auto v) -> Small auto { return v; };
    std::println("{} {} {} {} {} {} {}", r, *p, y, fr, fv, z, c);
    std::println("{} {} {} {} {}", half(2), wide(3), S{9}.get(), l(1), limit);
    refer(x) = 6;
    std::println("{}", x);
    return 0;
}

//--- auto3-constraint-fails.cpp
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
template <typename T> concept Small = std::is_same_v<T, int32_t>;
Small auto f(int64_t x) { return x; }
Small auto g() { }
template <typename T> void h(T x) {
    Small auto y = x;
}
int main() {
    double d = 1.0;
    int32_t i = 1;
    Small auto a = 1.0;
    const Small auto& c = d;
    Small auto* p = &d;
    Small auto&& q = i;
    Small decltype(auto) r = (i);
    h(1);
    h(1.0);
    Missing auto m = 1;
    return 0;
}

//--- auto3-trailing.cpp
#include <cstdint>
template <typename T> concept Any = true;
Any auto f() -> int32_t { return 1; }
int main() {
    return 0;
}

//--- auto3-packs.cpp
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
template <typename T> concept Small = sizeof(T) <= 4;
int32_t sum(auto... xs) { return (0 + ... + xs); }
int32_t count(int32_t a, const auto&... xs) { return a + static_cast<int32_t>(sizeof...(xs)); }
int32_t small(Small auto... xs) { return (0 + ... + xs); }
struct P {
    int32_t all(auto... xs) const { return (0 + ... + xs); }
};
int main() {
    auto l = [](auto... xs) { return (xs + ...); };
    std::println("{} {} {} {} {} {}", sum(1, 2, 3), sum(), count(1, 2.0, true), small(1, 2), P{}.all(4, 5), l(1, 2));
    return 0;
}

//--- auto3-pack-constraint.cpp
#include <cstdint>
template <typename T> concept Small = sizeof(T) <= 4;
int32_t small(Small auto... xs) { return (0 + ... + xs); }
int main() {
    return small(1, 2.0);
}

//--- auto5-where.cpp
#include <cstdint>
struct S {
    auto n = 1;
};
auto g[2] = {1, 2};
int main() {
    int32_t x = 1;
    auto a;
    auto b = static_cast<auto>(x);
    return 0;
}

//--- auto9-return-nothing.cpp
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
auto f() { }
auto* g() { }
auto& h() { }
auto* k() { return; }
int main() {
    static_assert(std::is_same_v<decltype(f()), void>);
    return 0;
}

//--- auto8-returns-agree.cpp
#include <cstdint>
auto f(bool b) {
    if (b) return 1;
    return 2.0;
}
auto* g(bool b, int32_t* p, const int32_t* q) {
    if (b) return p;
    return q;
}
int main() {
    return 0;
}

//--- auto11-recursion.cpp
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
auto sum(int32_t i) {
    if (i == 1) return i;
    else return sum(i - 1) + i;
}
int main() {
    std::println("{}", sum(4));
    return 0;
}

//--- auto11-not-known-yet.cpp
#include <cstdint>
auto f(int32_t i) {
    if (i > 1) return f(i - 1) + 1;
    return i;
}
int main() {
    auto n = n;
    return 0;
}

//--- auto12-template-address.cpp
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
template <typename T> auto f(T t) { return t; }
template <typename T> auto f(T* t) { return *t; }
using Fint = decltype(f(1));
using Fn = int32_t(*)(int32_t*);
int main() {
    int32_t x = 3;
    static_assert(std::is_same_v<Fint, int32_t>);
    static_assert(std::is_same_v<decltype(f(&x)), int32_t>);
    Fn p = &f;
    return p(&x) - 3;
}

//--- auto14-virtual.cpp
#include <cstdint>
struct S {
    virtual auto f() { return 1; }
    virtual int32_t g() { return 1; }
    virtual decltype(auto) h() { return 1; }
    virtual ~S() {}
};
struct D : S {
    auto g() { return 2; }
};
int main() {
    return 0;
}

//--- deduct3-lists.cpp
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
    auto x1 = {1, 2};
    auto x5{3};
    return 0;
}

//--- deduct3-lists-wrong.cpp
int main() {
    auto x2 = {1, 2.0};
    auto x3{1, 2};
    decltype(auto) x6 = {1, 2};
    return 0;
}

//--- deduct4-example-3.cpp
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
int32_t&& f() { static int32_t n = 1; return std::move(n); }
auto f1(int32_t& x) -> decltype((x)) { return (x); }
auto f2(int32_t& x) -> decltype(auto) { return (x); }
int main() {
    int32_t i = 1;
    auto x3a = i;
    decltype(auto) x3d = i;
    auto x4a = (i);
    decltype(auto) x4d = (i);
    auto x5a = f();
    decltype(auto) x5d = f();
    auto* x7a = &i;
    static_assert(std::is_same_v<decltype(x3a), int32_t>);
    static_assert(std::is_same_v<decltype(x3d), int32_t>);
    static_assert(std::is_same_v<decltype(x4a), int32_t>);
    static_assert(std::is_same_v<decltype(x4d), int32_t&>);
    static_assert(std::is_same_v<decltype(x5a), int32_t>);
    static_assert(std::is_same_v<decltype(x5d), int32_t&&>);
    static_assert(std::is_same_v<decltype(x7a), int32_t*>);
    static_assert(std::is_same_v<decltype(f1(i)), int32_t&>);
    static_assert(std::is_same_v<decltype(f2(i)), int32_t&>);
    x4d = 2;
    std::println("{}", i);
    return 0;
}

//--- deduct4-plain-only.cpp
#include <cstdint>
int main() {
    int32_t i = 1;
    decltype(auto)* a = &i;
    const decltype(auto) b = i;
    decltype(auto)& c = i;
    return 0;
}

//--- deduct4-forwarding-return.cpp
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
struct S {
    int32_t n = 1;
    auto&& get() { return n; }
    auto&& moved() { return std::move(n); }
    const auto& view() const { return n; }
};
int main() {
    S s;
    static_assert(std::is_same_v<decltype(s.get()), int32_t&>);
    static_assert(std::is_same_v<decltype(s.moved()), int32_t&&>);
    static_assert(std::is_same_v<decltype(s.view()), const int32_t&>);
    s.get() = 5;
    std::println("{} {}", s.n, s.view());
    return 0;
}

//--- class1-arguments-left-out.cpp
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
template <typename T> struct Box {
    Box(T x) : v{x} {}
    T v;
};
template <typename A, typename B> struct Two {
    A a;
    B b;
};
int main() {
    Box b{1};
    const Box c{2.5};
    Two t{1, 2.5};
    auto d = Box{'x'};
    std::vector v = {1, 2, 3};
    std::pair p{1, 2.5};
    static_assert(std::is_same_v<decltype(b), Box<int32_t>>);
    static_assert(std::is_same_v<decltype(c), const Box<double>>);
    static_assert(std::is_same_v<decltype(t), Two<int32_t, double>>);
    static_assert(std::is_same_v<decltype(d), Box<char>>);
    static_assert(std::is_same_v<decltype(v), std::vector<int32_t>>);
    static_assert(std::is_same_v<decltype(p), std::pair<int32_t, double>>);
    std::println("{} {} {} {} {} {}", b.v, c.v, t.b, d.v, v.size(), p.second);
    return 0;
}

//--- class1-no-declarator-operators.cpp
template <typename T> struct Box {
    Box(T x) : v{x} {}
    T v;
};
Box f() { return Box{1}; }
void g(Box b) { }
int main() {
    Box a{1};
    Box& r = a;
    Box* p = &a;
    return 0;
}
