// The C++ twins of test/audit/lib-algorithms.kn, for utils/audit.py --cxx.

//--- find-family.cpp
#include <algorithm>
#include <compare>
#include <cstdint>
#include <deque>
#include <flat_map>
#include <format>
#include <functional>
#include <iterator>
#include <memory>
#include <numeric>
#include <print>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>
int main() {
    std::vector<int32_t> v = {4, 8, 15, 16, 23, 42, 15};
    std::println("{}", std::ranges::find(v, 15) - v.begin());
    std::println("{}", std::ranges::find(v, 1) == v.end());
    std::println("{}", std::ranges::find_if(v, [](int32_t x) { return x % 2 != 0; }) - v.begin());
    std::println("{}", std::ranges::find_if_not(v, [](int32_t x) { return x % 2 == 0; }) - v.begin());
    std::println("{} {}", std::ranges::contains(v, 23), std::ranges::contains(v, 24));
    *std::ranges::find(v, 8) = 9;
    std::println("{}", v);
    const std::vector<int32_t>& c = v;
    std::println("{}", *std::ranges::find(c, 42));
    return 0;
}

//--- projections.cpp
#include <algorithm>
#include <compare>
#include <cstdint>
#include <deque>
#include <flat_map>
#include <format>
#include <functional>
#include <iterator>
#include <memory>
#include <numeric>
#include <print>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>
struct Person {
    std::string name;
    int32_t age;
};
int main() {
    std::vector<Person> v = {Person{"Ann", 30}, Person{"Bob", 20}, Person{"Cid", 40}, Person{"Dan", 20}};
    auto age = [](const Person& p) { return p.age; };
    auto name = [](const Person& p) -> const std::string& { return p.name; };
    std::println("{} {}", std::ranges::find(v, 40, age)->name, std::ranges::find(v, "Dan", name)->age);
    std::println("{}", std::ranges::find_if(v, [](int32_t a) { return a < 30; }, age)->name);
    std::println("{}", std::ranges::find_if_not(v, [](int32_t a) { return a >= 30; }, age)->name);
    std::println("{} {}", std::ranges::contains(v, 40, age), std::ranges::contains(v, "Eve", name));
    std::println("{} {}", std::ranges::count(v, 20, age), std::ranges::count_if(v, [](int32_t a) { return a > 20; }, age));
    std::println("{} {}", std::ranges::min_element(v, std::ranges::less{}, age)->name, std::ranges::max_element(v, std::ranges::less{}, age)->name);
    std::println("{} {}", std::ranges::all_of(v, [](int32_t a) { return a > 10; }, age), std::ranges::any_of(v, [](int32_t a) { return a > 50; }, age));
    std::println("{}", std::ranges::none_of(v, [](int32_t a) { return a > 50; }, age));
    int32_t sum = 0;
    std::ranges::for_each(v, [&](int32_t a) { sum += a; }, age);
    std::println("{}", sum);
    std::ranges::stable_sort(v, std::ranges::less{}, age);
    std::println("{} {} {} {}", v[0].name, v[1].name, v[2].name, v[3].name);
    std::println("{} {}", std::ranges::lower_bound(v, 30, std::ranges::less{}, age)->name, std::ranges::upper_bound(v, 30, std::ranges::less{}, age)->name);
    std::println("{} {}", std::ranges::binary_search(v, 40, std::ranges::less{}, age), std::ranges::binary_search(v, 41, std::ranges::less{}, age));
    std::ranges::sort(v, std::ranges::greater{}, name);
    std::println("{} {}", v[0].name, v[3].name);
    auto end = std::ranges::remove_if(v, [](int32_t a) { return a == 20; }, age).begin();
    std::println("{} {}", end - v.begin(), v[0].name);
    std::println("{} {}", std::ranges::min(v[0], v[1], std::ranges::less{}, age).name, std::ranges::max(v[0], v[1], std::ranges::less{}, age).name);
    return 0;
}

//--- equal-forms.cpp
#include <algorithm>
#include <compare>
#include <cstdint>
#include <deque>
#include <flat_map>
#include <format>
#include <functional>
#include <iterator>
#include <memory>
#include <numeric>
#include <print>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>
int main() {
    std::vector<int32_t> a = {1, 2, 3};
    std::deque<int64_t> b = {1, 2, 3};
    std::vector<int32_t> c = {1, 2};
    std::vector<int32_t> d = {-1, 2, -3};
    std::println("{} {}", std::ranges::equal(a, a), std::ranges::equal(a, c));
    std::println("{}", std::ranges::equal(a, b, [](int32_t x, int64_t y) { return int64_t(x) == y; }));
    auto square = [](int32_t x) { return x * x; };
    std::println("{} {}", std::ranges::equal(a, d), std::ranges::equal(a, d, std::ranges::equal_to{}, square, square));
    std::println("{}", std::ranges::equal(std::string_view{"ab"}, std::string{"ab"}));
    std::vector<int32_t> none;
    std::println("{} {}", std::ranges::equal(none, none), std::ranges::equal(none, a));
    return 0;
}

//--- equal-sizes.cpp
#include <algorithm>
#include <compare>
#include <cstdint>
#include <deque>
#include <flat_map>
#include <format>
#include <functional>
#include <iterator>
#include <memory>
#include <numeric>
#include <print>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>
int main() {
    std::vector<int32_t> a = {1, 2, 3};
    std::vector<int32_t> b = {1, 2};
    int32_t calls = 0;
    bool same = std::ranges::equal(a, b, [&](int32_t x, int32_t y) { ++calls; return x == y; });
    std::println("{} {}", same, calls);
    return 0;
}

//--- ties.cpp
#include <algorithm>
#include <compare>
#include <cstdint>
#include <deque>
#include <flat_map>
#include <format>
#include <functional>
#include <iterator>
#include <memory>
#include <numeric>
#include <print>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>
struct Item {
    int32_t key;
    int32_t at;
};
int main() {
    std::vector<Item> v = {Item{1, 0}, Item{5, 1}, Item{1, 2}, Item{5, 3}};
    auto key = [](const Item& i) { return i.key; };
    std::println("{} {}", std::ranges::min_element(v, std::ranges::less{}, key)->at, std::ranges::max_element(v, std::ranges::less{}, key)->at);
    auto by = [](const Item& a, const Item& b) { return a.key < b.key; };
    std::println("{} {}", std::ranges::min(v[0], v[2], by).at, std::ranges::max(v[1], v[3], by).at);
    std::println("{} {}", std::ranges::min(v[2], v[0], by).at, std::ranges::max(v[3], v[1], by).at);
    std::println("{} {} {}", std::ranges::min(3, 4), std::ranges::max(3.5, 2.5), std::ranges::max(std::string_view{"a"}, std::string_view{"b"}));
    std::vector<int32_t> none;
    std::println("{}", std::ranges::min_element(none) == none.end());
    return 0;
}

//--- quantifiers-empty.cpp
#include <algorithm>
#include <compare>
#include <cstdint>
#include <deque>
#include <flat_map>
#include <format>
#include <functional>
#include <iterator>
#include <memory>
#include <numeric>
#include <print>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>
int main() {
    std::vector<int32_t> none;
    auto no = [](int32_t) { return false; };
    std::println("{} {} {}", std::ranges::all_of(none, no), std::ranges::any_of(none, no), std::ranges::none_of(none, no));
    int32_t calls = 0;
    std::vector<int32_t> v = {1, 2, 3, 4};
    bool any = std::ranges::any_of(v, [&](int32_t x) { ++calls; return x == 2; });
    std::println("{} {}", any, calls);
    return 0;
}

//--- fold.cpp
#include <algorithm>
#include <compare>
#include <cstdint>
#include <deque>
#include <flat_map>
#include <format>
#include <functional>
#include <iterator>
#include <memory>
#include <numeric>
#include <print>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>
int main() {
    std::vector<std::string> v = {"a", "b", "c"};
    std::string all = std::ranges::fold_left(v, std::string{"<"}, [](std::string a, const std::string& b) { return a + b + ","; });
    std::println("{}", all);
    std::vector<int32_t> n = {10, 2, 3};
    std::println("{}", std::ranges::fold_left(n, 100, [](int32_t a, int32_t b) { return a - b; }));
    return 0;
}

//--- fold-type.cpp
#include <algorithm>
#include <compare>
#include <cstdint>
#include <deque>
#include <flat_map>
#include <format>
#include <functional>
#include <iterator>
#include <memory>
#include <numeric>
#include <print>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>
int main() {
    std::vector<int32_t> n = {2000000000, 2000000000};
    auto add = [](int64_t a, int32_t b) { return a + int64_t(b); };
    std::println("{}", std::ranges::fold_left(n, int64_t(0), add));
    std::ranges::fold_left(n, 0, add);
    return 0;
}

//--- for-each-state.cpp
#include <algorithm>
#include <compare>
#include <cstdint>
#include <deque>
#include <flat_map>
#include <format>
#include <functional>
#include <iterator>
#include <memory>
#include <numeric>
#include <print>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>
struct Sum {
    int32_t total;
    void operator()(int32_t x) { total += x; }
};
int main() {
    std::vector<int32_t> v = {1, 2, 3};
    std::ranges::for_each(v, [](int32_t& x) { x *= 10; });
    Sum s = std::ranges::for_each(v, Sum{0}).fun;
    std::println("{} {}", v, s.total);
    return 0;
}

//--- made-on-the-spot.cpp
#include <algorithm>
#include <compare>
#include <cstdint>
#include <deque>
#include <flat_map>
#include <format>
#include <functional>
#include <iterator>
#include <memory>
#include <numeric>
#include <print>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>
int main() {
    std::flat_map<int32_t, std::string> m;
    m[2] = "two";
    m[1] = "one";
    m[3] = "three";
    std::println("{}", std::ranges::count_if(m, [](const auto& e) { return e.second.size() == size_t(3); }));
    std::println("{}", (*std::ranges::find_if(m, [](const auto& e) { return e.first > 1; })).second);
    std::println("{} {}", std::ranges::any_of(m, [](const auto& e) { return e.first == 3; }), std::ranges::all_of(m, [](const auto& e) { return e.first == 3; }));
    std::ranges::for_each(m, [](auto&& e) { e.second += "!"; });
    std::println("{}", m);
    std::println("{}", std::ranges::fold_left(m, 0, [](int32_t a, const auto& e) { return a + e.first; }));
    auto key = [](const auto& e) { return e.first; };
    std::println("{} {}", std::ranges::lower_bound(m, 2, std::ranges::less{}, key) - m.begin(), std::ranges::contains(m, 3, key));
    std::println("{}", std::ranges::max_element(m, std::ranges::less{}, key)->second);
    return 0;
}

//--- hash-table.cpp
#include <algorithm>
#include <compare>
#include <cstdint>
#include <deque>
#include <flat_map>
#include <format>
#include <functional>
#include <iterator>
#include <memory>
#include <numeric>
#include <print>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>
int main() {
    std::unordered_map<int32_t, int32_t> m;
    for (int32_t i = 0; i < 100; ++i) {
        m[i] = i * i;
    }
    std::println("{}", std::ranges::count_if(m, [](const auto& e) { return e.second % 2 == 0; }));
    std::println("{}", std::ranges::find_if(m, [](const auto& e) { return e.second == 81; })->first);
    std::println("{}", std::ranges::max_element(m, std::ranges::less{}, [](const auto& e) { return e.second; })->first);
    std::println("{}", std::ranges::fold_left(m, 0, [](int32_t a, const auto& e) { return a + e.first; }));
    return 0;
}

//--- step-by-step.cpp
#include <algorithm>
#include <compare>
#include <cstdint>
#include <deque>
#include <flat_map>
#include <format>
#include <functional>
#include <iterator>
#include <memory>
#include <numeric>
#include <print>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>
class Step {
    int32_t* p_;

public:
    using value_type = int32_t;
    using difference_type = ptrdiff_t;
    constexpr Step() : p_{nullptr} {}
    constexpr Step(int32_t* p) : p_{p} {}
    constexpr int32_t& operator*() const { return *p_; }
    constexpr Step& operator++() { ++p_; return *this; }
    constexpr Step operator++(int32_t) { Step old = *this; ++p_; return old; }
    constexpr Step& operator--() { --p_; return *this; }
    constexpr Step operator--(int32_t) { Step old = *this; --p_; return old; }
    constexpr bool operator==(const Step& o) const { return p_ == o.p_; }
};
struct Steps {
    std::vector<int32_t> v;
    Step begin() { return Step{v.data()}; }
    Step end() { return Step{v.data() + v.size()}; }
};
int main() {
    Steps s{std::vector<int32_t>{{3, 1, 4, 1, 5}}};
    std::println("{} {}", *std::ranges::find(s, 4), *std::ranges::max_element(s));
    std::ranges::reverse(s);
    std::println("{}", s.v);
    auto end = std::ranges::remove_if(s, [](int32_t x) { return x == 1; }).begin();
    auto at = s.begin();
    ++at;
    ++at;
    ++at;
    std::println("{} {}", at == end, s.v[0]);
    std::ranges::fill(s, 7);
    std::println("{} {}", s.v, std::ranges::count(s, 7));
    Steps one{std::vector<int32_t>{{1}}};
    std::ranges::reverse(one);
    Steps even{std::vector<int32_t>{{1, 2}}};
    std::ranges::reverse(even);
    std::println("{} {}", one.v, even.v);
    return 0;
}

//--- step-by-step-search.cpp
#include <algorithm>
#include <compare>
#include <cstdint>
#include <deque>
#include <flat_map>
#include <format>
#include <functional>
#include <iterator>
#include <memory>
#include <numeric>
#include <print>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>
class Step {
    int32_t* p_;

public:
    using value_type = int32_t;
    using difference_type = ptrdiff_t;
    constexpr Step() : p_{nullptr} {}
    constexpr Step(int32_t* p) : p_{p} {}
    constexpr int32_t& operator*() const { return *p_; }
    constexpr Step& operator++() { ++p_; return *this; }
    constexpr Step operator++(int32_t) { Step old = *this; ++p_; return old; }
    constexpr Step& operator--() { --p_; return *this; }
    constexpr Step operator--(int32_t) { Step old = *this; --p_; return old; }
    constexpr bool operator==(const Step& o) const { return p_ == o.p_; }
};
struct Steps {
    std::vector<int32_t> v;
    Step begin() { return Step{v.data()}; }
    Step end() { return Step{v.data() + v.size()}; }
};
int main() {
    Steps s{std::vector<int32_t>{{1, 3, 4}}};
    std::println("{}", *std::ranges::lower_bound(s, 2));
    return 0;
}

//--- by-number.cpp
#include <algorithm>
#include <compare>
#include <cstdint>
#include <deque>
#include <flat_map>
#include <format>
#include <functional>
#include <iterator>
#include <memory>
#include <numeric>
#include <print>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>
class Jump {
    int32_t* p_;

public:
    using value_type = int32_t;
    using difference_type = ptrdiff_t;
    constexpr Jump() : p_{nullptr} {}
    constexpr Jump(int32_t* p) : p_{p} {}
    constexpr int32_t& operator*() const { return *p_; }
    constexpr int32_t& operator[](ptrdiff_t n) const { return p_[n]; }
    constexpr Jump& operator++() { ++p_; return *this; }
    constexpr Jump operator++(int32_t) { Jump old = *this; ++p_; return old; }
    constexpr Jump& operator--() { --p_; return *this; }
    constexpr Jump operator--(int32_t) { Jump old = *this; --p_; return old; }
    constexpr Jump& operator+=(ptrdiff_t n) { p_ += n; return *this; }
    constexpr Jump& operator-=(ptrdiff_t n) { p_ -= n; return *this; }
    constexpr Jump operator+(ptrdiff_t n) const { return Jump{p_ + n}; }
    constexpr Jump operator-(ptrdiff_t n) const { return Jump{p_ - n}; }
    friend constexpr Jump operator+(ptrdiff_t n, const Jump& j) { return j + n; }
    constexpr ptrdiff_t operator-(const Jump& o) const { return p_ - o.p_; }
    constexpr bool operator==(const Jump& o) const { return p_ == o.p_; }
    constexpr std::strong_ordering operator<=>(const Jump& o) const { return p_ <=> o.p_; }
};
struct Jumps {
    std::vector<int32_t> v;
    Jump begin() { return Jump{v.data()}; }
    Jump end() { return Jump{v.data() + v.size()}; }
};
int main() {
    Jumps s{std::vector<int32_t>{}};
    for (int32_t i = 0; i < 1000; ++i) {
        s.v.push_back(i * 7919 % 1009);
    }
    std::vector<int32_t> w = s.v;
    std::vector<int32_t> x = s.v;
    std::ranges::sort(s);
    std::ranges::sort(w);
    std::println("{} {}", s.v == w, *std::ranges::lower_bound(s, 500));
    s.v = x;
    std::ranges::stable_sort(s, std::ranges::greater{});
    std::ranges::reverse(s);
    std::println("{} {}", s.v == w, std::ranges::binary_search(s, 1));
    s.v = x;
    std::ranges::make_heap(s);
    std::println("{}", std::ranges::is_heap(s));
    std::ranges::pop_heap(s);
    std::println("{}", s.v.back() == w.back());
    s.v = x;
    std::ranges::sort(s, [](int32_t a, int32_t b) { return a > b; });
    std::println("{}", s.v.front() == w.back());
    std::reverse_iterator<Jump> r{s.end()};
    std::println("{} {}", *r, r[ptrdiff_t(1)] == s.v[998]);
    return 0;
}

//--- sentinel.cpp
#include <algorithm>
#include <compare>
#include <cstdint>
#include <deque>
#include <flat_map>
#include <format>
#include <functional>
#include <iterator>
#include <memory>
#include <numeric>
#include <print>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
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
    Text t{"hello world"};
    std::println("{} {}", std::ranges::count(t, 'o'), std::ranges::contains(t, 'w'));
    std::println("{} {}", *std::ranges::find(t, 'e'), *std::ranges::max_element(t));
    std::println("{} {}", std::ranges::equal(t, std::string_view{"hello world"}), std::ranges::equal(t, std::string_view{"hello"}));
    std::println("{}", std::ranges::all_of(t, [](char c) { return c != 'z'; }));
    return 0;
}

//--- temporaries.cpp
#include <algorithm>
#include <compare>
#include <cstdint>
#include <deque>
#include <flat_map>
#include <format>
#include <functional>
#include <iterator>
#include <memory>
#include <numeric>
#include <print>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>
int main() {
    std::vector<int32_t> v = {5, 6, 7};
    std::println("{}", *std::ranges::find(std::span<int32_t>{v.data(), v.size()}, 6));
    std::string_view s = "key=value";
    std::println("{}", *(std::ranges::find(s.substr(1), '=') + 1));
    std::println("{}", *std::ranges::max_element(s.substr(4)));
    std::println("{}", *std::ranges::lower_bound(std::span<int32_t>{v.data(), v.size()}, 7));
    std::ranges::sort(std::span<int32_t>{v.data(), v.size()}, std::ranges::greater{});
    std::println("{} {}", v, std::ranges::count(std::vector<int32_t>{{1, 1}}, 1));
    return 0;
}

//--- temporaries-own.cpp
#include <algorithm>
#include <compare>
#include <cstdint>
#include <deque>
#include <flat_map>
#include <format>
#include <functional>
#include <iterator>
#include <memory>
#include <numeric>
#include <print>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>
struct View {
    int32_t* p;
    int32_t n;
    int32_t* begin() const { return p; }
    int32_t* end() const { return p + n; }
};
template <>
constexpr bool std::ranges::enable_borrowed_range<View> = true;
int main() {
    std::vector<int32_t> v = {5, 6, 7};
    std::println("{}", *std::ranges::find(View{v.data(), 3}, 6));
    return 0;
}

//--- temporaries-gone.cpp
#include <algorithm>
#include <compare>
#include <cstdint>
#include <deque>
#include <flat_map>
#include <format>
#include <functional>
#include <iterator>
#include <memory>
#include <numeric>
#include <print>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>
int main() {
    auto it = std::ranges::find(std::vector<int32_t>{{1, 2}}, 2);
    return 0;
}

//--- bounds.cpp
#include <algorithm>
#include <compare>
#include <cstdint>
#include <deque>
#include <flat_map>
#include <format>
#include <functional>
#include <iterator>
#include <memory>
#include <numeric>
#include <print>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>
int main() {
    std::vector<int32_t> v = {1, 3, 3, 3, 5, 9};
    for (int32_t x = 0; x <= 10; ++x) {
        std::print("{}{}{},", std::ranges::lower_bound(v, x) - v.begin(), std::ranges::upper_bound(v, x) - v.begin(), std::ranges::binary_search(v, x));
    }
    std::println("");
    std::vector<std::string> w = {"b", "d", "f"};
    std::println("{} {}", *std::ranges::lower_bound(w, "c"), std::ranges::binary_search(w, "f"));
    std::vector<int32_t> down = {9, 5, 1};
    std::println("{}", std::ranges::lower_bound(down, 5, std::ranges::greater{}) - down.begin());
    std::vector<int32_t> none;
    std::println("{}", std::ranges::upper_bound(none, 1) == none.end());
    return 0;
}

//--- bounds-one-way.cpp
#include <algorithm>
#include <compare>
#include <cstdint>
#include <deque>
#include <flat_map>
#include <format>
#include <functional>
#include <iterator>
#include <memory>
#include <numeric>
#include <print>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>
struct Entry {
    int32_t key;
};
int main() {
    std::vector<Entry> v = {Entry{1}, Entry{4}, Entry{6}};
    std::println("{}", std::ranges::lower_bound(v, 3, [](const Entry& e, int32_t k) { return e.key < k; })->key);
    std::println("{}", std::ranges::upper_bound(v, 4, [](int32_t k, const Entry& e) { return k < e.key; })->key);
    return 0;
}

//--- sort-orders.cpp
#include <algorithm>
#include <compare>
#include <cstdint>
#include <deque>
#include <flat_map>
#include <format>
#include <functional>
#include <iterator>
#include <memory>
#include <numeric>
#include <print>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>
#include <array>
int main() {
    std::vector<int32_t> v;
    uint32_t s = uint32_t(1);
    for (int32_t i = 0; i < 3000; ++i) {
        s = s * uint32_t(1103515245) + uint32_t(12345);
        v.push_back(int32_t(s >> uint32_t(20)) % 500);
    }
    std::vector<int32_t> w = v;
    std::ranges::sort(v);
    std::println("{} {} {}", v[0], v[1500], v[2999]);
    std::ranges::sort(w, std::ranges::greater{});
    std::ranges::reverse(w);
    std::println("{}", v == w);
    std::array<double, 4> d = {2.5, -1.0, 0.0, 1e300};
    std::ranges::sort(d);
    std::println("{}", d);
    std::string t = "sorted";
    std::ranges::sort(t);
    std::println("{}", t);
    std::vector<int32_t> none;
    std::ranges::sort(none);
    std::println("{}", none);
    return 0;
}

//--- sort-moves-only.cpp
#include <algorithm>
#include <compare>
#include <cstdint>
#include <deque>
#include <flat_map>
#include <format>
#include <functional>
#include <iterator>
#include <memory>
#include <numeric>
#include <print>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>
int main() {
    std::vector<std::unique_ptr<int32_t>> v;
    for (int32_t i = 0; i < 200; ++i) {
        v.push_back(std::make_unique<int32_t>(i * 77 % 199));
    }
    auto by = [](const auto& a, const auto& b) { return *a < *b; };
    std::ranges::sort(v, by);
    std::println("{} {} {}", *v[0], *v[1], *v[199]);
    std::ranges::stable_sort(v, [](const auto& a, const auto& b) { return *a > *b; });
    std::println("{} {}", *v[0], *v[199]);
    std::ranges::reverse(v);
    void(std::ranges::remove_if(v, [](const auto& p) { return *p % 2 == 0; }));
    std::println("{}", *v[0]);
    return 0;
}

//--- sort-by-reference.cpp
#include <algorithm>
#include <compare>
#include <cstdint>
#include <deque>
#include <flat_map>
#include <format>
#include <functional>
#include <iterator>
#include <memory>
#include <numeric>
#include <print>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>
int main() {
    std::vector<int32_t> v;
    for (int32_t i = 0; i < 200; ++i) {
        v.push_back(i * 77 % 199);
    }
    std::ranges::sort(v, [](int32_t& a, int32_t& b) { return a < b; });
    std::println("{} {}", v[0], v[199]);
    std::ranges::sort(v, std::ranges::greater{}, [](int32_t& a) -> int32_t& { return a; });
    std::println("{} {}", v[0], v[199]);
    std::println("{}", *std::ranges::lower_bound(v, 100, std::ranges::greater{}, [](int32_t& a) -> int32_t& { return a; }));
    return 0;
}

//--- remove.cpp
#include <algorithm>
#include <compare>
#include <cstdint>
#include <deque>
#include <flat_map>
#include <format>
#include <functional>
#include <iterator>
#include <memory>
#include <numeric>
#include <print>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>
int main() {
    std::vector<std::string> v = {"a", "bb", "c", "dd", "e"};
    auto end = std::ranges::remove_if(v, [](const std::string& s) { return s.size() == size_t(2); }).begin();
    v.erase(end, v.end());
    std::println("{}", v);
    std::println("{}", std::ranges::remove_if(v, [](const std::string&) { return false; }).begin() == v.end());
    return 0;
}

//--- at-compile-time.cpp
#include <algorithm>
#include <compare>
#include <cstdint>
#include <deque>
#include <flat_map>
#include <format>
#include <functional>
#include <iterator>
#include <memory>
#include <numeric>
#include <print>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>
#include <array>
constexpr int32_t work() {
    std::array<int32_t, 6> a = {5, 2, 6, 1, 3, 4};
    std::ranges::sort(a);
    std::ranges::reverse(a);
    std::ranges::sort(a, std::ranges::less{}, [](int32_t x) { return x * 5 % 7; });
    int32_t n = a[0] * 1000 + a[5] * 100;
    n += int32_t(std::ranges::count_if(a, [](int32_t x) { return x > 2; })) * 10;
    std::ranges::fill(a, 1);
    return n + std::ranges::fold_left(a, 0, [](int32_t x, int32_t y) { return x + y; });
}
int main() {
    constexpr int32_t n = work();
    std::println("{}", n);
    return 0;
}

//--- reverse-iterators.cpp
#include <algorithm>
#include <compare>
#include <cstdint>
#include <deque>
#include <flat_map>
#include <format>
#include <functional>
#include <iterator>
#include <memory>
#include <numeric>
#include <print>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>
int main() {
    std::vector<int32_t> v = {1, 2, 3, 4};
    std::reverse_iterator r{v.end()};
    std::println("{} {} {}", *r, r[2], *(r + 1));
    ++r;
    r++;
    std::println("{} {} {}", *r, *r.base(), v.rend() - r);
    --r;
    r += 2;
    r -= 1;
    std::println("{} {} {}", *r, r < v.rend(), r == v.rbegin() + 2);
    std::vector<int32_t>::const_reverse_iterator c = v.rbegin();
    std::println("{}", *c);
    std::vector<std::string> w = {"a", "bcd"};
    std::println("{}", w.rbegin()->size());
    return 0;
}

//--- back-inserter.cpp
#include <algorithm>
#include <compare>
#include <cstdint>
#include <deque>
#include <flat_map>
#include <format>
#include <functional>
#include <iterator>
#include <memory>
#include <numeric>
#include <print>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>
int main() {
    std::vector<int32_t> v = {1};
    auto out = std::back_inserter(v);
    *out++ = 2;
    *out = 3;
    ++out;
    *out = 4;
    std::println("{}", v);
    std::deque<std::unique_ptr<int32_t>> d;
    *std::back_inserter(d) = std::make_unique<int32_t>(5);
    std::println("{}", *d[0]);
    std::string s;
    std::format_to(std::back_inserter(s), "{}-{}", 1, 2);
    std::println("{}", s);
    return 0;
}

//--- function-objects.cpp
#include <algorithm>
#include <compare>
#include <cstdint>
#include <deque>
#include <flat_map>
#include <format>
#include <functional>
#include <iterator>
#include <memory>
#include <numeric>
#include <print>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>
int main() {
    std::println("{} {} {}", std::ranges::less{}(1, 2), std::ranges::greater{}(1, 2), std::ranges::equal_to{}(2, 2));
    std::println("{}", std::ranges::less{}(std::string{"a"}, std::string_view{"b"}));
    int32_t x = 5;
    std::identity{}(x) = 6;
    std::println("{}", x);
    return 0;
}

//--- errors.cpp
#include <algorithm>
#include <compare>
#include <cstdint>
#include <deque>
#include <flat_map>
#include <format>
#include <functional>
#include <iterator>
#include <memory>
#include <numeric>
#include <print>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>
struct Plain {
    int32_t v;
};
struct NoIterators {
    int32_t begin() { return 1; }
    int32_t end() { return 2; }
};
int main() {
    std::vector<Plain> v = {Plain{1}};
    const std::vector<int32_t> c = {2, 1};
    NoIterators n;
    std::ranges::find(v, Plain{1});
    std::ranges::count(v, 3);
    std::ranges::contains(v, Plain{1});
    std::ranges::equal(v, v);
    std::ranges::min(v[0], v[0]);
    std::ranges::max_element(v);
    std::ranges::lower_bound(v, Plain{1});
    std::ranges::binary_search(v, Plain{1});
    std::ranges::sort(v);
    std::ranges::fill(v, 3);
    std::ranges::reverse(c);
    std::ranges::for_each(v, [](int32_t) {});
    std::ranges::count(n, 1);
    std::ranges::count(5, 1);
    return 0;
}

//--- other-names.cpp
#include <algorithm>
#include <compare>
#include <cstdint>
#include <deque>
#include <flat_map>
#include <format>
#include <functional>
#include <iterator>
#include <memory>
#include <numeric>
#include <print>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>
int main() {
    std::vector<int32_t> v = {1};
    auto a = std::next(v.begin());
    auto b = std::distance(v.begin(), v.end());
    auto c = std::begin(v);
    auto d = std::accumulate(v.begin(), v.end(), 0);
    std::ranges::sort(v);
    return 0;
}
