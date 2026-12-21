# Generic Traits, Borrowed Receivers, and Method Bounds

Objective: support parameterized trait applications, preserve borrowed receiver
behavior through those applications, and check method-level generic bounds
against the trait contract in Zith--.

Preconditions:

- Working directory: `/home/diogo/Zith--`.
- Reuse the configured `/home/diogo/Zith--/build` tree. Do not reconfigure or
  delete it.
- Run every build, compiler probe, and test through `agent-run`; use at most
  four build jobs.
- The public test seams are `test-trait-parser`,
  `test-trait-conformance`, `test-generic-constraints`, and `test-codegen`.
- Trait implementations must not require stronger method-level bounds than
  their trait declaration. Equal or weaker implementation requirements are
  compatible. This preserves calls made through the trait contract.
- Borrowed receiver behavior remains the behavior already specified in
  `docs/Zith--.md`; this work makes generic trait applications honor it rather
  than defining a new ownership model.

Files expected to change:

- `src/frontend/frontend.hpp`, `src/frontend/frontend-decl.cpp`, and, if
  declaration identity binding requires it, `src/frontend/ast-lowerer.cpp`.
- `src/sema/modern-types.hpp`, `src/sema/modern-types.cpp`,
  `src/sema/sema-type.cpp`, `src/sema/sema-decl.cpp`,
  `src/sema/sema-method.cpp`, and `src/sema/sema-modern.hpp`.
- `src/comptime/generic-instantiate.cpp` if trait argument substitution must
  be preserved in concrete instances.
- `src/sema/hir-lower-call.cpp`, `src/sema/hir-lower-modern.cpp`, and
  `src/sema/hir-lower-types.cpp` where concrete trait applications affect
  call selection, default-method lowering, or emitted symbol identity.
- `tests/test-trait-parser.cpp`, `tests/test-trait-conformance.cpp`,
  `tests/test-generic-constraints.cpp`, and `tests/test-codegen.cpp`.
- `docs/Zith--.md`, `docs/Zith---implementation.md`, and `docs/impl-status.md`.
- Sequenta state under `docs/plans/0.7.0/generic-traits/sequenta/`.

Forbidden actions:

- Do not alter full-Zith-only semantics or add associated types, trait objects,
  or dynamic dispatch.
- Do not change established borrowed receiver rules.
- Do not edit existing tests to weaken their assertions.
- Do not reset, clean, or revert unrelated worktree changes.
- Do not add raw debug printing.

## 1. Preserve Trait Applications in the Frontend

Goal: `implement Owner as Trait<A, ...>` retains parsed trait arguments and
their declaration identity in the frontend snapshot.

Sub-steps:

1. Add a parser test in `tests/test-trait-parser.cpp` that parses a generic
   trait implementation and asserts the `ImplementRecord` contains the trait
   name, declaration id when local, and ordered argument type-expression ids.
2. Run `agent-run -t 900 -c 0 -- cmake --build build -j4 --target test-trait-parser`.
3. Run `agent-run -t 30 -c 50 -- ctest --test-dir build -R '^test-trait-parser$' --output-on-failure`
   and confirm the new assertion fails because the current record loses the
   application arguments.
4. Extend `frontend::ImplementRecord` without changing existing owner or
   method identities.
5. Extend `AstLowerer::lowerImplementBlock()` to parse the trait application
   with the existing type-expression parser and preserve the local trait
   declaration identity.
6. Update aggregate construction and frontend binding as required by compiler
   diagnostics; do not add semantic interpretation in this task.
7. Rebuild and rerun `test-trait-parser`.

Expected output: the parser test exits 0 and the AST exposes the original
ordered arguments for `Marker<i32, bool>`.

Failure checks:

- If parsing stops before `{`, inspect `parseType()` and existing type argument
  parsing before changing token consumption.
- If a local trait declaration id is zero, inspect the frontend declaration
  binding pass and retain its explicit identity; do not fall back to name-only
  matching where identity is available.
- If unrelated parser tests fail, report the failing test and do not broaden
  the grammar in this task.

Success criteria: `test-trait-parser` passes and a test confirms both argument
order and local trait identity.

## 2. Represent and Substitute Concrete Trait Applications

Goal: sema can distinguish `Trait<i32>` from `Trait<bool>` and lower trait
method signatures and defaults under the application’s parameter mapping.

Sub-steps:

1. Add one semantic regression to `tests/test-trait-conformance.cpp` for a
   trait whose required method returns its trait parameter; implement the
   `i32` application and assert it type-checks.
2. Run the `test-trait-conformance` target and CTest case; confirm the failure
   is caused by missing trait-parameter substitution, not parser failure.
3. Extend `TraitType` and `TypeTable` interning so concrete trait applications
   retain ordered `TypeId` arguments and compare by trait declaration plus
   arguments.
4. Update trait type-expression lowering in `PerModuleSema::instantiateTypeExpr`
   to validate arity, lower arguments in declaration scope, and map trait
   parameters while lowering method types and defaults.
5. Keep non-generic traits and interfaces source-compatible; interfaces remain
   structural and do not gain explicit generic implementation semantics in
   this change unless their existing declarations already use the same trait
   representation.
6. Rebuild and rerun `test-trait-conformance`.
7. Add a distinct-application test: one owner may implement `Trait<i32>` and
   `Trait<bool>` without a duplicate-implementation diagnostic, while a second
   implementation of the same application is rejected.
8. Rebuild and rerun `test-trait-conformance`.

Expected output: a required method using the trait parameter type-checks after
substitution; distinct applications remain distinct; duplicate identical
applications still report `E2027`.

Failure checks:

- If trait parameter names resolve as generic parameters owned by the wrong
  declaration, inspect `genericParams_` installation and lower bounds only
  after the full trait parameter table exists.
- If two applications collide, inspect every identity key for stale
  `traitName`-only grouping before changing dispatch.
- If a non-generic trait regression appears, preserve the zero-argument
  interning path and rerun its existing conformance tests.

Success criteria: all three semantic assertions pass on the public session
seam.

## 3. Validate Conformance, Receiver Borrowing, and Method Bounds

Goal: conformance compares substituted signatures and method bounds while
accepting established borrowed receivers and rejecting stronger implementation
bounds.

Sub-steps:

1. Add one conformance regression for a borrowed requirement such as
   `fn inspect(self: view Self): i32` and an implementation with the same
   borrowed receiver; assert type-check success.
2. Run `test-trait-conformance`; confirm the case fails only if application
   substitution or receiver compatibility is missing.
3. Thread the selected concrete trait application through
   `PerModuleSema::checkImplementBlocks()` and compare method parameter and
   result types after substituting trait parameters and `Self`.
4. Add a call-site/lifetime regression that invokes the borrowed method and
   then reads the receiver again; assert no move/consumption diagnostic.
5. Add paired method-bound regressions: equal or weaker implementation bounds
   are accepted; a stronger implementation bound is rejected with the
   existing trait signature/conformance diagnostic.
6. Rebuild and run `test-trait-conformance` and `test-generic-constraints`.
7. Run the affected C++ static checks on changed source files and fix only
   findings introduced by this change.

Expected output: borrowed calls preserve subsequent receiver use; valid method
bounds conform; stronger bounds fail deterministically.

Failure checks:

- If the borrowed test fails with an ownership diagnostic, inspect receiver
  adaptation and method parameter lowering; do not globally relax move or lend
  checking.
- If stronger bounds are accepted, verify that implementation metadata is
  compared to the trait declaration rather than only checking body call sites.
- If equal bounds fail, compare canonical bound identities after trait
  substitution before changing compatibility direction.

Success criteria: the positive receiver/bound tests pass, and the stronger
bound test fails for the intended conformance diagnostic.

## 4. Preserve Concrete Dispatch and Default Methods

Goal: calls and default methods resolve and link against the exact concrete
trait application after generic instantiation.

Sub-steps:

1. Add one compile-link-run test in `tests/test-codegen.cpp` that implements
   two applications of the same generic trait for one owner and calls the
   methods through a generic bound; make the two implementations return
   different constants.
2. Add a default-method case whose body reads the trait parameter and verify
   its emitted behavior after concrete substitution.
3. Run only `test-codegen`; confirm failures are compile, link, or runtime
   mismatches attributable to generic application identity/substitution.
4. Update method resolution in `src/sema/sema-method.cpp` and HIR target
   selection in `src/sema/hir-lower-call.cpp` to select the exact application,
   not merely the trait name.
5. Update default-method instantiation and qualification in
   `src/sema/hir-lower-modern.cpp`; ensure each concrete method gets a
   collision-free symbol identity.
6. Update generic instantiation/type lowering only where the failing
   regression demonstrates a missing substitution path.
7. Rebuild and rerun `test-codegen`, `test-trait-conformance`, and
   `test-generic-constraints`.

Expected output: the program links and exits with the independently expected
sum of distinct implementation/default results.

Failure checks:

- If type checking passes but linking fails, inspect emitted call targets and
  emitted implementation symbols for application identity mismatch.
- If both calls select one implementation, inspect sema overload candidates
  and ensure the trait argument tuple is present before HIR lowering.
- If default methods only fail, follow the trait parameter mapping into the
  generated owner method rather than weakening the required-method check.

Success criteria: `test-codegen` observes the exact expected process exit code
and reports zero compile/link errors.

## 5. Document and Accept the Full Change

Goal: the canonical Zith-- specification, implementation guide, and status
table describe only behavior verified by the compiler tests.

Sub-steps:

1. Update `docs/Zith--.md` with generic trait application syntax, conformance
   identity, borrowed receiver behavior, and method-bound compatibility.
2. Update `docs/Zith---implementation.md` with the concrete lowering and
   dispatch behavior that matches the implementation.
3. Update `docs/impl-status.md` to mark generic traits and method-level bound
   conformance accurately; do not mark any untested portion Working.
4. Run the focused test targets:
   `test-trait-parser`, `test-trait-conformance`,
   `test-generic-constraints`, and `test-codegen`.
5. Run `agent-run -t 900 -c 0 -- cmake --build build -j4`.
6. Run `agent-run -t 900 -c 0 -- ctest --test-dir build --output-on-failure`.
7. Run `git diff --check` and `functions.cpp_finish_check` or the available
   C++ finish gate; inspect its result with `functions.check_status`.
8. Review `git status --short` and the full diff; preserve all unrelated
   changes and do not claim completion if any of the three requested behaviors
   lacks an end-to-end passing regression.

Expected output: all focused and full CTest cases pass, formatting/static
checks are clean, and the documentation matches observed behavior.

Failure checks:

- If the build fails, report the first compiler diagnostic and fix only
  change-related issues before rerunning the affected target.
- If any CTest fails, classify whether it is a regression or a pre-existing
  failure by running the relevant test on the unchanged baseline when feasible.
- If the finish gate is unavailable or times out, state that it did not verify
  the change and list the checks that remain unverified.

Success criteria: the full CTest suite exits 0, `git diff --check` exits 0,
and the final review finds no unimplemented part of the stated objective.
