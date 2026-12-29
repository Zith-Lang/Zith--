# Local Issue Specs: Generics, Traits, And Beta

Date: 2026-12-24

These files are local issue specifications derived from the focused
generics-and-traits audit. They have not been published to an issue tracker.
The beta roadmap is used to classify priority, not to claim that a release
gate has passed.

[`open-contract-conflicts.md`](open-contract-conflicts.md) is the current
register of unresolved contract and beta-scope decisions. Its entries require
an owner decision before they become implementation work.

## Implemented Locally, Unpublished

- [Assert the missing-bound diagnostic](missing-bound-diagnostic.md): Step 2
  evidence, commit `f22f3331`.
- [Test the generic-instantiation limit](generic-instantiation-limit.md):
  Step 2 evidence, commit `31674489`.
- [Verify stable `std/memory` allocation](stable-std-memory-make-release.md):
  Step 4 runtime evidence, commit `5fbfc888`.

These commits add focused local regression coverage. They do not complete the
beta roadmap's Step 2 discrepancy review, Step 4 maturity gate, or Step 6
release gate. No issue or label was published.

## Needs Triage

- [Resolve alias-qualified generic trait bounds](alias-qualified-trait-bounds.md):
  Step 2 contract and candidate-scope decision.
- [Document expected-result generic inference](expected-result-generic-inference.md):
  Step 2 contract and documentation decision.
- [Decide optional and slice blanket owners](optional-slice-blanket-owners.md):
  Step 2 contract decision.
- [Confirm deferred named blocks remain post-beta](deferred-named-blocks-beta-scope.md):
  Step 2 beta-scope decision.
- [Decide observing pack-spread scope](observing-pack-spread.md):
  Step 2 contract and beta-scope decision.
- [Define dynamic trait requirement visibility](trait-dynamic-requirement-visibility.md):
  Step 2 visibility decision.

## Confirmed Defects

Found while running the ABI/identity acceptance track (worktree
`abi-acceptance`); both reproduce on the main checkout binary (`16557267`), so
they are pre-existing. Each still needs an owner decision on the resolution
rule, but the defect is established.

- [Homonym type identity](homonym-type-identity.md): two same-named types from
  two modules share one canonical id, so a generic call through the shadowed
  owner runs the wrong implementation. The stdlib repeats type names across
  modules.
- [Imported enum value hang](imported-enum-value-hang.md): reading an imported
  enum variant into an unannotated local hangs codegen at ~99% CPU. The stdlib
  uses this pattern.

## Needs Triage (contract and scope)

- [Generic overloads by arity](generic-arity-overload.md): same-name generic
  functions differing only in parameter count fail with `E2007`; decide whether
  they belong to the contract (the roadmap Step 2 lists "generic argument
  arity" as a coverage case).

## Resolved Locally

- [Reconcile plain named-block exits](named-block-break-contract.md):
  resolved on 2026-12-26 as post-beta under ADR-0074. The compiler continues
  to reject `break name;` with `E2010`.

## Experiment Boundary

[`stdlib/experiment`](stdlib-experiment-boundary.md) is intentionally separate
from every issue above. Its sources, behavior fixtures, CMake registration,
and Sequenta cards remain prototype work. They are not part of the stable
`std/` API, the `soon/` promotion path, or the beta issue acceptance criteria.

The original evidence and draft wording remain in
[`generics-traits-beta-queries.md`](../generics-traits-beta-queries.md).
These specs are an issue-oriented view of that research, not a replacement
for its probes or audit findings.
