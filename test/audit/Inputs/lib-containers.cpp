// The C++ twins of test/audit/lib-containers.kn, for utils/audit.py --cxx.

//--- vector-made.cpp
#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <flat_map>
#include <flat_set>
#include <format>
#include <functional>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
#include <initializer_list>
#include <deque>
#include <queue>
#include <stack>
#include <list>
#include <map>
#include <set>
using std::nullptr_t;
using std::size_t;
int main() {
    {
        std::vector<int32_t> v = {1, 2, 3};
        std::vector<int32_t> w{v.begin(), v.end()};
        std::println("{}", w);
    }
    {
        std::vector<int32_t> v = {1, 2, 3};
        std::vector<int64_t> w{std::from_range, v};
        std::println("{}", w);
    }
    {
        std::vector v = {1, 2, 3};
        std::println("{}", v);
    }
    {
        std::vector<int32_t> a = {1, 2};
        std::vector v{a};
        std::println("{}", v);
    }
    {
        std::vector<int32_t> v = {1, 2, 3};
        v.resize(5);
        v.resize(6, 4);
        std::println("{}", v);
        v.clear();
        std::println("{}", v.empty());
    }
    {
        std::vector<int32_t> v = {1, 2};
        auto [a, b] = std::pair{v, v};
        std::println("{} {}", a, b);
    }
    {
        std::vector<std::string> v = {"a", "b"};
        std::println("{}", std::vector<std::string>{v.begin(), v.end()});
    }
    return 0;
}

//--- vector-change.cpp
#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <flat_map>
#include <flat_set>
#include <format>
#include <functional>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
#include <initializer_list>
#include <deque>
#include <queue>
#include <stack>
#include <list>
#include <map>
#include <set>
using std::nullptr_t;
using std::size_t;
int main() {
    {
        std::vector<int32_t> v = {1, 2, 3};
        v.insert(v.begin() + 1, 9);
        v.erase(v.begin(), v.begin() + 2);
        std::println("{} {}", v, *v.insert(v.end(), 5));
    }
    {
        std::vector<int32_t> v = {1, 2, 3};
        std::vector<int32_t> w = {8, 9};
        v.insert(v.begin() + 1, w.begin(), w.end());
        std::println("{}", v);
    }
    {
        std::vector<int32_t> v = {1, 2, 3};
        v.insert(v.begin() + 1, 2, 8);
        std::println("{}", v);
    }
    {
        std::vector<int32_t> v = {1, 2, 3};
        std::println("{}", *v.emplace(v.begin() + 1, 8));
        std::println("{}", v);
    }
    {
        std::vector<int32_t> v = {1, 2, 3};
        std::vector<int32_t> w = {8, 9};
        v.append_range(w);
        v.insert_range(v.begin(), w);
        std::println("{}", v);
        v.assign_range(w);
        std::println("{}", v);
    }
    {
        std::vector<std::string> v;
        std::string s = "ab";
        v.emplace(v.end(), s);
        v.emplace(v.begin(), v[0]);
        v.emplace(v.begin() + 1, std::move(v[1]));
        std::println("{}", v);
    }
    {
        std::vector<int32_t> v = {1, 2};
        std::vector<int32_t> w = {3};
        v.insert(v.begin() + 1, 3, v[0]);
        v.assign(4, v[1]);
        std::println("{}", v);
    }
    return 0;
}

//--- vector-own-elements.cpp
#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <flat_map>
#include <flat_set>
#include <format>
#include <functional>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
#include <initializer_list>
#include <deque>
#include <queue>
#include <stack>
#include <list>
#include <map>
#include <set>
using std::nullptr_t;
using std::size_t;
int main() {
    {
        std::vector<std::string> v = {"a", "b"};
        v.insert(v.begin(), v[1]);
        v.insert(v.begin(), v[2]);
        v.push_back(v[0]);
        std::println("{}", v);
    }
    {
        std::vector<std::string> v = {"a", "b"};
        v.reserve(8);
        v.insert(v.begin(), v[1]);
        v.emplace(v.begin(), v[2]);
        std::println("{}", v);
    }
    return 0;
}

//--- vector-ranges.cpp
#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <flat_map>
#include <flat_set>
#include <format>
#include <functional>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
#include <initializer_list>
#include <deque>
#include <queue>
#include <stack>
#include <list>
#include <map>
#include <set>
using std::nullptr_t;
using std::size_t;
int main() {
    {
        std::vector<std::string> v = {"a", "b"};
        v.append_range(v);
        v.insert_range(v.begin() + 1, std::vector<std::string>{std::from_range, v});
        std::println("{}", v);
        std::unordered_set<std::string> u{std::from_range, v};
        std::println("{}", u.size());
    }
    {
        std::unordered_set<int32_t> u = {5};
        std::vector<int64_t> v{std::from_range, u};
        v.append_range(u);
        v.insert_range(v.begin(), u);
        std::println("{}", v);
    }
    return 0;
}

//--- vector-ask.cpp
#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <flat_map>
#include <flat_set>
#include <format>
#include <functional>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
#include <initializer_list>
#include <deque>
#include <queue>
#include <stack>
#include <list>
#include <map>
#include <set>
using std::nullptr_t;
using std::size_t;
int main() {
    {
        std::vector<int32_t> v = {1, 2, 3};
        std::vector<int32_t>::difference_type d = v.end() - v.begin();
        std::println("{}", d);
    }
    {
        std::vector<int32_t> v = {1, 2, 3};
        std::println("{} {}", v < std::vector<int32_t>{}, v == v);
        std::vector<int32_t> w = {1, 3};
        std::println("{} {}", v < w, w > v);
    }
    {
        std::vector<bool> v = {true, false};
        v[0] = false;
        std::println("{}", v);
    }
    {
        std::vector<int32_t> v;
        v.reserve(10);
        std::println("{} {}", v.capacity(), v.size());
        v.push_back(1);
        v.shrink_to_fit();
        std::println("{}", v.capacity());
    }
    {
        std::vector<int32_t> v = {3, 1, 2};
        const auto& c = v;
        std::println("{} {} {}", c.front(), c.back(), *c.data());
        static_assert(std::is_same_v<decltype(c[0]), const int32_t&>);
    }
    {
        std::vector<int32_t> v;
        std::println("{} {}", v.begin() == v.end(), v.data() == nullptr);
        v.erase(v.begin(), v.end());
    }
    {
        std::vector<int32_t> v = {1, 2};
        const std::vector<int32_t>* p = &v;
        std::println("{}", (*p)[1]);
    }
    return 0;
}

//--- vector-moved-elements.cpp
#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <flat_map>
#include <flat_set>
#include <format>
#include <functional>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
#include <initializer_list>
#include <deque>
#include <queue>
#include <stack>
#include <list>
#include <map>
#include <set>
using std::nullptr_t;
using std::size_t;
struct Fixed { Fixed() {} Fixed(const Fixed&) = delete; Fixed& operator=(const Fixed&) = delete; };
struct P { int32_t x; int32_t y; };
int main() {
    {
        std::vector<P> v;
        v.emplace_back(1, 2);
        std::println("{}", v[0].y);
    }
    {
        std::vector<Fixed> v{3};
        std::println("{}", v.size());
    }
    return 0;
}

//--- vector-copies.cpp
#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <flat_map>
#include <flat_set>
#include <format>
#include <functional>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
#include <initializer_list>
#include <deque>
#include <queue>
#include <stack>
#include <list>
#include <map>
#include <set>
using std::nullptr_t;
using std::size_t;
struct Tr { int32_t v; Tr(int32_t a) : v{a} { std::println("make {}", v); } Tr(const Tr& o) : v{o.v} { std::println("copy {}", v); } Tr(Tr&& o) : v{o.v} { std::println("move {}", v); o.v = 0; }
  Tr& operator=(const Tr& o) { v = o.v; std::println("copy= {}", v); return *this; } Tr& operator=(Tr&& o) { v = o.v; std::println("move= {}", v); return *this; } ~Tr() { std::println("drop {}", v); } };
int main() {
    std::vector<Tr> v;
    v.reserve(3);
    v.emplace_back(1);
    v.emplace_back(2);
    std::vector<Tr> w;
    w.reserve(2);
    w.emplace_back(7);
    std::println("--");
    w = v;
    std::println("--");
    v.pop_back();
    v = std::move(w);
    std::println("-- {} {}", v.size(), w.size());
    v.pop_back();
    v.pop_back();
    return 0;
}

//--- vector-erase.cpp
#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <flat_map>
#include <flat_set>
#include <format>
#include <functional>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
#include <initializer_list>
#include <deque>
#include <queue>
#include <stack>
#include <list>
#include <map>
#include <set>
using std::nullptr_t;
using std::size_t;
int main() {
    {
        std::vector<int32_t> v = {1, 2, 3, 2};
        size_t n = std::erase(v, 2);
        std::println("{} {}", v, n);
        n = std::erase_if(v, [](int32_t x) { return x > 2; });
        std::println("{} {}", v, n);
    }
    return 0;
}

//--- vector-constexpr.cpp
#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <flat_map>
#include <flat_set>
#include <format>
#include <functional>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
#include <initializer_list>
#include <deque>
#include <queue>
#include <stack>
#include <list>
#include <map>
#include <set>
using std::nullptr_t;
using std::size_t;
constexpr int32_t f() { std::vector<int32_t> v; for (int32_t i = 0; i < 9; ++i) { v.push_back(i); } v.erase(v.begin() + 2); v.insert(v.begin(), 5); int32_t s = 0; for (int32_t x : v) { s = s * 3 + x; } return s; }
int main() {
    {
        constexpr int32_t x = f();
        std::println("{}", x);
    }
    return 0;
}

//--- vector-constexpr-ranges.cpp
#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <flat_map>
#include <flat_set>
#include <format>
#include <functional>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
#include <initializer_list>
#include <deque>
#include <queue>
#include <stack>
#include <list>
#include <map>
#include <set>
using std::nullptr_t;
using std::size_t;
constexpr int32_t f() { std::vector<std::string> v = {"a", "b"}; v.append_range(v); v.insert_range(v.begin(), std::vector<std::string>{std::from_range, v}); v.insert(v.begin(), 2, v[1]); v.emplace(v.begin(), "zz"); std::erase(v, "a"); int32_t n = 0; for (auto it = v.rbegin(); it != v.rend(); ++it) { n = n * 3 + int32_t(it->size()); } return n; }
int main() {
    {
        constexpr int32_t x = f();
        std::println("{} {}", x, f());
    }
    return 0;
}

//--- vector-index.cpp
#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <flat_map>
#include <flat_set>
#include <format>
#include <functional>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
#include <initializer_list>
#include <deque>
#include <queue>
#include <stack>
#include <list>
#include <map>
#include <set>
using std::nullptr_t;
using std::size_t;
int main() {
    std::vector<int32_t> v = {1}; std::println("{}", v[3]);
    return 0;
}

//--- vector-pop-empty.cpp
#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <flat_map>
#include <flat_set>
#include <format>
#include <functional>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
#include <initializer_list>
#include <deque>
#include <queue>
#include <stack>
#include <list>
#include <map>
#include <set>
using std::nullptr_t;
using std::size_t;
int main() {
    std::vector<int32_t> v = {1}; v.pop_back(); v.erase(v.end()); std::println("x");
    return 0;
}

//--- vector-too-long.cpp
#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <flat_map>
#include <flat_set>
#include <format>
#include <functional>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
#include <initializer_list>
#include <deque>
#include <queue>
#include <stack>
#include <list>
#include <map>
#include <set>
using std::nullptr_t;
using std::size_t;
int main() {
    std::vector<int32_t> v; v.reserve(size_t(1) << 62);
    return 0;
}

//--- vector-errors.cpp
#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <flat_map>
#include <flat_set>
#include <format>
#include <functional>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
#include <initializer_list>
#include <deque>
#include <queue>
#include <stack>
#include <list>
#include <map>
#include <set>
using std::nullptr_t;
using std::size_t;
struct Plain { int32_t v; };
struct NoDef { int32_t v; NoDef(int32_t a) : v{a} {} };
int main() {
    std::vector<NoDef> d{size_t(3)};
    std::vector<int32_t> n = {1}; n.append_range(3);
    std::vector<std::string> s; n.append_range(s);
    std::vector<Plain> p = {Plain{1}}; std::erase_if(p, 3);
    n.push_front(1);
    return 0;
}

//--- vector-braces.cpp
#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <flat_map>
#include <flat_set>
#include <format>
#include <functional>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
#include <initializer_list>
#include <deque>
#include <queue>
#include <stack>
#include <list>
#include <map>
#include <set>
using std::nullptr_t;
using std::size_t;
int main() {
    std::vector<int32_t> v{3, 5};
    std::println("{}", v);
    return 0;
}

//--- vector-braces-errors.cpp
#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <flat_map>
#include <flat_set>
#include <format>
#include <functional>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
#include <initializer_list>
#include <deque>
#include <queue>
#include <stack>
#include <list>
#include <map>
#include <set>
using std::nullptr_t;
using std::size_t;
int main() {
    std::vector<int32_t> v{1, 2, 3};
    std::vector<std::string> w{"a", "b"};
    std::unordered_set<int32_t> s{1, 2};
    std::flat_set<std::string> f{"b", "a"};
    return 0;
}

//--- vector-list-argument.cpp
#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <flat_map>
#include <flat_set>
#include <format>
#include <functional>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
#include <initializer_list>
#include <deque>
#include <queue>
#include <stack>
#include <list>
#include <map>
#include <set>
using std::nullptr_t;
using std::size_t;
int main() {
    std::vector<int32_t> v = {1, 2, 3};
    v = {4, 5};
    v.assign({1, 2});
    return 0;
}

//--- vector-list-written.cpp
#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <flat_map>
#include <flat_set>
#include <format>
#include <functional>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
#include <initializer_list>
#include <deque>
#include <queue>
#include <stack>
#include <list>
#include <map>
#include <set>
using std::nullptr_t;
using std::size_t;
int main() {
    std::vector<int32_t> v = {1, 2, 3};
    v = std::vector<int32_t>{{4, 5}};
    v.append_range(std::vector<int32_t>{{6, 7}});
    std::println("{}", v);
    return 0;
}

//--- vector-emplace-count.cpp
#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <flat_map>
#include <flat_set>
#include <format>
#include <functional>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
#include <initializer_list>
#include <deque>
#include <queue>
#include <stack>
#include <list>
#include <map>
#include <set>
using std::nullptr_t;
using std::size_t;
int main() {
    std::vector<std::vector<int32_t>> v;
    v.emplace_back(size_t(3));
    v.emplace_back(size_t(2), 7);
    std::println("{}", v);
    return 0;
}

//--- array-use.cpp
#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <flat_map>
#include <flat_set>
#include <format>
#include <functional>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
#include <initializer_list>
#include <deque>
#include <queue>
#include <stack>
#include <list>
#include <map>
#include <set>
using std::nullptr_t;
using std::size_t;
struct Mo { int32_t v = 0; Mo(int32_t v = 0) : v{v} {} Mo(Mo&& o) : v{o.v} { o.v = -1; } Mo& operator=(Mo&& o) { v = o.v; o.v = -1; return *this; } };
int main() {
    {
        std::array<int32_t, 3> a = {1, 2, 3};
        constexpr size_t n = a.size();
        std::array<int32_t, a.size()> b{};
        std::println("{} {}", n, b);
    }
    {
        constexpr std::array<int32_t, 3> a = {1, 2, 3};
        static_assert(a[1] == 2);
        static_assert(std::get<2>(a) == 3);
        static_assert(a.front() == 1);
    }
    {
        std::array<int32_t, 3> a = {1, 2, 3};
        for (auto it = a.rbegin(); it != a.rend(); ++it) { std::print("{} ", *it); }
    }
    {
        std::array<int32_t, 3> a = {1, 2, 3};
        auto [x, y, z] = a;
        std::println("{} {} {}", x, y, z);
        auto& [p, q, r] = a;
        p = 9;
        std::println("{}", a);
    }
    {
        std::array<int32_t, 0> a = {};
        std::println("{} {}", a.empty(), a.begin() == a.end());
    }
    {
        std::array<int32_t, 3> a = {1, 2};
        a.fill(4);
        std::println("{}", a);
    }
    {
        std::array a = {1, 2, 3};
        static_assert(std::tuple_size_v<decltype(a)> == 3);
        static_assert(std::is_same_v<std::tuple_element_t<0, decltype(a)>, int32_t>);
    }
    {
        std::array<std::string, 2> a = {"x", "y"};
        std::println("{}", std::get<1>(std::move(a)));
        std::apply([](auto& x, auto& y) { std::println("{} {}", x, y); }, a);
    }
    {
        std::array<Mo, 2> a;
        a[0] = Mo{3};
        auto b = std::move(a);
        std::println("{}", b[0].v);
    }
    return 0;
}

//--- array-elements.cpp
#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <flat_map>
#include <flat_set>
#include <format>
#include <functional>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
#include <initializer_list>
#include <deque>
#include <queue>
#include <stack>
#include <list>
#include <map>
#include <set>
using std::nullptr_t;
using std::size_t;
struct Tr { int32_t v; Tr(int32_t a) : v{a} { std::println("make {}", v); } Tr(const Tr& o) : v{o.v} { std::println("copy {}", v); } Tr(Tr&& o) : v{o.v} { std::println("move {}", v); o.v = 0; }
  Tr& operator=(const Tr& o) { v = o.v; std::println("copy= {}", v); return *this; } Tr& operator=(Tr&& o) { v = o.v; std::println("move= {}", v); return *this; } ~Tr() { std::println("drop {}", v); } };
int main() {
    {
        std::array<Tr, 2> a = {Tr{1}, Tr{2}};
        std::println("--");
        auto b = a;
        std::println("--");
        b = std::move(a);
        std::println("--");
    }
    return 0;
}

//--- array-compare.cpp
#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <flat_map>
#include <flat_set>
#include <format>
#include <functional>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
#include <initializer_list>
#include <deque>
#include <queue>
#include <stack>
#include <list>
#include <map>
#include <set>
using std::nullptr_t;
using std::size_t;
int main() {
    std::array<int32_t, 3> a = {1, 2, 3};
    std::array<int32_t, 3> b = {1, 2, 4};
    std::println("{} {} {}", a < b, a == b, a.size());
    std::swap(a, b);
    a.swap(b);
    std::println("{} {}", a, b);
    static_assert(std::is_trivially_copyable_v<std::array<int32_t, 4>>);
    static_assert(sizeof(std::array<int32_t, 4>) == 16);
    static_assert(!std::convertible_to<std::array<int32_t, 4>, int32_t*>);
    return 0;
}

//--- array-index.cpp
#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <flat_map>
#include <flat_set>
#include <format>
#include <functional>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
#include <initializer_list>
#include <deque>
#include <queue>
#include <stack>
#include <list>
#include <map>
#include <set>
using std::nullptr_t;
using std::size_t;
int main() {
    std::array<int32_t, 3> a = {3, 1, 2}; std::println("{}", a[3]);
    return 0;
}

//--- array-errors.cpp
#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <flat_map>
#include <flat_set>
#include <format>
#include <functional>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
#include <initializer_list>
#include <deque>
#include <queue>
#include <stack>
#include <list>
#include <map>
#include <set>
using std::nullptr_t;
using std::size_t;
int main() {
    std::array<int32_t, 2> a = {1, 2, 3};
    std::array<int32_t, 3> b = {3, 1, 2}; int32_t c = std::get<3>(b);
    return 0;
}

//--- array-made.cpp
#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <flat_map>
#include <flat_set>
#include <format>
#include <functional>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
#include <initializer_list>
#include <deque>
#include <queue>
#include <stack>
#include <list>
#include <map>
#include <set>
using std::nullptr_t;
using std::size_t;
int main() {
    std::array<int32_t, 3> a;
    auto b = std::to_array({1, 2, 3});
    std::array<std::array<int32_t, 2>, 2> c = {{{1, 2}, {3, 4}}};
    return 0;
}

//--- span-use.cpp
#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <flat_map>
#include <flat_set>
#include <format>
#include <functional>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
#include <initializer_list>
#include <deque>
#include <queue>
#include <stack>
#include <list>
#include <map>
#include <set>
using std::nullptr_t;
using std::size_t;
int main() {
    {
        std::array<int32_t, 3> a = {1, 2, 3};
        std::span<int32_t> s = a;
        s[0] = 5;
        std::println("{} {}", a, s.size_bytes());
    }
    {
        std::vector<int32_t> v = {1, 2, 3};
        std::span<int32_t> s{v.begin(), v.end()};
        std::println("{}", s.subspan(1));
        std::println("{}", s.subspan(1, 1));
        std::println("{} {}", s.first(2), s.last(1));
    }
    {
        std::vector<int32_t> v = {1, 2, 3};
        std::span<const int32_t> s = v;
        std::span<const int32_t> t = s;
        std::println("{} {}", s.data() == t.data(), s.back());
    }
    {
        std::vector<int32_t> v = {1, 2, 3};
        std::span<int32_t> s = v;
        std::span<const int32_t> t = s;
        std::println("{}", t);
    }
    {
        std::vector<int32_t> v = {1, 2, 3};
        std::span<int32_t> s = v;
        for (auto it = s.rbegin(); it != s.rend(); ++it) { std::print("{} ", *it); }
    }
    {
        std::string t = "abc";
        std::span<const char> s = t;
        std::println("{} {}", s.size(), s[1] == 'b');
    }
    {
        std::span<int32_t> s;
        std::println("{} {}", s.empty(), s.data() == nullptr);
    }
    {
        static_assert(std::is_trivially_copyable_v<std::span<int32_t>>);
        static_assert(sizeof(std::span<int32_t>) == 16);
        static_assert(std::is_same_v<std::span<const int32_t>::value_type, int32_t>);
    }
    {
        std::vector<int32_t> v = {1, 2};
        std::span s{v.begin(), v.end()};
        std::println("{} {}", s, s.size());
    }
    {
        std::vector<int32_t> v = {1};
        std::span<int32_t> s = v;
        auto b = std::as_bytes(s);
        std::println("{}", b.size());
    }
    return 0;
}

//--- span-errors.cpp
#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <flat_map>
#include <flat_set>
#include <format>
#include <functional>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
#include <initializer_list>
#include <deque>
#include <queue>
#include <stack>
#include <list>
#include <map>
#include <set>
using std::nullptr_t;
using std::size_t;
int main() {
    std::vector<int32_t> v = {1}; const std::vector<int32_t> c = {1}; std::span<const int32_t> r = v;
    std::span<int32_t> a = c;
    std::span<int32_t> b = r;
    std::span<int64_t> d = v;
    std::span<int32_t> e{std::vector<int32_t>{1}};
    bool f = r == r;
    return 0;
}

//--- span-bytes.cpp
#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <flat_map>
#include <flat_set>
#include <format>
#include <functional>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
#include <initializer_list>
#include <deque>
#include <queue>
#include <stack>
#include <list>
#include <map>
#include <set>
using std::nullptr_t;
using std::size_t;
int main() {
    std::vector<uint32_t> v = {1, 258};
    std::span<uint32_t> s = v;
    std::println("{}", std::as_bytes(s).size());
    std::as_writable_bytes(s)[0] = std::as_bytes(s)[4];
    std::println("{}", v);
    return 0;
}

//--- span-first.cpp
#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <flat_map>
#include <flat_set>
#include <format>
#include <functional>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
#include <initializer_list>
#include <deque>
#include <queue>
#include <stack>
#include <list>
#include <map>
#include <set>
using std::nullptr_t;
using std::size_t;
int main() {
    std::vector<int32_t> v = {1, 2, 3}; std::span<int32_t> s = v; std::println("{}", s.first(4).size());
    return 0;
}

//--- span-deduce.cpp
#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <flat_map>
#include <flat_set>
#include <format>
#include <functional>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
#include <initializer_list>
#include <deque>
#include <queue>
#include <stack>
#include <list>
#include <map>
#include <set>
using std::nullptr_t;
using std::size_t;
int main() {
    std::vector<int32_t> v = {1}; std::span s{v};
    return 0;
}

//--- span-extent.cpp
#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <flat_map>
#include <flat_set>
#include <format>
#include <functional>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
#include <initializer_list>
#include <deque>
#include <queue>
#include <stack>
#include <list>
#include <map>
#include <set>
using std::nullptr_t;
using std::size_t;
int main() {
    std::array<int32_t, 3> a = {1, 2, 3}; std::span<int32_t, 3> s = a;
    return 0;
}

//--- table-own-entries.cpp
#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <flat_map>
#include <flat_set>
#include <format>
#include <functional>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
#include <initializer_list>
#include <deque>
#include <queue>
#include <stack>
#include <list>
#include <map>
#include <set>
using std::nullptr_t;
using std::size_t;
int main() {
    {
        std::unordered_map<int32_t, int32_t> m;
        for (int32_t i = 0; i < 7; ++i) { m[i] = i + 100; }
        m[m[3]] = 1;
        m[m[4]] = 2;
        m[m[5]] = 3;
        std::println("{} {} {} {}", m.contains(103), m.contains(104), m.contains(105), m.size());
    }
    {
        std::unordered_map<std::string, std::string> m;
        m["a"] = "a key that is long enough for the heap";
        for (int32_t i = 0; i < 40; ++i) { m[std::to_string(i)] = std::format("value number {} is long enough too", i); }
        for (int32_t i = 0; i < 40; ++i) { m[m[std::to_string(i)]] = "x"; }
        std::println("{} {}", m.size(), m.contains("value number 39 is long enough too"));
    }
    {
        std::unordered_map<std::string, std::string> m;
        for (int32_t i = 0; i < 99; ++i) { m[std::to_string(i)] = std::format("value number {} is long enough too", i); m.try_emplace(std::format("k{}", i), m.at(std::to_string(i))); }
        bool ok = true;
        for (int32_t i = 0; i < 99; ++i) { ok = ok && m.at(std::format("k{}", i)) == m.at(std::to_string(i)); }
        std::println("{} {}", m.size(), ok);
    }
    return 0;
}

//--- table-use.cpp
#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <flat_map>
#include <flat_set>
#include <format>
#include <functional>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
#include <initializer_list>
#include <deque>
#include <queue>
#include <stack>
#include <list>
#include <map>
#include <set>
using std::nullptr_t;
using std::size_t;
struct Mo { int32_t v = 0; Mo(int32_t v = 0) : v{v} {} Mo(Mo&& o) : v{o.v} { o.v = -1; } Mo& operator=(Mo&& o) { v = o.v; o.v = -1; return *this; } };
struct NoDef { int32_t v; NoDef(int32_t a) : v{a} {} };
int main() {
    {
        std::unordered_map<std::string, int32_t> m = {{"a", 1}, {"b", 2}, {"a", 3}};
        std::println("{} {}", m.at("a"), m.size());
        m.erase("a");
        std::println("{} {}", m.count("a"), m.count("b"));
    }
    {
        std::unordered_map<std::string, int32_t> m = {{"a", 1}};
        auto it = m.find("a");
        std::println("{} {}", it->first, it->second);
        it->second = 4;
        std::println("{} {}", m["a"], m.find("z") == m.end());
    }
    {
        std::unordered_map<std::string, int32_t> m;
        auto [it, fresh] = m.insert(std::make_pair(std::string{"a"}, 1));
        std::println("{} {}", it->second, fresh);
    }
    {
        std::unordered_map<std::string, int32_t> m;
        m.insert(std::pair{"a", 1});
        std::println("{}", m.size());
    }
    {
        std::unordered_map<std::string, int32_t> m = {{"a", 1}};
        const auto& c = m;
        std::println("{} {}", c.at("a"), c.find("a")->second);
    }
    {
        std::unordered_map<int32_t, int32_t> m = {{1, 1}, {2, 2}};
        for (auto& [k, v] : m) { v += k; }
        std::println("{} {}", m[1], m[2]);
    }
    {
        std::unordered_map<int32_t, int32_t> m = {{1, 1}, {2, 2}};
        auto a = m;
        m.clear();
        std::println("{} {} {}", a.size(), m.size(), a == m);
        std::swap(a, m);
        std::println("{} {}", a.size(), m.size());
    }
    {
        std::unordered_map<int32_t, int32_t> m = {{1, 1}, {2, 2}};
        auto it = m.begin();
        auto j = it++;
        std::println("{}", j == it);
    }
    {
        std::unordered_map<int32_t, int32_t> m = {{1, 1}};
        std::unordered_map<int32_t, int32_t>::const_iterator it = m.begin();
        std::println("{}", it->second);
    }
    {
        std::unordered_map<int32_t, NoDef> m;
        m.emplace(1, 2);
        std::println("{}", m.at(1).v);
    }
    {
        std::unordered_map<int32_t, int32_t> m;
        std::println("{} {}", m.empty(), m.begin() == m.end());
        m.clear();
        m.erase(1);
    }
    {
        std::unordered_map<int32_t, int32_t> m = {{1, 1}};
        const auto& c = m;
        auto it = m.begin();
        std::println("{} {}", it == c.begin(), c.end() != it);
    }
    {
        std::unordered_map<int64_t, int32_t> m;
        int32_t k = 3;
        m[k] = 1;
        std::println("{}", m.contains(3));
    }
    {
        std::unordered_map<int32_t, Mo> m;
        m.try_emplace(1, Mo{3});
        m.insert(std::pair<const int32_t, Mo>{2, Mo{4}});
        m[3] = Mo{5};
        std::println("{} {} {}", m.at(1).v, m[2].v, m[3].v);
        auto n = std::move(m);
        std::println("{}", n.size());
    }
    {
        std::unordered_map<std::string, std::vector<int32_t>> m;
        m["a"].push_back(1);
        m["a"].push_back(2);
        std::println("{}", m);
    }
    return 0;
}

//--- table-insert.cpp
#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <flat_map>
#include <flat_set>
#include <format>
#include <functional>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
#include <initializer_list>
#include <deque>
#include <queue>
#include <stack>
#include <list>
#include <map>
#include <set>
using std::nullptr_t;
using std::size_t;
int main() {
    {
        std::unordered_map<int32_t, std::unique_ptr<int32_t>> m;
        m[1] = std::make_unique<int32_t>(4);
        m.try_emplace(2, std::make_unique<int32_t>(5));
        std::println("{} {}", *m[1], *m.at(2));
        auto n = std::move(m);
        std::println("{} {}", n.size(), m.size());
    }
    {
        std::unordered_map<std::unique_ptr<int32_t>, int32_t> m;
        m[std::make_unique<int32_t>(1)] = 2;
        std::println("{}", m.size());
    }
    return 0;
}

//--- table-insert-moves.cpp
#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <flat_map>
#include <flat_set>
#include <format>
#include <functional>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
#include <initializer_list>
#include <deque>
#include <queue>
#include <stack>
#include <list>
#include <map>
#include <set>
using std::nullptr_t;
using std::size_t;
struct Tr { int32_t v; Tr(int32_t a) : v{a} { std::println("make {}", v); } Tr(const Tr& o) : v{o.v} { std::println("copy {}", v); } Tr(Tr&& o) : v{o.v} { std::println("move {}", v); o.v = 0; }
  Tr& operator=(const Tr& o) { v = o.v; std::println("copy= {}", v); return *this; } Tr& operator=(Tr&& o) { v = o.v; std::println("move= {}", v); return *this; } ~Tr() { std::println("drop {}", v); } };
int main() {
    {
        std::unordered_map<int32_t, Tr> m;
        m.insert(std::pair<const int32_t, Tr>{1, Tr{2}});
        std::println("--");
        m.insert_or_assign(1, Tr{4});
        std::println("--");
    }
    return 0;
}

//--- table-ranges.cpp
#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <flat_map>
#include <flat_set>
#include <format>
#include <functional>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
#include <initializer_list>
#include <deque>
#include <queue>
#include <stack>
#include <list>
#include <map>
#include <set>
using std::nullptr_t;
using std::size_t;
int main() {
    {
        std::unordered_map<int32_t, int32_t> m;
        std::vector<std::pair<int32_t, int32_t>> v = {{1, 2}, {3, 4}};
        m.insert_range(v);
        std::unordered_map<int32_t, int32_t> n{std::from_range, v};
        std::println("{} {}", m == n, m.size());
    }
    {
        std::unordered_map<std::string, int32_t, std::hash<std::string>> m = {{"a", 1}};
        std::vector<std::pair<std::string, int32_t>> v = {{"b", 2}, {"a", 7}};
        m.insert_range(v);
        std::println("{} {}", m["a"], m["b"]);
    }
    return 0;
}

//--- table-erase.cpp
#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <flat_map>
#include <flat_set>
#include <format>
#include <functional>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
#include <initializer_list>
#include <deque>
#include <queue>
#include <stack>
#include <list>
#include <map>
#include <set>
using std::nullptr_t;
using std::size_t;
int main() {
    {
        std::unordered_map<int32_t, int32_t> m = {{1, 1}, {2, 2}, {3, 3}};
        size_t n = std::erase_if(m, [](const auto& e) { return e.first != 2; });
        std::println("{} {}", n, m);
    }
    {
        std::unordered_map<int32_t, int32_t> m = {{1, 1}, {2, 2}, {3, 3}};
        for (auto it = m.begin(); it != m.end();) { if (it->first == 2) { it = m.erase(it); } else { ++it; } }
        std::println("{}", m.size());
    }
    {
        std::unordered_set<std::string> s = {"a", "b"};
        std::string_view v = "a";
        std::println("{}", s.contains(std::string{v}));
        size_t n = std::erase_if(s, [](const std::string& x) { return x == "a"; });
        std::println("{} {}", n, s);
    }
    return 0;
}

//--- table-try-emplace.cpp
#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <flat_map>
#include <flat_set>
#include <format>
#include <functional>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
#include <initializer_list>
#include <deque>
#include <queue>
#include <stack>
#include <list>
#include <map>
#include <set>
using std::nullptr_t;
using std::size_t;
int main() {
    std::unordered_map<int32_t, std::string> m;
    std::string a = "first, long enough for the heap";
    std::string b = "second, long enough for the heap";
    m.try_emplace(1, std::move(a));
    auto [at, fresh] = m.try_emplace(1, std::move(b));
    std::println("{} {} [{}]", fresh, at->second, b);
    return 0;
}

//--- table-keys.cpp
#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <flat_map>
#include <flat_set>
#include <format>
#include <functional>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
#include <initializer_list>
#include <deque>
#include <queue>
#include <stack>
#include <list>
#include <map>
#include <set>
using std::nullptr_t;
using std::size_t;
struct Pt { int32_t x; int32_t y; bool operator==(const Pt&) const = default; };
template <> struct std::hash<Pt> { size_t operator()(const Pt& p) const { return size_t(p.x * 31 + p.y); } };
int main() {
    std::unordered_map<Pt, int32_t> m;
    m[Pt{1, 2}] = 3;
    std::println("{}", m[Pt{1, 2}]);
    std::unordered_set<Pt> s;
    s.insert(Pt{1, 1});
    s.emplace(1, 1);
    std::println("{}", s.size());
    return 0;
}

//--- table-hash-object.cpp
#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <flat_map>
#include <flat_set>
#include <format>
#include <functional>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
#include <initializer_list>
#include <deque>
#include <queue>
#include <stack>
#include <list>
#include <map>
#include <set>
using std::nullptr_t;
using std::size_t;
struct Salted {
    size_t salt = 0;
    size_t operator()(int32_t k) const { return size_t(k) * (salt + 1); }
};
int main() {
    std::unordered_map<int32_t, int32_t, Salted> m{8, Salted{5}};
    m[1] = 2;
    std::unordered_map<int32_t, int32_t, Salted> n;
    n = m;
    std::unordered_map<int32_t, int32_t, Salted> o;
    o = std::move(m);
    std::unordered_map<int32_t, int32_t, Salted> p{8, Salted{3}};
    p[7] = 7;
    p.swap(o);
    std::println("{} {} {}", n.contains(1), p.contains(1), o.contains(7));
    std::println("{} {}", p.hash_function().salt, o.hash_function().salt);
    return 0;
}

//--- set-use.cpp
#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <flat_map>
#include <flat_set>
#include <format>
#include <functional>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
#include <initializer_list>
#include <deque>
#include <queue>
#include <stack>
#include <list>
#include <map>
#include <set>
using std::nullptr_t;
using std::size_t;
int main() {
    std::unordered_set<int32_t> s = {1, 2, 2};
    std::println("{} {} {}", s.size(), s.contains(2), *s.find(1));
    auto [it, fresh] = s.insert(3);
    std::println("{} {} {}", *it, fresh, s.erase(1));
    s.erase(s.find(2));
    std::println("{}", s);
    return 0;
}

//--- table-errors.cpp
#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <flat_map>
#include <flat_set>
#include <format>
#include <functional>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
#include <initializer_list>
#include <deque>
#include <queue>
#include <stack>
#include <list>
#include <map>
#include <set>
using std::nullptr_t;
using std::size_t;
struct Plain { int32_t v; };
struct NoDef { int32_t v; NoDef(int32_t a) : v{a} {} };
int main() {
    std::unordered_map<Plain, int32_t> a;
    std::unordered_set<int32_t> s = {1}; *s.begin() = 4;
    std::unordered_map<int32_t, NoDef> d; d[1];
    return 0;
}

//--- table-text-keys.cpp
#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <flat_map>
#include <flat_set>
#include <format>
#include <functional>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
#include <initializer_list>
#include <deque>
#include <queue>
#include <stack>
#include <list>
#include <map>
#include <set>
using std::nullptr_t;
using std::size_t;
int main() {
    {
        std::unordered_map<std::string, int32_t> m;
        m["abc"] = 1;
        std::string_view v = "abc";
        m[v] += 1;
        std::println("{} {} {} {} {}", m.contains(v), m.at("abc"), m.count("x"), m.find(v)->second, m.size());
        std::println("{}", m.erase(v));
    }
    return 0;
}

//--- table-erase-end.cpp
#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <flat_map>
#include <flat_set>
#include <format>
#include <functional>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
#include <initializer_list>
#include <deque>
#include <queue>
#include <stack>
#include <list>
#include <map>
#include <set>
using std::nullptr_t;
using std::size_t;
int main() {
    std::unordered_map<int32_t, int32_t> m = {{1, 1}}; m.erase(m.find(2)); std::println("x");
    return 0;
}

//--- table-at.cpp
#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <flat_map>
#include <flat_set>
#include <format>
#include <functional>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
#include <initializer_list>
#include <deque>
#include <queue>
#include <stack>
#include <list>
#include <map>
#include <set>
using std::nullptr_t;
using std::size_t;
int main() {
    std::unordered_map<std::string, int32_t> m = {{"a", 1}}; m.at("b");
    return 0;
}

//--- table-too-long.cpp
#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <flat_map>
#include <flat_set>
#include <format>
#include <functional>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
#include <initializer_list>
#include <deque>
#include <queue>
#include <stack>
#include <list>
#include <map>
#include <set>
using std::nullptr_t;
using std::size_t;
int main() {
    std::unordered_map<int32_t, int32_t> m = {{1, 1}}; m.reserve(size_t(1) << 61);
    return 0;
}

//--- flat-map-use.cpp
#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <flat_map>
#include <flat_set>
#include <format>
#include <functional>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
#include <initializer_list>
#include <deque>
#include <queue>
#include <stack>
#include <list>
#include <map>
#include <set>
using std::nullptr_t;
using std::size_t;
int main() {
    {
        std::flat_map<std::string, int32_t> m = {{"b", 2}, {"a", 1}};
        std::println("{} {}", m, m.at("a"));
        m["c"] = 4;
        m.erase("a");
        for (auto [k, v] : m) { v += 1; }
        std::println("{} {}", m, m.size());
    }
    {
        std::flat_map<int32_t, int32_t> m = {{1, 1}, {2, 2}, {3, 3}};
        size_t n = std::erase_if(m, [](const auto& e) { return e.first != 2; });
        std::println("{} {}", n, m);
    }
    {
        std::flat_map<int32_t, int32_t> m = {{1, 1}, {3, 3}};
        std::println("{} {} {}", m.lower_bound(2)->first, m.upper_bound(3) == m.end(), m.contains(2));
        auto [a, b] = m.equal_range(3);
        std::println("{}", b - a);
    }
    {
        std::flat_map<int32_t, int32_t> m = {{1, 1}, {3, 3}};
        for (auto it = m.rbegin(); it != m.rend(); ++it) { std::print("{} ", it->first); }
    }
    {
        std::flat_map<int32_t, int32_t> m = {{1, 1}, {3, 3}};
        std::println("{} {}", m.keys(), m.values());
        auto c = std::move(m).extract();
        std::println("{} {}", c.keys, m.size());
    }
    {
        std::flat_map<std::string, int32_t> m;
        m["a"] = 1;
        for (int32_t i = 0; i < 20; ++i) { m.try_emplace(std::to_string(i), i); }
        std::string k = m.begin()->first;
        std::println("{}", k);
    }
    {
        std::flat_map<int32_t, int32_t> m;
        for (int32_t i = 0; i < 8; ++i) { m[i] = i + 100; }
        m[m[3]] = 1;
        std::println("{}", m);
    }
    {
        auto c = [](int32_t a, int32_t b) { return a % 10 < b % 10; };
        std::flat_set<int32_t, decltype(c)> s;
        s.insert(12);
        s.insert(1);
        s.insert(22);
        std::println("{}", s);
    }
    {
        std::flat_map<int32_t, int32_t> a = {{1, 1}};
        std::flat_map<int32_t, int32_t> b = {{1, 2}};
        std::println("{} {}", a < b, a == b);
        std::swap(a, b);
        std::println("{}", a);
    }
    {
        std::flat_map<int32_t, std::unique_ptr<int32_t>> m;
        m[1] = std::make_unique<int32_t>(4);
        auto n = std::move(m);
        std::println("{}", *n[1]);
    }
    {
        std::flat_map<int32_t, std::string> m = {{1, "a"}, {2, "b"}};
        auto r = m.rbegin();
        std::println("{} {}", r->second, (*r).first);
        r->second = "z";
        std::println("{}", m);
    }
    return 0;
}

//--- flat-set-use.cpp
#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <flat_map>
#include <flat_set>
#include <format>
#include <functional>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
#include <initializer_list>
#include <deque>
#include <queue>
#include <stack>
#include <list>
#include <map>
#include <set>
using std::nullptr_t;
using std::size_t;
int main() {
    {
        std::flat_set<int32_t> s = {3, 1, 2, 1};
        std::println("{} {}", s, s.size());
        auto [it, f] = s.insert(0);
        std::println("{} {}", *it, f);
        s.erase(2);
        s.erase(s.begin());
        std::println("{}", s);
    }
    {
        std::flat_set<int32_t> s = {3, 1, 2};
        for (auto it = s.rbegin(); it != s.rend(); ++it) { std::print("{} ", *it); }
    }
    {
        std::flat_multiset<int32_t> s = {3, 1, 2, 1};
        std::println("{} {}", s, s.count(1));
        s.insert(1);
        s.erase(1);
        std::println("{}", s);
    }
    {
        std::flat_multimap<int32_t, char> s = {{3, 'a'}, {1, 'b'}, {3, 'c'}};
        std::println("{} {}", s, s.count(3));
    }
    {
        std::vector<int32_t> v = {3, 1};
        std::flat_set<int32_t> s{std::from_range, v};
        std::println("{}", s);
    }
    return 0;
}

//--- flat-erase-end.cpp
#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <flat_map>
#include <flat_set>
#include <format>
#include <functional>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
#include <initializer_list>
#include <deque>
#include <queue>
#include <stack>
#include <list>
#include <map>
#include <set>
using std::nullptr_t;
using std::size_t;
int main() {
    std::flat_map<int32_t, int32_t> m = {{1, 1}}; m.erase(m.find(2)); std::println("x");
    return 0;
}

//--- flat-at.cpp
#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <flat_map>
#include <flat_set>
#include <format>
#include <functional>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
#include <initializer_list>
#include <deque>
#include <queue>
#include <stack>
#include <list>
#include <map>
#include <set>
using std::nullptr_t;
using std::size_t;
int main() {
    std::flat_map<std::string, int32_t> m = {{"b", 2}}; m.at("zz");
    return 0;
}

//--- flat-compare-template.cpp
#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <flat_map>
#include <flat_set>
#include <format>
#include <functional>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
#include <initializer_list>
#include <deque>
#include <queue>
#include <stack>
#include <list>
#include <map>
#include <set>
using std::nullptr_t;
using std::size_t;
int main() {
    std::flat_map<int32_t, int32_t, std::greater<int32_t>> m;
    return 0;
}

//--- reverse-iterator.cpp
#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <flat_map>
#include <flat_set>
#include <format>
#include <functional>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
#include <initializer_list>
#include <deque>
#include <queue>
#include <stack>
#include <list>
#include <map>
#include <set>
using std::nullptr_t;
using std::size_t;
int main() {
    {
        std::vector<int32_t> v = {1, 2, 3, 4};
        auto r = v.rbegin();
        std::println("{} {} {} {}", r[1], v.rend() - r, *(r + 2), r < v.rend());
        std::vector<int32_t>::const_reverse_iterator c = r;
        std::println("{}", *c);
        v.erase(r.base() - 1);
        std::println("{}", v);
    }
    {
        std::string s = "abc";
        std::string t;
        for (auto it = s.rbegin(); it != s.rend(); ++it) { t += *it; }
        std::println("{}", t);
        std::vector<char> w = {'x', 'y'};
        s.append_range(w);
        std::println("{} {}", s, std::string{std::from_range, w});
    }
    return 0;
}

//--- list-of-values.cpp
#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <flat_map>
#include <flat_set>
#include <format>
#include <functional>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
#include <initializer_list>
#include <deque>
#include <queue>
#include <stack>
#include <list>
#include <map>
#include <set>
using std::nullptr_t;
using std::size_t;
int main() {
    {
        std::initializer_list<int32_t> l = {1, 2, 3};
        std::println("{} {}", l.size(), *(l.begin() + 1));
    }
    return 0;
}

//--- other-names.cpp
#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <flat_map>
#include <flat_set>
#include <format>
#include <functional>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
#include <initializer_list>
#include <deque>
#include <queue>
#include <stack>
#include <list>
#include <map>
#include <set>
using std::nullptr_t;
using std::size_t;
int main() {
    std::vector<int32_t> v; auto a = v.cbegin();
    std::println("{}", v.at(0));
    std::unordered_map<int32_t, int32_t> m; m.rehash(3);
    std::map<int32_t, int32_t> t;
    std::set<int32_t> u;
    std::stack<int32_t> s;
    std::list<int32_t> l;
    std::unordered_multimap<int32_t, int32_t> n;
    std::deque<int32_t> d;
    std::queue<int32_t> q;
    std::priority_queue<int32_t> p;
    return 0;
}

//--- own-elements-gone.cpp
#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <flat_map>
#include <flat_set>
#include <format>
#include <functional>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
#include <initializer_list>
#include <deque>
#include <queue>
#include <stack>
#include <list>
#include <map>
#include <set>
using std::nullptr_t;
using std::size_t;
int main() {
    std::unordered_map<int32_t, int32_t> m = {{1, 10}};
    int32_t held = m[1];
    m[2] = held;
    std::println("{}", m[2]);
    return 0;
}
