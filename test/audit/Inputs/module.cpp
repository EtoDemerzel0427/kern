// The C++ twins of test/audit/module.kn, for utils/audit.py --cxx.

//--- unit1-dotted/net.http.cppm
module;
#include <cstddef>
#include <cstdint>
#include <print>
export module net.http;
namespace net::http {
export int32_t get() { return 4; }
}
//--- unit1-dotted/net.cppm
module;
#include <cstddef>
#include <cstdint>
#include <print>
export module net;
namespace net {
export int32_t get() { return 3; }
}
//--- unit1-dotted/main.cpp
#include <cstddef>
#include <cstdint>
#include <print>
import net;
import net.http;
int main() {
    std::println("{} {}", net::get(), net::http::get());
    return 0;
}

//--- unit1-parent-is-not-imported/net.http.cppm
module;
#include <cstddef>
#include <cstdint>
#include <print>
export module net.http;
namespace net::http {
export int32_t get() { return 4; }
}
//--- unit1-parent-is-not-imported/net.cppm
module;
#include <cstddef>
#include <cstdint>
#include <print>
export module net;
namespace net {
export int32_t get() { return 3; }
}
//--- unit1-parent-is-not-imported/main.cpp
#include <cstddef>
#include <cstdint>
#include <print>
import net.http;
int main() {
    return net::get();
}

//--- unit1-several-files/geom.b.cppm
module;
#include <cstddef>
#include <cstdint>
#include <print>
export module geom:b;
namespace geom { int32_t side() { return 3; } }
//--- unit1-several-files/geom.cppm
module;
#include <cstddef>
#include <cstdint>
#include <print>
export module geom;
import :b;
namespace geom { export int32_t area() { return side() * side(); } }
//--- unit1-several-files/main.cpp
#include <cstddef>
#include <cstdint>
#include <print>
import geom;
int main() {
    std::println("{}", geom::area());
    return 0;
}

//--- unit1-declaration/geom.cppm
export module geom;
namespace geom { export int f() { return 0; } }
//--- unit1-declaration/main.cpp
import geom;
int main() {
    return geom::f();
}

//--- unit1-partition/geom.part.cppm
export module geom:part;
export int g() { return 0; }
//--- unit1-partition/geom.cppm
export module geom;
import :part;
namespace geom { export int f() { return g(); } }
//--- unit1-partition/main.cpp
import geom;
int main() {
    return geom::f();
}

//--- unit1-keyword/main.cpp
#include <cstddef>
#include <cstdint>
#include <print>
import class;
int main() {
    return 0;
}

//--- unit1-reserved-std/std.cppm
module;
#include <cstddef>
#include <cstdint>
#include <print>
export module std;
namespace std {
export int32_t f() { return 0; }
}
//--- unit1-reserved-std/main.cpp
#include <cstddef>
#include <cstdint>
#include <print>
int main() {
    return std::f();
}

//--- unit1-class-and-module/a.cppm
module;
#include <cstddef>
#include <cstdint>
#include <print>
export module a;
namespace a {
export struct b { static int32_t f() { return 1; } };
}
//--- unit1-class-and-module/a.b.cppm
module;
#include <cstddef>
#include <cstdint>
#include <print>
export module a.b;
namespace a::b {
export int32_t f() { return 2; }
}
//--- unit1-class-and-module/main.cpp
#include <cstddef>
#include <cstdint>
#include <print>
import a;
import a.b;
int main() {
    return a::b::f();
}

//--- unit1-name-of-a-module/geom.cppm
module;
#include <cstddef>
#include <cstdint>
#include <print>
export module geom;
namespace geom {
export int32_t f() { return 2; }
}
//--- unit1-name-of-a-module/main.cpp
#include <cstddef>
#include <cstdint>
#include <print>
import geom;
struct geom { static int32_t f() { return 1; } };
int main() {
    return geom::f();
}

//--- unit1-function-named-as-a-module/geom.cppm
module;
#include <cstddef>
#include <cstdint>
#include <print>
export module geom;
namespace geom {
export int32_t f() { return 2; }
}
//--- unit1-function-named-as-a-module/main.cpp
#include <cstddef>
#include <cstdint>
#include <print>
import geom;
int32_t geom() { return 1; }
int main() {
    std::println("{} {}", geom(), geom::f());
    return 0;
}

//--- unit1-local-named-as-a-module/geom.cppm
module;
#include <cstddef>
#include <cstdint>
#include <print>
export module geom;
namespace geom {
export int32_t f() { return 2; }
}
//--- unit1-local-named-as-a-module/main.cpp
#include <cstddef>
#include <cstdint>
#include <print>
import geom;
int main() {
    int32_t geom = 5;
    std::println("{} {}", geom::f(), geom);
    return 0;
}

//--- if1-kinds/lib.cppm
module;
#include <cstddef>
#include <cstdint>
#include <print>
export module lib;
namespace lib {
export int32_t f(int32_t x) { return x; }
export int32_t f(bool b) { return 20; }
export struct S { int32_t v = 3; };
export enum class E { A, B };
export using Id = int32_t;
export template <typename T> using Same = T;
export constexpr int32_t K = 4;
export constinit int32_t Count = 5;
export template <typename T> concept Small = sizeof(T) < 4;
export template <typename T> T twice(T x) { return x + x; }
export template <typename T> struct Box { T v; };
export template <typename T> constexpr size_t size_v = sizeof(T);
export int32_t count() { return Count; }
}
//--- if1-kinds/main.cpp
#include <cstddef>
#include <cstdint>
#include <print>
import lib;
template <lib::Small T> int32_t pick(T x) { return 1; }
template <typename T> int32_t pick(T x) { return 2; }
int main() {
    lib::Id a = lib::f(1);
    lib::Same<int32_t> b = lib::f(true);
    ++lib::Count;
    std::println("{} {} {} {}", a, b, lib::S{}.v, int32_t(lib::E::B));
    std::println("{} {} {}", lib::K, lib::count(), pick(true) * 10 + pick(1));
    std::println("{} {} {}", lib::twice(4), lib::Box<int32_t>{7}.v, lib::size_v<int64_t>);
    return 0;
}

//--- if1-block/lib.cppm
module;
#include <cstddef>
#include <cstdint>
#include <print>
export module lib;
namespace lib {
export {
int32_t f() { return 0; }
}
}
//--- if1-block/main.cpp
#include <cstddef>
#include <cstdint>
#include <print>
import lib;
int main() {
    return lib::f();
}

//--- if1-in-class/lib.cppm
module;
#include <cstddef>
#include <cstdint>
#include <print>
export module lib;
namespace lib {
export struct S {
    export int32_t f() const { return 0; }
};
}
//--- if1-in-class/main.cpp
#include <cstddef>
#include <cstdint>
#include <print>
import lib;
int main() {
    return 0;
}

//--- if1-in-function/lib.cppm
module;
#include <cstddef>
#include <cstdint>
#include <print>
export module lib;
namespace lib {
export int32_t f() {
    export int32_t x = 0;
    return 0;
}
}
//--- if1-in-function/main.cpp
#include <cstddef>
#include <cstdint>
#include <print>
import lib;
int main() {
    return 0;
}

//--- if1-twice/lib.cppm
module;
#include <cstddef>
#include <cstdint>
#include <print>
export module lib;
namespace lib {
export export int32_t f() { return 0; }
}
//--- if1-twice/main.cpp
#include <cstddef>
#include <cstdint>
#include <print>
import lib;
int main() {
    return 0;
}

//--- if1-order-of-specifiers/lib.cppm
module;
#include <cstddef>
#include <cstdint>
#include <print>
export module lib;
namespace lib {
constexpr export int32_t K = 0;
template <typename T> export int32_t f(T x) { return 0; }
}
//--- if1-order-of-specifiers/main.cpp
#include <cstddef>
#include <cstdint>
#include <print>
import lib;
int main() {
    return 0;
}

//--- if1-static-assert/lib.cppm
module;
#include <cstddef>
#include <cstdint>
#include <print>
export module lib;
namespace lib {
export static_assert(true);
}
//--- if1-static-assert/main.cpp
#include <cstddef>
#include <cstdint>
#include <print>
import lib;
int main() {
    return 0;
}

//--- if1-specialization/lib.cppm
module;
#include <cstddef>
#include <cstdint>
#include <print>
export module lib;
namespace lib {
export template <typename T> struct Box { int32_t v = 1; };
export template <> struct Box<bool> { int32_t v = 2; };
}
//--- if1-specialization/main.cpp
#include <cstddef>
#include <cstdint>
#include <print>
import lib;
int main() {
    return 0;
}

//--- if1-partial-specialization/lib.cppm
module;
#include <cstddef>
#include <cstdint>
#include <print>
export module lib;
namespace lib {
export template <typename T> struct Box { int32_t v = 1; };
export template <typename T> struct Box<T*> { int32_t v = 2; };
}
//--- if1-partial-specialization/main.cpp
#include <cstddef>
#include <cstdint>
#include <print>
import lib;
int main() {
    return 0;
}

//--- if1-specializations-come-along/lib.cppm
module;
#include <cstddef>
#include <cstdint>
#include <print>
export module lib;
namespace lib {
export template <typename T> struct Box { int32_t v = 1; };
template <typename T> struct Box<T*> { int32_t v = 2; };
template <> struct Box<bool> { int32_t v = 3; };
}
//--- if1-specializations-come-along/main.cpp
#include <cstddef>
#include <cstdint>
#include <print>
import lib;
struct Mine { };
template <> struct lib::Box<Mine> { int32_t v = 4; };
int main() {
    std::println("{} {} {} {}", lib::Box<int32_t>{}.v, lib::Box<int32_t*>{}.v, lib::Box<bool>{}.v, lib::Box<Mine>{}.v);
    return 0;
}

//--- if1-member-outside/lib.cppm
module;
#include <cstddef>
#include <cstdint>
#include <print>
export module lib;
namespace lib {
export struct S { int32_t f() const; };
export int32_t S::f() const { return 0; }
}
//--- if1-member-outside/main.cpp
#include <cstddef>
#include <cstdint>
#include <print>
import lib;
int main() {
    return 0;
}

//--- if1-static/lib.cppm
module;
#include <cstddef>
#include <cstdint>
#include <print>
export module lib;
namespace lib {
export static int32_t f() { return 0; }
}
//--- if1-static/main.cpp
#include <cstddef>
#include <cstdint>
#include <print>
import lib;
int main() {
    return 0;
}

//--- if1-extern-c/lib.cppm
module;
#include <cstddef>
#include <cstdint>
#include <print>
export module lib;
namespace lib {
export extern "C" int32_t abs(int32_t x);
}
//--- if1-extern-c/main.cpp
#include <cstddef>
#include <cstdint>
#include <print>
import lib;
int main() {
    std::println("{}", lib::abs(-3));
    return 0;
}

//--- if1-not-exported/lib.cppm
module;
#include <cstddef>
#include <cstdint>
#include <print>
export module lib;
namespace lib {
int32_t f() { return 0; }
struct S { int32_t v; };
template <typename T> T g(T x) { return x; }
constexpr int32_t K = 1;
enum class E { A };
using Id = int32_t;
template <typename T> concept C = true;
}
//--- if1-not-exported/main.cpp
#include <cstddef>
#include <cstdint>
#include <print>
import lib;
constinit lib::S s{1};
template <lib::C T> int32_t h(T x) { return 0; }
int main() {
    lib::Id i = 1;
    int32_t e = int32_t(lib::E::A);
    int32_t n = lib::K;
    int32_t m = lib::g(1);
    return lib::f();
}

//--- if5-alias-of-a-hidden-type/lib.cppm
module;
#include <cstddef>
#include <cstdint>
#include <print>
export module lib;
namespace lib {
struct Hidden { int32_t v = 6; };
export using Shown = Hidden;
}
//--- if5-alias-of-a-hidden-type/main.cpp
#include <cstddef>
#include <cstdint>
#include <print>
import lib;
int main() {
    lib::Shown s{};
    std::println("{}", s.v);
    return 0;
}

//--- if6-later-declaration/lib.cppm
module;
#include <cstddef>
#include <cstdint>
#include <print>
export module lib;
namespace lib {
export int32_t f();
int32_t f() { return 5; }
}
//--- if6-later-declaration/main.cpp
#include <cstddef>
#include <cstdint>
#include <print>
import lib;
int main() {
    std::println("{}", lib::f());
    return 0;
}

//--- if6-exported-later/lib.cppm
module;
#include <cstddef>
#include <cstdint>
#include <print>
export module lib;
namespace lib {
int32_t f();
export int32_t f() { return 0; }
}
//--- if6-exported-later/main.cpp
#include <cstddef>
#include <cstdint>
#include <print>
import lib;
int main() {
    return lib::f();
}

//--- if6-exported-later-in-another-file/lib.cppm
module;
#include <cstddef>
#include <cstdint>
#include <print>
export module lib;
namespace lib { export int32_t f(); }
//--- if6-exported-later-in-another-file/lib.cpp
module;
#include <cstddef>
#include <cstdint>
#include <print>
module lib;
namespace lib { int32_t f() { return 5; } }
//--- if6-exported-later-in-another-file/main.cpp
#include <cstddef>
#include <cstdint>
#include <print>
import lib;
int main() {
    std::println("{}", lib::f());
    return 0;
}

//--- if6-attributes-in-another-file/lib.cppm
module;
#include <cstddef>
#include <cstdint>
#include <print>
export module lib;
namespace lib {
export [[nodiscard]] int32_t f(int32_t x = 5);
export constexpr int32_t g();
int32_t f(int32_t x) { return x; }
constexpr int32_t g() { return 2; }
}
//--- if6-attributes-in-another-file/main.cpp
#include <cstddef>
#include <cstdint>
#include <print>
import lib;
int main() {
    std::println("{} {}", lib::f(), lib::g());
    return 0;
}

//--- if7-hidden-return-type/lib.cppm
module;
#include <cstddef>
#include <cstdint>
#include <print>
export module lib;
namespace lib {
struct Hidden { int32_t v = 6; int32_t twice() const { return 2 * v; } };
export Hidden make() { return Hidden{}; }
export int32_t take(Hidden h) { return h.v; }
}
//--- if7-hidden-return-type/main.cpp
#include <cstddef>
#include <cstdint>
#include <print>
import lib;
int main() {
    auto h = lib::make();
    using T = decltype(h);
    T other{8};
    std::println("{} {} {}", h.twice(), lib::take(lib::make()), other.v);
    return 0;
}

//--- if8-same-name-in-two-modules/a.cppm
module;
#include <cstddef>
#include <cstdint>
#include <print>
export module a;
namespace a {
int32_t f() { return 1; }
export int32_t fa() { return f(); }
}
//--- if8-same-name-in-two-modules/b.cppm
module;
#include <cstddef>
#include <cstdint>
#include <print>
export module b;
namespace b {
int32_t f() { return 2; }
export int32_t fb() { return f(); }
}
//--- if8-same-name-in-two-modules/main.cpp
#include <cstddef>
#include <cstdint>
#include <print>
import a;
import b;
int32_t f() { return 3; }
int main() {
    std::println("{} {} {}", a::fa(), b::fb(), f());
    return 0;
}

//--- if8-defined-elsewhere/lib.cppm
module;
#include <cstddef>
#include <cstdint>
#include <print>
export module lib;
namespace lib {
export int32_t f();
}
//--- if8-defined-elsewhere/main.cpp
#include <cstddef>
#include <cstdint>
#include <print>
import lib;
int32_t lib::f() { return 0; }
int main() {
    return lib::f();
}

//--- im1-after-a-declaration/lib.cppm
module;
#include <cstddef>
#include <cstdint>
#include <print>
export module lib;
namespace lib {
export int32_t f() { return 0; }
}
//--- im1-after-a-declaration/main.cpp
#include <cstddef>
#include <cstdint>
#include <print>
int32_t g() { return 0; }
import lib;
int main() {
    return g();
}

//--- im1-in-a-function/lib.cppm
module;
#include <cstddef>
#include <cstdint>
#include <print>
export module lib;
namespace lib {
export int32_t f() { return 0; }
}
//--- im1-in-a-function/main.cpp
#include <cstddef>
#include <cstdint>
#include <print>
int main() {
    import lib;
    return 0;
}

//--- im2-twice/lib.cppm
module;
#include <cstddef>
#include <cstdint>
#include <print>
export module lib;
namespace lib {
export int32_t f() { return 7; }
}
//--- im2-twice/main.cpp
#include <cstddef>
#include <cstdint>
#include <print>
import lib;
import lib;
int main() {
    std::println("{}", lib::f());
    return 0;
}

//--- im2-missing/lib.cppm
module;
#include <cstddef>
#include <cstdint>
#include <print>
export module lib;
namespace lib {
export int32_t f() { return 7; }
}
//--- im2-missing/main.cpp
#include <cstddef>
#include <cstdint>
#include <print>
import nothere;
int main() {
    return 0;
}

//--- im2-with-colons/a.b.cppm
module;
#include <cstddef>
#include <cstdint>
#include <print>
export module a.b;
namespace a::b {
export int32_t f() { return 0; }
}
//--- im2-with-colons/main.cpp
#include <cstddef>
#include <cstdint>
#include <print>
import a::b;
int main() {
    return 0;
}

//--- im2-attribute/lib.cppm
module;
#include <cstddef>
#include <cstdint>
#include <print>
export module lib;
namespace lib {
export int32_t f() { return 0; }
}
//--- im2-attribute/main.cpp
#include <cstddef>
#include <cstdint>
#include <print>
import lib [[deprecated]];
int main() {
    return 0;
}

//--- im3-header-unit/lib.cppm
module;
#include <cstddef>
#include <cstdint>
#include <print>
export module lib;
namespace lib {
export int32_t f() { return 0; }
}
//--- im3-header-unit/main.cpp
#include <cstddef>
#include <cstdint>
#include <print>
import <vector>;
import "a.h";
int main() {
    return 0;
}

//--- im7-reexport/base.cppm
export module base;
namespace base { export int f() { return 7; } }
//--- im7-reexport/lib.cppm
export module lib;
export import base;
//--- im7-reexport/main.cpp
import lib;
int main() {
    return base::f() - 7;
}

//--- im7-reexport-of-a-reexport/base.cppm
module;
#include <cstddef>
#include <cstdint>
#include <print>
export module base;
namespace base {
export int32_t f() { return 7; }
}
//--- im7-reexport-of-a-reexport/mid.cppm
module;
#include <cstddef>
#include <cstdint>
#include <print>
export module mid;
export import base;
namespace mid {
}
//--- im7-reexport-of-a-reexport/lib.cppm
module;
#include <cstddef>
#include <cstdint>
#include <print>
export module lib;
export import mid;
namespace lib {
export int32_t g() { return base::f(); }
}
//--- im7-reexport-of-a-reexport/main.cpp
#include <cstddef>
#include <cstdint>
#include <print>
import lib;
int main() {
    return base::f() - lib::g();
}

//--- im7-reexport-not-passed-on/base.cppm
module;
#include <cstddef>
#include <cstdint>
#include <print>
export module base;
namespace base {
export int32_t f() { return 7; }
}
//--- im7-reexport-not-passed-on/mid.cppm
module;
#include <cstddef>
#include <cstdint>
#include <print>
export module mid;
export import base;
namespace mid {
}
//--- im7-reexport-not-passed-on/lib.cppm
module;
#include <cstddef>
#include <cstdint>
#include <print>
export module lib;
import mid;
namespace lib {
export int32_t g() { return base::f(); }
}
//--- im7-reexport-not-passed-on/main.cpp
#include <cstddef>
#include <cstdint>
#include <print>
import lib;
int main() {
    return base::f();
}

//--- im7-not-transitive/base.cppm
module;
#include <cstddef>
#include <cstdint>
#include <print>
export module base;
namespace base {
export int32_t f() { return 7; }
}
//--- im7-not-transitive/lib.cppm
module;
#include <cstddef>
#include <cstdint>
#include <print>
export module lib;
import base;
namespace lib {
export int32_t g() { return base::f(); }
}
//--- im7-not-transitive/main.cpp
#include <cstddef>
#include <cstdint>
#include <print>
import lib;
int main() {
    return base::f();
}

//--- im8-each-file/base.cppm
export module base;
namespace base { export int f() { return 7; } }
//--- im8-each-file/lib.cppm
export module lib;
import base;
namespace lib { export int g() { return base::f(); } }
//--- im8-each-file/lib.cpp
module lib;
namespace lib { int h() { return base::f(); } }
//--- im8-each-file/main.cpp
import lib;
int main() {
    return 0;
}

//--- im9-itself/lib.cppm
module;
#include <cstddef>
#include <cstdint>
#include <print>
export module lib;
import lib;
namespace lib {
export int32_t f() { return 0; }
}
//--- im9-itself/main.cpp
#include <cstddef>
#include <cstdint>
#include <print>
import lib;
int main() {
    return lib::f();
}

//--- im10-cycle/a.cppm
module;
#include <cstddef>
#include <cstdint>
#include <print>
export module a;
import b;
namespace a {
export int32_t fa() { return 0; }
}
//--- im10-cycle/b.cppm
module;
#include <cstddef>
#include <cstdint>
#include <print>
export module b;
import a;
namespace b {
export int32_t fb() { return 0; }
}
//--- im10-cycle/main.cpp
#include <cstddef>
#include <cstdint>
#include <print>
import a;
int main() {
    return a::fa();
}

//--- im-name-without-module/lib.cppm
module;
#include <cstddef>
#include <cstdint>
#include <print>
export module lib;
namespace lib {
export int32_t area() { return 1; }
export struct Point { int32_t x; };
}
//--- im-name-without-module/main.cpp
#include <cstddef>
#include <cstdint>
#include <print>
import lib;
int main() {
    Point p{1};
    return area();
}

//--- frag-global/lib.cppm
module;
#include <cstddef>
#include <cstdint>
#include <print>
export module lib;
namespace lib { export int32_t f() { return 0; } }
//--- frag-global/main.cpp
import lib;
int main() {
    return lib::f();
}

//--- frag-private/lib.cppm
export module lib;
namespace lib { export int f(); }
module :private;
namespace lib { int f() { return 0; } }
//--- frag-private/main.cpp
import lib;
int main() {
    return lib::f();
}

//--- ctx1-hidden-helper/lib.cppm
module;
#include <cstddef>
#include <cstdint>
#include <print>
export module lib;
namespace lib {
int32_t helper(int32_t x) { return x + 1; }
struct Part { int32_t v; };
export template <typename T> T bump(T x) {
    Part p{helper(int32_t(x))};
    return T(p.v);
}
}
//--- ctx1-hidden-helper/main.cpp
#include <cstddef>
#include <cstdint>
#include <print>
import lib;
int32_t helper(int32_t x) { return 100; }
int main() {
    std::println("{}", lib::bump(int64_t(4)));
    return 0;
}

//--- ctx1-operators-of-the-argument/lib.cppm
module;
#include <cstddef>
#include <cstdint>
#include <print>
export module lib;
namespace lib {
export template <typename T> bool same(const T& a, const T& b) { return a == b; }
export template <typename T> T sum(const T& a, const T& b) { return a + b; }
}
//--- ctx1-operators-of-the-argument/main.cpp
#include <cstddef>
#include <cstdint>
#include <print>
import lib;
struct V { int32_t x; bool operator==(const V& o) const { return x == o.x; } };
V operator+(const V& a, const V& b) { return V{a.x + b.x}; }
int main() {
    std::println("{} {}", lib::same(V{1}, V{1}), lib::sum(V{1}, V{2}).x);
    return 0;
}

//--- reach-not-imported-class/base.cppm
module;
#include <cstddef>
#include <cstdint>
#include <print>
export module base;
namespace base {
export struct Vec {
    int32_t x = 1;
    enum class Kind { A, B };
    Kind kind() const { return Kind::B; }
};
export Vec operator+(const Vec& a, const Vec& b) { return Vec{a.x + b.x}; }
}
//--- reach-not-imported-class/lib.cppm
module;
#include <cstddef>
#include <cstdint>
#include <print>
export module lib;
import base;
namespace lib {
export base::Vec make() { return base::Vec{3}; }
}
//--- reach-not-imported-class/main.cpp
#include <cstddef>
#include <cstdint>
#include <print>
import lib;
int main() {
    auto v = lib::make();
    auto w = v + v;
    std::println("{} {}", w.x, int32_t(v.kind()));
    return 0;
}

//--- reach-hidden-operator/lib.cppm
module;
#include <cstddef>
#include <cstdint>
#include <print>
export module lib;
namespace lib {
export struct V { int32_t x; };
V operator+(const V& a, const V& b) { return V{a.x + b.x}; }
export V one() { return V{1}; }
}
//--- reach-hidden-operator/main.cpp
#include <cstddef>
#include <cstdint>
#include <print>
import lib;
int main() {
    return (lib::one() + lib::one()).x;
}

//--- main-in-a-module/lib.cppm
module;
#include <cstddef>
#include <cstdint>
#include <print>
export module lib;
namespace lib {
export int main() { return 1; }
}
//--- main-in-a-module/main.cpp
#include <cstddef>
#include <cstdint>
#include <print>
import lib;
int main() {
    return 0;
}

//--- main-exported/root.cppm
export module root;
export extern "C++" int main() { return 0; }
//--- main-exported/main.cpp
import root;

//--- unit-type-and-own-module/geom.cppm
module;
#include <cstddef>
#include <cstdint>
#include <print>
export module geom;
namespace geom {
export struct geom { int32_t v = 3; static int32_t f() { return 1; } };
export int32_t f() { return 2; }
int32_t g() { return geom::f(); }
export int32_t h() { return g(); }
}
//--- unit-type-and-own-module/main.cpp
#include <cstddef>
#include <cstdint>
#include <print>
import geom;
int main() {
    std::println("{} {} {} {}", geom::geom{}.v, geom::f(), geom::h(), geom::geom::f());
    return 0;
}

//--- unit-class-of-a-module-not-visible/a.cppm
module;
#include <cstddef>
#include <cstdint>
#include <print>
export module a;
namespace a {
struct b { int32_t v; };
export int32_t g() { return b{1}.v; }
}
//--- unit-class-of-a-module-not-visible/a.b.cppm
module;
#include <cstddef>
#include <cstdint>
#include <print>
export module a.b;
namespace a::b {
export int32_t f() { return 2; }
}
//--- unit-class-of-a-module-not-visible/main.cpp
#include <cstddef>
#include <cstdint>
#include <print>
import a;
import a.b;
int main() {
    std::println("{} {}", a::g(), a::b::f());
    return 0;
}

//--- ctx3-hidden-operator-in-a-template/base.cppm
module;
#include <cstddef>
#include <cstdint>
#include <print>
export module base;
namespace base {
export template <typename T> T sum(const T& a, const T& b) { return a + b; }
}
//--- ctx3-hidden-operator-in-a-template/lib.cppm
module;
#include <cstddef>
#include <cstdint>
#include <print>
export module lib;
import base;
namespace lib {
export struct V { int32_t x; };
V operator+(const V& a, const V& b) { return V{a.x + b.x}; }
export int32_t four() { return base::sum(V{1}, V{3}).x; }
export template <typename T> int32_t twice(T x) { return base::sum(V{x}, V{x}).x; }
}
//--- ctx3-hidden-operator-in-a-template/main.cpp
#include <cstddef>
#include <cstdint>
#include <print>
import lib;
int main() {
    std::println("{} {}", lib::four(), lib::twice(3));
    return 0;
}

//--- ctx3-hidden-operator-asked-from-outside/base.cppm
module;
#include <cstddef>
#include <cstdint>
#include <print>
export module base;
namespace base {
export template <typename T> T sum(const T& a, const T& b) { return a + b; }
}
//--- ctx3-hidden-operator-asked-from-outside/lib.cppm
module;
#include <cstddef>
#include <cstdint>
#include <print>
export module lib;
namespace lib {
export struct V { int32_t x; };
V operator+(const V& a, const V& b) { return V{a.x + b.x}; }
}
//--- ctx3-hidden-operator-asked-from-outside/main.cpp
#include <cstddef>
#include <cstdint>
#include <print>
import base;
import lib;
int main() {
    std::println("{}", base::sum(lib::V{1}, lib::V{3}).x);
    return 0;
}

//--- constraint-names/lib.cppm
module;
#include <cstddef>
#include <cstdint>
#include <print>
export module lib;
namespace lib {
template <typename T> concept Hidden = true;
}
//--- constraint-names/main.cpp
#include <cstddef>
#include <cstdint>
#include <print>
import lib;
template <lib::Hidden T> void f(T x) {}
template <typename T> requires lib::Nope<T> void g(T x) {}
template <Nope2 T> struct S {};
int main() {
    return 0;
}
