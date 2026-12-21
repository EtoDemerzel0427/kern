// The C++ twins of test/audit/basic-life.kn, for utils/audit.py --cxx.

//--- p1-allocated-no-object.cpp
#include <memory>
constexpr int f() {
    std::allocator<int> a;
    int* p = a.allocate(1);
    int v = *p;
    a.deallocate(p, 1);
    return v;
}
static_assert(f() == 0);
int main() {}

//--- p1-construct-begins.cpp
#include <memory>
#include <print>
struct T { int v; constexpr T(int x) : v(x) {} };
constexpr int f() {
    std::allocator<T> a;
    T* p = a.allocate(1);
    std::construct_at(p, 7);
    int v = p->v;
    std::destroy_at(p);
    a.deallocate(p, 1);
    return v;
}
static_assert(f() == 7);
int main() { std::println("{}", f()); }

//--- p1-own-initializer.cpp
constexpr int f() {
    int x = x + 1;
    return x;
}
static_assert(f() == 1);
int main() {}

//--- p1.3-scalar-destroyed.cpp
#include <memory>
constexpr int f() {
    int i = 1;
    std::destroy_at(&i);
    return i;
}
static_assert(f() == 1);
int main() {}

//--- p1.4-destroyed.cpp
#include <memory>
struct T { int v; constexpr T(int x) : v(x) {} constexpr ~T() {} };
constexpr int f() {
    std::allocator<T> a;
    T* p = a.allocate(1);
    std::construct_at(p, 7);
    std::destroy_at(p);
    int v = p->v;
    a.deallocate(p, 1);
    return v;
}
static_assert(f() == 7);
int main() {}

//--- p1.4-in-destructor.cpp
#include <print>
struct T {
    int v;
    int* out;
    constexpr T(int x, int* o) : v(x), out(o) {}
    constexpr ~T() { *out = v * 2; }
};
constexpr int f() {
    int r = 0;
    { T t{4, &r}; }
    return r;
}
static_assert(f() == 8);
int main() { std::println("{}", f()); }

//--- p1.5-released.cpp
#include <memory>
constexpr int f() {
    std::allocator<int> a;
    int* p = a.allocate(1);
    std::construct_at(p, 3);
    a.deallocate(p, 1);
    return *p;
}
static_assert(f() == 3);
int main() {}

//--- p1-union-member.cpp
#include <memory>
union U { int a; int b; };
constexpr int f() {
    U u{1};
    std::construct_at(&u.b, 2);
    return u.a;
}
static_assert(f() == 1);
int main() {}

//--- p1-union-member-ok.cpp
#include <memory>
#include <print>
union U { int a; int b; };
constexpr int f() {
    U u{1};
    std::construct_at(&u.b, 2);
    return u.b;
}
static_assert(f() == 2);
int main() { std::println("{}", f()); }

//--- p2-reference-to-ended.cpp
#include <memory>
struct T { int v; constexpr T(int x) : v(x) {} constexpr ~T() {} };
constexpr int f() {
    std::allocator<T> a;
    T* p = a.allocate(1);
    std::construct_at(p, 7);
    const int& r = p->v;
    std::destroy_at(p);
    int v = r;
    a.deallocate(p, 1);
    return v;
}
static_assert(f() == 7);
int main() {}

//--- p5-reuse-without-destructor.cpp
#include <memory>
#include <print>
struct T {
    int v;
    int* count;
    constexpr T(int x, int* c) : v(x), count(c) {}
    constexpr ~T() { ++*count; }
};
constexpr int f() {
    int count = 0;
    std::allocator<T> a;
    T* p = a.allocate(1);
    std::construct_at(p, 1, &count);
    std::construct_at(p, 2, &count);
    int v = p->v;
    std::destroy_at(p);
    a.deallocate(p, 1);
    return v * 10 + count;
}
static_assert(f() == 21);
int main() { std::println("{}", f()); }

//--- p5-release-without-destructor.cpp
#include <memory>
#include <print>
struct T {
    int v;
    constexpr T(int x) : v(x) {}
    constexpr ~T() {}
};
constexpr int f() {
    std::allocator<T> a;
    T* p = a.allocate(1);
    std::construct_at(p, 5);
    int v = p->v;
    a.deallocate(p, 1);
    return v;
}
static_assert(f() == 5);
int main() { std::println("{}", f()); }

//--- p6-void-pointer-ok.cpp
#include <memory>
#include <print>
struct T { int v; constexpr T(int x) : v(x) {} constexpr ~T() {} };
constexpr bool f() {
    std::allocator<T> a;
    T* p = a.allocate(1);
    std::construct_at(p, 7);
    std::destroy_at(p);
    void* q = p;
    void* r = static_cast<void*>(p);
    bool same = q == r;
    a.deallocate(p, 1);
    return same;
}
static_assert(f());
int main() { std::println("{}", f()); }

//--- p6.2-member-call.cpp
#include <memory>
struct T {
    int v;
    constexpr T(int x) : v(x) {}
    constexpr ~T() {}
    constexpr int get() const { return 1; }
};
constexpr int f() {
    std::allocator<T> a;
    T* p = a.allocate(1);
    std::construct_at(p, 7);
    std::destroy_at(p);
    int v = p->get();
    a.deallocate(p, 1);
    return v;
}
static_assert(f() == 1);
int main() {}

//--- p6.2-member-write.cpp
#include <memory>
struct T { int v; constexpr T(int x) : v(x) {} constexpr ~T() {} };
constexpr int f() {
    std::allocator<T> a;
    T* p = a.allocate(1);
    std::construct_at(p, 7);
    std::destroy_at(p);
    p->v = 3;
    a.deallocate(p, 1);
    return 0;
}
static_assert(f() == 0);
int main() {}

//--- p6.4-static-cast-derived.cpp
#include <memory>
struct B { int b; constexpr B(int x) : b(x) {} constexpr virtual ~B() {} };
struct D : B { int d; constexpr D(int x) : B(x), d(x) {} };
constexpr int f() {
    std::allocator<D> a;
    D* p = a.allocate(1);
    std::construct_at(p, 7);
    B* b = p;
    std::destroy_at(p);
    D* back = static_cast<D*>(b);
    a.deallocate(p, 1);
    return back == p ? 1 : 0;
}
static_assert(f() == 1);
int main() {}

//--- p6.4-static-cast-base.cpp
#include <memory>
struct B { int b; constexpr B(int x) : b(x) {} constexpr virtual ~B() {} };
struct C { int c = 0; };
struct D : C, B { constexpr D(int x) : B(x) {} };
constexpr int f() {
    std::allocator<D> a;
    D* p = a.allocate(1);
    std::construct_at(p, 7);
    std::destroy_at(p);
    B* b = static_cast<B*>(p);
    a.deallocate(p, 1);
    return b != nullptr ? 1 : 0;
}
static_assert(f() == 1);
int main() {}

//--- p6.5-dynamic-cast.cpp
#include <memory>
struct B { int b; constexpr B(int x) : b(x) {} constexpr virtual ~B() {} };
struct D : B { constexpr D(int x) : B(x) {} };
constexpr int f() {
    std::allocator<D> a;
    D* p = a.allocate(1);
    std::construct_at(p, 7);
    B* b = p;
    std::destroy_at(p);
    void* d = dynamic_cast<void*>(b);
    a.deallocate(p, 1);
    return d != nullptr ? 1 : 0;
}
static_assert(f() == 1);
int main() {}

//--- p7.1-reference-access.cpp
#include <memory>
struct T { int v; constexpr T(int x) : v(x) {} constexpr ~T() {} };
constexpr int f() {
    std::allocator<T> a;
    T* p = a.allocate(1);
    std::construct_at(p, 7);
    T& r = *p;
    std::destroy_at(p);
    int v = r.v;
    a.deallocate(p, 1);
    return v;
}
static_assert(f() == 7);
int main() {}

//--- p7-reference-address-ok.cpp
#include <memory>
#include <print>
struct T { int v; constexpr T(int x) : v(x) {} constexpr ~T() {} };
constexpr bool f() {
    std::allocator<T> a;
    T* p = a.allocate(1);
    std::construct_at(p, 7);
    T& r = *p;
    std::destroy_at(p);
    bool same = &r == p;
    a.deallocate(p, 1);
    return same;
}
static_assert(f());
int main() { std::println("{}", f()); }

//--- p8-example.cpp
#include <memory>
#include <print>
struct C {
    int i;
    constexpr C(int x) : i(x) {}
    constexpr C(const C& o) : i(o.i + 100) {}
    constexpr int f() const { return i; }
    constexpr C& operator=(const C& other) {
        if (this != &other) {
            std::destroy_at(this);
            std::construct_at(this, other);
            f();
        }
        return *this;
    }
};
constexpr int g() {
    C c1{1};
    C c2{2};
    c1 = c2;
    return c1.f();
}
static_assert(g() == 102);
int main() {
    C c1{1};
    C c2{2};
    c1 = c2;
    std::println("{} {}", c1.f(), g());
}

//--- p8-pointer-to-new.cpp
#include <memory>
#include <print>
struct T { int v; constexpr T(int x) : v(x) {} constexpr ~T() {} };
constexpr int f() {
    T t{1};
    T* old = &t;
    std::destroy_at(&t);
    std::construct_at(&t, 2);
    return old->v * 10 + t.v;
}
static_assert(f() == 22);
int main() { std::println("{}", f()); }

//--- p8-member-replaced.cpp
#include <memory>
#include <print>
struct In { int v; constexpr In(int x) : v(x) {} constexpr ~In() {} };
struct Out { In a; In b; };
constexpr int f() {
    Out o{In{1}, In{2}};
    std::destroy_at(&o.a);
    std::construct_at(&o.a, 5);
    return o.a.v * 10 + o.b.v;
}
static_assert(f() == 52);
int main() { std::println("{}", f()); }

//--- p9-not-restored.cpp
#include <memory>
struct B { int v = 1; constexpr ~B() {} };
constexpr int f() {
    B b;
    std::destroy_at(&b);
    return 0;
}
static_assert(f() == 0);
int main() {}

//--- p9-restored.cpp
#include <memory>
#include <print>
struct B { int v = 1; constexpr ~B() {} };
constexpr int f() {
    B b;
    std::destroy_at(&b);
    std::construct_at(&b);
    return b.v;
}
static_assert(f() == 1);
int main() { std::println("{}", f()); }

//--- p10-const-object.cpp
#include <memory>
struct B { int v = 1; constexpr ~B() {} };
constexpr int f() {
    const B b;
    std::destroy_at(const_cast<B*>(&b));
    std::construct_at(const_cast<B*>(&b));
    return b.v;
}
static_assert(f() == 1);
int main() {}
//--- p10-destroy-const.cpp
#include <memory>
struct B { int v = 1; constexpr ~B() {} };
constexpr int f() {
    std::allocator<B> a;
    B* p = a.allocate(1);
    std::construct_at(p);
    const B* c = p;
    std::destroy_at(c);
    a.deallocate(p, 1);
    return 0;
}
static_assert(f() == 0);
int main() { return f(); }

//--- p6-implicit-base-ok.cpp
#include <memory>
#include <print>
struct B { int b; constexpr B(int x) : b(x) {} constexpr virtual ~B() {} };
struct C { int c = 0; };
struct D : C, B { constexpr D(int x) : B(x) {} };
constexpr bool f() {
    std::allocator<D> a;
    D* p = a.allocate(1);
    std::construct_at(p, 7);
    std::destroy_at(p);
    B* b = p;
    bool ok = b != nullptr;
    a.deallocate(p, 1);
    return ok;
}
static_assert(f());
int main() { std::println("{}", f()); }

//--- p6-static-cast-during-construction.cpp
#include <print>
struct D;
struct B {
    int b;
    constexpr B(int x);
};
struct D : B {
    int d = 5;
    constexpr D() : B(1) {}
};
constexpr B::B(int x) : b(x) { D* self = static_cast<D*>(this); b = self == nullptr ? 0 : x; }
constexpr int f() { D d; return d.b * 10 + d.d; }
static_assert(f() == 15);
int main() { std::println("{}", f()); }

//--- p6.4-static-cast-from-void.cpp
#include <memory>
struct T { int v; constexpr T(int x) : v(x) {} constexpr ~T() {} };
constexpr int f() {
    std::allocator<T> a;
    T* p = a.allocate(1);
    std::construct_at(p, 7);
    void* q = p;
    std::destroy_at(p);
    T* back = static_cast<T*>(q);
    a.deallocate(p, 1);
    return back == p ? 1 : 0;
}
static_assert(f() == 1);
int main() {}

//--- p8.4-base-replaced.cpp
#include <memory>
#include <print>
struct B { int b; constexpr B(int x) : b(x) {} };
struct D : B { int d; constexpr D() : B(1), d(2) {} };
constexpr int f() {
    D o;
    B* base = &o;
    std::destroy_at(base);
    std::construct_at(base, 5);
    return o.b * 10 + o.d;
}
static_assert(f() == 52);
int main() { std::println("{}", f()); }
