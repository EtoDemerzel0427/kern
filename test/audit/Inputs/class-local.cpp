// The C++ twins of test/audit/class-local.kn, for utils/audit.py --cxx.

//--- anon-basic.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct V { int32_t kind; union { int32_t i; float f; }; };
int main() {
  V v{0, 7};
  std::println("{} {}", v.i, sizeof(V));
  v.f = 1.5f; v.kind = 1;
  std::println("{} {}", v.f, v.kind);
  V* p = &v; p->i = 9;
  std::println("{}", p->i);
}

//--- anon-basic2.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct V { int32_t kind; union { int32_t i; float f; }; };
int main() {
  V v{0, 7};
  std::println("{}", static_cast<const void*>(&v.i) == static_cast<const void*>(&v.f));
}

//--- anon-designated.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct V { union { int32_t a; float b; }; int32_t t; };
int main() {
  V x{.a = 1, .t = 2}; V y{.b = 2.5f};
  std::println("{} {} {} {}", x.a, x.t, y.b, y.t);
}

//--- anon-designated-two.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct V { union { int32_t a; float b; }; int32_t t; };
int main() { V x{.a = 1, .b = 2.0f}; std::println("{}", x.t); }

//--- anon-designated-order.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct V { union { int32_t a; float b; }; int32_t t; };
int main() { V x{.t = 1, .b = 2.0f}; std::println("{}", x.t); }

//--- anon-designated-twice.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct V { union { int32_t a; float b; }; int32_t t; };
int main() { V x{.a = 1, .a = 2}; std::println("{}", x.t); }

//--- anon-default.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct V { int32_t n = 4; union { int32_t a; float b = 2.5f; }; };
struct W { int32_t n = 4; union { int32_t a = n * 2; float b; }; };
int main() {
  V v{}; W w{}; V u; W x{3};
  std::println("{} {} {} {}", v.b, w.a, u.b, x.a);
}

//--- anon-default-two.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct V { union { int32_t a = 1; float b = 2.5f; }; };
int main() { V v{}; std::println("{}", v.a); }

//--- anon-ctor.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct V {
  int32_t k; union { int32_t a; float b; }; int32_t z;
  V(int32_t n) : k{0}, a{n}, z{1} {}
  V(float x) : k{1}, b{x}, z{2} {}
  int32_t get() const { return k == 0 ? a : int32_t(b); }
};
int main() { V v{5}; V w{2.5f}; std::println("{} {} {}", v.get(), w.get(), w.b); }

//--- anon-ctor-none.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct V {
  int32_t k; union { int32_t a; float b; };
  V() : k{3} {}
};
int main() { V v; v.a = 3; std::println("{} {}", v.k, v.a); }

//--- anon-ctor-two.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct V { union { int32_t a; float b; }; V() : a{1}, b{2.0f} {} };
int main() { V v; std::println("{}", v.b); }

//--- anon-ctor-default.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct V { union { int32_t a = 5; float b; }; V() {} V(float x) : b{x} {} };
int main() { V v; V w{1.5f}; std::println("{} {}", v.a, w.b); }

//--- anon-name-clash.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct V { int32_t a; union { int32_t a; float b; }; };
int main() {}

//--- anon-name-clash-two.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct V { union { int32_t a; float b; }; union { int32_t c; float b; }; };
int main() {}

//--- anon-name-clash-fn.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct V { union { int32_t a; float b; }; int32_t a() { return 1; } };
int main() {}

//--- anon-name-of-class.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct V { union { int32_t V; float b; }; V() : V{1} {} };
int main() {}

//--- anon-function.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct V { union { int32_t a; int32_t f() { return 1; } }; };
int main() {}

//--- anon-static.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct V { union { int32_t a; static constexpr int32_t n = 3; }; };
int main() {}

//--- anon-private.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct V { union { int32_t a; private: float b; }; };
int main() {}

//--- anon-public.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct V { union { public: int32_t a; float b; }; };
int main() { V v{3}; std::println("{}", v.a); }

//--- anon-nested-type.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct V { union { int32_t a; struct P { int32_t x; }; }; };
int main() {}

//--- anon-nested-enum.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct V { union { int32_t a; enum class E { A }; }; };
int main() {}

//--- anon-nested-using.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct V { union { int32_t a; using T = int32_t; }; };
int main() {}

//--- anon-static-assert.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct V { union { int32_t a; float b; static_assert(sizeof(int32_t) == 4); }; };
int main() { V v{3}; std::println("{}", v.a); }

//--- anon-nested.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct V { union { union { int32_t a; float b; }; double c; }; int32_t t; };
int main() {
  V v{.b = 1.5f, .t = 1}; std::println("{} {}", v.b, v.t);
  v.c = 2.5; std::println("{}", v.c); v.a = 3; std::println("{}", v.a);
  V w{7, 8}; std::println("{} {}", w.a, w.t);
}

//--- anon-in-union.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
union U { union { int32_t a; float b; }; int64_t c; };
int main() { U u{.b = 1.5f}; std::println("{}", u.b); u.c = 4; std::println("{} {}", u.c, sizeof(U)); }

//--- anon-empty.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct V { union { }; int32_t a; };
int main() { V v{3}; std::println("{}", v.a); }

//--- anon-private-access.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
class V { union { int32_t a; float b; }; public: V() : a{1} {} int32_t get() { return a; } };
int main() { V v; std::println("{}", v.get()); v.a = 3; }

//--- anon-access-ok.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
class V { union { int32_t a; float b; }; public: V() : a{1} {} int32_t get() { return a; } };
int main() { V v; std::println("{}", v.get()); }

//--- anon-base.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct B { union { int32_t a; float b; }; };
struct D : B { int32_t get() { return a; } };
int main() { D d{B{.a = 3}}; std::println("{} {}", d.get(), d.a); d.b = 1.5f; std::println("{}", d.B::b); }

//--- anon-opt.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template <typename T> class Opt {
public:
  Opt() : has_{false} {}
  Opt(const T& v) : has_{true}, value_{v} {}
  Opt(const Opt& o) : has_{o.has_} { if (has_) std::construct_at(&value_, o.value_); }
  Opt& operator=(const Opt&) = delete;
  ~Opt() { if (has_) std::destroy_at(&value_); }
  const T& get() const { return value_; }
  bool has() const { return has_; }
private:
  bool has_;
  union { T value_; };
};
int main() {
  Opt<std::string> a; Opt<std::string> b{std::string("hello, a long enough string")}; Opt<std::string> c = b;
  std::println("{} {} {} {}", a.has(), b.get(), c.has(), c.get());
  Opt<int32_t> d{4}; std::println("{}", d.get());
}

//--- anon-opt-order.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct O { bool has; union { std::string s; }; O() : has{true}, s{"x"} {} ~O() { std::destroy_at(&s); } };
int main() { O o; std::println("{}", o.s); }

//--- anon-no-dtor.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct O { bool has; union { std::string s; int32_t i; }; O() : has{false}, i{1} {} };
int main() { O o; std::println("{}", o.i); }

//--- anon-default-dtor.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct O { union { std::string s; int32_t i; }; O() : i{1} {} ~O() = default; };
int main() { O o; std::println("{}", o.i); }

//--- anon-copy.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct O { union { std::string s; int32_t i; }; O() : i{1} {} ~O() {} };
int main() { O o; O p = o; std::println("{}", p.i); }

//--- anon-copy-trivial.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct O { union { float s; int32_t i; }; int32_t k; };
int main() { O o{.i = 3, .k = 4}; O p = o; o.i = 9; p = o; std::println("{} {}", p.i, p.k); }

//--- anon-binding.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct O { union { float s; int32_t i; }; int32_t k; };
int main() { O o{.i = 3, .k = 4}; auto [a, b] = o; std::println("{}", b); }

//--- anon-equality.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct O { union { float s; int32_t i; }; int32_t k; bool operator==(const O&) const = default; };
int main() { O o{.i = 3, .k = 4}; std::println("{}", o == o); }

//--- anon-constexpr.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct O {
  int32_t k; union { float s; int32_t i; };
  constexpr O(int32_t v) : k{0}, i{v} {}
  constexpr O(float v) : k{1}, s{v} {}
  constexpr int32_t get() const { return k == 0 ? i : int32_t(s * 2.0f); }
};
constexpr int32_t f() { O o{3}; int32_t a = o.get(); o.s = 1.5f; o.k = 1; return a * 10 + o.get(); }
static_assert(O{4}.get() == 4 && O{2.5f}.get() == 5);
static_assert(f() == 33);
constexpr O c{8};
int main() { std::println("{} {}", c.i, c.get()); }

//--- anon-constexpr-inactive.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct O { union { float s; int32_t i; }; };
constexpr O o{.i = 3};
constexpr float x = o.s;
int main() { std::println("{}", x); }

//--- anon-constexpr-none.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct O { int32_t k; union { float s; int32_t i; }; constexpr O() : k{1} {} };
constexpr int32_t f() { O o; o.i = 4; return o.i + o.k; }
static_assert(f() == 5);
int main() { std::println("{}", f()); }

//--- anon-constexpr-none-read.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct O { int32_t k; union { float s; int32_t i; }; constexpr O() : k{1} {} };
constexpr int32_t f() { O o; return o.i + o.k; }
constexpr int32_t v = f();
int main() { std::println("{}", v); }

//--- anon-ref.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
int32_t n = 0;
struct O { union { int32_t& r; int32_t i; }; };
int main() {}

//--- anon-class-member.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct P { int32_t x = 1; int32_t y = 2; };
struct O { union { P p; int32_t i; }; O() : p{} {} };
int main() { O o; o.p.x = 5; std::println("{} {}", o.p.x, o.p.y); }

//--- anon-lambda.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct O { union { int32_t s; int32_t i; }; auto get() { return [this] { return i + 1; }; } };
int main() { O o{.i = 3}; std::println("{}", o.get()()); }

//--- anon-decltype.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct O { union { int64_t s; int32_t i; }; decltype(s) t; };
int main() { O o{.i = 3, .t = 5}; std::println("{} {}", sizeof(o.t), sizeof(O::s)); static_assert(std::is_same_v<decltype(O::i), int32_t>); }

//--- anon-two.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct O { union { int32_t a; float b; }; union { int32_t c; double d; }; };
int main() { O o{1, 2}; std::println("{} {} {}", o.a, o.c, sizeof(O)); O p{.b = 1.5f, .d = 2.5}; std::println("{} {}", p.b, p.d); }

//--- anon-uninit.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct O { union { int32_t a; float b; }; };
int main() { O o; o.a = 2; std::println("{}", o.a); }

//--- anon-declarator.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct O { union { int32_t a; float b; } u; };
int main() { O o{3}; std::println("{}", o.u.a); }

//--- anon-namespace-static.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
static union { int32_t a; float b; };
int main() { a = 3; std::println("{}", a); }

//--- anon-namespace.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
union { int32_t a; float b; };
int main() {}

//--- anon-mutable.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct O { union { mutable int32_t a; float b; }; void set() const { a = 4; } };
int main() { const O o{3}; o.set(); std::println("{}", o.a); }

//--- anon-const.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct O { union { int32_t a; float b; }; void set() const { a = 4; } };
int main() { const O o{3}; o.set(); }

//--- anon-virtual.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct B { virtual ~B() = default; virtual int32_t f() { return 1; } };
struct O : B { union { int32_t a; float b; }; O() : a{3} {} int32_t f() override { return a; } };
int main() { O o; B* p = &o; std::println("{}", p->f()); }

//--- anon-ctad.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template <typename T> struct O { union { T a; float b; }; int32_t k; };
int main() { O<int64_t> o{int64_t{3}, 4}; std::println("{} {}", o.a, o.k); }

//--- anon-order-init.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct O { int32_t k; union { int32_t a; float b; }; O() : a{k}, k{1} {} };
int main() {}

//--- anon-init-by-earlier.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct O { union { int32_t a; float b; }; int32_t k; O() : a{2}, k{a + 1} {} };
int main() { O o; std::println("{}", o.k); }

//--- anon-copy-user.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct O { union { int32_t a; float b; }; int32_t k; };
O make(int32_t v) { return O{.a = v, .k = v}; }
int main() { std::vector<O> v; v.push_back(make(1)); v.push_back(make(2)); int32_t n = 0; for (const O& o : v) n += o.a * 10 + o.k; std::println("{}", n); }

//--- anon-using-type-order.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct O { union { T a; float b; }; using T = int32_t; };
int main() { O o{3}; std::println("{}", o.a); }

//--- anon-friend.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
class O { union { int32_t a; float b; }; public: O() : a{3} {} friend int32_t get(const O& o) { return o.a; } };
int main() { O o; std::println("{}", get(o)); }

//--- anon-fn-basic.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
int main() { union { int32_t i = 3; float f; }; std::print("{} ", i); f = 1.5f; std::println("{}", f); }

//--- anon-fn-uninit.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
int main() { union { int32_t i; float f; }; i = 3; std::println("{}", i); }

//--- anon-fn-static.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
int main() { static union { int32_t i = 3; float f; }; std::println("{}", i); }

//--- anon-fn-redecl.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
int main() { int32_t i = 1; union { int32_t i = 3; float f; }; return i; }

//--- anon-fn-redecl-after.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
int main() { union { int32_t i = 3; float f; }; int32_t f = 1; return i; }

//--- anon-fn-shadow.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
int main() { int32_t i = 1; { union { int32_t i = 3; float f; }; std::print("{} ", i); } std::println("{}", i); }

//--- anon-fn-capture-ref.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
int main() { union { int32_t i = 3; float f; }; auto g = [&] { return i; }; return g(); }

//--- anon-fn-capture-explicit.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
int main() { union { int32_t i = 3; float f; }; auto g = [i] { return i; }; return g(); }

//--- anon-fn-capture-init.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
int main() { union { int32_t i = 3; float f; }; auto g = [&i = i] { i += 1; }; g(); std::println("{}", i); }

//--- anon-fn-nested.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
int main() { union { int32_t i; union { float f = 2.5f; char c; }; }; std::print("{} ", f); i = 4; std::print("{} ", i); c = 'x'; std::println("{}", c); }

//--- anon-fn-address.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
int main() { union { int32_t i = 3; uint32_t u; }; int32_t* p = &i; *p = 9; int32_t& r = i; r += 1; std::println("{} {}", i, static_cast<void*>(&i) == static_cast<void*>(&u)); }

//--- anon-fn-template.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template <typename T> T f(T x) { union { T v = T{}; char c; }; v = x; return v; }
int main() { std::println("{} {}", f(3), f(2.5)); }

//--- anon-fn-constexpr.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
constexpr int32_t f(int32_t k) { union { int32_t i = 0; float g; }; g = 1.0f; i = k; return i; }
static_assert(f(4) == 4);
int main() { std::println("{}", f(5)); }

//--- anon-fn-constexpr-bad.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
constexpr int32_t f(int32_t k) { union { int32_t i = 0; float g; }; g = 1.0f; return i; }
static_assert(f(4) == 4);
int main() { return 0; }

//--- anon-fn-string.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
int main() { union { int32_t i = 0; std::string s; }; return i; }

//--- anon-fn-method.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
int main() { union { int32_t i = 0; void f() {} }; return i; }

//--- anon-fn-private.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
int main() { union { private: int32_t i = 0; }; return i; }

//--- anon-fn-default-uses-local.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
int main() { int32_t x = 3; union { int32_t i = x; float f; }; return i; }

//--- anon-fn-default-uses-static.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
int main() { static int32_t x = 3; union { int32_t i = x + 1; float f; }; std::println("{}", i); }

//--- anon-fn-in-lambda.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
int main() { auto g = [](int32_t k) { union { int32_t i = 1; float f; }; i += k; return i; }; std::println("{} {}", g(2), g(3)); }

//--- anon-fn-loop.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
int main() { for (int32_t k = 0; k < 3; ++k) { union { int32_t i = 1; float f; }; i += k; std::print("{} ", i); } std::println(""); }

//--- anon-fn-sizeof.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
int main() { union { int32_t i = 1; double d; }; std::println("{} {}", sizeof(i), sizeof(d)); decltype(d) q = 1.5; std::println("{}", q); }

//--- anon-fn-class-member.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct P { int32_t x; int32_t y; };
int main() { union { P p = P{1, 2}; int64_t v; }; p.x = 7; std::println("{} {}", p.x, p.y); p = P{3, 4}; std::println("{}", p.y); }

//--- anon-fn-array.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
int main() { union { std::array<int32_t, 2> a = std::array<int32_t, 2>{1, 2}; int64_t v; }; a[1] = 5; std::println("{} {}", a[0], a[1]); }

//--- anon-fn-incr.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
int main() { union { int32_t i = 1; float f; }; ++i; i++; i *= 3; std::println("{}", i); }

//--- anon-fn-const.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
int main() { union { const int32_t i = 1; float f; }; i = 3; return 0; }

//--- anon-fn-local-class-uses.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
int main() { union { int32_t i = 1; float f; }; struct L { int32_t g() { return i; } }; return L{}.g(); }

//--- anon-fn-local-class-decltype.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
int main() { union { int32_t i = 1; float f; }; struct L { decltype(f) g = 2.5f; }; std::println("{}", L{}.g); }

//--- anon-fn-empty.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
int main() { union { }; return 0; }

//--- anon-fn-declarator.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
int main() { union { int32_t i = 1; } u; return u.i; }

//--- anon-fn-two.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
int main() { union { int32_t i = 1; float f; }; union { int32_t j = 2; double d; }; std::println("{} {}", i, j); }

//--- anon-fn-return.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
int32_t f() { union { int32_t i = 1; float f; }; return i; }
int main() { std::println("{}", f()); }

//--- anon-fn-param-hide.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
int32_t f(int32_t i) { union { int32_t i = 1; float g; }; return i; }
int main() { return f(1); }

//--- anon-fn-construct.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct T { int32_t v; T(int32_t k) : v{k} {} };
int main() { union { int32_t i = 1; T t; }; std::construct_at(&t, 5); std::println("{}", t.v); }

//--- anon-fn-generic-lambda.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
int main() { auto g = [](auto k) { union { decltype(k) i = decltype(k){}; char f; }; i = k; return i; }; std::println("{} {}", g(2), g(3.5)); }

//--- anon-fn-coalesce-type.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
int main() { union { int32_t i = 1; enum class E { A }; }; return 0; }

//--- anon-fn-union-in-local-class-fn.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
int main() { struct L { int32_t g() { union { int32_t i = 1; float f; }; i += 2; return i; } }; std::println("{}", L{}.g()); }

//--- local-basic.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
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
  struct P { int32_t x; int32_t y = 2; int32_t sum() const { return x + y; } };
  P p{3};
  std::println("{} {}", p.sum(), sizeof(P));
}

//--- local-ctor-dtor.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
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
  class T {
  public:
    T(int32_t n) : n_{n} { std::println("make {}", n_); }
    ~T() { std::println("drop {}", n_); }
  private:
    int32_t n_;
  };
  T a{1};
  { T b{2}; }
}

//--- local-static-local.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
int32_t f() {
  static int32_t s = 10;
  struct L { int32_t g() { return ++s; } };
  L l{};
  return l.g() + l.g();
}
int main() { std::println("{} {}", f(), f()); }

//--- local-constexpr-local.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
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
  constexpr int32_t n = 4;
  struct L { std::array<int32_t, size_t(n)> a{}; int32_t g() const { return n * 2; } };
  L l{};
  std::println("{} {}", l.a.size(), l.g());
}

//--- local-static-constexpr.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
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
  static constexpr int32_t n = 4;
  static constexpr std::array<int32_t, 3> t{1, 2, 3};
  struct L { std::array<int32_t, size_t(n)> a{}; int32_t g() const { return n * t[1]; } const int32_t* p() const { return &n; } };
  L l{};
  std::println("{} {} {}", l.a.size(), l.g(), *l.p());
}

//--- local-static-constexpr-ref.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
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
  static constexpr int32_t n = 4;
  struct L { const int32_t& r() const { return n; } };
  L l{};
  std::println("{} {}", l.r(), &l.r() == &n);
}

//--- local-auto-var.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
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
  int32_t x = 1;
  struct L { int32_t g() { return x; } };
  return L{}.g();
}

//--- local-param.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
int32_t f(int32_t x) {
  struct L { int32_t y = x; };
  return L{}.y;
}
int main() { return f(1); }

//--- local-uneval.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
int32_t f(double x) {
  struct L { decltype(x) y = 1.5; size_t s() { return sizeof(x); } };
  L l{};
  std::println("{} {}", l.y, l.s());
  return 0;
}
int main() { return f(1.0); }

//--- local-self.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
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
  struct Node { int32_t v; Node* next = nullptr; };
  Node b{2}; Node a{1, &b};
  std::println("{}", a.next->v);
}

//--- local-nested.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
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
  struct Outer {
    enum class Kind { A, B };
    struct Inner { int32_t v; Kind k; };
    Inner in;
    Inner get() const { return in; }
  };
  Outer o{Outer::Inner{5, Outer::Kind::B}};
  Outer::Inner i = o.get();
  std::println("{} {}", i.v, i.k == Outer::Kind::B);
}

//--- local-base.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct Shape { virtual ~Shape() {} virtual int32_t area() const = 0; };
int32_t total(const Shape& s) { return s.area(); }
int main() {
  struct Sq : Shape { int32_t n; Sq(int32_t k) : n{k} {} int32_t area() const override { return n * n; } };
  struct Big : Sq { Big() : Sq{10} {} };
  Sq s{3}; Big b{};
  std::println("{} {}", total(s), total(b));
  std::unique_ptr<Shape> p = std::make_unique<Sq>(4);
  std::println("{}", p->area());
}

//--- local-local-base-types.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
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
  struct A { using T = int32_t; enum class E { X, Y }; };
  struct B : A { T v = 3; E e = E::Y; };
  B b{};
  B::T c = b.v;
  std::println("{} {}", c, b.e == B::E::Y);
}

//--- local-template-fn.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template <typename T>
T twice(T x) {
  struct Box { T v; T get() const { return v; } T add(const Box& o) const { return v + o.v; } };
  Box b{x};
  return b.add(b);
}
int main() { std::println("{} {} {}", twice(2), twice(1.5), twice(std::string{"ab"})); }

//--- local-template-distinct.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template <typename T>
int32_t count() {
  struct C { int32_t next() { static int32_t n = 0; return ++n; } };
  return C{}.next();
}
int main() { std::println("{} {} {}", count<int32_t>(), count<int32_t>(), count<double>()); }

//--- local-return.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
auto make(int32_t n) {
  struct R { int32_t v; int32_t twice() const { return 2 * v; } };
  return R{n};
}
int main() { auto r = make(4); std::println("{} {}", r.v, r.twice()); }

//--- local-vector.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
import std.ranges;
int main() {
  struct P { std::string name; int32_t age; };
  std::vector<P> v;
  v.push_back(P{"bob", 3}); v.push_back(P{"al", 9});
  std::ranges::sort(v, [](const P& a, const P& b) { return a.name < b.name; });
  for (const P& p : v) std::println("{} {}", p.name, p.age);
}

//--- local-functor.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
import std.ranges;
int main() {
  struct Less { bool operator()(int32_t a, int32_t b) const { return a > b; } };
  std::vector<int32_t> v = {3, 1, 2};
  std::ranges::sort(v, Less{});
  std::println("{} {} {}", v[0], v[1], v[2]);
}

//--- local-access-owner.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
class C {
public:
  int32_t run() {
    struct L { int32_t peek(const C& c) { return c.secret_ + K::V; } struct K2 { int32_t q(const C& c) { return c.secret_; } }; };
    return L{}.peek(*this) + L::K2{}.q(*this);
  }
private:
  struct K { static constexpr int32_t V = 100; };
  int32_t secret_ = 7;
};
int main() { std::println("{}", C{}.run()); }

//--- local-access-friend.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
class C {
  friend int32_t peek(const C& c);
  int32_t s_ = 5;
};
int32_t peek(const C& c) { struct L { int32_t g(const C& c) { return c.s_; } }; return L{}.g(c); }
int main() { std::println("{}", peek(C{})); }

//--- local-owner-member.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
class C {
public:
  int32_t m = 1;
  int32_t run() { struct L { int32_t g() { return m; } }; return L{}.g(); }
};
int main() { return C{}.run(); }

//--- local-owner-method.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
class C {
public:
  int32_t h() { return 1; }
  static int32_t s() { return 2; }
  int32_t run() { struct L { int32_t g() { return s(); } }; return L{}.g(); }
  int32_t run2() { struct L { int32_t g() { return h(); } }; return L{}.g(); }
};
int main() { return C{}.run(); }

//--- local-owner-static.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
class C {
public:
  static constexpr int32_t N = 3;
  using T = int64_t;
  static int32_t s() { return 2; }
  int32_t run() { struct L { T t = 5; int32_t g() { return s() + N; } }; return L{}.g() + int32_t(sizeof(L)); }
};
int main() { std::println("{}", C{}.run()); }

//--- local-order-hides.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
constexpr int32_t v = 1;
int main() {
  static constexpr int32_t v = 2;
  struct A { int32_t g() { return v; } };
  struct B { int32_t v = 3; int32_t g() { return v; } };
  std::println("{} {}", A{}.g(), B{}.g());
}

//--- local-before-decl.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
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
  L l{};
  struct L { int32_t v = 1; };
  return l.v;
}

//--- local-later-name.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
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
  struct A { int32_t g() { return s; } };
  static int32_t s = 1;
  return A{}.g();
}

//--- local-uses-other-local.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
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
  struct A { int32_t v = 4; };
  enum class E { X = 6 };
  using I = int64_t;
  struct B { A a; E e = E::X; I i = 8; int32_t g() const { A c{}; return c.v + int32_t(e); } };
  B b{};
  std::println("{} {}", b.g(), b.i);
}

//--- local-scope-end.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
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
  { struct A { int32_t v = 4; }; A a{}; std::println("{}", a.v); }
  A b{};
  return 0;
}

//--- local-shadow-class.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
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
int main() {
  A x{};
  struct A { int64_t v = 2; int64_t w = 3; };
  A y{};
  std::println("{} {} {}", x.v, y.v, sizeof(A));
}

//--- local-redefinition.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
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
  struct A { int32_t v = 1; };
  struct A { int32_t v = 2; };
  return 0;
}

//--- local-same-name-two-blocks.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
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
  { struct A { enum class K { P }; int32_t v = 1; }; A::K k = A::K::P; std::println("{}", k == A::K::P); }
  { struct A { struct K { int32_t z = 9; }; int32_t v = 1; }; A::K k{}; std::println("{}", k.z); }
}

//--- local-in-lambda.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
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
  int32_t cap = 5;
  auto f = [cap](int32_t k) {
    struct L { int32_t v; int32_t g() const { return v * 2; } };
    L l{cap + k};
    return l.g();
  };
  std::println("{}", f(1));
}

//--- local-in-lambda-capture-use.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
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
  int32_t cap = 5;
  auto f = [cap]() {
    struct L { int32_t g() const { return cap; } };
    return L{}.g();
  };
  return f();
}

//--- local-in-lambda-default-capture.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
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
  int32_t cap = 5;
  auto f = [&]() {
    struct L { size_t g() const { return sizeof(cap); } };
    return L{}.g();
  };
  std::println("{}", f());
}

//--- local-in-lambda-static.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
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
  static int32_t s = 5;
  constexpr int32_t c = 6;
  auto f = []() {
    struct L { int32_t g() const { return ++s + c; } };
    return L{}.g();
  };
  std::println("{} {}", f(), s);
}

//--- local-in-generic-lambda.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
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
  auto f = [](auto x) {
    struct L { decltype(x) v; decltype(x) g() const { return v + v; } };
    return L{x}.g();
  };
  std::println("{} {}", f(3), f(1.25));
}

//--- local-lambda-inside.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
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
  static int32_t s = 2;
  struct L {
    int32_t v = 3;
    int32_t g(int32_t k) { auto f = [this, k](auto q) { return v * k + s + q; }; return f(1); }
    int32_t h() { return [&] { return v + s; }(); }
  };
  L l{};
  std::println("{} {}", l.g(10), l.h());
}

//--- local-lambda-inside-captures-outer.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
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
  int32_t x = 2;
  struct L { int32_t g() { return [x] { return x; }(); } };
  return L{}.g();
}

//--- local-lambda-inside-default-capture.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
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
  int32_t x = 2;
  struct L { int32_t g() { return [&] { return x; }(); } };
  return L{}.g();
}

//--- local-nested-local.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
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
  static int32_t s = 1;
  struct A {
    int32_t m = 10;
    int32_t run() {
      static int32_t t = 5;
      struct B { int32_t g(const A& a) { return a.m + s + t; } };
      return B{}.g(*this);
    }
  };
  std::println("{}", A{}.run());
}

//--- local-static-member.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
int main() { struct A { static constexpr int32_t N = 1; }; return A::N; }

//--- local-static-member-var.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
int main() { struct A { static int32_t n; }; return 0; }

//--- local-static-method.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
int main() { struct A { static int32_t make(int32_t k) { return k + 1; } }; std::println("{}", A::make(4)); }

//--- local-member-template.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
int main() { struct A { template <typename T> T id(T x) { return x; } }; return A{}.id(0); }

//--- local-member-auto.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
int main() { struct A { int32_t id(auto x) { return 0; } }; return A{}.id(0); }

//--- local-template-itself.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
int main() { template <typename T> struct A { T v; }; return 0; }

//--- local-friend-def.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
int main() { struct A { int32_t v = 1; friend int32_t g(const A& a) { return a.v; } }; return g(A{}); }

//--- local-friend-class.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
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
  class B;
  return 0;
}

//--- local-out-of-class.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
int main() { struct A { int32_t f(); }; return 0; }

//--- local-out-of-class-used.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
int main() { struct A { int32_t f(); }; return A{}.f(); }

//--- local-union.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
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
  union U { int32_t i; float f; };
  U u{.f = 1.0f};
  std::println("{:x}", std::bit_cast<uint32_t>(u.f));
  struct T { bool k = true; union { int32_t a = 6; float b; }; };
  T t{}; std::println("{}", t.a);
}

//--- local-default-arg-local.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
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
  int32_t x = 3;
  struct A { int32_t f(int32_t k = x) { return k; } };
  return A{}.f();
}

//--- local-deduced-order.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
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
  struct A { auto g() { return h() + 1; } auto h() { return 4; } };
  std::println("{}", A{}.g());
}

//--- local-constexpr-fn.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
constexpr int32_t f(int32_t n) {
  struct A { int32_t v; constexpr int32_t sq() const { return v * v; } };
  return A{n}.sq();
}
static_assert(f(5) == 25);
int main() { std::array<int32_t, size_t(f(2))> a{}; std::println("{}", a.size()); }

//--- local-static-assert.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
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
  constexpr int32_t n = 3;
  struct A { int32_t v; static_assert(n == 3); static_assert(sizeof(int32_t) == 4); };
  struct B { static_assert(n == 4, "no"); };
}

//--- local-range-for.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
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
  struct It { int32_t i; int32_t operator*() const { return i; } It& operator++() { ++i; return *this; } bool operator==(const It& o) const { return i == o.i; } };
  struct R { int32_t n; It begin() const { return It{0}; } It end() const { return It{n}; } };
  for (int32_t x : R{3}) std::print("{} ", x);
  std::println("");
}

//--- local-in-loop.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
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
  for (int32_t i = 0; i < 3; ++i) {
    struct C { int32_t n = 0; ~C() { std::print("d{} ", n); } };
    C c{}; c.n = i;
    if (i == 1) continue;
  }
  std::println("");
}

//--- local-goto-switch.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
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
  int32_t k = 2;
  switch (k) { case 2: { struct Q { int32_t v = 8; }; std::println("{}", Q{}.v); break; } default: break; }
}

//--- local-copy-move.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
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
  struct M { std::unique_ptr<int32_t> p; };
  M a{std::make_unique<int32_t>(5)};
  M b = std::move(a);
  std::println("{} {}", *b.p, a.p == nullptr);
  M c = b;
}

//--- local-binding.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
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
  struct P { int32_t a; double b; };
  auto [x, y] = P{1, 2.5};
  std::println("{} {}", x, y);
}

//--- local-pack.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template <typename... Ts>
size_t f(Ts... args) {
  struct C { std::tuple<Ts...> t; size_t n() const { return sizeof...(Ts) + sizeof...(args); } };
  return C{std::tuple<Ts...>{args...}}.n();
}
int main() { std::println("{}", f(1, 2.0, 'c')); }

//--- local-pack-method.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template <typename... Ts>
int32_t f(Ts... args) {
  struct C { int32_t sum(Ts... xs) const { return (0 + ... + xs); } };
  return C{}.sum(args...);
}
int main() { std::println("{}", f(1, 2, 3)); }

//--- local-template-param-value.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template <int32_t N>
int32_t f() { struct C { std::array<int32_t, size_t(N)> a{}; int32_t n() const { return N; } }; return C{}.n() + int32_t(sizeof(C)); }
int main() { std::println("{} {}", f<1>(), f<4>()); }

//--- local-concept.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template <typename T> concept HasGet = requires(T t) { { t.get() } -> std::same_as<int32_t>; };
template <HasGet T> int32_t use(T t) { return t.get(); }
int main() { struct A { int32_t get() const { return 3; } }; struct B { int32_t v = 0; }; static_assert(HasGet<A> && !HasGet<B>); std::println("{}", use(A{})); }

//--- local-in-ctor.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct W { int32_t v = 0; W() { struct T { int32_t k = 5; }; v = T{}.k; } ~W() { struct T { int32_t k = 6; }; std::println("{}", T{}.k); } };
int main() { W w{}; std::println("{}", w.v); }

//--- local-final.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
int main() { struct A final { int32_t v = 1; }; struct B : A { int32_t w = 2; }; return 0; }

//--- local-abstract.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
int main() { struct A { virtual int32_t f() = 0; }; A a{}; return 0; }

//--- local-recursive-fn.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
int32_t fact(int32_t n) { struct R { int32_t go(int32_t k) { return k == 0 ? 1 : k * fact(k - 1); } }; return R{}.go(n); }
int main() { std::println("{}", fact(5)); }

//--- local-var-hides-type.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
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
int main() { int32_t A = 3; struct B { int32_t A = 4; int32_t g() { return A; } }; std::println("{} {}", A, B{}.g()); }

//--- local-using-enum.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
enum class Color { Red, Green };
int main() { using enum Color; struct A { Color c = Green; bool g() const { return c == Red; } }; std::println("{} {}", A{}.c == Green, A{}.g()); }

//--- local-using-ns.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
int main() { using std::max; struct A { int32_t g() { return max(3, 4); } }; std::println("{}", A{}.g()); }

//--- local-binding-static.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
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
  static auto [a, b] = std::pair<int32_t, int32_t>{3, 4};
  struct L { int32_t g() { return a * b; } };
  std::println("{}", L{}.g());
}

//--- local-binding-auto.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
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
  auto [a, b] = std::pair<int32_t, int32_t>{3, 4};
  struct L { int32_t g() { return a; } };
  return L{}.g();
}

//--- local-self-recursive-method.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
int main() { struct F { int32_t fib(int32_t n) { return n < 2 ? n : fib(n - 1) + fib(n - 2); } }; std::println("{}", F{}.fib(10)); }

//--- local-forward.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
int main() { struct B; B* p = nullptr; struct B { int32_t v = 3; }; B b{}; p = &b; std::println("{}", p->v); }

//--- local-elaborated.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
int main() { struct A { int32_t v = 1; } a; return a.v; }

//--- local-no-semi.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
int main() { struct A { int32_t v = 1; } return 0; }

//--- local-ctad.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template <typename T> struct Box { T v; };
int main() { struct A { int32_t k = 2; }; Box b{A{}}; std::println("{}", b.v.k); }

//--- local-requires-method.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template <typename T> int32_t f() { struct A { int32_t g() const requires (sizeof(T) == 4) { return 1; } }; return A{}.g(); }
int main() { return f<int32_t>() + f<double>(); }

//--- local-format.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
int main() { struct A { int32_t k = 2; }; std::println("{}", A{}); }

//--- local-param-type-name.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
int32_t f(int32_t n) { struct A { int32_t n = 0; int32_t set(int32_t n2) { n = n2; return n; } }; return A{}.set(n); }
int main() { std::println("{}", f(6)); }

//--- local-ref-to-local.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
int main() { int32_t x = 1; struct A { int32_t& r; void up() { ++r; } }; A a{x}; a.up(); std::println("{}", x); }

//--- local-mutual-nested.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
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
  struct G { struct A { A* a = nullptr; int32_t v = 1; }; struct B { A a; int32_t g() const { return a.v; } }; };
  G::B b{};
  std::println("{}", b.g());
}

//--- local-extern-inherit-std.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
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
  struct E : std::vector<int32_t> { int32_t total() const { int32_t t = 0; for (int32_t x : *this) t += x; return t; } };
  E e{}; e.push_back(3); e.push_back(4);
  std::println("{}", e.total());
}

//--- local-virtual-in-template.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct I { virtual ~I() {} virtual std::string name() const = 0; };
template <typename T> std::unique_ptr<I> make(T v) {
  struct Impl : I { T v; Impl(T x) : v{x} {} std::string name() const override { return std::format("{}", v); } };
  return std::make_unique<Impl>(v);
}
int main() { std::println("{} {}", make(3)->name(), make(2.5)->name()); }

//--- local-type-erasure-static.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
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
  struct Ops { static int32_t add(int32_t a, int32_t b) { return a + b; } static int32_t mul(int32_t a, int32_t b) { return a * b; } };
  std::array<int32_t (*)(int32_t, int32_t), 2> t{&Ops::add, &Ops::mul};
  std::println("{} {}", t[0](3, 4), t[1](3, 4));
}

//--- local-hash-key.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template <typename T> struct Holder { T v; };
int main() {
  struct A { int32_t k = 1; };
  { struct A { int32_t k = 2; }; Holder<A> h{A{}}; std::println("{}", h.v.k); }
  Holder<A> h{A{}}; std::println("{}", h.v.k);
}

//--- local-overload-two.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template <typename T> int32_t tag(T) { static int32_t n = 0; return ++n; }
int32_t f() { struct A { int32_t v = 0; }; return tag(A{}); }
int32_t g() { struct A { int32_t v = 0; }; return tag(A{}); }
int main() { std::println("{} {} {}", f(), f(), g()); }

//--- local-conv.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
int main() { struct A { int32_t v; A(int32_t x) : v{x} {} operator int32_t() const { return v; } }; A a = 3; int32_t k = a; std::println("{}", k); }

//--- local-delete.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
int main() { struct A { A() = default; A(const A&) = delete; }; A a{}; A b = a; return 0; }

//--- local-private-dtor.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
class P { ~P() {} public: static void run() { struct L { void k() { P p{}; } }; L{}.k(); std::println("ok"); } };
int main() { P::run(); }

//--- local-derive-owner.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
class C {
  int32_t p_ = 4;
protected:
  int32_t q_ = 6;
public:
  int32_t run() { struct D : C { int32_t g() { return p_ + q_; } }; return D{}.g(); }
};
int main() { std::println("{}", C{}.run()); }

//--- local-derived-owner-protected.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
class B { protected: int32_t q_ = 6; };
class C : public B { public: int32_t run() { struct L { int32_t g(const C& c) { return c.q_; } }; return L{}.g(*this); } };
int main() { std::println("{}", C{}.run()); }

//--- local-outside-access.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
class C { int32_t p_ = 4; };
int main() { struct L { int32_t g(const C& c) { return c.p_; } }; return L{}.g(C{}); }

//--- local-private-member-out.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
int main() { class L { int32_t p_ = 4; }; return L{}.p_; }

//--- local-enclosing-private-of-local.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
int main() { class L { int32_t p_ = 4; friend int main(); }; return 0; }

//--- local-this-in-local.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct S { int32_t v = 1; int32_t run() { struct L { int32_t v = 2; int32_t g() { return this->v; } }; return L{}.g() * 10 + v; } };
int main() { std::println("{}", S{}.run()); }

//--- local-lambda-ref-this.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct S { int32_t v = 1; int32_t run() { auto f = [&] { struct L { int32_t v = 2; int32_t g() { return this->v; } }; return L{}.g(); }; return f(); } };
int main() { std::println("{}", S{}.run()); }

//--- local-static-in-lambda-in-local.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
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
  static int32_t s = 1;
  struct L { int32_t g() { auto f = [](auto k) { struct M { int32_t q() { return ++s; } }; return M{}.q() + k; }; return f(10); } };
  std::println("{} {}", L{}.g(), s);
}

//--- local-template-owner.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template <typename T> struct V { T v; T run() { struct L { T w; T g(const V& o) const { return w + o.v; } }; return L{v}.g(*this); } };
int main() { std::println("{} {}", V<int32_t>{2}.run(), V<double>{0.25}.run()); }

//--- local-member-template-fn.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct V { template <typename U> U run(U u) { struct L { U w; U g() const { return w + w; } }; return L{u}.g(); } };
int main() { std::println("{} {}", V{}.run(2), V{}.run(0.25)); }

//--- local-consteval.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
int main() { struct A { static consteval int32_t sq(int32_t x) { return x * x; } }; constexpr int32_t k = A::sq(4); std::println("{}", k); }

//--- local-constexpr-obj.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
int main() { struct A { int32_t v; constexpr A(int32_t x) : v{x} {} constexpr int32_t g() const { return v; } }; constexpr A a{3}; static_assert(a.g() == 3); std::println("{}", a.v); }

//--- local-template-unused-body-error.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template <typename T> int32_t f() { struct A { int32_t g() { return T{}.nope; } }; return 0; }
int main() { return f<int32_t>(); }

//--- local-decltype-fn.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template <typename T> auto mk(T v) { struct A { T v; }; return A{v}; }
int main() { using R = decltype(mk(1)); R r{4}; std::println("{}", r.v); }

//--- local-optional-variant.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
int main() { struct A { int32_t k = 3; }; std::optional<A> o{A{}}; std::println("{}", o->k); }

//--- local-func.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
int main() { struct A { int32_t operator()(int32_t x) const { return x + 1; } }; std::function<int32_t(int32_t)> f = A{}; std::println("{}", f(2)); }

//--- local-alias-name.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
int main() { struct A { enum class K { P, Q }; }; using B = A; typename B::K k = B::K::Q; std::println("{}", k == A::K::Q); }

//--- local-anon-in-template.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
template <typename T> T f(T x) { struct A { bool k = true; union { T a; int64_t b; }; }; A a{.a = x}; return a.a; }
int main() { std::println("{} {}", f(2), f(1.5)); }

//--- local-member-init-order.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
int main() { struct A { int32_t a; int32_t b; A() : a{1}, b{a + 1} {} }; A x{}; std::println("{}", x.b); }

//--- local-uninit.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
int main() { struct A { int32_t a; }; A x; return 0; }

//--- local-attribute.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
int main() { struct [[nodiscard]] A { int32_t a = 1; }; auto f = [] { return A{}; }; f(); return 0; }

//--- local-constexpr-in-lambda.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
int main() { constexpr int32_t n = 7; auto f = [] { struct A { int32_t g() const { return n; } }; return A{}.g(); }; std::println("{}", f()); }

//--- local-class-named-as-fn.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
int32_t f() { return 3; }
int main() { struct f { int32_t v = 4; }; f x{}; std::println("{}", x.v); }

//--- local-param-name-type.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
struct Q { int32_t v = 1; };
int32_t g(Q Q) { struct L { int32_t z = 2; }; return Q.v + L{}.z; }
int main() { std::println("{}", g(Q{})); }

//--- local-default-arg-lambda-static.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
int main() { static int32_t s = 3; auto f = [](int32_t k = s) { return k; }; std::println("{}", f()); }

//--- local-default-arg-lambda-static2.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
int main() { static int32_t s = 3; auto g = [] { auto f = [](int32_t k = s) { return k; }; return f(); }; std::println("{}", g()); }

//--- local-default-arg-lambda-constexpr.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
int main() { static constexpr int32_t s = 3; constexpr int32_t t = 4; auto f = [](int32_t k = s, int32_t j = t) { return k + j; }; std::println("{}", f()); }

//--- local-default-arg-lambda-local.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
int main() { int32_t s = 3; auto f = [](int32_t k = s) { return k; }; std::println("{}", f()); }

//--- local-default-arg-class-static.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
int main() { static int32_t s = 3; struct A { int32_t f(int32_t k = s) { return k; } }; std::println("{}", A{}.f()); }

//--- local-default-arg-class-constexpr.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
int main() { static constexpr int32_t s = 3; constexpr int32_t t = 4; struct A { int32_t f(int32_t k = s, int32_t j = t) { return k + j; } }; std::println("{}", A{}.f()); }

//--- local-default-arg-class-sizeof.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
int main() { static int32_t s = 3; int32_t q = 1; struct A { size_t f(size_t k = sizeof(s) + sizeof(q)) { return k; } }; std::println("{}", A{}.f()); }

//--- local-operators.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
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
  struct V { int32_t x; V operator+(const V& o) const { return V{x + o.x}; } bool operator==(const V& o) const { return x == o.x; } };
  V a{1}; V b{2};
  std::println("{} {} {}", (a + b).x, a == b, a != b);
}

//--- local-error-in-an-unused-member.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
int main() { struct A { int32_t g() { return nope; } }; return 0; }

//--- local-friend-class3.cpp
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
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
  class A { friend class B; int32_t v = 3; };
  struct B { int32_t g(const A& a) { return a.v; } };
  std::println("{}", B{}.g(A{}));
}
