# Explicit `lend` On A `dyn Trait` Argument Drops The Mutation

A free function whose parameter is `dyn Trait` mutates the caller's value when
the argument is bare, but the mutation is lost when the same argument carries an
explicit `lend` annotation. `check` accepts both; only `run` shows the
difference. See
[../../local-issues/lend-to-dyn-loses-mutability.md](../../local-issues/lend-to-dyn-loses-mutability.md).

`Sink` is a trait with a mutating receiver; `Buf` implements it by incrementing
`self.n`. `main` returns `b.n`, so exit `1` means the mutation reached the caller
and exit `0` means it was lost.

## Probes

```sh
./build/zithc --no-cache check a_lend.zithm   # ok
./build/zithc --no-cache run   a_lend.zithm   # exit 0  mutation LOST
./build/zithc --no-cache check b_bare.zithm   # ok
./build/zithc --no-cache run   b_bare.zithm   # exit 1  mutation kept
./build/zithc --no-cache check c_view_lend.zithm  # E4005 annotation mismatch
./build/zithc --no-cache check d_view_view.zithm  # ok
```

| File | Parameter | Call | Expected |
| --- | --- | --- | --- |
| `a_lend.zithm` | `dyn Sink` | `cool(lend b)` | mutation lost (the defect) |
| `b_bare.zithm` | `dyn Sink` | `cool(b)` | mutation kept |
| `c_view_lend.zithm` | `view dyn Sink` | `cool(lend b)` | `E4005` mismatch |
| `d_view_view.zithm` | `view dyn Sink` | `cool(view b)` | ok |

The `view dyn Sink` parameter is a real borrow parameter and validates the
annotation. The `dyn Sink` parameter is not a borrow parameter
(`isBorrowParamType`, `src/sema/sema-type.cpp:341`), so the annotation is never
checked and is lowered as a borrow that copies the place.
