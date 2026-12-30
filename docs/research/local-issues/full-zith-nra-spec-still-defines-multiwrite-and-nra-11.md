# Full-Zith NRA Spec Still Defines MultiWrite And NRA-11

Status: needs-triage

Register entry: [open-contract-conflicts.md](open-contract-conflicts.md).

**Question:** Does the full-Zith NRA source of truth still allow `MultiWrite` and the old NRA-11 rule, or does ADR-0065 replace them?

**Evidence:** `docs/nra-spec.md` (status `draft`, "source of truth for the full-Zith NRA design") defines `MultiWrite` (line 134, lock-based with `.sync()`), `SyncWrite` (line 135), and NRA-11 (line 178: writes to a resource reachable from another flow require `MultiWrite` or `SyncWrite`). `docs/adr/0065-atomic-writers-and-region-carrying-unbounded-threads.md` (status `proposed`) states that `MultiWrite` is removed, that atomics are the only multi-writer mechanism, and that NRA-11 is restated to an atomic-only rule plus a new NRA-13. `memory/weak-identity-and-atomic-writers.md` follows ADR-0065. No `Atomic<`, `MultiWrite`, `.hold()`, or `grant` symbol exists in `src/`, `tests/`, `stdlib/`, or `examples/`, so the compiler is not affected. `docs/adr/0035-nra-thread-separation-supersedes-forkcount.md` and `0056` are `accepted` but also say "Nothing in this decision is implemented".

**Decision:** Owner must decide whether ADR-0065 supersedes the NRA spec's `MultiWrite`/NRA-11 text, then update `docs/nra-spec.md` to match (or mark ADR-0065 as not superseding). No change to the spec in this reconciliation. Zith-- is unaffected.

**Dossier:** None. Recorded from the 2026-12-28 pass over `memory/weak-identity-and-atomic-writers.md`.
