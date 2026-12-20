# `soon` Containers and UTF-8 String

Status: proposed

This proposal records the agreed direction for explicit-capacity collections,
ownership transfer, and a counted UTF-8 `String` under `soon/`. The Linux-first
raw-memory work is authorized as a separate implementation tranche. That
authorization does not accept this ADR or authorize stable `std/` promotion.

## Confirmed direction

- Collections retain no allocator. Their capacity and backing storage are
  explicit. `DynArray.push` does not grow and returns the rejected value when
  full. `reserve(n)` ensures capacity of at least `n`. `get` returns a view,
  `getMut` returns mutable access, `remove` transfers the value, and `deinit`
  cleans live values while retaining the backing storage.
- `HashMap` accepts an explicit initial capacity, including zero. `put` is a
  no-grow upsert. A successful insertion returns neither an unused key nor a
  replaced value. A replacement returns the unused incoming key and the
  replaced value. A failed insertion returns the attempted key and value.
  `putOrGrow` is the separate growth operation. Growth from zero starts at
  eight entries and later growth uses checked doubling.
- Hash-map key operations require both `Hashable` and a separate `Eq`
  capability. `remove` transfers the removed key and value. `removeAndClean`
  is a separate operation that calls `InPlace.clean` under the required
  cleanup bounds. There is no implicit cleanup of transferred values.
- `String` stores byte `size` separately from codepoint `len`. `at` returns
  `?u32`, and codepoint iteration yields `u32`. Construction, insertion, and
  concatenation consume counted byte views and validate strict UTF-8. U+0000
  is rejected. Validation order is UTF-8, NUL, index, capacity, then
  allocation failure. Usable `capacityBytes` is greater than `size`, `ptr()`
  remains NUL-terminated, and concatenation grows geometrically.
- Receiver-call syntax is outside this decision. If explored later, it must
  remain a direct static call with unchanged ABI and dispatch.

## Memory relationship

Chunk-backed allocators and the Linux-first raw-memory adapter are specified
in [ADR 0076](0076-stdlib-allocators-chunks-and-collections.md). That ADR
refines the distinction between a raw-region source, an allocator that manages
blocks, movable block-level `realloc`, same-base `tryExpand`, and acquiring
another Arena chunk. The source is not an `Allocator`.

Allocator instances use `new`/`delete` lifecycle naming. Ordinary objects and
collections use `init`/`deinit`. The existing generic heap `new<T>`/`delete<T>`
helpers remain in their current module until an allocator-specific namespace
and collision-free call spelling are verified.

## Remaining validation

The generic `Result<T, E>` success and failure payloads have been tested with
owned `InPlace` values. The DynArray tests verify caller cleanup after capacity
and allocation failures. The HashMap tests verify replacement receipts,
full-capacity failure payloads, and cleanup of values retained by the map.
The public HashMap tests also compile and exercise the separate `Eq` method
with its compound key bound. The focused filters pass with 9 DynArray cases
and 7 HashMap cases.

The counted UTF-8 `String` contract still lacks its proposed conformance
coverage and remains in conflict with accepted ADR 0068. This ADR remains
proposed until String validation and the complete contract are explicitly
accepted.

On acceptance, this ADR supersedes the conflicting byte-only length,
allocator-retention, per-value destruction, byte-indexing, and uncounted
C-string input promises in ADR 0068. It also supersedes the conflicting
DynArray ownership and destruction rules in
`docs/plans/stdlib/dynarray-result-panic.md`. Do not modify accepted ADR 0068.

## Scope

The proposed `soon/` surface is `soon/string`, `soon/collections/dyn-array`,
`soon/collections/hash-map`, FreeList, Arena, and the raw-memory source below
chunk-backed allocators. It does not include stable layout/ABI, receiver-call
syntax, or promotion to `std/`. String and collection tests run through
`test-soon-modules` on native and VM v2 where supported. The Linux adapter is
verified separately on native Linux.
