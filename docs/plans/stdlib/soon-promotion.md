# Standard Library `soon`-First Promotion

Status: drawing

Experimental modules intended for possible public use start under `soon/` and
move to `std/` only after they clear a stability gate. The repository documents
`soon` as experimental in `docs/20-standard-library.md` and `CONTEXT.md`, but it
has no written rule for the gate itself. The repository-only `stdlib/experiment/`
prototypes are not public `std/` modules and are never candidates for this
promotion path. Without this boundary, a provisional API can be treated as
stable by accident.

This drawing fixes the promotion policy and inventories the current `soon/`
surface. It is the framing plan for the per-module drawings that follow. The
legacy `soon/X` to `std/X` import redirect is implemented and tested; this does
not promote or move any current module.

Size: system, the standard-library delivery surface.

## Current `soon/` Surface

| Module | Path | State | Domain |
|---|---|---|---|
| string | `stdlib/soon/string.zithm` | implemented, type-checked, promises signed (`ABI-STRING-01..10`, ADR-0068) and conformed (18/18 native and VM v2; harness `test-soon-modules` 31/31) | owning byte string |
| json | `stdlib/soon/json.zithm` | stub | parse, stringify, isValid |
| result/fallback | `stdlib/soon/result/fallback.zithm` | implemented, native-tested, VM v2 and promise tests pending | `Result` fallback access |
| math/scalar | `stdlib/soon/math/scalar.zithm` | implemented, native-tested, VM v2 and promise tests pending | integer bounds and angle conversion |
| algorithms/slice | `stdlib/soon/algorithms/slice.zithm` | implemented, native-tested, VM v2 and promise tests pending | `i32` slice search and counting |

`test-stdlib-modules` type-checks every `stdlib/**.zithm` in isolation.
The `string` module has signed promises (`ABI-STRING-01..10`, ADR-0068) and a
conforming corpus (`tests/soon/string/`, 18/18 on native and VM v2). The Result,
math, and slice helpers have native runtime coverage, but they are not ready for
promotion until they also meet the full gate.

This table is the promotion-candidate subset, not the full `soon/` tree: it
lists the modules whose promotion is being drawn. The complete `soon/` surface
(every `stdlib/soon/**.zithm`, including the memory DAG, collections, counter,
math, alloc/new, `soon/fs/fs`, and `soon/json`) is inventoried in
`docs/beta-module-list.md`, which is the beta-surface authority.

The stable `std/` surface is not in scope here. The allocator-ownership and
collections drawings under `docs/plans/stdlib/` cover the `std/` side.

## Promotion Gate

A module is eligible to move from `soon/` to `std/` when all of the following
hold:

1. The module has no open decisions in its drawing.
2. Every public symbol has a contract test that carries a promise id.
3. The module compiles and runs on the native and VM v2 backends.
4. The module has not changed its public surface for the agreed stabilization
   window.

The exact window is an open decision below. "Ten percent stable" is the working
intuition, not a number this drawing fixes.

## Legacy imports after promotion

Promotion moves a module from `soon/X` to `std/X` and does not keep a public
copy of the module under `soon/`. A program that still writes `import soon/X`
keeps compiling: during import resolution the compiler redirects the legacy
`soon/X` path to the promoted `std/X` module. New code imports `std/X`. The
redirect is an import-time alias only: it adds no runtime shim, no second
module instance, and no forwarding file under `soon/`. When both `soon/X` and
`std/X` resolve (a stale copy of the module is still present), `std/X` wins, so
promotion never lets the legacy path shadow the stable module.

This mirrors the platform-variant resolution in
[Zith-- § Imports Platform-Specific](../../Zith--.md#imports-platform-specific): the
resolver selects one file per import and the resolved path is what the artifact
and the cache record.

Reversal: promotion keeps a public forwarding module under `soon/X` (an
explicit `export std/X` file) and the compiler gains no special case; or the
compiler rejects a legacy `soon/X` import after promotion with a migration
diagnostic instead of redirecting it.

## Acceptance

The redirect is proven by compiling source that is not edited:

1. A fixture that imports `soon/X` and exercises its public surface compiles
   and runs unchanged on native and VM v2 after `X` is promoted to `std/X`. The
   fixture bytes are identical before and after promotion.
2. The legacy-import fixture carries the same promise ids as the `std/X`
   contract tests, so the redirect is checked for behavior, not only for
   compilation.
3. A program that mixes `import soon/X` and `import std/X` resolves both to the
   single promoted module: one module instance in the artifact, no
   duplicate-symbol error.
4. With both `soon/X` and `std/X` present, resolution selects `std/X`; a test
   asserts the resolved path, so a stale `soon/` copy cannot win.
5. A control case: an import of a `soon/Y` that was not promoted still resolves
   to `soon/Y` and is not redirected.

## Non-goals

- Does not move any existing module; the resolver redirects only when a matching
  `std/X` is resolvable.
- Does not define the stable `std` ABI or its layout obligations.
- Does not add `soon/` to the default include path.

## Open decisions

- What is the measurable stabilization window, and is it time-based or
  change-based?
- Where does the gate live: an ADR, `20-standard-library.md`, or one plan per
  module?
- Does `soon/` expose a single facade module, or only per-module imports?
- Which module is promoted first, and what is the reference example of a full
  draw to conform cycle?
