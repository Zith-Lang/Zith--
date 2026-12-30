# Clarify Optional And Slice Blanket Owner Patterns

Status: needs-triage

Register entry: [open-contract-conflicts.md](open-contract-conflicts.md).

## Problem Statement

The specification names optional and slice owner forms, but its examples use
concrete owners. The compiler accepts concrete optional and slice
implementations while the preserved generic `?T` and `[]T` probes fail with
`E2001`. The contract does not yet say whether these are blanket patterns.

## Solution

Record an owner decision in the Step 2 discrepancy table. If the forms are
concrete-only, clarify the contract and retain positive and negative tests. If
blanket patterns are intended, define their binding, conformance, and overlap
rules before changing compiler behavior.

## User Stories

1. As a language user, I want to know whether `?T` and `[]T` denote generic
   owners or only describe concrete owner shapes, so that I can predict which
   implementations are valid.
2. As a language user, I want concrete optional and slice examples to remain
   valid if blanket patterns are not part of the contract, so that narrowing
   the contract does not remove demonstrated behavior.
3. As a language user, I want blanket behavior defined across multiple inner
   types if it is supported, so that a single example does not hide a
   concrete-only implementation.
4. As a compiler maintainer, I want invalid and conflicting implementations
   specified before implementing blanket matching, so that overlap behavior
   is deterministic.
5. As a beta reviewer, I want the owner decision recorded against the
   candidate and public claims, so that a known limitation is not mislabeled
   as a defect.

## Implementation Decisions

- Resolve the language-contract question before compiler changes.
- If concrete-only, clarify the specification and preserve concrete positive
  tests plus negative blanket-form tests.
- If blanket patterns are intended, define generic binding, conformance, and
  overlap behavior before adding support.
- Record the disposition in the Step 2 discrepancy table.

## Testing Decisions

- Test externally visible acceptance and rejection of owner implementations.
- Cover concrete optional and slice owners in either outcome.
- If blanket patterns are approved, test multiple inner types and invalid or
  conflicting implementations.
- Use the preserved optional and slice probes and focused conformance tests as
  prior art.

## Out Of Scope

- Implementing blanket owners before the contract is approved.
- Treating passing concrete-owner examples as proof of blanket support.
- Any API or behavior from `stdlib/experiment`.

## Further Notes

The current probes fail with `E2001: unknown type 'T'`, while concrete
`?char` and `[]u8` implementations pass. This is a confirmed implementation
limitation but not yet a confirmed defect. See the preserved owner-pattern
sweep and reproducer links in
[`generics-traits-beta-queries.md`](../generics-traits-beta-queries.md).
