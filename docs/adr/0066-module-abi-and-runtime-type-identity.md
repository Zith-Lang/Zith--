# Module ABI And Stable Runtime Type Identity

Status: accepted. Implemented and validated on the beta target (Linux x86-64).

This ADR records the implementation choices for the release-blocking ABI and
runtime-identity track of the Zith-- public beta. It finalizes the direction of
`docs/deltas/generic-abi-type-identity.md` (review). The decisions D1-D6 are
implemented and validated on the beta target (Linux x86-64); the public
stability claim waits on the beta acceptance run over every supported target.
It does not decide the full-Zith ABI, only the Zith--
module/artifact ABI and the project-local opaque identity for the beta target
matrix (Linux x86-64).

## Context

Generic linkage names currently use only the source name and concrete type
spellings, so two methods on different generic owners, or same-named methods
from explicit trait implementations in different modules, can collide. Cache
construction recovers generic arguments by parsing the emitted name instead of
reading structured instantiation metadata. The project-local opaque-tag registry
persists between sessions, but the initial sequential assignment (`tag =
size()+1`) depends on module compilation order, and the registry lives under
`.zith-cache`, which `zithc clean` deletes wholesale. The canonical type
identity also treats every `TypeKind::Struct` the same (fields hashed in
size-then-name canonical order) and never distinguishes a `component`, so a
C-compatible `component` with the same fields in a different order shares an
identity while having a different layout.

## Decision

### D1 - Target-safe generic symbol encoding

- A non-generic function keeps its current linkage name where possible.
  `extern fn`, aliases declared with `= extern`, and `main` keep their linkage
  exceptions.
- A generic function symbol includes the defining module, the function name,
  and the signature context needed to distinguish it. Each concrete generic
  argument is encoded as the two 64-bit words of its 128-bit canonical type id
  in hexadecimal, never as a project-local `u32` tag and never as a source
  spelling. Human-readable spellings stay in diagnostics and cache only.
- The representation distinguishes arities and orders the owner's generic
  arguments before the function's. For a method on a generic owner, the owner
  instantiation appears once; parameters use the template's declared types, not
  the expanded instantiation types; the implicit `self` and the return type are
  not part of the symbol identity. For a method of an explicit trait
  implementation, the identity also includes the trait's defining module and
  name.
- The chosen separator and exact hex layout are frozen only after validation on
  every target retained in the beta support matrix. The provisional spelling is
  `@hi:lo` per concrete argument; the beta target is Linux x86-64 only.
- The symbol identity is computed during HIR lowering, where the 128-bit
  canonical type id exists (`types::canonicalTypeId` over `types::TypeIntern`).
  The instantiation pass no longer builds the name; it supplies only the
  structured arguments. This is a location choice, not a change to the identity
  content above: the sole consumer of the pass's name is the lowering, which
  already holds the type table.
- The instantiation model keeps the owner's generic arguments and the function's
  generic arguments as separate lists (`owner_args`, `method_args`), so the owner
  instantiation appears once and the method's own arguments are not discarded
  when the arities match. For a method of an explicit trait implementation, the
  symbol identity resolves the trait's defining module and name at that point.

### D2 - Durable registry storage and lifecycle

- Keep the `canonical-any` registry (ADR-0005) but move its storage explicitly
  outside the disposable artifact directory (`.zirl`), so clearing module
  artifacts does not erase it. Its format and physical location are an
  implementation choice of this ADR, not a lockfile commitment.
- Initial assignment is deterministic: sort the canonical ids by `(hi, lo)`
  before the sequential assignment, so the tag for a canonical type does not
  depend on the order in which modules are compiled.
- Once assigned, a canonical type's tag does not change while the durable
  identity state is preserved. Adding or removing modules does not renumber
  existing tags, including when a type is later reintroduced.

### D3 - Determinism of the first assignment

- On a clean registry, two builds of the same project assign the same tag to the
  same canonical type regardless of module compilation order. This is the D2
  ordering made a verifiable property, and it is a beta gate.

### D4 - Module/artifact ABI versioning

- Carry an ABI version in the module/artifact header, distinct from the container
  format version and from the per-module `public_abi` hash. It is a compiler ABI
  revision constant, bumped by hand on an incompatible change to public symbols,
  calling convention, or public layout. Old symbol copies are not retained.
- Reject cross-version consumption with a diagnostic. A well-formed artifact whose
  ABI version (or container version) does not match is rejected with a
  diagnostic that names the artifact and the expected version, and the module is
  rebuilt; it is not a silent miss. A hard error is reserved for the trust
  boundary of D5, where an exchanged artifact's tag-listing fingerprint differs.
- Symbol-name and ABI stability does not promise cache-artifact compatibility
  across compiler versions: an artifact from another compiler version is rebuilt
  after the diagnostic above, never silently reused.

### D5 - Tag-listing fingerprint

- Define a 64-bit FNV-1a fingerprint (the same primitive as `public_abi`) over
  the full canonical id -> tag map, ordered by `(hi, lo)`, so it is independent
  of assignment order. Equal listings produce the same fingerprint; any
  difference produces a different one.
- Scope is the mapping only. The field shape is already inside the canonical id
  (`types::canonicalTypeId` hashes, for a struct, the module namespace, the name,
  the explicit alignment, and each field's name and type), so covering it again
  would be redundant.
- Store it in the durable registry file (its identity) and in the artifact
  header (the snapshot identity of the build). Check it at trust boundaries:
  exchanging artifacts between builds or people (a different fingerprint is a
  hard error, never silent reuse with swapped tags) and the beta determinism
  gate (two clean builds must produce the same fingerprint).
- The fingerprint does not replace D3; it enforces it. A whole-registry
  fingerprint stored in each artifact goes stale as soon as another module
  introduces a new type, so incremental artifact validity stays a consistency
  check (the tags the artifact uses are unchanged), and fingerprint equality
  applies only at the trust boundaries above.

### D6 - `component`/`pod` canonical identity

- A `component` (the future `pod`) is C-compatible: its field order is layout and
  therefore identity, so its fields are hashed in declaration order. An ordinary
  `struct` keeps the size-then-name canonical order, independent of declaration
  order.
- The `component`/`pod` kind enters the hash, so it cannot collide with a
  same-named `struct` with the same fields.
- Today `types::canonicalTypeId` treats every `TypeKind::Struct` the same and
  `isComponent` never reaches `types::TypeIntern`, so this is a required change,
  not a description of current behavior.

## Considered Options

- **Keep source spellings in the symbol.** Rejected: it collides and is not
  target-safe.
- **Use the project-local `u32` tag in the symbol.** Rejected: the tag is an
  allocation artifact, not a stable identity.
- **Encode the whole registry fingerprint in every artifact and require
  equality on hydration.** Rejected: the registry is global and grows, so the
  fingerprint would go stale for unrelated modules; consistency plus
  trust-boundary equality is the correct split.
- **Hash a `component` in canonical order like a `struct`.** Rejected: it would
  let two C-incompatible layouts share one identity and one opaque tag.
- **Rely on the compiler to reorder `component` fields.** Rejected: a
  C-compatible component's layout is part of its contract and must not be
  reordered.

## Consequences

- Generic symbol identities are collision-free across owners and trait
  implementations, and independent of module compilation order.
- Cache hydration reads structured instantiation metadata instead of parsing
  symbol text; the instantiation identity is preserved as cache metadata.
- Runtime opaque tags are stable across cold/warm builds and module lifecycle
  changes, and survive disposable artifact cleanup.
- The beta publication gate adds focused regressions in
  `tests/test-hir-lower-modern.cpp`, `tests/test-cache.cpp`, and
  `tests/test-codegen.cpp`, plus registry order/lifecycle tests, and a
  component-vs-struct identity test.
- A target that cannot represent the chosen symbol encoding must be resolved or
  removed from the beta support matrix before the ABI is frozen.

## Related Documents

- [generic-abi-type-identity.md](../deltas/generic-abi-type-identity.md) for the
  delta this ADR finalizes.
- [0005-canonical-type-ids.md](0005-canonical-type-ids.md) for the canonical
  type id and the `canonical-any` registry.
- [0017-abi-lifecycle.md](0017-abi-lifecycle.md) for the ABI lifecycle.
- [zith-minusminus-beta-roadmap.md](../plans/zith-minusminus-beta-roadmap.md)
  for the release-blocking track.
