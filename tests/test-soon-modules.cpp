// Runs the `soon/` module corpus under `tests/soon/` through the real
// `zithc test` command, on native and through the portable VM v2, and asserts
// every discovered `#[test]` passes on both.
//
// This is the conforming seam for the `soon/string` contract
// (docs/plans/stdlib/soon-string.md, ADR 0068): one `#[test]` per promise id
// under `tests/soon/string/`. `soon/` is not on the default include path, so the
// harness passes `--include stdlib`, exactly like `test-lang-corpus`.
//
// The corpus is staged into the system temporary directory first, like
// `test-stdlib-parity`, because `zithc` writes its `cache/` and `target/`
// artifacts next to the source files. Staging anywhere under the repository
// root currently trips a path-dependent frontend defect (see
// tests/soon/README.md); the system temp dir is outside that defect's trigger
// and keeps build output out of the checked-in tree.
#include "test-common.hpp"

#include <charconv>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>
#include <string_view>

#ifndef _WIN32
#include <sys/wait.h>
#endif

namespace {

namespace fs = std::filesystem;

std::string readFile(const fs::path &path) {
    std::ifstream input(path, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>());
}

// Extract the value preceding `label` in the `N passed; M failed; T total`
// summary line. Returns -1 when the label is absent or not a plain integer.
int summaryValue(std::string_view text, std::string_view label) {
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

// Run `zithc --include <stdlib> [--virtual-machine] test <root>/soon`, write the
// captured output to `stdoutPath`/`stderrPath`, and return the process exit code.
int runCorpus(const fs::path &root, const fs::path &stdoutPath, const fs::path &stderrPath,
              bool virtualMachine) {
    std::string command = std::string("\"") + ZITHC_BINARY + "\" --include \"" + ZITH_STDLIB_DIR +
                          "\"";
    if (virtualMachine)
        command += " --virtual-machine";
    command += " test \"" + (root / "soon").string() + "\" > \"" + stdoutPath.string() +
               "\" 2> \"" + stderrPath.string() + "\"";
    const int status = std::system(command.c_str());
#ifndef _WIN32
    return (status != -1 && WIFEXITED(status)) ? WEXITSTATUS(status) : -1;
#else
    return status;
#endif
}

// Check one backend's run: exit 0, zero failed, every discovered test passed,
// and a known promise-seam test name is present.
void checkBackend(const fs::path &stdoutPath, const fs::path &stderrPath, int exitCode,
                  std::string_view backend, std::string_view knownTest) {
    const std::string out = readFile(stdoutPath);
    const std::string err = readFile(stderrPath);

    const std::string passMsg = std::string("the soon/ corpus passes on ") + std::string(backend);
    CHECK_EQ(exitCode, 0, passMsg.c_str());
    if (exitCode != 0) {
        std::cerr << "    stdout:\n" << out << "\n    stderr:\n" << err << "\n";
    }
    CHECK(out.find("0 failed") != std::string::npos,
          "the soon/ corpus reports zero failures");

    const int passed = summaryValue(out, "passed");
    const int failed = summaryValue(out, "failed");
    const int total  = summaryValue(out, "total");
    CHECK(passed > 0, "the soon/ corpus reports at least one passing test");
    CHECK_EQ(failed, 0, "the soon/ corpus summary counts no failed tests");
    CHECK(passed == total, "every discovered soon/ test passed");
    CHECK(out.find(knownTest) != std::string::npos, "the soon/ corpus reports a known test name");
}

void test_soon_modules() {
#ifndef ZITHC_BINARY
    CHECK(true, "zithc soon/ corpus is not built without the CLI target");
#else
    const fs::path root = fs::temp_directory_path() / "zith-soon-corpus-run";
    std::error_code ec;
    fs::remove_all(root, ec);
    fs::create_directories(root, ec);
    fs::copy(fs::path(ZITH_SOON_CORPUS_DIR), root / "soon", fs::copy_options::recursive, ec);
    CHECK(!ec, "the soon/ corpus is staged into a scratch directory");

    const fs::path nativeOut = root / "soon-native.stdout";
    const fs::path nativeErr = root / "soon-native.stderr";
    const int nativeCode     = runCorpus(root, nativeOut, nativeErr, /*virtualMachine=*/false);
    checkBackend(nativeOut, nativeErr, nativeCode, "native",
                 "string::construction::init_owns_and_terminates");

    const fs::path vmOut = root / "soon-vm.stdout";
    const fs::path vmErr = root / "soon-vm.stderr";
    const int vmCode     = runCorpus(root, vmOut, vmErr, /*virtualMachine=*/true);
    checkBackend(vmOut, vmErr, vmCode, "VM v2",
                 "string::construction::init_owns_and_terminates");
#endif
}

} // namespace

TEST_MAIN(soon_modules)
