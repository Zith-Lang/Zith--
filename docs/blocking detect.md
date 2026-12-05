**Blocking — Formal Rules**

This document defines the compile-time classification of blocking operations, the construction of the wait-for graph, the structural deadblock check, and the conditional liveness theorem. Everything described here is static; no runtime mechanism is assumed or required.

### Terminology Used

| Term | Definition |
|------|------------|
| **Block** | An operation that may suspend the executing thread pending an event produced by another party. |
| **Counterparty set** CP(op) | The set of parties that can make the exit condition of op true. |
| **Wait-for graph** W | Directed graph whose nodes are bounded threads / states and whose edges are T → C for each C ∈ CP(op) when thread T can block on op. |
| **External world** | Kernel, FFI, devices, unbounded forks — anything not modelled by W. Represented by a sentinel node that never participates in cycle detection. |
| **may_block** | Effect on a function type indicating that the function may perform a blocking operation. |
| **Structural deadblock** | A situation in which a thread is blocked and no matching break operation is structurally reachable from its counterparties (orphaned wait or cyclic wait). |
| **Operator / Executor / Avaliator** | The three roles of the stratified standard-library topology (see §8). |

---

### 0. Vocabulary

- **Block**: an operation that may suspend the executing thread pending an event produced by another party.
- **Counterparty set CP(op)**: the set of parties that can make op’s exit condition true.
- **Wait-for graph W**: nodes = bounded threads / states; edges = T → C for each C ∈ CP(op) when T can block on op.
- **External world**: kernel, FFI, devices, unbounded forks — anything W does not model. Represented as a sentinel, never a node inside the cycle check.

---

### 1. Classification

**B1 — Marking.**  
Blocking is a capacity/effect on function types. A function either has the `may_block` effect or it does not. Calls to `may_block` functions from contexts that require non-blocking behaviour (states, callbacks marked non-blocking) are rejected.

**B2 — Transitivity.**  
If `f` calls `g` and `g` is `may_block`, then `f` is `may_block`. Effect propagation is local and compositional; classification is performed per function and requires no whole-program analysis.

**B3 — Loop classification.**  
A loop is classified as blocking if and only if:

- its *exit condition* (not its body) transitively depends on an external-state read (volatile, atomic, impure/FFI), and
- the counterparty that can change that state is not exclusively the current thread.

Sub-rules:

- **B3a — Exit-condition, not body.**  
  `while i < n { counter.fetch_add(1) }` is not a block: the atomic is read and written, but the exit condition is local.

- **B3b — Thread-local atomics do not classify.**  
  If the compiler proves that the atomic is written only by the current thread (never escaped, no live fork holds a reference to it), the loop is a self-contained state machine and is not a block. If locality cannot be proved, fall back to B3c.

- **B3c — Conservative fallback.**  
  If the compiler cannot prove that a loop is bounded without consulting external state, the loop is classified as blocking. This is the rejection tax, analogous to `Send`/`Sync`: paid by programs the analyser cannot prove safe.

**B4 — FFI / impure calls.**  
Calls whose effect on state the compiler cannot see are classified as blocking with unknown counterparty set. An unknown CP produces no meaningful edge inside W; the wait lies outside the deadblock guarantee. Unannotated blocking FFI is rejected. Annotated blocking FFI is quarantined to the Operator role (§8).

---

### 2. Try vs. Block

**B5 — try-acquire is a value.**  
`try_recv() -> Option<T>`, `try_lock() -> bool`. These operations return a value, never block, and create no edge in W.

**B6 — try-in-a-loop is a block.**  
```rust
loop {
    match try_recv() {
        Ok(x) => break x,
        Err(_) => continue,
    }
}
```
The exit condition depends on channel state controlled by an external party. Under B3 this classifies as a blocking wait on the channel with the same counterparty set as a blocking `recv`. Syntactic difference, semantic identity: try and block collapse to the same edge in W.

Consequence: a user cannot opt out of deadblock analysis by writing a spin loop. This is intentional.

**B7 — non-looping try is not a block.**  
`if let Ok(x) = try_recv() { use(x) }` takes a branch; no thread suspends. The `Err` case is simply a value. The operation does not enter W. This is the idiomatic non-blocking pattern.

---

### 3. select

**B8 — Disjunctive wait.**  
`select { x <- ch1, y <- ch2, ... }` is blocked if and only if *all* alternatives are blocked. It is an AND-node: the select contributes an edge to each alternative’s counterparty simultaneously.

Consequence for W: a cycle through any alternative constitutes a potential deadblock. The rule is conservative (it may reject programs in which the cycle cannot actually form) but sound.

**B9 — select with default converts to poll.**  
`select { ..., default => ... }` never blocks; it is a try-multiplex. No edge is added to W. This is the user’s escape hatch for availability.

**B10 — select gives availability, not fairness.**  
Selection among ready alternatives is policy (typically random). A particular branch may starve. This is neither a block nor a deadblock; it is starvation among ready alternatives and is explicitly disclaimed by the language.

---

### 4. The Wait-for Graph

**B11 — Construction.**

- Nodes: bounded threads, bounded states, bounded forks.
- Edges: for each blocking operation `op` executable by thread T with counterparty C, add the edge T → C.
- `select`: edges to all alternatives (B8).
- Atomic spin loops: edge T → writers(A), where writers(A) is the set of threads/forks that can write A.  
  – If writers(A) = {T}, no edge is created (B3b).  
  – If writers(A) is external or unbounded, the edge goes to the external sentinel and lies outside the guarantee.

Atomic spin loops enter W in exactly the same way channels do. Bounded atomic spin loops are therefore covered by the same deadblock check as channels; no separate machinery is required.

**B12 — Static over-approximation.**  
W is built from the program text: every blocking operation a thread *could* execute contributes an edge, regardless of whether control flow actually reaches it. The construction is a may-over-approximation — sound (misses nothing) but may over-reject (a cycle that is impossible at runtime is still flagged).

---

### 5. Deadblock

**D1 — Definition.**  
A thread is deadblocked at a program point if and only if it is blocked and its matching break operation can never be executed from that point.

**D2 — The two structural failure modes checked by the compiler.**

- **D2a — Orphaned wait.** No matching break operation exists anywhere reachable from the counterparty.
- **D2b — Cyclic wait.** The bounded subgraph of W contains a cycle.

**D3 — The checkable approximation.**  
The compiler accepts a program if and only if:

1. the bounded subgraph of W is acyclic,
2. every block has at least one structurally matching break operation (may-reachable in its counterparty), and
3. no blocking operation has an unknown counterparty (unannotated FFI).

**D4 — What passes D3 but is not guaranteed.**  
Programs that satisfy D3 may still deadblock through:

- (i) Termination without matching: the counterparty terminates on a path that never executes the matching operation (`if false { send(...) }`).
- (ii) Conditional non-execution: the counterparty’s own exit condition never becomes true (its loop is gated by external state).

These are reachability / liveness properties that the compiler does not prove. The guarantee is the absence of *structural* deadblock, not “waits are answered.”

**D5 — Liveness theorem (conditional).**  
If, in addition to D3,

- every matching operation lies on every terminating path of its counterparty,
- the set of bounded threads is finite at every program point, and
- bounded threads cannot diverge (no `-> !` creation, cannot join or obtain unbounded forks),

then no bounded thread is deadblocked.

This is a semantic property. The compiler checks only the conservative structural approximation D3. Programs that fall outside D5 still enjoy the structural guarantee of D2–D4; full liveness is stated but not proved by the compiler. This is the tier boundary: structure is proved, liveness is conditional.

---

### 6. Effects

**B13 — Effect lattice.**  
Each blocking effect carries a counterparty annotation:

| Source              | Counterparty          |
|---------------------|-----------------------|
| Channel operation   | other end of the channel |
| Atomic read in exit position | writers(A) (inferred) |
| Volatile read       | external (no CP)      |
| FFI / impure call   | external (no CP, must be annotated) |
| `yield`             | executor (always non-empty while work exists) |

Only the first, second and fifth produce edges inside W. The third and fourth produce the external sentinel and lie outside the deadblock guarantee.

**B14 — Propagation.**  
A function inherits the union of the effects of its callees. States and non-blocking callbacks reject any `may_block` callee. Propagation is local: effect annotations live on function types; there is no inference across call sites beyond what the type already carries.

---

### 7. States and yield

**B15 — States are non-blocking.**  
A state function `fn(ctx) -> T | state` may not call blocking functions. Its effect is at most world-reading. This is what makes the pool topology sound (§8).

**B16 — Yield is a block on the executor.**  
`yield(next_state)` is a blocking operation whose counterparty is the executor. Because the executor always schedules something while work exists, the matching operation always exists; the wait is structurally breakable by construction. In W, yield appears as the edge T → executor; the executor itself has no outgoing edges (it schedules, it does not block).

**B17 — No continuation.**  
A state runs to completion, hands back the next state, and the executor invokes it afresh. There is no mid-state suspension and therefore no live locals across a yield (any values that must survive must be moved into `ctx`). This keeps linearity analysis per-state and finite.

**B18 — Cancellation is trivial between states.**  
Dropping a state value drops its context; there is no partial frame to unwind. Every point between states is a cancellation point. In-flight blocking operations (Operator role, §8) run to completion; cancellation means “abandon the result.”

---

### 8. Stratified Topology ( (std)

**B19 — Executor / Operator / Avaliator split.**

- **Executor**: runs states. States are non-blocking (B15). Executors never block on I/O; they hand the operation off.
- **Operator**: runs blocking operations (syscalls, FFI). Operators block on the external world.
- **Avaliator**: policy component that decides which ready state runs next. Provides fairness/ordering as policy, not as a core language guarantee; assumed itself non-blocking.

**B20 — Waiting for an Operator is a scheduling fact.**  
When a state needs a blocking operation and no Operator is free, the state is simply not dispatched. It does not hold an Executor thread hostage. This is possible precisely because states are non-blocking (B15).

**B21 — Stratification implies no pool deadlock.**  
Edges in W that originate from the pool layer are:

- Executor → Operator (scheduling edge, not a thread-blocking edge),
- Operator → external (outside W).

There are no Operator → Executor edges. The pool subgraph of W is therefore a two-level DAG. Pool deadlock is structurally impossible, provided the Avaliator itself never blocks.

**B22 — Operator blocking is disclaimed.**  
An Operator that blocks on a syscall has an external counterparty and therefore lies outside the deadblock guarantee. The Operator role is the single module in which FFI blocking is physically quarantined.

**B23 — Fresh ID per blocking operation.**  
The Executor assigns a fresh identifier to each blocking operation; the Avaliator uses these identifiers for scheduling. Fresh-per-op is simpler than reuse and enables policies such as “do not resume the same state too frequently.”

**B24 — The finite-pool property belongs to std, not to the core language.**  
D5’s requirement that “the bounded thread set is finite” is satisfied by the standard-library worker pool. Programs that create bounded threads outside std must establish the same property themselves; otherwise only the structural guarantees of D2–D4 apply.

---

### 9. Coverage

| Category                                      | Race-free | Deadblock-free | Live (D5) | Progress |
|-----------------------------------------------|:---------:|:--------------:|:---------:|:--------:|
| Bounded channels                              | ✓         | ✓              | ✓         | ✓        |
| Bounded channels + select with default        | ✓         | ✓ (poll)       | —         | —        |
| Bounded atomics, thread-local                 | ✓         | ✓ (not a block)| ✓         | ✓        |
| Bounded atomics, shared, bounded writers      | ✓         | ✓              | ✓         | ✓        |
| Bounded volatile / MMIO                       | ✓         | ✗ (no CP)      | —         | —        |
| FFI (unannotated)                             | ✓         | ✗ (rejected)   | —         | —        |
| FFI (annotated)                               | ✓         | ✗ (external)   | —         | —        |
| Unbounded forks (caller side)                 | ✓         | ✓ (no join)    | —         | ✗        |
| Bounded thread blocking on unbounded CP       | ✓         | ✓              | ✗         | ✗        |
| States (executor pool)                        | ✓         | ✓ (B21)        | ✓         | ✓        |
| Operators (external I/O)                      | ✓         | ✗ (external)   | —         | —        |

---

### 10. Disclaimers

1. **Structure, not scheduling.** The compiler proves that W contains neither cycles nor orphans. It does not prove fairness, starvation-freedom, or liveness except under the additional hypotheses of D5.
2. **Structurally breakable, not guaranteed broken.** “A matching operation exists” is a may-property; “the counterparty will eventually execute it” is not checked.
3. **select gives availability, not fairness.**
4. **Try-in-a-loop is a block.** Spinning does not exempt a program from the analysis.
5. **Conservative rejection.** Any loop the compiler cannot prove bounded without external state is classified as blocking; any wait it cannot prove acyclic is rejected. This is the price of zero-runtime deadblock detection.
6. **The external world lies outside the guarantee.** FFI, volatile, MMIO, syscalls and unbounded forks are data-race-free, but carry neither a deadblock nor a progress guarantee.
7. **Unbounded forks may livelock.** Closed-system CAS spin loops among unbounded forks are neither detected nor promised against.
8. **States are pure compute, not I/O.** “Async” is a library built on top of states, not a language feature; there is no partial-frame suspension; values that must survive a yield must be moved into the context.
9. **The Avaliator is assumed non-blocking (B21).** A blocking Avaliator voids the pool guarantee; this is a standard-library invariant.

---

### 11. Contract, in three sentences

1. Blocking is visible: it is marked as an effect, propagated compositionally, and refused wherever non-blocking behaviour is required.
2. Deadblock is structural: cycles and orphans in the wait-for graph are statically rejected; try-in-a-loop collapses to a block; select is an AND-node; atomic spin loops enter the graph as edges to their writer set.
3. Liveness is conditional: the bounded subgraph is live under the hypotheses of D5; everything else — the external world, FFI, unbounded forks, scheduling policy — is explicitly disclaimed, and the disclaimer itself constitutes the contract.