// The C++ twins of test/audit/except.kn, for utils/audit.py --cxx.

//--- ctor2-locals.cpp
#include <array>
#include <cstdint>
#include <cstdio>
#include <exception>
#include <expected>
#include <initializer_list>
#include <memory>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>
enum class Err { Bad };
using I = int32_t;
struct R {
    int32_t v;
    R(int32_t v) : v{v} { std::println("make {}", v); }
    R(R&& o) : v{o.v} { o.v = 0; }
    ~R() { if (v != 0) std::println("drop {}", v); }
};
I fail(int32_t n) {
    if (n < 0) throw Err::Bad;
    return n;
}
int32_t use(const R& r, int32_t n) { return r.v + n; }
#define show(e) \
    do { \
        try { \
            int32_t v = e; \
            std::println("= {}", v); \
        } catch (Err) { \
            std::println("failed"); \
        } \
    } while (0)
I f() {
    R a{1};
    { R gone{2}; }
    R b{3};
    int32_t n = fail(-1);
    R never{4};
    return n;
}
int main() {
    show(f());
    return 0;
}

//--- ctor2-nested-blocks.cpp
#include <array>
#include <cstdint>
#include <cstdio>
#include <exception>
#include <expected>
#include <initializer_list>
#include <memory>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>
enum class Err { Bad };
using I = int32_t;
struct R {
    int32_t v;
    R(int32_t v) : v{v} { std::println("make {}", v); }
    R(R&& o) : v{o.v} { o.v = 0; }
    ~R() { if (v != 0) std::println("drop {}", v); }
};
I fail(int32_t n) {
    if (n < 0) throw Err::Bad;
    return n;
}
int32_t use(const R& r, int32_t n) { return r.v + n; }
#define show(e) \
    do { \
        try { \
            int32_t v = e; \
            std::println("= {}", v); \
        } catch (Err) { \
            std::println("failed"); \
        } \
    } while (0)
I inner(int32_t n) {
    for (int32_t i = 1; i < 3; ++i) {
        R r{i};
        if (i == 2) { R q{9}; fail(n); }
    }
    return 5;
}
I outer(int32_t n) {
    R o{7};
    return inner(n) + 1;
}
int main() {
    show(outer(-1));
    show(outer(1));
    return 0;
}

//--- ctor3-members-made.cpp
#include <array>
#include <cstdint>
#include <cstdio>
#include <exception>
#include <expected>
#include <initializer_list>
#include <memory>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>
enum class Err { Bad };
using I = int32_t;
struct R {
    int32_t v;
    R(int32_t v) : v{v} { std::println("make {}", v); }
    R(R&& o) : v{o.v} { o.v = 0; }
    ~R() { if (v != 0) std::println("drop {}", v); }
};
I fail(int32_t n) {
    if (n < 0) throw Err::Bad;
    return n;
}
int32_t use(const R& r, int32_t n) { return r.v + n; }
#define show(e) \
    do { \
        try { \
            int32_t v = e; \
            std::println("= {}", v); \
        } catch (Err) { \
            std::println("failed"); \
        } \
    } while (0)
struct Pair { R a; R b; };
I f(int32_t n) {
    Pair p{R{1}, R{fail(n)}};
    return p.a.v + p.b.v;
}
int main() {
    show(f(-1));
    show(f(2));
    return 0;
}

//--- ctor3-array-elements.cpp
#include <array>
#include <cstdint>
#include <cstdio>
#include <exception>
#include <expected>
#include <initializer_list>
#include <memory>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>
enum class Err { Bad };
using I = int32_t;
struct R {
    int32_t v;
    R(int32_t v) : v{v} { std::println("make {}", v); }
    R(R&& o) : v{o.v} { o.v = 0; }
    ~R() { if (v != 0) std::println("drop {}", v); }
};
I fail(int32_t n) {
    if (n < 0) throw Err::Bad;
    return n;
}
int32_t use(const R& r, int32_t n) { return r.v + n; }
#define show(e) \
    do { \
        try { \
            int32_t v = e; \
            std::println("= {}", v); \
        } catch (Err) { \
            std::println("failed"); \
        } \
    } while (0)
I f(int32_t n) {
    std::array<R, 3> a{R{1}, R{2}, R{fail(n)}};
    return a[2].v;
}
int main() {
    show(f(-1));
    show(f(3));
    return 0;
}

//--- ctor3-constructor.cpp
#include <array>
#include <cstdint>
#include <cstdio>
#include <exception>
#include <expected>
#include <initializer_list>
#include <memory>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>
enum class Err { Bad };
using I = int32_t;
struct R {
    int32_t v;
    R(int32_t v) : v{v} { std::println("make {}", v); }
    R(R&& o) : v{o.v} { o.v = 0; }
    ~R() { if (v != 0) std::println("drop {}", v); }
};
I fail(int32_t n) {
    if (n < 0) throw Err::Bad;
    return n;
}
int32_t use(const R& r, int32_t n) { return r.v + n; }
#define show(e) \
    do { \
        try { \
            int32_t v = e; \
            std::println("= {}", v); \
        } catch (Err) { \
            std::println("failed"); \
        } \
    } while (0)
struct Owner {
    R r;
    int32_t n;
    Owner(int32_t n) : r{1}, n{fail(n)} {}
};
int main() {
    try { Owner o{-1}; } catch (Err) { std::println("failed"); }
    return 0;
}

//--- ctor3-factory.cpp
#include <array>
#include <cstdint>
#include <cstdio>
#include <exception>
#include <expected>
#include <initializer_list>
#include <memory>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>
enum class Err { Bad };
using I = int32_t;
struct R {
    int32_t v;
    R(int32_t v) : v{v} { std::println("make {}", v); }
    R(R&& o) : v{o.v} { o.v = 0; }
    ~R() { if (v != 0) std::println("drop {}", v); }
};
I fail(int32_t n) {
    if (n < 0) throw Err::Bad;
    return n;
}
int32_t use(const R& r, int32_t n) { return r.v + n; }
#define show(e) \
    do { \
        try { \
            int32_t v = e; \
            std::println("= {}", v); \
        } catch (Err) { \
            std::println("failed"); \
        } \
    } while (0)
class Owner {
public:
    Owner(int32_t n) : r{1}, n{fail(n)} {}
    int32_t sum() const { return r.v + n; }
private:
    R r;
    int32_t n;
};
I f(int32_t n) { return Owner{n}.sum(); }
int main() {
    show(f(-1));
    show(f(4));
    return 0;
}

//--- ctor2-temporaries.cpp
#include <array>
#include <cstdint>
#include <cstdio>
#include <exception>
#include <expected>
#include <initializer_list>
#include <memory>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>
enum class Err { Bad };
using I = int32_t;
struct R {
    int32_t v;
    R(int32_t v) : v{v} { std::println("make {}", v); }
    R(R&& o) : v{o.v} { o.v = 0; }
    ~R() { if (v != 0) std::println("drop {}", v); }
};
I fail(int32_t n) {
    if (n < 0) throw Err::Bad;
    return n;
}
int32_t use(const R& r, int32_t n) { return r.v + n; }
#define show(e) \
    do { \
        try { \
            int32_t v = e; \
            std::println("= {}", v); \
        } catch (Err) { \
            std::println("failed"); \
        } \
    } while (0)
I f(int32_t n) { return use(R{1}, fail(n)); }
I g(int32_t n) { return R{1}.v + use(R{2}, 1) + fail(n); }
int main() {
    show(f(-1));
    show(f(1));
    show(g(-1));
    show(g(1));
    return 0;
}

//--- ctor2-only-one-side.cpp
#include <array>
#include <cstdint>
#include <cstdio>
#include <exception>
#include <expected>
#include <initializer_list>
#include <memory>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>
enum class Err { Bad };
using I = int32_t;
struct R {
    int32_t v;
    R(int32_t v) : v{v} { std::println("make {}", v); }
    R(R&& o) : v{o.v} { o.v = 0; }
    ~R() { if (v != 0) std::println("drop {}", v); }
};
I fail(int32_t n) {
    if (n < 0) throw Err::Bad;
    return n;
}
int32_t use(const R& r, int32_t n) { return r.v + n; }
#define show(e) \
    do { \
        try { \
            int32_t v = e; \
            std::println("= {}", v); \
        } catch (Err) { \
            std::println("failed"); \
        } \
    } while (0)
I f(int32_t n) { return n > 0 ? R{1}.v : use(R{2}, fail(n)); }
I g(int32_t n) {
    bool b = n != 0 && R{3}.v == 3 && (fail(n)) == 1;
    return b ? 1 : 0;
}
int main() {
    show(f(-1));
    show(f(1));
    show(g(-1));
    show(g(0));
    show(g(1));
    return 0;
}

//--- ctor2-list.cpp
#include <array>
#include <cstdint>
#include <cstdio>
#include <exception>
#include <expected>
#include <initializer_list>
#include <memory>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>
enum class Err { Bad };
using I = int32_t;
struct R {
    int32_t v;
    R(int32_t v) : v{v} { std::println("make {}", v); }
    R(R&& o) : v{o.v} { o.v = 0; }
    ~R() { if (v != 0) std::println("drop {}", v); }
};
I fail(int32_t n) {
    if (n < 0) throw Err::Bad;
    return n;
}
int32_t use(const R& r, int32_t n) { return r.v + n; }
#define show(e) \
    do { \
        try { \
            int32_t v = e; \
            std::println("= {}", v); \
        } catch (Err) { \
            std::println("failed"); \
        } \
    } while (0)
I f(int32_t n) {
    std::initializer_list<R> l = {R{1}, R{2}, R{fail(n)}};
    return int32_t(l.size());
}
int main() {
    show(f(-1));
    show(f(3));
    return 0;
}

//--- ctor2-heap.cpp
#include <array>
#include <cstdint>
#include <cstdio>
#include <exception>
#include <expected>
#include <initializer_list>
#include <memory>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>
enum class Err { Bad };
using I = int32_t;
struct R {
    int32_t v;
    R(int32_t v) : v{v} { std::println("make {}", v); }
    R(R&& o) : v{o.v} { o.v = 0; }
    ~R() { if (v != 0) std::println("drop {}", v); }
};
I fail(int32_t n) {
    if (n < 0) throw Err::Bad;
    return n;
}
int32_t use(const R& r, int32_t n) { return r.v + n; }
#define show(e) \
    do { \
        try { \
            int32_t v = e; \
            std::println("= {}", v); \
        } catch (Err) { \
            std::println("failed"); \
        } \
    } while (0)
I f(int32_t n) {
    std::unique_ptr<R> p = std::make_unique<R>(3);
    std::unique_ptr<R> q = std::make_unique<R>(fail(n));
    return p->v + q->v;
}
int main() {
    show(f(-1));
    show(f(1));
    return 0;
}

//--- ctor2-conditions.cpp
#include <array>
#include <cstdint>
#include <cstdio>
#include <exception>
#include <expected>
#include <initializer_list>
#include <memory>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>
enum class Err { Bad };
using I = int32_t;
struct R {
    int32_t v;
    R(int32_t v) : v{v} { std::println("make {}", v); }
    R(R&& o) : v{o.v} { o.v = 0; }
    ~R() { if (v != 0) std::println("drop {}", v); }
};
I fail(int32_t n) {
    if (n < 0) throw Err::Bad;
    return n;
}
int32_t use(const R& r, int32_t n) { return r.v + n; }
#define show(e) \
    do { \
        try { \
            int32_t v = e; \
            std::println("= {}", v); \
        } catch (Err) { \
            std::println("failed"); \
        } \
    } while (0)
I in_while(int32_t n) {
    while (fail(n) >= 0) { R r{n + 1}; n -= 1; }
    return 1;
}
I in_do(int32_t n) {
    do { R r{n + 5}; n -= 1; } while (fail(n) >= 0);
    return 1;
}
I in_for(int32_t n) {
    for (R r{7}; fail(n) >= 0; n -= 1) { R q{n + 1}; }
    return 1;
}
I in_switch(int32_t n) {
    R r{5};
    switch (fail(n)) {
    case 1: return 10;
    default: break;
    }
    return 0;
}
I in_if(int32_t n) {
    if (int32_t k = fail(n); k > 0) return k;
    return 0;
}
int main() {
    show(in_while(1));
    show(in_do(1));
    show(in_for(1));
    show(in_switch(-1));
    show(in_switch(1));
    show(in_if(-1));
    show(in_if(2));
    return 0;
}

//--- ctor2-range-for.cpp
#include <array>
#include <cstdint>
#include <cstdio>
#include <exception>
#include <expected>
#include <initializer_list>
#include <memory>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>
enum class Err { Bad };
using I = int32_t;
struct R {
    int32_t v;
    R(int32_t v) : v{v} { std::println("make {}", v); }
    R(R&& o) : v{o.v} { o.v = 0; }
    ~R() { if (v != 0) std::println("drop {}", v); }
};
I fail(int32_t n) {
    if (n < 0) throw Err::Bad;
    return n;
}
int32_t use(const R& r, int32_t n) { return r.v + n; }
#define show(e) \
    do { \
        try { \
            int32_t v = e; \
            std::println("= {}", v); \
        } catch (Err) { \
            std::println("failed"); \
        } \
    } while (0)
std::vector<int32_t> two(int32_t n) {
    if (n < 0) throw Err::Bad;
    std::vector<int32_t> v = {1, n};
    return v;
}
I f(int32_t n) {
    int32_t sum = 0;
    for (int32_t x : two(n)) {
        R r{x};
        sum += fail(3 - x);
    }
    return sum;
}
int main() {
    show(f(-1));
    show(f(2));
    show(f(4));
    return 0;
}

//--- ctor2-returned-variable.cpp
#include <array>
#include <cstdint>
#include <cstdio>
#include <exception>
#include <expected>
#include <initializer_list>
#include <memory>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>
enum class Err { Bad };
using I = int32_t;
struct R {
    int32_t v;
    R(int32_t v) : v{v} { std::println("make {}", v); }
    R(R&& o) : v{o.v} { o.v = 0; }
    ~R() { if (v != 0) std::println("drop {}", v); }
};
I fail(int32_t n) {
    if (n < 0) throw Err::Bad;
    return n;
}
int32_t use(const R& r, int32_t n) { return r.v + n; }
#define show(e) \
    do { \
        try { \
            int32_t v = e; \
            std::println("= {}", v); \
        } catch (Err) { \
            std::println("failed"); \
        } \
    } while (0)
std::unique_ptr<R> f(int32_t n) {
    std::unique_ptr<R> r = std::make_unique<R>(4);
    fail(n);
    return r;
}
I g(int32_t n) { return (f(n))->v; }
int main() {
    show(g(-1));
    show(g(1));
    return 0;
}

//--- ctor2-lambda.cpp
#include <array>
#include <cstdint>
#include <cstdio>
#include <exception>
#include <expected>
#include <initializer_list>
#include <memory>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>
enum class Err { Bad };
using I = int32_t;
struct R {
    int32_t v;
    R(int32_t v) : v{v} { std::println("make {}", v); }
    R(R&& o) : v{o.v} { o.v = 0; }
    ~R() { if (v != 0) std::println("drop {}", v); }
};
I fail(int32_t n) {
    if (n < 0) throw Err::Bad;
    return n;
}
int32_t use(const R& r, int32_t n) { return r.v + n; }
#define show(e) \
    do { \
        try { \
            int32_t v = e; \
            std::println("= {}", v); \
        } catch (Err) { \
            std::println("failed"); \
        } \
    } while (0)
I f(int32_t n) {
    auto g = [](int32_t k) -> I {
        R r{k + 2};
        return fail(k) + 1;
    };
    R q{8};
    return g(n);
}
int main() {
    show(f(-1));
    show(f(1));
    return 0;
}

//--- dcl4-static-again.cpp
#include <array>
#include <cstdint>
#include <cstdio>
#include <exception>
#include <expected>
#include <initializer_list>
#include <memory>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>
enum class Err { Bad };
using I = int32_t;
struct R {
    int32_t v;
    R(int32_t v) : v{v} { std::println("make {}", v); }
    R(R&& o) : v{o.v} { o.v = 0; }
    ~R() { if (v != 0) std::println("drop {}", v); }
};
I fail(int32_t n) {
    if (n < 0) throw Err::Bad;
    return n;
}
int32_t use(const R& r, int32_t n) { return r.v + n; }
#define show(e) \
    do { \
        try { \
            int32_t v = e; \
            std::println("= {}", v); \
        } catch (Err) { \
            std::println("failed"); \
        } \
    } while (0)
I number(int32_t n) {
    static int32_t s = fail(n);
    return s;
}
I object(int32_t n) {
    static R s{use(R{1}, fail(n))};
    return s.v;
}
int main() {
    show(number(-1));
    show(number(-2));
    show(number(3));
    show(number(-1));
    show(object(-1));
    show(object(4));
    show(object(-1));
    return 0;
}

//--- throw3-template.cpp
#include <array>
#include <cstdint>
#include <cstdio>
#include <exception>
#include <expected>
#include <initializer_list>
#include <memory>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>
enum class Err { Bad };
using I = int32_t;
struct R {
    int32_t v;
    R(int32_t v) : v{v} { std::println("make {}", v); }
    R(R&& o) : v{o.v} { o.v = 0; }
    ~R() { if (v != 0) std::println("drop {}", v); }
};
I fail(int32_t n) {
    if (n < 0) throw Err::Bad;
    return n;
}
int32_t use(const R& r, int32_t n) { return r.v + n; }
#define show(e) \
    do { \
        try { \
            int32_t v = e; \
            std::println("= {}", v); \
        } catch (Err) { \
            std::println("failed"); \
        } \
    } while (0)
template <typename T> T twice(T n) {
    if (n < T(0)) throw Err::Bad;
    return n + n;
}
template <typename T> I f(T n) { return int32_t(twice(n)); }
int main() {
    show(f(1));
    show(f(int64_t(-1)));
    show(f(2.5));
    return 0;
}

//--- pre1-try-block.cpp
#include <array>
#include <cstdint>
#include <cstdio>
#include <exception>
#include <expected>
#include <initializer_list>
#include <memory>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>
int32_t f(int32_t n) {
    if (n < 0) throw 1;
    return n;
}
int main() {
    try {
        f(-1);
    } catch (int32_t e) {
        std::println("{}", e);
    } catch (...) {
        throw;
    }
    return 0;
}

//--- pre1-function-try.cpp
#include <array>
#include <cstdint>
#include <cstdio>
#include <exception>
#include <expected>
#include <initializer_list>
#include <memory>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>
struct S {
    int32_t v;
    S(int32_t n) try : v{n} {} catch (...) {}
};
void f() try {} catch (...) {}
int main() { return 0; }

//--- handle-by-kind.cpp
#include <array>
#include <cstdint>
#include <cstdio>
#include <exception>
#include <expected>
#include <initializer_list>
#include <memory>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>
enum class Io { Missing, Denied };
struct Syntax { int32_t line; };
int32_t load(int32_t n) {
    if (n == 0) throw Io::Denied;
    if (n == 1) throw Syntax{12};
    return n;
}
int main() {
    for (int32_t i = 0; i < 3; ++i) {
        try {
            std::println("{}", load(i));
        } catch (const Syntax& s) {
            std::println("line {}", s.line);
        } catch (Io) {
            std::println("io");
        }
    }
    return 0;
}

//--- handle-another-error.cpp
#include <array>
#include <cstdint>
#include <cstdio>
#include <exception>
#include <expected>
#include <initializer_list>
#include <memory>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>
enum class A { Bad };
enum class B { Worse };
int32_t f() { throw A::Bad; }
int32_t g() { return f(); }
int32_t h() { try { return f(); } catch (A) { throw B::Worse; } }
int main() { return 0; }

//--- void-function.cpp
#include <array>
#include <cstdint>
#include <cstdio>
#include <exception>
#include <expected>
#include <initializer_list>
#include <memory>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>
enum class Err { Bad };
void check(int32_t n) {
    if (n < 0) throw Err::Bad;
}
void both(int32_t a, int32_t b) {
    check(a);
    std::println("first");
    check(b);
    std::println("second");
}
void report(int32_t a, int32_t b) {
    try {
        both(a, b);
        std::println("done");
    } catch (Err) {
        std::println("failed");
    }
}
int main() {
    report(1, 2);
    report(1, -2);
    report(-1, 2);
    return 0;
}

//--- terminate1-nobody-looks.cpp
#include <array>
#include <cstdint>
#include <cstdio>
#include <exception>
#include <expected>
#include <initializer_list>
#include <memory>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>
struct D {
    int32_t v;
    D(int32_t v) : v{v} {}
    ~D() { std::println("dropped"); }
};
int32_t f() { throw 1; }
int main() {
    D d{1};
    std::println("before");
    std::fflush(stdout);
    return f();
}

//--- terminate-function.cpp
#include <array>
#include <cstdint>
#include <cstdio>
#include <exception>
#include <expected>
#include <initializer_list>
#include <memory>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>
int main() {
    std::terminate();
    return 0;
}

//--- spec1-noexcept.cpp
#include <array>
#include <cstdint>
#include <cstdio>
#include <exception>
#include <expected>
#include <initializer_list>
#include <memory>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>
void a() noexcept {}
void b() noexcept(true) {}
struct S {
    int32_t v = 0;
    S() noexcept = default;
    ~S() noexcept(false) {}
    virtual int32_t f() const noexcept { return v; }
    bool operator==(const S&) const noexcept = default;
};
using F = void(*)() noexcept;
int main() {
    auto l = []() noexcept { return 1; };
    bool k = noexcept(l());
    return 0;
}

//--- spec-move-on-growth.cpp
#include <array>
#include <cstdint>
#include <cstdio>
#include <exception>
#include <expected>
#include <initializer_list>
#include <memory>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>
struct R {
    int32_t v;
    R(int32_t v) : v{v} {}
    R(const R& o) : v{o.v} { std::println("copy"); }
    R(R&& o) : v{o.v} { std::println("move"); }
};
int main() {
    std::vector<R> v{};
    v.emplace_back(1);
    v.emplace_back(2);
    return 0;
}
