# Standard Library Allocator Ownership

Status: drawing

This drawing standardizes explicit allocator ownership across the standard
library. Every resource-owning constructor receives an allocator explicitly,
retains the allocator identity, and uses that same instance to allocate, grow,
and free its storage. The migration covers all current stdlib allocations,
including `InputLine`, `FormatBuffer`, hash maps, and temporary buffers.

Size: system, the standard-library allocation surface.

Convenience-facade exception (A-00/A-01, ADR 0067):

- The explicit-allocator rule above holds for every constructor that **owns**
  memory and retains an allocator. A narrow exception covers pure
  **convenience facades** only: `input`, `print`, `println` (`std/io/console`)
  and `format` (`std/io/format`) gain an overload with no allocator parameter
  that injects `HeapAllocator {}` at the call site.
- The overload delegates to the explicit form; it does not duplicate
  allocation logic. The returned value (`InputLine`, `FormatResult`) still
  retains the allocator that produced it, so ownership stays explicit inside
  the value.
- Containers and memory-owning types are **not** in scope for this exception:
  `FormatBuffer`, `InputLine` (the type), `HashMap`, `DynArray`, and the
  `Allocator` layer itself keep the allocator explicit. There is no ambient or
  global allocator.
- Design: `a01-allocator-default-overloads.md` (agent Dex). ADR: 0067
  (`0066` is reserved to the ABI track).

Non-goals:

- `new`, `delete`, `make`, and `release` remain outside this work.
- `std/fs` remains deferred.
- Automatic destruction and language ownership semantics do not change.
- Legacy compatibility is not a constraint; modules may be changed or removed.

Open decisions:

- Validate how an owning value can retain and repeatedly use its allocator.
  A stored `dyn Allocator` field now passes `zithc check` and runs: struct
  literals coerce a concrete field value to `dyn` at the literal site
  (`HirMakeDyn`). This previously failed under `zithc run` with `E5001 Invalid
  InsertValueInst` and is covered by `test-codegen`'s
  `test_dyn_trait_struct_literal_field_runtime`.
- Audit allocation call sites and settle the migration order after the
  allocator representation is proven.
- Verify the allocator growth mechanism can preserve the owner's prior state
  when allocation fails.
