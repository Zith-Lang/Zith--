# Formatable Type Set In The Contract Versus The Stdlib

Status: needs-triage

Register entry: [open-contract-conflicts.md](open-contract-conflicts.md).

**Question:** Which types implement `Formatable` in Zith--, and does the contract list the full set?

**Evidence:** `docs/Zith--.md:1538` says `Formatable` is "actualmente disponível para `[]char`, `bool`, `f32`, `f64`, `u32`, `i32` e `*char`" (seven types). `stdlib/std/io/format.zithm:361-409` implements `Formatable` for those seven plus `u64` and `i64` (nine `implement ... as Formatable` blocks). `docs/impl-status.md:55` says only "`Formatable`" without a type list. The `assertEq`/`assertNe` text in the contract depends on the same list.

**Decision:** Owner must decide whether `u64` and `i64` are part of the Zith-- contract (then `docs/Zith--.md:1538` is extended and `impl-status.md` may name the set) or the stdlib implementations are treated as beyond the contract and documented as such. The reconciliation does not change the list.

**Dossier:** Not written. Recorded from the 2026-12-27 pass over `docs/Zith--.md` "Já implementado".
