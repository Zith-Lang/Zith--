# Atomic Writers And Region-Carrying Unbounded Threads

Status: proposed. This is a full-Zith design direction under discussion.
Nothing in this decision is implemented and Zith-- is unchanged.

This ADR records a revision of the full-Zith regions-and-permissions model. It
removes `MultiWrite` and the revocable access prefix `'`/`grant`, keeps atomics
as the only multi-writer mechanism, gives bounded threads an explicit
`Atomic<&T>` swap slot, and requires an unbounded thread to carry its
originating region by move. It also introduces weak identity and uses it to
admit `own opaque` when the erased payload has no `drop`. It supersedes the
multi-writer exception of
[ADR-0033](0033-nra-reference-model-and-bind.md), the revocable-flow surface of
[ADR-0026](0026-nra-aggregate-nodes-and-revokable-flows.md) and
[ADR-0041](0041-revocable-guard-hold-spelling.md), and the `'`/`grant` spelling
of [ADR-0034](0034-nra-surface-spellings.md). It supersedes the blanket
`own opaque` rejection of [ADR-0056](0056-nra-erased-forms-and-spelling.md) in
the weak-identity case. The per-flow thread proof of
[ADR-0035](0035-nra-thread-separation-supersedes-forkcount.md) is kept.
Ownership remains the resource-identity and destruction mechanism within this
broader regions-and-permissions framing.

## Context

Today the multi-writer story has two mechanisms. `MultiWrite` is a lock with a
non-blocking `Ok<T> | Nil` access form and an optional blocking `.sync()`
guard, and `SyncWrite` is atomic access without a lock, per
[nra-spec.md](../nra-spec.md) section 2.6. NRA-11 gates a cross-flow write on
"`MultiWrite` or `SyncWrite`", and [ADR-0033](0033-nra-reference-model-and-bind.md)
calls `MultiWrite` "the explicit exception for several writer flows".

Unbounded threads get access through a revocable proxy. [ADR-0026](0026-nra-aggregate-nodes-and-revokable-flows.md)
states that bounded flows use normal borrow contracts and that unbounded
workers declare revocable borrowing, spelled `'`/`grant` by
[ADR-0034](0034-nra-surface-spellings.md) with a `.hold()` guard by
[ADR-0041](0041-revocable-guard-hold-spelling.md). The `revoke` keyword closes
new acquisitions and waits for active guarded operations to finish.
`MultiShare` is already gone from the core model by
[ADR-0035](0035-nra-thread-separation-supersedes-forkcount.md).

Two problems motivate the change. The lock path of `MultiWrite` is a second
mechanism for the same job that atomics already cover, and the revocable prefix
exists only to gate borrowed access from a parent to an unbounded child.

## Decision

### 1. Atomics are the only multi-writer mechanism

`MultiWrite` is removed. Atomicity is the only multi-writer mechanism. The
existing `SyncWrite` name is not settled; `Atomicity` is the current candidate
for the contract that permits atomic reads and writes. The general rule is one
line: several writers implies every mutable field shared across the boundary
is atomic.

NRA-11 is restated. A write to a resource reachable from another flow requires
the value to be atomic, and is rejected at the frontier otherwise. Only writes
require atomic access. A read of an atomic field is itself an atomic read, so
an observer never sees a torn value. The effect header still records a plain
`write`. The caller-side check sees a flow being created and applies the
atomic-only rule.

A new rule NRA-13 adds the disjoint-write carve-out. Writes to ranges that RRA
proves `Disjoint` need no atomic, because they do not share a location. Under
the current range spelling, `a[0..<4]` excludes index `4`, while `a[4..8]`
includes it, so the ranges are disjoint and need no atomic. A write that
touches elements on both sides of the split is no longer disjoint and needs
atomic again. This keeps the idiom of splitting one slice across threads.

### 2. Bounded threads keep borrows and add an atomic slot

A bounded flow keeps the normal borrow contracts (`&`, `^`, `lend`, `bind`) of
[ADR-0026](0026-nra-aggregate-nodes-and-revokable-flows.md). In addition, a POD
value may be placed in an explicit `Atomic<T>` wrapper and shared through
`swap` (section 5). Direct reference payloads are also admitted, so
`Atomic<&T>` and `Atomic<lend T>` are the reference handoff forms. This does
not decide whether references count as POD in the type system. The wrapper is
never implicit. The source writes `Atomic<T>` to get the swap, so the cost and
the lifetime obligation are visible at the declaration.

A reference admitted into the slot must outlive the fork. Three cases admit a
reference:

- (i) A parameter. A parameter of the enclosing function outlives the fork, so
  a reference to it is valid.
- (ii) A weak-identity type (section 6). A type with no `drop` has no
  destruction obligation, so an object on the stack or in an external region
  is valid for the fork's duration.
- (iii) A drop type delegated outside the fork. The ownership of the referent is
  moved out or delegated to a scope that outlives the fork, so the storage
  stays alive. A vector whose elements each consume ownership that is delegated
  outside the fork is the worked example.

`swap` changes the reference, not the value behind it. The promise of the slot
is that every observer that loaded it while the fork was live held a valid
reference. A swap affects only future loads. An operation already in flight
keeps its target alive until its operation boundary, reusing the boundary rule
of [ADR-0026](0026-nra-aggregate-nodes-and-revokable-flows.md) section 2.3.

### 3. Unbounded threads move, they do not borrow

An unbounded flow receives no `&` and no `^`. It receives `%` (a logical own) or
a plain move. What crosses depends on the region kind:

- A static region always exists, so the thread shares it. Nothing is copied and
  nothing is moved.
- An array or buffer with only weak-identity elements is copied into the
  thread. If it contains strong-identity elements, the array or buffer is moved
  instead so those identities and their `drop` obligations are not duplicated.
- Copying weak-identity elements does not copy the objects reached through
  their references. The referenced-region provenance is carried recursively,
  and a dependency on a stack region still cannot escape.
- A dynamically allocated arena is moved into the thread and expires normally
  with the thread.

A stack region cannot cross. A value on the parent stack must be moved into a
heap, arena, or static region first.

Because an unbounded flow holds no borrowed access from its parent, there is
nothing to revoke. The revocable prefix `'`/`grant`
([ADR-0034](0034-nra-surface-spellings.md)), the `revoke` keyword, and the
`.hold()` guard ([ADR-0041](0041-revocable-guard-hold-spelling.md)) are
removed. The revocable proxy of
[ADR-0026](0026-nra-aggregate-nodes-and-revokable-flows.md) has no remaining
use.

### 4. A buffer can be promoted to a region

A buffer, array, or arena can be promoted to a region. The region is the
dynamic lifetime domain that the unbounded move carries recursively. This is
distinct from the static `region`/`heap`/`pool` declarations of
[MRA](../mra-spec.md): those describe compile-time shape and permissions, and
they stay. The promotion gives the buffer a region identity that NRA can name
when it checks the recursive carry.

The promotion is an MRA operation, because MRA already owns region identity.
A reset of the promoted region is a no-op on memory. It statically invalidates
references into the previous region state, so a reset is a region-state
transition, not a byte write. Only the region guardian resets, and a reset is
an operation boundary: the next access sees the new state, the same way a
`swap` affects only future loads.

The spelling follows the existing `@region*` family: `@regionPromote(buffer)`
promotes, and `@regionReset(region)` resets. MRA owns the dynamic region
identity, and NRA consumes it for the carry, the same split as the static
`heap`. Promotion consumes the buffer and reuses its backing allocation where
possible; strong-identity elements move into the promoted region with their
destruction obligations intact.

### 5. Atomicity, Atomic slots, and std channels

`Atomicity` is the current trait-name candidate. It describes atomic reads and
writes, and a method promised by it must use only atomic operations. The
compiler must reject a method that performs a non-atomic access. `Atomicity` is
an ordinary contract proved by the type system, while the machine-level atomic
operations themselves are compiler-provided primitives. `Atomic<T>` may be an
ordinary generic wrapper rather than a core type.

`Atomic<T>` accepts references, primitive values, and POD values. Reference
payloads such as `&T` and `lend T` are admitted directly; this does not make
references POD. The base operations are `load`, `store`, and `swap`;
`compare_exchange` is deferred. Reads of an atomic slot are atomic as well as
writes. Operations dispatched through `dyn Trait` are accessible only when the
trait has `Atomicity`; other dynamic trait access is rejected.

The author groups the data that must be atomic into one field. A struct whose
fields must change together does not get an atomic per field. A POD aggregate
containing reference fields is not an allowed payload: references are admitted
only as direct payloads such as `Atomic<&T>` and `Atomic<lend T>`.

A weak-identity type that is not a POD, such as a struct with a reference
field, does not enter `Atomic<T>`. It uses a channel instead. The channel is the
standard-library path for non-POD shared state.

Channels are standard-library code (`soon/thread`), consistent with
[10-concurrency.md](../10-concurrency.md) section 10.2 and roadmap item F-19.
The compiler sees channels as ordinary functions, traits, and results.

### 6. Weak identity and owned opaque

Weak identity is a derived type property. A type has weak identity when it has
no `drop`, so it carries no logical destruction obligation. The compiler
derives the property, it is not a user-declared trait, so a user cannot lie
about it. Storage free stays a separate final step
([nra-spec.md](../nra-spec.md) section 8), so a weak-identity value can leave a
scope without a destructor call.

The three admission cases of section 2 have distinct justifications. Case
(ii) admits a weak-identity type because there is no destruction to discharge.
Case (iii) admits a strong-identity type only when its ownership is delegated
outside the fork, so its storage remains valid and its `drop` is discharged
outside the fork. Delegation does not make the type weak-identity.

An `own opaque` of weak identity still depends on the region it was created in,
exactly like any other resource. The erased payload keeps its storage guardian
from its originating region, so the region frees the storage. Weak identity
removes the `drop` obligation, not the region dependency. This relaxes the
blanket `own opaque` rejection of
[ADR-0056](0056-nra-erased-forms-and-spelling.md) for the weak-identity case
and keeps its reasoning for the drop case.

Weak identity also admits `own dyn T` (the dynamic projection) and weak-
identity captures under the same rule. An `own opaque` backed by stack storage
may exist locally, but cannot escape the stack region; weak identity removes a
`drop` obligation, not the originating-region dependency. A captured lambda
may instead carry strong-identity captures, whose `drop` obligations and
return metadata are handled separately.

Moving a lambda into an unbounded thread keeps the capture identity, and a
capture already moves by default, so no new syntax is added. The captures
behave as the fields of a struct: a capture the body moves out leaves the
closure and is dropped by its new owner, so the closure never drops it. The
closure's destructor drops the captures present in it, exactly as a struct's
destructor drops the fields still present after a partial move. Function-return
metadata needs to identify captured values with strong identity so the receiver
can discharge their `drop` obligations. Weak-identity captures need no such
return annotation. The illustrative metadata shape is
`|..., Socket, ..., File, ...|`; each `...` stands for weak-identity objects.
The `...` marks provisional syntax, not merely editorial omission. Whether
`Socket` and `File` name types or capture bindings remains open. The compiler
does not promote a capture automatically: a capture that lives on the parent
stack must be promoted to a heap, arena, or static region before the lambda
crosses, and the same "stack region cannot cross" rule applies.

## Considered Options

- **Keep `MultiWrite` alongside atomics.** Rejected. It is a second mechanism
  for the same job, and the lock path reintroduces a blocking form that the
  atomic-only rule removes.
- **Keep the revocable prefix for unbounded threads.** Rejected. Once unbounded
  threads move instead of borrow, there is no borrowed access to revoke, so the
  prefix, the `revoke` keyword, and the guard are dead surface.
- **Implicit atomic wrapping.** Rejected. The source must opt in with
  `Atomic<T>`, so the swap cost and the lifetime obligation stay visible.
- **An atomic per field of a composite.** Rejected. The author groups the data
  that must change together into one atomic field, instead of splitting a
  multi-field invariant across atomics.

## Consequences

- `MultiWrite` disappears from the capability table and from NRA-11.
- NRA-11 is restated to the atomic-only rule, and NRA-13 adds the disjoint-write
  carve-out.
- The `'`/`grant` prefix, the `revoke` keyword, and `.hold()` are removed from
  the surface. The revocable-flow section of
  [ADR-0026](0026-nra-aggregate-nodes-and-revokable-flows.md), the sigil
  section of [ADR-0034](0034-nra-surface-spellings.md), and
  [ADR-0041](0041-revocable-guard-hold-spelling.md) are superseded in that
  scope.
- `Atomic<T>` over an admitted payload becomes the bounded multi-writer
  handoff. Its three admission cases are the lifetime obligation for a
  reference payload.
- A method promised by `Atomicity` is compiler-checked to use only atomic
  operations. The contract is ordinary and type-checked, while machine-level
  atomic operations are compiler-provided primitives.
- Weak identity is the admission condition for a weak-identity reference and
  the new licence for `own opaque`, `own dyn T`, and weak-identity captures.
  Strong-identity captures retain their `drop` obligations and need return
  metadata. A drop `opaque` stays rejected, and `own opaque` still depends on
  its region.
- A lambda moved into an unbounded thread keeps its capture identity and drops
  the captures present in it. A capture the body moves out is a field take: its
  new owner drops it, never the closure. A capture moves by default, so no new
  syntax is added, and the compiler does not promote a capture automatically.
- Unbounded threads move or share by region kind: a static region is shared, an
  array or buffer with only weak-identity elements is copied, and one with any
  strong-identity elements is moved. A dynamic arena is moved and expires with
  the thread. A stack region cannot cross.
- `@regionPromote(buffer)` consumes the buffer and reuses its backing
  allocation where possible. Strong-identity elements move into the promoted
  region with their destruction obligations intact.
- `@regionReset(region)` is a no-op that statically invalidates references into
  the previous region state.
- `Atomicity` is the current contract-name candidate. `Atomic<T>` is an
  ordinary generic wrapper rather than a core type. Channels stay std.

## Open Questions

- The exact grammar for the provisional `...` in strong-capture return
  metadata, and whether names such as `Socket` and `File` identify types or
  capture bindings.
- How `merge` should relate its keyword syntax, type checking, thread-specific
  semantics, and backend operation. In particular, whether it remains a
  dedicated thread operation whose handle is resolved after type checking, or
  is an operation generic over a separately proved contract. The existing
  full-Zith design keeps `merge` as a keyword.

## Related Documents

- [nra-spec.md](../nra-spec.md) for NRA-10, NRA-11, and the capability table.
- [ADR-0026](0026-nra-aggregate-nodes-and-revokable-flows.md) for aggregate
  nodes and the revocable proxy.
- [ADR-0033](0033-nra-reference-model-and-bind.md) for the reference model and
  the `MultiWrite` exception.
- [ADR-0035](0035-nra-thread-separation-supersedes-forkcount.md) for the
  per-flow thread proof.
- [ADR-0041](0041-revocable-guard-hold-spelling.md) for the `.hold()` guard.
- [ADR-0056](0056-nra-erased-forms-and-spelling.md) for the erased forms and
  the `own opaque` rejection this ADR relaxes.
- [mra-spec.md](../mra-spec.md) for static regions, heaps, and pools.
