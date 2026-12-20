# `soon/memory` Chunks, Allocators, and Collections

Status: memory and collection implementation verified under proposed
ADR-0075 and ADR-0076. String remains outside this implementation plan.

This plan integrates the reviewed memory worktree with the confirmed collection
direction from ADR-0075. It excludes `String` and receiver-call syntax. Keep
ADR-0075 proposed until its separate String, generic ownership, and `Eq`
validation gates pass.

## Confirmed boundaries

- `ChunkSource` is a raw-region provider, not an `Allocator`. It returns a
  descriptor with the exact base and length that must later be passed to the
  same source's release operation.
- `FreeList` and `Arena` implement `Allocator`. They obtain backing chunks from
  a `ChunkSource`, and bulk release returns those chunks without calling
  `InPlace.clean`.
- `Arena.reset` invalidates prior allocations and retains its chunks. Its
  `tryExpand` may grow only the last allocation in a chunk, using contiguous
  space without changing the base. `realloc` resizes a block and may move it.
  A successful move invalidates the old block handle, while a failed resize
  preserves it. If `realloc` allocates a replacement, the old bytes remain
  consumed until reset. Replacement allocation may acquire a new chunk, which
  increases Arena backing capacity as a side effect. This does not extend the
  old block in place or make `realloc` an Arena-capacity request.
- `FreeList.free` makes a valid block locally reusable. Its `realloc` allocates
  a replacement before freeing the old block, and failure preserves the old
  block and contents.
- Collections store no allocator. Capacity and mutation are explicit.
  `pushOrGrown(allocator)` allocates new storage and moves live elements.
  `pushOrExtend(allocator)` attempts in-place growth. `get` and `getMut` expose
  read-only and mutable access respectively. `remove` transfers the value.
  `deinit` cleans live values and clears logical length, but does not release
  backing storage.
- Allocator instances use the `new`/`delete` lifecycle convention; ordinary
  objects and collections use `init`/`deinit`. The exact allocator-instance
  call spelling must avoid collision with the existing generic object
  `new<T>`/`delete<T>` helpers. Do not rename or remove those helpers as part
  of the raw-chunk implementation.

## Implementation sequence

1. Record and compile the API decision cards. Keep the ADR proposed.
2. Implement the common `ChunkSource` descriptor and its injected-source tests.
3. Add the Linux mapping adapter. Translate `MAP_FAILED` to the common error,
   return the exact release descriptor, and keep OS-specific constants out of
   common modules.
4. Implement `FreeList` as an `Allocator`. Cover reuse, realloc failure
   atomicity, exact ownership validation, and retryable bulk release.
5. Implement `Arena` as an `Allocator`. Cover aligned allocation, no-op
   individual free, reset-with-retained-chunks, last-allocation expansion, and
   retryable bulk release.
6. Migrate DynArray to explicit capacity and allocator arguments for growth.
   Cover failed push ownership, moved growth, in-place growth, borrowed access,
   transfer removal, and deinit without freeing storage.
7. Migrate HashMap to the agreed explicit-capacity and transfer semantics.
   Cover insertion/replacement/removal, linear-probing collisions, growth failure, and
   cleanup only for explicit clean-removal operations.
8. Run focused native and VM tests where supported, then the full suite once.
   Record platform exclusions and the allocator helper namespace limitation.
9. Close the generic-owner gap in `Result` payloads. The DynArray tests now
   cover rejected `push` and allocation-failed `pushOrGrown` with `InPlace`
   values. The HashMap tests cover replacement receipts and full-capacity
   failures with `InPlace` keys and values. Each test checks that returned
   owners remain caller-owned and that `deinit` cleans only values retained by
   the collection.
10. Rebuild `test-soon-modules`, run the focused collection filters, then run
    the full CTest suite and `git diff --check`. Keep ADR-0075 proposed because
    its counted UTF-8 String contract remains outside this implementation plan
    and still conflicts with accepted ADR-0068.

## Test seams and exclusions

`tests/soon/memory/chunks.zithm`, `free_list.zithm`, and `arena.zithm` use an
injected fake source and are discovered by `test-soon-modules`. The Linux OS
adapter requires a native Linux smoke test separate from VM v2 execution.
Collection cases belong under `tests/soon/collections/` and must verify both
the accepted result and the owner value on failure. String tests and String
semantics are not changed by this plan.

## Post-audit ownership closure

Run each collection filter through `zithc` before rebuilding the registered
harness:

```sh
agent-run -t 120 -c 50 -- ./build/zithc --include stdlib --no-cache test \
  --filter 'collections::dyn-array::' tests/soon
agent-run -t 120 -c 50 -- ./build/zithc --include stdlib --no-cache test \
  --filter 'collections::hash-map::' tests/soon
```

The DynArray case must return the original `InPlace` value from both capacity
and allocation failures without cleaning it. The HashMap case must return the
incoming equal key and replaced value in a success receipt, return both
attempted owners on a full-map error, and clean stored owners only during
`deinit`. These focused checks pass: DynArray 9/9 and HashMap 7/7. If a focused
test fails to compile, correct the test to use the
existing public signatures before changing production behavior. If a cleanup
counter differs from the expected owner set, inspect the relevant transfer
path and add a regression assertion before fixing it.

After both focused cases pass, run:

```sh
agent-run -t 900 -c 0 -- cmake --build build -j4 --target test-soon-modules
agent-run -t 900 -c 50 -- ctest --test-dir build -R '^test-soon-modules$' --output-on-failure
agent-run -t 900 -c 0 -- ctest --test-dir build --output-on-failure
agent-run -t 30 -c 50 -- git diff --check
```

Do not reconfigure or remove `build/`, stage or commit pre-existing worktree
changes, or promote a module from `soon/` to `std/`.

## Verification Result

On 2026-12-20, the existing `build/` tree reported no work for the
`test-soon-modules` target. Its CTest case passed. The full suite passed 54
tests, with `test-cross-runner` skipped. The focused ownership filters passed
with 9 DynArray cases and 7 HashMap cases. `git diff --check` was clean.

## Follow-up: Zero-Size Reallocation

The Allocator contract defines `realloc` as a block resize whose null result
preserves the old block. A zero-byte layout is invalid for allocation, but
FreeList currently treats `realloc(block, 0)` as an implicit free. The follow-up
test requires zero-size reallocation to fail without changing block ownership.
Callers release blocks through `free`, whose effect remains allocator-specific.
This does not request or change the Arena's total backing capacity.

Status: implemented and verified on 2026-12-20.

The regression failed before the change because FreeList marked the old block
available when `new_size` was zero. After removing that special case, the
focused FreeList realloc filter passed 3/3 cases. The existing build tree
reported no work for `test-soon-modules`; its registered CTest case passed.
The full CTest suite passed 54 tests, with `test-cross-runner` skipped.
`git diff --check` passed.

## Worktree Reconciliation

No Git merge was applicable. The memory and container worktree branches have
no commits ahead of `main`. The relevant proposed changes remain uncommitted.
The current checkout already has the newer allocator and collection
implementation, including the Linux source adapter and native-only memory and
collection tests. The older Dex versions were not copied over it.

The Otto worktree's untracked ADR-0072 conflicts with the existing generic
operations ADR-0072. Its container and memory decisions are now recorded in
ADR-0075, ADR-0076, and ADR-0077. The Quinn worktrees contain older API and
harness changes that remove current ownership coverage or the explicit VM
exclusions. Those changes were not integrated. All sibling worktrees remain
untouched for later cleanup or review.
