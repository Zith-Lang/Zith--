# Atomic Reference Publication Across Forks

> **Status:** research draft. This document formalizes a proposed static
> semantics for publishing references through atomic cells in a structured
> `fork`/`merge` language. It is not implemented in Zith, and the proof
> obligations in Section 12 remain open.

## Abstract

This draft studies an atomic cell that stores a reference to an immutable
object. Atomic operations replace or observe the reference value. They do not
make accesses to the referenced object atomic.

The proposed safety mechanism is static. A compiler tracks which structured
forks can access each atomic cell and which reference views were derived from
that cell. A collective `merge` joins every fork in the access group and
invalidates all earlier views from that cell. The invalidation is a compile-time
fact transition. It does not require a runtime epoch counter or runtime
revocation. Atomic operations and the ordinary runtime synchronization of
`merge` still occur.

The target properties are:

1. An atomic cell is accessed only through atomic operations.
2. A reference is dereferenced only while its object is alive and its view is
   valid.
3. A published object is not destroyed while a context may still dereference
   a view of it.
4. The object is not mutated while any valid read-only view may be used.

The draft includes identity classes because destruction obligations depend on
whether a value has identity and whether it has a `Drop` obligation. Progress,
deadlock freedom, and blocking classification are outside its scope.

## 1. Scope and Assumptions

The initial model contains:

- atomic cells whose payload is a reference, written `Atomic<&T>`;
- immutable `T` while any valid view of `T` may be dereferenced;
- `load`, `store`, and `exchange` operations;
- sequentially consistent atomic-cell operations;
- lexically structured forks with statically known access and collective
  `merge`;
- a static analyser that tracks cell aliases, views, regions, and destruction
  obligations.

`exchange` is the only read-modify-write operation in this slice. Compare-and-
exchange and weaker memory orderings are deferred.

The notation below is explanatory pseudocode, not established Zith syntax.
The model is intended to support a proof of a general rule. It is not a claim
that the current Zith or Zith-- implementation enforces that rule.

## 2. Entities

Let:

- `V` be the set of values;
- `O` be the set of allocated objects;
- `C` be the set of atomic cells;
- `F` be the set of live forks;
- `R` be the set of regions;
- `ι(v) ∈ {N, W, S}` be the identity class of value `v`;
- `ρ(v) ∈ R` be the region that contains `v`;
- `cell(a)` be the underlying atomic-cell identity denoted by atomic handle
  `a`.

Different handles may alias the same cell. All rules are keyed by `cell(a)`,
not by source-level variable or argument name.

### 2.1 Identity classes

Every value has exactly one identity class:

- `N` (no identity): primitives, literals, and other values with no
  region-validity or destruction obligation.
- `W` (weak identity): a region-tracked value with no `Drop` obligation. Its
  validity depends on its region remaining alive.
- `S` (strong identity): a value with a `Drop` obligation. Its validity
  depends on its region and on a carrier that preserves the destruction
  obligation for all observers.

For an aggregate, classify fields and elements individually. The aggregate
class is derived by the priority `S > W > N`: it is `S` if it declares `Drop`
or contains an `S` field, otherwise `W` if it contains a `W` field, otherwise
`N`.

### 2.2 Regions and carriers

A region owns its allocated values, fields, and elements. A region is alive
within its lifetime and dead after its lifetime ends. Region reset,
deallocation, and scope exit are kill events for values whose validity depends
on that region.

A carrier for an `S` value owns, or is, the value's `Drop` obligation. The
carrier must:

1. outlive every fork that may observe the value; and
2. reside outside every fork region that may observe it.

The carrier is a static ownership fact. This model does not require a runtime
reference counter.

### 2.3 Lifetime ordering

Validity and destruction are ordered by three intervals. For an object `o`
observed by a fork `f`:

- `ρ(o)`, the lifetime of the region that contains `o`;
- `D(o)`, the lifetime of the object up to its destruction event; and
- `f`, the lifetime of the observing fork.

The required ordering, for every fork that may observe `o`, is

```
lifetime(ρ(o))  >  lifetime(D(o))  >  lifetime(F)
```

read as: the region outlives destruction, and destruction happens after the
last observing fork has ended. The ordering is per observer, not global. A
region need not outlive a fork that never observes `o`.

The two intervals are kept separate because they answer different questions
and produce different diagnostics. Region liveness is structural: it says
whether the storage still exists, and it is the only axis for `N` and `W`.
Destruction is an ownership event: it says whether the `Drop` obligation has
been discharged, and it exists only for `S`.

| Class | Region obligation | Destruction obligation | Ordering |
|-------|-------------------|------------------------|----------|
| `N` | `ρ(o)` alive | none | `lifetime(ρ(o)) > lifetime(F)` |
| `W` | `ρ(o)` alive | none; the region is the reclaimer | `lifetime(ρ(o)) > lifetime(F)` |
| `S` | `ρ(o)` alive | `D` after every observing fork | `lifetime(ρ(o)) > lifetime(D) > lifetime(F)` |

For `S`, the carrier is the witness of the ordering between `ρ(o)` and `D`:
it outlives every observing fork and resides outside their fork regions, so
it is the value that discharges `Drop` after the last observer has ended.

When no kill event reaches `ρ(o)` during observation and the publishing cell
is not rewritten, no merge invalidates a view of `o`. A view into such a
region stays valid for the life of the region. This is the case where `o`
resides in a region external to the forks that observe it, so a merge
invalidates only through the kill events that actually reach `ρ(o)` or the
generation of the publishing cell.

## 3. Forks and Access Groups

A bounded fork `f` is live from its creation until its handle is consumed by
`merge`. The compiler records every atomic cell that `f` may access. Access
includes the ability to load, store, or exchange the cell. The initial rule is
conservative: receiving access is sufficient to include the fork, even if
analysis later shows that a particular execution did not perform a `load`.

For cell `c`, an access group `G(c, g)` is the statically bounded cohort of
forks that receive access to `c` during generation `g`, including nested
forks that receive that access. Passing an alias does not create a new cell or
a separate group. A fork belongs to the cohort even if it does not load the
cell on a particular execution path.

A collective merge of `G(c, g)` must consume or join every handle in that
cohort. It completes only after every member has terminated. A partial merge
that leaves a cohort member able to use a view does not advance the
generation. After the collective merge completes, no member of the old cohort
can use a view or access the cell through that cohort. Forks created after the
merge belong to a new cohort in the next generation.

The first formalization assumes groups are statically discoverable. If the
compiler cannot prove the complete group, the program is rejected or requires
a more conservative rule. Dynamically escaping access is not covered.

## 4. Atomic Cell Semantics

An atomic cell `c` contains either a reference to an object or an allowed
initial empty state. This draft writes its current contents as `contents(c)`.

The operations are sequentially consistent and act on the cell value:

- `load(c)` returns the reference currently stored in `c`;
- `store(c, r)` replaces the cell contents with `r`;
- `exchange(c, r)` replaces the cell contents with `r` and returns the previous
  contents.

These operations do not access or mutate the referenced object. A returned
reference is a view, subject to the validity rules below.

The abstract sequentially consistent model supplies a single total order for
operations on cells. Initialization of an object happens before its
publication. A load that observes the publication acquires that initialization
before it may read the object. This visibility rule is part of the proposed
abstract memory model, and the implementation mapping must preserve it.

This specification does not permit unsynchronized mutation through a view.
If the object must change while readers may observe it, a separate
synchronization contract is required.

## 5. Views and Static Generations

A **view** is a reference value produced by `load` or `exchange`, paired in the
static semantics with:

- its object identity;
- the identity of the source cell;
- the cell generation at which it was created;
- the context that holds it;
- the region and identity obligations of the referenced object.

Write a view as `v = View(o, c, g, k)`, where `o` is the object, `c` is the
cell, `g` is the generation, and `k` is the observing context.

The generation is a ghost value in the static analysis. It is not a runtime
integer and is not loaded, compared, or incremented by the executing program.
The compiler advances the abstract generation of `c` after the collective
merge of the current access cohort `G(c, g)`.

A view is statically usable only if all of the following hold:

1. its object is alive;
2. its region is alive;
3. if the object has strong identity, a valid carrier exists;
4. the view's cell generation is current; and
5. the current control-flow context is permitted to use that view.

The value bits of an invalidated view may remain in a lazy variable or other
storage. The analyser rejects dereference or other use that requires a valid
reference. A fresh `load` after the merge creates a view in the new generation.

## 6. Rules

The following rules are normative within this research model.

### A1. Atomic-cell access

Every access to the contents of an atomic cell uses `load`, `store`, or
`exchange`. No ordinary read or write may access the cell contents.

### A2. Snapshot

A `load` creates a snapshot of the reference value in the cell at that
operation. Later stores do not change the snapshot's value. The snapshot is
not, by itself, proof that the referenced object remains alive.

### A3. Dereference

A view may be dereferenced for reading only while it is statically usable
under Section 5. Dereference does not permit mutation of the object.

### A4. Publication

Before storing or exchanging a reference to object `o` into cell `c`, the
publishing context must prove:

1. `o` is initialized;
2. a lifetime mechanism keeps `o` alive for every observer that can obtain a
   view from `c`, until each such observer has ceased using its view;
3. if `ι(o) = S`, a carrier satisfies Section 2.2; and
4. `o` will not be mutated while a valid view may be read.

The obligation for `W` is discharged by proving that its region outlives the
observation interval. The obligation for `S` is discharged by the publisher
that knows the carrier. Replacing a cell's contents begins retirement of the
old object but does not end the lifetime obligation for existing observers.

### A5. Collective-merge invalidation

When the parent completes a collective merge of `G(c, g)`, every view derived
from `c` in generation `g` becomes statically unusable. This includes views
held by the parent and views held by any member of `G(c, g)`.

The rule applies to the underlying cell identity. It therefore also applies
when access was obtained through aliases or through different arguments.
Cells with different identities have independent generations. The parent must
perform a fresh `load` before using a view from `c` after the merge, even if
the old lazy value remains stored.

The merge cannot complete while a member of `G(c, g)` remains able to use a
view.
Thus, invalidation does not revoke a view from a concurrently executing
reader. The group has first joined, then the analyser advances the generation.

A collective merge invalidates a view only when the merge is a kill event for
the view's cell generation or for `ρ(o)`. If `o` resides in a region external
to the merged cohort, and the merged cohort does not rewrite the publishing
cell, the merge does not reach `ρ(o)` and does not invalidate the view. The
generation rule is therefore conditional on the kill event that actually
reaches `ρ(o)` or `c`, not on the bare fact that some merge occurred.

### A6. Exchange result

The previous reference returned by `exchange(c, r)` is a view with the same
validity, region, and carrier obligations as a reference returned by `load(c)`.
Removing a reference from the cell does not itself authorize destruction of
its object.

### A7. Destruction

An object `o` may be destroyed only if:

1. no cell can still publish a reference to `o`;
2. every access cohort that could have loaded a reference to `o` has completed
   its collective merge, or the analyser proves that no usable view remains;
3. no parent or other context retains a usable view of `o`; and
4. if `ι(o) = S`, the carrier performs or has discharged the `Drop` obligation
   after all observers have ceased.

If an object is published in multiple cells, removal from every such cell and
quiescence of every relevant access cohort are required. A reference returned
by `exchange` is itself a view and must also be consumed or become unusable
before destruction.

Rule A7 is the ordering `lifetime(ρ(o)) > lifetime(D(o)) > lifetime(F)` of
Section 2.3, stated as preconditions on the destruction event `D(o)`. Clause 2
is the requirement that destruction follows the last observing fork. Clause 3
extends that requirement to every retained reference, not only to views that
were loaded from a cell. The region obligation `lifetime(ρ(o)) > lifetime(D(o))`
is separate: it is checked wherever the region is reset, deallocated, or
reaches scope end, and it holds for `N` and `W` even when no destruction event
exists.

### A8. Other kill events

Region reset, region deallocation, and region death invalidate every view
whose object depends on the affected region. These events do not make an
otherwise-live object safe to destroy while a valid observer remains.

The analyser propagates invalidation through aggregate fields and explicit
bind dependencies. A region move transports the object's identity,
dependencies, and any carrier obligation.

## 7. Illustrative Pseudocode

The examples use `record` as a read-only value. The notation `view(...)` names
the static view produced by an atomic operation. It is explanatory only.

### 7.1 Publish, observe, and collectively merge

```text
let record = make_record()
let slot = Atomic<&Record>(empty)

store(slot, &record)

let h1 = fork Reader(slot)
let h2 = fork Reader(slot)
let h3 = fork Reader(slot)

merge h1 and h2 and h3

// Views obtained by the readers, and any earlier parent view of slot,
// belong to the old generation and cannot be dereferenced here.
let current = load(slot)
inspect(current)
```

`Reader` may load and read the record. Its handle is part of the access group
because it received access to `slot`. The collective merge waits for all three
readers. A new parent load creates a view in the next static generation.

### 7.2 Replacing a published reference

```text
let old_record = make_record()
let new_record = make_record()
let slot = Atomic<&Record>(&old_record)

let retired = exchange(slot, &new_record)
// `retired` is a parent view. It remains subject to the cell generation.

let reader = fork Reader(slot)
merge reader

// The merge invalidates `retired` and every view from the reader cohort.
// The analyser must prove no other cell or context can still publish or use
// old_record before allowing destruction.
destroy(old_record)
```

This example is accepted only if the compiler proves that the exchange result
and every other view of `old_record` are unusable after the merge, that
`old_record` has no other publication, and that its destruction is permitted
by its identity class. The `exchange` result is not a reclamation token by
itself.

### 7.3 Aliases denote one cell

```text
let slot = Atomic<&Record>(&record)
let alias = slot

let h1 = fork Reader(slot)
let h2 = fork Reader(alias)

merge h1 and h2

// The join advances one generation for the shared cell, not one per name.
let fresh = load(slot)
```

The compiler resolves `slot` and `alias` to the same cell identity. One
collective merge covers both access paths.

### 7.4 One object published in two cells

```text
let record = make_record()
let left = Atomic<&Record>(&record)
let right = Atomic<&Record>(&record)

let h1 = fork Reader(left)
let h2 = fork Reader(right)

store(left, &replacement)
merge h1

// `record` remains alive: right still publishes it and h2 may observe it.
merge h2
store(right, &replacement)

// Destruction is now possible only if no other cell or context can observe it.
destroy(record)
```

The generations of `left` and `right` are independent. The lifetime of
`record` is not: every publication and every usable view must be accounted
for before destruction.

### 7.5 Strong identity requires a carrier

```text
let carrier = caller_region.make_carrier()
let socket = carrier.own(open_socket())
let slot = Atomic<&Socket>(&socket)

let h = fork ReadSocket(slot)
store(slot, empty)
merge h

// The carrier outlives the reader and remains outside the fork region.
// Clearing the cell and joining the cohort end publication and observation.
carrier.destroy(socket)
```

This example is valid only if the carrier owns the socket's `Drop` obligation,
outlives every observer, and is not stored in an observing fork region.

### 7.6 External region: merge does not invalidate

```text
let region_ext = external_region()
let record = region_ext.alloc(make_record())
let slot = Atomic<&Record>(&record)

let h1 = fork Writer(slot)          // store only
let h2 = fork Reader(slot)
let h3 = fork Reader(slot)
let h4 = fork Reader(slot)

merge h1

// h1's merge is a kill event for its own fork region only. `record` lives in
// region_ext, so the views held by h2, h3, and h4 are still valid.
inspect(*load(slot))
```

Only `h1` may hold storage in its fork region, and `merge h1` invalidates
references into that region. `record` and `slot` reside in `region_ext`, so
no merge reaches them. The reader views stay valid for the life of
`region_ext`. Destruction of `record` still requires the ordering
`lifetime(region_ext) > lifetime(D(record)) > lifetime(h2, h3, h4)`, but no
generation advance is needed while `region_ext` is untouched.

## 8. Intended Safety Results

The model aims to establish the following conditional results for accepted
programs.

### Theorem 1. Cell-access atomicity

If every cell access satisfies A1, no execution contains a non-atomic access
to an atomic cell's contents.

### Theorem 2. View-validity safety

If the analyser enforces A2, A3, A5, and A8, every accepted dereference uses a
view whose object and region are alive and whose static generation is current.

### Theorem 3. Safe reclamation

If the analyser enforces A4, A6, and A7, no object is destroyed while an
accepted execution can dereference a view of that object.

### Theorem 4. Read-side data-race freedom

If A3 and A4 hold, objects are immutable for the full interval in which any
valid view may be read. Therefore, this model introduces no write/read race on
the referenced object. Mutating access is outside the theorem.

These are theorem statements to be proved, not established results. The
current draft gives rule shapes and examples but does not yet provide a
machine-checked proof or a full operational semantics.

## 9. Relation to Hazard Pointers

The model shares the safe-reclamation goal of hazard pointers: removing a
reference from a publication point is distinct from reclaiming the referenced
object. It does not define the classic runtime hazard-record protocol and does
not claim to be an implementation of hazard pointers. Instead, it uses
statically known fork access groups, a collective merge, and compile-time view
invalidation. Its invalidation is deliberately coarser: one collective merge
invalidates every view from that cell generation, rather than tracking
independent per-reader protection records.

Any comparison must distinguish the two protocols and account for the
publication and reclamation guarantees provided by each model.

## 10. Explicit Non-Goals

This draft does not define:

- deadlock freedom, deadblock classification, or general progress;
- behavior of unbounded or detached forks;
- mutable access through an atomic reference;
- compare-and-exchange or weaker memory orderings;
- dynamically discovered or escaped access groups;
- reclamation when an observer can outlive the statically known join;
- the concrete implementation of lazy values or static view tokens.

## 11. Terminology Summary

| Term | Meaning in this draft |
|------|------------------------|
| Atomic cell | A storage location whose reference payload is accessed only by atomic operations. |
| Cell identity | The underlying storage identity shared by all aliases of a cell. |
| View | A statically tracked reference snapshot produced by `load` or `exchange`. |
| Access group | All structured forks that receive access to one cell, including nested recipients. |
| Collective merge | The join that waits for every fork in an access group and ends that group. |
| Static generation | A compile-time identity for the interval between collective merges of a cell's access group. |
| Carrier | The owner of an `S` value's `Drop` obligation that outlives every observer and is outside their fork regions. |
| Kill event | A collective merge or region event that makes dependent views statically unusable. |

## 12. Proof Obligations and Open Questions

A paper-quality formalization must settle and prove at least the following:

1. **Operational semantics:** define fork creation, cell operations, collective
   merge, region events, view creation, and destruction as state transitions.
2. **Static judgement:** define the typing or effect judgement that records
   cell aliases, access groups, generations, regions, and carriers.
3. **Alias soundness:** prove that every runtime handle alias maps to the
   tracked cell identity, including aliases passed through calls and
   aggregates.
4. **Group completeness:** prove that every context able to access a cell is
   included in its access group, including nested forks and calls.
5. **Join soundness:** prove that completion of a collective merge implies no
   member can subsequently use an old view.
6. **Publication visibility:** give the abstract memory model and prove that
   initialization preceding publication is visible to a load that observes
   that publication.
7. **Reclamation soundness:** prove that A7 accounts for every cell and every
   retained view that can refer to the object.
8. **Carrier preservation:** prove that moves, aggregate construction, region
   changes, and `Drop` execution preserve the carrier obligation.
9. **Control-flow completeness:** specify how branches, loops, recursion, and
   early exits affect access groups and generations.
10. **Implementation correspondence:** define which runtime operations
    implement the abstract transitions and show that removing static analysis
    metadata does not remove a required runtime synchronization operation.
11. **Lifetime-ordering soundness:** prove that every accepted program
    satisfies `lifetime(ρ(o)) > lifetime(D(o)) > lifetime(F)` per observer,
    and that for `N` and `W` the region obligation is checked even though no
    destruction event exists.
12. **Kill-event reachability:** prove that a view is invalidated exactly when
    a kill event reaches `ρ(o)` or advances the generation of its source
    cell, and that a merge of an unrelated cohort leaves external-region views
    valid.

Until these obligations are discharged, the document is a formalization
candidate, not a proof of data-race freedom.

## References

- Michael, Maged M. “Hazard Pointers: Safe Memory Reclamation for Lock-Free
  Objects.” *IEEE Transactions on Parallel and Distributed Systems* 15, no. 6
  (June 2004): 491–504. https://doi.org/10.1109/TPDS.2004.8.
- `docs/adr/0065-atomic-writers-and-region-carrying-unbounded-threads.md`
  records the related Zith design proposal. The present research draft is
  narrower in its atomic-reference model and does not supersede that ADR.
