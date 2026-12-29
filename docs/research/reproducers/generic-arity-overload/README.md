# Generic Overload By Arity Reproducer

Two generic functions that differ only in parameter count must both resolve if
overloading by parameter count covers generics.

Run from the repository root:

```sh
./build/zithc check docs/research/reproducers/generic-arity-overload/g.zithm
./build/zithc check docs/research/reproducers/generic-arity-overload/n.zithm
```

- `g.zithm` (generic) fails with `E2007: function call arity mismatch` at the
  call site.
- `n.zithm` (non-generic) passes (`[ok] check passed`).

Expected if generics are in contract: both probes pass. If they are out,
document the boundary and restate the roadmap Step 2 "generic argument arity"
coverage case.

See [`docs/research/local-issues/generic-arity-overload.md`](../../local-issues/generic-arity-overload.md).
