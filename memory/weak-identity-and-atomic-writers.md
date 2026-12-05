# Weak Identity And Atomic Writers

Short-lived operational pointer for a full-Zith thread/ownership direction
recorded on 2026-11-26. The normative document is
`docs/adr/0065-atomic-writers-and-region-carrying-unbounded-threads.md`
(status: proposed). Nothing here is implemented and Zith-- is unchanged.
The broader framing is regions and permissions; ownership tracks resource
identity and destruction obligations within that model.

## What changed in the direction

- `MultiWrite` is removed. Atomics are the only multi-writer mechanism.
  General rule: several writers implies every shared mutable field is atomic.
  NRA-11 is restated to the atomic-only rule. A new NRA-13 permits writes to
  ranges that RRA proves disjoint.
- The revocable prefix `'`/`grant`, the `revoke` keyword, and the `.hold()`
  guard are removed. They existed only to gate borrowed access from a parent to
  an unbounded child, and unbounded threads no longer borrow.
- Bounded threads keep normal borrows and add an explicit `Atomic<&T>` slot
  with `swap`. `swap` changes the reference, not the value behind it, and
  affects future loads. In-flight operations retain validity through their
  operation boundary.
- Unbounded threads move (`%` or plain move), never `&`/`^`, and carry their
  originating region recursively.
- Copying weak-identity elements does not copy their referenced objects.
  Referenced-region provenance is carried recursively, and stack-region
  dependencies cannot escape.
- A buffer, array, or arena can be promoted to a region. This is a dynamic
  lifetime domain, distinct from the static MRA `region`/`heap`/`pool`.
  Promotion consumes the buffer. Reset is a no-op that invalidates refs into
  the previous region state statically; only its guardian can reset it.
  Promotion reuses the backing allocation where possible and moves
  strong-identity elements with their destruction obligations intact.

## Weak identity (new concept)

Weak identity was introduced in this direction and does not exist anywhere else
in the repo. A type has weak identity when it has no `drop`, so it carries no
logical destruction obligation. Storage free stays a separate final step
(`nra-spec.md` section 8), so a weak-identity value can leave a scope without a
destructor call.

Uses:

- It is the admission condition for an `Atomic<&T>` reference (case ii of
  ADR-0065 section 2).
- It licenses `own opaque` when the erased payload has weak identity, which
  supersedes the blanket `own opaque` rejection of ADR-0056. A drop `opaque`
  stays rejected.
- It licenses `own dyn T` and weak-identity captures under the same
  originating-region constraint. A stack-backed `own opaque` is local and
  cannot escape its stack region. Strong-identity lambda captures retain their
  own `drop` obligations and need return metadata.

## Three `Atomic<&T>` admission cases

1. A parameter (outlives the fork).
2. A weak-identity type (no drop; stack or external region).
3. A drop type whose ownership is delegated outside the fork (for example a
   vector whose elements consume ownership delegated out of the fork).

`Atomic<T>` accepts references, primitive values, and POD values. A reference
payload such as `&T` or `lend T` is admitted directly, without making
references POD. A POD aggregate containing reference fields is rejected, so
group atomic invariants in one POD field. `Atomicity` is the candidate contract
name. It defines atomic reads and writes, and methods promising it may use only
atomic operations. It is an ordinary contract proved by the type system;
machine atomic operations remain compiler-provided primitives. `Atomic<T>`
need not be a core type. `load`, `store`, and `swap` are the base operations;
defer `compare_exchange`. Non-POD shared values use std channels. `Waiter`
remains a useful contract for merge and channels.

## Weak identity and captures

Weak identity is a derived property meaning no `drop`, not POD and not
independent of region lifetime. It admits weak-identity `own opaque`, `own dyn
T`, and captures, while all still depend on their originating region. A
stack-backed `own opaque` is allowed locally but cannot escape that stack
region.

An unbounded-thread lambda is moved from its caller, preserves capture
identities, and drops its captures when finished. Captures default to move, so
there is no new syntax and no implicit region promotion. Function-return
metadata names only strong-identity captures; weak-identity captures need no
such annotation. The illustrative shape `|..., Socket, ..., File, ...|`
uses each `...` as provisional syntax for weak-identity captures. Whether the
names denote types or bindings and the exact grammar remain open.

## Open

- Whether names such as `Socket` and `File` denote types or capture bindings,
  and the exact grammar for the provisional `...` in return metadata.
- How `merge` should relate its keyword syntax, type checking, thread-specific
  semantics, and backend operation: a dedicated thread operation resolved
  after type checking or a generic operation over a separately proved contract.

## Related

- `docs/adr/0065-atomic-writers-and-region-carrying-unbounded-threads.md`
- `docs/adr/0026-nra-aggregate-nodes-and-revokable-flows.md`
- `docs/adr/0033-nra-reference-model-and-bind.md`
- `docs/adr/0035-nra-thread-separation-supersedes-forkcount.md`
- `docs/adr/0056-nra-erased-forms-and-spelling.md`
- `docs/nra-spec.md`, `docs/mra-spec.md`
