#pragma once
#include <cstdio>
#include <cstdlib>
#include <string>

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
