# Soon String Contract And UTF-8 Proposal

Status: needs-triage

Register entry: [open-contract-conflicts.md](open-contract-conflicts.md).

## Problem Statement

Two records describe the `soon/string` type in incompatible ways. The
accepted record (ADR-0068) fixes the current byte-string contract and its
`ABI-STRING-01..10` promises. The proposed record (ADR-0075, with ADR-0076 for
allocators) replaces the string model with a counted UTF-8 `String`. ADR-0075
states that its counted UTF-8 contract "remains in conflict with accepted ADR
0068", and ADR-0077 states that ADR-0068 must not change until a replacement
is explicitly accepted. The contract question is therefore open.

## Evidence

Accepted contract, `docs/adr/0068-soon-string-contract.md` and
`docs/plans/stdlib/soon-string.md`:

- `stdlib/soon/string.zithm` stores `data: ?*char` with `length: u64`. It
  keeps a byte-exact `length` and a null terminator.
- `at(index)` returns `?char` and is byte-based.
- `concat` takes a C string (`*char`) and truncates at the first NUL.
- `ABI-STRING-01..10` cover construction through concatenation.
- `docs/beta-module-list.md` lists `soon/string` as a `soon` module with
  promised ABI identifiers and native and VM v2 parity coverage.

Proposed replacement, `docs/adr/0075-soon-containers-and-utf8-string.md`:

- A `String` stores byte `size` separately from codepoint `len`.
- `at` returns `?u32`, and codepoint iteration yields `u32`.
- Construction, insertion, and concatenation consume counted byte views and
  validate strict UTF-8. U+0000 is rejected.
- Validation order is UTF-8, NUL, index, capacity, then allocation failure.
- `ptr()` remains NUL-terminated, and `concat` grows geometrically.
- The proposal says its counted UTF-8 contract still lacks conformance
  coverage.

Implementation status: `docs/impl-status.md` has no `soon/string` row. The
row for stdlib collections and allocation does not name this type.

## Conflict

The two records disagree on element type (`char` versus `u32`), length
(byte-only versus `size` and codepoint `len`), `at` return type, input type
(C string versus counted byte view), NUL handling (truncation versus
rejection), and validation behavior. A replacement cannot coexist with
ADR-0068 under the same `soon/string` name without an explicit supersession.

## Decision Needed

Decide one of:

- Accept the ADR-0075 `String` contract. Then supersede ADR-0068 explicitly,
  align the `ABI-STRING` identifiers, the plan, the beta module list, and the
  implementation status, and add the missing conformance coverage.
- Reject the ADR-0075 `String` contract. Then keep ADR-0068 as the only
  contract, retire the replacement references, and mark ADR-0075 as rejected.
- Keep both under different names. Then rename the proposed type in the ADR
  and document the coexistence rule.

This is an owner decision. It is not a compiler defect. No implementation
change is authorized by this dossier.

## Verification Scope

The facts above were read from the ADRs, the plan excerpt, and
`stdlib/soon/string.zithm` signatures on 2026-12-27. The `test-stdlib-parity`
and `soon/string` corpus results cited by the beta list were not rerun.
