# Additional Zith-- Generics And Traits Findings

Date: 2026-12-23

## Result

No additional confirmed defect, test gap, unresolved contract ambiguity, or
documented-but-unimplemented Zith-- feature was established beyond the topics
already covered by the existing generics/traits audits. No issue title,
acceptance criteria, or new test target is warranted from this pass.

This is a bounded audit, not the complete beta Step 2 discrepancy table. The
local RAG search ran first for the canonical generic and trait contract,
implementation limitations, tests, and beta roadmap. OpenCodeRAG navigation
tools were unavailable. `memsearch` could not open its read-only database, so
it supplied no evidence. The existing
`generics-traits-beta-audit.md`,
`generics-traits-beta-queries.md`,
`generics-traits-secondary-audit.md`,
`generics-traits-unimplemented-survey.md`, and
`generics-traits-owner-pattern-sweep.md` were checked to avoid duplicating
their findings.

The local RAG searches covered generic trait bounds and applications,
generic function/type inference, documented unsupported features, trait
conformance and instantiation tests, pointer-argument dispatch, and beta Steps
2-6. The specifically excluded audit topics were not reconsidered as new
candidates.

## Remaining Contract Checks

- Generic trait applications and bounded calls are specified as distinct
  applications with static selection, substituted `Self` and trait arguments,
  and compatible method bounds (`docs/Zith--.md:232-246`). The implementation
  guide describes the same substitution and concrete target selection
  (`docs/Zith---implementation.md:429-440`), and status marks conformance and
  `implement` dispatch as working (`docs/impl-status.md:104-105`).
- Generic enum/union methods, trait implementations, and concrete
  monomorphization are part of the contract (`docs/Zith--.md:340-386`) and
  have focused implementation tests (`tests/test-enum-union-generics.cpp:78-129`).
- The pointer-field static-dispatch edge was checked because it is a separate
  generic route from pointer-owner support. The contract permits the canonical
  `*char` implementation (`docs/Zith--.md:226-230`). Its runtime regression
  instantiates `KeyHolder<T>` with `*char`, compiles and links, and checks the
  concrete implementation's result (`tests/test-codegen.cpp:1949-1972`).
  This is passing coverage, not a new candidate.
- Generic struct-literal inference has a focused lowering test
  (`tests/test-generics-mono.cpp:126-134`). Broader expected-result inference
  and its documentation discrepancy are already in the existing audit and
  were not reopened.

## Verification And Roadmap Disposition

Ran the focused registered CTest cases through the existing `build/` tree:

```sh
agent-run -t 900 -c 0 -- ctest --test-dir build -R \
  "test-trait-parser|test-trait-conformance|test-interface-satisfaction|test-generic-constraints|test-generics-mono|test-enum-union-generics|test-generic-hashmap|test-codegen" \
  --output-on-failure
```

```text
test-trait-parser
test-trait-conformance
test-interface-satisfaction
test-generic-constraints
test-generics-mono
test-enum-union-generics
test-generic-hashmap
test-codegen
```

All 8 passed. This is focused evidence only, not a full build or full-suite
result.

Step 2 is the relevant place to record compiler/spec/status discrepancies and
evidence for `Working` claims (`docs/plans/zith-minusminus-beta-roadmap.md:430-463`).
This pass found no additional discrepancy to enter. Steps 3, 4, and 5 cover
editor, standard-library, and onboarding routes respectively
(`docs/plans/zith-minusminus-beta-roadmap.md:609-628`,
`688-710`, `730-744`); no new issue from this pass blocks those routes. Step 6
still requires the full candidate suite, first-use tasks, pilot, and explicit
release gates (`docs/plans/zith-minusminus-beta-roadmap.md:798-852`). Those
global gates remain outside this focused audit.

The report does not change the contract or assign implementation work. The
canonical specification keeps Zith-- separate from Zith and states that
accepted design without implementation order does not itself change the
contract (`docs/Zith--.md:1486-1490`, `1555-1573`).
