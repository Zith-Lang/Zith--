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

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <string_view>

#ifndef _WIN32
#include <sys/wait.h>
#endif

namespace {

namespace fs = std::filesystem;

// Run `zithc --include <stdlib> [--virtual-machine] test <root>/soon`, write the
// captured output to `stdoutPath`/`stderrPath`, and return the process exit code.
int runCorpus(const fs::path &testPath, const fs::path &stdoutPath,
              const fs::path &stderrPath, bool virtualMachine) {
    std::string command = std::string("\"") + ZITHC_BINARY + "\" --include \"" + ZITH_STDLIB_DIR +
                          "\"";
    if (virtualMachine)
        command += " --virtual-machine";
    command += " test \"" + testPath.string() + "\" > \"" + stdoutPath.string() +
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
    const int nativeCode =
        runCorpus(root / "soon", nativeOut, nativeErr, /*virtualMachine=*/false);
    checkBackend(nativeOut, nativeErr, nativeCode, "native",
                 "string::construction::init_owns_and_terminates");

    const fs::path vmOut = root / "soon-vm.stdout";
    const fs::path vmErr = root / "soon-vm.stderr";
    const int vmCode = runCorpus(root / "soon", vmOut, vmErr, /*virtualMachine=*/true);
    checkBackend(vmOut, vmErr, vmCode, "VM v2",
                 "string::construction::init_owns_and_terminates");

    // Simulate promotion without editing the legacy test corpus: place the same
    // string implementation under std/string while leaving stdlib/soon/string
    // available as a stale copy. The resolver must prefer std for every legacy
    // `from soon/string` in the unchanged promise fixtures.
    const fs::path promoted_root = root / "promoted";
    const fs::path promoted_tests = promoted_root / "soon";
    fs::create_directories(promoted_root, ec);
    CHECK(!ec, "the promoted test project directory is created");
    if (ec)
        return;
    fs::copy(fs::path(ZITH_SOON_CORPUS_DIR), promoted_tests,
             fs::copy_options::recursive, ec);
    CHECK(!ec, "the unchanged soon corpus is staged for promotion");
    if (ec)
        return;
    fs::remove(promoted_tests / "ZithProject.toml", ec);
    CHECK(!ec, "the nested corpus manifest is removed from the promotion fixture");
    if (ec)
        return;
    {
        std::ofstream project(promoted_root / "ZithProject.toml");
        project << "[paths]\ntest_dir = \"soon\"\n";
        CHECK(project.good(), "the promotion fixture project manifest is written");
        if (!project.good())
            return;
    }

    const fs::path promoted_module = promoted_root / "std" / "string.zithm";
    fs::create_directories(promoted_module.parent_path(), ec);
    CHECK(!ec, "the promoted std module directory is created");
    if (ec)
        return;
    fs::copy_file(fs::path(ZITH_STDLIB_DIR) / "soon" / "string.zithm", promoted_module,
                  fs::copy_options::overwrite_existing, ec);
    CHECK(!ec, "the soon/string implementation is staged as std/string");
    if (ec)
        return;

    const fs::path promotedNativeOut = root / "promoted-native.stdout";
    const fs::path promotedNativeErr = root / "promoted-native.stderr";
    const int promotedNativeCode =
        runCorpus(promoted_root, promotedNativeOut, promotedNativeErr, /*virtualMachine=*/false);
    checkBackend(promotedNativeOut, promotedNativeErr, promotedNativeCode,
                 "native after soon/string promotion",
                 "string::construction::init_owns_and_terminates");

    const fs::path promotedVmOut = root / "promoted-vm.stdout";
    const fs::path promotedVmErr = root / "promoted-vm.stderr";
    const int promotedVmCode =
        runCorpus(promoted_root, promotedVmOut, promotedVmErr, /*virtualMachine=*/true);
    checkBackend(promotedVmOut, promotedVmErr, promotedVmCode, "VM v2 after soon/string promotion",
                 "string::construction::init_owns_and_terminates");
#endif
}

} // namespace

TEST_MAIN(soon_modules)
