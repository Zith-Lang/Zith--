# Zith-- Generics And Traits Local Issue Drafts

Date: 2026-12-23

This file collects local, unpublished issue drafts from the focused
generics-and-traits audit. The beta roadmap determines priority. Step 2 needs
evidence and a disposition for each discrepancy, but a discrepancy is not
automatically a beta implementation blocker. Do not publish these drafts
without explicit approval to disclose repository and roadmap details.
The separated local specs are indexed in
[`local-issues/README.md`](local-issues/README.md).

## Roadmap Filter

- Step 1 is recorded complete. Linux x86-64 GNU is the only supported beta
  target. The current compiler worktree is dirty and is not candidate evidence.
- Step 2 remains partial. It requires a fresh spec/status/compiler discrepancy
  table against an approved candidate revision, with a disposition for every
  implementation-status row.
- Steps 3-5 have partial editor, standard-library, and website evidence.
  Findings only become beta work when they affect an advertised feature,
  verified example, or first-use task.
- Step 6 still requires the full candidate tests, the five first-use tasks in
  a clean VS Code profile, and the first-user pilot. This focused audit does
  not satisfy those gates.
- The generic ABI and runtime-identity track is independently release-blocking
  and requires acceptance evidence on every supported beta target.
- `soon/memory` is experimental, while `std/memory` is a stable facade whose
  reference publishes free-function `make`/`release` and documents the
  const-failing trait defaults. Step 4 still needs runtime evidence through
  the stable facade; the existing runtime test imports `soon/memory`.

## Issue Tracker Check, 2026-12-23

The read-only `gh issue list` check found three open issues: #84 on integer
range-bound inference, #80 on raw call markers, and #79 on loop-local stack
allocation. Review of #84 confirmed that it is limited to range-bound
inference and does not cover expected-result generic inference. None of the
open issues covers the generics/traits findings in this audit.

The three `ready-for-agent` drafts below remain unpublished: assert the
missing-bound diagnostic, make the generic-instantiation boundary test
deterministic, and verify runtime `make`/`release` through stable
`std/memory`. No issue or label was created.

## Work Queue

The first three evidence tasks below are implemented and committed locally.
They verify behavior without changing the language contract. Expected-result
inference is a documentation-only Step 2 reconciliation. The remaining items
need a scope decision or an approved candidate before implementation. These
three follow-ups do not complete the Step 2 discrepancy review, Step 4 maturity
gate, or Step 6 release gate.

1. **DONE LOCALLY, Step 2, missing-bound diagnostic.** Commit `f22f3331`
   makes the generic-constraint test require primary `E2006` at the method
   use while preserving the positive explicitly bounded case. The focused
   `test-generic-constraints` CTest passes. Inferred bounds and diagnostic
   cascade behavior remain out of scope.
2. **DONE LOCALLY, Step 2, instantiation boundary.** Commit `31674489`
   generates distinct nominal types, requires 1024 instances to succeed, and
   requires the 1025th to report `GenericExplosion` (`E3012`). The focused
   `test-generics-mono` CTest passes, and both compilations terminate.
3. **DONE LOCALLY, Step 4, stable allocator facade.** Commit `5fbfc888`
   exercises runtime `make`/`release` through `from std/memory`. The focused
   `test-codegen` CTest passes. The `soon/memory` test remains separate, and
   const-failing trait defaults remain a documented limitation.
4. **Step 2, reconcile expected-result inference documentation.** Decide
   whether the behavior described by `impl-status.md` remains in the approved
   language contract. If so, document its supported contexts and limits in
   the spec and implementation guide. This does not request compiler work.
5. **Step 2, decide the alias-qualified generic trait bound contract.** Keep
   the direct-import pass and `T: cv.Convert<i32>` failure as separate
   assertions. Fix the latter only if alias-qualified bounds remain in the
   approved beta surface.
6. **Step 2, reconcile documented-only and partial features.** Record a
   disposition for plain named-block `break`, deferred named blocks,
   and observing pack spread. Implement none of these solely because an ADR
   or design document describes them.
7. **Step 2, settle residual dynamic trait lookup scope.** Agree on visibility
   first. The ordinary method lookup now uses visible imports and aliases, but
   dynamic trait/interface lowering still scans loaded modules. No incorrect
   dispatch has been reproduced, so this remains known debt rather than a
   confirmed beta blocker.
8. **Step 2, resolve generic optional/slice owner patterns.** Determine
   whether `implement ?T` and `implement []T` are part of the Zith-- contract.
   Both forms currently fail with `E2001: unknown type 'T'`, while concrete
   `?char` and `[]u8` implementations pass. Concrete-owner examples do not
   establish blanket-pattern support. Do not file an implementation issue
   until this scope question is answered.

## Draft Queries

### Alias-qualified imported generic trait bounds

**Title:** Resolve alias-qualified imported generic trait bounds

**Proposed label:** `needs-triage`

**Roadmap disposition:** Step 2 discrepancy. Recheck against the approved
candidate and determine whether alias-qualified trait bounds are part of a
beta-advertised import route before treating this as a release blocker.

**Evidence:** A two-module probe passed for `from lib` with
`T: Convert<i32>`. The equivalent `import lib as cv` form with
`T: cv.Convert<i32>` failed with `E2001` at `cv.Convert`. This reproduces a
narrow name-resolution failure, not a general failure of imported generic
trait bounds. See
[`reproducers/imported-generic-trait-alias.md`](reproducers/imported-generic-trait-alias.md)
for the preserved sources and exact commands.

**Acceptance criteria:** Add a multi-module regression for both direct and
alias-qualified imports. Preserve the passing direct-import case; make the
alias-qualified case resolve to the intended generic trait application and
dispatch through `T: cv.Convert<i32>`, or explicitly exclude and document
that spelling before publication. Include a distinct trait application to
guard against name-only lookup.

### Expected-result generic inference documentation

**Title:** Document expected-result generic inference

**Proposed label:** `needs-triage`

**Roadmap disposition:** Step 2 documentation reconciliation. This is not an
implementation request or a beta blocker by itself. Record whether the
behavior belongs in the approved contract before changing the specification.

**Evidence:** `impl-status.md` describes inference from binding annotations
and declared returns, including weak unsuffixed literal precedence. Focused
tests cover these contexts, but the corresponding canonical specification and
implementation-guide sections describe optional-coercion inference instead.
The call path passes expected-result hints from binding annotations and
declared returns. Argument types infer parameters from declared parameter
types, but do not provide an expected-result hint to nested calls. See
[`generics-traits-beta-audit.md`](generics-traits-beta-audit.md#documentation-gap-expected-result-inference)
for source and test references.

**Acceptance criteria:** If Step 2 retains this behavior in the approved
contract, document binding-annotation and declared-return inference, weak
unsuffixed literal precedence, and the limits of expected-result propagation
in the spec and implementation guide. Add test coverage only if the approved
contract claims another context that lacks coverage. Do not change compiler
behavior or expand beta scope through experimental `soon` modules.

**Verification:** Check the spec, implementation guide, status, and focused
tests for consistent descriptions. No compiler target change is expected.

### Optional and slice blanket implementation contract

**Title:** Clarify whether optional and slice trait owners are blanket patterns

**Proposed label:** `needs-triage`

**Roadmap disposition:** Step 2 spec/status/compiler reconciliation. The
current compiler rejects both forms, but no beta-facing route has been shown
to depend on blanket optional/slice conformance.

**Evidence:** `docs/Zith--.md:197-229` names `?T` and `[]T` as owner forms but
demonstrates concrete `?char` and `[]char` owners. The focused conformance test
passes concrete `?char` and `[]u8` implementations. In the current dirty
worktree, both preserved probes in
[`reproducers/optional-slice-blanket/`](reproducers/optional-slice-blanket/)
fail with `E2001: unknown type 'T'`. This is a confirmed compiler limitation
and an unresolved contract question, not yet a confirmed defect.
See
[`generics-traits-owner-pattern-sweep.md`](generics-traits-owner-pattern-sweep.md).

**Acceptance criteria:** Record an owner decision in the Step 2 discrepancy
table. If optional/slice owners are concrete-only, clarify the spec and retain
positive concrete-owner and negative blanket-form tests. If blanket patterns
are intended, define generic binding, conformance, and overlap behavior, then
add positive coverage for multiple inner types and negative coverage for
invalid or conflicting implementations before changing compiler behavior.

### Missing-bound diagnostic assertion

**Title:** Assert the intended diagnostic for generic method use without a bound

**Proposed label:** `ready-for-agent`

**Roadmap disposition:** Step 2 evidence-quality gap for a `Working`
constraint claim. This does not mean inferred-bound support is missing.

**Evidence:** The implementation contract limits generic-parameter method
lookup to declared bounds and excludes constraints inferred from use. The
positive explicit-bound test passes, while the negative test currently checks
only that compilation fails; an unrelated diagnostic would also satisfy it.
See [`generics-traits-unimplemented-survey.md`](generics-traits-unimplemented-survey.md).

**Acceptance criteria:** Preserve the positive `T: Printable` case. Require the
negative case to report primary `E2006` for the generic method use. If the
follow-on `E2007` remains, keep `E2006` first in the diagnostic sequence. Do
not change cascade behavior solely for this test and do not infer the bound
from the concrete call argument.

**Verification:**
`agent-run -t 900 -c 0 -- cmake --build build -j4 --target test-generic-constraints`
and
`agent-run -t 900 -c 0 -- ctest --test-dir build -R '^test-generic-constraints$' --output-on-failure`.
The focused test must assert primary `E2006` for the method use.

### Named-block exit contract

**Current disposition, 2026-12-26:** `break name;` for an immediate named
block is post-beta and rejected with `E2010`. This resolves the beta-scope
question; implementation is not requested. See
[`ADR-0074`](../adr/0074-zith-minusminus-deferred-named-blocks.md) and the
named-block issue's [resolution](local-issues/named-block-break-contract.md).

The following records the historical audit proposal:

**Title:** Reconcile `break` from plain named blocks with the beta surface

**Proposed label:** `needs-triage`

**Roadmap disposition:** Step 2 discrepancy. The behavior is recorded as
spec-only, so this is not automatically an implementation blocker. Resolve it
before publication if it remains an advertised or high-priority language
claim.

**Historical evidence:** The audit cited `docs/Zith--.md` and
`docs/09-control-flow.md` as conflicting sources. The latter belongs to the
separate Zith specification, not the Zith-- contract. The 2026-12-26
disposition is based on ADR-0074, the updated Zith-- contract and status, and
the focused rejection test.

**Historical acceptance criteria:** Recheck the canonical contract and test
on an approved candidate revision, then record whether the feature belongs in
the beta contract. These criteria were resolved by the post-beta decision
above.

### Deferred named blocks

**Title:** Confirm deferred named blocks remain outside the beta surface

**Proposed label:** `needs-triage`

**Roadmap disposition:** Step 2 status/claim reconciliation. Post-beta
implementation unless an advertised beta route depends on the feature.

**Evidence:** ADR-0074 accepts deferred named blocks, while
`docs/impl-status.md` marks them `Spec only`. Their documented execution
semantics therefore do not establish compiler support.

**Acceptance criteria:** Record whether deferred named blocks appear in any
beta-facing claim, example, or first-use task. If none depend on them, retain
the explicit non-beta status and document the limitation. If one does, either
remove that dependency from the beta surface or create a separately approved
implementation task with positive and negative compiler tests.

### Stable `std/memory` allocator free-function path

**Title:** Verify `std/memory` free-function allocation and release

**Proposed label:** `ready-for-agent`

**Roadmap disposition:** Step 4 surface and runtime-evidence check. The beta
inventory includes a stable `std/memory` facade; `soon/memory` remains
experimental.

**Evidence:** `docs/20-standard-library.md` specifies free-function
`make`/`release` over `dyn Allocator` as the published path and explicitly
records const-failing trait defaults as a limitation. The existing runtime
test `test_imported_memory_make_release_runtime` imports `soon/memory`, so it
does not prove the stable facade route. `test_qualified_types_through_export_facade`
checks `import std/memory` resolution in cold and warm runs, but stops at
`TypeChecked`; it does not execute `make`/`release`.

**Acceptance criteria:** Add a distinct deterministic runtime case using
`from std/memory` and the documented free-function `make`/`release` pair. Keep
the existing `soon/memory` test as separate experimental-path coverage.
Assert that `make` constructs the expected value and call `release` on the
result. Keep trait defaults classified as a documented limitation. Do not
promote other `soon/memory` modules based on this check.

**Verification:**
`agent-run -t 900 -c 0 -- cmake --build build -j4 --target test-codegen`
and
`agent-run -t 900 -c 0 -- ctest --test-dir build -R '^test-codegen$' --output-on-failure`.
The new test must execute the stable facade path and return the constructed
value after calling `release`.

### Observing pack spread

**Title:** Borrow expanded pack members in `also` pipeline stages

**Proposed label:** `ready-for-agent` only if included in the approved language
surface, otherwise `needs-triage`

**Roadmap disposition:** Step 2 discrepancy and post-beta implementation by
default. Reclassify only if an approved beta route depends on it.

**Evidence:** ADR-0055 specifies that spreading in `also` lends each pack
member to a read-only `view` parameter. The ADR also records that this
observing-stage borrow rule remains incomplete.

**Acceptance criteria:** Add positive tests for multiple expanded members
borrowed by `view` parameters, plus negative tests proving the borrows cannot
escape or be mutated. Preserve `|>` consumption behavior and verify evaluation
occurs once. Keep this distinct from Zith generic type packs, which are outside
the Zith-- contract.

### Trait-default and dynamic requirement visibility

**Title:** Define trait-default visibility before removing global module scans

**Proposed label:** `needs-triage`

**Roadmap disposition:** Step 2 known-debt disposition. Not a beta blocker
unless an advertised beta path reproduces lookup leakage or failure.

**Evidence:** `docs/implementation-debt.md`, section 10, records residual
global scans for dynamic trait/interface requirements and candidate methods
when the target trait is not local. Ordinary sema method lookup now checks
the current module and visible `Import`/`ModuleAlias` bindings
(`src/sema/sema-method.cpp:9-66`), but dynamic lowering still scans
`snapshot_.modules()` while collecting requirements and selecting vtable
methods (`src/sema/hir-lower-expr-value.cpp:1460-1480,1550-1578,1590-1630`).
The existing populated-workdir test covers qualified imported conformance,
not unrelated-module candidates in dynamic dispatch.

**Acceptance criteria:** First approve and document the visibility rule. Then
test imported traits in a populated workdir with unrelated loaded modules,
preserve valid local and imported lookups and ambiguity diagnostics, and
verify unrelated modules cannot supply dynamic requirements or vtable methods.

### Generic-instantiation explosion boundary

**Title:** Make generic-instantiation limit coverage deterministic

**Proposed label:** `ready-for-agent`

**Roadmap disposition:** Step 2 evidence-quality gap. Not a beta blocker
unless the approved candidate shows nontermination or a user-visible failure
on a beta-advertised route.

**Evidence:** `GenericInstantiationPass` allows 1024 distinct instances and
rejects a new instance once that many are registered
(`src/comptime/generic-instantiate.hpp:186`,
`src/comptime/generic-instantiate.cpp:687-699`). The current
`test_generic_explosion_limit` repeats `nest<i32>` with the same declaration
and type arguments, so `ensureInstance` reuses one instance. Its assertion
accepts either success or `GenericExplosion`, and the fixture does not test
the limit (`tests/test-generics-mono.cpp:202-215`).

**Acceptance criteria:** Generate source in the existing test that declares
1025 distinct nominal marker types and invokes one generic `register<T>`
function once for each type. In one compilation session, register 1024
instances and require success. In a second session, register 1025 and require
`GenericExplosion` (`E3012`). Keep both source fixtures generated rather than
checking in a large hand-written file, and verify both terminate normally.

**Verification:**
`agent-run -t 900 -c 0 -- cmake --build build -j4 --target test-generics-mono`
and
`agent-run -t 900 -c 0 -- ctest --test-dir build -R '^test-generics-mono$' --output-on-failure`.
The 1024-instance fixture must succeed, the 1025th must report `E3012`, and
neither fixture may time out.

## Audit-Only Dispositions

- Direct imported generic trait application through a caller bound passed the
  temporary probe. Alias-qualified `cv.Convert<i32>` failed with `E2001`;
  keep the finding narrow and recheck it against the approved candidate.
  Broader application-selection coverage remains useful.
- The roadmap's post-beta classification for the separately proposed
  generic-operations feature does not defer existing Zith-- generics, trait
  applications, or constraints.
- Expected-result generic inference has a documentation discrepancy between
  status/implementation notes and the canonical spec. Record a Step 2
  disposition and update the relevant docs if the behavior remains in scope.
  Binding annotations and declared returns supply expected-result hints.
  Argument types separately infer generic parameters from declared parameter
  types and do not supply the result hint to nested calls. Do not treat
  inference through experimental `soon` modules as a beta promise.
- `Result<void, E>` is an intentional current limitation with a focused
  rejection test. Keep it post-beta while `soon/result` remains outside the
  advertised beta API. Do not file it as a regression without an approved
  scope change.

## Publication Guard

These drafts are local only. The earlier issue-creation attempt was rejected
because it would disclose internal compiler and roadmap details. Do not run
issue-creation or label commands without explicit user approval.
