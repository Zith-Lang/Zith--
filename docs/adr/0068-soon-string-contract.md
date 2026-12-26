# `soon/string` Contract

Status: accepted

This ADR accepts promises `ABI-STRING-01` through `ABI-STRING-10` in
[`docs/plans/stdlib/soon-string.md`](../plans/stdlib/soon-string.md). That plan
is the source of truth for the contract: the ownership rules, the byte and
bounds behavior, the signature of every public symbol, and the rule behind each
promise id. This ADR records the acceptance and the scope; it does not restate
or extend the rules.

The module is the first real `soon/` module and the candidate reference example
for a full draw-to-conform cycle. It stays under `soon/`: promotion to `std/`
is not part of this step, and the gate in
[soon promotion](../plans/stdlib/soon-promotion.md) is unchanged.

## Context

`stdlib/soon/string.zithm` ships an owning, heap-backed byte string with
`init`, `get`, `ptr`, `len`, `empty`, `iter`, `at`, `slice`, `equalsCString`,
`startsWith`, `concat`, and `destroy`, plus the `stringIterator.next` step. The
surface was implemented and type-checked but had no signed promises and no
per-promise contract test, so it could not clear the promotion gate.

The owner approved the contract in `docs/plans/stdlib/soon-string.md` as the
basis for this ADR and for the tests. The plan closed its former open questions
with named reversals, including the owner decision that `concat` truncates at
the first NUL, consistent with the other C-string operations.

## Decision

Accept `ABI-STRING-01` through `ABI-STRING-10` exactly as written in the plan,
with no widening, reinterpretation, or added behavior:

| Id | Contract |
|---|---|
| `ABI-STRING-01` | soon/string construction |
| `ABI-STRING-02` | soon/string destruction |
| `ABI-STRING-03` | soon/string size accessors |
| `ABI-STRING-04` | soon/string C-string view |
| `ABI-STRING-05` | soon/string aliasing views |
| `ABI-STRING-06` | soon/string checked element access |
| `ABI-STRING-07` | soon/string iteration |
| `ABI-STRING-08` | soon/string C-string equality |
| `ABI-STRING-09` | soon/string prefix test |
| `ABI-STRING-10` | soon/string concatenation |

Each promise keeps the plan's fields: `id`, `contract`, `rule`, `seam`,
`layout: none`, `fields: none`, and `reverse`. No promise carries a layout
obligation, because this is a `soon/` contract, not a stable ABI.

## Scope

- Only `soon/string`. No promotion to `std/`, no selector or namespace change,
  no `std/string`, and no other module (math included).
- No production code change in this step. This ADR signs the contract; the
  conforming tests come next, then implementation to green.
- The ten promise ids are frozen. A later change to any rule needs a new
  drawing and a new ADR that cites the ids it replaces.

## Conforming Work

The conforming seam is one `#[test]` per promise id under `tests/soon/string/`,
run on native and VM v2, as fixed in the plan's test layout. The plan now records
all 18 string corpus cases passing on native and VM v2, with the
`test-soon-modules` harness passing 31/31. This records the conformance status
reported by `docs/plans/stdlib/soon-string.md`; it was not rerun in this review.
