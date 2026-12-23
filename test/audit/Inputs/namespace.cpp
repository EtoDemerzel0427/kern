// The C++ twins of test/audit/namespace.kn, for utils/audit.py --cxx.

//--- def-named.cpp
#include <array>
#include <cstdint>
#include <cstdlib>
#include <print>
#include <vector>
namespace n { int32_t f() { return 1; } }
int main() {
    return 0;
}

//--- def-nested.cpp
#include <array>
#include <cstdint>
#include <cstdlib>
#include <print>
#include <vector>
namespace a::b { int32_t f() { return 1; } }
int main() {
    return 0;
}

//--- def-inline.cpp
#include <array>
#include <cstdint>
#include <cstdlib>
#include <print>
#include <vector>
inline namespace v1 { int32_t f() { return 0; } }
int main() {
    return 0;
}

//--- def-unnamed.cpp
#include <array>
#include <cstdint>
#include <cstdlib>
#include <print>
#include <vector>
namespace { int32_t f() { return 1; } }
int main() {
    return 0;
}

//--- def-in-function.cpp
#include <array>
#include <cstdint>
#include <cstdlib>
#include <print>
#include <vector>
int main() {
    namespace n { }
    return 0;
}

//--- alias.cpp
#include <array>
#include <cstdint>
#include <cstdlib>
#include <print>
#include <vector>
namespace s = std;
int main() {
    namespace t = std;
    return 0;
}

//--- udir.cpp
#include <array>
#include <cstdint>
#include <cstdlib>
#include <print>
#include <vector>
using namespace std;
int main() {
    using namespace std;
    return 0;
}

//--- udecl-namespace.cpp
#include <array>
#include <cstdint>
#include <cstdlib>
#include <print>
#include <vector>
using std::vector;
int32_t f() { return 0; }
int main() {
    using std::println;
    using ::f;
    return 0;
}

//--- global-qualified.cpp
#include <array>
#include <cstdint>
#include <cstdlib>
#include <print>
#include <vector>
int32_t f() { return 1; }
struct S {
    int32_t f() const { return 2; }
    int32_t both() const { return ::f() * 10 + f(); }
};
int main() {
    S s{};
    std::println("{}", s.both());
    return 0;
}

//--- member1-overloads.cpp
#include <array>
#include <cstdint>
#include <cstdlib>
#include <print>
#include <vector>
struct A {
    int32_t f(int32_t x) const { return x; }
    int32_t f(bool b) const { return 100; }
    int32_t f() const { return 7; }
};
struct D : A {
    using A::f;
    int32_t f(bool b) const { return 200; }
};
int main() {
    D d{};
    std::println("{} {} {}", d.f(3), d.f(true), d.f());
    return 0;
}

//--- member1-cv-ref.cpp
#include <array>
#include <cstdint>
#include <cstdlib>
#include <print>
#include <vector>
struct A {
    int32_t f() const { return 1; }
    int32_t f() { return 2; }
};
struct D : A {
    using A::f;
    int32_t f() { return 3; }
};
int main() {
    D d{};
    const D c{};
    std::println("{} {}", d.f(), c.f());
    return 0;
}

//--- member1-virtual.cpp
#include <array>
#include <cstdint>
#include <cstdlib>
#include <print>
#include <vector>
struct A {
    virtual int32_t f() const { return 1; }
    virtual int32_t f(int32_t x) const { return x; }
    virtual ~A() {}
};
struct D : A {
    using A::f;
    int32_t f() const override { return 2; }
};
int main() {
    D d{};
    const A& a = d;
    std::println("{} {} {}", d.f(), d.f(5), a.f());
    return 0;
}

//--- member1-indirect-base.cpp
#include <array>
#include <cstdint>
#include <cstdlib>
#include <print>
#include <vector>
struct A { int32_t f() const { return 4; } };
struct B : A { int32_t f(int32_t x) const { return x; } };
struct D : B {
    using A::f;
    int32_t f(bool b) const { return 8; }
};
int main() {
    D d{};
    std::println("{} {}", d.f(), d.f(true));
    return 0;
}

//--- member1-pack.cpp
#include <array>
#include <cstdint>
#include <cstdlib>
#include <print>
#include <vector>
struct A { int32_t operator()(int32_t x) const { return x; } };
struct B { int32_t operator()(bool b) const { return 50; } };
template <typename... Ts>
struct both : Ts... { using Ts::operator()...; };
int main() {
    both<A, B> o{};
    std::println("{} {}", o(1), o(true));
    return 0;
}

//--- member1-list.cpp
#include <array>
#include <cstdint>
#include <cstdlib>
#include <print>
#include <vector>
struct A { int32_t f(int32_t x) const { return x; } };
struct B { int32_t g() const { return 0; } };
struct D : A, B {
    using A::f, B::g;
};
int main() {
    D d{};
    return d.g();
}

//--- member2-inheriting-constructors.cpp
#include <array>
#include <cstdint>
#include <cstdlib>
#include <print>
#include <vector>
struct B { int32_t v; B(int32_t x) : v{x} {} };
struct D : B {
    using B::B;
};
int main() {
    return 0;
}

//--- member3-not-a-base.cpp
#include <array>
#include <cstdint>
#include <cstdlib>
#include <print>
#include <vector>
struct A { int32_t f() const { return 0; } };
struct D {
    using A::f;
};
struct E {
    using E::g;
    int32_t g() const { return 0; }
};
int main() {
    return 0;
}

//--- member3-no-such-member.cpp
#include <array>
#include <cstdint>
#include <cstdlib>
#include <print>
#include <vector>
struct A { int32_t f() const { return 0; } };
struct D : A {
    using A::g;
};
int main() {
    return 0;
}

//--- member4-destructor.cpp
#include <array>
#include <cstdint>
#include <cstdlib>
#include <print>
#include <vector>
struct B { ~B() {} };
struct D : B {
    using B::~B;
};
int main() {
    return 0;
}

//--- member5-template-arguments.cpp
#include <array>
#include <cstdint>
#include <cstdlib>
#include <print>
#include <vector>
struct B { template <typename T> int32_t f() const { return 0; } };
struct D : B {
    using B::f<int32_t>;
};
int main() {
    return 0;
}

//--- member5-template.cpp
#include <array>
#include <cstdint>
#include <cstdlib>
#include <print>
#include <vector>
struct B {
    template <typename T> int32_t f(T x) const { return 1; }
};
struct D : B {
    using B::f;
    int32_t f(bool b) const { return 2; }
};
int main() {
    D d{};
    std::println("{} {}", d.f(1.5), d.f(true));
    return 0;
}

//--- member8-twice.cpp
#include <array>
#include <cstdint>
#include <cstdlib>
#include <print>
#include <vector>
struct B { int32_t f() const { return 0; } };
struct D : B {
    using B::f;
    using B::f;
};
int main() {
    return 0;
}

//--- member9-outside-class.cpp
#include <array>
#include <cstdint>
#include <cstdlib>
#include <print>
#include <vector>
struct B { int32_t f() const { return 0; } };
int main() {
    using B::f;
    return 0;
}

//--- member-data.cpp
#include <array>
#include <cstdint>
#include <cstdlib>
#include <print>
#include <vector>
struct B {
protected:
    int32_t x = 3;
};
struct D : B {
    using B::x;
};
int main() {
    return 0;
}

//--- member-type.cpp
#include <array>
#include <cstdint>
#include <cstdlib>
#include <print>
#include <vector>
struct B { using T = int32_t; enum class E { A }; };
struct D : B {
    using B::T;
    using B::E;
};
int main() {
    return 0;
}

//--- member-type-is-inherited.cpp
#include <array>
#include <cstdint>
#include <cstdlib>
#include <print>
#include <vector>
struct B { using T = int32_t; };
struct D : B { T v = 1; };
int main() {
    D::T n = 2;
    std::println("{} {}", D{}.v, n);
    return 0;
}

//--- member17-private.cpp
#include <array>
#include <cstdint>
#include <cstdlib>
#include <print>
#include <vector>
class A {
    int32_t f(int32_t x) const { return x; }
public:
    int32_t f() const { return 0; }
};
class B {
    int32_t g() const { return 0; }
};
struct D : A, B {
    using A::f;
    using B::g;
};
int main() {
    return 0;
}

//--- member17-through-a-using.cpp
#include <array>
#include <cstdint>
#include <cstdlib>
#include <print>
#include <vector>
struct A { int32_t f() const { return 0; } };
class B : public A {
    using A::f;
};
struct D : B {
    using B::f;
};
int main() {
    return 0;
}

//--- member17-friend.cpp
#include <array>
#include <cstdint>
#include <cstdlib>
#include <print>
#include <vector>
class A {
    friend struct D;
    int32_t f() const { return 6; }
};
struct D : A {
    using A::f;
};
int main() {
    std::println("{}", D{}.f());
    return 0;
}

//--- member19-access.cpp
#include <array>
#include <cstdint>
#include <cstdlib>
#include <print>
#include <vector>
struct A {
    int32_t open() const { return 1; }
protected:
    int32_t half() const { return 2; }
};
struct D : A {
    using A::half;
private:
    using A::open;
};
int main() {
    std::println("{}", D{}.half());
    const A& a = D{};
    return D{}.open();
}
