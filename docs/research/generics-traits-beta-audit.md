# Zith-- Generics And Traits Beta Audit

Date: 2026-12-23

Scope: compare the Zith-- specification, implementation guide, implementation
status, known debt, beta roadmap, focused tests, and open GitHub issues. This
is a focused audit, not the complete Step 2 beta audit of every status row.

## Findings

### Implemented and currently passing

`docs/impl-status.md` marks generic monomorphization, generic constraints,
trait/interface conformance, generic trait applications, borrowed `view`
receivers through generic bounds, and static selection of matching trait
implementations/defaults as working. It also marks `dyn Trait` and
`dyn Interface` method dispatch as working.

The focused generics/traits CTest cases passed against the configured `build/`
tree:

| Test | Result |
|---|---|
| `test-trait-parser` | Passed |
| `test-trait-conformance` | Passed |
| `test-interface-satisfaction` | Passed |
| `test-generic-constraints` | Passed |
| `test-generics-mono` | Passed |
| `test-enum-union-generics` | Passed |
| `test-generic-hashmap` | Passed |
| `test-codegen` | Passed in an earlier focused run |

Command:

```sh
agent-run -t 900 -c 0 -- ctest --test-dir build -R 'test-trait-parser|test-trait-conformance|test-interface-satisfaction|test-generic-constraints|test-generics-mono|test-enum-union-generics|test-generic-hashmap' --output-on-failure
```

These are focused checks, not evidence that every documented generic/trait
case or target is correct.

### Focused status reconciliation

This table covers the generics/traits status claims in this audit only. It is
not the complete Step 2 discrepancy table, and its evidence comes from the
current dirty worktree rather than an approved beta candidate.

| Status claim | Focused evidence | Roadmap disposition |
|---|---|---|
| Generic instantiation is **Working** (`docs/impl-status.md:49`) | `test-generics-mono`, `test-enum-union-generics`, and `test-generic-hashmap` pass. Expected-result inference also has focused test coverage, but the canonical spec does not describe all behavior recorded in status and implementation notes. | Step 2: retain the status claim against the approved candidate and reconcile the inference documentation. |
| Generic parameter lists and explicit bounds are **Working** (`docs/impl-status.md:73`) | `test-generic-constraints` passes positive, negative, and multiple-bound cases. Its missing-bound test does not assert the primary diagnostic. The two-module probe passes for direct import and fails for the alias-qualified spelling with `E2001`. | Step 2: strengthen the diagnostic assertion and decide whether alias-qualified trait bounds are part of the approved beta import surface. Do not add inferred bounds, which are explicitly out of scope. |
| Generic trait applications and `implement` are **Working** (`docs/impl-status.md:104-105`) | Conformance, substitution, distinct applications, and local dispatch have focused coverage. The imported caller-bound combination has direct-import success and a narrow alias-qualified failure. | Step 2: rerun the preserved cross-module cases against the approved candidate. Fix the alias form only if it remains in the beta contract; otherwise record the boundary. |
| `dyn Trait` and `dyn Interface` method dispatch are **Working** (`docs/impl-status.md:102`) | Runtime dispatch tests pass. `dyn Interface` field access is intentionally rejected. Residual all-module lookup for trait defaults and dynamic requirements is recorded as known debt, without a reproduced wrong-dispatch case. | Step 2: define and record the visibility disposition. Treat it as implementation work only if an advertised beta route depends on the behavior or reproduces a failure. |
| Generic enum and union instantiation is **Working** (`docs/impl-status.md:103`) | `test-enum-union-generics` passes for concrete instantiation and trait conformance. No additional discrepancy was established in this focused audit. | Step 2: retain the claim if it passes on the approved candidate. This audit does not establish target-matrix or release-candidate evidence. |

### Documented limitations, not confirmed regressions

- `docs/Zith--.md` documents generic trait parameters and conformance, but
  generic pointer (`*T`) and fixed-array (`[N]T`) owners remain unsupported,
  except for the canonical `*char` owner.
- `docs/impl-status.md` says dynamic interfaces expose methods only. Accessing
  interface fields through `dyn Interface` is intentionally rejected with
  `E3001`; concrete values and generic interface bounds can expose those
  fields.
- Type packs documented for Full Zith are not Zith-- generic type packs.
  Archived Full-Zith plans and `memory/comptime-generics-traits.md` must not be
  treated as pending Zith-- implementation work.

These boundaries should not be filed as compiler bugs unless the beta's
approved feature surface changes.

### Residual dynamic trait lookup debt

Ordinary sema method lookup is local-first and then follows visible
`Import`/`ModuleAlias` bindings (`src/sema/sema-method.cpp:9-66`). Dynamic
trait/interface lowering still scans all loaded modules for declarations,
requirements, and candidate vtable methods
(`src/sema/hir-lower-expr-value.cpp:1460-1480,1550-1578,1590-1630`).
`docs/implementation-debt.md`, section 10, records this remaining scope debt.
The visibility rule is not settled, and no incorrect dispatch has been
reproduced. Keep this as a Step 2 disposition unless a beta-advertised route
demonstrates lookup leakage or failure.

The related old scheduler task is stale: its description is about unstable
imported conformance, which the current debt note says has been resolved. Do
not reopen it under that old title.

### Coverage gaps without a confirmed defect

- Focused tests cover generic trait-argument substitution, forwarding,
  distinct applications, and runtime dispatch, plus imported generic functions
  and collection types. No focused regression combines an imported generic
  trait application with a caller's generic bound. A temporary two-module
  probe did combine them: the direct `from lib` form passed, while
  `import lib as cv` with `T: cv.Convert<i32>` failed with `E2001`. The narrow
  alias failure is reproduced and the two source variants are preserved in
  [`reproducers/imported-generic-trait-alias.md`](reproducers/imported-generic-trait-alias.md);
  they are not yet a registered regression test. Distinct imported
  applications also remain untested together.
- `test-generics-mono::test_generic_explosion_limit` repeats `nest<i32>` with
  the same declaration and type arguments, so the instantiation pass reuses
  one instance. Its assertion accepts either success or `GenericExplosion`
  and does not exercise the cap. The implementation allows 1024 distinct
  instances per `GenericInstantiationPass` and rejects a new one at that
  boundary (`src/comptime/generic-instantiate.hpp:186`,
  `src/comptime/generic-instantiate.cpp:687-699`). This is an evidence gap,
  not evidence of a compiler failure.

### Beta roadmap gates

This audit is only a generics/traits pre-audit. It does not complete any beta
release stage:

- **Step 1, surface and baseline:** the roadmap records its revalidation and
  deliverables as complete on 2026-12-22. It freezes Linux x86-64 GNU as the
  only supported beta target, with Linux AArch64 GNU and Windows x86-64/ARM64
  still candidates; macOS and Linux musl are excluded. This audit relies on
  that recorded result and did not independently repeat the four-repository
  baseline review. The current compiler worktree is dirty and is not an
  approved beta candidate.
- **Step 2, spec/status/compiler reconciliation:** partial only. The focused
  tests above and the generics/traits comparisons do not cover every status
  row, the malformed-import/control-flow and playground-diagnostic checks, or
  the full discrepancy-table format. The existing
  `docs/spec-status-discrepancy-table.md` is dated 2026-11-24 and is historical,
  not the current Step 2 result.
- **Step 2 ABI/runtime-identity track:** ADR-0066 records implementation and
  validation evidence on Linux x86-64. Step 1 now identifies Linux x86-64 GNU
  as the sole supported target, but the release gate still requires the
  acceptance run against the selected candidate and complete recorded
  evidence. This focused audit did not perform that run.
- **Steps 3–5, editor, standard library, and website:** the roadmap records
  recent baseline and component-level checks, alongside remaining end-to-end
  and acceptance gaps. Those checks were not repeated or reviewed as part of
  this generics/traits audit, and the experimental stdlib prototype is outside
  the stable beta surface.
- **Step 6 and release approval:** all five first-use tasks in a clean VS Code
  profile, full candidate-set verification, and the 3-to-5-person pilot remain
  release gates. They were not run here and must use one reviewed set of
  revisions, together with the ABI gate.

The same roadmap says generic ABI and opaque runtime type-identity work is
implemented and validated on Linux x86-64 under accepted ADR-0066. Public
stability remains gated on acceptance evidence for every target retained in
the beta support matrix. This is a beta release gate, not a request to redesign
generic monomorphization.

The roadmap's 2026-12-19 review classifies the separately proposed
generic-operations feature as design-only and post-beta unless authorized. This
does not defer the existing Zith-- generic declarations, instantiation,
constraints, or trait applications.

Treat findings as Step 2 discrepancies or evidence gaps first, not automatic
beta implementation blockers. Accepted designs may remain outside the beta
capability set. An unresolved finding blocks publication only when it leaves
a critical or high-priority public claim open, or breaks a beta-advertised
route. The release-blocking generic ABI and runtime-identity track remains
separate and requires target-specific evidence on every supported beta target.

The allocator-default gap needs a Step 4 surface/evidence check, not an
implementation ticket by default. The library reference documents free
functions `make`/`release` through the `std/memory` facade and explicitly
records const-failing `Allocator` defaults as a limitation. The runtime test
currently exercises the equivalent `soon/memory` path, not the stable facade.
`test_qualified_types_through_export_facade` verifies cold/warm type resolution
through `std/memory`, but runs only to `TypeChecked`; it does not establish
runtime behavior for `make`/`release`. Add or identify deterministic runtime
evidence for that stable route. Do not implement trait defaults unless an
approved beta claim promises them.

## Additional Roadmap-Filtered Discrepancies

- **Imported generic trait bound:** direct `from lib` use with
  `T: Convert<i32>` passed a two-module runtime probe, while the alias-qualified
  `T: cv.Convert<i32>` form failed with `E2001` at `cv.Convert`. This is a
  narrow reproduced failure against the qualified-import surface, not evidence
  that all imported generic trait bounds fail. Recheck on the approved
  candidate and decide whether the alias-qualified form is a beta claim.
- **Optional/slice blanket owners:** the spec names `?T` and `[]T` as owner
  forms but demonstrates concrete `?char` and `[]char`. Direct compiler probes
  for `implement ?T` and `implement []T` fail with `E2001: unknown type 'T'`,
  while concrete optional/slice conformance is tested. Resolve the shorthand's
  intended meaning in Step 2 before filing implementation work.
- **Plain named-block `break`:** the language documentation promises
  `break setup;`, while the focused test expects `UnsupportedSyntax` and
  implementation status says spec-only. Resolve as a Step 2 discrepancy.
  Implementation is required only if the behavior remains an advertised beta
  claim. **Disposition, 2026-12-26:** this historical finding was resolved as
  post-beta in ADR-0074 and `docs/Zith--.md`; the compiler continues to reject
  `break name;` with `E2010`. The earlier citation to `docs/09-control-flow.md`
  refers to the separate Zith specification, not the Zith-- contract.
- **Deferred named blocks:** ADR-0074 accepts the feature, but implementation
  status marks it spec-only. Check beta-facing material, examples, and
  first-use tasks before assigning implementation priority.
- **Allocator trait defaults:** the stable `std/memory` facade documents
  free-function `make`/`release` and const-failing trait defaults. The latter
  are a documented limitation, not a bug report. Step 4 still needs to verify
  that the stable facade's promised free-function route has runtime evidence;
  the existing runtime test imports `soon/memory`.
- **Pack spread in `also`:** ADR-0055 records the observing-stage borrow rule
  as incomplete. Treat it as a Step 2 discrepancy and post-beta by default;
  promote it only if an approved beta route depends on it. This is unrelated
  to Zith-- generic type packs.
- **Dynamic trait lookup scope:** dynamic lowering still scans all loaded
  modules for requirements and candidate methods, while ordinary sema method
  lookup is import-aware. The visibility contract is undecided, and no wrong
  dispatch is reproduced. Do not treat the debt as a beta blocker absent a
  beta-route failure.

The detailed local issue drafts are in
[`generics-traits-beta-queries.md`](generics-traits-beta-queries.md), and the
cross-module bounds/lookup analysis is in
[`generics-traits-secondary-audit.md`](generics-traits-secondary-audit.md).

## Tracker Check

The open issue list at audit time contained #84 (integer range inference), #80
(raw call markers), and #79 (loop-local stack allocation). No open issue title
covered generics or traits.

## Recommended Work

1. **Step 2, candidate check:** preserve the two-module alias reproducer as a
   focused regression and rerun it on the approved candidate. Decide whether
   alias-qualified trait bounds are part of an advertised route; fix the
   failure if they are, otherwise document the boundary before publication.
2. **Step 2, discrepancy table:** record explicit dispositions for plain
   named-block `break`, deferred named blocks, expected-result inference,
   observing pack spread, and trait-default/`dyn Trait` lookup visibility.
   These are contract/status or known-debt decisions first, not automatic
   implementation work.
3. **Step 2, evidence quality:** strengthen the missing-bound test to assert
   its intended diagnostic and make the generic-instantiation limit test
   deterministic. Treat both as evidence-quality work unless candidate
   behavior reveals a user-visible failure on an advertised route.
4. **Step 4, stable library:** verify the documented `std/memory` facade with
   a runtime test for the free-function `make`/`release` route. Keep
   const-failing trait defaults classified as a documented limitation unless
   the approved stable API promises them.
5. **Step 6, release gate:** run the complete candidate suite, all five
   first-use tasks, and the 3-to-5-person pilot on one reviewed revision set.
   This audit supplies none of that acceptance evidence. Keep ABI/runtime
   identity acceptance as its separate release-blocking track.

## Issue Drafts

These drafts have not been published. The issue-creation request was rejected
because it would send internal compiler and roadmap details to GitHub. Publish
only after the user explicitly approves that disclosure.

### Completed local pre-audit (do not file as new work)

The focused read-only audit in this file is complete as a pre-audit, but it is
not Step 2 completion or release-candidate evidence. Do not file a duplicate
task to create another generic/trait audit report. The remaining work is the
candidate-specific reconciliation and evidence listed above.

### Trait lookup visibility

Title: `Define trait default visibility before removing global module scans`

The known debt in `docs/implementation-debt.md`, section 10, is that trait
defaults and `dyn Trait` requirements can still be found by scanning all
loaded modules when the trait is not local. Imported conformance itself is
already documented as fixed. The exact visibility rule for defaults is not
settled, so the first task is to agree and document that rule before changing
lookup behavior.

Acceptance after that decision: add coverage for a populated workdir with an
imported trait and unrelated loaded modules, verify trait defaults and
`dyn Trait` requirements do not leak from unrelated modules, preserve valid
local/imported lookups and existing ambiguity diagnostics, and remove the
remaining global scans. Keep the old imported-conformance task closed unless
new evidence reproduces that separate defect.

Labels proposed: `needs-triage`. Do not label this `ready-for-agent` until the
visibility rule is approved.

### Imported generic trait-application coverage

Title: `Cover imported generic trait applications with caller bounds`

Add a multi-module regression that imports a generic trait or implementation,
then instantiates a caller bound such as `T: Convert<i32>`. If supported by
the import contract, cover distinct applications and a default-method case.
Keep the direct-import pass and alias-qualified failure as separate assertions.
The reproduced alias failure should be fixed only if that spelling is retained
in the approved beta surface; otherwise record an explicit contract decision.

Labels proposed: `needs-triage`.

## Sources

- `docs/Zith--.md`: Zith-- contract and documented generic trait owner limits.
- `docs/Zith---implementation.md`: implementation behavior for qualified
  trait method lookup and dynamic dispatch.
- `docs/impl-status.md`: current feature statuses and `dyn Interface` scope.
- `docs/implementation-debt.md`, section 10: resolved imported-conformance
  issue and remaining global lookup debt.
- `docs/plans/zith-minusminus-beta-roadmap.md`, Steps 1 and 2 and the
  release-blocking ABI/runtime-identity track.
- `docs/spec-status-discrepancy-table.md`: historical audit dated 2026-11-24.
- `tests/test-trait-conformance.cpp`,
  `tests/test-generic-constraints.cpp`, and `tests/test-codegen.cpp`: focused
  test coverage.
- `generics-traits-unimplemented-survey.md`: explicit-bound inference boundary
  and the follow-up diagnostic observation for a missing bound.

## Summary

Generic functions and types, trait/interface bounds, nested and imported
instantiation, and expected-result inference are marked working and have
focused coverage. No general generic or trait implementation failure was
established, but a narrow failure was reproduced for an alias-qualified
imported generic trait bound. Other findings include an intentional
unsupported case, a documentation gap, weak test assertions, and
spec/status/compiler discrepancies whose beta priority depends on the
approved surface. The secondary audit and local query drafts contain the
supporting evidence and proposed dispositions.

## Findings

### Intentional exclusion: constraints inferred from use

Zith-- intentionally requires generic methods to use bounds declared on the
generic parameter; it does not infer a trait bound from a method use or from
the concrete argument at a generic call. The Step 2 evidence gap is narrower:
`test_method_only_visible_with_bound` checks only that compilation fails.
The existing test run emits primary `E2006` for the unknown method and a
follow-on `E2007` cascade, not the previously proposed `E3001`. Strengthen
diagnostic coverage without changing the language contract. See
[`generics-traits-unimplemented-survey.md`](generics-traits-unimplemented-survey.md).

### Known limitation: `Result<void, E>` is unsupported

Generic union instantiation rejects `void` and `never` members with `E3001` to prevent invalid layouts reaching LLVM. A focused test verifies the rejection. The status document explicitly says full `Result<void, E>` support remains separate.

Evidence: [impl-status.md](../impl-status.md#L278), [sema-type.cpp](../../src/sema/sema-type.cpp#L728), [test-enum-union-generics.cpp](../../tests/test-enum-union-generics.cpp#L266).

**Candidate ticket:** Support `void` payloads in generic unions.

This is not a beta blocker while `soon/result` remains outside the advertised
beta API and the rejection stays documented. The roadmap's post-beta
classification for the separately proposed generic-operations feature is
unrelated to existing generic unions.

**Acceptance criteria:** Define a unit representation for `void`/`never` union members; instantiate and lower `Result<void, E>`; test success and error construction and the supported result helpers at runtime; retain a regression proving invalid layouts cannot hang codegen.

### Documentation gap: expected-result inference

The status documents describe result-only generic inference and weak-literal precedence. Focused tests cover binding and return contexts, a generic method, and imported `Result` runtime behavior. The canonical spec and implementation notes describe optional-coercion inference, but omit this separate result-context inference behavior.

Evidence: [impl-status.md](../impl-status.md#L49), [Zith--.md](../Zith--.md#L478), [Zith---implementation.md](../Zith---implementation.md#L625), [test-enum-union-generics.cpp](../../tests/test-enum-union-generics.cpp#L209), [test-codegen.cpp](../../tests/test-codegen.cpp#L1467).

**Candidate ticket:** Document expected-result generic inference.

**Roadmap disposition:** Step 2 discrepancy reconciliation. This is a
documentation gap, not an implementation request or a beta blocker by itself.
The instantiator source comment previously listed a typed argument as an
expected-result context and has been corrected. The call path passes
expected-result hints from binding annotations and declared returns. Call
arguments still infer generic parameters by matching against declared
parameter types, but do not provide an expected-result hint to nested calls.

**Acceptance criteria:** Document binding-annotation and declared-return
inference, including weak unsuffixed literal precedence and its limits, in the
spec and implementation notes. Distinguish argument-type unification from
expected-result inference. Add focused coverage only if the approved contract
claims another supported context that lacks it. Do not expand beta scope based
on experimental `soon` modules or the separately proposed post-beta
generic-operations feature.

### Test gap: generic-instantiation explosion boundary

The test repeats the same `nest<i32>` call and therefore reuses one generic
instance. It passes on either success or `GenericExplosion`, so it neither
exercises nor verifies the actual limit of 1024 distinct instances per
`GenericInstantiationPass`.

Evidence: [test-generics-mono.cpp](../../tests/test-generics-mono.cpp#L202), especially the permissive assertion at [line 214](../../tests/test-generics-mono.cpp#L214).

**Candidate ticket:** Make generic-instantiation limit coverage deterministic.

**Acceptance criteria:** Add a fixture that registers 1024 distinct generic
instances successfully and a second fixture that attempts a 1025th distinct
instance. Require `GenericExplosion` (`E3012`) for the latter and verify both
fixtures terminate normally. The cap and insertion check are at
[generic-instantiate.hpp](../../src/comptime/generic-instantiate.hpp#L186) and
[generic-instantiate.cpp](../../src/comptime/generic-instantiate.cpp#L687).

## Worktree Note

The worktree already contained unrelated roadmap, standard-library,
experimental-prototype, and test changes. They were preserved and are not
approved-candidate evidence. The generics/traits reports and alias reproducer
are local audit artifacts. No compiler implementation or registered test
source was changed for this audit.
