# Reconcile `break` From Plain Named Blocks

Status: resolved. Decision: post-beta. The contract, the status row and ADR-0074
now say so. The compiler keeps rejecting `break name;` with `E2010`.

## Historical Problem Statement

The original audit found conflicting documentation and compiler behavior.
This finding predates the 2026-12-26 decision below and is retained as audit
history.

## Resolution, 2026-12-26

`break name;` for an immediate named block is post-beta, not a beta contract.
The compiler rejects it with `E2010`. ADR-0074, `docs/Zith--.md`, and
`docs/impl-status.md` record this disposition. The old citation to
`docs/09-control-flow.md` was not evidence for Zith-- because that chapter
belongs to the separate Zith specification.

This resolves the beta-scope question. Any post-beta implementation remains a
separate task requiring explicit approval.

## Testing Decisions

- Keep the rejection covered by `test_break_to_named_block_is_rejected`.
- If post-beta implementation is approved, add positive control-flow coverage
  and diagnostics for unknown or ambiguous names.

## Out Of Scope

- Expanding unrelated loop `break` or `continue` behavior.
- Implementing the feature solely because design text describes it.
- Any API or behavior from `stdlib/experiment`.

## Further Notes

The original finding remains in the historical audit draft at
[`generics-traits-beta-queries.md`](../generics-traits-beta-queries.md).
The disposition is also recorded in
[`zith-minusminus-beta-roadmap.md`](../../plans/zith-minusminus-beta-roadmap.md)
and the historical
[`spec-status-discrepancy-table.md`](../../spec-status-discrepancy-table.md).
