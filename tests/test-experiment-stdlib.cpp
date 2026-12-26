// Runs every experimental standard-library behavior test through the real CLI.
#include "test-common.hpp"

#include <charconv>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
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

std::string readFile(const fs::path &path) {
    std::ifstream input(path, std::ios::binary);
    return {std::istreambuf_iterator<char>{input}, std::istreambuf_iterator<char>{}};
}

int summaryValue(std::string_view output, std::string_view marker) {
    const std::size_t markerPosition = output.find(marker);
    if (markerPosition == std::string_view::npos)
        return -1;

    std::size_t begin = markerPosition;
    while (begin > 0 && output[begin - 1] >= '0' && output[begin - 1] <= '9')
        --begin;
    if (begin == markerPosition)
        return -1;
    int value = 0;
    const auto result =
        std::from_chars(output.data() + begin, output.data() + markerPosition, value);
    if (result.ec != std::errc{} || result.ptr != output.data() + markerPosition)
        return -1;
    return value;
}

int runCorpus(const fs::path &workRoot) {
    const fs::path stdoutPath = workRoot / "corpus.stdout";
    const fs::path stderrPath = workRoot / "corpus.stderr";
#ifndef _WIN32
    const std::vector<std::string> arguments{ZITHC_BINARY, "--include", ZITH_STDLIB_DIR,
                                             "--no-cache", "test",      workRoot.string()};
    std::vector<char *> argv;
    argv.reserve(arguments.size() + 1U);
    for (const auto &argument : arguments)
        argv.push_back(const_cast<char *>(argument.c_str()));
    argv.push_back(nullptr);

    const pid_t child = fork();
    if (child < 0)
        return -1;
    if (child == 0) {
        const int out = open(stdoutPath.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0600);
        const int err = open(stderrPath.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0600);
        if (out < 0 || err < 0 || dup2(out, STDOUT_FILENO) < 0 || dup2(err, STDERR_FILENO) < 0)
            _exit(126);
        close(out);
        close(err);
        execv(ZITHC_BINARY, argv.data());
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
#else
    const std::string command = std::string("\"") + ZITHC_BINARY + "\" --include \"" +
                                ZITH_STDLIB_DIR + "\" --no-cache test \"" + workRoot.string() +
                                "\" > \"" + stdoutPath.string() + "\" 2> \"" + stderrPath.string() +
                                "\"";
    const int status          = std::system(command.c_str());
    return status;
#endif
}

void testExperimentStdlib() {
#ifndef ZITHC_BINARY
    CHECK(true, "experimental stdlib corpus is not built without the CLI target");
#else
    const auto timestamp = std::chrono::steady_clock::now().time_since_epoch().count();
    const fs::path workRoot =
        fs::temp_directory_path() / ("zith-experiment-corpus-" + std::to_string(timestamp));
    const fs::path stagedTests = workRoot / "tests" / "experiment";
    std::error_code error;
    fs::create_directories(stagedTests.parent_path(), error);
    CHECK(!error, "experimental stdlib corpus scratch directory is created");
    if (error)
        return;

    {
        std::ofstream project(workRoot / "ZithProject.toml");
        project << "[project]\nname = \"experiment-stdlib-corpus\"\nversion = \"0.1.0\"\n\n"
                   "[paths]\ntest_dir = \"tests\"\n";
        CHECK(project.good(), "experimental corpus project manifest is written");
        if (!project.good()) {
            fs::remove_all(workRoot, error);
            return;
        }
    }

    fs::copy(fs::path(ZITH_EXPERIMENT_CORPUS_DIR), stagedTests, fs::copy_options::recursive, error);
    CHECK(!error, "experimental stdlib corpus is staged outside the checkout");
    if (error) {
        fs::remove_all(workRoot, error);
        return;
    }

    const int exitCode            = runCorpus(workRoot);
    const fs::path stdoutPath     = workRoot / "corpus.stdout";
    const fs::path stderrPath     = workRoot / "corpus.stderr";
    const std::string output      = readFile(stdoutPath);
    const std::string diagnostics = readFile(stderrPath);
    CHECK_EQ(exitCode, 0, "the experimental stdlib corpus passes through zithc test");
    if (exitCode != 0)
        std::cerr << "    stdout:\n" << output << "\n    stderr:\n" << diagnostics << "\n";

    const int passed = summaryValue(output, " passed;");
    const int failed = summaryValue(output, " failed;");
    const int total  = summaryValue(output, " total");
    CHECK(passed > 0, "the experimental stdlib corpus reports passing tests");
    CHECK_EQ(failed, 0, "the experimental stdlib corpus reports zero failures");
    CHECK_EQ(passed, total, "every discovered experimental stdlib test passes");
    CHECK(output.find("experiment::bytes::byteEqualityChecksLengthAndContent") != std::string::npos,
          "the byte utility tests are included");
    CHECK(output.find("experiment::math-scalar::absI32RejectsMinimumValue") != std::string::npos,
          "the scalar math tests are included");

    fs::remove_all(workRoot, error);
    CHECK(!error, "experimental stdlib corpus scratch directory is removed");
#endif
}

} // namespace

int main() {
    std::printf("experiment stdlib tests\n=====================\n\n");
    g_test_passed = 0;
    g_test_failed = 0;
    testExperimentStdlib();
    std::printf("\nResults: %d passed, %d failed\n", g_test_passed, g_test_failed);
    return g_test_failed > 0 ? 1 : 0;
}
