# Assert The Missing-Bound Diagnostic

Status: implemented, published on `origin/main`. Commit: `f22f3331`.

## Problem Statement

The negative generic-constraint test passes when compilation fails for any
reason. It can therefore miss a regression in the diagnostic for calling a
generic method without declaring the required trait bound.

## Solution

Strengthen the existing test to require the intended primary diagnostic at the
generic method use while preserving the positive explicit-bound case.

## User Stories

1. As a compiler maintainer, I want the negative test to require `E2006`, so
   that unrelated failures do not masquerade as correct constraint checking.
2. As a language user, I want an unbounded generic method call to point to the
   method use, so that I can see which constraint is missing.
3. As a language user, I want the explicitly bounded call to remain accepted,
   so that the diagnostic assertion does not narrow valid behavior.
4. As a beta reviewer, I want this `Working` constraint claim backed by a
   precise regression test, so that Step 2 has evidence for the recorded
   behavior.

## Implementation Decisions

- Keep the change at the existing generic-constraint test seam.
- Preserve the positive `T: Printable` case.
- Require primary `E2006` for the negative generic method use.
- If the current follow-on `E2007` remains, assert that `E2006` is first.
- Do not change diagnostic cascade behavior solely to satisfy this test.
- Do not infer a bound from a concrete call argument.

## Testing Decisions

- Test externally visible acceptance and diagnostic behavior, including the
  primary diagnostic and its ordering.
- Test the existing generic-constraint module.
- Use the current positive explicit-bound case and negative missing-bound case
  as prior art.
- Build and run `test-generic-constraints` through the existing CMake and CTest
  targets.

## Out Of Scope

- Inferring trait bounds from use.
- Redesigning diagnostic cascades or changing unrelated constraint errors.
- Any API or behavior from `stdlib/experiment`.

## Further Notes

This is a Step 2 evidence-quality task, not a claim that inferred-bound
support is missing. The source draft is in
[`generics-traits-beta-queries.md`](../generics-traits-beta-queries.md).
