// The C++ twins of test/audit/class-access.kn, for utils/audit.py --cxx.

//--- gen1-private-by-default.cpp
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
class A { int32_t v = 1; };
struct B { int32_t v = 2; };
int main() { std::println("{}", B{}.v); A a; std::println("{}", a.v); }

//--- gen1-three-kinds.cpp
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
class A { public: int32_t a = 1; protected: int32_t b = 2; private: int32_t c = 3; };
int main() { A x; std::println("{}", x.a); std::println("{}", x.b); std::println("{}", x.c); }

//--- gen2-member-uses-private.cpp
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
class A { int32_t v = 1; public: int32_t of(const A& o) const { return o.v + v; } static int32_t s(const A& o) { return o.v; } };
int main() { A a; std::println("{} {}", a.of(a), A::s(a)); }

//--- gen3-local-class.cpp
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
class A { int32_t v = 4; public: int32_t f() { struct L { int32_t g(const A& a) { return a.v; } }; return L{}.g(*this); } };
int main() { std::println("{}", A{}.f()); }

//--- gen4-name-not-entity.cpp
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
class A { struct B {}; public: using BB = B; static B make() { return B{}; } };
int main() { A::BB y; auto z = A::make(); A::B x; }

//--- gen4-overload-then-access.cpp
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
class A { public: void f(int32_t x) { std::println("int"); } private: void f(double x) { std::println("double"); } };
int main() { A a; a.f(1); a.f(1.5); }

//--- gen4-overload-template.cpp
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
class A { public: void f(int64_t x) { std::println("i64"); } private: template <typename T> void f(T x) { std::println("T"); } };
int main() { A a; a.f(int64_t{1}); a.f(1); }

//--- gen4-using-function-pointer.cpp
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
class A { static int32_t p(int32_t x) { return x; } public: static int32_t q(int32_t x) { return x + 1; } static auto get() -> int32_t (*)(int32_t) { return &p; } };
int main() { auto g = A::get(); std::println("{}", g(3)); auto h = &A::q; std::println("{}", h(3)); auto k = &A::p; }

//--- gen4-alias-names-private.cpp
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
class A { int32_t v = 1; using T = int32_t; };
struct B { A::T x = 1; };
int main() { return 0; }

//--- gen5-implicit-constructor-call.cpp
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
class A { A() {} public: A(int32_t x) {} };
void f(A a) {}
int main() { f(3); A b{1}; A a; }

//--- gen5-private-conversion.cpp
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
class A { operator int32_t() const { return 3; } public: explicit operator bool() const { return true; } };
int main() { A a; if (a) { std::println("yes"); } int32_t n = a; }

//--- gen5-private-operators.cpp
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
class A { public: int32_t v = 1; private: A operator+(const A& o) const { return *this; } int32_t operator[](int32_t i) const { return i; } int32_t operator()() const { return 1; } A& operator++() { return *this; } };
int main() {
  A a;
  A b = a + a;
  int32_t c = a[1];
  int32_t d = a();
  ++a;
}

//--- gen5-private-assignment.cpp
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
class A { public: A() = default; A(const A&) = default; private: A& operator=(const A&) = default; };
int main() { A a; A b; a = b; }

//--- gen5-private-copy.cpp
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
class A { public: A() = default; private: A(const A&) = default; };
void f(A a) {}
int main() { A a; A b = a; f(a); }

//--- gen5-private-delete.cpp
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
class A { public: A() = default; private: ~A() {} };
int main() { A a; }

//--- gen6-return-type-private.cpp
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
class A { using I = int32_t; I f(); struct X { I v = 5; }; public: int32_t g() { return f(); } X h(); };
A::I A::f() { return 7; }
A::X A::h() { return X{}; }
int main() { std::println("{} {}", A{}.g(), A{}.h().v); }

//--- gen6-parameter-private.cpp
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
class A { using I = int32_t; public: static int32_t f(I x); };
int32_t A::f(I x) { return x; }
int main() { std::println("{}", A::f(3)); }

//--- gen6-return-type-not-member.cpp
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
class A { using I = int32_t; };
A::I f() { return 3; }
int main() { return 0; }

//--- gen6-friend-return-type.cpp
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
class A { using I = int32_t; friend I g(I x); static constexpr int32_t n = 3; public: int32_t z = 0; };
A::I g(A::I x) { return x + A::n; }
int main() { std::println("{}", g(1)); }

//--- gen7-trailing-return.cpp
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
class A { using I = int32_t; public: auto f() -> I; };
auto A::f() -> I { return 9; }
int main() { std::println("{}", A{}.f()); }

//--- gen7-base-is-private-nested.cpp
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
class D { class E { public: static constexpr int32_t v = 4; }; class F : public E { public: int32_t g() { return v; } }; public: int32_t h() { return F{}.g(); } };
int main() { std::println("{}", D{}.h()); }

//--- gen7-base-clause.cpp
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
class A { protected: struct B { int32_t v = 3; }; };
struct D : A { struct X : B {}; int32_t f() { return X{}.v; } };
struct Y : A::B {};
int main() { std::println("{}", D{}.f()); }

//--- gen7-base-clause-own.cpp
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
class A { protected: struct B { int32_t v = 3; }; };
struct D : A, A::B { };
int main() { std::println("{}", D{}.v); }

//--- gen8-default-argument.cpp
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
class A { static int32_t p() { return 8; } static constexpr int32_t n = 2; public: static int32_t f(int32_t x = p() + n) { return x; } };
int main() { std::println("{}", A::f()); }

//--- gen8-default-argument-outside.cpp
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
class A { static int32_t p() { return 8; } public: int32_t z = 0; };
int32_t f(int32_t x = A::p()) { return x; }
int main() { std::println("{}", f()); }

//--- gen8-default-argument-friend.cpp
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
class A { static int32_t p() { return 8; } friend int32_t f(int32_t x); public: int32_t z = 0; };
int32_t f(int32_t x = A::p()) { return x; }
int main() { std::println("{}", f()); }

//--- gen9-template-default-argument.cpp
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
class B {};
template <typename T> class C { protected: using TT = T; };
template <typename U, typename V = typename U::TT> class D : public U {};
int main() { D<C<B>>* d = nullptr; }

//--- gen-template-argument.cpp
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
class A { struct P { int32_t v = 1; }; public: static std::vector<P> all() { std::vector<P> r; r.push_back(P{}); return r; } };
int main() { std::println("{}", A::all()[0].v); std::vector<A::P> x; }

//--- gen-specialization-argument.cpp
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
class A { struct P { int32_t v = 1; }; public: static P get() { return P{}; } };
template <typename T> struct Tr { static constexpr int32_t n = 1; };
template <> struct Tr<A::P> { static constexpr int32_t n = 2; };
int main() { std::println("{}", Tr<decltype(A::get())>::n); }

//--- gen-static-members.cpp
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
class A { static inline constinit int32_t n = 3; static constexpr int32_t c = 4; enum class F { Z }; public: static int32_t g() { return n + c; } };
int main() {
  std::println("{}", A::g());
  int32_t a = A::n;
  int32_t b = A::c;
  auto d = A::F::Z;
}

//--- gen-unevaluated.cpp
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
class A { int32_t v = 1; int32_t f() { return 1; } };
int main() {
  A a;
  using T = decltype(a.v);
  auto n = sizeof(a.f());
  bool b = noexcept(a.f());
}

//--- gen-requires.cpp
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
class A { int32_t v = 1; void f() {} public: int32_t w = 1; static bool in() { return requires(A a) { a.v; a.f(); }; } };
template <typename T> concept HasV = requires(T a) { a.v; };
template <typename T> concept HasF = requires(T a) { a.f(); };
template <typename T> concept HasW = requires(T a) { a.w; };
int main() { std::println("{} {} {} {}", HasV<A>, HasF<A>, HasW<A>, A::in()); }

//--- gen-sfinae-overload.cpp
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
class A { int32_t v = 1; };
struct B { int32_t v = 1; };
template <typename T> requires requires(T a) { a.v; } int32_t f(const T& a) { return 1; }
template <typename T> int32_t f(const T& a) { return 2; }
int main() { std::println("{} {}", f(A{}), f(B{})); }

//--- gen-template-body.cpp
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
class A { int32_t v = 1; public: int32_t w = 2; };
template <typename T> int32_t get(const T& t) { return t.v; }
int main() { return get(A{}); }

//--- gen-designated.cpp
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
class A { public: int32_t a = 1; private: int32_t b = 2; };
int main() { A x{.a = 3}; }

//--- gen-aggregate.cpp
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
class A { public: int32_t a = 1; private: int32_t b = 2; };
int main() { A y{}; std::println("{}", y.a); A x{3}; }

//--- gen-structured-binding.cpp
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
class A { int32_t a = 1; int32_t b = 2; public: int32_t s() { auto [x, y] = *this; return x + y; } };
int main() { std::println("{}", A{}.s()); auto [x, y] = A{}; }

//--- gen-lambda-member.cpp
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
class A { int32_t v = 1; public: auto get() { return [](const A& a) { return a.v; }; } };
int main() { std::println("{}", A{}.get()(A{})); auto f = [](const A& a) { return a.v; }; }

//--- gen-default-member-init.cpp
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
class A { static int32_t p() { return 5; } public: int32_t v = p(); };
struct B { int32_t v = A::p(); };
int main() { std::println("{}", A{}.v); }

//--- gen-pointer-arrow.cpp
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
class A { int32_t v = 1; public: int32_t w = 2; };
int main() { A a; A* p = &a; std::println("{}", p->w); std::println("{}", p->v); }

//--- gen-address-of-member.cpp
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
class A { int32_t v = 1; public: int32_t* at() { return &v; } };
int main() { A a; *a.at() = 6; std::println("{}", *a.at()); int32_t* p = &a.v; }

//--- spec1-repeat.cpp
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
class X { int32_t a = 1; public: int32_t b = 2; private: int32_t c = 3; public: public: int32_t d = 4; int32_t s() { return a + c; } };
int main() { X x; std::println("{} {} {}", x.b, x.d, x.s()); std::println("{}", x.c); }

//--- spec1-struct.cpp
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
struct S { int32_t a = 1; protected: int32_t b = 2; private: int32_t c = 3; public: int32_t d = 4; };
int main() { S s; std::println("{} {}", s.a, s.d); std::println("{}", s.c + s.b); }

//--- spec1-union.cpp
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
union U { int32_t a = 1; private: int32_t b; public: int32_t c; };
int main() { U u; std::println("{}", u.a); std::println("{}", u.b); }

//--- spec1-layout.cpp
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
class A { char a = char(1); public: int32_t b = 2; private: char c = char(3); public: int64_t d = 4; };
struct B { char a = char(1); int32_t b = 2; char c = char(3); int64_t d = 4; };
int main() { std::println("{} {}", sizeof(A), sizeof(B)); }

//--- spec4-redeclare-nested.cpp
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
struct S { class A; private: class A {}; };
int main() { return 0; }

//--- spec5-hidden-name.cpp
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
class A {};
class B : private A {};
class C : public B { A* p = nullptr; };
int main() { return 0; }

//--- spec5-private-name-hides.cpp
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
class A { private: int32_t v = 1; };
constexpr int32_t v = 9;
struct B : A { int32_t f() { return v; } };
int main() { return B{}.f(); }

//--- spec5-private-function-hides.cpp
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
class A { void g(int32_t x) {} };
void g(int32_t x) {}
struct B : A { void f() { g(1); } };
int main() { B{}.f(); return 0; }

//--- spec5-private-type-hides.cpp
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
class A { using T = int32_t; };
using T = double;
struct B : A { T v = 1; };
int main() { return 0; }

//--- spec-colon-missing.cpp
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
class A { public int32_t v = 1; };
int main() { return 0; }

//--- base-using-public.cpp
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
class B { protected: int32_t h() { return 3; } };
struct D : B { using B::h; };
int main() { std::println("{}", D{}.h()); std::println("{}", B{}.h()); }

//--- base-using-private.cpp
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
struct B { int32_t h() { return 3; } };
struct D : B { private: using B::h; };
int main() { D d; std::println("{}", d.B::h()); std::println("{}", d.h()); }

//--- base-using-private-of-base.cpp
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
class B { int32_t h() { return 3; } };
struct D : B { using B::h; };
int main() { return 0; }

//--- base-private-through-derived2.cpp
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
struct D;
class B { int32_t v = 1; public: static int32_t get(const D& d); };
struct D : B { };
int32_t B::get(const D& d) { return d.v; }
int main() { std::println("{}", B::get(D{})); D d; std::println("{}", d.v); }

//--- base-private-through-derived-hidden.cpp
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
struct D;
class B { int32_t v = 1; public: static int32_t get(const D& d); };
struct D : B { private: int32_t v = 2; };
int32_t B::get(const D& d) { return d.v; }
int main() { std::println("{}", B::get(D{})); }

//--- base-static-through-derived.cpp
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
class B { static int32_t s() { return 3; } protected: static int32_t t() { return 4; } };
struct D : B { static int32_t f() { return D::t() + B::t() + t(); } static int32_t g() { return D::s(); } };
int main() { return D::t(); }

//--- base-protected-type.cpp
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
class B { protected: using T = int32_t; struct N { int32_t v = 5; }; enum class E { X }; static inline constinit int32_t s = 8; };
struct D : B { T a = 1; N n; int32_t f() { B::N m; auto e = E::X; return a + n.v + m.v + B::s; } };
int main() { std::println("{}", D{}.f()); D::T x = 1; }

//--- prot1-own-kind.cpp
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
class B { protected: int32_t v = 1; };
class D : public B { public: int32_t f(D& d, B& b) { return d.v + v + this->v + b.v; } };
int main() { return 0; }

//--- prot1-further.cpp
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
struct E;
class B { protected: int32_t v = 1; };
class D : public B { public: static int32_t f(const E& e); };
struct E : D {};
int32_t D::f(const E& e) { return e.v; }
int main() { std::println("{}", D::f(E{})); }

//--- prot1-sibling.cpp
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
class B { protected: int32_t v = 1; };
class D1 : public B {};
class D2 : public B { public: int32_t f(D1& d) { return d.v; } };
int main() { return 0; }

//--- prot1-sibling-function.cpp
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
class B { protected: void m() {} static void s() {} };
class D1 : public B {};
class D2 : public B { public: void f(D1& d) { d.s(); d.m(); } };
int main() { return 0; }

//--- prot1-static-any.cpp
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
class B { protected: static int32_t s() { return 6; } static inline constinit int32_t n = 2; };
class D : public B { public: int32_t f(B& b) { return b.s() + B::s() + b.n; } };
int main() { B b; std::println("{}", D{}.f(b)); }

//--- prot1-two-levels.cpp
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
class A { protected: int32_t v = 1; };
class B : public A {};
class C : public B { public: int32_t f() { return v + A::v + B::v; } int32_t g(B& b) { return b.v; } };
int main() { std::println("{}", C{}.f()); }

//--- prot1-friend-of-derived.cpp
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
class B { protected: int32_t v = 1; static int32_t s() { return 2; } using T = int32_t; };
class D : public B { friend int32_t fr(const D& d); friend class F; friend int32_t hid(const D& d) { return d.v + D::s(); } };
int32_t fr(const D& d) { D::T x = 1; B::T y = 1; return d.v + D::s() + B::s() + x + y; }
class F { public: int32_t f(const D& d) { return d.v; } };
int main() { std::println("{} {} {}", fr(D{}), F{}.f(D{}), hid(D{})); }

//--- prot1-friend-of-derived-base-object.cpp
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
class B { protected: int32_t v = 1; };
class D : public B { friend int32_t fr(const B& d); friend class F; friend int32_t hid(const B& b, const D& d) { return b.v; } };
int32_t fr(const B& d) { return d.v; }
class F { public: int32_t f(const B& d) { return d.v; } };
int main() { return 0; }

//--- prot1-friend-of-derived-further.cpp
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
class D;
struct E;
class B { protected: int32_t v = 1; };
class D : public B { friend int32_t fr(const E& e); };
struct E : D {};
int32_t fr(const E& e) { return e.v; }
int main() { std::println("{}", fr(E{})); }

//--- prot1-friend-template-of-derived.cpp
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
class B { protected: int32_t v = 4; };
class D : public B { template <typename T> friend int32_t fr(const T& d); template <typename T> friend class F; };
template <typename T> int32_t fr(const T& d) { return d.v; }
template <typename T> class F { public: static int32_t f(const T& d) { return d.v; } };
int main() { std::println("{} {}", fr(D{}), F<D>::f(D{})); }

//--- prot1-friend-lambda.cpp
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
class B { protected: int32_t v = 4; };
class D : public B { friend int32_t fr(const D& d); };
int32_t fr(const D& d) { auto f = [&d] { return d.v; }; struct L { int32_t g(const D& d) { return d.v; } }; return f() + L{}.g(d); }
int main() { std::println("{}", fr(D{})); }

//--- prot1-nested-of-derived.cpp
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
class B { protected: int32_t v = 1; };
class D : public B { public: struct N { int32_t f(const D& d) { return d.v; } }; };
int main() { std::println("{}", D::N{}.f(D{})); }

//--- prot1-nested-of-derived-base-object.cpp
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
class B { protected: int32_t v = 1; };
class D : public B { public: struct N { int32_t f(const B& d) { return d.v; } }; };
int main() { return 0; }

//--- prot1-nested-is-derived.cpp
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
class O { protected: int32_t v = 1; public: struct N; };
struct O::N : O { int32_t f(const O& o) { return o.v; } };
int main() { std::println("{}", O::N{}.f(O{})); }

//--- prot1-friend-of-base.cpp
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
class D;
class B { protected: int32_t v = 7; friend int32_t fr(const D& d); };
class D : public B {};
int32_t fr(const D& d) { return d.v; }
int main() { std::println("{}", fr(D{})); }

//--- prot1-lambda.cpp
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
class B { protected: int32_t v = 1; };
class D : public B { public: int32_t f() { return [this] { return v; }(); } int32_t g(const B& b) { return [&b] { return b.v; }(); } };
int main() { return 0; }

//--- prot1-constructor.cpp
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
class B { protected: B() { std::println("B"); } B(int32_t x) { std::println("B {}", x); } };
class D : public B { public: D() : B{3} {} };
class E : public B {};
int main() { D d; E e; B b; }

//--- prot1-constructor-in-derived.cpp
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
class B { protected: B() {} };
class D : public B { public: void f() { B b; } void g() { D d; } };
int main() { return 0; }

//--- prot1-destructor.cpp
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
class B { public: B() {} protected: ~B() {} };
class D : public B { public: void f() { B b; } };
int main() { D d; }

//--- prot1-assignment.cpp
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
class B { public: int32_t v = 1; B() = default; protected: B& operator=(const B&) = default; };
class D : public B { public: void set(const D& o) { B::operator=(o); } };
int main() { D a; D b; b.v = 5; a = b; std::println("{}", a.v); a.set(D{}); std::println("{}", a.v); B x; B y; x = y; }

//--- prot1-assign-other-base.cpp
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
class B { public: B() = default; protected: B& operator=(const B&) = default; };
class D : public B { public: void f(B& a, const B& b) { a = b; } };
int main() { return 0; }

//--- prot1-call-through-base-pointer.cpp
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
class B { protected: virtual int32_t f() { return 1; } public: virtual ~B() {} };
class D : public B { protected: int32_t f() override { return 2; } public: int32_t g(B* b) { return b->f(); } };
int main() { return 0; }

//--- prot1-pointer-to-member.cpp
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
class B { protected: int32_t i = 1; };
class D : public B { public: void f() { int32_t B::* p = &B::i; } };
int main() { return 0; }

//--- prot1-two-objects-template.cpp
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
template <typename T> class B { protected: T v = T(1); };
template <typename T> class D : public B<T> { public: T f(const D& d) { return d.v + this->v; } template <typename U> U g(const D<U>& d) { return d.v; }  };
int main() { std::println("{}", D<int32_t>{}.f(D<int32_t>{})); std::println("{}", D<int32_t>{}.g(D<double>{})); }

//--- prot1-named-scope.cpp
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
class B { protected: int32_t f() { return 3; } };
class D : public B { public: int32_t g(D& d) { return d.B::f() + B::f(); } int32_t h(B& b) { return b.B::f(); } };
int main() { return 0; }

//--- prot1-crtp.cpp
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
template <typename T> struct Base { int32_t call() { return static_cast<T*>(this)->impl(); } };
class D : public Base<D> { protected: int32_t impl() { return 4; } };
int main() { return D{}.call(); }

//--- prot1-crtp-friend.cpp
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
template <typename T> struct Base { int32_t call() { return static_cast<T*>(this)->impl(); } };
class D : public Base<D> { friend struct Base<D>; int32_t impl() { return 4; } };
int main() { std::println("{}", D{}.call()); }

//--- prot1-explicit-object.cpp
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
class B { protected: int32_t v = 1; };
class D : public B { public: int32_t f(this const D& self) { return self.v; } template <typename S> int32_t g(this const S& self) { return self.v; } };
struct E : D {};
int main() { std::println("{} {}", D{}.f(), E{}.g()); }

//--- prot1-explicit-object-base.cpp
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
struct B { template <typename S> int32_t g(this const S& self) { return self.p(); } };
class D : public B { int32_t p() const { return 1; } };
int main() { return D{}.g(); }

//--- virt1-access-of-the-name.cpp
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
class B { public: virtual int32_t f() { return 1; } virtual ~B() {} };
class D : public B { private: int32_t f() override { return 2; } };
int main() { D d; B* pb = &d; D* pd = &d; std::println("{}", pb->f()); std::println("{}", pd->f()); }

//--- virt1-private-base-overridden.cpp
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
class B { virtual int32_t f() { return 1; } public: virtual ~B() {} int32_t g() { return f(); } };
class D : public B { public: int32_t f() override { return 2; } };
int main() { D d; std::println("{} {}", d.f(), d.g()); B& b = d; std::println("{}", b.f()); }

//--- paths1-virtual-base.cpp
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
class W { public: int32_t f() { return 1; } };
class A : public virtual W {};
class B : public virtual W { private: using W::f; };
class C : public A, public B { public: int32_t g() { return f(); } };
int main() { std::println("{}", C{}.g()); }

//--- nest1-nested-accesses-outer.cpp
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
class E { int32_t x = 5; class B {}; class I { B b; int32_t y = 2; public: int32_t f(E& p) { return p.x; } }; public: int32_t t() { return I{}.f(*this); } int32_t g(I& i) { return i.y; } };
int main() { return 0; }

//--- nest1-deep.cpp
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
class A { int32_t v = 3; public: struct B { struct C { int32_t f(const A& a) { return a.v; } }; }; };
int main() { std::println("{}", A::B::C{}.f(A{})); }

//--- nest1-nested-base-of-outer.cpp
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
class O { static int32_t p() { return 3; } struct N { int32_t v = p(); }; public: struct M : N { int32_t g() { return v + p(); } }; };
int main() { std::println("{}", O::M{}.g()); }

//--- nest1-forward-outside.cpp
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
class A { int32_t v = 3; class B; public: int32_t f(); };
class A::B { public: int32_t g(const A& a) { return a.v; } };
int32_t A::f() { return B{}.g(*this); }
int main() { std::println("{}", A{}.f()); }

//--- fr1-example.cpp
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
class X;
void friend_set(X* p, int32_t i);
class X { int32_t a = 0; friend void friend_set(X* p, int32_t i); public: void member_set(int32_t i) { a = i; } int32_t get() const { return a; } };
void friend_set(X* p, int32_t i) { p->a = i; }
int main() { X o; friend_set(&o, 10); std::println("{}", o.get()); o.member_set(11); std::println("{}", o.get()); }

//--- fr2-friend-class-uses-types.cpp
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
class A { class B {}; friend class X; };
struct X { A::B mx; void f() { A::B y; } struct N : A::B {}; class Y { A::B my; }; };
int main() { X x; x.f(); return 0; }

//--- fr2-friend-class-base.cpp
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
class A { protected: struct B { int32_t v = 2; }; friend class X; };
class X : public A::B { public: int32_t f() { return v; } };
int main() { std::println("{}", X{}.f()); }

//--- fr3-forms2.cpp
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
class B; struct C; class E;
class A { int32_t v = 1; friend class B; friend struct C; friend E; public: int32_t w = 0; };
class B { public: static int32_t f(const A& a) { return a.v; } };
struct C { static int32_t f(const A& a) { return a.v; } };
class E { public: static int32_t f(const A& a) { return a.v; } };
int main() { A a; std::println("{} {} {}", B::f(a), C::f(a), E::f(a)); }

//--- fr3-template-parameter.cpp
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
class C { public: template <typename A> static int32_t f(const A& a) { return a.v; } };
template <typename T> class R { int32_t v = 6; friend T; };
int main() { std::println("{}", C::f(R<C>{})); R<int32_t> i; }

//--- fr3-template-parameter-int.cpp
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
template <typename T> class R { int32_t v = 6; friend T; public: int32_t get() { return v; } };
int main() { R<int32_t> i; std::println("{}", i.get()); }

//--- fr3-class-alias.cpp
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
class C { public: template <typename A> static int32_t f(const A& a) { return a.v; } };
using D = C;
class R { int32_t v = 6; friend D; };
int main() { std::println("{}", C::f(R{})); }

//--- fr3-class-key-alias.cpp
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
class C {};
using D = C;
class R { int32_t v = 6; friend class D; };
int main() { return 0; }

//--- fr3-unknown-class.cpp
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
class A { int32_t v = 1; friend class Nobody; public: int32_t w = 1; };
int main() { std::println("{}", A{}.w); }

//--- fr3-const-class.cpp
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
class C {};
class A { friend const C; };
int main() { return 0; }

//--- fr3-self.cpp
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
class A { int32_t v = 1; friend class A; public: int32_t g() { return v; } };
int main() { std::println("{}", A{}.g()); }

//--- fr3-variadic.cpp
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
class C { public: template <typename A> static int32_t f(const A& a) { return a.v; } };
template <typename... Ts> class R { int32_t v = 6; friend Ts...; };
int main() { std::println("{}", C::f(R<C, int32_t>{})); }

//--- fr3-instance.cpp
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
template <typename T> class B { public: template <typename A> static int32_t f(const A& a) { return a.v; } };
class A { int32_t v = 1; friend class B<int32_t>; };
int main() { std::println("{}", B<int32_t>::f(A{})); std::println("{}", B<double>::f(A{})); }

//--- fr3-instance-no-key.cpp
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
template <typename T> class B { public: template <typename A> static int32_t f(const A& a) { return a.v; } };
template <typename T> class A { int32_t v = 1; friend B<T>; };
int main() { std::println("{}", B<int32_t>::f(A<int32_t>{})); std::println("{}", B<double>::f(A<int32_t>{})); }

//--- fr3-nested-class.cpp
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
class O { public: class N { public: template <typename A> static int32_t f(const A& a) { return a.v; } }; template <typename A> static int32_t g(const A& a) { return a.v; } };
class A { int32_t v = 1; friend class O::N; };
int main() { std::println("{}", O::N::f(A{})); std::println("{}", O::g(A{})); }

//--- fr4-overloads.cpp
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
class A { int32_t v = 1; friend int32_t f(const A& a, int32_t x); };
int32_t f(const A& a, int32_t x) { return a.v + x; }
int32_t f(const A& a, double x) { return a.v; }
int main() { std::println("{}", f(A{}, 1)); }

//--- fr5-member-function.cpp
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
class A;
class B { public: int32_t f(const A& a); int32_t g(const A& a); };
class A { int32_t v = 1; friend int32_t B::f(const A& a); };
int32_t B::f(const A& a) { return a.v; }
int main() { std::println("{}", B{}.f(A{})); }

//--- fr5-member-function-other.cpp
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
class A;
class B { public: int32_t f(const A& a); int32_t g(const A& a); };
class A { int32_t v = 1; friend int32_t B::f(const A& a); };
int32_t B::f(const A& a) { return a.v; }
int32_t B::g(const A& a) { return a.v; }
int main() { return 0; }

//--- fr5-member-const.cpp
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
class A;
class B { public: int32_t f(const A& a) const; int32_t f(const A& a); };
class A { int32_t v = 1; friend int32_t B::f(const A& a) const; };
int32_t B::f(const A& a) const { return a.v; }
int32_t B::f(const A& a) { return a.v; }
int main() { return 0; }

//--- fr5-member-const-forgotten.cpp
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
class A;
class B { public: int32_t f(const A& a) const; };
class A { int32_t v = 1; friend int32_t B::f(const A& a); };
int main() { return 0; }

//--- fr5-member-overloads.cpp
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
class A;
class B { public: int32_t f(const A& a, int32_t x); int32_t f(const A& a, double x); };
class A { int32_t v = 1; friend int32_t B::f(const A& a, int32_t x); };
int32_t B::f(const A& a, int32_t x) { return a.v + x; }
int32_t B::f(const A& a, double x) { return a.v; }
int main() { return 0; }

//--- fr5-member-static.cpp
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
class A;
class B { public: static int32_t f(const A& a); };
class A { int32_t v = 4; friend int32_t B::f(const A& a); };
int32_t B::f(const A& a) { return a.v; }
int main() { std::println("{}", B::f(A{})); }

//--- fr5-member-static-written.cpp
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
class A;
class B { public: static int32_t f(const A& a); };
class A { int32_t v = 4; friend static int32_t B::f(const A& a); };
int main() { return 0; }

//--- fr5-member-missing.cpp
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
class B { public: int32_t f(); };
class A { friend int32_t B::h(); };
int main() { return 0; }

//--- fr5-member-wrong-parameters.cpp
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
class B { public: int32_t f(int32_t x); };
class A { friend int32_t B::f(double x); };
int main() { return 0; }

//--- fr5-member-wrong-return.cpp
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
class B { public: int32_t f(int32_t x); };
class A { friend double B::f(int32_t x); };
int main() { return 0; }

//--- fr5-member-private.cpp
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
class B { int32_t f(int32_t x) { return x; } };
class A { friend int32_t B::f(int32_t x); };
int main() { return 0; }

//--- fr5-member-body.cpp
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
class B { public: int32_t f(int32_t x); };
class A { friend int32_t B::f(int32_t x) { return x; } };
int main() { return 0; }

//--- fr5-member-inherited.cpp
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
struct C { int32_t f(int32_t x) { return x; } };
struct B : C {};
class A { friend int32_t B::f(int32_t x); };
int main() { return 0; }

//--- fr5-member-constructor.cpp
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
class A;
class B { public: int32_t n = 0; B(const A& a); ~B(); };
class A { int32_t v = 4; static inline constinit int32_t s = 5; friend B::B(const A& a); friend B::~B(); };
B::B(const A& a) : n{a.v} { n += a.v; }
B::~B() { std::println("{}", A::s); }
int main() { B b{A{}}; std::println("{}", b.n); }

//--- fr5-member-conversion.cpp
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
class B { public: operator int32_t() const; };
class A { static inline constinit int32_t s = 5; friend B::operator int32_t() const; };
B::operator int32_t() const { return A::s; }
int main() { int32_t x = B{}; std::println("{}", x); }

//--- fr5-member-operator.cpp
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
class A;
class B { public: int32_t operator+(const A& a) const; int32_t operator()(const A& a) const; };
class A { int32_t v = 3; friend int32_t B::operator+(const A& a) const; friend int32_t B::operator()(const A& a) const; };
int32_t B::operator+(const A& a) const { return a.v; }
int32_t B::operator()(const A& a) const { return a.v + 1; }
int main() { std::println("{} {}", B{} + A{}, B{}(A{})); }

//--- fr5-member-nested-class.cpp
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
class A;
struct O { struct N { int32_t f(const A& a); }; };
class A { int32_t v = 3; friend int32_t O::N::f(const A& a); };
int32_t O::N::f(const A& a) { return a.v; }
int main() { std::println("{}", O::N{}.f(A{})); }

//--- fr5-member-of-instance.cpp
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
template <typename T> struct B { template <typename A> int32_t f(const A& a) { return a.v; } int32_t g(int32_t x); };
class A { int32_t v = 3; friend int32_t B<int32_t>::g(int32_t x); };
int main() { return 0; }

//--- fr5-member-of-instance2.cpp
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
class A;
template <typename T> struct B { int32_t g(const T& x); };
class A { int32_t v = 3; friend int32_t B<A>::g(const A& x); };
template <typename T> int32_t B<T>::g(const T& x) { return x.v; }
int main() { return 0; }

//--- fr5-member-lambda.cpp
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
class A;
class B { public: int32_t f(const A& a); };
class A { int32_t v = 1; friend int32_t B::f(const A& a); };
int32_t B::f(const A& a) { struct L { int32_t g(const A& a) { return a.v; } }; return [&a] { return a.v; }() + L{}.g(a); }
int main() { std::println("{}", B{}.f(A{})); }

//--- fr5-member-virtual.cpp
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
class A;
struct B { virtual int32_t f(const A& a); virtual ~B() {} };
struct D : B { int32_t f(const A& a) override; };
class A { int32_t v = 1; friend int32_t B::f(const A& a); };
int32_t B::f(const A& a) { return a.v; }
int32_t D::f(const A& a) { return a.v; }
int main() { return 0; }

//--- fr5-member-own.cpp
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
class A { public: int32_t f(); friend int32_t A::f(); };
int32_t A::f() { return 1; }
int main() { return 0; }

//--- fr5-member-return-type.cpp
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
class A;
class B { public: int32_t f(const A& a); };
class A { using I = int32_t; int32_t v = 2; friend I B::f(const A& a); };
int32_t B::f(const A& a) { A::I x = a.v; return x; }
int main() { std::println("{}", B{}.f(A{})); }

//--- fr5-member-from-template-class.cpp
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
template <typename T> class A;
class B { public: int32_t f(const A<int32_t>& a); };
template <typename T> class A { T v = 2; friend int32_t B::f(const A<int32_t>& a); };
int32_t B::f(const A<int32_t>& a) { return a.v; }
int main() { std::println("{}", B{}.f(A<int32_t>{})); }

//--- fr5-member-default-argument.cpp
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
class B { public: int32_t f(int32_t x); };
class A { friend int32_t B::f(int32_t x = 1); };
int main() { return 0; }

//--- fr5-member-template.cpp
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
class B { public: template <typename T> int32_t f(const T& a) { return a.v; } };
class A { int32_t v = 3; template <typename T> friend int32_t B::f(const T& a); };
int main() { std::println("{}", B{}.f(A{})); }

//--- fr5-member-noexcept.cpp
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
class B { public: int32_t f() noexcept; };
class A { friend int32_t B::f(); };
int main() { return 0; }

//--- fr6-defined-outside-namespace.cpp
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
class A { int32_t v = 3; friend int32_t f(const A& a) { return a.v; } };
int main() { std::println("{}", f(A{})); }

//--- fr6-defined-qualified.cpp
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
int32_t f();
class A { friend int32_t ::f() { return 1; } };
int main() { return 0; }

//--- fr7-scope-of-class.cpp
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
class A { static int32_t s() { return 2; } using T = int32_t; static constexpr int32_t k = 4; public: friend T f(const A& a) { T x = k; return x + s(); } };
int main() { std::println("{}", f(A{})); }

//--- fr7-outside-scope.cpp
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
class A { static int32_t s() { return 2; } friend int32_t f(const A& a); };
int32_t f(const A& a) { return s(); }
int main() { return 0; }

//--- fr8-storage-class.cpp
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
class A { friend extern int32_t f(); friend static int32_t g(); };
int main() { return 0; }

//--- fr9-access-specifier-no-effect.cpp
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
class A { int32_t v = 1; private: friend int32_t f(const A& a) { return a.v; } protected: friend class B; };
class B { public: int32_t g(const A& a) { return a.v; } };
int main() { std::println("{} {}", f(A{}), B{}.g(A{})); }

//--- fr10-not-inherited.cpp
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
class A { friend class B; int32_t a = 1; };
class B { public: int32_t f(A& x) { return x.a; } };
class D : public B { public: int32_t g(A& x) { return x.a; } };
int main() { return 0; }

//--- fr10-not-transitive.cpp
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
class A { friend class B; int32_t a = 1; };
class B { friend class C; public: int32_t z = 0; };
class C { public: int32_t f(A* p) { return p->a; } };
int main() { return 0; }

//--- fr10-friend-of-base.cpp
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
class D;
class B { friend int32_t f(const D& d); int32_t v = 1; };
class D : public B { int32_t w = 2; };
int32_t f(const D& d) { return d.v + d.w; }
int main() { return 0; }

//--- fr10-friend-is-derived.cpp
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
class B { int32_t v = 1; friend class D; };
class D : public B { public: int32_t f() { return v; } int32_t g(const B& b) { return b.v; } };
int main() { std::println("{} {}", D{}.f(), D{}.g(B{})); }

//--- fr10-nested-of-friend.cpp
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
class A { int32_t v = 2; friend class X; };
class X { public: struct N { int32_t f(const A& a) { return a.v; } struct M { int32_t f(const A& a) { return a.v; } }; }; };
int main() { std::println("{} {}", X::N{}.f(A{}), X::N::M{}.f(A{})); }

//--- fr10-friend-nested-of-grantor.cpp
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
class A { class N { int32_t v = 2; friend class X; }; public: static N make() { return N{}; } };
class X { public: int32_t f() { auto n = A::make(); return n.v; } };
int main() { std::println("{}", X{}.f()); }

//--- fr10-nested-friend-outer.cpp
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
class A { int32_t p = 1; class N { friend class X; }; };
class X { public: int32_t f(const A& a) { return a.p; } };
int main() { return 0; }

//--- fr10-friend-lambda.cpp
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
class A { int32_t v = 2; friend int32_t f(const A& a); };
int32_t f(const A& a) { auto g = [&] { return [&] { return a.v; }(); }; return g(); }
int main() { std::println("{}", f(A{})); }

//--- fr10-friend-default-init.cpp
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
class A { static int32_t p() { return 4; } friend class X; };
class X { public: int32_t v = A::p(); static inline constinit int32_t s = A::p() + 1; static_assert(sizeof(A::p()) == 4); };
int main() { std::println("{} {}", X{}.v, X::s); }

//--- fr10-friend-constructor.cpp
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
class A { A() {} A(const A&) = default; ~A() {} friend class X; public: int32_t v = 3; };
class X { public: int32_t f() { A a; A b = a; return b.v; } };
class Y { public: int32_t f() { A a; return a.v; } };
int main() { std::println("{}", X{}.f()); }

//--- fr10-friend-member.cpp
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
class A { A() {} ~A() {} friend class X; public: int32_t v = 3; };
class X { public: A a; };
int main() { X x; std::println("{}", x.a.v); }

//--- fr10-friend-function-return.cpp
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
class A { A() {} friend A make(); public: int32_t v = 3; };
A make() { return A{}; }
int main() { std::println("{}", make().v); }

//--- fr11-local-class.cpp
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
int main() {
  class X { friend class Y; int32_t v = 1; };
  class Y { public: int32_t f(const X& x) { return x.v; } };
  std::println("{}", Y{}.f(X{}));
}

//--- fr-derived-argument.cpp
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
class B { int32_t v = 5; friend int32_t f(const B& b) { return b.v; } friend bool operator==(const B& a, const B& b) { return a.v == b.v; } };
class D : public B {};
int main() { std::println("{} {}", f(D{}), D{} == D{}); }

//--- fr-derived-argument-deep.cpp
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
template <typename T> class B { T v = 5; friend T f(const B& b) { return b.v; } };
class D : public B<int32_t> {};
class E : public D {};
int main() { E e; std::println("{} {}", f(e), f(D{})); }

//--- fr-derived-argument-template.cpp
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
class B { int32_t v = 5; template <typename U> friend int32_t f(const B& b, U u) { return b.v + u; } };
class D : public B {};
int main() { std::println("{}", f(D{}, 2)); }

//--- fr-derived-pointer.cpp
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
class B { int32_t v = 5; friend int32_t f(const B* b) { return b->v; } };
class D : public B {};
int main() { D d; std::println("{}", f(&d)); }

//--- fr-enum-argument.cpp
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
class A { public: enum class E { X, Y }; friend int32_t f(E e) { return 3; } friend bool operator!(E e) { return e == E::X; } };
int main() { std::println("{} {}", f(A::E::Y), !A::E::X); }

//--- fr-nested-argument.cpp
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
class A { public: struct N { int32_t v = 1; }; friend int32_t f(const N& n) { return n.v; } };
int main() { std::println("{}", f(A::N{})); }

//--- fr-nested-twice-argument.cpp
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
class A { public: struct N { struct M { int32_t v = 1; }; }; friend int32_t f(const N::M& n) { return n.v; } };
int main() { std::println("{}", f(A::N::M{})); }

//--- fr-array-argument.cpp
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
class A { int32_t v = 2; friend int32_t f(const std::array<A, 2>& a) { return a[1].v; } };
int main() { std::array<A, 2> a{}; std::println("{}", f(a)); }

//--- fr-function-pointer-argument.cpp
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
class A { public: using Fn = void (*)(A); friend int32_t f(Fn p) { return 7; } };
void g(A a) {}
int main() { std::println("{}", f(&g)); }

//--- fr-template-argument.cpp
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
class A { public: int32_t v = 1; friend int32_t f(const std::vector<A>& v) { return v[0].v; } friend int32_t g(const std::vector<A*>& v) { return 5; } };
int main() { std::vector<A> v; v.push_back(A{}); std::vector<A*> w; std::println("{} {}", f(v), g(w)); }

//--- fr-hidden-no-argument.cpp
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
class A { friend int32_t f() { return 1; } };
int main() { return f(); }

//--- fr-hidden-conversion.cpp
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
class A { public: A(int32_t x) {} friend int32_t f(const A& a) { return 1; } friend int32_t operator+(const A& a, const A& b) { return 2; } };
int main() { std::println("{}", A{1} + 2); std::println("{}", 2 + A{1}); return f(3); }

//--- fr-hidden-in-class.cpp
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
class A { public: friend int32_t f(const A& a) { return 1; } int32_t g() { return f(*this); } };
int main() { std::println("{}", A{}.g()); }

//--- fr-member-hides.cpp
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
class A { public: int32_t v = 1; friend int32_t f(const A& a) { return 1; } int32_t f() { return 2; } int32_t g() { return f(*this); } };
int main() { return A{}.g(); }

//--- fr-swap.cpp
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
class A { int32_t v = 0; public: A(int32_t x) : v{x} {} int32_t get() const { return v; } friend void swap(A& a, A& b) { std::swap(a.v, b.v); } };
int main() { A a{1}; A b{2}; swap(a, b); std::println("{} {}", a.get(), b.get()); }

//--- fr-variables.cpp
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
class A { friend int32_t x; };
int main() { return 0; }

//--- fr-template-one-instance.cpp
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
template <typename T> class A;
template <typename T> int32_t f(const A<T>& a);
template <typename T> class A { T v = 1; friend int32_t f<T>(const A& a); };
template <typename T> int32_t f(const A<T>& a) { return a.v; }
int main() { std::println("{}", f(A<int32_t>{})); }

//--- fr-template-class-all.cpp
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
template <typename T> class A { T v = T(1); template <typename U> friend class A; public: template <typename U> U f(const A<U>& u) { return u.v; } };
int main() { std::println("{}", A<int32_t>{}.f(A<double>{})); }

//--- fr-template-class-not-all.cpp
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
template <typename T> class A { T v = T(1); public: template <typename U> U f(const A<U>& u) { return u.v; } };
int main() { return int32_t(A<int32_t>{}.f(A<double>{})); }

//--- fr-template-class-concept.cpp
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
template <typename T> concept Small = sizeof(T) <= 4;
template <Small U> class B { public: template <typename T> static int32_t f(const T& t) { return t.v; } };
class A { int32_t v = 1; template <Small U> friend class B; };
int main() { std::println("{}", B<int32_t>::f(A{})); }

//--- fr-template-class-wrong-head.cpp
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
template <typename U> class B {};
class A { int32_t v = 1; template <int32_t N> friend class B; };
int main() { return 0; }

//--- fr-declared-twice.cpp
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
class A { int32_t v = 1; friend int32_t f(const A& a); friend int32_t f(const A& a); friend class B; friend class B; };
class B {};
int32_t f(const A& a) { return a.v; }
int main() { std::println("{}", f(A{})); }

//--- fr-main.cpp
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
class A { int32_t v = 1; friend int main(); };
int main() { std::println("{}", A{}.v); }

//--- fr-const-member-write.cpp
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
class A { int32_t v = 1; friend void f(const A& a) { a.v = 2; } };
int main() { return 0; }

//--- fr-constexpr.cpp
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
class A { int32_t v = 4; public: friend constexpr int32_t f(const A& a) { return a.v; } };
constexpr int32_t n = f(A{});
int main() { std::println("{}", n); }

//--- fr-in-union.cpp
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
union U { private: int32_t v = 3; friend int32_t f(const U& u) { return u.v; } };
int main() { std::println("{}", f(U{})); }

//--- fr-requires.cpp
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
template <typename T> concept Small = sizeof(T) <= 4;
template <typename T> class A { T v = T(4); public: friend int32_t f(const A& a) requires Small<T> { return 1; } friend int32_t f(const A& a) requires (!Small<T>) { return 2; } };
int main() { std::println("{} {}", f(A<int32_t>{}), f(A<double>{})); }

//--- fr-attribute.cpp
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
class A { [[nodiscard]] friend int32_t f(const A& a) { return 1; } };
int main() { f(A{}); }

//--- fr-default-argument.cpp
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
class A { public: friend int32_t f(const A& a, int32_t x = 3) { return x; } };
int main() { std::println("{}", f(A{})); }

//--- fr-virtual.cpp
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
class A { friend virtual int32_t f(const A& a) { return 1; } };
int main() { return 0; }

//--- arg-overloaded-signatures.cpp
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
class A { using I = int32_t; int32_t v = 1; friend int32_t g(I x, const A& a); friend int32_t g(const A& a); friend I h(I x); };
int32_t g(A::I x, const A& a) { return a.v + x; }
int32_t g(const A& a) { return a.v; }
A::I h(A::I x) { return x + 1; }
int main() { std::println("{} {} {}", g(2, A{}), g(A{}), h(4)); }

//--- arg-overloaded-one-not.cpp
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
class A { using I = int32_t; friend int32_t g(I x); };
int32_t g(A::I x) { return x; }
int32_t g(A::I x, int32_t y) { return x; }
int main() { return 0; }

//--- arg-friend-template-signature.cpp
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
class A { using I = int32_t; template <typename T> friend I g(T x, I y); };
template <typename T> A::I g(T x, A::I y) { return y; }
int main() { std::println("{}", g(1.5, 2)); }

//--- arg-template-signature-not-friend.cpp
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
class A { using I = int32_t; };
template <typename T> int32_t g(T x, A::I y) { return y; }
int main() { return g(1, 2); }

//--- arg-friend-member-signature.cpp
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
class A;
class A { public: using J = int32_t; private: using I = int32_t; friend class B; };
class B { public: A::I f(A::I x); };
A::I B::f(A::I x) { return x; }
int main() { std::println("{}", B{}.f(3)); }

//--- arg-not-friend-member-signature.cpp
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
class A { using I = int32_t; };
class B { public: int32_t f(A::I x) { return x; } };
int main() { return 0; }

//--- arg-friend-function-variable.cpp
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
class A { struct P { int32_t v = 1; }; friend int32_t g(); };
int32_t g() { A::P p; auto f = [](A::P q) { return q.v; }; return f(p); }
int main() { std::println("{}", g()); }

//--- arg-global-variable.cpp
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
class A { static constexpr int32_t n = 3; };
constexpr int32_t k = A::n;
int main() { return 0; }

//--- arg-partial-specialization.cpp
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
template <typename T> struct Tr { static constexpr int32_t n = 1; };
class A { struct P {}; public: using Q = P; };
template <typename T, typename U> struct Pair {};
template <typename T> struct Tr<Pair<T, A::P>> { static constexpr int32_t n = 2; };
int main() { std::println("{}", Tr<Pair<int32_t, A::Q>>::n); }

//--- arg-specialization-body.cpp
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
class A { struct P {}; public: using Q = P; };
template <typename T> struct Tr { static constexpr int32_t n = 1; };
template <> struct Tr<A::P> { A::P x; };
int main() { return 0; }

//--- fm-names-of-the-class.cpp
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
class A;
class B { public: using I = int32_t; struct K { int32_t v = 2; }; I f(I x, K k, const A& a); };
class A { using J = int32_t; int32_t v = 3; friend int32_t B::f(I x, K k, const A& a); };
B::I B::f(I x, K k, const A& a) { return x + k.v + a.v; }
int main() { std::println("{}", B{}.f(1, B::K{}, A{})); }

//--- fm-names-of-the-grantor.cpp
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
class B { public: int32_t f(int32_t x); };
class A { using J = int32_t; static int32_t p() { return 3; } friend J B::f(J x); };
int32_t B::f(int32_t x) { return x + A::p(); }
int main() { std::println("{}", B{}.f(1)); }

//--- fm-default-argument-of-the-function.cpp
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
class A { static int32_t p() { return 3; } friend class B; public: int32_t z = 1; };
class B { public: int32_t f(int32_t x = A::p()) { return x; } };
int main() { std::println("{}", B{}.f()); }

//--- fm-default-argument-later.cpp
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
class A;
class B { public: int32_t f(const A& a, int32_t x = 4); };
class A { int32_t v = 3; friend int32_t B::f(const A& a, int32_t x); };
int32_t B::f(const A& a, int32_t x) { return a.v + x; }
int main() { std::println("{}", B{}.f(A{})); }

//--- fm-not-the-other-instance.cpp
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
template <typename T, int32_t N> struct B { int32_t g(const T& a) { return a.v; } };
class A { int32_t v = 3; friend int32_t B<A, 1>::g(const A& a); };
int main() { std::println("{}", B<A, 1>{}.g(A{})); std::println("{}", B<A, 2>{}.g(A{})); }

//--- fm-template-parameter-class.cpp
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
struct C { template <typename A> int32_t f(const A& a) { return a.v; } int32_t g(int32_t x) { return x; } };
template <typename T> class A { int32_t v = 3; friend int32_t T::g(int32_t x); };
int main() { A<C> a; return 0; }

//--- fm-template-parameter-class-missing.cpp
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
struct C {};
template <typename T> class A { int32_t v = 3; friend int32_t T::g(int32_t x); };
int main() { A<C> a; return 0; }

//--- fm-not-a-class.cpp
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
class A { friend int32_t Nope::f(); };
int main() { return 0; }

//--- fm-deleted.cpp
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
class B { public: int32_t f(); };
class A { friend int32_t B::f() = delete; };
int main() { return 0; }

//--- fm-virtual.cpp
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
class B { public: virtual int32_t f() { return 1; } virtual ~B() {} };
class A { friend virtual int32_t B::f(); };
int main() { return 0; }

//--- fm-protected-of-derived.cpp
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
class D;
class B { protected: int32_t v = 5; };
class E { public: int32_t f(const D& d); };
class D : public B { friend int32_t E::f(const D& d); };
int32_t E::f(const D& d) { return d.v; }
int main() { std::println("{}", E{}.f(D{})); }

//--- fm-twice.cpp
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
class A;
class B { public: int32_t f(const A& a); };
class A { int32_t v = 5; friend int32_t B::f(const A& a); friend int32_t B::f(const A& a); };
int32_t B::f(const A& a) { return a.v; }
int main() { std::println("{}", B{}.f(A{})); }

//--- fm-local-class.cpp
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
class B { public: template <typename A> int32_t f(const A& a) { return 1; } int32_t g(int32_t x) { return x; } };
int main() { class A { int32_t v = 1; friend int32_t B::g(int32_t x); }; A a; std::println("{}", B{}.g(2)); }

//--- fm-explicit-object.cpp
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
class A;
class B { public: int32_t f(this const B& self, const A& a); };
class A { int32_t v = 5; friend int32_t B::f(this const B& self, const A& a); };
int32_t B::f(this const B& self, const A& a) { return a.v; }
int main() { std::println("{}", B{}.f(A{})); }

//--- fm-reference-qualifier.cpp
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
class A;
class B { public: int32_t f(const A& a) &; int32_t f(const A& a) &&; };
class A { int32_t v = 5; friend int32_t B::f(const A& a) &&; };
int32_t B::f(const A& a) & { return a.v; }
int32_t B::f(const A& a) && { return a.v; }
int main() { return 0; }

//--- fm-template-not-all.cpp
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
class B { public: template <typename T> int32_t f(const T& a) { return a.v; } template <typename T> int32_t g(const T& a) { return a.v; } };
class A { int32_t v = 3; template <typename T> friend int32_t B::f(const T& a); };
int main() { std::println("{}", B{}.f(A{})); std::println("{}", B{}.g(A{})); }

//--- fm-template-missing.cpp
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
class B { public: template <typename T> int32_t f(const T& a) { return 1; } };
class A { int32_t v = 3; template <typename T> friend int32_t B::f(T a); };
int main() { return 0; }

//--- fm-template-class-grantor.cpp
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
class B { public: template <typename T> int32_t f(const T& a) { return a.v; } };
template <typename X> class A { X v = X(3); template <typename T> friend int32_t B::f(const T& a); };
int main() { std::println("{}", B{}.f(A<int32_t>{})); }

//--- prot-qualified-object.cpp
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
class B { protected: int32_t v = 1; int32_t f() { return 2; } };
class D : public B { friend int32_t fr(D& d); };
int32_t fr(D& d) { return d.B::v + d.B::f(); }
int main() { return 0; }

//--- prot-qualified-in-member.cpp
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
class B { protected: int32_t v = 1; int32_t f() { return 2; } };
class D : public B { public: int32_t g(D& d) { return d.B::v + d.B::f(); } };
int main() { D d; std::println("{}", d.g(d)); }

//--- prot-conversion.cpp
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
class B { protected: operator int32_t() const { return 3; } };
class D : public B { public: int32_t f(const B& b) { int32_t x = b; return x; } int32_t g(const D& b) { int32_t x = b; return x; } };
int main() { return 0; }

//--- prot-operator.cpp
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
class B { public: int32_t w = 0; protected: bool operator==(const B& o) const { return true; } int32_t operator[](int32_t i) const { return i; } int32_t operator()() const { return 1; } B* operator->() { return this; } };
class D : public B { public: void f(B& a) {
  bool b = a == a;
  int32_t c = a[1];
  int32_t d = a();
  int32_t e = a->w;
} };
int main() { return 0; }

//--- prot-operator-own.cpp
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
class B { protected: bool operator==(const B& o) const { return true; } int32_t operator[](int32_t i) const { return i; } int32_t operator()() const { return 1; } };
class D : public B { public: int32_t f(const D& a) { return (a == a) ? a[1] + a() + (*this)[2] : 0; } };
int main() { std::println("{}", D{}.f(D{})); }

//--- prot-static-value.cpp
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
class B { protected: static int32_t s(int32_t x) { return x; } };
class D : public B { public: int32_t f() { auto p = &B::s; auto q = &D::s; return p(1) + q(2); } friend int32_t g(); friend int32_t h(); };
int32_t g() { auto q = &D::s; return q(2); }
int32_t h() { auto q = &B::s; return q(2); }
int main() { return 0; }

//--- prot-unevaluated.cpp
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
class B { protected: int32_t v = 1; };
class D : public B { public: void f(B& b) { using T = decltype(b.v); } void g() { using T = decltype(B::v); using U = decltype(D::v); } };
int main() { return 0; }

//--- using-static-private.cpp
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
struct B { static int32_t s() { return 3; } };
struct D : B { private: using B::s; };
int main() { std::println("{}", B::s()); auto p = &D::s; std::println("{}", D::s()); }

//--- using-private-in-further-class.cpp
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
struct B { int32_t h() { return 3; } };
struct D : B { private: using B::h; };
struct E : D { int32_t f() { return B::h(); } int32_t g() { return h(); } };
int main() { return 0; }

//--- type-protected-of-base.cpp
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
class A { protected: using T = int32_t; enum class E { X }; struct S { int32_t v = 2; }; };
struct B : A { T v = 1; E e = E::X; S s{}; T f(T x) { T y = x; return y + s.v; } };
int main() { std::println("{}", B{}.f(3)); }

//--- type-private-of-base.cpp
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
class A { enum class E { X }; struct S { int32_t v = 2; }; };
struct B : A {
  E e;
  void f() { S s; }
  S g();
};
int main() { return 0; }

//--- type-private-of-base-outer.cpp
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
class O { struct N { int32_t v = 1; }; public: struct M : N { N copy() { return N{}; } int32_t f() { return N::v; } }; };
struct K : O::M { int32_t f() { return M::f(); } };
int main() { std::println("{}", K{}.f()); }

//--- fc-key-of-a-template-parameter.cpp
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
template <typename T> class A { friend class T; };
int main() { return 0; }

//--- fc-union-as-class.cpp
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
union U { int32_t a; };
class A { friend class U; };
int main() { return 0; }

//--- fc-class-as-struct.cpp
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
class C { public: template <typename A> static int32_t f(const A& a) { return a.v; } };
class A { int32_t v = 2; friend struct C; };
int main() { std::println("{}", C::f(A{})); }

//--- fc-union.cpp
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
union U { int32_t a = 1; template <typename A> int32_t f(const A& x) { return x.v; } };
class A { int32_t v = 2; friend union U; };
int main() { std::println("{}", U{}.f(A{})); }

//--- fc-enum.cpp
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
enum class E { X };
class A { friend E; };
int main() { return 0; }

//--- fc-template-parameter-count.cpp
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
template <typename U> class B {};
class A { template <typename U, typename V> friend class B; };
int main() { return 0; }

//--- fc-template-constraint-missing.cpp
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
template <typename T> concept Small = sizeof(T) <= 4;
template <Small U> class B {};
class A { template <typename U> friend class B; };
int main() { return 0; }

//--- fc-template-value-parameter.cpp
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
template <typename U, int32_t N, typename... Rest> class B { public: template <typename A> static int32_t f(const A& a) { return a.v; } };
class A { int32_t v = 7; template <typename X, int32_t K, typename... Xs> friend class B; };
int main() { std::println("{}", B<char, 3, bool>::f(A{})); }

//--- fc-template-partial-specialization-too.cpp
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
template <typename U> class B {};
template <typename U> class B<U*> { public: template <typename A> static int32_t f(const A& a) { return a.v; } };
template <> class B<int32_t> { public: template <typename A> static int32_t f(const A& a) { return a.v + 1; } };
class A { int32_t v = 7; template <typename X> friend class B; };
int main() { std::println("{} {}", B<char*>::f(A{}), B<int32_t>::f(A{})); }

//--- using-static-value.cpp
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
struct B { static int32_t s(int32_t x) { return x; } };
struct D : B { using B::s; static int32_t s() { return 1; } };
struct E : B { using B::s; };
int main() { auto p = &E::s; using F = int32_t (*)(int32_t); F q = &D::s; std::println("{} {}", p(4), q(5)); }

//--- friend-template-aliases.cpp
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
class A { public: using I = int32_t; enum class E { X }; struct N { int32_t v = 1; }; template <typename T> friend int32_t g(T x, I y, E e, N n); private: int32_t v = 5; };
template <typename T> int32_t g(T x, int32_t y, A::E e, A::N n) { return A{}.v + y + n.v; }
int main() { std::println("{}", g(1.5, 2, A::E::X, A::N{})); }

//--- friend-template-alias-different.cpp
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
class A { using I = int64_t; template <typename T> friend int32_t g(T x, I y); static int32_t p() { return 1; } };
template <typename T> int32_t g(T x, int32_t y) { return A::p(); }
int main() { return g(1, 2); }

//--- ft-explicit-specialization.cpp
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
class A; template <typename T> int32_t f(const T& a);
class A { int32_t v = 4; template <typename T> friend int32_t f(const T& a); };
template <typename T> int32_t f(const T& a) { return 0; }
template <> int32_t f<A>(const A& a) { return a.v; }
int main() { std::println("{}", f(A{})); }

//--- ft-class-specialization-nested.cpp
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
template <typename U> class B {};
template <> class B<char> { public: struct In { template <typename A> static int32_t f(const A& a) { return a.v; } }; };
class A { int32_t v = 7; template <typename X> friend class B; };
int main() { std::println("{}", B<char>::In::f(A{})); }

//--- ft-class-instance-only.cpp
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
template <typename U> class B { public: template <typename A> static int32_t f(const A& a) { return a.v; } };
template <> class B<char> { public: template <typename A> static int32_t f(const A& a) { return a.v; } };
class A { int32_t v = 7; friend class B<char>; };
int main() { std::println("{}", B<char>::f(A{})); std::println("{}", B<bool>::f(A{})); }

//--- ft-struct-key-of-a-parameter.cpp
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
template <typename T> struct A { friend struct T; friend T; };
int main() { return 0; }

//--- fm-template-names-of-both.cpp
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
class B { public: using I = int32_t; struct K { int32_t v = 2; }; template <typename T> I f(const T& a, I x, K k) { return a.v + x + k.v; } };
class A { int32_t v = 3; template <typename T> friend int32_t B::f(const T& a, I x, K k); };
int main() { std::println("{}", B{}.f(A{}, 1, B::K{})); }

//--- fm-template-names-shadowed.cpp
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
using I = int64_t;
class B { public: using I = int32_t; template <typename T> I f(const T& a, I x) { return a.v + x; } };
class A { using I = char; int32_t v = 3; template <typename T> friend int32_t B::f(const T& a, I x); };
int main() { std::println("{}", B{}.f(A{}, 1)); }

//--- fm-template-class-template-argument.cpp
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
template <typename T> class Box;
class B { public: template <typename T> int32_t f(const Box<T>& a) { return a.v; } };
template <typename T> class Box { int32_t v = 3; template <typename U> friend int32_t B::f(const Box<U>& a); };
int main() { std::println("{}", B{}.f(Box<char>{})); }

//--- friend-template-global-alias.cpp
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
using W = int32_t; using V = W;
class A { using W = char; int32_t v = 3; template <typename T> friend int32_t g(const T& a, V x); };
template <typename T> int32_t g(const T& a, int32_t x) { return a.v + x; }
int main() { std::println("{}", g(A{}, 1)); }
