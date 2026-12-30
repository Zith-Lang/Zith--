# Resolve Alias-Qualified Imported Generic Trait Bounds

Status: needs-triage

Register entry: [open-contract-conflicts.md](open-contract-conflicts.md).

## Problem Statement

A direct import of a generic trait bound passed the preserved probe, while the
equivalent module-alias-qualified bound failed with `E2001`. The audit has not
established whether the alias-qualified spelling is part of the approved beta
contract or an advertised route.

## Solution

Recheck the behavior against an approved candidate and record the Step 2
contract decision. If the spelling is in scope, support and test it. If it is
out of scope, clarify the contract before treating the failure as an
implementation defect.

## User Stories

1. As a language user, I want the contract to say whether an imported trait
   can be named through a module alias, so that I know which bound spelling is
   supported.
2. As a language user, I want direct and alias-qualified imports to behave
   consistently when both are supported, so that module naming does not
   change trait-bound meaning.
3. As a compiler maintainer, I want the existing direct-import success kept
   distinct from the alias-qualified case, so that a narrow failure is not
   misreported as general imported-bound failure.
4. As a beta reviewer, I want the behavior checked against the approved
   candidate and beta claims, so that unresolved scope does not become an
   unsupported release blocker.

## Implementation Decisions

- Treat this as a contract and candidate-scope decision before implementation.
- Preserve the passing direct-import case.
- If alias-qualified bounds remain in scope, resolve the bound to the intended
  generic trait application and exercise dispatch through it.
- Include a distinct trait application to guard against name-only lookup.
- Record the disposition in the Step 2 discrepancy table.

## Testing Decisions

- Test external compile and dispatch behavior across separate modules.
- Keep direct-import and alias-qualified forms as separate assertions.
- Use the preserved two-module reproducer as prior art.
- Add no implementation assertion until the contract decision is recorded.

## Out Of Scope

- General redesign of imported trait lookup.
- Claiming all imported generic trait bounds are broken.
- Any unrelated dynamic trait visibility change.
- Any API or behavior from `stdlib/experiment`.

## Further Notes

The observed alias-qualified form failed with `E2001`, while the direct
`from lib` form passed. This is a Step 2 discrepancy candidate, not yet a
confirmed beta defect. See the preserved reproducer and audit links in
[`generics-traits-beta-queries.md`](../generics-traits-beta-queries.md).
