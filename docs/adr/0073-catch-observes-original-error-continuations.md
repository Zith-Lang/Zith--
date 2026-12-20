# Catch Observes Original Error Continuations

Status: accepted

`catch` observes eligible operation failures without replacing the operation's control-flow
continuation. It runs for each failure, including intermediate failures in an `or` chain, so
fallthrough or error re-emission continues along the original error path. This supersedes the
`fail`/`catch` handler distinction in
[ADR-0030](0030-failable-invalid-state-model.md).

## Context

ADR-0030 described a lexical `fail` handler for error values and a separate `catch` handler
attached to `with` initialization. The full-Zith design moved `with` and its any-invalid-state
initialization handler to the standard library, with `invalid` as a provisional handler name.
The lexical operation-failure observer is named `catch`.

The earlier description treated an unresumed error as continuing propagation. That wording made
`catch` sound like it decided whether execution left the current operation. It also left unclear
whether the observer ran on intermediate errors in an `or` chain.

## Decision

- A `catch` declaration is top-level in its containing scope, cannot be nested, and observes
  failures after its declaration until the scope ends.
- A `catch` observes each failed operation whose invalid value implements `Error`. It does not
  observe `Nil` or other invalid values without `Error`.
- A `catch` is inactive inside its own body.
- Falling through preserves the original error. Re-emitting an enriched error replaces the error
  value. Both continue through the operation's original error continuation.
- The continuation chooses the control flow. An `or` fallback continues after an invalid result.
  Postfix `!` propagates an invalid result from the enclosing function. `catch` itself does
  neither.
- `resume x` replaces the failed operation's result with a valid value and continues through its
  success continuation. The value must match the operation's success type. In an `or` chain, this
  success prevents later alternatives from running.
- The standard-library `with` initialization handler remains distinct. It receives any invalid
  initialization value, including `Nil`, and does not handle operations in the body.

## Consequences

- One lexical observer can run several times while an `or` chain evaluates its alternatives.
- Observing an intermediate error does not prevent `or` from evaluating the next fallback.
- A recovery value changes the operation result. Fallthrough and error re-emission preserve the
  operation's existing error path.
- The exact standard-library API for `with`, the provisional handler name `invalid`, and the
  syntax for re-emitting an enriched error remain open.
