# Homonym Types From Different Modules Share One Canonical Identity

Status: resolved. Decision: keep names module-qualified, never collapse. The
HIR type registry is now keyed by (defining module, name) in addition to the
bare name, so two same-named types from two modules keep distinct ids and
distinct canonical ids. Regression coverage lives in `tests/test-cache.cpp`
(`test_homonym_types_keep_distinct_identities`) and `tests/test-codegen.cpp`
(`test_homonym_types_have_distinct_canonical_ids`).

## Problem Statement

Two distinct public types with the same name, declared in two different
modules, collapse to a single canonical type identity. A generic method called
through both owners resolves to one instantiation, so one module's
implementation silently shadows the other's. This is a confirmed defect, not a
contract question: the ADR-0066 D1 symbol identity and D6 identity rules both
assume the defining module separates same-named types, and
`types::canonicalTypeId` already hashes the module namespace for a struct, an
enum, and a union. The collapse happens before that hash: the name registry
that resolves a source name to a `TypeId` is keyed by the bare name only, so
the second module's declaration overwrites the first.

## Evidence

Reproducer: [`docs/research/reproducers/homonym-type-identity`](../reproducers/homonym-type-identity).
Both `liba.zithm` and `libb.zithm` declare `pub struct S { pub x: i32 }`,
`pub trait Conv`, and `implement S as Conv { fn go<U>(self, v: U): i32 }`
returning `11` and `22` respectively.

```sh
./build/zithc build --emit-ir docs/research/reproducers/homonym-type-identity/main.zithm
./build/zithc run docs/research/reproducers/homonym-type-identity/main.zithm
./build/zithc run docs/research/reproducers/homonym-type-identity/canon.zithm
```

- `main.zithm` calls `a.go<f64>(0.0) + b.go<f64>(0.0)` and exits **22**; the
  expected result is **33**. Both call sites emit the *same* symbol,
  `liba.S.Conv.go(U)@…`, so the second call invokes `liba`'s implementation
  with `libb`'s value:

  ```llvm
  %2 = call i32 @"liba.S.Conv.go(U)@dbdabe72…:49957f56…"(ptr %0, double 0.000000e+00)
  %3 = call i32 @"liba.S.Conv.go(U)@dbdabe72…:49957f56…"(ptr %1, double 0.000000e+00)
  ```

- `canon.zithm` compares `@canonicalType(liba.S) == @canonicalType(libb.S)`
  and exits **1** (equal). With different field types (`i64` vs `i8`) the
  comparison is still equal, while `@sizeOf` reports each type's own layout, so
  the two identities differ in layout yet hash the same.
- The failure is **pre-existing and not a regression** from the generic-symbol
  fix: the main checkout binary
  (`/home/diogo/Zith--/build/zithc`, revision `16557267`) reproduces exit 22 and
  canonical-equal identically.

## Cause

`src/sema/modern-types.cpp`: `TypeTable::named_registry_` is a
`FlatMap<std::string_view, TypeId>` keyed by the bare name. `registerNamed`
inserts under that key and overwrites the previous `TypeId` for the same name
(it only copies the old defining module onto the new id), so
`lookupNamed`/`canonical` never see two same-named types from two modules. The
module-qualified hash in `src/types/type-canonical.cpp` (`appendDefiningModule`)
is never reached with two candidates because the sema table already returned a
single id.

## Contract Question

The owner must decide the resolution rule for a bare type name that two loaded
modules export. The compiler already refuses the analogous *value* case with
`E2002: duplicate binding` when two `from` imports bring the same name into one
scope (see
[`optional-slice-blanket-owners.md`](optional-slice-blanket-owners.md)). The
type case must either refuse the ambiguous name the same way, or keep names
module-qualified and never collapse them. It must not silently pick one.

## Impact

- Any project that loads two modules exporting the same type name gets one
  module's types silently substituted for the other's; a call through the
  shadowed owner runs the wrong implementation.
- The **stdlib itself** exports repeated type names across modules, so it is
  the precondition for this defect: `HashMap`/`Entry` in
  `soon/collections/hash-map.zithm` and `soon/collections/hash_map_u64.zithm`;
  `IoError` in `experiment/io/console-stream.zithm` and
  `std/io/format.zithm`; `Result` in `experiment/result.zithm` and
  `soon/result.zithm`. No stdlib module today loads both members of a repeated
  pair (checked: nothing `from`/`import`s both `hash-map` and `hash_map_u64`),
  so the stdlib is not yet broken by it — it is a latent hazard that any
  consumer loading both modules triggers.
- The ABI/identity acceptance gate cannot be closed while this stands: a
  canonical id that ignores the defining module for same-named types breaks
  ADR-0066 D1 (the symbol must separate same-named methods from different
  modules) and D6.

## Out Of Scope

- Changing the symbol encoding. The defect is upstream of the symbol; D1's
  encoding is correct once the two types have distinct ids.
- Treating the collapse as a contract limitation. The module-qualified hash
  already exists for the identity; the bug is the name registry that feeds it.

## Further Notes

- `Result` in the two `result.zithm` files is a `union`, and the enum and union
  arms of `canonicalTypeId` also append the defining module, so the same
  registry fix covers struct, enum, and union.
- The regression tests sit next to the existing identity coverage in
  `tests/test-cache.cpp` and `tests/test-codegen.cpp`; they assert two
  same-named types from two modules get different canonical ids and that a
  generic call through each owner runs its own implementation.
- The `types::TypeIntern` registry gained a module-qualified map alongside the
  bare-name map. The bare map stays a last-writer fallback for declaration
  lowering and cache name lookup; the module map is the authority when a
  defining module is known, so a homonym cannot leak across modules.
- The same module stamp the struct arm already applied in `63882fad` was
  missing from the enum and union declaration arms in
  `src/sema/sema-decl.cpp`. Without it an imported enum or union was left
  module-less, so a `Result<T, E>` reified in the importing module resolved `E`
  to a different id than the union member the callee built, and `r is E`
  lowered to an invalid check. `test_imported_enum_member_matches_reified_union`
  covers this.
