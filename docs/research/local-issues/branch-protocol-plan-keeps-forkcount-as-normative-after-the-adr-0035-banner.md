# Branch Protocol Plan Keeps forkCount As Normative After The ADR-0035 Banner

Status: needs-triage

Register entry: [open-contract-conflicts.md](open-contract-conflicts.md).

**Question:** Does the full-Zith branch protocol plan still require the `forkCount` ownership counter, or has ADR-0035 removed it?

**Evidence:** `docs/plans/branch-protocol.md` has a banner (lines 9-13) saying the `forkCount` sections "no longer apply" and that there is no `forkCount` and no `MultiShare<T>`. Its section "NRA Contract" (lines 136-165) still says "Every `share` node that is passed to `fork` carries a `forkCount`" and defines the 0/1/>1 transition rules, and the "Terminology" table (line 42) and `detach` section (lines 126-132) use it. `docs/adr/0015-full-zith-thread-fork-merge.md:4` and `docs/adr/0035-nra-thread-separation-supersedes-forkcount.md` say `forkCount` is removed. `memory/branch-protocol-draft.md:44` follows ADR-0035. The compiler is not affected: no `forkCount` or `MultiShare` symbol exists in `src/`, `tests/`, `stdlib/`, or `examples/`.

**Decision:** Owner must decide whether to rewrite the `forkCount` sections of `docs/plans/branch-protocol.md` to the per-flow rule of ADR-0035 (the plan's own banner already says this), or to restore the counter and reopen ADR-0035. The banner alone is not enough while the normative section still states the old rule. No change in this reconciliation.

**Dossier:** None. Recorded from the 2026-12-28 pass over `docs/adr/0035` and `docs/plans/branch-protocol.md`.
