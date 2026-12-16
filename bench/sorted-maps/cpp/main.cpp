// The C++ side of bench/sorted-maps/run.py: the same jobs as kn/main.kn,
// on the std::flat_map (table 0) and std::map (table 1) of the C++ library
// it is built with. Arguments: table, job, n, reps.
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <flat_map>
#include <format>
#include <map>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
static double now() {
    timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return double(t.tv_sec) + double(t.tv_nsec) / 1e9;
}
/// The i-th key: splitmix64, so that keys are spread and distinct.
uint64_t key(uint64_t i) {
    uint64_t z = i * 0x9e3779b97f4a7c15 + 0x9e3779b97f4a7c15;
    z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9;
    z = (z ^ (z >> 27)) * 0x94d049bb133111eb;
    return z ^ (z >> 31);
}
std::string text(uint64_t i) {
    return std::format("key-{}", key(i) % 1000000000000);
}
/// How many lookups one round makes, whatever n is. They are at random
/// places: not in the order the keys were put in, which is the order the
/// nodes of a tree are in memory, and too many for the branch predictor
/// to know them by heart.
constexpr uint64_t probes = 500000;
/// n keys that no other round has.
std::vector<uint64_t> some_keys(uint64_t n, int32_t round) {
    std::vector<uint64_t> keys;
    for (uint64_t i = 0; i < n; i += 1) { keys.push_back(key(uint64_t(round) * n + i)); }
    return keys;
}
using Flat = std::flat_map<uint64_t, uint64_t>;
using Tree = std::map<uint64_t, uint64_t>;

/// A map of these: all at once for a flat one, one by one for a tree.
template <typename Map, typename K>
static Map build(std::vector<K> keys, std::vector<uint64_t> values) {
    if constexpr (requires { typename Map::key_container_type; }) {
        return Map(std::move(keys), std::move(values));
    } else {
        Map m;
        for (size_t i = 0; i < keys.size(); i += 1) { m.try_emplace(std::move(keys[i]), values[i]); }
        return m;
    }
}

template <typename Map>
static double run(int32_t job, uint64_t n, int32_t reps, uint64_t& check) {
    if (job == 0) { // all at once, from keys in no order
        double spent = 0.0;
        for (int32_t r = 0; r < reps; r += 1) {
            std::vector<uint64_t> fresh = some_keys(n, r);
            std::vector<uint64_t> values = fresh;
            double start = now();
            Map m = build<Map>(std::move(fresh), std::move(values));
            check += uint64_t(m.size());
            spent += now() - start;
        }
        return spent;
    }
    if (job == 1) { // one by one, into an empty map
        double spent = 0.0;
        for (int32_t r = 0; r < reps; r += 1) {
            std::vector<uint64_t> keys = some_keys(n, r);
            Map m;
            double start = now();
            for (uint64_t k : keys) { check += m.try_emplace(k, k).second ? 1 : 0; }
            spent += now() - start;
        }
        return spent;
    }
    Map m = build<Map>(some_keys(n, 0), some_keys(n, 0));
    std::vector<uint64_t> probe;
    for (uint64_t i = 0; i < probes; i += 1) {
        probe.push_back(key(key(i + 77) % n + (job == 3 ? n : 0)));
    }
    double start = now();
    if (job == 2 || job == 3) { // lookups that find, and that do not
        for (int32_t r = 0; r < reps; r += 1) {
            for (uint64_t k : probe) {
                auto it = m.find(k);
                check += it != m.end() ? it->second : 1;
            }
        }
    }
    if (job == 4) { // visiting every entry
        for (int32_t r = 0; r < reps; r += 1) {
            uint64_t sum = 0;
            for (auto&& e : m) { sum += e.first ^ e.second; }
            check += sum;
        }
    }
    if (job == 5) { // a window of n keys moves on
        uint64_t oldest = 0;
        for (int32_t r = 0; r < reps; r += 1) {
            for (uint64_t i = 0; i < n; i += 1) {
                check += uint64_t(m.erase(key(oldest)));
                check += m.try_emplace(key(oldest + n), i).second ? 1 : 0;
                oldest += 1;
            }
        }
    }
    return now() - start;
}

template <typename Map>
static double strings(uint64_t n, int32_t reps, uint64_t& check) {
    std::vector<std::string> keys;
    std::vector<uint64_t> values;
    for (uint64_t i = 0; i < n; i += 1) {
        keys.push_back(text(i));
        values.push_back(i);
    }
    Map m = build<Map>(std::move(keys), std::move(values));
    std::vector<std::string> probe;
    for (uint64_t i = 0; i < probes; i += 1) { probe.push_back(text(key(i + 77) % n)); }
    double start = now();
    for (int32_t r = 0; r < reps; r += 1) {
        for (const std::string& k : probe) { check += m.find(k)->second; }
    }
    return now() - start;
}

int main(int argc, char** argv) {
    int32_t table = atoi(argv[1]);
    int32_t job = atoi(argv[2]);
    uint64_t n = uint64_t(atoi(argv[3]));
    int32_t reps = atoi(argv[4]);
    uint64_t check = 0;
    double seconds = 0.0;
    if (job <= 5) { 
        seconds = table == 0 ? run<Flat>(job, n, reps, check) : run<Tree>(job, n, reps, check);
    }
    if (job == 6) {
        seconds = table == 0 ? strings<std::flat_map<std::string, uint64_t>>(n, reps, check)
                             : strings<std::map<std::string, uint64_t>>(n, reps, check);
    }
    printf("%.6f %llu\n", seconds, (unsigned long long)check);
}
