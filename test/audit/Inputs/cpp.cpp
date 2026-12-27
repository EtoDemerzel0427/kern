// The C++ twins of test/audit/cpp.kn, for utils/audit.py --cxx.

//--- pre1-directives.cpp
#include <array>
#include <cstdint>
#include <cstdio>
#include <exception>
#include <expected>
#include <initializer_list>
#include <memory>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>
#pragma once
%:define A 1
  # undef A
#
#define MAX(a, b) \
    ((a) > (b) ? (a) : (b))
int main() { return 0; }

//--- include.cpp
#include <array>
#include <cstdint>
#include <cstdio>
#include <exception>
#include <expected>
#include <initializer_list>
#include <memory>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>
#include <vector>
#include <unistd.h>
int main() { return 0; }

//--- include-c-function.cpp
#include <array>
#include <cstdint>
#include <cstdio>
#include <exception>
#include <expected>
#include <initializer_list>
#include <memory>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>
#include <cstdlib>
#include <cstring>
int main() {
    std::println("{} {}", abs(-3), strlen("four"));
    return 0;
}

//--- cond.cpp
#include <array>
#include <cstdint>
#include <cstdio>
#include <exception>
#include <expected>
#include <initializer_list>
#include <memory>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>
#if defined(__APPLE__) && __has_include(<vector>)
int32_t a = 1;
#elif 0
#else
#endif
#ifndef GUARD
#ifdef X
#endif
#endif
int main() { return 0; }

//--- cond-target.cpp
#include <array>
#include <cstdint>
#include <cstdio>
#include <exception>
#include <expected>
#include <initializer_list>
#include <memory>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>
int main() {
#if defined(__APPLE__) || defined(__linux__)
    std::println("known");
#endif
#if defined(__aarch64__) && defined(__x86_64__)
    std::println("true");
#else
    std::println("false");
#endif
    return 0;
}

//--- replace-value.cpp
#include <array>
#include <cstdint>
#include <cstdio>
#include <exception>
#include <expected>
#include <initializer_list>
#include <memory>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>
constexpr size_t N = 4;
template <typename T> constexpr T max_of(T a, T b) { return a > b ? a : b; }
template <typename T> using Row = std::array<T, N>;
int main() {
    int32_t i = 1;
    Row<int32_t> r{1, 2, 3, 4};
    std::println("{} {} {}", max_of(i++, 0), i, r.size());
    return 0;
}

//--- error.cpp
#include <array>
#include <cstdint>
#include <cstdio>
#include <exception>
#include <expected>
#include <initializer_list>
#include <memory>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>
#line 5 "x"
#warning "don't"
int main() {
    _Pragma("once");
    return 0;
}

//--- error-static-assert.cpp
#include <array>
#include <cstdint>
#include <cstdio>
#include <exception>
#include <expected>
#include <initializer_list>
#include <memory>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>
#if __SIZEOF_POINTER__ != 4
#error "only for 32 bits"
#endif
int main() { return 0; }

//--- predefined.cpp
#include <array>
#include <cstdint>
#include <cstdio>
#include <exception>
#include <expected>
#include <initializer_list>
#include <memory>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>
int main() {
    std::println("{}", __FILE__);
    std::println("{}", __LINE__);
    std::println("{}", __func__);
    std::println("{}", __DATE__);
    std::println("{}", __TIME__);
    std::println("{}", __cplusplus);
    return 0;
}

//--- assert-holds.cpp
#include <array>
#include <cstdint>
#include <cstdio>
#include <exception>
#include <expected>
#include <initializer_list>
#include <memory>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>
#include <cassert>
int main() {
    int32_t n = 0;
    assert(++n == 1);
    std::println("{}", n);
    return 0;
}

//--- assert-fails.cpp
#include <array>
#include <cstdint>
#include <cstdio>
#include <exception>
#include <expected>
#include <initializer_list>
#include <memory>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>
#include <cassert>
int main(int argc, char** argv) {
    std::println("before");
    std::fflush(stdout);
    assert(argc > 5);
    std::println("after");
    return 0;
}

//--- assert-bool.cpp
#include <array>
#include <cstdint>
#include <cstdio>
#include <exception>
#include <expected>
#include <initializer_list>
#include <memory>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>
#include <cassert>
int main() {
    int32_t n = 1;
    int32_t* p = &n;
    assert(p);
    assert(p != nullptr && "p has to point to something");
    return 0;
}

//--- assert-constant.cpp
#include <array>
#include <cstdint>
#include <cstdio>
#include <exception>
#include <expected>
#include <initializer_list>
#include <memory>
#include <print>
#include <string>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>
#include <cassert>
constexpr int32_t half(int32_t n) {
    assert(n % 2 == 0);
    return n / 2;
}
constexpr int32_t a = half(4);
constexpr int32_t b = half(5);
int main() { return 0; }
