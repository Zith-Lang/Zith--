# Documentation Reconciliation Audit

Date: 2026-12-27 (passes dated 2026-12-28 are appended below)
Status: in progress
Revision baseline: `35c5e653808586e3992ea63dedc345f5a9a55366`

This audit reconciles documentation in the current repository checkout. It is
not a beta release audit and does not certify compiler behavior. The baseline
worktree contains pre-existing unstaged edits in
`docs/deltas/generic-abi-type-identity.md` and `stdlib/soon/string.zithm`.
Those edits are user-owned and are not included in the baseline revision.

## Scope

The Markdown inventory is the output of:

```text
agent-run -t 30 -c 50 -- rg --files -g '*.md' -g '!build/**' -g '!build-*/**'
```

The additional reference-artifact inventory is the output of:

```text
agent-run -t 30 -c 50 -- rg --files docs
```

The audit covers all Markdown files discoverable by the first command and all
reference artifacts under `docs/`. Generated build trees are excluded.
Markdown content is assigned to a coverage cohort below. A cohort remains
pending until its files and active references have been reviewed. Examples,
reproducers, scheduler task templates, and test instructions are classified by
their role. They are not automatically language specifications.

The repository's sibling website, LSP, and extension checkouts are not part of
this filesystem inventory. Local reviews that cite them remain historical
evidence unless their revisions are independently available and checked.

## Authority Map

| Concern | Owner | Boundary |
|---|---|---|
| Zith-- language semantics | `docs/Zith--.md` | Normative Zith-- language contract. |
| Current compiler support | `docs/impl-status.md` | Current support status, distinct from design intent. |
| Implementation mechanics | `docs/Zith---implementation.md` | Describes how the compiler implements and verifies the contract. |
| Zith language design | `docs/Zith-spec.md` and `docs/02-*.md` through `docs/21-*.md` | Separate sibling-language contract. These files do not establish Zith-- behavior. |
| Domain vocabulary | `CONTEXT.md` and `GLOSSARY.md` | `CONTEXT.md` defines repository and sibling-language terminology. `GLOSSARY.md` identifies itself as full-Zith terminology, not a Zith-- contract. |
| Accepted design decisions | Applicable accepted files in `docs/adr/` | Bind only their stated language and feature scope. Implementation status remains in `docs/impl-status.md`. |
| Feature-level contracts | Files in `docs/specs/` | Apply only to their stated feature and status. |
| Compiler planning | `docs/roadmap.md` and active `docs/plans/` | Track intended work, not current support. |
| Beta readiness | `docs/plans/zith-minusminus-beta-roadmap.md` | Defines beta evidence and release gates. A local audit does not satisfy candidate gates. |
| Engineering gaps | `docs/implementation-debt.md` | Tracks debt and limitations, not a competing language specification. |
| Proposed changes | `docs/deltas/` | Review material, not a second source of truth. |
| Research and local issue dossiers | `docs/research/` | Evidence and decision proposals. They do not resolve contract questions by themselves. |
| Repository memory | `memory/` | Keeps non-obvious implementation facts and pointers. It should not duplicate normative contracts. |
| Tests, examples, fixtures, and changelog | Repository-local respective paths | Provide evidence, usage material, or history. Their claims must link to the appropriate owner. |
| Archived records | `archive/`, `docs/archive/`, `docs/plans/archive/`, and archived deltas | Historical material. Preserve it and ensure active indexes do not present it as current authority. |

The authority map follows the repository instructions, `docs/agents/domain.md`,
the current status preamble, `memory/README.md`, and the explicit scope
statements in the canonical specifications.

## Coverage Ledger

The inventory was collected at the revision above. The entries below assign a
review state to every matching path cohort. Files in a pending cohort are not
claimed as reviewed.

| Path cohort | Intended role | State |
|---|---|---|
| `AGENTS.md`, `CONTEXT.md`, `GLOSSARY.md`, `README.md`, `CONTRIBUTING.md`, `CHANGELOG.md` | Repository guidance, identity, vocabulary, onboarding, and history | Authority sources partially inspected; factual reconciliation pending |
| `docs/Zith--.md`, `docs/Zith---implementation.md` | Core Zith-- contract and implementation guide | Read in full (contract 1-1582, implementation 1-907). Probe cross-check partial (pass 2026-12-27 "Já implementado" probes: defer, unique, lend, #[test], void value statement (conflict), dyn example from the contract, E2024 bound): Bindings, Parameters and Self, Return Inference, Macros, Diagnostics, Platform imports, Control Flow, Types, Ownership, Opaque tags, module ABI. HIR and Codegen sections checked by code reading only. Open items listed in the conflicts register |
| `docs/impl-status.md` | Current support status | Partial: rows cited by the passes checked; full "Já implementado" cross-check pending |
| `docs/Zith-spec.md`, `docs/[0-9][0-9]-*.md`, `docs/archive/**` | Separate Zith design and historical aggregate | Scope boundary confirmed; full chapter/archive link review pending |
| `docs/adr/**`, `docs/specs/**` | Accepted, proposed, superseded, and feature-scoped decisions | Status inventory collected (78 ADRs, 8 specs). Pass 2026-12-28: 10 ADRs lack a `Status:` line (format gap, see last pass); ADR-0036 vs `AGENTS.md` LLVM claim recorded as conflict 31. Pass 2026-12-27: ADR-0010 and ADR-0075 (`proposed`) compared with the register entries, not with the code; ADR-0055 ("implementation pending") and ADR-0061 ("implementation partial", matching `impl-status.md:98`) checked; ADR-0062 ("implementation pending") confirmed by probe: `fn f<Ts...>(args: Ts)` is rejected by the parser with `E0001`/`E2010`. Specs: `pipeline-control-flow-stages`, `variadic-macros-and-defer`, `iteration-api` (subset, matches `impl-status.md` rows), `wasm-playground-interactive-input` (accepted) read for status. Gap, not conflict: `generic-trait-dispatch-for-pointer-arguments` is "implemented" but has no test or source reference and no `impl-status.md` row. `abi-lifecycle` (draft) read: a four-state process doc with no compiler-facing promise. `generic-operations` (draft) sampled: `ADR-0072` is `accepted` while its spec is `draft`; `docs/Zith-spec.md:46` describes `$name` register bindings; the compiler rejects `let $r` with `E0001`, consistent with the post-beta, not-implemented status; gap, not conflict: no `impl-status.md` row. Pending: ADR status-label governance and the bodies of the remaining accepted ADRs |
| Other `docs/*.md`, `docs/agents/**`, `docs/concepts/**` | Reference, navigation, policy, and agent guidance | Pass 2026-12-27: `docs/agents/domain.md` points to root `CONTEXT.md` and `docs/adr/`, both present (`CONTEXT-MAP.md` absent, optional); `implementation-protocol.md` paths resolve (`sequentia` skill and script exist); `concepts/` checked by `check-concepts.py`. `CONTEXT.md` `Zith-- interface` vs `dyn Interface` term recorded as a conflict. `CHANGELOG.md` cites `examples/linked-list.zithm`, removed in `4b8b55e0` (history gap, not rewritten). Link sweep over 61 files: all relative Markdown links resolve. Gaps: 34 absolute links to `/home/diogo/Zith/...` (sibling checkout path, not this tree) in 6 files, and one target `scripts/memsearch-mcp.env.example` missing in both trees (`docs/memsearch-mcp.md`). Bodies pending |
| `docs/plans/**` | Active and archived plans and Sequenta records | Status lines of 72 files read. Pass 2026-12-27: `defer-drop` (superseded) consistent with ADR-0055 and its cross-references; `imported-generic-hashmap` (complete) verified: `examples/hash-map.zithm` passes `check`; `optional-dyn-receiver` (complete) says its only red test is an in-progress `soon` scalar-math test, but no such CTest exists in the 56 registered tests (stale text, not a contract conflict); `vm-v2` (conforming) not probed. Bodies of most files not read; probes pending for `vm-v2`, `wasm-playground-*` (`variadic-macros-and-defer` basic forms and `defer` VM parity checked) |
| `docs/research/**` | Audits, evidence, local issues, and reproducer documentation | Thirty open decisions in the register (counts updated 2026-12-28: decisions 28 to 30 are imported trait conformance, the full-Zith NRA spec versus ADR-0065, and the branch protocol `forkCount` section), plus two stale references (count corrected 2026-12-27; the 27th is the `std = "bundled"` dependency entry, added in the 2026-12-27 plans pass, after adding the ADR-0010, `c/...`, and generic ABI delta entries); all eleven "needs-triage" dossiers now link back to it; full review of other research notes pending |
| `docs/deltas/**` | Proposed changes to canonical sources | Pass 2026-12-28: both active delta targets exist (`docs/Zith--.md#globals`, `#objetivo`); archived `share-sync-lifecycle` target exists (`soon-thread.md#sharing-wrappers`). Pass 2026-12-27: 2 active deltas read with targets (`example-globals-cross-reference`: draft, cross-reference only; `generic-abi-type-identity`: review, its `impl-status` and `Zith--.md#objetivo` text is stale against ADR-0066, recorded as a conflict). Archived deltas and the rest of the targets pending |
| `docs/lsp-ide-api.schema.json` and other non-Markdown `docs/**` artifacts | Machine-readable reference contracts, fixtures, or assets | File inventory collected; classification and owner alignment pending |
| `memory/**` | Implementation knowledge and authority pointers | Index conventions inspected. Titles of all 59 notes read. Read and checked: `vm-v2-state` (one stale sentence corrected), `comptime-contextual-inference` (paths and `Ok`/`Err` checked against source and `stdlib/soon/result.zithm`), `stdlib-c-fs`, `wasm-playground-asyncify-input` (JS-layer only, compatible with the plan). Pass 2026-12-27 read bodies of `agent-scheduler`, `agent7-formatter-build`, `audit-cleaning`, `build-c-compile`, `cinterop-c-globals-not-imported`, `cinterop-foreign-enum-broken`, `cross-language-benchmarks`, `discord-mcp`, `docs-deltas`, `execution-ir-drawing`, `flat-containers-cache`, `full-zith-capability-effect-contracts`, `generic-operations`, `idea-lifecycle`, `lexer-dots-no-inc`, `lexer-string-escapes-octal`, `lsp-vscode-folding`, `monolith-splits`, `named-blocks-scope-marker`, `nia-design`, `nra-design`, `parser-depth-limit`, `pipeline-control-flow-stages`, `release-install-layout`, `sanitizer-ci`, `session-arena-lifetime`, `source-extension-zithm`, and status-bearing notes from `stalin-debug` through `writing-user-voice`. Paths and symbols cited there were checked against the tree: missing paths are the `src/ir/` v1 tree (archived, as the note says), and `test-sema` is missing as recorded. Not verified: `lsp-vscode-folding` and `discord-mcp` depend on checkouts outside this repo (`/home/diogo/zith-lsp`, `~/discord-mcp`). Remaining notes whose bodies were only sampled by status grep: `stdlib-allocator-ownership` (receiver-invalidation claim not probed), `stdlib-io-format`, `stdlib-imported-generics`, `stdlib-soon-modules`, `test-command-coordination`, `vm-v2-drawing`, `wasm-strict-warnings`, `weak-identity-and-atomic-writers`, `sema-nonnull-narrowing`, `sema-generic-union-void`, `tests-and-defer-codegen`. |
| `scripts/**.md` and `scripts/**/*.md` | Tool and agent-scheduler instructions/templates | Partially reviewed: usage-monitor README and agent-scheduler template commands checked; template bodies beyond commands not read |
| `tests/**.md` and `tests/**/*.md` | Test usage and corpus instructions | Partially reviewed: `tests/soon/README.md` checked against the directory layout; no other `tests/**` Markdown found |
| `examples/**.md` and `examples/**/*.md` | Example navigation and usage | Partially reviewed: `examples/test-command-demo/README.md` checked against flags and files |
| `benchmarks/**.md` and `benchmarks/**/*.md` | Benchmark methodology and result interpretation | Reviewed: `benchmarks/cross-language/README.md` checked against `run.py` and CMake |
| `archive/**.md` and `archive/**/*.md` | Historical project and Sequenta records | Pass 2026-12-28: contents listed, no active index presents them as authority, `src/ir/` absent as stated. Gaps recorded in the pass (no README, absolute paths in `scripts/agent-scheduler/README.md`). Individual archived files not re-read |

The inventory also contains non-Markdown plan state files and source examples
under `docs/`. These are classified with their owning plan, test, or reproducer
cohort rather than treated as prose. Each cohort will be narrowed to exact file
dispositions as it is reviewed.

## Findings So Far

1. `docs/spec-status-discrepancy-table.md` is explicitly the
   2026-11-24 audit baseline at compiler revision `29444d4e`. It is historical
   evidence, not the current Step 2 reconciliation.
2. The expected-result generic inference mismatch is already recorded in
   `docs/research/local-issues/open-contract-conflicts.md`. Keep it open until
   its owner decides whether that behavior belongs in the canonical Zith--
   contract.
3. The named-block `break name;` behavior has an explicit post-beta disposition
   in ADR-0074 and the canonical specification. It is not an unresolved
   contract conflict.
4. The local issue README distinguishes unresolved decisions from evidence-only
   tasks and unpublished local tests. Keep those categories separate in the
   final register.
5. The current inventory includes local reviews of website claims, but the
   website checkout is not in this workspace. Do not describe those historical
   findings as freshly verified external documentation.
6. The user's unstaged generic-ABI delta is being revised independently. This
   audit does not stage, overwrite, or commit that file.
7. `docs/impl-status.md:49` records expected-result generic inference in
   addition to optional-coercion inference. The canonical specification and
   implementation guide sections at `docs/Zith--.md:488-512` and
   `docs/Zith---implementation.md:624-635` do not describe the result-context
   behavior. This is already tracked by
   `docs/research/local-issues/expected-result-generic-inference.md` and the
   open-contract register; keep it open and do not duplicate the issue or edit
   the contract before an owner decision.
8. `docs/adr/0017-abi-lifecycle.md` and
   `docs/adr/0072-generic-operations-and-register-sigil.md` are accepted
   full-Zith decisions whose referenced specs still say `Status: draft`.
   The sampled lifecycle text describes the four states and repository gates;
   the sampled generic-operations decision and spec both delimit that surface
   to full Zith, and the beta roadmap excludes it. No direct semantic
   contradiction was found in those passages. The label mismatch remains an
   unresolved governance question: the ADRs do not state which subset of each
   draft is signed or define when the referenced spec may remain draft. Do not
   change either status label without a complete promise-to-spec comparison
   and a clear owner rule.
9. The full-Zith NRA conflict between proposed ADR-0065 and accepted
    ADR-0026/0034/0041 is explicitly described in
    `docs/research/amortized-resource-model.md:6-32` as unresolved, with the
    proposal not superseding accepted decisions. `docs/nra-spec.md` labels NRA
    as draft full-Zith design and distinguishes it from Zith-- SRA. This is not
    a new Zith-- contract conflict; verify its supporting-document references
    without treating ADR-0065 as accepted.
10. The canonical iteration contract and `docs/specs/iteration-api.md` require
    `next(self: lend Self): ?T`, and status and tests use that receiver mode.
    The implementation guide, the implemented-feature summary in
    `docs/Zith--.md`, and ADR-0012 used the shorter `next(self)` spelling. They
    now use the explicit canonical form; no iteration semantics or test
    assertions changed.
11. `memory/branch-protocol-draft.md` incorrectly grouped
    `docs/07-memory-model.md` with the branch-protocol draft as if it reflected
    the same surface. The chapter itself labels sections 7.3-7.5 and 7.8 as
    earlier ownership material and identifies `docs/nra-spec.md` as the current
    full-Zith NRA source. The memory pointer now separates the thread material
    in chapters 10 and 04 from the ownership chapter.
12. The `docs/impl-status.md` rows for words, contexts, and macros
    (`158-167`) agree with the current-status banners and scope notes in
    `docs/15-macros.md`, `docs/16-words.md`, and the related roadmap section:
    macro expansion is the implemented Zith-- surface, while word/context
    behavior remains unsupported or parse-skipped. This is a document-level
    comparison only; it does not independently revalidate parser behavior.
13. The apparent generic-instantiation / Comptime-Solve conflict is a naming
    and staging distinction, not a Zith-- contract conflict. The canonical
    scope boundary in `AGENTS.md` separates Zith-- from the full-Zith design
    in `docs/Zith-spec.md`. In the implementation,
    `CompilationSession::semaStage()` attaches and runs generic instantiation,
    `solveStage()` remains a compatibility stub, and `lowerStage()` runs the
    HIR-based compatibility solver after lowering
    (`src/session/compilation-session.cpp:259-316,600-711`). The README had
    also presented the status inventory as an execution trace, listed the
    standalone formatter command as a build stage, and described Solve as
    compile-time work. README, AGENTS, and the status table now distinguish
    those boundaries. The expected-result inference
    specification gap remains separately open as recorded above.
14. The accepted return-inference rule in ADR-0052 was present in
    `docs/impl-status.md` and `docs/Zith---implementation.md` but missing from
    the canonical `docs/Zith--.md`. The spec now states tail-expression and
    `return` unification, `void` for bodies without a value, the recursion
    restriction, `E3002`, and the explicit-annotation requirements for `union`
    and `dyn` returns. Focused tests exist, but this documentation audit did not
    run them. Numeric citations to later sections of `docs/Zith--.md` in
    supporting research files still need review; historical baselines remain
    unchanged.
15. `docs/05-functions.md` says its function-kind table describes Zith-- but
    described `const fn` as parsing in progress. The canonical spec and status
    say the parser rejects it. The table now records that boundary. Other
    content in this Zith chapter has not been reconciled by this finding.
16. The `async fn` status note attributed a full-Zith NRA rationale to Zith--,
    although the canonical specification identifies SRA as the analysis used
    by the main compiler. The status now limits the NRA rationale to the
    full-Zith design, and the concurrency chapter's status banner separates
    implemented Zith-- behavior from that design. This is a resolved scope
    clarification, not an open contract decision; the reserved-token behavior
    itself was not retested.
17. The implementation guide's SRA section said `NRA` for the analysis that
    suppresses facts on `volatile` slots. The surrounding section and canonical
    Zith-- contract identify this implementation as SRA, so the guide now uses
    `SRA`. This is an unambiguous terminology correction.
18. ADR-0054 accepts anonymous state literals for the Zith-- iteration, but the
    canonical state-machine section describes named states and says that
    `state(params): ret` values refer to real state declarations. The
    status row likewise describes named declarations and computed state values
    without the literal form. The implementation guide has no state-machine
    behavior section; its only state-machine mention is a test-inventory note.
    The canonical spec now records ADR-0054 in its accepted-design section, and
    the status explicitly excludes those literals from its implementation
    claim. The ADR sets the design, so no owner-decision conflict is added;
    implementation support remains unverified and is not inferred from the
    ADR or this documentation reconciliation.

No other documentation area is marked reconciled until its coverage-ledger
state is updated with inspected files and findings.

## Core Reconciliation Progress

The central status audit is still incomplete. This checkpoint records
dispositions found so far and prevents them from being mistaken for a complete
row-by-row review.

| Status area | Current disposition | Remaining work |
|---|---|---|
| Compiler pipeline, `docs/impl-status.md:37-52` | README, AGENTS, the implementation guide, and `memory/sra-hir-boundary.md` agree that the pipeline diagram is conceptual: formatting is standalone, generic instantiation runs during Sema, Solve remains a stub, the HIR compatibility solver runs after lowering, and the frozen Zith-- SRA slice precedes HIR. The separate Zith design's future generic-instantiation narrative is not authority for Zith--. The Nov. 24 discrepancy table is historical evidence only. The expected-result inference gap and indexing-contract question are already represented in the open register. | Continue row-by-row status reconciliation outside the pipeline table. Treat historical tests as coverage leads only; codegen and cache runtime claims have not been verified in this audit. |
| Function/binding subset, `docs/impl-status.md:65-81,100-101` | Named functions, destructuring, call-result statements, test intrinsics, generic declarations, state functions, return termination/inference, raw/extern functions, bindings, alignment, and function values were compared with the canonical spec, implementation notes, and applicable ADRs. The accepted return-inference rule was added to the canonical spec; the `const fn` boundary in the supporting function-kind table now matches the status and parser notes. The test contract aligns with ADR-0045; anonymous functions and raw-call markers align with ADR-0051/0059. F-33 records overload selection by arity and parameter types, while the canonical Zith-- spec lists `E2007`/`E2008` without the detailed selection contract. `docs/05-functions.md:100-145` supplies such rules, but `docs/Zith-spec.md:119-135` excludes that Zith chapter as authority for Zith--; the scope decision is now recorded in `open-contract-conflicts.md` and `function-overload-selection-contract.md`. Historical test references are coverage leads, not current runtime verification. | The direct function/binding comparisons are recorded. Overload selection remains an owner decision about whether the detailed Zith chapter rules apply to Zith-- or need an independent canonical contract. Focused compiler tests were not run; the separate expected-result generic inference discrepancy remains open in the existing register. |
| Types, indexing, and packs, `docs/impl-status.md:84-109,127-132` | The canonical spec has an array-to-slice and `raw` slice/pointer-indexing example under explicit alignment, but no prose clause defining checked indexing's optional result or the unchecked semantics. `Bindings` and pack-call expansion are specified; named pack types, positional pack indexing, and pack-to-named-pack coercion are not fully covered by those sections. The `also` pack-borrow rule is stated in the spec and ADR-0061 but marked incomplete by status and the implementation guide; its beta-scope disposition already exists in the open-conflict register. These remain documentation/scope dispositions, not verified implementation defects. | Continue the row-by-row type/expression comparison, locating direct normative anchors for checked indexing and named-pack behavior or recording their absence. Keep the `also` question in its existing register entry. No runtime evidence was rerun. |
| Range literals, membership, and contextual bound inference, `docs/impl-status.md:133-134` | The status agrees with the canonical range/`in` contract (`docs/Zith--.md:669-695`), implementation notes (`docs/Zith---implementation.md:792-814`), and accepted ADR-0012/0069. The sources distinguish `Contains` membership from `Iterator`, preserve raw bounds and open-end flags, and define one-bound contextual integer inference, default `i32` for two unsuffixed bounds, and representability limits. The status's boundary-coverage statement is documentary evidence only; this audit did not rerun those tests or compiler behavior. | No contract conflict found in this subset. Continue the remaining expression rows, especially casts, optional extraction, struct-field access, and layout/canonical-type intrinsics. |
| Language features, `docs/impl-status.md:63-201` | The named-block rows distinguish immediate scope markers from post-beta `break` and deferred blocks; this matches the recorded ADR-0074 disposition. The words/contexts/macros rows at `158-167` agree with the current-status banners in docs 15/16 and the roadmap. The range/`in` subset at `133-134` now has a separate contract comparison above. These are document-level comparisons, not fresh compiler verification. | Compare remaining rows for types/traits/qualifiers, expressions, module imports and visibility, and the full-Zith-only boundary entries with their matching spec sections, implementation notes, and applicable ADR/spec decisions. |
| Module-depth visibility, `docs/impl-status.md:180` | The canonical spec says field `mod(N)` uses the same meaning as declaration `mod(N)` (`docs/Zith--.md:1164-1177`), and the status claims depth visibility applies to declarations and struct fields. Current parser evidence supports `mod(N)` only for struct fields: the top-level `mod` branch in `src/frontend/ast-lowerer.cpp:610-615` consumes only the keyword, while `src/frontend/frontend-decl.cpp:960-1009` parses and stores a field depth. `PerModuleSema::fieldVisible` consumes that field metadata (`src/sema/sema-index.cpp:482-511`). Existing frontend coverage checks bare top-level `mod` and field depths, not declaration depth (`tests/test-frontend.cpp:1548-1558,1918-1946`). The implementation guide describes field depth as following declaration depth but its parser inventory names only field syntax (`docs/Zith---implementation.md:49-52,268-271`). This is a confirmed status/implementation mismatch, not yet a compiler defect. The intended contract remains an owner decision tracked in [the open register](local-issues/open-contract-conflicts.md#module-depth-visibility) and [its dossier](local-issues/module-depth-visibility-contract.md). No behavior test was run in this audit. | Resolve that owner decision, then align the canonical spec, status, implementation guide, and memory note; add focused coverage if declaration depth is intended. Continue the remaining status rows independently. |
| Control-flow subset, `docs/impl-status.md:140-159` | The earlier checks align for labeled loop exits, `defer`, pipeline control stages, and immediate/deferred named blocks; `break name;` remains post-beta under ADR-0074. This pass compared `when`/`match` and the loop forms: `(f is Member)` narrowing is explicit in the canonical contract at `docs/Zith--.md:1273`; final-default syntax is specified at `645-664`, and implicit function completion names `when` with a default at `1501`. These support the status claim that value-producing `when` requires exhaustivity, also referenced as ordinary exhaustivity by ADR-0070, although the standalone value-expression rule is not stated directly. The canonical spec gives both three-clause spellings at `825-827`, but the `continue`-runs-step ordering appears only in status. The canonical iterator API specifies `?T` at `748-754`; `??T` is listed in the implemented/proven summary at `1494-1497` and described in detail by the guide at `786-792`. Legacy `{ T, End }` is explicitly transitional in status and guide, not described as the canonical protocol. No contradictory normative claim or matching open owner decision was found. The status/guide/test references are not fresh compiler verification. | Keep these as coverage/clarity gaps, not implementation defects: decide during the remaining core-row pass whether the value-exhaustivity and `continue` ordering rules need direct normative wording, and keep the legacy protocol identified as compatibility rather than canonical API. Continue the remaining status rows; do not mark cited historical tests as rerun. |
| Supporting decision/spec sample, ADR-0017/0072 | Sampled text preserves full-Zith scope for generic operations and shows no direct semantic conflict. Both referenced specs remain draft while their ADRs are accepted; the signed subset and status-transition rule are not explicit. | Complete the promise-to-spec comparison and record the owner rule; do not infer acceptance of every draft clause or alter status labels. |
| Zith design surfaces outside the `Zith--` contract, `docs/impl-status.md:43-55` | The status section explicitly labels NRA's full proof, `comptime`, the full-Zith error family, assets, `.zirl` distribution, and type-mutation intrinsics as Zith design surfaces rather than `Zith--` support claims. This matches the repository's sibling-language boundary (`AGENTS.md:14-25`) and the canonical spec's explicit out-of-core list for the overlapping features (`docs/Zith--.md:1572-1580`); `docs/Zith-spec.md:18-26` presents the linked chapters as Zith design. Interpret the `.zirl` entry narrowly: Zith's chapter 1.5 describes a cache/distribution contract, while the active compiler also has an internal ZIRL artifact format (`AGENTS.md:1-13`, `docs/adr/0066-module-abi-and-runtime-type-identity.md:61-72`). The status row does not claim that the compiler lacks that internal serializer. No language-contract conflict was found in this scope comparison. | Mark this scope cohort reviewed. Do not use the historical discrepancy table as evidence, infer runtime support from these documents, or advance the core checkpoint: the remaining status rows still need comparison. |
| Legacy syntax and CLI, `docs/impl-status.md:202-235` | Zith--'s canonical ownership section identifies SRA as the main compiler's analysis; the status and chapter 10 now keep that scope distinct from the full-Zith NRA rationale. The `fork`/`merge`/`revoke`/`spawn` row points to explicitly full-Zith planning. README `61-80` matches the CLI command names and status labels, including `zithc repl` as a stub. `docs/spec-status-discrepancy-table.md:201-232` is historical evidence only. | CLI-specific implementation details have no language-spec applicability; current behavior for all syntax and command rows remains unverified in this audit. Do not treat historical probes/tests as current-checkout verification. |
| Diagnostics, verification, debt, and non-debt, `docs/impl-status.md:236-295` | The diagnostic inventory matches the declared registry shape, but `test-diagnostics-render` checks selected stable codes and the initial type-code subset rather than every listed code; full per-code coverage remains unverified. The Verification section cites dated runs and prior inventory evidence, not a run from this audit. Active debt and explicit resolutions align with `docs/implementation-debt.md`; the Known Debt preamble incorrectly described every row as a follow-up, so it now distinguishes unresolved debt from retained regression history. Non-debt boundaries align with the canonical Zith-- exclusions and the debt inventory. ABI status, ADR-0066, and the beta roadmap agree that implementation evidence is Linux x86-64 only and public stability awaits acceptance on all supported targets. No compiler behavior was tested here. | Continue the remaining status rows outside this range. If a current per-code verification claim is needed, run the focused diagnostics test and establish coverage for every code group; do not infer runtime coverage from registry declarations. |

### Recent Status-Row Checks

These are targeted document comparisons, not a release-candidate or runtime
retest. The baseline audit at `docs/spec-status-discrepancy-table.md` remains
historical; the implementation-status preamble identifies the local evidence
dates where available.

| Status claim | Contract and implementation references | Disposition |
|---|---|---|
| Inferred function return, `docs/impl-status.md:76` | `docs/Zith--.md#inferência-de-retorno`; `docs/Zith---implementation.md:200-205`; ADR-0052; `tests/test-frontend-modern-pipeline.cpp:457,574` | The accepted rule now appears in the canonical spec and matches the implementation notes and status. The named tests cover value-tail inference and indirect-recursion rejection. Neither test was run during this audit. |
| Pipeline architecture, `docs/impl-status.md:37-52` | `README.md:29-53`; `AGENTS.md:149-168`; `docs/Zith--.md:96-123`; `docs/Zith---implementation.md:5-20,891-906`; `memory/sra-hir-boundary.md:10-38`; historical `docs/spec-status-discrepancy-table.md:48-65` | Current architecture descriptions agree on the conceptual pipeline, the standalone formatter, generic instantiation during Sema, the Solve stub, the post-HIR compatibility solver, and the pre-HIR SRA boundary. The canonical Zith-- spec describes the frozen ownership slice; the broader separate-Zith design is not used as Zith-- authority. The historical test counts and pass results are not current evidence. This audit did not rerun compiler behavior tests. |
| Range literals and membership, `docs/impl-status.md:133-134` | `docs/Zith--.md:669-695`; `docs/Zith---implementation.md:792-814`; ADR-0012; ADR-0069 | The status agrees with the canonical operator/protocol split and range-bound contract: `in` uses `Contains`, iteration remains `Iterator`, range endpoints remain raw with open-bound flags, and contextual integer inference is limited by the accepted one-unsuffixed-bound rule. No conflict was found. Existing coverage references were not rerun in this audit. |
| Function overload selection, roadmap F-33 | `docs/roadmap.md` F-33; `docs/Zith--.md:1398-1400`; `docs/05-functions.md:100-145`; `docs/Zith-spec.md:119-135` | The roadmap describes selection by arity and parameter types, and the canonical Zith-- spec lists no-match and ambiguity diagnostics. More detailed rules appear only in the Zith chapter, which is explicitly outside the Zith-- authority boundary. The scope question is recorded as an owner decision; compiler behavior and cited tests were not verified in this audit. |
| Function literals, `docs/impl-status.md:100-101` | `docs/Zith--.md#funções-anónimas`; `docs/Zith---implementation.md:55,462`; ADR-0051; `tests/test-codegen.cpp:3381,3397` | The no-capture literal contract agrees across the three core documents and the accepted ADR. Tests cover runtime use and capture rejection, but were not run during this audit. |
| Anonymous state literals, `docs/impl-status.md:74,152` | `docs/Zith--.md:830-844,1509-1510,1557-1568`; `docs/Zith---implementation.md:886` (test-inventory mention only); ADR-0054 | ADR-0054 fixes `state(params): R { body }`, no-capture behavior, machine membership, `self`, and value-based `jump`. The canonical spec now lists this as accepted design separate from its implemented/proven surface; the status explicitly leaves implementation support unverified. This is not an open owner decision, and no runtime verification was performed. |
| Functions, bindings, tests, and attributes, `docs/impl-status.md:69-81,100-101` | `docs/Zith--.md:54-123,1021-1100,1118-1160,1398-1422,1504-1525`; `docs/Zith---implementation.md:24-46,68-87,141-172,198-223,411,462,597-603,864-891`; ADR-0045/0051/0059; historical `docs/spec-status-discrepancy-table.md:69-86` | The documented destructuring boundary, call-result rule, return inference/termination, test surface, state transitions, raw call markers, extern bindings, local bindings, and alignment constraints agree with the checked references. Overload-selection details remain a canonical-spec/scope gap: the rules appear in a supporting Zith chapter while `Zith-spec.md` says its chapters describe Zith only. The discrepancy-table test names are historical and were not rerun. |
| SRA terminology for `volatile`, `docs/Zith---implementation.md:119-156` | `docs/Zith--.md:26,1230-1237`; `docs/impl-status.md:51`; implementation guide SRA and attribute sections | The guide's `NRA` reference for volatile-slot facts was inconsistent with its own SRA section and the Zith-- authority documents; it now reads `SRA`. This is a terminology correction, not a behavior change. |
| Bindings and binding alignment, `docs/impl-status.md:80-81` | `docs/Zith--.md#bindings`, `#alinhamento-explícito`; `docs/Zith---implementation.md:22-56,200-230`; `tests/test-frontend.cpp:1216`; `tests/test-codegen.cpp:3061,904,963` | The described `const` distinction, first-write `let`, and binding-only alignment agree with the canonical contract and implementation notes. Existing focused tests were located, not run. |
| Generic optional-coercion inference, `docs/impl-status.md:49,91` | `docs/Zith--.md:488-512`; `docs/Zith---implementation.md:624-635` | The optional-coercion rule is described in the spec and guide. The separate expected-result behavior remains an owner decision recorded above. |
| Arrays/slices and checked indexing, `docs/impl-status.md:96,127` | `docs/Zith--.md:381-435,713-777,992-1018,1114-1145`; `docs/Zith---implementation.md:605-643,794-846`; Zith-only `docs/05-functions.md:5-31` and `docs/09-control-flow.md:160-181`; `tests/lang/tests/arrays_slices.zithm:1-26`; historical `docs/spec-status-discrepancy-table.md:102`; open dossier `array-slice-indexing-contract.md` | The Zith-- spec's explicit-alignment example demonstrates array-to-slice coercion and `raw` indexing, while its iteration and variadic-slice sections cover adjacent behavior. The implementation-guide excerpts located here do not define the checked `a[i] -> ?T` result or the complete unchecked-indexing rule. The Zith-only chapters describe checked indexing and `raw` as unchecked, but `Zith-spec.md:119-135` excludes them as authority for Zith--. This leaves an owner decision about the intended Zith-- contract, not a confirmed implementation defect. The language corpus has positive raw-index/view examples, but no bounds-failure coverage was established in this pass. Historical test references are not current runtime evidence. No test was run. |
| Value packs and call spread, `docs/impl-status.md:96-99` | `docs/Zith--.md:54-93,381-469,1398-1422`; `docs/Zith---implementation.md:24-48,605-643,761-788`; ADR-0060/0061; Zith-only `docs/06-mutability-bindings.md:73-117`; historical `docs/spec-status-discrepancy-table.md:102`; open dossiers `pack-value-contract.md` and `observing-pack-spread.md` | The call-spread contract and its distinction from Zith generic type packs are explicit. `Bindings` documents grouped bindings and destructuring, but the reviewed active sections do not fully define named pack types, positional pack indexing, or coercion to a named pack. The Zith-only chapter describes analogous pack behavior but is not authority for Zith-- under `Zith-spec.md:119-135`. Historical evidence names HIR pack-literal and runtime spread tests, but does not establish current execution or cover every status claim. `also` borrowing remains incomplete and is already tracked as a separate scope decision. No implementation behavior was tested. |
| Control flow: `when`/`match` and loops, `docs/impl-status.md:140-151` | `docs/Zith--.md:643-704,748-777,822-851,1273,1490-1501`; `docs/Zith---implementation.md:786-812,860`; `docs/specs/iteration-api.md:10-22`; ADR-0011/0012/0070 | Pattern syntax, narrowing, range typing, loop spellings, and canonical `?T` iteration have matching documentation. The exact value-producing-`when` exhaustivity rule and three-clause `continue` ordering are claimed by status but not stated directly in the canonical control-flow prose. Nested-optional `??T` behavior is present in the canonical implemented/proven summary and detailed in the guide; its outer-`None` termination rule is not spelled out in the iteration API. The legacy `{ T, End }` result is described as migration compatibility in status and guide, while the iteration API names `?T` as canonical; no source says the two are contradictory. Treat this as a documentation-boundary question, not a confirmed defect or open contract conflict. No behavior tests were run in this pass. |
| Generic trait bounds and ABI metadata, `docs/impl-status.md:49,73` | `docs/Zith--.md:226-243,1308-1350`; `docs/Zith---implementation.md:431-434`; ADR-0066; open dossiers `alias-qualified-trait-bounds.md` and `trait-dynamic-requirement-visibility.md` | Generic bounds and identity are described, but alias-qualified bound lookup and dynamic requirement visibility remain open. Existing local probes are not approved-candidate evidence. |
| Iteration and `enumerate()`, `docs/impl-status.md:59,150` | `docs/Zith--.md:725-777,1490-1497`; `docs/specs/iteration-api.md:1-73`; `docs/Zith---implementation.md:786-846`; ADR-0012; `tests/test-frontend-modern-pipeline.cpp:2112,2183,2208`; `tests/soon/iteration/custom.zithm:13`; `stdlib/soon/counter.zithm:24` | The explicit `lend Self` receiver and canonical `?T` protocol agree across the contract, feature spec, guide, roadmap summary, and ADR. The canonical implemented/proven summary includes `??T`; status and guide explain that only the outer `None` ends iteration, while the iteration API does not spell out that nested-optional case. Legacy `{ T, End }` is called migration compatibility by status and guide but is absent from the canonical API contract; record it as implementation compatibility, not as a second canonical protocol. `enumerate()` placement limits align. The status preamble cites the 2026-12-12 native and VM v2 corpus; this audit did not rerun it. |
| Legacy syntax and command states, `docs/impl-status.md:202-235` | `docs/Zith--.md:1230-1237`; `docs/10-concurrency.md:1-33`; `docs/plans/branch-protocol.md:1-18`; `README.md:68-85`; historical baseline `docs/spec-status-discrepancy-table.md:201-232` | The status and concurrency chapter distinguish Zith--'s implemented SRA scope from full-Zith NRA design. The branch protocol is explicitly full-Zith planning. README command names and state labels match the status rows; its short descriptions do not substantiate the detailed CLI notes. The historical baseline was not reused as current runtime evidence. No command or syntax probe was rerun, so those implementation claims remain unverified here. |
| Immediate and deferred named blocks, `docs/impl-status.md:155-157` | `docs/Zith--.md:862-919`; ADR-0064; ADR-0074 | Immediate scope markers are distinct from deferred blocks. `break name;` is explicitly post-beta and rejected today; this is aligned, not a new conflict. |
| VM v2 sandbox, `docs/impl-status.md:218-219` | `docs/Zith--.md:33-52`; ADR-0071 | The status preserves the critical boundary that sandbox limits apply inside the VM and do not isolate the compiler process. This comparison does not validate the implementation or every route using the sandbox. |
| Module ABI and cache identity, `docs/impl-status.md:54,248,295` | `docs/Zith--.md:1239-1350,1415-1416`; ADR-0066; beta roadmap gate | The documented claim is limited to implementation evidence on Linux x86-64; public stability remains gated across supported targets. No broader guarantee is inferred. |
| Diagnostic catalog, `docs/impl-status.md:236-253` | `src/diagnostics/error-codes.hpp`; `src/diagnostics/error-codes.cpp`; `tests/test-diagnostics-render.cpp::test_existing_codes_preserved`; `tests/test-diagnostics-render.cpp::test_new_type_codes_registered` | The catalog groups codes by stage and lists the registry's current names. The cited tests assert selected legacy codes and codes `3001-3005`, not every status-table code or every runtime code. This is a coverage boundary, not a demonstrated mismatch. The test executable was not run during this audit. |
| Verification record, `docs/impl-status.md:8-15,255-261` | `docs/Zith---implementation.md:850-886`; the dated build/test records named in `docs/impl-status.md` | The status labels its inventory and command evidence with dates and baseline revisions. Those records are historical evidence and are not upgraded to current-checkout verification by this audit; no corresponding compiler or integration tests were rerun. No contradictory verification claim was found. |
| Known debt and resolved regressions, `docs/impl-status.md:269-280` | `docs/implementation-debt.md:265-304`; `memory/plan-debt-status.md:221-269`; historical test references in `docs/spec-status-discrepancy-table.md:253-262` | Runtime narrowing and opaque-cache diagnostic limits remain active debt. Pack-null handling and generic-union `void`/`never` rejection are explicitly marked resolved, with the larger `Result<void, E>` representation still separate. The crosswalk's test names are historical references and were not run. The status-table preamble was clarified so resolved regression records are not described as active follow-ups. |
| Non-debt boundaries, `docs/impl-status.md:283-294` | `docs/Zith--.md:1230-1249,1450-1473`; `docs/implementation-debt.md:130-160`; `docs/nra-spec.md:1-15`; `docs/plans/abi/cpp-interop-drawing.md` | The `is <type>`, C aggregate ABI, user-defined cast, bodyless range loop, token/operator, and full-NRA boundaries agree with the canonical Zith-- scope and the debt inventory. C++ interop is parked design work, not a current language promise. The bodyless range and C interop tests cited by the historical discrepancy table were not rerun. |
| C header imports, `docs/impl-status.md:179` | `docs/18-c-interop.md:1-8,196-203,258-263`; C interop status row | The status and evidence section say function-pointer parameters/results are skipped because imported types do not preserve callable signatures; the introduction and type table had implied those declarations were imported. They now state the skip explicitly and distinguish manual `extern fn` bindings. This reconciles documentation only; cited tests were not run and compiler behavior was not reverified. |
| Public ABI stability gate, `docs/impl-status.md:295` | `docs/Zith--.md:2-8,1240-1249`; ADR-0066; `docs/plans/zith-minusminus-beta-roadmap.md:1-15` | All three current documents distinguish implementation evidence on Linux x86-64 from a public stability guarantee, which remains gated on beta acceptance across supported targets. The local dirty checkout is not that accepted candidate, and this audit makes no release-readiness claim. |

## Verification Record

- `agent-run -t 120 -c 50 -- python3 scripts/check-docs-consistency.py`:
  passed on 2026-12-27 after this report's latest edits.
- `agent-run -t 120 -c 50 -- python3 scripts/check-deltas.py`: passed on
  2026-12-27; the checker reported two active deltas and one archived delta.
- `agent-run -t 120 -c 50 -- python3 scripts/check-concepts.py`: passed on
  2026-12-27; it reported eight appendix-only concepts as a consolidation gap.
- `agent-run -t 180 -c 50 -- ctest --test-dir build -R
  '^(docs-consistency|deltas-consistency|concepts-consistency)$'
  --output-on-failure`: passed 3/3 on 2026-12-27.
- Pipeline crosswalk: confirmed from `CompilationSession::runTo`,
  `semaStage`, `solveStage`, `sraStage`, and `lowerStage`; README, AGENTS, and
  the matching status notes now distinguish the status inventory, executed
  stages, and standalone formatter command.
- The same documentation validators and focused CTest gates were rerun after
  this pipeline reconciliation and passed. `git diff --check` passes for
  README, AGENTS, `docs/impl-status.md`, and this audit report.
- Focused `git diff --check` for the audit, memory correction, iterator spec,
  implementation guide, and ADR-0012: passed on 2026-12-27.
- Sequenta compile for
  `docs/plans/documentation-reconciliation/sequenta`: passed with two modules
  and eight tasks on 2026-12-27 after the audit plan and report were added.
- Crosswalk continuation on 2026-12-27: the docs-consistency script and CTest
  passed, focused `git diff --check` passed, and a targeted scan found no
  superseded Zith-- line citations remaining in `docs/research/`.
- Arrays/indexing and pack crosswalk refinement on 2026-12-27: the docs
  consistency validator and `docs-consistency` CTest passed again after the
  report update and Markdown indentation repair; focused `git diff --check`
  passed. Compiler behavior tests were not run.
- Legacy syntax/CLI scope and SRA terminology reconciliation on 2026-12-27:
  the docs-consistency, delta, and concept validators passed, and the focused
  documentation CTest selection passed 3/3 after the latest edits. Global
  `git diff --check` still reports the pre-existing trailing whitespace at
  `stdlib/soon/string.zithm:71`; that unrelated user change was preserved.
  Syntax and CLI behavior were not retested.
- Zith design-surface boundary review on 2026-12-27: compared the current
  status section with the active sibling-language boundary, the canonical
  `Zith--` out-of-core list, and the Zith specification index. The `.zirl`
  wording is scoped to Zith's distribution contract and distinguished from
  the compiler's internal artifact format. The docs-consistency, delta, and
  concept validators passed; the focused documentation CTest selection passed
  3/3; focused `git diff --check` passed. No compiler behavior tests were run.
- `corpus-audit::reconcile_core` remains incomplete and checkpointed as
  `partial` on 2026-12-27 with
  `sequenta checkpoint corpus-audit::reconcile_core partial docs/plans/documentation-reconciliation/sequenta`.
  Pass the Sequenta root when invoking the CLI outside that directory. Full
  document reconciliation and the full CTest suite have not been run.
- Control-flow continuation on 2026-12-27: the `when`/`match` and loop
  crosswalk found no confirmed contradiction. The report now separates direct
  canonical rules, status-only ordering claims, and transitional iterator
  compatibility. This was a document comparison only; compiler behavior tests
  were not run, and `reconcile_core` remains partial.
- Checked-indexing and pack-contract crosswalk update on 2026-12-27: added two
  owner-decision dossiers and linked them from the conflict register and its
  README. `check-docs-consistency.py`, `check-deltas.py`, and
  `check-concepts.py` passed. The three documentation CTest cases passed
  3/3, and a focused trailing-whitespace scan returned no matches. Compiler
  behavior tests and the full CTest suite were not run.
- C header import crosswalk update on 2026-12-27: clarified that automatic
  imports skip declarations with function-pointer parameters or results, and
  distinguished this from manual `extern fn` bindings. The three documentation
  validators passed, the focused documentation CTest selection passed 3/3,
  and `git diff --check` passed for the two changed files. Compiler behavior
  was not reverified.
- Module-depth visibility crosswalk update on 2026-12-27: confirmed that the
  current status claims `mod(N)` for declarations, but the top-level parser only
  handles bare `mod`; depth parsing and sema checks are field-only. Recorded an
  owner decision instead of changing the compiler or choosing a contract
  direction in `open-contract-conflicts.md` and
  `module-depth-visibility-contract.md`. The three documentation validators and
  focused documentation CTest selection passed 3/3 after this entry. The audit
  report has no trailing whitespace. Repository-wide `git diff --check` still
reports the pre-existing whitespace at `stdlib/soon/string.zithm:71`, which
was preserved. `reconcile_core` remains `partial`; no compiler behavior test
was run.
- Function-overload contract crosswalk on 2026-12-27: F-33 and the canonical
  diagnostics establish the advertised Zith-- overloading surface, while the
  detailed selection rules are only in a Zith chapter excluded by the scope
  statement. Added an owner-decision dossier and linked it from the local issue
  README and open-conflict register; no rules were imported into the Zith--
  contract. The three documentation validators passed, focused documentation
  CTest passed 3/3, and `git diff --check` passed for the four audit files.
  Compiler behavior tests and the full CTest suite were not run. The
  `corpus-audit::reconcile_core` checkpoint remains `partial`.
- Pipeline-status crosswalk on 2026-12-27: recorded the alignment between the
  current status, repository guidance, implementation notes, and the SRA/HIR
  boundary. The Nov. 24 discrepancy table remains historical evidence; no
  compiler behavior or codegen/cache claim was retested. The three
  documentation validators and focused documentation CTest passed 3/3 after
  the report update, and focused `git diff --check` passed. The Sequenta task
  remains `partial`.
- Range and membership crosswalk on 2026-12-27: the status rows agree with the
  canonical spec, implementation notes, and ADR-0012/0069 on `Contains`,
  `Iterator`, raw range bounds, open-bound flags, and contextual integer-bound
  inference. The three documentation validators passed, focused documentation
  CTest passed 3/3, and focused `git diff --check` passed after the report
  update. No compiler behavior tests were run; `reconcile_core` remains
  `partial` and the full CTest suite remains unrun.
- Layout-intrinsic memory correction on 2026-12-27: the historical `E5001`
  report for `@sizeOf` in an `if` condition was not reproduced. The current
  `test-examples` CTest passed while executing `examples/arrays.zithm`, which
  contains that form, and `test-codegen` passed. Updated the memory note and
  its index to call the diagnosis historical and unconfirmed, and aligned its
  F-10/F-17 summary with the roadmap. This verifies that example and the
  current codegen test suite only; other layout intrinsics, targets, and forms
  were not retested. The three documentation validators and documentation CTest
  selection passed 3/3, and focused `git diff --check` passed.
  `reconcile_core` remains `partial`.
- Traits and dynamic dispatch crosswalk on 2026-12-27: `docs/Zith--.md`,
  `docs/Zith---implementation.md`, and `docs/impl-status.md` agree that trait
  conformance is nominal, interface conformance is structural, and dynamic
  dispatch on `dyn Trait`/`dyn Interface` is method-only. Field access through
  `dyn Interface` is rejected with `E3001`. `test-trait-conformance`,
  `test-interface-satisfaction`, and `test-codegen` passed 3/3. The remaining
  visibility rule for dynamic requirements is already recorded in
  `open-contract-conflicts.md` and its dossier; it is not a new contract
  conflict and no behavior defect was reproduced. Full-Zith static-interface
  decisions remain separately scoped. This crosswalk covers these claims only;
  `reconcile_core` remains `partial`.
- SRA, casts, optional extraction, and module-depth crosswalk on 2026-12-27:
  the SRA row in `docs/impl-status.md` (frozen, `lend`/`view` slice,
  `&local` use-after-move, residual facts) matches the SRA section of
  `docs/Zith---implementation.md` and the canonical `docs/Zith--.md`
  statements. `own`/`share`/`belong`/`mut` prefixes are rejected or
  legacy-only in both. The cast row (`type` wrappers, `as opaque`, `raw opaque
  as T`) and the `must`/`raw` extraction row agree with `docs/Zith--.md`
  (around lines 791-820, 1009, 1242-1279). No new conflict was found there.
- Module-depth mismatch re-probed on 2026-12-27: a top-level `mod(1) fn`
  fails with `E2010` ("parsed, but does not have defined semantic behavior")
  on the current `build/zithc check`. The `impl-status` row for `mod(..)` and
  `mod(N)` states depth visibility applies to declarations and fields. This
  confirms the already-registered Module-Depth Visibility conflict and adds no
  new entry. Field depth tests (`tests/test-frontend.cpp:1918-1946`) remain the
  only covered path. Canonical `docs/Zith--.md` (line 1167) is field-scoped in
  its example, so the status row is the item that overstates the contract.
  The reconciliation of `impl-status` for this row is pending owner decision.
- Probe scope: one manual `zithc check` run in a scratch directory, removed
  afterward. No CTest or compiler behavior was changed.
  `reconcile_core` remains `partial`; the import and visibility rows and the
  remaining cohorts are still unreviewed.
- Layout and identity intrinsics crosswalk on 2026-12-27: the `@sizeOf`,
  `@alignOf`, and `@offsetOf` row in `docs/impl-status.md` matches
  `docs/Zith--.md` (around lines 1111-1151). `@canonicalType` is "Working" in
  status and specified in `docs/Zith--.md` (line 1115), with the implementation
  detail in `docs/Zith---implementation.md` (lines 318-321) and ADR-0066.
  Gap: the status row has no spec or ADR anchor. Recorded here, not as a
  conflict.
- Imports crosswalk on 2026-12-27: `from c/...`, `import "file.h"`, and
  platform-variant resolution match `docs/Zith--.md` (lines 120-140, 1420-1452)
  and `docs/Zith---implementation.md`. The status row's `import path as name`
  and "full dotted namespace only" rules are not stated in `Zith--.md` or the
  implementation guide. Probe: `import lib/util as u` and `import lib/util`
  with `lib.util.twice` both pass `zithc check` on the current build (scratch
  files removed). The behavior is implemented, but the contract is silent, so
  this is a documentation gap. It is not a new open conflict until an owner
  decides whether the aliasing form is part of the contract.
- Probe scope: manual `zithc check` runs in scratch directories, removed
  afterward. No CTest or compiler behavior was changed.
  `reconcile_core` is now fully crosswalked for its listed rows, with the
  runtime evidence for layout and imports treated as unverified beyond these
  checks. The remaining cohorts are still unreviewed.
- ADR and spec status inventory on 2026-12-27: the `Status:` lines in
  `docs/adr/` and `docs/specs/` were listed with `rg` (8 spec files and most
  ADR files carry one; the exact count was not tallied). Findings:
  - ADR-0077 is superseded by ADR-0075 and ADR-0076, but both are `proposed`.
    ADR-0077 says the replacement is not accepted. This is a status gap in the
    chain, not a conflict in the code.
  - ADR-0068 (accepted, `soon/string` byte-string contract) conflicts with the
    proposed counted UTF-8 `String`. The conflict was not in the register and
    is now recorded as "Soon String Contract And UTF-8 Proposal" in
    `open-contract-conflicts.md`, which now lists eleven entries.
  Specs `generic-operations.md` and `abi-lifecycle.md` are `draft` (already
  noted in finding 8). `iteration-api.md` points to the spec contract, and
  `docs/impl-status.md` has no `soon/string` row. The ADR status sweep is
  partial: the references from `impl-status` and `roadmap` were checked for
  ADR-0061/0055/0041/0077, not for every ADR.
  The ADR/spec cohort remains `partial`. The `reconcile_core` rows are
  crosswalked, but the Sequenta checkpoint stays `partial` until the
  remaining cohorts are done.
- Top-level `docs/*.md` triage on 2026-12-27: 51 files. Classified by role,
  not reviewed line by line yet:
  - Zith-- authority and status: `Zith--.md`, `Zith---implementation.md`,
    `impl-status.md`, `roadmap.md`, `beta-module-list.md`,
    `implementation-debt.md`, `writing-style.md`.
  - Separate Zith design (not Zith-- contract): `Zith-spec.md`, numbered
    chapters `02`-`21`, `proof-model.md`, `draft-zpk-unified.md`,
    `draft-thread-model.md`, and the `*-spec.md` drafts (MRA, NIA, NRA, RRA).
  - Historical or review snapshots: `codebase-audit-2026-10-15.md`,
    `review-*-2026-*.md`, `spec-status-discrepancy-table.md`,
    `historico-desenvolvimento-2026.md`, `byteask-and-zith-development-retrospective-2026.md`,
    `test-voice-2026-10-24.md`.
  - Tooling and environment notes: `rag.md`, `memsearch-mcp.md`,
    `vscode-extension-lsp-api.md`, `lsp-ide-api.md`, `wasm-playground-abi.md`,
    `vm-v2-stdlib-parity.md`, `bootstrap-self-hosting.md`, `blocking detect.md`.
  - Draft or unclassified: `draft-*`, `blocking detect.md` (formal rules,
    not marked as Zith-- or Zith).
  `beta-module-list.md` (dated 2026-12-22) was checked against
  `stdlib/soon/` and ADR-0068. Its claim that `soon/string` promises
  `ABI-STRING-01..10` matches the ADR (ten identifiers) and the
  `tests/test-stdlib-parity.cpp` reference. Its `soon/json` and `soon/fs/fs`
  stub claims match the files on disk (`stdlib/soon/json.zithm`,
  `stdlib/soon/fs/fs.zithm`). The corpus count (18/18, 31/31) was not rerun.
  This triage does not resolve the status of the draft or historical files;
  the per-file review is pending.
- `soon/string` dossier on 2026-12-27: written as
  `local-issues/soon-string-contract-conflict.md` and linked from the register.
  It contrasts ADR-0068 (accepted: `char`, byte `length`, `at` returns
  `?char`, `concat` truncates at NUL) with ADR-0075 (proposed: `u32`
  codepoints, byte `size` plus codepoint `len`, `at` returns `?u32`, strict
  UTF-8, U+0000 rejected). Decision options are listed; no contract change was
  made. The conformance tests named in the beta list were not rerun.
- `soon/string` runtime evidence rerun on 2026-12-27: `ctest -R
  '^(test-stdlib-parity|test-soon-modules)$'` passed 2/2 on the existing
  `build/` tree (targets already up to date). This verifies the native and
  parity claims cited for `ABI-STRING-01..10`. It does not verify the
  proposed UTF-8 `String` of ADR-0075, which has no conformance coverage, and
  the `tests/soon/string/` corpus count (18/18) was not separately rerun.
- ADR status cross-check on 2026-12-27 (partial, selected ADRs):
  - ADR-0055 ("accepted design, implementation pending") rejects automatic
    owner cleanup and `drop`. `impl-status` row for `drop` ("Rejected for
    Zith--") and `roadmap` F-41 agree with it. No conflict.
  - ADR-0061 ("implementation partial") matches the `...pack` row (Partial)
    in `impl-status` and `Zith--.md:469`. No conflict.
  - ADR-0062 (function type packs, "implementation pending") is absent from
    `impl-status`. `Zith--.md:467` and `Zith---implementation.md:783` state that
    `Ts...`/`...Ts` belong to Zith, not Zith--. Absence is consistent with that
    scope; no conflict.
  - ADR-0077 superseded by 0075/0076 (both `proposed`) remains the status gap
    already recorded above.
- Proposed ADRs read on 2026-12-27: 0006 (standalone toolchain bundle), 0007
  (in-process LLD), 0008 (Zith-owned C binder), and 0027 (raw flexible array
  members) are `proposed` and describe toolchain or future representation
  work. None is cited by `impl-status`, `roadmap`, or the contract as current
  behavior. No conflict.
- ADR-0010 status gap: `Status: proposed`, yet its own text says the heap pair
  `new`/`delete` "is now implemented" and runs in `test-codegen`
  (`test_imported_memory_new_delete_runtime`, which passed on 2026-12-27).
  `docs/20-standard-library.md:226` and ADR-0076 treat ADR-0010 as "the
  recorded decision". `impl-status` marks Stdlib allocation as Working. The
  remaining open parts are the `make`/`release` defaults and opaque pack
  destructuring. This is a status-label inconsistency, not a code defect. It
  is not added to the open-conflict register because no contract choice is
  pending; the fix is to set the ADR status to match its own text, which needs
  owner approval for an accepted-status change.
  The ADR cohort is still `partial`: about 60 accepted or other ADRs were not
  cross-checked.
- Accepted Zith-- ADRs on 2026-12-27: 0051 (function literal) agrees with the
  `fn (params): R { body }` row in `impl-status` and with `Zith--.md:1080-1091`.
  0054 (anonymous states) is accepted, and `Zith--.md:1566-1570` and
  `impl-status` both state that the anonymous state literal is not implemented
  as design only. A probe of `state(): i32 { ... }` fails with `E0001`, which
  matches that status. No conflict. 0052 and 0053 were compared earlier (see
  the ADR-0053 gap below).
- Remaining accepted Zith-- ADRs on 2026-12-27, headers read and matched to an
  `impl-status` row: 0045 (`#[test]`), 0046 (`c/fs` bindings, safe `std/fs`
  deferred), 0047 (`#[alignas]`), 0058 (`.zithm` extension), 0059 (`raw fn`
  marker), 0060 (`[...]T` forwarding), 0067 (allocator-less `print`/`println`/
  `input` overloads, confirmed in `stdlib/std/io/console.zithm:352-365`), and
  0069 (range bound inference). No conflict in the headers. Only 0067 and 0046
  were checked against code or the deferred-scope claim; the others are matched
  by row title, not by their full text.
- ADR-0053 gap: "Inferred Unions in Zith--" is `accepted for the Zith--
  iteration`, but `impl-status`, `Zith--.md`, and `roadmap` do not mention
  it. The compiler rejects the ADR's spelling `let value: union = when ...`
  with `E2001: unknown type 'union'` (probe on the current `build/zithc
  check`, scratch file removed). The ADR decision is already accepted, so this
  is an implementation or status gap, not an open contract conflict. It needs
  an owner decision on priority, or a status row marking it not implemented.
  ADR-0052 names ADR-0053 as its dependent feature.
  The accepted-ADR cohort is still `partial`: about 50 accepted ADRs remain
  unchecked.
- Index consistency: `local-issues/README.md` "Needs Triage" listed ten items
  while `open-contract-conflicts.md` lists eleven. The `soon/string` item
  (ADR-0068 versus ADR-0075/0076/0077) was missing from the index. Added on
  2026-12-27; no decision was taken.
- Local-issue dossiers outside the register: `generic-instantiation-limit`
  (`31674489`), `missing-bound-diagnostic` (`f22f3331`), and
  `stable-std-memory-make-release` (`5fbfc888`) are marked "implemented
  locally, unpublished", and their commits exist. `stdlib-experiment-boundary`
  is a scope note. None is a contract conflict, so none belongs in the
  register. The index classification is consistent with this. Verified
  2026-12-27.
- ADR cohort cross-check (2026-12-27, first-line and status scan of
  `docs/adr/0001-0078`): 0011, 0013, 0014, and 0016 have no machine-readable
  `Status:` heading, so their status is not stated in the usual form and needs
  a per-ADR read. 0012 and 0023 say "implemented" in their own status
  sections. 0064 is "partially superseded" by 0074, which matches
  `impl-status` (immediate named blocks Working, deferred Spec only). The
  remaining ADRs were compared by header only, not full text.
- ADR-0036 conflict (gap): the ADR is headed "Superseded in part" and its
  revised note says the native no-LLVM branch was restored as a supported
  fallback (`src/cli/cmd/run.cpp`, `implementation-debt.md` section D). The
  ADR body still records the original removal decision and `useIrVm` removal.
  The status line is "Accepted, then superseded in part", so the decision
  record is internally mixed. A status and body update needs owner approval;
  no edit was made.
- Proposed ADR cohort (2026-12-27): ADR-0006, 0007, 0008, 0027, 0065, 0078
  are `proposed` and have no row in `impl-status`, `roadmap`, or the spec. No
  code under `src/` refers to flexible arrays or the typed VM IR. This is
  consistent with proposal status, so no conflict is recorded. ADR-0065 says
  explicitly that nothing is implemented and that Zith-- is unchanged. The
  bodies were checked from the header and first paragraph only.
- `memory/**` link scan (2026-12-27): every relative Markdown link in
  `memory/*.md` was resolved. One file had three broken links:
  `memory/sra-hir-boundary.md` used `../../docs/...` where `../docs/...` is
  correct. Fixed; the scan now reports zero broken links. Note content was not
  reviewed line by line, so the `memory/**` cohort is still `partial`.
- `memory/plan-debt-status.md` cross-check (2026-12-27): the roadmap has 40
  `F-` rows and the curated table has 39. Sampled rows (F-01 to F-08, F-10,
  F-11, F-13 to F-15, F-29, F-32, F-33, F-40, F-42) match the roadmap status.
  Gaps:
  - The curated table has no `F-43` row, and line 109 still says "F-01 through
    F-42". The roadmap added F-43 with status Partial.
  - F-43 (native test surface) is `Working` in `impl-status.md` (line 72, and
    `zithc test` at line 225), but `Partial` in `roadmap.md` (line 51), which
    says rich `std/test` formatting is unsupported on HIR. This is a status
    divergence between two canonical sources. It is recorded here and not
    resolved; the owner decides which wording is correct.
  Not edited: the curation note asks that row status follow `impl-status`
  first, and that question is open.
- Repository-wide relative link scan (2026-12-27, all `*.md` except `archive/`,
  `build*/`, `.awt/`). Eight broken links were fixed, all path-depth or
  missing-subdirectory errors with a correct target that exists:
  `docs/roadmap.md` (`0.7.0/README.md` to `plans/0.7.0/README.md`),
  `docs/plans/stdlib/soon-string.md` and `soon-promotion.md` (`../` to `../../`),
  and `docs/research/reproducers/imported-generic-trait-alias.md` (added the
  `imported-generic-trait-alias/` subdirectory). Post-fix scan: zero broken
  relative links. Not checked: `docs/archive/**` (historical, non-contract,
  about 60 broken links, left as is by decision) and 30 absolute `/home/diogo/Zith/`
  links in `docs/implementation-debt.md` and `docs/memsearch-mcp.md`, which
  point to a different checkout. The absolute links are recorded as stale, not
  edited, pending owner decision.
- `docs/deltas/**` cohort (2026-12-27, outside `archive/`): two deltas plus the
  README and TEMPLATE. `example-globals-cross-reference.md` is a draft example
  (its README says so) and targets `Zith--.md#globals`, which exists (line 519).
  `generic-abi-type-identity.md` (review) targets `Zith--.md#objetivo`,
  `Zith--.md#opaque-tagged` (`## Opaque tagged`, line 1239), and
  `impl-status.md#functions--bindings` (`### Functions & Bindings`); all exist.
  That file has uncommitted edits by another party (40 insertions, 64 deletions),
  so it was read and not edited. Anchors checked; the delta's content against
  the contract is not reviewed line by line yet.
- ADR implementation-claim cross-check (2026-12-27, headers of `docs/adr/*`):
  ADRs that claim implementation in the header were compared with
  `impl-status`. Confirmed directly against a `Working` row: 0012 (range and
  `in`, lines 134-135), 0023 (`++`/`--` rejected, `..` as one token, lines
  43, 122), 0060 (`[...]T`, line 99), and 0070 (`|>`/`also`, line 127).
  Partly confirmed: 0064 (`#[scope]` marker, line 155). 0069 is confirmed by
  the range row (line 134: "exactly one unsuffixed integer bound, including
  `-literal`"). 0066 is cited as the implemented track (line 13). 0067 matches
  the allocator-less `print`/`println`/`input` row (line 55). 0042 is consistent
  with the VM v2 parity rows at header level only. 0058 (`.zithm`) is only
  mentioned in passing (lines 46, 177, 225), with no dedicated extension row, so
  its status is indirect.
- ADR-0058 implementation probe (2026-12-27, `build/zithc --no-cache check`, temp
  files removed): a `.zith` file and a `.zithm` file both return `[ok] check
  passed`. ADR-0058 says the frontend "reads only files whose extension is
  `.zithm`", and `src/support/source-extension.hpp` (lines 10-12) states the
  same rule. The `isZithmFile` helper in `src/session/frontend-module-analysis.cpp`
  (line 65) is only used by the directory scan (line 222). The probe also
  accepts `a.txt`, so `zithc check <file>` does not validate the extension of a
  file passed on the command line, for any extension. `.zith` is not special.
  The contract says the frontend "reads only" `.zithm`, so this is a gap
  between ADR-0058 and the implementation. It is recorded and not fixed:
  adding a check is a behavior change and needs an owner decision on whether
  explicit non-`.zithm` files should be rejected. No `.zith` file exists in the
  repository and no test uses a `.zith` literal.
  Consistent as non-implemented design: 0032, 0033, 0034, 0035, 0038, 0039,
  0056, 0057, 0065 (full-Zith direction, "nothing in this decision is
  implemented"). Full ADR bodies were not reviewed in this pass, except as
  listed below.
- ADR-0009 (full read of the status and implementation note): `accepted for the
  validated slice`, and its note says the by-value record slice is implemented
  on x86-64 and AArch64 Linux and covered by `impl-status` and
  `test-cinterop.cpp`. Consistent with `impl-status` (C header imports).
- ADR-0010 (full read of the status and contract): `Status: proposed`, while
  the body says the allocator surface "now ships" and that `new`/`delete` is
  "implemented today". `impl-status` marks Stdlib allocation Working, and
  `docs/20-standard-library.md:226` and ADR-0076 (line 77) call ADR-0010 "the
  recorded decision", not a proposal. This is the same open owner decision
  already recorded above; the status line was not changed.
- ADR per-file pass (2026-12-27), ADR-0011, 0013, 0014, 0016, 0037 read in full.
  - ADR-0011 (`when` arms without `~>`): consistent with `impl-status.md:151`,
    `Zith--.md:637-663`, and the `W1008` tests in `tests/test-codegen.cpp` and
    `tests/test-frontend.cpp`. No `Status:` heading; status is implicit.
  - ADR-0037 (`HirMakeDyn` addressability): `Status: Accepted`, consistent with
    the code. `value_is_place` exists in `src/hir/hir-expr.hpp:380`, codegen
    (`src/codegen/codegen-emit-expr.cpp:880`), native cache
    (`src/cache/artifact-builder.cpp:511`), WASM blob (`src/wasm/abi-hir.cpp`),
    VM (`src/vm/hir-to-vm.cpp`), and interpreter. `memory/flat-containers-cache.md`
    matches the code.
  - ADR-0013 (MRA region kinds) and ADR-0014 (ZPK contract intrinsics): no
    `Status:` heading. Their content (`region`, `heap`, `pool`, `@regionAt`,
    `@poolSlot`, `@regionInit`, `@assume`, `@ensure`, `@maybe`) has no
    implementation in `src/` and no row in `impl-status.md`, `roadmap.md`, or
    `implementation-debt.md`. `docs/mra-spec.md`, `docs/proof-model.md`, and
    `docs/nia-spec.md` are draft or future-design. Gap: the ADRs read as
    decisions that appear in no status document. Owner must state whether they
    are full-Zith-only design (then add a status line and a "Zith--: not
    implemented" note) or Zith-- scope.
  - ADR-0016 (writing styles): no `Status:` heading; restates
    `docs/writing-style.md` and is consistent with it.
  - Not changed: no ADR status line was edited, since status is an owner call.
- memory/ cohort, first pass (2026-12-27). Checked status claims in `memory/`
  against `impl-status.md` and `roadmap.md`.
  - `memory/plan-debt-status.md`: fixed "F-01 through F-42" to "F-01 through
    F-43". The roadmap has F-43 (`roadmap.md:51`), and the table in the same file
    lists 40 rows, so the table is still one row short of the roadmap (F-43 is
    absent from the table). Open: add an F-43 row to the table after the owner
    settles the F-43 conflict below.
  - `memory/comptime-generics-traits.md`: the "Locked Scope" line about `dyn`
    being deferred is historical. The note's own opening paragraph (lines 1-13)
    says traits and dyn are implemented in Zith--. No edit.
  - `memory/platform-imports.md`: consistent with F-42 `Working`.
  - Other notes that mention rejected or unsupported forms (`lexer-dots-no-inc`,
    `stdlib-io-result`, `cinterop-c-globals-not-imported`) match
    `impl-status`/`E2010`/`E3001` wording in the sampled lines. Not yet read in full.
  - Still pending: the remaining ~55 notes in `memory/` need a full read.
- ADR status cross-check (2026-12-27), all `docs/adr/0001-0078` inventoried by
  status line. Full-text read was done only for the ADRs named in earlier
  entries (0009, 0010, 0011, 0013, 0014, 0016, 0037). The rest were compared by
  status line against `impl-status.md`/`roadmap.md`.
  - Consistent: 0051 (function literal, Working), 0052 (return inference,
    Working), 0061 (`...pack`, Partial), 0045 (`#[test]`, Working), 0074
    (immediate named blocks Working, deferred Spec only), 0064 (partially
    superseded by 0074).
  - Conflict, now registered: ADR-0073 (`catch` observation) is `Status:
    accepted` with no scope qualifier, while `roadmap.md:99` and
    `Zith--.md:1579` place `catch` outside Zith--. Entry added to
    `open-contract-conflicts.md` ("Catch Observation Scope") and to the
    `local-issues/README.md` triage list. Register count changed from eleven to
    twelve.
  - Gap, not registered: ADR-0054 (no-capture state literals as values) has no
    matching row in `impl-status.md`. `state` is Working (line 74), but the
    literal-as-value form is not named there. Needs a per-row check before
    deciding whether it is a gap or covered.
  - Gap, not registered: ADR-0055 (explicit ownership and pipelines) is
    `accepted design, implementation pending`, and has no row in
    `impl-status.md`. F-41 (`drop`) is rejected by ADR-0055, which is consistent,
    but the ADR's other rules (limited ownership transfer, retained references)
    are not listed as pending anywhere.
  - Not checked: ADR-0053 (union from `when`) is registered as a gap above in
    this audit. ADR-0046, 0063, 0071 need a row check against `impl-status`.
- ADR line checks, second pass (2026-12-27), resolving the pending items from
  the previous entry.
  - ADR-0054 (anonymous state literals): `Status: accepted for the Zith--
    iteration`. `impl-status.md:74` explicitly says anonymous state literals
    accepted by ADR-0054 are not in the implementation. No source or test
    matches `StateLiteral`/`AnonymousState`. The status document already states
    the limit, so the gap is only in the ADR's status wording, which does not say
    "not yet implemented". Gap, not registered; an owner wording fix.
  - ADR-0055 (explicit ownership and pipelines): `accepted design,
    implementation pending`. No row in `impl-status.md`. Gap, not registered.
  - ADR-0046 (C file surface, deferred `std/fs`): `accepted for the Zith--
    iteration`. Its "shipped surface has no file access" describes the past.
    `impl-status.md:177` now lists `c/fs` as Working. Consistent as history.
  - ADR-0063 (WASM interactive input, `ABI-WASM-INPUT-01`): `Status: accepted`.
    Its plan `docs/plans/wasm-playground-interactive-input.md` says `signed,
    implementation in progress`. `impl-status.md` has `input` (stdin) under
    Stdlib I/O but no row for the playground input contract. Gap, not
    registered: `impl-status` should carry a row or point to the plan.
  - ADR-0071 (VM sandbox): `Status: accepted`. Matches `impl-status.md:219`
    (VM v2 sandbox Working).
  - Remaining unchecked: ADR-0053 union-from-`when` is a known gap (see above).
    Full-text reads of ADRs other than those listed in the first ADR entry are
    still pending.
- scripts/, tests/, examples/, benchmarks/ cohort, first pass (2026-12-27).
  - `examples/test-command-demo/README.md`: the commands `zithc test --filter`
    and `--verbose` exist (`src/cli/cmd/info.cpp:102,123`). The files
    `intentional-failure.zithm` and `math.zithm` exist. Consistent.
  - `tests/soon/README.md`: the layout `tests/soon/string/` and the test naming
    match the directory. Consistent.
  - `fmt` and `fmt-check` targets exist, created only when `clang-format` is
    found (`CMakeLists.txt:799-800`), as the AGENTS.md describes. Consistent.
  - `scripts/agent-scheduler/templates/*.md`: 29 task templates cite
    `ctest -R '<regex>'` filters. Probe against the existing `build/` tree
    (`ctest -N`, no tests run). Every filter matches at least one test, so no
    template is a no-op. But many are weak. For example `sema|codegen|cinterop`
    matches only 2 tests, and `codegen` alone matches 1, with `sema` matching
    none. Gap, not registered: the templates rely on name filters that the test
    names do not reflect. Owner decision whether templates should name the exact
    test programs. Not changed.
  - Not yet read in full: the `scripts/agent-scheduler/templates/*` bodies
    beyond the commands, `scripts/README.byteask-usage-monitor.md`, and
    `benchmarks/cross-language/README.md`.
- benchmarks/ and scripts/ README pass (2026-12-27), read in full.
  - `benchmarks/cross-language/README.md`: consistent with `run.py` (flags
    `--iterations`, `--warmups`, `--repeats`, `--json-out`, `--zithc`; `CC` and
    `RUSTC` overrides; `build/zithc` default, else `zithc` from PATH at
    `run.py:57-64`), with `baseline.json`, `context.sequenta` and `module.sequenta`
    present. The statement that `ZITH_BUILD_BENCHMARKS=ON` fails is true:
    `CMakeLists.txt:571-572` raises a fatal error.
  - `scripts/README.byteask-usage-monitor.md`: the commands in the README all
    exist in the dispatch table (`scripts/byteask-usage-monitor.py`, lines
    1313-1323). Config clamps (`poll_seconds` min 5, `cooldown_minutes` min 0),
    file modes (0700 directory, 0600 files) and file names match the README.
    Consistent.
  - `scripts/agent-scheduler/templates/*`: see previous entry; bodies beyond the
    commands are still not read in full.
- memory/ cohort, second pass (2026-12-27), status-bearing notes checked against
  `impl-status.md` and `roadmap.md`.
  - Consistent: `memory/tests-and-defer-codegen.md` (defer implemented,
    `impl-status.md:154`); `memory/iteration-api.md` (`enumerate()` only as direct
    `for-in` source, `docs/Zith--.md:756`); `memory/cpp-interop-parked.md` (C++
    interop parked, `impl-status.md:290`); `memory/packages-lockfile.md`
    (`zithc create`/lockfile Working, `impl-status.md:222`).
  - Precision gap, not registered: `memory/stdlib-c-fs.md:40` says `stat` field
    access and directory listing are deferred with the `struct stat`/`dirent`
    layout decision. `impl-status.md:177` lists `c/fs` as Working without naming
    that deferral. The row needs a short qualifier, not a contract change.
  - Stale-status gap, not registered: `docs/plans/package-manager.md` is dated
    2026-10-29 and says "Implementação em curso" without saying which parts have
    shipped, while `impl-status.md` marks `zithc create` and `zithc deps list` as
    Working. The plan should record what has shipped, or point to the status doc.
  - Not read in full: the remaining ~45 `memory/` notes that carry no status
    claim.
- docs/plans/ cohort, status pass (2026-12-27), plans without a `Status:` line.
  - `bootstrap-slices-fnptr.md` and `standalone-c-toolchain.md`: status is in a
    blockquote (`> Status:`), so not a gap.
  - `package-manager.md`, `zith-minusminus-introduction-draft.md`: state is in
    `Estado:` lines. Covered by the earlier package-manager entry.
  - `docs-command.md`: still written as a plan ("Transformar `zithc docs` um
    gerador..."), while `docs/impl-status.md:231` lists `zithc docs` as Working
    (deterministic Markdown, interface/spec mode). Gap, not registered: the plan
    should record that it has shipped, or point to the status row.
  - `test-command.md`: no status line, but a complete "Estado atual" section
    (line 31) describes the shipped runner, consistent with `impl-status.md:225`
    (`zithc test` Working). Its "As mensagens formatadas usam FormatBuffer e @log"
    overlaps the F-43 rich-formatting conflict already noted in this audit; the
    plan does not say rich formatting is unsupported on HIR. No new register item.
  - `attributes-mvp.md`: a planning-tense document for `discardable` and
    `volatile`. Both are in the contract (`docs/Zith--.md:26`, `:142`, `:1504`) and
    in source (`src/hir/hir-attrs.hpp`), but `impl-status.md` has no row for
    `discardable` or `volatile`. Gap, not registered: add status rows, and mark the
    plan as shipped.
  - Not read in full: `lazy-skills.md` (its repository is outside this repo),
    `monolith-splits.md`, `own-mra-snapshots.md` (draft, out of Zith-- scope per
    its own text), `stack-budget-verification.md` (`Estado: rascunho`, Full Zith),
    `zith-minusminus-publicity.md`.
- docs/plans/monolith-splits.md (2026-12-27): the split inventory (which
  translation units exist and their responsibilities) matches the tree. The
  line counts are stale, dated 2026-10-15, and drifted for most files:
  frontend-context 330 vs 357, frontend-symbol-resolution 902 vs 919,
  compilation-session 882 vs 909, persistent-cache 788 vs 1082, codegen-emit-expr
  1029 vs 1080, hir-lower-expr-value 1703 vs 1929, frontend-expr-primary 742 vs 700.
  Gap, not registered: the plan is a dated snapshot, so either refresh the
  counts or say they are a 2026-10-15 snapshot in the table caption. The
  "Remaining Candidates" paragraph still cites 1703 lines for hir-lower-expr-value.
  Its execution contract (glob of `src/*.cpp`) matches `CMakeLists.txt:271`.
- docs/adr/ + docs/impl-status.md cohort, Zith-- scope, pass 2026-12-27.
  - ADR-0054 (anonymous state literals): not a gap. `impl-status.md:74` already
    qualifies the claim ("Anonymous state literals accepted by ADR-0054 are not
    included in this implementation claim; their support remains unverified").
    Only the ADR header ("accepted for the Zith-- iteration") is more positive
    than the status row. Gap, not registered: the ADR should say the
    implementation is pending, as ADR-0055 does.
  - ADR-0055 (pack spread in `also`): header says "accepted design,
    implementation pending"; already registered in open-contract-conflicts.
  - ADR-0063 (WASM interactive input): `Status: accepted`, but the plan
    `docs/plans/wasm-playground-interactive-input.md` says "signed, implementation
    in progress" and `docs/impl-status.md` has no row for the playground input
    path. `src/wasm/playground.cpp` already wires `readHostInputByte` into
    `vm.runMain`, so the feature is partially present. Gap, not registered: add a
    status row (Partial or Working once the ABI-WASM-INPUT promises are verified).
  - ADR-0013 (MRA) and ADR-0014 (ZPK): no `Status:` line in the header, and the
    body describes design. Confirmed previously; still open.
- docs/adr/ status inventory, all 78 ADRs, pass 2026-12-27.
  - Header inventory: 0011, 0012, 0013, 0014, 0015, 0016, 0022, 0023, 0036,
    0037 have no `Status:` line. 0013 and 0014 are the design-only ones already
    noted. 0036 is recorded as "superseded in part" in the header, not `Status:`.
    Gap, not registered: add a `Status:` line to each, so the inventory is
    mechanical. Owner decision is only needed for 0013, 0014 and 0036.
  - Zith-- scope ADRs with no `impl-status.md` reference (by number): 0045,
    0047, 0059, 0060, 0062, 0069, 0072, 0073. Feature-level coverage exists for
    most of them (`#[alignas(N)]` at `impl-status.md:81`, variadic slice at
    `:99`, `raw fn` at `Zith--.md`/`impl-status.md:77`, `[...]T` at `:99`). The
    ADR numbers are not cited, so a reader cannot trace the status row to the
    decision. Gap, not registered: cite the ADR in those rows. Exceptions to
    check: ADR-0062 (function-type packs) is "implementation pending" and the
    contract places `Ts...` in the Zith chapter (`docs/Zith--.md:467`), so the
    absence of a row is consistent; ADR-0073 is already a register item.
  - ADR-0072 (`@mov`, `$reg` generic operations) is full-Zith. It appears only
    in `docs/Zith-spec.md:46` and the specs folder, not in `docs/Zith--.md` or
    `src/`. Consistent with its scope; no action.
- docs/deltas/** cohort, pass 2026-12-27 (lifecycle and targets).
  - `generic-abi-type-identity.md`: `Status: review`, target `docs/Zith--.md#objetivo`.
    The change blocks were already imported. `docs/Zith--.md:1308` ("ABI de
    módulos"), `:1346` (`W6001`), `:1415`, and the summary at `:1544`-`:1548`
    carry the same content. ADR-0066 is accepted and implemented. The delta
    therefore sits in `review` after its import. Under the lifecycle in
    `docs/deltas/README.md`, it should move to `imported` and into `archive/`.
    The `impl-status` block still says "Release blocker", and that row no longer
    exists in `docs/impl-status.md` (no match for "Generic ABI and runtime type
    identity"). Gap, not registered: the delta describes a state that was
    superseded. Its file has an uncommitted edit from another author, so this pass
    did not change it. Owner action: mark `imported` and archive, or drop the
    `impl-status` block.
  - `example-globals-cross-reference.md`: `Status: draft`, a worked example that
    `README.md` names as an example. It targets `docs/Zith--.md#globals` (existing
    heading at `:519`) and adds a cross-reference to `## Const Fields` (`:549`,
    exists). Consistent. Owner decision: import or drop, or keep as the template
    example. It is not a contract gap.
  - `scripts/check-deltas.py` reports 2 active, 1 archived, and passes.
- docs/Zith--.md reference cohort, pass 2026-12-27 (section list and removed-features table).
  - Contract has 25 `##` sections; `impl-status.md` has 177 table rows across
    its own sections. Coverage was checked section by section for the removed-
    features table ("Restrições Removidas", `docs/Zith--.md:1457`).
  - Probed `build/zithc check` on the removed forms. `const fn`, `unique`/`share`,
    assignment to `let`/`const`, and `let x: mut i32` produce `E2010` as the
    table says. The bare-statement form `mut x: i32 = 1;` produces `E0001`
    ("expected an expression") at the `:`, not `E2010`. The table does not say
    which surface form it covers, so this is a wording gap, not a contract
    conflict. Gap, not registered: name the binding form in the table.
  - `impl-status.md:108` lists "memory qualifiers (`mut`, `lend`, `view`, `own`,
    `share`, `belong`)" as Working. The contract removes `mut`, `share` and
    `belong` (`E2010`). The row describes the lend/view slice in its own text, but
    the first column still lists removed keywords. Gap, not registered: drop
    `mut`, `share`, `belong` from that row label.
  - `impl-status.md:78` ("`const fn` Parse error") and the `E2010` removal in
    the contract agree on the outcome; the status wording ("Rejected by the
    parser") is slightly different from the diagnostic the compiler emits (E2010,
    `Zith--: 'const fn' is not supported`). Gap, not registered: say "E2010".
- docs/implementation-debt.md vs docs/impl-status.md "Known Debt", pass 2026-12-27.
  - `implementation-debt.md` item 10 (trait defaults and `dyn Trait` requirements
    still scan all loaded modules): the same debt is the open register item
    "Dynamic trait requirement visibility". `impl-status.md` Known Debt has no
    row for it. Gap, not registered as a new conflict (the register already
    holds it): add a Known Debt row that points to the register entry.
  - `implementation-debt.md` item 12 (migrate `Formatable.format` and
    `FormatBuffer` helpers to `lend dyn TextSink`, including `[]char` and fixed
    buffers): zero matches for "TextSink" in `docs/impl-status.md`. Gap, not
    registered: add a Known Debt row, or state in the debt file that it is
    stdlib-only and not a language-contract item.
  - Item 12 links to `/home/diogo/Zith/docs/adr/0022-stdlib-io-format-split.md`,
    an absolute path in the old checkout name. The same problem is in the
    absolute-link gap already recorded for `docs/implementation-debt.md`. Gap,
    not registered: make the link relative to `docs/adr/0022-...`.
  - Known Debt rows in `impl-status.md` (5) do not include items 3a, 6, or 9 of
    the debt file. Those need a per-item check before claiming a mismatch; not
    yet verified.
- implementation-debt.md items 3a, 6, 9 vs impl-status.md, pass 2026-12-27.
  - Item 6 (numeric and pointer narrowing): consistent with the Known Debt row
    at `impl-status.md:276`. No gap.
  - Item 9 (generic `HashMap<K, V>` and `DynArray<T>`): `impl-status.md:57`
    documents only `soon/collections/hash_map_u64`, a concrete `u64 -> u64` map.
    The debt file describes the generic `HashMap<K, V>` and a promoted
    `DynArray<T>`. Gap, not registered: add a status row for the generic
    `HashMap` and `DynArray`, or state which of the two is shipped.
    Its test references (`tests/test-generic-hashmap.cpp`,
    `examples/hash-map.zithm`, `examples/dyn-array.zithm`) exist.
  - Item 3a (VM v2 open-debt inventory, dated 2026-10-18): no matching Known
    Debt row. `impl-status.md` covers VM v2 only in the Working rows at `:219`
    and the top-of-file verification notes. Gap, not registered: either the
    debt inventory is closed (say so) or `impl-status` should carry its open
    items.
  - Item 3a also says "duas fatias de execução" was reopened and resolved, and
    that the native no-LLVM path returned (section D). That matches ADR-0036's
    "superseded in part" header. Already recorded; no new item.
  - Item 3a links to `/home/diogo/Zith/...` absolute paths. Same absolute-link
    gap as before.
- docs/Zith---implementation.md cohort, pass 2026-12-27 (Frontend, stdlib C
  surface, Testes sections), plus the test names cited across docs and memory.
  - `test-sema` does not exist. No `tests/test-sema.cpp`, no `add_zith_test`
    entry, and `cmake --build build --target test-sema` fails with
    `ninja: error: unknown target 'test-sema'` (verified this pass). The name
    still appears in `AGENTS.md:188-189` (the documented focused command),
    `docs/Zith---implementation.md:874` and `:889`, `memory/tests-and-defer-codegen.md:5,13`,
    and `memory/sema-literal-lowering-gotchas.md:120,152`. This is a high-impact
    gap: the repository's own focused-test example fails. Gap, not registered in
    the conflicts register because it is a stale test name, not a contract
    divergence. Owner or agent action: replace with an existing target (or
    restore the test) and update the five references. Not changed in this pass.
  - `test-frontend`, `test-frontend-modern-pipeline`, `test-cinterop`,
    `test-formatter`, `test-hir-lower-modern`, `test-enum-union-generics`,
    `test-generic-hashmap` are all registered in `CMakeLists.txt`. No gap.
  - `docs/Zith---implementation.md:44-46` (`const fn`, tag macros, missing
    initializers rejected) and `:53` (`mut`/`unique`/`share`/`belong` as E2010)
    match the contract and the probes recorded earlier. No gap.
  - The file is 907 lines in 17 top-level sections. Only the sections above were
    cross-checked; the rest (Sema, HIR, Codegen, Cache, Macros, Pipelines,
    Range) were not read in full. Still pending for a full pass.
- memory/ and plan path check, pass 2026-12-27 (automated existence check of
  `tests/`, `src/` and `stdlib/` paths cited in `docs/`, `memory/`, `AGENTS.md`).
  - Missing test sources cited only from `docs/plans/archive/**` or other
    archived plans: `test-capabilities`, `test-comptime-eval`,
    `test-introspection`, `test-trait-requires`, `test-type-construction`. Expected
    for archived plans; no action.
  - `tests/test-sema.cpp` is cited by `memory/tests-and-defer-codegen.md` and
    `memory/sema-literal-lowering-gotchas.md`. Same finding as the `test-sema`
    gap recorded above; the memory notes are the other five references to fix.
  - `tests/test-c-binder.cpp` and `src/cinterop/c-binder.cpp` appear only in
    `docs/plans/standalone-c-toolchain.md`, which marks them "(new)". The plan is
    still ahead of the code. Consistent; no gap.
  - `src/lsp/*`, `src/features/*`, `src/interp/ir-vm.cpp`, `src/ir/*`,
    `src/comptime/instantiate.hpp`, `src/comptime/interpreter.hpp`,
    `src/sema/capabilities.hpp` do not exist in this repository. The LSP now lives
    in `/home/diogo/zith-lsp` (`memory/lsp-vscode-folding.md` names that path).
    `docs/plans/zith-minusminus-beta-roadmap.md` cites `src/features/symbols.cpp`
    and `src/lsp/lsp-server.cpp` without saying they are in the other repository.
    Gap, not registered: add the repository name next to those paths. The
    `src/ir`, `src/interp` and `src/comptime` references appear in
    `docs/plans/archive/**` only, so no action.
  - 27 active files (outside `docs/archive/**`) contain `/home/diogo/Zith/`
    absolute links. This is the absolute-link gap recorded earlier, now counted:
    the set is `docs/` plus `memory/`, not only the two files noted before. Not
    changed in this pass.
- memory/ cohort, pass 2026-12-27 (headers of all 59 notes; spot checks against
  code and status for the notes that make status claims).
  - Headers read for all 59 files. Notes that assert status or a current
    surface: `nra-design`, `vm-v2-state`, `sema-nonnull-narrowing`,
    `test-command-coordination`, `stdlib-io-format`, `stdlib-io-result`,
    `wasm-playground-asyncify-input`, `tests-and-defer-codegen`, `stdlib-c-fs`.
  - Consistent with code or status, no gap: `sema-nonnull-narrowing` (names
    `provenNonNullExprs` and `E3005`, both present, and cites impl-status);
    `stdlib-io-result` (`stdlib/soon/result.zithm` exists and is Working at
    `impl-status.md:58`); `wasm-playground-asyncify-input` (the
    `Asyncify.handleSleep` path exists in `tests/test-wasm-runtime.mjs:60`, and
    `src/wasm/playground.cpp:415` calls `host_read_byte`). Its missing ADR-0063
    link is a minor gap, not recorded as a conflict.
  - `tests-and-defer-codegen`: `tests/test-macro.cpp` and `tests/test-codegen.cpp`
    exist. The `test-sema` reference is the already-recorded gap.
  - Not read in full: the body of the 45 notes without a status claim, and
    `nra-design` (334 lines) and `flat-containers-cache` (156 lines) beyond the
    header. Still pending.
- scripts/agent-scheduler/templates/*.md (29 files) test filters, pass 2026-12-27.
  Checked every `ctest -R '<pattern>'` against the 56 test names registered
  in the build tree (`ctest -N`, run this pass). Method: grep -E against the name
  list, so the count is exact for the current build.
  - No filter matches zero tests. The earlier concern that `sema` matches zero
    tests is true for `sema` alone, but no template uses `sema` alone. Every
    filter also carries another alternative.
  - Six templates have a filter that matches only `test-codegen`:
    `task-04-monolith-codegen`, `task-07-monolith-codegen` (`codegen`),
    `task-05-c-abi-struct-by-value` (`c-binder|codegen`), `task-09-hir-initializers`
    (`sema|codegen`), `task-24-debt-narrowing-overflow`
    (`cast|codegen|literal|narrow`), `task-25-debt-range-residual`
    (`range|control|codegen|index`). For `task-09`, the work is in
    `src/hir/hir-expr.hpp`, and no filter selects an HIR test (`test-hir-lower-modern`
    and `test-hir-compatibility` exist). For `task-24`, the work is narrowing
    diagnostics, which the frontend and sema tests cover, not codegen. Gap, not
    registered as a conflict: the filters are too narrow for what the templates
    change. Fix: extend each filter with the test that covers the touched area
    (e.g. `hir-lower` for task-09). Not changed in this pass.
  - Tool-specific: `ctest -R` matches substrings, so `codegen` also matches any
    future name containing it. Acceptable.
  - Bodies of the templates beyond the command lines were not read in full.
- docs/research/** cohort, pass 2026-12-27 (header inventory of the 23 notes
  outside `local-issues/`, plus the 2026-12-23 generics-traits audit family).
  - Header inventory: 19 notes have a Date or Status line. Not dated, no status:
    `amortized-resource-model`, `atomic-fork-merge-semantics`, `musl-llvm-link-failure`,
    `nia-approaches`, `reproducers/optional-slice-blanket/README`,
    `stdlib-design-inspiration`, `stdlib-references-go`, `stdlib-references-zig`,
    `zith-test-system-comparison`. Gap, not registered: add a Date line to each.
  - `ci-errors-2-and-4-2026-11-01.md`: dated investigation with its own state line
    ("as correções ... foram implementadas"). Consistent as history; the note says a
    fresh CI run is needed. No gap.
  - `generics-traits-*` (9 notes, 2026-12-23): the register holds only
    `generics-traits-beta-queries`' findings. The remaining notes contain findings
    that are evidence gaps by their own classification ("Coverage gaps without a
    confirmed defect", "Test gap: generic-instantiation explosion boundary"). Those
    are test-coverage items, outside the register's scope (contract divergences
    only). Gap, not registered: the test-gap items should go to a test backlog
    or the debt file. The beta audit's "Candidate ticket" text is not a contract
    item.
  - Conflict with current docs: `generics-traits-beta-audit.md:342` says
    "`soon/result` remains outside the advertised beta API". Current docs do not
    say that: `impl-status.md:58` marks `soon/result` Working and ships `Result<T, E>`,
    and `docs/plans/stdlib/dynarray-result-panic.md:45` and
    `soon-thread.md:42` treat it as canonical. The audit is dated 2026-12-23 and
    may be superseded, but no current document records the change. Gap, not
    registered: state whether `soon/result` is in the advertised beta API.
  - `generics-traits-beta-audit.md:373`: the generic-instantiation explosion test
    (`tests/test-generics-mono.cpp:214`) accepts success or `GenericExplosion`, so
    it does not check the 1024-instance limit. This is a test-strength gap; no
    contract conflict.
- archive/ and docs/archive/** decision, pass 2026-12-27.
  - Scope: `archive/` has 9 files (`agent-scheduler/{board,manifest}.md`,
    `execution-ir-v1/*` (5 source files), `seq-vm-orientation.md`,
    `sequenta-modules.md`), no README. `docs/archive/` has one file,
    `Zith-spec-full.old.md`. The earlier handoff figure of "cerca de 60 links
    quebrados em docs/archive/**" is 59 links in that one file, of which 17 of
    19 unique relative targets are broken (the file sits one directory below
    `docs/` and its links were not rewritten after the move).
  - Decision proposed, not applied: treat `archive/` and `docs/archive/**` as
    non-contractual history. Evidence: `docs/archive/Zith-spec-full.old.md`
    declares "Status: archived ... not an active specification surface";
    ADR-0024 (`:14`, `:73`), `docs/implementation-debt.md:430-434`, and
    `memory/execution-ir-drawing.md:9`, `memory/vm-v2-state.md:23`,
    `memory/audit-cleaning.md:10` all state that the execution-IR v1 code is
    removed from the active tree. Owner decision: adopt the rule in
    `docs/deltas` or `docs/README`, then add an `archive/README.md`. Not applied in
    this pass.
  - Gap, not registered: `memory/branch-protocol-draft.md:19` points to
    `docs/Zith-spec-full.md` (the file was moved to `docs/archive/`
    as `Zith-spec-full.old.md`). Fix: update the path.
- Contract pass 2026-12-27, "Macros", "Diagnósticos e warnings" and
  "Restrições Removidas" of `docs/Zith--.md` against `impl-status.md` and the
  current `build/zithc`.
  - Registered in `open-contract-conflicts.md` (now 14 entries):
    `W6001` severity (contract says warning, `impl-status` says note, catalogue
    says `W`, emitter uses `Note`); removed keywords `mut`/`share`/`unique`/`belong`
    as statements (contract says `E2010`, compiler gives `E0001` or `E2001`;
    `impl-status.md:108` lists them as Working).
  - Matches confirmed by probe: `const fn` (`E2010`), `global`-less `const` without
    initializer (`E2010`), assignment to `let` (`E2010`), `++` (`E2010`),
    non-constant enum discriminant (`E3001`), `break` outside a loop (`E2010`),
    `mut` parameter qualifier (`E2010`).
  - Diagnostic code table: every code listed in "Diagnósticos e warnings" exists
    in `src/diagnostics/error-codes.hpp` with the stated number.
  - Gap, not registered: `docs/Zith--.md:1415` lists `W6001` among diagnostics,
    which is the same question as the registered item.
  - Not yet cross-read in this pass: `Macros` body beyond the examples,
    `Imports Platform-Specific`, and `Roadmap de Zith--` past the "Já implementado"
    list.
- Contract pass 2026-12-27, "Imports Platform-Specific", "Diagnósticos e
  warnings" recheck, "Já implementado" list, and "Fora do núcleo" of
  `docs/Zith--.md`, against `impl-status.md`, stdlib and `build/zithc`.
  - Registered in `open-contract-conflicts.md`: unresolved-import diagnostic text.
    The contract (`docs/Zith--.md:1449`, also `docs/Zith---implementation.md:582`)
    says `could not resolve import 'foo'; missing generic module or matching
    platform variant`. The compiler emits `E1006 could not find module 'nosuch';
    check its spelling, path, and configured import roots, ...`, and tests
    (`tests/test-frontend-context.cpp:754`, `tests/test-wasm-playground.cpp:117`)
    pin the `could not find module` text.
  - Matches confirmed by probe: `.zithm` is imported and `.zith` is not
    (`import b` with only `b.zith` gives `E1006`); the `std/test` macros and
    helpers listed in the contract all exist in `stdlib/std/test.zithm`; the
    `tests/test-trait-*`, `test-interface-*`, `test-generic-constraints` files
    exist; `use` gives `E2010`; `::` gives `E0001`; `fail` is an unknown identifier
    (`E2001`); `dyn Foo` with an unknown trait gives `E2001`.
  - Gap, not registered (status, not contract): `view dyn T` as a parameter type
    is accepted by `check` but a call that uses it fails in `run` with `E2007`.
    The contract places `view dyn` outside the core ("Fora do núcleo"), and
    `impl-status.md:102` does not mention it. Needs a status row or a probe-backed
    test before the contract wording is settled.
  - Gap, not registered: `impl-status.md` has no row for the platform-variant
    import rules; the row at `impl-status.md:46` mentions them only in passing.
  - Not yet cross-read: `Macros` body text after the examples; `Zith--.md` Roadmap
    list after "Já implementado" and the "Fora do núcleo" items `comptime` and
    `ownership full NRA` against `impl-status`.
- Contract pass 2026-12-27, "Macros" body and the "Fora do núcleo" items
  (`comptime`, full NRA) of `docs/Zith--.md`.
  - Registered (now 16 entries): `raw macro dbg(x) { @println(x) }` is marked
    `// Aceite`, but a call fails with `E2011 unknown macro 'println'`, because
    `println` is a function and `@name(...)` resolves macros.
  - Matches confirmed by probe: `macro add(a, b)` used with `@add(1, 2)` passes;
    `raw macro` with a `identifier...` variadic and `defer` passes `check`; a
    `@check` in a macro body passes; `tag Box(...)` gives `E2010` at top level;
    `tag macro` gives the contract's message ("tag macros are not supported; use a
    normal or raw macro"); `comptime fn` gives `E2010`; `@comptime(x)` gives
    `E2011 unknown macro 'comptime'`. `impl-status.md:50` and `:295` agree with the
    contract that `comptime` and full NRA are outside Zith--.
  - Gap, not registered: `impl-status.md` has no row for the `raw macro`
    variadic-with-`defer` expansion described in the contract's Macros section.
    The contract text describes it; only the test suite covers it (not checked here).
  - Contract cross-check of `docs/Zith--.md` against `impl-status.md` is now
    complete for the sections read in the passes above. It is not complete for
    the contract as a whole: the `Bindings` to `Controlo de Fluxo` body, `Tipos`,
    and `Ownership` were not re-read against `impl-status.md` in these passes.
  - Still pending for the objective: `docs/Zith---implementation.md` (Sema, HIR,
    Codegen, Cache, Variadic, Defer, Named blocks, Pipelines, Packs, Range), the
    `docs/plans/**` and `memory/` bodies, and the Coverage Ledger update.
- Contract pass 2026-12-27, "Bindings", "Parâmetros e Self", "Inferência de
  Retorno" of `docs/Zith--.md`, against `impl-status.md` and `build/zithc`.
  - Matches confirmed by probe: `let x; x = 1; x = 2;` rejects the second write
    (`E2010`); `let x: i32; x = 1;` is accepted; `let p; p.x = 1` and a parameter
    `fn set(p: P) { p.x = 1 }` are rejected (`E2010`); `var p: P` accepts the same
    write; `let [a, b]: i32 = 7` and `let [l, r] = |3, 4|` are accepted;
    `const y = x` with a non-constant `x` gives `E2010`; a default before a
    non-default parameter is rejected at the declaration; `add(7)` with a trailing
    default is accepted; a directly recursive function with an inferred return
    type gives `E3002`, and so does a mutually recursive one.
  - Gap, not registered (status only): parameter defaults have no own row in
    `impl-status.md`. The contract describes the rules (ordering, type check per
    default); the compiler enforces them (`src/sema/sema-decl.cpp:1267`,
    `E3001 parameter default type mismatch`). Add a status row citing the test.
  - Gap, not registered (status only): the default-ordering rule uses `E3001`
    ("TypeMismatch" in the code table at `impl-status.md:247`), and the same code
    is used for a default whose type does not match. The contract does not name a
    code for either case, so the code table should say which codes cover defaults.
  - Gap, not registered: `fn f(a: i32 = 1, b: i32)` with the declaration rejected
    means the `E2007` arity error seen at the call site (`f()`) is not reached in
    the normal flow; the test coverage for this is not checked here.
- Contract pass 2026-12-27, "Controlo de Fluxo" (`docs/Zith--.md:619-~790`:
  conditions, `return`, `else`, `while`, `when`, boolean operators, ranges, `for`
  iteration, `enumerate`) against `build/zithc` and `impl-status.md:118, 150, 151`.
  - Matches confirmed by probe: `if a` without parentheses gives `E1011`; `if (a)`
    and `if (not a)` and `if not a` are accepted; `else if` and `while` give
    `W1008`; `else (cond)` is accepted; `return 0 }` without `;` gives `E1002`;
    `when` with the canonical `(pattern) body, (_) body` form is accepted;
    `a or b and c` parses and checks; `or` on an `i32` gives `E3001`; `if` with an
    integer gives `E3001`; `x xor 3` on integers is accepted; `in` with an integer
    range is accepted; `for (i in 0>..<10)` is accepted; `x in 2.0..<4.0` on `f64`
    is accepted; `for` over a float range is rejected (`E3001`); `for (x in v)`,
    `for (x in move v)`, `for (x in lend v)` and `for (x in lend a)` with struct
    field writes are accepted; `v.enumerate()` as `for` source is accepted with
    `e.index` and `e.value`; `let e = v.enumerate()` gives `E2010` as the contract
    says; `for { ... break; }` is accepted.
  - Not a divergence: `enumerate(v)` as a free function gives `E2001`, and the
    contract only describes the method form.
  - Gap, not registered (status only): `impl-status.md:150` states `enumerate()`
    yields elements with `i64` index, and the probe confirms `e.index` as `i64` is
    accepted. The status row is consistent; the gap is that no row names the
    `E2010` rejection outside `for-in` (the contract's Controlo de Fluxo text does).
  - Gap, not registered (status only): `docs/specs/iteration-api.md` says
    "Status: implemented subset" and points to the contract, but its own
    `enumerate()` text is in the English spec; the Portuguese contract and the spec
    should agree on the rejection rule. Not checked line by line here.
  - Not cross-read in this pass: `Controlo de Fluxo` lines after the `enumerate`
    section (user-defined iterators with `view`/`lend` rejection, `Counter` in
    `soon/counter`), and the `Tipos` and `Ownership` sections.
- Contract pass 2026-12-27, end of "Controlo de Fluxo" (`docs/Zith--.md:776-~870`:
  `Counter`, `not` in loop clauses, optional conditions, `must`, labels, `dock`/`jump`,
  `defer`) against `build/zithc`, `impl-status.md:59, 146, 154`.
  - Matches confirmed by probe: `for (var i: i32 = 0), (not done), (...)` and the
    `(k < 3)` flat three-clause form are accepted; `outer:` labels with `continue
    outer` are accepted; `break foo` with no active loop gives `E2010`; `if (x)`
    for a `?i32` is accepted; `if optional x` gives `E2010` with the message
    "optional conditions are implicit; use 'if (x)' where x has type ?T" (the
    removed form has its own diagnostic, as the contract says); `defer { g(tmp); }`
    followed by `let tmp` in the same block is accepted when no exit precedes
    the binding, and an exit before the binding gives the contract's exact message
    `defer may run before captured binding 'tmp' is initialized` (`E2010`).
  - Gap, not registered (status only): the contract's "`Counter` returns `null` for
    zero step" is not probed by value; `k2` only shows the call type-checks as
    `?Counter`. `impl-status.md:59` says zero steps are rejected, which agrees in
    meaning, but no test in the audit pins the `null` result. Check the test
    before the contract sentence is relied on.
  - Gap, not registered (status only): the removed `optional expr` condition form
    and its `E2010` message have no row in `impl-status.md`. The contract mentions
    the diagnostic without naming it.
  - Not cross-read in this pass: `Tipos` and `Ownership` of `docs/Zith--.md`, and the
    named-block section after line 870.
- Contract pass 2026-12-27, "Tipos" first section (`docs/Zith--.md:992-~1100`:
  `component`, `type` wrapper, `alias`, `raw fn`, `#[raw("motivo")]`, C-header
  `W2031`, `#[safe]`, anonymous functions) against `build/zithc` and
  `impl-status.md:77, 101, 181`.
  - Matches confirmed by probe: `component` with `[x, y]: f32` and a method is
    accepted; a `component` field of its own type gives `E3001`; `type UserId = i32`
    needs an explicit cast (`n as UserId`, `id as i32`), and returning `i32` where
    `UserId` is declared gives `E3001`; `alias` is transparent; calling a `raw fn`
    without `raw` gives `E2030`; `raw` on a normal call gives `E2010`; `raw fn` used
    as a value gives `E2010`; `#[raw("...")]` on a normal function gives `W2029`;
    a C-header function called with `raw` gives `W2031`, without `raw` gives
    `E2030`; `#[safe] fn ... = extern c_add;` called without `raw` passes `check`
    with no warning (the run link failure is only the unbuilt C source in the probe).
    Anonymous functions with `: R` are accepted as arguments and in `let`; a closure
    over a local (`a + k`) gives `E2001 unknown identifier 'k'`, as the contract says.
  - Gap, not registered (status only): `#[safe]` with an explicit `raw` call gives
    `E2010`. The contract says the alias "pode dispensar o marcador"; it does not
    say a `raw` call is an error for that alias. `impl-status.md:77` also does not
    say this. Decide whether `raw` on a `#[safe]` alias is an error (then the contract
    says so) or accepted (then the compiler changes). Probe: `tmp/zprobe/ty/s1.zithm`.
  - Gap, not registered (status only): the contract says `raw` on a non-raw
    function "é um erro" with no code; the compiler uses `E2010`. The code table
    (`impl-status.md:247`) does not cover this use.
  - Not cross-read in this pass: `Tipos` after the anonymous-functions section
    (line ~1100 to 1231), and `Ownership`.
- Contract pass 2026-12-27, rest of "Tipos" (`docs/Zith--.md:1100-~1230`: slice and
  array intrinsics, layout, `#[alignas]`, field visibility, uninitialized bindings,
  array broadcast) against `build/zithc`.
  - Matches confirmed by probe: `@lengthOf`, `@ptrOf` on slices and literals, and
    `@sizeOf(i32)` in the contract's example pass; `let p: *i32; var s: []i32; ...`
    with no reads passes; a read of an unwritten local gives `E2010`; `raw` read
    passes; `a[0] = 5` with no read passes, and `return a[1]` after a partial write
    gives `E2010` as the contract says; `var zeros: [40]i32 = 0` broadcast and
    `var points: [3]Point = Point{...}` pass; `[2][2]i32 = 0` gives `E3001`;
    `*char` does not convert to `[]char` implicitly (`E3001`); `#[alignas(64)]` on a
    struct and on a local is accepted; `#[alignas(3)]` gives `E2010` with a
    power-of-two message.
  - Cross-module field visibility (two files): private `data` through `.` gives
    `E2006`; `pub` `open` passes; `mod sibling` passes from `import box` in the same
    directory; a private field in a struct literal from another module gives `E2006`.
  - Gap, not registered (status only): the contract says `@alignas` "is rejected
    when the ABI cannot prove the layout"; no probe covers the C-ABI rejection, and
    `impl-status.md` has no `#[alignas]` row to confirm it. Check that row exists.
  - Gap, not registered (status only): `mod(2) deep` (two levels) is accepted in a
    struct declaration; the depth rule is not probed across a directory tree in this
    pass.
  - Not cross-read in this pass: `Ownership` text after line ~1230 (only the first
    paragraph was read) and `Opaque tagged` (line ~1240 onward).
- Contract pass 2026-12-27, tagged-union narrowing (`docs/Zith--.md:1273`), probed with
  `build/zithc --no-cache check`:
  - `let a: A = u;` inside `if (u is A)` passes.
  - `let a: A = raw u as A;` outside any branch passes.
  - The same `raw u as A` inside the branch gives `E3003`. Divergence registered as item 18
    in `open-contract-conflicts.md`.
  - Not re-verified in this pass (still open for the "Ownership" and "Opaque tagged"
    cross-read, pending item 1 of the handoff): `Ownership` (`docs/Zith--.md:1231-~1240`),
    `Opaque tagged` (`~1240-~1300`), tag durability, and the ABI section after line ~1300.
- Contract pass 2026-12-27, "Ownership" (`docs/Zith--.md:1231-1240`) and "Opaque tagged"
  (`docs/Zith--.md:1240-1270`), probed with `build/zithc --no-cache check`:
  - Matches: `view` parameter write gives `E4004`; `bump(q)` without `lend` gives `E4005`;
    `bump(lend q)` passes; `unique` parameter gives `E2010` with the exact contract message;
    `share q` as call argument gives `E4007`; the same binding passed twice gives `E4005`;
    `let x: u32 = d` with `d: opaque` gives the exact contract message, with code `E3001`.
  - Matches: `d as raw opaque` passes (contract `opaque as raw opaque`, unchecked payload).
  - Not a contract conflict, recorded as a probe result: `mut q` as call argument gives
    `E0001` (`expected ')'`). The contract lists `mut` among the rejected call annotations
    with `E4007`. The parser rejects `mut` before the ownership check.
    Decide whether the contract should name the parse error for `mut`, or whether the
    compiler should give `E4007` for it. Registered in `open-contract-conflicts.md` as the "Mut As A Call Argument Annotation" item (19 items in total).
  - Not verified in this pass: `opaque as T` returning `?T` and the `null` case, the
    `Registry durável` text, and the fingerprint text (`docs/Zith--.md:1270-1303`).
- Contract pass 2026-12-27, "Opaque tagged" tail, "ABI de módulos", "Macros", "Diagnósticos e
  warnings" and "Imports Platform-Specific" start (`docs/Zith--.md:1303-1423`), probed with
  `build/zithc --no-cache check`:
  - Matches: `tag macro Box(...)` gives `E2010` with the message "tag macros are not supported;
    use a normal or raw macro"; `#[nosuch]` gives `W2028`; `#[inline]` (unknown) gives `W2028`;
    `#[test]` on a struct gives `W2029`; `#[alignas(16)]` on a struct passes; `raw fn` called
    without `raw` gives `E2030`.
  - Divergence, already registered: `W6001` severity (contract warning, `impl-status.md:250`
    note, catalogue `W`, emitter `Note`). Item "Cache ABI Mismatch Severity (W6001)".
  - Not verified by probe (status only): the 128-bit canonical id symbol encoding
    (`<>` and `@hi:lo`, documented as provisional), the `component` vs `struct` field-order
    identity rule, `W2031`, `E2008`, `E2024`, `E2027`, `E3005`, `E3009`, `E5001`, `E5002`,
    and the `unsupported external global` VM message.
  - Not read: `docs/Zith--.md:1423-1582` (rest of "Imports Platform-Specific" and the
    sections after it).
- Contract pass 2026-12-27, "Restrições Removidas" table, "Fora do Escopo Atual" and
  "Roadmap de Zith--" (`docs/Zith--.md:1423-1582`), probed with `build/zithc --no-cache check`:
  - Matches: `global` gives `E2010` with the `const` suggestion; `x++` gives `E2010`;
    `const fn` gives `E2010`; assignment to a `const` binding gives `E2010`; `const` without
    initializer gives `E2010`; non-constant enum discriminant (`A = g()`) gives `E3001`;
    `break nope` gives `E2010` (contract: "break label sem label ativo"); a `void` function
    whose body discards a value gives `E2026` with the `_ = expression;` hint; `!true` is a
    parse error (`E0001`), matching "parse error".
  - Not a new conflict: `mut` as a binding qualifier gives `E0001` (statement) and `E2001`
    (as the statement form in another probe). This is the existing item "Removed Binding
    Keywords Diagnostics", which already records the `E2010` versus `E0001`/`E2001` mismatch.
  - Observation, not a conflict: `while` gives `W1008` (deprecated). The contract does not
    mention `while` in its table; `impl-status.md` does not list it either. Status gap to
    confirm with the owner: is `while` a supported form or a deprecated alias?
  - Matches by the "Já implementado" list (status only): `if`, `when`/`match`, `for`,
    pipelines, `defer`, `#[test]` surface, `std/test` helpers, and `dyn` method dispatch
    were not re-probed in this pass.
  - Not verified: `dyn` non-method surface (`view dyn`) and the `ADR-0054` state literal
    claim (the contract says it is accepted design, not implemented).
  - Remaining unread: none in `docs/Zith--.md` after this pass (1-1582 read). Cross-read of
    the "Já implementado" list against `impl-status.md` is partial, as recorded above.
- Contract/implementation pass 2026-12-27, "Sema" (`docs/Zith---implementation.md:198-327`),
  probed with `build/zithc --no-cache check`:
  - Matches: recursive call cycle with inferred return gives `E3002` with the "explicit return
    type" message; `const c = g()` gives `E2010` (`isConstantExpression` rejects calls);
    assignment to a `let` gives `E2010`; `&y` of a local returned gives `E4008`.
  - Matches: `self` implicit and `var self` methods mark the receiver as moved (`E4001` on a
    later read of `p`); `self: lend P` and `self: view P` do not move it (both pass).
  - Matches: `let x: i32;` without initializer passes, as the text does not forbid it.
  - Not verified in this pass: `PerModuleSema::coerceValue` for string literal to `[]char`,
    `E0003 InvalidEscape` for `\q`, `@canonicalType`, `p.Trait.method()` dispatch, and the
    rest of the section (lines 328-907 of the file), which is still unread.
- Implementation pass 2026-12-27, "Sema" tail (`docs/Zith---implementation.md:328-447`), probed
  with `build/zithc --no-cache check`:
  - Matches: `let x: i32; let y = x;` gives `E2010` (used before initialized); a parameter
    without default after one with default gives `E3001`; `continue nope` gives `E2010`;
    `d.s` on a `dyn Trait` gives `E3001` "field access on non-struct type having type 'dyn Sh'";
    `d.area()` on `dyn Sh` passes; `and`, `xor`, `not` as written pass; `f(1)` with a default
    second parameter passes.
  - Matches: `implement Q as Sh` with a `trait` works; `implement Q as Sh` with an `interface`
    gives `E2025` (interfaces are structural), consistent with the Sema text.
  - Not verified in this pass: `TypedMap::traitQualifiedReceiverBase` and `p.Trait.method()`,
    `E2008` for two traits exposing the same name, `?dyn` niche and "narrow it after 'is null'",
    `view`/`lend` receivers in trait calls, the `lowerImplementBlock` `*i32` owner error, and
    `enum` discriminant overflow messages.
  - Remaining unread in this file: lines 448-907 (HIR, Codegen, Cache, Variadic, Defer, Named
    blocks, Pipelines, Packs, Range, Tests).
- Implementation pass 2026-12-27, "HIR" start and "Codegen", "Opaque tagged" and "Import
  Resolution" (`docs/Zith---implementation.md:448-577`):
  - Conflict, registered as "Opaque Tag Derivation In The Implementation Document" in
    `open-contract-conflicts.md`: the implementation text says the typeId is FNV-1a of
    `moduleNamespace:HIR TypeId`, and that there is no global registry. The code assigns tags
    from the durable `canonical-any` registry in canonical-id order (`runtimeTagForCanonicalType`
    defers to `resolveCanonicalTags`). The contract matches the code. Stale text, not a
    behaviour conflict.
  - Matches by code reading (not by probe): `HirMakeOpaque`/`HirOpaqueCheck`/`HirOpaqueCast`
    carry `canonical_id` and `type_id` as stated; `returns_ptr` covers `opaque as raw opaque`.
  - Not verified: the Codegen section details, the `emitConstGlobals` order, `W`/`R10003`
    lowering, and the platform-variant order (lines 556-589 match the Import section of the
    contract by reading, not by probe).
  - Remaining unread in this file: lines 578-907.
- Implementation pass 2026-12-27, "Cache e ZIRL", "Variadic Slices", "Defer", "Blocos Nomeados"
  (`docs/Zith---implementation.md:578-707`), probed with `build/zithc --no-cache check`:
  - Matches: `f(...s)` with a fixed-only signature gives `E2007` ("slice forwarding requires the
    final variadic slice argument"); `f(1, ...s)` with `xs: [...]i32` passes; `f(1, 2, 3)` passes;
    `defer { return 2; }` gives `E2010` (deferred body cannot contain return); a duplicate named
    block `blk` gives `E2034`; a single named block passes.
  - Stale text, not a behaviour conflict: the implementation text says "a versão de formato ZIRL
    está em 17 (`kFormatVersion` em `src/zirl/zirl-header.hpp`)". The code has
    `kContainerVersion = 25` and `kCompilerAbiVersion = 1` in `zirl-header.hpp`, and no
    `kFormatVersion`. Registered in `open-contract-conflicts.md` as "ZIRL Format Version
    Reference".
  - Not verified: `#[discardable]` on a call with a discarded result (`v6` passed, but it is
    not a negative probe), `E2032`/`E2033` named-block position and scope-argument errors, the
    `#[scope]` desugaring, and the cache section list.
  - Remaining unread in this file: lines 708-907.
- Implementation pass 2026-12-27, "Blocos Nomeados" tail, "Pipelines", "Expansão de Packs",
  "Range literal, in e Contains", and "Testes" (`docs/Zith---implementation.md:708-907`):
  - Read in full. This closes `docs/Zith---implementation.md`, except for the probes below.
  - Test-name check against `CMakeLists.txt`: all named tests exist as `add_zith_test` targets
    except `test-sema` (no target and no `tests/test-sema*.cpp` file in the tree; the
    `AGENTS.md:188-189` and doc references to `test-sema` are stale). `test-vm-v2` exists
    as a plain `add_executable`/`add_test` (line 686), not `add_zith_test`, so it is present.
    The `test-sema` gap is a documentation conflict, recorded below as an owner decision.
  - Matches: `for (n < 2)` form passes (`p6` ran without error); `enumerate()` as the source of
    `for (e in xs.enumerate())` passes (`p3`); `if` stage with `it` branches passes (`p7`);
    `|> f(it)` passes (`p8`).
  - Conflict, registered as "Control Pipeline Stage Whose Branch Calls A Function": the
    `if` stage whose branch is `f(it)` gives `E2026` (`p9`), while the text says the stage keeps
    the normal control expression result.
  - Probe error recorded for honesty: the first `while` stage probe and `blk2:` at top level
    gave parse errors; those are my probe mistakes, not contract checks, and are not counted.
  - Not verified: `E2032`/`E2033` named-block position and scope-argument errors, the `#[scope]`
    desugaring, `dyn` non-method surface, `while` as a pipeline stage (the text says it is
    rejected; not probed in this pass), and the `Testes` list beyond names.
- Plans pass 2026-12-27, `docs/plans/**` (72 files, 30 at the top of `docs/plans/`), starting with
  the four plans named in the handoff, probed with `build/zithc --no-cache`:
  - `docs-command.md`: matches. `zithc docs` generates Markdown ("# API Reference"); `--interface`,
    `--spec`, `--mode=spec` are accepted; `--spec --interface` and `--mode=interface --spec` give
    "conflicting docs modes". Plan body line 39 (default `interface`) and the conflict rule match.
    Not verified: the mode content difference (`interface` vs `spec` output) and the JSON format
    (the plan says it is a later phase, so it is not expected).
  - `package-manager.md`: partly matches. `zithc deps` lists `list|add|remove|resolve|publish|
    unpublish|update`. The plan (line 29) says `list/add/remove/resolve` are implemented and
    `publish`, `unpublish`, `update` are stubs. The header line 3 still says "Implementação em
    curso" and is dated 2026-10-29, so its status line is stale against line 29. Not verified:
    that `publish`/`update` are stubs (not probed).
  - `attributes-mvp.md`: the plan's scope (`#[discardable]` on functions, `#[volatile]` on
    variables, ZIRL/cache persistence) matches the attribute classifier (`attribute-classify.hpp`
    lines 35 and 46). The plan has no status line, so its delivery state is not recorded in it.
    Not verified: the ZIRL/cache persistence of `discardable`.
  - `monolith-splits.md`: has "Completed Splits"; matches the monolith list in
    `implementation-debt.md` ("Não há candidatos ativos"). Not verified by probe (structural only).
  - Not read in this pass: the other 68 plan files, beyond the status lines shown above.
- Plans pass 2026-12-27, status lines of the rest of `docs/plans/**` (lines 61-72 of the list, and
  `lazy-skills`, `own-mra-snapshots`, `stack-budget-verification`, `zith-minusminus-publicity`):
  - `tiny-c-backend.md` says "planned, not started". The name is close to the existing
    `libtcc` path: `src/cc/driver.cpp` uses `compileWithTcc` (`CCompileBackend::LibTcc`) and
    CMake finds `libtcc.h` (`ZITH_TCC_FETCH`). The plan describes a Zith-owned C object emitter,
    which is a separate, unstarted piece. Gap in the plan's text: it does not say that libtcc is
    already the current C backend, so a reader could take the existing `tcc` code as the plan's
    work. Status gap, not a contract conflict.
  - `lazy-skills.md`, `own-mra-snapshots.md`, `stack-budget-verification.md`: draft or discussion
    status, consistent with "rascunho" and "design" wording. Not probed (not in the compiler).
  - `zith-minusminus-publicity.md` points to `impl-status.md` as the authority, which matches the
    AGENTS.md rule.
  - Status lines with a claim to check against code (not probed yet): `variadic-macros-and-defer`
    ("implemented"), `vm-v2` ("Zith-- parity slice implemented"), `wasm-playground-vtables`
    ("implementation"), `wasm-playground-interactive-input` ("implementation in progress").
  - Probed status claims (2026-12-27): `variadic-macros-and-defer` "implemented": a macro call
    `@sum3(1, 2, 3)` checks (`vm1`), and `defer { x = 2; }` checks (`vm2`). `vm-v2` parity:
    `defer` with `return x + 40` runs on the VM (`run --virtual-machine`) and natively, both exit
    42 (`vm3`). The `variadic-macros-and-defer` claim is supported by probe for the basic forms only.
    Not probed: variadic macro tail with `...`, and the VM parity for the rest of the Zith--
    surface (the plan says "parity slice").

### Pass 2026-12-27, "Já implementado" list (`docs/Zith--.md:1490-1582`) against `impl-status.md`

- Checked by probe: `belong` as a parameter annotation gives `E2010` with the
  contract message; `state(): i32 { ... }` as an expression gives `E0001`, which
  fits the list keeping state literals out of the implemented surface.
- Checked by source: `std/test` exports every macro and `check*` helper named in
  the contract (`stdlib/std/test.zithm:138-369`).
- Registered as a contract conflict (2026-12-27): the contract says `Formatable`
  is "actualmente disponível para `[]char`, `bool`, `f32`, `f64`, `u32`, `i32` e
  `*char`". The code also implements it for `u64` and `i64`
  (`stdlib/std/io/format.zithm:391,403`). Fix: add the two types to the list in the
  contract (owner-edited, uncommitted; not changed here).
- Text gap in `impl-status.md:108`: the "memory qualifiers" row lists `belong` among
  the qualifiers under "Working (lend/view slice)" and then says `belong` is rejected.
  The row reads as if `belong` were supported. Fix: move it to the rejected list in
  the same row. Not changed here (owner-edited, uncommitted).

### Pass 2026-12-27, "Já implementado" probes (docs/Zith--.md:1490-1582)

Probed with `build/zithc --no-cache check` or `test`; scratch files under `/tmp/zprobe/own/`:

- `defer { ... }` in `main`: `check` passes (contract: reverse-order cleanup, line 1499).
- `unique i32`: `E2010` with "use lend or view" (contract: `unique`/`share`/`belong` rejected).
- `lend` parameter with `lend x` argument: `check` passes.
- `#[test]` with `@assert` in a test-only file: `zithc test <dir>` prints `PASS test::t_ok` and `[ok] 1 passed`. A test module that also declares `main` is rejected with `E2010` (intended).
- `void` function ending in a value expression statement: accepted, which contradicts `docs/Zith--.md:1506-1508`. Recorded as an owner conflict (`open-contract-conflicts.md`, "Void Function Ending In A Value Expression Statement").
- The contract's `dyn Area` example (`docs/Zith--.md:299-320`, `implement Square { ... }` with `total(Square { side: 3 })`) passes `check` and runs with exit code 14, which equals the expected `9 + 5`. Tests `tests/test-codegen.cpp:2085-2155` cover the same surface.
- `dyn Area` with explicit `implement ... as Area` on an `interface` gives `E2025`, the intended rule for structural interfaces.
- Passing a plain struct value to a `dyn Area` parameter without `implement` gives `E2007`. Not recorded as a conflict: the contract does not promise implicit conversion, and the working example uses `implement`.
- `E2024` in a generic bound: emitted (see the correction above).
- Not probed in this pass: `state`/`dock`/`jump`, `implement ... as Trait` with `T: A + B` bounds, `#[discardable]` on imports, and the remaining "Já implementado" rows about pipelines and iterators.

### Pass 2026-12-27, uncovered contract codes (E2008, E2024, E2025/E2027, E3005, E3009, W2031, E5001/E5002)

- `E2008` confirmed: two overloads `f(i32)` and `f(i64)` called with `f(1)`
  give "call is ambiguous between several overloads". Wording differs from the
  contract only in text, not code.
- `E2025` (not `E2024`) confirmed for `implement S as I` where `I` is an
  interface: "interfaces are structural and cannot be implemented explicitly".
  The contract says `E2024` means "interface não satisfeita", which is a
  different case. `E2024` was not reached: a non-satisfying `implement` was not
  probed. Text gap in the code table (`impl-status.md:245`), not a conflict.
- `E2027` confirmed: duplicate `implement S as T` gives the duplicate code.
- `E3005` confirmed: `*p` on `?*i32` without narrowing gives "cannot dereference a
  possibly-null pointer".
- `E3009` confirmed: `callTr(view s)` with `S` lacking `Tr` gives "does not satisfy
  constraint".
- `E5001`/`E5002` not probed: they are lowering-internal codes (`impl-status.md:249`),
  not reachable from source by normal means. Status only.
- `W2031` vs `c/...`: with `import "fixture.h"`, an unmarked call gives `E2030` plus
  `W2031`, and a `raw` call gives `W2031` only. This matches the contract. But
  `from c/string` with `strlen("abc")` gives no `E2030` and no `W2031`, although
  `impl-status.md:181` and the contract say every C header import call needs `raw`.
  The contract's `c/...` section (`docs/Zith--.md:127-140`) describes the libc
  surface as separate from `import "file.h"`. Whether `c/...` is exempt is not
  written. Recorded as an owner decision in the open conflicts register.
- `raw strlen` via `c/string` gives `E2010` ("raw marker used on a non-raw call").
- `E2024` correction (2026-12-27, later pass): the earlier note that the code
  does not emit `E2024` was wrong, and is withdrawn. The probe used `take(view s)`
  with a non-generic `interface` parameter, which takes a different path (`E3001`,
  `E2007`). The real trigger is a generic bound: `interface Positioned { [x, y]: f32 }`
  with `fn moveTo<T: Positioned>` called as `moveTo<A>(A{ x: 1.0 })` emits
  `error[E2024]: type 'A' does not satisfy constraint 'Positioned'`
  (`zithc check`), matching `tests/test-interface-satisfaction.cpp:150-159` and
  `docs/Zith--.md:1407`. No conflict; the contract's code is produced.

### Pass 2026-12-27, VM v2 memory note, plan, and playground plan

- Corrected `memory/vm-v2-state.md:34`: the note said optionals and unions are "not
  lowered yet". Probes: `let o: ?i32 = 4` with `is null` runs under
  `run --virtual-machine` and returns 7; tagged union `Value { i32, bool }` with
  `is i32` and `let n: i32 = number` returns 42. `test-vm-v2-gaps.cpp` covers tagged
  and raw unions. The sentence was rewritten in the note (memory file, not a
  contract). `dyn` calls and state machines are not in that sentence.
- `docs/plans/vm-v2.md:3-4` says "conforming (host baseline)" and its Runtime section
  lists 14 externs as the validated subset, while `src/vm/vm-v2.cpp:945-962` validates
  17 (adds `aligned_alloc`, `strcpy`, `strcat`, `strcmp`, `memcmp`, `write_stdout`).
  The `VMV2-04` promise line is also short. Plan text gap, not a contract decision.
- `docs/plans/vm-v2.md` Non-Goals says "No browser/WASM packaging in this milestone",
  while `impl-status.md:219` and `src/wasm/playground.cpp` ship VM v2 in the playground
  (sandbox enabled by default). The plan header says "later work". Status gap in the
  plan: it should point to `wasm-playground-integration.md` for the browser slice.
- `docs/plans/wasm-playground-integration.md:2` says "Status: proposed", but
  `src/wasm/playground.cpp` exports the diagnostic, compile-HIR and cached-execute
  ABI described in `memory/vm-v2-state.md`. Whether the stdlib artifact release step
  (decision 6) is delivered was not checked. The plan also uses `/home/diogo/Zith`
  paths (already in the owner list of absolute links).

### Pass 2026-12-27, `wasm-playground-interactive-input` and memory notes

- `docs/plans/wasm-playground-interactive-input.md:2` "signed, implementation in
  progress" and `memory/wasm-playground-asyncify-input.md` do not conflict: the plan
  forbids Asyncify in `src/vm/` and the memory note places `Asyncify.handleSleep` in
  the browser glue (`zith.host_read_byte`). The note is not a contract. Status of the
  plan was not checked against code (no interactive-input source found in
  `src/wasm/playground.cpp` by name; not confirmed either way).
- `memory/comptime-contextual-inference.md`: cited files and symbols exist
  (`src/comptime/generic-instantiate.cpp`, `src/sema/sema-modern.hpp`,
  `src/sema/sema-state.cpp`, `src/sema/sema-call.cpp`); `Ok`/`Err` are in
  `stdlib/soon/result.zithm`. The note supports the open conflict on expected-result
  inference (`open-contract-conflicts.md`), so no new entry.

### Pass 2026-12-27, `wasm-playground-interactive-input` status against code

Sources: `docs/adr/0063-wasm-playground-interactive-input.md` (accepted),
`docs/specs/wasm-playground-interactive-input.md` (accepted), and
`docs/plans/wasm-playground-interactive-input.md` (signed, implementation in progress).
The plan defers to the spec for behavior, so the spec is the contract and the plan is
execution. Plan steps checked against this checkout:

- Step 1 (VM byte-I/O seam): done. `src/vm/vm-v2.hpp` has the read-byte callback,
  `src/vm/vm-v2.cpp:921-935` maps `-1` to EOF and `-2` to `RunStatus::Cancelled`.
- Step 2 (line-size limit): done. `stdlib/std/io/console.zithm:72,241-251` starts at
  256 bytes and doubles with `reallocate`.
- Step 3 (WASM runtime byte input, ABI bump): partly. `src/wasm/playground.cpp:21-22,415`
  imports `zith.host_read_byte`; the stdlib pack ABI is 3 (`playground.cpp:147`).
- Step 4 (Asyncify artifact): configured. `CMakeLists.txt:362-363` sets `-sASYNCIFY=1`
  and `ASYNCIFY_IMPORTS=['zith.host_read_byte']`. The artifact was not built here.
- Step 5 (browser terminal routing): not verified. It needs `/home/diogo/Zith-website`,
  which does not exist in this session. No `pendingGuestRead` or `handleSleep` symbols
  in this repository.
- Step 6 (ABI docs and tests): `docs/wasm-playground-abi.md:7-8,73,86` describes
  `host_read_byte`, EOF `-1`, cancellation `-2`, and exit code 6. It links the spec.
  Focused test `tests/test-wasm-runtime.mjs` (named in the plan) was not run.

Status gaps: `impl-status.md` does not list the playground input feature or ADR-0063
(the ADR is "accepted" and the plan says "implementation in progress"). The plan's
header is correct, but the ADR's implementation state is not recorded in `impl-status.md`.

### Pass 2026-12-27, `docs/research/` status headers

- Three local-issue dossiers said "implemented locally, unpublished". Their commits
  (`31674489`, `f22f3331`, `5fbfc888`) are ancestors of `origin/main`, so the label was
  stale. Changed to "implemented, published on `origin/main`" in
  `generic-instantiation-limit.md`, `missing-bound-diagnostic.md`, and
  `stable-std-memory-make-release.md`.
- Every `needs-triage` dossier listed in `local-issues/` is linked from
  `open-contract-conflicts.md`, except `pack-value-contract.md`,
  `array-slice-indexing-contract.md`, and `function-overload-selection-contract.md`,
  which are referenced by the register entries for the same topics. Not re-verified
  line by line in this pass.
- Dated research notes from 2026-10-01 to 2026-12-23 were classified by header only.
  Their bodies were not read: `amortized-resource-model`, `atomic-fork-merge-semantics`,
  `compiler-cross-language-survey`, `int-literal-cross-language`, `musl-llvm-link-failure`,
  `nia-approaches`, `stdlib-design-inspiration`, `stdlib-references-go`,
  `stdlib-references-zig`, `zith-test-system-comparison`, the `generics-traits-*`
  reviews (2026-12-23), and `reproducers/optional-slice-blanket/README.md`.
  They are historical evidence; contract conflicts from them are reachable only
  through the register.

### Pass 2026-12-27, `generics-traits-*` (2026-12-23) bodies

- Read: `generics-traits-beta-contract-review`, the "Confirmed Defects" and "Evidence
  Gaps" sections of `generics-traits-independent-review`, the old-scheduler note in
  `generics-traits-beta-audit`, and the "Residual global scans" finding in
  `generics-traits-secondary-audit`.
- Every contract question in these notes is already in `open-contract-conflicts.md`
  (alias-qualified bounds, blanket optional/slice owners, dynamic trait requirement
  visibility). No new register entry.
- Code citations re-checked: `src/sema/sema-method.cpp` local-first lookup and
  `ModuleAlias` following (lines 9-66, 60) still hold. The dynamic-lowering module
  scans in `src/sema/hir-lower-expr-value.cpp` are at 1476, 1569 and 1617, inside the
  cited 1460-1630 range.
- The independent review's reproducer for alias-qualified bounds (`E2001` at `cv.Convert`
  then `E3009`) matches the probe recorded earlier in this audit.
- Not re-run: the reproducer sources in `docs/research/reproducers/imported-generic-trait-alias.md`.

### Pass 2026-12-27, `memory/` notes with testable claims

- `memory/platform-imports.md`: `import pf` with `pf.zithm` and `pf.linux.zithm` runs
  the linux variant (exit 2). Matches the note.
- `memory/stdlib-io-result.md`: `union Result<T, E> { T, E }` with `raw r as u32` runs
  (exit 7). `Result<void, i32>` gives `E3001`. The note says "rejected with `E3001` at the
  use site"; the code's message is "union member cannot be 'void'". Same code, different
  wording: text gap in the note, not a conflict.
- `memory/stdlib-io-result.md` "Fatal panic": `panic("boom")` prints `boom` and aborts
  with a trap (exit 132). `src/codegen/codegen-emit-expr.cpp:1009-1040` calls `fflush(nullptr)`
  before `llvm.trap`, and `test-codegen` covers it (`test_runtime_panic_flushes_buffered_output`).
  The note says the helper terminates "through the runtime panic code `R10004`". The code
  is passed as an `i32` argument and is not printed, so the user sees only the message.
  Ambiguous wording to fix in the note. Not changed here.

### Pass 2026-12-27, `memory/stdlib-io-result.md` wording and "complete" plans

- Corrected the two sentences of `memory/stdlib-io-result.md` flagged above: the
  `E3001` note now quotes the real message ("union member cannot be 'void'"), and the
  panic note says `R10004` is passed to the helper and is not printed.
- `docs/plans/imported-generic-hashmap.md` ("complete"): `examples/hash-map.zithm` and
  `examples/dyn-array.zithm` both run to exit 0. Matches.
- `docs/plans/optional-dyn-receiver.md` ("complete", ADR-0049 niche): `@sizeOf(dyn Tr)`
  and `@sizeOf(?dyn Tr)` are both 16. Matches the claim of identical layout.
- Plan status headers without a status line (`docs/plans/*` NODATE rows) and
  `docs/plans/stdlib/*` drawings were not read beyond their header.

### Pass 2026-12-27, `memory/` bodies (second batch)

- Path and symbol check over the notes read in this pass: `src/vm/hir-to-vm.cpp`,
  `src/frontend/macro-expand.cpp` (`desugarNamedBlocks`), `src/sema/sema-expr.cpp`
  (`checkLiteralEscapes`, `E0003`), `src/sema/hir-lower-utils.cpp` (octal escapes),
  `src/diagnostics/error-codes.hpp` (`2032`, `2033`, `2034`, `1008`),
  `docs/specs/generic-trait-dispatch-for-pointer-arguments.md`, `docs/specs/generic-operations.md`,
  `docs/adr/0023`, `0072`, `0074`. All exist.
- Test function names cited by `stdlib-allocator-ownership`, `stdlib-imported-generics`,
  `sema-nonnull-narrowing`, and `sema-generic-union-void` exist in `tests/`.
- `benchmarks/cross-language/` exists. `ZITH_BUILD_BENCHMARKS=ON` still stops in `CMakeLists.txt:571-572`, which matches `cross-language-benchmarks.md`.
- Test targets named in the notes exist in `CMakeLists.txt`, except `test-sema` (already recorded, no new conflict).
- Not a conflict: `named-blocks-scope-marker.md` cites `E2032`, `E2033`, `E2034`, which are in `src/diagnostics/error-codes.hpp` (lines 70-72) and in `docs/impl-status.md:246`.
- Not a conflict: `lexer-dots-no-inc.md` says `++`/`--` produce `E2010` with the message quoted; `src/frontend/frontend-expr.cpp:113,303` emits the same text.
- Probe, `check` of a named block `x: { ... }` on a `let` binding: exit 0. Not treated as evidence for `E2032` or `E2033`, because the probe did not hit those positions.
- Probe, `view Box` method on a struct without `implement`: `E2006` unknown field. Probe error, not a contract finding. The concrete-receiver invalidation claim in `stdlib-allocator-ownership` remains unverified.

### Pass 2026-12-27, `docs/research/` out/nov and undated dossiers, `docs/deltas/`, and plan statuses

- Read the headers and the sections that make status or implementation claims in `amortized-resource-model`, `atomic-fork-merge-semantics`, `compiler-cross-language-survey`, `int-literal-cross-language`, `musl-llvm-link-failure`, `nia-approaches`, `stdlib-design-inspiration`, `stdlib-references-go`, `stdlib-references-zig`, and `zith-test-system-comparison`. Backticked `src/`, `tests/`, `stdlib/`, `docs/`, `scripts/`, and `benchmarks/` paths were checked by a script: none is missing. The bodies of `atomic-fork-merge-semantics`, `compiler-cross-language-survey` (beyond the first subsections), `nia-approaches`, and the Go/Zig reference notes were not read line by line.
- `amortized-resource-model` says `nra-spec.md` "predates 0065" and still uses `MultiWrite`/`SyncWrite`. `docs/nra-spec.md` still has `MultiWrite` (line 134) and ADR-0065 exists, so the dossier's dating is accurate. Not a new conflict; it is the already-known NRA/ADR-0065 status gap.
- `int-literal-cross-language` says the prototype `examples/int-literal-digit.zithm` type-checks and runs. Verified: `zithc check` and `zithc run` both exit 0 on the current build.
- `zith-test-system-comparison` describes the Zith test runner (fail-first log display, `--verbose`, 4 KiB cap). Consistent with `impl-status.md` test row. No fixture or parameterization support, as the dossier says.
- `docs/research/` cross-links: every relative `.md` link in `docs/research/*.md` resolves.
- Duplicate-number ADRs: `0075` and `0077` share the slug `soon-containers-and-utf8-string`. `0077` is marked superseded by `0075` and `0076`. Already recorded in the registry (soon-string section) and in the status-gap list; no new entry.
- `docs/deltas/`: 4 files in the active set (`README` and `TEMPLATE` are draft meta-files; `example-globals-cross-reference` is `draft` with target `docs/Zith--.md#globals`, anchor exists; `generic-abi-type-identity` is `review` with target `docs/Zith--.md#objetivo`, anchor exists). `docs/deltas/archive/share-sync-lifecycle.md` is `imported`. No new conflict.
- Plan status lines: 31 plans carry a `Status:` line. Compared against their claims and the code: `optional-dyn-receiver`, `imported-generic-hashmap`, `variadic-macros-and-defer` (verified earlier in this series). `vm-v2` and `codebase-quality-remediation` were checked only at the status line, not against code. `wasm-playground-vtables` ("implementation") was checked only for a matching `impl-status.md` row; none was found by grep. This is a status-gap item, not a contract conflict, pending a read of the plan body.
- Not verified in this pass: the bodies of the remaining 28 plans with status lines (`abi/*`, `stdlib/*`, `packs/*`), and `docs/adr/**` and `docs/specs/**` bodies beyond their status header.

### Pass 2026-12-27, ADR status lines against code and `impl-status.md`

- Inventory: 78 files in `docs/adr/`. Status lines were read for all of them. Files without a `Status:` line: `0011`, `0012`, `0013`, `0014`, `0015`, `0016`, `0022`, `0023`, `0036`, `0037`. `0036` has its status in the body ("Superseded in part" in the header block with an update section at the end), so it is not a conflict; the others still need a status line (recorded as a governance gap, not a contract conflict).
- Implementation claims probed against code and status rows:
  - ADR-0060 "explicit variadic slice forwarding, implemented": `total(...a)` with `[...]i32` checks and runs (exit 3 for `[1, 2]`). Matches `impl-status.md:99`.
  - ADR-0069 "contextual inference for integer range bounds, implemented": `3 in -1..5` and `lo in 1..4` check and run. Matches `impl-status.md:134`.
  - ADR-0067 "allocator-less IO overloads, implemented": `stdlib/std/io/console.zithm:352` and `stdlib/std/io/format.zithm:165` define the allocator-less `print` and `format`. Matches `impl-status.md:55`.
  - ADR-0066 "module ABI implemented and validated": matches `impl-status.md:296`.
  - ADR-0058 `.zithm` extension "accepted and implemented": `src/support/source-extension.hpp:13` matches.
  - ADR-0049 optional `dyn` niche "accepted": not matched to a row. `impl-status.md:132` covers `is null` for `?*T` and `?T`, not `?dyn`. The `@sizeOf(?dyn Tr) == 16` probe from the earlier pass supports the layout claim, but no status row names the `?dyn` niche. Recorded as a status-row gap.
- Gap, not a contract conflict: ADR-0063 is `accepted` with promises `ABI-WASM-INPUT-01..05`. None of those IDs appears in `src/`, `tests/`, or `stdlib/`; only in `docs/`. `impl-status.md` has no row for the interactive playground input. This matches the existing playground-input entry above.
- Gap, not a contract conflict: ADR-0055 ("accepted design, implementation pending"), ADR-0061 ("implementation partial"), and ADR-0062 ("implementation pending") are consistent with their `impl-status.md` rows (`...pack` Partial at line 98; ownership and pipeline are NRA/SRA-level, not tested in this pass).
- Not verified in this pass: ADR bodies beyond the status and the probed claims above, all of `docs/specs/**` bodies, and the ADR-0010 and ADR-0075 claims against code.

### Pass 2026-12-27, generic trait bounds and method calls (docs/Zith--.md:1490-1582)

Contract claim checked: "bounds `T: A + B` ... bounds de interface expõem fields e métodos no corpo genérico" (`docs/Zith--.md`, "Já implementado"). Probes in `/tmp/zprobe/own/p/`, run with `build/zithc --no-cache`:

- `trait A { fn a(self: lend Self): i32; }`, `implement S as A`, and `fn one<T: A>(x: lend T): i32 { return x.a(); }` with `one(lend s)`: `check` passes, `run` exits 139 (SIGSEGV). Same with the two-trait `T: A + B` form.
- Same shape but `fn one<T: A>(x: lend T): i32 { return 7; }`: runs, exit 7. The crash needs the method call through the bound.
- Same with by-value `self: Self` and `fn one<T: A>(x: T)` calling `x.a()`: `check` passes, `run` fails with `E5001` "IR verification failed" ("Call parameter type does not match function signature"). Internal compiler error.
- Direct call `s.a()` on a concrete `S` with `lend Self` receiver: `check` and `run` pass (exit 2, which is `v`).
- `gdb` cannot ptrace in this sandbox (`ptrace: Operation not permitted`), and `zithc build -o` fails with an empty-path filesystem error, so no backtrace was obtained. Not verified: whether the segfault is in the compiler or in the generated program.
- No existing test covers a method call through a generic bound with a `run`. `tests/test-generic-constraints.cpp` only checks bounds through `check`-style fixtures.

Classification: a behaviour bug against a claim the contract marks as implemented. Not an owner decision, so it is not in `open-contract-conflicts.md`; tracked here as a status finding.

Other probe results in the same pass:

- `dock`/`jump`/`state` with the contract's `CountDown` example: `run` exits 42, as the example's header states.
- `|>` with an `if`-expression stage that uses `it` in both branches: `E2010` "must consume 'it' exactly once on every execution path". The contract allows `if`/`when`/`for` as stages. Not yet classified: the probe may be too strict a reading of "consumo de `it` verificado por caminho". Needs a second look before registering.
- `for (x in c)` with a struct iterator: rejected by the parser (`E1011`), because the contract's loop form for iterables is `for (x in iterable)` with parentheses. Probe syntax error, not a divergence.
- Iterator protocol `next(self: lend Self): ?T` on a struct: not reached, because the parse error above stopped the probe. Still unprobed.

### Pass 2026-12-27, "Fora do núcleo" cross-check (docs/Zith--.md:1576-1582)

Each item of the contract's out-of-core list was probed with `build/zithc --no-cache check` (scratch in `/tmp/zprobe/own/f/`, removed afterwards):

- `comptime fn`: rejected at top level (`E2010`). Status `Reserved` in `impl-status.md:50`; roadmap F-15 `Spec only`. Consistent.
- `use std::io;`: rejected (`E2010`). Roadmap F-22 `Parse skipped`; `impl-status.md:166` `Parse skipped`. Consistent with "fora do núcleo".
- `fail 3;`: `fail` is an unknown identifier (`E2001`). `catch`/`with`/`throw`/`must` are roadmap F-11 `Spec only`. Consistent. The `must(cond)` assertion is listed under `impl-status.md:195`, so `must` as an expression keyword is not claimed as implemented there.
- `view dyn i32`: rejected (`E3001`, "'dyn' target must be a trait or interface"). Consistent with "superfícies dyn não-método" being out of core.
- `std::abs(1)` scope resolution: parse error (`E0001`). The contract lists `::` as out of core. Consistent.
- Assets (`ZithProject.toml` asset paths): roadmap F-25 `Spec only`. Consistent.
- `#[volatile] var g` at top level: rejected with the `const NAME: T` rule. `volatile` is a plan item (`attributes-mvp.md`, which is not shipped in Zith--); no conflict with the contract, which does not list it.
- `#[discardable] fn d()` with a discarded call: `check` passes, matching `docs/Zith--.md` ("callee `#[discardable]`").

Conclusion: the "Fora do núcleo" list is internally consistent between the contract, `impl-status.md` and `roadmap.md`. No new owner conflict.

### Pass 2026-12-27, `discardable` and `volatile` attributes (docs/Zith--.md:26; docs/Zith---implementation.md:141-151)

- `docs/Zith--.md:26` lists `discardable` on functions, `volatile` on variables and bindings, `test`, and `alignas(N)` as supported attributes. The implementation document (lines 141-151) describes `classifyAttribute` for them.
- Code and tests: `discardable` on a callee lets a discarded call pass `check` (probe: `#[discardable] fn d(): i32` called as a statement, passes). `volatile` on a local `var` reaches ZIRL (`src/zirl/zirl-attrs-section.cpp`) and codegen (`src/codegen/codegen-emit-expr.cpp:150`); `tests/test-frontend.cpp:258` and `tests/test-zirl-sections.cpp:244,603` cover it. `#[volatile] fn` emits `W2029`, as the plan says.
- Gap: `docs/impl-status.md` has no row for `discardable` or `volatile`. `alignas`, `noalias`, `likely`, `unlikely` and `#[test]` have rows (lines 72, 81-82). Not added to `impl-status.md` in this pass, because that file is outside the reconciliation scope without owner approval. Proposed row for the owner: `#[discardable]` on functions and `#[volatile]` on local bindings are Working; `volatile` on a free function is W2029.
- Unverified: whether top-level `#[volatile] const` is accepted. The top-level `#[volatile] var` form is rejected with `E2010` (the const-form rule).

### Pass 2026-12-27, user-defined iterators and `enumerate()` (docs/Zith--.md:748, 736-768)

Probes with `build/zithc --no-cache run` (scratch removed afterwards):

- `struct Counter` with `fn next(self: lend Self): ?i32`, consumed by `for (x in c)`: runs, sum 0+1+2+3 = 6. Matches the contract's `next` protocol (line 748).
- `for (x in view c)` and `for (x in lend c)` over the same user iterator: both rejected with `E3001` ("user-defined iterators do not support 'view' or 'lend'; 'next' yields values"). Matches line 748, which rejects `view` and `lend` for user iterators.
- `for (entry in c.enumerate())` over the user iterator: runs, result 12, which equals the sum of `value + index` over the four elements. Matches lines 757-760 (`value` and `i64` `index`, zero-based).
- `for (entry in xs.enumerate())` over `[3]i32`: runs, result 63 = (10+0)+(20+1)+(30+2). Matches the array/slice case.
- `entry.value + entry.index` without a cast: `E3001 arithmetic between incompatible types`. The contract types `index` as `i64`, so this is consistent with the no-implicit-widening rule. Not recorded as a conflict; the cast is the probe's, not a contract gap.
- Syntax `for (x, i in ...)` and `for (view x in ...)`: rejected at parse time. These are probe errors: the contract's forms are `for (value in view values)` and `for (entry in values.enumerate())`.

Conclusion: the user-iterator protocol and `enumerate()` match the contract. `impl-status.md:150` describes the same behaviour.

### Pass 2026-12-27, plans without a `Status:` line (14 files)

Checked against code and the CLI (scratch removed):

- `package-manager.md` (self-described "Implementação em curso", 2026-10-29): its "Estado Atual" says `deps list`, `deps add`, `deps remove`, `deps resolve` are implemented and `deps publish`, `deps unpublish`, `deps update` are stubs. Probe: `zithc deps list` prints `[ok] no dependencies`, `deps add` without arguments prints the usage line, `deps publish` and `deps update` print `not implemented yet`. Consistent. The claim `docs/19-project-config.md` still documents `[dependencies]` with `std = "bundled"` was not checked in this pass.
- `docs-command.md`: the plan describes `zithc docs` with `interface` and `spec` modes. The code exists (`src/cli/docs/doc-model.hpp`, `markdown-renderer.hpp`, `DocsMode`). Status is not stated in the file; treated as implemented in part. Not probed further.
- `monolith-splits.md`: the paths it names in backticks exist (`src/codegen/*`, `src/sema/hir-lower-expr*.cpp`, `src/session/*`, `src/frontend/frontend-expr*.cpp`). The only missing one is the text glob `src/*.cpp`, which is a pattern, not a path. Consistent with a "Completed Splits" section.
- `lazy-skills.md`: targets an external repository at `/home/diogo/lazy-skills`, which does not exist in this environment. It is a plan for work outside this repository, so its absence is not a documentation conflict, but the file should not be read as a Zith-- status. Recorded only.
- `test-command.md`: its steps 1-5 are marked "Concluído" and the verification notes date 2026-10-28. Consistent with `impl-status.md:225` (`zithc test` Working) and the `test-zith-test-suite` note.

### Pass 2026-12-27, remaining plans without a `Status:` line (batch 2)

Checked against the compiler (scratch removed afterwards):

- `bootstrap-slices-fnptr.md` ("implemented in Zith--"): a function value `fn(i32): i32` passed as an argument and called through the parameter, `apply(add1, 4)`, runs and returns 5. Consistent.
- `branch-protocol.md` ("Implementation is not started"): `fork r;` and `merge r;` as statements are rejected with `E2001 unknown identifier`, so they are not keywords. `impl-status.md:208` says `fork`, `merge`, `revoke`, `spawn` are "Spec only (Zith)". Consistent.
- `native-vm-state-dispatch.md`: `isNativeSimpleOpcode` exists at `src/vm/vm-v2.cpp:209` and is used at line 1253, as the plan describes. Consistent.
- `stack-budget-verification.md` ("rascunho de discussão"): a design draft, status `draft` is explicit. No code claim to verify.
- `attributes-mvp.md`: see the 2026-12-27 `volatile`/`discardable` pass; the plan's `volatile` on bindings is implemented, `W2029` on free functions is implemented.
- `standalone-c-toolchain.md` (`Status: active Zith infrastructure work`): explicit status line; not a language contract claim.

Probe note: an exit code of 1 from `zithc run` is the value `main` returns, not a failure. An earlier reading of `fork.zithm` and `fork3.zithm` as errors was wrong; both returned their variable's value. Only `E2001` diagnostics count as "not a keyword" evidence.

### Pass 2026-12-27, `zithc build` on a hand-written project (publicity and introduction plans)

- `docs/plans/zith-minusminus-publicity.md` says the project offers "a tested way to try it". `zithc build` on a minimal `ZithProject.toml` plus `src/main.zithm` (no lockfile) fails with `[error] cannot read lockfile '.../Zith.lock'; run 'zithc deps resolve'`.
- The gate is documented: `docs/impl-status.md:220` says `check` enforces the same `Zith.lock` gate as `build`, and line 222 says `zithc create` writes `Zith.lock` so the fresh project passes the gate immediately. `zithc create demo` followed by `zithc build .` succeeds (`[ok] created . -> .../target/demo`).
- Gap, not a contract conflict: `README.md` Quick Start covers only building the compiler, and no document in `docs/` says that a hand-written project needs `zithc deps resolve` first. The error message points to the fix, so the gap is discoverability. Recorded here; not added to the register because no owner decision is needed to document it.
- `zith-minusminus-introduction-draft.md` and `zith-minusminus-publicity.md`: both say Zith-- is "em beta", matching `README.md:13` and `docs/Zith--.md:10`. Neither file has a `zith` code block, so no example was run. Both are self-described drafts or pre-publication plans, and their claims about current support defer to `impl-status.md`.
- `own-mra-snapshots.md`: states it keeps `Zith--` out of scope ("accepted design candidate, not an implementation contract"). No Zith-- claim to verify.

### Pass 2026-12-27, `memory/stdlib-allocator-ownership.md` receiver claims

Probes with `build/zithc --no-cache check` (scratch removed afterwards):

- `from soon/memory` then `var h: HeapAllocator = HeapAllocator {}; let m1 = h.alloc(8, 8); let m2 = h.alloc(8, 8);`: `E4001 cannot use 'h' after it was moved by a previous call`. Matches the note's claim that concrete trait method calls invalidate the receiver after a `self` call.
- `fn twice(self: dyn Allocator)` calling `self.alloc` twice, passed a concrete `HeapAllocator`: `check` passes. Matches the note's claim that `dyn Allocator` helpers work repeatedly.
- Source: `stdlib/soon/memory/allocators/heap.zithm:25,28` and `allocator.zithm:6,9` declare `alloc` and `free` with an unqualified `self`, as the note says.
- Import form: the note's and the tests' form is `from soon/memory`, not `from soon/memory/allocators/heap import ...`, which fails with `E1006 could not find module`. This is a probe error, not a note error.
- Not checked in this pass: the `Resource { allocator: heap }` field claim, which the note ties to `test-codegen`'s `test_dyn_trait_struct_literal_field_runtime`.

- `memory/stdlib-allocator-ownership.md` field claim (`Resource { allocator: heap }` with a `dyn Allocator` field, passing `check` and `run`): covered by `test_dyn_trait_struct_literal_field_runtime` in `tests/test-codegen.cpp:2206`. Built `test-codegen` (binary at `build/test-codegen`, not under `build/tests/`) and ran it: 669 passed, 0 failed, and the test appears in the run log (line 379). The note's claim is backed by a passing runtime test.

### Pass 2026-12-27, `memory/sema-nonnull-narrowing.md` and `memory/sema-generic-union-void.md`

`sema-nonnull-narrowing.md`:

- Symbols named in the note exist: `provenNonNullExprs` (`src/sema/sema-modern.hpp`, consumed in `sema-cast-coerce.cpp`, `sema-expr.cpp`, `sema-index.cpp`), `inferAssign` (`src/sema/sema-assign.cpp`).
- Probe for the soundness claim (narrow `p` with `not (p is null)`, assign a nullable `q` to `p`, then `p->v`): `check` reports `E3005` at the assignment's use of `q` ("cannot pass a possibly-null pointer ... narrow it"). Consistent: the old hole is closed. The note describes the `p->field` case; the probe hit the `E3005` before reaching it, so the deref path itself was not isolated. Partial.
- Plain narrowing with `&s` and `p->v` inside `not (p is null)`: `check` does not reach E3005 (the probe errored on the local-escape rule `E4008` instead; probe mistake, not a note conflict).

`memory/sema-generic-union-void.md`:

- `instantiateTemplateFromArgs` exists (`src/sema/sema-type.cpp:604`). The `Void`/`Never` member check is at `sema-type.cpp:732-742`: it reports `union member cannot be 'void'` with `E3001` at the use-site `span`, adds a note on the generic member, pushes `error_type`, and continues. Matches the note.
- Probe `union Pair<T> { T, i32 }` used as `Pair<void>`: `E3001` at the use site. Covered by `test_generic_union_void_member_rejected` in `tests/test-enum-union-generics.cpp:267`, which asserts `!ok` and `E3001`.
- Gap: the note says `void` and `never` are both rejected. The test covers only `void`. `never` is in the code path but has no regression test. Recorded as a test gap, not a contract conflict.

### Pass 2026-12-28, `memory/` notes: stdlib, VM v2, tests, WASM

Checked against the tree:

- `memory/vm-v2-drawing.md`: `kVmSemanticVersion = 3` (`src/vm/typed-ir.hpp:16`), and `tests/test-vm-v2.cpp` has the `f64` payload cases. Consistent.
- `memory/tests-and-defer-codegen.md`: `tests/test-macro.cpp`, `tests/test-codegen.cpp` exist; `emitCleanup` (`src/codegen/codegen-emit-stmt.cpp:113`) and `emitStateTailCall` exist; `HirStateTailCall` is handled in `hir-verify.cpp`. Consistent.
- `memory/wasm-strict-warnings.md`: `ZITH_ENABLE_STRICT_WARNINGS` (CMakeLists.txt:14), `sharedHirProfile()` accessor with `constexpr std::string_view` name (`src/cache/cache-identity.hpp:67-70`). Consistent. Emscripten at `~/emsdk/emsdk_env.sh` exists; the WASM build was not rebuilt here.
- `memory/stdlib-imported-generics.md`: stale file names. The note cites `soon/collections/hash_map.zithm` and `soon/collections/dyn_array.zithm`. The tree has `stdlib/soon/collections/hash-map.zithm` and `dyn-array.zithm` (hyphens) plus `hash_map_u64.zithm`; the examples import `soon/collections/hash-map` and `soon/collections/dyn-array`. `examples/hash-map.zithm` and `examples/dyn-array.zithm` pass `zithc check`. Note needs the file names corrected. Not a contract conflict.
- `memory/stdlib-io-format.md`: `stdlib/std/io/format.zithm` and `console.zithm` exist; `docs/adr/0022-stdlib-io-format-split.md` and ADR-0067 link exist; `console.zithm` uses `from std/io/format`. Probes of the public API were not completed (probe syntax errors on my side), so the `E2022` claim for `self: view Self` is NOT verified. Probe: `trait T { fn f(self: view Self): i32; }` with `implement` passed `check` in a plain file, and `E2022` is `TraitMethodSignatureMismatch` (`src/diagnostics/error-codes.hpp:61`), not a receiver rejection. The note's `E2022` claim conflicts with this probe and must be re-probed against the real `std/io/format` surface before a conflict entry is opened.

Not yet verified in this pass: `memory/stdlib-soon-modules.md`, `memory/test-command-coordination.md`, `memory/weak-identity-and-atomic-writers.md`.

### Pass 2026-12-28, `archive/` and `docs/archive/`

- Contents: `archive/` holds `agent-scheduler/` (board.md, manifest.md), `execution-ir-v1/` (exec-ir, hir-to-ir, ir-vm sources), `seq-vm-orientation.md`, and `sequenta-modules.md`. `docs/archive/` holds `Zith-spec-full.old.md`, which marks itself "Status: archived ... not an active specification surface".
- No active index (README, `docs/*.md` index, `CONTEXT.md`, `AGENTS.md`) presents any archive path as authority. The only active references are status statements: `docs/adr/0024-wasm-vm-v2-abi.md:14,73`, `docs/implementation-debt.md:430-434`, `memory/vm-v2-state.md:23`, `memory/execution-ir-drawing.md:9`, `memory/audit-cleaning.md:10,27,30`, `memory/branch-protocol-draft.md:19`. All say the material is archived.
- `src/ir/` is absent, as the archived note says.
- `scripts/agent-scheduler/` (active) has the same name as the archived `archive/agent-scheduler/`. The active `scheduler.py --help` runs, and `agent-wait.sh`, `manifest.example.md` exist. Gap, not conflict: `scripts/agent-scheduler/README.md` uses absolute paths under `/home/diogo/Zith/` (the sibling checkout). Same class as the 34 absolute-link gap recorded in the ledger.
- `archive/` has no README. Gap: a reader who opens `archive/` directly gets no status statement; the archived files do not say they are archived except `sequenta-modules.md` ("Archived").

### Pass 2026-12-28, ledger closure

Coverage Ledger rows updated in this pass: `archive/**` (pass recorded above), `docs/research/**` (register count now thirty), and `memory/**`. The `memory/**` row lists the notes checked on 2026-12-28: `vm-v2-drawing`, `tests-and-defer-codegen`, `wasm-strict-warnings`, `stdlib-imported-generics` (file names corrected), `stdlib-io-format` (E2022 claim corrected), `stdlib-soon-modules` (stale corpus counts corrected), `test-command-coordination` (hermes worktrees marked historical), `weak-identity-and-atomic-writers` (conflict 29 recorded).

Still open, not closed by this ledger: the `docs/adr/**` bodies beyond the ADRs already checked (ADR-0035 and 0056 checked against code this pass: no symbol conflict, one plan-level conflict recorded as decision 30), the remaining `docs/plans/**` bodies, the `docs/deltas/**` archived deltas, the segfault of generic bound calls under sanitizers, and the owner decision on the `elsa/package-frontend` merge.

### Pass 2026-12-28, plan status lines and the full CTest run

- Full CTest run: `ctest --test-dir build -j4` gives 56 of 56 passed, `test-cross-runner` skipped (exit 77, no runner configured, as its source documents).
- `docs/plans/optional-dyn-receiver.md:7-8` says "the only red CTest case is the unrelated in-progress `soon` scalar-math test". No red case exists on this build. `soon/math/scalar.zithm` exists and no CTest is red. Stale status text, not a contract conflict; recorded as a gap in the register entry below.
- `docs/plans/stdlib/soon-string.md` "signed, conformed": promises `ABI-STRING-01..10` each have at least one reference under `tests/soon/string/`, and `test-soon-modules` passes. Reference presence is not proof that each test asserts its promise; not verified further.
- `docs/plans/variadic-macros-and-defer.md` "implemented" and `docs/plans/defer-drop.md` "superseded by ADR-0055": consistent with the earlier defer pass.
- Status lines read and consistent with the tree: `package-manager.md` ("implementation in progress", the branch `agent/package-frontend-integration` is in progress), `vm-v2.md` (host slice conforming).
- Not yet read in full: the bodies of most `docs/plans/**` files listed as drawing or proposed.

### Pass 2026-12-28, deltas, ADR status lines, and the LLVM-less build claim

- `docs/deltas/` active: `README.md` and `TEMPLATE.md` are the process docs (status `draft`, targets are placeholders). `example-globals-cross-reference.md` (draft, target `docs/Zith--.md#globals`): the anchor `## Globals` exists at `docs/Zith--.md:519`. `generic-abi-type-identity.md` (review, target `docs/Zith--.md#objetivo`): the anchor exists at line 3; its stale text is already conflict 13 (`Generic ABI Delta Still Says "Release Blocker"`).
- `docs/deltas/archive/share-sync-lifecycle.md` (imported, target `docs/plans/stdlib/soon-thread.md#sharing-wrappers`): the anchor `## Sharing Wrappers` exists at `soon-thread.md:118`.
- `docs/adr/`: 78 files. 68 carry a `Status:` line (57 accepted, 9 proposed, 1 partially, 1 superseded). Ten have none: `0011`, `0012`, `0013`, `0014`, `0015`, `0016`, `0022`, `0023`, `0036`, `0037`. Their status is in the body where present (`## Status` in 0036; a supersede banner in 0015), so this is a record-format gap, not a contract conflict. `docs/adr/README.md` does not exist. Recorded here only.
- Conflict added: `Agents Guide Says LLVM-Less Builds Are Parser And Sema Only` (entry 31). `AGENTS.md:42-43` says LLVM-less builds are parser/sema-only. `src/cli/cmd/run.cpp:76-87` (`shouldUseVirtualMachine`) runs VM v2 when LLVM is absent, `docs/impl-status.md:218` says so, and ADR-0036 documents it. Probe on the existing `build-nollvm/zithc` (`ZITH_HAS_LLVM:BOOL=OFF`, not reconfigured): `check examples/loops-simple.zithm` passes and `run` exits 12, the program's own return value.
- Register count corrected. The header said thirty; 33 `##` sections exist, 2 of them stale references, so 31 open decisions. The index in `docs/research/local-issues/README.md` now lists entry 31.

### Pass 2026-12-28, path sweep across active docs and memory

Scripted sweep: every backticked repository path in `docs/`, `memory/`, `AGENTS.md`, `CONTEXT.md`, and `README.md` (586 unique paths) was checked against the tree. 82 did not resolve; most are historical plan references (`docs/plans/archive/**` describing removed steps), globs, or placeholders.

- Fixed: `docs/adr/0020-imported-generic-instantiation.md:15` cited `stdlib/soon/collections/hash_map.zithm`, now `hash-map.zithm`. The ADR's decision is unchanged; only the file name and a rename note were added.
- Fixed: `memory/pipeline-control-flow-stages.md:11` described the 2026-12-13 checkout without saying the names changed. Added the current names.
- Fixed: `docs/memsearch-mcp.md:109` linked a missing `scripts/memsearch-mcp.env.example` (missing in both checkouts). The sentence now points at the variables table below it.
- Not a broken path: `stdlib/soon/thread` is cited in `docs/plans/stdlib/soon-thread.md:24` as an absence, which is correct.
- Not a broken path: `docs/machine-intrinsics.md` is a future file that `memory/simd-intrinsics-asm.md:129` proposes to create.
- Absolute links: the earlier count of 34 links in 6 files was low. The real count is 453 lines in 28 files under `docs/`, `memory/`, and `AGENTS.md` that contain `/home/diogo/Zith/`. Most are plan or implementation references to code that lives in this checkout (`/home/diogo/Zith--/`), so they point at the sibling `Zith` checkout. Not rewritten in this pass: the rewrite is a mechanical prefix change, but it needs an owner decision on whether these are meant to point at the sibling `Zith` language repo.
- `AGENTS.md:300-301` and `docs/memsearch-mcp.md:63` give MCP commands with `/home/diogo/Zith/scripts/rag-mcp.py` and `scripts/memsearch-mcp.py`. Those scripts exist only in `/home/diogo/Zith--`, not in `/home/diogo/Zith`. The commands as written would fail in this checkout. Recorded as conflict 32 in the register.

### Pass 2026-12-28, plan test names, `test-sema`, and the register count

- Scripted check of `test-*` names cited in `docs/plans/**`, `docs/adr/**`, `memory/**`, and `AGENTS.md` against `ctest --test-dir build -N` (56 tests): most unregistered names are historical plan steps (`docs/plans/archive/**`) or note titles (`memory/README.md` lists `test-command-coordination.md`, a note, not a test).
- Real divergence: `test-sema` is documented as a runnable target in `AGENTS.md:188-189`, `docs/Zith---implementation.md:874,889,890`, and two `memory/` notes, but `tests/test-sema.cpp` was removed in `b2c247c6` and no CMake target registers it. Recorded as conflict 33 (`Test Target test-sema Is Documented But Was Removed`). Corrected in `memory/tests-and-defer-codegen.md` and `memory/sema-literal-lowering-gotchas.md`. `AGENTS.md` and the implementation guide left unchanged (owner decision).
- Plan steps naming `tests/test-c-binder.cpp` (`docs/plans/standalone-c-toolchain.md:32,269,276,281,340`) describe work not yet done. The file is absent. Status: planned, not a conflict.
- `tests/test-wasm-runtime.mjs` exists; the plan's reference is correct.
- Register count, verified by `rg`: 35 `##` headings, 2 stale references, 33 open decisions. The header and index agree with this.
- Root guides: `README.md` (101 lines), `CONTRIBUTING.md` (56), `CHANGELOG.md` (301). Backticked repo paths checked. `CHANGELOG.md:216` (`examples/linked-list.zithm`) and `:272` (`src/sema/hir-lower.cpp`) are missing paths inside dated "Não Lançado" entries. The changelog records past events, so these are kept as history, not rewritten.
- JSON: `docs/lsp-ide-api.schema.json` parses with `json.load`. Schema content not reviewed against a language contract.

### Pass 2026-12-28, plans that claim completion

Plans whose status line claims completion or implementation: `imported-generic-hashmap` (complete), `optional-dyn-receiver` (complete), `variadic-macros-and-defer` (implemented), `vm-v2` (conforming, Zith-- parity implemented), `soon-string` (signed, conformed), `codebase-quality-remediation` (steps 1-2 implemented), `defer-drop` (superseded by ADR-0055).

- `imported-generic-hashmap`: its acceptance commands pass now. `zithc --include stdlib check examples/hash-map.zithm` and `examples/dyn-array.zithm` report `[ok] check passed`, and `run examples/hash-map.zithm` exits 0. Its "working directory is `/home/diogo/Zith`" precondition names the sibling checkout (conflict 32 covers that path family). Not verified: `test-generic-hashmap` run in this pass.
- `optional-dyn-receiver`: acceptance 2 holds (56 tests registered, above the 48 threshold, so this is weak evidence that the new tests are listed; a `ctest` run was not repeated), acceptance 5 holds (`@sizeOf(?dyn Counter) == @sizeOf(dyn Counter)` returns 0 under both `run` and `run --virtual-machine`), acceptance 6 holds (`hash-map.zithm` runs with rc 0). Acceptance 1 (strict build) and 4 (every failing probe passes or gives the dedicated diagnostic) were not checked in this pass. The plan's defect-matrix stays a historical record.
- `optional-dyn-receiver`: its motivating consumer `stdlib/std/collections/hash_map.zithm` no longer exists. The hash map now takes a `dyn Allocator` parameter and has no `?dyn` field. The remaining `?dyn` slots are `stdlib/soon/memory/free-list.zithm:27` and `arena.zithm:27`. A note with the current paths was added to the plan; the 2026-12 line references are kept as history.
- Error found while probing: my own first two `?dyn` probes used a ternary and an unparenthesised `if`, which Zith-- rejects (`E1002`, `E1011`). Neither is a compiler defect; the working form is `if (cond) { ... }`.
- `variadic-macros-and-defer` (implemented): its verification section names focused frontend, macro-expansion, and codegen tests. `test-macro`, `test-codegen` and `test-vm-v2-gaps` were run in this pass: 3 of 3 passed. Not verified: each listed behaviour (variadic declarations, argument validation, caller-block cleanup, empty tails) is not traced to a specific assertion.
- `vm-v2` (conforming, parity implemented): the acceptance names `tests/test-vm-v2.cpp`, which exists and is registered as `test-vm-v2`. `test-vm-v2` and `test-memory-qualifiers` passed in this pass (tier-1 selection; the selector matched by symbol, so `test-vm-v2-gaps` was run separately). Not verified: the "without LLVM" build claim, because `build-nollvm/` was not rebuilt with this change.
- `soon-string` (signed, conformed): reference coverage was checked in the earlier pass; no new run in this pass.

### Pass 2026-12-28, plan-defined gates (whole-docs-audit steps 1, 5)

- Inventory: `rg --files -g '*.md' -g '!build/**' -g '!build-*/**'` returns 368 files. Cohort counts: `docs/adr` 78, `docs/plans` 72, `docs/research` 41, `scripts/agent-scheduler` 32, `docs/specs` 8, root 6, `docs/deltas` 5, `docs/agents` 5, `docs/concepts` 2, `archive/agent-scheduler` 2, `tests/soon` 1, `scripts/README.byteask-usage-monitor.md` 1, and 79 `memory/` notes (the `memory/` count is from `rg --files memory`, not repeated here).
- Gate result, `ctest --test-dir build -R '^(docs-consistency|deltas-consistency|concepts-consistency)$'`: 3 of 3 passed.
- Per-file disposition: not complete. A file-name search over this report does not name 205 of the 368 inventoried files (measured with `rg -F` on basename and path). They are covered by cohort rows, not by a per-file disposition. The `whole-docs-audit` step 3.7 requires one disposition per inspected file, so this gate is open. Largest groups: ADRs (71), plans (41), research (22), scheduler scripts (30), and `memory/` notes (22).
- The revision baseline in the header (`35c5e653`) is the commit this audit started from. Later commits in this checkout (`23c5f771` and newer) are not inside the audit's coverage claims.

### Pass 2026-12-28, open-register dossier links and step 3 status

- Register: every `**Dossier:**` field in `open-contract-conflicts.md` now points at a dossier file or a source path. The 23 generated dossiers carry `Status: needs-triage` and a link back to the register. Five of them cite `/tmp/zprobe/` probe files that are not kept, and each now says so and names the durable evidence. Link check: all `.md` targets and all 12 `open-contract-conflicts.md#` anchors in `local-issues/README.md` resolve.
- Validators: `check-docs-consistency.py`, `check-deltas.py`, `check-concepts.py` and `git diff --check -- docs memory` pass.
- Inventory now: `rg --files -g '*.md' -g '!build/**' -g '!build-*/**'` returns 392 files (368 at the previous pass). 287 of them are not named in this report. Of those, 153 have no `Status:` line. Largest groups: `docs/adr` 71, `docs/research` 60, `docs/plans` 55, `scripts/agent-scheduler` 31.
- Step 3 is not complete. Declared status lines are an inventory, not a disposition: they were not checked against code. A per-file table of declared status was generated for the 287 files as a working list; it is not recorded as verified disposition.

### Pass 2026-12-28, ADR disposition appendix (step 3, ADR cohort)

Per-ADR record for the 71 files under `docs/adr/` that the report does not name by file. The "Declared status" column quotes each file's own status line (or its `## Status` heading). It records what the ADR claims, not a check against code. "Number mentioned in report" means the ADR number appears in another part of this report, which may be only a cross-reference; it is not a verdict on that ADR. "Declared only" means no check has been recorded for it. Both need a code check before the disposition is final.

| ADR | Declared status | Disposition |
|---|---|---|
| `0001-archive-legacy-parser-sema` |Status: accepted|Checked 2026-12-28: `lib/legacy-zith/` does not exist, `ZITH_BUILD_LEGACY_LIB` is absent from `CMakeLists.txt`, and `legacy-zith` is named only in the ADR itself. Consistent.|
| `0002-modern-module-import-semantics` |Status: accepted|Checked 2026-12-28: `import std/io/console` does not inject bare `println` (E2001); `from std/io/console` injects it and runs. The `from "file.zithm"` form is rejected (E0001, C-header only). Consistent with the core rule.|
| `0003-c-macro-constants-verification-status` |Status: accepted|Checked 2026-12-28: `import "consts.h"` with `#define ANSWER 42` and `return raw ANSWER` exits 42. `impl-status.md:181` documents object-like scalar macros as imported constants. Consistent.|
| `0004-stdlib-io-format-contract` |Status: accepted (print/println/input and Formatable)|Checked 2026-12-28: `println("hi #", 3)` prints `hi 3`; `println("hi #")` prints `hi {absent}` and exits 0; `println("esc \# x")` prints `esc # x`. Placeholder, escape and absent contracts hold. `input` and `IoError` shape not probed.|
| `0005-canonical-type-ids` |Status: accepted|Checked 2026-12-28: `test-cache` passes (357 checks), including `canonicalTypeId` stability across sessions and the aligned-type inequality. `impl-status.md:138` documents `@canonicalType` as working. Consistent. The ADR's "Update" paragraph (owner = defining module) is covered by these tests only indirectly; not probed separately.|
| `0006-standalone-native-toolchain-bundle` |Status: proposed|Proposed, not cited by `docs/Zith--.md`, `impl-status.md` or `Zith---implementation.md`. Not a live contract.|
| `0007-embedded-lld-in-process` |Status: proposed|Proposed, not cited by any normative Zith-- doc. Nothing in `src/` implements in-process LLD. Not a live contract; left proposed.|
| `0008-zith-owned-c-binder-and-tiny-backend-roadmap` |Status: proposed|Proposed, not cited by any normative Zith-- doc. Roadmap only; not a live contract.|
| `0009-validated-c-abi-surface` |Status: accepted for the validated slice|Not cited by the normative Zith-- docs. The `c/...` row in `impl-status.md` (Working / Partial) is the closest live claim. Validated-slice boundary not probed; unverified.|
| `0010-allocator-inplace-drop` |Status: proposed|Proposed, not cited by normative Zith-- docs. Not a live contract.|
| `0011-when-no-arrow-cases` |no status line|Checked 2026-12-28: `when (s) { (Status.Ok) 4, (_) 5, }` without `~>` runs (exit 4). With `~>` it emits `W1008` "deprecated", as the ADR says. Consistent.|
| `0012-range-in-contains-iterator` |## Status|Accepted and implemented per its own status. Its example is full-Zith and not executable in Zith--, so the Zith-- claim is not confirmed.|
| `0013-mra-region-kinds-and-block-allocation` |no status line|No status line and not cited by normative Zith-- docs. Design note, not a live contract. Owner should add a status.|
| `0014-zpk-contract-intrinsics` |no status line|No status line and not cited by normative Zith-- docs. Design note, not a live contract. Owner should add a status.|
| `0015-full-zith-thread-fork-merge` |no status line|Full-Zith thread protocol. ADR says Zith-- keeps threads out of core syntax. `impl-status.md:208` lists `fork`, `merge`, `revoke`, `spawn` as "Spec only (Zith)". Consistent; not run.|
| `0016-writing-styles` |no status line|Documentation writing-style guidance, covered by `docs/writing-style.md`. Not a language contract.|
| `0017-abi-lifecycle` |Status: accepted|Process ADR (source `docs/specs/abi-lifecycle.md`). Not a Zith-- behavior claim; not probed.|
| `0018-execution-ir-interpreter-contract` |Status: accepted|Conflict, registered as "Execution IR ADR Points At Retired Source Layout". `src/ir/` does not exist (moved to `archive/execution-ir-v1/`); the signed plan says VM v2 is the active runtime. `--interpreted` runs (exit 9). ADR text not updated.|
| `0019-concrete-generic-type-identity` |Status: accepted|Checked 2026-12-28: `struct Box<T>` instantiated as `Box<i32>` returns its field (exit 5). Method-owner and naming rules not probed further.|
| `0020-imported-generic-instantiation` |Status: accepted|Not probed. Covered at feature level by `impl-status.md` (stdlib collections row, `hm.HashMap` imported generics). Verdict: consistent by text, not run.|
| `0021-vm-v2-portable-execution` |Status: accepted (host slice)|Partially checked. VM v2 suites pass (`test-vm-v2` 276, `test-vm-v2-gaps` 50); host slice not probed separately.|
| `0022-stdlib-io-format-split` |"Accepted as scoped implementation; module split deferred" (no `Status:` line)|`stdlib/std/io/console.zithm` and `stdlib/std/io/format.zithm` exist. Split deferred by its own text; not probed beyond existence.|
| `0023-no-increment-and-dots-token` |## Status|Checked 2026-12-28: `x++` rejected with `E2010 '++' is not a Zith operator`; the message is a compiler diagnostic, consistent with removal. Compound `x += 1` runs and returns 2.|
| `0024-wasm-vm-v2-abi` |Status: accepted|About the playground artifact and the website, not the compiler's language contract. Not probed.|
| `0025-vm-v2-call-convention-and-intrinsics` |Status: accepted|Checked 2026-12-28: `test-vm-v2` passes (276 checks). The `CallRange` register-window convention is exercised by that suite. Intrinsics clause not probed separately.|
| `0026-nra-aggregate-nodes-and-revokable-flows` |Status: accepted|Superseded in scope by ADR-0034 per its own status text, and the NRA surface is full-Zith. Not a Zith-- contract. Probed 2026-12-28: `var y = 'x;` (revocable spelling) fails with E0001, consistent with full-Zith scope. Status line still says "accepted" without a scope note; owner decision whether to add one.|
| `0027-raw-flexible-array-members` |Status: proposed|Proposed, not cited by any normative Zith-- doc. Flexible array members are not in `src/vm/`. Not a live contract.|
| `0028-c-runtime-standard-library-surface` |Status: accepted|Checked 2026-12-28: `stdlib/c/` holds `io`, `stdlib`, `string`, `fs`, `math`, `posix.linux`; `import c/string` compiles. `impl-status.md:177` documents the same surface. Consistent.|
| `0029-contextual-syntax-continuations` |Status: accepted (language model only)|Consistent, not implemented. The ADR says it "does not change the implementation status of words or contexts, which remains parse-skipped". `impl-status.md:169` lists word call expressions as "Parse error, no parser support". No conflict, but the ADR's "parse-skipped" wording and the status table's "Parse error" describe the same gap differently. Not probed further.|
| `0030-failable-invalid-state-model` |Status: accepted for the full-Zith specification. Handler decisions were supe|Full-Zith design direction, outside Zith-- scope. Not executable in Zith--; checked as a status and citation only. Not cited by `docs/Zith--.md`, `impl-status.md` or `Zith---implementation.md`.|
| `0031-static-interfaces-and-trait-composition` |Status: accepted for the full-Zith specification. Zith-- keeps its separately|Full-Zith design direction, outside Zith-- scope. Not executable in Zith--; checked as a status and citation only. Not cited by `docs/Zith--.md`, `impl-status.md` or `Zith---implementation.md`.|
| `0032-universal-api-project-identity-and-contexts` |Status: accepted as a full-Zith design direction. Project feature-policy|Full-Zith design direction, outside Zith-- scope. Not executable in Zith--; checked as a status and citation only. Not cited by `docs/Zith--.md`, `impl-status.md` or `Zith---implementation.md`.|
| `0033-nra-reference-model-and-bind` |Status: accepted as a full-Zith design direction. Nothing in this decision is|Full-Zith design direction, outside Zith-- scope. Not executable in Zith--; checked as a status and citation only. Not cited by `docs/Zith--.md`, `impl-status.md` or `Zith---implementation.md`.|
| `0034-nra-surface-spellings` |Status: accepted as a full-Zith design direction. Nothing in this decision is|Full-Zith design direction, outside Zith-- scope. Not executable in Zith--; status and citation only. Consistent with `CONTEXT.md` ADR-0034 usage.|
| `0035-nra-thread-separation-supersedes-forkcount` |Status: accepted as a full-Zith design direction. Nothing in this decision is|Full-Zith design direction, outside Zith-- scope. Not executable in Zith--; status and citation only. Note: `branch-protocol` plan still treats forkcount as normative (open register).|
| `0036-remove-native-no-llvm-path` |## Status|Accepted, then superseded in part (native no-LLVM execution restored). Not probed in this audit; the current no-LLVM status is in `build-nollvm/` and the AGENTS.md LLVM notes, which are not reconciled here.|
| `0037-hirmakedyn-addressability-contract` |## Status|Accepted. Internal HIR contract, not cited by normative Zith-- docs. Not probed.|
| `0038-call-site-reference-annotations` |Status: accepted as a full-Zith design direction. Nothing in this decision is|Full-Zith design direction, outside Zith-- scope. Not executable in Zith--; checked as a status and citation only. Not cited by `docs/Zith--.md`, `impl-status.md` or `Zith---implementation.md`.|
| `0039-full-zith-capability-and-purity-contracts` |Status: accepted as a full-Zith design direction. The syntax is not implement|Full-Zith design direction, outside Zith-- scope. Not executable in Zith--; checked as a status and citation only. Not cited by `docs/Zith--.md`, `impl-status.md` or `Zith---implementation.md`.|
| `0040-full-zith-surface-names-and-keyword-limit` |Status: accepted as a full-Zith design direction. It does not change Zith--.|Full-Zith design direction, outside Zith-- scope. Not executable in Zith--; checked as a status and citation only. Not cited by `docs/Zith--.md`, `impl-status.md` or `Zith---implementation.md`.|
| `0041-revocable-guard-hold-spelling` |Status: accepted as a full-Zith design direction. The runtime is not|Full-Zith design direction, outside Zith-- scope. The `hold()` spelling is not in `impl-status.md`. Status and citation only; the revocable-access wording in `CONTEXT.md` is registered as an open conflict.|
| `0042-vm-v2-zith-parity-scope` |Status: accepted; implemented and verified in commit `48f98d70` (2026-10-18)|Checked 2026-12-28: commit `48f98d70` exists ("test(vm): close v2 parity inventory"); `test-stdlib-parity` passes (31 checks) and `test-vm-v2-gaps` passes (50 checks). Consistent with the ADR's pointer to `docs/vm-v2-stdlib-parity.md`.|
| `0043-full-zith-safety-levels-safe-trust-hazard` |Status: accepted as a full-Zith design direction. It does not change Zith--.|Full-Zith design direction, outside Zith-- scope. Not executable in Zith--; checked as a status and citation only. Not cited by `docs/Zith--.md`, `impl-status.md` or `Zith---implementation.md`.|
| `0044-full-zith-annotation-order-and-purity-rename` |Status: accepted as a full-Zith design direction. It does not change Zith--.|Full-Zith design direction, outside Zith-- scope. Not executable in Zith--; checked as a status and citation only. Not cited by `docs/Zith--.md`, `impl-status.md` or `Zith---implementation.md`.|
| `0045-native-test-command-and-driver` |Status: accepted for the Zith-- language. It adds `#[test]`, `@assert`,|Checked 2026-12-28: `zithc test` on a directory with `tests/` runs `#[test]` functions with `@assert`, `@check`, `@log` and `--filter`; exit 1 with a failure, exit 0 when all pass. Not cited by normative Zith-- docs.|
| `0046-c-file-surface-and-deferred-safe-std-fs` |Status: accepted for the Zith-- iteration.|Cited by `impl-status.md` (C file surface row, Working / Partial). Checked 2026-12-28: `from c/fs;` resolves `fopen`/`fclose`; a program that opens and closes a file creates it and exits 3. `import std/fs;` fails with E1006 (deferred, as the ADR says). `c/posix` platform variant probed 2026-12-28: `import c/posix;` passes `check` on the host (Linux); with `--target x86_64-pc-windows-msvc` and `--target aarch64-apple-darwin` it fails with E1006 "could not find module 'c/posix'... or add a generic module or a platform variant matching the target". Matches the ADR's "resolves only on Linux" text.|
| `0047-explicit-alignment-and-parser-attributes` |Status: accepted|Checked 2026-12-28: `#[alignas(16)] struct A` with `return @alignOf(A)` checks and runs with exit 16, matching `impl-status.md:103`.|
| `0048-local-package-resolution-and-artifact-cache` |Status: accepted|Checked 2026-12-28: `deps resolve` writes a valid `Zith.lock` (one `[[package]]` record). `check` and `build` do not consume the local package: `import logging` fails with E1006 on `main`. The consumption wiring is only on the unmerged `agent/package-frontend-integration` branch. Registered as "Accepted Local Package Consumption Is Not Reachable From Imports On Main".|
| `0049-optional-dyn-niche-representation` |Status: accepted|Checked 2026-12-28: in a Zith-- program with `trait Area` and `implement Square as Area`, `@sizeOf(?dyn Area)` equals `@sizeOf(dyn Area)` (exit 7). The layout claim holds. `docs/Zith--.md` (`?dyn Trait` paragraph) states the same. The ADR has no executable example, so the probe is the one given here.|
| `0050-sra-holder-and-ephemeral-owner-heuristics` |Status: accepted, holder heuristic superseded by ADR-0055|Checked 2026-12-28: holder rule superseded as ADR-0055 says (`consume(Buffer { n: 4 })` runs, exit 4). The value-declaration lint is NOT implemented: `struct Pair` with primitive fields checks with no warning. Registered as "Accepted SRA Value-Declaration Lint Is Not Implemented".|
| `0051-anonymous-functions-in-zith-minusminus` |Status: accepted for the Zith-- iteration.|Checked 2026-12-28: `var f = fn(a: i32): i32 { return a + 1; }; return f(4);` runs (exit 5). Consistent.|
| `0052-return-type-inference-in-zith-minusminus` |Status: accepted for the Zith-- iteration.|Checked 2026-12-28: `fn add(a: i32, b: i32) { a + b }` with no return type is accepted and runs. Its Context section still says the form is rejected (E2026/E3001), which is stale. Note only; the Decision is implemented. Context drift is not registered separately.|
| `0053-inferred-unions-in-zith-minusminus` |Status: accepted for the Zith-- iteration.|Conflict, registered as "Inferred Union From `when` Is Accepted But Not Implemented". The ADR's `let value: union = when (flag) { A = 42, ... }` fails with E0001: the `A = 42` case form is not the current `(pattern) value,` syntax. Owner decides.|
| `0054-anonymous-states-in-zith-minusminus` |Status: accepted for the Zith-- iteration.|Cited by `docs/Zith--.md` and `impl-status.md` (state machine row, Working). Status matches; not probed in this audit.|
| `0055-zith-minusminus-explicit-ownership-and-pipelines` |Status: accepted design, implementation pending|Cited by `impl-status.md` (`drop` row says Rejected for Zith--, pointing here). Status is consistent with that row. The SRA lint gap is registered separately.|
| `0056-nra-erased-forms-and-spelling` |Status: accepted as a full-Zith design direction. Nothing in this decision is|Full-Zith design direction, outside Zith-- scope. Not executable in Zith--; checked as a status and citation only. Not cited by `docs/Zith--.md`, `impl-status.md` or `Zith---implementation.md`.|
| `0057-bare-union-members-and-const-values` |Status: accepted as a full-Zith design direction. Nothing in this decision is|Full-Zith design direction, outside Zith-- scope. Not executable in Zith--; checked as a status and citation only. Not cited by `docs/Zith--.md`, `impl-status.md` or `Zith---implementation.md`.|
| `0058-zithm-source-extension` |Status: accepted and implemented|Conflict, already registered as "Entry File Extension Is Not Checked Against `.zithm`". Module imports reject `.zith`; an explicit entry file with `.zith` still runs (exit 3). Not re-registered.|
| `0059-zith-minusminus-raw-call-marker` |Status: accepted for Zith-- only. Every direct or method call to a `raw fn`|Checked 2026-12-28: plain `danger()` rejected with the note "Prefix each call to a raw function or method with `raw`"; `return raw danger();` checks and runs with exit 3.|
| `0060-explicit-variadic-slice-forwarding` |Status: accepted and implemented for Zith--.|Checked 2026-12-28: `count(a)` with `a: []i32` into `[...]i32` is rejected (E2007, slice as element). `count(...a)` runs (exit 0). Consistent with the ADR.|
| `0061-zith-minusminus-pack-spread` |Status: accepted design, implementation partial|Cited by `impl-status.md` as `...pack` Partial, matching its status. The empty-spread gap is registered separately as "Empty Pack Spread Claimed But Not Covered".|
| `0062-zith-function-type-packs` |Status: accepted design, implementation pending|Not cited by normative docs. Design-only status; not a live contract until implemented. Probed 2026-12-28: `fn f<Ts...>(args: Ts)` fails with E0001 "expected '>'", and no `Ts...` pack syntax exists in `src/` or `tests/`. Consistent with "implementation pending".|
| `0063-wasm-playground-interactive-input` |Status: accepted|Needs a browser to probe. Promises `ABI-WASM-INPUT-01..05` in `docs/plans/wasm-playground-interactive-input.md`. Not probed.|
| `0064-zith-minusminus-named-blocks-and-scope-marker` |Status: partially superseded by ADR-0074|Cited by `impl-status.md` (immediate named blocks row, Working). The `name: { ... }` form matches the row. The `break name;` gap is the ADR-0074 conflict.|
| `0065-atomic-writers-and-region-carrying-unbounded-threads` |Status: proposed. This is a full-Zith design direction under discussion.|Full-Zith proposal, outside Zith-- scope. Not a live contract. Registered in CONTEXT.md conflict (revoke/grant removal attributed to this ADR).|
| `0066-module-abi-and-runtime-type-identity` |Status: accepted. Implemented and validated on the beta target (Linux x86-64).|`test-cache`, `test-hir-lower-modern`, `test-zirl-sections` Passed (3/3) on the existing `build/` tree (2026-12-28). Covers the implementation claim only; the public-stability claim waits on the beta acceptance run, not run here. Delta `docs/deltas/generic-abi-type-identity.md` still says "Release blocker" (see open register).|
| `0067-default-allocator-for-io-convenience-facades` |Status: accepted, implemented for Zith--.|Cited by `docs/Zith--.md` and `impl-status.md` (`println`/`print` allocator overloads, Working). Checked 2026-12-28: `println` runs with and without an explicit allocator (`from soon/memory/allocators/heap;`), exit 0. Status matches.|
| `0068-soon-string-contract` |Status: accepted|Not cited by normative docs. Checked 2026-12-28: `build` ctest `test-soon-modules` passes (corpus `tests/soon/`, including `tests/soon/string/`). That run used the worktree's uncommitted `stdlib/soon/string.zithm` and `docs/plans/stdlib/soon-string.md`, so the verdict covers those edits, not the committed versions.|
| `0069-contextual-inference-for-integer-range-bounds` |Status: accepted, implemented for Zith--.|Checked 2026-12-28: `v in 0..upper` with `v: u8`, `upper: u8` runs (exit 7). `v in 0..upper + 1` keeps the arithmetic in the upper bound (exit 9). Both examples from the ADR hold.|
| `0070-control-flow-expressions-as-pipeline-stages` |Status: accepted and implemented.|Cited by `docs/Zith--.md`, `Zith---implementation.md` and `impl-status.md` (`|>` / `also` row, Working). Status partly contradicted: `if` as a `\|>` stage with `it` arithmetic runs (checked 2026-12-28, exit 5). The ADR example with a call in a branch (`consume(it)`) fails with `E2026`, also outside pipelines. Registered in `open-contract-conflicts.md` as "Control Pipeline Stage Whose Branch Calls A Function".|
| `0071-vm-sandbox-contract` |Status: accepted.|Cited by `docs/Zith--.md` and `impl-status.md` (VM v2 sandbox row, Working). Checked 2026-12-28: `build/test-vm-v2` passes 276/0 and `build/test-vm-v2-gaps` passes 50/0. The sandbox-specific cases were not separately isolated.|
| `0072-generic-operations-and-register-sigil` |Status: accepted; scope declared full Zith ("does not change Zith--")|Scope conflict, see open register ("Accepted ADR Declares A Sigil The Lexer Does Not Recognise"). `let $r` fails `check` (E0001); `@mov(7)` passes `check`, exit 44 (see unknown-`@` dossier).|
| `0073-catch-observes-original-error-continuations` |Status: accepted|Not cited by normative docs. Not probed here; the catch observation claim is unverified.|
| `0074-zith-minusminus-deferred-named-blocks` |Status: accepted|Conflict, registered as "Block Break Form In ADR-0074 Is Rejected For Plain Named Blocks". Plain `outer: { break outer; }` fails E2010 although the Decision section describes it as working. `'twice: { ... }` fails E0003. Owner decides.|
| `0075-soon-containers-and-utf8-string` |Status: proposed|Proposed, not cited by normative Zith-- docs. Not a live contract.|
| `0076-stdlib-allocators-chunks-and-collections` |Status: proposed|Proposed, not cited by normative Zith-- docs. Not a live contract.|
| `0077-soon-containers-and-utf8-string` |Status: superseded|Superseded. Not cited by normative docs. Not a live contract.|
| `0078-vm-v2-typed-execution-ir` |Status: proposed|Proposed, but `src/vm/` already has a typed IR (`typed-ir-dump.cpp`) that this ADR describes. The ADR does not say what is done. Registered in the open register as "Proposed VM v2 Typed IR ADR Describes Code That Exists".|

### Pass 2026-12-28, repository paths cited by ADRs and plans

- Checked every backticked repository path under `docs/adr/` and `docs/plans/` against the working tree: 269 distinct paths, 40 missing.
- Corrected: `docs/plans/bootstrap-slices-fnptr.md` said `examples/bootstrap-slices-fnptr.zithm` and its C helper exist. Neither exists in the tree or in git history. The paragraph now says no example was shipped and names the covering tests (`tests/test-codegen.cpp`, `tests/test-cache.cpp`).
- Not an error: `docs/plans/lazy-skills.md` lists `docs/CONTEXT.md`, `docs/upstream.md`, `docs/usage-cpp.md`, `scripts/lazy-*.py` and `scripts/check.sh`. They are files of the separate `lazy-skills` repository the plan creates (`/home/diogo/lazy-skills`), not of this repo. The plan's status is blank, and the report already records it as external (lines 798, 1397).
- Historical, left as is: `src/ir/`, `src/interp/ir-vm.cpp`, `src/vm/typed-ir.hpp.orig`, `src/cinterop/c-binder.cpp`, `tests/test-trait-requires.cpp` and `stdlib/std/collections/hash_map.zithm` appear in plans that are archived or that describe removed or renamed code. The removal is recorded in the plan text or in `docs/adr/0020`.
- Open, not corrected here because the plan's status is not final: `docs/plans/standalone-c-toolchain.md` (status active) names `src/cc/toolchain.*`, `src/cinterop/c-binder.cpp`, `src/wasm/headers/` and `tests/test-c-binder.cpp`, none of which exist. Its planned-but-missing status needs an owner decision, not a path edit.
- Open, `docs/plans/zith-minusminus-beta-roadmap.md` (status proposed) names `docs/D-overview.html`, `docs/ide-extension-api.md`, `docs/pages/*`, `docs/upstream.md`, `tests/docs-routing.test.js` and `src/main.zith`. The roadmap says the website and LSP repositories are outside this one, so these paths are external. `src/main.zith` is already recorded as stale (`.zithm` only).

### Pass 2026-12-28, accepted ADRs probed against the binary

Method: `build/zithc --no-cache check` and `run` on small programs, with the expected exit code asserted (probes in `/tmp/zprobe/adr/`, not kept). Syntax taken from `examples/`.

- ADR-0012 (`in` membership on a range, `docs/adr/0012-range-in-contains-iterator.md`): verified. `if (x in 1..5)` with `x = 3` runs to exit 0, and with `x = 9` runs to exit 1.
- ADR-0023 (no `++` operator, one dots token): verified. `x++;` is rejected with `E2010`, "'++' is not a Zith operator".
- ADR-0069 (contextual inference for integer range bounds): verified for the case in its text. `3 in -1..5` checks and runs (exit 0).

Not verified in this pass: every other `accepted` ADR in the cohort (ADR-0002, 0003, 0005, 0049, 0073, and the rest of the 43 listed in the appendix). The appendix rows for them stay "Declared only, code check pending".

- ADR-0002 (modern import semantics, `docs/adr/0002-modern-module-import-semantics.md`): verified for the three forms in its text. With `pub fn twice` in `util.zithm`: `import util` then `util.twice(3)` checks (exit 0); `from util` then bare `twice(3)` checks (exit 0); `import util` then bare `twice(3)` is rejected with `E2001` unknown identifier, so `import` does not inject names. A first probe without `pub` failed with `E2006` / `E2001`, which is the visibility rule, not a contradiction of the ADR. Probes in `/tmp/zprobe/adr/mod/` (not kept).

- ADR-0049 (optional `dyn` niche, `docs/adr/0049-optional-dyn-niche-representation.md`): verified for the size claim and the narrowing rule. `@sizeOf(?dyn Counter)` and `@sizeOf(dyn Counter)` both report 16, and the equality branch returns its marker (exit 7). `build/test-optional-slice` (rebuilt, 53 passed, 0 failed) covers the `is null` narrowing before a `?dyn` receiver call in the early-return and else forms. Not verified here: the ADR's claim that the niche matches `?*T`, and the "error until narrowed" rule for an unnarrowed call (no probe run in this pass).

- ADR-0053 (inferred unions in Zith--, `docs/adr/0053-inferred-unions-in-zith-minusminus.md`): not implemented, and no status document says so. `fn pick(flag: bool): union { return when (flag) { (true) 42, (_) 3.14, }; }` is rejected with `E2001 unknown type 'union'`. This matches the ADR's own Context section. The ADR header says `accepted for the Zith-- iteration`, and `impl-status.md`, `implementation-debt.md`, `roadmap.md` and `Zith--.md` do not mention it. Registered as an open decision: [Inferred union from `when`](local-issues/open-contract-conflicts.md#inferred-union-from-when-is-accepted-but-not-implemented). Owner chooses between implementing the rule or correcting the ADR status and adding an `impl-status.md` row.

- ADR-0059 (raw call marker, `docs/adr/0059-zith-minusminus-raw-call-marker.md`): verified. `raw risky(4)` on a `raw fn` runs and exits 5. The same call without `raw` is rejected with `E2030` ("requires the 'raw' marker"). Not checked here: the `W2031` warning for C-header imports and the `#[safe]` suppression.
- ADR-0060 (explicit variadic slice forwarding, `docs/adr/0060-explicit-variadic-slice-forwarding.md`): verified. `total(...a)` forwards a `[]i32` as the tail of a `[...]i32` parameter and returns 6. The same call without `...` is rejected with `E2007` (`expected 'i32', has type '[]i32'`), which is the element rule the ADR describes.

- ADR-0058 (`.zithm` source extension, `docs/adr/0058-zithm-source-extension.md`): partly verified, with a divergence. Module resolution follows the rule: `import helper` finds `helper.zithm` (rc 0) and does not find `helper.zith` (`E1006`). The explicit entry file does not follow it: `build/zithc --no-cache check prog.zith` passes, and `run` on `prog.zith` returns the program's own exit code (7 in the probe). The rule is stated in `src/support/source-extension.hpp:12` ("reads only `.zithm` sources"), in `docs/Zith--.md:1423` ("lê apenas `.zithm`"), and in the ADR. Recorded as an open decision: [Entry file extension](local-issues/open-contract-conflicts.md#entry-file-extension-is-not-checked-against-zithm).
- ADR-0067 (default allocator for IO facades, `docs/adr/0067-default-allocator-for-io-convenience-facades.md`): verified. `from std/io/console` then `println("hi")` with no allocator runs and prints `hi` (rc 0).

### Pass 2026-12-28, ADR probes round 2 (Zith-- ADRs with observable rules)

Probes in `/tmp/zprobe/adr2/` (not kept). Each result is a single `build/zithc --no-cache run` or `check`.

- ADR-0051 (anonymous `fn` literal, `docs/adr/0051-anonymous-functions-in-zith-minusminus.md`): verified. `apply(fn (x: i32): i32 { return x + 1; }, 4)` runs and exits 5. `impl-status.md:101` says Working, consistent.
- ADR-0052 (return type inference, `docs/adr/0052-return-type-inference-in-zith-minusminus.md`): verified for the inference path. `fn twice(x: i32) { return x * 2; }` runs and exits 6. Recursion without an explicit return type is rejected with `E3002` ("recursive call cycle requires an explicit return type"), which matches the ADR. No `impl-status.md` row found for return inference: gap recorded below.
- ADR-0070 (control-flow expressions as pipeline stages, `docs/adr/0070-control-flow-expressions-as-pipeline-stages.md`): verified for `if` as a `|>` stage. `5 |> if (it > 3) { it + 1 } else { it - 1 }` runs and exits 6. `impl-status.md` and `docs/Zith--.md:1565` agree.
- ADR-0054 (anonymous state literals, `docs/adr/0054-anonymous-states-in-zith-minusminus.md`): not implemented. `var s = state(): i32 { return 7; };` fails to parse (`E0001`). `docs/Zith--.md:1568` says it is accepted design, not asserted by the operational surface. Consistent, no conflict.
- ADR-0074 (deferred named blocks, `docs/adr/0074-zith-minusminus-deferred-named-blocks.md`): not implemented. `'name: { ... }` fails at the lexer as a char literal (`E0003`). `impl-status.md:157` says "Spec only". Consistent.
- ADR-0061 (pack spread, `docs/adr/0061-zith-minusminus-pack-spread.md`): not verified by probe. The syntax that reaches the spread operator was not established with a working probe in this pass. `impl-status.md:98` says Partial. Left as "not verified".
- ADR-0072 (generic operations, `docs/adr/0072-generic-operations-and-register-sigil.md`): scope is full Zith, not Zith--. `@mov(7)` and `@zzz_nao_existe(1)` are accepted by Zith-- `check` and exit 44 on `run`. Recorded as open conflict "Unknown `@` Call Is Accepted And Runs With Exit Code 44".
- Open gap: `impl-status.md` has no row for return type inference (ADR-0052), although the behaviour works. Recorded in the register as a documentation gap, not a code change.

### Pass 2026-12-28, plans directory (step 3, plan cohort)

Method: status line per plan under `docs/plans/` (excluding `archive/` and `0.7.0/`), and each backticked repository path checked with `test -e`. Probes with `build/zithc --no-cache` where a plan claims a runnable result.

- `docs/plans/imported-generic-hashmap.md` (declared complete): verified. `examples/hash-map.zithm` and `examples/dyn-array.zithm` pass `check` and exit 0 under `run`. `ctest -R '^test-codegen$'` passes, and it covers imported `DynArray<i32>` (`tests/test-codegen.cpp:1445-1461`). Stale path in the plan's forbidden-actions list corrected from `stdlib/std/collections/` to `stdlib/soon/collections/`.
- `docs/plans/standalone-c-toolchain.md` (declared active): conflicts with the tree. Cites `src/cc/toolchain.{cpp,hpp}`, `src/cinterop/c-binder.cpp`, `src/cinterop/c-common.hpp`, `src/cinterop/abi/`, `src/wasm/headers/`, `tests/test-c-binder.cpp`, none present. Already in the register as an open conflict.
- `docs/plans/lazy-skills.md` (no status line): plans a separate repository named `lazy-skills`. Its cited paths (`scripts/lazy-*.py`, `docs/CONTEXT.md`, `docs/upstream.md`) belong to that repository, not this one. Not a conflict in this repository; the plan should say so in its header. Recorded below.
- `docs/plans/zith-minusminus-beta-roadmap.md` (declared proposed): cites several paths that are absent (`docs/pages/...`, `docs/ide-extension-api.md`, `src/main.zith`, `tests/docs-routing.test.js`). Some are historical examples in the plan. Not verified line by line in this pass; recorded for triage.
- `docs/plans/stdlib/soon-thread.md` cites `stdlib/soon/thread`; `docs/plans/stdlib/soon-string.md` cites `tests/soon/tests/string/`; `docs/plans/vm-v2.md` cites `src/ir`; `docs/plans/abi/execution-ir.md` cites `src/ir/`. Each path is absent. Not yet checked whether the plan describes it as current or as a removed or future surface.
- Caveat: the `git diff --check` problem `stdlib/soon/string.zithm:71` (trailing whitespace) is another author's file and is not edited in this pass.

### Pass 2026-12-28, stale `src/ir` references in plans

- `src/ir/` was moved to `archive/execution-ir-v1/` in commit `a0064570` (`build: add local wasm build script`). `src/interp/ir-vm.*` moved the same way. No source file refers to `src/ir`. `docs/adr/0024-wasm-vm-v2-abi.md` and `docs/implementation-debt.md:430` already record the move.
- `docs/plans/abi/execution-ir.md` (status signed) and `docs/plans/vm-v2.md` (status conforming) described `src/ir` as active. Each now carries a note with the move and a pointer to ADR-0024. Decisions are kept as history, not rewritten.
- `docs/plans/stdlib/soon-thread.md` cites `stdlib/soon/thread` as absent on purpose ("there is no `stdlib/soon/thread`"). Consistent, no change.
- `docs/plans/stdlib/soon-string.md:306` cites `tests/soon/tests/string/` as a layout alternative it rejected. Not verified as a live path; treated as historical.

### Pass 2026-12-28, ADR-0061 pack spread probes

- `examples/pack-spread.zithm` (test-examples expects exit 37): `build/zithc --no-cache run` exits 37. Confirms the example and `impl-status.md:98` for multiple spreads among ordinary arguments.
- `let p = |1, 2|; add3(...p, 3)` runs and exits 6, so a spread expands positionally between ordinary arguments (ADR-0061, "Argument-list expansion").
- `take(...p, 9)` with a two-member pack and two parameters fails `check` with `E2007` (arity mismatch). Matches the ADR rule that expansion happens before arity checks.
- Empty pack: no literal form that the parser accepted was found (`let e = ||;` is `E0001`). `impl-status.md:98` claims "empty spreads" support, and no test found covers an empty pack. Recorded as an unverified claim in the register.

### Pass 2026-12-28, beta roadmap cited paths

Method: each path cited without a repository prefix in `docs/plans/zith-minusminus-beta-roadmap.md` checked with `test -e` in this repository and in the sibling repositories (`/home/diogo/Website`, `/home/diogo/zith-lsp`).

- `docs/adr/0010`, `0020`, `0021` (ADR files): exist here. Consistent.
- `docs/pages/...`, `docs/D-overview.html`, `tests/docs-routing.test.js`: belong to the website repository `/home/diogo/Website`. `tests/docs-routing.test.js` and `docs/pages/getting-started/{beta-support,editor-setup}.md` exist there. The plan's text names them as external paths (for example line 153 uses the full `/home/diogo/Website/...` path). Not a conflict in this repository, but the bare paths read as local.
- `docs/ide-extension-api.md`: belongs to `/home/diogo/zith-lsp`. Exists there. Same as above.
- `src/main.zith` and `src/main.zithm` (lines 1349-1358): the plan records the old `src/main.zith` as a bug that was corrected to `src/main.zithm`. Historical; consistent with `src/cli/cmd/project.cpp`.
- Status: the plan's own status line is `proposed`, and it contains a history of actions that claims closed items. Not evaluated line by line in this pass.

### Pass 2026-12-28, `docs/research` directory (step 3, research cohort)

Method: count of backticked repository paths per file that `test -e` says are absent, and the status line of each file. Files under `docs/research/local-issues/` are covered by the register and are excluded here.

- 22 research files (outside `local-issues/`) have no absent path in backticks, except the audit file itself. Their dates and status lines are the file's own; no conflict with the tree was found in this check.
- `docs/research/documentation-reconciliation-audit.md` cites 45 absent paths. They are mostly examples, search patterns, or cited history (for example `docs/adr/0001-0078`, `docs/pages/...`, `src/ir`). Not a live reference, so no change.
- The audit file's header said `Date: 2026-12-27` while this report's passes are dated 2026-12-28. Header corrected to say the later passes are appended.
- Absent paths found in other research files: `test-sema` (`tests/test-sema.cpp`) and `docs/CONTEXT.md`. Both already in the register.
- Not yet done for `docs/research`: judging whether each file's conclusion is still true. The check above only covers paths and status lines.

### Pass 2026-12-28, `memory/`, `docs/specs`, `docs/agents`, `docs/concepts`, `docs/deltas`, `archive/` (step 3)

Method: backticked repository paths checked with `test -e`, status line per file, and a probe for the notes whose claims could be run.

- `memory/` (59 files): 13 files cite absent paths. Each was read against its own text. Historical or correctly archived, no change: `vm-v2-state.md` and `execution-ir-drawing.md` (`src/ir/` is archived, the note says so); `tests-and-defer-codegen.md`, `sema-literal-lowering-gotchas.md` (`tests/test-sema.cpp` removed in `b2c247c6`, the note says so); `stdlib-allocator-ownership.md` (the empty `stdlib/std/alloc/` was the cause of an old bug, the resolver now prefers regular files); `platform-imports.md`, `stdlib-allocator-ownership.md` (`stdlib/std/memory/` is a historical directory name, the facade is `stdlib/std/memory.zithm`); `source-extension-zithm.md` (`src/main.zithm` is the file the scaffold writes, not a code path).
- `memory/branch-protocol-draft.md` cites `docs/Zith-spec-full.md`, which is archived at `docs/archive/Zith-spec-full.old.md`. Confirmed present. The note says so.
- `memory/pipeline-control-flow-stages.md` cites `stdlib/soon/collections/hash_map`. The file is `hash_map_u64.zithm` in that directory; the note names the module, not the file. Not changed.
- `memory/simd-intrinsics-asm.md` cites `docs/machine-intrinsics.md` and `examples/arrays.zithm`, both absent. Not verified whether the note describes a current or a removed surface. Left for triage.
- `memory/execution-ir-drawing.md` and `archive/seq-vm-orientation.md` state that v1 was archived. Consistent.
- Probe: `examples/allocator-simple.zithm` (explicit `std/memory` allocation) runs and exits 42, which matches its own header comment. Supports `memory/stdlib-allocator-ownership.md`.
- `docs/specs/` (8 files), `docs/agents/` (5), `docs/concepts/` (2), `docs/deltas/` (2): no absent backticked path, and no status line that conflicts with the tree. Conclusions not judged.
- `examples/bootstrap-slices-fnptr.zithm` does not exist. Already recorded in `docs/plans/bootstrap-slices-fnptr.md` as corrected.

### Pass 2026-12-28, `scripts/agent-scheduler` (step 3)

- `manifest.example.md`, `manifest-debts-09.md`: state they are Zith-- manifests consumed by `scheduler.py`. `README.md` says `manifest.example.md` is copied to `.awt/manifest.md`. It is an example, not live state.
- `templates/task-*.md` (about 29 files): task instructions with `{AGENT}`, `{REPO}` placeholders. Cited absent paths (for example `src/support/int-literal.cpp`, `src/cinterop/abi/`, `docs/plans/release-stdlib.md`, `docs/plans/release-artifacts.md`, `docs/plans/platform-imports.md`, `stdlib/std/new.zithm`) are instruction targets from older queues. `archive/agent-scheduler/` already holds the old `board.md` and `manifest.md`. Not rewritten; treated as historical queue material.
- Probe for the debt in `templates/task-24-debt-narrowing-overflow.md`: `let big: i32 = 300; big as u8` passes `check` and exits 44 (300 mod 256) with no diagnostic. `docs/impl-status.md:276` records the same gap ("variable operands ... remain unchecked"). Consistent.
- `scripts/agent-scheduler/` status: the scheduler's own plan says "design closed, implementation in progress", which is not in this pass's scope to judge.

### Pass 2026-12-28, `memory/` triage of the two open notes

- `memory/simd-intrinsics-asm.md`: marked superseded at the top for the `unsafe asm` part (by ADR-0072), and the rest is still a design note. Two of its references are stale:
  - `examples/arrays.zithm` was renamed to `examples/structs-arrays-simple.zithm`. The `@sizeOf(Point) < 8` claim is still in that file, and `test-examples` runs it (expects exit 9, observed 9). Note's claim holds under the new name; the name is not updated.
  - `docs/machine-intrinsics.md` was a proposal ("Criar `docs/machine-intrinsics.md`") that was never created. `rg` finds no reference to `@fence`, `@pause` or `@byteSwap` in `docs/` outside research and memory. `@byteSwap(1)` passes `check` on the binary, so the builtin exists without the per-target matrix the note asks for. Recorded as an open conflict: the matrix is undelivered and no active doc states the builtin set.
- `memory/pipeline-control-flow-stages.md`: the note is dated (2026-12-13) and says the `hash_map` and `dyn_array` names were already replaced by `hash-map.zithm` and `dyn-array.zithm`. Historical and consistent. No change.

### Pass 2026-12-28, inventory coverage (step 5 check)

- Re-ran `rg --files -g '*.md' -g '!build/**' -g '!build-*/**'`: 395 Markdown files (the previous pass counted 392).
- Each inventoried path was searched in this report by full path, then by basename. 282 files are cited by one of the two. 113 are not cited at all, so they have no individual disposition here. They are listed by group below. This is a gap in the ledger, not a verdict on those files.
- Not yet dispositioned individually (113):
  - `docs/plans/` (36): includes `docs/plans/archive/*` (17 `.old.md` and step files, historical by path), `0.7.0/`, `stdlib/soon-*`, `packs/`, `callable-thread-blueprints.md`, `forward-dispatch.md`, `macro-type-aware-branches.md`.
  - `docs/research/` (33): the four `generics-traits-*` findings files not named here and 29 `local-issues/` dossiers. All 29 are linked from `open-contract-conflicts.md` or `local-issues/README.md`, so their index status is checked; their content is not re-audited here.
  - `scripts/agent-scheduler/templates/` (23): task templates, historical queue material as recorded above.
  - `docs/` (14): chapter files `02`, `03`, `04`, `08`, `11`, `12`, `13`, `14`, `17`, `21`, `docs/review-*-2026-*.md` (3), `docs/rra-spec.md`.
  - `docs/agents/` (3): `idea-flow.md`, `issue-tracker.md`, `triage-labels.md`. `docs/specs/` (1): `named-blocks-marker-spec.md`. `memory/` (3): `hir-lowering-call-targets.md`, `stdlib-experiment-corpus.md`, `test-stdlib-check-macros.md`.
  - The three `archive/agent-scheduler/*` and `archive/sequenta-modules.md` files are cited by basename in this report, so they are not in the 113. They are not individually dispositioned either: the archive is historical by its own path, with no per-file review.
- Local issue dossier linkage: all 43 files in `docs/research/local-issues/` (excluding the README and the register) are linked from `open-contract-conflicts.md` or `README.md`. The register has 42 `##` sections, so the register-to-dossier mapping is complete at the link level.
- Validators, run through the `build/` CTest tree: `docs-consistency`, `concepts-consistency`, `deltas-consistency` all Passed (3/3). `check-docs-consistency.py`, `check-deltas.py`, `check-concepts.py` exit 0. `git diff --check -- docs memory` exit 0.
- Status: the audit is not complete. Remaining work is the individual disposition of the 113 files above, the per-plan status classification of `docs/plans/`, and the ADR `accepted` probes listed in the handoff.

### Pass 2026-12-28, `docs/plans/` dispositions (first batch)

Status is taken from each file's own header. Paths are checked with `test -e`.

- `docs/plans/0.7.0/generic-hashmap-debt-09.md`: no status line. Uses `/home/diogo/Zith/` (retired checkout) and `stdlib/std/collections/hash_map.zithm`, which does not exist; the module is `stdlib/soon/collections/hash_map_u64.zithm`. The folder README calls it "current Zith-- planning", so the plan is not marked historical. Not edited (execution plan, path fix would rewrite its verification steps). Registered in `open-contract-conflicts.md` as "Stale Execution Plan Points At Retired Paths".
- `docs/plans/0.7.0/generic-traits.md`: no status line; paths consistent with `/home/diogo/Zith--`. Treated as planning under the folder README; not verified by evidence in this pass.
- `docs/plans/archive/0.7.0-zith/step-*.md` (10) and `docs/plans/archive/traits-interfaces-*.old.md` (6): historical by path (`archive/`). Several cite retired files (`src/comptime/instantiate.*`, `src/comptime/interpreter.*`, `src/sema/capabilities.*`, `tests/test-trait-requires.cpp`). Consistent with archival; no edit.
- `docs/plans/archive/codebase-quality-remediation-2026-10-07.old.md`: cites `src/ir/`, `src/interp/ir-vm.*`, `src/vm/typed-ir.hpp.orig`, all retired. Historical by path.
- `docs/plans/archive/{parse-input-cast,platform-imports,release-artifacts,release-stdlib}.old.md`: historical by path; no retired-path citations found.
- `docs/plans/callable-thread-blueprints.md`: "discussion draft" (2026-10-06). Non-normative by its own status line.
- `docs/plans/forward-dispatch.md`, `macro-type-aware-branches.md`, `packs/operations-and-iteration.md`, `stdlib/soon-environment.md`, `stdlib/soon-io.md`, `stdlib/soon-json.md`, `stdlib/soon-random.md`: `Status: drawing`. Non-normative.
- `docs/plans/idea-lifecycle-small-scope.md`: `Status: active`. No conflict found in this pass; its content is not re-audited.
- `docs/plans/stdlib/soon-memory-stack.md`: `Status: memory and collection implementation verified under proposed ADR-0075 and ADR-0076`. Consistent with ADR-0075 being proposed.
- `docs/plans/stdlib/dynarray-traits.md`: no status line; not re-audited in this pass.
- `docs/plans/agent-scheduler-sequenta.md`: `Status: design closed, implementation in progress`. Scheduler scope, not a language contract.

### Pass 2026-12-28, remaining non-plan files (second batch)

Dispositions below use each file's own header, and paths are checked with `test -e`. Lines with a line-range citation (for example `docs/Zith--.md:226-243`) were not verified by line in this pass.

- `docs/02..21` chapters (10 files: `02`, `03`, `04`, `08`, `11`, `12`, `13`, `14`, `17`, `21`): each points to `impl-status.md` for current status. Consistent with the authority map. Not re-audited line by line.
- `docs/agents/idea-flow.md`, `issue-tracker.md`, `triage-labels.md`: agent workflow guidance, outside the language contract. `issue-tracker` and `triage-labels` have no status line by design.
- `docs/rra-spec.md`: "future-design spec" in its own header. Not cited as contract by `Zith--.md`, `impl-status.md` or any ADR. Non-normative.
- `docs/specs/named-blocks-marker-spec.md`: header says it is a draft issue superseded by ADR-0064. Historical, with the superseding link.
- `docs/review-inconsistencies-2026-10-24.md`: dated review, scope names `docs/07-memory-model.md` and `docs/nra-spec.md`. The first exists. Historical review.
- `docs/review-docs-examples-2026-10-24.md`: dated review. Its section 3 "Pendências reais" lists missing examples as of 2026-10-24. Not re-checked, so the list is unverified as a current claim.
- `docs/review-website-inconsistencies-2026-11-02.md`: dated review, marked `corrigidas (revisão de 2026-11-24)`. Cites `docs/pages/zith--/...` and `docs/zith--/`, which belong to the `Zith-website` repository, not this one. Historical.
- `memory/hir-lowering-call-targets.md`, `memory/stdlib-experiment-corpus.md` (CTest `test-experiment-stdlib` exists in `CMakeLists.txt`), `memory/test-stdlib-check-macros.md`: no stale paths found in this pass.
- `memory/` note `release-stdlib.md` is cited by a scheduler template, but the file is gone (see below).
- `scripts/agent-scheduler/templates/task-*.md` (23): historical queue tasks. Their cited paths that no longer exist: `docs/plans/platform-imports.md`, `docs/plans/release-artifacts.md`, `docs/plans/release-stdlib.md`, `memory/release-stdlib.md`, `stdlib/std/new.zithm`. The other cited paths are glob or prefix references (`src/cache/*`, `src/formatter/*`) that exist. Historical, no edit.
- Local issue dossiers with `Status: needs-triage` (38 files, counted with `rg -l '^Status: needs-triage'`): status is open and each is linked from `open-contract-conflicts.md` or `README.md`. Some cited line ranges were not re-verified in this pass.
- `docs/research/generics-traits-*.md` (4 files not named earlier): audits with line-range citations. Not verified by line in this pass.

### Pass 2026-12-28, stale-reference sweep and remaining inventory (third batch)

- Ran a mechanical sweep over the 186 inventoried files that the report still does not name by path or basename. Each backticked repository path ending in a source or doc extension was tested with `test -e`. 14 references are missing. All of them sit in files whose status is historical by their own header or location:
  - `docs/plans/archive/0.7.0-zith/` (README: "preserved for history and design reference"; "Do not treat these step files as the current execution plan"): 5 missing test or source paths in steps 02, 06, 07, 08, 09.
  - `docs/plans/archive/traits-interfaces-step-02-requires-extends.old.md`: `tests/test-trait-requires.cpp`, missing. Archive.
  - `scripts/agent-scheduler/templates/task-*.md` (6 files, 7 references): queue tasks for past runs, referencing `docs/plans/platform-imports.md`, `release-artifacts.md`, `release-stdlib.md`, `memory/release-stdlib.md`, `stdlib/std/new.zithm`. Historical queue material.
  - `docs/research/local-issues/test-target-test-sema-is-documented-but-was-removed.md`: `tests/test-sema.cpp`, missing. This is the known removal already registered in `open-contract-conflicts.md`.
- Group counts for the 186 files still without an individual disposition (the `memory/` 20 are dispositioned in the fourth batch below): `docs/adr/` 56 (dispositioned by name in the ADR appendix, but not by file), `docs/research/` about 40, `docs/research/local-issues/` 31, `scripts/agent-scheduler/templates/` 28, `docs/plans/archive/` 21, `docs/plans/` 3 (`wasm-playground-vtables.md`, `codebase-quality-remediation.md`, `abi/` and `documentation-reconciliation/` directories), `docs/concepts/registry.md` 1, and the eight chapter files already covered above.
- Status: NOT complete. Individual dispositions for these groups remain. The sweep covered only the 186 files listed above, not the whole inventory. Among those 186, every missing path belongs to a historical file except the `test-sema` case, which is already in the register. The sweep does not prove anything about the files already dispositioned earlier in this report.

### Pass 2026-12-28, `memory/` notes without an individual disposition (fourth batch)

The 20 notes below were checked for a title, a path sweep (`test -e` on backticked repository paths), and staleness markers ("superseded", "historical", "archived", "do not"). No note cites a missing path.

- Process and tooling notes, no contract content: `agent-scheduler.md`, `agent7-formatter-build.md`, `build-c-compile.md`, `discord-mcp.md`, `docs-deltas.md`, `sanitizer-ci.md`, `stalin-debug.md`, `idea-lifecycle.md`, `writing-user-voice.md`. Consistent with their titles. Not a language contract.
- Implementation facts that agree with the current status: `cinterop-c-globals-not-imported.md` (VM v2 does not implement external globals; `impl-status.md:181` marks C header imports as Working with validated C), `cinterop-foreign-enum-broken.md`, `lexer-string-escapes-octal.md`, `parser-depth-limit.md`, `session-arena-lifetime.md`, `release-install-layout.md` (the platform matrix is archived, as the note says).
- Design notes that defer to their owners: `nra-design.md` says it is an operational pointer to the future Zith NRA contract, with `docs/nra-spec.md` as the full spec and `impl-status.md` as the status of `Zith--`. `nia-design.md` and `full-zith-capability-effect-contracts.md` are design criteria for full Zith. Not `Zith--` contract.
- Not verified against code in this pass: the claims inside the design and tooling notes.
- No conflict was added to the open register from `memory/`.

### Pass 2026-12-28, ADR appendix gap and ADR-0072 check (fifth batch)

- The appendix had 71 ADR rows; `docs/adr/` has 78 files. Seven were missing from the appendix: 0017, 0020, 0022, 0024, 0063, 0066, 0072. Their declared status: 0017 `accepted`, 0020 `accepted`, 0022 (no explicit `Status:` line; title "Stdlib I/O Format Split"), 0024 `accepted`, 0063 `accepted`, 0066 `accepted` (Linux x86-64 beta target), 0072 `accepted`.
- ADR-0020 (imported generic instantiation): not probed in this pass. The cited path is a feature the `impl-status.md` row for stdlib collections already reports as Working.
- ADR-0072 (generic operations and register sigil): `Status: accepted`, but the ADR and `docs/specs/generic-operations.md` say the surface is full Zith and "does not change Zith--". Probed: `let $r = 1;` fails `check` with `E0001 expected a binding name`, which matches the ADR text that `$` "is not recognized today". `@mov(7)` passes `check` and exits 44 (the unknown-`@` case in the register). Recorded as an open scope question in `open-contract-conflicts.md` ("Accepted ADR Declares A Sigil The Lexer Does Not Recognise").
- Status: NOT complete. The seven ADRs above still lack a full appendix row and a verdict for 0017, 0022, 0024, 0063 and 0066.

### Pass 2026-12-28, verdicts for the five ADRs missing from the appendix (sixth batch)

- ADR-0017 (ABI lifecycle, `accepted`): process ADR. The source is `docs/specs/abi-lifecycle.md`. Not a Zith-- behavior claim; not probed.
- ADR-0024 (WASM VM v2 execution ABI, `accepted`): about the playground artifact and the website, not the compiler's language contract. Not probed.
- ADR-0063 (WASM interactive input, `accepted`): needs a browser to probe. Not probed in this pass; the promise is in `docs/plans/wasm-playground-interactive-input.md`.
- ADR-0022 (stdlib I/O format split, "Accepted as scoped implementation; module split deferred"): the split is deferred by its own text. Checked: `stdlib/std/io/console.zithm` and `stdlib/std/io/format.zithm` both exist, so the scoped part (format separated from console) is at least present in the tree. Not verified beyond existence.
- ADR-0066 (module ABI and runtime type identity, `accepted`, "implemented and validated on the beta target"): `impl-status.md:13-14` records a recheck on 2026-12-05. Ran `ctest --test-dir build -R '^(test-cache|test-hir-lower-modern|test-zirl-sections)$'`: all three Passed (3/3) on the existing `build/` tree. This covers the implementation claim only for those suites. The ADR's "public stability" claim waits on the beta acceptance run, which this pass did not run.
- Conflict observed, not edited: `docs/deltas/generic-abi-type-identity.md` has uncommitted edits by another author that remove the "Open Decisions" section (D1-D6, which ADR-0066 says it finalises) and still label the track "Release blocker". The delta does not match ADR-0066's `accepted` status. The edit is preserved, not reverted. Recorded in the open register.
- Status: NOT complete. The appendix still needs rows for 0017, 0022, 0024, 0063, 0066.

### Pass 2026-12-28, numbered `docs/` chapters (seventh batch)

Each chapter below was read for its header and checked against the compiler where it makes a Zith-- claim. Status lines defer to `impl-status.md`, which is the rule the chapters follow.

- `docs/03-type-system.md`: Checked 2026-12-28. `var p: *i32 = null;` fails E3001 "cannot assign 'null' to a non-optional pointer; use '?*T'". `var p: ?*i32 = null;` runs. Consistent with the chapter's null rule.
- `docs/17-contexts.md`: Checked 2026-12-28. `context Ctx { x: i32 }` fails E2010 "context declarations are not supported in this version". Consistent with the chapter's "parse but bodies are dropped" status line, which is stricter than the compiler's current message; the chapter's wording is not wrong, but it does not say the declaration is rejected. Not registered as a conflict; noted.
- `docs/14-polymorphism.md`: Mixed-surface chapter. Its Zith-- paragraph (`dyn Trait` and `implement Owner as Trait`) matches `impl-status.md` row `dyn Trait` / `dyn Interface` (Working, methods). Checked: `implement Sq as Shape` plus `var d: dyn Shape = Sq { s: 3 }; return d.area();` runs with exit 9. Its Section 14.3 spellings (`&dyn Trait`, `lend dyn Trait`, `own dyn Trait`, `dyn []Drawable`) are full-Zith surface. Checked: `own dyn Shape` fails E2001 "unknown type 'own'"; `lend dyn Shape` parameter with a method call fails E3001 "field access on non-struct type having type '*dyn Shape'"; `var d: &dyn Shape` fails E0001 "expected a type". The chapter does not mark 14.3 as full-Zith, so a reader can take it as Zith--. Registered as an open conflict below.
- `docs/02-module-system.md`, `04-traits-interfaces.md`, `08-error-handling.md`, `11-comptime.md`, `12-assets.md`, `13-raw-unsafe.md`, `21-best-practices.md`: header defers to `impl-status.md` or declares full-Zith scope. Not probed in this pass; their claims are not re-audited here.
- `docs/rra-spec.md`: future-design draft, self-declared. Not a live contract.
- `docs/review-docs-examples-2026-10-24.md`, `docs/review-inconsistencies-2026-10-24.md`, `docs/review-website-inconsistencies-2026-11-02.md`: dated review logs of earlier documentation work. Historical; not a contract. The website review says it was corrected on 2026-11-24; the website repository is out of this workspace, so that correction is not verified here.
- Status: chapters 02, 04, 08, 11, 12, 13, 21 and the review logs are dispositioned by header only. Their behaviour claims are not verified.

### Pass 2026-12-28, `docs/plans/` dispositions (eighth batch)

Every top-level plan and plan subdirectory was listed with its status line. Two files had no citation anywhere in this report: `docs/plans/abi/explicit-alignment.md` (dispositioned below) and `docs/plans/cinterop-globals/.sequenta/state.json` (Sequenta tool state, not documentation; not a contract).

Dispositioned by evidence:

- `docs/plans/variadic-macros-and-defer.md` (`Status: implemented`): `impl-status.md:154` lists `defer expr;` and `defer { ... }` as Working. Probe `defer { x = x + 10; } return x;` with `x = 1` runs with exit 11, so the scope-guard claim holds. Variadic macros not probed here.
- `docs/plans/imported-generic-hashmap.md` (`Status: complete`): the plan's own validation target is `examples/hash-map.zithm`. Checked 2026-12-28: `./build/zithc --no-cache check examples/hash-map.zithm` passes and `run` exits 0. Consistent for the example. `tests/test-generic-hashmap.cpp` not rerun in this pass.
- `docs/plans/defer-drop.md` (`Status: superseded by ADR-0055`): superseded, not a live plan. ADR-0055 is covered in its own row.
- `docs/plans/stdlib/soon-string.md` (`Status: signed, conformed`): already recorded under ADR-0068 as a worktree-modified file. Not re-probed.
- `docs/plans/abi/explicit-alignment.md` (`Status: signed`): the subject is ADR-0047. Checked in the ADR table: `#[alignas(16)] struct A` with `return @alignOf(A)` runs with exit 16, matching `impl-status.md:103`. Consistent.
- `docs/plans/abi/execution-ir.md` (`Status: signed`): already recorded as a stale-path conflict (see "Execution IR ADR Points At Retired Source Layout" in the open register). Not re-probed.

Conflict observed, not edited: `docs/impl-status.md:157` lists "deferred named blocks" as **Spec only**, while ADR-0074 is `accepted` and `docs/Zith--.md` describes the deferred form as active. This is the ADR-0074 conflict already registered as "Block Break Form In ADR-0074 Is Rejected For Plain Named Blocks" and the earlier `'name: {` E0003 result. The two statements disagree and are both recorded there; no separate entry is added.

Dispositioned by status line only (behaviour not verified in this pass):

- Plans with `Status: drawing`, `proposed`, `planned, not started`, or `discussion draft` (`callable-thread-blueprints.md`, `forward-dispatch.md`, `macro-type-aware-branches.md`, `tiny-c-backend.md`, `wasm-playground-integration.md`, `stdlib/allocator-ownership.md`, `stdlib/dynarray-result-panic.md`, `stdlib/soon-environment.md`, `stdlib/soon-io.md`, `stdlib/soon-json.md`, `stdlib/soon-promotion.md`, `stdlib/soon-random.md`, `stdlib/soon-thread.md`, `packs/operations-and-iteration.md`, `abi/cpp-interop-drawing.md`, `zith-minusminus-beta-roadmap.md`): design material, not a live contract. Not a conflict by itself.
- Plans with `Status: active`, `signed`, `in progress`, or `implementation`: `idea-lifecycle-small-scope.md`, `agent-scheduler-sequenta.md`, `wasm-playground-interactive-input.md`, `wasm-playground-vtables.md`. Their implementation claims are not verified in this pass.
- Plans with no status line (`attributes-mvp.md`, `bootstrap-slices-fnptr.md`, `branch-protocol.md`, `docs-command.md`, `lazy-skills.md`, `monolith-splits.md`, `native-vm-state-dispatch.md`, `own-mra-snapshots.md`, `package-manager.md`, `stack-budget-verification.md`, `standalone-c-toolchain.md`, `test-command.md`, `zith-minusminus-introduction-draft.md`, `zith-minusminus-publicity.md`, `stdlib/dynarray-traits.md`): classified as no-status. Their claims are not verified. `branch-protocol.md` is already a registered conflict (forkcount normative after the ADR-0035 banner).
- Status: NOT complete for `docs/plans/`. Behaviour of the plans above is not verified; the `docs/plans/0.7.0/` and `docs/plans/archive/` subtrees, the `docs/plans/documentation-reconciliation/` and `zith-minusminus-beta-roadmap-reconciliation/` directories, and `local-issue-followups/` were not expanded here.

### Pass 2026-12-28, active and in-progress plans (ninth batch)

- `docs/plans/wasm-playground-interactive-input.md` (`Status: signed, implementation in progress`) and `docs/adr/0063-wasm-playground-interactive-input.md` (`accepted`, promises `ABI-WASM-INPUT-01..05`): the spec `docs/specs/wasm-playground-interactive-input.md` (`Status: accepted`) exists. Checked 2026-12-28: `./build/test-wasm-playground` (the built binary; not under `build/tests/`) passes 67 checks, 0 failed, including "playground forwards bytes to the VM input callback", "streams output before the VM reads input", "guest receives the submitted byte", and "cancellation has a distinct status". Those cover requirements 3 and 7 of the spec at the host level. Confirmed by source: `src/wasm/playground.cpp:22` imports `zith.host_read_byte`, and the reader is wired at `:415` and `:590`. `stdlib/std/io/console.zithm` `InputLine` has a dynamic `capacity`, which is consistent with requirement 2 (full line, no newline). Not verified: requirement 2's EOF-without-newline behaviour (no test found), requirement 5's execution ABI version 3 (no explicit constant found; `kStdlibPackAbi = 3` in `playground.cpp:147` is the stdlib pack ABI, not the execution ABI), and the browser-side terminal behaviour (requirement 6), which needs a browser. The plan's "in progress" status is therefore not contradicted by the tests, but the ADR's `accepted` status is ahead of what is verified. Owner should decide whether the plan is closed on the host-level tests or stays open for requirements 2, 5 and 6. Registered in the open register as "Interactive Input ADR Is Accepted Before Its Plan Closes".
- `docs/plans/wasm-playground-vtables.md` (`Status: implementation`): not probed in this pass. It targets `dyn` dispatch in the browser playground and a `&&` command chain, both of which need the browser or a WASM build; not verified here.
- `docs/plans/idea-lifecycle-small-scope.md` (`Status: active`): process documentation for idea files; "No compiler source changes in this plan". Not a language contract; no verification applicable.
- `docs/plans/agent-scheduler-sequenta.md` (`Status: design closed, implementation in progress`): scheduler tooling under `scripts/agent-scheduler/`. Not a language contract; not verified here.

### Pass 2026-12-28, `docs/plans/` without a status line (tenth batch)

Fifteen plans have no `Status:` line. Each was read for its header and any completion or obsolescence marker. Behaviour was checked only where a plan's claim matched a row in `impl-status.md` or a short probe.

- `docs/plans/attributes-mvp.md`: an MVP plan for `#[...]` with `discardable` and `volatile`. Checked 2026-12-28: `#[discardable]` on a function whose result is discarded runs; `#[volatile]` on a local runs (the program exits 2); an unknown `#[bogus]` produces `W2028` "unknown attribute" and still runs. Consistent with `impl-status.md` attribute rows. Its historical "MVP" framing is not a live contract.
- `docs/plans/test-command.md`: the `zithc test` plan. `impl-status.md:225` lists `zithc test <path>` as Working. Consistent by row; not reprobed in this pass (see the ADR-0045 line above, which notes the `tests/` directory requirement).
- `docs/plans/bootstrap-slices-fnptr.md`: header says `Status: implemented in Zith--`, bootstrap work complete, kept as a maintenance note. Not an active plan.
- `docs/plans/docs-command.md`: plan to make `zithc docs` generate API docs. Its checkpoint and verify steps are the plan's own tasks; no completion claim. Not verified in this pass.
- `docs/plans/lazy-skills.md`: a plan to create an external `lazy-skills` repository. Its scope excludes `AGENTS.md`, `CONTEXT.md`, `docs/adr`, and source files. It describes a different repository; the register already records "Lazy Skills Plan Describes A Different Repository".
- `docs/plans/monolith-splits.md`: a refactor log of completed file splits. Historical; the completed-splits list is not a language contract.
- `docs/plans/native-vm-state-dispatch.md`: describes the native computed-dispatch build and incremental opcode coverage; the C++ VM remains the Sandbox implementation. Not checked against the build in this pass.
- `docs/plans/own-mra-snapshots.md`: a design of `own`/MRA snapshot semantics. Its objective is design; the ownership rules it describes are Zith-- and `docs/Zith--.md` is the contract. Not verified against behaviour in this pass.
- `docs/plans/stack-budget-verification.md`: self-labelled `rascunho de discussão`, and says it does not change Zith or Zith-- contracts. Not a live contract.
- `docs/plans/standalone-c-toolchain.md`: an infrastructure plan for embedded LLD. The ADR it depends on, ADR-0007, is `proposed`. The wiring the ADR describes exists: `src/cc/driver.cpp:365` calls `lld::lldMain`, and `CMakeLists.txt:136` sets `ZITH_LLD_AVAILABLE OFF` by default. The plan's "active" framing is consistent with that. Not registered as a conflict: this is toolchain infrastructure, not a Zith-- language contract. Note only.
- `docs/plans/branch-protocol.md`: already a registered conflict (the `forkCount` sections are superseded by ADR-0035, but the plan still treats them as normative). No new entry.
- `docs/plans/package-manager.md` (`Estado: ... Implementação em curso`): the package-manager work is the subject of the ADR-0048 conflict already registered ("Accepted Local Package Consumption Is Not Reachable From Imports On Main"). No new entry.
- `docs/plans/zith-minusminus-introduction-draft.md` and `zith-minusminus-publicity.md`: Portuguese and English drafts of an introduction; they say they are not a release announcement. Not verified against the compiler; their claims are marketing text, not contracts.
- `docs/plans/stdlib/dynarray-traits.md`: a plan to move `DynArray<T>` operations to trait methods. Not verified in this pass; `impl-status.md` does not have a row for it.
- Status: NOT complete. Behaviour of `docs-command`, `native-vm-state-dispatch`, `own-mra-snapshots`, and `dynarray-traits` is still unverified.

### Pass 2026-12-28, accepted ADRs probed in the eleventh batch (0049, 0054, 0073)

- `docs/adr/0073-catch-observes-original-error-continuations.md` (`accepted`): the decision is written for the full-Zith error model (`Nil`, `Error`, `with`, `or` chains, `resume`). `docs/Zith--.md:1579` lists `fail`/`with`/`catch`/`throw` as outside Zith-- and the roadmap. Checked 2026-12-28: `catch { x = 2; }` fails E0001 "expected '}' after struct literal fields". Consistent with the Zith-- scope note. The ADR's own status is still `accepted`, which reads as Zith--; its scope is full-Zith. Registered as a scope conflict below.
- `docs/adr/0054-anonymous-states-in-zith-minusminus.md` (`accepted for the Zith-- iteration`): the decision requires state literals `state(params): R { body }`. Checked 2026-12-28: `var s = state(): i32 { return 6; };` fails E0001 "expected an expression". No parser or sema path matches anonymous state literals (`rg` on `src/frontend` and `src/sema` finds none). The named form `let S: state(): i32 = Machine;` runs (exit 0), so the value model works for named states only. `impl-status.md:74` lists `state` machine as Working, which does not mention the literal form. Registered as a conflict below.
- `docs/adr/0049-optional-dyn-niche-representation.md` (`accepted`): the decision is a layout claim (`?dyn Trait` has the same size as `dyn Trait`, null data pointer as the null state). Not probed: a layout check needs `@sizeOf` on `?dyn Trait`, and no example in the ADR can be run as written. Not verified in this pass.
- Status: 0049 still unverified; 0054 and 0073 have conflicts recorded.

### Pass 2026-12-28, `memory/` and `docs/agents/` dispositions (twelfth batch)

- `memory/hir-lowering-call-targets.md`: the symbols it names exist (`methodDeclFromTarget` in `src/sema/hir-lower-modern.cpp`, used from `src/sema/hir-lower-call.cpp`), and the regression `test_generic_trait_bound_pointer_field_dispatch_runtime` exists in `tests/test-codegen.cpp`. Consistent. Not run individually.
- `memory/stdlib-experiment-corpus.md`: `test-experiment-stdlib` is registered in CTest and passes (checked 2026-12-28). The note's claim about `zithc test` needing a project root with `[paths] test_dir` matches the command's observed behaviour (a directory argument, not a file). Consistent.
- `memory/test-stdlib-check-macros.md`: describes `checkEachOneOf` and the `dyn Formatable` rule for macro helpers. The helper is in `stdlib/std/test.zithm`; `test-zith-test-suite` passes (checked 2026-12-28). Consistent at the level of the note.
- `docs/agents/triage-labels.md`: label mapping for skills. Configuration, not a compiler contract. Not verified against the tracker.
- `docs/agents/issue-tracker.md`: describes `gh` usage for `origin` `Zith-Lang/Zith--`. Not verified: `gh` cannot reach `api.github.com` from this session (`error connecting to api.github.com`), so the tracker behaviour is unverified.
- `docs/agents/idea-flow.md`: not read in this batch; still undispositioned.
- Status: audit still NOT complete. Remaining undispositioned files include `docs/agents/idea-flow.md` and the groups listed above.

### Pass 2026-12-28, `docs/review-*` and `docs/rra-spec.md` (thirteenth batch)

- `docs/review-website-inconsistencies-2026-11-02.md`: items 3 (`E4007`) and 4 (syntax guide wording) are marked resolved in the review itself, with the fix in `Zith-website`. Checked 2026-12-28 against this compiler: `take(unique x)` with `x: lend i32` reports `E4007 invalid ownership annotation on a call argument`, as the review states. `E2007` is `NoMatchingFn` in `docs/impl-status.md`. Consistent. The website pages are outside this repository and were not checked.
- `docs/review-inconsistencies-2026-10-24.md`: all items under "Resolvido" are fixes already applied to `docs/Zith--.md` and `docs/impl-status.md`. No open items in the file. Status: historical review, consistent.
- `docs/review-docs-examples-2026-10-24.md`: section 3 "Pendências reais" lists missing examples (`const` fields, default parameters, and others). Checked 2026-12-28: `const x: i32 = 4;` runs in a function (exit 4). `docs/Zith--.md` does not mention `const` fields, default parameters, or `#[discardable]`/`#[volatile]` examples beyond attribute notes, so those gaps remain. Not registered as a conflict; a documentation-coverage gap, not a contract contradiction.
- `docs/specs/named-blocks-marker-spec.md`: header states it is a superseded issue draft (ADR-0064 and ADR-0074) and that the current marker is `@scoped`, not `@marker`. Historical record, consistent with its header. Its `@marker` spelling is not a live contract.
- `docs/agents/idea-flow.md`: describes the drawing-file workflow for ABI ideas (`Status: drawing`, `docs/plans/`) and points to `docs/specs/abi-lifecycle.md`. Process documentation, not a compiler contract. Not verified against tooling.
- `docs/rra-spec.md` and the chapter files (02, 04, 08, 11, 12, 13, 21): not dispositioned in this batch.
- Status: audit still NOT complete.

### Pass 2026-12-28, `docs/plans/docs-command.md` behaviour (fourteenth batch)

- Checked 2026-12-28 on a scratch project with `[build] entry = "src/main.zithm"` (the plan's `[project]` example is not the key; `[build] entry` is read by `src/cli/options.cpp`). `zithc docs` prints one Markdown document, marks the entry module, lists `pub` functions as public, and copies the `///` comment as the description.
- `--spec` includes private functions of the reachable module. Consistent with the plan's acceptance criterion.
- `--out=PATH` writes `API.md`. A second run without `--force` refuses with `refusing to overwrite existing file ... without --force` and exit 1. With `--force` it overwrites. A non-generated `notes.txt` in the directory survives `--force --index`. Consistent.
- `--index --out=DIR` writes `README.md` and `modules/`. Consistent.
- Error handling: a program with an unknown identifier and no `--error` exits 1 and writes no Markdown document to the terminal. With `--error` it writes the document with a `## Errors` section and still exits 1. Consistent with the plan's error policy.
- `test-docs` and `test-cli-commands` pass (2/2).
- Not verified: `fmt-check` on the implementation files, and the JSON phase (the plan marks it later).
- Plan staleness: the plan still has `/home/diogo/Zith` paths and "Sequenta" steps. Implementation is in `src/cli/cmd/tool.cpp`. Recorded as a documentation drift, not as a contract conflict.
- `docs/plans/native-vm-state-dispatch.md`, `own-mra-snapshots.md`, `stdlib/dynarray-traits.md`: not verified in this batch.
- Status: audit still NOT complete.

### Pass 2026-12-28, `docs/plans/stdlib/dynarray-traits.md` (fifteenth batch)

- Checked 2026-12-28 against the worktree (uncommitted edits in `stdlib/soon/collections/dyn-array.zithm`, `docs/20-standard-library.md` and `docs/impl-status.md` included):
- Step 2 (trait migration): `pub trait DynamicArray<T>` exists at `stdlib/soon/collections/dyn-array.zithm:30`, with `implement DynArray<T> as DynamicArray<T>` at line 46. The only remaining free function is `pub fn deinit<T: InPlace>` (line 276), which the plan keeps by design (step 5).
- Step 6: `rg` finds no `da.<operation>` calls in `tests/soon/collections/dyn-array.zithm`, `examples/dyn-array.zithm`, or the embedded fixture in `tests/test-codegen.cpp`.
- Focused corpus: `zithc test tests/soon/collections --filter 'collections::dyn-array::'` gives 10 passed, 0 failed.
- CTest `test-trait-conformance`, `test-codegen`, `test-soon-modules`, `test-experiment-stdlib`: all pass (4/4).
- `examples/dyn-array.zithm` runs, exit 0.
- Step 3 (docs): `docs/20-standard-library.md:284` documents the trait and `isEmpty`; `docs/impl-status.md:57` describes `DynamicArray<T>` and `deinit` as the only free function.
- Not verified: `git diff --check` and the scope of changed files (plan step 7). Several files named in the plan are in the uncommitted worktree, mixed with other authors' edits, so the diff scope was not isolated.
- Plan status: implementation and docs match the plan. The plan document itself has no completion marker; its status is recorded here as "done in worktree, not committed".
- Status: audit still NOT complete.

### Pass 2026-12-28, `own-mra-snapshots` and `native-vm-state-dispatch` (sixteenth batch)

- `docs/plans/own-mra-snapshots.md`: self-described design draft ("not an implementation contract"), for the future full-Zith model. Checked 2026-12-28: `var o: own i32 = &x;` in Zith-- fails with `E2001 unknown type 'own'`. This matches the draft's scope. The plan's `own` rename of `unique` is also not in Zith-- (`unique` is rejected with E2010 in Zith--). Consistent as a design note; not a Zith-- contract. Not registered as a conflict.
- `docs/plans/native-vm-state-dispatch.md`: describes `zithc-bootstrap`, `native-vm-dispatch.zithm`, and the trampoline. Checked 2026-12-28: `zithc-bootstrap` exists and is up to date in `build/`; `build/native-vm-dispatch/native-vm-dispatch.o` exists; `ctest -R test-native-vm-dispatch` passes (1/1). Consistent with the plan's build order. The plan's "current opcode coverage" table was not re-audited line by line.
- Status: audit still NOT complete.

### Pass 2026-12-28, chapters 02, 04, 08, 11, 12, 13, 21 (seventeenth batch)

- All seven chapters open with a status banner that points to `impl-status.md` and states the Zith-- versus full-Zith split. The chapters are therefore classified as "banner present, scope declared", and the banners were read, not just the header.
- `02-module-system.md`: states that `::` scope resolution is full-Zith. Checked 2026-12-28: `let` and `var` bindings pass `check` in Zith--. The `::x` example is the full-Zith form the banner names. Consistent.
- `08-error-handling.md`: banner says `?T` and `?` propagation are legacy Zith-- support and `Fallible` is full-Zith. Checked 2026-12-28: `fn f(): ?i32 { return null; }` and `var v: ?i32 = 3;` pass `check`. `impl-status.md:91` lists `?T` and `?` as Working. Consistent.
- `04-traits-interfaces.md`: banner separates `contract` (full Zith) from `interface`/`implement` (Zith--). Not probed beyond the banner; the `Trust`, `Unique`, `Share` capabilities are full-Zith sections by their own text. Not registered.
- `11-comptime.md`, `12-assets.md`, `13-raw-unsafe.md`, `21-best-practices.md`: banners declare current status (or full-Zith scope for 21 and the 13 direction note). Not probed here; the chapter bodies were not checked line by line.
- Status: chapters have banners, but bodies are only partly verified. Audit still NOT complete.

### Pass 2026-12-28, `docs/research/` files without a disposition (eighteenth batch)

Seventeen `docs/research/*.md` files were not cited by full path or basename. This batch dispositions eight of them. The four `generics-traits-*` files and `generics-traits-*` edits belong to another author and are uncommitted; they are listed but not re-audited here.

- `musl-llvm-link-failure.md`: CI investigation of run 38803716931 (2026-10-15 commit, research dated 2026-10-17). Its own text says the ABI cause is "não confirmada" and lists the missing experiment: rerun the same job with Zig 0.13.0 and LLVM 18, and capture `zig c++ -###`. Not checked against current CI. Open investigation, not a Zith-- contract. Not registered as a conflict; the status is "open, experiment not run".
- `int-literal-cross-language.md`: exploratory, says so. Checked 2026-12-28: `examples/int-literal-digit.zithm` runs (exit 0), and `digitValue` exists at `src/support/int-literal.hpp:39`. Consistent.
- `compiler-cross-language-survey.md`: exploratory codebase survey. Its file counts were not re-verified. Status: exploratory, not checked.
- `atomic-fork-merge-semantics.md`: research draft for a proposed fork/merge model. Full-Zith or future scope; not a Zith-- contract. Not probed.
- `nia-approaches.md`: research note on verification approaches. Not a contract. Not probed.
- `stdlib-design-inspiration.md`, `stdlib-references-go.md`, `stdlib-references-zig.md`: access-dated reference notes (2026-10-31). Reference material, not a contract. Not re-verified against upstream.
- `zith-test-system-comparison.md`: access-dated design comparison (2026-10-28). Design options, not a decision. Not probed.
- Status: audit still NOT complete. Nine research files remain undispositioned: the four `generics-traits-*` files and the `generics-traits-*` set named above, plus the atomic, nia, and test-system notes if not reviewed further.

### Pass 2026-12-28, `scripts/agent-scheduler/templates/` (nineteenth batch)

- Count corrected: the directory holds 29 task templates, not 23 as recorded in the earlier 113-file inventory. The earlier count was wrong.
- Role: `scripts/agent-scheduler/manifest.example.md` lists the templates as an example queue. The scheduler README describes the workflow. The templates are task instructions, so their references are checked as paths, not as contracts.
- Checked 2026-12-28: a path scan of backticked `docs/`, `src/`, `tests/`, `stdlib/`, `memory/`, `examples/` references. Eleven references do not resolve:
  - `docs/plans/platform-imports.md` (task-01, task-06, task-11): the plan was moved to `docs/plans/platform-imports.old.md`. Stale path.
  - `src/session/frontend-context.{hpp,cpp}` (task-01): exists as `frontend-context.hpp`/`.cpp` plus `frontend-context-internal.hpp`. Path resolves; brace form not a real path.
  - `src/cinterop/abi/` (task-05): no such directory; `src/cinterop/` holds `c-header.cpp` and `c-header.hpp`. Stale path.
  - `src/types/type-intern.{hpp,cpp}` (task-10): both files exist. Brace form only.
  - `docs/plans/release-artifacts.md` (task-15) and `docs/plans/release-stdlib.md` (task-16): moved to `.old.md`. Stale paths.
  - `memory/release-stdlib.md` (task-16): not present. Stale path.
  - `stdlib/std/new.zithm` (task-21): not present. `stdlib/std/` holds `io`, `memory.zithm`, `scope.zithm`, `test.zithm`. Stale path.
  - `src/support/int-literal.cpp` (task-24): not present; `int-literal.hpp` exists. Stale path.
- Decision: these templates are historical task instructions for a queue that already ran. They are not edited here, because the task is to reconcile documentation, not to rewrite task history. The stale references are recorded so a reader does not treat the templates as current paths. Owner may want the templates archived or the stale paths updated.
- Status: templates are classified "historical, stale paths recorded". The audit is still NOT complete for the remaining files.

### Pass 2026-12-28, `generics-traits-*` disposition (twentieth batch)

- Scope: the eight `docs/research/generics-traits-*.md` files not dispositioned in the 2026-12-27 pass, plus `generics-traits-beta-audit.md`.
- Working tree: these files carry uncommitted edits by another author (18 changed lines across nine files, line-number corrections only, for example `docs/Zith--.md:478-502` to `488-512`). Not reverted or rewritten. This pass reads content only.
- Read in this pass: the conclusions of `roadmap-gap-review`, `beta-contract-review`, `unimplemented-survey`, `owner-pattern-sweep`, `beta-audit` (findings table and known-limitation section), and the result sections of `additional-findings`, `independent-review`, `secondary-audit`.
- Mapping to the register:
  - Alias-qualified trait bounds, optional and slice blanket owners, expected-result inference: already in `open-contract-conflicts.md` (sections "Alias-Qualified Trait Bounds", "Optional And Slice Blanket Owners", "Expected-Result Generic Inference").
  - Constraints inferred from use: classified by the survey as intentional exclusion (`docs/plans/archive/traits-interfaces-step-05-constraints.old.md:28-36`). Not a contract conflict; no register entry.
  - `Result<void, E>` and `soon/result` status: conflict with current docs. Registered as "Is `soon/result` Part Of The Advertised Beta API" in `open-contract-conflicts.md`.
- Test-gap items (not contract conflicts, so not in the register): `test_method_only_visible_with_bound` checks only that compilation fails (`generics-traits-beta-audit.md` and `generics-traits-unimplemented-survey.md`); the generic-instantiation explosion test accepts success or `GenericExplosion` and does not check the 1024-instance limit (`tests/test-generics-mono.cpp:214`). These belong in a test backlog. No backlog file was edited in this pass; the gap is recorded here.
- Gap found: `open-contract-conflicts.md` header said thirty-three issues while holding 55 `##` sections. Header rewritten to count sections without an exact claim.
- Verification: `check-docs-consistency`, `check-deltas`, `check-concepts` and `git diff --check -- docs/research` pass.
- Status: `generics-traits-*` family dispositioned. Pending items for this family: the two test-gap items above need a backlog destination, and the owner decision on `soon/result`.

### Pass 2026-12-28, last four uncited `docs/research/` notes (twenty-first batch)

- `atomic-fork-merge-semantics.md`: research draft, status line says "not implemented in Zith" and "proposed static semantics". Future or full-Zith scope. Not a Zith-- contract. No register entry. No probe needed.
- `nia-approaches.md` (2026-11-29, in Portuguese): comparison of numerical-analysis and contract-proof approaches. Its own text says it is a future direction, "não uma garantia já implementada". Not a contract. No register entry.
- `compiler-cross-language-survey.md`: status line says "exploratory codebase survey, not an implementation proposal". It describes Zith-- seams illustratively. Its file and line counts are not re-verified in this pass. Classified exploratory; no register entry.
- `zith-test-system-comparison.md` (access date 2026-10-28): design comparison, not a decision. Defect found: six links to `../impl-status.md#L198` pointed at the chapter-link table, not the test runner. The `zithc test` row is at `impl-status.md:225`. Fixed to `#L225` in this pass (text only, no claim changed).
- Status: all four `docs/research/` notes are classified. Every `docs/plans/*.md` is already cited in this report.

### Pass 2026-12-28, chapter bodies 04, 11, 12, 13, 21 (twenty-second batch)

- Scope: the five chapters listed as "not audited line by line" in the 2026-12-28 pass.
- Classification: `04`, `13`, `21` are Zith-design or Zith-scoped chapters with banners that route Zith-- status to `impl-status.md` and state the Zith-- differences (`04`: `dyn contract` absent in full-Zith; `13`: `unsafe` not in Zith-- raw contract; `21`: explicit "Zith design examples, not Zith-- requirements"). Spot-checked: `04` line 156 and 192 (`Trust` does not waive `raw`) match `impl-status.md:77` (`E2030`). Consistent.
- `11-comptime.md`: banner says `comptime`, reflection and `const fn` are not implemented. Matches `impl-status.md:50` (Comptime "Reserved") and `:78` (`const fn` "Parse error"). Consistent.
- `12-assets.md`: conflict. Banner says the compiler "does not validate or embed external files". The compiler validates existence (E1006 on a missing `import assets/... as X`, check passes on an existing file, probed 2026-12-28). `docs/roadmap.md:36` says "Spec only". Registered as "Asset Imports Are Validated But The Chapter Says They Are Not" in `open-contract-conflicts.md`. The chapter's `[assets]` manifest, `const fn` and `fs.read` sections are not verified and remain Zith design examples.
- Open: the `04` and `13` bodies were spot-checked, not read line by line. Remaining risk is limited to their non-banner sections.
- Status: chapter 11 and 21 dispositioned; 04 and 13 spot-checked; 12 conflict registered.

### Pass 2026-12-28, ADR-0026 and ADR-0062 probes (twenty-third batch)

- ADR-0026 (`Status: accepted`, superseded in scope by ADR-0034, full-Zith NRA): probed `var y = 'x;` with `build/zithc check`, fails with E0001. Consistent with full-Zith scope. The status line still says "accepted" without a scope note; owner decision whether to add one.
- ADR-0062 (`accepted design, implementation pending`): probed `fn f<Ts...>(args: Ts)`, fails with E0001 "expected '>'". No `Ts...` pack syntax in `src/` or `tests/` (the only `Ts...` hit is C++ `template <class... Ts>` in `src/common/overloaded.hpp`). Consistent with "implementation pending".
- Remaining ADR gap from the pass list: 0046 variant `c/posix` not probed.

### Pass 2026-12-28, ADR-0046 `c/posix` variant (twenty-fourth batch)

- Closes the remaining ADR-0046 gap from the twenty-third pass.
- Host (Linux): `import c/posix;` and `from c/posix;` pass `check`.
- Cross targets: `--target x86_64-pc-windows-msvc` and `--target aarch64-apple-darwin` fail with E1006, the missing-platform-variant diagnostic that ADR-0028 asks for. Consistent with ADR-0046.
- Not probed: a Linux run of `c/posix` functions (`mmap`). Only resolution is checked.

### Pass 2026-12-28, chapter 13 body (twenty-fifth batch)

- Read in full: `docs/13-raw-unsafe.md` (99 lines). Probed against `build/zithc --no-cache`.
- 13.1 `raw` before a direct call: `return raw rd(3);` runs (exit 3). Without `raw`: E2030 "call to raw function 'rd' requires the 'raw' marker". Consistent.
- 13.1 `#[raw("reason")]` on a `raw fn`: accepted, program runs (exit 3). The explanatory note appears only in the E2030 diagnostic, which this probe did not trigger. Not separately verified.
- 13.2 `raw fn` with `raw opaque` parameter and return: `check`/`run` passes (exit 0). Consistent.
- 13.4 imported C function: `raw c_add(20, 22)` gives `W2031` "call crosses an external C boundary". Linking needs `--c-source-dir` for the `.c` file; without it the link fails at `ld` (a build-setup issue, not a language one). With `--c-source-dir`, exit 42, one W2031. Consistent.
- 13.4 `#[safe]` external alias: calling `checked_add(20, 22)` without the marker runs (exit 42) with zero W2031. Consistent with "needs neither the marker nor the warning".
- 13.5 cast parenthesization `(raw malloc(size)) as ?*T`: not probed.
- 13.3 `unsafe` absent from Zith-- contract: not probed, consistent with the banner and with ADR-0043.
- Status: chapter 13 body audited except the `(raw malloc(size)) as ?*T` example.

### Pass 2026-12-28, chapter 04 body (twenty-sixth batch)

- Read in full: `docs/04-traits-interfaces.md` (294 lines). Probed the spellings against `build/zithc --no-cache`.
- Zith-- forms that work: `implement i32 as Describe { fn describe(self): i32 { return 1; } }` with a `x.describe()` call (exit 7 with `+ 6`). `struct AppConfig: Unique { ... }` passes `run`.
- Full-Zith forms rejected with E2010 in Zith--: `extend i32 with Describe`, `extend Vec3 with Arithmetic`, `contract P { [x, y]: i32 }`, `trait X extends Y` (the `extends` line). The `requires` trait clause was not separately probed; it follows the same full-Zith block form and the chapter's `contract` it requires is also rejected.
- Conflict: the body mixes both surfaces without per-example labels. The banner says "full-Zith examples use the updated spellings" but does not say which block is which. Registered as "Chapter 04 Examples Use Full-Zith Spellings Without Marking Each One" in `open-contract-conflicts.md`.
- Not probed: section 4.4 capability table entries (`Failable`, `Invalid`, `Generator`, `Lent`), `#[override]`, and the `Trust` example body (it uses `raw` inside `trait`, which the Zith-- contract may or may not accept).

### Pass 2026-12-28, `docs/agents/issue-tracker.md` and `triage-labels.md` (twenty-seventh batch)

- Read in full: `issue-tracker.md` (45 lines), `triage-labels.md` (15 lines).
- Both are process configuration for agent skills, not compiler contracts. `AGENTS.md:315` and `:319` point to them correctly.
- Local checks: `origin` is `https://github.com/Zith-Lang/Zith--.git`, matching the `Zith-Lang/Zith--` the tracker doc names. The label strings (`needs-triage`, `needs-info`, `ready-for-agent`, `ready-for-human`, `wontfix`, `wayfinder:map`) do not appear in any non-agent document or in code, so they can only be confirmed against the live repository.
- Not verified: whether those labels exist on GitHub, and whether `gh issue`/`gh api` sub-issue and dependency endpoints work. `gh label list` fails with "error connecting to api.github.com" and `getent hosts api.github.com` returns nothing. This is a sandbox network limit, not a document conflict. The wayfinder section depends on a GitHub feature (native sub-issues and dependencies) that cannot be checked offline.
- Status: both files classified as process configuration; remote behaviour unverified, recorded here as a limit.

### Pass 2026-12-28, chapter 04 remaining items (twenty-eighth batch)

- `#[override]` (section 4.6): conflict. The compiler warns `W2028 unknown attribute 'override'` and passes `check`. The attribute is not defined in any Zith-- document or ADR. Registered as "Chapter 04 Trait Override Attribute Is Unknown To Zith--" in `open-contract-conflicts.md`.
- `Failable` and `Generator` as trait names: `trait Failable { fn check(self): bool; }` with `implement Cfg as Failable` passes `check`; the same shape for `Generator` passes. The capability names are not special here, so the compiler treats them as ordinary traits. The chapter's capability semantics (`try` evaluating `check()` once, `Invalid` gating) were not probed. `impl-status.md` has no row for these capability names.
- `Lent`, `Share` capability table entries: `Share` is covered by the `share` memory qualifier row (`impl-status.md:108`). `Lent` (`global: own`) was not probed.
- Still not probed: the `try x` capability semantics and the `requires` clause (rejected by the `contract` form it depends on).

### Pass 2026-12-28, chapter 04 `try`/`Invalid`/`requires` (twenty-ninth batch)

- `try f();`: `E2001 unknown identifier 'try'`. Not a Zith-- keyword; absent from `docs/Zith--.md`. The chapter's `try x` semantics (4.4) are full-Zith only, unmarked in the chapter.
- `trait ... requires Contract`: `E2010`. Same family as `contract`, already registered.
- `Failable`/`Invalid`: no status row in `impl-status.md`; no special meaning in Zith--. Registered as "Chapter 04 Failable And try Semantics Are Not In Zith--" in `open-contract-conflicts.md`.
- Chapter 04 status: body read in full; spelling and capability claims probed except `Lent` (`global: own`), which remains unprobed.

### Pass 2026-12-28, chapter 04 `Lent` and `global: own` (thirtieth batch)

- `global counter: own i32 = 0;`: `E2010 'global' is not supported; use const`. Matches `impl-status.md:80`.
- `implement Cfg as Lent {}`: `E2023 'Lent' is not a declared trait or interface`. `Lent` is not in `docs/Zith--.md` or `docs/impl-status.md`.
- Registered as "Chapter 04 Global Ownership And Lent Capability Are Not Zith--" in `open-contract-conflicts.md`.
- Chapter 04 status: every capability row and example in section 4.4 to 4.6 has now been probed or classified. Remaining unprobed text is limited to prose-only statements (for example `Generator`'s runtime semantics), which the chapter itself marks as open ("The exact declaration syntax ... remains open").

### Pass 2026-12-28, `docs/plans/0.7.0/` (thirty-first batch)

- `docs/plans/0.7.0/generic-traits.md`: planning document with a status-free header. All 16 cited source and test paths exist. Its Sequenta state (`docs/plans/0.7.0/generic-traits/sequenta/.sequenta/state.json`) records every task `done` (2026-12-21, verified by `ctest`). `impl-status.md:104` already states generic trait application conformance, substituted `Self`/trait arguments, the method-bound rule (equal or weaker, not stronger), and `E2027`. Consistent with the plan's section 3 requirement.
- Probes: `implement Cfg as Convert<i32>` with `applyConv<T: Convert<i32> >` runs (exit 3). The method returning `u8` is rejected with `E2022`. `fn name<T: Trait<A>>` with no space fails at the closing `>>`. Registered as "Closing Double Angle Bracket In Generic Bounds Is Not Specified" in `open-contract-conflicts.md`.
- `docs/plans/0.7.0/generic-traits.md` is a completed execution plan; it stays as history. Its section 3 (update the Zith-- spec and implementation guide) was checked against `impl-status.md`, not against `Zith--.md` or `Zith---implementation.md` line by line.
- `docs/plans/0.7.0/generic-hashmap-debt-09.md`: classified in the 2026-12-28 pass (retired path `/home/diogo/Zith/`).

### Pass 2026-12-28, `docs/plans/archive/traits-interfaces-*` (thirty-second batch)

- Six `traits-interfaces-*.old.md` files (steps 01 to 05 and the 0.7.0 readme) describe the full-Zith track (`interface`, `requires`, `extends`, `E2024` to `E2026`). They had no scope banner, and `memory/plan-debt-status.md` called them "prior trait/interface step notes" without saying which language they belong to.
- Action: added a one-paragraph archive banner under each title, pointing to `docs/plans/archive/0.7.0-zith/README.md` and `docs/impl-status.md`. Body text unchanged. This follows the policy already stated in `0.7.0-zith/README.md`.
- `memory/plan-debt-status.md:81` (fixed in batch 35): now says the six files are archived full-Zith steps, not `Zith--` status. `memory/` is project memory, so this was a one-line scope correction, not a contract change.
- Behaviour not checked: the archived step texts are historical. Their claims were not re-run against the compiler.

### Pass 2026-12-28, `docs/plans/0.7.0/generic-traits.md` section 3 (thirty-third batch)

- Section 3 is an execution step (sub-steps, failure checks, success criteria), not a behaviour claim. Checked its contract against `docs/Zith--.md` (lines 238 to 246, implementation paragraph on conformance) and `docs/impl-status.md:104` to `:105`.
- Agreement: the spec says the implementation substitutes trait arguments and `Self` before comparing method signatures; it may keep or weaken method-level bounds, and a stronger bound is not allowed. `view` and `lend` receivers stay valid through a generic call. Both documents match the plan.
- Tests named in the plan exist: `tests/test-trait-conformance.cpp` (`test_trait_method_equal_generic_bounds_conform`, `..._weaker_...`, `..._stronger_generic_bounds_fail`, `..._bound_substitutes_trait_argument`, borrowed and lend receiver cases) and `tests/test-generic-constraints.cpp`.
- Test run: `ctest --test-dir build -R 'trait-conformance|generic-constraints'` gives 2 of 2 passed. This is the existing build tree, not a rebuild from this worktree; the probes in this pass did not change code.
- Diagnostic code: the plan's failure check says "trait signature/conformance diagnostic". The test expects `E2022`. The spec lists `E2022` as the signature-mismatch code (`impl-status.md:245`), so the two agree. Not a conflict.
- Not verified: the Sequenta step checkboxes are not a behaviour claim and were not re-run. Step 7 (static checks) not run in this pass.

### Pass 2026-12-28, chapter 04 `Generator` capability (thirty-fourth batch)

- `docs/04-traits-interfaces.md:152` lists `Generator` as a capability for runtime-defined resumable protocols. `impl-status.md` has no row for it, and `yield` is reserved only (`impl-status.md:207`).
- Probe: a user trait named `Generator` with one `implement` checks and runs (exit 4). The name has no special compiler meaning; no code, stdlib or test uses it.
- Action: registered as "Chapter 04 Generator Capability Describes Runtime Protocols With No Zith-- Status" in `open-contract-conflicts.md`. No chapter edit; the owner chooses between removing it, marking it planned, or specifying it.

### Pass 2026-12-28, `dynarray-traits` step 7 and worktree diff check (thirty-sixth batch)

- `docs/plans/stdlib/dynarray-traits.md` section 3, sub-step 7 asks for `git diff --check` plus `git status --short` and the task diff. The plan's own commit is `251e4d3d` (`dyn array(std): sketchs and evolves`). The worktree has no clean isolation for that diff: `git status` lists edits by other authors, including `src/sema/sema-control.cpp` and `stdlib/soon/string.zithm`.
- `git diff --check` on the worktree reports one whitespace issue: `stdlib/soon/string.zithm:71` (trailing whitespace). That file belongs to the `soon-string` plan edits, not to this reconciliation. Not edited.
- Not verified: the task-only diff. Creating a clean branch or commit needs a writable `.git`, which this session does not have. Status: not verifiable in this environment.

### Pass 2026-12-28, local-issues index date (thirty-seventh batch)

- `docs/research/local-issues/README.md` said "Updated: 2026-12-27" while the register it indexes gained entries on 2026-12-28 (Closing Double Angle Bracket, Chapter 04 Generator). Date set to 2026-12-28. The register lists 63 sections; the index points to it, so the new entries are reachable.
- Blocker status unchanged for the second consecutive turn: `.git` read-only (`touch` fails), `api.github.com` unreachable (`gh api`). No commit, merge or GitHub label check possible.
