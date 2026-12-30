# Agents Guide Says LLVM-Less Builds Are Parser And Sema Only

Status: needs-triage

Register entry: [open-contract-conflicts.md](open-contract-conflicts.md).

**Question:** Does a build without LLVM run programs, or only check them?

**Evidence:** `AGENTS.md:42-43` says "LLVM remains optional for parser/sema-only local builds". The code and the other docs say otherwise. `src/cli/cmd/run.cpp:76-87` (`shouldUseVirtualMachine`) selects VM v2 when the build has no LLVM codegen (`ZITH_HAS_LLVM` undefined), and `docs/impl-status.md:218` says `zithc run` "through VM v2 ... when the build has no LLVM". ADR-0036 (`docs/adr/0036-remove-native-no-llvm-path.md`) says the native no-LLVM path was restored and VM v2 is the no-LLVM execution route. Probe on `build-nollvm/zithc` (`ZITH_HAS_LLVM:BOOL=OFF`): `check examples/loops-simple.zithm` gives `[ok] check passed`, and `run examples/loops-simple.zithm` runs and exits 12, which is the program's own return value.

**Decision:** Owner must confirm the wording. The likely fix is in `AGENTS.md`: a no-LLVM build runs through VM v2 and only the native codegen is absent. `AGENTS.md` is the agent guide and is not edited in this reconciliation. Until it is corrected, agents may skip `run` checks on no-LLVM builds that the code supports.

**Dossier:** Probe on `build-nollvm/zithc` (existing tree, not reconfigured). Reproduce with `build-nollvm/zithc --no-cache run examples/loops-simple.zithm`.
