# Void Function Ending In A Value Expression Statement

Status: needs-triage

Register entry: [open-contract-conflicts.md](open-contract-conflicts.md).

**Question:** Is a `void` function allowed to end with an expression statement that produces a value, as `docs/Zith--.md` says it is not?

**Evidence:** `docs/Zith--.md:1506-1508` says a `void` function "não pode terminar com uma expression statement que produza valor e não seja assignment, call ou dock call; deve usar `_ = expr;` ou declarar um tipo de retorno". The compiler accepts both `fn v(x: i32) { x + 2; }` and `fn v(x: i32) { x; }` followed by `v(1);` (`zithc check` reports `[ok] check passed`). The same compiler rejects a plain non-void call statement with `E2026` (`tests/test-frontend-modern-pipeline.cpp:201`), so the discard rule is enforced for calls but not for other value expressions in `void` bodies. `docs/impl-status.md` does not state this rule, and no test covers a `void` body ending in a value expression.

**Decision:** Owner must decide whether the rule is enforced (the compiler must reject a value expression statement in a `void` body and the test must cover it) or the contract's sentence is dropped. Neither the code nor the contract is changed by the reconciliation.

**Dossier:** Not written. Recorded from the 2026-12-27 pass over `docs/Zith--.md` "Já implementado".
