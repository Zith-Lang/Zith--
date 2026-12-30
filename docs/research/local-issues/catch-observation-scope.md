# Catch Observation Scope

Status: needs-triage

Register entry: [open-contract-conflicts.md](open-contract-conflicts.md).

**Question:** Is `catch` (observation of operation failures without replacing
the control-flow continuation) part of the Zith-- contract?

**Evidence:** ADR-0073 has `Status: accepted` and no scope qualifier. It
supersedes the `fail`/`catch` distinction in ADR-0030, which is
`accepted for the full-Zith specification`. `docs/roadmap.md:22` marks F-11
as `Spec only`, `docs/roadmap.md:99` and `docs/Zith--.md:1579` place
`catch`/`with`/`throw` outside Zith--, and `docs/impl-status.md:195` only
points to `08-error-handling.md`, with no Zith-- row. No status row or test
establishes Zith-- behavior for `catch`.

**Decision:** Decide whether ADR-0073 applies to Zith-- or only to full Zith.
If Zith--, add a scope qualifier to the ADR, a status row, and roadmap
and contract wording, then fix the F-11 and `Zith--.md` exclusion. If
full-Zith only, add the scope qualifier to ADR-0073 and state it explicitly
in the ADR index. No implementation request is made by this entry.

**Dossier:** none yet; the evidence above is the dossier.
