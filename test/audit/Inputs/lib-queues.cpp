// The C++ twins of test/audit/lib-queues.kn, for utils/audit.py --cxx.

//--- deque-made.cpp
#include <algorithm>
#include <cstdint>
#include <deque>
#include <format>
#include <memory>
#include <print>
#include <queue>
#include <ranges>
#include <span>
#include <string>
#include <vector>
int main() {
    std::deque<int32_t> a;
    std::deque<int32_t> b = {1, 2, 3};
    std::deque<int32_t> c(size_t(2), 7);
    std::deque<int64_t> e(std::from_range, b);
    std::deque<int32_t> f = b;
    std::deque<int32_t> g = std::move(f);
    std::println("{} {} {} {} {} {}", a, b, c, e, f.empty(), g);
    a = b;
    b = {4};
    g.assign(3, 9);
    c.assign_range(a);
    std::println("{} {} {} {}", a, b, g, c);
    return 0;
}

//--- deque-ends.cpp
#include <algorithm>
#include <cstdint>
#include <deque>
#include <format>
#include <memory>
#include <print>
#include <queue>
#include <ranges>
#include <span>
#include <string>
#include <vector>
int main() {
    std::deque<std::string> d;
    d.push_back("b");
    d.push_front("a");
    d.emplace_back("c") += "!";
    d.emplace_front("z") += "?";
    std::println("{} {} {} {}", d, d.front(), d.back(), d.size());
    d.pop_front();
    d.pop_back();
    std::println("{} {}", d, d[1]);
    d.resize(4);
    d.resize(5, "e");
    std::println("{}", d);
    d.resize(1);
    d.shrink_to_fit();
    std::println("{}", d);
    return 0;
}

//--- deque-middle.cpp
#include <algorithm>
#include <cstdint>
#include <deque>
#include <format>
#include <memory>
#include <print>
#include <queue>
#include <ranges>
#include <span>
#include <string>
#include <vector>
int main() {
    std::deque<int32_t> d = {1, 2, 3, 4, 5, 6};
    auto a = d.insert(d.begin() + 1, 10);
    std::println("{} {}", *a, a - d.begin());
    auto b = d.insert(d.end() - 1, 2, 20);
    std::println("{} {}", *b, b - d.begin());
    auto c = d.emplace(d.begin() + 4, 30);
    std::println("{} {}", d, c - d.begin());
    auto e = d.erase(d.begin() + 1);
    std::println("{} {}", *e, d);
    auto f = d.erase(d.begin() + 2, d.begin() + 5);
    std::println("{} {}", *f, d);
    std::println("{}", d.erase(d.begin(), d.end()) == d.end());
    return 0;
}

//--- deque-ranges.cpp
#include <algorithm>
#include <cstdint>
#include <deque>
#include <format>
#include <memory>
#include <print>
#include <queue>
#include <ranges>
#include <span>
#include <string>
#include <vector>
int main() {
    std::deque<int32_t> d = {1, 2};
    std::vector<int32_t> v = {7, 8, 9};
    d.append_range(v);
    d.prepend_range(v);
    auto it = d.insert_range(d.begin() + 4, std::span<int32_t>{v.data(), size_t(2)});
    std::println("{} {}", d, it - d.begin());
    return 0;
}

//--- deque-own-elements.cpp
#include <algorithm>
#include <cstdint>
#include <deque>
#include <format>
#include <memory>
#include <print>
#include <queue>
#include <ranges>
#include <span>
#include <string>
#include <vector>
int main() {
    std::deque<std::string> d = {"a long enough one for the heap", "b", "c"};
    d.push_back(d[0]);
    d.push_front(d[1]);
    d.insert(d.begin() + 2, d[4]);
    d.insert(d.begin() + 1, 2, d[3]);
    d.emplace(d.begin() + 3, d[0]);
    std::println("{}", d);
    return 0;
}

//--- deque-references.cpp
#include <algorithm>
#include <cstdint>
#include <deque>
#include <format>
#include <memory>
#include <print>
#include <queue>
#include <ranges>
#include <span>
#include <string>
#include <vector>
int main() {
    std::deque<int32_t> d = {5};
    int32_t& kept = d[0];
    for (int32_t i = 0; i < 10000; ++i) {
        d.push_back(i);
        d.push_front(i);
    }
    kept += 1;
    for (int32_t i = 0; i < 10000; ++i) {
        d.pop_front();
    }
    std::println("{} {} {}", kept, d.front(), &kept == &d.front());
    return 0;
}

//--- deque-moves.cpp
#include <algorithm>
#include <cstdint>
#include <deque>
#include <format>
#include <memory>
#include <print>
#include <queue>
#include <ranges>
#include <span>
#include <string>
#include <vector>
struct Tr {
    int32_t id;
    constexpr Tr(int32_t n) : id{n} {}
    Tr(const Tr& o) : id{o.id} { std::println("copy {}", id); }
    Tr(Tr&& o) : id{o.id} { std::println("move {}", id); o.id = -1; }
    ~Tr() { if (id >= 0) { std::println("gone {}", id); } }
};
int main() {
    std::deque<Tr> d;
    d.emplace_back(1);
    d.emplace_back(2);
    d.emplace_front(0);
    std::println("--");
    d.push_back(Tr{3});
    std::println("--");
    std::deque<Tr> e = std::move(d);
    std::println("-- {}", e.size());
    e.pop_front();
    e.pop_back();
    std::println("--");
    return 0;
}

//--- deque-pinned.cpp
#include <algorithm>
#include <cstdint>
#include <deque>
#include <format>
#include <memory>
#include <print>
#include <queue>
#include <ranges>
#include <span>
#include <string>
#include <vector>
struct Pin {
    int32_t v;
    constexpr Pin(int32_t n) : v{n} {}
    Pin(const Pin&) = delete;
    Pin& operator=(const Pin&) = delete;
};
int main() {
    std::deque<Pin> d;
    for (int32_t i = 0; i < 3000; ++i) {
        d.emplace_back(i);
        d.emplace_front(-i);
    }
    d.pop_front();
    int64_t s = 0;
    for (const Pin& p : d) {
        s += int64_t(p.v);
    }
    std::println("{} {} {}", s, d.front().v, d.back().v);
    return 0;
}

//--- deque-iterators.cpp
#include <algorithm>
#include <cstdint>
#include <deque>
#include <format>
#include <memory>
#include <print>
#include <queue>
#include <ranges>
#include <span>
#include <string>
#include <vector>
int main() {
    std::deque<int32_t> d;
    for (int32_t i = 0; i < 5000; ++i) {
        d.push_back(i);
    }
    auto it = d.begin() + 2500;
    std::println("{} {} {} {}", *it, it[2000], it[-2000], *(it - 1));
    std::println("{} {} {}", d.end() - it, it < d.end(), it - d.begin());
    std::deque<int32_t>::const_iterator c = it;
    std::println("{} {}", c == it, *(2 + c));
    it += 2000;
    it -= 4000;
    std::println("{} {} {}", *it++, *it--, *--it);
    int64_t s = 0;
    for (auto r = d.rbegin(); r != d.rend(); ++r) {
        s = s * 31 % 1000003 + int64_t(*r);
    }
    size_t back = 10;
    std::println("{} {} {} {}", s, *d.rbegin(), d.rbegin()[4999], *(d.rbegin() + back));
    return 0;
}

//--- deque-full-blocks.cpp
#include <algorithm>
#include <cstdint>
#include <deque>
#include <format>
#include <memory>
#include <print>
#include <queue>
#include <ranges>
#include <span>
#include <string>
#include <vector>
int main() {
    std::vector<std::deque<int32_t>> all;
    int64_t n = 0;
    int64_t s = 0;
    for (int32_t round = 0; round < 40; ++round) {
        std::deque<int32_t> d;
        std::deque<int32_t> e;
        for (int32_t i = 0; i < 16384; ++i) {
            d.push_front(i);
            e.push_back(i);
        }
        for (int32_t x : d) {
            s += int64_t(x);
            ++n;
        }
        auto last = d.end();
        --last;
        s += int64_t(*last) + int64_t(d.end() - d.begin());
        if (d.begin() + 16384 != d.end()) {
            s = 0;
        }
        all.push_back(std::move(d));
        if (round % 2 == 0) {
            all.push_back(std::move(e));
        }
    }
    std::println("{} {}", n, s);
    return 0;
}

//--- deque-compare.cpp
#include <algorithm>
#include <cstdint>
#include <deque>
#include <format>
#include <memory>
#include <print>
#include <queue>
#include <ranges>
#include <span>
#include <string>
#include <vector>
int main() {
    std::deque<int32_t> a = {1, 2, 3};
    std::deque<int32_t> b = {1, 2, 4};
    std::deque<int32_t> c = {1, 2};
    std::println("{} {} {} {}", a == b, a < b, c < a, a == a);
    std::println("{}", std::is_gt(a <=> c));
    return 0;
}

//--- deque-of-itself.cpp
#include <algorithm>
#include <cstdint>
#include <deque>
#include <format>
#include <memory>
#include <print>
#include <queue>
#include <ranges>
#include <span>
#include <string>
#include <vector>
struct Node {
    int32_t v;
    std::deque<Node> below;
};
int main() {
    Node n{1, std::deque<Node>{}};
    n.below.push_back(Node{2, std::deque<Node>{}});
    Node m = n;
    std::println("{}", m.below[0].v);
    return 0;
}
//> 2

//--- deque-erasure.cpp
#include <algorithm>
#include <cstdint>
#include <deque>
#include <format>
#include <memory>
#include <print>
#include <queue>
#include <ranges>
#include <span>
#include <string>
#include <vector>
int main() {
    std::deque<int32_t> d = {1, 2, 3, 2, 5, 6};
    size_t a = std::erase(d, 2);
    size_t b = std::erase_if(d, [](int32_t x) { return x > 4; });
    std::println("{} {} {}", a, b, d);
    return 0;
}

//--- deque-sort.cpp
#include <algorithm>
#include <cstdint>
#include <deque>
#include <format>
#include <memory>
#include <print>
#include <queue>
#include <ranges>
#include <span>
#include <string>
#include <vector>
int main() {
    std::deque<int32_t> d;
    int32_t x = 1;
    for (int32_t i = 0; i < 5000; ++i) {
        x = (x * 211 + 17) % 7919;
        d.push_front(x);
    }
    std::ranges::sort(d);
    std::println("{} {} {}", d[0], d[2500], d[4999]);
    std::ranges::stable_sort(d, std::greater<>{}, [](int32_t n) { return n % 10; });
    std::println("{} {} {}", d[0], d[1], d[4999]);
    std::ranges::reverse(d);
    std::println("{} {}", d[0], std::ranges::find(d, 3) - d.begin());
    return 0;
}

//--- deque-constexpr.cpp
#include <algorithm>
#include <cstdint>
#include <deque>
#include <format>
#include <memory>
#include <print>
#include <queue>
#include <ranges>
#include <span>
#include <string>
#include <vector>
constexpr int32_t sum() {
    std::deque<int32_t> d;
    for (int32_t i = 0; i < 3000; ++i) {
        d.push_back(i);
        if (i % 3 == 0) {
            d.pop_front();
        }
    }
    std::priority_queue<int32_t> p{std::from_range, d};
    p.pop();
    return p.top() + d.front();
}
static_assert(sum() == 2998 + 1000);
int main() { return 0; }

//--- deque-index.cpp
#include <algorithm>
#include <cstdint>
#include <deque>
#include <format>
#include <memory>
#include <print>
#include <queue>
#include <ranges>
#include <span>
#include <string>
#include <vector>
int main() {
    std::deque<int32_t> d = {1, 2}; d.pop_back(); std::println("{}", d[1] * 0);
    return 0;
}

//--- deque-pop-empty.cpp
#include <algorithm>
#include <cstdint>
#include <deque>
#include <format>
#include <memory>
#include <print>
#include <queue>
#include <ranges>
#include <span>
#include <string>
#include <vector>
int main() {
    std::deque<int32_t> d = {1}; d.pop_front(); d.pop_front();
    return 0;
}

//--- deque-erase-end.cpp
#include <algorithm>
#include <cstdint>
#include <deque>
#include <format>
#include <memory>
#include <print>
#include <queue>
#include <ranges>
#include <span>
#include <string>
#include <vector>
int main() {
    std::deque<int32_t> d = {1}; d.erase(d.end());
    return 0;
}

//--- queue-pop-empty.cpp
#include <algorithm>
#include <cstdint>
#include <deque>
#include <format>
#include <memory>
#include <print>
#include <queue>
#include <ranges>
#include <span>
#include <string>
#include <vector>
int main() {
    std::queue<int32_t> q; q.pop();
    return 0;
}

//--- priority-queue-top-empty.cpp
#include <algorithm>
#include <cstdint>
#include <deque>
#include <format>
#include <memory>
#include <print>
#include <queue>
#include <ranges>
#include <span>
#include <string>
#include <vector>
int main() {
    std::priority_queue<int32_t> q; std::println("{}", q.top());
    return 0;
}

//--- deque-errors.cpp
#include <algorithm>
#include <cstdint>
#include <deque>
#include <format>
#include <memory>
#include <print>
#include <queue>
#include <ranges>
#include <span>
#include <string>
#include <vector>
int main() {
    std::deque<int32_t> d;
    d.reserve(4);
    d.push_back("a");
    d.erase(1);
    const std::deque<int32_t> c = {2, 1};
    std::ranges::sort(c);
    return 0;
}

//--- queue-use.cpp
#include <algorithm>
#include <cstdint>
#include <deque>
#include <format>
#include <memory>
#include <print>
#include <queue>
#include <ranges>
#include <span>
#include <string>
#include <vector>
int main() {
    std::queue<std::string> q;
    q.push("a");
    q.push("b");
    q.emplace("c") += "!";
    q.front() += "?";
    std::println("{} {} {} {}", q.front(), q.back(), q.size(), q.empty());
    std::string first = std::move(q.front());
    q.pop();
    std::println("{} {}", first, q);
    std::vector<std::string> v = {"d", "e"};
    q.push_range(v);
    std::queue<std::string> r = q;
    std::println("{} {}", r, r == q);
    r.pop();
    std::println("{} {}", r == q, q < r);
    std::swap(q, r);
    std::println("{} {}", q.size(), r.size());
    std::queue<std::string> t{std::from_range, v};
    std::queue<int32_t> u{std::deque<int32_t>{{4, 5}}};
    std::println("{} {}", t, u);
    return 0;
}

//--- queue-walk.cpp
#include <algorithm>
#include <cstdint>
#include <deque>
#include <format>
#include <memory>
#include <print>
#include <queue>
#include <ranges>
#include <span>
#include <string>
#include <vector>
int main() {
    std::vector<std::vector<int32_t>> next = {{1, 2}, {3}, {3, 4}, {5}, {5}, {}};
    std::vector<int32_t> steps(next.size(), -1);
    std::queue<int32_t> q;
    q.push(0);
    steps[0] = 0;
    while (!q.empty()) {
        int32_t at = q.front();
        q.pop();
        for (int32_t to : next[size_t(at)]) {
            if (steps[size_t(to)] < 0) {
                steps[size_t(to)] = steps[size_t(at)] + 1;
                q.push(to);
            }
        }
    }
    std::println("{}", steps);
    return 0;
}

//--- queue-errors.cpp
#include <algorithm>
#include <cstdint>
#include <deque>
#include <format>
#include <memory>
#include <print>
#include <queue>
#include <ranges>
#include <span>
#include <string>
#include <vector>
int main() {
    std::queue<int32_t> q;
    int32_t x = q.pop();
    for (int32_t y : q) {}
    std::queue<int32_t, std::vector<int32_t>> v;
    v.pop();
    std::queue<int32_t, std::deque<int64_t>> w;
    return 0;
}

//--- priority-queue-use.cpp
#include <algorithm>
#include <cstdint>
#include <deque>
#include <format>
#include <memory>
#include <print>
#include <queue>
#include <ranges>
#include <span>
#include <string>
#include <vector>
struct Job {
    int32_t at;
    std::string name;
};
int main() {
    std::priority_queue<int32_t> most;
    for (int32_t x : std::vector<int32_t>{{3, 9, 4, 9, 1}}) {
        most.push(x);
    }
    std::println("{} {}", most.top(), most.size());
    while (!most.empty()) {
        std::print("{} ", most.top());
        most.pop();
    }
    std::vector<int32_t> v = {5, 2, 8};
    std::priority_queue<int32_t, std::vector<int32_t>, std::greater<>> least{std::from_range, v};
    least.push_range(v);
    least.emplace(1);
    std::println("{} {}", least.top(), least.size());
    auto later = [](const Job& a, const Job& b) { return a.at > b.at; };
    std::priority_queue<Job, std::vector<Job>, decltype(later)> jobs{later};
    jobs.push(Job{3, "c"});
    jobs.push(Job{1, "a"});
    jobs.push(Job{2, "b"});
    std::print("{}", jobs.top().name);
    jobs.pop();
    std::println("{}", jobs.top().name);
    std::priority_queue<int32_t> made{std::less<int32_t>{}, v};
    std::println("{} {}", made.top(), made);
    return 0;
}

//--- priority-queue-moved.cpp
#include <algorithm>
#include <cstdint>
#include <deque>
#include <format>
#include <memory>
#include <print>
#include <queue>
#include <ranges>
#include <span>
#include <string>
#include <vector>
int main() {
    auto less = [](const std::unique_ptr<int32_t>& a, const std::unique_ptr<int32_t>& b) { return *a < *b; };
    std::priority_queue<std::unique_ptr<int32_t>, std::vector<std::unique_ptr<int32_t>>, decltype(less)> q{less};
    for (int32_t i = 0; i < 20; ++i) {
        q.push(std::make_unique<int32_t>(i * 7 % 20));
    }
    q.pop();
    std::println("{} {}", *q.top(), q.size());
    return 0;
}

//--- priority-queue-errors.cpp
#include <algorithm>
#include <cstdint>
#include <deque>
#include <format>
#include <memory>
#include <print>
#include <queue>
#include <ranges>
#include <span>
#include <string>
#include <vector>
struct Plain {
    int32_t v;
};
int main() {
    std::priority_queue<int32_t> q;
    q.push(1);
    q.top() = 4;
    std::priority_queue<Plain> p;
    p.push(Plain{1});
    std::priority_queue<int32_t, std::greater<>> r;
    return 0;
}

//--- heap-use.cpp
#include <algorithm>
#include <cstdint>
#include <deque>
#include <format>
#include <memory>
#include <print>
#include <queue>
#include <ranges>
#include <span>
#include <string>
#include <vector>
struct Job {
    int32_t at;
    int32_t id;
};
int main() {
    std::vector<int32_t> v = {3, 1, 4, 1, 5, 9, 2, 6};
    std::println("{} {}", std::ranges::is_heap(v), std::ranges::is_heap_until(v) - v.begin());
    std::ranges::make_heap(v);
    std::println("{} {}", std::ranges::is_heap(v), v.front());
    v.push_back(7);
    std::ranges::push_heap(v);
    std::ranges::pop_heap(v);
    std::println("{} {}", v.back(), v.front());
    v.pop_back();
    std::ranges::sort_heap(v);
    std::println("{}", v);
    std::ranges::make_heap(v, std::greater<>{});
    std::println("{} {}", v.front(), std::ranges::is_heap(v, std::greater<>{}));
    std::vector<Job> jobs = {Job{5, 1}, Job{2, 2}, Job{8, 3}};
    std::ranges::make_heap(jobs, std::greater<>{}, [](const Job& j) { return j.at; });
    std::println("{}", jobs.front().id);
    std::vector<int32_t> none;
    std::ranges::make_heap(none);
    std::println("{} {}", std::ranges::is_heap(none), std::ranges::is_heap_until(none) == none.end());
    return 0;
}

//--- heap-of-deque.cpp
#include <algorithm>
#include <cstdint>
#include <deque>
#include <format>
#include <memory>
#include <print>
#include <queue>
#include <ranges>
#include <span>
#include <string>
#include <vector>
int main() {
    std::deque<std::string> d = {"b", "a", "d", "c"};
    std::ranges::make_heap(d);
    std::ranges::pop_heap(d);
    std::println("{} {}", d.back(), d.front());
    std::span<std::string> none;
    std::ranges::sort_heap(none);
    return 0;
}
