# Open Contract And Beta-Scope Decisions

Date: 2026-12-27

This register contains the six local issues that still need an owner decision.
It is an index, not a language decision or a release-candidate audit. The
compiler probes cited by the dossiers used a dirty worktree and do not
establish behavior on an approved beta candidate. No entry by itself
authorizes a contract change or compiler implementation.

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

The resolved named-block exit decision is not part of this register. See
[`named-block-break-contract.md`](named-block-break-contract.md) for the
2026-12-26 post-beta disposition.
