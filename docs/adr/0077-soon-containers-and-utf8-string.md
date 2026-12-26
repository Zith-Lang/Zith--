# `soon` Containers, Allocators, and UTF-8 String

Status: superseded by [ADR 0075](0075-soon-containers-and-utf8-string.md) and
[ADR 0076](0076-stdlib-allocators-chunks-and-collections.md). This record
duplicates their memory and collection decisions and is kept only so earlier
citations of the number still resolve. Read ADR 0075 for the ownership
boundary and ADR 0076 for the allocator and chunk contract.

This proposal records the ownership boundary between typed collections,
block-managing allocators, and raw-region sources in `soon/`. Collection
capacity stays explicit, allocators manage storage blocks, and raw-region
sources provide backing memory without becoming allocators themselves. This
keeps block resizing distinct from allocator lifecycle and from acquiring
backing capacity for future allocations. An earlier worktree draft used
number 0072, but that number is already assigned to
[generic operations](0072-generic-operations-and-register-sigil.md), so this
proposal uses 0077.

## Decision

- Collections do not retain an allocator. Their capacity is explicit, and
  growth operations receive an allocator explicitly. A failed operation that
  accepts an owned value returns that value to the caller. `get` provides a
  read-only view, `getMut` provides mutable access, and `remove` transfers
  ownership. `deinit` cleans live values and resets logical state, but does
  not release the backing storage.
- An `Allocator` manages storage blocks according to its policy. A
  `ChunkSource` acquires and releases raw regions that can back those blocks.
  It is not an `Allocator`. `Arena` and `FreeList` implement `Allocator` over
  chunks supplied by a `ChunkSource`.
- `realloc` resizes one block and may move it. `tryExpand` explicitly attempts
  to grow that same block without changing its base. An Arena may acquire a
  chunk to satisfy a future allocation or a moved `realloc`, but that changes
  available backing capacity and does not extend the old block in place.
- Allocator instances use `new`/`delete` lifecycle naming. Ordinary objects
  and collections use `init`/`deinit`. The allocator-instance call spelling
  remains open while the existing generic object `new<T>`/`delete<T>` helpers
  remain unchanged.
- `String` stores byte `size` separately from codepoint `len`, accepts counted
  UTF-8 input, rejects invalid UTF-8 and embedded NUL, and keeps `ptr()`
  NUL-terminated. Its proposed validation order and per-operation errors are
  specified in ADR 0075.
- Collections and allocators remain under `soon/`. This proposal does not
  promote them to stable `std/`.

The detailed collection and UTF-8 `String` contract is in
[ADR 0075](0075-soon-containers-and-utf8-string.md). The raw-chunk,
`ChunkSource`, Arena, and FreeList contract is in
[ADR 0076](0076-stdlib-allocators-chunks-and-collections.md). Those proposals
refine this ownership boundary and remain independently proposed.

## Consequences

- A collection cannot grow implicitly through stored allocator state. Callers
  choose when storage may be requested and retain responsibility for values
  returned by failed operations or ownership-transferring removals.
- Arena capacity and block capacity are distinct. Acquiring another chunk can
  provide space for later allocations, but it cannot make the bytes following
  an existing block contiguous.
- Bulk reset or release reclaims storage only. It does not call `InPlace.clean`
  for typed values.

This proposal remains unaccepted. The implemented memory and collection
contracts have focused test coverage, but the counted UTF-8 `String` contract
and its conflict with accepted ADR 0068 remain unresolved. Do not modify
ADR 0068 until the replacement contract is explicitly accepted.
