#pragma once
#include <charconv>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <string_view>

inline std::string readFile(const std::filesystem::path &path) {
    std::ifstream input(path, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>());
}

// Extract the value preceding `label` in the `N passed; M failed; T total`
// summary line. Returns -1 when the label is absent or not a plain integer.
inline int summaryValue(std::string_view text, std::string_view label) {
    const auto labelPos = text.rfind(label);
    if (labelPos == std::string_view::npos)
        return -1;
    const auto space = text.rfind(' ', labelPos);
    if (space == std::string_view::npos)
        return -1;
    const auto start = text.rfind(' ', space > 0 ? space - 1 : 0);
    const std::string_view digits =
        text.substr(start == std::string_view::npos ? 0 : start + 1, space - (start + 1));
    int value            = -1;
    const auto *begin    = digits.data();
    const auto *end      = digits.data() + digits.size();
    const auto [ptr, ec] = std::from_chars(begin, end, value);
    if (ec != std::errc{} || ptr != end)
        return -1;
    return value;
}

// Standard-library include directory used by in-process tests. `ZITH_STDLIB`
// overrides the compiled-in `ZITH_STDLIB_DIR`, so tests can point at a
// different stdlib checkout without reconfiguring the build. Returns an empty
// string when neither is available.
inline std::string stdlibDir() {
    if (const char *override_dir = std::getenv("ZITH_STDLIB")) {
        if (*override_dir != '\0')
            return std::string(override_dir);
    }
#ifdef ZITH_STDLIB_DIR
    return std::string(ZITH_STDLIB_DIR);
#else
    return std::string();
#endif
}

inline int g_test_passed = 0;
inline int g_test_failed = 0;

#define CHECK(cond, msg)                                                                           \
    do {                                                                                           \
        if (!(cond)) {                                                                             \
            std::printf("  FAIL: %s\n", msg);                                                      \
            g_test_failed++;                                                                       \
        } else {                                                                                   \
            std::printf("  PASS: %s\n", msg);                                                      \
            g_test_passed++;                                                                       \
        }                                                                                          \
    } while (0)

#define CHECK_EQ(a, b, msg) CHECK((a) == (b), msg)

#define TEST_MAIN(name)                                                                            \
    int main() {                                                                                   \
        std::printf("%s tests\n", #name);                                                          \
        std::printf("=====================\n\n");                                                  \
        g_test_passed = 0;                                                                         \
        g_test_failed = 0;                                                                         \
        test_##name();                                                                             \
        std::printf("\nResults: %d passed, %d failed\n", g_test_passed, g_test_failed);            \
        return g_test_failed > 0 ? 1 : 0;                                                          \
    }
