#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <vector>
int64_t sum_index(const std::vector<int32_t>& v);
int64_t sum_range(const std::vector<int32_t>& v);
void axpy(std::vector<int32_t>& a, const std::vector<int32_t>& b, int32_t k);
int64_t gather(const std::vector<int32_t>& v, const std::vector<uint32_t>& idx);
static double now() {
    timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return double(t.tv_sec) + double(t.tv_nsec) / 1e9;
}
int main(int argc, char** argv) {
    size_t n = size_t(atoi(argv[1]));
    int reps = atoi(argv[2]);
    int which = atoi(argv[3]);
    std::vector<int32_t> a(n), b(n);
    std::vector<uint32_t> idx(n);
    uint32_t seed = 12345;
    for (size_t i = 0; i < n; i += 1) {
        a[i] = int32_t(i % 1000);
        b[i] = int32_t(i % 7);
        seed = seed * 1664525 + 1013904223;
        idx[i] = seed % uint32_t(n);
    }
    int64_t total = 0;
    double start = now();
    for (int r = 0; r < reps; r += 1) {
        if (which == 0) total += sum_index(a);
        if (which == 2) total += sum_range(a);
        if (which == 3) axpy(a, b, 3);
        if (which == 5) total += gather(a, idx);
    }
    double seconds = now() - start;
    total += int64_t(a[n / 2]);
    printf("%d %.4f %lld\n", which, seconds, (long long)total);
    return 0;
}
