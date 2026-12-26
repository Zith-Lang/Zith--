# Zith-- Beta Module List

Date: 2026-12-22
Compiler: `Zith` HEAD `251e4d3d`; snapshot includes working-tree changes, build tree `build/`.

This is the Step 4 deliverable "module purpose, import path, maturity,
ownership/resource cleanup expectations, and one compiling example for every
module in the beta list". It classifies every module shipped under `stdlib/`
as `std` stable, `soon` or `experiment` experimental, or `c` raw C binding,
and it keeps the advertised beta surface to the modules the verified examples
and first-use tasks need. `docs/impl-status.md` remains the status authority
and `docs/20-standard-library.md` remains the library reference.

## Classification Rule

- `std` stable: a module the verified examples or the `zithc create`
  first-use path already imports, with isolated type checking and runtime
  coverage for each documented behavior.
- `c` raw: a thin, simple portability layer over C declarations. It is not a
  safe wrapper.
- `soon` experimental: a module that exists and type-checks but is not part of
  the advertised beta surface. `soon/` is not on the default include path.
- `experiment` repository-only: an early prototype, not a module in the public
  `std/` library, not part of the advertised beta surface, and never eligible for
  promotion through the `soon/` stability gate.

The `soon`-first promotion gate lives in
`docs/plans/stdlib/soon-promotion.md`. A module moves from `soon/` to `std/`
only after it clears that gate. Do not promote a module to enlarge the beta
feature list.

## `std` / `soon` / `experiment` / `c` Boundary

The four roots are disjoint on disk and in the default include path:

- `stdlib/std/**` is the stable beta surface. It is `std/io/console`,
  `std/io/format`, `std/scope`, `std/test`, and the `std/memory` facade. These
  are the only modules the beta presents as stable.
- `stdlib/c/**` is the raw C/runtime portability layer: `c/io`, `c/stdlib`,
  `c/string`, `c/fs`, `c/math`, and the Linux platform variant
  `c/posix.linux.zithm`. It is a thin, simple binding layer, not a safe
  wrapper.
- `stdlib/soon/**` is experimental and is not part of the advertised beta API.
  A module ships here because it exists and type-checks, not because it is
  stable.
- `stdlib/experiment/**` is a repository-only prototype area. Its contents are
  not part of the public `std/` library or the beta API, and are never promoted
  through the `soon/` stability gate.

The `std/` re-export facades for `result`, `panic`, `alloc`, `new`, `counter`,
`math`, and `collections/*` were deliberately deleted in commit `51bc0487`
(2026-11-01). Those modules ship only under `soon/`. The `std/` root now holds
exactly the five entries above; a `std/<other>` import fails with
`E1006 could not find module`. Do not restore the deleted facades to enlarge
the beta surface.

`soon/json` is a stub and stays outside the beta API. `soon/fs/fs` is a stub;
the safe `std/fs` wrapper remains deferred behind `c/fs`.

## Stable `std` Surface

| Module | Import path | Purpose | Cleanup | Evidence |
|---|---|---|---|---|
| Console I/O | `std/io/console` | `print`/`println` (`[...]dyn Formatable`, allocator-less overload plus explicit-allocator form), `input()` and `input(msg, values)` (both with allocator-less overloads), `InputLine` with `parse<T>`, `InputResult`, `ParseInput` | `InputLine` owns its buffer; call `destroy` after use | `tests/test-codegen.cpp::test_from_console_lowers_println_body`, `::test_console_alias_resolves_member_without_global_import`; `examples/styles-zith.zithm` runs to exit 0 |
| Formatting | `std/io/format` | `FormatBuffer`, `format`, `appendRawBuffer`, `appendNumberBuffer`, `Formatable` implementations | `emptyFormatBuffer` allocates; call `destroyBuffer` after use | `tests/test-stdlib-io.cpp::test_io_format_returns_owned_result`, `::test_io_format_into_existing_buffer` |
| Named-block scope | `std/scope` | `Scope`/`Guard` traits and the `@scoped` marker macro for managed enter/leave | `@scoped` registers `leave` via `defer`, so cleanup runs on every exit | `tests/lang/tests/named_blocks.zithm` (corpus) |
| Test helpers | `std/test` | `assert*`/`check*` macros and the failure reporters behind `@assert`/`@check` | Reporter buffers allocate on failure and are freed inside the reporter | `tests/test-zith-test-suite.cpp`, `tests/lang/tests/stdlib_assertions.zithm` (corpus) |
| Memory facade | `std/memory` | Re-exports the `soon/memory` DAG: `Allocator`, `HeapAllocator`, `InPlace`, `allocate`/`deallocate`/`reallocate`, `new`/`delete`, `make`/`release` | `new`/`delete` own construction and cleanup; raw `allocate` storage is caller-owned | `tests/test-interface-satisfaction.cpp`, `tests/test-generic-hashmap.cpp`, `test-codegen` memory pairs |

Compiling examples:

```zith
// std/io/console + std/memory (the `zithc create` scaffold shape)
from std/io/console
from std/memory

fn main(): i32 {
    let heap = HeapAllocator {}
    println(heap, "hello from console")
    0
}
```

```zith
// std/io/console, default heap (no std/memory import)
from std/io/console

fn main(): i32 {
    println("hello from console")
    0
}
```

```zith
// std/io/format
from std/io/format
from std/memory

fn main(): i32 {
    let heap = HeapAllocator {}
    var buffer = emptyFormatBuffer(heap)
    _ = appendRawBuffer(lend buffer, "n=", 2);
    _ = appendNumberBuffer(lend buffer, 42);
    destroyBuffer(lend buffer)
    0
}
```

```zith
// std/scope
from std/scope

pub struct Sink {}
pub struct SinkGuard {}

implement Sink as Scope {
    fn enter(var self): dyn Guard {
        return SinkGuard {};
    }
}

implement SinkGuard as Guard {
    fn leave(var self) {}
}

fn main(): i32 {
    var sink = Sink {}
    render: @scoped(sink) {
        return 0;
    }
}
```

```zith
// std/test
from std/test

fn main(): i32 {
    @assertEq(2 + 2, 4);
    0
}
```

```zith
// std/memory
from std/memory

fn main(): i32 {
    let heap = HeapAllocator {}
    var p = allocate(heap, 16u64, 8u64)
    if (p is null) { return 1; }
    deallocate(heap, p, 16u64, 8u64)
    0
}
```

Every snippet above passes `zithc --include stdlib check`. The console,
memory, and dyn-array snippets also run to exit 0 on the native x86-64 target.

## Raw `c` Surface

| Module | Import path | Purpose | Cleanup | Evidence |
|---|---|---|---|---|
| Console C functions | `c/io` | `putchar`, `getchar`, `puts`, `sscanf`, `snprintf` | None; these are raw calls | `tests/test-stdlib-io.cpp` (`c/fs` surface check imports it transitively) |
| Allocation C functions | `c/stdlib` | `malloc`, `calloc`, `realloc`, `free`, `aligned_alloc` | Caller owns the returned storage and must `free` it | `tests/test-stdlib-io.cpp::test_c_fs_portable_surface_checks` |
| String/byte C functions | `c/string` | `memcpy`, `memset`, `strlen`, `strncmp` | None; these are raw calls | `tests/test-stdlib-modules.cpp` (isolated type check) |
| File C functions | `c/fs` | `FILE`, `fopen`, `fclose`, `fread`, `fwrite`, `fseek`, `ftell`, `fflush`, `feof`, `ferror`, `remove`, `rename`, `SEEK_*` | A `?*FILE` is null on failure and must be closed on every path | `tests/test-stdlib-io.cpp::test_c_fs_portable_surface_checks` |
| Math C functions | `c/math` | `sin`, `cos`, `tan`, `fabs` and friends | None; these are raw calls | `tests/test-stdlib-modules.cpp` (isolated type check) |
| POSIX (Linux) | `c/posix` | `open`, `close`, `read`, `write`, `lseek`, `stat`, `mmap`, `munmap`, `O_*`/`PROT_*`/`MAP_*` | Descriptors and mappings are caller-owned; close and unmap on every path | `tests/test-stdlib-io.cpp::test_c_posix_variant_resolves_on_linux` |

`c/posix` ships as the `.<os>` platform variant `c/posix.linux.zithm`, so the
import resolves only on Linux. These are raw bindings, not a safe wrapper. A
`c/math` call links only when the host toolchain links `libm`; a program that
calls `sin`/`fabs` fails at link time on a target where `-lm` is not applied,
so `c/math` carries a native-link limitation rather than a runtime promise.

## Experimental `soon` Surface

None of these modules are part of the advertised beta API. They exist,
type-check under `test-stdlib-modules`, and several have native runtime
coverage, but they do not clear the `soon`-promotion gate.

| Module | Import path | Purpose | Notes |
|---|---|---|---|
| Result | `soon/result` | Positional `Result<T, E>` union with `Ok`/`Err`/`isOk`/`isErr`/`unwrap`/`unwrapErr` | Native-tested (`test_imported_result_runtime`); VM v2 and per-promise contract tests pending |
| Result fallback | `soon/result/fallback` | Checked `unwrapOr`/`unwrapErrOr` over `soon/result` | Native-tested; VM v2 pending |
| Panic | `soon/panic` | Fatal `panic(message)` through `R10004` | Native-tested (`test_imported_panic_runtime`) |
| Memory DAG | `soon/memory/in-place`, `soon/memory/chunks`, `soon/memory/allocators/allocator`, `soon/memory/allocators/heap`, `soon/memory/arena`, `soon/memory/free-list`, `soon/memory/linux-source`, `soon/memory/new` | `ChunkSource`, `Allocator`, `HeapAllocator`, `Arena`, `FreeList`, and `new`/`delete` | Allocator and collection contract tests run natively; the Linux mapping adapter is Linux-only. These modules are experimental and are not part of stable `std/` |
| Memory facade | `soon/memory` | Re-exports `InPlace`, `Allocator`, `HeapAllocator`, and generic `new`/`delete` | Chunk sources and allocator policies are imported from their direct `soon/memory/...` modules; the `std/memory` facade exports the same common contracts |
| DynArray | `soon/collections/dyn_array` | Generic `DynArray<T>` with explicit capacity, allocator-supplied growth, borrowed access, and transfer removal | `test-soon-modules` covers the native allocator-backed contract; `examples/dyn-array.zithm` covers imported use |
| Hash map (concrete) | `soon/collections/hash_map_u64` | Concrete `u64 -> u64` open-addressed map | `examples/hash-map-u64.zithm` runs to exit 0 |
| Hash map (generic) | `soon/collections/hash_map` | Checked generic `HashMap<K, V>` with `Hashable` | `examples/hash-map.zithm` runs to exit 0 |
| String | `soon/string` | Owning byte string with a tagged-union iterator | Native and VM v2 parity case `soon_string_iterator_end_member`; promises signed (`ABI-STRING-01..10`, ADR-0068) and conformed by the `tests/soon/string/` corpus (18/18 native and VM v2, harness `test-soon-modules` 31/31) |
| Counter | `soon/counter` | `Counter` struct with a `next(): ?i32` method | Native-tested (`test_imported_counter_runtime`) |
| Math | `soon/math` | `pi` plus `sin`/`cos`/`tan`/`fabs` wrappers over `c/math` | Native link needs `libm`; type-checks only |
| Math scalar | `soon/math/scalar` | `minI32`, `maxI32`, `clampI32`, `degreesToRadians`, `radiansToDegrees` | Native-tested but link needs `libm` (`fabs`) |
| Math vec | `soon/math/vec` | Vector helpers | Type-checks only |
| Math transform | `soon/math/transform` | Transform helpers | Type-checks only |
| Slice algorithms | `soon/algorithms/slice` | `findIndexI32`, `countI32` over pointer-plus-length slices | Native-tested (`test_soon_slice_algorithms_runtime`) |
| Alloc/new helpers | `soon/alloc`, `soon/new` | Convenience re-exports over the memory DAG | Type-checks only |
| File system stub | `soon/fs/fs` | Placeholder owning-file wrapper | Stub; the safe wrapper is deferred behind `c/fs` |
| JSON | `soon/json` | `parse`/`stringify`/`isValid` | Stub; explicitly excluded from the beta API |

## Experimental `experiment` Surface

These prototypes are not part of the advertised beta API. The source tree
contains the isolated type-check target and `test-experiment-stdlib` behavior
harness; current pass status for both was not verified in this review.

| Module | Import path | Purpose | Notes |
|---|---|---|---|
| Console stream | `experiment/io/console-stream` | Explicit `ConsoleStream`, write results, and stateless stdout adapter | Native corpus covers empty writes and partial failures |
| Print helpers | `experiment/io/print` | `writeAll`, `print`, and `println` over a caller-supplied stream | Native corpus covers partial writes, no progress, invalid counts, and newline routing |
| Result | `experiment/result` | Positional `Result<T, E>` construction, variant checks, and nullable extraction | Native corpus covers both variants and mismatched extraction |
| Error | `experiment/error` | Consumer-implemented `Error` contract with code and message helpers | Native corpus covers same-kind checks and messages |
| Comparison | `experiment/cmp` | `Ordered`, `min`, and `max` for `i32` and `i64` | Native corpus covers order, descending inputs, and equality |
| Slice algorithms | `experiment/slices` | `indexOfI32`, `containsI32`, and `countI32` over `[]i32` | Native corpus covers found, missing, duplicate, and empty cases |
| Byte utilities | `experiment/bytes` | `equal`, `startsWith`, `endsWith`, and `indexOf` over opaque `[]u8` | Does not decode or validate UTF-8; native corpus covers empty slices and non-text bytes |
| Scalar math | `experiment/math/scalar` | `clamp` for `Ordered` values and checked `absI32` | Native corpus covers reversed bounds and the unrepresentable magnitude of minimum `i32` |

## Evidence Base

- `cmake --build build -j4`: exit 0.
- `ctest --test-dir build -R 'test-stdlib-modules|test-stdlib-io|test-stdlib-parity|test-examples'`:
  4 of 4 passed on 2026-11-24.
- `test-experiment-stdlib`: CTest target passed on 2026-12-22 at compiler HEAD
  `251e4d3d` using the native LLVM build. No VM v2 result is claimed for this
  experimental corpus.
- `test-stdlib-modules` type-checks every `stdlib/**.zithm` in isolation.
- `zithc --include stdlib check` passes on every snippet above.

Recheck, 2026-12-03 (`Zith` HEAD `8f2752a6`, tree clean under `stdlib/`):

- The `std/` root holds exactly the five stable entries above; no removed
  `std/` facade reappeared under `stdlib/std/`.
- Drift fixed against the sources: the `std/io/console` row listed an `eprint`
  that the module does not export; the `c/io` row listed `fputs`; the `c/string`
  row listed `strcpy`/`strcat`; the `c/fs` row omitted `fflush`/`feof`/`ferror`.
  All corrected to the declared symbols.
- `docs/20-standard-library.md` documented a non-existent
  `fn println(msg: []char): void` / `print` / `eprint` signature and the invalid
  `@println("hello")` example; both are corrected to the real allocator-plus-
  `[...]dyn Formatable` form, and `c/math` was added to the `c/` list.
- Every compiling example above was re-run with `build/zithc --include stdlib
  check` and passes.
