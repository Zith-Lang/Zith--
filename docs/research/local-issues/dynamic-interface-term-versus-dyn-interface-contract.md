# Dynamic Interface Term Versus `dyn Interface` Contract

Status: needs-triage

Register entry: [open-contract-conflicts.md](open-contract-conflicts.md).

**Question:** Is `dyn Interface` a supported Zith-- surface, and does the shared glossary's avoid-term rule still hold?

**Evidence:** `CONTEXT.md:214-216` defines **Zith-- interface** as "a structural static contract ... satisfied automatically" and lists `dynamic interface` under `_Avoid_`. `docs/Zith--.md:293-296` states that `dyn Trait` and `dyn Interface` are supported in `main`, with a methods-only public surface, a fat pointer carrying the data pointer and the trait/interface vtable, and `?dyn Interface` (`docs/Zith--.md:321`). The contract and the glossary therefore name the same feature differently, and the glossary's "static" wording does not mention the dynamic form.

**Decision:** Owner must decide whether `dyn Interface` is a Zith-- term (then `CONTEXT.md` must define it and drop it from `_Avoid_`) or the contract's wording changes. The glossary is not edited by this reconciliation.

**Dossier:** Not written. Recorded from the 2026-12-27 pass over `CONTEXT.md`.
