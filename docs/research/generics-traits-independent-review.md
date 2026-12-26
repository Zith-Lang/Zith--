# Independent Review: Generics And Traits

Date: 2026-12-23

## Scope And Method

This review checks whether current generic/trait compiler claims, test gaps,
and limitations have coverage in the local audit artifacts, using beta roadmap
Steps 2-6 as the priority filter. Step 2 requires candidate-specific evidence
and a disposition for each status/public-claim discrepancy; findings become
beta implementation work only when they affect an advertised feature, example,
or first-use route. Steps 3-5 concern editor, stable standard-library, and
onboarding paths; Step 6 remains a full candidate and user-acceptance gate
(`docs/plans/zith-minusminus-beta-roadmap.md:430-463,688-710,730-758,805-852`).

Local `scripts/rag.py` searches ran before repository file reads. OpenCodeRAG
navigation tools were unavailable, so local RAG results were used to orient
file reads; after the initial search missed two newly present audit files, the
local index was refreshed and searched again. Reviewed artifacts include
`generics-traits-beta-audit.md`, `generics-traits-beta-queries.md`,
`generics-traits-secondary-audit.md`,
`generics-traits-unimplemented-survey.md`,
`generics-traits-owner-pattern-sweep.md`,
`generics-traits-additional-findings.md`, and
`generics-traits-beta-contract-review.md`, along with their preserved
reproducers.
Primary evidence was checked in the canonical spec, implementation guide,
implementation status, compiler source, and focused tests.

This update changes only this independent-review document. It does not edit
compiler source, tests, or the beta roadmap. The working tree was already
dirty, including `src/comptime/generic-instantiate.cpp`; its existing comment
change was preserved and reviewed as current local evidence, not as
approved-candidate evidence.

## Confirmed Defects

No new, unrepresented confirmed defect was established.

One narrow failure does reproduce in the current build: the direct-import
fixture exits successfully, while the alias-qualified
`T: cv.Convert<i32>` fixture reports `E2001` at `cv.Convert`, followed by a
cascading `E3009`. The paired sources and commands are in
`docs/research/reproducers/imported-generic-trait-alias.md:11-38`. This is
already represented by the titled draft “Resolve alias-qualified imported
generic trait bounds” in `docs/research/generics-traits-beta-queries.md` and
the cross-module coverage draft in
`docs/research/generics-traits-secondary-audit.md:117-129`. Whether it is a
beta defect depends on the approved alias-qualified import contract; it is not
evidence that direct imported generic bounds generally fail.

## Evidence Gaps

- **Expected-result generic inference documentation:** `docs/impl-status.md:49`
  claims result-only inference from binding/return contexts and weak-literal
  precedence. The active spec and implementation guide sections at
  `docs/Zith--.md:478-502` and `docs/Zith---implementation.md:624-635`
  describe optional-coercion inference, not this separate behavior. Tests
  exercise result-only inference and weak-literal precedence in
  `tests/test-enum-union-generics.cpp:209-263`; the current implementation
  handles expected-result unification in
  `src/comptime/generic-instantiate.cpp:657-669`. This is already tracked as
  “Document expected-result generic inference” in
  `docs/research/generics-traits-beta-audit.md:346-365` and as an audit-only
  disposition with a standalone titled entry in
  `docs/research/generics-traits-beta-queries.md`. This is a documentation-only
  Step 2 reconciliation, not a compiler implementation request or beta blocker
  by itself.
- **Other test/evidence gaps are already drafted:** the weak assertion for a
  missing generic bound is visible at
  `tests/test-generic-constraints.cpp:136-149` and has a draft in
  `docs/research/generics-traits-beta-queries.md`; the generic
  instantiation limit test repeats one instance and permits either outcome at
  `tests/test-generics-mono.cpp:202-214`, with a deterministic-boundary draft
  under “Generic-instantiation explosion boundary” in
  `docs/research/generics-traits-beta-queries.md`. The combined
  imported-trait-application/caller-bound route also has a draft in
  `docs/research/generics-traits-secondary-audit.md:38-57,117-129`.
- **Stable allocator route:** the stable `std/memory` free-function path still
  needs runtime evidence; the existing runtime test uses `soon/memory`. This is
  already in the Step 4 work queue under “Stable `std/memory` allocator
  free-function path” in `docs/research/generics-traits-beta-queries.md` and
  `docs/research/generics-traits-beta-audit.md:154-160`.

The existing `build/` tree was incrementally built for the eight focused test
targets. CTest passed `test-trait-parser`, `test-trait-conformance`,
`test-interface-satisfaction`, `test-generic-constraints`,
`test-generics-mono`, `test-enum-union-generics`, `test-generic-hashmap`, and
`test-codegen` (8/8). This is focused local evidence, not Step 2 completion or
release-candidate evidence.

## Intentional Limitations

- Inferring trait bounds from generic method use is explicitly outside the
  current constraint contract; the active Zith-- examples use declared bounds
  (`docs/Zith--.md:222-236`), and the archived constraints plan records
  inferred constraints as out of scope
  (`docs/plans/archive/traits-interfaces-step-05-constraints.old.md:28-36`).
  The current negative test only asserts compilation failure, an already
  drafted evidence gap rather than a request to add inferred bounds
  (`tests/test-generic-constraints.cpp:136-149`; see the “Missing-bound
  diagnostic assertion” section in
  `docs/research/generics-traits-beta-queries.md`).
- Generic pointer (`*T`) and fixed-array (`[N]T`) trait owners are explicitly
  excluded except for the canonical `*char` owner
  (`docs/Zith--.md:215-219`); they are not newly uncovered generic-owner
  defects.
- `dyn Interface` exposes methods, not fields, and field access is documented
  to report `E3001` (`docs/impl-status.md:102`).
- Generic unions reject `void`/`never` members to prevent invalid codegen;
  full `Result<void, E>` support is explicitly separate
  (`docs/impl-status.md:278`, `tests/test-enum-union-generics.cpp:266-279`).
  The local audit classifies this as post-beta while `soon/result` is outside
  the advertised beta API (see “Known limitation: `Result<void, E>` is
  unsupported” in `docs/research/generics-traits-beta-audit.md`).

## Unresolved Scope Questions

- **Optional/slice blanket owners:** the spec names `?T` and `[]T` but gives
  concrete `?char` and `[]char` examples
  (`docs/Zith--.md:180-219`). The parser derives inherited generic parameters
  for named generic owners, not these composite owners
  (`src/frontend/frontend-decl.cpp:429-463`); sema lowers composite owners as
  concrete types (`src/sema/sema-decl.cpp:124-140`). Concrete optional/slice
  conformance is tested at `tests/test-trait-conformance.cpp:429-462`.
  Current probes reject both blanket forms with `E2001`, as recorded in
  `docs/research/reproducers/optional-slice-blanket/README.md:1-22`. This is
  an unresolved contract boundary already represented in
  “Optional and slice blanket implementation contract” in
  `docs/research/generics-traits-beta-queries.md` and the focused
  `docs/research/generics-traits-beta-contract-review.md`, not a confirmed
  defect.
- **Dynamic trait visibility:** dynamic lowering still scans loaded modules
  for trait declarations and requirements
  (`src/sema/hir-lower-expr-value.cpp:1460-1480,1550-1584`); the debt record
  says trait-default and `dyn Trait` requirement visibility is not yet defined
  (`docs/implementation-debt.md:320-335`). No incorrect dispatch is
  established by the reviewed tests. Both the main and secondary audits
  already carry this as a Step 2 visibility decision, not a reproduced
  dispatch bug (see “Trait-default and dynamic requirement visibility” in
  `docs/research/generics-traits-beta-queries.md`;
  `docs/research/generics-traits-secondary-audit.md:15-36,102-112`).

## Roadmap Disposition

Across the reviewed generics/traits claims and the Step 2-6 beta filter, no
additional issue candidate was found that is absent from the current local
audit artifacts. The evidence-only tasks with no contract decision are marked
`ready-for-agent`: asserting the missing-bound diagnostic, testing the 1024/
1025 distinct-instance boundary, and exercising `make`/`release` at runtime
through the stable `std/memory` facade. Expected-result inference has its own
titled Step 2 documentation-reconciliation draft and is not a compiler
implementation request. Alias-qualified trait bounds, blanket optional/slice
owners, and dynamic trait visibility remain `needs-triage` because they need
an approved scope or visibility decision. The remaining documented-only and
partial features have explicit Step 2 dispositions and are not implementation
work solely because a design record describes them.

The focused test run and probes used the dirty local worktree and do not
establish behavior on an approved candidate revision or completion of any beta
release gate. This review is not the complete Step 2 discrepancy table;
Steps 3-6 and the candidate-specific, ABI/runtime-identity, first-use, pilot,
and release-approval gates remain separate work.
