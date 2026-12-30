# Branch Protocol Draft

Full-Zith concurrency design moved from a `Branch` capability with `fork`/`merge`
as method calls to a core `fork`/`merge` protocol with runtime backend objects.
This note is a durable summary of the current draft in
`docs/plans/branch-protocol.md`; Zith-- still keeps threads out of core syntax.

## Source Of Truth

The detailed design lives in `docs/plans/branch-protocol.md`. The thread
surface is reflected in `docs/10-concurrency.md` and the `ThreadBackend`
material in `docs/04-traits-interfaces.md`. `docs/07-memory-model.md` is a
separate ownership chapter: its SRA description covers Zith--, while sections
7.3-7.5 and 7.8 preserve earlier full-Zith material. The current full-Zith
ownership authority is `docs/nra-spec.md`; chapter 7 is not a mirror of this
branch-protocol draft.

The full-Zith reference is `docs/Zith-spec.md`. The older single-file aggregate
`docs/Zith-spec-full.md` is archived at `docs/archive/Zith-spec-full.old.md`.

## Model

- `fork` is a core keyword: `pThread fork Update(share state, n)`.
- `pThread` is an ordinary backend object implementing `ThreadBackend`.
- `fork` returns the backend's concrete handle, not a compiler-owned handle.
- `merge t` blocks, consumes the handle once, and returns the entry result
  type. `merge h1 and h2` waits for both and returns a tuple; `merge h1 or h2`
  waits for both and returns a tagged union for the first to finish. Simultaneous
  completion is resolved in favor of the leftmost handle. The union covers all
  declared result types and need not distinguish handles with the same type.
- `revoke x;` removes access to `x` from every unbounded thread in the
  statement's scope that holds revocable access to it. `revoke h1;` revokes all
  revocable resources passed to the thread represented by handle `h1`. Both
  forms prevent new guarded accesses and wait for active guarded operations to
  finish. Neither form terminates a thread or consumes its handle.
- `spawn Entry(args)` is a stdlib shorthand for the active backend, activated
  through a context such as `use threading.pthread`.
- `Thread<T>` is the minimum owned handle contract; concrete backend handles may
  expose extra methods such as priority, affinity, cancel, or `detach`.
- `detach` consumes the handle but still leaves the fork pending.

## NRA

The `forkCount` counter and the `MultiShare<T>` transport are superseded by
ADR-0035. Threads are proven per flow: a bounded flow is merged before the
creating scope ends and an unbounded flow is revoked at scope end. `merge`
returns the entry result and does not reclaim a `share` value. Live handles at
scope exit are ownership errors.

> The `revoke` path in this note is itself superseded by the proposed
> [ADR-0065](../docs/adr/0065-atomic-writers-and-region-carrying-unbounded-threads.md):
> unbounded threads move instead of borrow, so the `'`/`grant` prefix, `revoke`,
> and `.hold()` are removed. See
> `memory/weak-identity-and-atomic-writers.md`.
