# Generics And Traits Roadmap Gap Review

Date: 2026-12-23

## Result

No genuinely new documented-but-unimplemented or partial generic/trait
candidate affecting beta Steps 2-5 was found. The local docs RAG index was
refreshed and searched before checking the canonical specification,
implementation guide, status, roadmap, and existing generics/traits audits.
OpenCodeRAG navigation was unavailable. This review used the current dirty
worktree, not an approved beta candidate.

## Step 2: Existing Reconciliation, No New Candidate

The optional-coercion inference rules in the spec and implementation guide do
not describe all expected-result inference recorded in status. That
documentation reconciliation is already captured as an audit-only disposition
(`docs/impl-status.md:49`, `docs/Zith--.md:478-502`,
`docs/Zith---implementation.md:624-635`). See “Expected-result generic
inference documentation” in `docs/research/generics-traits-beta-queries.md`.
Alias-qualified generic bounds and whether optional/slice owners denote
blanket patterns also already have Step 2 contract dispositions, not confirmed
compiler defects
(`docs/research/generics-traits-beta-contract-review.md:1-33`,
`docs/research/generics-traits-owner-pattern-sweep.md:89-108`).

The roadmap requires a candidate-backed discrepancy row and an explicit
disposition for each status/public claim, including documented limitations
(`docs/plans/zith-minusminus-beta-roadmap.md:441-464`). This focused pass adds
no row and does not complete Step 2.

## Steps 3-5: Product Routes

No new editor or first-use blocker depends on a generic/trait feature: the
roadmap's editor and onboarding routes concern packaged editor capabilities
and the install/check/diagnostic/run journey
(`docs/plans/zith-minusminus-beta-roadmap.md:605-628,730-758,1387-1404`).
The known Step 4 evidence gap is already tracked: `std/memory`'s documented
`make`/`release` route needs runtime evidence through the stable facade;
coverage through `soon/memory` does not establish it
(`docs/research/generics-traits-beta-audit.md:149-170`). See “Stable
`std/memory` allocator free-function path” in
`docs/research/generics-traits-beta-queries.md`. This is not a new candidate.
Keep `soon/` and experimental modules outside stable beta claims, consistent
with the Step 4 maturity gate
(`docs/plans/zith-minusminus-beta-roadmap.md:687-730`).
