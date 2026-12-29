// The C++ twins of test/audit/lib-algorithms-more.kn, for utils/audit.py --cxx.

//--- copy-append.cpp
#include "whole-ranges.h"
#include <array>
#include <cstdint>
#include <deque>
#include <flat_map>
#include <flat_set>
#include <format>
#include <functional>
#include <memory>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <unordered_set>
#include <vector>
int main() {
    std::vector<int32_t> v = {1, 2, 3};
    std::vector<int64_t> w = {9};
    auto out = whole::copy(v, std::back_inserter(w));
    *out = 4;
    std::println("{}", w);
    std::string s = "ab";
    whole::copy(std::string_view{"cd"}, std::back_inserter(s));
    whole::copy(std::deque<char>{{'e', 'f'}}, std::back_inserter(s));
    std::println("{}", s);
    std::vector<std::string> names = {"x", "y"};
    std::deque<std::string> more;
    whole::copy(names, std::back_inserter(more));
    whole::copy(names, std::front_inserter(more));
    std::println("{} {}", more, names);
    whole::copy_if(v, std::back_inserter(w), [](int32_t x) { return x != 2; });
    std::println("{}", w);
    return 0;
}

//--- copy-over.cpp
#include "whole-ranges.h"
#include <array>
#include <cstdint>
#include <deque>
#include <flat_map>
#include <flat_set>
#include <format>
#include <functional>
#include <memory>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <unordered_set>
#include <vector>
int main() {
    std::vector<int32_t> v = {1, 2, 3};
    std::vector<int32_t> w = {9, 9, 9, 9, 9};
    auto end = whole::copy(v, w.begin() + 1);
    std::println("{} {}", w, end - w.begin());
    *whole::copy(v, w) = 7;
    std::println("{}", w);
    std::array<double, 3> d = {0.5, 1.5, 2.5};
    std::vector<double> e = {0.0, 0.0, 0.0};
    whole::copy(d, e);
    std::println("{}", e);
    std::vector<int32_t> none;
    std::println("{}", whole::copy(none, none) == none.end());
    end = whole::copy_if(v, w, [](int32_t x) { return x >= 2; });
    std::println("{} {}", w, end - w.begin());
    std::vector<std::string> a = {"a", "b"};
    std::vector<std::string> b = {"c", "d"};
    whole::copy(a, b);
    std::println("{} {}", a, b);
    whole::copy(std::span<int32_t>{w.data() + 1, size_t(4)}, w);
    std::println("{}", w);
    return 0;
}

//--- transform.cpp
#include "whole-ranges.h"
#include <array>
#include <cstdint>
#include <deque>
#include <flat_map>
#include <flat_set>
#include <format>
#include <functional>
#include <memory>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <unordered_set>
#include <vector>
struct Person {
    std::string name;
    int32_t age;
};
int main() {
    std::vector<int32_t> v = {1, 2, 3};
    std::vector<std::string> s;
    whole::transform(v, std::back_inserter(s), [](int32_t x) { return std::to_string(x * 10); });
    std::println("{}", s);
    whole::transform(v, v, [](int32_t x) { return x + 1; });
    std::println("{}", v);
    std::vector<Person> p = {Person{"Ann", 30}, Person{"Bob", 20}};
    auto age = [](const Person& q) { return q.age; };
    auto end = whole::transform(p, v, [](int32_t a) { return -a; }, age);
    std::println("{} {}", v, end - v.begin());
    std::vector<int32_t> a = {1, 2, 3, 4};
    std::deque<int32_t> b = {10, 20, 30};
    std::vector<int32_t> sums;
    whole::transform(a, b, std::back_inserter(sums), [](int32_t x, int32_t y) { return x + y; });
    std::println("{}", sums);
    end = whole::transform(a, a, a, [](int32_t x, int32_t y) { return x * y; });
    std::println("{} {}", a, end == a.end());
    auto twice = [](int32_t x) { return 2 * x; };
    whole::transform(b, a, b, [](int32_t x, int32_t y) { return x - y; }, twice, std::identity{});
    std::println("{}", b);
    return 0;
}

//--- transform-unknown-length.cpp
#include "whole-ranges.h"
#include <array>
#include <cstdint>
#include <deque>
#include <flat_map>
#include <flat_set>
#include <format>
#include <functional>
#include <memory>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <unordered_set>
#include <vector>
struct Stop {};
class Chars {
    const char* p_;

public:
    using value_type = char;
    using difference_type = ptrdiff_t;
    constexpr Chars() : p_{nullptr} {}
    constexpr Chars(const char* p) : p_{p} {}
    constexpr char operator*() const { return *p_; }
    constexpr Chars& operator++() { ++p_; return *this; }
    constexpr Chars operator++(int32_t) { Chars old = *this; ++p_; return old; }
    constexpr bool operator==(const Chars& o) const { return p_ == o.p_; }
    constexpr bool operator==(Stop) const { return *p_ == '\0'; }
};
struct Text {
    const char* p;
    constexpr Chars begin() const { return Chars{p}; }
    constexpr Stop end() const { return Stop{}; }
};
int main() {
    Text t{"hello"};
    std::string s;
    whole::transform(t, std::back_inserter(s), [](char c) { return c == 'l' ? 'L' : c; });
    std::println("{}", s);
    std::array<char, 6> a = {'-', '-', '-', '-', '-', '-'};
    whole::copy(t, a);
    std::println("{}", a);
    whole::transform(t, std::string_view{"xyz"}, a, [](char x, char y) { return x < y ? x : y; });
    std::println("{} {}", a, std::ranges::ends_with(t, std::string_view{"llo"}));
    return 0;
}

//--- inserters.cpp
#include "whole-ranges.h"
#include <array>
#include <cstdint>
#include <deque>
#include <flat_map>
#include <flat_set>
#include <format>
#include <functional>
#include <memory>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <unordered_set>
#include <vector>
int main() {
    std::vector<int32_t> v = {3, 1, 2, 3};
    std::deque<int32_t> d;
    whole::copy(v, std::front_inserter(d));
    std::println("{}", d);
    std::vector<int32_t> w = {7, 8};
    whole::copy(v, std::inserter(w, w.begin() + 1));
    std::println("{}", w);
    std::flat_set<int32_t> s;
    whole::copy(v, std::inserter(s, s.end()));
    std::println("{}", s);
    std::unordered_set<int32_t> u;
    whole::copy(v, std::inserter(u, u.end()));
    std::println("{}", u.size());
    std::flat_map<int32_t, std::string> m;
    whole::transform(v, std::inserter(m, m.end()), [](int32_t x) { return std::pair<int32_t, std::string>{x, std::to_string(x)}; });
    std::println("{}", m);
    std::deque<std::unique_ptr<int32_t>> p;
    *std::front_inserter(p) = std::make_unique<int32_t>(1);
    auto at = std::inserter(p, p.end());
    *at++ = std::make_unique<int32_t>(2);
    *at++ = std::make_unique<int32_t>(3);
    std::println("{} {} {}", *p[0], *p[1], *p[2]);
    std::string t = "ad";
    whole::copy(std::string_view{"bc"}, std::inserter(t, t.begin() + 1));
    std::println("{}", t);
    return 0;
}

//--- replace.cpp
#include "whole-ranges.h"
#include <array>
#include <cstdint>
#include <deque>
#include <flat_map>
#include <flat_set>
#include <format>
#include <functional>
#include <memory>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <unordered_set>
#include <vector>
struct Person {
    std::string name;
    int32_t age;
};
int main() {
    std::vector<int32_t> v = {1, 2, 1, 3};
    std::ranges::replace(v, 1, 9);
    std::println("{}", v);
    std::ranges::replace_if(v, [](int32_t x) { return x < 9; }, 0);
    std::println("{}", v);
    std::vector<Person> p = {Person{"Ann", 30}, Person{"Bob", 20}};
    auto age = [](const Person& q) { return q.age; };
    std::ranges::replace(p, 20, Person{"Cid", 21}, age);
    std::ranges::replace_if(p, [](int32_t a) { return a > 25; }, Person{"Dan", 1}, age);
    std::println("{} {}", p[0].name, p[1].name);
    int32_t n = 0;
    std::ranges::generate(v, [&] { return n += 5; });
    std::println("{}", v);
    std::ranges::iota(v, 3);
    std::println("{}", v);
    std::vector<int32_t> w = {0, 0};
    std::ranges::swap_ranges(v, w);
    std::println("{} {}", v, w);
    return 0;
}

//--- remove-unique.cpp
#include "whole-ranges.h"
#include <array>
#include <cstdint>
#include <deque>
#include <flat_map>
#include <flat_set>
#include <format>
#include <functional>
#include <memory>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <unordered_set>
#include <vector>
int main() {
    std::vector<int32_t> v = {1, 1, 2, 3, 3, 3, 1, 4, 4};
    v.erase(whole::unique(v), v.end());
    std::println("{}", v);
    v.erase(whole::remove(v, 1), v.end());
    std::println("{}", v);
    std::vector<std::string> s = {"a", "A", "b", "B", "b", "c"};
    auto fold = [](const std::string& x) { return x[0] < 'a' ? int32_t(x[0]) + 32 : int32_t(x[0]); };
    s.erase(whole::unique(s, std::ranges::equal_to{}, fold), s.end());
    std::println("{}", s);
    s.erase(whole::remove(s, 98, fold), s.end());
    std::println("{}", s);
    std::vector<int32_t> near = {1, 2, 3, 10, 11, 20};
    near.erase(whole::unique(near, [](int32_t a, int32_t b) { return b - a < 5; }), near.end());
    std::println("{}", near);
    std::vector<int32_t> none;
    std::println("{}", whole::unique(none) == none.end());
    std::vector<std::unique_ptr<int32_t>> p;
    for (int32_t i = 0; i < 6; ++i) {
        p.push_back(std::make_unique<int32_t>(i / 2));
    }
    auto end = whole::unique(p, [](const auto& a, const auto& b) { return *a == *b; });
    std::println("{} {}", end - p.begin(), *p[2]);
    return 0;
}

//--- partition.cpp
#include "whole-ranges.h"
#include <array>
#include <cstdint>
#include <deque>
#include <flat_map>
#include <flat_set>
#include <format>
#include <functional>
#include <memory>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <unordered_set>
#include <vector>
int main() {
    std::vector<int32_t> v = {5, 2, 8, 1, 9, 4};
    auto small = [](int32_t x) { return x < 5; };
    auto mid = whole::partition(v, small);
    std::println("{} {}", mid - v.begin(), std::ranges::is_partitioned(v, small));
    std::println("{}", std::ranges::partition_point(v, small) - v.begin());
    std::ranges::sort(v);
    std::println("{}", v);
    std::vector<std::string> s = {"dd", "a", "ccc", "b", "ee"};
    auto one = [](size_t n) { return n == size_t(1); };
    auto size = [](const std::string& x) { return x.size(); };
    auto at = whole::stable_partition(s, one, size);
    std::println("{} {} {}", s, at - s.begin(), std::ranges::is_partitioned(s, one, size));
    std::println("{}", whole::partition(s, one, size) - s.begin());
    std::vector<int32_t> none;
    std::println("{} {}", whole::partition(none, small) == none.end(), std::ranges::is_partitioned(none, small));
    std::println("{} {}", whole::stable_partition(v, [](int32_t) { return true; }) == v.end(), whole::stable_partition(v, [](int32_t) { return false; }) == v.begin());
    std::println("{}", v);
    return 0;
}

//--- rotate.cpp
#include "whole-ranges.h"
#include <array>
#include <cstdint>
#include <deque>
#include <flat_map>
#include <flat_set>
#include <format>
#include <functional>
#include <memory>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <unordered_set>
#include <vector>
int main() {
    std::vector<int32_t> v = {1, 2, 3, 4, 5, 6, 7};
    for (int32_t i = 0; i <= 7; ++i) {
        auto at = whole::rotate(v, v.begin() + i);
        std::println("{} {}", v, at - v.begin());
    }
    std::deque<std::string> d = {"a", "b", "c", "d", "e"};
    whole::rotate(d, d.begin() + 2);
    std::println("{}", d);
    return 0;
}

//--- permutations.cpp
#include "whole-ranges.h"
#include <array>
#include <cstdint>
#include <deque>
#include <flat_map>
#include <flat_set>
#include <format>
#include <functional>
#include <memory>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <unordered_set>
#include <vector>
int main() {
    std::vector<int32_t> v = {1, 2, 2, 3};
    int32_t n = 0;
    do {
        std::print("{}{}{}{} ", v[0], v[1], v[2], v[3]);
        ++n;
    } while (whole::next_permutation(v));
    std::println("{} {}", n, v);
    std::println("{} {}", whole::prev_permutation(v), v);
    std::println("{} {}", whole::prev_permutation(v), v);
    std::println("{} {}", whole::next_permutation(v, std::ranges::greater{}), v);
    std::vector<int32_t> none;
    std::vector<int32_t> one = {1};
    std::println("{} {}", whole::next_permutation(none), whole::next_permutation(one));
    return 0;
}

//--- min-max.cpp
#include "whole-ranges.h"
#include <array>
#include <cstdint>
#include <deque>
#include <flat_map>
#include <flat_set>
#include <format>
#include <functional>
#include <memory>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <unordered_set>
#include <vector>
struct Person {
    std::string name;
    int32_t age;
};
int main() {
    std::vector<int32_t> v = {3, 1, 4, 1, 5};
    std::println("{} {}", std::ranges::min(v), std::ranges::max(v));
    std::println("{} {}", std::ranges::min(v, std::ranges::greater{}), std::ranges::max(v, std::ranges::greater{}));
    auto [low, high] = std::ranges::minmax(v);
    std::println("{} {}", low, high);
    std::vector<Person> p = {Person{"Ann", 30}, Person{"Bob", 20}, Person{"Cid", 30}, Person{"Dan", 20}};
    auto age = [](const Person& q) { return q.age; };
    std::println("{} {}", std::ranges::min(p, std::ranges::less{}, age).name, std::ranges::max(p, std::ranges::less{}, age).name);
    auto both = std::ranges::minmax_element(p, std::ranges::less{}, age);
    std::println("{} {}", both.min->name, both.max->name);
    std::println("{} {}", std::ranges::minmax(p, std::ranges::less{}, age).min.name, std::ranges::minmax(p, std::ranges::less{}, age).max.name);
    std::println("{}", std::ranges::max(std::array<int32_t, 3>{2, 7, 5}));
    std::println("{} {} {}", std::ranges::clamp(5, 1, 3), std::ranges::clamp(0, 1, 3), std::ranges::clamp(2, 1, 3));
    std::println("{}", std::ranges::clamp(p[0], p[1], p[3], std::ranges::less{}, age).name);
    std::vector<int32_t> none;
    auto ends = std::ranges::minmax_element(none);
    std::println("{}", ends.min == none.end() && ends.max == none.end());
    return 0;
}

//--- sorted-questions.cpp
#include "whole-ranges.h"
#include <array>
#include <cstdint>
#include <deque>
#include <flat_map>
#include <flat_set>
#include <format>
#include <functional>
#include <memory>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <unordered_set>
#include <vector>
int main() {
    std::vector<int32_t> v = {1, 2, 2, 5, 4, 4};
    std::println("{} {}", std::ranges::is_sorted(v), std::ranges::is_sorted_until(v) - v.begin());
    std::println("{} {}", std::ranges::adjacent_find(v) - v.begin(), std::ranges::adjacent_find(v, std::ranges::greater{}) - v.begin());
    std::ranges::sort(v, std::ranges::greater{});
    std::println("{} {}", std::ranges::is_sorted(v, std::ranges::greater{}), std::ranges::is_sorted(v, std::ranges::less{}, [](int32_t x) { return -x; }));
    std::vector<int32_t> none;
    std::println("{} {}", std::ranges::is_sorted(none), std::ranges::adjacent_find(none) == none.end());
    std::string_view t = "abccd";
    std::println("{}", std::ranges::adjacent_find(t) - t.begin() == 2);
    return 0;
}

//--- search.cpp
#include "whole-ranges.h"
#include <array>
#include <cstdint>
#include <deque>
#include <flat_map>
#include <flat_set>
#include <format>
#include <functional>
#include <memory>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <unordered_set>
#include <vector>
int main() {
    std::vector<int32_t> v = {1, 2, 1, 2, 3, 1, 2, 3};
    std::vector<int32_t> w = {1, 2, 3};
    std::println("{} {}", whole::search(v, w) - v.begin(), std::ranges::contains_subrange(v, w));
    std::vector<int32_t> x = {2, 2};
    std::println("{} {}", whole::search(v, x) == v.end(), std::ranges::contains_subrange(v, x));
    std::vector<int32_t> none;
    std::println("{} {} {}", whole::search(v, none) == v.begin(), whole::search(none, w) == none.end(), std::ranges::contains_subrange(none, none));
    std::println("{}", whole::search(w, v) == w.end());
    std::println("{} {}", whole::find_last(v, 1) - v.begin(), whole::find_last(v, 7) == v.end());
    std::println("{}", whole::find_last_if(v, [](int32_t a) { return a < 3; }) - v.begin());
    std::println("{}", std::ranges::find_first_of(v, std::array<int32_t, 2>{3, 4}) - v.begin());
    std::println("{}", whole::search(v, w, [](int32_t a, int32_t b) { return a == -b; }, std::identity{}, [](int32_t b) { return -b; }) - v.begin());
    return 0;
}

//--- side-by-side.cpp
#include "whole-ranges.h"
#include <array>
#include <cstdint>
#include <deque>
#include <flat_map>
#include <flat_set>
#include <format>
#include <functional>
#include <memory>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <unordered_set>
#include <vector>
int main() {
    std::vector<int32_t> a = {1, 2, 3, 4};
    std::vector<int32_t> b = {1, 2, 5};
    auto [i, j] = std::ranges::mismatch(a, b);
    std::println("{} {}", *i, *j);
    std::vector<int32_t> c = {1, 2};
    std::println("{}", std::ranges::mismatch(a, c).in2 == c.end());
    std::println("{} {} {}", std::ranges::starts_with(a, c), std::ranges::starts_with(c, a), std::ranges::starts_with(a, b));
    std::vector<int32_t> d = {3, 4};
    std::println("{} {} {}", std::ranges::ends_with(a, d), std::ranges::ends_with(d, a), std::ranges::ends_with(a, c));
    std::println("{} {} {}", std::ranges::lexicographical_compare(a, b), std::ranges::lexicographical_compare(b, a), std::ranges::lexicographical_compare(c, a));
    std::println("{} {}", std::ranges::lexicographical_compare(a, c), std::ranges::lexicographical_compare(a, a));
    std::println("{}", std::ranges::lexicographical_compare(a, b, std::ranges::greater{}));
    std::println("{}", std::ranges::starts_with(std::string_view{"Hello"}, std::string_view{"HE"}, std::ranges::equal_to{}, [](char x) { return x == 'e' ? 'E' : x; }, std::identity{}));
    return 0;
}

//--- sorted-sets.cpp
#include "whole-ranges.h"
#include <array>
#include <cstdint>
#include <deque>
#include <flat_map>
#include <flat_set>
#include <format>
#include <functional>
#include <memory>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <unordered_set>
#include <vector>
int main() {
    std::vector<int32_t> a = {1, 2, 2, 2, 4, 6};
    std::vector<int32_t> b = {2, 2, 3, 6, 6, 7};
    std::vector<int32_t> r;
    whole::merge(a, b, std::back_inserter(r));
    std::println("{}", r);
    r.clear();
    whole::set_union(a, b, std::back_inserter(r));
    std::println("{}", r);
    r.clear();
    whole::set_intersection(a, b, std::back_inserter(r));
    std::println("{}", r);
    r.clear();
    whole::set_difference(a, b, std::back_inserter(r));
    std::println("{}", r);
    r.clear();
    whole::set_symmetric_difference(a, b, std::back_inserter(r));
    std::println("{}", r);
    std::println("{} {}", std::ranges::includes(a, std::array<int32_t, 2>{2, 2}), std::ranges::includes(a, b));
    auto sub = std::ranges::equal_range(a, 2);
    auto low = sub.begin();
    auto high = sub.end();
    std::println("{} {}", low - a.begin(), high - a.begin());
    std::vector<int32_t> place = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
    auto end = whole::merge(a, b, place);
    std::println("{} {}", place, end - place.begin());
    std::flat_set<int32_t> s = {1, 2, 3};
    std::flat_set<int32_t> t = {2, 3, 4};
    std::flat_set<int32_t> u;
    whole::set_intersection(s, t, std::inserter(u, u.end()));
    std::println("{}", u);
    return 0;
}

//--- sets-stable.cpp
#include "whole-ranges.h"
#include <array>
#include <cstdint>
#include <deque>
#include <flat_map>
#include <flat_set>
#include <format>
#include <functional>
#include <memory>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <unordered_set>
#include <vector>
struct Item {
    int32_t key;
    char from;
};
int main() {
    std::vector<Item> a = {Item{1, 'a'}, Item{2, 'a'}, Item{2, 'A'}};
    std::vector<Item> b = {Item{1, 'b'}, Item{2, 'b'}, Item{3, 'b'}};
    auto key = [](const Item& i) { return i.key; };
    auto show = [](const std::vector<Item>& v) {
        for (const Item& i : v) {
            std::print("{}{},", i.key, i.from);
        }
        std::println("");
    };
    std::vector<Item> r;
    whole::merge(a, b, std::back_inserter(r), std::ranges::less{}, key, key);
    show(r);
    r.clear();
    whole::set_union(a, b, std::back_inserter(r), std::ranges::less{}, key, key);
    show(r);
    r.clear();
    whole::set_intersection(a, b, std::back_inserter(r), std::ranges::less{}, key, key);
    show(r);
    r.clear();
    whole::set_difference(b, a, std::back_inserter(r), std::ranges::less{}, key, key);
    show(r);
    std::vector<Item> both = {Item{1, 'a'}, Item{3, 'a'}, Item{5, 'a'}, Item{1, 'b'}, Item{3, 'b'}};
    std::ranges::inplace_merge(both, both.begin() + 3, std::ranges::less{}, key);
    show(both);
    std::vector<Item> more = {Item{3, 'a'}, Item{1, 'b'}, Item{3, 'b'}, Item{4, 'b'}};
    std::ranges::inplace_merge(more, more.begin() + 1, std::ranges::less{}, key);
    show(more);
    return 0;
}

//--- nth-element.cpp
#include "whole-ranges.h"
#include <array>
#include <cstdint>
#include <deque>
#include <flat_map>
#include <flat_set>
#include <format>
#include <functional>
#include <memory>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <unordered_set>
#include <vector>
int main() {
    std::vector<int32_t> v;
    for (int32_t i = 0; i < 1000; ++i) {
        v.push_back(i * 7919 % 1009);
    }
    std::vector<int32_t> sorted = v;
    std::ranges::sort(sorted);
    bool ok = true;
    for (int32_t at = 0; at < 1000; at += 37) {
        std::vector<int32_t> w = v;
        auto nth = w.begin() + at;
        std::ranges::nth_element(w, nth);
        ok = ok && *nth == sorted[size_t(at)];
        for (auto it = w.begin(); it != w.end(); ++it) {
            ok = ok && (it < nth ? *it <= *nth : *it >= *nth);
        }
        std::ranges::sort(w);
        ok = ok && w == sorted;
        w = v;
        std::ranges::partial_sort(w, w.begin() + at);
        ok = ok && std::ranges::equal(std::span<int32_t>{w.data(), size_t(at)}, std::span<int32_t>{sorted.data(), size_t(at)});
        std::ranges::sort(w);
        ok = ok && w == sorted;
    }
    std::println("{}", ok);
    std::vector<std::string> s = {"pear", "fig", "banana", "kiwi"};
    auto size = [](const std::string& x) { return x.size(); };
    std::ranges::partial_sort(s, s.begin() + 1, std::ranges::greater{}, size);
    std::println("{}", s[0]);
    std::ranges::nth_element(s, s.begin(), std::ranges::less{}, size);
    std::println("{}", s[0]);
    std::ranges::nth_element(s, s.end());
    std::ranges::partial_sort(s, s.begin());
    std::ranges::partial_sort(s, s.end());
    std::println("{}", s);
    return 0;
}

//--- moves-only.cpp
#include "whole-ranges.h"
#include <array>
#include <cstdint>
#include <deque>
#include <flat_map>
#include <flat_set>
#include <format>
#include <functional>
#include <memory>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <unordered_set>
#include <vector>
int main() {
    std::vector<std::unique_ptr<int32_t>> v;
    for (int32_t i = 0; i < 100; ++i) {
        v.push_back(std::make_unique<int32_t>(i * 77 % 101));
    }
    auto by = [](const auto& a, const auto& b) { return *a < *b; };
    auto show = [&] { std::println("{} {} {}", *v[0], *v[49], *v[99]); };
    std::ranges::nth_element(v, v.begin() + 49, by);
    std::println("{}", *v[49]);
    std::ranges::partial_sort(v, v.begin() + 2, by);
    std::println("{} {}", *v[0], *v[1]);
    std::ranges::partial_sort(v, v.begin() + 60, by);
    std::println("{} {}", *v[49], *v[59]);
    std::ranges::sort(v, by);
    whole::rotate(v, v.begin() + 30);
    show();
    std::ranges::inplace_merge(v, v.begin() + 70, by);
    show();
    auto even = [](const auto& p) { return *p % 2 == 0; };
    whole::stable_partition(v, even);
    show();
    whole::partition(v, [](const auto& p) { return *p >= 0; });
    whole::next_permutation(v, by);
    show();
    return 0;
}

//--- random.cpp
#include "whole-ranges.h"
#include <array>
#include <cstdint>
#include <deque>
#include <flat_map>
#include <flat_set>
#include <format>
#include <functional>
#include <memory>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <unordered_set>
#include <vector>
struct Random {
    uint32_t s;
    int32_t next(int32_t n) {
        s = s * uint32_t(1103515245) + uint32_t(12345);
        return int32_t(s >> uint32_t(16)) % n;
    }
    std::vector<int32_t> make(int32_t most) {
        std::vector<int32_t> v;
        int32_t n = next(most);
        int32_t values = next(most) + 1;
        for (int32_t i = 0; i < n; ++i) {
            v.push_back(next(values));
        }
        return v;
    }
};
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
int main() {
    Random r{uint32_t(42)};
    Sum sum{uint64_t(0)};
    bool ok = true;
    for (int32_t round = 0; round < 1500; ++round) {
        std::vector<int32_t> a = r.make(round % 10 == 0 ? 400 : 12);
        std::vector<int32_t> b = r.make(12);
        std::vector<int32_t> out;
        sum.add(int64_t(whole::search(a, b) - a.begin()));
        sum.add(int64_t(std::ranges::find_first_of(a, b) - a.begin()));
        sum.add(int64_t(std::ranges::adjacent_find(a) - a.begin()));
        sum.add(int64_t(std::ranges::is_sorted_until(a) - a.begin()));
        sum.add(int64_t(whole::find_last(a, 1) - a.begin()));
        sum.add(int64_t(std::ranges::lexicographical_compare(a, b) ? 1 : 0));
        sum.add(int64_t(std::ranges::starts_with(a, b) ? 1 : 0));
        sum.add(int64_t(std::ranges::ends_with(a, b) ? 1 : 0));
        auto ends = std::ranges::minmax_element(a);
        sum.add(int64_t(ends.min - a.begin()));
        sum.add(int64_t(ends.max - a.begin()));
        std::vector<int32_t> c = a;
        int32_t at = r.next(int32_t(a.size()) + 1);
        sum.add(int64_t(whole::rotate(c, c.begin() + at) - c.begin()));
        sum.add_all(c);
        whole::next_permutation(c);
        sum.add_all(c);
        whole::prev_permutation(c);
        whole::prev_permutation(c);
        sum.add_all(c);
        auto odd = [](int32_t x) { return x % 2 != 0; };
        sum.add(int64_t(whole::stable_partition(c, odd) - c.begin()));
        sum.add_all(c);
        c = a;
        auto mid = whole::partition(c, odd);
        sum.add(int64_t(mid - c.begin()));
        ok = ok && std::ranges::is_partitioned(c, odd) && std::ranges::partition_point(c, odd) == mid;
        c.erase(whole::unique(c), c.end());
        std::vector<int32_t> sorted = a;
        std::ranges::sort(sorted);
        std::ranges::sort(b);
        c = a;
        std::ranges::nth_element(c, c.begin() + at);
        ok = ok && (at == int32_t(a.size()) || c[size_t(at)] == sorted[size_t(at)]);
        std::ranges::partial_sort(c, c.begin() + at);
        ok = ok && std::ranges::equal(std::span<int32_t>{c.data(), size_t(at)}, std::span<int32_t>{sorted.data(), size_t(at)});
        std::ranges::sort(c);
        ok = ok && c == sorted;
        whole::merge(sorted, b, std::back_inserter(out));
        whole::set_union(sorted, b, std::back_inserter(out));
        whole::set_intersection(sorted, b, std::back_inserter(out));
        whole::set_difference(sorted, b, std::back_inserter(out));
        whole::set_symmetric_difference(sorted, b, std::back_inserter(out));
        sum.add_all(out);
        sum.add(int64_t(std::ranges::includes(sorted, b) ? 1 : 0));
        c = a;
        std::ranges::sort(std::span<int32_t>{c.data(), size_t(at)});
        std::ranges::sort(std::span<int32_t>{c.data() + at, c.size() - size_t(at)});
        std::ranges::inplace_merge(c, c.begin() + at);
        ok = ok && c == sorted;
        c.erase(whole::unique(c), c.end());
        sum.add_all(c);
        c.erase(whole::remove(c, 2), c.end());
        sum.add_all(c);
    }
    std::println("{} {}", ok, sum.h);
    return 0;
}

//--- at-compile-time.cpp
#include "whole-ranges.h"
#include <array>
#include <cstdint>
#include <deque>
#include <flat_map>
#include <flat_set>
#include <format>
#include <functional>
#include <memory>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <unordered_set>
#include <vector>
constexpr int32_t work() {
    std::array<int32_t, 6> a = {5, 2, 6, 1, 3, 4};
    std::array<int32_t, 6> b = {0, 0, 0, 0, 0, 0};
    whole::copy(a, b);
    whole::transform(b, b, [](int32_t x) { return x * 2; });
    std::ranges::nth_element(a, a.begin() + 2);
    int32_t n = a[2] * 100000;
    std::ranges::partial_sort(b, b.begin() + 3);
    n += b[1] * 10000;
    whole::rotate(b, b.begin() + 2);
    whole::partition(b, [](int32_t x) { return x > 6; });
    n += std::ranges::max(a) * 1000 + std::ranges::clamp(7, 1, 3) * 100;
    std::ranges::sort(b);
    std::vector<int32_t> c;
    whole::set_union(a, b, std::back_inserter(c));
    std::ranges::sort(c);
    c.erase(whole::unique(c), c.end());
    return n + int32_t(c.size());
}
int main() {
    constexpr int32_t n = work();
    std::println("{}", n);
    return 0;
}

//--- errors.cpp
#include "whole-ranges.h"
#include <array>
#include <cstdint>
#include <deque>
#include <flat_map>
#include <flat_set>
#include <format>
#include <functional>
#include <memory>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <unordered_set>
#include <vector>
struct Plain {
    int32_t v;
};
int main() {
    std::vector<Plain> p = {Plain{1}};
    std::vector<int32_t> v = {2, 1};
    const std::vector<int32_t> c = {2, 1};
    std::vector<std::string> s;
    whole::copy(v, s);
    whole::copy(v, std::back_inserter(s));
    whole::copy(v, c);
    whole::copy(v, std::vector<int32_t>{{1, 2}});
    whole::transform(v, v, [](int32_t x) { return std::to_string(x); });
    whole::transform(v, v, [](const std::string& x) { return x; });
    whole::unique(p);
    std::ranges::is_sorted(p);
    std::ranges::min(p);
    std::ranges::min(p[0], p[0]);
    std::ranges::max(p, std::ranges::less{});
    std::ranges::clamp(3, 1, 2, 5);
    std::ranges::nth_element(p, p.begin());
    std::ranges::partial_sort(v, v.begin(), 3);
    std::ranges::nth_element(v, c.begin());
    whole::rotate(c, c.begin());
    whole::set_union(v, v, s);
    std::front_inserter(v);
    std::ranges::generate(v, [] { return 1.5; });
    return 0;
}

//--- wrong-types.cpp
#include "whole-ranges.h"
#include <array>
#include <cstdint>
#include <deque>
#include <flat_map>
#include <flat_set>
#include <format>
#include <functional>
#include <memory>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <unordered_set>
#include <vector>
int main() {
    std::ranges::min(1, 2.0);
    std::ranges::max(size_t(1), 2.5);
    return 0;
}
