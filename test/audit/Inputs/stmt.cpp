// The C++ twins of test/audit/stmt.kn, for utils/audit.py --cxx.

//--- pre4-condition-converts.cpp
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
struct F {
    int32_t* n;
    operator bool() const { return *n > 0; }
};
int main() {
    int32_t n = 2;
    if (F{&n}) std::print("if ");
    while (F{&n}) --n;
    std::print("{} ", n);
    std::optional<int32_t> o = 3;
    for (; o; o.reset()) std::print("for ");
    do std::print("do "); while (o);
    std::println("");
    return 0;
}

//--- pre4-number-is-no-condition.cpp
#include <cstdint>
int main() {
    int32_t x = 1;
    int32_t* p = &x;
    if (x) {}
    while (p) { p = nullptr; }
    return 0;
}

//--- pre5-class-without-bool.cpp
#include <cstdint>
struct S { int32_t v; };
int main() {
    S s{1};
    if (s) {}
    return 0;
}

//--- pre5-declaration-as-condition.cpp
#include <cstdint>
int32_t f() { return 1; }
int main() {
    if (int32_t y = f()) {}
    switch (int32_t y = f()) { case 1: break; default: break; }
    return 0;
}

//--- label1-goto.cpp
#include <cstdint>
int main() {
    int32_t i = 0;
again:
    ++i;
    if (i < 3) goto again;
    return 0;
}

//--- label1-same-name-twice.cpp
int main() {
a:;
a:;
    return 0;
}

//--- label2-case-outside.cpp
int main() {
    case 1: return 1;
    default: return 2;
}

//--- label2-case-in-a-loop.cpp
#include <cstdint>
int main() {
    int32_t n = 2;
    switch (n) {
        default: break;
        case 0:
            while (n > 0) {
                --n;
                case 1: --n;
            }
            break;
    }
    return 0;
}

//--- expr1-values-are-dropped.cpp
#include <cstdint>
int main() {
    int32_t x = 1;
    x;
    x + 1;
    ;
    while (x < 3) ++x;
    for (; x < 5; ++x);
    if (x > 9);
    return x - 5;
}

//--- expr1-temporaries-end.cpp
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
    int32_t v;
    T(int32_t x) : v{x} { std::print("+{} ", v); }
    ~T() { std::print("-{} ", v); }
};
int main() {
    T{1};
    T{2}.v;
    std::print("next ");
    if (T{3}.v == 3) std::print("in ");
    std::println("");
    return 0;
}

//--- block1-scopes.cpp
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
    int32_t x = 1;
    {
        std::print("{} ", x);
        int32_t x = 2;
        { int32_t x = 3; std::print("{} ", x); }
        std::print("{} ", x);
    }
    {}
    std::println("{}", x);
    return 0;
}

//--- block1-out-of-scope.cpp
#include <cstdint>
int main() {
    { int32_t y = 1; }
    int32_t n = 0;
    while (n < 1) int32_t z = ++n;
    y = 2;
    z = 2;
    return 0;
}

//--- select2-own-scope.cpp
#include <cstdint>
int main() {
    if (int32_t x = 1; x > 0) {
        int32_t x = 2;
    } else {
        int32_t x = 3;
    }
    if (int32_t x = 1; x > 0) { { int32_t x = 2; } }
    switch (int32_t y = 1; y) {
        case 1: int32_t y = 2; break;
        default: break;
    }
    return 0;
}

//--- if1-dangling-else.cpp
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
int32_t f(int32_t x) {
    if (x > 0)
        if (x > 5) return 1;
        else return 2;
    return 3;
}
int main() {
    std::println("{} {} {}", f(7), f(1), f(0));
    return 0;
}

//--- if1-else-alone.cpp
int main() {
    else return 1;
    return 0;
}

//--- if2-constexpr.cpp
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
template <typename T> int32_t length(const T& x) {
    if constexpr (std::same_as<T, int32_t>) return 4;
    else return int32_t(x.size());
}
template <typename... T> int32_t count(T... xs) {
    if constexpr (sizeof...(xs) > 1) return 2;
    else if constexpr (sizeof...(xs) == 1) return 1;
    else return 0;
}
struct K { constexpr operator bool() const { return true; } };
int main() {
    if constexpr (K{}) std::print("k ");
    if constexpr (constexpr int32_t q = 3; q == 4) std::print("no "); else std::print("{} ", q);
    std::println("{} {} {} {} {}", length(1), length(std::string{"ab"}), count(), count(1), count(1, 2));
    return 0;
}

//--- if2-discarded-needs-no-definition.cpp
#include <cstdint>
extern "C" int32_t nowhere_to_be_found();
int main() {
    if constexpr (false) return nowhere_to_be_found();
    return 0;
}

//--- if2-not-constant.cpp
#include <cstdint>
int32_t f(int32_t x) {
    if constexpr (x > 0) return 1;
    return 0;
}
int main() { return f(0); }

//--- if2-discarded-is-checked.cpp
int main() {
    if constexpr (true) { return 0; }
    else { return missing; }
}

//--- if2-narrowing.cpp
#include <cstdint>
int main() {
    if constexpr (sizeof(int32_t)) {}
    return 0;
}

//--- if3-init.cpp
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
int32_t f(int32_t x) { return x + 1; }
int main() {
    int32_t k = 0;
    if (int32_t n = f(7); n == 8) std::print("{} ", n); else std::print("no{} ", n);
    if (k = 5; k > 4) std::print("{} ", k);
    if (f(1); true) std::print("call ");
    if (; k == 5) std::print("empty ");
    if (auto c = [] { int32_t z = 1; return z; }; c() == 1) std::print("lambda ");
    std::println("");
    return 0;
}

//--- if3-init-lifetime.cpp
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
    int32_t v;
    T(int32_t x) : v{x} { std::print("+{} ", v); }
    ~T() { std::print("-{} ", v); }
};
int main() {
    if (T t{6}; t.v == 5) {}
    else if (T u{7}; u.v == 7) std::print("in ");
    else std::print("out ");
    std::println("");
    return 0;
}

//--- if3-init-errors.cpp
int main() {
    if (Foo x = 1; x > 0) { x; } else { x; }
    if (struct S {}; true) {} else {}
    return 0;
}

//--- if3-alias.cpp
#include <cstdint>
int main() {
    if (using T = int32_t; true) { T x = 1; }
    return 0;
}

//--- if5-consteval.cpp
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
constexpr int32_t f() {
    if consteval { return 1; } else { return 2; }
}
constexpr int32_t g() {
    if !consteval { return 3; }
    return 4;
}
int main() {
    constexpr int32_t a = f();
    constexpr int32_t b = g();
    std::println("{} {} {} {}", a, f(), b, g());
    return 0;
}

//--- if4-consteval-braces.cpp
constexpr void f(bool b) {
    if (true)
        if consteval { }
        else ;
}
int main() { return 0; }

//--- switch2-types.cpp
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
enum class E : uint8_t { A, B };
int main() {
    int64_t big = 5000000000;
    switch (big) { case 5000000000: std::print("big "); break; case -5000000000: break; default: break; }
    uint64_t u = 18446744073709551615;
    switch (u) { case 18446744073709551615: std::print("u64 "); break; default: break; }
    uint32_t w = 4000000000;
    switch (w) { case 4000000000: std::print("u32 "); break; default: break; }
    int8_t c = -3;
    switch (c) { case 1 - 4: std::print("i8 "); break; default: break; }
    switch ('x') { case 'x': std::print("char "); break; default: break; }
    switch (E::B) { case E::A: break; case E::B: std::print("enum "); break; }
    std::println("");
    return 0;
}

//--- switch2-class.cpp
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
enum class E { A, B };
struct W { int32_t v; operator int32_t() const { return v; } };
struct Z { operator E() const { return E::B; } };
struct R { int32_t v; operator const int32_t&() const { return v; } };
int main() {
    switch (W{3}) { case 3: std::print("3 "); break; default: break; }
    switch (Z{}) { case E::A: break; case E::B: std::print("B "); break; }
    R r{5};
    switch (r) { case 5: std::print("5 "); break; default: break; }
    std::println("");
    return 0;
}

//--- switch2-class-errors.cpp
#include <cstdint>
struct X {
    operator int32_t() const { return 1; }
    operator int64_t() const { return 1; }
};
struct Y { operator int32_t() const { return 1; } };
struct N { operator int32_t() { return 1; } };
struct S { int32_t v; };
int main() {
    const N n{};
    switch (X{}) { default: break; }
    switch (Y{}) { default: break; }
    switch (n) { default: break; }
    switch (S{1}) { default: break; }
    return 0;
}

//--- switch2-not-an-integer.cpp
#include <cstdint>
int main() {
    double d = 1.0;
    int32_t x = 1;
    int32_t* p = &x;
    switch (d) { default: break; }
    switch (p) { default: break; }
    return 0;
}

//--- switch2-bool.cpp
int main() {
    bool b = true;
    switch (b) { default: break; }
    return 0;
}

//--- switch2-case-values.cpp
#include <cstdint>
int main() {
    int32_t x = 1;
    uint8_t c = 1;
    switch (x) { case x: break; default: break; }
    switch (x) { case 2: break; case 1 + 1: break; default: break; }
    switch (x) { case 4294967296: break; default: break; }
    return 0;
}

//--- switch2-case-out-of-range.cpp
#include <cstdint>
int main() {
    uint8_t c = 1;
    switch (c) { case 256: break; default: break; }
    return 0;
}

//--- switch2-enum-cases.cpp
enum class E { A, B };
int main() {
    switch (E::A) { case 0: break; default: break; }
    return 0;
}

//--- switch2-enum-incomplete.cpp
enum class E { A, B };
int main() {
    switch (E::A) { case E::A: break; }
    return 0;
}

//--- switch3-two-defaults.cpp
int main() {
    switch (1) { default: break; default: break; }
    return 0;
}

//--- switch4-nested.cpp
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
int32_t f(int32_t a, int32_t b) {
    switch (a) {
        case 1:
            switch (b) { case 1: return 11; default: break; }
            break;
        default: return 0;
    }
    return 1;
}
int main() {
    std::println("{} {} {}", f(1, 1), f(1, 2), f(2, 1));
    return 0;
}

//--- switch5-default-anywhere.cpp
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
int32_t f(int32_t x) {
    switch (x) {
        default: return 9;
        case 1: return 1;
        case 2: case 3: return 23;
    }
}
int main() {
    switch (5) {}
    switch (5) { case 4: std::print("no "); break; }
    std::println("{} {} {} {}", f(1), f(2), f(3), f(4));
    return 0;
}

//--- switch6-fall-through.cpp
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
    for (int32_t i = 0; i < 3; ++i)
        switch (i) {
            case 0: std::print("0 "); [[fallthrough]];
            case 1: std::print("1 "); break;
            default: std::print("d "); break;
        }
    std::println("");
    return 0;
}

//--- switch6-silent-fall-through.cpp
#include <cstdint>
int main() {
    int32_t x = 1;
    switch (x) {
        case 1: x = 2;
        case 2: break;
        default: break;
    }
    return 0;
}

//--- switch6-no-braces.cpp
int main() {
    switch (2) case 2: return 0;
}

//--- switch6-statement-first.cpp
#include <cstdint>
int main() {
    int32_t x = 1;
    switch (x) { x = 5; case 1: break; default: break; }
    return 0;
}

//--- switch6-case-range.cpp
#include <cstdint>
int main() {
    int32_t x = 1;
    switch (x) { case 1 ... 5: break; default: break; }
    return 0;
}

//--- switch7-init.cpp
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
    int32_t v;
    T(int32_t x) : v{x} { std::print("+{} ", v); }
    ~T() { std::print("-{} ", v); }
};
int32_t f(int32_t x) { return x * 2; }
int32_t g() {
    while (true) {
        switch (T t{2}; t.v) { case 2: break; default: return 1; }
        switch (T t{3}; t.v) { case 3: return 4; default: continue; }
    }
}
int main() {
    switch (int32_t n = f(1); n) { case 2: std::print("two {} ", n); break; default: break; }
    switch (f(5); 3) { case 3: std::print("three "); break; default: break; }
    switch (; 4) { case 4: std::print("four "); break; default: break; }
    std::println("{}", g());
    return 0;
}

//--- iter2-body-scope.cpp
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
    int32_t v;
    T(int32_t x) : v{x} { std::print("+{} ", v); }
    ~T() { std::print("-{} ", v); }
};
int main() {
    int32_t i = 0;
    while (++i < 3) T t{i};
    do T t{i}; while (++i < 5);
    std::println("");
    return 0;
}

//--- do1-continue.cpp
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
    int32_t n = 0;
    do {
        ++n;
        if (n == 2) continue;
        std::print("{} ", n);
    } while (n < 4);
    std::println("");
    return 0;
}

//--- do1-condition-scope.cpp
int main() {
    do { bool again = false; } while (again);
    return 0;
}

//--- for1-order.cpp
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
    int32_t v;
    T(int32_t x) : v{x} { std::print("+{} ", v); }
    ~T() { std::print("-{} ", v); }
};
int main() {
    for (T t{5}; t.v > 3; --t.v) {
        T u{t.v * 10};
        if (t.v == 4) continue;
        std::print("b ");
    }
    std::println("");
    int32_t j = 9;
    for (j = 0; T{j}.v < 2; ++j) std::print("j{} ", j);
    std::println("");
    return 0;
}

//--- for2-parts-left-out.cpp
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
int32_t f() { for (;;) return 1; }
int32_t g() { for (; true;) { return 2; } }
int main() {
    int32_t i = 0;
    for (;;) if (++i > 5) break;
    for (; i < 8;) ++i;
    std::println("{} {} {}", i, f(), g());
    return 0;
}

//--- for1-body-redeclares.cpp
#include <cstdint>
int main() {
    for (int32_t i = 0; i < 1; ++i) {
        int32_t i = 5;
    }
    return 0;
}

//--- ranged1-class.cpp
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
struct It {
    int32_t i;
    int32_t operator*() const { return i; }
    It& operator++() { ++i; return *this; }
    bool operator==(int32_t end) const { return i == end; }
};
struct Upto {
    int32_t n;
    It begin() const { return It{0}; }
    int32_t end() const { return n; }
};
int main() {
    for (int32_t x : Upto{3}) std::print("{} ", x);
    std::vector<int32_t> v = {1, 2, 3};
    for (auto& x : v) x *= 2;
    for (const auto& x : v) std::print("{} ", x);
    for (auto&& x : v) { if (x == 4) continue; std::print("{} ", x); }
    for (int64_t x : v) { if (x == 4) break; std::print("{} ", x); }
    for (int32_t v : v) std::print("{} ", v);
    std::println("");
    return 0;
}

//--- ranged1-init.cpp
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
    int32_t v;
    T(int32_t x) : v{x} { std::print("+{} ", v); }
    ~T() { std::print("-{} ", v); }
};
int32_t f() {
    std::vector<int32_t> v = {1, 2, 3};
    for (T t{9}; int32_t x : v) {
        T u{x};
        if (x == 1) continue;
        if (x == 2) return x + t.v;
    }
    return 0;
}
int main() {
    std::vector<int32_t> v = {1, 2};
    for (int32_t i = 0; auto& x : v) { x += i; ++i; }
    int32_t n = 0;
    for (n = 3; auto x : v) std::print("{} ", x + n);
    for (; auto x : v) std::print("{} ", x);
    std::println("{}", f());
    return 0;
}

//--- ranged1-braces.cpp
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
    int32_t v;
    T(int32_t x) : v{x} { std::print("+{} ", v); }
    ~T() { std::print("-{} ", v); }
};
template <typename... A> int32_t sum(A... xs) {
    int32_t s = 0;
    for (auto x : {xs...}) s += x;
    return s;
}
constexpr int32_t six() {
    int32_t s = 0;
    for (int32_t x : {1, 2, 3}) s += x;
    return s;
}
static_assert(six() == 6);
int main() {
    int32_t a = 7;
    int32_t b = 8;
    for (int32_t x : {1, 2}) std::print("{} ", x);
    for (const auto& x : {a, 5, b}) std::print("{} ", x);
    for (uint8_t x : {6, 255}) std::print("{} ", x);
    for (int64_t x : {5000000000, 6000000000}) std::print("{} ", x);
    for (int32_t* p : {&a, &b}) *p += 1;
    for (std::string s : {"ab", "cd"}) std::print("{} ", s);
    std::println("{} {}", a + b, sum(1, 2, 3));
    for (const T& t : {T{1}, T{2}}) std::print("b{} ", t.v);
    std::println("");
    return 0;
}

//--- ranged1-braces-errors.cpp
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
    int32_t a = 1;
    int64_t b = 2;
    for (auto x : {a, b}) {}
    for (auto x : {1, 2.5}) {}
    for (auto x : {}) {}
    for (auto& x : {1, 2}) { x = 3; }
    for (auto x : {{1}, {2}}) {}

    return 0;
}

//--- ranged1-braces-literals.cpp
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
    for (int64_t x : {1, 5000000000}) std::print("{} ", x);
    std::println("");
    return 0;
}

//--- ranged1-temporaries.cpp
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
struct Vec {
    std::vector<int32_t> v;
    const std::vector<int32_t>& items() const { return v; }
    ~Vec() { std::print("~Vec "); }
};
Vec make() {
    std::vector<int32_t> v = {1, 7};
    return Vec{v};
}
int main() {
    for (auto x : make().items()) std::print("{} ", x);
    std::println("");
    return 0;
}

//--- ranged1-no-begin.cpp
#include <cstdint>
struct S { int32_t v; };
struct P {
private:
    int32_t* begin() { return nullptr; }
    int32_t* end() { return nullptr; }
};
int main() {
    int32_t n = 3;
    int32_t* p = &n;
    S s{1};
    P q{};
    for (auto x : n) {}
    for (auto x : p) {}
    for (auto x : s) {}
    for (auto x : q) {}

    return 0;
}

//--- ranged1-free-begin.cpp
#include <cstdint>
struct R { int32_t* first; int32_t* last; };
int32_t* begin(const R& r) { return r.first; }
int32_t* end(const R& r) { return r.last; }
int main() {
    R r{nullptr, nullptr};
    for (auto x : r) {}
    return 0;
}

//--- ranged1-redeclare.cpp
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
    std::vector<int32_t> v = {1};
    for (int32_t x : v) { int32_t x = 1; }
    for (int32_t i = 0; int32_t x : v) { int32_t i = 1; }
    for (int32_t i = 0; int32_t i : v) {}
    return 0;
}

//--- ranged2-variable.cpp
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
    int32_t x = 0;
    std::vector<int32_t> v = {1};
    for (x : v) {}
    for (static int32_t y : v) {}
    for (constexpr int32_t y : v) {}
    for (Foo y : v) {}
    return 0;
}

//--- jump2-order.cpp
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
    int32_t v;
    T(int32_t x) : v{x} {}
    ~T() { std::print("-{} ", v); }
};
int32_t f() {
    T a{1};
    for (int32_t i = 0;; ++i) {
        T b{2};
        { T c{3}; if (i == 0) continue; }
        { T d{4}; if (i == 1) break; }
    }
    T e{5};
    return 0;
}
int main() {
    f();
    std::println("");
    return 0;
}

//--- break1-outside.cpp
int main() {
    break;
    continue;
    switch (1) { default: continue; }
    while (true) {
        auto f = [] { break; };
        return 0;
    }
}

//--- return2-operands.cpp
#include <cstdint>
int32_t e() { return 1; }
void a() { return 1; }
int32_t b() { return; }
void v() {}
int32_t c() { return v(); }
int main() { return 0; }

//--- return2-void-and-prvalue.cpp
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
struct N {
    int32_t v;
    N(int32_t x) : v{x} {}
    N(const N&) = delete;
    N(N&&) = delete;
};
N make() { return N{4}; }
N again() { return make(); }
void f() { std::print("f "); }
void g() { return f(); }
int main() {
    g();
    N n = again();
    std::println("{}", n.v);
    if (n.v == 5) return 1;
}

//--- return3-destructor.cpp
struct A {
    A() {}
private:
    ~A() {}
};
A f() { return A{}; }
int main() { return 0; }

//--- return4-off-the-end.cpp
#include <cstdint>
int32_t a(bool b) { if (b) return 1; }
int32_t b(bool b) { do { if (b) break; return 1; } while (true); }
int32_t c(bool b) { do { if (b) continue; return 1; } while (false); }
int32_t d(int32_t x) { do { switch (x) { case 1: continue; default: return 2; } } while (false); }
int32_t e(int32_t x) { do { return x; } while (x > 0); }
int32_t f(int32_t x) { do { if (x > 3) return x; ++x; } while (true); }
int32_t g(int32_t x) { do { while (x > 3) { if (x == 5) break; --x; } return x; } while (false); }
int main() { return 0; }

//--- return5-order.cpp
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
    int32_t v;
    T(int32_t x) : v{x} { std::print("+{} ", v); }
    T(const T& o) : v{o.v + 100} { std::print("+{} ", v); }
    ~T() { std::print("-{} ", v); }
};
const T& id(const T& t) { return t; }
T f() {
    T l{1};
    return id(T{2});
}
int main() {
    { T a = f(); }
    std::println("");
    return 0;
}

//--- dcl2-jump-past-a-variable.cpp
#include <cstdint>
int main() {
    switch (2) {
        case 1: int32_t v = 1; break;
        case 2: v = 2; break;
        default: break;
    }
    return 0;
}

//--- dcl2-each-case-a-scope.cpp
#include <cstdint>
int main() {
    switch (2) {
        case 1: int32_t v = 1; return v;
        case 2: int32_t w = 0; return w;
        default: return 3;
    }
}

//--- dcl3-static.cpp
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
    int32_t v;
    T(int32_t x) : v{x} { std::print("+{} ", v); }
    ~T() { std::println("-{}", v); }
};
int32_t next(int32_t x) {
    static T t{x};
    return ++t.v;
}
int main() {
    std::print("start ");
    next(5);
    std::println("{}", next(9));
    return 0;
}

//--- dcl1-other-declarations.cpp
#include <cstdint>
int main() {
    extern int32_t z;
    namespace n = std;
    using T = int32_t;
    typedef int32_t U;
    struct S { int32_t a; };
    int32_t a = 1, b = 2;
    return 0;
}

//--- ambig1-declaration-or-expression.cpp
#include <cstdint>
struct T {
    int32_t m;
    T(int32_t x) : m{x} {}
};
int main() {
    int32_t a = 1;
    T(a).m;
    T(a);
    T(d);
    return 0;
}

//--- ambig1-expressions.cpp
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
    int32_t m;
    T(int32_t x) : m{x} {}
    int32_t operator()(int32_t x) const { return m + x; }
    T* operator->() { return this; }
};
int main() {
    int32_t a = 1;
    T(a)->m = 7;
    int32_t(a) + 1;
    std::println("{}", T(a)(5));
    return 0;
}

//--- try-block.cpp
int main() {
    try {
        return missing;
    } catch (...) {
        return 2;
    }
    return 0;
}

//--- attributes.cpp
#include <cstdint>
int main() {
    int32_t x = 1;
    if (x > 0) [[likely]] { x = 2; } else [[unlikely]] { x = 3; }


    switch (x) {
        [[likely]] case 2: break;
        default: break;
    }
    [[maybe_unused]] int32_t y = 4;
    return y - 4;
}
