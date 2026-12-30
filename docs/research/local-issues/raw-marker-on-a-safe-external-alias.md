# Raw Marker On A Safe External Alias

Status: needs-triage

Register entry: [open-contract-conflicts.md](open-contract-conflicts.md).

**Question:** Is a `raw` marker on a call to a `#[safe]` external-symbol alias
an error, or is it accepted?

**Evidence:** `docs/Zith--.md:1034-1045` (the "`raw fn`" section) says a
`#[safe]` alias "pode dispensar o marcador e suprimir o warning nessa alias" and
that applying `raw` to a normal function "também é um erro", with no statement
about a `#[safe]` alias that is called with `raw`. `docs/impl-status.md:77`
says `#[safe]` "suppresses both the marker requirement and the C-boundary
warning", also silent on a `raw` call. Probed with `build/zithc --no-cache check`:
`#[safe] fn auditedAdd(...) = extern c_add;` called as `raw auditedAdd(1, 2)`
gives `E2010 raw marker used on a non-raw call to 'auditedAdd'`; the same call
without `raw` passes with no warning.

**Decision:** Decide whether a `raw` call to a `#[safe]` alias is rejected
(keep the compiler, and state this in the contract and status) or accepted
(change the compiler and add a test). No implementation request is made by this
entry.

**Dossier:** none yet; the evidence above is the dossier.
