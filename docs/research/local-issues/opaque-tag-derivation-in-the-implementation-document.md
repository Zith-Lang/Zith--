# Opaque Tag Derivation In The Implementation Document

Status: needs-triage

Register entry: [open-contract-conflicts.md](open-contract-conflicts.md).

**Question:** How is the runtime opaque tag assigned? The contract
(`docs/Zith--.md`, "Registry durável e fingerprint") and ADR-0066 say the tag is
assigned from the durable `canonical-any` registry in canonical-id order. The
implementation document (`docs/Zith---implementation.md`, "Opaque tagged", around
line 517) says the typeId is "derivado de `moduleNamespace + ":" + HIR TypeId`
com FNV-1a" and "não há vtable nem registry global nesta iteração".

**Evidence:** `src/sema/hir-lower-types.cpp:631` `runtimeTagForCanonicalType` records
the canonical id and returns a placeholder 0. `resolveCanonicalTags` sorts the
requested ids with `cache::CanonicalIdLess`, assigns tags in that batch, and uses
`cache_store_` (the durable registry). `src/cache/cache.cpp:193` names the
`canonical-any` file. The FNV-1a in the code is the 64-bit fingerprint of the tag
listing (`cache.cpp:159-172`) and the 32-bit path hash, not the typeId derivation.
So the contract and the code agree, and the implementation document is stale.

**Decision:** No owner choice is needed on behaviour. The owner should confirm that
the implementation document is to be rewritten to the registry model (this is a
documentation fix, recorded here so it is not lost). Until then the contract is the
source of truth, per `AGENTS.md`.

**Dossier:** `src/sema/hir-lower-types.cpp:625-650`, `src/sema/hir-lower-expr-value.cpp:875,1806`.
