# Default Allocator For IO Convenience Facades

Status: accepted, implemented for Zith--.

The free convenience functions `print`, `println`, `input` (`std/io/console`)
and `format` (`std/io/format`) gain an overload without an allocator parameter.
The overload injects `HeapAllocator {}` at the call site and delegates to the
explicit form. This is the single exception to the explicit-allocator rule of
[allocator-ownership.md](../plans/stdlib/allocator-ownership.md). Number `0066`
stays reserved to the ABI track.

## Context

The standard library standardized explicit allocator ownership: every
resource-owning constructor receives an allocator, retains its identity, and
uses that same instance to allocate, grow, and free storage. That rule keeps
ownership visible but makes the most common call, writing a line to the
console, carry a heap value the caller never inspects. A one-line program had
to import `std/memory`, build a `HeapAllocator {}`, and pass it to `println`.

## Decision

- The rule of [allocator-ownership.md](../plans/stdlib/allocator-ownership.md)
  holds for every constructor that **owns** memory and retains an allocator.
- A narrow exception covers pure convenience facades only: the free functions
  `print`, `println`, `input` (`std/io/console`) and `format`
  (`std/io/format`).
- Each gains an overload with no allocator parameter that injects
  `HeapAllocator {}` and delegates to the explicit form:

```zith
pub fn print(msg: []char, values: [...]dyn Formatable): IoError;
pub fn println(msg: []char, values: [...]dyn Formatable): IoError;

pub fn input(): InputLine;
pub fn input(msg: []char, values: [...]dyn Formatable): InputResult;

pub fn format(msg: []char, values: [...]dyn Formatable): FormatResult;
```

- The overload delegates; it does not duplicate allocation logic. The returned
  value (`InputLine`, `InputResult`, `FormatResult`) still retains the
  allocator that produced it, so ownership stays explicit inside the value.
- Containers and memory-owning types are not in scope: `FormatBuffer`,
  `InputLine` (the type), `HashMap`, `DynArray`, and the `Allocator` layer keep
  the allocator explicit. There is no ambient or global allocator.

## Considered Options

- **An implicit or global allocator.** Rejected. It hides ownership and
  contradicts the explicit-allocator rule for every memory-owning type.
- **Removing the explicit overloads.** Rejected. A caller with a custom
  allocator must still pass it, and the explicit form stays the primary path.
- **Extending the exception to containers.** Rejected. A container outlives one
  call and retains the allocator for its lifetime, so its ownership stays
  visible at the constructor.

## Consequences

- A short program writes `println("hello")` without importing `std/memory` or
  building a `HeapAllocator {}`.
- The explicit overloads keep working, so existing call sites and custom
  allocators are unchanged.
- The default heap is implicit at the call site and explicit in the returned
  value, which keeps the ownership model intact for cleanup.
- The exception is narrow and named, so the allocator-ownership rule keeps its
  force everywhere else.
