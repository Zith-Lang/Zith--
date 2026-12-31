# Local Issue Specs: Language Contracts And Beta

Updated: 2026-12-28

These files are local issue specifications derived from focused language
contract and beta-scope audits. They have not been published to an issue
tracker. The beta roadmap is used to classify priority, not to claim that a
release gate has passed.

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
- [Clarify Zith-- function overload selection](function-overload-selection-contract.md):
  Zith-- contract and documentation decision.
- [Decide optional and slice blanket owners](optional-slice-blanket-owners.md):
  Step 2 contract decision.
- [Confirm deferred named blocks remain post-beta](deferred-named-blocks-beta-scope.md):
  Step 2 beta-scope decision.
- [Decide observing pack-spread scope](observing-pack-spread.md):
  Step 2 contract and beta-scope decision.
- [Define dynamic trait requirement visibility](trait-dynamic-requirement-visibility.md):
  Step 2 visibility decision.
- [Clarify checked array and slice indexing](array-slice-indexing-contract.md):
  Zith-- contract and documentation decision.
- [Clarify named pack and positional conversion semantics](pack-value-contract.md):
  Zith-- contract and documentation decision.
- [Decide module-depth visibility on declarations](module-depth-visibility-contract.md):
  Zith-- contract and support-status decision.
- [Reconcile the soon string contract with the UTF-8 proposal](soon-string-contract-conflict.md):
  owner decision on ADR-0068 versus ADR-0075/0076/0077.
- [Decide the scope of ADR-0073 (`catch`)](open-contract-conflicts.md#catch-observation-scope):
  owner decision on whether `catch` observation is in Zith-- or full Zith only.
- [Decide the generic ABI delta against ADR-0066](open-contract-conflicts.md#generic-abi-delta-still-says-release-blocker):
  owner decision on rewriting or dropping `docs/deltas/generic-abi-type-identity.md`, whose "Release blocker" text contradicts the accepted ADR.
- [Decide whether `dyn Interface` is a Zith-- term](open-contract-conflicts.md#dynamic-interface-term-versus-dyn-interface-contract):
  owner decision between the `CONTEXT.md` avoid-term rule and the `dyn Interface` contract wording.
- [Decide the `Formatable` type set](open-contract-conflicts.md#formatable-type-set-in-the-contract-versus-the-stdlib):
  owner decision on whether `u64` and `i64` belong to the contract's list of seven types.
- [Decide conformance of imported traits](open-contract-conflicts.md#imported-trait-conformance-skips-signature-checks):
  owner decision on whether `implement` checks signatures of traits imported from `std`.
- [Decide the `std = "bundled"` dependency entry](open-contract-conflicts.md#standard-library-listed-as-a-project-dependency):
  owner decision on the `[dependencies]` entry in the project config doc versus `zithc check`.
- [Decide whether ADR-0065 replaces the NRA spec's `MultiWrite` and NRA-11](open-contract-conflicts.md#full-zith-nra-spec-still-defines-multiwrite-and-nra-11):
  owner decision on updating `docs/nra-spec.md` to the atomic-only writer rule.
- [Decide the branch protocol's `forkCount` rule](open-contract-conflicts.md#branch-protocol-plan-keeps-forkcount-as-normative-after-the-adr-0035-banner):
  owner decision on rewriting the plan's NRA Contract section to ADR-0035's per-flow rule.
- [Decide the `void` value-expression rule](open-contract-conflicts.md#void-function-ending-in-a-value-expression-statement):
  owner decision on enforcing or dropping the rule that a `void` body cannot end with a value expression statement.
- [Decide the `AGENTS.md` wording for LLVM-less builds](open-contract-conflicts.md#agents-guide-says-llvm-less-builds-are-parser-and-sema-only):
  owner decision on correcting `AGENTS.md` to say a no-LLVM build runs through VM v2.
- [Decide the checkout named by the agent guide MCP commands](open-contract-conflicts.md#agent-guide-mcp-commands-point-at-the-sibling-checkout):
  owner decision on whether `AGENTS.md` and `docs/memsearch-mcp.md` name `Zith--` or the sibling `Zith` checkout.
- [Decide where the removed `test-sema` coverage goes](open-contract-conflicts.md#test-target-test-sema-is-documented-but-was-removed):
  owner decision on the target that replaces `test-sema` in `AGENTS.md` and the implementation guide.
- [Decide the status of inferred unions from `when` (ADR-0053)](open-contract-conflicts.md#inferred-union-from-when-is-accepted-but-not-implemented):
  owner decision on implementing the bare `union` rule for Zith-- or correcting the ADR status and `impl-status.md`.
- [Unknown `@` call](unknown-at-call-accepted-and-runs-with-exit-44.md): decide whether unknown `@` names are rejected and add the built-in set to `impl-status.md`.
- [Entry file extension](entry-file-extension-is-not-checked-against-zithm.md): decide whether an explicit `.zith` entry file is rejected or the rule is amended.
- [Cache ABI mismatch severity](cache-abi-mismatch-severity-w6001.md): choose `W6001` as a warning or a note, and align contract, catalogue, and emitter.
- [Removed binding keywords](removed-binding-keywords-diagnostics.md): decide the diagnostic code and the `impl-status` row for `mut`, `share`, `unique`, `belong`.
- [Unresolved import text](unresolved-import-diagnostic-text.md): decide whether the contract fixes the unresolved-import diagnostic text.
- [Raw macro example](raw-macro-example-calls-a-function.md): decide whether a raw macro example may call a function.
- [Raw marker on a safe alias](raw-marker-on-a-safe-external-alias.md): decide whether `raw` is required on a safe external alias.
- [Raw cast in a tagged-union branch](raw-cast-inside-a-narrowed-tagged-union-branch.md): decide the contract for a raw cast inside a narrowed tagged-union branch.
- [Mut as a call argument](mut-as-a-call-argument-annotation.md): decide whether `mut` is valid as a call-argument annotation.
- [Control pipeline branch calls a function](control-pipeline-stage-whose-branch-calls-a-function.md): decide the contract for a pipeline stage whose branch calls a function.
- [C runtime surface](c-runtime-surface-versus-external-call-boundary.md): decide whether the `c/...` surface is exempt from the external-call boundary.
- [Allocator contract status](allocator-contract-status-and-open-make-release-defaults.md): decide the status of ADR-0010 and the `make`/`release` defaults.

## Stale Implementation-Document References

These two are text rewrites, not owner decisions: the code is the source.

- [Opaque tag derivation](opaque-tag-derivation-in-the-implementation-document.md): rewrite the implementation document to the code.
- [ZIRL format version reference](zirl-format-version-reference.md): rewrite the stale constant to match `src/zirl/zirl-header.hpp`.

## Confirmed Defects

Found while running the ABI/identity acceptance track (worktree
`abi-acceptance`); all reproduce on the main checkout binary (`16557267`), so
they are pre-existing. Each still needs an owner decision on the resolution
rule, but the defect is established.

- [Homonym type identity](homonym-type-identity.md): resolved. Two same-named
  types from two modules now keep distinct ids and distinct canonical ids, so a
  generic call through each owner runs its own implementation. The registry is
  keyed by (defining module, name) in addition to the bare name.
- [Imported enum value hang](imported-enum-value-hang.md): a qualified imported
  enum variant read into an unannotated local hangs codegen at ~99% CPU.
- [lend to dyn loses mutability](lend-to-dyn-loses-mutability.md): an explicit
  `lend` on an argument whose parameter is a `dyn Trait` is accepted and
  silently drops the mutation; `check` passes for both `cool(b)` and
  `cool(lend b)`, only `run` differs.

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
