// The C++ twins of test/audit/lib-algorithms-rest.kn, for utils/audit.py --cxx.

//--- folds.cpp
#include "whole-ranges.h"
#include <array>
#include <cstdint>
#include <deque>
#include <functional>
#include <limits>
#include <memory>
#include <print>
#include <random>
#include <string>
#include <vector>
int main() {
    std::vector<int32_t> v = {1, 2, 3, 4, 5};
    std::vector<int32_t> none;
    auto minus = [](int32_t a, int32_t b) { return a - b; };
    std::println("{} {}", std::ranges::fold_right(v, 10, minus), std::ranges::fold_right(none, 7, minus));
    std::println("{} {}", *std::ranges::fold_left_first(v, minus), std::ranges::fold_left_first(none, minus).has_value());
    std::println("{} {}", *std::ranges::fold_right_last(v, minus), std::ranges::fold_right_last(none, minus).has_value());
    std::vector<std::string> s = {"a", "b", "c"};
    auto join = [](const std::string& a, const std::string& b) { return "(" + a + b + ")"; };
    std::string z = "z";
    std::println("{} {}", std::ranges::fold_right(s, z, join), *std::ranges::fold_left_first(s, join));
    std::println("{} {}", *std::ranges::fold_right_last(s, join), s);
    std::deque<int32_t> d = {3, 9, 4};
    std::println("{}", *std::ranges::fold_left_first(d, [](int32_t a, int32_t b) { return std::max(a, b); }));
    return 0;
}

//--- scans.cpp
#include "whole-ranges.h"
#include <array>
#include <cstdint>
#include <deque>
#include <functional>
#include <limits>
#include <memory>
#include <print>
#include <random>
#include <string>
#include <vector>
int main() {
    std::vector<int32_t> v = {1, 2, 3, 4};
    std::vector<int32_t> w = {9, 9, 9, 9, 9};
    std::vector<int32_t> none;
    auto times = [](int32_t a, int32_t b) { return a * b; };
    auto end = whole::inclusive_scan(v, w);
    std::println("{} {}", w, end - w.begin());
    whole::inclusive_scan(v, w, times);
    std::println("{}", w);
    whole::inclusive_scan(v, w, times, 10);
    std::println("{}", w);
    whole::exclusive_scan(v, w, 100);
    std::println("{}", w);
    whole::exclusive_scan(v, w, 2, times);
    std::println("{}", w);
    whole::adjacent_difference(v, w);
    std::println("{}", w);
    whole::adjacent_difference(v, w, times);
    std::println("{}", w);
    std::println("{}", whole::inclusive_scan(none, w) == w.begin());
    std::println("{}", whole::exclusive_scan(none, w, 1) == w.begin());
    std::println("{}", whole::adjacent_difference(none, w) == w.begin());
    // Over the elements themselves, there and back.
    whole::inclusive_scan(v, v);
    std::println("{}", v);
    whole::adjacent_difference(v, v);
    std::println("{}", v);
    whole::exclusive_scan(v, v, 0);
    std::println("{}", v);
    std::vector<std::string> s = {"a", "b", "c"};
    std::vector<std::string> t;
    whole::inclusive_scan(s, std::back_inserter(t));
    std::println("{}", t);
    whole::exclusive_scan(s, std::back_inserter(t), std::string{"-"});
    std::println("{} {}", t, s);
    return 0;
}

//--- scan-wide.cpp
#include "whole-ranges.h"
#include <array>
#include <cstdint>
#include <deque>
#include <functional>
#include <limits>
#include <memory>
#include <print>
#include <random>
#include <string>
#include <vector>
int main() {
    std::vector<int32_t> v = {2000000000, 2000000000, 2000000000};
    std::vector<int64_t> w = {0, 0, 0};
    whole::exclusive_scan(v, w, int64_t(0), [](int64_t a, int32_t b) { return a + int64_t(b); });
    std::println("{}", w);
    whole::inclusive_scan(v, w, [](int64_t a, int32_t b) { return a + int64_t(b); }, int64_t(0));
    std::println("{}", w);
    return 0;
}

//--- numbers.cpp
#include "whole-ranges.h"
#include <array>
#include <cstdint>
#include <deque>
#include <functional>
#include <limits>
#include <memory>
#include <print>
#include <random>
#include <string>
#include <vector>
int main() {
    std::println("{} {} {} {}", std::gcd(12, 18), std::gcd(-12, 18), std::gcd(0, -5), std::gcd(0, 0));
    std::println("{} {} {}", std::lcm(4, 6), std::lcm(-4, 6), std::lcm(0, 6));
    std::println("{} {}", std::gcd(uint64_t(18446744073709551614), uint64_t(6)), std::lcm(uint8_t(15), uint8_t(17)));
    std::println("{} {} {} {}", std::midpoint(1, 4), std::midpoint(4, 1), std::midpoint(-1, -4), std::midpoint(-3, 2));
    int32_t most = std::numeric_limits<int32_t>::max();
    int32_t least = std::numeric_limits<int32_t>::min();
    std::println("{} {} {}", std::midpoint(most, most - 2), std::midpoint(least, most), std::midpoint(most, least));
    std::println("{} {}", std::midpoint(uint8_t(250), uint8_t(255)), std::midpoint(uint8_t(255), uint8_t(0)));
    double big = std::numeric_limits<double>::max();
    double tiny = std::numeric_limits<double>::denorm_min();
    std::println("{} {}", std::midpoint(big, big) == big, std::midpoint(-big, big));
    std::println("{} {}", std::midpoint(tiny, tiny) == tiny, std::midpoint(big, tiny) == big / 2.0);
    std::println("{} {}", std::midpoint(1.0, 2.0), std::midpoint(1.0f, 4.0f));
    std::array<int32_t, 6> a = {0, 1, 2, 3, 4, 5};
    int32_t* p = a.data();
    std::println("{} {}", *std::midpoint(p, p + 5), *std::midpoint(p + 5, p));
    return 0;
}

//--- shifts.cpp
#include "whole-ranges.h"
#include <array>
#include <cstdint>
#include <deque>
#include <functional>
#include <limits>
#include <memory>
#include <print>
#include <random>
#include <string>
#include <vector>
int main() {
    std::vector<int32_t> v = {1, 2, 3, 4, 5};
    auto end = whole::shift_left(v, 2);
    std::println("{} {}", std::vector<int32_t>(v.begin(), end), end - v.begin());
    v = std::vector<int32_t>{{1, 2, 3, 4, 5}};
    auto first = whole::shift_right(v, 2);
    std::println("{} {}", std::vector<int32_t>(first, v.end()), first - v.begin());
    v = std::vector<int32_t>{{1, 2, 3, 4, 5}};
    std::println("{} {}", whole::shift_left(v, 0) - v.begin(), whole::shift_right(v, 0) - v.begin());
    std::println("{} {}", whole::shift_left(v, 5) - v.begin(), whole::shift_right(v, 5) - v.begin());
    std::println("{} {}", whole::shift_left(v, 9) - v.begin(), whole::shift_right(v, 9) - v.begin());
    std::println("{}", v);
    std::deque<std::string> s = {"a", "b", "c", "d"};
    s.erase(whole::shift_left(s, 1), s.end());
    std::println("{}", s);
    *whole::shift_right(s, 1) = "x";
    s[0] = "y";
    std::println("{}", s);
    return 0;
}

//--- searches.cpp
#include "whole-ranges.h"
#include <array>
#include <cstdint>
#include <deque>
#include <functional>
#include <limits>
#include <memory>
#include <print>
#include <random>
#include <string>
#include <vector>
int main() {
    std::vector<int32_t> v = {1, 2, 1, 2, 2, 2, 3};
    std::vector<int32_t> what = {1, 2};
    std::vector<int32_t> none;
    std::println("{} {}", whole::find_end(v, what) - v.begin(), whole::find_end(what, v) == what.end());
    std::println("{} {}", whole::find_end(v, none) == v.end(), whole::find_end(v, v) == v.begin());
    std::println("{} {}", whole::search_n(v, 2, 2) - v.begin(), whole::search_n(v, 3, 2) - v.begin());
    std::println("{} {}", whole::search_n(v, 4, 2) == v.end(), whole::search_n(v, 0, 9) == v.begin());
    auto more = [](int32_t a, int32_t b) { return a > b; };
    std::println("{}", whole::search_n(v, 4, 1, more) - v.begin());
    auto odd = [](int32_t x) { return x % 2 != 0; };
    std::println("{} {}", whole::find_last_if_not(v, odd) - v.begin(), whole::find_last_if_not(none, odd) == none.end());
    return 0;
}

//--- permutation-of.cpp
#include "whole-ranges.h"
#include <array>
#include <cstdint>
#include <deque>
#include <functional>
#include <limits>
#include <memory>
#include <print>
#include <random>
#include <string>
#include <vector>
struct Item {
    std::string name;
    int32_t id;
};
int main() {
    std::vector<int32_t> a = {1, 2, 2, 3};
    std::deque<int32_t> b = {2, 3, 1, 2};
    std::vector<int32_t> c = {1, 1, 2, 3};
    std::vector<int32_t> none;
    std::println("{} {} {}", std::ranges::is_permutation(a, b), std::ranges::is_permutation(a, c), std::ranges::is_permutation(a, none));
    std::println("{}", std::ranges::is_permutation(none, none));
    std::vector<std::string> s = {"x", "y", "x"};
    std::vector<std::string> t = {"y", "x", "x"};
    std::println("{}", std::ranges::is_permutation(s, t));
    std::vector<Item> items = {Item{"y", 1}, Item{"x", 2}, Item{"x", 3}};
    auto name = [](const Item& i) -> const std::string& { return i.name; };
    std::println("{}", std::ranges::is_permutation(items, s, std::equal_to{}, name, std::identity{}));
    // Many, where Kern sorts them.
    std::vector<int32_t> many;
    for (int32_t i = 0; i < 1000; ++i) {
        many.push_back(i * 7 % 100);
    }
    std::vector<int32_t> other = many;
    std::ranges::reverse(other);
    std::println("{}", std::ranges::is_permutation(many, other));
    other[3] = other[3] + 1;
    std::println("{}", std::ranges::is_permutation(many, other));
    return 0;
}

//--- copies.cpp
#include "whole-ranges.h"
#include <array>
#include <cstdint>
#include <deque>
#include <functional>
#include <limits>
#include <memory>
#include <print>
#include <random>
#include <string>
#include <vector>
int main() {
    std::vector<int32_t> v = {3, 3, 1, 4, 4, 4, 1, 5};
    std::vector<int32_t> out;
    whole::unique_copy(v, std::back_inserter(out));
    std::println("{}", out);
    std::vector<int32_t> odd;
    std::array<int32_t, 4> even = {0, 0, 0, 0};
    auto ends = whole::partition_copy(v, std::back_inserter(odd), even.begin(), [](int32_t x) { return x % 2 != 0; });
    std::println("{} {} {}", odd, even, ends.second - even.begin());
    std::vector<int32_t> top = {0, 0, 0};
    auto end = whole::partial_sort_copy(v, top);
    std::println("{} {}", top, end == top.end());
    whole::partial_sort_copy(v, top, std::greater{});
    std::println("{}", top);
    std::vector<int32_t> room = {0, 0, 0, 0, 0, 0, 0, 0, 7, 7};
    std::println("{}", whole::partial_sort_copy(v, room) - room.begin());
    std::println("{}", room);
    std::vector<int32_t> none;
    std::println("{} {}", whole::partial_sort_copy(v, none) == none.end(), whole::partial_sort_copy(none, top) == top.begin());
    return 0;
}

//--- minmax-two.cpp
#include "whole-ranges.h"
#include <array>
#include <cstdint>
#include <deque>
#include <functional>
#include <limits>
#include <memory>
#include <print>
#include <random>
#include <string>
#include <vector>
int main() {
    int32_t a = 3;
    int32_t b = 1;
    auto [low, high] = std::ranges::minmax(a, b);
    std::println("{} {}", low, high);
    std::string s = "b";
    std::string t = "a";
    auto r = std::ranges::minmax(s, t, std::greater{});
    std::println("{} {}", r.min, r.max);
    return 0;
}

//--- one-pass.cpp
#include "whole-ranges.h"
#include <array>
#include <cstdint>
#include <deque>
#include <functional>
#include <limits>
#include <memory>
#include <print>
#include <random>
#include <string>
#include <vector>
class Counter {
    int32_t* at_;

public:
    using iterator_concept = std::input_iterator_tag;
    using value_type = int32_t;
    using difference_type = ptrdiff_t;
    constexpr Counter(int32_t* at) : at_{at} {}
    constexpr int32_t operator*() const { return *at_ / 2; }
    constexpr Counter& operator++() { ++*at_; return *this; }
    constexpr void operator++(int32_t) { ++*at_; }
    constexpr bool operator==(std::default_sentinel_t) const { return *at_ >= 8; }
};
struct Numbers {
    int32_t* at;
    constexpr Counter begin() const { return Counter{at}; }
    constexpr std::default_sentinel_t end() const { return std::default_sentinel; }
};
int main() {
    int32_t at = 0;
    std::vector<int32_t> out;
    whole::unique_copy(Numbers{&at}, std::back_inserter(out));
    std::println("{}", out);
    at = 0;
    std::println("{}", *std::ranges::fold_left_first(Numbers{&at}, [](int32_t a, int32_t b) { return a * 10 + b; }));
    at = 0;
    std::vector<int32_t> top = {0, 0, 0};
    whole::partial_sort_copy(Numbers{&at}, top, std::greater{});
    std::println("{}", top);
    return 0;
}

//--- random.cpp
#include "whole-ranges.h"
#include <array>
#include <cstdint>
#include <deque>
#include <functional>
#include <limits>
#include <memory>
#include <print>
#include <random>
#include <string>
#include <vector>
struct Sum {
    uint64_t h;
    void add(int64_t x) { h = (h ^ uint64_t(x)) * uint64_t(1099511628211); }
    void add_all(const std::vector<int32_t>& v) {
        for (int32_t x : v) {
            add(int64_t(x));
        }
        add(-1);
    }
};
std::vector<int32_t> make(std::mt19937& r, uint32_t most) {
    std::vector<int32_t> v;
    uint32_t n = r() % most;
    uint32_t values = r() % uint32_t(5) + uint32_t(1);
    for (uint32_t i = uint32_t(0); i < n; ++i) {
        v.push_back(int32_t(r() % values));
    }
    return v;
}
int main() {
    std::mt19937 r{uint32_t(7)};
    Sum sum{uint64_t(0)};
    for (int32_t round = 0; round < 3000; ++round) {
        std::vector<int32_t> a = make(r, round % 10 == 0 ? uint32_t(200) : uint32_t(12));
        std::vector<int32_t> b = make(r, uint32_t(4));
        std::vector<int32_t> c = a;
        size_t n = size_t(r() % uint32_t(8));
        sum.add(int64_t(whole::find_end(a, b) - a.begin()));
        sum.add(int64_t(whole::search_n(a, n, 1) - a.begin()));
        sum.add(int64_t(std::ranges::is_permutation(a, b) ? 1 : 0));
        std::vector<int32_t> d = make(r, uint32_t(6));
        sum.add(int64_t(std::ranges::is_permutation(d, b) ? 1 : 0));
        for (size_t i = 1; i < c.size(); ++i) {
            std::swap(c[i], c[size_t(r()) % i]);
        }
        sum.add(int64_t(std::ranges::is_permutation(a, c) ? 1 : 0));
        if (!c.empty()) {
            c[0] = c[0] + 1;
            sum.add(int64_t(std::ranges::is_permutation(a, c) ? 1 : 0));
        }
        c = a;
        auto end = whole::shift_left(c, n);
        sum.add_all(std::vector<int32_t>(c.begin(), end));
        c = a;
        auto first = whole::shift_right(c, n);
        sum.add_all(std::vector<int32_t>(first, c.end()));
        std::vector<int32_t> out;
        whole::unique_copy(a, std::back_inserter(out));
        whole::inclusive_scan(a, std::back_inserter(out));
        whole::exclusive_scan(a, std::back_inserter(out), 5);
        whole::adjacent_difference(a, std::back_inserter(out));
        sum.add_all(out);
        std::vector<int32_t> top;
        top.resize(n);
        end = whole::partial_sort_copy(a, top);
        sum.add_all(std::vector<int32_t>(top.begin(), end));
        int32_t x = int32_t(r()) >> int32_t(r() % uint32_t(31));
        int32_t y = int32_t(r()) >> int32_t(r() % uint32_t(31));
        if (x != std::numeric_limits<int32_t>::min() && y != std::numeric_limits<int32_t>::min()) {
            sum.add(int64_t(std::gcd(x, y)));
        }
        sum.add(std::lcm(int64_t(x), int64_t(y)));
        sum.add(int64_t(std::midpoint(x, y)));
    }
    std::println("{}", sum.h);
    return 0;
}

//--- generators.cpp
#include "whole-ranges.h"
#include <array>
#include <cstdint>
#include <deque>
#include <functional>
#include <limits>
#include <memory>
#include <print>
#include <random>
#include <string>
#include <vector>
int main() {
    std::mt19937 a;
    std::mt19937_64 b;
    a.discard(uint64_t(9999));
    for (int32_t i = 0; i < 9999; ++i) {
        b();
    }
    std::println("{} {}", a(), b());
    std::mt19937 c{uint32_t(1)};
    std::mt19937 d{uint32_t(1)};
    std::println("{}", c == d);
    c.discard(uint64_t(623));
    c.discard(uint64_t(1));
    c.discard(uint64_t(624));
    c.discard(uint64_t(1300));
    c.discard(uint64_t(0));
    for (int32_t i = 0; i < 2548; ++i) {
        d();
    }
    std::println("{} {}", c() == d(), c());
    b.seed(uint64_t(42));
    std::println("{} {}", b(), std::mt19937_64::max());
    std::random_device device;
    bool differ = false;
    uint32_t first = device();
    for (int32_t i = 0; i < 10; ++i) {
        differ = differ || device() != first;
    }
    std::println("{}", differ);
    return 0;
}

//--- chance.cpp
#include "whole-ranges.h"
#include <array>
#include <cstdint>
#include <deque>
#include <functional>
#include <limits>
#include <memory>
#include <print>
#include <random>
#include <string>
#include <vector>
struct Die {
    std::mt19937 g;
    using result_type = uint8_t;
    static constexpr uint8_t min() { return uint8_t(1); }
    static constexpr uint8_t max() { return uint8_t(6); }
    uint8_t operator()() {
        uint32_t x = g() >> 29;
        while (x >= uint32_t(6)) {
            x = g() >> 29;
        }
        return uint8_t(x + uint32_t(1));
    }
};
template <typename C>
bool even(const C& counts, int32_t expected) {
    return std::ranges::all_of(counts, [&](int32_t n) { return n > expected * 9 / 10 && n < expected * 11 / 10; });
}
template <typename G>
void check(G g) {
    std::array<int32_t, 24> orders{};
    std::array<int32_t, 10> picks{};
    std::array<int32_t, 7> values{};
    bool ok = true;
    for (int32_t round = 0; round < 120000; ++round) {
        std::array<int32_t, 4> a = {0, 1, 2, 3};
        std::ranges::shuffle(a, g);
        int32_t which = 0;
        for (size_t i = 0; i < 4; ++i) {
            int32_t before = 0;
            for (size_t j = i + 1; j < 4; ++j) {
                before += a[j] < a[i] ? 1 : 0;
            }
            which = which * int32_t(4 - i) + before;
        }
        orders[size_t(which)] += 1;
        std::array<int32_t, 5> from = {0, 1, 2, 3, 4};
        std::array<int32_t, 2> two = {0, 0};
        ok = ok && std::ranges::sample(from, two.begin(), 2, g) == two.end() && two[0] < two[1];
        // The pairs in order: 01 02 03 04 12 13 14 23 24 34.
        picks[size_t(two[0] * (9 - two[0]) / 2 + two[1] - two[0] - 1)] += 1;
        values[size_t(std::uniform_int_distribution(-3, 3)(g) + 3)] += 1;
    }
    std::println("{} {} {} {}", ok, even(orders, 5000), even(picks, 12000), even(values, 17142));
}
int main() {
    check(std::mt19937{uint32_t(1)});
    check(std::mt19937_64{uint64_t(1)});
    check(Die{std::mt19937{uint32_t(1)}});
    std::mt19937 g;
    std::uniform_int_distribution all{std::numeric_limits<int64_t>::min(), std::numeric_limits<int64_t>::max()};
    std::uniform_int_distribution wide{int64_t(-3000000000), int64_t(3000000000)};
    bool negative = false;
    bool positive = false;
    bool inside = true;
    for (int32_t i = 0; i < 1000; ++i) {
        int64_t x = all(g);
        negative = negative || x < 0;
        positive = positive || x > 0;
        x = wide(g);
        inside = inside && x >= int64_t(-3000000000) && x <= int64_t(3000000000);
    }
    std::println("{} {} {}", negative, positive, inside);
    std::println("{}", std::uniform_int_distribution(5, 5)(g));
    std::vector<int32_t> v = {1, 2, 3};
    std::vector<int32_t> out;
    std::ranges::sample(v, std::back_inserter(out), 9, g);
    std::ranges::sample(v, std::back_inserter(out), 0, g);
    std::println("{}", out);
    return 0;
}

//--- moves-only.cpp
#include "whole-ranges.h"
#include <array>
#include <cstdint>
#include <deque>
#include <functional>
#include <limits>
#include <memory>
#include <print>
#include <random>
#include <string>
#include <vector>
int main() {
    std::vector<std::unique_ptr<int32_t>> v;
    for (int32_t i = 0; i < 6; ++i) {
        v.push_back(std::make_unique<int32_t>(i));
    }
    std::mt19937 g;
    std::ranges::shuffle(v, g);
    v.erase(whole::shift_left(v, 1), v.end());
    v.erase(v.begin(), whole::shift_right(v, 1));
    std::println("{}", v.size());
    std::println("{}", std::ranges::all_of(v, [](const std::unique_ptr<int32_t>& p) { return p != nullptr; }));
    return 0;
}

//--- at-compile-time.cpp
#include "whole-ranges.h"
#include <array>
#include <cstdint>
#include <deque>
#include <functional>
#include <limits>
#include <memory>
#include <print>
#include <random>
#include <string>
#include <vector>
constexpr int32_t work() {
    std::array<int32_t, 5> a = {5, 2, 6, 1, 3};
    std::array<int32_t, 5> b = {0, 0, 0, 0, 0};
    whole::inclusive_scan(a, b);
    int32_t n = b[4];
    whole::shift_left(b, 2);
    n = n * 100 + b[0];
    b = a;
    std::ranges::reverse(b);
    n = n * 10 + (std::ranges::is_permutation(a, b) ? 1 : 0);
    n = n * 100 + std::gcd(48, 36);
    std::array<int32_t, 2> top = {0, 0};
    whole::partial_sort_copy(a, top);
    return n * 10 + top[1] + *std::ranges::fold_left_first(a, [](int32_t x, int32_t y) { return x > y ? x : y; });
}
int main() {
    constexpr int32_t n = work();
    static_assert(std::midpoint(3, 6) == 4 && std::lcm(4, 10) == 20);
    std::println("{}", n);
    return 0;
}

//--- errors.cpp
#include "whole-ranges.h"
#include <array>
#include <cstdint>
#include <deque>
#include <functional>
#include <limits>
#include <memory>
#include <print>
#include <random>
#include <string>
#include <vector>
struct Plain {
    int32_t v;
};
int main() {
    std::vector<Plain> p = {Plain{1}};
    std::vector<int32_t> v = {2, 1};
    const std::vector<int32_t> c = {2, 1};
    std::vector<std::string> s;
    std::mt19937 g;
    whole::inclusive_scan(p, p);
    whole::inclusive_scan(v, s);
    whole::exclusive_scan(v, v, s);
    std::ranges::shuffle(v, 1);
    std::ranges::shuffle(c, g);
    whole::shift_left(c, 1);
    std::ranges::is_permutation(p, p);
    std::gcd(1.5, 2.5);
    std::gcd(1, int64_t(2));
    std::ranges::fold_right(v, 0, 5);
    whole::partial_sort_copy(v, std::back_inserter(v));
    return 0;
}
