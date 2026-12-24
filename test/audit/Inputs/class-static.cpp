// The C++ twins of test/audit/class-static.kn, for utils/audit.py --cxx.

//--- static1-forms.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A {
    static constexpr int32_t limit = 3;
    static inline constinit int32_t count;
    int32_t v = 0;
    static int32_t twice(int32_t x) { return 2 * x; }
};
int main() { return 0; }

//--- static1-named-in-every-way.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { static constexpr int32_t limit = 3; static inline constinit int32_t count = 4; static int32_t f() { return 5; } };
A& get(A& a) { std::println("get"); return a; }
int main() {
    A a{}; A* p = &a;
    std::println("{} {} {}", A::limit, a.limit, p->limit);
    std::println("{} {} {}", A::count, a.count, p->count);
    std::println("{} {} {}", A::f(), a.f(), p->f());
    std::println("{}", get(a).count);
    std::println("{}", get(a).f());
    return 0;
}

//--- static1-through-a-null-pointer-type.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { static inline constinit int32_t count = 4; };
struct B : A {};
struct C : B {};
int main() { C::count = 9; B b{}; b.count += 1; std::println("{} {} {}", A::count, C::count, &B::count == &A::count); return 0; }

//--- static1-same-names-in-the-definition.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { static constexpr int32_t a = 2; static constexpr int32_t b = a * 3; static constexpr int32_t f(int32_t x) { return x + b; } static inline constinit int32_t c = a + b; };
int main() { std::println("{} {} {}", A::b, A::f(1), A::c); return 0; }

//--- static-mfct-no-this.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v = 1; void g() {} static int32_t f() { return v; } static void h() { g(); } static A* i() { return this; } };
int main() { return 0; }

//--- static-mfct-with-an-object.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { static int32_t f(const A& a) { return a.v; } static int32_t g(A* a) { return a->h(); } private: int32_t v = 7; int32_t h() const { return v + 1; } };
int main() { A a{}; std::println("{} {}", A::f(a), A::g(&a)); return 0; }

//--- static-mfct-qualifiers.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { static void f() const {} };
struct B { static void f() & {} };
struct C { static virtual void f() {} };
struct D { virtual static void f() {} };
int main() { return 0; }

//--- static-mfct-volatile.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { static void f() volatile {} };
int main() { return 0; }

//--- static-mfct-same-as-not-static.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { static void f() {} void f() {} };
struct B { static void f() {} void f() const {} };
struct C { static void f(int32_t x) {} void f() const {} };
int main() { return 0; }

//--- static-mfct-outside.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { static int32_t f(); static constexpr int32_t g(); private: static inline constinit int32_t n = 3; };
int32_t A::f() { return n; }
constexpr int32_t A::g() { return 8; }
int main() { static_assert(A::g() == 8, "eight"); std::println("{}", A::f()); return 0; }

//--- static-mfct-static-again-outside.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { static int32_t f(); };
static int32_t A::f() { return 1; }
int main() { return A::f() - 1; }

//--- static-mfct-pointer.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { static int32_t f(int32_t x) { return x + 1; } int32_t g(int32_t x) { return x; } };
using Fn = int32_t (*)(int32_t);
int main() { Fn f = A::f; Fn g = &A::f; A a{}; Fn h = a.f; std::println("{} {} {}", f(1), g(2), h(3)); return 0; }

//--- static-mfct-operators.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct Add { static int32_t operator()(int32_t a, int32_t b) { return a + b; } static int32_t operator[](int32_t a) { return a; } };
int main() { std::println("{} {} {}", Add{}(1, 2), Add::operator()(3, 4), Add{}[5]); return 0; }

//--- static-mfct-other-operators.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { static bool operator==(const A& a, const A& b) { return true; } };
int main() { return 0; }

//--- static-mfct-overloads.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v = 1; static int32_t f(int32_t x) { return x; } int32_t f(double x) const { return v; } };
int main() { A a{}; std::println("{} {} {}", A::f(3), a.f(4), a.f(0.5)); return 0; }

//--- static-mfct-overload-needs-an-object.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { static int32_t f(int32_t x) { return x; } int32_t f(bool x) const { return 1; } };
int main() { return A::f(true); }

//--- static-data1-only-declared.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { static int32_t n; };
int main() { return A::n; }

//--- static-data1-defined-outside.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { static int32_t n; };
int32_t A::n = 4;
int main() { std::println("{}", A::n); return 0; }

//--- static-data1-one-object.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v = 0; static inline constinit int64_t n = 1; };
int main() { A a{}; A b = a; b.n = 5; std::println("{} {} {}", sizeof(A), a.n, &a.n == &b.n); return 0; }

//--- static-data1-mutable.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { mutable static inline constinit int32_t n = 1; };
int main() { return 0; }

//--- static-data1-const-object.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { static inline constinit int32_t n = 1; void f() const { n = 6; } };
int main() { const A a{}; a.f(); a.n += 1; std::println("{}", A::n); return 0; }

//--- static-data2-its-own-class.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v; constexpr A(int32_t v) : v{v} {} static inline constinit A first; };
constinit A A::first{4};
int main() { std::println("{}", A::first.v); return 0; }

//--- static-data2-pointer-to-its-own-class.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v = 2; static inline constinit A* last = nullptr; A() { last = this; } };
int main() { A a{}; A::last->v = 8; std::println("{}", a.v); return 0; }

//--- static-data3-private-in-the-initializer.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
class P { static constexpr int32_t make() { return 6; } static constexpr int32_t hidden = make() + 1; public: static inline constinit int32_t n = hidden; };
int main() { std::println("{}", P::n); return 0; }

//--- static-data3-private.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
class P { static constexpr int32_t hidden = 1; static inline constinit int32_t n = 1; static void f() {} };
int main() { P p{}; P::f(); p.f(); p.n = 2; return P::hidden; }

//--- static-data3-protected.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct P { protected: static inline constinit int32_t n = 1; static int32_t f() { return 2; } };
struct D : P { int32_t g() { return n + P::n + f() + D::f(); } };
int main() { D d{}; std::println("{}", d.g()); return P::n; }

//--- static-data4-const-without-constexpr.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { static const int32_t n = 5; };
int main() { static_assert(A::n == 5, "five"); const int32_t& r = A::n; return 0; }

//--- static-data4-const-changed.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { static constexpr int32_t n = 5; };
int main() { A::n = 6; A a{}; a.n += 1; return 0; }

//--- static-data4-address.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { static constexpr int32_t n = 5; };
int main() { const int32_t* p = &A::n; A a{}; std::println("{} {}", *p, p == &a.n); return 0; }

//--- static-data-constexpr-without-a-value.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { static constexpr int32_t n; };
int main() { return 0; }

//--- static-data-constinit-not-a-constant.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
int32_t f() { return 1; }
struct A { static inline constinit int32_t n = f(); };
int main() { return 0; }

//--- static-data-of-a-template.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template <typename T> struct A { static inline constinit int32_t n = int32_t(sizeof(T)); };
int main() { A<char>::n += 1; std::println("{} {}", A<char>::n, A<int64_t>::n); return 0; }

//--- static-data-with-destructor.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct N { int32_t v; constexpr N(int32_t v) : v{v} {} ~N() { std::println("gone {}", v); } };
struct A { static inline constinit N n{3}; };
int main() { std::println("main"); return 0; }

//--- static-data-in-a-union.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
union U { int32_t a; static constexpr int32_t n = 3; static int32_t f() { return 4; } };
int main() { std::println("{} {} {}", U::n, U::f(), sizeof(U)); return 0; }

//--- static-data-used-as-a-size.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { static constexpr size_t n = 3; std::array<int32_t, n> a{}; };
int main() { std::array<char, A::n> b{}; A x{}; std::println("{} {}", x.a.size(), b.size()); return 0; }

//--- static-data-hidden-in-derived.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { static inline constinit int32_t n = 1; };
struct B : A { static inline constinit int32_t n = 2; };
int main() { B b{}; std::println("{} {} {}", B::n, b.A::n, A::n); return 0; }

//--- static-data-in-two-bases.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { static inline constinit int32_t n = 1; };
struct B { static inline constinit int32_t n = 2; };
struct C : A, B {};
int main() { return C::n; }

//--- static-data-in-one-base-twice.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { static inline constinit int32_t n = 1; static int32_t f() { return 2; } };
struct B : A {};
struct C : A {};
struct D : B, C {};
int main() { D d{}; std::println("{} {} {} {}", D::n, d.n, D::f(), d.f()); return 0; }

//--- static-data-as-a-default-argument.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { static inline constinit int32_t n = 1; int32_t v = n; static int32_t f(int32_t x = n) { return x; } };
int main() { A::n = 7; A a{}; std::println("{} {}", A::f(), a.v); return 0; }

//--- static-data-designated.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { static constexpr int32_t n = 1; int32_t v; };
int main() { A a{.v = 2}; A b{.n = 3, .v = 2}; return 0; }

//--- static-data-in-the-initializer-list.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { static inline constinit int32_t n = 1; A() : n{2} {} };
int main() { return 0; }

//--- static-data-thread-local.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { static thread_local int32_t n; };
int main() { return 0; }

//--- static-data-auto.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { static constexpr auto n = 2.5; static inline constinit auto m = 3; };
int main() { std::println("{} {}", A::n, A::m); return 0; }

//--- static-data-reference.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
constinit int32_t g = 1;
struct A { static inline constinit int32_t& r = g; };
int main() { A::r = 4; std::println("{}", g); return 0; }

//--- static-data-order.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { static constexpr int32_t a = B::b + 1; struct B { static constexpr int32_t b = 2; }; };
int main() { return 0; }

//--- static-data-cycle.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { static constexpr int32_t a = A::b; static constexpr int32_t b = A::a; };
int main() { return 0; }

//--- static-data2-its-own-class-with-a-value.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v; constexpr A(int32_t v) : v{v} {} static inline constinit A first{4}; };
int main() { std::println("{}", A::first.v); return 0; }

//--- bit1-field.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { uint32_t a : 3; uint32_t b : 5; };
int main() { A a{1, 2}; return int32_t(a.a + a.b) - 3; }

//--- bit1-with-a-value.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { uint32_t a : 3 = 2; };
int main() { A a{}; std::println("{}", a.a); return 0; }

//--- bit2-without-a-name.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { uint32_t a : 3; uint32_t : 5; uint32_t : 0; uint32_t b : 2; };
int main() { return 0; }

//--- bit3-by-hand.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct Flags {
    uint8_t bits = 0;
    uint8_t low() const { return uint8_t(bits & 7); }
    void setLow(uint8_t v) { bits = uint8_t((bits & ~7) | (v & 7)); }
    bool top() const { return (bits & 0x80) != 0; }
};
int main() { Flags f{0x83}; f.setLow(5); std::println("{} {} {}", f.low(), f.top(), f.bits); return 0; }

//--- free1-operator-new.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { static void* operator new(size_t n); static void operator delete(void* p); };
int main() { return 0; }

//--- free1-operator-new-not-static.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { void* operator new(size_t n); };
int main() { return 0; }

//--- free-new-and-delete.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v = 1; };
int main() { A* p = new A{}; delete p; return 0; }

//--- free-virtual-destructor.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct B { virtual ~B() { std::println("b"); } };
struct D : B { std::string s = "text"; ~D() { std::println("{}", s); } };
int main() { std::unique_ptr<B> p = std::make_unique<D>(); p.reset(); std::println("end"); return 0; }

//--- nest1-example.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
constinit int32_t x = 1;
constinit int32_t y = 2;
struct enclose {
    int32_t x = 0;
    static inline constinit int32_t s = 0;
    struct inner {
        void f(int32_t i) { int32_t a = int32_t(sizeof(int32_t)); s = i + a; ::nothing(); }
    };
};
int main() { return 0; }

//--- nest1-example-uses.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct enclose {
    int32_t x = 0;
    static inline constinit int32_t s = 0;
    struct inner {
        void f(int32_t i) { s = i; }
        void g(enclose* p, int32_t i) { p->x = i; }
    };
};
int main() { enclose e{}; enclose::inner n{}; n.f(3); n.g(&e, 4); std::println("{} {}", enclose::s, e.x); return 0; }

//--- nest1-example-wrong.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct enclose { int32_t x = 0; void m() {} struct inner { void f(int32_t i) { x = i; } void g() { m(); } }; };
int main() { return 0; }

//--- nest1-sizeof-a-member.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct enclose { int64_t x = 0; struct inner { int32_t f() { return int32_t(sizeof(x)); } }; };
int main() { enclose::inner n{}; std::println("{}", n.f()); return 0; }

//--- nest1-not-found-outside.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { struct B {}; };
int main() { B b{}; return 0; }

//--- nest1-no-objects-inside.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { struct B { int64_t v = 1; }; int32_t w = 2; };
int main() { std::println("{} {}", sizeof(A), sizeof(A::B)); return 0; }

//--- nest1-same-name-in-two.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct Node { int32_t v = 1; };
struct A { struct Node { int32_t w = 2; }; Node n{}; ::Node* outer = nullptr; };
int main() { A a{}; Node n{}; std::println("{} {}", a.n.w, n.v); return 0; }

//--- nest1-hides-the-outer-type.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct Node { int32_t v = 1; };
struct A { struct Node { int32_t w = 2; }; Node n{}; int32_t f(Node x) { return x.w; } };
int main() { A a{}; std::println("{} {}", a.n.w, a.f(A::Node{5})); return 0; }

//--- nest1-named-as-the-outer.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { struct A {}; };
int main() { return 0; }

//--- nest1-deep-named-as-the-outer.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { struct B { struct A { int32_t v = 3; }; A a{}; }; };
int main() { A::B b{}; std::println("{}", b.a.v); return 0; }

//--- nest2-members-outside.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct E { struct I { static inline constinit int32_t x = 5; void f(int32_t i); I(); ~I(); int32_t v; }; };
void E::I::f(int32_t i) { v = i; }
E::I::I() : v{x} { std::println("make"); }
E::I::~I() { std::println("gone {}", v); }
int main() { E::I i{}; std::println("{}", i.v); i.f(9); return 0; }

//--- nest2-types-in-front.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct E { struct I { struct R { int32_t v = 1; }; R get() const; }; };
E::I::R E::I::get() const { return R{4}; }
int main() { E::I i{}; std::println("{}", i.get().v); return 0; }

//--- nest2-defined-later.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct E { struct I1; struct I2; struct I1 { int32_t v = 1; }; };
struct E::I2 { int32_t w = 2; };
int main() { E::I1 a{}; E::I2 b{}; std::println("{} {}", a.v, b.w); return 0; }

//--- nest2-uses-a-later-one.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct List { struct Node; Node* head = nullptr; struct Node { int32_t v = 1; Node* next = nullptr; }; };
int main() { List::Node n{}; List l{&n}; std::println("{}", l.head->v); return 0; }

//--- nest4-friend-of-a-nested.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct E { struct I { friend int32_t peek(const E& e, const I& i) { return i.v; } private: int32_t v = 6; }; private: int32_t w = 1; };
int main() { E e{}; E::I i{}; std::println("{}", peek(e, i)); return 0; }

//--- nest-access-to-outer.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
class E { int32_t w = 3; static int32_t twice(int32_t x) { return 2 * x; } public: struct I { int32_t f(const E& e) { return twice(e.w); } }; };
int main() { E e{}; E::I i{}; std::println("{}", i.f(e)); return 0; }

//--- nest-private.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
class E { struct I { int32_t v = 1; }; public: static I make() { return I{}; } };
int main() { auto i = E::make(); std::println("{}", i.v); E::I j{}; return 0; }

//--- nest-outer-does-not-see-private.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct E { class I { int32_t v = 1; }; int32_t f(I i) { return i.v; } };
int main() { return 0; }

//--- nest-derives-from-the-outer.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct E { int32_t v = 1; struct I; I* i = nullptr; struct I : E { int32_t w = 2; }; };
int main() { E::I i{}; std::println("{} {}", i.v, i.w); return 0; }

//--- nest-contains-the-outer.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct E { int32_t v = 1; struct I { E e; }; };
int main() { E::I i{}; std::println("{} {}", i.e.v, sizeof(E::I)); return 0; }

//--- nest-contains-in-a-circle.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct E { struct I { E e; }; I i; };
int main() { return 0; }

//--- nest-inherited.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct B { struct N { int32_t v = 2; }; using T = N; };
struct D : B { N n{}; };
int main() { D::N a{}; D::T b{}; D d{}; std::println("{} {} {}", a.v, b.v, d.n.v); return 0; }

//--- nest-in-a-template.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template <typename T> struct List { struct Node { T v; Node* next = nullptr; }; Node head; };
int main() { List<int32_t> a{{1}}; List<char>::Node n{'c'}; std::println("{} {}", a.head.v, n.v); return 0; }

//--- nest-union-and-enum.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { enum class K { i, d }; union U { int32_t i; double d; }; K k = K::i; U u{.i = 4}; };
int main() { A a{}; std::println("{} {}", a.k == A::K::i, a.u.i); return 0; }

//--- nest-through-an-object.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { struct N { int32_t v = 2; }; };
int main() { A a{}; a.N n{}; return 0; }

//--- nest-default-initializer-in-the-outer.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { struct N { int32_t v = 2; }; N n{}; A(N x = N{}) : n{x} {} };
int main() { A a{}; std::println("{}", a.n.v); return 0; }

//--- nest-aggregate-argument.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { struct Options { int32_t size = 4; bool fast = true; }; int32_t s; A(const Options& o = Options{}) : s{o.size} {} };
int main() { A a{}; A b{A::Options{9}}; std::println("{} {}", a.s, b.s); return 0; }

//--- type1-same-rules.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { using I = int32_t; enum class C { red }; struct N {}; I v = 1; };
int main() { I a = 1; C c = C::red; A::I b = 2; return 0; }

//--- type1-private.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
class A { using I = int32_t; enum class C { red }; };
int main() { A::I a = 1; A::C c = A::C::red; return 0; }

//--- lookup-static-in-two-bases.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { static inline constinit int32_t n = 1; };
struct B { static inline constinit int32_t n = 2; };
struct C : A, B { int32_t v = n; int32_t f() { return C::n; } struct In { int32_t g() { return n; } }; };
int main() { C c{}; return C::n + c.n; }

//--- lookup-static-functions-in-two-bases.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { static int32_t f() { return 1; } };
struct B { static int32_t f(int32_t x) { return x; } };
struct C : A, B { int32_t g() { return f(1); } struct In { int32_t g() { return f(1); } }; };
int main() { C c{}; C::f(1); c.f(1); auto p = C::f; return 0; }

//--- lookup-static-template-in-two-bases.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { template <typename T> static int32_t f() { return 1; } };
struct B { template <typename T> static int32_t f() { return 2; } };
struct C : A, B {};
int main() { return C::f<int32_t>(); }

//--- lookup-types-in-two-bases.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { struct K {}; enum class E { a }; using T = int32_t; };
struct B { struct K {}; enum class E { a }; using T = int64_t; };
struct C : A, B { K k{}; T t = 1; E e() { return A::E::a; } };
int main() { C::K a{}; C::T b = 1; auto c = C::E::a; return 0; }

//--- lookup-same-type-in-two-bases.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { using T = int32_t; };
struct B { using T = int32_t; };
struct C : A, B { T t = 1; };
int main() { C::T b = 1; C c{}; std::println("{}", c.t + b); return 0; }

//--- lookup-same-type-in-two-of-three.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { using T = int32_t; };
struct B { using T = int32_t; };
struct D { using T = int64_t; };
struct C : A, B, D {};
int main() { C::T b = 1; return 0; }

//--- lookup-using-chooses.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { static int32_t f() { return 1; } using T = int32_t; };
struct B { static int32_t f(int32_t x) { return x; } using T = int64_t; };
struct C : A, B { using A::f; using B::f; using T = A::T; };
int main() { C::T t = 5; std::println("{} {}", C::f(), C::f(t)); return 0; }

//--- lookup-operators-in-two-bases.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t operator()(int32_t x) const { return 1; } int32_t operator+(int32_t x) const { return 1; } int32_t operator*() const { return 1; } int32_t operator[](int32_t x) const { return 1; } };
struct B { int32_t operator()(double x) const { return 2; } int32_t operator+(double x) const { return 2; } int32_t operator*() const { return 2; } int32_t operator[](double x) const { return 2; } };
struct C : A, B {};
int main() {
    C c{};
    c(1);
    c + 1;
    *c;
    c[1];
    return 0;
}

//--- lookup-operators-with-using.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template <typename... Fs> struct Both : Fs... { using Fs::operator()...; };
int main() { Both b{[](int32_t x) { return 1; }, [](double x) { return 2; }}; std::println("{} {}", b(1), b(1.5)); return 0; }

//--- lookup-operators-without-using.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template <typename... Fs> struct Both : Fs... {};
int main() { Both b{[](int32_t x) { return 1; }, [](double x) { return 2; }}; return b(1); }

//--- lookup-comparison-in-two-bases.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { bool operator==(int32_t x) const { return true; } };
struct B { bool operator==(double x) const { return true; } };
struct C : A, B {};
int main() { C c{}; return c == 1 ? 0 : 1; }

//--- lookup-in-two-bases-of-the-outer.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { static inline constinit int32_t n = 1; };
struct B { static inline constinit int32_t n = 2; };
struct O : A, B { struct In { int32_t g() { return n; } }; };
int main() { return 0; }

//--- lookup-in-a-constraint.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { static int32_t f() { return 1; } };
struct B { static int32_t f() { return 1; } };
struct C : A, B {};
template <typename T> concept HasF = requires { T::f(); };
int main() { std::println("{} {}", HasF<A>, HasF<C>); return 0; }

//--- mfct-best-needs-an-object.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { static int32_t f(int64_t x) { return 1; } int32_t f(int32_t x) const { return 2; } static int32_t g(int32_t i) { return f(i); } struct In { int32_t h(int32_t i) { return f(i); } }; };
int main() { int32_t i = 1; return A::f(i); }

//--- mfct-static-one-is-better.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { static int32_t f(int64_t x) { return 1; } int32_t f(int32_t x) const { return 2; } static int32_t f() { return 3; } int32_t f(const char* s, int32_t x) const { return 4; } int32_t h(int32_t i) const { return A::f(i); } };
int main() { int64_t i = 1; A a{}; std::println("{} {} {}", A::f(i), A::f(), a.h(1)); return 0; }

//--- mfct-explicit-object-competes.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { static int32_t f(int64_t x) { return 1; } int32_t f(this const A& self, int32_t x) { return 2; } };
int main() { int64_t j = 1; std::println("{}", A::f(j)); int32_t i = 1; return A::f(i); }

//--- nest-derives-from-the-outer-twice.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct E { int32_t v = 1; int32_t f() { return v; } struct I : E { int32_t w = 2; }; struct J : E { int32_t w = 3; }; };
int main() { E::I i{}; E::J j{}; E::I::J k{}; typename E::J::I::J l = k; std::println("{} {} {} {}", i.v, i.w, j.f(), k.w); return 0; }

//--- nest-derives-inside.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct Shape {
    int32_t id = 7;
    virtual ~Shape() = default;
    virtual int32_t area() const { return 0; }
    struct Square : Shape { int32_t side = 3; int32_t area() const override { return side * side; } };
    struct Unit : Square { int32_t area() const override { return 1; } };
    static std::unique_ptr<Shape> make(bool one) { if (one) return std::make_unique<Unit>(); return std::make_unique<Square>(); }
};
int main() { std::println("{} {} {}", Shape::make(true)->area(), Shape::make(false)->area(), Shape::Square{}.id); return 0; }

//--- nest-derives-in-each-other.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { struct X : B { int32_t x = 4; }; int32_t a = 1; };
struct B { struct Y : A { int32_t y = 2; }; int32_t b = 3; };
int main() { A::X x{}; B::Y y{}; std::println("{} {} {} {}", x.b, x.x, y.a, y.y); return 0; }

//--- nest-derives-and-is-a-member.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct E { struct I : E {}; I i; };
int main() { return 0; }

//--- nest-derives-from-itself.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct E { struct I : E::I {}; };
int main() { return 0; }

//--- nest4-friend-inside.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
class E { public: struct I { friend int32_t peek(const E& e, const I& i) { return e.w; } }; private: int32_t w = 5; };
int main() { E e{}; E::I i{}; std::println("{}", peek(e, i)); return 0; }

//--- nest4-friend-outside.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
class E { public: struct I { friend int32_t peek(const E& e, const I& i); friend struct F; }; private: int32_t w = 1; };
int32_t peek(const E& e, const E::I& i) { return e.w; }
struct F { int32_t f(const E& e) { return e.w; } };
int main() { return 0; }

//--- nest1-decltype-and-sizeof.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct E { int64_t x = 0; std::string s; struct I { int32_t f() const { return int32_t(sizeof(x) + sizeof(s.size())); } decltype(x) y = 3; }; };
int main() { E::I i{}; std::println("{} {}", i.f(), i.y); return 0; }

//--- nest1-private-sizeof.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct B { private: int64_t x = 0; };
struct E : B { struct I { int32_t f() const { return int32_t(sizeof(x)); } }; };
int main() { return 0; }

//--- static-data4-const-is-a-constant.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { static const size_t n = 5; std::array<int32_t, n> a{}; };
int main() { static_assert(A::n == 5, "five"); return 0; }

//--- nest-shadowed-names-in-a-circle.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct E { using T = int32_t; struct Deep { using U = int64_t; }; struct I : E { T t = 1; Deep::U u = 2; typename I::I::I* self = nullptr; }; struct J : I { I::T k = 3; }; };
int main() { E::I::T a = 4; E::J::Deep::U b = 5; E::J j{}; std::println("{} {} {} {} {}", a, b, j.t, j.u, j.k); return 0; }

//--- nest-derives-in-a-template.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template <typename T> struct Node { T v; struct Leaf : Node { int32_t w = 2; }; int32_t f() const { return 1; } };
int main() { Node<int32_t>::Leaf l{Node<int32_t>{5}, 6}; std::println("{} {} {}", l.v, l.w, l.f()); return 0; }

//--- nest-many-derived-in-one.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct E { int32_t v = 1; struct S0 : E { struct Own0 {}; }; struct S1 : E { struct Own1 {}; }; struct S2 : E { struct Own2 {}; }; struct S3 : E { struct Own3 {}; }; struct S4 : E { struct Own4 {}; }; struct S5 : E { struct Own5 {}; }; struct S6 : E { struct Own6 {}; }; struct S7 : E { struct Own7 {}; }; struct S8 : E { struct Own8 {}; }; struct S9 : E { struct Own9 {}; }; struct S10 : E { struct Own10 {}; }; struct S11 : E { struct Own11 {}; }; struct S12 : E { struct Own12 {}; }; struct S13 : E { struct Own13 {}; }; struct S14 : E { struct Own14 {}; }; struct S15 : E { struct Own15 {}; }; };
int main() { E::S3::S4 a{}; E::S5::S6::Own6 b{}; std::println("{}", a.v); return 0; }
