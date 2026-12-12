# `soon/environment` Process Environment Access

Status: drawing

This drawing proposes a `soon/environment` module for read-only access to the
current process context: environment variables and the program's command-line
arguments. The intended entry point is `main()` with no argument parameters;
programs query arguments through this module instead. This drawing does not
change compiler behavior or add process-launch APIs.

Environment-variable lookup copies a value into storage owned by the caller,
so it does not return libc's borrowed `getenv` pointer. The process name and all
user arguments are exposed as borrowed views; the full argument list is one
`view [][]char`, a view of byte-slice views. `main` remains parameterless, and
the designated entry point must reject declared parameters. The module does not
grow or reallocate a caller's container implicitly.

Size: module, read-only process-context access.

## Motivation

Programs need a small portable way to read configuration supplied by the
process launcher, including environment variables and command-line arguments.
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
- The exact host bindings and runtime support for environment lookup have not
  been verified for every backend and supported target. In particular, a
  native C binding alone would not establish VM v2 or WASM behavior.

## Proposed Surface

Names and exact error syntax are provisional. `main` remains parameterless;
the process name and all user arguments are obtained through the module:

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

`programName()` exposes the process-provided name (`argv[0]` on C-style native
hosts), not a promise of a canonical executable path. `arguments()` excludes
that name. Its first element is the first user-supplied argument. The returned
outer view and each inner `view []char` alias immutable process-lifetime data;
they do not transfer ownership and callers must not mutate or free through them.
The outer view contains one descriptor per user argument and is returned as a
single borrow, not a growable container.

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

## Proposed Program-Name And Argument Semantics

- `programName()` returns the process-provided program name, corresponding to
  `argv[0]` on C-style native hosts. It does not promise a canonical path or
  that the value identifies the executable file.
- `arguments()` excludes the program name. Element zero is the first argument
  supplied by the launcher.
- The outer `view [][]char` and every inner `view []char` alias process-lifetime
  storage. They are read-only borrows; callers must not mutate or free through
  them.
- The API exposes bytes, not decoded text. It does not promise UTF-8 validity
  or a platform-independent encoding; Windows wide-character arguments and WASM
  host encoding need explicit backend decisions before conformance.
- The views are immutable after startup. If an ABI cannot directly expose the
  host argument representation as `view [][]char`, the runtime may create one
  fixed descriptor table at startup, but must not grow or reallocate it later.
- A backend without program-name or argument support returns a documented
  unsupported error rather than fabricating an empty list.

## `main` Entry-Point Rule

The language's general function call rules may allow a function named `main` to
have parameters, but the designated program entry point is invoked by runtime
code with a fixed ABI. Depending on backend and launch path, accepting a
parameterized entry may leave the runtime without valid argument values. The
program entry contract therefore forbids parameters on the designated `main`;
command-line data is obtained through `soon/environment` instead.

This is a compile-time contract, not a runtime convention. The compiler must
reject a designated entry `main` with one or more parameters and point the
diagnostic at the parameter list, with a correction to remove the parameters
and use `environment.programName()` or `environment.arguments()`. It must not
silently zero-initialize parameters, pass arbitrary host pointers, or defer the
failure to a backend trap.

The rule applies only to the actual top-level program entry selected for a
build/run, not to unrelated functions named `main` in non-entry modules. The
exact entry-selection boundary must match the compiler's existing module entry
rules.

## Proposed Environment-Variable Semantics

- `name` is a non-empty, NUL-terminated C string. An empty name and names
  containing `=` are invalid input; the exact error representation remains
  open.
- Environment names and values are byte strings, not UTF-8 text. NUL cannot
  occur inside a name or value because the host process-environment interfaces
  use NUL-terminated strings.
- Lookup distinguishes absence from operational failure: absence returns a
  successful `null`; host/runtime failure returns an error.
- A successful lookup copies the value before returning. The result remains
  valid after later lookups and is independent of the host's borrowed pointer.
- Environment lookup is read-only in its first cut. It does not alter
  process-global state, so it avoids introducing invalidation or thread-race
  rules for values returned by earlier calls.
- Command-line argument views are borrowed from process-lifetime runtime state;
  they do not allocate or mutate it.
- The API makes no promise that all targets provide an environment or command
  line. A target without a supported host operation must return a documented
  unsupported error, not silently return absence or an empty argument list.

## Ownership And Allocator Rule

The caller chooses the allocator for each owning environment-variable result.
The module must not select an ambient allocator, keep a hidden value buffer, or
reallocate a result behind the caller's back. The returned owner is the existing
`soon/string` value; consumers that only need to inspect bytes use its `get()`
view rather than receiving another owning wrapper. Program-name and argument
views are borrowed process-lifetime data; any fixed descriptor table needed to
expose `view [][]char` is a runtime representation detail, created once and
never grown or reallocated.

A failed allocation must not leak partial storage. If the host interface does
not provide a stable value during the copy, the runtime binding must define how
it obtains a consistent snapshot or report a failure; it must not return a
potentially dangling borrowed pointer as if it were an owned result.

## Backend And Binding Boundary

The high-level `soon/environment` module should express the same result shape
on every supported backend. The low-level binding location is not decided here.
Possible approaches include a small raw `c/` declaration where the ABI is
portable, or a runtime host operation for targets where a libc environment is
not available. Native, VM v2, and WASM support must be stated separately and
verified; a declaration that type-checks is not runtime evidence.

No platform-specific behavior should be guessed. Before signing the contract,
verify name matching, missing-variable behavior, allocation/copy safety, and the
host failure signal on each target that is intended to support this module.

## Non-goals

- Does not set, overwrite, or remove environment variables or command-line
  arguments.
- Does not enumerate the process environment or return an environment map.
- Does not launch processes or pass environment/argument overrides to child
  processes.
- Does not pass `argc`/`argv` as parameters to `main`.
- Does not promise UTF-8 validation, normalization, or case-folding.
- Does not add an implicit/default allocator or a growing container API.
- Does not change compiler syntax, process semantics, or the stable `std/` API.
- Does not promise availability on a backend or operating system without a
  verified host implementation.

## Contract-Test Direction

After the drawing is accepted, the conformance corpus should cover at least:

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
   signed byte/slice contract; views are read-only and have the specified
   lifetime.
10. `main()` with no parameters remains accepted. The designated entry `main`
    with one or more parameters is rejected during checking/compilation with a
    diagnostic at the parameter list on every applicable backend path.
11. A non-entry function named `main` in another module is not rejected solely
    because it has parameters.
12. Each supported backend has the same observable result for the same fixture;
    unsupported process-context facilities return the specified unsupported
    error, not fabricated empty values.

The test harness must set up and clean up any fixture state without relying on
ambient variables that may already exist on the test machine. If the first cut
stays read-only at the public API, fixture setup belongs to the harness/runtime,
not to a public `set` function added just for tests.

## Open Decisions

- Can the runtime expose its native argument storage directly as `view [][]char`
  on each supported backend, or is a fixed descriptor table required? Confirm
  the table's lifetime, initialization point, and allocation strategy without
  introducing later growth or reallocation.
- What byte encoding and lifetime can each supported backend guarantee for
  program-name and argument views, particularly Windows and WASM?
- Should `programName()` return exact host `argv[0]` bytes, or another
  platform-defined name? It must not imply a canonical executable path unless
  that is independently guaranteed.
- Is the first public environment-variable surface strictly read-only `get`, or
  should it include `set`/`unset`? Recommendation: keep mutation out of the
  first cut.
- Is `Result<?string, EnvironmentError>` the accepted `get` return shape?
- Which name-validation rules and host error details are part of the contract?
- Which exact backends and operating systems support these operations, and what
  runtime operation implements them on VM v2 and WASM?
- Which low-level boundary owns the host call: raw `c/` bindings, a runtime
  intrinsic, or both by target?
- What exact compiler test seam identifies the designated entry `main`, rejects
  parameters consistently, and distinguishes unrelated functions named `main`?
- How will contract tests provide isolated environment variables and argument
  fixtures without exposing public mutation APIs solely for tests?
