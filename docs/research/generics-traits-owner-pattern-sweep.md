# Zith-- Optional And Slice Blanket Implement Audit

Date: 2026-12-23

## Question

Are `implement ?T as Trait` and `implement []T as Trait` supported blanket
implementations, intentionally excluded, or a specification/implementation
gap? This distinguishes those patterns from concrete owners such as `?char`
and `[]char`.

## Finding

**Classification: unresolved spec/implementation boundary; blanket support is
not implemented, but the language contract does not establish whether it is
intended.** The concrete optional/slice owner route is documented and has
focused conformance coverage. The canonical spec's shorthand `?T` and `[]T`,
read alongside those concrete examples, is ambiguous about whether `T` is a
metavariable or a declaration of a blanket type parameter. The implementation
guide and compiler paths describe concrete owner types, not a pattern that
matches and substitutes arbitrary inner types.

The parser accepts a type expression after `implement`, but only derives
inherited generic parameters when the owner is a named application such as
`Box<T>`. `?T` and `[]T` are optional/slice expressions, so they do not acquire
that generic scope. Sema calls `prepareImplementOwners()` before lowering
declaration generic parameters; that preparation lowers each composite owner
as a type and interns it under its canonical spelling. Conformance is then
grouped and checked by the resulting owner name and concrete `TypeId`. No
blanket-pattern matching or substitution for an optional/slice owner appears
in these paths. Direct compiler probes confirm that both `implement ?T as
OptionalMarker {}` and `implement []T as SliceMarker {}` currently fail with
`E2001: unknown type 'T'`. This confirms current rejection, not whether that
rejection violates the intended contract.

The evidence does **not** justify calling blanket support an implementation
regression: the spec examples use concrete `?char` and `[]char`, and neither
the status entry nor the focused tests promise cross-element blanket
conformance. Conversely, because the canonical prose literally names `?T` and
`[]T` as owner forms, it should not be silently treated as an explicit
exclusion. An owner-scope decision is needed to close the ambiguity.

## Evidence

- `docs/Zith--.md:197-229` says an `implement` owner may be a primitive,
  `?T`, `[]T`, or `*char`, but its examples are `implement ?char` and
  `implement []char`. It explicitly excludes generic pointer `*T` and
  fixed-array `[N]T`; it does not say whether optional/slice `T` is a blanket
  parameter.
- `docs/Zith---implementation.md:415-424` describes `parseType()` accepting
  owners including `?char` and `[]char`, says other pointer/fixed-array owners
  are rejected, and describes `prepareImplementOwners` interning `?T`/`[]T`
  types so `self` resolves. This documents composite owner lowering, but does
  not specify blanket matching across concrete inner types.
- `src/frontend/frontend-decl.cpp:429-463` parses an owner type expression
  and derives `ownerGenericParams` only when the top-level owner expression is
  `Name` with type arguments. `Box<T>` can therefore pass `T` to its methods;
  top-level `Optional<T>` and `Slice<T>` expressions do not take that path.
- `src/sema/sema-modern.cpp:40-46` calls `prepareImplementOwners()` before
  `lowerDeclarationTypes()`. In `src/sema/sema-decl.cpp:124-140`, preparation
  lowers a non-name owner expression and registers the resulting type under
  the record's canonical owner spelling. Generic bindings are installed later
  in `src/sema/sema-decl.cpp:143-164`.
- `src/sema/sema-type.cpp:976-1003` resolves generic parameter names through
  the current declaration's generic bindings. This follows the implementation
  order above: the optional/slice owner itself does not establish a `T`
  binding. `src/sema/sema-decl.cpp:840-868` and `:952-954` build conformance
  groups from the parsed owner and resolve/check that concrete owner type,
  rather than matching an owner pattern against future concrete types.
- `tests/test-trait-conformance.cpp:429-459`,
  `test_primitive_optional_slice_conformance`, covers `i32`, `?char`, and
  `[]u8` conformance and calls. The adjacent
  `test_primitive_optional_slice_duplicates_and_bounds` at `:461-487`
  covers duplicate concrete implementations and generic bounds for concrete
  owners. `test_primitive_slice_missing_requirement` at `:489-499` covers a
  concrete `[]char` failure.
- `tests/test-trait-conformance.cpp:143-155`,
  `test_generic_trait_argument_forwarded_from_owner`, covers
  `implement Box<T> as Accepts<T>`. This is named generic-owner support, not
  evidence for optional/slice blanket patterns. The focused conformance file
  contains no `implement ?T` or `implement []T` case.
- Preserved probes in
  `docs/research/reproducers/optional-slice-blanket/` both exit 1 with
  `E2001: unknown type 'T'` at the owner type. The reproducer README records
  the exact `agent-run` commands and expected result.
- `docs/impl-status.md:104-105` marks traits/conformance and
  `implement T as Trait` Working, including generic trait applications and
  named generic enum/union implementations. It does not separately claim
  blanket optional/slice implementations.

## Beta Disposition

Treat this as a **Step 2 spec/status/compiler reconciliation item**, not a
confirmed compiler bug or a new implementation issue. The roadmap requires a
discrepancy row with the source section, status entry, compiler/test evidence,
decision, and resolution (`docs/plans/zith-minusminus-beta-roadmap.md:441-458`).
Its success criterion requires explicit dispositions and no unresolved
critical/high public-claim discrepancy (`:485-508`).

No beta first-use or advertised route relying on blanket optional/slice
conformance was found in the sources inspected for this candidate. The current
worktree is dirty and is not an approved release candidate, so this evidence
does not complete candidate-specific Step 2 verification.

**Owner decision required:** either clarify that optional/slice implementations
are concrete-only (and that `?T`/`[]T` in the spec describe type constructors,
not blanket declarations), or approve blanket implementations as part of the
language contract. Under the first decision, document the limitation and keep
blanket support out of beta claims. Under the second, record a real
spec/implementation gap and define its binding, conformance, and overlap
behavior before implementation and focused positive/negative tests. Do not
publish an issue or start compiler work from the current evidence alone.

## Verification Limits

The two blanket spellings were compiled through the current `build/zithc`
binary, and the preserved fixtures reproduce those results. The existing
focused tests were inspected but not rerun in this sweep. The probes use a
dirty worktree, not an approved beta candidate. No compiler, test, roadmap,
status, or canonical specification files were modified.
