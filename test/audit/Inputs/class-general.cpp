// The C++ twins of test/audit/class-general.kn, for utils/audit.py --cxx.

//--- pre1-objects.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t a = 1; };
struct B : A { int32_t b = 2; };
struct Empty {};
class Closed {};
int main() {
    B b{};
    Empty e;
    Closed c{};
    std::println("{} {} {} {}", b.a, b.b, sizeof(e), sizeof(c));
    return 0;
}

//--- pre2-name-inside-itself.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct Node {
    Node* next = nullptr;
    int32_t v = 1;
    Node* self() { return this; }
    static Node make(int32_t v) { return Node{nullptr, v}; }
    int32_t twice(const Node& n = Node{nullptr, 4}) const { return n.v * 2; }
};
int main() {
    Node n = Node::make(3);
    std::println("{} {} {}", n.self() == &n, n.v, n.twice());
    return 0;
}

//--- pre2-injected-name-qualified.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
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
struct B : A { int32_t v = 2; };
int main() {
    B b{};
    B::A a{};
    std::println("{}", a.v);
    return 0;
}

//--- pre2-injected-name-of-a-base.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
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
struct B : A {
    A make() { return A{5}; }
};
int main() {
    std::println("{}", B{}.make().v);
    return 0;
}

//--- pre2-class-twice.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t a = 0; };
struct A { int32_t b = 0; };
int main() { return 0; }

//--- pre3-nested-defined-outside.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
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
    struct B;
    B* p = nullptr;
};
struct A::B { int32_t v = 3; };
int main() {
    A::B b{};
    A a{&b};
    std::println("{}", a.p->v);
    return 0;
}

//--- pre3-nested-defined-outside-not-declared.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v = 0; };
struct A::B { int32_t v = 3; };
int main() { return 0; }

//--- pre4-final.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A final { int32_t v = 1; };
struct B : A {};
int main() { return 0; }

//--- pre4-final-is-a-name.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct final { int32_t v = 1; };
struct Use { int32_t override = 2; };
int main() {
    struct final f{};
    int32_t override = 3;
    int32_t final = 4;
    std::println("{} {} {} {}", f.v, Use{}.override, override, final);
    return 0;
}

//--- pre4-final-virtual.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct Shape { virtual int32_t sides() const { return 0; } virtual ~Shape() {} };
struct Square final : Shape { int32_t sides() const override { return 4; } };
int main() {
    Square s{};
    const Shape& r = s;
    std::println("{}", r.sides());
    return 0;
}

//--- pre4-final-twice.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A final final { int32_t v = 1; };
int main() { return 0; }

//--- pre4-final-union.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
union U final { int32_t a; float b; };
int main() {
    U u{.a = 3};
    std::println("{}", u.a);
    return 0;
}

//--- pre-semicolon.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v = 1; }
int main() { return 0; }

//--- pre-object-after-the-class.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v = 1; } a;
int main() { return a.v - 1; }

//--- pre-class-key-must-match.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct S { int32_t v = 1; };
int main() {
    class S a{};
    union S b{};
    return a.v - 1;
}

//--- pre-no-name.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct { int32_t v = 1; };
int main() { return 0; }

//--- prop1-trivially-copyable.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct Plain { int32_t a; double b; };
struct WithDtor { ~WithDtor() {} };
struct Copies { Copies() {} Copies(const Copies& o) {} };
struct Defaulted { Defaulted() = default; Defaulted(const Defaulted&) = default; Defaulted& operator=(const Defaulted&) = default; int32_t v = 0; };
struct MoveOnly { MoveOnly() {} MoveOnly(const MoveOnly&) = delete; MoveOnly(MoveOnly&&) = default; };
struct Ctor { Ctor(int32_t v) : v{v} {} int32_t v; };
struct Virtual { virtual void f() {} virtual ~Virtual() = default; };
struct Base : Plain { int32_t c; };
struct Member { WithDtor d; };
struct Holds { Copies c; };
struct Ptr { int32_t* p; const int32_t c = 1; };
int main() {
    std::println("{} {} {} {}", std::is_trivially_copyable_v<Plain>, std::is_trivially_copyable_v<WithDtor>, std::is_trivially_copyable_v<Copies>, std::is_trivially_copyable_v<Defaulted>);
    std::println("{} {} {} {}", std::is_trivially_copyable_v<MoveOnly>, std::is_trivially_copyable_v<Ctor>, std::is_trivially_copyable_v<Virtual>, std::is_trivially_copyable_v<Base>);
    std::println("{} {} {}", std::is_trivially_copyable_v<Member>, std::is_trivially_copyable_v<Holds>, std::is_trivially_copyable_v<Ptr>);
    return 0;
}

//--- prop1-nothing-to-copy-with.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct None { None() {} None(const None&) = delete; None& operator=(const None&) = delete; };
struct Assigns { Assigns() {} Assigns(const Assigns&) = delete; Assigns& operator=(const Assigns&) = default; };
union UPlain { int32_t a; float b; };
int main() {
    std::println("{} {} {}", std::is_trivially_copyable_v<None>, std::is_trivially_copyable_v<Assigns>, std::is_trivially_copyable_v<UPlain>);
    return 0;
}

//--- prop3-standard-layout.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct Plain { int32_t a; double b; };
int main() {
    std::println("{} {}", std::is_standard_layout_v<Plain>, std::is_trivial_v<Plain>);
    return 0;
}

//--- prop3-first-member.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct Point { int32_t x = 1; int32_t y = 2; };
struct Derived : Point {};
int main() {
    Point p{};
    Derived d{};
    void* a = &p;
    void* b = &p.x;
    void* c = &d;
    void* e = &d.x;
    std::println("{} {}", a == b, c == e);
    return 0;
}

//--- name1-distinct-types.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct X { int32_t a = 0; };
struct Y { int32_t a = 0; };
int32_t f(X) { return 1; }
int32_t f(Y) { return 2; }
int main() {
    std::println("{} {}", f(X{}), f(Y{}));
    return 0;
}

//--- name1-distinct-types-wrong.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct X { int32_t a = 0; };
struct Y { int32_t a = 0; };
int main() {
    X x{};
    Y y{};
    x = y;
    x = 1;
    return 0;
}

//--- name2-hidden-by-a-function.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct stat { int32_t v = 3; };
int32_t stat(struct stat* p) { return p->v; }
int main() {
    struct stat s{};
    return stat(&s) - 3;
}

//--- name2-hidden-by-a-local.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct Point { int32_t v = 3; };
int main() {
    int32_t Point = 5;
    struct Point p{};
    std::println("{} {}", Point, p.v);
    return 0;
}

//--- name2-forward.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct B;
struct A { B* b = nullptr; int32_t f(B& x); };
struct B { A* a = nullptr; int32_t v = 6; };
int32_t A::f(B& x) { return x.v; }
int main() {
    B b{};
    std::println("{}", A{}.f(b));
    return 0;
}

//--- name2-only-declared.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct Handle;
int32_t f(Handle* h) { return h == nullptr ? 1 : 0; }
int main() {
    std::println("{}", f(nullptr));
    return 0;
}

//--- name3-elaborated-declares.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { struct Later* p = nullptr; };
int main() { return A{}.p == nullptr ? 0 : 1; }

//--- name5-alias-of-a-class.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v = 1; int32_t get(); };
using Short = A;
int32_t Short::get() { return v; }
int main() {
    Short a{};
    A& b = a;
    std::println("{} {}", b.get(), std::is_same_v<Short, A>);
    return 0;
}

//--- name5-alias-as-the-name.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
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
using Short = A;
struct Short { int32_t w = 1; };
int main() { return 0; }

//--- mem1-kinds-of-members.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct All {
    int32_t data = 1;
    static constexpr int32_t shared = 2;
    enum class Kind { A, B };
    struct Inner { int32_t v = 3; };
    using Number = int64_t;
    static_assert(shared == 2, "two");
    int32_t f() const { return data; }
    template <typename T> T g(T x) const { return x; }
    friend int32_t outside(const All& a) { return a.data + 10; }
};
int main() {
    All a{};
    All::Inner i{};
    All::Number n = 4;
    std::println("{} {} {} {} {} {} {}", a.f(), All::shared, i.v, n, a.g(5), outside(a), All::Kind::B == All::Kind::A);
    return 0;
}

//--- mem1-plain-enum-member.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { enum { Small = 1, Big = 100 }; int32_t v = Small; };
int main() { return A::Big - 100; }

//--- mem3-data-member-twice.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v = 0; int32_t v = 1; };
int main() { return 0; }

//--- mem3-data-and-function.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v = 0; int32_t v() { return 1; } };
int main() { return 0; }

//--- mem3-function-twice.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t f(); int32_t f(); };
int32_t A::f() { return 1; }
int main() { return 0; }

//--- mem3-function-differs-in-return.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t f() { return 1; } double f() { return 1; } };
int main() { return 0; }

//--- mem3-type-and-data.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { struct T { int32_t v = 0; }; int32_t T = 0; };
int main() { return 0; }

//--- mem3-type-twice.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { struct T { int32_t v = 0; }; struct T { int32_t w = 0; }; };
int main() { return 0; }

//--- mem3-same-alias-twice.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { using T = int32_t; using T = int32_t; };
int main() { return 0; }

//--- mem3-friend-is-no-member.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v = 1; friend int32_t f(const A& a) { return a.v; } };
int main() { A a{}; return a.f(a); }

//--- mem6-complete-class-contexts.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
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
    int32_t f(int32_t n = later()) { return n + last; }
    int32_t first = later() + 1;
    static int32_t later() { return 40; }
    int32_t last = 2;
    int32_t size() { return int32_t(sizeof(A)); }
};
int main() {
    A a{};
    std::println("{} {} {}", a.f(), a.first, a.size());
    return 0;
}

//--- mem6-incomplete-in-declarations.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v = 0; std::array<int32_t, sizeof(A)> data{}; };
int main() { return 0; }

//--- mem6-incomplete-in-static-assert.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v = 0; static_assert(sizeof(A) == 4, "size"); };
int main() { return 0; }

//--- mem6-nested-class-in-context.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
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
    struct In { int32_t f() { A a{}; return a.v; } };
    int32_t v = 8;
};
int main() { std::println("{}", A::In{}.f()); return 0; }

//--- mem8-initializers.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t a = 1; int32_t b{2}; std::vector<int32_t> c = {1, 2, 3}; std::string d = "text"; };
int main() {
    A a{};
    std::println("{} {} {} {}", a.a, a.b, a.c.size(), a.d);
    return 0;
}

//--- mem8-initializer-in-parentheses.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t a(1); };
int main() { return 0; }

//--- mem8-auto-member.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { auto v = 1; };
int main() { return 0; }

//--- mem8-static-auto-member.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { static constexpr auto v = 7; };
int main() { std::println("{}", A::v); return 0; }

//--- mem9-extern.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { extern int32_t v; };
int main() { return 0; }

//--- mem9-thread-local.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { thread_local int32_t v = 0; };
int main() { return 0; }

//--- mem10-mutable.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { mutable int32_t n = 0; int32_t next() const { return ++n; } };
int main() {
    const A a{};
    a.next();
    std::println("{}", a.next());
    return 0;
}

//--- mem10-mutable-reference.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { mutable int32_t& r; };
int main() { return 0; }

//--- mem10-mutable-pointer-to-const.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { mutable const int32_t* p = nullptr; void set(const int32_t* q) const { p = q; } };
int main() {
    const A a{};
    int32_t v = 4;
    a.set(&v);
    std::println("{}", *a.p);
    return 0;
}

//--- mem12-virtual-specifiers.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { virtual int32_t f() { return 1; } virtual int32_t g() { return 1; } virtual ~A() = default; };
struct B : A { int32_t f() override final { return 2; } int32_t g() final { return 3; } };
int main() {
    B b{};
    A& a = b;
    std::println("{} {}", a.f(), a.g());
    return 0;
}

//--- mem12-override-without-virtual.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t f() override { return 1; } int32_t g() final { return 1; } };
int main() { return 0; }

//--- mem12-specifier-twice.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { virtual void f() {} virtual ~A() = default; };
struct B : A { void f() override override {} };
int main() { return 0; }

//--- mem12-specifier-outside.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { virtual void f() {} virtual ~A() = default; };
struct B : A { void f() override; };
void B::f() override {}
int main() { return 0; }

//--- mem13-pure-not-virtual.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { void f() = 0; };
int main() { return 0; }

//--- mem13-pure-other-number.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { virtual void f() = 1; virtual ~A() = default; };
int main() { return 0; }

//--- mem13-pure-with-a-body.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { virtual void f() = 0 {} virtual ~A() = default; };
int main() { return 0; }

//--- mem15-contains-itself.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { A a; };
struct B { std::array<B, 2> b; };
int main() { return 0; }

//--- mem15-contains-itself-by-way-of-another.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct B;
struct A { B b; };
struct B { A a; };
int main() { return 0; }

//--- mem15-vector-of-itself.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct Tree { int32_t v = 0; std::vector<Tree> kids{}; };
int32_t sum(const Tree& t) { int32_t n = t.v; for (const Tree& k : t.kids) n += sum(k); return n; }
int main() {
    Tree t{1, std::vector<Tree>{{Tree{2}, Tree{3}}}};
    std::println("{}", sum(t));
    return 0;
}

//--- mem15-abstract-member.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { virtual void f() = 0; virtual ~A() = default; };
struct B { A a; };
int main() { return 0; }

//--- mem15-void-member.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { void v; };
int main() { return 0; }

//--- mem15-function-type-member.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { using F = int32_t(int32_t); F* p = nullptr; F f; };
int32_t A::f(int32_t x) { return x; }
int main() { return A{}.f(0); }

//--- mem19-order-of-addresses.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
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
    int32_t a = 0;
private:
    int8_t b = 0;
public:
    int64_t c = 0;
    int8_t d = 0;
    bool ordered() { return static_cast<void*>(&a) < static_cast<void*>(&b) && static_cast<void*>(&b) < static_cast<void*>(&c) && static_cast<void*>(&c) < static_cast<void*>(&d); }
};
int main() { std::println("{} {}", A{}.ordered(), sizeof(A)); return 0; }

//--- mem20-named-as-the-class.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { static constexpr int32_t A = 1; };
struct B { int32_t B() { return 1; } };
struct C { using C = int32_t; };
struct D { enum class D { X }; };
struct E { struct E { int32_t v = 0; }; };
int main() { return 0; }

//--- mem21-data-named-as-the-class.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t A = 1; A() {} };
int main() { return 0; }

//--- mem21-data-named-as-the-class-no-constructor.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t A = 1; };
int main() { std::println("{}", (A{}).A); return 0; }

//--- mem26-common-initial-sequence.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct X { int32_t kind = 0; float x = 0.0f; };
struct Y { int32_t kind = 0; int32_t y = 0; };
union U { X x; Y y; };
int main() {
    U u{.y = Y{2, 3}};
    std::println("{}", u.x.kind);
    return 0;
}

//--- mem-requires-on-a-plain-member.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t f() requires true { return 1; } };
int main() { return 0; }

//--- mem-requires-in-a-template.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template <typename T> struct A {
    int32_t f() requires (sizeof(T) == 4) { return 4; }
    int32_t f() requires (sizeof(T) == 8) { return 8; }
};
int main() { std::println("{} {}", A<int32_t>{}.f(), A<int64_t>{}.f()); return 0; }

//--- mem-extra-semicolons.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { ; int32_t v = 1;; int32_t f() { return v; }; };
int main() { return A{}.f() - 1; }

//--- mem-names-nothing.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t; const; };
int main() { return 0; }

//--- mem-several-in-one.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t a = 1, b = 2; };
int main() { return 0; }

//--- mem-access-label-without-colon.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { public int32_t a = 1; };
int main() { return 0; }

//--- mem-access-label-alone.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { public: private: public: int32_t a = 1; protected: };
int main() { return A{}.a - 1; }

//--- mfct1-defined-outside.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
class Counter {
    int32_t n = 0;
public:
    Counter() = default;
    Counter(int32_t n);
    ~Counter();
    int32_t get() const;
    Counter& add(int32_t k);
    static int32_t zero();
    int32_t operator()(int32_t x) const;
};
Counter::Counter(int32_t n) : n{n} {}
Counter::~Counter() { std::println("gone {}", n); }
int32_t Counter::get() const { return n; }
Counter& Counter::add(int32_t k) { n += k; return *this; }
int32_t Counter::zero() { return 0; }
int32_t Counter::operator()(int32_t x) const { return x * n; }
int main() {
    Counter c{3};
    std::println("{} {} {}", c.add(4).get(), Counter::zero(), c(2));
    return 0;
}

//--- mfct1-not-declared-in-the-class.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v = 0; int32_t f(); };
int32_t A::g() { return 1; }
int32_t A::f(int32_t x) { return x; }
int32_t A::f() const { return 1; }
double A::f() { return 1; }
int main() { return 0; }

//--- mfct1-defined-twice.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t f() { return 1; } int32_t g(); };
int32_t A::f() { return 2; }
int32_t A::g() { return 3; }
int32_t A::g() { return 4; }
int main() { return 0; }

//--- mfct1-declared-again-outside.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t f(); };
int32_t A::f();
int32_t A::f() { return 1; }
int main() { return 0; }

//--- mfct1-never-defined.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t f(); };
int main() { return A{}.f(); }

//--- mfct1-never-defined-not-used.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t f(); int32_t v = 2; };
int main() { std::println("{}", A{}.v); return 0; }

//--- mfct2-inline.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { inline int32_t f() { return 1; } int32_t g(); };
inline int32_t A::g() { return 2; }
int main() { return A{}.f() - 1; }

//--- mfct3-static-local-shared.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t next() { static int32_t n = 0; return ++n; } };
int main() {
    A a{};
    A b{};
    a.next();
    std::println("{} {}", b.next(), A{}.next());
    return 0;
}

//--- mfct4-declared-by-an-alias.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
using F = int32_t();
struct A { F f; };
int32_t A::f() { return 4; }
int main() { std::println("{}", A{}.f()); return 0; }

//--- mfct5-names-in-the-signature.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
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
    using Num = int64_t;
    enum class Kind { X, Y };
    static constexpr size_t size = 3;
    Num f(Num a, Kind k);
    std::array<int32_t, size> g(std::array<int32_t, size> a);
};
auto A::f(Num a, Kind k) -> Num { return k == Kind::Y ? a : 0; }
std::array<int32_t, A::size> A::g(std::array<int32_t, size> a) { return a; }
int main() {
    A a{};
    std::println("{} {}", a.f(9, A::Kind::Y), a.g(std::array<int32_t, 3>{1, 2, 3})[2]);
    return 0;
}

//--- mfct5-return-type-in-front.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { using Num = int64_t; Num f(); };
Num A::f() { return 1; }
int main() { return 0; }

//--- mfct-example-1.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct X {
    using T = int32_t;
    static int32_t count() { return 1; }
    void f(T);
};
void X::f(T t) { std::println("{}", t + count()); }
int main() { X{}.f(1); return 0; }

//--- mfct-outside-uses-private.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
class A { int32_t v = 3; struct In { int32_t w = 4; }; In in(); public: int32_t f(); };
A::In A::in() { return In{}; }
int32_t A::f() { return v + in().w; }
int main() { std::println("{}", A{}.f()); return 0; }

//--- mfct-default-argument-outside.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t f(int32_t a, int32_t b); };
int32_t A::f(int32_t a, int32_t b = 5) { return a + b; }
int main() { std::println("{}", A{}.f(1)); return 0; }

//--- mfct-default-argument-in-both.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t f(int32_t a = 1); };
int32_t A::f(int32_t a = 1) { return a; }
int main() { return 0; }

//--- mfct-specifiers-outside.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { static int32_t f(); virtual int32_t g(); virtual ~A() = default; A(int32_t v); };
static int32_t A::f() { return 1; }
virtual int32_t A::g() { return 1; }
int main() { return 0; }

//--- mfct-friend-outside.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { friend int32_t f(A a) { return 1; } };
int32_t A::f(A a) { return 2; }
int main() { return 0; }

//--- mfct-member-of-an-enum.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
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
int32_t E::f() { return 1; }
int main() { return 0; }

//--- mfct-member-of-nothing.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
int32_t Nothing::f() { return 1; }
int main() { return 0; }

//--- nonstatic1-on-a-derived-object.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v = 1; int32_t f() { return v; } };
struct B : A { int32_t w = 2; };
int main() { B b{}; b.v = 7; std::println("{} {}", b.f(), b.A::f()); return 0; }

//--- nonstatic1-on-another-class.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t f() { return 1; } };
struct B { int32_t v = 0; };
int main() { B b{}; return b.A::f(); }

//--- nonstatic2-names-are-members-of-this.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct Tree {
    std::string word = "w";
    int32_t count = 0;
    Tree* left = nullptr;
    void set(std::string_view w, Tree* l) { word = w; count = this->count + 1; left = l; }
    static int32_t twice(int32_t x) { return x * 2; }
    int32_t f() { return twice(count) + g(); }
    int32_t g() { return (*this).count; }
};
int main() {
    Tree a{};
    Tree b{};
    a.set("x", &b);
    b.set("y", nullptr);
    std::println("{} {} {} {}", a.word, a.left->word, a.f(), a.left->left == nullptr);
    return 0;
}

//--- nonstatic2-shadowed-by-a-parameter.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v = 1; int32_t f(int32_t v) { return v * 10 + this->v + A::v; } };
int main() { std::println("{}", A{}.f(2)); return 0; }

//--- nonstatic3-const.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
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
    int32_t v = 1;
    int32_t f() { return 1; }
    int32_t f() const { return 2; }
    int32_t only() const { return v; }
};
int main() {
    A a{};
    const A c{};
    const A& r = a;
    A* p = &a;
    const A* q = &a;
    std::println("{} {} {} {} {} {}", a.f(), c.f(), r.f(), p->f(), q->f(), a.only());
    return 0;
}

//--- nonstatic3-const-wrong.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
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
    int32_t v = 1;
    int32_t set() { v = 2; return v; }
    int32_t f() const { v = 3; return v; }
    int32_t g() const { return set(); }
    int32_t* h() const { return &v; }
};
int main() {
    const A c{};
    c.set();
    c.v = 3;
    return 0;
}

//--- nonstatic3-volatile.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t f() volatile { return 1; } };
int main() { return 0; }

//--- nonstatic3-ref-qualifiers.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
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
    int32_t f() & { return 1; }
    int32_t f() const& { return 2; }
    int32_t f() && { return 3; }
};
int main() {
    A a{};
    const A c{};
    std::println("{} {} {} {}", a.f(), c.f(), A{}.f(), std::move(a).f());
    return 0;
}

//--- nonstatic3-ref-qualifier-on-some.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t f() { return 1; } int32_t f() && { return 3; } };
int main() { return 0; }

//--- nonstatic-const-in-the-middle.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t const f() { return 1; } const int32_t g() { return 1; } };
int main() { return A{}.f() - A{}.g(); }

//--- nonstatic-through-null.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v = 0; static int32_t f() { return 1; } };
int main() { A* p = nullptr; return p->f() - 1; }

//--- nonstatic-explicit-object.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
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
    int32_t v = 1;
    int32_t f(this A& self, int32_t k) { return self.v + k; }
    template <typename Self> int32_t g(this Self&& self) { return self.v * 2; }
};
struct B : A { int32_t v = 5; };
int main() { A a{}; B b{}; std::println("{} {} {}", a.f(3), b.g(), b.f(1)); return 0; }

//--- nonstatic-explicit-object-wrong.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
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
    int32_t v = 1;
    int32_t f(this A& self) { return v; }
    int32_t g(this A& self) const { return 1; }
    static int32_t h(this A& self) { return 1; }
    int32_t i(this A& self) { return this->v; }
};
int main() { return 0; }

//--- nonstatic-call-without-object.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t f() { return 1; } };
int main() { return A::f(); }

//--- pre1-base-is-itself.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A : A { int32_t v = 1; };
int main() { return 0; }

//--- pre1-bases-in-a-circle.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A : B { };
struct B : A { };
int main() { return 0; }

//--- pre4-nested-final.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { struct In final { int32_t v = 2; }; In i{}; };
struct B : A::In {};
int main() { return 0; }

//--- pre4-final-in-a-template.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template <typename T> struct Box final { T v; };
struct B : Box<int32_t> {};
int main() { return 0; }

//--- pre2-injected-name-of-a-template.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template <typename T> struct Box {
    T v;
    Box with(T x) const { return Box{x}; }
    Box<double> wide() const { return Box<double>{double(v)}; }
    static bool same(const Box& a, const Box<T>& b) { return a.v == b.v; }
};
int main() {
    Box<int32_t> b{1};
    std::println("{} {} {}", b.with(4).v, b.wide().v, Box<int32_t>::same(b, b));
    return 0;
}

//--- prop1-more-kinds.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
class Hidden { Hidden(const Hidden&) = default; public: Hidden() {} };
struct Ref { int32_t& r; };
struct VBase { int32_t v = 0; };
struct Virt : virtual VBase {};
struct NoneAtAll { NoneAtAll() {} NoneAtAll(const NoneAtAll&) = delete; NoneAtAll& operator=(const NoneAtAll&) = delete; };
struct AssignOnly { AssignOnly() {} AssignOnly(const AssignOnly&) = delete; AssignOnly& operator=(const AssignOnly&) = default; };
struct OwnAssign { OwnAssign& operator=(const OwnAssign& o) { return *this; } };
struct HasConst { const int32_t c = 0; };
struct Holds { std::string s; };
enum class E { X };
int main() {
    auto lam = [k = 1](int32_t x) { return x + k; };
    std::println("{} {} {}", std::is_trivially_copyable_v<Hidden>, std::is_trivially_copyable_v<Ref>, std::is_trivially_copyable_v<Virt>);
    std::println("{} {} {}", std::is_trivially_copyable_v<NoneAtAll>, std::is_trivially_copyable_v<AssignOnly>, std::is_trivially_copyable_v<OwnAssign>);
    std::println("{} {} {} {}", std::is_trivially_copyable_v<HasConst>, std::is_trivially_copyable_v<Holds>, std::is_trivially_copyable_v<E>, std::is_trivially_copyable_v<const int32_t>);
    std::println("{} {} {} {}", std::is_trivially_copyable_v<decltype(lam)>, std::is_trivially_copyable_v<int32_t*>, std::is_trivially_copyable_v<int32_t&>, std::is_trivially_copyable_v<std::array<int32_t, 3>>);
    return 0;
}

//--- prop1-private-destructor.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
class A { ~A() = default; public: int32_t v = 0; };
int main() { std::println("{} {}", std::is_trivially_copyable_v<A>, std::is_trivially_destructible_v<A>); return 0; }

//--- mem-function-named-as-the-class-template.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template <typename T> struct Box { T v; int32_t Box() { return 1; } };
int main() { return Box<int32_t>{1}.v - 1; }

//--- mem-members-of-an-enclosing-class-name.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct Out { struct In { int32_t Out = 3; }; };
int main() { std::println("{}", (Out::In{}).Out); return 0; }

//--- mem-base-class-member-named-as-derived.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct Base { int32_t Derived = 5; };
struct Derived : Base { int32_t f() { return Base::Derived; } };
int main() { std::println("{}", Derived{}.f()); return 0; }

//--- mem12-pure-and-override.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { virtual int32_t f() { return 1; } virtual ~A() = default; };
struct B : A { int32_t f() override = 0; };
struct C : B { int32_t f() override { return 3; } };
int main() { C c{}; A& a = c; std::println("{}", a.f()); return 0; }

//--- mem12-static-virtual.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { static virtual void f() {} };
int main() { return 0; }

//--- mem12-const-after-override.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { virtual int32_t f() const { return 1; } virtual ~A() = default; };
struct B : A { int32_t f() override const { return 1; } };
int main() { return 0; }

//--- mem13-pure-zero-spelled-otherwise.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { virtual void f() = 0x0; virtual ~A() = default; };
int main() { return 0; }

//--- mfct-parameter-spelled-otherwise.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t f(int32_t a, const int32_t b); int32_t g(int32_t); };
int32_t A::f(const int32_t x, int32_t y) { return x * 10 + y; }
int32_t A::g(int32_t v) { return v; }
int main() { std::println("{} {}", A{}.f(1, 2), A{}.g(3)); return 0; }

//--- mfct-nested-class.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { struct B { int32_t v = 1; B(int32_t v); int32_t f() const; struct C { int32_t g(); }; }; };
A::B::B(int32_t v) : v{v} {}
int32_t A::B::f() const { return v; }
int32_t A::B::C::g() { return 5; }
int main() { std::println("{} {}", A::B{4}.f(), A::B::C{}.g()); return 0; }

//--- mfct-operators-outside.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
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
    int32_t v = 1;
    A operator+(const A& o) const;
    A& operator+=(const A& o);
    int32_t operator[](int32_t i) const;
    bool operator==(const A& o) const;
};
A A::operator+(const A& o) const { return A{v + o.v}; }
A& A::operator+=(const A& o) { v += o.v; return *this; }
int32_t A::operator[](int32_t i) const { return v * i; }
bool A::operator==(const A& o) const { return v == o.v; }
int main() { A a{2}; a += A{3}; std::println("{} {} {}", (a + A{1}).v, a[3], a == A{5}); return 0; }

//--- mfct-constexpr-outside.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v = 2; constexpr int32_t f() const; };
constexpr int32_t A::f() const { return v * 2; }
constexpr int32_t n = A{}.f();
int main() { std::println("{}", n); return 0; }

//--- mfct-constexpr-in-one-place.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { constexpr int32_t f() const; int32_t g() const; };
int32_t A::f() const { return 1; }
constexpr int32_t A::g() const { return 1; }
int main() { return 0; }

//--- mfct-overloads-outside.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t f(int32_t); int32_t f(double); int32_t f() const; int32_t f(); };
int32_t A::f(double x) { return 2; }
int32_t A::f() { return 4; }
int32_t A::f(int32_t x) { return 1; }
int32_t A::f() const { return 3; }
int main() { A a{}; const A c{}; std::println("{}{}{}{}", a.f(1), a.f(1.0), c.f(), a.f()); return 0; }

//--- mfct-auto-return-outside.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { auto f(); };
auto A::f() { return 5; }
int main() { std::println("{}", A{}.f()); return 0; }

//--- mfct-auto-in-the-class-only.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { auto f(); };
int32_t A::f() { return 5; }
int main() { return 0; }

//--- mfct-inside-a-class.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t f(); };
struct B { int32_t A::f() { return 1; } };
int main() { return 0; }

//--- mfct-inside-its-class-with-the-name.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t A::f() { return 1; } };
int main() { return 0; }

//--- mfct-inside-a-function.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t f(); };
int main() { int32_t A::f() { return 1; } return 0; }

//--- mfct-data-member-outside.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v = 0; };
int32_t A::v = 3;
int main() { return 0; }

//--- mfct-type-in-front-is-qualified.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { using Num = int64_t; struct In { int32_t v = 2; }; Num f(); In g(); In* h(); };
A::Num A::f() { return 1; }
A::In A::g() { return In{}; }
A::In* A::h() { return nullptr; }
int main() { A a{}; std::println("{} {} {}", a.f(), a.g().v, a.h() == nullptr); return 0; }

//--- nonstatic-return-star-this.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v = 0; A& add(int32_t k) { v += k; return *this; } const A& self() const { return *this; } A copy() const { return *this; } };
int main() { A a{}; a.add(1).add(2); A b = a.copy(); b.add(5); std::println("{} {} {}", a.v, b.v, &a.self() == &a); return 0; }

//--- nonstatic-this-is-no-lvalue.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { void f() { this = nullptr; A** p = &this; } };
int main() { return 0; }

//--- nonstatic-hides-by-const-overload-return.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v = 1; int32_t& at() { return v; } const int32_t& at() const { return v; } };
int main() { A a{}; a.at() = 5; const A& c = a; std::println("{}", c.at()); return 0; }

//--- nonstatic-const-write-through-const-access.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v = 1; int32_t& at() { return v; } const int32_t& at() const { return v; } };
int main() { const A a{}; a.at() = 5; return 0; }

//--- nonstatic-pointer-member-of-const.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t* p = nullptr; void set() const { *p = 9; } };
int main() { int32_t v = 0; const A a{&v}; a.set(); std::println("{}", v); return 0; }

//--- mem-nested-uses-private-of-outer.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
class Out { int32_t v = 4; static int32_t s() { return 6; } public: struct In { int32_t f(const Out& o) { return o.v + s(); } }; };
int main() { std::println("{}", Out::In{}.f(Out{})); return 0; }

//--- mem-outer-uses-private-of-nested.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct Out { class In { int32_t v = 4; }; int32_t f(In i) { return i.v; } };
int main() { return 0; }

//--- mem15-array-of-unfinished.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct Pair { std::array<Pair*, 2> kids{}; int32_t v = 7; };
int main() { Pair a{}; Pair b{}; a.kids[0] = &b; std::println("{}", a.kids[0]->v); return 0; }

//--- mem15-optional-of-itself.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { std::optional<A> a; };
int main() { return 0; }

//--- mem-static-constexpr-of-its-own-class.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t v; static constexpr A zero{3}; };
int main() { return A::zero.v - 3; }

//--- mfct-template-outside.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { template <typename T> T f(T x); };
template <typename T> T A::f(T x) { return x; }
int main() { return A{}.f(0); }

//--- mfct-of-a-template-outside.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template <typename T> struct Box { T v; T get() const; };
template <typename T> T Box<T>::get() const { return v; }
int main() { return Box<int32_t>{0}.get(); }

//--- mem3-function-template-and-others.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { using T = int32_t; template <typename U> U T(U x) { return x; } };
struct B { static constexpr int32_t n = 1; template <typename U> U n(U x) { return x; } };
struct C { struct In { int32_t v = 0; }; int32_t In() { return 1; } };
struct D { int32_t v = 0; template <typename U> U v(U x) { return x; } };
int main() { return 0; }

//--- mem3-function-and-alias.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct A { int32_t f() { return 1; } using f = int32_t; };
int main() { return 0; }

//--- prop1-private-destructor-with-copies.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
class A { ~A() = default; public: A(const A&) = default; A& operator=(const A&) = default; int32_t v = 0; };
int main() { std::println("{} {}", std::is_trivially_copyable_v<A>, std::is_trivially_destructible_v<A>); return 0; }

//--- pre2-injected-name-and-members.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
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
struct B : A { int32_t v = 2; int32_t f() { return A::v * 10 + B::v; } };
int main() { B b{}; std::println("{} {} {}", b.f(), b.A::v, b.B::v); return 0; }
