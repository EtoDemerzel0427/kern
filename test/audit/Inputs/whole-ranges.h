// For the C++ twins in lib-algorithms-more.cpp: std::ranges algorithms
// that write into a range and give one iterator back, as Kern's do.
#pragma once
#include <algorithm>
#include <iterator>
#include <numeric>
#include <ranges>
#include <utility>

namespace whole {
template <typename O> constexpr auto place(O&& out) {
  if constexpr (requires { std::ranges::begin(out); })
    return std::ranges::begin(out);
  else
    return out;
}

// The result is where the last one was written, "out" of a result struct.
#define KERN_WRITES(NAME)                                                      \
  template <typename R, typename O, typename... Rest>                          \
  constexpr auto NAME(R&& r, O&& out, Rest... rest) {                          \
    return std::ranges::NAME(r, place(out), rest...).out;                      \
  }
KERN_WRITES(copy)
KERN_WRITES(copy_if)
KERN_WRITES(unique_copy)

template <typename R, typename O, typename F>
constexpr auto transform(R&& r, O&& out, F f) {
  return std::ranges::transform(r, place(out), f).out;
}
template <typename A, typename B, typename O, typename F>
constexpr auto transform(A&& a, B&& b, O&& out, F f) {
  if constexpr (requires { std::ranges::transform(a, b, place(out), f); })
    return std::ranges::transform(a, b, place(out), f).out;
  else // (r, out, f, projection)
    return std::ranges::transform(a, place(b), out, f).out;
}
template <typename A, typename B, typename O, typename F, typename PA,
          typename PB>
constexpr auto transform(A&& a, B&& b, O&& out, F f, PA pa, PB pb) {
  return std::ranges::transform(a, b, place(out), f, pa, pb).out;
}

#define KERN_WRITES_TWO(NAME)                                                  \
  template <typename A, typename B, typename O, typename... Rest>              \
  constexpr auto NAME(A&& a, B&& b, O&& out, Rest... rest) {                   \
    return std::ranges::NAME(a, b, place(out), rest...).out;                   \
  }
KERN_WRITES_TWO(merge)
KERN_WRITES_TWO(set_union)
KERN_WRITES_TWO(set_intersection)
KERN_WRITES_TWO(set_symmetric_difference)
template <typename A, typename B, typename O, typename... Rest>
constexpr auto set_difference(A&& a, B&& b, O&& out, Rest... rest) {
  return std::ranges::set_difference(a, b, place(out), rest...).out;
}

// The result is a subrange, of which Kern gives the beginning.
#define KERN_BEGINS(NAME)                                                      \
  template <typename... Args> constexpr auto NAME(Args&&... args) {            \
    return std::ranges::NAME(std::forward<Args>(args)...).begin();             \
  }
KERN_BEGINS(remove)
KERN_BEGINS(unique)
KERN_BEGINS(partition)
KERN_BEGINS(stable_partition)
KERN_BEGINS(rotate)
KERN_BEGINS(search)
KERN_BEGINS(find_last)
KERN_BEGINS(find_last_if)
KERN_BEGINS(find_last_if_not)
KERN_BEGINS(find_end)
KERN_BEGINS(search_n)
KERN_BEGINS(shift_right)

// The result is whether there was a next one.
template <typename... Args> constexpr bool next_permutation(Args&&... args) {
  return std::ranges::next_permutation(std::forward<Args>(args)...).found;
}
template <typename... Args> constexpr bool prev_permutation(Args&&... args) {
  return std::ranges::prev_permutation(std::forward<Args>(args)...).found;
}

template <typename R> constexpr auto shift_left(R&& r, std::ptrdiff_t n) {
  return std::ranges::shift_left(r, n).end();
}
template <typename R, typename Y, typename N, typename F>
constexpr auto partition_copy(R&& r, Y&& yes, N&& no, F pred) {
  auto ends = std::ranges::partition_copy(r, place(yes), place(no), pred);
  return std::pair{ends.out1, ends.out2};
}
template <typename R, typename O, typename... Rest>
constexpr auto partial_sort_copy(R&& r, O&& out, Rest... rest) {
  return std::ranges::partial_sort_copy(r, out, rest...).out;
}

// Those of <numeric> have no form for a whole range.
#define KERN_NUMERIC(NAME)                                                     \
  template <typename R, typename O, typename... Rest>                          \
  constexpr auto NAME(R&& r, O&& out, Rest... rest) {                          \
    return std::NAME(r.begin(), r.end(), place(out), rest...);                 \
  }
KERN_NUMERIC(inclusive_scan)
KERN_NUMERIC(exclusive_scan)
KERN_NUMERIC(adjacent_difference)
} // namespace whole
