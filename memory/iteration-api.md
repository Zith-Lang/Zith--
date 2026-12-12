# Iteration API

The `for-in` binding remains immutable in every access mode. `move` controls
yielding element values; it does not make the loop binding mutable. Array
indexing also produces an optional value, so iteration is the direct way to
visit elements without handling an index result.

For user-defined iterators, a `for-in` over an addressable source calls
`next(self: lend Self)` on that original object. A temporary source is kept in
loop-local backing storage. The default mode and explicit `move` consume the
value returned by `next`; `view` and `lend` are rejected because this protocol
does not define borrowed elements. This also applies to custom iterators used
through `enumerate()`.

The compiler-provided `enumerate()` adapter is supported only as the direct
source of a `for-in`. Other uses are rejected during semantic analysis rather
than failing later in HIR lowering. See [`docs/specs/iteration-api.md`](../docs/specs/iteration-api.md)
for the API contract.

The CMake target `test-frontend-modern-pipeline` is emitted at
`build/test-frontend-modern-pipeline` in the existing build tree.
