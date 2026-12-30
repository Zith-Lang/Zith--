# Explicit `lend` On A `dyn Trait` Argument Is Accepted And Silently Drops The Mutation

Status: needs-triage

## Problem Statement

A free function with a `dyn Trait` parameter mutates the caller's value through
its receiver when the argument is passed **bare** (`cool(b)`), but the mutation
is **lost** when the same argument is passed with an explicit **`lend`**
annotation (`cool(lend b)`). `zithc check` accepts both forms with no
diagnostic, so the two spellings look equivalent and are not.

The parameter type is `dyn Trait`, whose ABI is a fat pointer that already holds
the address of the caller's place. It is therefore **not** a `lend`/`view`
borrow parameter: `isBorrowParamType` (`src/sema/sema-type.cpp:341`) only
recognizes a pointer whose pointee is `*lend T` / `*view T`, and a `dyn Trait`
parameter is neither. The explicit `lend b` annotation is still parsed into an
`OwnershipCoerce` node (`src/frontend/frontend-expr.cpp:29`) and lowered as a
borrow, which materializes a copy instead of the caller's place. The callee then
mutates the copy and the caller never observes it.

This is a confirmed defect, not a contract question: the language surface must
not accept an annotation whose only effect is to discard the mutation. The owner
rule is that `lend x` where the parameter is an immutable `dyn Trait` must be an
**error or a warning**, never a silent no-op.

## Evidence

Reproducer: [`docs/research/reproducers/lend-to-dyn-loses-mutability`](../reproducers/lend-to-dyn-loses-mutability).
`Sink` is a trait with `fn write(self: lend Self, b: []char): i32`; `Buf`
implements it by incrementing `self.n`. `main` builds `Buf { n: 0 }`, calls the
function once, and returns `b.n`, so exit `1` means the mutation reached the
caller and exit `0` means it was lost. Commands run with `build/zithc`
(`--no-cache`):

| Probe | Parameter | Call | `check` | `run` exit | Mutation |
| --- | --- | --- | --- | --- | --- |
| `a_lend.zithm` | `s: dyn Sink` | `cool(lend b)` | ok | **0** | **lost** |
| `b_bare.zithm` | `s: dyn Sink` | `cool(b)` | ok | 1 | kept |
| `c_view_lend.zithm` | `s: view dyn Sink` | `cool(lend b)` | `E4005` mismatch | — | — |
| `d_view_view.zithm` | `s: view dyn Sink` | `cool(view b)` | ok | — | — |

Supporting sweeps:

- The `view dyn Sink` parameter is a real borrow parameter: it requires the
  annotation (`cool(b)` reports `E4005 ... needs an explicit 'view' annotation`)
  and rejects the wrong one (`cool(lend b)` reports `E4005 ... parameter expects
  'view', call site wrote 'lend'`). The `dyn Sink` parameter is not: `cool(b)`
  and `cool(lend b)` both pass, and only the annotated form loses the mutation.
- `var d: dyn Sink = lend b;` fails `E2001 unknown identifier 'lend'`, so the
  annotation is only meaningful in call-argument position, where it is currently
  accepted and wrong.
- A parameter spelled `lend dyn Sink` with a method call fails
  `E3001 field access on non-struct type having type '*dyn Sink'` (plus `E2007`).
  That is a separate, already recorded surface question: section 14.3 of
  `docs/14-polymorphism.md` lists `lend dyn Trait` as a spelling while
  `docs/impl-status.md:102` records only plain `dyn Trait`/`dyn Interface`
  methods as Working. See
  [open-contract-conflicts.md](open-contract-conflicts.md#chapter-14-mixes-full-zith-dyn-spellings-into-the-zith--section).
  The defect here is the **argument** side, not the parameter spelling.

## Cause

`checkOwnershipCoercion` (`src/sema/sema-type.cpp:406`) returns early when the
parameter is not a borrow parameter:

```cpp
if (!isBorrowParamType(param_type))
    return true;
```

A `dyn Trait` parameter is not a borrow parameter, so the `lend b` annotation is
never validated against it. It survives parsing as `OwnershipCoerce` and is
lowered as a borrow, which forces the fat pointer to point at a temporary rather
than the caller's place. The receiver method then writes to the temporary. The
bare form is lowered as a plain place, so the fat pointer points at the caller's
place and the mutation is visible.

The rule the surface wants is: an `OwnershipCoerce` argument is only valid when
the target parameter is the matching borrow parameter. When the target is a
`dyn Trait` (or any other non-borrow parameter), the annotation is meaningless
and must be rejected, because accepting it silently changes the storage the
callee mutates.

## Decision

Owner decides the diagnostic and its severity:

- **Error** (recommended): an explicit `lend`/`view` annotation on an argument
  whose parameter is not the matching borrow parameter reports a new
  ownership diagnostic in the `4001–4999` SRA range (the next free code after
  `PointerEscapesScope = 4008`), reusing the existing `E4005` wording style
  ("parameter expects ..."). This keeps the surface closed: the annotation either
  means something or is refused.
- **Warning**: if the compiler keeps accepting the form for compatibility, it
  must still report a warning at the call site, because the mutation is dropped.
  Silent acceptance is not an option.

The compiler change follows the chosen severity. A regression case belongs in
`tests/test-sema*` (check-time) and a `run` case for probe `a_lend.zithm` so the
mutation is asserted, not only the diagnostic.

**Dossier:** reproducer `docs/research/reproducers/lend-to-dyn-loses-mutability`,
run from a scratch directory with `build/zithc --no-cache`.
