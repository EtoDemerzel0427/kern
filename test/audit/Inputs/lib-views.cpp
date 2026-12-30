// The C++ twins of test/audit/lib-views.kn, for utils/audit.py --cxx.

//--- all-shapes.cpp
#include <algorithm>
#include <array>
#include <cstdint>
#include <flat_map>
#include <list>
#include <memory>
#include <print>
#include <ranges>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>
using namespace std::literals;
namespace views = std::views;
int main() {
    auto odd = views::filter([](const int32_t& x) { return x % 2 != 0; });
    auto up = views::chunk_by([](const int32_t& a, const int32_t& b) { return a < b; });
    auto twice = views::transform([](const int32_t& x) { return x * 2; });
    auto small = [](const int32_t& x) { return x < 6; };
    for (size_t n : {size_t(0), size_t(1), size_t(5)}) {
        std::vector<int32_t> v = {};
        for (size_t i = 0; i < n; ++i) v.push_back(int32_t((i * 7 + n * 3) % 10));
        std::list<int32_t> l{std::from_range, v};
        std::println("n={} {}", n, v);
        for (size_t k = 1; k < 4; ++k) {
            std::println("{} {} {} {}", v | views::take(k), v | views::drop(k), l | views::take(k), l | views::drop(k));
            std::println("{} {} {}", v | odd | views::take(k), v | views::take(k) | odd, v | twice | views::drop(k) | views::reverse);
            std::println("{} {} {}", v | views::stride(k), l | views::stride(k), v | odd | views::stride(k));
            std::println("{} {} {}", v | views::chunk(k), l | views::chunk(k), v | odd | views::chunk(k));
            std::println("{} {} {}", v | views::slide(k), l | views::slide(k), v | odd | views::slide(k));
            std::println("{} {}", v | views::chunk(k) | views::reverse, v | views::slide(k) | views::reverse);
            std::println("{} {}", v | views::chunk(k) | views::join, v | views::chunk(k) | views::join_with(-1));
            std::println("{} {} {}", (v | views::stride(k)).size(), (v | views::chunk(k)).size(), (v | views::slide(k)).size());
            std::println("{} {}", v | views::split(int32_t(k)), l | views::split(int32_t(k)));
            std::println("{}", views::cartesian_product(v | views::take(k), l));
            std::println("{}", views::zip(v | views::drop(k), l, views::iota(5)));
        }
        std::println("{} {}", v | views::reverse, l | odd | views::reverse);
        std::println("{} {}", v | views::take_while(small), v | views::drop_while(small));
        std::println("{} {}", v | up, l | up);
        std::println("{} {}", v | views::enumerate, l | odd | views::enumerate);
        std::println("{} {} {}", v | views::pairwise, l | views::pairwise, v | odd | views::adjacent<3>);
        std::println("{}", views::zip_transform([](int32_t a, int32_t b) { return a * 100 + b; }, v, v | views::reverse));
        std::println("{}", v | views::transform([](int32_t x) { return std::vector<int32_t>{std::from_range, views::iota(0, x % 4)}; }) | views::join);
        std::println("{} {}", v | twice | views::reverse | views::take(2), views::iota(0) | odd | views::take(int32_t(n)));
        std::println("{} {}", views::repeat(int32_t(n), n), views::single(int32_t(n)));
    }
    for (std::string_view s : {""sv, ","sv, "a"sv, "a,b"sv, "a, b,"sv, ",,"sv, ", , x"sv, "abc, de"sv}) {
        std::println("{:?}", s);
        for (auto w : s | views::split(',')) std::print("<{}>", std::string_view(w));
        for (auto w : s | views::split(", "sv)) std::print("[{}]", std::string_view(w));
        std::println("");
        std::println("<{}>", std::ranges::to<std::string>(s | views::split(',') | views::join_with(", "sv)));
        std::println("<{}>", std::ranges::to<std::string>(s | views::filter([](char c) { return c != ','; }) | views::reverse));
    }

}

//--- elements.cpp
#include <algorithm>
#include <array>
#include <cstdint>
#include <flat_map>
#include <list>
#include <memory>
#include <print>
#include <ranges>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>
using namespace std::literals;
namespace views = std::views;
int main() {
    std::vector<int32_t> v = {5, 2, 3, 8};
    std::println("{}", v | views::transform([](int32_t x) { return x * 2; }));
    std::println("{}", v | views::filter([](int32_t x) { return x % 2 == 0; }));
    int32_t k = 3;
    for (int32_t& x : v | views::filter([&](int32_t x) { return x > k; })) x += 1;
    std::println("{}", v);
    std::flat_map<int32_t, std::string> m{};
    m[1] = "a"; m[0] = "b";
    std::println("{} {}", m | views::keys, m | views::values);
    for (std::string& s : m | views::values) s += "!";
    std::unordered_map<int32_t, int32_t> u{}; u[4] = 7;
    for (int32_t& s : u | views::values) s += 1;
    std::println("{} {}", m, u);
    std::println("{}", *std::ranges::find(m | views::keys, 1));
    std::vector<std::string> w = {"xx", "yy"};
    auto z = w | views::as_rvalue | std::ranges::to<std::vector<std::string>>();
    std::println("{} {}", w, z);
    std::println("{}", v | views::as_const | views::transform([](const int32_t& x) { return x; }) | views::filter([](int32_t x) { return x > 2; }));
}

//--- slices.cpp
#include <algorithm>
#include <array>
#include <cstdint>
#include <flat_map>
#include <list>
#include <memory>
#include <print>
#include <ranges>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>
using namespace std::literals;
namespace views = std::views;
int main() {
    std::vector<int32_t> v = {5, 2, 3, 8, 9};
    auto odd = views::filter([](int32_t x) { return x % 2 == 1; });
    std::println("{} {} {}", v | views::take(2), v | views::take(9), v | odd | views::take(2));
    std::println("{} {}", v | views::drop(2), v | odd | views::drop(1));
    std::println("{} {}", v | views::take_while([](int32_t x) { return x < 8; }), v | views::drop_while([](int32_t x) { return x < 8; }));
    std::println("{} {}", v | views::reverse, v | odd | views::reverse);
    std::println("{} {}", v | views::stride(2), v | odd | views::stride(2));
    std::println("{} {}", v | views::chunk(2), v | odd | views::chunk(2));
    std::println("{} {}", v | views::slide(2), v | odd | views::slide(2));
    std::println("{} {}", v | views::chunk_by([](int32_t a, int32_t b) { return a < b; }), v | odd | views::chunk_by([](int32_t a, int32_t b) { return a < b; }));
    std::string s = "a, bc,,";
    std::println("{} {}", s | views::split(',') | views::transform([](auto p) { return std::string_view(p); }), s | views::split(", "sv) | views::transform([](auto p) { return std::string_view(p); }));
    std::println("{} {} {}", views::iota(1, 5), views::iota(1) | views::take(3), views::iota(0) | odd | views::take(3));
    std::println("{} {} {} {}", views::iota(0, 3), views::repeat('x', 3), views::single(4), views::empty<int32_t>);
    std::println("{}", *std::ranges::find(v | views::drop(1) | views::reverse, 3));
    std::ranges::sort(v | views::drop(2) | views::reverse);
    std::println("{} {}", v, views::iota(0, 3));
    auto words = s | views::split(',') | std::ranges::to<std::vector<std::string>>();
    std::println("{}", words);
    int32_t sum = std::ranges::fold_left(v | views::take(2) | views::transform([](int32_t x) { return x * x; }), 0, [](int32_t a, int32_t b) { return a + b; });
    std::println("{}", sum);
}

//--- combine.cpp
#include <algorithm>
#include <array>
#include <cstdint>
#include <flat_map>
#include <list>
#include <memory>
#include <print>
#include <ranges>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>
using namespace std::literals;
namespace views = std::views;
int main() {
    std::vector<int32_t> v = {5, 2, 3, 8, 9};
    std::vector<std::string> w = {"a", "bb", "ccc"};
    auto odd = views::filter([](int32_t x) { return x % 2 == 1; });
    std::println("{} {}", views::zip(v, w), views::zip(v | odd, w));
    for (auto [i, x] : v | views::enumerate) x += int32_t(i);
    std::println("{} {}", v | views::enumerate, v | odd | views::enumerate);
    std::println("{}", v | views::enumerate | views::reverse);
    std::println("{}", views::zip_transform([](int32_t a, const std::string& b) { return size_t(a) + b.size(); }, v, w));
    std::println("{} {}", v | views::pairwise, v | odd | views::adjacent<3>);
    std::println("{}", w | views::join | std::ranges::to<std::string>());
    std::println("{} {}", w | views::join_with('-') | std::ranges::to<std::string>(), w | views::join_with(", "sv) | std::ranges::to<std::string>());
    std::println("{}", v | views::transform([](int32_t n) { return std::vector<int32_t>{std::from_range, views::repeat(n, 2)}; }) | views::join);
    std::println("{}", "a b  c"sv | views::split(' ') | views::join_with('+') | std::ranges::to<std::string>());
    std::array<int32_t, 2> a{7, 8};
    std::println("{} {}", views::concat(v, a), views::concat(v | odd, std::vector<int32_t>{}, a, views::iota(1, 3)));
    std::println("{}", views::cartesian_product(a, w));
    int32_t calls = 0;
    auto r = v | views::transform([&](int32_t x) { ++calls; return x * 2; }) | views::cache_latest | views::filter([](int32_t x) { return x > 10; }) | std::ranges::to<std::vector<int32_t>>();
    std::println("{} {}", r, calls);
}
