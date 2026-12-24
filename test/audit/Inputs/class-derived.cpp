// The C++ twins of test/audit/class-derived.kn, for utils/audit.py --cxx.

//--- derived-example.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct Base { int32_t a = 0; int32_t b = 0; int32_t c = 0; };
struct Derived : Base { int32_t b = 0; };
struct Derived2 : Derived { int32_t c = 0; };
int main() { Derived2 d{}; d.a = 1; d.b = 2; d.c = 3; d.Base::b = 4; Base* bp = &d; std::println("{} {} {} {} {}", d.a, d.b, d.c, bp->b, bp->c); }

//--- derived-private.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct B { int32_t v = 1; };
struct D : private B { int32_t g() { return v; } };
int main() { std::println("{}", D{}.g()); }

//--- derived-protected.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct B { int32_t v = 1; };
struct D : protected B { int32_t g() { return v; } };
int main() { std::println("{}", D{}.g()); }

//--- derived-class-default.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
class B { public: int32_t v = 1; };
class D : B { public: int32_t g() { return v; } };
int main() { std::println("{}", D{}.g()); }

//--- derived-same-direct-twice.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct B { int32_t v = 1; };
struct D : B, B {};
int main() { return 0; }

//--- derived-same-through-alias.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct B { int32_t v = 1; };
using C = B;
struct D : B, C {};
int main() { return 0; }

//--- derived-from-non-class.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
enum class E { A };
struct D : E {};
int main() { return 0; }

//--- derived-from-int-alias.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
using I = int32_t;
struct D : I {};
int main() { return 0; }

//--- derived-from-union.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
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
struct D : U {};
int main() { return 0; }

//--- derived-from-final.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct B final {};
struct D : B {};
int main() { return 0; }

//--- derived-from-param.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template <typename T> struct D : T { int32_t g() { return this->v; } };
struct B { int32_t v = 6; };
int main() { std::println("{}", D<B>{}.g()); }

//--- derived-from-param-int.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template <typename T> struct D : T {};
int main() { D<int32_t> d{}; return 0; }

//--- derived-from-param-final.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct B final {};
template <typename T> struct D : T {};
int main() { D<B> d{}; return 0; }

//--- derived-from-decltype.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct B { int32_t v = 2; };
B b0();
struct D : decltype(b0()) {};
B b0() { return B{}; }
int main() { std::println("{}", D{}.v); }

//--- derived-pack.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t f() const { return 1; } };
struct B { int32_t g() const { return 2; } };
template <typename... Ts> struct All : Ts... { };
int main() { All<A, B> x{}; std::println("{} {}", x.f(), x.g()); All<> e{}; std::println("{}", sizeof(e)); }

//--- derived-pack-same.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A {};
template <typename... Ts> struct All : Ts... { };
int main() { All<A, A> x{}; return 0; }

//--- derived-crtp.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template <typename D> struct Counted { int32_t twice() const { return 2 * static_cast<const D&>(*this).value(); } };
struct N : Counted<N> { int32_t value() const { return 21; } };
int main() { std::println("{}", N{}.twice()); }

//--- derived-const-base.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct B { int32_t v = 1; };
using CB = const B;
struct D : CB {};
int main() { D d{}; d.v = 3; std::println("{}", d.v); }

//--- derived-layout.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct E {}; struct A : E { int32_t x = 0; }; struct B : E { E e; int32_t x = 0; }; struct C : A, E { };
int main() { std::println("{} {} {}", sizeof(A), sizeof(B), sizeof(int64_t)); }

//--- derived-layout-tail.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int64_t x = 0; int8_t y = 0; int32_t g() const { return 1; } A() {} };
struct B : A { int8_t z = 0; };
int main() { std::println("{} {}", sizeof(A), sizeof(B)); }

//--- derived-conversions.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t a = 1; }; struct B { int32_t b = 2; }; struct C : A, B { int32_t c = 3; };
int32_t fa(const A& a) { return a.a; } int32_t fb(B b) { return b.b; } int32_t fp(const B* b) { return b == nullptr ? -1 : b->b; }
int main() { C c{}; C* n = nullptr; std::println("{} {} {} {}", fa(c), fb(c), fp(&c), fp(n)); }

//--- mi-order.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { A() { std::print("A "); } ~A() { std::print("~A "); } };
struct B { B() { std::print("B "); } ~B() { std::print("~B "); } };
struct M { M() { std::print("M "); } ~M() { std::print("~M "); } };
struct C : A, B { M m; C() { std::print("C "); } ~C() { std::print("~C "); } };
int main() { { C c{}; } std::println(""); }

//--- mi-order-init-list.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v; A(int32_t k) : v{k} { std::print("A{} ", k); } };
struct B { int32_t w; B(int32_t k) : w{k} { std::print("B{} ", k); } };
struct C : A, B { C() : B{2}, A{1} {} };
int main() { C c{}; std::println(""); }

//--- mi-indirect-twice.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct L { int32_t next = 0; };
struct A : L { int32_t a = 1; }; struct B : L { int32_t b = 2; };
struct C : A, B { void f() { A::next = 5; B::next = 6; } };
int main() { C c{}; c.f(); A& a = c; B& b = c; std::println("{} {}", a.next, b.next); }

//--- mi-indirect-twice-ambiguous.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct L { int32_t next = 0; };
struct A : L { }; struct B : L { };
struct C : A, B { int32_t f() { return next; } };
int main() { C c{}; L* l = &c; return 0; }

//--- mi-direct-and-indirect.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct L { int32_t v = 1; };
struct A : L {};
struct D : A, L {};
int main() { D d{}; std::println("{}", sizeof(D)); }

//--- mi-direct-and-indirect-used.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct L { int32_t v = 1; };
struct A : L {};
struct D : A, L { int32_t f() { return L::v; } };
int main() { return D{}.f(); }

//--- mi-virtual-one.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct V { int32_t v = 1; };
struct A : virtual V {}; struct B : virtual V {};
struct C : A, B {};
int main() { C c; c.A::v = 7; std::println("{} {}", c.B::v, c.v); }

//--- mi-virtual-and-not.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct B { int32_t v = 0; };
struct X : virtual B {}; struct Y : virtual B {}; struct Z : B {};
struct AA : X, Y, Z { };
int main() { AA a; a.X::v = 1; a.Z::v = 2; std::println("{} {}", a.Y::v, a.Z::v); }

//--- mi-virtual-and-not-ambiguous.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct B { int32_t v = 0; };
struct X : virtual B {}; struct Y : virtual B {}; struct Z : B {};
struct AA : X, Y, Z { int32_t f() { return v; } };
int main() { return 0; }

//--- mi-virtual-order.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct V { V() { std::print("V "); } ~V() { std::print("~V "); } };
struct W { W() { std::print("W "); } ~W() { std::print("~W "); } };
struct A : W, virtual V { A() { std::print("A "); } ~A() { std::print("~A "); } };
int main() { { A a; } std::println(""); }

//--- mi-virtual-init-ignored.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct V { int32_t v; V(int32_t k) : v{k} { std::print("V{} ", k); } };
struct A : virtual V { A() : V{1} {} }; struct B : virtual V { B() : V{2} {} };
struct C : A, B { C() : V{3} {} };
int main() { C c; A a; std::println("{} {}", c.v, a.v); }

//--- mi-virtual-no-init.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct V { int32_t v; V(int32_t k) : v{k} {} };
struct A : virtual V { A() : V{1} {} };
struct C : A { C() {} };
int main() { C c; return 0; }

//--- mi-virtual-keyword-order.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct V {}; struct A : public virtual V {}; struct B : virtual public V {};
int main() { A a; B b; std::println("{}", sizeof(a) == sizeof(b)); }

//--- mi-virtual-twice-keyword.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct V {}; struct A : virtual virtual V {};
int main() { return 0; }

//--- virt-poly.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { virtual int32_t f() { return 1; } }; struct B : A { int32_t f() override { return 2; } }; struct C : B {}; struct P {};
int main() { C c{}; A& a = c; std::println("{} {} {}", a.f(), std::is_polymorphic_v<C>, std::is_polymorphic_v<P>); }

//--- virt-implicit-override.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { virtual int32_t f() { return 1; } }; struct B : A { int32_t f() { return 2; } };
int main() { B b{}; A& a = b; std::println("{}", a.f()); }

//--- virt-virtual-again-no-override.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { virtual int32_t f() { return 1; } }; struct B : A { virtual int32_t f() { return 2; } };
int main() { B b{}; A& a = b; std::println("{}", a.f()); }

//--- virt-virtual-and-override.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { virtual int32_t f() { return 1; } }; struct B : A { virtual int32_t f() override { return 2; } };
int main() { B b{}; A& a = b; std::println("{}", a.f()); }

//--- virt-hides-not-overrides.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct B { virtual void f() { std::println("B"); } };
struct D : B { void f(int32_t) { std::println("D int"); } };
struct D2 : D { void f() override { std::println("D2"); } };
int main() { D d{}; D2 d2{}; B* bp = &d; bp->f(); bp = &d2; bp->f(); d.f(1); }

//--- virt-hidden-call.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct B { virtual void f() {} };
struct D : B { void f(int32_t) {} };
int main() { D d{}; d.f(); return 0; }

//--- virt-const-differs.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct B { virtual int32_t f() const { return 1; } };
struct D : B { int32_t f() { return 2; } };
int main() { D d{}; B& b = d; std::println("{} {}", b.f(), d.f()); }

//--- virt-const-differs-override.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct B { virtual int32_t f() const { return 1; } };
struct D : B { int32_t f() override { return 2; } };
int main() { return 0; }

//--- virt-param-differs-override.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct B { virtual int32_t f(int32_t) { return 1; } };
struct D : B { int32_t f(int64_t) override { return 2; } };
int main() { return 0; }

//--- virt-param-top-const.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct B { virtual int32_t f(const int32_t a) { return a; } };
struct D : B { int32_t f(int32_t a) override { return 2 * a; } };
int main() { D d{}; B& b = d; std::println("{}", b.f(4)); }

//--- virt-ref-qualifier.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct B { virtual int32_t f() & { return 1; } };
struct D : B { int32_t f() && override { return 2; } };
int main() { return 0; }

//--- virt-ref-qualifier-same.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct B { virtual int32_t f() & { return 1; } };
struct D : B { int32_t f() & override { return 2; } };
int main() { D d{}; B& b = d; std::println("{}", b.f()); }

//--- virt-ref-qualifier-hides.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct B { virtual int32_t f() & { return 1; } };
struct D : B { int32_t f() && { return 2; } };
int main() { D d{}; B& b = d; std::println("{} {}", b.f(), D{}.f()); }

//--- virt-using-other.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { virtual void f() { std::println("A"); } };
struct B : virtual A { void f() override { std::println("B"); } };
struct C : B, virtual A { using A::f; };
int main() { C c; c.f(); c.C::f(); }

//--- virt-no-unique-final.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct V { virtual void f() {} };
struct A : virtual V { void f() override {} }; struct B : virtual V { void f() override {} };
struct D : A, B {};
int main() { return 0; }

//--- virt-dominance.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct V { virtual void f() { std::println("V"); } };
struct A : virtual V { void f() override { std::println("A"); } }; struct B : virtual V {};
struct D : A, B {};
int main() { D d; V& v = d; v.f(); d.f(); B& b = d; b.f(); }

//--- virt-two-copies.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { virtual void f() { std::println("A"); } };
struct B1 : A { void f() override { std::println("B1"); } }; struct B2 : A { void f() override { std::println("B2"); } };
struct D : B1, B2 {};
int main() { D d{}; B1& x = d; B2& y = d; A& a1 = x; A& a2 = y; a1.f(); a2.f(); }

//--- virt-two-copies-one-override.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { virtual int32_t f() { return 1; } };
struct B1 : A {}; struct B2 : A {};
struct D : B1, B2 { int32_t f() override { return 9; } };
int main() { D d{}; B1& x = d; B2& y = d; std::println("{} {}", x.f(), y.f()); }

//--- virt-siblings.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct I { virtual int32_t f() = 0; }; struct J { virtual int32_t f() { return 3; } };
struct D : I, J {};
int main() { D d{}; return 0; }

//--- virt-private-override.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
class B { virtual int32_t f() { return 1; } public: int32_t g() { return f(); } };
class D : public B { int32_t f() override { return 2; } };
int main() { D d{}; B& b = d; std::println("{}", b.g()); }

//--- final-function.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct B { virtual void f() const final {} };
struct D : B { void f() const override {} };
int main() { return 0; }

//--- final-function-hidden.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct B { virtual void f() const final {} };
struct D : B { void f() const {} };
int main() { return 0; }

//--- final-other-signature.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct B { virtual void f() const final {} };
struct D : B { void f() { std::println("D"); } };
int main() { D d{}; d.f(); }

//--- final-not-virtual.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct B { void f() final {} };
int main() { return 0; }

//--- final-alone-overrides.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct B { virtual int32_t f() { return 1; } };
struct D : B { int32_t f() final { return 2; } };
int main() { D d{}; B& b = d; std::println("{}", b.f()); }

//--- final-override-both.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct B { virtual int32_t f() { return 1; } };
struct D : B { int32_t f() override final { return 2; } };
struct E : B { int32_t f() final override { return 3; } };
int main() { D d{}; E e{}; B& b = d; B& c = e; std::println("{} {}", b.f(), c.f()); }

//--- final-twice.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct B { virtual int32_t f() { return 1; } };
struct D : B { int32_t f() override override { return 2; } };
int main() { return 0; }

//--- final-pure.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct B { virtual int32_t f() final = 0; };
int main() { return 0; }

//--- final-names.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct S { int32_t override = 1; int32_t final = 2; };
int main() { S s{}; int32_t final = 3; std::println("{} {} {}", s.override, s.final, final); }

//--- override-nothing.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct B { void f() {} };
struct D : B { void f() override {} };
int main() { return 0; }

//--- override-no-base.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct D { void f() override {} };
int main() { return 0; }

//--- override-misspelt.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct B { virtual void draw() {} };
struct D : B { void drw() override {} };
int main() { return 0; }

//--- override-out-of-class.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct B { virtual int32_t f() { return 1; } };
struct D : B { int32_t f() override; };
int32_t D::f() override { return 2; }
int main() { return 0; }

//--- override-out-of-class-ok.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct B { virtual int32_t f(); };
struct D : B { int32_t f() override; };
int32_t B::f() { return 1; }
int32_t D::f() { return 2; }
int main() { D d{}; B& b = d; std::println("{} {}", b.f(), b.B::f()); }

//--- virtual-out-of-class.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct B { virtual int32_t f(); };
virtual int32_t B::f() { return 1; }
int main() { return 0; }

//--- requires-virtual.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template <typename T> struct B { virtual int32_t f() requires (sizeof(T) == 4) { return 1; } };
int main() { B<int32_t> b{}; return 0; }

//--- return-differs.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct B { virtual int32_t f() { return 1; } };
struct D : B { int64_t f() override { return 2; } };
int main() { return 0; }

//--- return-covariant.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct B { virtual B* self() { return this; } virtual const B& ref() const { return *this; } virtual int32_t id() const { return 1; } };
struct D : B { D* self() override { return this; } const D& ref() const override { return *this; } int32_t id() const override { return 2; } int32_t only() const { return 5; } };
int main() { D d{}; B& b = d; std::println("{} {} {} {}", b.self()->id(), d.self()->only(), b.ref().id(), d.ref().only()); }

//--- return-covariant-offset.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct X { int32_t x = 1; }; struct Y { int32_t y = 2; }; struct XY : X, Y { int32_t z = 3; };
struct B { virtual Y* f() { return nullptr; } };
struct D : B { XY v; XY* f() override { return &v; } };
struct N : B { XY* f() override { return nullptr; } };
int main() { D d{}; N n{}; B& b = d; B& c = n; std::println("{} {} {}", b.f()->y, d.f()->z, c.f() == nullptr); }

//--- return-covariant-const.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct B { virtual const B* f() const { return this; } };
struct D : B { D* f() const override { return nullptr; } };
int main() { D d{}; B& b = d; std::println("{}", b.f() == nullptr); }

//--- return-covariant-more-const.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct B { virtual B* f() { return this; } };
struct D : B { const D* f() override { return this; } };
int main() { return 0; }

//--- return-covariant-value.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct B { virtual B f() { return B{}; } };
struct D : B { D f() override { return D{}; } };
int main() { return 0; }

//--- return-covariant-unrelated.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct X {}; struct Y {};
struct B { virtual X* f() { return nullptr; } };
struct D : B { Y* f() override { return nullptr; } };
int main() { return 0; }

//--- return-covariant-ptr-ref.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct B { virtual B* f() { return this; } };
struct D : B { D& f() override { return *this; } };
int main() { return 0; }

//--- return-covariant-rvalue-ref.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct B { virtual B& f() { return *this; } };
struct D : B { D&& f() override { return std::move(*this); } };
int main() { return 0; }

//--- return-covariant-ambiguous.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct X {}; struct L : X {}; struct R : X {}; struct LR : L, R {};
struct B { virtual X* f() { return nullptr; } };
struct D : B { LR* f() override { return nullptr; } };
int main() { return 0; }

//--- return-covariant-double-pointer.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct B { virtual B** f() { return nullptr; } };
struct D : B { D** f() override { return nullptr; } };
int main() { return 0; }

//--- return-covariant-later-class.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct T; struct S { int32_t s = 1; };
struct B { virtual S* f() { return nullptr; } };
struct D : B { T* f() override; };
struct T : S {};
T* D::f() { return nullptr; }
int main() { return 0; }

//--- return-covariant-example.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct B { int32_t t = 0; };
struct Base { virtual void vf1() { std::println("Base1"); } virtual void vf3() { std::println("Base3"); } virtual B* vf4() { return nullptr; } virtual B* vf5() { return nullptr; } void f() { std::println("Base f"); } };
class D : public B { public: D() {} };
struct Derived : Base { void vf1() override { std::println("D1"); } virtual void vf2(int32_t) {} D* vf4() override { std::println("D4"); return nullptr; } void f() { std::println("D f"); } };
int main() { Derived d{}; Base* bp = &d; bp->vf1(); bp->f(); d.f(); B* p = bp->vf4(); Derived* dp = &d; D* q = dp->vf4(); dp->vf2(1); std::println("{} {}", p == nullptr, q == nullptr); }

//--- return-auto.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct B { virtual auto f() { return 1; } };
int main() { return 0; }

//--- virtual-static.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct B { virtual static void f() {} };
int main() { return 0; }

//--- virtual-free.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
virtual void f() {}
int main() { return 0; }

//--- virtual-constructor.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct B { virtual B() {} };
int main() { return 0; }

//--- virtual-template.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct B { template <typename T> virtual void f(T) {} };
int main() { return 0; }

//--- virtual-template-same-name.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct B { virtual void f(int32_t) { std::println("B"); } };
struct D : B { template <typename T> void f(T) { std::println("D"); } };
int main() { D d{}; B& b = d; b.f(1); d.f(1); }

//--- virtual-default-args.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct B { virtual void f(int32_t a = 7) { std::println("B{}", a); } };
struct D : B { void f(int32_t a) override { std::println("D{}", a); } };
int main() { D d{}; B* pb = &d; pb->f(); d.f(3); }

//--- virtual-default-args-missing.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct B { virtual void f(int32_t a = 7) {} };
struct D : B { void f(int32_t a) override {} };
int main() { D d{}; d.f(); return 0; }

//--- virtual-default-args-differ.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct B { virtual int32_t f(int32_t a = 7) { return a; } };
struct D : B { int32_t f(int32_t a = 8) override { return 10 * a; } };
int main() { D d{}; B& b = d; std::println("{} {}", b.f(), d.f()); }

//--- virtual-not-defined.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct B { virtual void f(); };
int main() { B b{}; return 0; }

//--- qualified-call.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct B { virtual void f() { std::println("B"); } };
struct D : B { void f() override { std::println("D"); B::f(); this->B::f(); } };
int main() { D d{}; B* p = &d; p->f(); p->B::f(); d.B::f(); d.D::f(); }

//--- deleted-both.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct B { virtual void f() = delete; };
struct D : B { void f() override = delete; };
int main() { return 0; }

//--- deleted-one.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct B { virtual void f() {} };
struct D : B { void f() override = delete; };
int main() { return 0; }

//--- deleted-other.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct B { virtual void f() = delete; };
struct D : B { void f() override {} };
int main() { return 0; }

//--- consteval-one.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct B { virtual int32_t f() const { return 1; } };
struct D : B { consteval int32_t f() const override { return 2; } };
int main() { return 0; }

//--- constexpr-virtual.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct B { constexpr virtual int32_t f() const { return 1; } };
struct D : B { constexpr int32_t f() const override { return 2; } };
constexpr int32_t g() { D d{}; const B& b = d; return b.f(); }
static_assert(g() == 2);
int main() { std::println("{}", g()); }

//--- constexpr-overrides-plain.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct B { virtual int32_t f() const { return 1; } };
struct D : B { constexpr int32_t f() const override { return 2; } };
constexpr D d{};
constexpr const B* b = &d;
static_assert(b->f() == 2);
int main() { return 0; }

//--- dtor-virtual.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct B { virtual ~B() { std::println("~B"); } }; struct D : B { ~D() override { std::println("~D"); } };
int main() { std::unique_ptr<B> p = std::make_unique<D>(); }

//--- dtor-virtual-no-override.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct B { virtual ~B() { std::println("~B"); } }; struct D : B { ~D() { std::println("~D"); } };
int main() { std::unique_ptr<B> p = std::make_unique<D>(); }

//--- dtor-final.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct B { virtual ~B() final {} }; struct D : B { };
int main() { return 0; }

//--- dtor-deleted.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct B { virtual ~B() = delete; }; struct D : B { };
int main() { return 0; }

//--- dtor-override-not-virtual.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct B { }; struct D : B { ~D() override {} };
int main() { return 0; }

//--- dtor-pure.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct B { virtual ~B() = 0; };
B::~B() { std::println("~B"); }
struct D : B { };
int main() { D d{}; }

//--- abs-variable.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { virtual void f() = 0; };
int main() { A a{}; return 0; }

//--- abs-uses.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct P {}; struct Sh { virtual void rotate(int32_t) = 0; virtual void draw() = 0; };
constinit Sh* p = nullptr;
int main() { return 0; }

//--- abs-param.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { virtual void f() = 0; };
void g(A a) {}
int main() { return 0; }

//--- abs-return.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { virtual void f() = 0; };
A g() { std::abort(); }
int main() { return 0; }

//--- abs-member.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { virtual void f() = 0; };
struct M { A a; };
int main() { return 0; }

//--- abs-pointer-ref.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { virtual int32_t f() = 0; }; struct B : A { int32_t f() override { return 4; } };
int32_t g(A& a) { return a.f(); } A* h(A* a) { return a; }
int main() { B b{}; std::println("{} {}", g(b), h(&b)->f()); }

//--- abs-cast.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { A(int32_t) {} virtual void f() = 0; };
int main() { static_cast<A>(3); return 0; }

//--- abs-vector.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { virtual void f() = 0; };
int main() { std::vector<A> v; v.resize(2); return 0; }

//--- abs-function-type.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { virtual void f() = 0; };
using F = A(A);
int main() { std::println("ok"); }

//--- abs-inherited.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { virtual void f() = 0; virtual void g() = 0; }; struct B : A { void f() override {} };
int main() { B b{}; return 0; }

//--- abs-inherited-complete.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { virtual int32_t f() = 0; virtual int32_t g() = 0; }; struct B : A { int32_t f() override { return 1; } }; struct C : B { int32_t g() override { return 2; } };
int main() { C c{}; A& a = c; std::println("{} {}", a.f(), a.g()); }

//--- abs-pure-overrides.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { virtual int32_t f() { return 1; } }; struct B : A { int32_t f() override = 0; }; struct C : B { int32_t f() override { return 3; } };
int main() { C c{}; A a{}; std::println("{} {}", a.f(), c.f()); }

//--- abs-pure-overrides-object.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { virtual int32_t f() { return 1; } }; struct B : A { int32_t f() override = 0; };
int main() { B b{}; return 0; }

//--- abs-pure-with-body.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { virtual int32_t f() = 0; }; int32_t A::f() { return 8; }
struct B : A { int32_t f() override { return A::f() + 1; } };
int main() { B b{}; std::println("{}", b.f()); }

//--- abs-pure-body-inline.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { virtual int32_t f() = 0 { return 1; } };
int main() { return 0; }

//--- abs-pure-not-defined-called.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { virtual int32_t f() = 0; };
struct B : A { int32_t f() override { return A::f(); } };
int main() { return B{}.f(); }

//--- abs-pure-not-virtual.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t f() = 0; };
int main() { return 0; }

//--- abs-pure-one.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { virtual int32_t f() = 1; };
int main() { return 0; }

//--- abs-new-through-template.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { virtual void f() = 0; };
template <typename T> void g() { T t{}; }
int main() { g<A>(); return 0; }

//--- abs-trait.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { virtual void f() = 0; }; struct B : A { void f() override {} };
int main() { std::println("{} {}", std::is_abstract_v<A>, std::is_abstract_v<B>); }

//--- abs-lambda-param.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { virtual void f() = 0; };
int main() { auto g = [](A a) {}; return 0; }

//--- abs-catch-ctor.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { A() { std::print("A "); } virtual int32_t f() = 0; }; struct B : A { B() { std::print("B "); } int32_t f() override { return 1; } };
int main() { B b{}; std::println("{}", b.f()); }

//--- ctor-calls-virtual.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { A() { std::print("{} ", f()); } virtual int32_t f() { return 1; } ~A() { std::print("{} ", f()); } };
struct B : A { B() { std::print("{} ", f()); } int32_t f() override { return 2; } ~B() { std::print("{} ", f()); } };
int main() { { B b{}; } std::println(""); }

//--- ctor-virtual-base-calls.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct V { virtual int32_t f() { return 1; } V() { std::print("{} ", f()); } };
struct A : virtual V { A() { V& v = *this; std::print("{} ", v.f()); } int32_t f() override { return 2; } };
struct B : A { B() { V& v = *this; std::print("{} ", v.f()); } int32_t f() override { return 3; } };
int main() { B b; std::println(""); }

//--- slice.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { virtual int32_t f() const { return 1; } }; struct B : A { int32_t f() const override { return 2; } };
int main() { B b{}; A a = b; const A& r = b; std::println("{} {}", a.f(), r.f()); a = b; std::println("{}", a.f()); }

//--- virt-operator.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { virtual int32_t operator()(int32_t k) const { return k; } virtual bool operator==(const A& o) const { return true; } }; struct B : A { int32_t operator()(int32_t k) const override { return 2 * k; } };
int main() { B b{}; const A& a = b; std::println("{} {}", a(4), a == a); }

//--- virt-template-class.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template <typename T> struct A { virtual T f(T x) const { return x; } }; template <typename T> struct B : A<T> { T f(T x) const override { return x + x; } };
int main() { B<int32_t> b{}; B<double> c{}; const A<int32_t>& x = b; const A<double>& y = c; std::println("{} {}", x.f(3), y.f(1.5)); }

//--- virt-template-class-missing-override.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template <typename T> struct A { virtual T f(T x) const { return x; } }; template <typename T> struct B : A<T> { T f(T x) const { return x + x; } };
int main() { B<int32_t> b{}; const A<int32_t>& a = b; std::println("{}", a.f(2)); }

//--- virt-member-pointer.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { virtual int32_t f() const { return 1; } }; struct B : A { int32_t f() const override { return 2; } };
int main() { int32_t (A::*p)() const = &A::f; B b{}; const A& a = b; std::println("{}", (a.*p)()); }

//--- virt-dynamic-cast.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { virtual ~A() {} }; struct B : A { int32_t k = 4; };
int main() { B b{}; A* a = &b; B* p = dynamic_cast<B*>(a); std::println("{}", p->k); }

//--- virt-overload-set.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { virtual int32_t f(int32_t) { return 1; } virtual int32_t f(double) { return 2; } }; struct B : A { int32_t f(int32_t) override { return 3; } using A::f; };
int main() { B b{}; A& a = b; std::println("{} {} {} {}", a.f(1), a.f(1.0), b.f(1), b.f(1.0)); }

//--- virt-three-levels.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { virtual int32_t f() { return 1; } }; struct B : A {}; struct C : B { int32_t f() override { return 3; } }; struct D : C {}; struct E : D { int32_t f() override { return D::f() + 2; } };
int main() { E e{}; A& a = e; B& b = e; std::println("{} {}", a.f(), b.f()); }

//--- virt-nested-param-type.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { using T = int32_t; virtual int32_t f(T) { return 1; } }; struct B : A { using T = int64_t; int32_t f(T) override { return 2; } };
int main() { return 0; }

//--- dup-call-through.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct L { int32_t n = 0; void set(int32_t k) { n = k; } int32_t get() const { return n; } };
struct A : L { }; struct B : L { };
struct C : A, B { void f() { A::set(5); B::set(6); std::println("{} {}", A::get(), B::get()); } };
int main() { C c{}; c.f(); std::println("{} {}", c.A::get(), c.B::n); }

//--- dup-this-arrow.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct L { int32_t n = 0; };
struct A : L { }; struct B : L { };
struct C : A, B { void f() { this->A::n = 5; this->B::n = 6; } int32_t g() const { return A::n * 10 + B::n; } };
int main() { C c{}; c.f(); std::println("{}", c.g()); }

//--- dup-lambda.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct L { int32_t n = 0; };
struct A : L { }; struct B : L { };
struct C : A, B { void f() { [&] { A::n = 5; B::n = 6; }(); } };
int main() { C c{}; c.f(); std::println("{} {}", c.A::n, c.B::n); }

//--- dup-virtual.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct L { virtual int32_t f() const { return n; } int32_t n = 0; };
struct A : L { }; struct B : L { };
struct C : A, B { int32_t f() const override { return A::f() * 10 + B::f(); } C() { A::n = 1; B::n = 2; } };
int main() { C c; const B& b = c; std::println("{}", b.f()); }

//--- dup-virtual-ambiguous-call.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct L { int32_t get() const { return 1; } };
struct A : L { }; struct B : L { };
struct C : A, B { int32_t f() const { return L::get(); } };
int main() { return 0; }

//--- dup-static-fine.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct L { static int32_t s() { return 4; } static constexpr int32_t K = 5; using T = int32_t; };
struct A : L { }; struct B : L { };
struct C : A, B { int32_t f() const { T t = 1; return L::s() + s() + K + L::K + t; } };
int main() { std::println("{}", C{}.f()); }

//--- dup-assign.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct L { int32_t n = 0; };
struct A : L { }; struct B : L { };
struct C : A, B { void f(const L& l) { A::operator=(A{l}); B::operator=(B{}); B::n = 9; } };
int main() { C c{}; c.f(L{3}); std::println("{} {}", c.A::n, c.B::n); }

//--- dup-assign-inner.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct L { int32_t n = 0; };
struct A : L { }; struct B : L { };
struct C : A, B { };
int main() { C c{}; c.B::operator=(B{L{3}}); std::println("{} {}", c.A::n, c.B::n); }

//--- dup-assign-l.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct L { int32_t n = 0; };
struct A : L { void set(const L& l) { L::operator=(l); } }; struct B : L { void set(const L& l) { L::operator=(l); } };
struct C : A, B { };
int main() { C c{}; c.B::set(L{3}); c.A::set(L{4}); std::println("{} {}", c.A::n, c.B::n); }

//--- dup-initializer.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct L { int32_t n = 7; };
struct A : L { }; struct B : L { };
struct C : A, B { int32_t k = B::n + 1; C() { A::n = 1; } };
int main() { C c; std::println("{} {} {}", c.k, c.A::n, c.B::n); }

//--- dup-sizeof.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct L { int32_t n = 7; };
struct A : L { }; struct B : L { };
struct C : A, B { size_t f() { return sizeof(A::n) + sizeof(L::n); } };
int main() { std::println("{}", C{}.f()); }

//--- dup-anonymous-union.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct L { bool k = true; union { int32_t n = 7; float f; }; };
struct A : L { }; struct B : L { };
struct C : A, B { void f() { A::n = 1; B::n = 2; } };
int main() { C c{}; c.f(); std::println("{} {}", c.A::n, c.B::n); }

//--- dup-constexpr.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct L { int32_t n = 0; constexpr void set(int32_t k) { n = k; } };
struct A : L { }; struct B : L { };
struct C : A, B { constexpr int32_t f() { A::n = 5; B::set(6); return A::n * 10 + B::n; } };
constexpr int32_t g() { C c{}; return c.f(); }
static_assert(g() == 56);
int main() { std::println("{}", g()); }

//--- dup-template.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct L { int32_t n = 0; };
template <int32_t I> struct Tag : L { };
struct C : Tag<0>, Tag<1> { void f() { Tag<0>::n = 5; Tag<1>::n = 6; } int32_t g() const { return Tag<0>::n * 10 + Tag<1>::n; } };
int main() { C c{}; c.f(); std::println("{}", c.g()); }

//--- dup-inner-of-inner.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct R { int32_t n = 0; }; struct L : R { }; struct A : L { }; struct B : L { };
struct C : A, B { void f() { A::R::n = 5; B::n = 6; } };
int main() { C c{}; c.f(); return 0; }

//--- dup-dtor.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct L { int32_t n = 0; ~L() { std::print("{} ", n); } };
struct A : L { }; struct B : L { };
struct C : A, B { C() { A::n = 1; B::n = 2; } };
int main() { { C c; } std::println(""); }

//--- pure-defined-later.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { virtual int32_t f() = 0; };
struct B : A { int32_t f() override { return A::f() + 1; } };
int32_t A::f() { return 1; }
int main() { std::println("{}", B{}.f()); }

//--- pure-template.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template <typename T> struct A { virtual T f() = 0; };
struct B : A<int32_t> { int32_t f() override { return A<int32_t>::f(); } };
int main() { return B{}.f(); }

//--- pure-template-defined.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template <typename T> struct A { virtual T f() = 0; };
template <typename T> T A<T>::f() { return T{3}; }
struct B : A<int32_t> { int32_t f() override { return A<int32_t>::f(); } };
int main() { std::println("{}", B{}.f()); }

//--- pure-qualified-object.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { virtual int32_t f() = 0; }; struct B : A { int32_t f() override { return 1; } };
int main() { B b{}; A& a = b; return a.A::f(); }

//--- pure-called-in-ctor.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { virtual int32_t f() = 0; A() { g(); } void g() { f(); } }; struct B : A { int32_t f() override { return 1; } };
constexpr int32_t k = 1;
int main() { return 0; }

//--- requires-override.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template <typename T> struct A { virtual int32_t f() { return 1; } };
template <typename T> struct B : A<T> { int32_t f() requires (sizeof(T) == 4) { return 2; } };
int main() { B<int32_t> b{}; return 0; }

//--- requires-override-written.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template <typename T> struct A { virtual int32_t f() { return 1; } };
template <typename T> struct B : A<T> { int32_t f() override requires (sizeof(T) == 4) { return 2; } };
int main() { B<int32_t> b{}; return 0; }

//--- requires-virtual-plain-class.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { virtual int32_t f() requires true { return 1; } };
int main() { return 0; }

//--- dtor-final-alone.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct B { virtual ~B() final { std::println("~B"); } };
int main() { B b{}; }

//--- dtor-final-in-derived.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { virtual ~A() {} }; struct B : A { ~B() final {} }; struct C : B {};
int main() { return 0; }

//--- dtor-final-nonvirtual.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct B { ~B() final {} };
int main() { return 0; }

//--- mi-same-three-way.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct L { int32_t n = 0; };
template <int32_t I> struct T : L {};
struct D : T<0>, T<1>, T<2> {};
int main() { D d{}; d.T<1>::n = 4; L& l = static_cast<T<1>&>(d); std::println("{}", l.n); }

//--- mi-cast-down.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t a = 1; }; struct B { int32_t b = 2; }; struct C : A, B { int32_t c = 3; };
int main() { C c{}; B* b = &c; C* back = static_cast<C*>(b); std::println("{} {}", back == &c, back->c); B* n = nullptr; std::println("{}", static_cast<C*>(n) == nullptr); }

//--- mi-cast-down-ambiguous.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct L {int32_t n = 0;}; struct A : L { }; struct B : L { }; struct C : A, B { };
int main() { C c{}; A& a = c; L* l = &a; C* back = static_cast<C*>(l); return 0; }

//--- mi-cast-down-virtual.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct V { int32_t n = 0; }; struct A : virtual V { };
int main() { A a; V* v = &a; A* back = static_cast<A*>(v); return 0; }

//--- mi-pointer-compare.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t a = 1; }; struct B { int32_t b = 2; }; struct C : A, B { };
int main() { C c{}; B* b = &c; C* p = &c; std::println("{} {}", b == p, p == b); }

//--- cap-base-call.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct B { int32_t n = 1; int32_t f() const { return n; } virtual int32_t v() const { return 3; } };
struct D : B { int32_t v() const override { return 4; } int32_t g() const { return [&] { return B::f() + B::v() * 10 + B::n * 100; }(); } };
int main() { std::println("{}", D{}.g()); }

//--- cap-base-call-nested.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct B { int32_t n = 1; };
struct D : B { int32_t g() { return [&] { return [&] { return B::n; }(); }(); } };
int main() { std::println("{}", D{}.g()); }

//--- cap-base-none.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct B { int32_t f() const { return 1; } };
struct D : B { int32_t g() const { return [] { return B::f(); }(); } };
int main() { return D{}.g(); }

//--- cap-base-copy.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct B { int32_t f() const { return 1; } };
struct D : B { int32_t g() const { return [=] { return B::f(); }(); } };
int main() { std::println("{}", D{}.g()); }

//--- cap-base-copy-this.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct B { int32_t f() const { return 1; } };
struct D : B { int32_t g() const { return [this] { return B::f(); }(); } };
int main() { std::println("{}", D{}.g()); }

//--- cap-static-not.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct B { static int32_t f() { return 1; } static constexpr int32_t K = 2; enum class E : int8_t { X }; };
struct D : B { int32_t g() const { auto l = [&] { return B::f() + B::K + int32_t(B::E::X); }; std::println("{}", sizeof(l)); return l(); } };
int main() { std::println("{}", D{}.g()); }

//--- cap-generic.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct B { int32_t f(int32_t k) const { return k; } };
struct D : B { int32_t g() const { return [&](auto x) { return B::f(x); }(5); } };
int main() { std::println("{}", D{}.g()); }

//--- cap-static-function.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct B { int32_t f(int32_t k) const { return k; } };
struct D : B { static int32_t g() { return [&] { return B::f(1); }(); } };
int main() { return D::g(); }

//--- cap-template-base.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template <typename T> struct B { T f(T k) const { return k; } };
template <typename T> struct D : B<T> { T g() const { return [&] { return B<T>::f(T{5}); }(); } };
int main() { std::println("{}", D<int32_t>{}.g()); }

//--- cap-static-bare.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct D { int32_t f(int32_t k) const { return k; } static int32_t g() { return [&] { return f(1); }(); } };
int main() { return D::g(); }

//--- cap-static-bare-field.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct D { int32_t n = 1; static int32_t g() { return [&] { return n; }(); } };
int main() { return D::g(); }

//--- abs-sfinae-param.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { virtual void f() = 0; }; struct B : A { void f() override {} };
template <typename T> concept ByValue = requires { T{}; };
int main() { std::println("{} {}", ByValue<A>, ByValue<B>); }

//--- abs-vector-of.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { virtual int32_t f() const = 0; virtual ~A() = default; }; struct B : A { int32_t f() const override { return 1; } };
int main() { std::vector<std::unique_ptr<A>> v; v.push_back(std::make_unique<B>()); std::println("{}", v[0]->f()); }

//--- mi-protected-through.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { protected: int32_t n = 1; void p() { n = 2; } }; struct B : A { }; struct C : A { };
struct D : B, C { int32_t f() { B::p(); return B::n * 10 + C::n; } };
int main() { std::println("{}", D{}.f()); }

//--- mi-virtual-diamond-qualified.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct V { int32_t n = 0; virtual int32_t f() { return n; } }; struct A : virtual V { }; struct B : virtual V { };
struct D : A, B { int32_t f() override { A::n = 4; return B::n + V::f() + A::f(); } };
int main() { D d; std::println("{}", d.f()); }

//--- virt-covariant-mi.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct X { int32_t x = 1; virtual ~X() = default; }; struct Y { int32_t y = 2; virtual ~Y() = default; }; struct Z : X, Y { };
struct A { Z z{}; virtual Y* get() { return &z; } virtual ~A() = default; }; struct B : A { Z* get() override { return &z; } };
int main() { B b{}; A& a = b; std::println("{} {}", a.get()->y, b.get()->x); }

//--- virt-hidden-overload.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { virtual int32_t f(int32_t) { return 1; } virtual int32_t f(bool) { return 2; } };
struct B : A { int32_t f(int32_t) override { return 3; } };
int main() { B b{}; A& a = b; std::println("{} {}", a.f(true), b.f(1)); }

//--- virt-hidden-by-args.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t f(int32_t, int32_t) { return 1; } }; struct B : A { int32_t f(int32_t) { return 3; } };
int main() { return B{}.f(1, 2); }

//--- name-of-base-is-member.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t n = 4; int32_t f() const { return n; } }; struct B : A { }; struct C : B { };
int main() { C c{}; const C::A& a = c; std::println("{} {}", a.f(), c.A::f()); }

//--- name-of-base-through.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t n = 4; }; struct B : A { }; struct C : B { int32_t g() const { return B::A::n; } };
int main() { std::println("{}", C{}.g()); }

//--- name-of-base-nested.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct Out { struct A { int32_t f() const { return 4; } }; }; struct B : Out::A { int32_t f() const { return A::f() + 1; } };
int main() { std::println("{}", B{}.f()); }

//--- name-of-base-hidden.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct Out { struct A { int32_t f() const { return 4; } }; }; struct A { int32_t f() const { return 9; } };
struct B : Out::A { int32_t f() const { return A::f() + 1; } };
int main() { std::println("{}", B{}.f()); }

//--- name-of-base-none.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { }; struct B : A { };
int main() { A::B b{}; return 0; }

//--- object-nested-qualifier.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct Out { struct A { int32_t n = 4; int32_t f() const { return n; } }; }; struct A { int32_t f() const { return 9; } };
struct B : Out::A, ::A { };
int main() { B b{}; const B* p = &b; b.Out::A::n = 5; b.Out::A::operator=(b.Out::A::n == 5 ? Out::A{6} : Out::A{}); std::println("{} {}", b.Out::A::f(), p->Out::A::n); }

//--- object-nested-qualifier-bad.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct Out { struct A { int32_t n = 4; }; }; struct B { int32_t n = 1; };
int main() { B b{}; return b.Out::A::n; }

//--- cap-pack.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t f() const { return 1; } }; struct B { int32_t f() const { return 2; } };
template <typename... Ts> struct M : Ts... { int32_t g() const { return [&] { return (Ts::f() + ...); }(); } };
int main() { M<A, B> m{}; std::println("{}", m.g()); }

//--- dup-pack.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct L { int32_t n = 0; }; struct A : L { }; struct B : L { };
template <typename... Ts> struct M : Ts... { int32_t g() { int32_t k = 0; ((Ts::n = ++k), ...); return A::n * 10 + B::n; } };
int main() { M<A, B> m{}; std::println("{}", m.g()); }

//--- cap-pack-template.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template <int32_t I> struct T { int32_t n = I; };
template <int32_t... Is> struct M : T<Is>... { int32_t g() const { return [&] { return (T<Is>::n + ...); }(); } };
int main() { M<1, 2, 3> m{}; std::println("{}", m.g()); }

//--- cap-pack-static.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { static int32_t f() { return 1; } }; struct B { static int32_t f() { return 2; } };
template <typename... Ts> struct M : Ts... { int32_t g() const { auto l = [&] { return (Ts::f() + ...); }; std::println("{}", sizeof(l)); return l(); } };
int main() { M<A, B> m{}; std::println("{}", m.g()); }
