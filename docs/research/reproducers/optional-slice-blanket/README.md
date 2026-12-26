# Optional And Slice Blanket Owner Reproducer

This reproducer checks whether an `implement` owner can bind an implicit
generic parameter inside an optional or slice type. The current compiler
rejects both forms with `E2001: unknown type 'T'`.

Run from the repository root:

```sh
agent-run -t 30 -c 50 -- ./build/zithc check docs/research/reproducers/optional-slice-blanket/optional-owner.zithm
agent-run -t 30 -c 50 -- ./build/zithc check docs/research/reproducers/optional-slice-blanket/slice-owner.zithm
```

Each command currently exits nonzero and points `E2001` at `T` in the owner
type. The concrete owner cases remain covered by
`test_primitive_optional_slice_conformance` in
`tests/test-trait-conformance.cpp`.

This is a Step 2 contract question, not proof of a compiler defect. The
canonical specification names `?T` and `[]T` but demonstrates concrete owners.
Decide whether those spellings mean blanket patterns before changing the
compiler or filing implementation work.
