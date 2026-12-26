# Zith-- Generics And Traits Secondary Audit

Date: 2026-12-23

Scope: comparison of the canonical Zith-- specification and implementation
status with focused source and test evidence for bounds/conformance, generic
trait applications, imported generics, and `dyn Trait`/`dyn Interface`. No
focused test target was run during the original secondary review. Follow-up
verification ran `test-generic-constraints` and both archived CLI probes for
the imported generic trait-bound interaction, preserved in
[`reproducers/imported-generic-trait-alias.md`](reproducers/imported-generic-trait-alias.md).

## Findings

### Residual global scans in dynamic trait/interface lowering

The current ordinary method lookup is local-first and then follows visible
`Import` and `ModuleAlias` bindings (`src/sema/sema-method.cpp:9-66`). This
supersedes the earlier claim that `findMethodsForOwner` collects trait methods
from every loaded module.

Dynamic trait/interface lowering still searches all loaded modules to find
trait declarations, collect dynamic requirements, and select concrete or
default vtable methods (`src/sema/hir-lower-expr-value.cpp:1460-1480,
1550-1578,1590-1630`). Structural interface conformance also checks imported
interface declarations through the module set
(`src/sema/sema-method.cpp:760-792`). The implementation-debt note records
these remaining broad scans and says the visibility rule for defaults and
dynamic requirements is unsettled (`docs/implementation-debt.md:320-335`).

This is a confirmed scope limitation, not evidence of incorrect dispatch.
`test_imported_trait_qualified_call_in_populated_workdir` covers imported
conformance and qualified calls, but not unrelated-module candidates in
dynamic dispatch (`tests/test-interface-satisfaction.cpp:249-292`).
Treat it as a Step 2 disposition unless an advertised beta route reproduces
lookup leakage or failure.

### Imported generic trait application through a caller bound

Focused tests cover the pieces separately: local generic-trait substitution,
forwarding, and distinct applications (`tests/test-trait-conformance.cpp:125-176`),
local generic-bound acceptance (`tests/test-generic-constraints.cpp:88-100`),
and local runtime dispatch through `T: Convert<i32>` /
`T: Convert<bool>` (`tests/test-codegen.cpp:1973-1999`). Imported generic
functions and runtime types are tested separately
(`tests/test-generic-hashmap.cpp:99-114`,
`tests/test-codegen.cpp:1407-1461`). None combines an imported generic trait
application with a caller generic bound.

This combination is within the stated beta surface: the spec says a concrete
`Convert<A>` is distinct and `T: Convert<i32>` selects it
(`docs/Zith--.md:222-227`); the implementation guide says sema preserves
`Trait<A>` through generic calls (`docs/Zith---implementation.md:429-438`).
Status marks qualified imported type access and generic bounds **Working**
(`docs/impl-status.md:46,73`), and generic trait conformance plus
application-selected bound dispatch **Working** (`docs/impl-status.md:104-105`).

The preserved two-module runtime probe uses `T: Convert<i32>` through the
direct `from lib` form, and returns zero. With `import lib as cv` and
`T: cv.Convert<i32>`, sema reports E2001 at `cv.Convert` ("names no public
type"), followed by E3009 for the resulting error bound. Thus direct
imported-name use succeeds, while the alias-qualified bound form has a
narrowly reproduced failure against the documented qualified-type surface.
This does not show that all imported generic trait applications fail. See
[`reproducers/imported-generic-trait-alias.md`](reproducers/imported-generic-trait-alias.md)
for source files and exact commands.

### Other bound and conformance coverage

The status claims that `T: A + B` bounds are enforced and that generic trait
applications are checked after substituting trait arguments and `Self`
(`docs/impl-status.md:49,73,104`). Focused tests cover accepted and rejected
bounds, multiple bounds, method visibility through bounds, exact/weaker
implementation method bounds, and rejection of stronger bounds
(`test_trait_bound_accepts_conforming_type`,
`test_trait_bound_rejects_nonconforming_type`,
`test_multiple_bounds_all_evaluated` in
`tests/test-generic-constraints.cpp:88-134`;
`test_trait_method_equal_generic_bounds_conform`,
`test_trait_method_weaker_generic_bounds_conform`,
`test_trait_method_stronger_generic_bounds_fail` in
`tests/test-trait-conformance.cpp:220-268`). These tests establish their local
cases; imported generic trait-bound behavior is summarized above.

## Intentional Limits

- `dyn Trait` and `dyn Interface` expose methods only. Interface fields remain
  usable on concrete values and through generic interface bounds, while
  `dyn` field access is intentionally rejected with `E3001`
  (`docs/Zith--.md:283-287`, `docs/impl-status.md:102`,
  `docs/Zith---implementation.md:335-343`; negative coverage:
  `test_dyn_interface_field_access_is_rejected` in
  `tests/test-codegen.cpp:2352-2367`). Positive runtime coverage exists for
  both dynamic traits and interfaces
  (`test_dyn_trait_method_dispatch_runtime` and
  `test_dyn_interface_method_dispatch_runtime` in `tests/test-codegen.cpp:2064-2134`).
- Generic pointer (`*T`) and fixed-array (`[N]T`) owners are outside this
  iteration except for the canonical `*char` owner
  (`docs/Zith--.md:213-219`). Do not file these exclusions as defects without
  changing the approved language surface.

## Issue Drafts

### Define dynamic trait/interface lookup visibility

**Title:** Define dynamic trait/interface visibility before removing global scans

Agree on which imported trait defaults, dynamic requirements, and concrete
vtable methods are visible from a call site. Then replace the remaining
all-module dynamic-lowering paths with visibility-aware lookup. Add
populated-workdir tests with unrelated loaded modules that preserve valid
local/imported dispatch and prove unrelated declarations cannot supply
requirements or methods. This extends the existing debt at
`docs/implementation-debt.md:320-335`; do not reopen the separately resolved
ordinary imported-conformance bug without new reproduction.

### Cover imported generic trait applications

**Title:** Add cross-module coverage for generic trait applications and bounds

Add a focused multi-module test importing a generic trait or generic
implementation, then instantiate a caller bound such as `T: Convert<i32>`.
Where supported by the intended import contract, include two applications
(`Convert<i32>` and `Convert<bool>`) and a default-method case so the test
distinguishes correct application selection from name-only trait lookup.
Keep the direct-import passing case as a regression test. The alias-qualified
`cv.Convert<i32>` failure is reproduced above; do not generalize it beyond that
spelling without clarifying whether qualified trait bounds are part of the
import contract.

Neither draft was published externally.
