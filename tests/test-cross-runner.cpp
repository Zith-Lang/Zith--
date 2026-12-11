// Cross-target execution regression harness.
//
// Proves the runner hook (`--runner` / `ZITH_RUNNER`) actually executes a
// binary the host cannot run directly: a program is cross-compiled for a
// non-host triple and run through an emulator prefix. It exercises the path in
// `CompilationSession::execAfterLink` that appends the produced binary to the
// runner tokens, and checks the observable exit code round-trips.
//
// The suite needs a cross toolchain and an emulator, so it configures three
// things by environment and skips (exit 77) when any is missing:
//   ZITH_CROSS_TARGET   target triple, e.g. aarch64-linux-musl
//   ZITH_CROSS_SYSROOT  sysroot for the cross libc
//   ZITH_CROSS_RUNNER   runner prefix, e.g. "qemu-aarch64-static -L <sysroot>"
//   ZITH_CROSS_CC       optional C/link driver wrapper (also set as ZITH_CC)
//
// On a machine without them the test is inert, like test-stdlib-parity.
#include "test-common.hpp"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>

#ifndef _WIN32
#include <sys/wait.h>
#endif

namespace {

namespace fs = std::filesystem;

const char *envOrNull(const char *name) {
    const char *value = std::getenv(name);
    return (value != nullptr && value[0] != '\0') ? value : nullptr;
}

// The `zithc` under test: the environment wins so the suite can point at a
// freshly built binary, otherwise fall back to the path baked in by CMake.
const char *zithcBinary() {
    if (const char *override = envOrNull("ZITHC_BINARY"))
        return override;
#ifdef ZITHC_BINARY
    return ZITHC_BINARY;
#else
    return nullptr;
#endif
}

// Runs `zithc run <source>` with the cross options and returns the exit code,
// or -1 when the child could not be launched. The program's own exit code is
// what the runner hook must preserve end to end.
int runCrossProgram(const std::string &zithc, const std::string &source, const std::string &target,
                    const std::string &sysroot, const std::string &runner, const char *ccDriver) {
    std::string command = "\"" + zithc + "\" run \"" + source + "\" --target " + target +
                          " --sysroot \"" + sysroot + "\" --runner \"" + runner + "\"";
    if (ccDriver != nullptr)
        command += std::string(" --c-driver \"") + ccDriver + "\"";
    command += " >/dev/null 2>&1";

    const int status = std::system(command.c_str());
#ifdef _WIN32
    return status;
#else
    if (WIFEXITED(status))
        return WEXITSTATUS(status);
    return -1;
#endif
}

} // namespace

static void test_cross_runner_executes_program() {
    const char *zithc    = zithcBinary();
    const char *target   = envOrNull("ZITH_CROSS_TARGET");
    const char *sysroot  = envOrNull("ZITH_CROSS_SYSROOT");
    const char *runner   = envOrNull("ZITH_CROSS_RUNNER");
    const char *ccDriver = envOrNull("ZITH_CROSS_CC");

    if (zithc == nullptr || target == nullptr || sysroot == nullptr || runner == nullptr)
        return; // environment not configured; the caller skips instead

    const fs::path work = fs::temp_directory_path() / "zith-cross-run";
    fs::remove_all(work);
    fs::create_directories(work);
    const fs::path source = work / "main.zithm";
    {
        std::ofstream output(source, std::ios::binary | std::ios::trunc);
        // A non-zero exit code proves the emulated program really ran: a host
        // exec of the foreign ELF would fail to launch, not return 42.
        output << "fn main(): i32 { return 42; }\n";
    }

    const int code = runCrossProgram(zithc, source.string(), target, sysroot, runner, ccDriver);
    CHECK(code == 42,
          "the cross-compiled program runs under the runner and its exit code round-trips");

    fs::remove_all(work);
}

int main() {
    const bool configured = zithcBinary() != nullptr && envOrNull("ZITH_CROSS_TARGET") != nullptr &&
                            envOrNull("ZITH_CROSS_SYSROOT") != nullptr &&
                            envOrNull("ZITH_CROSS_RUNNER") != nullptr;
    if (!configured) {
        std::printf("test-cross-runner skipped: set ZITH_CROSS_TARGET/SYSROOT/RUNNER "
                    "to enable cross execution\n");
        return 77;
    }

    test_cross_runner_executes_program();
    return g_test_failed == 0 ? 0 : 1;
}
