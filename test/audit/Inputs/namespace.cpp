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
#include <algorithm>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <print>
#include <string>
#include <utility>
#include <vector>
namespace s = std;
namespace s2 = ::s;
namespace s = std;
int main() {
    namespace t = std;
    s::string a = "text";
    t::string b = s::move(a);
    s2::println("{}", b);
    return 0;
}

//--- alias-block/geom.cppm
module;
#include <algorithm>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <print>
#include <string>
#include <utility>
#include <vector>
export module geom;
namespace geom {
export int32_t f() { return 1; }
}
//--- alias-block/other.cppm
module;
#include <algorithm>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <print>
#include <string>
#include <utility>
#include <vector>
export module other;
namespace other {
export int32_t f() { return 2; }
}
//--- alias-block/main.cpp
#include <algorithm>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <print>
#include <string>
#include <utility>
#include <vector>
import geom;
import other;
namespace n = geom;
int main() {
    {
        namespace n = other;
        auto g = [] { return n::f(); };
        std::println("{} {}", n::f(), g());
    }
    std::println("{}", n::f());
    return 0;
}

//--- alias-another-target/geom.cppm
module;
#include <algorithm>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <print>
#include <string>
#include <utility>
#include <vector>
export module geom;
namespace geom {
export int32_t f() { return 1; }
}
//--- alias-another-target/other.cppm
module;
#include <algorithm>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <print>
#include <string>
#include <utility>
#include <vector>
export module other;
namespace other {
export int32_t f() { return 2; }
}
//--- alias-another-target/main.cpp
#include <algorithm>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <print>
#include <string>
#include <utility>
#include <vector>
import geom;
import other;
namespace n = geom;
namespace n = other;
int main() {
    namespace m = geom;
    namespace m = other;
    return 0;
}

//--- alias-of-nothing.cpp
#include <algorithm>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <print>
#include <string>
#include <utility>
#include <vector>
int32_t f() { return n::f(); }
namespace n = nothing;
int main() {
    return n::f();
}

//--- alias-named-as-a-type.cpp
#include <algorithm>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <print>
#include <string>
#include <utility>
#include <vector>
struct n { };
namespace n = std;
int main() {
    return 0;
}

//--- alias-in-class.cpp
#include <algorithm>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <print>
#include <string>
#include <utility>
#include <vector>
struct S {
    namespace n = std;
    using namespace std;
};
int main() {
    return 0;
}

//--- alias-each-file/lib.cppm
module;
#include <algorithm>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <print>
#include <string>
#include <utility>
#include <vector>
export module lib;
namespace lib {
namespace s = std;
export int32_t f(s::string t) { return int32_t(t.size()); }
}
//--- alias-each-file/main.cpp
#include <algorithm>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <print>
#include <string>
#include <utility>
#include <vector>
import lib;
int main() {
    lib::s::string t = "a";
    return 0;
}

//--- udir.cpp
#include <algorithm>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <print>
#include <string>
#include <utility>
#include <vector>
int main() {
    using namespace std;
    string a = "text";
    string b = move(a);
    println("{} {}", b, max(1, 2));
    static_assert(same_as<int32_t, int32_t>);
    return 0;
}

//--- udir-at-namespace-scope.cpp
#include <algorithm>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <print>
#include <string>
#include <utility>
#include <vector>
using namespace std;
int main() {
    return 0;
}

//--- udir-of-nothing.cpp
#include <algorithm>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <print>
#include <string>
#include <utility>
#include <vector>
int main() {
    using namespace nothing;
    return 0;
}

//--- udir-block/geom.cppm
module;
#include <algorithm>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <print>
#include <string>
#include <utility>
#include <vector>
export module geom;
namespace geom {
export int32_t f() { return 1; }
}
//--- udir-block/main.cpp
#include <algorithm>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <print>
#include <string>
#include <utility>
#include <vector>
import geom;
int main() {
    {
        using namespace geom;
        f();
    }
    return f();
}

//--- udir2-overloads/geom.cppm
module;
#include <algorithm>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <print>
#include <string>
#include <utility>
#include <vector>
export module geom;
namespace geom {
export int32_t f(int32_t a) { return a; }
export template <typename T> T twice(T a) { return a + a; }
}
//--- udir2-overloads/other.cppm
module;
#include <algorithm>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <print>
#include <string>
#include <utility>
#include <vector>
export module other;
namespace other {
export int32_t f(bool a) { return 100; }
}
//--- udir2-overloads/main.cpp
#include <algorithm>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <print>
#include <string>
#include <utility>
#include <vector>
import geom;
import other;
int32_t f(int32_t a, int32_t b) { return a * b; }
int main() {
    using namespace geom;
    using namespace other;
    std::println("{} {} {} {}", f(5), f(true), f(5, 6), twice(4));
    return 0;
}

//--- udir6-same-function/geom.cppm
module;
#include <algorithm>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <print>
#include <string>
#include <utility>
#include <vector>
export module geom;
namespace geom {
export int32_t f(int32_t a) { return a; }
}
//--- udir6-same-function/main.cpp
#include <algorithm>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <print>
#include <string>
#include <utility>
#include <vector>
import geom;
int32_t f(int32_t a) { return a; }
int main() {
    using namespace geom;
    return f(0);
}

//--- udir6-two-things/geom.cppm
module;
#include <algorithm>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <print>
#include <string>
#include <utility>
#include <vector>
export module geom;
namespace geom {
export struct P { int32_t x; };
export constexpr int32_t Side = 1;
}
//--- udir6-two-things/other.cppm
module;
#include <algorithm>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <print>
#include <string>
#include <utility>
#include <vector>
export module other;
namespace other {
export int32_t Side() { return 2; }
}
//--- udir6-two-things/main.cpp
#include <algorithm>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <print>
#include <string>
#include <utility>
#include <vector>
import geom;
import other;
struct P { int32_t x; };
int main() {
    using namespace geom;
    using namespace other;
    P p{1};
    int32_t a = Side;
    return 0;
}

//--- udir6-not-used/geom.cppm
module;
#include <algorithm>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <print>
#include <string>
#include <utility>
#include <vector>
export module geom;
namespace geom {
export struct P { int32_t x; };
}
//--- udir6-not-used/main.cpp
#include <algorithm>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <print>
#include <string>
#include <utility>
#include <vector>
import geom;
struct P { int32_t x; };
int main() {
    using namespace geom;
    return ::P{0}.x;
}

//--- udir3-local-names-first/geom.cppm
module;
#include <algorithm>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <print>
#include <string>
#include <utility>
#include <vector>
export module geom;
namespace geom {
export constexpr int32_t Side = 1;
export int32_t f() { return 1; }
}
//--- udir3-local-names-first/main.cpp
#include <algorithm>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <print>
#include <string>
#include <utility>
#include <vector>
import geom;
struct S {
    int32_t f() { return 2; }
    int32_t g() {
        using namespace geom;
        return f();
    }
};
int main() {
    int32_t Side = 3;
    using namespace geom;
    S s;
    std::println("{} {} {}", Side, s.g(), f());
    return 0;
}

//--- udir-hidden/geom.cppm
module;
#include <algorithm>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <print>
#include <string>
#include <utility>
#include <vector>
export module geom;
namespace geom {
int32_t f() { return 1; }
}
//--- udir-hidden/main.cpp
#include <algorithm>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <print>
#include <string>
#include <utility>
#include <vector>
import geom;
int main() {
    using namespace geom;
    return f();
}

//--- udir-lambda/geom.cppm
module;
#include <algorithm>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <print>
#include <string>
#include <utility>
#include <vector>
export module geom;
namespace geom {
export int32_t f(int32_t a) { return a; }
export constexpr int32_t Side = 7;
}
//--- udir-lambda/main.cpp
#include <algorithm>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <print>
#include <string>
#include <utility>
#include <vector>
import geom;
int main() {
    using namespace geom;
    auto g = [](auto x) { return [](auto y) { return f(y) + Side; }(x); };
    std::println("{}", g(1));
    return 0;
}

//--- udecl.cpp
#include <algorithm>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <print>
#include <string>
#include <utility>
#include <vector>
using std::string;
using std::println;
using std::move;
using std::same_as;
int main() {
    using std::vector;
    string a = "text";
    string b = move(a);
    vector<int32_t> v{{1, 2}};
    println("{} {}", b, v.size());
    static_assert(same_as<int32_t, int32_t>);
    return 0;
}

//--- udecl-kinds/geom.cppm
module;
#include <algorithm>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <print>
#include <string>
#include <utility>
#include <vector>
export module geom;
namespace geom {
export struct P { int32_t x; struct Q { int32_t y; }; };
export constexpr int32_t Side = 7;
export enum class Color { Red, Green };
export template <typename T> concept Small = sizeof(T) < 4;
export template <typename T> constexpr bool big_v = sizeof(T) >= 4;
export template <typename T> struct Box { T v; };
export using Id = int32_t;
}
//--- udecl-kinds/main.cpp
#include <algorithm>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <print>
#include <string>
#include <utility>
#include <vector>
import geom;
using geom::P;
using geom::Side;
using geom::Color;
using geom::Small;
using geom::big_v;
using geom::Box;
using geom::Id;
struct D : P {
    Q q;
};
template <Small T> int32_t f(T t) { return 1; }
int main() {
    P p{1};
    P::Q q{2};
    Box<Id> b{3};
    D d{P{1}, P::Q{4}};
    std::println("{} {} {} {} {}", p.x, q.y, b.v, d.q.y, Side);
    std::println("{} {} {}", Color::Green == geom::Color::Green, f('c'), big_v<int64_t>);
    return 0;
}

//--- udecl-overloads/geom.cppm
module;
#include <algorithm>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <print>
#include <string>
#include <utility>
#include <vector>
export module geom;
namespace geom {
export int32_t f(int32_t a) { return a; }
}
//--- udecl-overloads/other.cppm
module;
#include <algorithm>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <print>
#include <string>
#include <utility>
#include <vector>
export module other;
namespace other {
export int32_t f(bool a) { return 100; }
}
//--- udecl-overloads/main.cpp
#include <algorithm>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <print>
#include <string>
#include <utility>
#include <vector>
import geom;
import other;
int32_t f(int32_t a, int32_t b) { return a * b; }
using geom::f;
using other::f;
int main() {
    std::println("{} {} {}", f(5), f(true), f(5, 6));
    return 0;
}

//--- udecl-block-hides/geom.cppm
module;
#include <algorithm>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <print>
#include <string>
#include <utility>
#include <vector>
export module geom;
namespace geom {
export int32_t f(int32_t a) { return a; }
export constexpr int32_t Side = 7;
}
//--- udecl-block-hides/main.cpp
#include <algorithm>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <print>
#include <string>
#include <utility>
#include <vector>
import geom;
constexpr int32_t Side = 1;
int32_t f(int32_t a, int32_t b) { return a * b; }
int main() {
    {
        using geom::Side;
        std::println("{}", Side);
    }
    std::println("{}", Side);
    using geom::f;
    f(1);
    f(1, 2);
    return 0;
}

//--- udecl-lambda/geom.cppm
module;
#include <algorithm>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <print>
#include <string>
#include <utility>
#include <vector>
export module geom;
namespace geom {
export int32_t f(int32_t a) { return a; }
export constexpr int32_t Side = 7;
}
//--- udecl-lambda/main.cpp
#include <algorithm>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <print>
#include <string>
#include <utility>
#include <vector>
import geom;
int main() {
    using geom::f;
    using geom::Side;
    auto g = [](auto x) { return [](auto y) { return f(y) + Side; }(x); };
    std::println("{}", g(1));
    return 0;
}

//--- udecl-operator/geom.cppm
module;
#include <algorithm>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <print>
#include <string>
#include <utility>
#include <vector>
export module geom;
namespace geom {
export struct P { int32_t x; };
export P operator+(P a, P b) { return P{a.x + b.x}; }
}
//--- udecl-operator/main.cpp
#include <algorithm>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <print>
#include <string>
#include <utility>
#include <vector>
import geom;
using geom::operator+;
int main() {
    return 0;
}

//--- udecl1-several.cpp
#include <algorithm>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <print>
#include <string>
#include <utility>
#include <vector>
using std::string, std::vector;
int main() {
    return 0;
}

//--- udecl3-hidden/geom.cppm
module;
#include <algorithm>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <print>
#include <string>
#include <utility>
#include <vector>
export module geom;
namespace geom {
int32_t f() { return 1; }
}
//--- udecl3-hidden/main.cpp
#include <algorithm>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <print>
#include <string>
#include <utility>
#include <vector>
import geom;
using geom::f;
using geom::g;
int main() {
    return 0;
}

//--- udecl7-namespace/geom.deep.cppm
module;
#include <algorithm>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <print>
#include <string>
#include <utility>
#include <vector>
export module geom.deep;
namespace geom::deep {
export int32_t f() { return 1; }
}
//--- udecl7-namespace/main.cpp
#include <algorithm>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <print>
#include <string>
#include <utility>
#include <vector>
import geom.deep;
using geom::deep;
int main() {
    return 0;
}

//--- udecl8-twice/geom.cppm
module;
#include <algorithm>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <print>
#include <string>
#include <utility>
#include <vector>
export module geom;
namespace geom {
export int32_t f() { return 1; }
export constexpr int32_t Side = 7;
export struct P { int32_t x; };
}
//--- udecl8-twice/main.cpp
#include <algorithm>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <print>
#include <string>
#include <utility>
#include <vector>
import geom;
using geom::f;
using geom::f;
using geom::Side;
using geom::Side;
using geom::P;
using geom::P;
int main() {
    using geom::f;
    using geom::f;
    using geom::P;
    using geom::P;
    return f() - 1;
}

//--- udecl9-enumerator/geom.cppm
module;
#include <algorithm>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <print>
#include <string>
#include <utility>
#include <vector>
export module geom;
namespace geom {
export enum class Color { Red };
}
//--- udecl9-enumerator/main.cpp
#include <algorithm>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <print>
#include <string>
#include <utility>
#include <vector>
import geom;
using geom::Color::Red;
int main() {
    return 0;
}

//--- udecl10-clash/geom.cppm
module;
#include <algorithm>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <print>
#include <string>
#include <utility>
#include <vector>
export module geom;
namespace geom {
export struct P { int32_t x; };
export constexpr int32_t Side = 7;
export int32_t f() { return 1; }
}
//--- udecl10-clash/main.cpp
#include <algorithm>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <print>
#include <string>
#include <utility>
#include <vector>
import geom;
struct P { int32_t y; };
using geom::P;
int32_t Side() { return 1; }
using geom::Side;
struct f { };
using geom::f;
int main() {
    int32_t Side = 1;
    using geom::Side;
    return 0;
}

//--- udecl10-clash-of-two/geom.cppm
module;
#include <algorithm>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <print>
#include <string>
#include <utility>
#include <vector>
export module geom;
namespace geom {
export struct P { int32_t x; };
}
//--- udecl10-clash-of-two/other.cppm
module;
#include <algorithm>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <print>
#include <string>
#include <utility>
#include <vector>
export module other;
namespace other {
export struct P { int32_t x; };
}
//--- udecl10-clash-of-two/main.cpp
#include <algorithm>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <print>
#include <string>
#include <utility>
#include <vector>
import geom;
import other;
using geom::P;
using other::P;
int main() {
    return 0;
}

//--- udecl11-same-parameters/geom.cppm
module;
#include <algorithm>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <print>
#include <string>
#include <utility>
#include <vector>
export module geom;
namespace geom {
export int32_t f(int32_t a) { return a; }
export template <typename T> T twice(T a) { return a + a; }
}
//--- udecl11-same-parameters/main.cpp
#include <algorithm>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <print>
#include <string>
#include <utility>
#include <vector>
import geom;
int32_t f(int32_t b) { return b; }
using geom::f;
int main() {
    return 0;
}

//--- udecl11-two-modules/geom.cppm
module;
#include <algorithm>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <print>
#include <string>
#include <utility>
#include <vector>
export module geom;
namespace geom {
export int32_t f(int32_t a) { return a; }
}
//--- udecl11-two-modules/other.cppm
module;
#include <algorithm>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <print>
#include <string>
#include <utility>
#include <vector>
export module other;
namespace other {
export int32_t f(int32_t a) { return a; }
}
//--- udecl11-two-modules/main.cpp
#include <algorithm>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <print>
#include <string>
#include <utility>
#include <vector>
import geom;
import other;
using geom::f;
using other::f;
int main() {
    return f(0);
}

//--- udecl-exported/geom.cppm
module;
#include <algorithm>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <print>
#include <string>
#include <utility>
#include <vector>
export module geom;
namespace geom {
export int32_t f(int32_t a) { return a; }
export struct P { int32_t x; };
export template <typename T> T twice(T a) { return a + a; }
}
//--- udecl-exported/lib.cppm
module;
#include <algorithm>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <print>
#include <string>
#include <utility>
#include <vector>
export module lib;
import geom;
namespace lib {
export using geom::f;
export using geom::P;
using geom::twice;
export int32_t f(int32_t a, int32_t b) { return a * b; }
export template <typename T> T four(T a) { return twice(twice(a)); }
}
//--- udecl-exported/main.cpp
#include <algorithm>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <print>
#include <string>
#include <utility>
#include <vector>
import lib;
int main() {
    lib::P p{1};
    std::println("{} {} {} {}", p.x, lib::f(2), lib::f(3, 4), lib::four(5));
    return 0;
}

//--- udecl-not-exported/geom.cppm
module;
#include <algorithm>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <print>
#include <string>
#include <utility>
#include <vector>
export module geom;
namespace geom {
export int32_t f(int32_t a) { return a; }
export struct P { int32_t x; };
}
//--- udecl-not-exported/lib.cppm
module;
#include <algorithm>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <print>
#include <string>
#include <utility>
#include <vector>
export module lib;
import geom;
namespace lib {
using geom::f;
using geom::P;
}
//--- udecl-not-exported/main.cpp
#include <algorithm>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <print>
#include <string>
#include <utility>
#include <vector>
import lib;
int main() {
    lib::P p{1};
    return lib::f(0);
}

//--- udecl-specialize/geom.cppm
module;
#include <algorithm>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <print>
#include <string>
#include <utility>
#include <vector>
export module geom;
namespace geom {
export template <typename T> struct Box { T v; };
}
//--- udecl-specialize/main.cpp
#include <algorithm>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <print>
#include <string>
#include <utility>
#include <vector>
import geom;
struct S { };
using geom::Box;
template <> struct Box<S> { };
int main() {
    return 0;
}

//--- udecl-define-member/geom.cppm
module;
#include <algorithm>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <print>
#include <string>
#include <utility>
#include <vector>
export module geom;
namespace geom {
export struct P { int32_t f(); };
}
//--- udecl-define-member/main.cpp
#include <algorithm>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <print>
#include <string>
#include <utility>
#include <vector>
import geom;
using geom::P;
int32_t P::f() { return 1; }
int main() {
    return 0;
}

//--- udecl-own.cpp
#include <algorithm>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <print>
#include <string>
#include <utility>
#include <vector>
int32_t f() { return 0; }
using ::f;
int main() {
    using ::f;
    return f();
}

//--- udecl-member-comes-first.cpp
#include <algorithm>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <print>
#include <string>
#include <utility>
#include <vector>
using std::move;
struct M {
    int32_t move(int32_t a, int32_t b) { return a + b; }
    int32_t g() { return move(3, 4); }
};
struct N : M {
    int32_t h() {
        auto f = [this] { return move(1, 2); };
        return f();
    }
};
int main() {
    std::string s = "text";
    std::string t = move(s);
    std::println("{} {} {}", t, M{}.g(), N{}.h());
    return 0;
}

//--- udecl-own-move.cpp
#include <algorithm>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <print>
#include <string>
#include <utility>
#include <vector>
struct T { };
int32_t move(T t) { return 1; }
using std::move;
int main() {
    return 0;
}

//--- udecl-std-constraint.cpp
#include <algorithm>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <print>
#include <string>
#include <utility>
#include <vector>
using std::convertible_to;
template <std::convertible_to<int32_t> T> int32_t f(T t) { return 1; }
template <std::same_as<int32_t> T> int32_t f(T t) { return 2; }
int32_t g(convertible_to<int32_t> auto t) { return 3; }
int main() {
    std::println("{} {}", f(int16_t(1)), g(1));
    return f(std::string{});
}

//--- udecl-named-as-in-std/phys.cppm
module;
#include <algorithm>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <print>
#include <string>
#include <utility>
#include <vector>
export module phys;
namespace phys {
export struct Body { int32_t x; };
export int32_t move(Body b, int32_t by) { return b.x + by; }
export template <typename T> concept same_as = sizeof(T) == 4;
}
//--- udecl-named-as-in-std/main.cpp
#include <algorithm>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <print>
#include <string>
#include <utility>
#include <vector>
import phys;
using phys::same_as;
template <same_as T> int32_t f(T t) { return 7; }
int32_t here() {
    using phys::move;
    return move(phys::Body{1}, 2);
}
int32_t nearer() {
    using namespace std;
    {
        using phys::move;
        return move(phys::Body{1}, 3);
    }
}
int32_t whole() {
    using namespace phys;
    return move(Body{1}, 4);
}
using phys::move;
int main() {
    std::println("{} {} {}", here(), nearer(), whole());
    std::println("{} {}", move(phys::Body{1}, 5), f(1));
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
    D d{3};
    return d.v - 3;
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
