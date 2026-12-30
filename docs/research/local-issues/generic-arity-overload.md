# Generic Overloads By Arity Do Not Resolve

Status: needs-triage

## Problem Statement

Two generic functions that differ only in parameter count cannot coexist: the
call site fails with `E2007: function call arity mismatch` instead of selecting
the matching arity. Non-generic overloads by arity work. The beta roadmap lists
"generic argument arity" as a symbol-collision case the ABI/identity track must
cover, so the intended behavior is that both overloads exist and are
distinguishable; today they cannot be declared at all.

## Evidence

```sh
Z=/home/diogo/Zith--.awt/elsa/abi-acceptance/build/zithc
```

Generic (fails):

```zith
fn gen<T>(a: T): i32 { return 1; }
fn gen<T>(a: T, b: T): i32 { return 2; }
fn main(): i32 { return gen<i32>(3) + gen<i32>(3, 4); }
```

```text
g.zithm:3:39: error[E2007]: function call arity mismatch
```

Non-generic (passes):

```zith
fn gen(a: i32): i32 { return 1; }
fn gen(a: i32, b: i32): i32 { return 2; }
fn main(): i32 { return gen(3) + gen(3, 4); }
```

```text
[ok] check passed
```

## Contract Question

`docs/impl-status.md:69` says overloading by parameter count and types is
working (F-33) without qualifying generics. The roadmap Step 2 point 3 requires
covering "generic argument arity" for the ABI/identity track. Decide whether
same-name generic functions overloaded by arity are part of the contract:

- If yes, this is a defect: the two templates must both resolve, and the symbol
  identity must distinguish them by arity (it already encodes argument count).
- If no, document the boundary, and the roadmap's "generic argument arity"
  coverage case must be restated as the arity of a *single* generic function's
  arguments rather than as overloads.

## Impact

- Blocks the roadmap Step 2 coverage case; the ABI/identity track cannot assert
  that two generic functions differing in arity produce distinct symbols,
  because they cannot be declared together.
- Does not affect the stdlib today (no same-name generic arity overloads found
  in `stdlib/`).

## Further Notes

- The `E2007` is emitted at the call site, not at the declaration, so the two
  declarations parse and type-check; only resolution fails.
- No production change is made here.
