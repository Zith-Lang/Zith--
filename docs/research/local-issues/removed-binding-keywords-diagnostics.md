# Removed Binding Keywords Diagnostics

Status: needs-triage

Register entry: [open-contract-conflicts.md](open-contract-conflicts.md).

**Question:** Which diagnostic code applies when the removed keywords `mut`,
`share`, `unique` and `belong` are used as statements?

**Evidence:** The "Restrições Removidas" table in `docs/Zith--.md:1457-1472`
lists `mut` as a qualifier, `unique`/`share`/`belong` as removed features, all
with `E2010`. Probed with the current `build/zithc --no-cache check`:
`mut x: i32 = 1;` as a statement gives `E0001 expected an expression`;
`share y = x;` and `unique y = x;` and `belong y = x;` as statements give
`E2001 unknown identifier`. `mut` as a parameter qualifier gives `E2010`.
`docs/impl-status.md:108` lists `mut`, `share` and `belong` as
"Working (lend/view slice)" in the memory-qualifiers row, which conflicts with
the removal table.

**Decision:** Decide the expected code and the status for each removed keyword.
Either the contract adopts the current `E0001`/`E2001` results and the table
is corrected, or the compiler emits `E2010` for statement forms and a test
pins it. Also decide whether `impl-status` lists these keywords as Working or
as removed.

**Dossier:** none yet; the evidence above is the dossier.
