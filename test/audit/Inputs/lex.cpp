// The C++ twins of test/audit/lex.kn, for utils/audit.py --cxx.

//--- phases2-splice-comment.cpp
#include <print>
#include <string_view>
int main() {
    int n = 1; // add one \
    n = n + 1;
    std::println("{}", n);
}

//--- phases2-splice-code.cpp
int main() {
    int n = 1 + \
        2;
    return n - 3;
}

//--- phases6-concatenation.cpp
#include <print>
#include <string_view>
int main() {
    std::string_view s = "ab" "cd";
    std::println("{}", s);
}

//--- charset-ucn.cpp
#include <print>
#include <string_view>
int main() {
    std::string_view s = "\u00e9\U0001F600\u{41}\u{1F600}";
    std::println("{} {}", s, s.size());
}

//--- charset-surrogate.cpp
int main() {
    auto s = "\uD800";
}

//--- charset-too-large.cpp
int main() {
    auto s = "\U00110000";
}

//--- charset-named.cpp
#include <print>
int main() {
    std::println("{}", "\N{LATIN SMALL LETTER E WITH ACUTE}");
}

//--- pptoken-maximal-munch.cpp
int main() {
    int x = 1;
    int y = 2;
    return x+++++y;
}

//--- pptoken-munch-ok.cpp
#include <print>
#include <string_view>
int main() {
    int x = 1;
    int y = 2;
    int z = x+++y;
    std::println("{} {}", z, x);
}

//--- pptoken-less-colons.cpp
#include <print>
#include <string_view>
struct S { int v = 4; };
template <typename T> int get() { return T{}.v; }
int main() {
    std::println("{}", get<::S>());
}

//--- digraph-alternative-tokens.cpp
int main() {
    bool a = true;
    return (a and not a) ? 1 : 0;
}

//--- digraph-reserved.cpp
int main() {
    int xor = 1;
}

//--- digraph-punctuators.cpp
int main() <%
    return 0;
%>

//--- comment-nesting.cpp
#include <print>
#include <string_view>
int main() {
    /* outer /* inner */ still a comment in Kern */
    std::println("nested");
}

//--- comment-markers-inside.cpp
#include <print>
#include <string_view>
int main() {
    int n = 1; // a /* is nothing here
    /* nor // here */ n = n + 1;
    std::println("{}", n);
}

//--- name-contextual.cpp
#include <print>
#include <string_view>
struct final { int override = 3; };
int main() {
    final f{};
    int module = f.override;
    std::println("{}", module);
}

//--- name-import.cpp
int main() {
    int import = 0;
    return import;
}

//--- name-non-ascii.cpp
int main() {
    int café = 0;
    return café;
}

//--- name-dollar.cpp
int main() {
    int a$b = 0;
    return a$b;
}

//--- key-thread-local.cpp
int main() {
    int thread_local = 0;
}

//--- key-implicit.cpp
int main() {
    int implicit = 0;
    return implicit;
}

//--- icon-forms.cpp
#include <print>
#include <string_view>
int main() {
    std::println("{} {} {} {} {}", 1'000'000, 0x1F, 0XfF'fF, 0b1010, 0B1'0);
}

//--- icon-octal.cpp
int main() {
    return 010 - 8;
}

//--- icon-suffix.cpp
int main() {
    unsigned n = 10u;
    return n - 10;
}

//--- icon-type-from-value.cpp
int main() {
    auto n = 3000000000;
    static_assert(sizeof(n) == 8);
}

//--- icon-too-large.cpp
int main() {
    unsigned long long n = 18446744073709551616;
}

//--- icon-largest.cpp
#include <print>
#include <string_view>
#include <cstdint>
int main() {
    uint64_t n = 18446744073709551615u;
    std::println("{}", n);
}

//--- ppnumber-hex-e.cpp
#include <print>
#include <string_view>
int main() {
    std::println("{}", 0x1e+1);
}

//--- ccon-simple-escapes.cpp
#include <print>
#include <string_view>
#include <cstdint>
int main() {
    std::string_view s{"\n\t\r\a\b\f\v\\\'\"\?\0", 12};
    for (char c : s)
        std::print("{} ", static_cast<int32_t>(static_cast<uint8_t>(c)));
    std::println("");
}

//--- ccon-hex.cpp
#include <print>
#include <string_view>
int main() {
    std::println("{} {}", '\x41', "\x{42}C");
}

//--- ccon-hex-out-of-range.cpp
int main() {
    auto s = "\x41BC";
}

//--- ccon-octal.cpp
int main() {
    char c = '\101';
    return c - 'A';
}

//--- ccon-zero-then-digit.cpp
#include <cstring>
int main() {
    return std::strlen("\01") - 1;
}

//--- ccon-multichar.cpp
int main() {
    auto c = 'ab';
    return c == 0;
}

//--- ccon-non-ascii.cpp
int main() {
    char c = '\u00e9';
}

//--- ccon-prefix.cpp
int main() {
    char8_t c = u8'a';
    return c - 'a';
}

//--- fcon-forms.cpp
#include <print>
#include <string_view>
int main() {
    std::println("{} {} {} {} {} {}", 1.5, .5, 2., 1e-9, 1.5f, 1'000.0'5);
}

//--- fcon-hex.cpp
#include <print>
#include <string_view>
int main() {
    std::println("{} {} {} {}", 0x1.8p3, 0x.8p-1, 0x1p+2f, 0x1.fffffffffffffp1023);
}

//--- fcon-hex-needs-exponent.cpp
int main() {
    double d = 0x1.8;
}

//--- fcon-overflow.cpp
int main() {
    double d = 1e999;
}

//--- fcon-overflow-float.cpp
int main() {
    float f = 1e39f;
}

//--- fcon-underflow.cpp
#include <print>
#include <string_view>
int main() {
    std::println("{} {}", 1e-400, 4.9e-324);
}

//--- fcon-long-double.cpp
int main() {
    auto d = 1.5L;
    return d != 1.5L;
}

//--- string-escapes.cpp
#include <print>
#include <string_view>
int main() {
    std::string_view s = "tab\there \"q\" é";
    std::println("{} {}", s, s.size());
}

//--- string-raw.cpp
#include <print>
int main() {
    std::println("{}", R"(a\b)");
}

//--- string-u8.cpp
int main() {
    auto s = u8"a";
    return s[0] - 'a';
}

//--- string-wide.cpp
int main() {
    auto s = L"a";
    return s[0] - L'a';
}

//--- bool-nullptr.cpp
#include <print>
#include <string_view>
int main() {
    int* p = nullptr;
    std::println("{} {} {}", true, false, p == nullptr);
}

//--- ext-user-defined.cpp
#include <string>
using namespace std::literals;
int main() {
    auto s = "abc"s;
    return s.size() - 3;
}
