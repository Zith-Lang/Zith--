# Open Contract And Beta-Scope Decisions

Date: 2026-12-27

This register contains one `##` section per local issue that needs an owner decision. Some sections are stale implementation-document references (`Opaque Tag Derivation In The Implementation Document`, `ZIRL Format Version Reference`) whose fix is a text rewrite once the owner confirms the code is the source. Not every section carries a `**Decision:**` line; the entries without one are noted in their own text.
It is an index, not a language decision or a release-candidate audit. The
compiler probes cited by the dossiers used a dirty worktree and do not
establish behavior on an approved beta candidate. No entry by itself
authorizes a contract change or compiler implementation.

Two entries below were **confirmed defects**, not open contract questions:
[homonym type identity](#homonym-type-identity) and
[imported enum value hang](#imported-enum-value-hang). They were found while
running the ABI/identity acceptance track on the `abi-acceptance` worktree and
were reproduced on the main checkout binary (revision `16557267`), so they are
pre-existing. Homonym type identity is now resolved; the imported enum value
hang still needs an owner decision on the resolution rule, but its defect
status is already established.

## Alias-Qualified Trait Bounds

**Question:** Are bounds such as `T: cv.Convert<i32>` part of the beta import
contract?

**Evidence:** A local two-module probe passes the direct-import form and
fails the alias-qualified form with `E2001`. This is a narrow name-resolution
failure, not a general imported-bound failure or a confirmed beta defect.

**Decision:** Decide whether the spelling is supported on the approved import
surface. If yes, retain a passing direct-import case and add alias-qualified
resolution and dispatch coverage. If no, document the boundary before
publication.

**Dossier:** [Alias-qualified trait bounds](alias-qualified-trait-bounds.md).

## Expected-Result Generic Inference

**Question:** Does expected-result inference belong in the canonical Zith--
contract?

**Evidence:** Status and focused tests describe inference from binding
annotations and declared returns, including weak unsuffixed literal
precedence. The canonical spec and implementation guide describe
optional-coercion inference instead. This is a documentation and contract
discrepancy, not an implementation request by itself.

**Decision:** Decide whether to retain this behavior in the contract. If
retained, document its contexts, literal precedence, and propagation limits.

**Dossier:** [Expected-result inference](expected-result-generic-inference.md).

## Function Overload Selection

**Question:** Do the detailed overload-selection rules in the Zith chapter
also define Zith-- behavior, or must the canonical Zith-- contract define its
selection rules independently?

**Evidence:** Roadmap feature F-33 records overloading as working with
selection by arity and parameter types. The canonical Zith-- specification
lists `E2007` for no matching overload and `E2008` for ambiguity, but does not
define the complete candidate-selection rules in the inspected section.
`docs/05-functions.md:100-145` gives more detail, while
`docs/Zith-spec.md:119-135` explicitly excludes its chapters as authority for
Zith--.

**Decision:** Establish whether those detailed rules are part of the Zith--
contract. If retained, link or restate the accepted rules in the canonical
specification. Otherwise, define the intended Zith-- selection rules without
relying on the separate Zith chapter.

**Dossier:** [Function overload selection](function-overload-selection-contract.md).

## Optional And Slice Blanket Owners

**Question:** Do `?T` and `[]T` denote blanket trait owners or concrete type
forms?

**Evidence:** The spec names these forms but demonstrates concrete owners.
Local probes for `implement ?T` and `implement []T` fail with `E2001`, while
concrete optional and slice conformance is tested. This is unresolved contract
scope, not a confirmed defect.

**Decision:** Decide whether owners are concrete-only or blanket patterns. If
blanket patterns are intended, define binding, conformance, and overlap
behavior before implementation.

**Dossier:** [Optional and slice blanket owners](optional-slice-blanket-owners.md).

## Deferred Named-Block Beta Scope

**Question:** Do deferred named blocks belong to any beta route?

**Evidence:** ADR-0074 accepts the design, while implementation status marks it
`Spec only`. The audit has not established a dependency from beta-facing
claims, examples, or first-use tasks.

**Decision:** Check those beta materials. If none depend on the feature,
retain its post-beta status and document the limitation. If a route depends on
it, remove that dependency or approve a separate implementation task.

**Dossier:** [Deferred named-block beta scope](deferred-named-blocks-beta-scope.md).

## Pack Spread In `also`

**Question:** Does observing pack spread in `also` belong to the beta surface?

**Evidence:** ADR-0055 accepts read-only borrowing of expanded pack members in
`also` and records that rule as incomplete. No approved beta-route dependency
has been established.

**Decision:** Keep it post-beta unless an approved route depends on it. If
included, specify the acceptance boundary and add positive and negative borrow
tests.

**Dossier:** [Pack spread in `also`](observing-pack-spread.md).

## Dynamic Trait Requirement Visibility

**Question:** Which imported trait defaults and dynamic requirements are
visible to a call site?

**Evidence:** Ordinary method lookup follows visible imports and aliases,
while dynamic lowering still scans loaded modules. No incorrect dispatch has
been reproduced. This is an unresolved visibility rule, not a confirmed
dispatch bug.

**Decision:** Approve the visibility rule before changing lookup. Then test
valid local/imported cases and prove unrelated loaded modules cannot supply
dynamic requirements or vtable methods.

**Dossier:** [Dynamic trait requirement visibility](trait-dynamic-requirement-visibility.md).

## Homonym Type Identity

**Question:** When two loaded modules export the same type name, does a bare
reference resolve, refuse, or stay module-qualified?

**Evidence:** Confirmed defect. Two same-named public structs in two modules
collapse to one canonical id, so a generic call through the shadowed owner runs
the wrong implementation (`a.go<f64>(0.0) + b.go<f64>(0.0)` returns `22`, not
`33`) and `@canonicalType` reports the two types equal. Reproduced on the main
checkout binary (`16557267`); the stdlib repeats type names across modules
(`HashMap`/`Entry`, `IoError`, `Result`), so it is a latent hazard for any
consumer that loads both members of a pair.

**Decision:** Keep names module-qualified, never collapse. The HIR type
registry now keys a named type by (defining module, name) in addition to the
bare name, and the enum and union declaration arms stamp the defining module on
the fresh id the way the struct arm already did. Two same-named types from two
modules get distinct ids and distinct canonical ids, so a generic call through
each owner runs its own implementation. Regression coverage in
`tests/test-cache.cpp` and `tests/test-codegen.cpp` asserts the distinct
canonical ids, the module-scoped dispatch, and the reified-union member match.

**Dossier:** [Homonym type identity](homonym-type-identity.md).

## Imported Enum Value Hang

**Question:** None (confirmed defect). Fix the non-terminating compile before
any contract question.

**Evidence:** `import lib` + `let c = lib.Color.Red;` (a **qualified** imported
enum access with no binding annotation) hangs `zithc build`/`run` at ~99% CPU;
`zithc check` passes. Annotating (`let c: lib.Color = …`), discarding (`_ = …`),
or bringing the enum in with `from` (bare name) avoids it. Reproduced on the
main checkout binary (`16557267`). No stdlib module uses the qualified form, so
the stdlib is not broken by this trigger; it is a general hazard for qualified
enum access.

**Decision:** Make the compile terminate; decide separately whether an
ambiguous imported enum type is an error. Regression coverage must run the CLI
under a timeout so a hang fails instead of hanging the suite.

**Dossier:** [Imported enum value hang](imported-enum-value-hang.md).

## `lend` On A `dyn Trait` Argument Drops The Mutation

**Question:** None (confirmed defect). An explicit `lend` annotation on an
argument whose parameter is a `dyn Trait` is accepted and silently discards the
mutation. The owner rule: `lend x` where the parameter is an immutable `dyn
Trait` must be an error or a warning, never a silent no-op.

**Evidence:** With `fn cool(s: dyn Sink)` and a `Sink` whose receiver mutates
the value, `cool(lend b)` passes `check` and `run` returns `0` (the mutation is
lost), while `cool(b)` returns `1` (the mutation is kept). A `view dyn Sink`
parameter is a real borrow parameter and reports `E4005` for the wrong
annotation; the `dyn Sink` parameter is not (`isBorrowParamType`,
`src/sema/sema-type.cpp:341`), so `checkOwnershipCoercion`
(`src/sema/sema-type.cpp:406`) returns early and never validates the annotation.
Reproduced on `build/zithc` (main checkout).

**Decision:** Choose error or warning for the annotation on a non-borrow
parameter. An error uses a new SRA-range code after `PointerEscapesScope =
4008`; a warning must still be reported, because the mutation is dropped.
Regression coverage asserts the diagnostic at check time and the mutation at
run time.

**Dossier:** [lend to dyn loses mutability](lend-to-dyn-loses-mutability.md).

## Generic Overloads By Arity

**Question:** Do same-name generic functions that differ only in parameter
count belong to the beta contract?

**Evidence:** `fn gen<T>(a: T)` plus `fn gen<T>(a: T, b: T)` fail at the call
site with `E2007: function call arity mismatch`; the same two functions without
generics pass. `docs/impl-status.md:69` claims overloading by parameter count
and types works (F-33) without qualifying generics, and the roadmap Step 2
lists "generic argument arity" as a coverage case.

**Decision:** If in contract, it is a defect (the symbol identity already
encodes argument count). If out, document the boundary and restate the roadmap
coverage case as the arity of a single generic function's arguments.

**Dossier:** [Generic overloads by arity](generic-arity-overload.md).

The resolved named-block exit decision is not part of this register. See
[`named-block-break-contract.md`](named-block-break-contract.md) for the
2026-12-26 post-beta disposition.

## Checked Array And Slice Indexing

**Question:** Is the checked and `raw` array/slice indexing behavior recorded
in implementation status part of the approved Zith-- contract?

**Evidence:** Status records checked indexing as optional with bounds checks
and `raw` indexing as unchecked. The inspected Zith-- specification passages
do not define the complete rule. Zith-only chapters contain analogous
descriptions, but they are not normative for Zith--. No implementation defect
has been established.

**Decision:** If this behavior is retained as part of the contract, define
checked result types, bounds behavior, slice-range behavior, and the `raw`
boundary. Otherwise, clarify that status does not promise these semantics.
This is not an implementation request.

**Dossier:** [Checked array and slice indexing](array-slice-indexing-contract.md).

## Named Packs And Positional Conversion

**Question:** Which named-pack, positional-indexing, and positional-conversion
behaviors in implementation status are part of the approved Zith-- contract?

**Evidence:** The canonical specification and ADR-0061 define pack expansion
in call argument lists. The inspected passages do not fully define the
separate status claims for named pack types and positional coercion. The
Zith-only pack chapter is not normative for Zith--. No implementation defect
has been established.

**Decision:** Decide whether the named-pack and positional-conversion behavior
is part of the contract. If retained, specify the member naming, indexing,
destructuring, and compatibility rules. Do not prescribe compiler work as the
decision.

**Dossier:** [Named packs and positional conversion](pack-value-contract.md).

## Module-Depth Visibility

**Question:** Do top-level declarations support `mod(N)` and `mod(..)` with
the same depth rule as struct fields, or are depth modifiers field-only?

**Evidence:** The canonical specification says field depth modifiers have the
same meaning as the modifiers used for declarations, and implementation status
claims depth visibility for both declarations and fields. The current
top-level parser handles bare `mod` but does not parse a depth argument. The
field parser stores `modDepth`, and field sema consumes that metadata. Existing
frontend coverage checks bare top-level `mod` and depth modifiers on fields,
not depth modifiers on declarations. This confirms a status and implementation
mismatch, but it does not decide which contract is intended.

**Decision:** Decide whether declaration depth is part of the Zith-- contract.
If retained, define the declaration visibility rule in the canonical spec and
align implementation status with verified support. If it is field-only,
clarify the spec, status, implementation guide, and memory note. Do not treat
this audit as authorization to change compiler behavior.

**Dossier:** [Module-depth visibility](module-depth-visibility-contract.md).

## Soon String Contract And UTF-8 Proposal

**Question:** Does the counted UTF-8 `String` proposal replace the accepted
owning byte-string contract for `soon/string`?

**Evidence:** ADR-0068 is accepted and defines `stdlib/soon/string.zithm` as
an owning, heap-backed byte string with `ABI-STRING-*` identifiers. ADR-0077
is superseded by ADR-0075 and ADR-0076, which are both `proposed`. ADR-0077
states that the counted UTF-8 `String` contract and its conflict with ADR-0068
remain unresolved and that ADR-0068 must not change until a replacement is
accepted. `docs/impl-status.md` has no dedicated `soon/string` row.

**Decision:** Accept or reject the ADR-0075/0076 `String` replacement. If it
is accepted, supersede ADR-0068 explicitly and align the implementation
status row and ABI identifiers. If it is rejected, record ADR-0068 as the
sole contract and retire the proposal references.

**Dossier:** [Soon string contract conflict](soon-string-contract-conflict.md).

## Catch Observation Scope

**Question:** Is `catch` (observation of operation failures without replacing
the control-flow continuation) part of the Zith-- contract?

**Evidence:** ADR-0073 has `Status: accepted` and no scope qualifier. It
supersedes the `fail`/`catch` distinction in ADR-0030, which is
`accepted for the full-Zith specification`. `docs/roadmap.md:22` marks F-11
as `Spec only`, `docs/roadmap.md:99` and `docs/Zith--.md:1579` place
`catch`/`with`/`throw` outside Zith--, and `docs/impl-status.md:195` only
points to `08-error-handling.md`, with no Zith-- row. No status row or test
establishes Zith-- behavior for `catch`.

**Decision:** Decide whether ADR-0073 applies to Zith-- or only to full Zith.
If Zith--, add a scope qualifier to the ADR, a status row, and roadmap
and contract wording, then fix the F-11 and `Zith--.md` exclusion. If
full-Zith only, add the scope qualifier to ADR-0073 and state it explicitly
in the ADR index. No implementation request is made by this entry.

**Dossier:** [Dossier file](catch-observation-scope.md). The evidence above is the source.

## Cache ABI Mismatch Severity (W6001)

**Question:** Is a well-formed cached artifact with an incompatible compiler
ABI revision reported as a warning (`W6001`, as the Zith-- contract says) or
as a note (as `docs/impl-status.md` says)?

**Evidence:** `docs/Zith--.md:1346` and `:1415` say the artifact is rejected
with diagnostic `W6001`. `docs/impl-status.md:250` says it "is reported as a
note and rebuilt". The catalogue in `src/diagnostics/error-codes.cpp` gives
`CacheAbiVersionMismatch` severity `W`, but `src/session/persistent-cache.cpp:103`
emits it with `Severity::Note`. `tests/test-cache.cpp:2247-2268` asserts the code
only, not the severity. ADR-0066 D4 does not name the severity.

**Decision:** Choose the severity. If `Note`, change the contract text and the
catalogue entry. If `Warning`, change the emitter and add a severity assertion
to `test-cache`. No compiler change is made by this entry.

**Dossier:** [Dossier file](cache-abi-mismatch-severity-w6001.md). The evidence above is the source.

## Removed Binding Keywords Diagnostics

**Question:** Which diagnostic code applies when the removed keywords `mut`,
`share`, `unique` and `belong` are used as statements?

**Evidence:** The "Restrições Removidas" table in `docs/Zith--.md:1457-1472`
lists `mut` as a qualifier, `unique`/`share`/`belong` as removed features, all
with `E2010`. Probed with the current `build/zithc --no-cache check`:
`mut x: i32 = 1;` as a statement gives `E0001 expected an expression`;
`share y = x;` and `unique y = x;` and `belong y = x;` as statements give
`E2001 unknown identifier`. `mut` as a parameter qualifier gives `E2010`.
`docs/impl-status.md:108` lists `mut`, `share` and `belong` as
"Working (lend/view slice)" in the memory-qualifiers row, which conflicts with
the removal table.

**Decision:** Decide the expected code and the status for each removed keyword.
Either the contract adopts the current `E0001`/`E2001` results and the table
is corrected, or the compiler emits `E2010` for statement forms and a test
pins it. Also decide whether `impl-status` lists these keywords as Working or
as removed.

**Dossier:** [Dossier file](removed-binding-keywords-diagnostics.md). The evidence above is the source.

## Unresolved Import Diagnostic Text

**Question:** Is the unresolved-import diagnostic the text the Zith-- contract
gives, or the text the compiler and its tests currently emit?

**Evidence:** `docs/Zith--.md:1449` and `docs/Zith---implementation.md:582`
give `could not resolve import 'foo'; missing generic module or matching
platform variant`. The compiler emits `E1006 could not find module 'nosuch';
check its spelling, path, and configured import roots, or add a generic module
or a platform variant matching the target` (`src/session/frontend-context.cpp:154`,
`:159`). `tests/test-frontend-context.cpp:754` and `tests/test-wasm-playground.cpp:117`
pin the `could not find module` prefix, and `docs/beta-module-list.md:54` also
quotes it.

**Decision:** Choose the public text. If the contract wording stands, change
the emitter and the tests that pin it. If the compiler wording stands, update
the two contract sections and keep the code.

**Dossier:** [Dossier file](unresolved-import-diagnostic-text.md). The evidence above is the source.

## Raw Macro Example Calls A Function

**Question:** Does the Zith-- contract example `raw macro dbg(x) { @println(x) }`
mark a valid use, or is `println` (a function) not callable through `@name(...)`?

**Evidence:** `docs/Zith--.md:1360-1361` marks the example `// Aceite`. `println`
is a function in `stdlib/std/io/console.zithm:343` and `:357`, and
`docs/Zith--.md:140-155` documents it as a function. A program that imports
`from std/io/console{println}` and calls `@dbg("hi")` still fails with
`E2011 in expansion of macro 'dbg': unknown macro 'println'` (probed with the
current `build/zithc --no-cache check`). Macro calls use `@name(...)`, and no
macro named `println` exists.

**Decision:** Decide the example's meaning. If the contract keeps it as an
accepted example, the compiler must resolve `@name(...)` to functions in
macro bodies, or the example is rewritten to call a macro. If it was meant
as a function call, the example is rewritten to `println(x)` and the `@` is
removed.

**Dossier:** [Dossier file](raw-macro-example-calls-a-function.md). The evidence above is the source.

## Raw Marker On A Safe External Alias

**Question:** Is a `raw` marker on a call to a `#[safe]` external-symbol alias
an error, or is it accepted?

**Evidence:** `docs/Zith--.md:1034-1045` (the "`raw fn`" section) says a
`#[safe]` alias "pode dispensar o marcador e suprimir o warning nessa alias" and
that applying `raw` to a normal function "também é um erro", with no statement
about a `#[safe]` alias that is called with `raw`. `docs/impl-status.md:77`
says `#[safe]` "suppresses both the marker requirement and the C-boundary
warning", also silent on a `raw` call. Probed with `build/zithc --no-cache check`:
`#[safe] fn auditedAdd(...) = extern c_add;` called as `raw auditedAdd(1, 2)`
gives `E2010 raw marker used on a non-raw call to 'auditedAdd'`; the same call
without `raw` passes with no warning.

**Decision:** Decide whether a `raw` call to a `#[safe]` alias is rejected
(keep the compiler, and state this in the contract and status) or accepted
(change the compiler and add a test). No implementation request is made by this
entry.

**Dossier:** [Dossier file](raw-marker-on-a-safe-external-alias.md). The evidence above is the source.

## Raw Cast Inside A Narrowed Tagged-Union Branch

**Question:** Inside an `if (u is A)` branch, is `raw u as A` allowed, as the
contract's "use `raw f as Tipo` to extract outside that context" implies, or is
it rejected?

**Evidence:** `docs/Zith--.md:1273` says `is Tipo` narrows the tested local
inside the branch "sem `as`", and that extracting a tagged member "fora desse
contexto exige `raw f as Tipo`". Probed with `build/zithc --no-cache check`
on `union U { A, bool }`: `let a: A = u;` inside `if (u is A)` passes;
`let a: A = raw u as A;` outside any branch passes; the same `raw u as A`
inside the branch gives `E3003 'as' supports numeric conversions and 'raw opaque'
pointer conversions`. Outside the branch, `u as A` gives `E3003` with the hint
`use 'raw f as Member' to bypass the tag check`, which names the form the
contract uses.

**Decision:** Decide whether the raw extraction is valid inside a narrowed branch.
If it is valid, the compiler must accept it and a test pins it. If it is not, the
contract must say that the narrowed branch uses the plain assignment and that
`raw as` is only for outside it, and the hint in the diagnostic must match.

**Dossier:** [Dossier file](raw-cast-inside-a-narrowed-tagged-union-branch.md). The evidence above is the source.

## Mut As A Call Argument Annotation

**Question:** `docs/Zith--.md:1243` says `mut` in call-argument position is
rejected with `E4007 InvalidCallOwnership`. The compiler rejects `f(mut q)` earlier
with `E0001 expected ')'`, so the parser never reaches the ownership check.

**Evidence:** probe `fn f(x: i32): i32 { x }` with `let r = f(mut q);` gives
`E0001 expected ')'` at the `mut` token. The same call with `share q` gives
`E4007` as the contract says. `unique`, `share` and `belong` in argument position
match the contract, so only `mut` differs.

**Decision:** Decide whether `mut` in call argument position is a parse-level
rejection (then the contract should name `E0001`, or the parser should emit
`E4007` for that token) or an ownership-level rejection (then the parser must
accept the token and sema must emit `E4007`). The owner chooses the diagnostic
code; the compiler change follows that choice.

**Dossier:** probe `/tmp/zprobe/own/x5.zithm` and `/tmp/zprobe/own/x6.zithm`. Dossier file: [Mut as a call argument](mut-as-a-call-argument-annotation.md).

## Opaque Tag Derivation In The Implementation Document

**Question:** How is the runtime opaque tag assigned? The contract
(`docs/Zith--.md`, "Registry durável e fingerprint") and ADR-0066 say the tag is
assigned from the durable `canonical-any` registry in canonical-id order. The
implementation document (`docs/Zith---implementation.md`, "Opaque tagged", around
line 517) says the typeId is "derivado de `moduleNamespace + ":" + HIR TypeId`
com FNV-1a" and "não há vtable nem registry global nesta iteração".

**Evidence:** `src/sema/hir-lower-types.cpp:631` `runtimeTagForCanonicalType` records
the canonical id and returns a placeholder 0. `resolveCanonicalTags` sorts the
requested ids with `cache::CanonicalIdLess`, assigns tags in that batch, and uses
`cache_store_` (the durable registry). `src/cache/cache.cpp:193` names the
`canonical-any` file. The FNV-1a in the code is the 64-bit fingerprint of the tag
listing (`cache.cpp:159-172`) and the 32-bit path hash, not the typeId derivation.
So the contract and the code agree, and the implementation document is stale.

**Decision:** No owner choice is needed on behaviour. The owner should confirm that
the implementation document is to be rewritten to the registry model (this is a
documentation fix, recorded here so it is not lost). Until then the contract is the
source of truth, per `AGENTS.md`.

**Dossier:** `src/sema/hir-lower-types.cpp:625-650`, `src/sema/hir-lower-expr-value.cpp:875,1806`. Dossier file: [Opaque tag derivation](opaque-tag-derivation-in-the-implementation-document.md).

## ZIRL Format Version Reference

**Question:** Which version constant describes the ZIRL format?

**Evidence:** `docs/Zith---implementation.md:580` says "A versão de formato ZIRL está em 17
(`kFormatVersion` em `src/zirl/zirl-header.hpp`)". `src/zirl/zirl-header.hpp` has no
`kFormatVersion`. It has `kContainerVersion = 25` (line 28, with the history comments for
versions 20 to 25) and `kCompilerAbiVersion = 1` (ADR-0066 D4). The implementation text
is stale; the code is the source.

**Decision:** No owner choice on behaviour. The owner confirms the rewrite of the
implementation text to `kContainerVersion` and the compiler ABI revision. Recorded so the
stale constant is not copied into other docs.

**Dossier:** `src/zirl/zirl-header.hpp:18-36`. Dossier file: [ZIRL format version reference](zirl-format-version-reference.md).

## Control Pipeline Stage Whose Branch Calls A Function

**Question:** The implementation document (`docs/Zith---implementation.md`, "Pipelines
`|>` e `also`") says `if`, `when`/`match` and `for` are supported pipeline stages and that
"o resultado do estágio `|>` é o resultado normal da expressão de controlo". Does a branch
whose value is a call, `f(it)`, produce that result?

**Evidence:** `build/zithc --no-cache check` on
`fn f(x: i32): i32 { x }` with `let y = 3 |> if (true) { it } else { it };` passes
(`/tmp/zprobe/own/p7.zithm`), and `let y = 3 |> f(it);` passes (`p8.zithm`). With
`var y = 3; y = 3 |> if (true) { f(it) } else { f(it) };` the same check gives
`E2026 call result must be used or discarded with '_ = call();'` at the first `f(it)`
(`p9.zithm`). The branch value is consumed by the assignment, so the message seems to
treat the branch as a discarded statement.

**Decision:** Decide whether a control stage branch that ends in a call must yield the
call's value (then the compiler must accept `p9` and a test pins it), or whether the branch
must end in a non-call value and the document must say so. The owner also confirms the
`E2026` text for this position. No compiler change in this entry.

**Dossier:** `/tmp/zprobe/own/p7.zithm`, `p8.zithm`, `p9.zithm`. Dossier file: [Control pipeline stage](control-pipeline-stage-whose-branch-calls-a-function.md).

**Wider reach (2026-12-27):** the same `E2026` also fires outside any pipeline: `var b: i32 = if (4 > 2) { id(4) } else { 0 };` with `fn id(x: i32): i32` gives `E2026` at `id(4)` (`u1.zithm`). So the question is not specific to `|>`/`also` stages. `var b: i32 = 4 |> id(it);` passes. A stage `if`/`when` whose branch is `id(it)` gives `E2026` too (`t2`, `t3`). The rule in `docs/Zith--.md` ("Resultados de call não-void usados como expression statement") covers statements, not the value of a block that is the value of an expression. The decision above must cover both forms.

## C Runtime Surface Versus External-Call Boundary

**Question:** Do calls to the `c/...` runtime surface (`from c/string`, `from c/stdlib`, `from c/io`) need the `raw` marker and emit `W2031`, like calls to functions imported from `import "file.h"`?

**Evidence:** The contract requires `raw` and `W2031` for every function imported from a C header (`docs/Zith--.md:1063-1064`, `1410`) and `impl-status.md:181` says every imported function call requires `raw`. Probes with `import "fixture.h"` match that: an unmarked call gives `E2030` and `W2031`, and a marked call gives `W2031`. A call to `strlen` through `from c/string` gives neither diagnostic, and `raw strlen` gives `E2010`. The contract's `c/...` section (`docs/Zith--.md:127-140`) describes the libc surface without saying whether it is exempt from the boundary rule.

**Decision:** Decide whether the `c/...` runtime surface is an external-call boundary. If it is, the code must require `raw` and warn for `c/...` calls, and the stdlib call sites must be updated. If it is exempt, the contract must say so and name the reason.

**Dossier:** [C runtime surface](c-runtime-surface-versus-external-call-boundary.md). Probes were run in `/tmp/zprobe/own/`.

## Allocator Contract Status And Open make/release Defaults

**Question:** Is the ADR-0010 allocator surface (`InPlace`, `new`/`delete`, `make`/`release`) an accepted contract, and which parts of it are still open?

**Evidence:** `docs/adr/0010-allocator-inplace-drop.md` says `Status: proposed`, while its body says the allocator surface "now ships" and that `new`/`delete` is "implemented today". `docs/20-standard-library.md:226` and `docs/adr/0076-stdlib-allocators-chunks-and-collections.md:77` call ADR-0010 "the recorded decision". `docs/impl-status.md:56` marks Stdlib allocation as Working. `stdlib/soon/memory/allocators/allocator.zithm:27-30` defines `make`/`release` as trait defaults, and `stdlib/soon/new.zithm` holds `InPlace`. ADR-0076 says its refinements apply "only if accepted". The `new`/`delete` pair runs in `test-codegen`.

**Decision:** Owner must decide whether ADR-0010 is accepted (and its status line set to match), and whether the `make`/`release` defaults and opaque pack destructuring are part of the accepted contract or stay open. Until then the status label and the three documents that cite ADR-0010 as recorded decision disagree.

**Dossier:** [Allocator contract status](allocator-contract-status-and-open-make-release-defaults.md). The audit report keeps the full read in `docs/research/documentation-reconciliation-audit.md` (ADR-0010 entries, 2026-12-27).

## Generic ABI Delta Still Says "Release Blocker"

**Question:** Does the pending delta `docs/deltas/generic-abi-type-identity.md` (`Status: review`) still propose text that contradicts the accepted ADR-0066 and the canonical documents?

**Evidence:** `docs/adr/0066-module-abi-and-runtime-type-identity.md` is `Status: accepted. Implemented and validated on the beta target (Linux x86-64).` `docs/Zith--.md:10-13` and `docs/impl-status.md:13, 54, 250, 296` say the same. The delta's `docs/impl-status.md#functions--bindings` change still adds a row `Generic ABI and runtime type identity | **Release blocker**` with text "generic linkage names can collide", and its `docs/Zith--.md#objetivo` change describes the module ABI as future work. Neither the row nor the "Release blocker" label exists in `impl-status.md`. The code has the D5 fingerprint (`src/zirl/zirl-header.hpp:94-109`, FNV-1a-64), the `.zith-identity` registry (`src/cache/cache-paths.hpp`), and the `component` field-order hashing (`src/types/type-canonical.cpp:330`). `docs/plans/zith-minusminus-beta-roadmap.md:36,536` asks to keep the delta in `review` and to record any delta-to-ADR discrepancy for owner review.

**Decision:** Owner must decide whether the delta is rewritten to match ADR-0066 (accepted and implemented, with the beta acceptance gate as the only remaining condition) or dropped in favor of the ADR. The delta's `Release blocker` row must not be imported as written.

**Dossier:** [Generic ABI delta](generic-abi-delta-still-says-release-blocker.md). The delta itself is the working draft; the audit report keeps the read (2026-12-27 pass).

**Update (2026-12-28):** the delta also has uncommitted edits in the worktree, by another author, that remove its "Open Decisions" section (D1-D6). ADR-0066 says it finalises those decisions, so the removal is not itself a contradiction, but the removed text is the only place the D1-D6 rationale is written. The edit is preserved and not reverted. The owner should confirm whether the removal is intended before the delta is committed.

## Dynamic Interface Term Versus `dyn Interface` Contract

**Question:** Is `dyn Interface` a supported Zith-- surface, and does the shared glossary's avoid-term rule still hold?

**Evidence:** `CONTEXT.md:214-216` defines **Zith-- interface** as "a structural static contract ... satisfied automatically" and lists `dynamic interface` under `_Avoid_`. `docs/Zith--.md:293-296` states that `dyn Trait` and `dyn Interface` are supported in `main`, with a methods-only public surface, a fat pointer carrying the data pointer and the trait/interface vtable, and `?dyn Interface` (`docs/Zith--.md:321`). The contract and the glossary therefore name the same feature differently, and the glossary's "static" wording does not mention the dynamic form.

**Decision:** Owner must decide whether `dyn Interface` is a Zith-- term (then `CONTEXT.md` must define it and drop it from `_Avoid_`) or the contract's wording changes. The glossary is not edited by this reconciliation.

**Dossier:** [Dynamic interface term](dynamic-interface-term-versus-dyn-interface-contract.md). Recorded from the 2026-12-27 pass over `CONTEXT.md`.

## Formatable Type Set In The Contract Versus The Stdlib

**Question:** Which types implement `Formatable` in Zith--, and does the contract list the full set?

**Evidence:** `docs/Zith--.md:1538` says `Formatable` is "actualmente disponível para `[]char`, `bool`, `f32`, `f64`, `u32`, `i32` e `*char`" (seven types). `stdlib/std/io/format.zithm:361-409` implements `Formatable` for those seven plus `u64` and `i64` (nine `implement ... as Formatable` blocks). `docs/impl-status.md:55` says only "`Formatable`" without a type list. The `assertEq`/`assertNe` text in the contract depends on the same list.

**Decision:** Owner must decide whether `u64` and `i64` are part of the Zith-- contract (then `docs/Zith--.md:1538` is extended and `impl-status.md` may name the set) or the stdlib implementations are treated as beyond the contract and documented as such. The reconciliation does not change the list.

**Dossier:** [Formatable type set](formatable-type-set-in-the-contract-versus-the-stdlib.md). Recorded from the 2026-12-27 pass over `docs/Zith--.md` "Já implementado".

## Void Function Ending In A Value Expression Statement

**Question:** Is a `void` function allowed to end with an expression statement that produces a value, as `docs/Zith--.md` says it is not?

**Evidence:** `docs/Zith--.md:1506-1508` says a `void` function "não pode terminar com uma expression statement que produza valor e não seja assignment, call ou dock call; deve usar `_ = expr;` ou declarar um tipo de retorno". The compiler accepts both `fn v(x: i32) { x + 2; }` and `fn v(x: i32) { x; }` followed by `v(1);` (`zithc check` reports `[ok] check passed`). The same compiler rejects a plain non-void call statement with `E2026` (`tests/test-frontend-modern-pipeline.cpp:201`), so the discard rule is enforced for calls but not for other value expressions in `void` bodies. `docs/impl-status.md` does not state this rule, and no test covers a `void` body ending in a value expression.

**Decision:** Owner must decide whether the rule is enforced (the compiler must reject a value expression statement in a `void` body and the test must cover it) or the contract's sentence is dropped. Neither the code nor the contract is changed by the reconciliation.

**Dossier:** [Void value-expression statement](void-function-ending-in-a-value-expression-statement.md). Recorded from the 2026-12-27 pass over `docs/Zith--.md` "Já implementado".

## Standard Library Listed As A Project Dependency

**Question:** Is `std = "bundled"` a valid `[dependencies]` entry in `ZithProject.toml`?

**Evidence:** `docs/19-project-config.md:27-28` documents `[dependencies]` with `std = "bundled"` as the configuration. `zithc check` on a project containing that entry fails with `[error] invalid package manifest: std is bundled with the compiler and cannot be a package dependency`. `zithc deps list` on the same project prints `[ok] 1 dependencies: std = "bundled"`. `docs/plans/package-manager.md` ("Estado Atual") says the confirmed design treats `std` as part of the compiler distribution, not as a normal dependency, and that the configuration doc "será alinhada quando a implementação do gestor for integrada".

**Decision:** Owner must decide whether `std` is (a) removed from `[dependencies]` in the doc and the manifest examples, with the compiler accepting no `std` entry, or (b) accepted as a bundled marker that `check` allows. The compiler and `deps list` currently disagree with each other. No change in this entry.

**Dossier:** Probe project in `/tmp/zprobe/own/bd` (removed after the run; reproduce with a `ZithProject.toml` containing `[dependencies]` and `std = "bundled"`). Dossier file: [Standard library as a dependency](standard-library-listed-as-a-project-dependency.md).

## Imported Trait Conformance Skips Signature Checks

**Question:** Does `implement T as Trait` check method signatures when `Trait` is imported from the standard library (`from std/io/format`)?

**Evidence:** With a local trait, `trait Req { fn go(self, dest: lend i32): i32; }` and `implement S as Req { fn go(self, dest: lend i32): i64 {...} }`, `zithc check` reports `E2022` ("method 'go' does not match trait 'Req' requirement signature"). With `Formatable` from `from std/io/format` (`fn format(self, dest: lend FormatBuffer): IoError;`), the same kind of mismatch passes `check`: a return type of `i32` instead of `IoError` passes, a wrong arity (`fn format(self): IoError`) passes, and an extra method not in the trait passes. Both `zithc check` runs were `[ok] check passed`. `tests/test-trait-conformance.cpp` covers `E2022` only for local traits. No test covers an imported trait. `memory/stdlib-io-format.md` says `self: view Self` is rejected with `E2022`; a probe shows `implement S as Formatable` with `fn format(self: view Self, ...)` passes, so that note claim is also contradicted.

**Decision:** Owner must confirm that conformance of imported traits is in the contract. If yes, the compiler must check imported trait requirements like local ones and a regression test must cover it. The `memory/stdlib-io-format.md` sentence about `E2022` must be corrected either way. No code or contract change in this reconciliation.

**Dossier:** Probe files were in `/tmp/zprobe/io2` (removed after the run). Reproduce with `from std/io/format` plus `implement S as Formatable` with a wrong return type. Dossier file: [Imported trait conformance](imported-trait-conformance-skips-signature-checks.md).

## Full-Zith NRA Spec Still Defines MultiWrite And NRA-11

**Question:** Does the full-Zith NRA source of truth still allow `MultiWrite` and the old NRA-11 rule, or does ADR-0065 replace them?

**Evidence:** `docs/nra-spec.md` (status `draft`, "source of truth for the full-Zith NRA design") defines `MultiWrite` (line 134, lock-based with `.sync()`), `SyncWrite` (line 135), and NRA-11 (line 178: writes to a resource reachable from another flow require `MultiWrite` or `SyncWrite`). `docs/adr/0065-atomic-writers-and-region-carrying-unbounded-threads.md` (status `proposed`) states that `MultiWrite` is removed, that atomics are the only multi-writer mechanism, and that NRA-11 is restated to an atomic-only rule plus a new NRA-13. `memory/weak-identity-and-atomic-writers.md` follows ADR-0065. No `Atomic<`, `MultiWrite`, `.hold()`, or `grant` symbol exists in `src/`, `tests/`, `stdlib/`, or `examples/`, so the compiler is not affected. `docs/adr/0035-nra-thread-separation-supersedes-forkcount.md` and `0056` are `accepted` but also say "Nothing in this decision is implemented".

**Decision:** Owner must decide whether ADR-0065 supersedes the NRA spec's `MultiWrite`/NRA-11 text, then update `docs/nra-spec.md` to match (or mark ADR-0065 as not superseding). No change to the spec in this reconciliation. Zith-- is unaffected.

**Dossier:** [Full-Zith NRA spec](full-zith-nra-spec-still-defines-multiwrite-and-nra-11.md). Recorded from the 2026-12-28 pass over `memory/weak-identity-and-atomic-writers.md`.

## Branch Protocol Plan Keeps forkCount As Normative After The ADR-0035 Banner

**Question:** Does the full-Zith branch protocol plan still require the `forkCount` ownership counter, or has ADR-0035 removed it?

**Evidence:** `docs/plans/branch-protocol.md` has a banner (lines 9-13) saying the `forkCount` sections "no longer apply" and that there is no `forkCount` and no `MultiShare<T>`. Its section "NRA Contract" (lines 136-165) still says "Every `share` node that is passed to `fork` carries a `forkCount`" and defines the 0/1/>1 transition rules, and the "Terminology" table (line 42) and `detach` section (lines 126-132) use it. `docs/adr/0015-full-zith-thread-fork-merge.md:4` and `docs/adr/0035-nra-thread-separation-supersedes-forkcount.md` say `forkCount` is removed. `memory/branch-protocol-draft.md:44` follows ADR-0035. The compiler is not affected: no `forkCount` or `MultiShare` symbol exists in `src/`, `tests/`, `stdlib/`, or `examples/`.

**Decision:** Owner must decide whether to rewrite the `forkCount` sections of `docs/plans/branch-protocol.md` to the per-flow rule of ADR-0035 (the plan's own banner already says this), or to restore the counter and reopen ADR-0035. The banner alone is not enough while the normative section still states the old rule. No change in this reconciliation.

**Dossier:** [Branch protocol forkCount](branch-protocol-plan-keeps-forkcount-as-normative-after-the-adr-0035-banner.md). Recorded from the 2026-12-28 pass over `docs/adr/0035` and `docs/plans/branch-protocol.md`.

## Agents Guide Says LLVM-Less Builds Are Parser And Sema Only

**Question:** Does a build without LLVM run programs, or only check them?

**Evidence:** `AGENTS.md:42-43` says "LLVM remains optional for parser/sema-only local builds". The code and the other docs say otherwise. `src/cli/cmd/run.cpp:76-87` (`shouldUseVirtualMachine`) selects VM v2 when the build has no LLVM codegen (`ZITH_HAS_LLVM` undefined), and `docs/impl-status.md:218` says `zithc run` "through VM v2 ... when the build has no LLVM". ADR-0036 (`docs/adr/0036-remove-native-no-llvm-path.md`) says the native no-LLVM path was restored and VM v2 is the no-LLVM execution route. Probe on `build-nollvm/zithc` (`ZITH_HAS_LLVM:BOOL=OFF`): `check examples/loops-simple.zithm` gives `[ok] check passed`, and `run examples/loops-simple.zithm` runs and exits 12, which is the program's own return value.

**Decision:** Owner must confirm the wording. The likely fix is in `AGENTS.md`: a no-LLVM build runs through VM v2 and only the native codegen is absent. `AGENTS.md` is the agent guide and is not edited in this reconciliation. Until it is corrected, agents may skip `run` checks on no-LLVM builds that the code supports.

**Dossier:** Probe on `build-nollvm/zithc` (existing tree, not reconfigured). Reproduce with `build-nollvm/zithc --no-cache run examples/loops-simple.zithm`. Dossier file: [Agents guide LLVM claim](agents-guide-says-llvm-less-builds-are-parser-and-sema-only.md).

## Agent Guide MCP Commands Point At The Sibling Checkout

**Question:** Do the MCP registration commands in the agent guide point at the checkout that holds their scripts?

**Evidence:** `AGENTS.md:300-301` registers `rag-mcp.py` with `RAG_PROJECT_DIR=/home/diogo/Zith` and `RAG_INDEX_DIR=/home/diogo/Zith/.rag-index`, and runs `python3 /home/diogo/Zith/scripts/rag-mcp.py`. `docs/memsearch-mcp.md:63` runs `python3 /home/diogo/Zith/scripts/memsearch-mcp.py` with `MEMSEARCH_PROJECT_DIR=/home/diogo/Zith`. In this workspace `scripts/rag-mcp.py` and `scripts/memsearch-mcp.py` exist only under `/home/diogo/Zith--`; `/home/diogo/Zith/scripts/` has neither. `/home/diogo/Zith` is the sibling language checkout, not this compiler. Across `docs/` and `memory/` about 453 lines in 28 files use the `/home/diogo/Zith/` prefix, and most refer to code in this checkout.

**Decision:** Owner must decide which checkout the agent guide and the MCP docs should name, and then update `AGENTS.md` and `docs/memsearch-mcp.md` together. Either the commands use the `Zith--` path, or the sibling checkout gets these scripts. No change in this reconciliation.

**Dossier:** `rg -c "/home/diogo/Zith/" docs memory AGENTS.md` on the 2026-12-28 tree. Scripts located with `test -e` in both checkouts. Dossier file: [Agent guide MCP checkout](agent-guide-mcp-commands-point-at-the-sibling-checkout.md).

## Test Target test-sema Is Documented But Was Removed

**Question:** Does `test-sema`, which the agent guide and the implementation guide tell contributors to build and run, still exist?

**Evidence:** `tests/test-sema.cpp` was deleted in commit `b2c247c6` ("legacy librarie remove, fix on path literals", 2026-08-31), which removed 103 files, many of them legacy tests. No file `tests/*sema*` exists and no CMake target `test-sema` is registered (`ctest --test-dir build -N` lists 56 tests, none named `test-sema`). Still documented as runnable: `AGENTS.md:188-189` (`cmake --build build --target test-sema` and `./build/tests/test-sema`), `docs/Zith---implementation.md:874,889,890` (coverage claims attributed to `test-sema`), `memory/sema-literal-lowering-gotchas.md`. `memory/tests-and-defer-codegen.md` and `memory/sema-literal-lowering-gotchas.md` were corrected in this reconciliation to say the test is gone. `test-frontend`, `test-formatter`, `test-codegen` and `test-hir-lower-modern` are registered and exist.

**Decision:** Owner must decide whether the sema coverage moves to an existing or new registered target, or whether the claims attributed to `test-sema` are dropped. Then `AGENTS.md:188-189` and the implementation guide's coverage lines must name a target that exists. No code or test change in this reconciliation.

**Dossier:** `git show --stat b2c247c6`; `ctest --test-dir build -N` on the 2026-12-28 tree. Dossier file: [test-sema target](test-target-test-sema-is-documented-but-was-removed.md).

## Inferred Union From `when` Is Accepted But Not Implemented

**Question:** `docs/adr/0053-inferred-unions-in-zith-minusminus.md` is `Status: accepted for the Zith-- iteration`. Does the compiler implement a bare `union` type hint with `when` inference, as the ADR's decision describes?

**Evidence:** `fn pick(flag: bool): union { return when (flag) { (true) 42, (_) 3.14, }; }` is rejected by `build/zithc --no-cache check` with `E2001 unknown type 'union'`. The ADR's own text says the same thing about the current state. No status document (`docs/impl-status.md`, `docs/implementation-debt.md`, `docs/roadmap.md`, `docs/Zith--.md`) mentions inferred unions.

**Decision:** Owner must choose one: implement the ADR-0053 rule for Zith--, or change the ADR status and add an `impl-status.md` row that says it is not implemented. The register does not choose between them.

**Dossier:** `docs/adr/0053-inferred-unions-in-zith-minusminus.md` and the probe above (`/tmp/zprobe/adr/union.zithm`, not kept). Dossier file: [Inferred union](inferred-union-from-when-accepted-not-implemented.md).

## Entry File Extension Is Not Checked Against `.zithm`

**Question:** ADR-0058 and `docs/Zith--.md:1423` say `zithc` reads only `.zithm` sources. Should the explicit entry file given on the command line also be rejected when its extension is not `.zithm`?

**Evidence:** `build/zithc --no-cache check prog.zith` passes and `run` executes `prog.zith`. Module resolution does enforce the rule: `import helper` finds `helper.zithm` and does not find `helper.zith` (`E1006`). The entry-file path does not call the `.zithm` filter (`src/support/source-extension.hpp`, `isZithmSource`, is used for directory scans, module resolution, `fmt` and `tool` only).

**Decision:** Owner must choose one: reject non-`.zithm` entry files (matches the ADR and the spec text), or amend ADR-0058 and `docs/Zith--.md:1423` to say the entry file may have any extension. The code comment in `src/support/source-extension.hpp:12` must match whichever choice is made.

**Dossier:** probes in `/tmp/zprobe/adr/ext/` (not kept). Dossier file: [Entry file extension](entry-file-extension-is-not-checked-against-zithm.md).

## Unknown `@` Call Is Accepted And Runs With Exit Code 44

**Question:** Should an unknown `@`-prefixed call, such as `@zzz_nao_existe(1)`, be a diagnostic in Zith--?

**Evidence:** `check` accepts it, and `run` exits with code 44 regardless of the argument. `@assert` is rejected correctly by `check`, so the built-in set is not uniformly unchecked. Probes are not kept.

**Decision:** Owner must choose: reject unknown `@` names and add an `impl-status.md` row for the built-in set, or document the accepted names as not yet in Zith--. The register does not choose.

**Dossier:** [Unknown @ call](unknown-at-call-accepted-and-runs-with-exit-44.md).

## Return Type Inference Has No `impl-status` Row

**Question:** ADR-0052 (`docs/adr/0052-return-type-inference-in-zith-minusminus.md`) accepts return type inference for Zith--. Should `docs/impl-status.md` record its status?

**Evidence:** `fn twice(x: i32) { return x * 2; }` runs with exit 6. Recursion without an explicit return type is rejected with `E3002`. `rg` over `docs/impl-status.md` finds no row for return inference.

**Decision:** Owner or docs maintainer adds an `impl-status.md` row for the behaviour, which the probe supports, or records a reason it stays undocumented there. The register does not change `impl-status.md`.

## Lazy Skills Plan Describes A Different Repository

**Question:** `docs/plans/lazy-skills.md` has no status line, and its paths (`scripts/lazy-*.py`, `docs/CONTEXT.md`, `docs/upstream.md`, `docs/usage-cpp.md`) are absent here. Is it a plan for this repository?

**Evidence:** the objective says to create a standalone public repository named `lazy-skills`. The plan is not about the Zith compiler.

**Decision:** Owner moves the plan to that repository, or adds a header that says it is an external plan kept here for reference. The register does not change the file.

## Empty Pack Spread Claimed But Not Covered

**Question:** `docs/impl-status.md:98` lists "empty spreads" as supported by `...pack`. Is there a test or a probe that shows an empty pack spread?

**Evidence:** no test in `tests/` found an empty pack case. The probe `let e = ||;` fails to parse (`E0001`), so the empty pack cannot be written in the surface syntax that works for `|1, 2|`. The ADR (`docs/adr/0061-zith-minusminus-pack-spread.md`) says an empty pack contributes no arguments.

**Decision:** Owner or maintainer either adds a test that builds an empty pack by a working path, or narrows the claim in `impl-status.md:98` to the forms that are covered. The register does not change `impl-status.md`.

## Machine Builtins Have No Active Documentation

**Question:** `memory/simd-intrinsics-asm.md` asks for `docs/machine-intrinsics.md` (a per-target matrix for `@fence`, `@pause`, `@timeStamp`, `@byteSwap`). Is that matrix, or a statement of the builtin set, in any active document?

**Evidence:** `docs/machine-intrinsics.md` does not exist. `rg` finds no `@fence`, `@pause` or `@byteSwap` in `docs/` outside `docs/research/` and `memory/`. `build/zithc --no-cache check` accepts `return @byteSwap(1);`, so the builtin exists in the compiler.

**Decision:** Owner decides whether the portable catalogue is part of Zith-- (then `impl-status.md` gets rows and the matrix is written), or the note's proposal is dropped and the note says the catalogue is not part of Zith--. The register does not choose.

## Accepted ADR Declares A Sigil The Lexer Does Not Recognise

**Question:** ADR-0072 has `Status: accepted` and states that the lexer "must reserve `$` as a sigil", and that `$` "is not recognized today". Is the register sigil part of Zith--, or is it a full-Zith surface whose `accepted` status should be read as design-only for Zith--?

**Evidence:** `build/zithc --no-cache check` on `let $r = 1;` fails with `E0001 expected a binding name`. ADR-0072 and `docs/specs/generic-operations.md:9-10` both say the surface is full Zith and "does not change Zith--". `impl-status.md` has no row for the sigil or for `@mov`.

**Decision:** Owner decides the scope of ADR-0072 for Zith--. If full Zith only, the ADR status line should say so in its header, as ADR-0039 already does ("accepted as a full-Zith design direction ... does not change Zith--"). If Zith--, the lexer change and an `impl-status.md` row are required. The register does not choose. The related `@`-call acceptance is in `unknown-at-call-accepted-and-runs-with-exit-44.md`.

## Stale Execution Plan Points At Retired Paths

**Question:** `docs/plans/0.7.0/generic-hashmap-debt-09.md` is filed under "current Zith-- planning" in `docs/plans/0.7.0/README.md`, but its objective, preconditions and verification commands use `/home/diogo/Zith/` and `stdlib/std/collections/hash_map.zithm`. Is this plan still active, historical, or to be rewritten for the current layout?

**Evidence:** `stdlib/std/collections/` does not exist. The module is `stdlib/soon/collections/hash_map_u64.zithm`. The plan has no status line. The folder README does not mark it historical. The same path drift was already corrected in `docs/plans/imported-generic-hashmap.md`.

**Decision:** Owner marks the plan historical (move to `archive/` or add a status line) or authorises rewriting its paths and verification steps. The register does not choose, and the plan is not edited in this audit.

## Execution IR ADR Points At Retired Source Layout

**Question:** ADR-0018 (`Status: accepted`) promises `ABI-EXEC-01` through `ABI-EXEC-11` in `src/ir/` and `src/interp/`, and says the IR VM "becomes the default runtime execution path when LLVM or native codegen is not used". The plan it signs (`docs/plans/abi/execution-ir.md`) says those sources moved to `archive/execution-ir-v1/`, and that the active runtime is VM v2 (ADR-0024). Is ADR-0018 still a live contract, or is it superseded history that needs a status change?

**Evidence:** `src/ir/` does not exist. `archive/execution-ir-v1/` holds `exec-ir`, `hir-to-ir` and `ir-vm`. `build/zithc --no-cache run --interpreted` returns the program exit code (`return 9` gives exit 9), so the HIR interpreter path works. `tests/test-abi-execution.cpp` (registered at `CMakeLists.txt:685`) exercises `interp::HirInterpreter`, not the IR VM. ADR-0018 has no superseded marker and its text was not updated when the move happened.

**Decision:** Owner chooses between marking ADR-0018 superseded by ADR-0024 (and saying which `ABI-EXEC` promises still hold for the HIR interpreter), or reinstating the IR VM in the active tree. The register does not choose. The ADR is not edited in this audit.

## CONTEXT Attributes Revocation Removal To ADR-0065 Whose Title Is Different

**Question:** `CONTEXT.md` says "the proposed ADR-0065 removes `revoke`", the `'`/`grant` prefix and the `.hold()` guard (lines 446, 1021), and it describes the "current accepted surface" for revokable access. The file `docs/adr/0065-atomic-writers-and-region-carrying-unbounded-threads.md` is titled "Atomic Writers And Region-Carrying Unbounded Threads" and is proposed. Which document owns the removal of revocable access, and should `CONTEXT.md` cite ADR-0065 for it?

**Evidence:** `rg` finds no mention of revocation removal in the ADR-0065 file. ADR-0026 and ADR-0041 (accepted) still define revocable flows and `hold()`. `docs/research/amortized-resource-model.md:6-32` records the proposal as unresolved and not superseding accepted decisions. `CONTEXT.md:1017-1030` mixes the proposed removal with the accepted spelling rules (ADR-0034) in one entry.

**Decision:** Owner decides whether the removal belongs to ADR-0065 (then the ADR must say so) or to a new ADR (then `CONTEXT.md` must cite it). Until then `CONTEXT.md` should not describe the removed surface as the current one. The register does not choose and the glossary is not edited in this audit.

## Accepted SRA Value-Declaration Lint Is Not Implemented

**Question:** ADR-0050 (`Status: accepted`, holder heuristic superseded by ADR-0055) says a `struct` whose fields are all primitive "warns that it should be written as `component`", and ADR-0055 says this lint "remains accepted". Is the lint a live Zith-- contract that must be implemented, or should ADR-0050 and ADR-0055 be updated to drop it?

**Evidence:** `build/zithc --no-cache check` on `struct Pair { a: i32, b: i32, }` passes with no warning (exit 0). `rg` finds no "should be written as component" or equivalent lint text in `src/`. `docs/impl-status.md:103` lists `struct` and `component` only as "Declarations parse and resolve". The holder heuristic part is consistent with its supersession: `consume(Buffer { n: 4 })` runs and is not rejected (exit 4), as ADR-0055 says.

**Decision:** Owner chooses between implementing the warning (then add an `impl-status.md` row and a test) or removing it from ADR-0050 and ADR-0055. The register does not choose. The ADRs are not edited in this audit.

## Accepted Local Package Consumption Is Not Reachable From Imports On Main

**Question:** ADR-0048 (`Status: accepted`) says `check` and `build` "require a valid lockfile" and that packages declared under `[dependencies]` are consumed from local paths. On `main`, `deps resolve` writes `Zith.lock` correctly, but `import logging` (and `import logging/logging`, `from logging`) fails with `E1006 could not find module`, even with `[package].module_root = "src"`. Is package consumption a `main` contract now, or is it only reachable on the unmerged branch?

**Evidence:** Probe project under `/tmp/zprobe/pkg` (since removed): `zithc deps resolve` prints `[ok] resolved 1 packages` and writes `Zith.lock` with a `[[package]]` record for `logging`. `zithc check` then fails with E1006 on all three import forms. `git log main..agent/package-frontend-integration` lists five commits (`a21c9591` "expose package import roots to the frontend", `ed98af94` "wire the project lockfile into frontend package roots", and three follow-ups) that make the frontend read the lockfile. `tests/test-cli-commands.cpp` covers only `deps resolve`, not `check` or `build` consuming a package.

**Decision:** Owner decides whether the branch is merged to `main` before ADR-0048 is treated as live, or the ADR is marked as partially implemented with its consumption clause pending. The register does not choose. The merge is blocked by the read-only `.git` mount in this session.

## Proposed VM v2 Typed IR ADR Describes Code That Exists

**Question:** ADR-0078 (`Status: proposed`, "VM v2 Typed Execution IR") describes a typed IR in `src/vm/`. That IR already exists: `src/vm/typed-ir-dump.cpp` and the `Op::` dispatch in `src/vm/vm-v2.cpp`. ADR-0042 and ADR-0025 (accepted) also describe VM v2 execution. Should ADR-0078 stay proposed as a design, or be marked accepted, partially implemented, or superseded?

**Evidence:** `rg` finds `typed-ir-dump.cpp`, `vm-v2.cpp` and `hir-to-vm.cpp` under `src/vm/`. ADR-0078 says nothing about what is implemented. `docs/impl-status.md` has no row for a typed IR. `docs/implementation-debt.md:440` mentions `src/vm/typed-ir.hpp.orig`, a merge leftover, as already resolved.

**Decision:** Owner chooses the status of ADR-0078 and whether `impl-status.md` gets a row for the VM v2 typed IR. The register does not choose. The ADR is not edited in this audit.

## Block Break Form In ADR-0074 Is Rejected For Plain Named Blocks

**Question:** ADR-0074 says plain named blocks, `name: { ... }`, are exited with `break name;`, and that `break name;` for plain named blocks is post-beta with `E2010`. The compiler rejects `break name;` inside a plain named block with `E2010` "break is only allowed inside a loop" (probe below). Which is the beta contract: is `break name;` for plain named blocks in scope now, or is the ADR's post-beta note the only contract?

**Evidence:** Probe `fn main(): i32 { var x = 3; outer: { if (x == 3) { break outer; } x = 9; } return x; }` run with `./build/zithc --no-cache run`: `error[E2010]: in block 'outer': break is only allowed inside a loop`. The ADR's own beta scope note matches that rejection, so the ADR is internally consistent on the post-beta note but the Decision section describes the form as working. The deferred form `'twice: { ... }` fails earlier with `E0003` (char literal), as already recorded for ADR-0074.

**Decision:** Owner decides whether the Decision section of ADR-0074 should state that plain-block `break name;` is post-beta, or whether it is in scope and the compiler must implement it. The register does not choose. The ADR is not edited in this audit.

## Chapter 14 Mixes Full-Zith Dyn Spellings Into The Zith-- Section

**Question:** `docs/14-polymorphism.md` section 14.3 lists `&dyn Trait`, `lend dyn Trait`, `own dyn Trait` and `dyn []Drawable` as the `dyn` spellings. Are these Zith-- surface, or full-Zith design? The chapter header defers to `impl-status.md`, and that file records only `dyn Trait` and `dyn Interface` methods as Working.

**Evidence:** Probes with `./build/zithc --no-cache run`. `var d: own dyn Shape = ...` fails `E2001 unknown type 'own'`. A `lend dyn Shape` parameter with a method call fails `E3001 field access on non-struct type having type '*dyn Shape'`. `var d: &dyn Shape = ...` fails `E0001 expected a type`. The plain `var d: dyn Shape = Sq { s: 3 };` form with `implement Sq as Shape` runs (exit 9). Only the plain form matches the Zith-- row in `impl-status.md`.

**Decision:** Owner decides whether section 14.3 is marked full-Zith (as sections 13 and 17 already do) or whether the transfer spellings are to be implemented for Zith--. The register does not choose. The chapter is not edited in this audit.

## Interactive Input ADR Is Accepted Before Its Plan Closes

**Question:** ADR-0063 (`accepted`) and `docs/specs/wasm-playground-interactive-input.md` (`Status: accepted`) promise `ABI-WASM-INPUT-01..05`, but the plan `docs/plans/wasm-playground-interactive-input.md` still says `Status: signed, implementation in progress`. Which status is authoritative, and what closes the plan?

**Evidence:** `./build/test-wasm-playground` passes 67 checks, 0 failed, including the host-level input callback, output-streaming, guest-receives-byte, and cancellation cases. `src/wasm/playground.cpp:22` imports `zith.host_read_byte`. Not found: a test for requirement 2 (EOF without a newline returns the bytes as one final line), an explicit execution ABI version 3 constant (`kStdlibPackAbi = 3` is the stdlib pack ABI), and any browser-side check of requirement 6 (terminal input routed to the guest).

**Decision:** Owner decides whether the plan closes on the host-level tests, or stays open until requirements 2, 5 and 6 have tests or a browser check. The register does not choose. No doc is edited in this audit.

## Anonymous State Literal Is Accepted But Does Not Parse

**Question:** ADR-0054 (`Status: accepted for the Zith-- iteration`) says Zith-- supports state literals `state(params): R { body }` as values, including at module scope. Is the literal form part of the current beta contract?

**Evidence:** `var s = state(): i32 { return 6; };` fails `E0001 expected an expression` with `./build/zithc --no-cache run`. `rg` on `src/frontend` and `src/sema` finds no anonymous-state path. Named state values work: `let S: state(): i32 = Machine;` with a named `state Machine(): i32` runs with exit 0. `docs/impl-status.md:74` lists `state` machine as Working without mentioning literals.

**Decision:** Owner decides whether the literal form is implemented for Zith--, or whether ADR-0054 is marked partially implemented with the literal clause pending. The register does not choose. No ADR or code is edited in this audit.

## Catch Observer ADR Is Accepted But Its Scope Is Full-Zith

**Question:** ADR-0073 (`Status: accepted`) defines `catch` as an observer of operation failures in an `or` chain, with `Nil`, `Error` and `resume`. `docs/Zith--.md:1579` lists `fail`/`with`/`catch`/`throw` as outside Zith-- and the roadmap. Should the ADR's status say full-Zith design, as ADR-0043 and ADR-0044 do, or be implemented for Zith--?

**Evidence:** `catch { x = 2; }` in a Zith-- source fails `E0001 expected '}' after struct literal fields`. The ADR text has no Zith-- scope note, and its Context section refers to ADR-0030 and `with`, which are full-Zith. `impl-status.md:195` points the `catch` row to `08-error-handling.md`, a chapter whose header defers to full-Zith for `Fallible` (see the chapter batch in the audit).

**Decision:** Owner decides whether ADR-0073's status line should be changed to a full-Zith design direction, or whether the catch observer is in scope for Zith-- and must be implemented. The register does not choose. The ADR is not edited in this audit.

## Un-annotated When With Mixed Case Types Passes Sema

**Question:** `docs/adr/0053-inferred-unions-in-zith-minusminus.md` and `inferWhen` in `src/sema/sema-cast-coerce.cpp:583` require every case body of a `when` to have the same type (`when case bodies must all have the same type`). Does an un-annotated `var z = when ...` with mixed case-body types get rejected?

**Evidence (2026-12-28, `build/zithc --no-cache`):** `var z = when (k) { (1) 42, (_) "x", };` passes `check`, and `var w: i32 = z;` also passes. With the mixed bodies in the other order, `var z = when (k) { (1) "x", (_) 42, }; var w: i32 = z;` gives `E3001 ... has type '*char'`, so the type of `z` follows the first body and the second body is not compared against it. `var z = when (k) { (_) 42, }; var w: i32 = z;` gives `E3001 ... has type 'void'`. With `k == 2`, `var u = when (k) { (1) 42, (_) "x", }; var z: i32 = u; return z;` exits 4, so the `"x"` branch runs with no type error. Why the "same type" report does not fire was not traced. One hypothesis, unverified: `sameType` (`src/sema/sema-zith.cpp:603`) returns `true` when either side is `error_type`, so a body that yields `error_type` without a diagnostic would silence the check.

**Decision:** Owner decides the required behaviour: either reject mixed case bodies in un-annotated `when` with a diagnostic (ADR-0053's "every case body must have the same type"), or accept them and document the inference rule. The register does not choose. Either way a regression test in `tests/test-sema*` is needed. The root cause is open.

**Dossier:** probes listed in Evidence, run from a scratch directory that was removed after the session.

## Is `soon/result` Part Of The Advertised Beta API

**Question:** `docs/research/generics-traits-beta-audit.md` (2026-12-23) says the `Result<void, E>` limitation is not a beta blocker "while `soon/result` remains outside the advertised beta API". Current documents do not say that. `docs/impl-status.md:58` marks stdlib error handling **Working** and says `soon/result` ships `pub union Result<T, E> { T, E }` with `Ok`/`Err`/`isOk`/`isErr`. `docs/plans/stdlib/dynarray-result-panic.md:45` and `docs/plans/stdlib/soon-thread.md:42` treat `soon/result` as canonical.

**Evidence:** The 2026-12-23 audit's premise is not recorded as changed in any current document. The `Result<void, E>` limitation (`E3001`, `src/sema/sema-type.cpp`, `tests/test-enum-union-generics.cpp`) is documented in `impl-status.md` but its beta status depends on whether `soon/result` is advertised.

**Decision:** Owner decides whether `soon/result` is in the advertised beta API. If yes, the `Result<void, E>` limitation is a beta-scope gap and must be planned. If no, `impl-status.md:58` must say so. The audit's own finding is superseded or stale until this is decided.

**Dossier:** [Generic traits beta audit](../generics-traits-beta-audit.md).

## Asset Imports Are Validated But The Chapter Says They Are Not

**Question:** `docs/12-assets.md` banner says "the `asset` import keyword parses, but the compiler does not validate or embed external files". `docs/roadmap.md:36` lists F-25 (assets) as "Spec only". The chapter's own syntax (`import assets/data.json as Data;` and `[assets] assets = [...]` in `ZithProject.toml`) is partly different from what the compiler accepts.

**Evidence (2026-12-28, `build/zithc --no-cache check`):** `import assets/missing.json as data;` fails with `E1006` "could not find asset 'assets/missing.json'; check its path and configured asset roots". With `assets/exists.json` present, `check` passes. `import assets/x.json;` without `as` fails with `E0001` "assets import requires an alias using 'as'". The bare keyword form `asset "missing.json" as data;` fails with `E2010` "unexpected token at top level", so the chapter's `asset` keyword is not a standalone declaration. Code: `src/frontend/frontend-decl.cpp:62` (prefix), `src/session/frontend-module-analysis.cpp:268-281` (asset roots), `src/session/frontend-context.cpp:149` (E1006). Test: `tests/test-frontend.cpp:1117`.

**Decision:** Owner decides the asset status. Either the roadmap and the banner are updated to say existence validation is implemented (and the `[assets]` manifest and `const fn` / compile-time embedding sections are marked as not implemented), or the existence check is out of the Zith-- contract and must be reverted. The chapter is a Zith design document, so its `const fn` and `fs.read` examples are not Zith-- requirements either way.

**Dossier:** [Chapter 12 assets](../../12-assets.md).

## Chapter 04 Examples Use Full-Zith Spellings Without Marking Each One

**Question:** `docs/04-traits-interfaces.md` has a banner saying `interface` and `implement` describe the Zith-- surface and that "full-Zith examples use the updated spellings". Several examples in the body use full-Zith forms that Zith-- does not accept, and the body does not mark which examples are which: `extend i32 with Describe { ... }` (section 4), `contract Positioned { ... }` and `trait Movable requires Positioned { ... }` (4.2), `trait Buffered extends Readable { ... }` (4.6), and `extend Vec3 with Arithmetic { ... }` (4.5).

**Evidence (2026-12-28, `build/zithc --no-cache run`):** `extend i32 with D { ... }` fails with E2010 "unexpected token at top level". `contract P { [x, y]: i32 }` fails with E2010. `trait Buffered extends Readable { ... }` fails with E2010 at the `extends` line. `struct AppConfig: Unique { ... }` passes `run`. The Zith-- forms work: `trait Describe { fn describe(self): i32; } implement i32 as Describe { fn describe(self): i32 { return 1; } }` with `return x.describe() + 6;` exits 7. The Zith-- contract (`docs/Zith--.md:197-212`) uses `implement i32 as Value`, not `extend`.

**Decision:** Owner decides how chapter 04 presents the two surfaces. Options: mark every example with its surface (Zith-- or full-Zith), or move the full-Zith examples to a labelled section. Until then, a reader can take `extend ... with` and `contract` as Zith-- syntax. No compiler change is implied.

**Dossier:** [Chapter 04 traits and interfaces](../../04-traits-interfaces.md).

## Chapter 04 Trait Override Attribute Is Unknown To Zith--

**Question:** `docs/04-traits-interfaces.md` section 4.6 says that when two composed traits give the same method different defaults, "the composing trait resolves the conflict with `#[override]`". Section 4.6 does not mark this as full-Zith only, and the chapter's banner covers only spellings, not this attribute.

**Evidence (2026-12-28, `build/zithc --no-cache check`):** `trait Child { #[override] fn m(self): i32 { return 2; } }` passes `check` with `warning[W2028]: unknown attribute 'override'`. The attribute is not in `docs/Zith--.md`, `docs/impl-status.md`, `docs/Zith---implementation.md` or `src/` (the only `override` hits in `src/` are C++ comments and a CLI option). No ADR defines it. The composition-conflict rule itself is not probed here; this entry covers only the attribute.

**Decision:** Owner decides whether `#[override]` is a Zith-- feature. If yes, the feature is missing (the compiler warns and does not resolve the conflict) and must be planned. If no, chapter 04 section 4.6 must either drop the attribute or move the rule to the full-Zith section. The current state reports an unknown attribute and does not fail.

**Dossier:** [Chapter 04 traits and interfaces](../../04-traits-interfaces.md), section 4.6.

## Chapter 04 Failable And try Semantics Are Not In Zith--

**Question:** `docs/04-traits-interfaces.md` (section 4.4) describes `try x` calling `check()` once and then exactly one of `valid()` or `invalid()`, and `Invalid` gating methods by flow analysis. The chapter's `requires` trait clause (section 4.2) is the same kind of full-Zith spelling as `contract`, already registered in "Chapter 04 Examples Use Full-Zith Spellings Without Marking Each One".

**Evidence (2026-12-28, `build/zithc --no-cache`):** `try f();` fails with `E2001 unknown identifier 'try'`. `trait Movable requires Positioned { ... }` fails with `E2010`. `Failable` and `Invalid` are not in `docs/Zith--.md` or `docs/impl-status.md` (no status row). A trait named `Failable` with an ordinary method is accepted as a plain trait, so the capability has no special meaning in Zith--.

**Decision:** Owner decides whether `Failable`, `Invalid`, `try` and the `requires` clause are Zith-- features. If not, chapter 04 must label section 4.4's `Failable`/`Invalid` text and the `requires` example as full-Zith, as ADR-0040 and ADR-0043 already do for other spellings.

**Dossier:** [Chapter 04 traits and interfaces](../../04-traits-interfaces.md), sections 4.2 and 4.4.

## Chapter 04 Global Ownership And Lent Capability Are Not Zith--

**Question:** `docs/04-traits-interfaces.md` section 4.4 describes `Lent` as the capability that "enables `global: own`", and the `Share` example uses `global counter: share Atomic<i32> = 0;`. `global` is the legacy binding form in Zith--.

**Evidence (2026-12-28, `build/zithc --no-cache check`):** `global counter: own i32 = 0;` fails with `E2010 Zith--: 'global' is not supported; use const NAME: T = value`. `implement Cfg as Lent {}` fails with `E2023 'Lent' is not a declared trait or interface`. `docs/impl-status.md:80` records the legacy `global name: T = value` form as rejected with `E2010`. `docs/Zith--.md` uses `const` for globals (line 21, 62).

**Decision:** Owner decides whether the `global: own`/`global: share` ownership model and the `Lent` capability belong to Zith--. If not, chapter 04 section 4.4 must mark them as full-Zith, as ADR-0040 does for other spellings. If yes, the feature is missing and must be planned against the Zith-- binding model.

**Dossier:** [Chapter 04 traits and interfaces](../../04-traits-interfaces.md), section 4.4.

## Closing Double Angle Bracket In Generic Bounds Is Not Specified

**Question:** `docs/Zith--.md` and `docs/impl-status.md` describe generic parameter lists and trait applications with arguments (`T: Convert<i32>`, `implement Cfg as Convert<i32>`), but no document says how a nested closing `>>` is read in a generic bound. The generic-traits plan (`docs/plans/0.7.0/generic-traits.md`) uses `Trait<A>` in bounds without a note about `>>`.

**Evidence (2026-12-28, `build/zithc --no-cache`):** `fn applyConv<T: Convert<i32>>(v: T): i32` fails with `E0001 expected '>'` at the second `>`, followed by `E2010` on the rest of the line. The same declaration with a space (`Convert<i32> >`) checks and runs: `applyConv(c)` with `Cfg { ok: 3 }` exits 3 (`zithc run`, checked 2026-12-28). The behaviour is consistent across the rest of the generic-trait probes: `implement Cfg as Convert<i32>` with return type `u8` where the trait requires `i32` is rejected with `E2022`.

**Decision:** Owner decides whether `>>` closing a generic argument list is part of the Zith-- surface. If yes, the parser must accept it and the test suite needs a case. If no, the spec and the generic-traits plan must say to use a space, because `>>` is also the shift operator (`docs/Zith--.md:610`). This is a documentation gap, not a confirmed defect.

**Dossier:** [Generic traits plan](../../plans/0.7.0/generic-traits.md).

## Chapter 04 Generator Capability Describes Runtime Protocols With No Zith-- Status

**Question:** `docs/04-traits-interfaces.md` (section 4.4 capability table) lists `Generator` as "allows creating runtime-defined resumable or streaming protocols without introducing a dedicated core function kind". `docs/impl-status.md` has no row for `Generator`, `yield` is only a reserved token (`impl-status.md:207`), and `docs/05-functions.md:89` mentions `Generator<T>` as a library type a library "may expose". No document says whether `Generator` is a Zith-- capability with compiler meaning, a library convention, or a full-Zith-only name.

**Evidence (2026-12-28, `build/zithc --no-cache run`):** a user trait named `Generator` with `implement G as Generator { fn next(self): i32 }` checks and runs (exit 4). This only shows that the name is free to use as a trait. Nothing in `src/`, `stdlib/` or `tests/` gives `Generator` special meaning, and there is no test or example for resumable protocols.

**Decision:** Owner decides one of three options. (a) `Generator` is not a Zith-- capability: remove the row from the chapter and state it is a library convention. (b) It is a planned capability: add a status row marked not implemented, and a roadmap item. (c) It is required in Zith--: write the contract (state, resume point, `yield`) and tests. Until then the chapter must not describe runtime behaviour as if it exists. No code or contract change in this reconciliation.

**Dossier:** [Chapter 04 traits and capabilities](../../04-traits-interfaces.md), section 4.4; [Functions chapter](../../05-functions.md), line 89.
