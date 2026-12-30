# Allocator Contract Status And Open make/release Defaults

Status: needs-triage

Register entry: [open-contract-conflicts.md](open-contract-conflicts.md).

**Question:** Is the ADR-0010 allocator surface (`InPlace`, `new`/`delete`, `make`/`release`) an accepted contract, and which parts of it are still open?

**Evidence:** `docs/adr/0010-allocator-inplace-drop.md` says `Status: proposed`, while its body says the allocator surface "now ships" and that `new`/`delete` is "implemented today". `docs/20-standard-library.md:226` and `docs/adr/0076-stdlib-allocators-chunks-and-collections.md:77` call ADR-0010 "the recorded decision". `docs/impl-status.md:56` marks Stdlib allocation as Working. `stdlib/soon/memory/allocators/allocator.zithm:27-30` defines `make`/`release` as trait defaults, and `stdlib/soon/new.zithm` holds `InPlace`. ADR-0076 says its refinements apply "only if accepted". The `new`/`delete` pair runs in `test-codegen`.

**Decision:** Owner must decide whether ADR-0010 is accepted (and its status line set to match), and whether the `make`/`release` defaults and opaque pack destructuring are part of the accepted contract or stay open. Until then the status label and the three documents that cite ADR-0010 as recorded decision disagree.

**Dossier:** Not written. The audit report keeps the full read in `docs/research/documentation-reconciliation-audit.md` (ADR-0010 entries, 2026-12-27).
