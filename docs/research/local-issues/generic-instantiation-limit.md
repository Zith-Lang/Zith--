# Make Generic-Instantiation Limit Coverage Deterministic

Status: implemented, published on `origin/main`. Commit: `31674489`.

## Problem Statement

The current limit test repeatedly requests the same generic instance and
accepts either success or `GenericExplosion`. It does not prove the behavior
at the 1024-distinct-instance boundary.

## Solution

Use generated test input to exercise 1024 distinct instances in one
compilation session and 1025 in another. Require the boundary and diagnostic
outcomes, and require both compilations to terminate.

## User Stories

1. As a compiler maintainer, I want the test to create distinct generic
   instances, so that instance deduplication cannot make the limit check
   vacuous.
2. As a compiler maintainer, I want 1024 distinct instances to succeed, so
   that the documented capacity boundary is tested directly.
3. As a compiler maintainer, I want the 1025th distinct instance to report
   `GenericExplosion` (`E3012`), so that the rejection boundary is stable.
4. As a beta user, I want both boundary cases to terminate normally, so that
   a stress test can detect a user-visible nontermination regression.
5. As a test maintainer, I want generated marker declarations rather than a
   checked-in bulk fixture, so that the test remains reviewable.

## Implementation Decisions

- Keep the change in the existing generic monomorphization test seam.
- Generate 1025 nominal marker types and invoke one generic function once for
  each distinct type.
- Run the 1024-instance and 1025-instance cases in separate compilation
  sessions.
- Require success for 1024 and `GenericExplosion` (`E3012`) for 1025.
- Do not alter the current limit as part of this evidence task.

## Testing Decisions

- Test externally visible compile outcomes and termination, not internal
  instance-map details.
- Test the generic monomorphization module through `test-generics-mono`.
- Replace the existing repeated-instance boundary test as the prior art.
- Build and run the focused target through CMake and CTest.

## Out Of Scope

- Raising or lowering the 1024-instance limit.
- Redesigning generic monomorphization or caching.
- Treating this test gap as a beta blocker absent candidate evidence of
  nontermination or a failure on an advertised route.
- Any API or behavior from `stdlib/experiment`.

## Further Notes

This is a Step 2 evidence-quality task. It does not by itself complete the
candidate discrepancy table or any beta release gate. The source draft is in
[`generics-traits-beta-queries.md`](../generics-traits-beta-queries.md).
