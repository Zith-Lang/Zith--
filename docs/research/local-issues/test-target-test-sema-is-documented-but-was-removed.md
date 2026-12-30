# Test Target test-sema Is Documented But Was Removed

Status: needs-triage

Register entry: [open-contract-conflicts.md](open-contract-conflicts.md).

**Question:** Does `test-sema`, which the agent guide and the implementation guide tell contributors to build and run, still exist?

**Evidence:** `tests/test-sema.cpp` was deleted in commit `b2c247c6` ("legacy librarie remove, fix on path literals", 2026-08-31), which removed 103 files, many of them legacy tests. No file `tests/*sema*` exists and no CMake target `test-sema` is registered (`ctest --test-dir build -N` lists 56 tests, none named `test-sema`). Still documented as runnable: `AGENTS.md:188-189` (`cmake --build build --target test-sema` and `./build/tests/test-sema`), `docs/Zith---implementation.md:874,889,890` (coverage claims attributed to `test-sema`), `memory/sema-literal-lowering-gotchas.md`. `memory/tests-and-defer-codegen.md` and `memory/sema-literal-lowering-gotchas.md` were corrected in this reconciliation to say the test is gone. `test-frontend`, `test-formatter`, `test-codegen` and `test-hir-lower-modern` are registered and exist.

**Decision:** Owner must decide whether the sema coverage moves to an existing or new registered target, or whether the claims attributed to `test-sema` are dropped. Then `AGENTS.md:188-189` and the implementation guide's coverage lines must name a target that exists. No code or test change in this reconciliation.

**Dossier:** `git show --stat b2c247c6`; `ctest --test-dir build -N` on the 2026-12-28 tree.
