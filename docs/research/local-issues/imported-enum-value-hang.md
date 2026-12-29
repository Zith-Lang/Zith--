# Imported Enum Value Hangs Codegen When Its Type Is Not Annotated

Status: needs-triage

## Problem Statement

Reading an enum variant through an imported module and binding it to a local
without a type annotation makes the compiler spin forever. `zithc check`
succeeds and `zithc build --emit-ir`/`build`/`run` never return: the process
stays in state `R` at ~99% CPU (a spin, not a wait or a deadlock) until killed.
Annotating the binding, discarding the value, or resolving the variant from an
enum declared in the current module all avoid it. This is a confirmed
compiler defect (a non-terminating compile), not a contract question.

## Evidence

Reproducer:
[`docs/research/reproducers/imported-enum-value-hang`](../reproducers/imported-enum-value-hang).
`lib.zithm` declares `pub enum Color { Red = 0, Green = 1 }`; the probes below
run against it. Command form:

```sh
timeout 10 ./build/zithc build --emit-ir <probe>.zithm; echo "exit=$?"   # 124 = hang
```

| Probe | Source | Result |
| --- | --- | --- |
| `e_let.zithm` | `let c = lib.Color.Red;` | **hang (124)**, spins at ~99% CPU |
| `e_annot.zithm` | `let c: lib.Color = lib.Color.Red;` | exit 0 |
| `e_discard.zithm` | `_ = lib.Color.Red;` | exit 0 |

Supporting sweeps:

- The hang is in HIR lowering / codegen, after sema: `zithc check e_let.zithm`
  exits 0 (`[ok] check passed`); `build`, `build --emit-ir`, and `run` all hang.
- It needs the *unannotated* binding of an imported enum value. `var c = …`
  hangs too; `let c: lib.Color = …` passes; `_ = …` passes; using the variant
  inside a comparison (`let c = lib.Color.Red; if (c == lib.Color.Red) …`)
  hangs; a `let a = lib.Color.Red;` followed by an annotated second binding
  hangs.
- It requires the enum to come from **another module**. A `Color` declared in
  the same module as `main` does not hang (`let c = Color.Red;` exits 0), and
  referencing the imported enum only as a type (`fn f(c: lib.Color)`) exits 0.
- An explicit underlying type does not help: `pub enum Color: i32 { … }` with
  `let c = libi.Color.Red;` still hangs.
- Pre-existing: the main checkout binary
  (`/home/diogo/Zith--/build/zithc`, revision `16557267`) hangs on the same
  probe.

## Cause

The lowering arm for an enum variant constant,
`src/sema/hir-lower-expr-agg.cpp:146-150`, calls
`lowerType(semaTypeOfExpr(expr.operands[0]))` and builds a
`hir::HirEnumValue` with that type. When the operand is an imported enum that
is not annotated at the binding, the type path does not terminate; the process
spins in the type-resolution / HIR-lowering path rather than failing. The exact
recursion is not yet pinned — no debugger was available in this environment
(`ptrace_scope` is 1 and gdb cannot attach) — but the trigger is narrow and
reproducible, and the spin is confined to codegen (sema completes).

## Impact

- A valid-looking program (read an imported enum's variant into a local) does
  not compile: the compiler hangs instead of emitting code or a diagnostic.
- The **stdlib itself** uses this exact pattern, so it is directly exposed:
  `stdlib/std/io/console.zithm` reads `IoError.Ok` (a variant of the
  `IoError` enum imported from `std/io/format`) into unannotated locals and
  comparisons, e.g. `var status = IoError.Ok;` and `if (status == IoError.Ok)`.
  `stdlib/experiment/io/console-stream.zithm` does the same. Both modules
  currently `check` clean, so the defect is latent in the stdlib until any
  program actually builds through those paths.

## Out Of Scope

- Choosing a diagnostic. The minimum correct behavior is to terminate; whether
  an ambiguous imported enum type should be an error is a separate contract
  question, related to the resolution rule in
  [`homonym-type-identity.md`](homonym-type-identity.md).

## Further Notes

- The regression test must run the CLI under a timeout and assert it
  terminates, because the failure mode is a hang: a plain in-process unit test
  would hang the suite instead of failing it. The CLI subprocess helper in
  `tests/test-cli-commands.cpp` is the prior art.
- No production change is made here; this dossier records the defect and its
  minimal reproducer.
