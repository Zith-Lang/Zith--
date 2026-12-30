# Mut As A Call Argument Annotation

Status: needs-triage

Reproduction note: the probe files cited below were in `/tmp/zprobe/own/` and are
not kept. Reproduce with the snippet in the Evidence section; the code and doc
references are the durable evidence.

Register entry: [open-contract-conflicts.md](open-contract-conflicts.md).

**Question:** `docs/Zith--.md:1243` says `mut` in call-argument position is
rejected with `E4007 InvalidCallOwnership`. The compiler rejects `f(mut q)` earlier
with `E0001 expected ')'`, so the parser never reaches the ownership check.

**Evidence:** probe `fn f(x: i32): i32 { x }` with `let r = f(mut q);` gives
`E0001 expected ')'` at the `mut` token. The same call with `share q` gives
`E4007` as the contract says. `unique`, `share` and `belong` in argument position
match the contract, so only `mut` differs.

**Decision:** Decide whether `mut` in call argument position is a parse-level
rejection (then the contract should name `E0001`, or the parser should emit
`E4007` for that token) or an ownership-level rejection (then the parser must
accept the token and sema must emit `E4007`). The owner chooses the diagnostic
code; the compiler change follows that choice.

**Dossier:** probe `/tmp/zprobe/own/x5.zithm` and `/tmp/zprobe/own/x6.zithm`.
