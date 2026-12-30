# Additional Zith-- Generics And Traits Survey

Date: 2026-12-23

Scope: additional documented-but-unimplemented or weakly-tested generics,
traits, trait applications, and inference candidates not listed in
`generics-traits-beta-audit.md`, `generics-traits-beta-queries.md`, or
`generics-traits-secondary-audit.md`. Repository RAG searches were used before
source inspection. The original survey did not run compiler probes or tests.
On 2026-12-23, a follow-up run of the existing `test-generic-constraints`
binary confirmed the current diagnostic sequence described below.

## Finding

### Intentional exclusion, with a narrow evidence gap: constraints inferred from use

**Classification:** Inferring a trait bound from a generic method use is
intentionally excluded from Zith--, not a confirmed defect. The remaining
evidence gap is that the existing negative test checks only that compilation
fails, not that it fails for the intended missing-bound diagnostic.

`docs/03-type-system.md:326-334` sketches implicit constraints inferred from
usage. The Zith-- constraint implementation contract instead says that method
lookup on a generic parameter is limited to its declared bounds, and explicitly
puts constraints inferred from usage out of scope
(`docs/plans/archive/traits-interfaces-step-05-constraints.old.md:28-36`).
The active Zith-- spec documents explicit `T: Trait` bounds and their
application-selected behavior (`docs/Zith--.md:226-243`). Current status marks
generic instantiation and generic parameter lists working, including explicit
bound checking (`docs/impl-status.md:49,73`); the trait/interface status is
working for conformance (`docs/impl-status.md:104-105`).

The paired test seams are `test_trait_bound_accepts_conforming_type` and
`test_method_only_visible_with_bound` in
`tests/test-generic-constraints.cpp:88-100,136-149`. The positive case uses an
explicit `T: Printable` bound. The negative case omits it but currently asserts
only `!r.ok`, so it would also pass for an unrelated failure. The focused test
run reports `E2006` (`unknown field 'print' on generic parameter 'T'`),
followed by `E2007` (`callee is not a function`); it does not report `E3001`.

**Roadmap disposition:** F-29 is marked Working for generic trait/interface
constraints (`docs/roadmap.md:40,124`). Treat implicit-bound inference as
outside that completed scope. The beta roadmap's Step 2 requires a
candidate-specific discrepancy/evidence record for Working claims
(`docs/plans/zith-minusminus-beta-roadmap.md:430-453`); record the boundary
there if relevant, not as a new implementation issue. Any future support for
inferred constraints needs a separate scope decision.

**Proposed test/acceptance criteria:** Strengthen
`test_method_only_visible_with_bound` to require the primary `E2006` at the
generic method use, and decide whether the follow-on `E2007` should be
suppressed as a cascade. If retained, it must not obscure the primary error.
Keep `test_trait_bound_accepts_conforming_type` passing. Do not infer a bound
from the concrete `Point` argument at `log<Point>(p)`; enabling that behavior
requires an approved change to the Zith-- contract and roadmap.
