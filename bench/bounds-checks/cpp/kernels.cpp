#include <cstdint>
#include <vector>
int64_t sum_index(const std::vector<int32_t>& v) {
    int64_t s = 0;
    for (size_t i = 0; i < v.size(); i += 1) { s += int64_t(v[i]); }
    return s;
}
int64_t sum_range(const std::vector<int32_t>& v) {
    int64_t s = 0;
    for (int32_t x : v) { s += int64_t(x); }
    return s;
}
void axpy(std::vector<int32_t>& a, const std::vector<int32_t>& b, int32_t k) {
    for (size_t i = 0; i < a.size(); i += 1) { a[i] = a[i] + k * b[i]; }
}
int64_t gather(const std::vector<int32_t>& v, const std::vector<uint32_t>& idx) {
    int64_t s = 0;
    for (size_t i = 0; i < idx.size(); i += 1) { s += int64_t(v[size_t(idx[i])]); }
    return s;
}
