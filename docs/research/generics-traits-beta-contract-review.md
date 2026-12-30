# Generic Traits Beta Contract Review

Date: 2026-12-23

## Conclusion

Neither exact spelling is settled by the current primary documents as an
approved beta-candidate behavior. Alias-qualified generic bounds are not
explicitly promised or excluded. The spec more strongly suggests optional and
slice owner patterns, but does not define whether `T` there binds a blanket
implementation pattern. Both need a Step 2 disposition; neither should be
treated as a confirmed compiler defect from these documents alone.

## Findings

### Alias-qualified generic trait bound

The spec's **Parâmetros e Self** trait-application passage says that a bound
`T: Convert<i32>` selects that exact application. It does not show an imported
trait or an alias-qualified bound. Its **Imports Platform-Specific** section
documents path resolution for `import foo`, not the combination of module
aliases and generic trait bounds (`docs/Zith--.md:232-247, 1418-1454`).

The status table separately marks `import path as name` and qualified access
in types as working, and says generic `T: A + B` bounds are enforced. The
implementation guide describes preservation and dispatch for `T: Trait<A>`,
without discussing qualified trait names in bounds
(`docs/impl-status.md:46, 73, 172-176`;
`docs/Zith---implementation.md:429-438`). These separate claims do not
establish that `T: cv.Convert<i32>` is part of the beta contract.

**Step 2 disposition:** keep this as an unresolved contract-scope row, not a
confirmed regression and not an exclusion. On the approved candidate, decide
whether qualified imported types are intended to work in generic bounds. If
yes, record a passing cross-module regression; if no, document the boundary.
The roadmap requires the discrepancy and decision to be recorded and the
`Working` claims to have evidence (`docs/plans/zith-minusminus-beta-roadmap.md`,
**2. Reconcile The Specification, Status, And Compiler**, actions 1-4,
lines 423-449).

### Blanket optional and slice owners

The spec's **Parâmetros e Self** passage explicitly lists `?T` and `[]T` as
possible `implement` owners, while the following text says generic pointer
owners `*T` are outside this iteration. This is affirmative evidence for
optional/slice owner patterns. However, the examples instantiate only
`?char` and `[]char`; the passage does not define `T` as a pattern binder or
show a blanket `implement ?T` / `implement []T` declaration
(`docs/Zith--.md:193-230`).

The implementation guide says the parser accepts concrete optional and slice
owners such as `?char` and `[]char`, and describes generic `implement` blocks
in the context of named generic types. It does not explicitly confirm
standalone blanket optional/slice owners. Status likewise records generic
implementations and generic trait applications, but no blanket-owner case
(`docs/Zith---implementation.md:415-438`;
`docs/impl-status.md:49, 105`).

**Step 2 disposition:** unresolved for the exact blanket syntax. Preserve the
spec's explicit `?T` / `[]T` wording as evidence of intended support, but
clarify whether it denotes a pattern that binds arbitrary element types or
only illustrative type notation. Verify the resolved meaning against the
approved candidate. If blanket patterns are intended, record that behavior
and its evidence; otherwise narrow or clarify the spec. Concrete-owner
examples alone do not settle this.

## Evidence Boundary

The roadmap says Step 2 must recheck status against an approved candidate and
must not use the current dirty checkout as candidate evidence
(`docs/plans/zith-minusminus-beta-roadmap.md`, **Current Review Snapshot**,
lines 44-52; **Planning Estimate**, lines 895-910). This review checked the
four primary documents for contract wording only. It did not run compiler
probes or tests, and makes no claim about behavior on an approved candidate.
