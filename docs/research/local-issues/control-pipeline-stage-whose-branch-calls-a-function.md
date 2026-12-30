# Control Pipeline Stage Whose Branch Calls A Function

Status: needs-triage

Reproduction note: the probe files cited below were in `/tmp/zprobe/own/` and are
not kept. Reproduce with the snippets in the Evidence section; the code and doc
references are the durable evidence.

Register entry: [open-contract-conflicts.md](open-contract-conflicts.md).

**Question:** The implementation document (`docs/Zith---implementation.md`, "Pipelines
`|>` e `also`") says `if`, `when`/`match` and `for` are supported pipeline stages and that
"o resultado do estágio `|>` é o resultado normal da expressão de controlo". Does a branch
whose value is a call, `f(it)`, produce that result?

**Evidence:** `build/zithc --no-cache check` on
`fn f(x: i32): i32 { x }` with `let y = 3 |> if (true) { it } else { it };` passes
(`/tmp/zprobe/own/p7.zithm`), and `let y = 3 |> f(it);` passes (`p8.zithm`). With
`var y = 3; y = 3 |> if (true) { f(it) } else { f(it) };` the same check gives
`E2026 call result must be used or discarded with '_ = call();'` at the first `f(it)`
(`p9.zithm`). The branch value is consumed by the assignment, so the message seems to
treat the branch as a discarded statement.

**Decision:** Decide whether a control stage branch that ends in a call must yield the
call's value (then the compiler must accept `p9` and a test pins it), or whether the branch
must end in a non-call value and the document must say so. The owner also confirms the
`E2026` text for this position. No compiler change in this entry.

**Dossier:** `/tmp/zprobe/own/p7.zithm`, `p8.zithm`, `p9.zithm`.

**Wider reach (2026-12-27):** the same `E2026` also fires outside any pipeline: `var b: i32 = if (4 > 2) { id(4) } else { 0 };` with `fn id(x: i32): i32` gives `E2026` at `id(4)` (`u1.zithm`). So the question is not specific to `|>`/`also` stages. `var b: i32 = 4 |> id(it);` passes. A stage `if`/`when` whose branch is `id(it)` gives `E2026` too (`t2`, `t3`). The rule in `docs/Zith--.md` ("Resultados de call não-void usados como expression statement") covers statements, not the value of a block that is the value of an expression. The decision above must cover both forms.
