// The C++ twins of test/audit/lib-utility.kn, for utils/audit.py --cxx.

//--- unique-basics.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
using std::nullptr_t;
using std::size_t;
struct Plain { int32_t v; };
struct Shape { virtual int32_t area() const { return 0; } virtual ~Shape() {} };
struct Sq : Shape { int32_t s; Sq(int32_t a) : s{a} {} int32_t area() const override { return s * s; } ~Sq() override { std::println("~Sq"); } };
int main() {
    {
        auto a = std::make_unique<int32_t>(1);
        auto b = std::make_unique<int32_t>(2);
        std::println("{} {} {}", a == b, a != nullptr, (a < b) != (b < a));
    }
    {
        auto a = std::make_unique<int32_t>(1);
        std::println("{} {}", nullptr == a, std::hash<std::unique_ptr<int32_t>>{}(a) == std::hash<int32_t*>{}(a.get()));
    }
    {
        std::unique_ptr<Shape> p = std::make_unique<Sq>(3);
        std::println("{}", p->area());
        p = std::make_unique<Sq>(4);
        std::println("{}", p->area());
        p = nullptr;
        std::println("end");
    }
    {
        std::unique_ptr<int32_t> p{};
        p.reset();
        std::println("{} {}", p.get() == nullptr, bool(p));
    }
    {
        auto p = std::make_unique<Plain>(3);
        p->v += 1;
        std::println("{}", (*p).v);
    }
    {
        std::vector<std::unique_ptr<int32_t>> v{};
        v.push_back(std::make_unique<int32_t>(3));
        v.emplace_back(nullptr);
        std::println("{} {}", *v[0], v[1] == nullptr);
    }
    {
        std::unique_ptr<int32_t> a = std::make_unique<int32_t>(1);
        std::unique_ptr<int32_t>& r = a;
        a = std::move(r);
        std::println("{}", *a);
        a.swap(a);
        std::println("{}", *a);
    }
    return 0;
}

//--- unique-questions.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
using std::nullptr_t;
using std::size_t;
struct Shape { virtual int32_t area() const { return 0; } virtual ~Shape() {} };
struct Sq : Shape { int32_t s; Sq(int32_t a) : s{a} {} int32_t area() const override { return s * s; } ~Sq() override { std::println("~Sq"); } };
int main() {
    std::println("{} {} {}", std::convertible_to<std::unique_ptr<Sq>, std::unique_ptr<Shape>>, std::convertible_to<std::unique_ptr<Shape>, std::unique_ptr<Sq>>, std::convertible_to<int32_t*, std::unique_ptr<int32_t>>);
    std::println("{} {} {}", std::convertible_to<nullptr_t, std::unique_ptr<int32_t>>, std::copyable<std::unique_ptr<int32_t>>, std::movable<std::unique_ptr<int32_t>>);
    std::println("{} {}", sizeof(std::unique_ptr<int32_t>), sizeof(std::unique_ptr<int32_t, void (*)(int32_t*)>));
    std::println("{}", std::is_same_v<std::unique_ptr<int32_t>::element_type, int32_t> && std::is_same_v<std::unique_ptr<int32_t>::pointer, int32_t*>);
    return 0;
}

//--- unique-const.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
using std::nullptr_t;
using std::size_t;
int main() {
    {
        std::unique_ptr<const int32_t> p = std::make_unique<int32_t>(3);
        std::println("{}", *p);
    }
    return 0;
}

//--- unique-function-deleter.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
using std::nullptr_t;
using std::size_t;
void drop(int32_t* p) { std::println("free {}", *p); }
int main() {
    {
        int32_t x = 5;
        { std::unique_ptr<int32_t, void (*)(int32_t*)> p{&x, drop}; }
        { std::unique_ptr<int32_t, void (*)(int32_t*)> q{&x, &drop}; q.release(); }
        std::println("{}", x);
    }
    return 0;
}

//--- unique-no-deleter.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
using std::nullptr_t;
using std::size_t;
void drop(int32_t* p) {}
int main() {
    std::println("{} {}", std::default_initializable<std::unique_ptr<int32_t, void (*)(int32_t*)>>, std::constructible_from<std::unique_ptr<int32_t, void (*)(int32_t*)>, int32_t*>);
    return 0;
}

//--- unique-deleter.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
using std::nullptr_t;
using std::size_t;
struct D { int32_t n; D(int32_t n = 0) : n{n} {} void operator()(int32_t* p) { std::println("d{}", n); } };
int main() {
    {
        int32_t x = 1;
        int32_t y = 2;
        std::unique_ptr<int32_t, D> p{&x, D{1}};
        std::unique_ptr<int32_t, D> q{&y, D{2}};
        p = std::move(q);
        std::println("{} {}", p.get_deleter().n, *p);
        p.swap(q);
        std::println("{}", p == nullptr);
    }
    return 0;
}

//--- unique-void.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
using std::nullptr_t;
using std::size_t;
struct Cl { void operator()(void* p) const { std::println("close {}", p != nullptr); } };
int main() {
    {
        int32_t x = 5;
        { std::unique_ptr<void, Cl> p{&x}; }
        std::println("e");
    }
    return 0;
}

//--- unique-list.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
using std::nullptr_t;
using std::size_t;
struct R { std::unique_ptr<R> next; int32_t v; ~R() { std::println("R{}", v); } };
int main() {
    {
        std::unique_ptr<R> h{};
        for (int32_t i = 0; i < 3; ++i) { auto n = std::make_unique<R>(); n->v = i; n->next = std::move(h); h = std::move(n); }
        h = std::move(h->next);
        std::println("--");
    }
    return 0;
}

//--- unique-hash.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
using std::nullptr_t;
using std::size_t;
int main() {
    {
        std::unordered_set<std::unique_ptr<int32_t>> s{};
        s.insert(std::make_unique<int32_t>(3));
        std::println("{}", s.size());
    }
    return 0;
}

//--- unique-constexpr.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
using std::nullptr_t;
using std::size_t;
constexpr int32_t f() { auto p = std::make_unique<int32_t>(4); return *p; }
int main() {
    {
        static_assert(f() == 4);
        std::println("ok");
    }
    return 0;
}

//--- unique-errors.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
using std::nullptr_t;
using std::size_t;
int main() {
    int32_t x = 0;
    std::unique_ptr<int32_t, void (*)(int32_t*)> g{&x};
    std::unique_ptr<int32_t> h = &x;
    auto a = std::make_unique<int32_t>(1);
    std::unique_ptr<int32_t> b = a;
    return 0;
}

//--- utility-small.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
using std::nullptr_t;
using std::size_t;
int main() {
    {
        std::string a = "x";
        std::string b = std::exchange(a, "y");
        std::println("{} {}", a, b);
    }
    {
        int32_t x = 3;
        std::println("{}", std::is_same_v<decltype(std::as_const(x)), const int32_t&>);
    }
    {
        std::string s = "a";
        const std::string& r = std::as_const(s);
        std::println("{}", r);
    }
    std::println("{} {} {} {}", std::in_range<int8_t>(127), std::in_range<int8_t>(-129), std::in_range<uint64_t>(-1), std::in_range<int64_t>(std::numeric_limits<uint64_t>::max()));
    std::println("{} {} {}", std::in_range<uint32_t>(int64_t(4294967295)), std::in_range<int64_t>(std::numeric_limits<int64_t>::min()), std::in_range<int32_t>(uint32_t(1) << 31));
    return 0;
}

//--- pair-basics.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
using std::nullptr_t;
using std::size_t;
int main() {
    {
        std::pair p{1, 2.5};
        std::println("{} {}", std::get<0>(p), std::get<double>(p));
    }
    {
        std::pair<int32_t, int32_t> a{1, 2};
        std::pair<int32_t, int32_t> b{3, 4};
        a.swap(b);
        std::println("{} {}", a.first, b.second);
        std::swap(a, b);
        std::println("{}", a.first);
    }
    {
        std::pair<int32_t, std::string> p{};
        std::println("{} [{}]", p.first, p.second);
    }
    {
        int32_t x = 1;
        std::pair<int32_t&, int32_t> p{x, 2};
        p.first = 5;
        std::println("{}", x);
    }
    {
        int32_t a = 1;
        int32_t b = 2;
        std::pair<int32_t&, int32_t&> x{a, b};
        int32_t c = 3;
        int32_t d = 4;
        std::pair<int32_t&, int32_t&> y{c, d};
        x.swap(y);
        std::println("{} {} {} {}", a, b, c, d);
    }
    return 0;
}

//--- pair-convert.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
using std::nullptr_t;
using std::size_t;
struct Mo { int32_t v = 0; Mo(int32_t v = 0) : v{v} {} Mo(Mo&& o) : v{o.v} { o.v = -1; } Mo& operator=(Mo&& o) { v = o.v; o.v = -1; return *this; } };
void g(std::pair<int32_t, int32_t> x) { std::println("ints"); } void g(std::pair<std::string, int32_t> x) { std::println("str"); }
int main() {
    {
        std::pair<int32_t, Mo> p{1, Mo{3}};
        std::pair<int64_t, Mo> q = std::move(p);
        std::println("{} {}", q.second.v, p.second.v);
    }
    {
        std::pair<int32_t, int32_t> a{1, 2};
        std::pair<int64_t, int64_t> b{1, 2};
        std::println("{} {}", a == b, a < b);
    }
    {
        g(std::pair<int32_t, int32_t>{1, 2});
        g(std::pair<std::string, int32_t>{"a", 1});
        g(std::pair<int8_t, int32_t>{1, 2});
    }
    {
        std::unordered_map<std::string, int64_t> m{};
        std::pair<std::string, int32_t> p{"a", 3};
        m.insert(p);
        m.insert(std::make_pair(std::string("b"), 4));
        std::println("{} {}", m.size(), m.at("b"));
    }
    std::println("{} {}", std::convertible_to<std::pair<int32_t, Mo>&, std::pair<int64_t, Mo>>, std::convertible_to<std::tuple<int32_t>, std::tuple<int32_t, int32_t>>);
    return 0;
}

//--- pair-text.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
using std::nullptr_t;
using std::size_t;
int main() {
    {
        std::pair<int32_t, std::string_view> p{1, "a"};
        std::pair<int64_t, std::string> q = p;
        q = p;
        std::println("{} {}", q.first, q.second);
    }
    return 0;
}

//--- pair-literal.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
using std::nullptr_t;
using std::size_t;
int main() {
    {
        auto p = std::make_pair(1, "x");
        std::println("{} {}", p.first, std::is_same_v<decltype(p), std::pair<int32_t, const char*>>);
    }
    return 0;
}

//--- pair-references.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
using std::nullptr_t;
using std::size_t;
int main() {
    {
        std::string a = "p";
        std::string b = "q";
        std::pair<std::string&, std::string&> r{a, b};
        std::pair<std::string, std::string> v = std::move(r);
        std::println("[{}] [{}] {}", a, b, v.first);
    }
    return 0;
}

//--- tuple-basics.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
using std::nullptr_t;
using std::size_t;
struct Mo { int32_t v = 0; Mo(int32_t v = 0) : v{v} {} Mo(Mo&& o) : v{o.v} { o.v = -1; } Mo& operator=(Mo&& o) { v = o.v; o.v = -1; return *this; } };
struct NoDef { int32_t v; NoDef(int32_t a) : v{a} {} };
int main() {
    {
        std::tuple<int32_t, int32_t> a{1, 2};
        std::tuple<int64_t, int64_t> b{1, 3};
        std::println("{} {}", a == b, a < b);
    }
    {
        std::tuple<int32_t, int32_t> a{1, 2};
        std::tuple<int32_t, int32_t> b{1, 3};
        a.swap(b);
        std::println("{}", std::get<1>(a));
    }
    {
        std::tuple<> e{};
        std::println("{} {}", e == e, std::tuple_size_v<std::tuple<>>);
    }
    {
        const std::tuple<int32_t, Mo> t{1, Mo{2}};
        std::println("{} {}", std::get<0>(t), std::is_same_v<decltype(std::get<1>(t)), const Mo&>);
    }
    std::println("{}", std::is_same_v<std::tuple_element_t<1, const std::pair<int32_t, char>>, const char>);
    std::println("{}", std::is_same_v<std::tuple_element_t<1, std::array<int32_t, 3>>, int32_t> && std::tuple_size_v<std::array<int32_t, 3>> == 3);
    {
        std::tuple<int32_t, double> t{1, 2.5};
        auto [a, b] = t;
        auto& [c, d] = t;
        c = 7;
        std::println("{} {} {}", a, b, std::get<0>(t));
    }
    {
        std::tuple<int32_t> t{4};
        std::tuple<std::tuple<int32_t>> n{t};
        std::println("{}", std::get<0>(std::get<0>(n)));
    }
    std::println("{}", std::make_from_tuple<NoDef>(std::make_tuple(7)).v);
    return 0;
}

//--- tuple-convert.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
using std::nullptr_t;
using std::size_t;
struct Mo { int32_t v = 0; Mo(int32_t v = 0) : v{v} {} Mo(Mo&& o) : v{o.v} { o.v = -1; } Mo& operator=(Mo&& o) { v = o.v; o.v = -1; return *this; } };
int main() {
    {
        std::tuple<int32_t, Mo> p{1, Mo{3}};
        std::tuple<int64_t, Mo> q{std::move(p)};
        std::println("{} {}", std::get<1>(q).v, std::get<1>(p).v);
    }
    {
        std::tuple<int32_t, std::string> a = std::make_pair(1, "x");
        std::println("{}", std::get<1>(a));
    }
    {
        std::tuple<std::string, std::vector<int32_t>> t = std::make_tuple("ab", std::vector<int32_t>(size_t(2), 7));
        auto& [a, b] = t;
        std::println("{} {}", a, b[1]);
    }
    return 0;
}

//--- tuple-text.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
using std::nullptr_t;
using std::size_t;
int main() {
    {
        std::tuple<int32_t, std::string_view> p{1, "a"};
        std::tuple<int64_t, std::string> q = p;
        q = p;
        std::println("{} {}", std::get<0>(q), std::get<1>(q));
    }
    return 0;
}

//--- tie.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
using std::nullptr_t;
using std::size_t;
int main() {
    {
        int32_t a = 1;
        int32_t b = 2;
        std::tie(a, b) = std::make_tuple(3, 4);
        std::println("{} {}", a, b);
    }
    {
        int32_t a = 1;
        bool b = false;
        std::tie(a, b) = std::pair<int32_t, bool>{3, true};
        std::println("{} {}", a, b);
    }
    {
        int32_t a = 1;
        std::tie(std::ignore, a) = std::make_tuple(3, 4);
        std::println("{}", a);
    }
    {
        int32_t a = 1;
        std::string s{};
        std::tie(a, s) = std::make_tuple(3, "xy");
        std::println("{} {}", a, s);
    }
    {
        std::unordered_map<int32_t, int32_t> m{};
        bool fresh = false;
        std::unordered_map<int32_t, int32_t>::iterator it = m.end();
        std::tie(it, fresh) = m.insert(std::make_pair(1, 2));
        std::println("{} {}", it->second, fresh);
    }
    return 0;
}

//--- tie-order.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
using std::nullptr_t;
using std::size_t;
struct Q { int32_t x; int32_t y; auto operator<=>(const Q& o) const { return std::tie(x, y) <=> std::tie(o.x, o.y); } bool operator==(const Q& o) const { return std::tie(x, y) == std::tie(o.x, o.y); } };
int main() {
    std::println("{} {}", Q{1, 2} < Q{1, 3}, Q{1, 2} == Q{1, 2});
    return 0;
}

//--- tie-same-type.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
using std::nullptr_t;
using std::size_t;
int main() {
    {
        int32_t a = 1;
        int32_t b = 2;
        std::tie(a, b) = std::tuple<int32_t&, int32_t&>(b, a);
        std::println("{} {}", a, b);
    }
    return 0;
}

//--- tuple-cat.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
using std::nullptr_t;
using std::size_t;
int main() {
    {
        auto t = std::tuple_cat(std::make_tuple(1, 2.5), std::make_tuple(std::string("a")), std::make_pair(3, 'c'));
        std::println("{} {} {} {} {}", std::get<0>(t), std::get<1>(t), std::get<2>(t), std::get<3>(t), std::get<4>(t));
    }
    {
        auto t = std::tuple_cat();
        std::println("{}", std::tuple_size_v<decltype(t)>);
    }
    {
        auto t = std::forward_as_tuple(1, std::string("ab"));
        std::println("{}", std::is_same_v<decltype(t), std::tuple<int32_t&&, std::string&&>>);
    }
    {
        int32_t x = 1;
        std::string s = "ab";
        auto t = std::tuple<int32_t&, std::string&>(x, s);
        auto u = std::tuple_cat(t, std::make_tuple(3));
        std::get<0>(u) = 9;
        std::println("{} {}", x, std::is_same_v<decltype(u), std::tuple<int32_t&, std::string&, int32_t>>);
    }
    return 0;
}

//--- tuple-like.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
using std::nullptr_t;
using std::size_t;
int main() {
    {
        std::array<int32_t, 3> a{1, 2, 3};
        std::println("{} {}", std::get<1>(a), std::apply([](int32_t x, int32_t y, int32_t z) { return x + y + z; }, a));
    }
    std::println("{}", std::apply([](int32_t x, double y) { return x + int32_t(y); }, std::make_pair(1, 2.5)));
    {
        std::array<std::string, 2> a{"x", "y"};
        auto t = std::tuple_cat(a, std::make_tuple(1));
        auto s = std::get<0>(std::move(a));
        std::println("{} {} [{}]", std::get<1>(t), s, a[0]);
    }
    return 0;
}

//--- tuple-references.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
using std::nullptr_t;
using std::size_t;
struct Mo { int32_t v = 0; Mo(int32_t v = 0) : v{v} {} Mo(Mo&& o) : v{o.v} { o.v = -1; } Mo& operator=(Mo&& o) { v = o.v; o.v = -1; return *this; } };
int main() {
    {
        int32_t x = 1;
        std::tuple<int32_t&, Mo> t{x, Mo{5}};
        int32_t& r = std::get<0>(std::move(t));
        r = 3;
        Mo m = std::get<1>(std::move(t));
        std::println("{} {}", x, m.v);
    }
    {
        int32_t x = 1;
        std::apply([](int32_t& a, int32_t b) { a = b; }, std::tuple<int32_t&, int32_t>(x, 7));
        std::println("{}", x);
    }
    return 0;
}

//--- tuple-errors.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
using std::nullptr_t;
using std::size_t;
int main() {
    int32_t x = 0;
    std::tie(x) = std::make_tuple(1, 2);
    std::tie(x, x) = std::make_tuple(1, std::string("a"));
    std::pair<int32_t, int32_t> k = std::make_tuple(1, 2);
    std::get<int32_t>(std::make_pair(1, 2));
    std::as_const(std::string("a"));
    return 0;
}

//--- optional-questions.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
using std::nullptr_t;
using std::size_t;
struct Mo { int32_t v = 0; Mo(int32_t v = 0) : v{v} {} Mo(Mo&& o) : v{o.v} { o.v = -1; } Mo& operator=(Mo&& o) { v = o.v; o.v = -1; return *this; } };
struct Fixed { Fixed() {} Fixed(const Fixed&) = delete; Fixed& operator=(const Fixed&) = delete; };
struct NoDef { int32_t v; NoDef(int32_t a) : v{a} {} };
int main() {
    std::println("{} {} {}", std::copy_constructible<std::optional<Mo>>, std::copyable<std::optional<Mo>>, std::movable<std::optional<Mo>>);
    std::println("{} {}", std::copy_constructible<std::optional<Fixed>>, std::move_constructible<std::optional<Fixed>>);
    std::println("{} {}", std::is_trivially_copyable_v<std::optional<int32_t>>, std::is_trivially_copyable_v<std::variant<int32_t, float>>);
    std::println("{} {} {}", sizeof(std::optional<int32_t>), sizeof(std::expected<int64_t, int32_t>), sizeof(std::variant<int32_t, double>));
    std::println("{} {}", std::constructible_from<std::optional<NoDef>, int32_t>, std::convertible_to<int32_t, std::optional<NoDef>>);
    std::println("{}", std::three_way_comparable<std::optional<int32_t>>);
    return 0;
}

//--- optional-compare.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
using std::nullptr_t;
using std::size_t;
struct Eq { int32_t v; bool operator==(const Eq&) const = default; };
int main() {
    {
        std::optional<int32_t> o{3};
        std::println("{} {} {}", o == std::nullopt, o != std::nullopt, std::nullopt == o);
    }
    {
        std::optional<int32_t> o{3};
        std::println("{} {} {} {}", o == 3, o != 4, 3 == o, o < 5);
    }
    {
        std::optional<int32_t> o{};
        std::println("{} {} {} {}", o == 3, o < 5, 5 > o, o > 5);
    }
    {
        std::optional<int32_t> a{3};
        std::optional<int64_t> b{3};
        std::println("{} {}", a == b, a < b);
    }
    {
        std::optional<Eq> a{Eq{1}};
        std::println("{} {}", a == Eq{1}, a == a);
    }
    {
        std::optional<bool> o{false};
        std::println("{} {}", bool(o), o == false);
    }
    return 0;
}

//--- optional-convert.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
using std::nullptr_t;
using std::size_t;
void g(std::optional<int32_t> x) { std::println("int"); } void g(std::optional<std::string> x) { std::println("str"); }
int main() {
    {
        std::optional<int32_t> a{3};
        std::optional<int64_t> b{a};
        std::println("{}", *b);
    }
    {
        std::optional<int32_t> a{3};
        std::optional<int64_t> b = a;
        b = a;
        std::println("{}", *b);
    }
    {
        std::optional<std::string_view> a{"x"};
        std::optional<std::string> b{a};
        std::println("{}", *b);
    }
    {
        std::optional o{3};
        std::println("{}", *o);
    }
    {
        std::optional<std::string> a{};
        a = "abc";
        a = "de";
        std::println("{}", *a);
    }
    {
        std::optional<std::optional<int32_t>> o{std::optional<int32_t>{}};
        std::println("{} {}", o.has_value(), o->has_value());
    }
    {
        g(std::optional<int32_t>{3});
        g(std::optional<std::string>{"a"});
        g(3);
        g(std::string("x"));
        g(std::optional<int8_t>{3});
    }
    std::println("{} {}", std::constructible_from<std::optional<int32_t>, std::optional<std::string>>, std::convertible_to<std::expected<int32_t, int32_t>, std::expected<std::string, int32_t>>);
    return 0;
}

//--- optional-in-place.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
using std::nullptr_t;
using std::size_t;
struct Fixed { Fixed() {} Fixed(const Fixed&) = delete; Fixed& operator=(const Fixed&) = delete; };
struct Tr { int32_t v; Tr(int32_t a) : v{a} { std::println("make {}", v); } Tr(const Tr& o) : v{o.v} { std::println("copy {}", v); } Tr(Tr&& o) : v{o.v} { std::println("move {}", v); o.v = 0; }
  Tr& operator=(const Tr& o) { v = o.v; std::println("copy= {}", v); return *this; } Tr& operator=(Tr&& o) { v = o.v; std::println("move= {}", v); return *this; } ~Tr() { std::println("drop {}", v); } };
int main() {
    {
        std::optional<Tr> o{std::in_place, 3};
        std::println("{}", o->v);
    }
    {
        std::optional<Fixed> o{};
        o.emplace();
        std::println("{}", o.has_value());
    }
    {
        std::optional<Fixed> o{std::in_place};
        std::println("{}", o.has_value());
    }
    {
        std::optional<std::pair<int32_t, std::string>> o{std::in_place, 1, "a"};
        std::println("{} {}", o->first, o->second);
    }
    return 0;
}

//--- optional-assign.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
using std::nullptr_t;
using std::size_t;
struct Tr { int32_t v; Tr(int32_t a) : v{a} { std::println("make {}", v); } Tr(const Tr& o) : v{o.v} { std::println("copy {}", v); } Tr(Tr&& o) : v{o.v} { std::println("move {}", v); o.v = 0; }
  Tr& operator=(const Tr& o) { v = o.v; std::println("copy= {}", v); return *this; } Tr& operator=(Tr&& o) { v = o.v; std::println("move= {}", v); return *this; } ~Tr() { std::println("drop {}", v); } };
int main() {
    {
        std::optional<int32_t> a{1};
        std::optional<int32_t> b{};
        a.swap(b);
        std::println("{} {}", a.has_value(), *b);
    }
    {
        std::optional<int32_t> a{1};
        std::optional<int32_t> b{};
        std::swap(a, b);
        std::println("{} {}", a.has_value(), *b);
    }
    {
        std::optional<Tr> a{std::in_place, 1};
        std::optional<Tr> b{std::in_place, 2};
        a.swap(b);
    }
    {
        std::optional<Tr> a{Tr{1}};
        a = Tr{2};
        std::println("--");
        a = std::nullopt;
        std::println("--");
        a = Tr{3};
    }
    {
        std::optional<int32_t> a{1};
        a = 5;
        std::println("{}", *a);
    }
    {
        std::optional<int32_t> o{5};
        std::optional<int32_t>& r = o;
        o = r;
        o.swap(r);
        std::println("{}", *o);
        std::optional<std::string> s{"abc"};
        s = *s;
        std::println("{}", *s);
    }
    return 0;
}

//--- optional-moved.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
using std::nullptr_t;
using std::size_t;
struct Mo { int32_t v = 0; Mo(int32_t v = 0) : v{v} {} Mo(Mo&& o) : v{o.v} { o.v = -1; } Mo& operator=(Mo&& o) { v = o.v; o.v = -1; return *this; } };
struct Tr { int32_t v; Tr(int32_t a) : v{a} { std::println("make {}", v); } Tr(const Tr& o) : v{o.v} { std::println("copy {}", v); } Tr(Tr&& o) : v{o.v} { std::println("move {}", v); o.v = 0; }
  Tr& operator=(const Tr& o) { v = o.v; std::println("copy= {}", v); return *this; } Tr& operator=(Tr&& o) { v = o.v; std::println("move= {}", v); return *this; } ~Tr() { std::println("drop {}", v); } };
int main() {
    {
        std::optional<Mo> o{Mo{3}};
        Mo m = *std::move(o);
        std::println("{} {}", m.v, o->v);
    }
    {
        std::optional<Mo> o{Mo{3}};
        Mo m = std::move(*o);
        std::println("{} {}", m.v, o->v);
    }
    {
        std::optional<Mo> o{Mo{3}};
        Mo m = std::move(o).value();
        std::println("{} {}", m.v, o->v);
    }
    {
        std::optional<Mo> o{Mo{3}};
        Mo m = std::move(o).value_or(Mo{4});
        std::println("{}", m.v);
    }
    {
        std::optional<std::string> o{};
        std::println("{}", o.value_or("none"));
    }
    {
        std::optional<Tr> o{};
        Tr t = o.value_or(7);
        std::println("{}", t.v);
    }
    {
        std::optional<std::unique_ptr<int32_t>> o{std::make_unique<int32_t>(3)};
        auto p = std::move(o);
        std::println("{} {} {}", **p, o.has_value(), *o == nullptr);
        auto q = *std::move(p);
        std::println("{}", *q);
    }
    {
        std::vector<std::optional<std::unique_ptr<int32_t>>> v{};
        for (int32_t i = 0; i < 5; ++i) v.emplace_back(std::make_unique<int32_t>(i));
        std::println("{}", **v[4]);
    }
    return 0;
}

//--- optional-monadic.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
using std::nullptr_t;
using std::size_t;
struct Mo { int32_t v = 0; Mo(int32_t v = 0) : v{v} {} Mo(Mo&& o) : v{o.v} { o.v = -1; } Mo& operator=(Mo&& o) { v = o.v; o.v = -1; return *this; } };
int main() {
    {
        std::optional<Mo> o{Mo{3}};
        auto r = std::move(o).and_then([](Mo&& m) { return std::optional<int32_t>{m.v}; });
        std::println("{}", *r);
    }
    {
        std::optional<int32_t> o{};
        auto r = o.or_else([] { return std::optional<int32_t>{9}; });
        std::println("{}", *r);
    }
    return 0;
}

//--- optional-hash.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
using std::nullptr_t;
using std::size_t;
int main() {
    std::println("{}", std::hash<std::optional<int32_t>>{}(std::optional<int32_t>{3}) == std::hash<int32_t>{}(3));
    {
        std::unordered_set<std::optional<int32_t>> s{};
        s.insert(3);
        s.insert(std::nullopt);
        std::println("{}", s.size());
    }
    return 0;
}

//--- optional-constexpr.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
using std::nullptr_t;
using std::size_t;
constexpr int32_t f() { std::optional<std::string> o{std::in_place, "abc"}; o = "de"; std::optional<std::string> p{}; o.swap(p); std::expected<std::string, int32_t> e{std::unexpect, 3}; e = std::string("x"); e = std::unexpected<int32_t>(5); std::expected<std::string, int32_t> g{"q"}; g.swap(e); return int32_t(p->size()) + g.error() + int32_t(e->size()) + (o.has_value() ? 100 : 0); }
int main() {
    {
        constexpr std::optional<int32_t> o{4};
        static_assert(*o == 4 && o.value() == 4 && o.has_value());
        std::println("ok");
    }
    {
        static_assert(f() == 8);
        std::println("{}", f());
    }
    return 0;
}

//--- optional-braces.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
using std::nullptr_t;
using std::size_t;
struct Tr { int32_t v; Tr(int32_t a) : v{a} { std::println("make {}", v); } Tr(const Tr& o) : v{o.v} { std::println("copy {}", v); } Tr(Tr&& o) : v{o.v} { std::println("move {}", v); o.v = 0; }
  Tr& operator=(const Tr& o) { v = o.v; std::println("copy= {}", v); return *this; } Tr& operator=(Tr&& o) { v = o.v; std::println("move= {}", v); return *this; } ~Tr() { std::println("drop {}", v); } };
int main() {
    {
        std::optional<Tr> a{Tr{1}};
        a = {};
        std::println("{}", a.has_value());
    }
    return 0;
}

//--- optional-of-what.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
using std::nullptr_t;
using std::size_t;
int main() {
    std::optional<int32_t&> a{};
    std::optional<void> b{};
    std::optional<const int32_t> c{};
    return 0;
}

//--- optional-errors.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
using std::nullptr_t;
using std::size_t;
int main() {
    std::optional<std::unique_ptr<int32_t>> c{};
    auto d = c;
    std::optional<std::unique_ptr<int32_t>> e{};
    e = c;
    std::optional<int32_t> j = "abc";
    return 0;
}

//--- holds-itself.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
using std::nullptr_t;
using std::size_t;
struct Json { std::variant<int32_t, std::vector<Json>, std::string> v; };
struct Node { int32_t v = 0; std::optional<std::vector<Node>> kids{}; };
struct Tree { std::unique_ptr<Tree> l; std::unique_ptr<Tree> r; int32_t v = 0; };
int main() {
    {
        Json j{std::vector<Json>{}};
        std::get<1>(j.v).push_back(Json{3});
        Json k = j;
        k = j;
        std::println("{} {}", std::get<1>(k.v).size(), std::copyable<Json>);
    }
    {
        Node n{};
        n.kids.emplace();
        n.kids->push_back(Node{});
        Node m = n;
        std::println("{} {}", m.kids->size(), std::copyable<Node>);
    }
    {
        Tree t{};
        t.l = std::make_unique<Tree>();
        t.l->v = 4;
        Tree u = std::move(t);
        std::println("{} {} {}", u.l->v, t.l == nullptr, std::copyable<Tree>);
    }
    return 0;
}

//--- variant-questions.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
using std::nullptr_t;
using std::size_t;
struct Mo { int32_t v = 0; Mo(int32_t v = 0) : v{v} {} Mo(Mo&& o) : v{o.v} { o.v = -1; } Mo& operator=(Mo&& o) { v = o.v; o.v = -1; return *this; } };
struct NoDef { int32_t v; NoDef(int32_t a) : v{a} {} };
int main() {
    std::println("{} {}", std::copy_constructible<std::variant<int32_t, Mo>>, std::movable<std::variant<int32_t, Mo>>);
    std::println("{} {}", std::default_initializable<std::pair<NoDef, int32_t>>, std::default_initializable<std::variant<NoDef, int32_t>>);
    std::println("{} {}", std::constructible_from<std::variant<int32_t, int32_t>, int32_t>, std::constructible_from<std::variant<float>, int32_t>);
    std::println("{}", std::is_same_v<std::variant_alternative_t<1, const std::variant<int32_t, char>>, const char>);
    return 0;
}

//--- variant-use.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
using std::nullptr_t;
using std::size_t;
struct NoDef { int32_t v; NoDef(int32_t a) : v{a} {} };
struct Tr { int32_t v; Tr(int32_t a) : v{a} { std::println("make {}", v); } Tr(const Tr& o) : v{o.v} { std::println("copy {}", v); } Tr(Tr&& o) : v{o.v} { std::println("move {}", v); o.v = 0; }
  Tr& operator=(const Tr& o) { v = o.v; std::println("copy= {}", v); return *this; } Tr& operator=(Tr&& o) { v = o.v; std::println("move= {}", v); return *this; } ~Tr() { std::println("drop {}", v); } };
int main() {
    {
        std::variant<int32_t, std::string> v = "abc";
        std::println("{} {}", v.index(), std::get<std::string>(v));
        v = 3;
        std::println("{}", std::get<0>(v));
        v.emplace<std::string>("q");
        std::println("{}", std::holds_alternative<std::string>(v));
    }
    {
        std::variant<Tr, int32_t> v{std::in_place_index<0>, 1};
        v = Tr{2};
        std::println("--");
        v = 3;
        std::println("--");
        v = Tr{4};
        std::println("--");
    }
    {
        std::variant<std::monostate, NoDef> v{};
        std::println("{}", v.index());
    }
    {
        std::variant<int32_t, float> a{1};
        std::variant<int32_t, float> b{2.0f};
        std::println("{} {} {}", a < b, a == b, std::get_if<1>(&a) == nullptr);
        a.swap(b);
        std::println("{}", a.index());
    }
    {
        std::variant<int32_t, std::string> v{7};
        std::println("{}", std::visit([](const auto& x) { return sizeof(x) > 4; }, v));
    }
    std::println("{}", std::hash<std::monostate>{}(std::monostate{}) == std::hash<std::monostate>{}(std::monostate{}));
    {
        std::variant<std::unique_ptr<int32_t>, int32_t> v{std::make_unique<int32_t>(3)};
        auto w = std::move(v);
        std::println("{} {}", *std::get<0>(w), std::get<0>(v) == nullptr);
    }
    return 0;
}

//--- variant-errors.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
using std::nullptr_t;
using std::size_t;
struct Mo { int32_t v = 0; Mo(int32_t v = 0) : v{v} {} Mo(Mo&& o) : v{o.v} { o.v = -1; } Mo& operator=(Mo&& o) { v = o.v; o.v = -1; return *this; } };
int main() {
    std::variant<int32_t, Mo> e{};
    auto f = e;
    return 0;
}

//--- variant-equality.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
using std::nullptr_t;
using std::size_t;
struct Plain { int32_t v; };
static_assert(!std::equality_comparable<std::variant<Plain>>);
static_assert(!std::equality_comparable<std::expected<Plain, int32_t>>);
int main() { return 0; }

//--- expected-questions.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
using std::nullptr_t;
using std::size_t;
struct Fixed { Fixed() {} Fixed(const Fixed&) = delete; Fixed& operator=(const Fixed&) = delete; };
struct NoDef { int32_t v; NoDef(int32_t a) : v{a} {} };
enum class Er { a, b };
int main() {
    std::println("{} {}", std::move_constructible<std::variant<Fixed>>, std::move_constructible<std::expected<Fixed, int32_t>>);
    std::println("{} {}", std::default_initializable<std::expected<int32_t, int32_t>>, std::default_initializable<std::expected<NoDef, int32_t>>);
    std::println("{} {}", std::constructible_from<std::expected<NoDef, Er>, int32_t>, std::convertible_to<int32_t, std::expected<NoDef, Er>>);
    std::println("{} {}", std::is_same_v<std::expected<int32_t, Er>::value_type, int32_t>, std::is_same_v<std::expected<void, Er>::error_type, Er>);
    std::println("{} {}", std::constructible_from<std::expected<int32_t, std::string>, const char*>, std::convertible_to<const char*, std::expected<std::string, int32_t>>);
    {
        std::expected<bool, int32_t> x{false};
        std::println("{} {}", bool(x), *x);
    }
    return 0;
}

//--- expected-made.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
using std::nullptr_t;
using std::size_t;
struct Tr { int32_t v; Tr(int32_t a) : v{a} { std::println("make {}", v); } Tr(const Tr& o) : v{o.v} { std::println("copy {}", v); } Tr(Tr&& o) : v{o.v} { std::println("move {}", v); o.v = 0; }
  Tr& operator=(const Tr& o) { v = o.v; std::println("copy= {}", v); return *this; } Tr& operator=(Tr&& o) { v = o.v; std::println("move= {}", v); return *this; } ~Tr() { std::println("drop {}", v); } };
struct Shape { virtual int32_t area() const { return 0; } virtual ~Shape() {} };
struct Sq : Shape { int32_t s; Sq(int32_t a) : s{a} {} int32_t area() const override { return s * s; } ~Sq() override { std::println("~Sq"); } };
enum class Er { a, b };
std::expected<int64_t, std::string> f() { return std::unexpected("bad"); }
std::expected<std::unique_ptr<Shape>, int32_t> make() { return std::make_unique<Sq>(3); }
int main() {
    {
        using X = std::expected<int32_t, Er>;
        X x{};
        std::println("{} {}", x.has_value(), *x);
    }
    {
        using X = std::expected<int32_t, Er>;
        X x{std::unexpect, Er::b};
        std::println("{} {}", x.has_value(), x.error() == Er::b);
    }
    {
        using X = std::expected<Tr, std::string>;
        X x{std::in_place, 3};
        std::println("{}", x->v);
        X y{std::unexpect, "bad"};
        std::println("{}", y.error());
    }
    {
        auto x = f();
        std::println("{}", x.error());
    }
    {
        std::unexpected u{3};
        std::println("{}", u.error());
    }
    {
        std::expected<std::string, std::string> x{"v"};
        std::println("{}", x.has_value());
    }
    {
        auto e = make();
        std::println("{}", (*e)->area());
    }
    {
        std::expected<std::optional<int32_t>, int32_t> e{std::optional<int32_t>{}};
        std::println("{} {}", e.has_value(), e->has_value());
        std::expected<std::optional<int32_t>, int32_t> g{3};
        std::println("{}", **g);
    }
    return 0;
}

//--- expected-convert.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
using std::nullptr_t;
using std::size_t;
int main() {
    {
        std::expected<int32_t, int8_t> x{3};
        std::expected<int64_t, int32_t> y{x};
        std::println("{}", *y);
        y = x;
        std::expected<int64_t, int32_t> z = x;
        std::println("{}", *z);
    }
    return 0;
}

//--- expected-assign.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
using std::nullptr_t;
using std::size_t;
struct Tr { int32_t v; Tr(int32_t a) : v{a} { std::println("make {}", v); } Tr(const Tr& o) : v{o.v} { std::println("copy {}", v); } Tr(Tr&& o) : v{o.v} { std::println("move {}", v); o.v = 0; }
  Tr& operator=(const Tr& o) { v = o.v; std::println("copy= {}", v); return *this; } Tr& operator=(Tr&& o) { v = o.v; std::println("move= {}", v); return *this; } ~Tr() { std::println("drop {}", v); } };
int main() {
    {
        using X = std::expected<std::string, int32_t>;
        X x{"a"};
        X y{std::unexpected<int32_t>(5)};
        x.swap(y);
        std::println("{} {}", x.error(), *y);
        std::swap(x, y);
        std::println("{} {}", *x, y.error());
    }
    {
        using X = std::expected<Tr, int32_t>;
        X x{Tr{1}};
        x = Tr{2};
        std::println("--");
        x = std::unexpected<int32_t>(3);
        std::println("--");
        x = Tr{4};
        std::println("--");
    }
    {
        using X = std::expected<int32_t, Tr>;
        X x{1};
        x = std::unexpected<Tr>(Tr{2});
        std::println("--");
        x = std::unexpected<Tr>(Tr{3});
        std::println("--");
        x = 5;
    }
    {
        std::expected<std::string, int32_t> s{"abc"};
        auto& r = s;
        s = r;
        s = *s;
        std::println("{}", *s);
    }
    return 0;
}

//--- expected-values.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
using std::nullptr_t;
using std::size_t;
struct Mo { int32_t v = 0; Mo(int32_t v = 0) : v{v} {} Mo(Mo&& o) : v{o.v} { o.v = -1; } Mo& operator=(Mo&& o) { v = o.v; o.v = -1; return *this; } };
enum class Er { a, b };
int main() {
    {
        using X = std::expected<int32_t, std::string>;
        X x{3};
        std::println("{} {}", x == 3, x != 4);
        X y{std::unexpected<std::string>("e")};
        std::println("{} {}", y == 3, y == std::unexpected<std::string>("e"));
    }
    {
        using X = std::expected<int32_t, std::string>;
        X x{3};
        std::println("{}", x.error_or("none"));
        X y{std::unexpected<std::string>("e")};
        std::println("{} {}", y.error_or("none"), y.value_or(9));
    }
    {
        using X = std::expected<Mo, Mo>;
        X x{Mo{3}};
        Mo m = *std::move(x);
        std::println("{}", m.v);
        X y{std::unexpected<Mo>(Mo{5})};
        Mo e = std::move(y).error();
        std::println("{}", e.v);
    }
    {
        using X = std::expected<Mo, int32_t>;
        X x{Mo{3}};
        Mo m = std::move(x).value();
        std::println("{}", m.v);
        X y{std::unexpected<int32_t>(5)};
        Mo n = std::move(y).value_or(Mo{8});
        std::println("{}", n.v);
    }
    {
        std::unexpected<std::string> a{"x"};
        std::unexpected<std::string> b{"y"};
        std::println("{}", a == b);
        a.swap(b);
        std::println("{}", a.error());
    }
    {
        auto r = std::expected<int32_t, std::string>{3}.transform([](int32_t v) { return double(v); }).and_then([](double d) -> std::expected<int32_t, std::string> { return std::unexpected(std::string("no")); });
        std::println("{}", r.error());
    }
    {
        constexpr std::expected<int32_t, Er> x{4};
        static_assert(*x == 4 && x.value() == 4 && x.has_value());
        std::println("ok");
    }
    return 0;
}

//--- expected-void.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
using std::nullptr_t;
using std::size_t;
int main() {
    {
        using X = std::expected<void, std::string>;
        X x{};
        X y{std::unexpect, "e"};
        std::println("{} {}", x == y, y == std::unexpected<std::string>("e"));
        std::println("{} {}", x.error_or("none"), y.error_or("none"));
        x.swap(y);
        std::println("{} {}", x.error(), y.has_value());
    }
    return 0;
}

//--- expected-errors.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
using std::nullptr_t;
using std::size_t;
int main() {
    std::expected<int32_t&, int32_t> b{};
    std::expected<int32_t, std::string> i = std::unexpected(3);
    return 0;
}

//--- expected-copy.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
using std::nullptr_t;
using std::size_t;
struct Mo { int32_t v = 0; Mo(int32_t v = 0) : v{v} {} Mo(Mo&& o) : v{o.v} { o.v = -1; } Mo& operator=(Mo&& o) { v = o.v; o.v = -1; return *this; } };
static_assert(!std::copy_constructible<std::expected<Mo, int32_t>> && !std::copyable<std::expected<int32_t, Mo>>);
static_assert(std::movable<std::expected<Mo, Mo>>);
int main() { return 0; }

//--- expected-emplace.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
using std::nullptr_t;
using std::size_t;
struct Tr { int32_t v; Tr(int32_t a) : v{a} { std::println("make {}", v); } Tr(const Tr& o) : v{o.v} { std::println("copy {}", v); } Tr(Tr&& o) : v{o.v} { std::println("move {}", v); o.v = 0; }
  Tr& operator=(const Tr& o) { v = o.v; std::println("copy= {}", v); return *this; } Tr& operator=(Tr&& o) { v = o.v; std::println("move= {}", v); return *this; } ~Tr() { std::println("drop {}", v); } };
int main() {
    std::expected<Tr, std::string> x{std::in_place, 3};
    x.emplace(4);
    std::println("{}", x->v);
    return 0;
}
//> make 3
//> drop 3
//> make 4
//> 4
//> drop 4

//--- function-use.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
using std::nullptr_t;
using std::size_t;
struct Mo { int32_t v = 0; Mo(int32_t v = 0) : v{v} {} Mo(Mo&& o) : v{o.v} { o.v = -1; } Mo& operator=(Mo&& o) { v = o.v; o.v = -1; return *this; } };
int32_t add(int32_t a, int32_t b) { return a + b; }
struct Big { std::array<int64_t, 8> a{}; int32_t operator()() const { return int32_t(a[3]); } };
int main() {
    {
        std::function<int32_t(int32_t)> f = [](int32_t x) { return x + 1; };
        std::println("{}", f(2));
    }
    {
        std::function<void()> f{};
        std::println("{} {}", bool(f), f == nullptr);
        f = [] { std::println("hi"); };
        f();
        f = nullptr;
        std::println("{}", bool(f));
    }
    {
        std::function<int32_t(int32_t)> f = [n = 0](int32_t x) mutable { n += x; return n; };
        auto g = f;
        f(1);
        f(1);
        std::println("{} {}", f(1), g(1));
    }
    std::println("{} {}", std::constructible_from<std::function<void()>, int32_t>, std::constructible_from<std::function<int32_t()>, std::string (*)()>);
    std::println("{}", std::is_same_v<std::function<int32_t(char)>::result_type, int32_t>);
    {
        std::function<int64_t(int32_t, int32_t)> f = add;
        std::println("{}", f(2, 3));
        std::function<int64_t(int32_t, int32_t)> g{f};
        g.swap(f);
        std::println("{}", g(1, 1));
    }
    {
        std::function<void(Mo)> f = [](Mo m) { std::println("{}", m.v); };
        f(Mo{4});
    }
    {
        std::function<void(Mo&&)> f = [](Mo&& m) { std::println("{}", m.v); };
        f(Mo{4});
    }
    {
        std::function<int32_t&(int32_t&)> f = [](int32_t& x) -> int32_t& { return x; };
        int32_t a = 1;
        f(a) = 9;
        std::println("{}", a);
    }
    {
        Big b{};
        b.a[3] = 7;
        std::function<int32_t()> f = b;
        auto g = std::move(f);
        std::println("{} {}", g(), bool(f));
    }
    return 0;
}

//--- function-deduce.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
using std::nullptr_t;
using std::size_t;
int main() {
    std::function f = [](int32_t x) { return x + 1; };
    return 0;
}

//--- hash-types.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
using std::nullptr_t;
using std::size_t;
enum class Er { a, b };
int main() {
    {
        std::unordered_set<Er> s{};
        s.insert(Er::a);
        s.insert(Er::a);
        std::unordered_set<double> d{};
        d.insert(0.0);
        d.insert(-0.0);
        d.insert(1.5);
        std::unordered_set<const char*> c{};
        c.insert(nullptr);
        std::println("{} {} {}", s.size(), d.size(), c.size());
    }
    return 0;
}

//--- other-names.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
using std::nullptr_t;
using std::size_t;
int main() {
    int x = 1;
    auto b = std::ref(x);
    auto f = std::addressof(x);
    return b == *f ? 0 : 1;
}

//--- const-assignment.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
using std::nullptr_t;
using std::size_t;
struct Ref {
  int32_t* p;
  const Ref& operator=(int32_t v) const { *p = v; return *this; } Ref& operator=(double d) { *p = int32_t(d) + 100; return *this; } };
struct T { int32_t v; template <typename U> const T& operator=(const std::vector<U>& x) const { std::println("tmpl"); return *this; } };
struct N { int32_t v; N& operator=(int32_t x) { v = x; return *this; } };
struct Cc { int32_t v; Cc(int32_t v) : v{v} {} Cc(const Cc&) = default; const Cc& operator=(const Cc& o) const { std::println("cc"); return *this; } };
int main() {
    int32_t x = 0; const Ref r{&x}; r = 3; std::println("{}", x); Ref q{&x}; q = 4.0; std::println("{}", x);
    const T t{1}; t = std::vector<int32_t>{};
    const Cc a{1}; Cc b{2}; a = b; a = Cc{3}; b = a;
    return 0;
}

//--- constrained-constructors.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
using std::nullptr_t;
using std::size_t;
struct Small {
    int8_t v;
    Small(int8_t x) : v{x} {}
};
template <typename T>
struct Box {
    T v;
    Box(const T& x) : v{x} {}
    Box(T&& x) : v{x} {}
};
int main() {
    Small a{3};
    Box<int8_t> b{4};
    std::optional<int8_t> c{5};
    std::println("{} {} {}", int32_t(a.v), int32_t(b.v), int32_t(*c));
    return 0;
}

//--- friend-template-constraint.cpp
#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
using std::nullptr_t;
using std::size_t;
template <typename T> concept Small = sizeof(T) <= 4;
template <typename T> requires Small<T> && (sizeof(T) > 0) struct Peek;
template <typename T> requires requires(T t) { t + t; } struct Peek2;
class A {
    int32_t v = 7;
    template <typename T> requires Small<T> && (sizeof(T) > 0) friend struct Peek;
    template <typename T> requires requires(T t) { t + t; } friend struct Peek2;
    template <typename T> requires Small<T> friend int32_t see(const A& a, T) { return a.v; }
};
template <typename T> requires Small<T> && (sizeof(T) > 0) struct Peek { static int32_t f(const A& a) { return a.v; } };
template <typename T> requires requires(T t) { t + t; } struct Peek2 { static int32_t f(const A& a) { return a.v + 1; } };
int main() { A a{}; std::println("{} {} {}", Peek<int32_t>::f(a), Peek2<int32_t>::f(a), see(a, 1)); return 0; }
