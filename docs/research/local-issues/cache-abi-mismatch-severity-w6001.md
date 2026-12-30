# Cache ABI Mismatch Severity (W6001)

Status: needs-triage

Register entry: [open-contract-conflicts.md](open-contract-conflicts.md).

**Question:** Is a well-formed cached artifact with an incompatible compiler
ABI revision reported as a warning (`W6001`, as the Zith-- contract says) or
as a note (as `docs/impl-status.md` says)?

**Evidence:** `docs/Zith--.md:1346` and `:1415` say the artifact is rejected
with diagnostic `W6001`. `docs/impl-status.md:250` says it "is reported as a
note and rebuilt". The catalogue in `src/diagnostics/error-codes.cpp` gives
`CacheAbiVersionMismatch` severity `W`, but `src/session/persistent-cache.cpp:103`
emits it with `Severity::Note`. `tests/test-cache.cpp:2247-2268` asserts the code
only, not the severity. ADR-0066 D4 does not name the severity.

**Decision:** Choose the severity. If `Note`, change the contract text and the
catalogue entry. If `Warning`, change the emitter and add a severity assertion
to `test-cache`. No compiler change is made by this entry.

**Dossier:** none yet; the evidence above is the dossier.
