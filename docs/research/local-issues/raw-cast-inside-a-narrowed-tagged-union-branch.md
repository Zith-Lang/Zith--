# Raw Cast Inside A Narrowed Tagged-Union Branch

Status: needs-triage

Register entry: [open-contract-conflicts.md](open-contract-conflicts.md).

**Question:** Inside an `if (u is A)` branch, is `raw u as A` allowed, as the
contract's "use `raw f as Tipo` to extract outside that context" implies, or is
it rejected?

**Evidence:** `docs/Zith--.md:1273` says `is Tipo` narrows the tested local
inside the branch "sem `as`", and that extracting a tagged member "fora desse
contexto exige `raw f as Tipo`". Probed with `build/zithc --no-cache check`
on `union U { A, bool }`: `let a: A = u;` inside `if (u is A)` passes;
`let a: A = raw u as A;` outside any branch passes; the same `raw u as A`
inside the branch gives `E3003 'as' supports numeric conversions and 'raw opaque'
pointer conversions`. Outside the branch, `u as A` gives `E3003` with the hint
`use 'raw f as Member' to bypass the tag check`, which names the form the
contract uses.

**Decision:** Decide whether the raw extraction is valid inside a narrowed branch.
If it is valid, the compiler must accept it and a test pins it. If it is not, the
contract must say that the narrowed branch uses the plain assignment and that
`raw as` is only for outside it, and the hint in the diagnostic must match.

**Dossier:** none yet; the evidence above is the dossier.
