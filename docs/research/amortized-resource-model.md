# Amortized Resource Model - A Unified Proposal

> **Status:** proposal. This document is a unification sketch, not a canonical
> contract. It changes no accepted ADR and no spec section. It sits beside
> [atomic-fork-merge-semantics.md](atomic-fork-merge-semantics.md), whose atomic
> slice it generalizes.

## 0. Source currency

The model checks source status and date before relying on a mechanism. Some
drafts still describe rules that a later proposal contests, but a proposed ADR
does not silently replace an accepted contract. Each premise below is treated
as current, proposed, or unresolved accordingly.

| Source | Date | Status | Mechanism |
|---|---|---|---|
| [ADR-0065](../adr/0065-atomic-writers-and-region-carrying-unbounded-threads.md) | 2026-12-05 | proposed | atomics only; no `MultiWrite`, no revocable prefix |
| CONTEXT.md (glossary) | 2026-12-20 | current | atomic cell, access group, view generation |
| [rra-spec.md](../rra-spec.md) | 2026-09-10 | draft, current scope | geometry-only; no control-flow solver |
| [proof-model.md](../proof-model.md) | 2026-09-09 | draft, current scope | NIA owns control-flow joins; RRA owns geometry |
| [nra-spec.md](../nra-spec.md) | 2026-11-08 | draft, **predates 0065** | still says `MultiWrite`/`SyncWrite`, revocable prefix |
| [ADR-0026](../adr/0026-nra-aggregate-nodes-and-revokable-flows.md), [0034](../adr/0034-nra-surface-spellings.md), [0041](../adr/0041-revocable-guard-hold-spelling.md) | Oct-Nov 2026 | accepted; conflicts with proposed 0065 | revocable flows, `'`/`grant` |
| [ADR-0035](../adr/0035-nra-thread-separation-supersedes-forkcount.md) | - | accepted | no `forkCount`, no `MultiShare` (removes ADR-0015's counter) |

Working premises for this proposal: use atomicity as the intended multi-writer
mechanism from proposed ADR-0065; do not use `MultiWrite`/`SyncWrite` or the
revocable prefix described by the older drafts; and do not reintroduce
`forkCount` or `MultiShare`. This is a proposal-level choice, not a claim that
accepted ADRs 0026/0034/0041 have already been superseded: ADR-0065 is still
proposed, so the conflicting contract needs owner resolution before
implementation. The ZPK-coordinator boundary is also a proposal: it preserves
fact ownership while moving shared CFG scheduling out of any one domain. The
linked drafts are the baseline, not silently treated as already changed.

## Goal

Unify the full-Zith resource model across the four ZPK sub-systems so that:

1. **It is amortized.** A barrier advances versions per affected identity without
   notifying dependents; a use checks only the versions it depends on; no
   operation walks all dependents. Total barrier cost still depends on how many
   identities are covered.
2. **The rules are modeled naturally, with no extra analysis state.** No rule
   adds a counter, set, or list to a node, edge, or region for the analyser to
   carry.

The thread and atomic slice previously carried `forkCount`
([ADR-0015](../adr/0015-full-zith-thread-fork-merge.md)) and the `MultiShare<T>`
transport wrapper. [ADR-0035](../adr/0035-nra-thread-separation-supersedes-forkcount.md)
already removed those by proving each flow separately ("it does not track how
many flows hold a resource"). The atomic research draft also names access
groups and carriers. It explicitly models a carrier as a static ownership fact,
not a runtime reference count. This proposal does not erase those obligations:
it asks how access cohorts can be derived from structured forks/effect summaries
and how the existing drop guardian proves it outlives observers.

## 1. ZPK coordinator and four fact domains

Working direction: a generic **ZPK coordinator** owns the CFG worklist, branch
and loop scheduling, merge-point protocol, dependency scheduling, and convergence
of explicitly declared cyclic components. It is solver infrastructure, not a
fifth proof domain.
NIA, RRA, MRA, and NRA keep their own facts and transfer/join/widening
operations; no domain takes ownership of another domain's facts.

This preserves the current division in
[proof-model.md](../proof-model.md): NIA owns numeric facts and joins, RRA owns
geometry, MRA owns region/permission facts, and NRA owns ownership/lifetime.
The coordinator sits above those domains in the ZPK execution layer. It does
not become the RRA domain, and RRA remains the geometric analysis described in
[rra-spec.md](../rra-spec.md).

| Participant | Owns | Work supplied to the coordinator |
|---|---|---|
| NIA | numeric facts, premise graph, ranges, numeric versions | collect/group/resolve; branch joins and loop widening are specified, while versioned writes remain a listed gap |
| RRA | geometry: `Same`, `Contains`, `Disjoint`, etc. | demand-driven geometric queries are a proposal; the draft defines relations and inputs, not a CFG join or widening contract |
| MRA | static region/heap/pool declarations, shape, permissions, allocator provenance | read-only descriptor lookup; `@regionInit` is a single-site transition; a general CFG join/fixpoint is not specified |
| NRA | resource identities, node/edge states, bindings, effect headers; flow is derived, not stored | per-flow ownership proof is specified; branch-state joins and a complete lattice are not |
| ZPK coordinator | CFG worklist, branch reachability, loop scheduling, cross-domain query dependencies, coherent snapshots | invokes domain operations, memoizes dependencies, rejects stale results, and schedules declared dependency SCCs |

Each domain keeps its facts and proof authority; the coordinator supplies CFG
context and schedules work. NIA already specifies branch joins and loop
widening. MRA describes static descriptors and a single-site init transition;
RRA defines geometric relations; NRA defines per-flow states and derived flow.
The latter three drafts do not yet provide complete branch-join or convergence
contracts. ZPK-01 must not assume those contracts exist: each participating
operation must state its equality/change test and termination policy. The
coordinator may solve an explicit dependency SCC jointly, but it must not invent
cross-domain joins or widening.

### 1.1 Parallel execution and dependencies

At a branch such as `if (x > 10) { take(v) }`, the coordinator creates the
edge contexts once. NIA collects and groups numeric premises; independent
premise groups may resolve concurrently. MRA serves static descriptors and the
single-site init fact. NRA may advance independent flow-local resource states.
RRA answers a geometry query only when a consumer asks for it and the required
numeric and region inputs are available.

This is demand-driven, not four whole-program phases separated by global
barriers. A task reads an immutable, coherent snapshot of its exact inputs and
publishes only its own domain result. For RRA, NIA facts, MRA descriptors, CFG
edge reachability, and branch context must belong to one compatible snapshot;
if the coordinator cannot provide that view, the query waits or returns
`Unknown`, never a relation assembled from mismatched versions. Query results
carry their consumed-version tuple, so later queries detect staleness without
producers walking dependent lists.

Branch work is keyed to the current edge-reachability revision. A domain may
speculate on a branch snapshot, but the coordinator discards results from stale
or later-proven contradictory edges. Joins use only surviving predecessors;
the owning domain defines the join and is rerun when reachability changes.

NIA's loop fixpoint remains NIA-owned. The coordinator schedules its work and
other dependent queries. If a loop or a cross-domain dependency forms a genuine
SCC, the coordinator schedules that declared component to a joint stable point,
using only the joins/widening the participating domains specify. It does not
impose a global product fixpoint on unrelated analyses. Budget exhaustion stays
conservative. This infrastructure adds no ownership/resource state to nodes,
edges, or regions.

## 2. The shared entity: the interval

An **interval** is a compile-time identity for a span of the program bounded by
two semantic barriers. The proposed ownership follows the fact owners: MRA owns
region identities and lifetime versions; NRA owns resource/cell identities and
their publication versions. A cell rewrite can invalidate a published view
without killing the containing region, so cell publication and region lifetime
are distinct identities, not one overloaded region counter. NIA's numeric
versions remain numeric facts, not a universal counter for every domain. The
atomic research draft calls its cell-local version a generation: "The
generation is a ghost value in the static analysis. It is not a runtime
integer."

- A fact (a view, an edge, a borrow) records the relevant interval identities
  and versions at creation.
- A fact is valid at a use iff its recorded versions match the current versions
  of every identity on which its validity depends. This is checked lazily at
  the use and reported with the cause from the provenance list.
- A semantic barrier advances the version of the identity it invalidates; it
  does not advance versions merely because the ZPK coordinator performed another
  fixpoint iteration.

Candidate barriers are:

```
collective merge        advances the interval of each affected cell/region
region reset / death     advances that region's interval
scope end                invalidates the identities whose lifetime ends
```

The ZPK coordinator determines when a semantic barrier is reached from the CFG
and domain results. MRA and NRA own versions for their respective identities;
the solver does not invent a second version counter. A barrier must not require
walking dependents: validity is checked by version equality at the next
relevant use. Cost is O(1) per identity advanced, plus whatever work is needed
to identify the barrier's covered identities; the latter is an open complexity
obligation, not assumed O(1) here.

## 3. Rules without extra state

Every rule that once wanted carried state is restated as an identity plus an
interval plus a predicate.

| Rule | State it used to want | Identity + interval form |
|---|---|---|
| NRA-5 lazy `^` validity | a dependents list to notify on move | `edge.interval == target.interval` |
| NRA-9 mutation instant | a per-node "in use" set | a per-instant predicate; nothing stored |
| NRA-10 thread frontier | `forkCount` | a live handle is a handle identity not yet consumed; merge advances the interval |
| NRA-11 cross-flow write | `MultiShare` / `share` bookkeeping | a predicate on the value's type (atomicity); no node state |
| Access group | a stored cohort set | **derived**: the forks created between two intervals of a cell |
| Carrier (class `S`) | a runtime reference count | the owner identity that outlives the cohort and sits outside its regions |
| Region reset | an invalidation walk | advance the region interval |

The two entries marked as extra state in the draft are the interesting ones:
the access group and the carrier are **derived**, not stored. The access group is
"the forks whose creation interval lies in the current cell interval". The
carrier is "the owner whose interval strictly contains the cohort interval".
Both are read off identities the modules already have.

## 4. State reconciliation: node, edge, view

The repo currently carries three vocabularies that were never reconciled:
node content state ([nra-spec.md](../nra-spec.md) section 2.2), edge state
(section 2.3), and the research draft's view validity. They are **two axes**,
not three:

| Axis | Question | Vocabulary |
|---|---|---|
| Content presence | Is there content in this slot? | `ok` / `taken` / `uninitialized` |
| Interval validity | Is my interval still current? | `active` / `ended` / `invalid(cause)` |

An edge's `invalid(cause)` and a view's `invalid` are the same axis: "my
interval is no longer current", with the cause taken from the provenance list.
`taken` is content, orthogonal to interval, and never interacts with a view's
validity: a view is a reference to a *resource identity*, and a logical move
changes the *binding*, not the identity (section 2.1). So a published view is
unaffected by a later `taken` on the publisher's binding.

This removes the need for a third state vocabulary in the atomic slice.

## 5. Aliasing

Three distinct aliasing questions, and the model answers each with an identity:

| Question | Answer |
|---|---|
| Two names for one cell or region | They resolve to one identity, so one interval. One collective merge covers both paths. |
| Two names for one thread handle | Impossible by construction: the handle is owned and single-consumer. Stated as an invariant, closing the draft's open item 3. |
| One resource shared by two forks with no cell | A bare `&T` is validated by the immutability proof at the fork boundaries; no cell generation is needed. See section 6. |

## 6. Closing the shared-resource gap

The research draft only tracks views derived from a cell. A `&T` passed to two
forks as a plain argument has no cell and therefore no interval to advance. The
gap is closed by a **immutability proof**, not by a publication requirement: a
shared `&T` is accepted exactly when no context can modify `T` for the whole
interval in which a view of it may be dereferenced.

The proof has two parts:

1. **No local writer.** The caller holds no `lend T` (or `bind T`, or `%mut T`)
   to the same subgraph, and no live `&` view is retargeted to a mutable alias.
   This is NRA-1 (boundary exclusivity) and NRA-9 (mutation exclusivity at the
   instant) applied to the fork boundary.
2. **No cross-flow writer.** No other fork receives a writable access to the
   subgraph. This is NRA-11 (cross-flow write gating): a write reachable from
   another flow requires the value to be atomic, and is otherwise rejected at
   the frontier.

If both hold, `&T` is immutable for the observation interval, which is exactly
Theorem 4 of the research draft (read-side data-race freedom) and A4 clause 4
("`o` will not be mutated while a valid view may be read"). The gap is therefore
not a missing mechanism; it is the conjunction of rules the model already has.

The selected proposal is the **per-fork proof**: check the two conditions at
each fork boundary receiving the `&T`. No new shared-resource entity or region
version is needed for a bare immutable reference. If a later rule needs to
invalidate the view after a particular publication event, that view must also
carry the identity/version of its publication cell; the region version alone is
not sufficient.

## 7. Amortization accounting

- A barrier advances one version per affected identity: O(1) per identity. The
  proposal does not claim O(1) for a barrier that covers an unbounded number of
  identities; the solver's cost to determine the covered set must be measured or
  bounded by structure.
- A use checks one version per identity on which the fact depends: O(k) for `k`
  dependencies, with no scan of unrelated dependents. No constant-cost claim is
  made if `k` is unbounded.
- Nesting composes: an inner barrier advances its own identities; an outer
  barrier advances its own affected identities. Because the interval is
  identity-based, nesting needs no stack of counters and no `Option<Gen>` per
  region.
- No walk of dependents, no per-node invalidation set, no runtime epoch.
- Solver worklist iteration is separate from semantic interval advancement:
  fixpoint rounds may revisit facts, but must not change region generations just
  because another solver round ran.

## 8. `Atomic<lend T>` and non-atomic `T`

[ADR-0065](../adr/0065-atomic-writers-and-region-carrying-unbounded-threads.md)
section 5 admits `Atomic<&T>` and `Atomic<lend T>` as reference handoff forms,
but section 1 restates NRA-11 so that a cross-flow write "requires the value to
be atomic, and is rejected at the frontier otherwise". For a non-atomic `T`,
`Atomic<lend T>` therefore grants no usable write, while `lend T` still counts
as a writer at a boundary (NRA-1), so it only reduces concurrency. The payload
is inert.

Resolution: reject `Atomic<lend T>` when `T` is not atomic-capable. One
predicate on the payload, no model change. `Atomic<&T>` stays for immutable
publication, and `Atomic<lend T>` stays only for atomic `T`.

`Atomic<&T>` itself needs no payload restriction beyond section 6: a shared `&T`
is accepted when the immutability proof holds, and the atomic cell is the
publication point that carries its interval.

## 9. What the model still owes

- **Group completeness.** Every context able to reach a cell or a region
  interval is in its cohort, including nested forks and calls. One escaped fork
  makes a collective merge unsound.
- **Kill-event exactness.** A view is invalidated exactly when a kill event
  reaches its region or advances its source interval. Too coarse rejects valid
  programs; too fine is unsound.
- **The interval granularity.** MRA owns region-lifetime versions; NRA owns
  resource/cell publication versions. The rules that advance each identity and
  the cases where a view depends on both are open; the ZPK coordinator coordinates
  barriers but owns no semantic version.

## 10. Owner decisions and current direction

Open owner decisions:

- Section 9: exact advancement rules for MRA region-lifetime versions and NRA
  resource/cell publication versions, including when a view depends on both.
- Resolve the conflict between proposed ADR-0065 and accepted revocable-flow
  ADRs before updating the NRA contract or implementing the atomic payload rule.
- Clarify the contradictory `proof-model.md` consumer edge for NRA and whether
  MRA/RRA is a stratified descriptor/query interface or a true cyclic dependency.

Current direction from the discussion: use a generic ZPK coordinator as shared
execution infrastructure, not a fifth proof domain. NIA retains numeric
joins/widening, RRA retains geometry, MRA retains region facts, and NRA retains
ownership facts. Independent domain work runs in parallel; dependencies impose
scheduling barriers where needed. This is not a guarantee that every domain
operation is simultaneously runnable. The payload restriction in section 8 is
the selected proposal, pending resolution of ADR-0065's status.

## 11. Amortization candidates by domain

These are candidate mechanisms, not measured gains. The acceptance rule is to
avoid repeated work without making cached or summarized state the source of
proof. Every cache key includes the versions of the facts it consumes; evicting
a cache entry may cost time, never soundness.

| Domain | Reuse / amortization candidate | Avoid | Main proof or cost risk |
|---|---|---|---|
| NIA | Build on the spec's versioned fact store and shared-premise graph. Resolve independent premise groups concurrently; schedule again only groups whose inputs or surviving paths changed. Keep loop widening in NIA. | Re-enumerating all paths or solving every premise after each write. | The draft specifies group reuse and loop fixpoints, but lists versioned writes and unsigned-length support as gaps. Dependency invalidation can still be large; measure groups recomputed and fixpoint rounds. |
| RRA | Resolve geometry on demand; memoize a normalized query key containing function/CFG branch context, ordered or symmetric operands as appropriate, and a coherent snapshot ID plus exact NIA/MRA input versions. No separate geometry widening is proposed; consume NIA's proven ranges and return `Unknown` when the snapshot is incomplete. | Eager all-pairs comparison or combining facts read from incompatible snapshots. | Demanded pairs can still be quadratic; canonical identity/alias resolution, snapshot publication, cache memory, and invalidation need bounds. The query-driven design is a proposal, not in the RRA draft. |
| MRA | Treat declarations as read-only canonical descriptors that can be looked up/shared once; analyze `@regionInit` as the specified single-site `Uninit -> Init` transition. Split descriptor production from any later access decision that consumes RRA geometry, if the owner accepts that stratification. | Rebuilding descriptors or scanning all resources/views after a descriptor lookup or region init. | The draft gives static declarations and single-site init, not general reset/death versions or a CFG fixpoint. Whether MRA↔RRA is stratified or cyclic is open. |
| NRA | Reuse the specified per-flow proof and function effect headers. Keep flow derived, not stored; parallelize independent flows/functions and ownership-relevant field projections. Use sparse local deltas only as a representation proposal. | Tracking flow counters, materializing aggregate flow on every node, or rebuilding unrelated resource subgraphs. | The spec does not define CFG branch joins for `ok`/`taken`/`uninitialized`; edge lifecycle, pinning across ancestors/descendants, and derived flow may still cost proportional to relevant fields/edges. Do not claim O(1) without evidence. |

### 11.1 Cross-domain summaries and early exits

Candidate: each function exposes domain-specific summaries, not one opaque
combined summary: NIA numeric pre/post facts; NRA read/write/move/borrow and
return provenance; MRA region/permission facts when the API needs them; RRA
geometry facts only when they are stable across the call boundary. The
coordinator applies a summary only when that domain defines the summary contract
and the call-site input versions match; otherwise the consumer must conservatively
reanalyze or return `Unknown`. This must not imply a new public header for a
domain whose draft does not define one.

Early returns, failure edges, and `jump` transitions are CFG edges. Each domain
transfers its own facts over them. At a merge, each domain joins only its own
state; the coordinator waits until all relevant domains stabilize before
publishing the final proof/HIR boundary. This preserves separate proof authority
while allowing a function to be summarized once per domain.

## 12. Parallel coordinator contract

The coordinator needs a small, explicit interface. A domain task receives an
immutable snapshot and a stable program-point ID, then returns a domain-local
delta, the versioned inputs it depended on, and whether its output changed.
Domains provide their own `transfer`, `join`, `widen` (if needed), and
`equivalent` operations. The coordinator owns only the CFG worklist,
dependency scheduling, barriers, cancellation of stale tasks, and the global
budget.

The specs do not yet give one consistent domain-level dependency graph. Their
prose supports these fact flows:

| Fact producer | Consumer | Evidence / status |
|---|---|---|
| NIA | RRA, MRA, NRA | RRA inputs; MRA contract dispatch; NRA §1 and NIA scope. |
| MRA region descriptors | RRA, NRA | RRA inputs; NRA §1. |
| RRA geometry | NRA and MRA access validation | RRA ownership boundary; MRA rejects accesses it cannot prove contained. |
| NRA ownership facts | NIA or RRA? | `proof-model.md`'s consumer column lists both, but NIA and RRA specs describe the opposite direction. Owner clarification required. |

At the domain level, MRA supplies descriptors to RRA while MRA also consumes
RRA geometry to validate accesses. This may be a stratified API rather than a
semantic fixpoint if immutable descriptors are available before geometry and
the MRA access decision is terminal; the specs do not make that split explicit.
Likewise, the `NRA -> NIA/RRA` table entry may be a direction error, or a real
feedback edge. Do not assume a DAG until the owner resolves both contracts.
If a feedback edge is real, declare its SCC and prove the joint schedule
terminates; hidden synchronous callbacks are not allowed.

Subject to those clarifications, independent NIA premise groups, static MRA
descriptor lookups, separate NRA flows, and independent RRA queries can run
concurrently. Consumers wait only for the exact fact snapshot they need. There
is no global all-domain barrier at every CFG point; synchronization is required
for coherent queries, domain-owned joins, actual cyclic SCCs, and final function
header/HIR publication.

Required scheduler properties:

- stable task keys `(function, program-point, domain, edge-reachability revision, coherent-snapshot ID, consumed-version tuple)`, with superseded revisions coalesced;
- immutable inputs and domain-owned output buffers during parallel work;
- deterministic commit/join order, independent of worker completion order;
- stale results discarded when an input version or edge-reachability revision changed before commit;
- cross-domain queries read one coherent snapshot; if none is available, they wait or return `Unknown` rather than combine incompatible epochs;
- only actual dependency SCCs run to a joint stable point, with widening owned by the domain whose lattice needs it;
- no global all-domain barrier at each CFG point; retain synchronization for queries, domain-owned joins, cyclic SCCs, function headers, and HIR publication;
- budget exhaustion yields `Unknown`/conservative behavior, never a proof;
- summaries and diagnostics preserve source provenance and function boundaries.

This is coordination state, not extra resource state. The dependency graph and
work queue do consume memory and can be large; that is a measured engineering
cost, not a semantic ownership counter.

## 13. Staged plan and gates

This is a full-Zith design track, not Zith-- beta work. The beta roadmap says
not to redesign unrelated compiler subsystems; no compiler implementation is
authorized by this research plan. First reconcile the full-Zith contracts and
close the owner decisions in section 10.

| ID | Output / target | Suggested owner | Depends on | Ready when | Scope |
|---|---|---|---|---|---|
| ZPK-00 | Owner gate: record the agreed coordinator boundary; close version-advancement rules and the ADR-0065 conflict/atomic payload decision in one design delta/ADR. | Project owner | None | No architecture or semantic choice is hidden in execution tasks. | Decision only; no implementation. |
| ZPK-01 | Domain-task contract, stable CFG/program-point IDs, coherent snapshots, versioned dependencies, deterministic joins, budget behavior. Target: ZPK design doc. Resolve whether MRA↔RRA and NRA→NIA/RRA are stratified or cyclic. | Project owner + Lucy (draft) | ZPK-00 | Every fact edge is classified; each cycle is explicit or rejected; domains declare equality/change and termination policy. Sequential and parallel schedules have the same defined semantics. | 300–500 doc lines. |
| ZPK-02 | NIA incremental premise groups, write-version invalidation, loop widening, work counters. Target: NIA spec/prototype. | Dex; Quinn tests | ZPK-01 | `True`/`False`/`Maybe`/`Unknown` and header behavior are preserved. | 1–3 commits, 300–500 lines each. |
| ZPK-03 | MRA read-only canonical descriptors, permission/init facts, and descriptor-to-RRA/access-validation interface; decision on lifetime versions/reset semantics. Target: MRA spec/prototype. | Project owner for semantics; Lucy/Dex after gate | ZPK-01 | Descriptor production is separated from any geometry-consuming access decision, or the required SCC contract is explicit; no reset/death transition is assumed before acceptance. | 1–3 commits, 300–500 lines each. |
| ZPK-04 | RRA demand-driven geometry queries keyed by canonical ranges, branch context, and coherent NIA/MRA snapshot; cache eviction and `Unknown` behavior. Target: RRA spec/prototype. | Dex; Quinn tests | ZPK-02, ZPK-03 | No eager all-pairs pass; each answer uses a consistent snapshot; repeated queries reuse only version-valid results. | 1–3 commits, 300–500 lines each. |
| ZPK-05 | NRA per-flow scheduling, explicit CFG branch joins, sparse field projections, lazy bind/view validity, atomic-cell publication generations. Target: NRA spec/prototype. | Project owner for semantics; Dex/Quinn after gate | ZPK-01, ZPK-03, ZPK-04 | Joins for content and edge states are defined; flow remains derived; any NRA-produced dependencies into NIA/RRA are either rejected or included in a terminating SCC contract. | 1–3 commits, 300–500 lines each. |
| ZPK-06 | Parallel scheduling, domain summaries, early exits, nested bounded forks and collective merges. Target: ZPK integration tests. | Dex; Quinn | ZPK-02 through ZPK-05 | Sequential and parallel runs produce identical facts, diagnostics, and residual HIR. | 1–3 commits, 300–500 lines each. |
| ZPK-07 | Soundness/performance review: adversarial CFGs, joins/loops, aliasing/thread cases, memory and work counters. Target: validation report. | Quinn; Cleo review | ZPK-06 | Soundness obligations close; scaling claims have counters and repeated measurements. | 300–500 report/test lines per commit. |

Keep implementation commits small (300–500 changed lines), run the focused
proof/tests after each slice, and run the full relevant suite on the final
candidate. Do not start ZPK-02 through ZPK-07 before ZPK-00 is closed.

## 14. Validation matrix

Correctness comes before speed. The reference is the same semantics executed
sequentially; parallelism may change order, never results.

- **Per-domain laws:** transfer/join idempotence where required, monotonicity or
  an explicitly bounded non-monotone protocol, version invalidation, and
  `Unknown` on exhausted budget.
- **Branch/loop cases:** shared and independent premises, contradictory paths,
  nested loops, `jump` SCCs, early return/failure, and widening stability.
- **Cross-domain cases:** numeric range plus MRA region containment plus RRA
  disjointness plus NRA borrow/take in the same CFG; verify each domain reports
  only its authority. Inject a version update between query inputs and confirm
  RRA waits or returns `Unknown`, never a mixed-snapshot proof.
- **Domain-specific cases:** resolve independent NIA premise groups in parallel
  and compare with serial results; share MRA descriptors read-only; exercise RRA
  cache hits and stale snapshots; compare independent NRA flows and field
  projections with the serial analysis.
- **Ownership/thread cases:** partial field moves, branch joins where a resource
  is moved on only one edge, bind invalidation/restoration, aliases, nested
  bounded forks, partial vs collective merge, `Atomic<&T>` publication/replacement,
  and `Atomic<lend T>` rejection for non-atomic `T`.
- **Parallel determinism:** vary worker count and task completion order; compare
  normalized facts, diagnostics, summaries, and HIR with the sequential solver.
- **Amortization counters:** domain transfers, premise groups recomputed,
  geometry queries/cache hits, region-version advances, ownership edges checked,
  worklist rounds, stale tasks, peak memory, and wall/CPU time.

Measure shared-premise and independent-branch workloads separately. Report both
work counts and repeated timings; do not claim asymptotic improvement from
caching alone. A candidate optimization is accepted only if it preserves the
normalized outputs and improves representative work or time without an
unacceptable memory increase.

## Related

- [atomic-fork-merge-semantics.md](atomic-fork-merge-semantics.md) - the atomic
  slice this proposal generalizes.
- [proof-model.md](../proof-model.md) - the ZPK sub-systems and their split.
- [nra-spec.md](../nra-spec.md) - NRA node, edge, and flow model.
- [nia-spec.md](../nia-spec.md) - NIA facts, versions, joins, and loops.
- [rra-spec.md](../rra-spec.md) - geometric relations and query inputs.
- [mra-spec.md](../mra-spec.md) - region identity and permissions.
- [ADR-0035](../adr/0035-nra-thread-separation-supersedes-forkcount.md) -
  per-flow proof, no counter.
- [ADR-0065](../adr/0065-atomic-writers-and-region-carrying-unbounded-threads.md) -
  atomic-only multi-writer, the `Atomic<&T>` slot.
