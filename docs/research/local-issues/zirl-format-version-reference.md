# ZIRL Format Version Reference

Status: needs-triage

Register entry: [open-contract-conflicts.md](open-contract-conflicts.md).

**Question:** Which version constant describes the ZIRL format?

**Evidence:** `docs/Zith---implementation.md:580` says "A versão de formato ZIRL está em 17
(`kFormatVersion` em `src/zirl/zirl-header.hpp`)". `src/zirl/zirl-header.hpp` has no
`kFormatVersion`. It has `kContainerVersion = 25` (line 28, with the history comments for
versions 20 to 25) and `kCompilerAbiVersion = 1` (ADR-0066 D4). The implementation text
is stale; the code is the source.

**Decision:** No owner choice on behaviour. The owner confirms the rewrite of the
implementation text to `kContainerVersion` and the compiler ABI revision. Recorded so the
stale constant is not copied into other docs.

**Dossier:** `src/zirl/zirl-header.hpp:18-36`.
