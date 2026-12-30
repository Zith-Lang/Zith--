# Generic ABI Delta Still Says "Release Blocker"

Status: needs-triage

Register entry: [open-contract-conflicts.md](open-contract-conflicts.md).

**Question:** Does the pending delta `docs/deltas/generic-abi-type-identity.md` (`Status: review`) still propose text that contradicts the accepted ADR-0066 and the canonical documents?

**Evidence:** `docs/adr/0066-module-abi-and-runtime-type-identity.md` is `Status: accepted. Implemented and validated on the beta target (Linux x86-64).` `docs/Zith--.md:10-13` and `docs/impl-status.md:13, 54, 250, 296` say the same. The delta's `docs/impl-status.md#functions--bindings` change still adds a row `Generic ABI and runtime type identity | **Release blocker**` with text "generic linkage names can collide", and its `docs/Zith--.md#objetivo` change describes the module ABI as future work. Neither the row nor the "Release blocker" label exists in `impl-status.md`. The code has the D5 fingerprint (`src/zirl/zirl-header.hpp:94-109`, FNV-1a-64), the `.zith-identity` registry (`src/cache/cache-paths.hpp`), and the `component` field-order hashing (`src/types/type-canonical.cpp:330`). `docs/plans/zith-minusminus-beta-roadmap.md:36,536` asks to keep the delta in `review` and to record any delta-to-ADR discrepancy for owner review.

**Decision:** Owner must decide whether the delta is rewritten to match ADR-0066 (accepted and implemented, with the beta acceptance gate as the only remaining condition) or dropped in favor of the ADR. The delta's `Release blocker` row must not be imported as written.

**Dossier:** Not written. The delta itself is the working draft; the audit report keeps the read (2026-12-27 pass).
