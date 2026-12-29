// Regression tests for the blanket `implement []T` / `implement ?T` owner rule
// (docs/deltas/generic-owner-type-resolution.md, commit 7e9f0d4f).
//
// The contract under test: inside an `implement` owner, `T` is a module-scoped
// type name, exactly like any other type reference in the module. It resolves
// when declared locally or imported visible, and it is rejected with `E2001`
// when it is not visible. There is no implicit cross-module search for `T` and
// no blanket matching of every type. Two unqualified imports that both export
// `T` refuse with `E2002` (duplicate binding in scope) rather than picking one.
//
// These tests pin the *observed* behaviour so it cannot regress; they do not
// change the contract or genericize owners.

#include "cli/options.hpp"
#include "diagnostics/error-codes.hpp"
#include "interp/hir-interpreter.hpp"
#include "session/compilation-session.hpp"
#include "session/frontend-context.hpp"
#include "test-common.hpp"

#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

using namespace zith;

namespace {

namespace fs = std::filesystem;

// A small workspace that writes `main.zithm` plus any helper modules, then runs
// the modern pipeline. `check()` stops at type checking to read diagnostics;
// `run()` lowers to HIR and interprets `main` so a positive case proves the
// owner really executes, not just type-checks.
struct BlanketOwnerRunner {
    memory::Arena arena;
    Options opts;
    fs::path root;

    explicit BlanketOwnerRunner(std::string_view label)
        : opts(arena),
          root(fs::temp_directory_path() / ("zith-blanket-owner-" + std::string(label))) {
        fs::remove_all(root);
        fs::create_directories(root);
    }

    ~BlanketOwnerRunner() {
        fs::remove_all(root);
    }

    void write(std::string_view name, std::string_view text) const {
        const auto path = root / name;
        fs::create_directories(path.parent_path());
        std::ofstream file(path, std::ios::binary | std::ios::trunc);
        file << text;
        file.close();
    }

    struct Result {
        bool ok         = false;
        int exitCode    = 0;
        bool ran        = false;

        struct Diag {
            diagnostics::ErrCode code{};
            std::string message;
        };
        std::vector<Diag> diags;

        [[nodiscard]] bool hasErrorCode(diagnostics::ErrCode code) const {
            for (const auto &diag : diags) {
                if (diag.code == code)
                    return true;
            }
            return false;
        }

        [[nodiscard]] bool hasMessage(std::string_view needle) const {
            for (const auto &diag : diags) {
                if (diag.message.find(needle) != std::string::npos)
                    return true;
            }
            return false;
        }
    };

    Result check(std::string_view main_source) {
        opts.targetStage = session::Stage::TypeChecked;
        write("main.zithm", main_source);
        return drive(session::Stage::TypeChecked);
    }

    Result run(std::string_view main_source) {
        opts.targetStage = session::Stage::HirLowered;
        write("main.zithm", main_source);
        return drive(session::Stage::HirLowered);
    }

private:
    Result drive(session::Stage target) {
        const auto path = root / "main.zithm";

        session::FrontendConfig config;
        config.workspaceRoot      = root.string();
        config.maxFrontendWorkers = 1;
        config.compilerVersion    = "test";
        auto context              = std::make_shared<session::FrontendContext>(config);
        session::CompilationSession session(opts, path.string(), std::move(context));
        session.setBuffered(true);

        const bool ok = session.runTo(target);

        Result result;
        for (const auto &diag : session.diags().all()) {
            result.diags.push_back({static_cast<diagnostics::ErrCode>(diag.code), diag.message});
            if (diag.severity == diagnostics::Severity::Error) {
                std::printf("    [BlanketOwnerDiag] Code: %u, Message: %s\n", diag.code,
                            diag.message.c_str());
            }
        }
        result.ok = ok && session.diags().errorCount() == 0;

        if (result.ok && target == session::Stage::HirLowered) {
            interp::HirInterpreter interpreter(session.hirModule(), session.interner(),
                                               session.types());
            const auto executed = interpreter.runMain();
            result.ran          = executed.status == interp::HirInterpStatus::Ok;
            result.exitCode     = static_cast<int>(executed.exitCode);
        }
        return result;
    }
};

// A trait with a default body lets an `implement` block stay empty for cases
// where the point is owner resolution, not the method body.
constexpr std::string_view kSliceTrait =
    "trait SliceSize { fn sliceSize(self): i32 { return 0; } }\n";
constexpr std::string_view kOptTrait =
    "trait OptSize { fn optSize(self): i32 { return 0; } }\n";

// 1. `T` declared in the module resolves in `implement []T` and `implement ?T`,
//    and the resulting method actually runs.
void test_local_type_resolves_and_runs() {
    BlanketOwnerRunner t("local");
    auto r = t.run(std::string(kSliceTrait) + std::string(kOptTrait) +
                   "struct T { x: i32 }\n"
                   "implement []T as SliceSize { fn sliceSize(self): i32 { return 42; } }\n"
                   "implement ?T as OptSize { fn optSize(self): i32 { return 7; } }\n"
                   "fn main(): i32 {\n"
                   "    let t: T = T { x: 1 };\n"
                   "    let arr: [1]T = [t];\n"
                   "    let s: []T = raw arr[0..1];\n"
                   "    let o: ?T = arr[0];\n"
                   "    return s.sliceSize() + o.optSize();\n"
                   "}\n");
    CHECK(r.ok, "`T` declared in the module resolves in `implement []T` and `implement ?T`");
    CHECK(!r.hasErrorCode(diagnostics::err::UndefinedIdent),
          "a locally declared `T` owner does not report E2001");
    CHECK(r.ran, "the blanket slice/optional owners lower and run through the interpreter");
    CHECK_EQ(r.exitCode, 49, "the `[]T` and `?T` implementations dispatch at runtime");
}

// 1b. The same rule applies to a `T` that is imported and visible, and to
//     nested owners such as `?[]T` and `[][]T`.
void test_imported_visible_type_and_nested_owners_resolve() {
    BlanketOwnerRunner t("imported");
    t.write("lib.zithm", "pub struct T { x: i32 }\n");
    auto r = t.check(std::string(kSliceTrait) + std::string(kOptTrait) +
                     "from lib\n"
                     "implement []T as SliceSize {}\n"
                     "implement ?T as OptSize {}\n"
                     "implement ?[]T as SliceSize {}\n"
                     "implement [][]T as SliceSize {}\n"
                     "fn main(): i32 { return 0; }\n");
    CHECK(r.ok, "a `T` imported and visible resolves in `implement []T`, `?T`, `?[]T` and `[][]T`");
    CHECK(!r.hasErrorCode(diagnostics::err::UndefinedIdent),
          "a visible imported `T` does not report E2001");
}

// 2. `T` that is not visible anywhere is rejected with `E2001`, and the message
//    names the unknown type. This is the case the original dossiers hit.
void test_invisible_type_reports_e2001() {
    BlanketOwnerRunner t("invisible");
    auto r = t.check(std::string(kSliceTrait) +
                     "implement []T as SliceSize {}\n"
                     "fn main(): i32 { return 0; }\n");
    CHECK(!r.ok, "an owner naming an undeclared `T` fails to type-check");
    CHECK(r.hasErrorCode(diagnostics::err::UndefinedIdent),
          "an unknown owner type reports E2001");
    CHECK(r.hasMessage("unknown type 'T'"), "the E2001 message names the unknown type 'T'");
}

// 2c. The invisible case is symmetric in the `?T` owner spelling.
void test_invisible_optional_owner_reports_e2001() {
    BlanketOwnerRunner t("invisible-opt");
    auto r = t.check(std::string(kOptTrait) +
                     "implement ?T as OptSize {}\n"
                     "fn main(): i32 { return 0; }\n");
    CHECK(!r.ok, "an `implement ?T` owner naming an undeclared `T` fails to type-check");
    CHECK(r.hasErrorCode(diagnostics::err::UndefinedIdent),
          "an unknown `?T` owner type reports E2001");
    CHECK(r.hasMessage("unknown type 'T'"), "the `?T` E2001 message names the unknown type 'T'");
}

// 2d. The owner rule is order-independent: `T` may be declared after the
//     `implement` block that names it, because resolution is module-scoped.
void test_declaration_order_does_not_matter() {
    BlanketOwnerRunner t("order");
    auto r = t.run(std::string(kSliceTrait) +
                   "implement []T as SliceSize { fn sliceSize(self): i32 { return 42; } }\n"
                   "struct T { x: i32 }\n"
                   "fn main(): i32 {\n"
                   "    let t: T = T { x: 1 };\n"
                   "    let arr: [1]T = [t];\n"
                   "    let s: []T = raw arr[0..1];\n"
                   "    return s.sliceSize();\n"
                   "}\n");
    CHECK(r.ok, "`T` declared after the `implement []T` block still resolves");
    CHECK(r.ran, "the forward-referenced owner lowers and runs");
    CHECK_EQ(r.exitCode, 42, "the forward-referenced owner dispatches at runtime");
}

// 2b. Observation pinned as-is: a plain `from lib` import brings `T` into the
//     module scope even when `lib` does not mark it `pub`, so the owner
//     resolves. This documents the observed behaviour; it is not a claim that
//     `pub` is irrelevant for other consumers.
void test_from_import_resolves_owner_regardless_of_pub() {
    BlanketOwnerRunner t("nonpub");
    t.write("lib.zithm", "struct T { x: i32 }\n");
    auto r = t.check(std::string(kSliceTrait) +
                     "from lib\n"
                     "implement []T as SliceSize {}\n"
                     "fn main(): i32 { return 0; }\n");
    CHECK(r.ok, "a plain `from` import brings `T` into scope even without `pub`");
    CHECK(!r.hasErrorCode(diagnostics::err::UndefinedIdent),
          "a `from`-imported `T` owner does not report E2001");
}

// 3. Two modules that both export `T` without qualification refuse rather than
//    picking one. The current diagnostic is the duplicate-binding `E2002`; a
//    dedicated ambiguity diagnostic is an open owner decision, not implemented
//    here (see the report).
void test_two_unqualified_imports_refuse_with_e2002() {
    BlanketOwnerRunner t("duplicate");
    t.write("moda.zithm", "pub struct T { a: i32 }\n");
    t.write("modb.zithm", "pub struct T { b: i32 }\n");
    auto r = t.check(std::string(kSliceTrait) +
                     "from moda\n"
                     "from modb\n"
                     "implement []T as SliceSize {}\n"
                     "fn main(): i32 { return 0; }\n");
    CHECK(!r.ok, "two unqualified imports that both export `T` refuse to type-check");
    CHECK(r.hasErrorCode(diagnostics::err::DuplicateDecl),
          "the tie is reported as a duplicate binding (E2002) today");
    CHECK(r.hasMessage("duplicate binding 'T'"), "the E2002 message names the duplicated binding");
}

// 4. An alias import does not put `T` into bare scope, so a bare `T` owner does
//    not resolve, and the qualified `alias.T` spelling does not name a usable
//    owner type either.
void test_alias_import_does_not_expose_bare_type() {
    BlanketOwnerRunner t("alias");
    t.write("moda.zithm", "pub struct T { a: i32 }\n");
    auto r = t.check(std::string(kSliceTrait) +
                     "import moda as a\n"
                     "implement []T as SliceSize {}\n"
                     "fn main(): i32 { return 0; }\n");
    CHECK(!r.ok, "an alias import does not expose a bare `T` to the owner");
    CHECK(r.hasErrorCode(diagnostics::err::UndefinedIdent),
          "a bare `T` owner behind an alias import reports E2001");
    CHECK(!r.hasErrorCode(diagnostics::err::DuplicateDecl),
          "an alias import does not produce a duplicate-binding error for `T`");

    auto qualified = t.check(std::string(kSliceTrait) +
                             "import moda as a\n"
                             "implement []a.T as SliceSize {}\n"
                             "fn main(): i32 { return 0; }\n");
    CHECK(!qualified.ok, "the qualified `a.T` owner spelling is not accepted today");
    CHECK(qualified.hasErrorCode(diagnostics::err::UndefinedIdent),
          "the qualified `a.T` owner reports E2001");
}

// 5. Two distinct concrete owners under the same trait both resolve; the rule is
//    per module-scoped type name, not a blanket match of a single type.
void test_two_concrete_owners_coexist() {
    BlanketOwnerRunner t("concrete");
    auto r = t.check(std::string(kSliceTrait) +
                     "struct T { x: i32 }\n"
                     "struct U { y: i32 }\n"
                     "implement []T as SliceSize {}\n"
                     "implement []U as SliceSize {}\n"
                     "fn main(): i32 { return 0; }\n");
    CHECK(r.ok, "two distinct concrete slice owners under the same trait both resolve");
    CHECK(!r.hasErrorCode(diagnostics::err::DuplicateImplementation),
          "distinct owners are not a duplicate implementation (E2027)");
}

void test_blanket_owner_t() {
    test_local_type_resolves_and_runs();
    test_imported_visible_type_and_nested_owners_resolve();
    test_invisible_type_reports_e2001();
    test_invisible_optional_owner_reports_e2001();
    test_declaration_order_does_not_matter();
    test_from_import_resolves_owner_regardless_of_pub();
    test_two_unqualified_imports_refuse_with_e2002();
    test_alias_import_does_not_expose_bare_type();
    test_two_concrete_owners_coexist();
}

} // namespace

TEST_MAIN(blanket_owner_t)
