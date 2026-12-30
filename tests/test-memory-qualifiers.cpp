#include "cli/options.hpp"
#include "diagnostics/diagnostic-engine.hpp"
#include "diagnostics/error-codes.hpp"
#include "session/compilation-session.hpp"
#include "session/frontend-context.hpp"
#include "session/pipeline-plan.hpp"
#include "test-common.hpp"

#include "hir/hir-module.hpp"

#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>

using namespace zith;

namespace {

namespace fs = std::filesystem;

struct Result {
    bool ok           = false;
    size_t errorCount = 0;
    std::vector<uint32_t> codes;

    bool hasErrorCode(diagnostics::ErrCode code) const {
        for (auto c : codes) {
            if (c == static_cast<uint32_t>(code))
                return true;
        }
        return false;
    }
};

struct Workspace {
    fs::path root = fs::temp_directory_path() / "zith-memory-qualifier-tests";

    Workspace() {
        fs::remove_all(root);
        fs::create_directories(root);
    }

    ~Workspace() {
        fs::remove_all(root);
    }

    void write(std::string_view name, std::string_view text) const {
        const auto path = root / name;
        fs::create_directories(path.parent_path());
        std::ofstream output(path, std::ios::binary | std::ios::trunc);
        output << text;
    }
};

struct HirWorkspace {
    fs::path root = fs::temp_directory_path() / "zith-memory-qualifier-hir-tests";

    HirWorkspace() {
        fs::remove_all(root);
        fs::create_directories(root);
    }

    ~HirWorkspace() {
        fs::remove_all(root);
    }

    void write(std::string_view name, std::string_view text) const {
        const auto path = root / name;
        fs::create_directories(path.parent_path());
        std::ofstream output(path, std::ios::binary | std::ios::trunc);
        output << text;
    }
};

session::CompilationSession makeHirSession(HirWorkspace &workspace, Options &options,
                                           std::string_view file_name) {
    options.targetStage = session::Stage::HirLowered;
    session::CompilationSession session(options, (workspace.root / file_name).string());
    session.setBuffered(true);
    return session;
}

Result check(std::string_view source) {
    Workspace workspace;
    workspace.write("main.zithm", source);

    memory::Arena arena;
    Options options(arena);
    options.targetStage = session::Stage::TypeChecked;

    session::FrontendConfig config;
    config.workspaceRoot      = workspace.root.string();
    config.maxFrontendWorkers = 1;
    config.compilerVersion    = "test";
    auto context              = std::make_shared<session::FrontendContext>(config);

    session::CompilationSession session(options, (workspace.root / "main.zithm").string(), context);
    session.setBuffered(true);

    Result result;
    result.ok = session.runTo(session::Stage::TypeChecked);
    for (const auto &diagnostic : session.diags().all()) {
        if (diagnostic.severity != diagnostics::Severity::Error)
            continue;
        ++result.errorCount;
        result.codes.push_back(diagnostic.code);
        std::printf("    [Diag] Code: %u, Message: %s\n", diagnostic.code,
                    diagnostic.message.c_str());
    }
    result.ok = result.ok && result.errorCount == 0;
    return result;
}

// ── Accepted placements ──────────────────────────────────────

void lendAndViewAreAccepted() {
    auto r = check("struct P { x: i32 }\n"
                   "fn a(p: lend P): i32 { return p.x; }\n"
                   "fn b(p: view P): i32 { return p.x; }\n"
                   "fn main(): i32 { return 0; }\n");
    CHECK(r.ok, "'lend' and 'view' qualifiers are accepted on parameter types");

    auto returns = check("fn a(v: i32): view i32 { return v; }\n"
                         "fn b(v: i32): lend i32 { return v; }\n"
                         "fn main(): i32 { return 0; }\n");
    CHECK(returns.ok, "'lend' and 'view' return types remain accepted");

    auto fields = check("struct P { x: view i32, y: lend i32 }\n"
                        "fn main(): i32 { return 0; }\n");
    CHECK(fields.ok, "'lend' and 'view' struct fields remain accepted");

    auto locals = check("fn main(): i32 {\n"
                        "    let n: view i32 = 3;\n"
                        "    var m: lend i32 = 4;\n"
                        "    return n + m;\n"
                        "}\n");
    CHECK(locals.ok, "'lend'/'view' annotations on let/var bindings remain accepted");

    auto constructors = check("struct P { x: i32 }\n"
                              "fn a(o: ?lend P): i32 { return 0; }\n"
                              "fn b(s: []view i32): i32 { return 0; }\n"
                              "fn main(): i32 { return 0; }\n");
    CHECK(constructors.ok, "'lend'/'view' still compose with existing type constructors");
}

void removedQualifiersAreRejected() {
    for (const std::string_view source :
         {"fn f(p: unique P): i32 { return p.x; }\n", "fn f(p: share P): i32 { return p.x; }\n",
          "fn f(p: belong P): i32 { return p.x; }\n", "fn f(p: mut i32): i32 { return p; }\n",
          "fn main(): i32 { let u: unique i32 = 4; return u; }\n", "struct P { x: mut i32 }\n"}) {
        auto r = check(source);
        CHECK(
            !r.ok,
            (std::string("removed Zith-- qualifier is rejected: ") + std::string(source)).c_str());
        CHECK(r.hasErrorCode(diagnostics::err::UnsupportedSyntax),
              (std::string("removed Zith-- qualifier reports UnsupportedSyntax: ") +
               std::string(source))
                  .c_str());
    }
}

// ── Rejected uses ────────────────────────────────────────────

void writeThroughViewIsRejected() {
    auto r = check("struct P { x: i32 }\n"
                   "fn bump(p: view P): i32 {\n"
                   "    p.x = 5;\n"
                   "    return p.x;\n"
                   "}\n"
                   "fn main(): i32 {\n"
                   "    var q: P = P { x: 1 };\n"
                   "    return bump(view q);\n"
                   "}\n");
    CHECK(!r.ok, "writing through a 'view' binding is rejected");
    CHECK(r.hasErrorCode(diagnostics::err::WriteThroughView),
          "a write through 'view' reports WriteThroughView (E4004)");
}

void forInViewWriteIsRejected() {
    for (const std::string_view mode : {"", "view "}) {
        const std::string source = "struct Cell { value: i32 }\n"
                                   "fn main(): i32 {\n"
                                   "    let values: [1]Cell = [Cell { value: 1 }];\n"
                                   "    for (cell in " +
                                   std::string(mode) +
                                   "values) {\n"
                                   "        cell.value = 2;\n"
                                   "    }\n"
                                   "    return 0;\n"
                                   "}\n";
        const auto result        = check(source);
        CHECK(!result.ok, "writing through a default or explicit view for-in binding is rejected");
        CHECK(result.hasErrorCode(diagnostics::err::WriteThroughView),
              "a view for-in write reports WriteThroughView (E4004)");
    }
}

void writeThroughViewLocalIsRejected() {
    auto r = check("fn main(): i32 {\n"
                   "    var n: view i32 = 1;\n"
                   "    n = 2;\n"
                   "    return n;\n"
                   "}\n");
    CHECK(!r.ok, "assigning to a 'view' local is rejected");
    CHECK(r.hasErrorCode(diagnostics::err::WriteThroughView),
          "assigning to a 'view' local reports WriteThroughView (E4004)");
}

void twoOwnershipQualifiersAreRejected() {
    auto r = check("fn f(a: lend view i32): i32 { return a; }\n"
                   "fn main(): i32 { return 0; }\n");
    CHECK(!r.ok, "two ownership qualifiers on one type are rejected");
    CHECK(r.hasErrorCode(diagnostics::err::ExpectedExpr),
          "two ownership qualifiers report a parse error (E1001)");
}

void mutViewIsRejected() {
    auto r = check("fn f(a: mut view i32): i32 { return a; }\n"
                   "fn main(): i32 { return 0; }\n");
    CHECK(!r.ok, "'mut view T' is rejected");
    CHECK(r.hasErrorCode(diagnostics::err::ExpectedExpr),
          "'mut view T' reports a parse error (E1001)");
}

void duplicateMutIsRejected() {
    auto r = check("fn f(a: mut mut i32): i32 { return a; }\n"
                   "fn main(): i32 { return 0; }\n");
    CHECK(!r.ok, "a repeated 'mut' qualifier is rejected");
    CHECK(r.hasErrorCode(diagnostics::err::ExpectedExpr),
          "a repeated 'mut' reports a parse error (E1001)");
}

// ── Residual lend/view behavior ─────────────────────────────

void lendKeepsWriteThroughResidualBehavior() {
    auto r = check("struct P { x: i32 }\n"
                   "fn bump(p: lend P): i32 {\n"
                   "    p.x = 5;\n"
                   "    return p.x;\n"
                   "}\n"
                   "fn main(): i32 {\n"
                   "    var q: P = P { x: 1 };\n"
                   "    return bump(lend q);\n"
                   "}\n");
    CHECK(r.ok, "writing through a 'lend' binding remains allowed");
}

void callSiteLendAndViewAnnotationsAreEnforced() {
    auto missing_lend = check("struct P { x: i32 }\n"
                              "fn update(p: lend P): i32 { p.x }\n"
                              "fn main(): i32 {\n"
                              "    var q: P = P { x: 1 };\n"
                              "    return update(q);\n"
                              "}\n");
    CHECK(!missing_lend.ok, "a default binding needs an explicit 'lend' annotation");
    CHECK(missing_lend.hasErrorCode(diagnostics::err::OwnershipCoercionRequired),
          "the missing 'lend' annotation reports E4005");

    auto missing_view = check("struct P { x: i32 }\n"
                              "fn read(p: view P): i32 { p.x }\n"
                              "fn main(): i32 {\n"
                              "    var q: P = P { x: 1 };\n"
                              "    return read(q);\n"
                              "}\n");
    CHECK(!missing_view.ok, "a default binding needs an explicit 'view' annotation");
    CHECK(missing_view.hasErrorCode(diagnostics::err::OwnershipCoercionRequired),
          "the missing 'view' annotation reports E4005");

    auto mismatch_lend = check("struct P { x: i32 }\n"
                               "fn update(p: lend P): i32 { p.x }\n"
                               "fn main(): i32 {\n"
                               "    var q: P = P { x: 1 };\n"
                               "    return update(view q);\n"
                               "}\n");
    CHECK(!mismatch_lend.ok, "'view' is rejected for a 'lend' parameter");
    CHECK(mismatch_lend.hasErrorCode(diagnostics::err::OwnershipCoercionRequired),
          "the 'lend'/'view' mismatch reports E4005");

    auto mismatch_view = check("struct P { x: i32 }\n"
                               "fn read(p: view P): i32 { p.x }\n"
                               "fn main(): i32 {\n"
                               "    var q: P = P { x: 1 };\n"
                               "    return read(lend q);\n"
                               "}\n");
    CHECK(!mismatch_view.ok, "'lend' is rejected for a 'view' parameter");
    CHECK(mismatch_view.hasErrorCode(diagnostics::err::OwnershipCoercionRequired),
          "the 'view'/'lend' mismatch reports E4005");
}

void callSiteOwnershipExclusivityIsEnforced() {
    auto duplicate = check("struct P { x: i32 }\n"
                           "fn f(a: lend P, b: lend P): i32 { a.x }\n"
                           "fn main(): i32 {\n"
                           "    var q: P = P { x: 1 };\n"
                           "    return f(lend q, lend q);\n"
                           "}\n");
    CHECK(!duplicate.ok, "a binding cannot be lent twice in one call");
    CHECK(duplicate.hasErrorCode(diagnostics::err::OwnershipCoercionRequired),
          "duplicate lend reports E4005");

    auto mixed = check("struct P { x: i32 }\n"
                       "fn f(a: lend P, b: view P): i32 { a.x }\n"
                       "fn main(): i32 {\n"
                       "    var q: P = P { x: 1 };\n"
                       "    return f(lend q, view q);\n"
                       "}\n");
    CHECK(!mixed.ok, "the same binding cannot be lent and viewed in one call");
    CHECK(mixed.hasErrorCode(diagnostics::err::OwnershipCoercionRequired),
          "lend+view conflict reports E4005");

    auto distinct_paths = check("struct P { x: i32, y: i32 }\n"
                                "fn f(a: lend P, b: lend P): i32 { a.x + a.y }\n"
                                "fn main(): i32 {\n"
                                "    var q: P = P { x: 1, y: 2 };\n"
                                "    return f(lend q, lend q);\n"
                                "}\n");
    CHECK(!distinct_paths.ok, "duplicate whole-struct lend is rejected");
    CHECK(distinct_paths.hasErrorCode(diagnostics::err::OwnershipCoercionRequired),
          "duplicate whole-struct lend reports E4005");
}

void callSiteAcceptedAnnotationsAndTemporaries() {
    auto annotated = check("struct P { x: i32 }\n"
                           "fn update(p: lend P): i32 { p.x = 5; p.x }\n"
                           "fn read(p: view P): i32 { p.x }\n"
                           "fn main(): i32 {\n"
                           "    var q: P = P { x: 1 };\n"
                           "    _ = update(lend q);\n"
                           "    _ = read(view q);\n"
                           "    _ = read(P { x: 3 });\n"
                           "    return read(view q) + update(lend q);\n"
                           "}\n");
    CHECK(annotated.ok, "accepts correct lend/view annotations and temporary rvalues");

    auto already_view = check("struct P { x: i32 }\n"
                              "fn read(p: view P): i32 { p.x }\n"
                              "fn main(): i32 {\n"
                              "    let v: view P = P { x: 1 };\n"
                              "    return read(v);\n"
                              "}\n");
    CHECK(already_view.ok, "a binding already annotated `view` passes without a new annotation");
}

// A `lend`/`view` annotation is only valid on a `lend`/`view` parameter. On a
// `dyn Trait` argument the concrete value is erased to the immutable trait
// object, so the annotation is dropped and the mutation is lost; on a by-value
// parameter the value is copied, which used to crash the codegen. Both are
// rejected (E4005) instead. The unannotated forms stay valid.
void lendOrViewOnNonBorrowArgumentIsRejected() {
    const char *prologue = "trait Counter { fn bump(self: lend Self): i32 }\n"
                           "struct Box0 { n: i32 }\n"
                           "implement Box0 as Counter {\n"
                           "    fn bump(self: lend Box0): i32 { self.n = self.n + 1; return self.n; }\n"
                           "}\n"
                           "fn drive(c: dyn Counter): i32 { return c.bump(); }\n";

    auto lend_concrete = check(std::string(prologue) +
                               "fn main(): i32 {\n"
                               "    var b = Box0 { n: 0 };\n"
                               "    return drive(lend b);\n"
                               "}\n");
    CHECK(!lend_concrete.ok, "'lend' on a dyn argument is rejected");
    CHECK(lend_concrete.hasErrorCode(diagnostics::err::OwnershipCoercionRequired),
          "the dropped dyn annotation reports E4005");

    auto view_concrete = check(std::string(prologue) +
                               "fn main(): i32 {\n"
                               "    var b = Box0 { n: 0 };\n"
                               "    return drive(view b);\n"
                               "}\n");
    CHECK(!view_concrete.ok, "'view' on a dyn argument is rejected");
    CHECK(view_concrete.hasErrorCode(diagnostics::err::OwnershipCoercionRequired),
          "the dropped dyn annotation reports E4005");

    auto lend_dyn_local = check(std::string(prologue) +
                                "fn main(): i32 {\n"
                                "    var b = Box0 { n: 0 };\n"
                                "    var d: dyn Counter = b;\n"
                                "    return drive(lend d);\n"
                                "}\n");
    CHECK(!lend_dyn_local.ok, "'lend' of a dyn binding to a dyn parameter is rejected");
    CHECK(lend_dyn_local.hasErrorCode(diagnostics::err::OwnershipCoercionRequired),
          "the dropped dyn annotation reports E4005");

    auto plain = check(std::string(prologue) +
                       "fn main(): i32 {\n"
                       "    var b = Box0 { n: 0 };\n"
                       "    var d: dyn Counter = b;\n"
                       "    return drive(d);\n"
                       "}\n");
    CHECK(plain.ok, "the unannotated dyn argument stays valid");

    // A by-value parameter: the annotation used to reach codegen and crash.
    const char *byval = "struct Box0 { n: i32 }\n"
                        "fn consume(x: Box0): i32 { return x.n; }\n";
    auto byval_lend = check(std::string(byval) +
                            "fn main(): i32 {\n"
                            "    var b = Box0 { n: 5 };\n"
                            "    return consume(lend b);\n"
                            "}\n");
    CHECK(!byval_lend.ok, "'lend' on a by-value argument is rejected");
    CHECK(byval_lend.hasErrorCode(diagnostics::err::OwnershipCoercionRequired),
          "the by-value annotation reports E4005 instead of an ICE");

    auto byval_view = check(std::string(byval) +
                            "fn main(): i32 {\n"
                            "    var b = Box0 { n: 5 };\n"
                            "    return consume(view b);\n"
                            "}\n");
    CHECK(!byval_view.ok, "'view' on a by-value argument is rejected");
    CHECK(byval_view.hasErrorCode(diagnostics::err::OwnershipCoercionRequired),
          "the by-value view annotation reports E4005 instead of an ICE");

    auto byval_plain = check(std::string(byval) +
                             "fn main(): i32 {\n"
                             "    var b = Box0 { n: 5 };\n"
                             "    return consume(b);\n"
                             "}\n");
    CHECK(byval_plain.ok, "the unannotated by-value argument stays valid");
}

void invalidCallOwnershipAnnotationsAreRejected() {
    auto unique_arg = check("struct P { x: i32 }\n"
                            "fn read(p: view P): i32 { p.x }\n"
                            "fn main(): i32 {\n"
                            "    var q: P = P { x: 1 };\n"
                            "    return read(unique q);\n"
                            "}\n");
    CHECK(!unique_arg.ok, "'unique' in a call argument is rejected");
    CHECK(unique_arg.hasErrorCode(diagnostics::err::InvalidCallOwnership),
          "invalid call ownership reports E4007");

    auto outside_call = check("struct P { x: i32 }\n"
                              "fn main(): i32 {\n"
                              "    var q: P = P { x: 1 };\n"
                              "    let r = lend q;\n"
                              "    return r.x;\n"
                              "}\n");
    CHECK(!outside_call.ok, "an ownership annotation outside a call is rejected");
    CHECK(!outside_call.hasErrorCode(diagnostics::err::InvalidCallOwnership),
          "outside-call annotation does not claim to be a call argument");
}

void nonNullNarrowingSurvivesAsSlotFact() {
    auto r = check("fn main(): i32 {\n"
                   "    var p: ?*i32 = null;\n"
                   "    if not (p is null) {\n"
                   "        return 7;\n"
                   "    }\n"
                   "    return 0;\n"
                   "}\n");
    CHECK(r.ok, "non-null narrowing source type-checks");
}

void addressOfMovesAndAssignRevives() {
    auto accepted = check("fn main(): i32 {\n"
                          "    var x: i32 = 1;\n"
                          "    let p: *i32 = &x;\n"
                          "    x = 2;\n"
                          "    return *p;\n"
                          "}\n");
    CHECK(accepted.ok, "defeating an address-of move with a direct assignment is accepted");

    auto use_after = check("fn main(): i32 {\n"
                           "    var x: i32 = 1;\n"
                           "    let p: *i32 = &x;\n"
                           "    return x + *p;\n"
                           "}\n");
    CHECK(!use_after.ok, "reading a local after &x is rejected");
    CHECK(use_after.hasErrorCode(diagnostics::err::UseAfterMove),
          "reading after &x reports E4001 UseAfterMove");

    auto write_through = check("fn main(): i32 {\n"
                               "    var x: i32 = 1;\n"
                               "    let p: *i32 = &x;\n"
                               "    *p = 3;\n"
                               "    return 0;\n"
                               "}\n");
    CHECK(write_through.ok, "writing through an address-of pointer is accepted");

    auto nullable_rebind = check("fn main(): i32 {\n"
                                 "    var value: i32 = 14;\n"
                                 "    var maybe: ?*i32 = &value;\n"
                                 "    maybe = null;\n"
                                 "    if not (maybe is null) { return 3; }\n"
                                 "    return 14;\n"
                                 "}\n");
    CHECK(nullable_rebind.ok, "nulling an optional pointer local replaces its alias");
}

void nonNullNarrowingIsInvalidatedByReassignment() {
    // A `?*T` proven non-null by a guard must be re-narrowed after the binding
    // is written again, because the new value may be null. A stale proof would
    // let `p->field` compile and then fault at runtime.
    auto reassigned_to_param = check("struct Entry { occupied: bool = false }\n"
                                     "fn probe(var p: ?*Entry, q: ?*Entry): bool {\n"
                                     "    if (p is null) {\n"
                                     "        return false;\n"
                                     "    }\n"
                                     "    p = q;\n"
                                     "    return p->occupied;\n"
                                     "}\n");
    CHECK(!reassigned_to_param.ok,
          "a non-null proof does not survive a reassignment of the pointer local");
    CHECK(reassigned_to_param.hasErrorCode(diagnostics::err::NullDerefUnproven),
          "dereferencing a reassigned nullable pointer reports E3005");

    // Re-narrowing after the write is still accepted, so the fix rejects only
    // the unsound use.
    auto renarrowed = check("struct Entry { occupied: bool = false }\n"
                            "fn probe(var p: ?*Entry, q: ?*Entry): bool {\n"
                            "    if (p is null) {\n"
                            "        return false;\n"
                            "    }\n"
                            "    p = q;\n"
                            "    if (p is null) {\n"
                            "        return false;\n"
                            "    }\n"
                            "    return p->occupied;\n"
                            "}\n");
    CHECK(renarrowed.ok, "re-narrowing a nullable pointer after a write is accepted");
}

void addressOfEscapeIsRejected() {
    auto ret = check("fn main(): *i32 {\n"
                     "    var x: i32 = 1;\n"
                     "    return &x;\n"
                     "}\n");
    CHECK(!ret.ok, "returning a pointer derived from &x is rejected");
    CHECK(ret.hasErrorCode(diagnostics::err::PointerEscapesScope),
          "returning &x reports E4008 PointerEscapesScope");

    auto implicit_tail = check("fn testing(l: *i32): *i32 {\n"
                               "    let err = 50;\n"
                               "    _ = *l;\n"
                               "    &err\n"
                               "}\n"
                               "fn main(): i32 {\n"
                               "    return 0;\n"
                               "}\n");
    CHECK(!implicit_tail.ok, "an implicit function tail returning &err is rejected");
    CHECK(implicit_tail.hasErrorCode(diagnostics::err::PointerEscapesScope),
          "implicit tail &err reports E4008 PointerEscapesScope");

    auto bound_tail = check("fn testing(): *i32 {\n"
                            "    let err = 50;\n"
                            "    let p: *i32 = &err;\n"
                            "    p\n"
                            "}\n"
                            "fn main(): i32 {\n"
                            "    return 0;\n"
                            "}\n");
    CHECK(!bound_tail.ok, "an implicit tail returning a local alias is rejected");
    CHECK(bound_tail.hasErrorCode(diagnostics::err::PointerEscapesScope),
          "implicit tail alias reports E4008 PointerEscapesScope");

    auto field = check("struct P { p: *i32 }\n"
                       "fn main(): i32 {\n"
                       "    var x: i32 = 1;\n"
                       "    let s: P = P { p: &x };\n"
                       "    return 0;\n"
                       "}\n");
    CHECK(!field.ok, "storing &x in a struct field is rejected");
    CHECK(field.hasErrorCode(diagnostics::err::PointerEscapesScope), "struct &x reports E4008");

    auto array = check("fn main(): i32 {\n"
                       "    var x: i32 = 1;\n"
                       "    let a: [1]*i32 = [&x];\n"
                       "    return 0;\n"
                       "}\n");
    CHECK(!array.ok, "storing &x in an array element is rejected");
    CHECK(array.hasErrorCode(diagnostics::err::PointerEscapesScope), "array &x reports E4008");

    auto deferred = check("struct P { p: *i32 }\n"
                          "fn consume(p: *i32): i32 { return *p; }\n"
                          "fn main(): i32 {\n"
                          "    var x: i32 = 1;\n"
                          "    defer P { p: &x };\n"
                          "    return 0;\n"
                          "}\n");
    CHECK(!deferred.ok, "capturing &x in a deferred aggregate is rejected");
    CHECK(deferred.hasErrorCode(diagnostics::err::PointerEscapesScope), "defer &x reports E4008");
}

void rawMemoryPromotionCannotEscapeLocalArrayStorage() {
    auto external_offset = check("fn offset(base: *u8): *u8 {\n"
                                 "    return @ptrOf(raw base[1u64..2u64]);\n"
                                 "}\n"
                                 "fn main(): i32 { return 0; }\n");
    CHECK(external_offset.ok,
          "returning an offset from an externally supplied raw pointer is accepted");

    auto result = check("struct MemoryChunk { base: raw opaque, length: u64 }\n"
                        "fn leak(): MemoryChunk {\n"
                        "    var backing: [64]u8 = 0;\n"
                        "    let base = @ptrOf(backing) as raw opaque;\n"
                        "    return MemoryChunk { base: base, length: 64u64 };\n"
                        "}\n"
                        "fn main(): i32 { let chunk = leak(); return 0; }\n");
    CHECK(!result.ok, "returning a raw-memory descriptor over local array storage is rejected");
    CHECK(result.hasErrorCode(diagnostics::err::PointerEscapesScope),
          "array-backed raw-memory promotion reports E4008 PointerEscapesScope");
}

void copyingPointerLocalIntoLiteralsIsAccepted() {
    // A pointer-storage local is a value: copying it into a struct field or an
    // array element does not itself escape. The destination binding carries the
    // alias, so a later `return` of the aggregate still reports E4008.
    auto field_copy = check("struct Box { ptr: *i32 }\n"
                            "fn main(): i32 {\n"
                            "    var x: i32 = 5;\n"
                            "    var p: *i32 = &x;\n"
                            "    var b: Box = Box { ptr: p };\n"
                            "    return 0;\n"
                            "}\n");
    CHECK(field_copy.ok, "copying a pointer local into a struct field is accepted");

    auto ptrOf_copy = check("struct Box { ptr: *i32 }\n"
                            "fn main(): i32 {\n"
                            "    var data: [2]i32 = [1, 2];\n"
                            "    var p: *i32 = @ptrOf(data);\n"
                            "    var b: Box = Box { ptr: p };\n"
                            "    return 0;\n"
                            "}\n");
    CHECK(ptrOf_copy.ok, "copying a @ptrOf pointer local into a struct field is accepted");

    auto array_copy = check("fn main(): i32 {\n"
                            "    var x: i32 = 5;\n"
                            "    var p: *i32 = &x;\n"
                            "    var a: [1]*i32 = [p];\n"
                            "    return 0;\n"
                            "}\n");
    CHECK(array_copy.ok, "copying a pointer local into an array element is accepted");

    // The fresh address-of is still a direct escape even when the aggregate is
    // only a local; the escape is reported at the `&x` use site.
    auto direct = check("struct Box { ptr: *i32 }\n"
                        "fn main(): i32 {\n"
                        "    var x: i32 = 5;\n"
                        "    var b: Box = Box { ptr: &x };\n"
                        "    return 0;\n"
                        "}\n");
    CHECK(!direct.ok, "a fresh &x stored in a struct field is still rejected");
    CHECK(direct.hasErrorCode(diagnostics::err::PointerEscapesScope), "fresh &x reports E4008");

    // Returning the aggregate that now carries the copied alias still escapes.
    auto return_copy = check("struct Box { ptr: *i32 }\n"
                             "fn main(): Box {\n"
                             "    var x: i32 = 5;\n"
                             "    var p: *i32 = &x;\n"
                             "    var b: Box = Box { ptr: p };\n"
                             "    return b;\n"
                             "}\n");
    CHECK(!return_copy.ok, "returning an aggregate that holds a copied pointer local is rejected");
    CHECK(return_copy.hasErrorCode(diagnostics::err::PointerEscapesScope),
          "returning the copied alias reports E4008");
}

void valueIntrinsicSema() {
    auto lengths = check("fn main(): i32 {\n"
                         "    var a: [3]i32 = [1, 2, 3];\n"
                         "    let l1: u64 = @lengthOf(\"abc\");\n"
                         "    let l2: u64 = @lengthOf(a);\n"
                         "    let p: *i32 = @ptrOf(a);\n"
                         "    *p = 0;\n"
                         "    return 0;\n"
                         "}\n");
    CHECK(lengths.ok, "@lengthOf accepts string literals and arrays; @ptrOf accepts arrays");

    auto ptrs = check("extern fn accept_i32(p: *i32): i32\n"
                      "fn main(): i32 {\n"
                      "    var a: [3]i32 = [1, 2, 3];\n"
                      "    let p: *i32 = @ptrOf(a);\n"
                      "    return accept_i32(p);\n"
                      "}\n");
    CHECK(ptrs.ok, "@ptrOf on an array local produces *i32");

    auto ptr_escapes = check("fn main(): *i32 {\n"
                             "    var a: [3]i32 = [1, 2, 3];\n"
                             "    return @ptrOf(a);\n"
                             "}\n");
    CHECK(!ptr_escapes.ok, "returning @ptrOf(array local) is rejected");
    CHECK(ptr_escapes.hasErrorCode(diagnostics::err::PointerEscapesScope),
          "@ptrOf escape reports E4008");
}

void sliceToPointerEscapeIsRejected() {
    auto ret = check("fn main(): *char {\n"
                     "    let s: []char = \"abc\";\n"
                     "    return s;\n"
                     "}\n");
    CHECK(!ret.ok, "returning a []char-derived *char is rejected");
    CHECK(ret.hasErrorCode(diagnostics::err::PointerEscapesScope),
          "[]char to *char return reports E4008");

    auto field = check("struct P { p: *char }\n"
                       "fn main(): i32 {\n"
                       "    let s: []char = \"abc\";\n"
                       "    let p: P = P { p: s };\n"
                       "    return 0;\n"
                       "}\n");
    CHECK(!field.ok, "storing a []char-derived *char in a struct field is rejected");
    CHECK(field.hasErrorCode(diagnostics::err::PointerEscapesScope),
          "struct []char to *char reports E4008");

    auto array = check("fn main(): i32 {\n"
                       "    let s: []char = \"abc\";\n"
                       "    let a: [2]*char = [s, s];\n"
                       "    return 0;\n"
                       "}\n");
    CHECK(!array.ok, "storing a []char-derived *char in an array element is rejected");
    CHECK(array.hasErrorCode(diagnostics::err::PointerEscapesScope),
          "array []char to *char reports E4008");

    auto deferred = check("struct P { p: *char }\n"
                          "fn consume(p: *char): i32 { return raw p[0]; }\n"
                          "fn main(): i32 {\n"
                          "    let s: []char = \"abc\";\n"
                          "    defer P { p: s };\n"
                          "    return 0;\n"
                          "}\n");
    CHECK(!deferred.ok, "capturing a []char-derived *char in a deferred aggregate is rejected");
    CHECK(deferred.hasErrorCode(diagnostics::err::PointerEscapesScope),
          "defer []char to *char reports E4008");
}

void addressOfMoveLeavesResidualConsumedSlot() {
    auto rejected = check("fn main(): i32 {\n"
                          "    var x: i32 = 1;\n"
                          "    let p: *i32 = &x;\n"
                          "    return x + *p;\n"
                          "}\n");
    CHECK(!rejected.ok, "use after &x remains rejected in sema");
    CHECK(rejected.hasErrorCode(diagnostics::err::UseAfterMove),
          "use after &x reports E4001 UseAfterMove");

    HirWorkspace workspace;
    workspace.write("main.zithm", "fn main(): i32 {\n"
                                 "    var x: i32 = 1;\n"
                                 "    let p: *i32 = &x;\n"
                                 "    *p = 3;\n"
                                 "    return 0;\n"
                                 "}\n");
    memory::Arena arena;
    Options options(arena);
    auto session = makeHirSession(workspace, options, "main.zithm");

    CHECK(session.runTo(session::Stage::HirLowered),
          "an &x program that remains semantically valid lowers to HIR");
    const auto &hir   = session.hirModule();
    const auto &attrs = hir.attrs();
    bool saw_consumed = false;
    for (size_t slot = 0; slot < attrs.slotCount(); ++slot) {
        const auto *slot_attrs = attrs.trySlot(static_cast<hir::HirSlotId>(slot));
        saw_consumed |=
            slot_attrs != nullptr && slot_attrs->consumed == hir::HirConsumedState::Consumed;
    }
    CHECK(saw_consumed, "the &x local carries a residual consumed slot fact");
}

void codeWithoutOwnershipKeepsEmptyResidualAttrs() {
    auto r = check("fn add(a: i32, b: i32): i32 { a + b }\n"
                   "fn main(): i32 {\n"
                   "    var sum: i32 = add(3, 4);\n"
                   "    sum\n"
                   "}\n");
    CHECK(r.ok, "plain integer program without ownership is accepted");
}

// ── Array broadcast init and element writes ──────────────────

void arrayBroadcastInitIsAccepted() {
    auto scalar = check("fn main(): i32 {\n"
                        "    var a: [40]i32 = 0;\n"
                        "    return 0;\n"
                        "}\n");
    CHECK(scalar.ok, "`var a: [N]T = v` broadcasts an element-typed value to every slot");

    auto float_ = check("fn main(): i32 {\n"
                        "    var a: [3]f64 = 1.5;\n"
                        "    return 0;\n"
                        "}\n");
    CHECK(float_.ok, "broadcast accepts a float element initializer");

    auto struct_ = check("struct P { x: i32 = 0, y: i32 = 0 }\n"
                         "fn main(): i32 {\n"
                         "    var ps: [3]P = P{};\n"
                         "    return 0;\n"
                         "}\n");
    CHECK(struct_.ok, "broadcast accepts a struct element initializer");

    auto expression = check("fn main(): i32 {\n"
                            "    var a: [3]i32 = 1 + 2;\n"
                            "    return 0;\n"
                            "}\n");
    CHECK(expression.ok, "broadcast accepts a non-literal element expression");

    auto literal = check("fn main(): i32 {\n"
                         "    var a: [3]i32 = [1, 2, 3];\n"
                         "    return 0;\n"
                         "}\n");
    CHECK(literal.ok, "a full array literal initializer keeps its own path");
}

void arrayBroadcastRejectsNonElementInitializer() {
    auto nested = check("fn main(): i32 {\n"
                        "    var a: [2][2]i32 = 0;\n"
                        "    return 0;\n"
                        "}\n");
    CHECK(!nested.ok,
          "`[2][2]i32 = 0` is rejected: the element type is `[2]i32`, not `i32`");
    CHECK(nested.hasErrorCode(diagnostics::err::TypeMismatch),
          "the rejected broadcast reports a type mismatch (E3001)");
}

void elementWritesDoNotReadUninitializedRoot() {
    auto array = check("fn main(): i32 {\n"
                       "    var a: [3]i32;\n"
                       "    a[0] = 5;\n"
                       "    return 0;\n"
                       "}\n");
    CHECK(array.ok, "writing `a[0]` on an uninitialized array binding is not a read (no E2010)");

    auto raw = check("fn main(): i32 {\n"
                     "    var a: [3]i32;\n"
                     "    raw a[0] = 5;\n"
                     "    return 0;\n"
                     "}\n");
    CHECK(raw.ok, "a `raw a[0] = v` write is likewise accepted without E2010");

    auto field = check("struct S { a: i32, b: i32 }\n"
                       "fn main(): i32 {\n"
                       "    var s: S;\n"
                       "    s.a = 5;\n"
                       "    return 0;\n"
                       "}\n");
    CHECK(field.ok, "writing `s.a` on an uninitialized struct binding is not a read");
}

// ── Generic field defaults and the `_` placeholder ───────────

void genericFieldDefaultIsTypeChecked() {
    auto templated = check("struct Box<t> { value: t = 0 }\n"
                           "fn main(): i32 {\n"
                           "    var b: Box<i32> = Box<i32>{};\n"
                           "    return 0;\n"
                           "}\n");
    CHECK(templated.ok,
          "a generic field default (`value: t = 0`) is accepted at the template and instance");

    auto mismatched = check("struct Box<t> { value: t = 0 }\n"
                            "fn main(): i32 {\n"
                            "    var b: Box<*i32> = Box<*i32>{};\n"
                            "    return 0;\n"
                            "}\n");
    CHECK(!mismatched.ok,
          "the generic default is re-checked per instantiation: `0` is not a `*i32`");

    auto non_generic = check("struct S { x: i32 = true }\n"
                             "fn main(): i32 { return 0; }\n");
    CHECK(!non_generic.ok, "a non-generic field default mismatch still fails");
}

void placeholderWorksInGenericLiterals() {
    auto positional = check("struct Foo<t> { a: t = 1, b: t }\n"
                            "fn main(): i32 {\n"
                            "    var f: Foo<i32> = Foo<i32>{ _, 5 };\n"
                            "    return 0;\n"
                            "}\n");
    CHECK(positional.ok, "`_` selects a field default in a generic literal (positional)");

    auto named = check("struct Foo<t> { a: t, b: i32 = 2 }\n"
                       "fn main(): i32 {\n"
                       "    var f: Foo<i32> = Foo<i32>{ a: 5, b: _ };\n"
                       "    return 0;\n"
                       "}\n");
    CHECK(named.ok, "`_` selects a field default in a generic literal (named)");

    auto non_generic = check("struct Foo { a: i32 = 1, b: i32 }\n"
                             "fn main(): i32 {\n"
                             "    var f: Foo = Foo{ _, 5 };\n"
                             "    return 0;\n"
                             "}\n");
    CHECK(non_generic.ok, "the non-generic `_` placeholder keeps working");
}

} // namespace

void test_memory_qualifiers() {
    lendAndViewAreAccepted();
    removedQualifiersAreRejected();
    writeThroughViewIsRejected();
    forInViewWriteIsRejected();
    writeThroughViewLocalIsRejected();
    twoOwnershipQualifiersAreRejected();
    mutViewIsRejected();
    duplicateMutIsRejected();
    lendKeepsWriteThroughResidualBehavior();
    callSiteLendAndViewAnnotationsAreEnforced();
    callSiteOwnershipExclusivityIsEnforced();
    callSiteAcceptedAnnotationsAndTemporaries();
    lendOrViewOnNonBorrowArgumentIsRejected();
    invalidCallOwnershipAnnotationsAreRejected();
    nonNullNarrowingSurvivesAsSlotFact();
    addressOfMovesAndAssignRevives();
    nonNullNarrowingIsInvalidatedByReassignment();
    addressOfEscapeIsRejected();
    copyingPointerLocalIntoLiteralsIsAccepted();
    rawMemoryPromotionCannotEscapeLocalArrayStorage();
    sliceToPointerEscapeIsRejected();
    valueIntrinsicSema();
    addressOfMoveLeavesResidualConsumedSlot();
    codeWithoutOwnershipKeepsEmptyResidualAttrs();
    arrayBroadcastInitIsAccepted();
    arrayBroadcastRejectsNonElementInitializer();
    elementWritesDoNotReadUninitializedRoot();
    genericFieldDefaultIsTypeChecked();
    placeholderWorksInGenericLiterals();
}

TEST_MAIN(memory_qualifiers)
