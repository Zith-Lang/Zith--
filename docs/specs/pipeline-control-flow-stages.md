# Zith-- Control-Flow Pipeline Stages

Status: implemented.

This spec defines how `if`, `when`/`match`, and `for` expressions behave as
stages in `|>` and `also`. It records the contract accepted by
[ADR-0070](../adr/0070-control-flow-expressions-as-pipeline-stages.md).

## Problem Statement

Before this extension, pipeline stages expressed transformations and effects
through ordinary expressions only. A branch or loop could not directly select
or compute the next chain value, so local control flow could require an
otherwise unnecessary helper function. Extending the stage position had to
preserve pipeline ownership, result typing, and the restriction against
control flow escaping a stage.

## Solution

Allow `if`, `when`/`match`, and every existing `for` form in both pipeline
operators. In `|>`, each execution path consumes `it` exactly once and the
control expression's ordinary result becomes the next chain value. In
`also`, the expression may observe `it` under the existing read-only borrowing
rules, its result is discarded, and the chain retains its source value.

```zith
source
    |> if (checkA(view it) and checkB(view it)) {
        consume(it)
    } else {
        consume(it)
    };

args |> for (arg in move it) { handle(arg); }
args also for (arg in view it) { log(arg); }
```

The condition may observe `it` more than once. The selected branch still
consumes it once. The consuming loop transfers its iterable once, independent
of how many times its body executes.

## Requirements

1. A pipeline expression may use `if`, `when`, `match`, or any existing `for`
   form as a stage after either `|>` or `also`.
2. A pipeline stage may not use `while`. This spec does not change whether
   `while` is available outside pipeline stages.
3. A `|>` stage must consume `it` exactly once on every execution path. The
   ordinary result of the stage becomes the input to the next stage.
4. A `|>` stage whose control expression returns `void` produces `void`.
   It does not preserve the previous chain value implicitly. A later stage
   must accept that ordinary result type.
5. A consuming stage may observe `it` in its conditions before transferring
   it. Such observations must follow ordinary ownership rules and do not
   count as consumption.
6. A consuming `if` must consume `it` exactly once on every branch that can
   execute. When there is no `else`, the false path must also consume `it`;
   otherwise the stage is invalid.
7. A consuming `when` or `match` uses `it` as its subject. The selected arm
   must satisfy the ordinary result-type rules, and a value-producing
   expression must satisfy the ordinary exhaustivity rules.
8. A `for` stage has the result of the same `for` expression used outside a
   pipeline. An effect-only loop returns `void`.
9. A consuming `for-in` stage transfers `it` as the iterable once, for
   example `for (arg in move it)`. The loop body operates on its loop binding.
   Zero, one, or multiple body iterations do not change the iterable's single
   transfer.
10. Consumption performed only inside a loop body counts only on paths where
    that body executes. If the loop can execute zero times, such body
    consumption alone does not satisfy the exactly-once requirement.
11. An `also` stage keeps the source value as the chain value and discards
    the control expression's result. `it` remains subject to the existing
    read-only, non-escaping borrow rules.
12. In a consuming stage, conditions combined with `and`, `or`, or `xor` are
    ordinary condition expressions, not nested pipeline stages. They may
    observe `it` more than once, subject to ordinary ownership rules.
13. `break` and `continue` may target loops declared inside the control-flow
    stage. They may not escape the stage. `return` and `jump` remain
    invalid within a pipeline stage.
14. Pipeline stages remain non-nestable. A separate pipeline inside a
    non-capturing anonymous function remains independent and uses its own
    `it`.
15. The extension does not add implicit cleanup. Existing ownership and
    explicit cleanup obligations continue to apply.

## User Stories

1. As a pipeline author, I want an `if` stage to choose the next value without
   defining a helper function solely to contain the branch.
2. As a pipeline author, I want a `when` or `match` stage to select a
   value-producing arm using the current pipeline value as its subject.
3. As a pipeline author, I want a `for` stage to express iteration directly
   in a pipeline while retaining the loop's ordinary result type.
4. As a pipeline author, I want to observe `it` in a compound condition before
   consuming it in the selected branch.
5. As a pipeline author, I want a consuming `for-in` stage to transfer its
   iterable once even when the loop body runs zero or many times.
6. As a pipeline author, I want `also` to permit local control flow for
   effects while retaining the original chain value.
7. As a pipeline author, I want the compiler to reject a consuming stage when
   any reachable path skips or repeats consumption.
8. As a pipeline author, I want ordinary type, exhaustivity, ownership, and
   cleanup rules to continue to apply inside these stages.

## Implementation Decisions

- Extend stage recognition for `if`, `when`/`match`, and existing `for`
  forms in both pipeline operators.
- Reuse ordinary control-expression result typing. Do not special-case `void`
  to preserve the input.
- Reuse per-path consumption analysis for `|>`, including missing paths and
  loop zero-iteration paths.
- Count transfer of a `for-in` iterable separately from execution of its
  body.
- Keep `also` result-discarding and source-preserving, with its existing
  read-only borrow restrictions.
- Keep stage-local control transfer rules and the non-nesting restriction.
- Do not introduce cleanup behavior as part of this feature.

## Testing Decisions

- Use `tests/test-hir-lower-modern.cpp` for accepted and rejected control
  stages, HIR lowering, and per-path consumption diagnostics.
- Use `tests/test-codegen.cpp` for end-to-end execution and observable results
  of value-producing branches, `when`/`match`, loops, and `also` stages.
- Cover both `|>` and `also` for each supported control-expression family.
- Verify that `void` remains the stage result and that a following stage is
  checked against that result.
- Verify consuming `if` behavior with both branches, a missing `else`, and
  mutually exclusive consumption.
- Verify `when`/`match` subject consumption, ordinary arm result typing, and
  exhaustivity diagnostics.
- Verify consuming `for-in` transfer with zero and multiple iterations, and
  reject consumption confined to a body on a path that may execute zero
  times.
- Verify observing `also` loops preserve the input for a following stage and
  reject escaping borrows.
- Verify local `break`/`continue` behavior and rejection of stage-escaping
  `break`/`continue`, `return`, and `jump`.
- Verify nested pipeline rejection and independent pipelines inside
  non-capturing anonymous functions.

## Out of Scope

- `while` as a pipeline stage.
- Implicit preservation of `it` when a stage returns `void`.
- Implicit cleanup or changes to ownership and cleanup rules.
- Nested pipeline stages or new control-transfer forms.
- Changes to control-flow syntax or behavior outside pipeline stages.

## Further Notes

The accepted language decision is recorded in ADR-0070. Current compiler
support is recorded in `docs/impl-status.md`.

## Implementation Protocol

Keep this feature's decision record local in this spec and
[ADR-0070](../adr/0070-control-flow-expressions-as-pipeline-stages.md). An
external issue is not a prerequisite.

For future changes to this contract:

1. Record the accepted behavior here and in ADR-0070 before changing compiler
   behavior. Keep open questions separate from requirements.
2. Add sema/HIR tests for each accepted and rejected path, including ownership,
   result typing, and stage-boundary transfers.
3. Add runtime coverage when the change affects observable control flow or
   source-value preservation.
4. Implement against those tests and run the focused targets through the
   existing CMake build and CTest registration.
5. Update `docs/impl-status.md`, `docs/09-control-flow.md`, and
   `docs/Zith--.md` only after the focused tests pass. Update
   `docs/Zith---implementation.md` when implementation mechanics change.
6. Review the full diff and `git diff --check`. Report unavailable
   dependencies and unrun tests without changing unrelated fixtures.
