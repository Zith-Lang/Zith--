# Iteration API

Status: implemented subset; the normative language contract is in
[`../Zith--.md`](../Zith--.md)

This document records the implemented contract for `for-in`, array and slice
iteration, the `enumerate()` adapter, and `soon/counter`. The normative
`Zith--` contract remains in [`../Zith--.md`](../Zith--.md).

## Iteration Protocol

1. `for (value in source) { ... }` iterates a source without requiring an
   `.iter()` call. Parentheses around the `for-in` clause are required.
2. A user-defined iterator provides `next(self: lend Self): ?T`. Each successful
   call yields one `T` and advances the iterator state once. Returning `null`
   ends the loop.
3. Iteration remains separate from membership. `value in source` continues to
   resolve the `Contains` protocol and does not imply that `source` is
   iterable.
4. A `Counter` is itself an iterator. Its state is encapsulated and callers
   create it through `Counter.create(...)` rather than constructing or editing
   its fields.

## Arrays And Slices

1. Fixed-size arrays and slices are directly iterable with
   `for (value in values)`.
2. Direct array and slice iteration visits elements in increasing,
   zero-based index order and stops at the array length or slice length.
3. The default element access mode is `view`. The loop binding is a
   read-only view of the current element and does not copy an aggregate value.
4. `for (value in view values)` explicitly requests the same read-only view
   semantics.
5. `for (value in lend values)` permits mutable access to each current element.
   Assignments through `value` update the corresponding element in `values`.
6. A `lend` binding permits writes through the current element and updates the
   source. This rule is local to the loop binding. Zith-- does not provide a
   general borrow checker or general conflict analysis.
7. `move` iteration yields element values. It does not add general move
   tracking to Zith--.
8. User-defined iterators yield the `T` returned by `next` as a value. Their
   default and explicit `move` modes both consume that value; explicit `view`
   and `lend` modes are rejected because the iterator protocol has no borrowed
   element contract.

## Enumerating

1. An iterable source exposes `enumerate()` without requiring a preceding
   `.iter()` call.
2. `enumerate()` yields each source value together with its zero-based index.
   The index advances once for each yielded value.
3. For arrays and slices, enumeration preserves the `view`, `lend`, or `move`
   access mode of the loop binding.
4. For user-defined iterators, the enumerated `value` is the value returned by
   `next`. Default and explicit `move` modes are supported; explicit `view` and
   `lend` modes are rejected.
5. `enumerate()` applies to arrays, slices, and user-defined iterators when it
   appears directly as the `for-in` source. The adapter is not currently a
   first-class value that can be stored or returned; other uses are rejected
   with an unsupported-syntax diagnostic.
6. The enumerated item exposes components named `value` and `index`. The
   concrete pair type and destructuring syntax are not part of the API.

## `soon/counter`

1. `Counter` stores its current value, `limit`, `step`, inclusivity, and
   exhaustion state privately.
2. `Counter.create(start: i64, limit: i64, step: i64 = 1i64,
   inclusive: bool = false): ?Counter` creates a counter. A zero step is
   rejected by returning `null`.
3. `Counter.next(self: lend Counter): ?i64` returns the current value and
   advances by `step`. Returning `null` indicates exhaustion.
4. Iterating an iterator lvalue advances that original value. Iterating a
   temporary advances the temporary held for the duration of the loop.
5. A positive step counts upward. A negative step counts downward. A step
   directed away from the limit produces an empty sequence.
6. The default limit is exclusive. When `inclusive` is true, the limit is
   yielded if the sequence reaches it.
7. The counter does not perform an overflowing signed addition. If advancing
   beyond the `i64` range would overflow, the current value is yielded and the
   counter is exhausted for the next call.

## Examples

```zith
from soon/counter

for (value in values) {
    consume(value);
}

for (value in lend values) {
    value.field = transform(value.field);
}

for (entry in values.enumerate()) {
    consume(entry.value, entry.index);
}

var counter = must Counter.create(0i64, 3i64);
for (value in counter) {
    consume(value);
}
```

## Conformance Requirements

1. Array and slice tests cover empty sources, element order, and a slice whose
   length is smaller than its backing array.
2. Binding tests cover default and explicit `view` reads, `lend` writes to the
   source, and aggregate element aliases.
3. `enumerate()` tests cover zero-based indices, arrays, slices, `Counter`,
   `continue`, and mutation through `lend`.
4. Counter tests cover default and inclusive limits, positive and negative
   steps, zero-step rejection, wrong-direction steps, and both `i64` overflow
   boundaries.
