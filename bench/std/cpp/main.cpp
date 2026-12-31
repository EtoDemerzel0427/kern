// kn/main.kn in C++.
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <deque>
#include <flat_map>
#include <format>
#include <fstream>
#include <print>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

uint64_t state = 88172645463325252;

uint64_t next() {
    state ^= state << 13;
    state ^= state >> 7;
    state ^= state << 17;
    return state;
}

struct Item {
    int32_t key;
    int32_t id;
};

std::vector<uint64_t> numbers(size_t n) {
    std::vector<uint64_t> v;
    v.reserve(n);
    for (size_t i = 0; i < n; ++i) v.push_back(next());
    return v;
}

using Clock = std::chrono::steady_clock;

void report(Clock::time_point start, size_t n) {
    std::chrono::duration<double, std::nano> t = Clock::now() - start;
    std::println(stderr, "{}", t.count() / double(n));
}

int main(int, char** argv) {
    std::string_view which = argv[1];
    constexpr size_t n = 100000, m = 1000000;
    uint64_t sum = 0;
    if (which == "hash-find" || which == "flat-find") {
        std::vector<uint64_t> keys = numbers(n);
        std::vector<uint32_t> order;
        for (size_t i = 0; i < m; ++i) order.push_back(uint32_t(next() % n));
        if (which == "hash-find") {
            std::unordered_map<uint64_t, uint64_t> map;
            for (uint64_t k : keys) map.insert({k, k});
            auto start = Clock::now();
            for (size_t r = 0; r < 10; ++r)
                for (uint32_t i : order) sum += map.find(keys[i])->second;
            report(start, 10 * m);
        } else {
            std::flat_map<uint64_t, uint64_t> map(keys, keys);
            auto start = Clock::now();
            for (uint32_t i : order) sum += map.find(keys[i])->second;
            report(start, m);
        }
    } else if (which == "hash-insert") {
        std::vector<uint64_t> keys = numbers(n);
        auto start = Clock::now();
        for (size_t r = 0; r < 20; ++r) {
            std::unordered_map<uint64_t, uint64_t> map;
            for (uint64_t k : keys) map.insert({k, k});
            sum += map.size();
        }
        report(start, 20 * n);
    } else if (which == "sort" || which == "stable-sort") {
        std::vector<int32_t> v;
        for (size_t i = 0; i < m; ++i) v.push_back(int32_t(uint32_t(next() >> 32)));
        auto start = Clock::now();
        if (which == "sort") std::sort(v.begin(), v.end());
        else std::stable_sort(v.begin(), v.end());
        report(start, 1);
        sum = uint32_t(v[m / 2]);
    } else if (which == "sort-field") {
        std::vector<Item> v;
        for (size_t i = 0; i < m; ++i) v.push_back(Item{int32_t(uint32_t(next() >> 32)), int32_t(i)});
        auto start = Clock::now();
        std::sort(v.begin(), v.end(), [](const Item& a, const Item& b) { return a.key < b.key; });
        report(start, 1);
        sum = uint32_t(v[m / 2].key);
    } else if (which == "stable-sort-field") {
        std::vector<Item> v;
        for (size_t i = 0; i < m; ++i) v.push_back(Item{int32_t(uint32_t(next() >> 32)), int32_t(i)});
        auto start = Clock::now();
        std::ranges::stable_sort(v, {}, &Item::key);
        report(start, 1);
        sum = uint32_t(v[m / 2].id);
    } else if (which == "sort-strings") {
        std::vector<std::string> v;
        for (size_t i = 0; i < n; ++i) v.push_back(std::format("{:x}", next()));
        auto start = Clock::now();
        std::sort(v.begin(), v.end());
        report(start, 1);
        sum = v[n / 2].size();
    } else if (which == "vector-index" || which == "deque-index") {
        std::vector<uint32_t> order;
        for (size_t i = 0; i < m; ++i) order.push_back(uint32_t(next() % n));
        std::vector<int32_t> v;
        std::deque<int32_t> d;
        for (size_t i = 0; i < n; ++i) {
            v.push_back(int32_t(i));
            d.push_back(int32_t(i));
        }
        auto start = Clock::now();
        for (size_t r = 0; r < 50; ++r) {
            if (which == "vector-index") {
                for (uint32_t i : order) sum += uint64_t(v[i]);
            } else {
                for (uint32_t i : order) sum += uint64_t(d[i]);
            }
        }
        report(start, 50 * m);
    } else if (which == "println") {
        auto start = Clock::now();
        for (size_t i = 0; i < 3 * m; ++i) std::println("{}", i);
        report(start, 3 * m);
    } else if (which == "read-lines") {
        std::ifstream in(argv[2]);
        auto start = Clock::now();
        std::string line;
        size_t lines = 0;
        while (std::getline(in, line)) {
            sum += line.size();
            ++lines;
        }
        report(start, lines);
    }
    std::println(stderr, "{}", sum);
}
