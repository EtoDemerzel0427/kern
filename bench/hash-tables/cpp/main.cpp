// The C++ side of bench/hash-tables/run.py: the same jobs as kn/main.kn on
// std::unordered_set and std::unordered_map of the C++ library it is
// built with. Arguments: table (ignored), job, n, reps.
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <format>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>
static double now() {
    timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return double(t.tv_sec) + double(t.tv_nsec) / 1e9;
}
static uint64_t key(uint64_t i) {
    uint64_t z = i * 0x9e3779b97f4a7c15 + 0x9e3779b97f4a7c15;
    z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9;
    z = (z ^ (z >> 27)) * 0x94d049bb133111eb;
    return z ^ (z >> 31);
}
static int64_t compares = 0;
struct Counted {
    uint64_t v;
    bool operator==(const Counted& o) const {
        compares += 1;
        return v == o.v;
    }
};
template <> struct std::hash<Counted> {
    size_t operator()(const Counted& c) const { return size_t(c.v); }
};
using Set = std::unordered_set<uint64_t>;
static double run(int job, uint64_t n, int reps, uint64_t& check) {
    if (job == 0) {
        double spent = 0.0;
        for (int r = 0; r < reps; r += 1) {
            Set s;
            double start = now();
            for (uint64_t i = 0; i < n; i += 1) { check += s.insert(key(i)).second ? 1 : 0; }
            spent += now() - start;
        }
        return spent;
    }
    Set s;
    for (uint64_t i = 0; i < n; i += 1) { s.insert(key(i)); }
    std::vector<uint64_t> probe(n);
    for (uint64_t i = 0; i < n; i += 1) { probe[i] = key(job == 2 ? n + i : i); }
    double start = now();
    if (job == 1 || job == 2) {
        for (int r = 0; r < reps; r += 1) {
            for (uint64_t i = 0; i < n; i += 1) { check += s.contains(probe[i]) ? 1 : 0; }
        }
    }
    if (job == 3) {
        uint64_t oldest = 0;
        for (int r = 0; r < reps; r += 1) {
            for (uint64_t i = 0; i < n; i += 1) {
                check += uint64_t(s.erase(key(oldest)));
                check += s.insert(key(oldest + n)).second ? 1 : 0;
                oldest += 1;
            }
        }
    }
    if (job == 4) {
        for (int r = 0; r < reps; r += 1) {
            uint64_t sum = 0;
            for (uint64_t k : s) { sum += k; }
            check += sum;
        }
    }
    return now() - start;
}
int main(int argc, char** argv) {
    int job = atoi(argv[2]);
    uint64_t n = uint64_t(atoi(argv[3]));
    int reps = atoi(argv[4]);
    if (job == 9) {
        std::unordered_set<Counted> s;
        for (uint64_t i = 0; i < n; i += 1) { s.insert(Counted{key(i)}); }
        compares = 0;
        for (uint64_t i = 0; i < n; i += 1) { (void)s.contains(Counted{key(i)}); }
        double hit = double(compares) / double(n);
        compares = 0;
        for (uint64_t i = 0; i < n; i += 1) { (void)s.contains(Counted{key(n + i)}); }
        printf("%.4f %.4f\n", hit, double(compares) / double(n));
        return 0;
    }
    uint64_t check = 0;
    double seconds = 0.0;
    if (job <= 4) { seconds = run(job, n, reps, check); }
    if (job == 5) {
        std::unordered_map<uint64_t, uint64_t> m;
        double start = now();
        for (int r = 0; r < reps; r += 1) {
            m.clear();
            for (uint64_t i = 0; i < n; i += 1) { m[key(i % (n / 4))] += 1; }
        }
        seconds = now() - start;
        check = uint64_t(m.size()) + m[key(0)];
    }
    if (job == 6) {
        std::unordered_set<std::string> s;
        std::vector<std::string> probe;
        for (uint64_t i = 0; i < n; i += 1) {
            std::string k = std::format("key-{}", key(i) % 1000000000000);
            s.insert(k);
            probe.push_back(k);
        }
        double start = now();
        for (int r = 0; r < reps; r += 1) {
            for (const std::string& k : probe) { check += s.contains(k) ? 1 : 0; }
        }
        seconds = now() - start;
    }
    printf("%d %.6f %llu\n", job, seconds, (unsigned long long)check);
}
