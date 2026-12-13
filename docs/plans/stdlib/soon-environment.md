# `soon/environment` Process Environment Access

Status: drawing

This drawing proposes a `soon/environment` module for read-only access to the
current process context: environment variables and the program's command-line
arguments. Programs query arguments through this module instead of receiving
them as `main` parameters. A separate compiler change that rejects parameters
on the designated entry point is a prerequisite, but is not part of this
drawing. This drawing does not add process-launch APIs.

Environment-variable lookup copies a value into storage owned by the caller,
so it does not return libc's borrowed `getenv` pointer. The process name and all
user arguments are exposed as borrowed views; the full argument list is one
`view [][]char`, a view of byte-slice views. The designated entry point remains
parameterless. The module does not grow or reallocate a caller's container
implicitly.

Size: module, read-only process-context access.

## Motivation

Programs need a small standard-library surface to read configuration supplied
by the process launcher, including environment variables and command-line
arguments.
Today the standard library has no such process-context surface. Direct C calls
would expose platform-specific declarations and unclear pointer lifetime to
every caller.

The first cut deliberately covers read-only access. Setting or removing
variables, enumerating the whole environment, and launching child processes are
separate operations with additional mutation, ownership, and platform concerns.

## Current Facts

- The compiler's own CLI receives `argc`/`argv` in
  `src/cli/zithc-main.cpp`; those are compiler command-line options, not program
  arguments passed to a compiled Zith-- `main`.
- The language documentation's entry-point examples use `fn main()` (or a return
  type). The HIR interpreter builds an empty argument list for `runMain()` and
  invokes `main` with it; no process arguments are wired into user code today.
  This drawing proposes no `main(argc, argv)` signature.
- `stdlib/c/stdlib.zithm` exposes allocation functions but no environment
  functions. No shipped `c/` or `std/` module declares `getenv`, `setenv`, or
  `unsetenv`.
- `stdlib/soon/string.zithm` is an owning byte string. Its `init` function
  accepts a C string and an explicit allocator, and `get()` returns an aliasing
  `view []char` over the owned bytes.
- `docs/plans/stdlib/allocator-ownership.md` keeps allocators explicit for
  memory-owning values and excludes containers from implicit default-allocator
  overloads.
- The `soon/` tree is experimental and not on the default include path. New
  modules remain there until they meet the promotion gate in
  `soon-promotion.md`.
- The initial implementation target is native POSIX. VM v2, WASM, Windows, and
  other targets remain unsupported until their host contracts are specified.
- The compiler does not currently pass process arguments to a Zith-- program's
  `main`. Native argument access therefore needs a runtime entry bridge in
  addition to a standard-library binding for environment lookup.

## Proposed Surface

The signatures below are conceptual. The error type's exact declaration is
still open. The process name and all user arguments are obtained through the
module:

```zith
import soon/environment as environment
import soon/memory/allocators/heap as heap
from soon/result

fn main() {
    let allocator = heap.HeapAllocator {};
    let mode = environment.get(allocator, "APP_MODE");

    let nameResult = environment.programName();
    let argsResult = environment.arguments();
    if (isOk(argsResult)) {
        let args = unwrap(argsResult); // view [][]char; check length before indexing
    }

    // Missing APP_MODE is not an error. A present value is owned by the caller.
}
```

Conceptual signatures:

```zith
pub fn programName(): Result<view []char, EnvironmentError>;
pub fn arguments(): Result<view [][]char, EnvironmentError>;
```

`programName()` exposes the process-provided name (`argv[0]` on the initial
native POSIX target), not a promise of a canonical executable path.
`arguments()` excludes that name. Its first element is the first user-supplied
argument. The returned outer view and each inner `view []char` are read-only
borrows of process-lifetime data. They do not transfer ownership, and callers
must not mutate or free through them. The outer view contains one descriptor
per user argument and is returned as a single borrow, not a growable container.

Conceptual signature for environment-variable lookup:

```zith
pub fn get(allocator: dyn Allocator, name: *char): Result<?string, EnvironmentError>;
```

`string` refers to the owning type from `soon/string`. `null` means the variable
is absent. A non-null value owns a copy allocated through the supplied
allocator and must be destroyed by the caller. `value.get()` exposes its bytes
as `view []char`; callers do not receive a view into process-global environment
storage. The allocator identity used for the copy is retained by the owning
string, and `destroy()` releases it.

The lookup operation does not resize or retain the caller's allocator's
containers. It creates exactly one owned value when a variable exists, or no
value when it does not. Any growth of a larger data structure that the caller
chooses to use remains an explicit caller operation with an allocator.

## Program-Name And Argument Semantics

- `programName()` returns the process-provided program name, corresponding to
  `argv[0]` on the initial native POSIX target. It does not promise a canonical
  path or that the value identifies the executable file.
- `arguments()` excludes the program name. Element zero is the first argument
  supplied by the launcher.
- The outer `view [][]char` and every inner `view []char` alias process-lifetime
  storage. They are read-only borrows; callers must not mutate or free through
  them.
- The native POSIX API exposes bytes, not decoded text. It does not validate
  UTF-8 or promise a platform-independent encoding.
- If `argc` is zero, `programName()` returns an error because no `argv[0]`
  exists. If `argv[0]` exists but contains zero bytes, `programName()` returns
  an empty view. `arguments()` returns an empty view when there are no user
  arguments.
- The runtime receives `argc` and `argv` before invoking the program entry. It
  creates the `view []char` descriptor table once, with space for exactly the
  user arguments, and retains it until process exit. The table is never grown
  or reallocated. Initialization failure is reported by `arguments()`.
- The runtime owns the descriptor table for process lifetime. The argument
  bytes remain borrowed from host storage and are read-only through this API.
  The library adds no mutable global state for argument access.

## Separate Compiler Prerequisite

The designated program entry must have no parameters so the runtime can invoke
it through its fixed entry ABI. A separate compiler change must reject
parameters on the selected entry and must not reject unrelated functions named
`main`. That compiler change owns the diagnostic details, entry-selection
boundary, and compiler tests. This library drawing depends on that prerequisite
but does not define or implement it.

## Proposed Environment-Variable Semantics

- `name` is a valid, non-null, NUL-terminated C string passed as `*char`. An
  empty name and names containing `=` are invalid input.
- Environment names and values are byte strings, not UTF-8 text. NUL cannot
  occur inside a name or value because the host process-environment interfaces
  use NUL-terminated strings.
- Lookup distinguishes absence from failure: absence returns successful
  `null`; invalid input, allocation failure, or a reported host/runtime failure
  returns an error.
- A successful lookup copies the value before returning. The result remains
  valid after later lookups and is independent of the host's borrowed pointer.
- Environment lookup is read-only. It does not alter process-global state or
  add library-owned mutable global state.
- The caller supplies the allocator for a present value. The module returns
  the existing owning `soon/string` type and does not choose an ambient
  allocator or grow a caller-owned container.
- The native POSIX implementation calls `getenv` through a private `c/`
  declaration. `getenv` does not report an OS error code, so this operation
  leaves the optional host-code field empty and must not infer a code from
  `errno`.
- The caller must prevent host code from mutating the process environment while
  `get` reads and copies a value. The operation provides no snapshot guarantee
  during concurrent mutation, and the caller owns synchronization.
- Command-line argument views are borrowed from process-lifetime runtime state;
  they do not allocate or mutate it.
- Native POSIX is the initial implementation target. On other targets, the API
  remains callable and returns an unsupported error. It must not report a
  fabricated successful absence or empty argument list.

## Ownership And Allocator Rule

The caller chooses the allocator for each owning environment-variable result.
The module must not select an ambient allocator, keep a hidden value buffer, or
reallocate a result behind the caller's back. The returned owner is the existing
`soon/string` value. Consumers that only need to inspect bytes use its `get()`
view rather than receiving another owning wrapper. Program-name and argument
views are borrowed process-lifetime data. The runtime creates the fixed
descriptor table before calling the designated entry, with exactly one
descriptor per user argument, and never grows or reallocates it.

A failed allocation must not leak partial storage. While the caller's
synchronization precondition holds, the runtime binding must copy the host
value before returning. It must report failure rather than return a borrowed
pointer as if it were an owned result if it cannot copy the value safely.

## Future Concurrency Direction

This drawing does not define thread ownership, resource acquisition, or
acquire/release operations. The future thread and I/O design is expected to
treat resources such as `Environment` and `Io` as objects: a thread acquires
the right to use a resource, works with it, then releases it for another
thread. The design should prefer such explicit exclusive resource objects over
new mutable library globals. This direction may require a later change to
`Console`; that interface is not changed here.

This future direction does not create a compiler-enforced exclusivity
guarantee in Zith--. It also does not remove the host process environment as
external process state. Zith-- aims to reduce globals, not prohibit them. Full
Zith may provide exclusivity management for globals as a convenience.

## Backend And Binding Boundary

`soon/environment` uses a private native POSIX `c/` declaration for `getenv`.
Argument access uses a native runtime entry bridge that receives `argc` and
`argv`, builds the descriptor table before the designated entry is called, and
keeps the table alive until process exit. This bridge does not change the
source-level `main` signature.

VM v2, WASM, Windows, and other targets are outside the initial support set.
The API remains callable on these targets and returns an unsupported error.
Their host contracts must be specified and verified before support is claimed.

## Non-goals

- Does not set, overwrite, or remove environment variables or command-line
  arguments.
- Does not enumerate the process environment or return an environment map.
- Does not launch processes or pass environment/argument overrides to child
  processes.
- Does not pass `argc`/`argv` as parameters to `main`.
- Does not promise UTF-8 validation, normalization, or case-folding.
- Does not add an implicit/default allocator or a growing container API.
- Does not implement the separate compiler change for rejecting parameters on
  the designated entry `main`.
- Does not add mutable environment-variable operations or library-owned
  mutable global state.
- Does not change process-launch APIs or the stable `std/` API.

## Contract-Test Protocol

Every `soon/environment` contract test follows the same native process-launch
path. The language fixtures live under the `soon/environment/` directory of
the existing `tests/soon/` corpus. The existing `test-soon-modules` harness
stages the corpus in a fresh system-temporary directory, compiles the relevant
fixture as a native POSIX program, and launches the resulting executable as a
child process. It does not use the VM to claim native process-context
conformance.

The harness starts each fixture with an explicit argument vector, including a
fixed `argv[0]`, and a child environment prepared for that case. It uses a
process-launch API rather than shell interpolation so argument bytes and
environment values are passed exactly as specified. Environment fixtures use
dedicated names, set required values in the child, and explicitly omit names
that are meant to be absent. They do not read ambient machine configuration or
mutate the test harness process environment. Each case checks observable
program results, such as its reported bytes and exit status, rather than
runtime tables or binding details. Scratch files and generated artifacts stay
under the temporary directory.

The corpus covers at least:

1. A present variable returns an owned copy with the exact byte contents.
2. An absent variable returns successful `null`, not an error.
3. Invalid names are rejected according to the signed rule.
4. Allocation failure reports an error and leaves no allocation behind.
5. Destroying a returned value frees its allocation through the supplied
   allocator exactly once.
6. The returned copy stays valid independently of the host lookup buffer.
7. `programName()` returns the host-provided name bytes and documents that
   these are not guaranteed to be a canonical path.
8. `arguments()` excludes the program name and returns the user-supplied
   arguments, in order, as `view [][]char`.
9. Empty arguments, non-ASCII bytes, and out-of-range slice behavior follow the
   byte-view contract. Views are read-only and have the specified lifetime.
10. An absent `argv[0]` returns an error, a present empty `argv[0]` returns an
    empty view, and an empty user-argument list returns an empty outer view.
11. Repeated calls preserve the ordered argument contents, and previously
    returned views remain readable for the documented process lifetime.
12. The native child receives the exact fixed `argv[0]` and user arguments,
    including order and empty arguments, and the API excludes `argv[0]`.
13. Unsupported targets report the unsupported error rather than successful
    absence or empty arguments.

The harness owns fixture setup and child-process launch. Tests must not add
public mutation APIs, inspect implementation details, or rely on ambient
machine state. Compiler tests for the parameterless-entry prerequisite belong
to the separate compiler change.

## Deferred Implementation Details

`EnvironmentError` must distinguish invalid names, allocation failure,
unavailable `argv[0]`, unsupported targets, and host failures. It includes an
optional host-code field that preserves a supplied host value without
normalization. The current POSIX `getenv` operation leaves this field empty.
The concrete Zith-- declaration, error-kind names, and host-code integer
representation are deferred until implementation.

This drawing has no remaining design decisions.
