# VM v2 Stdlib Parity

Status: current (2026-10-18).

This document records which stdlib-dependent programs behave the same through
the native `zithc` path and the VM v2 path, and which ones remain excluded
from parity acceptance. It is the human-readable companion to
`tests/test-stdlib-parity.cpp`, which runs the same programs through both
paths and diffs stdout plus exit code. The parity slice is registered in
CTest as `test-stdlib-parity`.

## How the harness works

For each program in the table the harness:

1. Copies the source into a per-case work directory and runs it through
   `zithc --include <stdlib> run`, capturing stdout and the exit code.
2. Runs the same source through `session::CompilationSession` up to
   `HirLowered`, then `vm::lowerModule` and `vm::Vm::runMain`.
3. Compares the two observable behaviors.

Success requires both paths to complete with status 0, identical stdout bytes,
and the same program exit code. When the VM reports unsupported status 5 while
the native path succeeds, an excluded case passes only with a reason naming
its exclusion category. The report prints the observed VM phase and detail
separately. Traps, OOM, output differences, and exit-code differences fail.

The playground status scale mirrors `src/wasm/playground.cpp`: 0 ok, 3 trap,
4 out of memory, 5 unsupported. `vm::RunStatus::Unsupported` maps to 5.

## Passing programs

The VM and the native path agree on stdout and exit code for these programs.

| Program | Verified behavior |
| --- | --- |
| `optional_none_is_null` | None is detected by `is null` |
| `optional_some_presence_and_must` | Some is present and `must` extracts its value |
| `optional_pointer_niche` | None and Some pointer values preserve niche behavior |
| `implicit_numeric_enum` | implicit discriminants preserve current numeric behavior |
| `explicit_integer_enum` | an enum with an explicit `u8` type preserves its value |
| `tagged_union_checks_and_narrowed_casts` | tags, checks, and narrowed casts agree |
| `raw_union_cast_in_raw_context` | raw union construction and cast preserve the payload |
| `dyn_method_dispatch` | dispatch selects the implementation for each dynamic value |
| `opaque_checked_extraction` | type checks and matching/mismatching extraction agree |
| `runtime_pipe_source_once` | the pipe source runs once and its result is preserved |
| `runtime_do_keeps_chain_value` | the effect sees and preserves the current value |
| `runtime_state_transition` | the state transition returns the terminal value |
| `aggregate_equality_compares_contents` | `==`/`!=` on structs, arrays, and optionals compares contents |
| `optional_array_payload_roundtrip` | a `?[N]T` payload survives `must` and array equality |
| `dyn_char_receiver_value` | a `dyn` dispatch to a by-value `char` receiver loads the value from the data pointer |
| `dyn_enum_receiver_value` | a `dyn` dispatch to a by-value `enum` receiver loads the value from the data pointer |
| `array_return_by_value` | an array-returning function copies its result into caller-owned storage |
| `array_binding_by_value` | an array binding and a later array assignment copy the elements by value |
| `slice_equality_compares_length` | `==`/`!=` on a slice compares both halves of its `{ptr, len}` descriptor |
| `slice_struct_field_roundtrip` | a slice-typed struct field keeps its `{ptr, len}` pair through the literal and field read |
| `optional_slice_payload_roundtrip` | a `?[]T` payload keeps its `{ptr, len}` pair through `Some` and `must` |

## Excluded or conditional cases

These cases are diagnostic only because their behavior depends on external
FFI, allocator, or `InPlace` contracts excluded from this parity slice. The
exclusion categories are scope notes. The observation column records the
diagnostic measured on the current tree.

| Program | Exclusion category | Current observation |
| --- | --- | --- |
| `console_println_literal` | console output and `dyn Allocator` layout | passes on both paths |
| `console_print_no_newline` | console output and `dyn Allocator` layout | passes on both paths |
| `console_println_two_literals` | console output and `dyn Allocator` layout | passes on both paths |
| `console_println_format_int` | console output, allocator, and variadic formatting | status 5, VM lowering: `variadic print formatting is not in the v2 lowering subset` (`hir-to-vm.cpp`) |
| `hash_map_u64_put_get` | stdlib hash-map allocator and external FFI contracts | status 5, VM lowering: `unsupported resolved call target 'memset'`; `memset` is not in `kValidatedExterns` (`src/vm/vm-v2.cpp`) |
| `allocator_heap_dyn_dispatch` | allocator and `dyn Allocator` contracts | passes on both paths |
| `inplace_opaque_contract` | allocator and `InPlace` contracts | passes on both paths |
| `wide_integer_rejected` | 128-bit integer has no 64-bit VM register | status 5, VM lowering: `128-bit integers and floats are not supported in VM v2 lowering`; native computes the full-width result |
| `wide_integer_layout_query_rejected` | `@sizeOf`/`@alignOf`/`@offsetOf` on a 128-bit type (or a type containing one) | status 5, VM lowering: same message; the result type is `u64` but the queried type has no VM slot (native `@sizeOf(u128)` is 16, the VM layout model would report 8) |
| `state_tail_transfer_aggregate_argument_rejected` | state `jump` passing a by-value aggregate/array argument | status 5, VM lowering: `state tail transfer with a by-value aggregate argument is not supported in v2 lowering`; the argument is a pointer into the outgoing frame, whose arena is reset before the target runs |

The slot-size rule (`unsupported slot size in v2 lowering`) is not the blocker
for any of these cases. It applies to memory-backed slots whose rounded size
exceeds `0xFFFF`. A zero-sized slot (an empty array, or a struct whose only
field is one) is valid and the prologue allocates one byte for it so it still
has a distinct, non-null address. It is covered by
`test_vm_v2_slot_size_limit_for_memory_struct` in `tests/test-vm-v2.cpp`.

The allow-list accepts only unsupported status 5 for these excluded cases.
Remove an allowance only when a case is in scope and has passing parity
evidence. Keep excluded cases classified even if they currently pass. A passing
case that diverges in output or exit code still fails the harness, even when it
carries an allow reason.

## Guarding against silent divergence

The format fast path used to forward only the literal message and drop the
variadic values, so `println("bucket=#", 73)` printed `bucket=#` through the
VM while the native path printed `bucket=73`. `vm::lowerModule` now counts
the placeholders in a literal message slice and reports status 5 when a
message carries placeholders and values. A message without placeholders
still ignores the extra values, matching the native stdlib behavior.

## Running the slice

```bash
cmake --build build --target test-stdlib-parity
ctest --test-dir build -R parity --output-on-failure
```

The test skips with exit code 77 when the build lacks the VM v2 slice, a
`zithc` target, or C interop, because the native path and the shared stdlib
sources are required.
