# Control-Flow Expressions as Pipeline Stages

Status: accepted and implemented.

## Context

Before this extension, pipeline stages expressed transformations and effects
through ordinary expressions. Control-flow constructs such as `if`, `when`,
and `for` could produce useful values or effects, but were not valid as
pipeline stages. Requiring an extra function solely to host a branch or loop
made one-line and local pipeline code unnecessarily indirect.

The existing ownership contract still applies: `|>` transfers `it` exactly
once on every execution path, while `also` observes it without changing the
chain value. Control flow must not escape a stage, and cleanup remains
explicit.

## Decision

- Control-flow expressions are valid stages in both `|>` and `also`.
- The initial set is `if`, `when`/`match`, and every existing `for` form.
  `while` is not included.
- A `|>` stage consumes `it` exactly once on every execution path. The stage
  result becomes the next chain value. A `void` result remains `void`; it does
  not implicitly preserve `it`, and later stages follow ordinary type rules.
- A consuming stage may observe `it` in conditions before transferring it.
  Conditions joined by `and`, `or`, or `xor` remain ordinary condition
  expressions, not nested pipeline stages. Such observations follow the
  ordinary ownership rules and do not count as consumption.
- A consuming `if` must consume `it` on every path. If it has no `else`, the
  path where its condition is false must still consume `it`, or the stage is
  rejected.
- A consuming `when`/`match` uses `it` as its subject. Its selected arm
  follows the ordinary result-type and exhaustivity rules.
- A `for` stage has the result of its ordinary `for` expression, including
  `void` for effect-only loops. In a `for-in` stage, the iterable transfers
  `it` once, for example `for (arg in move it)`. The loop body uses its loop
  binding, so zero or multiple iterations do not change the stage's
  consumption count.
- An `also` stage keeps the source value and discards the control expression's
  result. Its control expression may observe `it` under the existing
  read-only, non-escaping borrow rules.
- `break` and `continue` may target loops declared inside the stage. They may
  not escape the stage. `return` and `jump` remain rejected.
- Pipeline stages remain non-nestable. A separate pipeline inside a
  non-capturing anonymous function keeps the existing independent-stage rule.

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
consumes it once. The consuming loop transfers its iterable once, while the
observing loop leaves the chain value available to later stages.

## Considered Options

- **Limit stages to calls and blocks.** Rejected. It forces trivial control
  flow into helper functions and prevents a loop or branch from directly
  expressing the next pipeline result.
- **Preserve `it` implicitly when a stage returns `void`.** Rejected. It would
  make `|>` result behavior depend on an implicit special case and blur the
  distinction from `also`.
- **Allow nested pipelines in control-flow stages.** Rejected for this
  extension. Boolean condition composition is not a nested pipeline, but a
  pipeline operator inside a stage remains disallowed.

## Consequences

- Ownership checking must continue to analyze every control-flow path,
  including short-circuit conditions and loop bodies.
- `for-in` consumption is determined by transfer of the iterable, not by the
  number of loop iterations.
- The compiler implements the stage rules in sema and HIR lowering, with
  runtime coverage in `tests/test-codegen.cpp`. `docs/impl-status.md` records
  the current verified support.
- The spec and ADR are the local decision record. Creating an external issue is
  not required to preserve or implement this design.
