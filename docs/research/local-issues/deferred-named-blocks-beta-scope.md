# Confirm Deferred Named Blocks Remain Outside The Beta Surface

Status: needs-triage

Register entry: [open-contract-conflicts.md](open-contract-conflicts.md).

## Problem Statement

Deferred named blocks have an accepted design record, but implementation
status remains `Spec only`. The audit has not established whether a beta-facing
claim, example, or first-use route depends on the feature.

## Solution

Check beta-facing material for dependencies on deferred named blocks. If none
exist, retain the explicit post-beta status and document the limitation. If a
beta route depends on the feature, remove that dependency or create a
separately approved implementation task.

## User Stories

1. As a beta user, I want examples and first-use tasks to use implemented
   behavior, so that the advertised path can be completed.
2. As a beta user, I want deferred named blocks identified as unsupported
   when relevant, so that an accepted design is not mistaken for compiler
   support.
3. As a compiler maintainer, I want beta dependencies found before deciding
   implementation priority, so that effort follows actual user-facing routes.
4. As a beta reviewer, I want the status and public claims reconciled, so that
   `Spec only` behavior is not presented as working.

## Implementation Decisions

- Audit beta-facing claims, examples, and first-use tasks before choosing an
  implementation scope.
- If there is no dependency, retain post-beta status and document the
  limitation.
- If a dependency exists, remove it from the beta route or create a separate
  implementation specification with positive and negative behavior.
- Record the disposition in the Step 2 discrepancy table.

## Testing Decisions

- Test any changed beta example or first-use route through its existing
  compiler test seam.
- If implementation is separately approved, add positive and negative
  compiler tests for the defined deferred-block semantics.
- Use the accepted design record and current implementation-status entry as
  prior art.

## Out Of Scope

- Implementing deferred named blocks solely because the design is accepted.
- Expanding the beta feature list without a beta-route dependency.
- Any API or behavior from `stdlib/experiment`.

## Further Notes

The default disposition is post-beta unless an advertised beta route depends
on this feature. This is a Step 2 status and claim reconciliation. The source
draft is in
[`generics-traits-beta-queries.md`](../generics-traits-beta-queries.md).
