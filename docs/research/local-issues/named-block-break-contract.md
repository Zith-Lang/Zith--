# Reconcile `break` From Plain Named Blocks

Status: resolved. Decision: post-beta. The contract, the status row and ADR-0074
now say so. The compiler keeps rejecting `break name;` with `E2010`.

## Problem Statement

The language documentation promises that `break setup;` exits a plain named
block, but the focused compiler test expects this form to fail with
`UnsupportedSyntax`. The implementation status records the behavior as
spec-only.

## Solution

Recheck the claim on an approved candidate and decide whether plain
named-block exits belong in the beta contract. Either implement the approved
behavior with focused coverage or revise the contract and dependent claims.

## User Stories

1. As a language user, I want named-block exit behavior to match the
   specification, so that documented control flow compiles as described.
2. As a language user, I want invalid block labels rejected clearly, so that
   a typo does not exit an unintended block.
3. As a compiler maintainer, I want the acceptance decision based on an
   approved candidate, so that dirty-worktree observations do not become
   beta behavior claims.
4. As a beta reviewer, I want the Step 2 disposition recorded, so that
   examples and status do not promise unsupported control flow.

## Implementation Decisions

- Treat this as a public-claim and contract decision before implementation.
- If accepted for beta, implement `break setup;` for a plain named block and
  define invalid-label behavior.
- If not accepted, revise the contract and dependent examples or claims.
- Record the decision in the Step 2 discrepancy table.

## Testing Decisions

- Test externally visible compilation and control-flow behavior.
- If implemented, cover a valid named-block exit and an invalid label.
- Use the existing focused control-flow expectation as prior art.
- Run the relevant compiler test on the approved candidate revision.

## Out Of Scope

- Expanding unrelated loop `break` or `continue` behavior.
- Implementing the feature solely because design text describes it.
- Any API or behavior from `stdlib/experiment`.

## Further Notes

This item is a Step 2 discrepancy, not an automatic implementation blocker.
The source draft is in
[`generics-traits-beta-queries.md`](../generics-traits-beta-queries.md).
