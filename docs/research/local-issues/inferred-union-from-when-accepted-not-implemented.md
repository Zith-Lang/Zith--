# Inferred Union From `when` Is Accepted But Not Implemented

Status: needs-triage

Register entry: [open-contract-conflicts.md](open-contract-conflicts.md).

**Question:** ADR-0053 (`docs/adr/0053-inferred-unions-in-zith-minusminus.md`) is marked "accepted for the Zith-- iteration". Its rule (a bare `union` return type inferred from `when` arms) is not implemented, and no status document says so.

**Evidence:**

- `fn pick(flag: bool): union { return when (flag) { (true) 42, (_) 3.14, }; }` is rejected with `E2001 unknown type 'union'`.
- The rest of `docs/impl-status.md` has no row for the inferred union rule.

**Reproduction:** compile the function above with `build/zithc --no-cache check`. The probe is not kept.

**Decision:** Owner must choose. Implement the ADR-0053 rule for Zith--, or change the ADR status and add an `impl-status.md` row that says it is not implemented. This dossier does not choose.
