# DynArray Trait Interface

Objective: replace the free-function operational surface of `DynArray<T>` with
statically dispatched trait methods, name the emptiness query `isEmpty()`, and
preserve the existing storage, ownership, and failure behavior.

Preconditions:

- Work from `/home/diogo/Zith--`.
- Reuse the existing `build/` tree and the `test-soon-modules` CMake target.
- Run compiler probes, builds, and tests through `agent-run`, with at most four
  build jobs.
- Preserve the pre-existing untracked
  `docs/research/amortized-resource-model.md`.
- The established public seam is
  `tests/soon/collections/dyn-array.zithm`, run through `zithc test` with the
  `collections::dyn-array::` filter.

Files expected to change:

- `stdlib/soon/collections/dyn-array.zithm`
- `tests/soon/collections/dyn-array.zithm`
- `tests/test-codegen.cpp`
- `tests/test-trait-conformance.cpp`
- `src/sema/sema-decl.cpp`
- `examples/dyn-array.zithm`
- `docs/20-standard-library.md`
- `docs/impl-status.md`
- `docs/plans/stdlib/dynarray-traits.md`
- `docs/plans/stdlib/dynarray-traits/module.sequenta`
- `docs/plans/stdlib/dynarray-traits/context.sequenta`

## 1. Prove the borrowed trait-method seam

Goal: the DynArray contract test requires repeated `isEmpty()` calls on the
same concrete receiver before and after mutation.

Sub-steps:

1. Add one `#[test]` to
   `/home/diogo/Zith--/tests/soon/collections/dyn-array.zithm`.
2. Assert `values.isEmpty()` on a fresh array, after a successful push, and
   after removing its only value.
3. Keep setup and mutation on the current API so this test isolates trait
   method lookup and borrowed-receiver reuse.
4. Run
   `agent-run -t 120 -c 50 -- ./build/zithc --include stdlib --no-cache test --filter 'collections::dyn-array::' tests/soon`.
5. Confirm the new test fails because `isEmpty` is not yet a method. Treat any
   unrelated parse, import, or ownership diagnostic as a failed experiment and
   investigate it before proceeding.

Expected output: the focused command fails to compile at
`values.isEmpty()` because the method is absent. The test runner does not
execute the nine existing tests when compilation of the test module fails, so
this experiment establishes the missing-method diagnostic, not a nine-test
passing baseline.

Failure checks:

- If an existing test regresses, stop and report its diagnostic before editing
  production code.
- If the new expression fails for a reason other than missing method lookup,
  do not count this run as the red phase.

Success criteria: the focused run identifies exactly the absent `isEmpty`
method as the new failure.

## 2. Move operational behavior into a trait

Goal: `DynamicArray<T>` declares and implements the operational DynArray
surface, with no legacy public free-function wrappers.

Sub-steps:

1. Add `pub trait DynamicArray<T>` with `init`, `len`, `isEmpty`, `capacity`,
   `push`, `pushOrGrown`, `pushOrExtend`, `get`, `getMut`, and `remove`.
2. Preserve the existing `view` and `lend` receiver modes in trait
   requirements and in `implement DynArray<T> as DynamicArray<T>`.
3. Move each existing function body into its corresponding trait
   implementation method without changing growth, ownership-transfer, cleanup,
   or failure semantics.
4. Remove the old public free functions for those operations. Do not add
   compatibility wrappers.
5. Keep `deinit<T: InPlace>` as the constrained lifecycle free function so
   ordinary array operations remain available for element types without the
   `InPlace` bound.
6. Migrate every `da.<operation>` use in
   `/home/diogo/Zith--/tests/soon/collections/dyn-array.zithm` and
   `/home/diogo/Zith--/examples/dyn-array.zithm`, plus the embedded imported
   generic fixture in `tests/test-codegen.cpp`, to receiver method syntax,
   leaving only `da.deinit` as a free function.
7. Lower trait arguments in the generic owner's declaration context so
   `implement DynArray<T> as DynamicArray<T>` resolves the forwarded `T`
   consistently for conformance and method signatures.
8. Add a `test-trait-conformance` regression for a generic owner forwarding
   its type parameter to a generic trait.
9. Run the focused DynArray filter after each coherent migration slice.

Expected output: all focused DynArray tests pass with method syntax; all
existing ownership/failure assertions remain unchanged.

Failure checks:

- If repeated `view` or `lend` calls report `E4001`, verify the trait
  requirement and implementation both use the existing borrowed receiver
  shape. Do not weaken ownership checking.
- If conformance reports a signature mismatch, compare substituted `Self`,
  receiver mode, and `T` before changing the trait contract.
- If an existing assertion fails at runtime, restore that assertion and fix
  only the moved implementation body responsible for the behavioral change.

Success criteria: the focused DynArray filter passes and `rg` finds no
operational `da.<operation>` calls in the example or collection test.

## 3. Document and verify the migrated surface

Goal: the standard-library reference documents the trait surface and the
supported cleanup exception accurately, and all direct, imported, and module
test seams verify the migration.

Sub-steps:

1. Replace the free-function signature list in
   `/home/diogo/Zith--/docs/20-standard-library.md` with the `DynamicArray<T>`
   trait and a receiver-syntax usage example.
2. State that `DynArray<T>` implements `DynamicArray<T>` and document
   `isEmpty()` by its boolean behavior; do not introduce an `empty()` alias.
3. Document `deinit<T: InPlace>` as the constrained free lifecycle operation
   and update the collections implementation status.
4. Build `test-trait-conformance` and `test-codegen` incrementally in the
   existing `build/` tree, then run those executables.
5. Build `test-soon-modules` incrementally with
   `agent-run -t 900 -c 0 -- cmake --build build -j4 --target test-soon-modules`.
6. Run the focused `collections::dyn-array::` corpus, the `test-soon-modules`
   CTest case, and `examples/dyn-array.zithm`.
7. Run `git diff --check` and inspect `git status --short` plus the task diff.

Expected output: both C++ regression executables, the focused corpus, the
registered soon-module test, the example, and the diff check all exit
successfully.

Failure checks:

- If the build fails, fix only errors introduced by the trait migration and
  rerun the affected command.
- If `test-soon-modules` exposes unrelated failures, compare with the baseline
  and report them without reverting user changes.
- If the diff includes the protected research document or unrelated files,
  leave them intact and exclude them from this task.

Success criteria: all stated commands exit zero, all old DynArray behavior
assertions remain, and only the listed task files are changed.
