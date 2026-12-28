// Regression for the two register-based interpreters under
// `benchmarks/interpreters/`: the C++ `switch` interpreter and the Zith--
// `state`/`jump` interpreter must agree with each other and with an
// independently computed checksum on the shared u64 workload.
//
// The Zith-- interpreter is built through the real `zithc` CLI; the C++
// interpreter is built by CMake and its path arrives through
// `ZITH_INTERP_CPP_BINARY`. Both are fed the iteration count on stdin so the
// workload is not constant-folded. Skips (exit 77) when the CLI is absent.
#include "test-common.hpp"

#if defined(ZITHC_BINARY) && defined(ZITH_INTERP_CPP_BINARY) && defined(ZITH_INTERP_SOURCE_DIR)

#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>

namespace {

namespace fs = std::filesystem;

// Mirror of the interpreter workload: sum(i*i for i in 1..=n) mod 2**64.
std::uint64_t referenceSumOfSquares(std::uint64_t n) {
    const unsigned __int128 exact = static_cast<unsigned __int128>(n) * (n + 1) * (2 * n + 1) / 6;
    return static_cast<std::uint64_t>(exact);
}

// Runs `exe` with `iterations` on stdin and captures stdout; returns the exit
// code, or -1 when the child could not be launched.
int runWithInput(const std::string &exe, std::uint64_t iterations, std::string *stdoutText) {
    const fs::path workdir = fs::temp_directory_path();
    const fs::path inPath  = workdir / "zith-interp-stdin.txt";
    const fs::path outPath = workdir / "zith-interp-stdout.txt";
    std::error_code ec;
    {
        std::ofstream in(inPath, std::ios::binary);
        in << iterations << "\n";
    }
    fs::remove(outPath, ec);
    const std::string command =
        "\"" + exe + "\" < \"" + inPath.string() + "\" > \"" + outPath.string() + "\"";
    const int status = std::system(command.c_str());
    if (stdoutText != nullptr)
        *stdoutText = readFile(outPath);
    fs::remove(inPath, ec);
    fs::remove(outPath, ec);
    if (status < 0)
        return -1;
    return (status & 0x7F) == 0 ? ((status >> 8) & 0xFF) : -1;
}

std::string buildZithInterpreter(const fs::path &workdir) {
    std::error_code ec;
    fs::create_directories(workdir, ec);
    // Stage the source into the workdir: `zithc` writes `cache/` and
    // `.zith-cache/` next to the source, so building in place would litter the
    // checked-in tree (the `test-examples` harness stages for the same reason).
    const fs::path original = fs::path(ZITH_INTERP_SOURCE_DIR) / "zith" / "interp.zithm";
    const fs::path source   = workdir / "interp.zithm";
    fs::remove_all(workdir / "cache", ec);
    fs::remove_all(workdir / ".zith-cache", ec);
    fs::remove_all(workdir / "target", ec);
    fs::copy_file(original, source, fs::copy_options::overwrite_existing, ec);
    if (ec) {
        std::printf("  could not stage %s: %s\n", original.string().c_str(), ec.message().c_str());
        return {};
    }
    const fs::path exe = workdir / "interp-zith";
    fs::remove(exe, ec);
    // Run the CLI with its working directory at the repository root. `zithc`
    // walks up from the CWD looking for `ZithProject.toml` and only stops at a
    // `.git` boundary; launched from the build tree it would instead adopt an
    // unrelated manifest above the checkout and fail. The repo root is the
    // parent of the compiled-in stdlib directory. The stdlib include root is
    // also passed explicitly so module resolution does not depend on the CWD.
    const std::string stdlib   = stdlibDir();
    const std::string repoRoot = fs::path(stdlib).parent_path().string();
    std::string command        = "cd \"" + repoRoot + "\" && \"" + std::string(ZITHC_BINARY) + "\"";
    if (!stdlib.empty())
        command += " --include \"" + stdlib + "\"";
    const fs::path logPath = workdir / "interp-zith-build.log";
    command += " build \"" + source.string() + "\" --mode release --opt-level 3 --no-cache -o \"" +
               exe.string() + "\" > \"" + logPath.string() + "\" 2>&1";
    const int status = std::system(command.c_str());
    if (status != 0 || !fs::is_regular_file(exe)) {
        std::printf("  zithc build log:\n%s\n", readFile(logPath).c_str());
        return {};
    }
    return exe.string();
}

void test_interpreters() {
    const fs::path workdir    = fs::path(ZITH_INTERP_WORKDIR);
    const std::string zithExe = buildZithInterpreter(workdir);
    CHECK(!zithExe.empty(), "zithc builds the state/jump interpreter");
    if (zithExe.empty())
        return;

    const std::string cppExe    = ZITH_INTERP_CPP_BINARY;
    const std::uint64_t cases[] = {1U, 2U, 5U, 1000U, 123456U};
    for (std::uint64_t n : cases) {
        const std::string expected = std::to_string(referenceSumOfSquares(n));

        std::string cppOut;
        const int cppCode = runWithInput(cppExe, n, &cppOut);
        std::string zithOut;
        const int zithCode = runWithInput(zithExe, n, &zithOut);

        const std::string label = "N=" + std::to_string(n);
        CHECK_EQ(cppCode, 0, ("cpp exits 0 for " + label).c_str());
        CHECK_EQ(zithCode, 0, ("zith exits 0 for " + label).c_str());
        CHECK_EQ(cppOut, expected + "\n", ("cpp checksum for " + label).c_str());
        CHECK_EQ(zithOut, cppOut, ("zith matches cpp for " + label).c_str());
    }
}

} // namespace

TEST_MAIN(interpreters)

#else

namespace {
void test_interpreters() {}
} // namespace

TEST_MAIN(interpreters)

#endif
