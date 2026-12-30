# Define Trait-Default And Dynamic Requirement Visibility

Status: needs-triage

Register entry: [open-contract-conflicts.md](open-contract-conflicts.md).

## Problem Statement

Ordinary method lookup uses visible imports and aliases, while dynamic trait
and interface lowering still scans loaded modules for requirements and
candidate methods. The visibility contract is unresolved, and the audit has
not reproduced incorrect dispatch.

## Solution

Agree on and document the visibility rule before changing dynamic lowering.
Then test imported traits in a populated workdir and ensure unrelated loaded
modules cannot supply dynamic requirements or vtable methods.

## User Stories

1. As a language user, I want dynamic trait requirements to follow a defined
   visibility rule, so that importing an unrelated module does not change
   dispatch.
2. As a language user, I want valid local and imported trait use to remain
   accepted, so that restricting accidental global lookup does not break
   visible declarations.
3. As a language user, I want ambiguity reported when visible candidates
   conflict, so that dispatch does not depend on module processing order.
4. As a compiler maintainer, I want the rule decided before removing global
   scans, so that implementation behavior follows an explicit contract.
5. As a beta reviewer, I want a reproduced beta-route failure before calling
   this release-blocking, so that known debt is not mislabeled as a confirmed
   defect.

## Implementation Decisions

- Resolve and document visibility before changing dynamic lowering.
- Preserve valid local and imported lookup behavior under the chosen rule.
- Ensure unrelated loaded modules cannot provide requirements or vtable
  methods unless the approved rule makes them visible.
- Preserve ambiguity diagnostics for conflicting visible candidates.
- Record the disposition in the Step 2 discrepancy table.

## Testing Decisions

- Test externally visible dynamic dispatch and diagnostics in a populated
  workdir containing unrelated modules.
- Cover valid local and imported traits, unrelated-module isolation, and
  ambiguity.
- Use the existing populated-workdir conformance coverage as prior art.
- Add no visibility assertion until the contract is approved.

## Out Of Scope

- Broad changes to ordinary sema method lookup.
- Treating global scanning as a reproduced wrong-dispatch defect without a
  failing case.
- Making this a beta blocker absent an affected advertised route.
- Any API or behavior from `stdlib/experiment`.

## Further Notes

This is a Step 2 known-debt disposition. The current evidence establishes
residual global scans but not incorrect dispatch. The source draft is in
[`generics-traits-beta-queries.md`](../generics-traits-beta-queries.md).
