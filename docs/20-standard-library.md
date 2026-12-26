## 20. Standard Library

> **Status:** see [impl-status.md](impl-status.md) for the current status of each module. The
> stable modules shipped under `std/` are `stdlib/std/io/console.zithm`,
> `stdlib/std/io/format.zithm`, `stdlib/std/scope.zithm`, and `stdlib/std/test.zithm`, plus the
> `std/memory` facade. The raw C bindings ship under `c/`: `stdlib/c/io.zithm`,
> `stdlib/c/stdlib.zithm`, `stdlib/c/string.zithm`, `stdlib/c/fs.zithm`,
> `stdlib/c/math.zithm`, and the Linux platform
> variant `stdlib/c/posix.linux.zithm`. The experimental modules ship under `soon/`: the memory
> DAG (`soon/memory/in-place`, `soon/memory/chunks`, `soon/memory/allocators/allocator`,
> `soon/memory/allocators/heap`, `soon/memory/arena`, `soon/memory/free-list`,
> `soon/memory/linux-source`, `soon/memory/new`), with `soon/memory` and `std/memory` facades
> for the common `InPlace`, `Allocator`, `HeapAllocator`, and generic `new`/`delete` APIs. The
> experimental collection modules include the concrete
> `soon/collections/hash_map_u64` (a `u64 -> u64` map), the checked generic
> `soon/collections/hash_map` (`HashMap<K, V>`) and `soon/collections/dyn_array`
> (`DynArray<T>`), the canonical positional `soon/result` (`Result<T, E>` with
> `Ok`/`Err`/`isOk`/`isErr`/`unwrap`/`unwrapErr` helpers), `soon/panic`, and the
> alloc/new/math/counter/string/json helpers. Early prototypes are stored in the
> repository under `stdlib/experiment/`, including explicit console streams,
> byte-slice operations, scalar math, and foundational traits and result/error
> contracts. This is an experimental work area, not part of the public `std/`
> library and not a promotion source. `soon/` is experimental and is not part of
> the stable beta surface.

The common C bindings used by those modules live under `c/` rather than importing host headers
directly.
The documented convention uses resource types with `init`/`destroy`, read-only methods with
`view`, and mutating methods with `lend`. `defer` runs `destroy(self: lend Self)` on resource
cleanup. `drop` remains outside the current Zith-- contract.

### 20.1 Namespace Roles

| Namespace | Stability | Use when |
|---|---|---|
| `std` | Stable, backward-compatible | You need a guaranteed API |
| `soon` | Experimental, may change | You're prototyping with a module not yet promoted to `std` |
| `experiment` | Repository-only experiments; not public `std/` API | You're exploring an incomplete contract that is not a promotion candidate |
| `c` | Supported C/runtime surface | You need common low-level or system APIs |

```zith
import std;
import soon;   // use with caution — API may shift
import c;       // supported C/runtime surface
```

The `c` namespace is not a request to parse a host header. It is the stable
low-level surface maintained by the compiler/runtime. Its declarations may map
to libc on a native LLVM target, to VM intrinsics on the no-LLVM backend, or to
host/runtime imports on WASM. The source API stays the same while the selected
backend chooses the concrete implementation.

Use `c/...` for common C-shaped facilities that Zith supports across targets:

```zith
from c/io
from c/stdlib

fn main() {
    puts("hello");
    let memory = malloc(64);
    free(memory);
}
```

Use `import "file.h"` for a target-specific declaration set, a platform API,
or an external C library that is not part of the supported `c` surface. Header
imports remain an interop escape hatch, not the mechanism used to bootstrap the
standard library.

### 20.2 Core Modules

Resource-owning constructors receive an allocator explicitly. The one exception
covers the free convenience functions `print`, `println`, `input`
(`std/io/console`) and `format` (`std/io/format`): each has an allocator-less
overload that injects `HeapAllocator {}` and delegates to the explicit form.
`FormatBuffer`, `InputLine` (the type), `HashMap`, and `DynArray` always take
the allocator. See
[ADR-0067](adr/0067-default-allocator-for-io-convenience-facades.md) and
[allocator-ownership.md](plans/stdlib/allocator-ownership.md).

#### `std/io/console`
```zith
fn println(allocator: dyn Allocator, msg: []char, values: [...]dyn Formatable): IoError;
fn println(msg: []char, values: [...]dyn Formatable): IoError;
fn print(allocator: dyn Allocator, msg: []char, values: [...]dyn Formatable): IoError;
fn print(msg: []char, values: [...]dyn Formatable): IoError;
```

`print`/`println` take a `[...]dyn Formatable` value tail, build the formatted
line through `std/io/format`, and return the plain `IoError` status. `println`
appends the trailing newline. `#` in `msg` marks a value slot; `\x1f` is the
literal-`#` escape.

The standard library implements `Formatable` for `[]char`, `*char`, `bool`,
`i32`, `u32`, `i64`, `u64`, `f32`, and `f64`.

The console, and `format` below, are the only free functions that offer an
allocator-less overload. The overload injects `HeapAllocator {}` and delegates
to the explicit form. Resource-owning constructors keep the allocator
explicit: `FormatBuffer`, `InputLine` (the type), `HashMap`, and `DynArray`
always take an allocator, and there is no ambient allocator. See
[ADR-0067](adr/0067-default-allocator-for-io-convenience-facades.md).

The console module also provides `input()` as the owning line-input
constructor. `InputLine` owns its buffer and exposes `text`, `len`, `good`,
`parse<T>`, and `destroy`. Callers must destroy the line after use.

`ParseInput` is the parsing contract implemented by the primitive numeric and
boolean types shipped with the standard library:

```zith
pub trait ParseInput {
    fn parse(self: view InputLine): ?Self;
}
```

`InputLine.parse<T: ParseInput>` returns `?T` without destroying the line.
Passing `view line` preserves the owner for later use:

```zith
let n = line.parse<i32>();
```

`i32`, `bool`, `f32`, `f64`, and `u32` implement `ParseInput` in the current
stdlib surface. `*char` parsing remains out of scope.

The prompt overload renders a message and a `[...]dyn Formatable` tail before
reading:

```zith
pub struct InputResult {
    line: InputLine,
    status: IoError,
}

pub fn input(allocator: dyn Allocator, msg: []char,
             values: [...]dyn Formatable): InputResult;
```

`InputResult` carries the line and the prompt's `IoError`, mirroring
`FormatResult` in `std/io/format`. If the prompt write fails, `input` returns
the failing status and does not read stdin.

Both `input` forms have an allocator-less overload that injects
`HeapAllocator {}`:

```zith
pub fn input(): InputLine;
pub fn input(msg: []char, values: [...]dyn Formatable): InputResult;
```

Use the default heap for a plain call, and pass an allocator when the caller
owns one:

```zith
// default heap
_ = println("hello");
var line = input();

// explicit allocator
let heap = HeapAllocator {};
_ = println(heap, "hello");
var line = input(heap);
```

`FormatBuffer` and `InputLine` (the type) always take the allocator explicitly,
so `emptyFormatBuffer(heap)` and `line.destroy()` keep the owner visible.

#### `soon/memory` (raw regions and allocators)

`ChunkSource` acquires and releases raw regions. It is not an `Allocator`:
`Arena` and `FreeList` implement `Allocator` over the chunks they receive.
`LinuxChunkSource` provides the native Linux mapping adapter, while
`HeapAllocator` allocates individual blocks through the runtime primitives.
The Linux source rounds requests up to the system page size and returns the
rounded length in its chunk descriptor.
Allocator trait methods use read-only `self` receivers because the current
compiler invalidates a concrete receiver after a trait method call in the same
scope. The `dyn Allocator` free functions are the supported repeatable call
path.

```zith
pub trait ChunkSource {
    fn acquire(self, minimumBytes: u64): Result<MemoryChunk, MemoryError>;
    fn release(self, chunk: MemoryChunk): bool;
}

pub trait Allocator {
    fn alloc(self, size: u64, align: u64): ?raw opaque;
    fn free(self, mem: raw opaque, size: u64, align: u64);
    fn realloc(self, old: raw opaque, old_size: u64, old_align: u64,
               new_size: u64, new_align: u64): ?raw opaque;
    fn expand(self, mem: raw opaque, old_size: u64, align: u64,
              new_size: u64): bool;
}

pub struct HeapAllocator {}

pub fn allocate(self: dyn Allocator, size: u64, align: u64): ?raw opaque;
pub fn deallocate(self: dyn Allocator, mem: raw opaque, size: u64, align: u64);
pub fn reallocate(self: dyn Allocator, old: raw opaque, old_size: u64,
                  old_align: u64, new_size: u64, new_align: u64): ?raw opaque;
pub fn tryExpand(self: dyn Allocator, mem: raw opaque, old_size: u64,
                 align: u64, new_size: u64): bool;
```

`reallocate` resizes one block and may move it. Failure leaves the old block
valid. `tryExpand` attempts to enlarge a block without changing its base.
Neither operation resizes the allocator object or its total backing capacity.
An Arena may acquire another chunk while finding replacement storage for
`reallocate`, but that does not extend the old block in place. Its
`tryExpand` succeeds only for the last allocation in a chunk when contiguous
space remains. `Arena.reset` invalidates allocations and retains its chunks.
`Arena.delete` and `FreeList.delete` return their chunks to the source without
calling `InPlace.clean`. Clean live values before bulk release. Both deletion
functions report whether every chunk was released, so callers can retry after
a source release failure.

The `FreeList` reuses blocks returned by `free`. The Arena does not reclaim
individual blocks through `free`. `new`/`delete` name allocator-instance
lifecycle operations, while `init`/`deinit` apply to ordinary objects and
collections. This convention does not rename the existing generic heap
`new<T>`/`delete<T>` convenience helpers. The larger
`InPlace`/`new`/`delete`/`make`/`release` contract is recorded in
[ADR 0010](adr/0010-allocator-inplace-drop.md), with the raw-region and
collection refinements in
[ADR 0076](adr/0076-stdlib-allocators-chunks-and-collections.md).
`InPlace` lives in `stdlib/soon/memory/in-place.zithm`, `Allocator` in
`stdlib/soon/memory/allocators/allocator.zithm`, and `HeapAllocator` in
`stdlib/soon/memory/allocators/heap.zithm`. `stdlib/soon/memory/new.zithm`
ships real `new<T>`/`delete<T>` bodies. `new<T>` binds its result-only `T` from
the expected result type, so `let p: ?*Box = new(0 as opaque);` needs no
explicit `<...>`; it allocates through the `HeapAllocator` bridge, calls
`(*p).inplace(args)`, and `delete<T>` calls `(*p).clean()` and frees the block.
The `InPlace` trait is checked and covered by a conforming type in
`tests/test-generic-hashmap.cpp`, and the heap pair runs end-to-end in
`test-codegen` (`test_imported_memory_new_delete_runtime`).

#### `std/memory` (facade over the `soon/memory` DAG)

```zith
pub trait InPlace {
    fn inplace(var self, args: opaque): bool;
    fn clean(var self) {}
}

pub fn new<T: InPlace>(args: opaque): ?*T;
pub fn delete<T: InPlace>(ptr: *T);

pub fn make<T: InPlace>(self: dyn Allocator, args: opaque): ?*T;
pub fn release<T: InPlace>(self: dyn Allocator, ptr: *T);
```

The allocator-owned `make<T>`/`release<T>` pair ships as free functions over
`dyn Allocator` (`make(heap, args)` / `release(heap, ptr)`) rather than as
trait default methods, because a trait default body cannot yet dispatch to
another trait method on `self`. `make<T>` reserves the layout for `T`, calls
`(*p).inplace(args)`, and returns `?*T`; `release<T>` calls `(*p).clean()` and
frees the block through the same allocator. `Allocator.make`/`release` remain
const-failing defaults that custom allocators may override. The module is
intentionally not wired into `test-examples`; `examples/inplace-simple.zithm`
continues to demonstrate the local `InPlace` shape.

The layer DAG is kept strict: `in-place` defines `InPlace` only,
`allocators/allocator` depends on `in-place` and owns `Allocator`,
`allocators/heap` implements `HeapAllocator`, and `new` depends on `in-place`
plus `allocators/heap` without naming `make`/`release`. The `std/memory` and
`soon/memory` facades both re-export the same-level contracts, including
`Allocator`, `HeapAllocator`, the raw free-function bridge, and `new`/`delete`,
so callers can use one import root (`from std/memory` or `from soon/memory`).
The re-export keeps the target module's own `soon/...` prefix, so a qualified
name resolves as `soon.memory...` even through the `std/memory` facade.

`export` paths that share a namespace prefix (for example the `soon/memory/...`
roots inside the facade) are deduplicated into one qualified namespace; the
public symbols of every export are injected independently. This keeps a facade
usable even when it re-exports more than one module under the same top-level
segment.

#### `soon/collections/dyn_array` (DynArray)

```zith
pub trait DynamicArray<T> {
    fn init(var self: lend Self, allocator: dyn Allocator, initialCapacity: u64): bool;
    fn len(self: view Self): u64;
    fn isEmpty(self: view Self): bool;
    fn capacity(self: view Self): u64;
    fn push(var self: lend Self, value: T): Result<PushReceipt, PushFailure<T>>;
    fn pushOrGrown(var self: lend Self, value: T,
                   allocator: dyn Allocator): Result<PushReceipt, PushFailure<T>>;
    fn pushOrExtend(var self: lend Self, value: T,
                    allocator: dyn Allocator): Result<PushReceipt, PushFailure<T>>;
    fn get(self: view Self, index: u64): ?view T;
    fn getMut(var self: lend Self, index: u64): ?lend T;
    fn remove(var self: lend Self, index: u64): ?T;
}

pub fn deinit<T: InPlace>(var self: lend DynArray<T>);
```

`DynArray<T>` implements `DynamicArray<T>`, so its operations use receiver
syntax:

```zith
values.init(allocator, 4u64);
values.isEmpty();
values.push(value);
values.get(0u64);
```

The generic `DynArray<T>` stores no allocator. `init` receives an allocator
and explicit initial capacity. The trait exposes receiver methods for length,
emptiness, capacity, insertion, growth, access, and removal. The emptiness
query is named `isEmpty()` and returns true when the logical length is zero;
there is deliberately no `empty()` alias. `push` does not allocate and returns
the value when capacity is full. `pushOrGrown(allocator)` allocates new storage
and moves the live elements. `pushOrExtend(allocator)` requests in-place
growth. `get` returns a read-only view, `getMut` returns mutable access, and
`remove` transfers the removed value. The constrained `deinit<T: InPlace>` free
function cleans live values and clears the logical length without releasing
backing storage. The allocator remains responsible for releasing that storage.
The API is covered by `tests/soon/collections/` and the registered
`test-soon-modules` harness. `examples/dyn-array.zithm` and `test-codegen`
cover imported generic use.

#### `soon/collections/hash_map_u64` (concrete)

The shipped concrete map stores `u64` keys and `u64` values. It uses an
open-addressed linked chain and owns its backing storage with `calloc`/`free`.
Callers must call `destroy` after use.

```zith
import soon/collections/hash_map_u64 as hm;
from soon/memory

let heap = HeapAllocator {};
var map = hm.create(heap);
if not(hm.HashMap.reserve(lend map, 64u64)) { /* allocation failed */ }
_ = hm.HashMap.put(lend map, 1u64, 42u64);
let value = hm.HashMap.get(view map, 1u64); // ?u64
hm.HashMap.destroy(lend map);
```

#### `soon/collections/hash-map` (checked generic)

`HashMap<K, V>` uses open addressing with linear probing and tombstones. Keys
implement both `Hashable` and `Eq`. The collection stores no allocator:
`init` receives the allocator and explicit initial capacity, including zero.
`put` never grows and returns a `Result`; `putOrGrow(allocator)` is the
explicit growth path, starting at eight slots from zero and otherwise doubling
capacity with overflow checks. Growth rehashes live entries into newly
allocated storage before releasing the old table.

`get` returns a read-only view and `getMut` a mutable reference. `remove`
transfers the key and value without cleaning them; `removeAndClean` explicitly
cleans both. `deinit` cleans live keys and values and resets logical state
without releasing the backing table. The allocator remains responsible for
storage lifetime and release. Imported generic instances are covered by
`tests/test-generic-hashmap.cpp` and `test-codegen`; `examples/hash-map.zithm`
exercises explicit capacity and growth. See [ADR 0020](adr/0020-imported-generic-instantiation.md)
for imported generic instantiation and [ADR 0075](adr/0075-soon-containers-and-utf8-string.md)
for the proposed collection contract.

#### `soon/result`

The canonical error-handling foundation is a single positional generic union
plus generic helpers:

```zith
pub union Result<T, E> { T, E }

pub fn Ok<T, E>(value: T): Result<T, E>;
pub fn Err<T, E>(value: E): Result<T, E>;
pub fn isOk<T, E>(r: Result<T, E>): bool;
pub fn isErr<T, E>(r: Result<T, E>): bool;
pub fn unwrap<T, E>(r: Result<T, E>): T;
pub fn unwrapErr<T, E>(r: Result<T, E>): E;
```

The union must be `pub` for cross-module consumers; a non-public union fails
the importing module with `E2001`. Result-only parameters bind from the
expected result type, so `let r: Result<u32, u32> = Ok(7);` and
`return Ok(value);` need no explicit `<...>`. `unwrap`/`unwrapErr` perform no
tag check, so the caller must establish `isOk`/`isErr` first. The module is
type-checked by `test-stdlib-modules` and exercised end-to-end by `test-codegen`
(`test_imported_result_runtime`).

#### `soon/panic`

`panic(message)` reports a fatal message and does not recover. It writes
`message` and a trailing newline, then terminates through the runtime panic
code `R10004` (`@assert(false)` outside a test). It is the standard-library
counterpart to the `@assert`/`@check` intrinsics and the building block for
unwrapping the wrong `Result` case. There is no catch and no cleanup, so it is
only for unrecoverable states.

The message is written one byte at a time through `putchar`, so the same path
works on native and VM v2. The native runtime panic helper flushes the C
streams before trapping, so the message survives even when the program's
output is a pipe. The module is type-checked by `test-stdlib-modules` and
exercised end-to-end by `test-codegen` (`test_imported_panic_runtime`).

#### `c/fs` and `c/posix`

Raw file access ships under `c/` now, not `std/fs`. `c/fs` is the portable C
stdio surface (`FILE`, `fopen`, `fclose`, `fread`, `fwrite`, `fseek`, `ftell`,
`fflush`, `feof`, `ferror`, `remove`, `rename`, and the `SEEK_*` constants).
`c/posix` is the Linux POSIX file and memory-mapping surface (`open`, `close`,
`read`, `write`, `lseek`, `stat`, `fstat`, `access`, `unlink`, `mmap`,
`munmap`, and the `O_*`, `PROT_*`, `MAP_*`, and access-mode constants); it
ships as the `.<os>` platform variant `c/posix.linux.zithm`, so the import
resolves only on Linux.

```zith
from c/fs
from c/posix
```

These are raw bindings, not a safe wrapper. A `?*FILE` from `fopen` is null on
failure and must be closed on every path with `defer fclose(stream);`.
The safe `std/fs` wrapper (an owning `File` with `init`/`destroy` and a named
error enum) remains deferred behind the allocator-ownership, `DynArray`/
`Result`/`panic`, and mutable `lend`/`dyn` receiver work. See
[ADR-0046](adr/0046-c-file-surface-and-deferred-safe-std-fs.md).

### 20.3 Common Traits

| Trait | What it enables |
|---|---|
| `Copy` | Bitwise copy — primitives and components get this by default |
| `Clone` | `fn clone(self): Self!` |
| `Lent` | Can appear as a `lend` parameter |
| `Share` | Safe to share across threads |

---

*[Zith Language Specification](Zith-spec.md) — Draft v0.9*
