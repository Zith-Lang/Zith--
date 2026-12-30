#include "cli/options.hpp"
#include "interp/hir-interpreter.hpp"
#include "session/compilation-session.hpp"
#include "test-common.hpp"

#include <filesystem>
#include <fstream>
#include <iterator>
#include <string_view>

using namespace zith;

namespace {

namespace fs = std::filesystem;

void test_abi_exec_09_hello_world() {
    const fs::path root = fs::temp_directory_path() / "zith-abi-execution-tests";
    fs::remove_all(root);
    fs::create_directories(root);

    const fs::path source = root / "main.zithm";
    std::ofstream output(source, std::ios::binary | std::ios::trunc);
    output << "extern fn puts(msg: *char)\n"
              "\n"
              "fn add(a: i32, b: i32): i32 {\n"
              "    a + b\n"
              "}\n"
              "\n"
              "fn main(): i32 {\n"
              "    var sum: i32 = add(2, 3);\n"
              "    _ = puts(\"hello\");\n"
              "    sum\n"
              "}\n";
    output.close();

    memory::Arena arena;
    Options options(arena);
    options.targetStage = session::Stage::HirLowered;

    session::CompilationSession session(options, source.string());
    session.setBuffered(true);
    CHECK(session.runTo(session::Stage::HirLowered),
          "hello-world source lowers through the modern pipeline");

    interp::HirInterpreter interpreter(session.hirModule(), session.interner(), session.types());
    const auto result = interpreter.runMain();

    CHECK(result.status == interp::HirInterpStatus::Ok,
          "HIR interpreter runs the hello-world program");
    CHECK_EQ(result.output, std::string("hello\n"), "interpreter output matches the puts call");
    CHECK_EQ(result.exitCode, 5, "main returns the computed sum");
}

void test_abi_exec_10_control_flow() {
    // Regression: the interpreter must evaluate a `HirBranch` terminator and
    // the comparison binary ops, otherwise any `if` loops on the entry block.
    const fs::path root = fs::temp_directory_path() / "zith-abi-execution-flow";
    fs::remove_all(root);
    fs::create_directories(root);

    const fs::path source = root / "main.zithm";
    std::ofstream output(source, std::ios::binary | std::ios::trunc);
    output << "fn pick(v: i32): i32 {\n"
              "    if (v > 3) { return 7; }\n"
              "    return 1;\n"
              "}\n"
              "\n"
              "fn main(): i32 {\n"
              "    pick(5)\n"
              "}\n";
    output.close();

    memory::Arena arena;
    Options options(arena);
    options.targetStage = session::Stage::HirLowered;

    session::CompilationSession session(options, source.string());
    session.setBuffered(true);
    CHECK(session.runTo(session::Stage::HirLowered),
          "control-flow source lowers through the modern pipeline");

    interp::HirInterpreter interpreter(session.hirModule(), session.interner(), session.types());
    const auto result = interpreter.runMain();

    CHECK(result.status == interp::HirInterpStatus::Ok,
          "interpreter runs a program with an if and a comparison");
    CHECK_EQ(result.exitCode, 7, "the taken if branch drives the returned value");
}

void test_abi_exec_11_broadcast_initialization() {
    const fs::path root = fs::temp_directory_path() / "zith-abi-execution-broadcast";
    fs::remove_all(root);
    fs::create_directories(root);

    const fs::path source = root / "main.zithm";
    std::ofstream output(source, std::ios::binary | std::ios::trunc);
    output << "alias Pair = |first: i32, second: i32|;\n"
              "alias Count = i32;\n"
              "fn main(): i32 {\n"
              "    var [a, b, c]: i32 = 4;\n"
              "    let [x, y]: i32 = 7;\n"
              "    let packed = |3, 4|;\n"
              "    let [p, q] = packed;\n"
              "    let [r, s]: i32 = |8, 9|;\n"
              "    const [u, v]: i32 = 2;\n"
              "    let pair: Pair = |10, 11|;\n"
              "    let [m, n]: Pair = pair;\n"
              "    let [ca, cb]: Count = 5;\n"
              "    var [fa, fb, fc]: f64 = 0.0;\n"
              "    a += 1;\n"
              "    b += 2;\n"
              "    c += 3;\n"
              "    _ = fa;\n"
              "    _ = fb;\n"
              "    _ = fc;\n"
              "    return a * 100 + b * 10 + c + x + y + p * 10 + q + r * 10 + s + u + v + "
              "m * 10 + n + ca + cb;\n"
              "}\n";
    output.close();

    memory::Arena arena;
    Options options(arena);
    options.targetStage = session::Stage::HirLowered;

    session::CompilationSession session(options, source.string());
    session.setBuffered(true);
    CHECK(session.runTo(session::Stage::HirLowered),
          "broadcast and pack destructuring lower through the modern pipeline");

    interp::HirInterpreter interpreter(session.hirModule(), session.interner(), session.types());
    const auto result = interpreter.runMain();

    CHECK(result.status == interp::HirInterpStatus::Ok,
          "HIR interpreter runs a program with broadcast bindings");
    CHECK_EQ(result.exitCode, 829,
             "broadcasting preserves binding kinds and pack aliases destructure positionally");
}

// The HIR interpreter evaluates integer arithmetic in a signed int64 register
// model, so it must re-narrow every result to the operand's declared width and
// signedness, exactly as the native backend's LLVM-width ops do. Before the fix
// add/sub/mul never wrapped, unsigned div/rem and `>>` used signed semantics,
// and `<`/`>` compared signed, so every one of these probes diverged from the
// native run. Each check sets one bit of the returned value.
void test_abi_exec_12_integer_width_and_signedness() {
    const fs::path root = fs::temp_directory_path() / "zith-abi-execution-widths";
    fs::remove_all(root);
    fs::create_directories(root);

    const fs::path source = root / "main.zithm";
    std::ofstream output(source, std::ios::binary | std::ios::trunc);
    output << "fn main(): i32 {\n"
              "    var a: u64 = 18446744073709551615;\n"
              "    var b: u64 = 2;\n"
              "    var q: u64 = a / b;\n"
              "    var r: u64 = a % 10;\n"
              "    var s: u64 = a >> 60;\n"
              "    var c: u32 = 2147483648;\n"
              "    var big: bool = c > 2147483647;\n"
              "    var x: i32 = 2147483647;\n"
              "    var y: i32 = x + 1;\n"
              "    var wrapped: bool = y < 0;\n"
              "    var result: i32 = 0;\n"
              "    if (q == 9223372036854775807) { result = result + 1; }\n"
              "    if (r == 5) { result = result + 2; }\n"
              "    if (s == 15) { result = result + 4; }\n"
              "    if (big) { result = result + 8; }\n"
              "    if (wrapped) { result = result + 16; }\n"
              "    return result;\n"
              "}\n";
    output.close();

    memory::Arena arena;
    Options options(arena);
    options.targetStage = session::Stage::HirLowered;

    session::CompilationSession session(options, source.string());
    session.setBuffered(true);
    CHECK(session.runTo(session::Stage::HirLowered),
          "unsigned/narrow arithmetic source lowers through the modern pipeline");

    interp::HirInterpreter interpreter(session.hirModule(), session.interner(), session.types());
    const auto result = interpreter.runMain();

    CHECK(result.status == interp::HirInterpStatus::Ok,
          "the interpreter runs unsigned and narrow integer arithmetic");
    CHECK_EQ(result.exitCode, 31,
             "u64 div/rem/shift, u32 compare and i32 overflow all match native");
}

// A tagged optional (`?i32`, `?char`, optional struct fields) is a
// `{payload, tag}` aggregate, but the interpreter's `HirMakeSome`/`HirMakeNone`
// returned the bare payload / a scalar zero for every optional. `must x`,
// `x is null` and an optional field then read a scalar as if it were a struct
// ("expected a pointer value"). Only the niche optionals (`?*T`, `?dyn T`) may
// stay scalar. Cover `must`, `is null` on both states, an optional field, and an
// optional function return.
void test_abi_exec_13_optional_representation() {
    const fs::path root = fs::temp_directory_path() / "zith-abi-execution-optional";
    fs::remove_all(root);
    fs::create_directories(root);

    const fs::path source = root / "main.zithm";
    std::ofstream output(source, std::ios::binary | std::ios::trunc);
    output << "struct H { x: ?i32 }\n"
              "fn maybe(n: i32): ?i32 {\n"
              "    if (n > 0) { return n; }\n"
              "    return null;\n"
              "}\n"
              "fn main(): i32 {\n"
              "    var x: ?i32 = 7;\n"
              "    var result: i32 = must x;\n"
              "    if (x is null) { result = result + 1; }\n"
              "    var empty: ?i32 = null;\n"
              "    if (empty is null) { result = result + 2; }\n"
              "    var h = H { x: 9 };\n"
              "    result = result + must h.x;\n"
              "    if (maybe(5) is null) { result = result + 4; }\n"
              "    if (maybe(0) is null) { result = result + 8; }\n"
              "    return result;\n"
              "}\n";
    output.close();

    memory::Arena arena;
    Options options(arena);
    options.targetStage = session::Stage::HirLowered;

    session::CompilationSession session(options, source.string());
    session.setBuffered(true);
    CHECK(session.runTo(session::Stage::HirLowered),
          "optional source lowers through the modern pipeline");

    interp::HirInterpreter interpreter(session.hirModule(), session.interner(), session.types());
    const auto result = interpreter.runMain();

    CHECK(result.status == interp::HirInterpStatus::Ok,
          "the interpreter runs tagged optionals in a value, a field and a return");
    CHECK_EQ(result.exitCode, 26, "must, is null and optional fields all round-trip");
}

// Floating-point arithmetic and int<->float casts had no interpreter path:
// every float add/sub/mul/div and ordered comparison fell through to the
// integer branch and was rejected ("cannot evaluate binary expression"), and
// `HirCast` returned its operand unchanged so an `f64 -> i32` kept the float
// register. The native backend runs both. Cover each float op, an ordered
// comparison, a negative negation, and both cast directions.
void test_abi_exec_14_float_arithmetic_and_casts() {
    const fs::path root = fs::temp_directory_path() / "zith-abi-execution-float";
    fs::remove_all(root);
    fs::create_directories(root);

    const fs::path source = root / "main.zithm";
    std::ofstream output(source, std::ios::binary | std::ios::trunc);
    output << "fn main(): i32 {\n"
              "    var a: f64 = 3.5;\n"
              "    var b: f64 = 2.0;\n"
              "    var add: i32 = (a + b) as i32;\n"
              "    var sub: i32 = (a - b) as i32;\n"
              "    var mul: i32 = (a * b) as i32;\n"
              "    var div: i32 = (a / b) as i32;\n"
              "    var neg: i32 = (-a) as i32;\n"
              "    var wider: i32 = 0;\n"
              "    if (a > b) { wider = 1; }\n"
              "    var n: i32 = 9;\n"
              "    var f: f64 = n as f64;\n"
              "    var half: i32 = (f / 2.0) as i32;\n"
              "    return add * 100000 + sub * 10000 + mul * 1000 + div * 100 + neg + wider + "
              "half;\n"
              "}\n";
    output.close();

    memory::Arena arena;
    Options options(arena);
    options.targetStage = session::Stage::HirLowered;

    session::CompilationSession session(options, source.string());
    session.setBuffered(true);
    CHECK(session.runTo(session::Stage::HirLowered),
          "float source lowers through the modern pipeline");

    interp::HirInterpreter interpreter(session.hirModule(), session.interner(), session.types());
    const auto result = interpreter.runMain();

    CHECK(result.status == interp::HirInterpStatus::Ok,
          "the interpreter runs float arithmetic and casts");
    // add=5 sub=1 mul=7 div=1 neg=-3 wider=1 half=4 -> 500000 + 10000 + 7000 + 100 - 3 + 1 + 4
    CHECK_EQ(result.exitCode, 517102,
             "float add/sub/mul/div, negation, comparison and int/float casts match native");
}

// `==`/`!=` on aggregates (structs, arrays, tagged optionals) and on
// bool/char/enum scalars were rejected by the interpreter's integer-only
// binary path ("cannot evaluate binary expression ... kinds 4 and 4"), while
// the native backend compares them structurally. Cover each shape plus the
// `!=` inverse and the null-optional cases.
void test_abi_exec_15_structural_equality() {
    const fs::path root = fs::temp_directory_path() / "zith-abi-execution-equality";
    fs::remove_all(root);
    fs::create_directories(root);

    const fs::path source = root / "main.zithm";
    std::ofstream output(source, std::ios::binary | std::ios::trunc);
    output << "struct P { x: i32, y: i32 }\n"
              "enum Color { Red, Green, Blue }\n"
              "fn main(): i32 {\n"
              "    var result: i32 = 0;\n"
              "    var p1 = P { x: 1, y: 2 };\n"
              "    var p2 = P { x: 1, y: 2 };\n"
              "    var p3 = P { x: 1, y: 3 };\n"
              "    if (p1 != p2) { result = result + 1; }\n"
              "    if (p1 == p3) { result = result + 2; }\n"
              "    var a: ?i32 = 5;\n"
              "    var b: ?i32 = 5;\n"
              "    var c: ?i32 = null;\n"
              "    if (a != b) { result = result + 4; }\n"
              "    if (c == b) { result = result + 8; }\n"
              "    var arr1: [3]i32 = [1, 2, 3];\n"
              "    var arr2: [3]i32 = [1, 2, 3];\n"
              "    if (arr1 != arr2) { result = result + 16; }\n"
              "    var g: Color = Color.Green;\n"
              "    if (g != Color.Green) { result = result + 32; }\n"
              "    var ch: char = 'x';\n"
              "    if (ch != 'x') { result = result + 64; }\n"
              "    return result;\n"
              "}\n";
    output.close();

    memory::Arena arena;
    Options options(arena);
    options.targetStage = session::Stage::HirLowered;

    session::CompilationSession session(options, source.string());
    session.setBuffered(true);
    CHECK(session.runTo(session::Stage::HirLowered),
          "structural-equality source lowers through the modern pipeline");

    interp::HirInterpreter interpreter(session.hirModule(), session.interner(), session.types());
    const auto result = interpreter.runMain();

    CHECK(result.status == interp::HirInterpStatus::Ok,
          "the interpreter compares aggregates, optionals, enums and chars");
    CHECK_EQ(result.exitCode, 0,
             "every equality and inequality agrees with the native backend");
}

void test_abi_exec_16_for_in_slice_elements() {
    const fs::path root = fs::temp_directory_path() / "zith-abi-execution-forin-slice";
    fs::remove_all(root);
    fs::create_directories(root);

    const fs::path source = root / "main.zithm";
    std::ofstream output(source, std::ios::binary | std::ios::trunc);
    output << "struct P { a: i32, b: i32 }\n"
              "fn main(): i32 {\n"
              "    var s: []i32 = [1, 2, 3, 4, 5];\n"
              "    var total: i32 = 0;\n"
              "    for (v in s) { total = total + v; }\n"
              "    var ps: []P = [P { a: 1, b: 10 }, P { a: 2, b: 20 }];\n"
              "    for (p in ps) { total = total + p.a + p.b; }\n"
              "    return total;\n"
              "}\n";
    output.close();

    memory::Arena arena;
    Options options(arena);
    options.targetStage = session::Stage::HirLowered;

    session::CompilationSession session(options, source.string());
    session.setBuffered(true);
    CHECK(session.runTo(session::Stage::HirLowered),
          "for-in slice source lowers through the modern pipeline");

    interp::HirInterpreter interpreter(session.hirModule(), session.interner(), session.types());
    const auto result = interpreter.runMain();

    CHECK(result.status == interp::HirInterpStatus::Ok,
          "the interpreter binds the slice element, not the whole backing aggregate");
    CHECK_EQ(result.exitCode, 48,
             "for-in over scalar and struct slices agrees with the native backend");
}

void test_abi_exec_17_checked_slice_and_index() {
    const fs::path root = fs::temp_directory_path() / "zith-abi-execution-checked-slice";
    fs::remove_all(root);
    fs::create_directories(root);

    const fs::path source = root / "main.zithm";
    std::ofstream output(source, std::ios::binary | std::ios::trunc);
    output << "fn main(): i32 {\n"
              "    var s: []i32 = [1, 2, 3, 4, 5];\n"
              "    var sub: []i32 = must s[1..4];\n"
              "    var total: i32 = raw sub[0] + raw sub[2];\n"
              "    var o: ?i32 = s[2];\n"
              "    if (o is null) { return -1; }\n"
              "    return total + must o;\n"
              "}\n";
    output.close();

    memory::Arena arena;
    Options options(arena);
    options.targetStage = session::Stage::HirLowered;

    session::CompilationSession session(options, source.string());
    session.setBuffered(true);
    CHECK(session.runTo(session::Stage::HirLowered),
          "checked slice source lowers through the modern pipeline");

    interp::HirInterpreter interpreter(session.hirModule(), session.interner(), session.types());
    const auto result = interpreter.runMain();

    CHECK(result.status == interp::HirInterpStatus::Ok,
          "the interpreter reads a slice length and payload through the checked path");
    CHECK_EQ(result.exitCode, 9,
             "checked sub-slicing and indexing agree with the native backend");
}

void test_abi_exec_18_global_const() {
    const fs::path root = fs::temp_directory_path() / "zith-abi-execution-global-const";
    fs::remove_all(root);
    fs::create_directories(root);

    const fs::path source = root / "main.zithm";
    std::ofstream output(source, std::ios::binary | std::ios::trunc);
    output << "struct P { x: i32, y: i32 }\n"
              "const BASE: i32 = 7;\n"
              "const FLAG: bool = true;\n"
              "const ORIGIN: P = P { x: 3, y: 4 };\n"
              "const TABLE: [3]i32 = [1, 2, 3];\n"
              "fn main(): i32 {\n"
              "    var result: i32 = BASE;\n"
              "    if (FLAG) { result = result + 1; }\n"
              "    result = result + ORIGIN.x + ORIGIN.y;\n"
              "    for (v in TABLE) { result = result + v; }\n"
              "    return result;\n"
              "}\n";
    output.close();

    memory::Arena arena;
    Options options(arena);
    options.targetStage = session::Stage::HirLowered;

    session::CompilationSession session(options, source.string());
    session.setBuffered(true);
    CHECK(session.runTo(session::Stage::HirLowered),
          "global const source lowers through the modern pipeline");

    interp::HirInterpreter interpreter(session.hirModule(), session.interner(), session.types());
    const auto result = interpreter.runMain();

    CHECK(result.status == interp::HirInterpStatus::Ok,
          "the interpreter loads scalar, bool, struct and array global consts");
    CHECK_EQ(result.exitCode, 21,
             "global const reads agree with the native backend");
}

void test_abi_exec_19_runtime_panic() {
    const fs::path root = fs::temp_directory_path() / "zith-abi-execution-runtime-panic";
    fs::remove_all(root);
    fs::create_directories(root);

    const fs::path source = root / "main.zithm";
    std::ofstream output(source, std::ios::binary | std::ios::trunc);
    output << "fn main(): i32 {\n"
              "    var x: ?i32 = null;\n"
              "    return must x;\n"
              "}\n";
    output.close();

    memory::Arena arena;
    Options options(arena);
    options.targetStage = session::Stage::HirLowered;

    session::CompilationSession session(options, source.string());
    session.setBuffered(true);
    CHECK(session.runTo(session::Stage::HirLowered),
          "runtime-panic source lowers through the modern pipeline");

    interp::HirInterpreter interpreter(session.hirModule(), session.interner(), session.types());
    const auto result = interpreter.runMain();

    CHECK(result.status == interp::HirInterpStatus::Trap,
          "`must` on null is a runtime trap, not an unsupported terminator");
    CHECK_EQ(result.message, std::string("R10003: optional value is null"),
             "the interpreter reports the same trap text as the VM");
}

void test_abi_exec_20_range_for_in() {
    const fs::path root = fs::temp_directory_path() / "zith-abi-execution-range-for";
    fs::remove_all(root);
    fs::create_directories(root);

    const fs::path source = root / "main.zithm";
    std::ofstream output(source, std::ios::binary | std::ios::trunc);
    output << "fn main(): i32 {\n"
              "    var total: i32 = 0;\n"
              "    for (i in 0..4) { total = total + i; }\n"
              "    return total;\n"
              "}\n";
    output.close();

    memory::Arena arena;
    Options options(arena);
    options.targetStage = session::Stage::HirLowered;

    session::CompilationSession session(options, source.string());
    session.setBuffered(true);
    CHECK(session.runTo(session::Stage::HirLowered),
          "range for-in source lowers through the modern pipeline");

    interp::HirInterpreter interpreter(session.hirModule(), session.interner(), session.types());
    const auto result = interpreter.runMain();

    CHECK(result.status == interp::HirInterpStatus::Ok,
          "the interpreter runs a range for-in without reading past the type table");
    CHECK_EQ(result.exitCode, 10, "the inclusive range sum agrees with the native backend");
}

void test_abi_exec_21_defer() {
    const fs::path root = fs::temp_directory_path() / "zith-abi-execution-defer";
    fs::remove_all(root);
    fs::create_directories(root);

    const fs::path source = root / "main.zithm";
    std::ofstream output(source, std::ios::binary | std::ios::trunc);
    output << "fn main(): i32 {\n"
              "    var x: i32 = 0;\n"
              "    var y: i32 = 0;\n"
              "    defer { x = x + 1; y = y + 2; }\n"
              "    x = 10;\n"
              "    y = 20;\n"
              "    return x + y;\n"
              "}\n";
    output.close();

    memory::Arena arena;
    Options options(arena);
    options.targetStage = session::Stage::HirLowered;

    session::CompilationSession session(options, source.string());
    session.setBuffered(true);
    CHECK(session.runTo(session::Stage::HirLowered),
          "defer source lowers through the modern pipeline");

    interp::HirInterpreter interpreter(session.hirModule(), session.interner(), session.types());
    const auto result = interpreter.runMain();

    CHECK(result.status == interp::HirInterpStatus::Ok,
          "the interpreter runs a defer body for its side effects");
    CHECK_EQ(result.exitCode, 33, "deferred assignments agree with the native backend");
}

void test_abi_exec_02_cli_interpreted() {
#ifdef ZITHC_BINARY
    const fs::path root = fs::temp_directory_path() / "zith-abi-execution-cli";
    fs::remove_all(root);
    fs::create_directories(root);

    const fs::path source = root / "main.zithm";
    {
        std::ofstream output(source, std::ios::binary | std::ios::trunc);
        output << "extern fn puts(msg: *char)\n"
                  "fn main(): i32 {\n"
                  "    _ = puts(\"cli-interpreted\");\n"
                  "    9\n"
                  "}\n";
    }

    const fs::path stdoutPath = root / "stdout.txt";
    const fs::path stderrPath = root / "stderr.txt";
    const std::string command = std::string("\"") + ZITHC_BINARY + "\" --include \"" +
                                ZITH_STDLIB_DIR + "\" run --interpreted \"" + source.string() +
                                "\" > \"" + stdoutPath.string() + "\" 2> \"" + stderrPath.string() +
                                "\"";
    const int status = std::system(command.c_str());
    const int code   = (status & 0x7F) == 0 ? ((status >> 8) & 0xFF) : -1;

    CHECK_EQ(code, 9, "zithc run --interpreted exits with the main return value");
    std::ifstream stdoutFile(stdoutPath, std::ios::binary);
    std::string output((std::istreambuf_iterator<char>(stdoutFile)),
                       std::istreambuf_iterator<char>());
    CHECK_EQ(output, std::string("cli-interpreted\n"),
             "zithc --interpreted writes program output to stdout");
#else
    CHECK(true, "CLI interpreted test skipped without a zithc target");
#endif
}

void test_abi_execution() {
    test_abi_exec_09_hello_world();
    test_abi_exec_10_control_flow();
    test_abi_exec_11_broadcast_initialization();
    test_abi_exec_12_integer_width_and_signedness();
    test_abi_exec_13_optional_representation();
    test_abi_exec_14_float_arithmetic_and_casts();
    test_abi_exec_15_structural_equality();
    test_abi_exec_16_for_in_slice_elements();
    test_abi_exec_17_checked_slice_and_index();
    test_abi_exec_18_global_const();
    test_abi_exec_19_runtime_panic();
    test_abi_exec_20_range_for_in();
    test_abi_exec_21_defer();
    test_abi_exec_02_cli_interpreted();
}

} // namespace

TEST_MAIN(abi_execution)
