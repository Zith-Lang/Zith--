// Runs the `soon/` module corpus under `tests/soon/` through the real
// `zithc test` command. Native runs the full corpus; VM v2 runs only modules
// whose contracts promise VM support.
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
#include <vector>

#ifndef _WIN32
#include <cerrno>
#include <fcntl.h>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {

namespace fs = std::filesystem;

#ifndef _WIN32
// Launch a child with a caller-supplied argv[0] and, when provided, an exact
// environment. Output is redirected to files so no shell parses either list.
int runChild(const std::string &executable, const std::vector<std::string> &arguments,
             const std::vector<std::string> *environment, const fs::path &stdoutPath,
             const fs::path &stderrPath) {
    if (arguments.empty())
        return -1;

    std::vector<char *> argv;
    argv.reserve(arguments.size() + 1U);
    for (const auto &argument : arguments)
        argv.push_back(const_cast<char *>(argument.c_str()));
    argv.push_back(nullptr);

    std::vector<char *> envp;
    if (environment != nullptr) {
        envp.reserve(environment->size() + 1U);
        for (const auto &entry : *environment)
            envp.push_back(const_cast<char *>(entry.c_str()));
        envp.push_back(nullptr);
    }

    const pid_t child = fork();
    if (child < 0)
        return -1;
    if (child == 0) {
        const int out = open(stdoutPath.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0600);
        const int err = open(stderrPath.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0600);
        if (out < 0 || err < 0 || dup2(out, STDOUT_FILENO) < 0 ||
            dup2(err, STDERR_FILENO) < 0)
            _exit(126);
        close(out);
        close(err);
        if (environment == nullptr)
            execv(executable.c_str(), argv.data());
        else
            execve(executable.c_str(), argv.data(), envp.data());
        _exit(127);
    }

    int status = 0;
    while (waitpid(child, &status, 0) < 0) {
        if (errno != EINTR)
            return -1;
    }
    if (WIFEXITED(status))
        return WEXITSTATUS(status);
    if (WIFSIGNALED(status))
        return 128 + WTERMSIG(status);
    return -1;
}

void test_environment_process_context(const fs::path &root) {
#ifndef ZITHC_BINARY
    (void)root;
    CHECK(true, "environment process fixture is not built without the CLI target");
#else
    const fs::path work = root / "environment-process";
    std::error_code ec;
    fs::create_directories(work, ec);
    CHECK(!ec, "environment process fixture scratch directory is created");
    if (ec)
        return;

    const fs::path source = work / "process-context.zithm";
    fs::copy_file(fs::path(ZITH_SOON_CORPUS_DIR) / "environment" /
                      "process-context.zithm",
                  source, fs::copy_options::overwrite_existing, ec);
    CHECK(!ec, "environment process fixture is staged outside the repository");
    if (ec)
        return;

    const fs::path executable = work / "process-context";
    const fs::path compileOut = work / "compile.stdout";
    const fs::path compileErr = work / "compile.stderr";
    const std::vector<std::string> compileArgs{
        ZITHC_BINARY, "--include", ZITH_STDLIB_DIR, "--no-cache", "build",
        source.string(), "--output", executable.string()};
    const int compileCode =
        runChild(ZITHC_BINARY, compileArgs, nullptr, compileOut, compileErr);
    CHECK_EQ(compileCode, 0, "environment process fixture compiles natively");
    if (compileCode != 0) {
        std::cerr << "    compiler stdout:\n" << readFile(compileOut) << "\n"
                  << "    compiler stderr:\n" << readFile(compileErr) << "\n";
        return;
    }

    const fs::path nativeOut = work / "native.stdout";
    const fs::path nativeErr = work / "native.stderr";
    const std::vector<std::string> arguments{
        "fixed-program-name", "first", "", "last", std::string("\xc3\xa9", 2U)};
    const std::vector<std::string> environment{"ZITH_ENV_TEST_VALUE=isolated"};
    const int nativeCode =
        runChild(executable.string(), arguments, &environment, nativeOut, nativeErr);
    CHECK_EQ(nativeCode, 0,
             "native process fixture observes argv[0], ordered arguments, and exact bytes");

    const fs::path lookupSource = work / "lookup.zithm";
    fs::copy_file(fs::path(ZITH_SOON_CORPUS_DIR) / "environment" / "lookup.zithm",
                  lookupSource, fs::copy_options::overwrite_existing, ec);
    CHECK(!ec, "environment lookup fixture is staged outside the repository");
    if (ec)
        return;

    const fs::path lookupExecutable = work / "environment-lookup";
    const std::vector<std::string> lookupCompileArgs{
        ZITHC_BINARY, "--include", ZITH_STDLIB_DIR, "--no-cache", "build",
        lookupSource.string(), "--output", lookupExecutable.string()};
    const fs::path lookupCompileOut = work / "lookup-compile.stdout";
    const fs::path lookupCompileErr = work / "lookup-compile.stderr";
    const int lookupCompileCode =
        runChild(ZITHC_BINARY, lookupCompileArgs, nullptr, lookupCompileOut, lookupCompileErr);
    CHECK_EQ(lookupCompileCode, 0, "environment lookup fixture compiles natively");
    if (lookupCompileCode != 0) {
        std::cerr << "    compiler stdout:\n" << readFile(lookupCompileOut) << "\n"
                  << "    compiler stderr:\n" << readFile(lookupCompileErr) << "\n";
        return;
    }

    const std::vector<std::string> lookupArguments{"fixed-lookup-program-name"};
    const std::vector<std::string> lookupEnvironment{
        std::string("ZITH_ENV_TEST_VALUE=v\xc3\xa9", 23U)};
    const fs::path lookupOut = work / "lookup.stdout";
    const fs::path lookupErr = work / "lookup.stderr";
    const int lookupCode = runChild(lookupExecutable.string(), lookupArguments,
                                    &lookupEnvironment, lookupOut, lookupErr);
    CHECK_EQ(lookupCode, 0,
             "native environment lookup copies exact bytes and follows allocator ownership");
    if (lookupCode != 0)
        std::cerr << "    lookup stdout:\n" << readFile(lookupOut) << "\n"
                  << "    lookup stderr:\n" << readFile(lookupErr) << "\n";

    const std::vector<std::string> emptyArguments{"fixed-program-name"};
    const int emptyCode =
        runChild(executable.string(), emptyArguments, &environment, nativeOut, nativeErr);
    CHECK_EQ(emptyCode, 0, "native process fixture accepts an empty user-argument view");

    const fs::path unsupportedSource = work / "unsupported.zithm";
    fs::copy_file(fs::path(ZITH_SOON_CORPUS_DIR) / "environment" / "unsupported.zithm",
                  unsupportedSource, fs::copy_options::overwrite_existing, ec);
    CHECK(!ec, "unsupported-backend environment fixture is staged");
    if (ec)
        return;

    const std::vector<std::string> vmArgs{
        ZITHC_BINARY, "--include", ZITH_STDLIB_DIR, "--no-cache", "--virtual-machine", "run",
        unsupportedSource.string()};
    const fs::path vmOut = work / "unsupported-vm.stdout";
    const fs::path vmErr = work / "unsupported-vm.stderr";
    const int vmCode = runChild(ZITHC_BINARY, vmArgs, nullptr, vmOut, vmErr);
    CHECK_EQ(vmCode, 0, "VM v2 reports Unsupported through soon/environment");
    if (vmCode != 0)
        std::cerr << "    VM stdout:\n" << readFile(vmOut) << "\n"
                  << "    VM stderr:\n" << readFile(vmErr) << "\n";

    const std::vector<std::string> interpreterArgs{
        ZITHC_BINARY, "--include", ZITH_STDLIB_DIR, "--no-cache", "--interpreted", "run",
        unsupportedSource.string()};
    const fs::path interpreterOut = work / "unsupported-interpreter.stdout";
    const fs::path interpreterErr = work / "unsupported-interpreter.stderr";
    const int interpreterCode =
        runChild(ZITHC_BINARY, interpreterArgs, nullptr, interpreterOut, interpreterErr);
    CHECK_EQ(interpreterCode, 0, "HIR interpreter reports Unsupported through soon/environment");
    if (interpreterCode != 0)
        std::cerr << "    interpreter stdout:\n" << readFile(interpreterOut) << "\n"
                  << "    interpreter stderr:\n" << readFile(interpreterErr) << "\n";

    const fs::path unknownExternSource = work / "unknown-runtime-extern.zithm";
    fs::copy_file(fs::path(ZITH_SOON_CORPUS_DIR) / "environment" / "unknown-runtime-extern.zithm",
                  unknownExternSource, fs::copy_options::overwrite_existing, ec);
    CHECK(!ec, "unknown environment runtime extern fixture is staged");
    if (ec)
        return;

    const std::vector<std::string> unknownVmArgs{ZITHC_BINARY,
                                                 "--include",
                                                 ZITH_STDLIB_DIR,
                                                 "--no-cache",
                                                 "--virtual-machine",
                                                 "run",
                                                 unknownExternSource.string()};
    const fs::path unknownVmOut = work / "unknown-runtime-extern-vm.stdout";
    const fs::path unknownVmErr = work / "unknown-runtime-extern-vm.stderr";
    const int unknownVmCode =
        runChild(ZITHC_BINARY, unknownVmArgs, nullptr, unknownVmOut, unknownVmErr);
    CHECK(unknownVmCode != 0, "VM v2 rejects an unknown environment runtime extern");
    CHECK(readFile(unknownVmErr)
                  .find("unsupported extern 'zith_environment_runtime_unknown' in VM v2") !=
              std::string::npos,
          "VM v2 preserves the unsupported extern diagnostic");

    const std::vector<std::string> unknownInterpreterArgs{ZITHC_BINARY,
                                                          "--include",
                                                          ZITH_STDLIB_DIR,
                                                          "--no-cache",
                                                          "--interpreted",
                                                          "run",
                                                          unknownExternSource.string()};
    const fs::path unknownInterpreterOut = work / "unknown-runtime-extern-interpreter.stdout";
    const fs::path unknownInterpreterErr = work / "unknown-runtime-extern-interpreter.stderr";
    const int unknownInterpreterCode     = runChild(ZITHC_BINARY, unknownInterpreterArgs, nullptr,
                                                    unknownInterpreterOut, unknownInterpreterErr);
    CHECK(unknownInterpreterCode != 0,
          "HIR interpreter rejects an unknown environment runtime extern");
    CHECK(
        readFile(unknownInterpreterErr)
                .find(
                    "HIR interpreter does not support extern 'zith_environment_runtime_unknown'") !=
            std::string::npos,
        "HIR interpreter preserves the unsupported extern diagnostic");
#endif
}
#endif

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
    if (ec)
        return;
    const fs::path linuxSourcePath = root / "soon" / "memory" / "linux";
#if defined(__linux__)
    const fs::path linuxSourceCorpus = root / "linux-memory";
    const fs::path linuxSourceTests = linuxSourceCorpus / "tests";
    fs::create_directories(linuxSourceTests, ec);
    CHECK(!ec, "the Linux-only memory project and test directory are created");
    if (ec)
        return;
    fs::copy_file(linuxSourcePath / "linux_source.zithm", linuxSourceTests / "linux_source.zithm",
                  fs::copy_options::overwrite_existing, ec);
    CHECK(!ec, "the Linux-only memory smoke test is staged separately");
    if (ec)
        return;
    {
        std::ofstream project(linuxSourceCorpus / "ZithProject.toml");
        project << "[project]\nname = \"soon-linux-memory-fixture\"\nversion = \"0.1.0\"\n\n"
                   "[paths]\ntest_dir = \"tests\"\n";
        CHECK(project.good(), "the Linux-only memory project manifest is written");
        if (!project.good())
            return;
    }
#endif
    fs::remove_all(linuxSourcePath, ec);
    CHECK(!ec, "the Linux-only memory test is excluded from the common corpus");
    if (ec)
        return;
    fs::remove_all(root / "soon" / "environment", ec);
    CHECK(!ec, "process fixtures are kept out of the test-function corpus");
    if (ec)
        return;

    const fs::path nativeOut = root / "soon-native.stdout";
    const fs::path nativeErr = root / "soon-native.stderr";
    const int nativeCode =
        runCorpus(root / "soon", nativeOut, nativeErr, /*virtualMachine=*/false);
    checkBackend(nativeOut, nativeErr, nativeCode, "native",
                 "string::construction::init_owns_and_terminates");
    CHECK(readFile(nativeOut).find("memory::chunks::acquire_success_returns_chunk") !=
              std::string::npos,
          "the native soon/ corpus includes the common memory tests");

#if defined(__linux__)
    const fs::path linuxOut = root / "linux-memory.stdout";
    const fs::path linuxErr = root / "linux-memory.stderr";
    const int linuxCode =
        runCorpus(linuxSourceCorpus, linuxOut, linuxErr, /*virtualMachine=*/false);
    checkBackend(linuxOut, linuxErr, linuxCode, "native Linux",
                 "linux_source::mapping_rounds_to_pages_is_writable_and_releases");
#endif

    const fs::path vmRoot = root / "vm-supported";
    fs::create_directories(vmRoot, ec);
    CHECK(!ec, "the VM-supported corpus directory is created");
    if (ec)
        return;
    fs::copy(root / "soon", vmRoot / "soon", fs::copy_options::recursive, ec);
    CHECK(!ec, "the VM-supported soon/ corpus is staged");
    if (ec)
        return;
    fs::remove_all(vmRoot / "soon" / "memory", ec);
    CHECK(!ec, "the native-only memory tests are excluded from VM v2");
    if (ec)
        return;
    fs::remove_all(vmRoot / "soon" / "collections", ec);
    CHECK(!ec, "allocator-backed collection tests are excluded from VM v2");
    if (ec)
        return;
    CHECK(!fs::exists(vmRoot / "soon" / "memory") &&
              !fs::exists(vmRoot / "soon" / "collections"),
          "the VM corpus contains only modules with a VM support contract");

    const fs::path vmOut = root / "soon-vm.stdout";
    const fs::path vmErr = root / "soon-vm.stderr";
    const int vmCode = runCorpus(vmRoot / "soon", vmOut, vmErr, /*virtualMachine=*/true);
    checkBackend(vmOut, vmErr, vmCode, "VM v2",
                 "string::construction::init_owns_and_terminates");

#ifndef _WIN32
    test_environment_process_context(root);
#else
    CHECK(true, "native POSIX environment process fixture is skipped on Windows");
#endif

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
    fs::remove_all(promoted_tests / "environment", ec);
    CHECK(!ec, "process fixtures are kept out of the promoted test-function corpus");
    if (ec)
        return;
    fs::remove(promoted_tests / "ZithProject.toml", ec);
    CHECK(!ec, "the nested corpus manifest is removed from the promotion fixture");
    if (ec)
        return;
    {
        std::ofstream project(promoted_root / "ZithProject.toml");
        project << "[project]\nname = \"soon-promotion-fixture\"\nversion = \"0.1.0\"\n\n"
                    "[paths]\ntest_dir = \"soon\"\n";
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

    fs::remove_all(promoted_tests / "memory" / "linux", ec);
    CHECK(!ec, "the Linux-only memory smoke test is excluded from promotion coverage");
    if (ec)
        return;

    const fs::path promotedNativeOut = root / "promoted-native.stdout";
    const fs::path promotedNativeErr = root / "promoted-native.stderr";
    const int promotedNativeCode =
        runCorpus(promoted_root, promotedNativeOut, promotedNativeErr, /*virtualMachine=*/false);
    checkBackend(promotedNativeOut, promotedNativeErr, promotedNativeCode,
                 "native after soon/string promotion",
                 "string::construction::init_owns_and_terminates");

    fs::remove_all(promoted_tests / "memory", ec);
    CHECK(!ec, "native-only memory tests are excluded from promoted VM v2");
    if (ec)
        return;
    fs::remove_all(promoted_tests / "collections", ec);
    CHECK(!ec, "allocator-backed collection tests are excluded from promoted VM v2");
    if (ec)
        return;
    CHECK(!fs::exists(promoted_tests / "memory") &&
              !fs::exists(promoted_tests / "collections"),
          "the promoted VM corpus contains only modules with a VM support contract");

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
