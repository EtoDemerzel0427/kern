// The C++ twins of test/audit/lib-text.kn, for utils/audit.py --cxx.

//--- bit-counts.cpp
#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <format>
#include <functional>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
using std::nullptr_t;
using std::size_t;
int main() {
    std::println("{}", std::popcount(uint32_t(7)));
    std::println("{} {} {}", std::countl_zero(uint8_t(1)), std::countr_zero(uint16_t(8)), std::countl_zero(uint64_t(0)));
    std::println("{} {} {}", std::bit_width(uint8_t(255)), std::bit_floor(uint8_t(200)), std::bit_ceil(uint8_t(100)));
    std::println("{} {}", std::rotl(uint8_t(129), 1), std::rotr(uint8_t(129), -1));
    std::println("{}", std::byteswap(uint16_t(258)));
    std::println("{}", std::byteswap(int16_t(-2)));
    std::println("{}", std::has_single_bit(uint32_t(0)));
    std::println("{}", std::endian::native == std::endian::little);
    return 0;
}

//--- bit-cast.cpp
#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <format>
#include <functional>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
using std::nullptr_t;
using std::size_t;
struct P { int16_t a; int16_t b; };
int main() {
    std::println("{}", std::bit_cast<uint32_t>(1.0f));
    std::println("{}", std::bit_cast<uint64_t>(1.0));
    {
        auto p = std::bit_cast<P>(int32_t(65538));
        std::println("{} {}", p.a, p.b);
    }
    {
        constexpr uint32_t x = std::bit_cast<uint32_t>(1.0f);
        static_assert(x == 1065353216);
        static_assert(std::popcount(uint8_t(3)) == 2);
        std::println("ok");
    }
    std::println("{}", std::bit_cast<bool>(uint8_t(1)));
    std::println("{}", int32_t(std::bit_cast<char>(uint8_t(65))));
    return 0;
}

//--- bit-errors.cpp
#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <format>
#include <functional>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
using std::nullptr_t;
using std::size_t;
int main() {
    int32_t a = std::popcount(7);
    int32_t b = std::popcount('a');
    int32_t c = std::popcount(true);
    uint32_t d = std::bit_cast<uint32_t>(1.0);
    return 0;
}

//--- to-chars.cpp
#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <format>
#include <functional>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
using std::nullptr_t;
using std::size_t;
int main() {
    {
        std::array<char, 8> b{};
        auto r = std::to_chars(b.data(), b.data() + 8, 1234);
        std::println("{}", std::string_view{b.data(), size_t(r.ptr - b.data())});
    }
    {
        std::array<char, 8> b{};
        auto [p, ec] = std::to_chars(b.data(), b.data() + 8, -1234, 16);
        std::println("{} {}", std::string_view{b.data(), size_t(p - b.data())}, ec == std::errc{});
    }
    {
        std::array<char, 2> b{};
        auto [p, ec] = std::to_chars(b.data(), b.data() + 2, 1234);
        std::println("{} {}", p == b.data() + 2, ec == std::errc::value_too_large);
    }
    {
        std::array<char, 32> b{};
        auto [p, ec] = std::to_chars(b.data(), b.data() + 32, 0.1);
        std::println("{}", std::string_view{b.data(), size_t(p - b.data())});
    }
    {
        std::array<char, 32> b{};
        auto [p, ec] = std::to_chars(b.data(), b.data() + 32, 1.5f, std::chars_format::scientific, 3);
        std::println("{}", std::string_view{b.data(), size_t(p - b.data())});
    }
    {
        std::array<char, 32> b{};
        auto [p, ec] = std::to_chars(b.data(), b.data() + 32, int8_t(-128), 2);
        std::println("{}", std::string_view{b.data(), size_t(p - b.data())});
    }
    {
        std::array<char, 32> b{};
        auto r = std::to_chars(b.data(), b.data() + 32, uint64_t(1) << 63, 36);
        std::println("{}", std::string_view{b.data(), size_t(r.ptr - b.data())});
    }
    return 0;
}

//--- from-chars-integers.cpp
#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <format>
#include <functional>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
using std::nullptr_t;
using std::size_t;
template <typename T>
void show(std::string_view text) {
    T value = T(7);
    auto [end, ec] = std::from_chars(text.data(), text.data() + text.size(), value);
    std::println("{} {} {} {}", value, end - text.data(), ec == std::errc::invalid_argument,
                 ec == std::errc::result_out_of_range);
}
int main() {
    show<int32_t>("42x");
    show<int32_t>("-42");
    show<int32_t>("+42");
    show<int32_t>(" 42");
    show<int32_t>("-");
    show<int32_t>("");
    show<uint32_t>("-1");
    show<int8_t>("-128");
    show<int8_t>("128;");
    show<uint8_t>("0000255");
    show<uint64_t>("18446744073709551615");
    show<uint64_t>("18446744073709551616");
    show<int64_t>("-9223372036854775808");
    show<int64_t>("99999999999999999999999");
    int32_t n = 0;
    std::string_view hex = "fFz";
    auto r = std::from_chars(hex.data(), hex.data() + hex.size(), n, 16);
    std::println("{} {}", n, *r.ptr);
    return 0;
}

//--- from-chars-floating.cpp
#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <format>
#include <functional>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
using std::nullptr_t;
using std::size_t;
template <typename T>
void show(std::string_view text) {
    T value = T(7);
    auto [end, ec] = std::from_chars(text.data(), text.data() + text.size(), value);
    std::println("{} {} {} {}", value, end - text.data(), ec == std::errc::invalid_argument,
                 ec == std::errc::result_out_of_range);
}
int main() {
    show<double>("0.1");
    show<double>("-1.5e3x");
    show<double>("5.");
    show<double>(".5");
    show<double>(".");
    show<double>("1e");
    show<double>("1e+");
    show<double>("9007199254740993");
    show<double>("9007199254740993.00000000000000000000000000000000001");
    show<double>("1.7976931348623157e308");
    show<double>("123456789012345678901234567890");
    show<double>("5e-324");
    show<double>("-inf");
    show<double>("INFINITY");
    show<double>("infinit");
    show<double>("nan");
    show<float>("16777217");
    show<float>("3.4028234e38");
    show<double>("+1");
    double x = 0.0;
    std::string_view t = "1.8p3";
    auto r = std::from_chars(t.data(), t.data() + t.size(), x, std::chars_format::hex);
    std::println("{} {}", x, r.ptr - t.data());
    t = "15e1";
    r = std::from_chars(t.data(), t.data() + t.size(), x, std::chars_format::fixed);
    std::println("{} {}", x, r.ptr - t.data());
    t = "15";
    r = std::from_chars(t.data(), t.data() + t.size(), x, std::chars_format::scientific);
    std::println("{} {}", x, r.ptr - t.data());
    return 0;
}

//--- from-chars-too-large.cpp
#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <format>
#include <functional>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
using std::nullptr_t;
using std::size_t;
template <typename T>
void show(std::string_view text) {
    T value = T(7);
    auto [end, ec] = std::from_chars(text.data(), text.data() + text.size(), value);
    std::println("{} {} {} {}", value, end - text.data(), ec == std::errc::invalid_argument,
                 ec == std::errc::result_out_of_range);
}
int main() {
    show<double>("1e400");
    show<double>("1e-400");
    show<float>("1e39");
    return 0;
}
//> 7 5 false true
//> 7 6 false true
//> 7 4 false true

//--- format-arguments.cpp
#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <format>
#include <functional>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
using std::nullptr_t;
using std::size_t;
int main() {
    {
        std::string s = std::format("{}", 1);
        s += std::format("{:03}", 2);
        std::println("{}", s);
    }
    {
        std::println("{0} {1} {0}", 1, 2);
        std::println("{{}}");
        std::println("{:{}}|{:.{}f}", 1, 4, 3.14159, 2);
    }
    std::println("{0:{1}} {2:{1}}", 1, 5, 2);
    {
        std::print("a");
        std::print("{}\n", 1);
        std::println();
    }
    return 0;
}

//--- format-integers.cpp
#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <format>
#include <functional>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
using std::nullptr_t;
using std::size_t;
int main() {
    {
        std::println("{:d}", true);
        std::println("{:x} {:X} {:#b} {:o}", 255, 255, 5, 8);
    }
    {
        std::println("{:c}", 65);
        std::println("{:d}", 'A');
        std::println("{:?}", 'a');
    }
    {
        std::println("{:}", 1);
        std::println("{:0}", 1);
    }
    std::println("{:5}|{:5}|{:5}", true, 'c', 1.5);
    std::println("{:#x} {:#010x} {:#o}", 0, 255, 0);
    {
        char c = 'x';
        std::println("{} {:d} {:x} {:>3}|{:<3}|", c, c, c, c, c);
    }
    {
        uint8_t u = 200;
        int8_t i = -100;
        std::println("{} {} {:x} {:b}", u, i, i, u);
    }
    {
        std::println("{} {}", size_t(3), ptrdiff_t(-3));
        std::println("{}", 1 == 1);
    }
    return 0;
}

//--- format-text.cpp
#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <format>
#include <functional>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
using std::nullptr_t;
using std::size_t;
int main() {
    {
        std::println("{:s}", "a");
        std::println("{:?}", "a\"b\n");
    }
    std::println("{:.2s}|{:5.1s}|{:^5}|{:*<4}", "abc", "abc", "ab", 7);
    std::println("{:>10}|{:<10}|{:^10}|", "中文", "中文", "中文");
    std::println("{:\n>3}", 1);
    {
        std::println("{:s}", std::string_view{"ab"});
        std::println("{:>6.2}", std::string{"abcd"});
    }
    return 0;
}

//--- format-floating.cpp
#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <format>
#include <functional>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
using std::nullptr_t;
using std::size_t;
int main() {
    {
        std::println("{} {} {}", 1.0, 0.1f, 1e300);
        std::println("{:.3} {:g} {:e} {:a}", 3.14159, 0.5, 1.5, 1.0);
    }
    {
        std::println("{:+} {: } {:-}", 1, 2, 3);
        std::println("{:+.1f} {:08.2f}", 1.25, -1.5);
    }
    {
        std::println("{} {}", -0.0, 1.0 / 0.0);
        std::println("{}", int8_t(-5));
        std::println("{}", uint8_t(65));
    }
    std::println("{:.0f} {:.0f} {:.0f}", 0.5, 1.5, 2.5);
    {
        std::println("{:F} {:E} {:G}", 1.0 / 0.0, 1e-5, 1e-10);
        std::println("{:.0e} {:#.0f}", 12345.0, 3.0);
        std::println("{:a} {:A}", 0.1, 255.5);
    }
    return 0;
}

//--- format-pointers.cpp
#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <format>
#include <functional>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
using std::nullptr_t;
using std::size_t;
int main() {
    {
        int32_t x = 3;
        void* p = &x;
        std::println("{}", std::format("{}", p) == std::format("{:p}", p));
    }
    std::println("{}", nullptr);
    return 0;
}

//--- format-ranges.cpp
#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <format>
#include <functional>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
using std::nullptr_t;
using std::size_t;
int main() {
    {
        std::vector<int32_t> v = {1, 2};
        std::println("{} {:n} {::02}", v, v, v);
    }
    {
        std::println("{}", std::make_pair(1, "a"));
        std::println("{}", std::make_tuple(1, 'c', 2.5, true));
        std::println("{}", std::tuple<>{});
    }
    {
        std::vector<std::string> v = {"a", "b"};
        std::println("{} {::s}", v, v);
        std::println("{::?}", v);
    }
    {
        std::vector<bool> v = {true, false};
        std::println("{}", v);
    }
    {
        std::vector<std::vector<int32_t>> v = {{1}, {2, 3}};
        std::println("{}", v);
        std::println("{:n:n}", v);
    }
    {
        std::span<const int32_t> s{};
        std::println("{}", s);
        std::println("{}", std::vector<int32_t>{});
    }
    {
        std::unordered_map<int32_t, std::string> m{};
        m[1] = "a";
        std::println("{} {:n} {:m}", m, m, m);
    }
    {
        std::unordered_set<int32_t> m{};
        m.insert(1);
        std::println("{}", m);
    }
    {
        std::vector<std::pair<int32_t, char>> v = {{1, 'a'}};
        std::println("{} {:m}", v, v);
    }
    {
        std::vector<char> v = {'a', '\n'};
        std::println("{} {:s} {:?s}", v, v, v);
    }
    {
        std::println("{}", std::tuple{1, std::string{"a"}, std::string_view{"b"}});
        std::println("{:n}", std::make_tuple(1, 2));
        std::println("{:m}", std::make_pair(1, 2));
    }
    {
        std::vector<const char*> v = {};
        std::println("{}", v);
    }
    return 0;
}

//--- format-range-formatter.cpp
#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <format>
#include <functional>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
using std::nullptr_t;
using std::size_t;
template <typename T> struct Seq { std::vector<T> v; }; template <typename T> struct std::formatter<Seq<T>> : std::range_formatter<T> { constexpr formatter() { this->set_separator("; "); this->set_brackets("<", ">"); } auto format(const Seq<T>& s, std::format_context& c) const { return std::range_formatter<T>::format(s.v, c); } };
int main() {
    {
        Seq<int32_t> s{std::vector<int32_t>{}};
        s.v.push_back(3);
        s.v.push_back(4);
        std::println("{} {::>4}", s, s);
    }
    return 0;
}

//--- format-user.cpp
#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <format>
#include <functional>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
using std::nullptr_t;
using std::size_t;
struct Pt { int32_t x; }; template <> struct std::formatter<Pt> { constexpr auto parse(std::format_parse_context& c) { return c.begin(); } auto format(const Pt& p, auto& c) const { return std::format_to(c.out(), "<{}>", p.x); } };
int main() {
    std::println("{} {}", Pt{1}, std::make_pair(Pt{2}, 3));
    return 0;
}

//--- format-to.cpp
#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <format>
#include <functional>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
using std::nullptr_t;
using std::size_t;
int main() {
    {
        std::string s{};
        std::format_to(std::back_inserter(s), "{}-{}", 1, 2);
        std::println("{}", s);
    }
    {
        std::array<char, 8> b{};
        auto r = std::format_to_n(b.data(), 3, "{}", 12345);
        std::println("{} {}", std::string_view{b.data(), 3}, r.size);
    }
    std::println("{}", std::formatted_size("{} {}", 1, "abc"));
    {
        std::vector<char> v{};
        std::format_to(std::back_inserter(v), "{}", 42);
        std::println("{} {}", v.size(), v[0]);
    }
    {
        std::vector<char> v = {'a'};
        for (int32_t i = 0; i < 1000; ++i) { std::format_to(std::back_inserter(v), "{},", i); }
        std::println("{}", v.size());
    }
    std::println("{}", std::format("{:>{}}", "ab", 5));
    return 0;
}

//--- format-vformat.cpp
#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <format>
#include <functional>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
using std::nullptr_t;
using std::size_t;
int main() {
    {
        std::string f = "{} {}";
        int32_t a = 1;
        std::string b = "x";
        std::println("{}", std::vformat(f, std::make_format_args(a, b)));
    }
    {
        constexpr std::string_view f = "{}-{}";
        std::println(f, 1, 2);
    }
    {
        int32_t n = 3;
        const int32_t m = 4;
        std::println("{}", std::vformat("{} {}", std::make_format_args(n, m)));
    }
    return 0;
}

//--- format-temporaries.cpp
#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <format>
#include <functional>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
using std::nullptr_t;
using std::size_t;
int main() {
    std::println("{}", std::vformat("{}", std::make_format_args(1)));
    return 0;
}

//--- format-string-errors.cpp
#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <format>
#include <functional>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
using std::nullptr_t;
using std::size_t;
int main() {
    std::println("{}");
    std::println("{} {}", 1);
    std::println("{:d}", 1.5);
    std::println("{} {0}", 1);
    std::println("{", 1);
    std::println("}", 1);
    std::println("{:.3}", 5);
    std::println("{:05}", "abc");
    std::println("{:{}}", 1, "x");
    std::println("{:s}", 1);
    std::println("{:+}", true);
    std::println("{:99999999999}", 1);
    return 0;
}

//--- format-types.cpp
#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <format>
#include <functional>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
using std::nullptr_t;
using std::size_t;
struct Plain { int32_t v; };
enum class Er { a, b };
int main() {
    int32_t x = 3;
    std::println("{}", Plain{1});
    std::println("{}", Er::a);
    std::println("{}", &x);
    std::println("{}", std::optional{1});
    std::string f = "{}";
    std::println(f, 1);
    return 0;
}

//--- string-made.cpp
#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <format>
#include <functional>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
using std::nullptr_t;
using std::size_t;
int main() {
    {
        std::string s{};
        std::println("{} {} {}", s.size(), s.empty(), s == "");
    }
    {
        std::string s = "abc";
        std::println("{} {} {}", s, s.size(), s.length());
    }
    {
        std::string s = {'a', 'b', 'c'};
        std::println("{}", s);
    }
    {
        std::string_view v = "abc";
        std::string s{v};
        std::println("{}", s);
    }
    {
        std::string s{};
        s = "text";
        std::println("{}", s);
    }
    {
        std::string s{};
        std::string_view v = "ab";
        s = v;
        std::println("{}", s);
    }
    {
        std::string s = "abc";
        s = s;
        std::println("{}", s);
    }
    {
        std::string s = "abc";
        s = std::move(s);
        std::println("ok");
    }
    {
        std::string s = "a long string, longer than what fits";
        std::string t = std::move(s);
        std::println("[{}] {} {}", s, s.size(), t);
    }
    {
        std::string s = "abc";
        std::println("{}", s.data()[3] == '\0');
    }
    {
        std::string s = "abc";
        std::println("{}", s.capacity() >= 3);
        s.reserve(100);
        std::println("{}", s.capacity() >= 100);
        s.shrink_to_fit();
        std::println("{} {}", s, s.capacity() < 100);
    }
    {
        std::string s = "abc";
        s.reserve(100);
        s.reserve(2);
        std::println("{}", s.capacity() >= 100);
    }
    {
        std::string s = "abc";
        s.clear();
        std::println("{} {}", s.size(), s.empty());
    }
    {
        std::string s = "abc";
        s.resize(5, 'x');
        std::println("{}", s);
        s.resize(2);
        std::println("{}", s);
        s.resize(3);
        std::println("{}", s[2] == '\0');
    }
    {
        std::string s = "abc";
        s.resize_and_overwrite(10, [](char* p, size_t n) { p[0] = 'z'; return size_t(1); });
        std::println("{} {}", s, s.size());
    }
    return 0;
}

//--- string-made-braces.cpp
#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <format>
#include <functional>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
using std::nullptr_t;
using std::size_t;
int main() {
    std::string s(3, 'x');
    std::string t{"abc"};
    std::println("{} {}", s, t);
    return 0;
}

//--- string-parts-made.cpp
#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <format>
#include <functional>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
using std::nullptr_t;
using std::size_t;
int main() {
    std::string t = "abcdef";
    std::println("{}", std::string(t.begin() + 1, t.end() - 1));
    std::println("{}", std::string(t.data() + 2, size_t(3)));
    std::println("{}", std::string_view(t.data(), t.data() + 2));
    return 0;
}

//--- string-from-view.cpp
#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <format>
#include <functional>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
using std::nullptr_t;
using std::size_t;
int main() {
    std::string_view v = "abc";
    std::string s = v;
    std::println("{}", s);
    return 0;
}
//> abc

//--- string-access.cpp
#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <format>
#include <functional>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
using std::nullptr_t;
using std::size_t;
int main() {
    {
        std::string s = "abc";
        std::println("{} {}", s.front(), s.back());
        s.front() = 'x';
        s.back() = 'z';
        s[1] = 'y';
        std::println("{}", s);
    }
    {
        std::string s = "abc";
        for (char& c : s) { c = 'q'; }
        std::println("{}", s);
    }
    {
        std::string s = "abc";
        std::println("{}", *s.begin());
        std::println("{}", *(s.end() - 1));
        std::println("{}", s.end() - s.begin());
    }
    {
        std::string s = "abc";
        const char* p = s.c_str();
        std::println("{}", p[1]);
    }
    return 0;
}

//--- string-index-end.cpp
#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <format>
#include <functional>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
using std::nullptr_t;
using std::size_t;
int main() {
    std::string s = "abc";
    std::println("{}", s[3] == '\0');
    return 0;
}
// exit-code: -6

//--- string-append.cpp
#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <format>
#include <functional>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
using std::nullptr_t;
using std::size_t;
int main() {
    {
        std::string s = "abc";
        s += "def";
        s += 'g';
        std::println("{}", s);
    }
    {
        std::string s = "abc";
        std::string t = "def";
        s += t;
        std::string_view v = "x";
        s += v;
        std::println("{}", s);
    }
    {
        std::string s = "abc";
        (s += "d") += "e";
        std::println("{}", s);
    }
    {
        std::string s = "abc";
        s.append("def").append("g");
        std::println("{}", s);
    }
    {
        std::string s = "abc";
        s.append(3, 'x');
        std::println("{}", s);
    }
    {
        std::string s = "abc";
        s.append(s);
        std::println("{}", s);
    }
    {
        std::string a = "a";
        std::string b = "b";
        std::println("{} {} {} {} {}", a + b, a + "x", "x" + a, a + 'c', 'c' + a);
    }
    {
        std::string a = "a";
        std::println("{}", a + "b" + 'c' + "d" + a);
    }
    {
        std::string a = "a";
        std::string b = "b";
        std::println("{} {}", a + std::move(b), std::string{"x"} + std::string{"y"});
    }
    return 0;
}

//--- string-assign.cpp
#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <format>
#include <functional>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
using std::nullptr_t;
using std::size_t;
int main() {
    {
        std::string s = "abc";
        s.assign("def");
        std::println("{}", s);
    }
    {
        std::string s = "abc";
        s.assign(2, 'x');
        std::println("{}", s);
    }
    return 0;
}

//--- string-insert.cpp
#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <format>
#include <functional>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
using std::nullptr_t;
using std::size_t;
int main() {
    {
        std::string s = "abc";
        s.push_back('d');
        s.pop_back();
        s.pop_back();
        std::println("{}", s);
    }
    {
        std::string s = "abc";
        s.insert(1, "xy");
        std::println("{}", s);
    }
    {
        std::string s = "abc";
        s.insert(3, "xy").insert(0, "z");
        std::println("{}", s);
    }
    {
        std::string s = "abc";
        s.insert(1, 3, 'x');
        std::println("{}", s);
    }
    {
        std::string s = "abc";
        auto it = s.insert(s.begin() + 1, 'x');
        std::println("{} {}", s, *it);
    }
    return 0;
}

//--- string-erase.cpp
#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <format>
#include <functional>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
using std::nullptr_t;
using std::size_t;
int main() {
    {
        std::string s = "abcdef";
        s.erase(2);
        std::println("{}", s);
    }
    {
        std::string s = "abcdef";
        s.erase(1, 2);
        std::println("{}", s);
    }
    {
        std::string s = "abcdef";
        auto it = s.erase(s.begin() + 1);
        std::println("{} {}", s, *it);
    }
    {
        std::string s = "abcdef";
        auto it = s.erase(s.begin() + 1, s.begin() + 3);
        std::println("{} {}", s, *it);
    }
    {
        std::string s = "banana";
        std::println("{}", std::erase(s, 'a'));
        std::println("{}", s);
    }
    {
        std::string s = "banana";
        std::println("{}", std::erase_if(s, [](char c) { return c == 'n'; }));
        std::println("{}", s);
    }
    return 0;
}

//--- string-replace.cpp
#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <format>
#include <functional>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
using std::nullptr_t;
using std::size_t;
int main() {
    {
        std::string s = "abcdef";
        s.replace(1, 2, "XYZ");
        std::println("{}", s);
    }
    {
        std::string s = "abcdef";
        s.replace(1, 4, "");
        std::println("{}", s);
    }
    {
        std::string s = "abcdef";
        s.replace(1, 100, "x");
        std::println("{}", s);
    }
    {
        std::string s = "abcdef";
        s.replace(s.begin(), s.begin() + 2, "Q");
        std::println("{}", s);
    }
    {
        std::string s = "abc";
        s.insert(1, s);
        std::println("{}", s);
        s.replace(0, 2, s);
        std::println("{}", s);
    }
    return 0;
}

//--- string-substr.cpp
#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <format>
#include <functional>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
using std::nullptr_t;
using std::size_t;
int main() {
    {
        std::string s = "abcdef";
        std::println("{} {} [{}]", s.substr(2), s.substr(1, 2), s.substr(6));
    }
    {
        std::string s = "abcdef";
        std::println("{}", std::move(s).substr(1));
    }
    return 0;
}

//--- string-compare.cpp
#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <format>
#include <functional>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
using std::nullptr_t;
using std::size_t;
int main() {
    {
        std::string s = "abc";
        std::println("{} {} {}", s == "abc", "abc" == s, s != "abd");
        std::println("{} {}", s < "abd", "abd" > s);
    }
    {
        std::string s = "abc";
        std::string t = "abd";
        std::println("{} {} {} {}", s == t, s < t, s <= t, s >= t);
    }
    {
        std::string s = "abc";
        std::string_view t = "abd";
        std::println("{} {} {}", s == t, t == s, s < t);
    }
    return 0;
}

//--- string-ask.cpp
#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <format>
#include <functional>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
using std::nullptr_t;
using std::size_t;
int main() {
    {
        std::string s = "abc";
        std::println("{} {} {} {}", s.starts_with("ab"), s.starts_with('a'), s.ends_with("bc"), s.ends_with('c'));
    }
    {
        std::string s = "abc";
        std::println("{} {}", s.contains("bc"), s.contains('z'));
    }
    {
        std::string s = "abc";
        std::string t = "bc";
        std::println("{} {} {}", s.starts_with(t), s.ends_with(t), s.contains(t));
    }
    return 0;
}

//--- string-find.cpp
#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <format>
#include <functional>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
using std::nullptr_t;
using std::size_t;
std::string at(size_t place) {
    return place != std::string::npos ? std::to_string(place) : "none";
}
int main() {
    std::string s = "a banana";
    std::println("{} {} {}", at(s.find("an")), at(s.find("an", 4)), at(s.find("x")));
    std::println("{} {} {}", at(s.find('b')), at(s.find("", 8)), at(s.find("", 9)));
    std::println("{} {} {}", at(s.rfind("an")), at(s.rfind("an", 4)), at(s.rfind('a', 0)));
    std::println("{} {}", at(s.find_first_of("nb")), at(s.find_first_of("xyz")));
    std::println("{} {}", at(s.find_last_of("nb")), at(s.find_last_of("nb", 5)));
    std::println("{} {}", at(s.find_first_not_of("a ")), at(s.find_first_not_of('a', 3)));
    std::println("{} {}", at(s.find_last_not_of("an")), at(s.find_last_not_of('a')));
    return 0;
}

//--- string-to-string.cpp
#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <format>
#include <functional>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
using std::nullptr_t;
using std::size_t;
int main() {
    std::println("{} {} {}", std::to_string(-7), std::to_string(uint64_t(0) - 1), std::to_string(int8_t(-3)));
    std::println("{} {} {}", std::to_string(1.5), std::to_string(1e-7), std::to_string(0.1f));
    return 0;
}
//> -7 18446744073709551615 -3
//> 1.5 1e-07 0.1

//--- string-too-long.cpp
#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <format>
#include <functional>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
using std::nullptr_t;
using std::size_t;
int main() {
    std::string s = "abc";
    s.resize(size_t(0) - 1, 'x');
    std::println("{}", s.size());
    return 0;
}
// exit-code: -6

//--- string-no-memory.cpp
#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <format>
#include <functional>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
using std::nullptr_t;
using std::size_t;
int main() {
    std::string s = "abc";
    s.reserve(size_t(1) << 62);
    std::println("{}", s.capacity());
    return 0;
}
// exit-code: -5

//--- string-literal-zero.cpp
#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <format>
#include <functional>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
using std::nullptr_t;
using std::size_t;
int main() {
    std::string s = "ab\0cd";
    std::println("{}", s.size());
    return 0;
}
//> 5

//--- string-types.cpp
#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <format>
#include <functional>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
using std::nullptr_t;
using std::size_t;
int main() {
    std::println("{} {}", std::is_trivially_copyable_v<std::string>, std::is_trivially_copyable_v<std::string_view>);
    {
        std::string::size_type n = 3;
        std::string::value_type c = 'a';
        std::string::iterator it{};
        std::string::const_iterator jt{};
        std::println("{} {}", n, c);
    }
    std::println("{} {}", std::is_trivially_copyable_v<std::string_view>, std::convertible_to<std::string, std::string_view>);
    std::println("{} {}", std::convertible_to<const char*, std::string_view>, std::constructible_from<std::string_view, std::string>);
    std::println("{}", std::constructible_from<std::string, std::string_view>);
    std::println("{} {}", std::regular<std::string>, std::regular<std::string_view>);
    {
        std::unordered_map<std::string_view, int32_t> m{};
        m["a"] = 1;
        std::println("{}", m["a"]);
    }
    return 0;
}

//--- string-calls.cpp
#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <format>
#include <functional>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
using std::nullptr_t;
using std::size_t;
int main() {
    {
        std::string s = "abc";
        std::string_view v = s;
        std::println("{}", v);
    }
    {
        auto f = [](const std::string& s) { return s.size(); };
        std::println("{}", f("abc"));
    }
    {
        auto f = [](std::string s) { return s.size(); };
        std::println("{} {}", f("abc"), f(std::string{"ab"}));
    }
    {
        auto f = [](std::string_view s) { return s.size(); };
        std::println("{} {}", f("abc"), f(std::string{"ab"}));
    }
    {
        std::string s = "abc";
        if (s.empty()) {}
        auto [a, b] = std::make_pair(s, s);
        std::println("{}{}", a, b);
    }
    {
        std::string s = true ? "a" : "bc";
        std::println("{}", s);
    }
    {
        std::vector<std::string> v = {"a", "b"};
        std::println("{}", v[1]);
    }
    return 0;
}

//--- string-constexpr.cpp
#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <format>
#include <functional>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
using std::nullptr_t;
using std::size_t;
int main() {
    {
        constexpr std::string s = "abc";
        static_assert(s.size() == 3);
        std::println("{}", s);
    }
    {
        static_assert(std::string("a") + "b" == "ab");
        std::println("ok");
    }
    {
        static_assert(std::string{"abc"}.replace(1, 1, "XY") == "aXYc");
        std::string s = "ok";
        std::println("{}", s);
    }
    {
        constexpr std::string_view v = "abc";
        static_assert(v.size() == 3 && v[1] == 'b' && v.substr(1) == "bc");
        std::println("ok");
    }
    return 0;
}

//--- string-hash.cpp
#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <format>
#include <functional>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
using std::nullptr_t;
using std::size_t;
int main() {
    std::println("{} {}", std::hash<std::string>{}("a") == std::hash<std::string>{}("a"), std::hash<std::string>{}("a") == std::hash<std::string_view>{}("a"));
    {
        std::unordered_map<std::string, int32_t> m{};
        m["a"] = 1;
        std::println("{}", m.contains("a"));
    }
    return 0;
}

//--- string-errors.cpp
#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <format>
#include <functional>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
using std::nullptr_t;
using std::size_t;
int main() {
    std::string a = nullptr;
    std::string b = 3;
    std::string c = 'c';
    const std::string d = "abc";
    d[0] = 'x';
    d.push_back('x');
    const char* e = d;
    bool f = d == 'a';
    std::string g = d + 1;
    return 0;
}

//--- string-char.cpp
#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <format>
#include <functional>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
using std::nullptr_t;
using std::size_t;
int main() {
    std::string s = "abc";
    s = 'c';
    s += 100;
    s += {'d', 'e'};
    return 0;
}

//--- view.cpp
#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <format>
#include <functional>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
using std::nullptr_t;
using std::size_t;
int main() {
    {
        std::string_view v{};
        std::println("{} {} {}", v.size(), v.empty(), v.data() == nullptr);
    }
    {
        std::string_view v = "abc";
        std::println("{} {} {}", v, v.size(), v.length());
    }
    {
        std::string s = "abcdef";
        std::string_view v{s.data() + 1, 3};
        std::println("{}", v);
    }
    {
        std::string_view v = "abc";
        std::println("{} {} {}", v[0], v.front(), v.back());
    }
    {
        std::string_view v = "abc";
        for (char c : v) { std::print("{}.", c); }
    }
    {
        std::string_view v = "abcdef";
        std::println("{} {} {}", v.substr(1), v.substr(1, 2), v.substr(6).empty());
    }
    {
        std::string_view v = "abcdef";
        v.remove_prefix(2);
        v.remove_suffix(1);
        std::println("{}", v);
    }
    {
        std::string_view v = "abcdef";
        std::string_view w = "x";
        std::swap(v, w);
        std::println("{} {}", v, w);
    }
    {
        std::string_view v = "abc";
        std::println("{} {} {} {}", v.starts_with('a'), v.starts_with("abcd"), v.ends_with('c'), v.ends_with(""));
    }
    {
        std::string_view v = std::string_view{"a"} < "b" ? "yes" : "no";
        std::println("{}", v);
    }
    {
        std::string_view v = "\xff";
        std::string_view w = "a";
        std::println("{}", v > w);
    }
    {
        std::string_view v = "ab";
        std::string s = std::string{v} + "c";
        std::println("{}", s);
    }
    {
        std::string s = "abc";
        std::string_view v{s};
        std::println("{}", v);
    }
    return 0;
}

//--- view-errors.cpp
#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <format>
#include <functional>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
using std::nullptr_t;
using std::size_t;
int main() {
    std::string_view v = nullptr;
    std::string_view w = "abc";
    w[0] = 'x';
    const char* p = w;
    return 0;
}

//--- text-other-names.cpp
#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <format>
#include <functional>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
using std::nullptr_t;
using std::size_t;
#include <iostream>
#include <sstream>
int main() {
    std::string s = "abc";
    if (s.find("b") != std::string::npos) {}
    char c = s.at(1);
    int32_t d = s.compare("b");
    int32_t e = s.empty() ? std::stoi(s) : 0;
    std::cout << "";
    return 0;
}
void f(const std::ostringstream& x) {}
void g(const std::u8string& x) {}
void h(const std::format_error& x) {}
