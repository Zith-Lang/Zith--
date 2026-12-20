# Stdlib Allocators, Raw Chunks, and Collections

Status: proposed

This proposal refines the memory portion of
[ADR 0075](0075-soon-containers-and-utf8-string.md) by separating raw chunks,
allocator policies, and typed collections. It records the implementation
contract for explicit capacity and storage ownership while keeping `String`
and stable `std/` promotion out of this tranche.

## Decision

- `ChunkSource` acquires and releases raw regions. It is not an `Allocator`:
  acquisition returns a `{base, length}` descriptor, and release receives that
  exact descriptor. A source may round its request, but reports the length that
  its backend requires for release. `LinuxChunkSource` rounds requests to the
  system page size and reports the rounded mapping length in the descriptor.
- `Allocator` manages blocks within its storage policy. `allocate` and `free`
  operate on individual blocks. `realloc` resizes one block and may move it,
  preserves the smaller byte range, and leaves the old block unchanged on
  failure. A `realloc` request with `new_size == 0` is invalid and returns null
  without releasing the old block. Callers release blocks through `free`, whose
  effect follows the allocator's policy. `tryExpand` is a separate operation
  that only attempts to enlarge that block while preserving its base address.
  Both operations target a block, not the allocator object. A block-level `realloc`
  may cause a chunk-backed allocator to acquire storage for a replacement, but
  that is a backing-capacity side effect, not a request to resize the allocator.
- `Arena` implements `Allocator`. It can acquire additional chunks for
  allocations that do not fit existing storage. When
  `realloc` cannot enlarge a block in place, it may allocate a replacement
  from existing space or a newly acquired chunk, copy the preserved byte range,
  and leave the old bytes consumed until `reset`. A successful move invalidates
  the old block handle. A failed resize leaves the old block valid. Acquiring a
  new chunk increases the Arena's available backing capacity, but never extends
  the old block in place. `tryExpand` may succeed only when the requested block
  is the last allocation in its chunk and contiguous space remains. Individual
  `free` does not return storage to the source. `reset` invalidates allocations
  and retains chunks.
- `FreeList` implements `Allocator` over chunks from a `ChunkSource`. `free`
  returns a valid block to local reuse. `realloc` allocates before replacing
  the old block, copies the smaller byte range, and preserves the old block if
  replacement allocation fails. Destroying the allocator returns its chunks
  to the source. Neither allocator cleans typed values.
- Collections retain no allocator. Their capacity is explicit, ordinary
  `push` fails when full, and allocator-taking growth operations are separate:
  `pushOrGrown` obtains new storage and moves elements, while `pushOrExtend`
  requests in-place growth. `get` returns a read-only view, `getMut` returns a
  mutable reference, and `remove` transfers the removed value to the caller.
  `deinit` cleans live values and resets logical state without releasing the
  backing storage.
- Allocator instances and ordinary objects have distinct lifecycle
  conventions: `new`/`delete` for allocator instances, `init`/`deinit` for
  objects and collections. Keep the existing generic `new<T>`/`delete<T>`
  helpers in `soon/memory/new` unchanged until allocator-specific namespaces
  and collision-free call spelling are verified.

## Scope

The implementation starts with a common `ChunkSource`, a Linux mapping
adapter, `FreeList`, and `Arena`, followed by the agreed collection contracts.
Linux is the only OS adapter in this proposal. Fake sources exercise allocator
policies on backends where the Linux mapping adapter is unavailable. No VM,
WASM, Windows, or other OS-backed support is implied.

`String`, receiver-call syntax, stable ABI/layout, and promotion from `soon/`
to `std/` are excluded. Existing `InPlace.clean` hooks remain the caller's
responsibility before bulk reset or release.

## Consequences

- Collections cannot allocate implicitly through stored allocator state.
- `realloc` names block resizing, while `tryExpand` makes same-base block growth
  explicit. Arena-wide capacity grows by acquiring chunks, sometimes as a
  side effect of a block `realloc`. Neither operation is an allocator-capacity
  request or reallocates the Arena object.
- Arena and FreeList bulk release cannot substitute for cleaning typed values.
- This proposal refines allocator and collection guidance from ADR-0010 only
  if accepted. Until then, ADR-0010 remains the recorded decision.
