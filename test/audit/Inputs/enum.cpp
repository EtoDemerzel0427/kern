// The C++ twins of test/audit/enum.kn, for utils/audit.py --cxx.

//--- enum1-forms.cpp
#include <compare>
#include <cstdint>
#include <print>
#include <type_traits>
#include <utility>
enum class A : uint8_t { X, Y = 5, Z, };
enum class B { One };
enum class Empty {};
enum class Byte : uint8_t {};
int main() {
    Empty e = Empty(7);
    Byte b = Byte(200);
    Empty zero{};
    std::println("{} {} {} {}", uint8_t(A::Z), int32_t(B::One), int32_t(e), uint8_t(b));
    std::println("{} {} {}", sizeof(Byte), sizeof(Empty), zero == Empty());
    return 0;
}

//--- enum1-no-name.cpp
#include <compare>
#include <cstdint>
#include <print>
#include <type_traits>
#include <utility>
enum class { X };
int main() {
    return 0;
}

//--- enum1-commas.cpp
#include <compare>
#include <cstdint>
#include <print>
#include <type_traits>
#include <utility>
enum class A { X,, Y };
enum class B { , };
enum class C { X Y };
int main() {
    return 0;
}

//--- enum1-unscoped.cpp
#include <compare>
#include <cstdint>
#include <print>
#include <type_traits>
#include <utility>
enum E { A };
int main() {
    return 0;
}

//--- enum1-enum-struct.cpp
#include <compare>
#include <cstdint>
#include <print>
#include <type_traits>
#include <utility>
enum struct E { A };
int main() {
    return 0;
}

//--- enum1-declares-variable.cpp
#include <compare>
#include <cstdint>
#include <print>
#include <type_traits>
#include <utility>
enum class A { X } a = A::X;
int main() {
    return 0;
}

//--- enum1-elaborated.cpp
#include <compare>
#include <cstdint>
#include <print>
#include <type_traits>
#include <utility>
enum class E { X };
int main() {
    enum E e = E::X;
    return int32_t(e);
}

//--- enum1-elaborated-class.cpp
#include <compare>
#include <cstdint>
#include <print>
#include <type_traits>
#include <utility>
enum class E { X };
int main() {
    enum class E e = E::X;
    return int32_t(e);
}

//--- enum1-specifiers.cpp
#include <compare>
#include <cstdint>
#include <print>
#include <type_traits>
#include <utility>
constexpr enum class E { X };
int main() {
    return 0;
}

//--- enum1-nodiscard.cpp
#include <compare>
#include <cstdint>
#include <print>
#include <type_traits>
#include <utility>
enum class [[nodiscard]] Status { Ok, Bad };
Status work() { return Status::Bad; }
struct S {
    enum class [[nodiscard]] Kind { A = 3 };
    Kind kind() const { return Kind::A; }
};
int main() {
    static_cast<void>(work());
    S s{};
    std::println("{}", int32_t(s.kind()));
    return 0;
}

//--- enum2-underlying-type.cpp
#include <compare>
#include <cstdint>
#include <print>
#include <type_traits>
#include <utility>
using Byte = uint8_t;
using ConstShort = const int16_t;
constexpr int64_t big() { return 5000000000; }
enum class A : Byte { X = 255 };
enum class B : const uint8_t { X };
enum class C : ConstShort { X };
enum class D : size_t { X = 18446744073709551615 };
enum class E : int64_t { Min = -9223372036854775807 - 1, Big = big() };
enum class F : decltype(big()) { X };
template <typename T> struct Box {
    enum class K : T { A = 1, B };
};
int main() {
    std::println("{} {} {} {}", sizeof(A), sizeof(B), sizeof(C), sizeof(F));
    std::println("{} {} {}", size_t(D::X), int64_t(E::Min), int64_t(E::Big));
    std::println("{} {}", sizeof(Box<int8_t>::K), int64_t(Box<int64_t>::K::B));
    return 0;
}

//--- enum2-underlying-not-integer.cpp
#include <compare>
#include <cstdint>
#include <print>
#include <type_traits>
#include <utility>
struct S {};
enum class A { X };
enum class B : A { Y };
enum class C : S { Y };
enum class D : void { Y };
enum class E : double { Y };
enum class F : int32_t* { Y };
int main() {
    return 0;
}

//--- enum2-underlying-auto.cpp
#include <compare>
#include <cstdint>
#include <print>
#include <type_traits>
#include <utility>
enum class B : auto { Y };
int main() {
    return 0;
}

//--- enum2-underlying-bool.cpp
#include <compare>
#include <cstdint>
#include <print>
#include <type_traits>
#include <utility>
enum class B : bool { No, Yes };
int main() {
    return 0;
}

//--- enum2-underlying-char.cpp
#include <compare>
#include <cstdint>
#include <print>
#include <type_traits>
#include <utility>
enum class C : char { A, B };
int main() {
    return 0;
}

//--- enum2-character-codes.cpp
#include <compare>
#include <cstdint>
#include <print>
#include <type_traits>
#include <utility>
enum class Side : uint8_t { Buy = uint8_t('B'), Sell = uint8_t('S') };
int main() {
    std::println("{}", char(uint8_t(Side::Sell)));
    return 0;
}

//--- enum2-values.cpp
#include <compare>
#include <cstdint>
#include <print>
#include <type_traits>
#include <utility>
enum class E : int8_t { A, B, C = 10, D, F = -3, G, H, I, J = C, K };
int main() {
    std::println("{} {} {} {} {}", int8_t(E::A), int8_t(E::B), int8_t(E::D), int8_t(E::G), int8_t(E::I));
    std::println("{} {}", int8_t(E::K), E::J == E::C);
    return 0;
}

//--- enum2-point-of-declaration.cpp
#include <compare>
#include <cstdint>
#include <print>
#include <type_traits>
#include <utility>
constexpr int32_t x = 12;
enum class E { x = x, y = x + 1 };
enum class F { F = 4, G };
int main() {
    constexpr int32_t y = 20;
    enum class L { y = y, z = y + 1 };
    std::println("{} {} {}", int32_t(E::x), int32_t(E::y), int32_t(F::G));
    std::println("{} {}", int32_t(L::y), int32_t(L::z));
    return 0;
}

//--- enum2-converted-constant.cpp
#include <compare>
#include <cstdint>
#include <print>
#include <type_traits>
#include <utility>
struct W {
    int32_t v;
    constexpr operator int32_t() const { return v; }
};
struct Two {
    constexpr operator int32_t() const { return 1; }
    constexpr operator uint8_t() const { return 2; }
};
constexpr int32_t five = 5;
constexpr uint64_t big = 7;
enum class E : uint8_t { A = five, B = big, C = W{9}, D = int64_t(3), F = Two{} };
enum class G { A = W{300}, B };
int main() {
    std::println("{} {} {} {}", uint8_t(E::A), uint8_t(E::B), uint8_t(E::C), uint8_t(E::D));
    std::println("{} {}", uint8_t(E::F), int32_t(G::B));
    return 0;
}

//--- enum2-does-not-fit.cpp
#include <compare>
#include <cstdint>
#include <print>
#include <type_traits>
#include <utility>
struct W {
    int32_t v;
    constexpr operator int32_t() const { return v; }
};
constexpr int32_t n = 300;
enum class A : uint8_t { C = 256 };
enum class B : uint8_t { C = n };
enum class C : uint8_t { C = W{300} };
enum class D : uint8_t { C = -1 };
enum class E { C = 2147483647 + 1 };
int main() {
    return 0;
}

//--- enum2-wrong-value.cpp
#include <compare>
#include <cstdint>
#include <print>
#include <type_traits>
#include <utility>
enum class F { X };
struct W {
    constexpr operator F() const { return F::X; }
};
int32_t f() { return 1; }
enum class A { C = 1.0 };
enum class B { C = nullptr };
enum class C { C = F::X };
enum class D { C = W{} };
enum class E { C = f() };
enum class G { C = 1 / 0 };
int main() {
    return 0;
}

//--- enum2-bool-and-char-values.cpp
#include <compare>
#include <cstdint>
#include <print>
#include <type_traits>
#include <utility>
enum class E {
    C = true,
    D = 'a',
};
int main() {
    return 0;
}

//--- enum2-duplicate.cpp
#include <compare>
#include <cstdint>
#include <print>
#include <type_traits>
#include <utility>
enum class E { A, B, A };
int main() {
    return 0;
}

//--- enum3-opaque.cpp
#include <compare>
#include <cstdint>
#include <print>
#include <type_traits>
#include <utility>
enum class E : uint8_t;
int main() {
    return 0;
}

//--- enum3-no-order.cpp
#include <compare>
#include <cstdint>
#include <print>
#include <type_traits>
#include <utility>
E f(E e) { return e; }
enum class E : uint8_t { A = 3 };
int main() {
    std::println("{}", uint8_t(f(E::A)));
    return 0;
}

//--- enum4-redefined.cpp
#include <compare>
#include <cstdint>
#include <print>
#include <type_traits>
#include <utility>
enum class E { A };
enum class E { B };
int main() {
    return 0;
}

//--- enum4-out-of-class.cpp
#include <compare>
#include <cstdint>
#include <print>
#include <type_traits>
#include <utility>
struct S {
    enum class E : int32_t { X };
};
enum class S::F : int32_t { Y };
int main() {
    return 0;
}

//--- enum5-type-inside.cpp
#include <compare>
#include <cstdint>
#include <print>
#include <type_traits>
#include <utility>
enum class E : uint8_t { A = 1, B = decltype(A)(7), C = sizeof(A), D = int32_t(E::A) + 1 };
int main() {
    static_assert(std::is_same_v<decltype(E::A), E>);
    static_assert(sizeof(E::A) == 1);
    std::println("{} {} {}", uint8_t(E::B), uint8_t(E::C), uint8_t(E::D));
    return 0;
}

//--- enum5-arithmetic-inside.cpp
#include <compare>
#include <cstdint>
#include <print>
#include <type_traits>
#include <utility>
enum class E : int64_t { A = 1, B = A << 40, C = ~A, D = -A, F = (A | 2) * 3 };
int main() {
    std::println("{} {} {} {}", int64_t(E::B), int64_t(E::C), int64_t(E::D), int64_t(E::F));
    return 0;
}

//--- enum5-no-promotion.cpp
#include <compare>
#include <cstdint>
#include <print>
#include <type_traits>
#include <utility>
enum class E : uint8_t { A = 200, B = 100, C = (A + B) / 2 };
int main() {
    std::println("{}", uint8_t(E::C));
    return 0;
}

//--- enum5-one-too-many.cpp
#include <compare>
#include <cstdint>
#include <print>
#include <type_traits>
#include <utility>
enum class A : uint8_t { X = 255, Y };
enum class B { X = 2147483647, Y };
enum class C : uint64_t { X = 18446744073709551615, Y };
int main() {
    return 0;
}

//--- enum8-values.cpp
#include <compare>
#include <cstdint>
#include <print>
#include <type_traits>
#include <utility>
enum class E : uint8_t { A, B };
int main() {
    E e = E(200);
    E f = static_cast<E>(77);
    std::println("{} {} {}", uint8_t(e), uint8_t(f), e > f);
    return 0;
}

//--- enum10-no-conversion.cpp
#include <compare>
#include <cstdint>
#include <print>
#include <type_traits>
#include <utility>
enum class E { A };
int main() {
    int32_t x = E::A;
    E y = 0;
    if (E::A) {
        return 1;
    }
    bool b = E::A == 0;
    return int32_t(E::A + 1);
}

//--- enum10-list.cpp
#include <compare>
#include <cstdint>
#include <print>
#include <type_traits>
#include <utility>
enum class E { A };
int main() {
    E x{0};
    return int32_t(x);
}

//--- enum10-explicit.cpp
#include <compare>
#include <cstdint>
#include <print>
#include <type_traits>
#include <utility>
enum class E : int8_t { A = -1, B = 1 };
enum class F : uint8_t { X, Y };
int main() {
    std::println("{} {} {}", int64_t(E::A), uint32_t(E::A), uint8_t(E::A));
    std::println("{}", F(int8_t(E::B)) == F::Y);
    return 0;
}

//--- enum10-explicit-other.cpp
#include <compare>
#include <cstdint>
#include <print>
#include <type_traits>
#include <utility>
enum class E { A, B };
enum class F { X, Y };
int main() {
    F f = static_cast<F>(E::B);
    bool b = bool(E::B);
    double d = double(E::B);
    E e = static_cast<E>(1.9);
    return 0;
}

//--- enum10-comparisons.cpp
#include <compare>
#include <cstdint>
#include <print>
#include <type_traits>
#include <utility>
enum class E : int8_t { A = -1, B = 1 };
int main() {
    std::println("{} {} {}", E::A < E::B, E::A == E::A, E::A >= E::B);
    std::println("{}", (E::A <=> E::B) == std::strong_ordering::less);
    return 0;
}

//--- enum10-overloads.cpp
#include <compare>
#include <cstdint>
#include <print>
#include <type_traits>
#include <utility>
enum class E : uint8_t { A = 1 };
void f(E e) { std::println("E"); }
void f(uint8_t e) { std::println("uint8_t"); }
void f(int32_t e) { std::println("int32_t"); }
int main() {
    f(E::A);
    f(uint8_t(E::A));
    f(1);
    return 0;
}

//--- enum10-names-are-values.cpp
#include <compare>
#include <cstdint>
#include <print>
#include <type_traits>
#include <utility>
enum class E { A, B };
int main() {
    const E& r = E::B;
    E e = E::A;
    E& s = e;
    s = E::B;
    std::println("{} {}", int32_t(r), int32_t(e));
    return 0;
}

//--- enum10-names-are-not-objects.cpp
#include <compare>
#include <cstdint>
#include <print>
#include <type_traits>
#include <utility>
enum class E { A, B };
int main() {
    const E* p = &E::A;
    E::A = E::B;
    return 0;
}

//--- enum11-scope.cpp
#include <compare>
#include <cstdint>
#include <print>
#include <type_traits>
#include <utility>
struct X {
    enum class Direction { Left = 1, Right = 2 };
    int32_t f(int32_t i) const { return i == int32_t(Direction::Left) ? 0 : 1; }
};
struct Y : X {
    Direction d = Direction::Right;
};
int main() {
    Y y{};
    X::Direction d = X::Direction::Left;
    std::println("{} {} {}", y.f(1), int32_t(d), int32_t(Y::Direction::Right));
    return 0;
}

//--- enum11-scope-errors.cpp
#include <compare>
#include <cstdint>
#include <print>
#include <type_traits>
#include <utility>
enum class E { A };
struct X {
    enum class D { Left };
};
class C {
    enum class K { A };
public:
    K get() const { return K::A; }
};
int main() {
    int32_t a = int32_t(A);
    E b = E::B;
    X x{};
    auto d = x.D::Left;
    C c{};
    auto k = c.get();
    C::K j = k;
    return 0;
}

//--- enum11-hidden-by-variable.cpp
#include <compare>
#include <cstdint>
#include <print>
#include <type_traits>
#include <utility>
enum class Color { Red = 4 };
int main() {
    Color Color = Color::Red;
    enum class E { A, B = 4 };
    {
        int32_t E = 3;
        std::println("{} {}", E + int32_t(E::B), int32_t(Color));
        auto f = [=] { return E + int32_t(E::B); };
        std::println("{}", f());
    }
    return 0;
}

//--- enum11-local-in-lambda.cpp
#include <compare>
#include <cstdint>
#include <print>
#include <type_traits>
#include <utility>
enum class E { A = 1 };
template <typename T> int32_t each() {
    enum class E { A = int32_t(sizeof(T)), B };
    auto f = [] { return int32_t(E::B); };
    return f();
}
int main() {
    enum class E { A = 2, B = 5 };
    using Wide = int64_t;
    auto f = [] { return int32_t(E::A); };
    auto g = [](auto x, E e) -> E {
        Wide w = x;
        return w == 3 ? e : E::A;
    };
    auto h = [] {
        enum class E { A = 7 };
        auto inner = [] { return int32_t(E::A); };
        return inner();
    };
    std::println("{} {} {}", f(), int32_t(g(3, E::B)), h());
    {
        enum class E { A = 3 };
        auto k = [] { return int32_t(E::A); };
        std::println("{} {} {}", k(), each<int8_t>(), each<int64_t>());
    }
    return 0;
}

//--- enum11-template-parameter-name.cpp
#include <compare>
#include <cstdint>
#include <print>
#include <type_traits>
#include <utility>
template <typename T> int32_t f() {
    enum class T { A };
    return 0;
}
template <typename T> struct S {
    enum class T { A };
};
template <typename T> int32_t g() {
    using T = int32_t;
    return 0;
}
int main() {
    return 0;
}

//--- enum11-template-argument.cpp
#include <compare>
#include <cstdint>
#include <print>
#include <type_traits>
#include <utility>
enum class E { A, B };
template <E V> int32_t f() { return int32_t(V) + 10; }
template <typename T, T V> int32_t g() { return int32_t(V) + 20; }
template <typename T> int32_t names() { return int32_t(T::B); }
int main() {
    std::println("{} {} {}", f<E::B>(), g<E, E::A>(), names<E>());
    return 0;
}

//--- udecl1-function.cpp
#include <compare>
#include <cstdint>
#include <print>
#include <type_traits>
#include <utility>
enum class Fruit { Orange, Apple = 5 };
using F = Fruit;
struct T {
    enum class K { X = 8 };
    using G = Fruit;
};
int main() {
    using enum Fruit;
    using enum Fruit;
    Fruit f = Apple;
    {
        using enum T::K;
        using enum F;
        std::println("{} {}", int32_t(X), f == Orange);
    }
    {
        using enum T::G;
        std::println("{}", int32_t(Apple));
    }
    return 0;
}

//--- udecl1-not-an-enum.cpp
#include <compare>
#include <cstdint>
#include <print>
#include <type_traits>
#include <utility>
struct P {};
class C {
    enum class K { A };
};
int main() {
    using enum P;
    using enum C::K;
    return 0;
}

//--- udecl1-keyword.cpp
#include <compare>
#include <cstdint>
#include <print>
#include <type_traits>
#include <utility>
enum class Fruit { Orange };
int main() {
    using enum class Fruit;
    return 0;
}

//--- udecl1-dependent.cpp
#include <compare>
#include <cstdint>
#include <print>
#include <type_traits>
#include <utility>
enum class Fruit { Orange, Apple = 5 };
template <typename T> int32_t f() {
    using enum T;
    return int32_t(Apple);
}
int main() {
    std::println("{}", f<Fruit>());
    return 0;
}

//--- udecl2-hides.cpp
#include <compare>
#include <cstdint>
#include <print>
#include <type_traits>
#include <utility>
int32_t Apple() { return 3; }
enum class Fruit { Orange, Apple = 5 };
struct S {
    int32_t Apple = 2;
    int32_t f() const {
        using enum Fruit;
        return int32_t(Apple) + this->Apple;
    }
};
int main() {
    int32_t Orange = 9;
    {
        using enum Fruit;
        std::println("{} {} {}", int32_t(Apple), int32_t(Orange), ::Apple());
    }
    S s{};
    std::println("{} {} {}", Apple(), Orange, s.f());
    return 0;
}

//--- udecl2-conflicts.cpp
#include <compare>
#include <cstdint>
#include <print>
#include <type_traits>
#include <utility>
enum class Fruit { Orange, Apple };
enum class Color { Red, Orange };
int32_t f(int32_t Apple) {
    using enum Fruit;
    return Apple;
}
int main() {
    using enum Fruit;
    using enum Color;
    return 0;
}

//--- udecl2-after-use.cpp
#include <compare>
#include <cstdint>
#include <print>
#include <type_traits>
#include <utility>
enum class Fruit { Orange, Apple = 5 };
int main() {
    Fruit f = Apple;
    using enum Fruit;
    return 0;
}

//--- udecl2-switch.cpp
#include <compare>
#include <cstdint>
#include <print>
#include <type_traits>
#include <utility>
enum class Fruit { Orange, Apple = 5 };
int32_t f(Fruit x) {
    switch (x) {
        using enum Fruit;
    case Orange: {
        auto other = [] { return Apple; };
        return int32_t(other());
    }
    case Apple: return 2;
    }
    return 3;
}
int main() {
    std::println("{} {}", f(Fruit::Orange), f(Fruit::Apple));
    return 0;
}

//--- udecl2-lambda.cpp
#include <compare>
#include <cstdint>
#include <print>
#include <type_traits>
#include <utility>
enum class Fruit { Orange, Apple = 5 };
template <typename T> int32_t h() {
    using enum Fruit;
    auto f = [](T x) { return int32_t(Apple) + int32_t(x); };
    return f(T(1));
}
int main() {
    using enum Fruit;
    auto f = [] {
        auto g = [] { return Apple; };
        return g();
    };
    auto same = [](auto x) { return x == Apple; };
    auto other = [k = Apple](Fruit x) -> decltype(Apple) { return x == k ? Orange : Apple; };
    std::println("{} {} {} {}", int32_t(f()), same(Apple), int32_t(other(Apple)), h<int64_t>());
    auto mine = [Apple = 9] { return Apple; };
    auto theirs = [Apple = 9](auto x) { return Apple + x; };
    std::println("{} {}", mine(), theirs(1));
    {
        int32_t Apple = 3;
        constexpr int32_t Orange = 1;
        auto copy = [=] { return Apple + Orange; };
        std::println("{}", copy());
    }
    return 0;
}

//--- udecl2-lambda-variable-between.cpp
#include <compare>
#include <cstdint>
#include <print>
#include <type_traits>
#include <utility>
enum class Fruit { Orange, Apple = 5 };
int main() {
    using enum Fruit;
    {
        int32_t Apple = 1;
        auto f = [] { return Apple; };
        return 0;
    }
}

//--- udecl3-class.cpp
#include <compare>
#include <cstdint>
#include <print>
#include <type_traits>
#include <utility>
enum class Fruit { Orange, Apple = 5 };
struct S {
    using enum Fruit;
    Fruit f = Fruit::Apple;
};
int main() {
    return 0;
}

//--- udecl3-namespace.cpp
#include <compare>
#include <cstdint>
#include <print>
#include <type_traits>
#include <utility>
enum class Fruit { Orange, Apple = 5 };
using enum Fruit;
int main() {
    return 0;
}

//--- udecl-one-name.cpp
#include <compare>
#include <cstdint>
#include <print>
#include <type_traits>
#include <utility>
enum class Fruit { Orange, Apple = 5 };
struct S {
    using Fruit::Apple;
};
int main() {
    using Fruit::Apple;
    return 0;
}
