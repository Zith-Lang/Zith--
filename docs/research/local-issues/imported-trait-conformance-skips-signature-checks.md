# Imported Trait Conformance Skips Signature Checks

Status: needs-triage

Reproduction note: the probe files were in `/tmp/zprobe/io2` and are not kept.
The code and doc references are the durable evidence.

Register entry: [open-contract-conflicts.md](open-contract-conflicts.md).

**Question:** Does `implement T as Trait` check method signatures when `Trait` is imported from the standard library (`from std/io/format`)?

**Evidence:** With a local trait, `trait Req { fn go(self, dest: lend i32): i32; }` and `implement S as Req { fn go(self, dest: lend i32): i64 {...} }`, `zithc check` reports `E2022` ("method 'go' does not match trait 'Req' requirement signature"). With `Formatable` from `from std/io/format` (`fn format(self, dest: lend FormatBuffer): IoError;`), the same kind of mismatch passes `check`: a return type of `i32` instead of `IoError` passes, a wrong arity (`fn format(self): IoError`) passes, and an extra method not in the trait passes. Both `zithc check` runs were `[ok] check passed`. `tests/test-trait-conformance.cpp` covers `E2022` only for local traits. No test covers an imported trait. `memory/stdlib-io-format.md` says `self: view Self` is rejected with `E2022`; a probe shows `implement S as Formatable` with `fn format(self: view Self, ...)` passes, so that note claim is also contradicted.

**Decision:** Owner must confirm that conformance of imported traits is in the contract. If yes, the compiler must check imported trait requirements like local ones and a regression test must cover it. The `memory/stdlib-io-format.md` sentence about `E2022` must be corrected either way. No code or contract change in this reconciliation.

**Dossier:** Probe files were in `/tmp/zprobe/io2` (removed after the run). Reproduce with `from std/io/format` plus `implement S as Formatable` with a wrong return type.
