# Full-Zith Capability and Effect Contracts

This note records the Full-Zith design decisions confirmed in the 2026-11-28
discussion. It is a design record, not yet the canonical specification, and it
does not change Zith--. The existing capability syntax in `docs/` has not yet
been updated to match this proposal.

## Capability Clauses

- Use `uses` for positive capability requirements, replacing `using`.
- Use `forbid` for negative capability requirements, replacing `only not`.
- In the discussed form, a named `where` target directs the clauses to that
  parameter, such as `callback`. Without a named target, the clauses apply to
  the function body.
- The discussed callback form is:

  ```zith
  fn cool(callback) where callback uses: Capacity forbid: Fs
  ```

- Spell context selection as `uses context Name`, for example
  `uses context SQL`, instead of `use Name` for that purpose.
- Capability clauses and NRA resource-effect declarations are separate
  contracts. The positive `only(X)` form and the complete clause placement
  grammar were not settled in this discussion.
- Still open: which parameter kinds may be named by `where`; where
  `uses context Name` activates the context; and whether a context clause
  requires a reachable use of that context.

## Declared Global Inputs

- A function explicitly declares the globals it accesses in its signature,
  using effect modes such as `read` and `write`. The discussed shape is:

  ```zith
  fn update(): Unit uses: read Config, write State
  ```

- A declared global is a ghost parameter: callers do not pass it as an
  ordinary argument, but analysis treats it as an ordinary input parameter.
  The declaration makes global dependencies visible in the signature and
  deliberately makes undeclared global access harder to write.
- An `@honest` result may depend on explicit parameters and declared global
  ghost parameters. Side effects remain permitted when they do not affect the
  result.
- `@pure` rejects global access, including access to a declared global.
- Use of undeclared globals is not honest. Unannotated `extern` access is
  impure. Volatile access (`#[volatile]`), atomic access, and selected
  intrinsics or assembly are also impure sources. Reading an external value
  such as the computer clock and using it to decide a result is impure.

## Conditional Effect Summaries

- Consider early returns in source order and retain the guard condition with
  the effect it controls.
- A summarized path must be honest and contain no impure operation.
- A guard must be expressible in terms of parameters, including declared
  global ghost parameters. Equivalent conditions count as related.
- Use NIA to establish a guard from the caller's available facts. Apply a
  summary only when that proof succeeds.
- Information that cannot be represented and stored is not eligible for a
  summary. If the caller cannot establish a condition, use the conservative
  fallback.
- These summaries describe effects already implied by the relevant types.
  They do not create separate ownership rules for each effect.

## NRA Effects To Preserve

- A move restored on every control-flow path has no persistent move effect at
  the caller.
- A bind records its dependency on each resource as a dependent edge.
- Passing an `own` resource to a parameter keeps the resource `taken` for as
  long as the callee retains ownership.

The current `docs/nra-spec.md` describes derived per-argument effect headers.
The explicit global declarations and conditional summaries above are proposed
contracts that still need reconciliation with that canonical document.
