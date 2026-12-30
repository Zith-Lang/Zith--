# Unresolved Import Diagnostic Text

Status: needs-triage

Register entry: [open-contract-conflicts.md](open-contract-conflicts.md).

**Question:** Is the unresolved-import diagnostic the text the Zith-- contract
gives, or the text the compiler and its tests currently emit?

**Evidence:** `docs/Zith--.md:1449` and `docs/Zith---implementation.md:582`
give `could not resolve import 'foo'; missing generic module or matching
platform variant`. The compiler emits `E1006 could not find module 'nosuch';
check its spelling, path, and configured import roots, or add a generic module
or a platform variant matching the target` (`src/session/frontend-context.cpp:154`,
`:159`). `tests/test-frontend-context.cpp:754` and `tests/test-wasm-playground.cpp:117`
pin the `could not find module` prefix, and `docs/beta-module-list.md:54` also
quotes it.

**Decision:** Choose the public text. If the contract wording stands, change
the emitter and the tests that pin it. If the compiler wording stands, update
the two contract sections and keep the code.

**Dossier:** none yet; the evidence above is the dossier.
