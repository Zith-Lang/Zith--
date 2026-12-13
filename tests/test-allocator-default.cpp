// Default-allocator convenience overloads (ADR 0067).
//
// The std io free functions `print`, `println`, `format`, `input()` and
// `input(msg, ...)` each gained an allocator-less overload that delegates to the
// explicit form with `HeapAllocator {}`. This suite proves, deterministically
// and by observable behavior only, that:
//
//   1. each allocator-less overload runs and returns the expected status/output,
//      so the default really is a working `HeapAllocator {}`; and
//   2. the allocator-less call is behaviorally identical to the explicit
//      `HeapAllocator {}` call (same stdout, same exit status).
//
// Each case is compiled and executed twice through the real `zithc` CLI: once
// with the convenience overload and once with the explicit allocator form. The
// two runs are compared. Resource-owning containers (FormatBuffer, InputLine,
// HashMap, DynArray) deliberately keep the explicit allocator, so no overload is
// asserted for them.
//
// Target limitations:
//   - The suite drives the native `zithc run` path, so it is registered only
//     when a `zithc` target and LLVM codegen exist; on a WASM build it is not
//     compiled and reports a skip (exit 77).
//   - Parity here is native-only. The VM v2 / WASM parity slice
//     (test-stdlib-parity) keeps console and `dyn Allocator` cases on its
//     allow-list, because console output and `dyn Allocator` layout depend on
//     external FFI; this suite therefore asserts nothing about those backends.
//   - Stdin-driven cases feed a file through the shell redirection, so they do
//     not depend on a terminal; the prompt text is asserted only on stdout.
#include "test-common.hpp"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>

#if defined(ZITHC_BINARY)

namespace {

namespace fs = std::filesystem;

std::string readFile(const fs::path &path) {
    std::ifstream in(path, std::ios::binary);
    return std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
}

/// Runs one program through `zithc run`, optionally feeding stdin, and reports
/// the process exit code plus the program's stdout.
struct Runner {
    fs::path root = fs::temp_directory_path() / "zith-allocator-default-tests";

    Runner() {
        std::error_code ec;
        fs::remove_all(root, ec);
        fs::create_directories(root, ec);
    }

    ~Runner() {
        std::error_code ec;
        fs::remove_all(root, ec);
    }

    int run(const std::string &name, const std::string &source, bool hasStdin,
            const std::string &stdinText, std::string *capturedStdout) const {
        std::error_code ec;
        fs::create_directories(root, ec);
        const fs::path sourcePath = root / (name + ".zithm");
        {
            std::ofstream out(sourcePath, std::ios::binary | std::ios::trunc);
            out << source;
        }

        const fs::path stdoutPath = root / (name + ".stdout");
        std::string command = std::string("cd \"") + root.string() + "\" && \"" + ZITHC_BINARY +
                              "\" --include \"" + ZITH_STDLIB_DIR + "\" run \"" + sourcePath.string() +
                              "\" > \"" + stdoutPath.string() + "\"";
        if (hasStdin) {
            const fs::path stdinPath = root / (name + ".stdin");
            std::ofstream in(stdinPath, std::ios::binary | std::ios::trunc);
            in << stdinText;
            in.close();
            command += " < \"" + stdinPath.string() + "\"";
        }

        const int status = std::system(command.c_str());
        if (capturedStdout != nullptr)
            *capturedStdout = readFile(stdoutPath);
        if (status < 0 || (status & 0x7F) != 0)
            return -1;
        return (status >> 8) & 0xFF;
    }
};

/// Compiles and runs both forms, then checks the default form's behavior and
/// its parity with the explicit `HeapAllocator {}` form.
void expectParity(Runner &runner, const std::string &name, const std::string &defaultSource,
                  const std::string &explicitSource, bool hasStdin, const std::string &stdinText,
                  int expectedExit, const std::string *expectedStdout) {
    std::string defaultOut;
    std::string explicitOut;
    const int defaultExit =
        runner.run(name + "-default", defaultSource, hasStdin, stdinText, &defaultOut);
    const int explicitExit =
        runner.run(name + "-explicit", explicitSource, hasStdin, stdinText, &explicitOut);

    const std::string defaultLabel =
        name + ": allocator-less overload runs and returns the expected status";
    const std::string explicitLabel =
        name + ": explicit HeapAllocator form runs and returns the expected status";
    const std::string parityExitLabel =
        name + ": allocator-less and explicit forms agree on the exit status";
    const std::string parityOutLabel =
        name + ": allocator-less and explicit forms produce identical stdout";

    CHECK_EQ(defaultExit, expectedExit, defaultLabel.c_str());
    CHECK_EQ(explicitExit, expectedExit, explicitLabel.c_str());
    CHECK_EQ(defaultExit, explicitExit, parityExitLabel.c_str());
    CHECK_EQ(defaultOut, explicitOut, parityOutLabel.c_str());
    if (expectedStdout != nullptr) {
        const std::string stdoutLabel =
            name + ": allocator-less overload produces the expected output";
        CHECK_EQ(defaultOut, *expectedStdout, stdoutLabel.c_str());
    }
}

// ── print / println (std/io/console) ──────────────────────────────

void test_println_default_allocator() {
    Runner runner;
    const std::string expected = "default allocator\n";
    expectParity(runner, "println-literal",
                 "from std/io/console\n"
                 "fn main(): i32 {\n"
                 "    _ = println(\"default allocator\");\n"
                 "    return 0;\n"
                 "}\n",
                 "from std/io/console\n"
                 "from soon/memory\n"
                 "fn main(): i32 {\n"
                 "    let heap = HeapAllocator {};\n"
                 "    _ = println(heap, \"default allocator\");\n"
                 "    return 0;\n"
                 "}\n",
                 false, "", 0, &expected);
}

void test_print_default_allocator() {
    Runner runner;
    const std::string expected = "ab";
    expectParity(runner, "print-no-newline",
                 "from std/io/console\n"
                 "fn main(): i32 {\n"
                 "    print(\"a\");\n"
                 "    print(\"b\");\n"
                 "    return 0;\n"
                 "}\n",
                 "from std/io/console\n"
                 "from soon/memory\n"
                 "fn main(): i32 {\n"
                 "    let heap = HeapAllocator {};\n"
                 "    print(heap, \"a\");\n"
                 "    print(heap, \"b\");\n"
                 "    return 0;\n"
                 "}\n",
                 false, "", 0, &expected);
}

void test_println_format_argument_default_allocator() {
    Runner runner;
    const std::string expected = "bucket=73\n";
    expectParity(runner, "println-format-int",
                 "from std/io/console\n"
                 "fn main(): i32 {\n"
                 "    _ = println(\"bucket=#\", 73);\n"
                 "    return 0;\n"
                 "}\n",
                 "from std/io/console\n"
                 "from soon/memory\n"
                 "fn main(): i32 {\n"
                 "    let heap = HeapAllocator {};\n"
                 "    _ = println(heap, \"bucket=#\", 73);\n"
                 "    return 0;\n"
                 "}\n",
                 false, "", 0, &expected);
}

void test_println_i64_u64_boundaries() {
    Runner runner;
    const std::string expected = "i64 min=-9223372036854775808 max=9223372036854775807 neg=-42; "
                                 "u64 zero=0 max=18446744073709551615\n";
    expectParity(runner, "println-i64-u64-boundaries",
                 "from std/io/console\n"
                 "fn main(): i32 {\n"
                 "    let min: i64 = -9223372036854775807i64 - 1i64;\n"
                 "    let max: i64 = 9223372036854775807i64;\n"
                 "    let neg: i64 = -42i64;\n"
                 "    let zero: u64 = 0u64;\n"
                 "    let umax: u64 = 18446744073709551615u64;\n"
                 "    _ = println(\"i64 min=# max=# neg=#; u64 zero=# max=#\", "
                 "min, max, neg, zero, umax);\n"
                 "    return 0;\n"
                 "}\n",
                 "from std/io/console\n"
                 "from soon/memory\n"
                 "fn main(): i32 {\n"
                 "    let heap = HeapAllocator {};\n"
                 "    let min: i64 = -9223372036854775807i64 - 1i64;\n"
                 "    let max: i64 = 9223372036854775807i64;\n"
                 "    let neg: i64 = -42i64;\n"
                 "    let zero: u64 = 0u64;\n"
                 "    let umax: u64 = 18446744073709551615u64;\n"
                 "    _ = println(heap, \"i64 min=# max=# neg=#; u64 zero=# max=#\", "
                 "min, max, neg, zero, umax);\n"
                 "    return 0;\n"
                 "}\n",
                 false, "", 0, &expected);
}

// ── format (std/io/format) ────────────────────────────────────────

void test_format_default_allocator() {
    Runner runner;
    // The program encodes the owned FormatResult: status * 100 + text length.
    // IoError.Ok is 0, so the exit status is the formatted length ("n=7" -> 3).
    expectParity(runner, "format-owned-result",
                 "from std/io/format\n"
                 "fn main(): i32 {\n"
                 "    var result = format(\"n=#\", 7);\n"
                 "    let status = result.error();\n"
                 "    var text = result.text();\n"
                 "    let n = @lengthOf(text);\n"
                 "    result.destroy();\n"
                 "    return (status as i32) * 100 + (n as i32);\n"
                 "}\n",
                 "from std/io/format\n"
                 "from soon/memory\n"
                 "fn main(): i32 {\n"
                 "    let heap = HeapAllocator {};\n"
                 "    var result = format(heap, \"n=#\", 7);\n"
                 "    let status = result.error();\n"
                 "    var text = result.text();\n"
                 "    let n = @lengthOf(text);\n"
                 "    result.destroy();\n"
                 "    return (status as i32) * 100 + (n as i32);\n"
                 "}\n",
                 false, "", 3, nullptr);
}

// ── input (std/io/console) ────────────────────────────────────────

void test_input_default_allocator() {
    Runner runner;
    // A parsed integer is returned as the exit status, so the default overload
    // is proven to read stdin and produce a usable owned InputLine.
    expectParity(runner, "input-plain",
                 "from std/io/console\n"
                 "fn main(): i32 {\n"
                 "    var line = input();\n"
                 "    let n = line.parse<i32>();\n"
                 "    _ = line.destroy();\n"
                 "    if (n is null) { return 7; }\n"
                 "    return raw n;\n"
                 "}\n",
                 "from std/io/console\n"
                 "from soon/memory\n"
                 "fn main(): i32 {\n"
                 "    let heap = HeapAllocator {};\n"
                 "    var line = input(heap);\n"
                 "    let n = line.parse<i32>();\n"
                 "    _ = line.destroy();\n"
                 "    if (n is null) { return 7; }\n"
                 "    return raw n;\n"
                 "}\n",
                 true, "42\n", 42, nullptr);
}

void test_input_default_allocator_eof() {
    Runner runner;
    // At EOF the line is not ok and parse<i32> yields null, so both forms must
    // return the sentinel 7 rather than trap on an unbacked buffer.
    expectParity(runner, "input-eof",
                 "from std/io/console\n"
                 "fn main(): i32 {\n"
                 "    var line = input();\n"
                 "    let n = line.parse<i32>();\n"
                 "    _ = line.destroy();\n"
                 "    if (n is null) { return 7; }\n"
                 "    return raw n;\n"
                 "}\n",
                 "from std/io/console\n"
                 "from soon/memory\n"
                 "fn main(): i32 {\n"
                 "    let heap = HeapAllocator {};\n"
                 "    var line = input(heap);\n"
                 "    let n = line.parse<i32>();\n"
                 "    _ = line.destroy();\n"
                 "    if (n is null) { return 7; }\n"
                 "    return raw n;\n"
                 "}\n",
                 true, "", 7, nullptr);
}

void test_input_prompt_default_allocator() {
    Runner runner;
    // The prompt overload returns an owned InputResult; the prompt text goes to
    // stdout and the parsed value becomes the exit status.
    const std::string expected = "Name: ";
    expectParity(runner, "input-prompt",
                 "from std/io/console\n"
                 "from std/io/format\n"
                 "fn main(): i32 {\n"
                 "    var result = input(\"Name: \");\n"
                 "    let status = result.status();\n"
                 "    var line = result.line();\n"
                 "    let n = line.parse<i32>();\n"
                 "    _ = result.destroy();\n"
                 "    if (status != IoError.Ok) { return 3; }\n"
                 "    if (n is null) { return 7; }\n"
                 "    return raw n;\n"
                 "}\n",
                 "from std/io/console\n"
                 "from std/io/format\n"
                 "from soon/memory\n"
                 "fn main(): i32 {\n"
                 "    let heap = HeapAllocator {};\n"
                 "    var result = input(heap, \"Name: \");\n"
                 "    let status = result.status();\n"
                 "    var line = result.line();\n"
                 "    let n = line.parse<i32>();\n"
                 "    _ = result.destroy();\n"
                 "    if (status != IoError.Ok) { return 3; }\n"
                 "    if (n is null) { return 7; }\n"
                 "    return raw n;\n"
                 "}\n",
                 true, "42\n", 42, &expected);
}

// ── heap growth on the default path ───────────────────────────────

void test_default_overloads_force_heap_growth() {
    Runner runner;

    // A payload far larger than the initial buffer capacity only succeeds if the
    // default path really allocates on the heap and grows, rather than writing
    // through a fixed-size buffer.
    const std::string payload(600, 'L');
    const std::string expected = payload + "\n";
    const std::string defaultPrintln = "from std/io/console\n"
                                       "fn main(): i32 {\n"
                                       "    _ = println(\"" +
                                       payload +
                                       "\");\n"
                                       "    return 0;\n"
                                       "}\n";
    const std::string explicitPrintln = "from std/io/console\n"
                                        "from soon/memory\n"
                                        "fn main(): i32 {\n"
                                        "    let heap = HeapAllocator {};\n"
                                        "    _ = println(heap, \"" +
                                        payload +
                                        "\");\n"
                                        "    return 0;\n"
                                        "}\n";
    expectParity(runner, "println-large-payload", defaultPrintln, explicitPrintln, false, "", 0,
                 &expected);

    // A long input line grows the InputLine buffer through reallocate; the
    // program returns length - 400, so both forms must report 0.
    const std::string line(400, 'a');
    const std::string defaultInput = "from std/io/console\n"
                                     "fn main(): i32 {\n"
                                     "    var line = input();\n"
                                     "    let n = @lengthOf(line.text());\n"
                                     "    _ = line.destroy();\n"
                                     "    return (n as i32) - 400;\n"
                                     "}\n";
    const std::string explicitInput = "from std/io/console\n"
                                      "from soon/memory\n"
                                      "fn main(): i32 {\n"
                                      "    let heap = HeapAllocator {};\n"
                                      "    var line = input(heap);\n"
                                      "    let n = @lengthOf(line.text());\n"
                                      "    _ = line.destroy();\n"
                                      "    return (n as i32) - 400;\n"
                                      "}\n";
    expectParity(runner, "input-large-line", defaultInput, explicitInput, true, line + "\n", 0,
                 nullptr);
}

// ── overload resolution ───────────────────────────────────────────

void test_both_overloads_resolve() {
    Runner runner;
    // Both the allocator-less and the explicit overload must coexist and resolve
    // by arity within one translation unit.
    const std::string source = "from std/io/console\n"
                               "from soon/memory\n"
                               "fn main(): i32 {\n"
                               "    let heap = HeapAllocator {};\n"
                               "    _ = println(\"default\");\n"
                               "    _ = println(heap, \"explicit\");\n"
                               "    return 0;\n"
                               "}\n";
    std::string out;
    const int exit = runner.run("both-overloads", source, false, "", &out);
    CHECK_EQ(exit, 0, "allocator-less and explicit println overloads resolve together");
    CHECK_EQ(out, std::string("default\nexplicit\n"),
             "the resolved overloads write both lines to stdout");
}

void test_allocator_default() {
    test_println_default_allocator();
    test_print_default_allocator();
    test_println_format_argument_default_allocator();
    test_println_i64_u64_boundaries();
    test_format_default_allocator();
    test_input_default_allocator();
    test_input_default_allocator_eof();
    test_input_prompt_default_allocator();
    test_default_overloads_force_heap_growth();
    test_both_overloads_resolve();
}

} // namespace

TEST_MAIN(allocator_default)

#else

int main() {
    std::printf("test-allocator-default skipped: needs a zithc target\n");
    return 77;
}

#endif
