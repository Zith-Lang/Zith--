# Verify `std/memory` Free-Function Allocation And Release

Status: implemented, published on `origin/main`. Commit: `5fbfc888`.

## Problem Statement

The stable `std/memory` facade documents free-function `make` and `release`,
but current runtime coverage exercises `soon/memory`. Type-resolution coverage
through the stable facade does not prove that its documented runtime path
works.

## Solution

Add a deterministic runtime case that imports the stable facade, constructs a
value with its documented free-function `make`, and releases that value with
`release`.

## User Stories

1. As a beta user, I want the documented `std/memory` allocation path to run,
   so that I can rely on the stable API rather than infer behavior from
   type-checking.
2. As a beta user, I want `make` to produce the expected value, so that the
   test covers useful allocation behavior rather than only import resolution.
3. As a beta user, I want the test to call the matching `release`, so that the
   documented resource lifecycle is exercised.
4. As a compiler maintainer, I want stable-facade runtime coverage distinct
   from `soon/memory` coverage, so that experimental success cannot mask a
   stable API regression.
5. As a beta reviewer, I want this evidence tied to Step 4, so that the
   maturity inventory reflects tested stable behavior.

## Implementation Decisions

- Use the existing native runtime test seam.
- Import through `std/memory` and exercise the documented free-function
  `make`/`release` pair.
- Assert the constructed value and complete the release call.
- Keep the existing `soon/memory` runtime case separate.
- Keep const-failing allocator trait defaults classified as a documented
  limitation.

## Testing Decisions

- Test externally visible runtime behavior through the stable facade.
- Test the code-generation/runtime module that already hosts imported memory
  runtime coverage.
- Use the existing `soon/memory` runtime test and stable-facade type-resolution
  test as prior art, without treating either as sufficient runtime evidence.
- Build and run the focused `test-codegen` target.

## Out Of Scope

- Promoting `soon/memory` modules to stable.
- Changing the documented const-failing trait defaults.
- Replacing the stable facade with `soon/memory`.
- Any API or behavior from `stdlib/experiment`.

## Further Notes

This is a Step 4 surface and runtime-evidence check. The beta roadmap requires
runtime evidence for each promised stable behavior. The source draft is in
[`generics-traits-beta-queries.md`](../generics-traits-beta-queries.md).
