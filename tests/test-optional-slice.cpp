#include "cli/options.hpp"
#include "diagnostics/error-codes.hpp"
#include "session/compilation-session.hpp"
#include "test-common.hpp"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>
#include <vector>

using namespace zith;

namespace {

namespace fs = std::filesystem;

struct Workspace {
    fs::path root = fs::temp_directory_path() / "zith-optional-slice-tests";

    Workspace() {
        fs::remove_all(root);
        fs::create_directories(root);
    }

    ~Workspace() {
        fs::remove_all(root);
    }

    [[nodiscard]] std::string write(std::string_view contents) const {
        const auto destination = root / "main.zithm";
        std::ofstream output(destination, std::ios::binary | std::ios::trunc);
        output << contents;
        return destination.string();
    }
};

struct CheckResult {
    struct Error {
        uint32_t code = 0;
        size_t start  = 0;
        size_t end    = 0;
        std::string message;
    };

    bool ok = false;
    std::string messages;
    bool hasNullDeref = false;
    std::vector<Error> errors;
};

/// Runs the modern file-based pipeline up to type checking.
CheckResult check(std::string_view source) {
    Workspace workspace;
    const auto path = workspace.write(source);

    memory::Arena arena;
    Options options(arena);
    options.targetStage = session::Stage::TypeChecked;
    session::CompilationSession session(options, path);
    session.setBuffered(true);

    CheckResult result;
    result.ok = session.runTo(session::Stage::TypeChecked);
    for (const auto &diagnostic : session.diags().all()) {
        if (diagnostic.severity != diagnostics::Severity::Error)
            continue;
        result.messages += diagnostic.message;
        result.messages += "\n";
        result.errors.push_back(
            {diagnostic.code, diagnostic.primary.start, diagnostic.primary.end, diagnostic.message});
        if (diagnostic.code == diagnostics::err::NullDerefUnproven)
            result.hasNullDeref = true;
    }
    return result;
}

void expectAccepted(std::string_view source, const char *message) {
    const auto result = check(source);
    if (!result.ok)
        std::printf("    diagnostics: %s", result.messages.c_str());
    CHECK(result.ok, message);
}

void expectRejected(std::string_view source, std::string_view expected, const char *message) {
    const auto result = check(source);
    const bool failed = !result.ok && result.messages.find(expected) != std::string::npos;
    if (!failed)
        std::printf("    diagnostics: %s", result.messages.c_str());
    CHECK(failed, message);
}

void expectDiagnosticAt(std::string_view source, std::string_view literal, uint32_t code,
                        std::string_view expected_message, const char *message) {
    const auto result  = check(source);
    const size_t start = source.find(literal);
    const auto found   = std::find_if(
        result.errors.begin(), result.errors.end(), [&](const CheckResult::Error &error) {
            return error.code == code && error.start == start &&
                   error.end == start + literal.size() &&
                   error.message.find(expected_message) != std::string::npos;
        });
    if (found == result.errors.end())
        std::printf("    diagnostics: %s", result.messages.c_str());
    CHECK(found != result.errors.end(), message);
}

void expectNullDerefRejected(std::string_view source, std::string_view expected,
                             const char *message) {
    const auto result = check(source);
    const bool failed =
        result.hasNullDeref && !result.ok && result.messages.find(expected) != std::string::npos;
    if (!failed)
        std::printf("    diagnostics: %s", result.messages.c_str());
    CHECK(failed, message);
}

void test_optional_returns_and_bindings() {
    expectAccepted("fn f(): ?i32 { return 42; }\n", "a plain value coerces to an optional return");
    expectAccepted("fn f(): ?i32 { return null; }\n", "null is a valid optional return");
    expectAccepted("fn f(): i32 { let x: ?i32 = 42\n    return 1; }\n",
                   "a plain value coerces to an optional binding");
    expectAccepted("fn f(): i32 { let x: ?i32 = null\n    return 1; }\n",
                   "null initializes an optional binding");
    expectAccepted("fn f(): ?*i32 { return null; }\n", "null is a valid optional pointer return");
}

void test_null_requires_an_annotation() {
    expectRejected("fn f(): i32 { let x = null\n    return 1; }\n",
                   "null requires an optional type annotation",
                   "an unannotated null binding is rejected");
    expectRejected("fn f(): i32 { let x: i32 = null\n    return 1; }\n",
                   "cannot assign 'null' to a non-optional pointer; use '?*T'",
                   "null cannot initialize a non-optional binding");
}

void test_optional_propagation_operator() {
    expectAccepted("fn f(x: ?i32): ?i32 { return x?; }\n",
                   "'?' unwraps an optional inside an optional-returning function");
    expectRejected("fn f(x: ?i32): i32 { return x?; }\n",
                   "'?' operator used in a function that does not return an optional",
                   "'?' is rejected in a function that does not return an optional");
    expectRejected("fn f(x: bool): ?i32 { return x?; }\n",
                   "'?' operator requires an optional operand",
                   "'?' is rejected on a bool operand");
    expectRejected("fn f(x: i32): ?i32 { return x?; }\n",
                   "'?' operator requires an optional operand",
                   "'?' is rejected on an integer operand");
}

void test_optional_across_calls() {
    expectAccepted("fn g(x: ?i32): ?i32 { return x?; }\n"
                   "fn main(): ?i32 { return g(3); }\n",
                   "an integer argument coerces to an optional parameter");
}

void test_slice_and_array_indexing() {
    expectAccepted("fn f(s: []i32): i32 { return raw s[0]; }\n", "a slice can be indexed");
    expectAccepted("fn f(p: ?*i32): i32 { return raw p[0]; }\n",
                   "a raw index bypasses the nullable-pointer proof");
    expectAccepted("fn f(a: [4]i32): i32 { return raw a[2]; }\n",
                   "a fixed-size array can be indexed");
    expectAccepted("fn f(s: []i32): i32 { let t: []i32 = s\n    return raw t[1]; }\n",
                   "a slice can be bound to a slice-typed local");
    expectRejected("fn f(s: []i32): i32 { return s[true]; }\n", "array index must be an integer",
                   "a boolean index is rejected");
    expectRejected("fn f(x: i32): i32 { return x[0]; }\n", "type is not indexable",
                   "indexing a non-indexable type is rejected");
}

void test_range_boundaries_and_empty_ranges() {
    expectAccepted("fn f(upper: u64): void {\n"
                   "    for (i in 0..upper) { }\n"
                   "}\n",
                   "an unsuffixed lower range bound adapts to a typed upper bound");
    expectAccepted("fn f(): i32 {\n"
                   "    var total: i32 = 0;\n"
                   "    for (i in 5..5) { total = total + 1; }\n"
                   "    for (i in 5>..5) { total = total + 1; }\n"
                   "    for (i in 5..<5) { total = total + 1; }\n"
                   "    for (i in 5>..<5) { total = total + 1; }\n"
                   "    if (5 in 5..5) { return 1; }\n"
                   "    if (5 in 5>..5) { return 2; }\n"
                   "    if (5 in 5..<5) { return 3; }\n"
                   "    if (5 in 5>..<5) { return 4; }\n"
                   "    if (7 in 6>..<8) { return 5; }\n"
                   "    return total;\n"
                   "}\n",
                   "empty and open/closed range boundary semantics are accepted");
    expectRejected("fn f(): bool { return 3 in 1..<4.0; }\n",
                   "range bounds must have the same type", "mixed-type range bounds are rejected");
}

void test_contextual_range_bound_inference() {
    expectAccepted("fn f(lower: u64, upper: u64): void {\n"
                   "    for (i in 0..upper) { }\n"
                   "    for (i in 0..upper + 1) { }\n"
                   "    for (i in lower..3) { }\n"
                   "}\n",
                   "for-in infers unsuffixed bounds and parses arithmetic in the upper bound");
    expectAccepted("fn f(lower: u64, upper: u64, value: u64): bool {\n"
                   "    if (value in 0..upper) { return true; }\n"
                   "    if (value in 0..upper + 1) { return true; }\n"
                   "    return lower in lower..3;\n"
                   "}\n",
                   "membership ranges infer bounds and preserve upper-bound arithmetic");
    expectAccepted("fn f(upper: u64): bool {\n"
                   "    return 3 in 0u64..upper;\n"
                   "}\n",
                   "membership still adapts its value to the range bound type");
    expectAccepted("fn f(subject: u64, lower: u64, upper: u64): i32 {\n"
                   "    return when (subject) {\n"
                   "        (0..upper) and (subject > 0) 1,\n"
                   "        (0..upper + 1) 3,\n"
                   "        (lower..3) 2,\n"
                   "        (_) 0\n"
                   "    };\n"
                   "}\n",
                   "when range patterns and guarded islands infer from the other bound");
    expectAccepted("fn f(lower: f32): bool { return lower in lower..1.0; }\n",
                   "existing upper float-literal adaptation remains unchanged");
    expectRejected("fn f(subject: i32): i32 {\n"
                   "    return when (subject) { (0..3u64) 1, (_) 0 };\n"
                   "}\n",
                   "when range pattern must match the subject type",
                   "a when subject does not choose the range bound type");
    expectAccepted("fn take(value: i32): void { }\n"
                   "fn f(): void {\n"
                   "    for (i in 0..3) { take(i); }\n"
                   "}\n",
                   "two unsuffixed integer bounds retain the default i32 type");

    expectRejected("fn f(upper: u64): void {\n"
                   "    for (i in 0u32..upper) { }\n"
                   "}\n",
                   "range iterator bounds must have the same type",
                   "explicitly incompatible for-in bounds remain rejected");
    expectRejected("fn f(upper: u64): bool { return 0u32 in 0u32..upper; }\n",
                   "range bounds must have the same type",
                   "explicitly incompatible membership bounds remain rejected");
    expectRejected("fn f(subject: u32, upper: u64): i32 {\n"
                   "    return when (subject) { (0u32..upper) 1, (_) 0 };\n"
                   "}\n",
                   "range pattern bounds must have the same type",
                   "explicitly incompatible when bounds remain rejected");
    expectRejected("fn f(lower: i32, upper: u64): void {\n"
                   "    for (i in lower..upper) { }\n"
                   "}\n",
                   "range iterator bounds must have the same type",
                   "incompatible typed expressions remain rejected");

    expectAccepted("fn f(): void { for (i in 0u8..255) { } }\n",
                   "the largest u8 value is representable as a range bound");
    expectAccepted("fn f(): void { for (i in -128..127i8) { } }\n",
                   "the minimum i8 value is representable as a range bound");
    expectAccepted("fn f(): void { for (i in 0u64..18446744073709551615) { } }\n",
                   "u64 maximum is representable as an unsuffixed range bound");

    const std::string u8_overflow = "fn f(): void { for (i in 0u8..256) { } }\n";
    expectDiagnosticAt(u8_overflow, "256", diagnostics::err::TypeMismatch, "integer range bound",
                       "256 does not fit u8 and points at the literal");
    const std::string i8_positive_overflow = "fn f(): void { for (i in 0i8..128) { } }\n";
    expectDiagnosticAt(i8_positive_overflow, "128", diagnostics::err::TypeMismatch,
                       "integer range bound", "128 does not fit i8 and points at the literal");
    const std::string i8_negative_overflow = "fn f(): void { for (i in -129..0i8) { } }\n";
    expectDiagnosticAt(i8_negative_overflow, "-129", diagnostics::err::TypeMismatch,
                       "integer range bound", "-129 does not fit i8 and points at the literal");
    const std::string negative_unsigned = "fn f(): void { for (i in 0u64..-1) { } }\n";
    expectDiagnosticAt(negative_unsigned, "-1", diagnostics::err::TypeMismatch,
                       "integer range bound", "-1 does not fit u64 and points at the literal");
    const std::string over_64_bits = "fn f(): void { for (i in 0u64..18446744073709551616) { } }\n";
    expectDiagnosticAt(over_64_bits, "18446744073709551616", diagnostics::err::InvalidIntLiteral,
                      "does not fit in 64 bits",
                      "integer literals wider than 64 bits retain E0004");
}

// The lexer classifies any digit-led run as one literal token. A float suffix
// (`f`/`F`/`f32`/`f64`) and an exponent (`3.14e2`, `1.5e-3`) are valid; a stray
// suffix such as `1.5x` is malformed and must be reported rather than typed as
// `error` (which used to drop the value silently in codegen).
void test_numeric_literal_suffixes_and_exponents() {
    expectAccepted("fn f(): f32 { return 1.5f; }\n", "an f-suffixed float literal is accepted");
    expectAccepted("fn f(): f32 { return 2.0F; }\n", "an F-suffixed float literal is accepted");
    expectAccepted("fn f(): f32 { return 5f; }\n", "a whole-number f-suffixed literal is accepted");
    expectAccepted("fn f(): f64 { return 3.14e2; }\n", "an exponent float literal is accepted");
    expectAccepted("fn f(): f64 { return 1.5e-3; }\n",
                   "a signed exponent float literal is accepted");
    expectAccepted("fn f(): f32 { return 1.0f32; }\n", "an explicit f32 suffix is accepted");
    expectDiagnosticAt("fn f(): i32 { let x = 1.5x; return 0; }\n", "1.5x",
                       diagnostics::err::InvalidNumericLiteral, "malformed numeric literal",
                       "a stray numeric suffix reports the malformed literal");
    expectDiagnosticAt("fn f(): i32 { let x = 1.5.5; return 0; }\n", "1.5.5",
                       diagnostics::err::InvalidNumericLiteral, "malformed numeric literal",
                       "a second dot reports the malformed literal");
    expectDiagnosticAt("fn f(): i32 { let x = 0x; return 0; }\n", "0x",
                       diagnostics::err::InvalidNumericLiteral, "malformed numeric literal",
                       "a bare radix prefix reports the malformed literal");
}

void test_nullable_pointer_narrowing() {
    expectAccepted("struct S { value: i32 }\n"
                   "fn deref(p: ?*i32): i32 {\n"
                   "    if (p is null) { return 0; } else { return *p; }\n"
                   "}\n",
                   "an optional pointer can be dereferenced in the else branch of 'is null'");
    expectAccepted("fn early_return(p: ?*i32): i32 {\n"
                   "    if (p is null) { return 0; }\n"
                   "    return *p;\n"
                   "}\n",
                   "an early-return 'is null' check keeps the pointer proven");
    expectAccepted("fn deref(p: ?*i32): i32 {\n"
                   "    if not (p is null) { return *p; }\n"
                   "    return 0;\n"
                   "}\n",
                   "an optional pointer can be dereferenced after 'not (is null)'");
    expectAccepted("struct S { value: i32 }\n"
                   "fn arrow(p: ?*S): i32 {\n"
                   "    if not (p is null) { return p->value; }\n"
                   "    return 0;\n"
                   "}\n",
                   "an optional pointer can be traversed after 'not (is null)'");
    expectAccepted("fn index(p: ?*i32): i32 {\n"
                   "    if not (p is null) { return p[0]; }\n"
                   "    return 0;\n"
                   "}\n",
                   "an optional pointer can be indexed after 'not (is null)'");
    expectAccepted("fn read(p: *i32): i32 { return *p; }\n"
                   "fn call(p: ?*i32): i32 {\n"
                   "    if not (p is null) { return read(p); }\n"
                   "    return 0;\n"
                   "}\n",
                   "a proven optional pointer coerces to a non-null pointer parameter");
    expectAccepted("fn aggregate(x: ?[2]i32): i32 {\n"
                   "    if (x is null) { return 0; } else { return raw x[0]; }\n"
                   "}\n",
                   "aggregate optional payloads keep narrowing after 'is null'");
    expectAccepted("trait Counter { fn get(self): i32; }\n"
                   "struct Cell { v: i32 }\n"
                   "implement Cell as Counter { fn get(self): i32 { return self.v; } }\n"
                   "fn early(c: ?dyn Counter): i32 {\n"
                   "    if (c is null) { return 0; }\n"
                   "    return c.get();\n"
                   "}\n",
                   "a narrowed ?dyn receiver dispatches after an early-return 'is null'");
    expectAccepted("trait Counter { fn get(self): i32; }\n"
                   "struct Cell { v: i32 }\n"
                   "implement Cell as Counter { fn get(self): i32 { return self.v; } }\n"
                   "fn via_else(c: ?dyn Counter): i32 {\n"
                   "    if (c is null) { return 0; } else { return c.get(); }\n"
                   "}\n",
                   "a narrowed ?dyn receiver dispatches in the else branch of 'is null'");

    expectNullDerefRejected("fn f(p: ?*i32): i32 { return *p; }\n",
                            "cannot dereference a possibly-null pointer",
                            "an unproven optional pointer dereference is rejected");
    expectNullDerefRejected("struct S { value: i32 }\n"
                            "fn f(p: ?*S): i32 { return p->value; }\n",
                            "cannot traverse a possibly-null pointer",
                            "an unproven optional pointer arrow access is rejected");
    expectNullDerefRejected("fn f(p: ?*i32): i32 { return p[0]; }\n",
                            "cannot index a possibly-null pointer",
                            "an unproven optional pointer index is rejected");
    expectNullDerefRejected("fn read(p: *i32): i32 { return *p; }\n"
                            "fn f(p: ?*i32): i32 { return read(p); }\n",
                            "cannot pass a possibly-null pointer",
                            "an unproven optional pointer coercion is rejected");
}

} // namespace

static void test_optional_slice() {
    test_optional_returns_and_bindings();
    test_null_requires_an_annotation();
    test_optional_propagation_operator();
    test_optional_across_calls();
    test_slice_and_array_indexing();
    test_range_boundaries_and_empty_ranges();
    test_contextual_range_bound_inference();
    test_numeric_literal_suffixes_and_exponents();
    test_nullable_pointer_narrowing();
}

TEST_MAIN(optional_slice)
