# Open Contract And Beta-Scope Decisions

Date: 2026-12-27

This register contains the local issues that still need an owner decision.
It is an index, not a language decision or a release-candidate audit. The
compiler probes cited by the dossiers used a dirty worktree and do not
establish behavior on an approved beta candidate. No entry by itself
authorizes a contract change or compiler implementation.

Two entries below are **confirmed defects**, not open contract questions:
[homonym type identity](#homonym-type-identity) and
[imported enum value hang](#imported-enum-value-hang). They were found while
running the ABI/identity acceptance track on the `abi-acceptance` worktree and
are reproduced on the main checkout binary (revision `16557267`), so they are
pre-existing. Each still needs an owner decision on the resolution rule, but
its defect status is already established.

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

**Decision:** Choose the resolution rule for a same-named type from two
modules. The compiler already refuses the analogous value case with `E2002:
duplicate binding`; the type case must refuse or stay module-qualified, never
silently pick one. Then add regression coverage that two same-named types get
distinct canonical ids.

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
