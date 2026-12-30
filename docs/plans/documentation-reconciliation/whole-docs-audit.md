# Whole-Repository Documentation Reconciliation

Objective: reconcile the repository's discoverable documentation in
`/home/diogo/Zith--` with the documented source-of-truth hierarchy, correct
contradictions that have an unambiguous authority, and keep unresolved
contract decisions in the existing open-conflict register.

Preconditions: work from `/home/diogo/Zith--` on the current `main` checkout.
The semantic OpenCodeRAG tools are not exposed in this session, so use
`python3 scripts/rag.py search` and `show` for repository lookup. Run commands
through `agent-run`. Preserve the pre-existing unstaged changes in
`docs/deltas/generic-abi-type-identity.md` and `stdlib/soon/string.zithm`.
Do not edit compiler behavior, tests, external repositories, or archived
records merely to make the audit appear complete.

Working files:

- `CONTEXT.md`
- `GLOSSARY.md`
- `README.md`
- `AGENTS.md`
- `CONTRIBUTING.md`
- `CHANGELOG.md`
- `docs/plans/documentation-reconciliation/whole-docs-audit.md`
- `docs/plans/documentation-reconciliation/sequenta/corpus-audit/module.sequenta`
- `docs/plans/documentation-reconciliation/sequenta/corpus-audit/context.sequenta`
- `docs/research/documentation-reconciliation-audit.md`
- `docs/research/local-issues/open-contract-conflicts.md`
- `docs/research/local-issues/README.md`
- Markdown files in `docs/`, `memory/`, `scripts/`, `tests/`, `examples/`,
  `benchmarks/`, and `archive/`, plus any other repository Markdown file
  returned by the inventory command.
- Documentation schemas and other prose-bearing artifacts under `docs/`,
  including `docs/lsp-ide-api.schema.json`.
- Any active documentation file that the audit proves is factually stale or
  contradictory. Do not include unrelated files.

## Execution

### 1. Inventory And Authority Map

Goal: establish a complete inventory of the repository's discoverable Markdown
documentation and `docs/` reference artifacts, then classify each area by
authority and purpose.

Sub-steps:

1. Run `agent-run -t 30 -c 50 -- rg --files -g '*.md' -g '!build/**' -g '!build-*/**'`
   from `/home/diogo/Zith--`. Retain the full output as the Markdown inventory.
2. Run `agent-run -t 30 -c 50 -- rg --files docs` and classify each non-Markdown
   file as a reference contract, schema, example, reproducer, generated input,
   or non-documentation asset.
3. Classify root governance and README files, canonical language specifications,
   implementation status and notes, feature specifications, ADRs, beta and
   compiler roadmaps, user-facing reference chapters, debt inventories,
   deltas, active plans, research, local issue dossiers, memory, scripts and
   test documentation, examples, benchmarks, and archives.
4. Read `AGENTS.md`, `CONTEXT.md`, `GLOSSARY.md`, `docs/agents/domain.md`,
   `memory/README.md`, and the relevant source-of-truth paragraphs before
   assigning authority.
5. Create `docs/research/documentation-reconciliation-audit.md` with the
   inventory boundaries, authority map, repository revision, dirty-worktree
   caveat, and a coverage ledger. Do not label uninspected files as reviewed.
6. Mark archive and historical files as non-normative only where their own
   status, path, and active references support that classification.

Commands:

```bash
cd /home/diogo/Zith--
agent-run -t 30 -c 50 -- rg --files -g '*.md' -g '!build/**' -g '!build-*/**'
agent-run -t 30 -c 50 -- rg --files docs
agent-run -t 30 -c 50 -- python3 scripts/rag.py search "documentation source of truth hierarchy" --kind docs --json
```

Expected output: a reproducible Markdown inventory and a classified inventory
of `docs/` reference artifacts, a source-of-truth map led by `docs/Zith--.md`
for Zith-- language semantics and `docs/impl-status.md` for compiler support,
and explicit classifications for full-Zith design, implementation notes,
planning, evidence, and history.

Failure checks:

- If `rg` exits nonzero, determine whether the glob or working directory is
  wrong, rerun from the repository root, and stop if inventory remains empty.
- If RAG returns no relevant results, run
  `agent-run -t 900 -c 50 -- python3 scripts/rag.py index` and repeat the
  query. Do not substitute memory-based authority claims.
- If two documents both claim authority over the same behavior, record the
  overlap as a finding. Do not choose an owner without an accepted decision.

Success criteria: the audit report names the revision and worktree caveat,
defines the inventory boundary, and classifies every inventoried file or
explicitly marks it not yet reviewed.

### 2. Reconcile The Core Zith-- Contract

Goal: account for every current `docs/impl-status.md` feature and diagnostic
claim against the canonical Zith-- contract, implementation notes, and
relevant accepted decisions.

Sub-steps:

1. Read all of `docs/impl-status.md`, `docs/Zith--.md`, and
   `docs/Zith---implementation.md`, using the heading inventory to read
   focused ranges without skipping a section.
2. Extract each implementation-status row and assign a stable audit row id.
   For each row, record its specification anchor, implementation-note anchor,
   relevant ADR or feature spec, and the exact test or source evidence already
   cited by the documents.
3. Compare accepted Zith-- ADRs and implemented feature specs against both
   normative files. Treat proposed, superseded, full-Zith-only, and
   implementation-pending decisions according to their stated scope.
4. Record each finding as one of: consistent, stale but unambiguous, open
   contract decision, evidence gap, or historical/non-normative.
5. Correct only stale statements whose governing source is explicit. For an
   ambiguous behavior or scope question, add or retain an owner decision in
   `docs/research/local-issues/open-contract-conflicts.md`.
6. Update `docs/spec-status-discrepancy-table.md` only if the evidence can be
   tied to the audited revision. Keep its 2026-11-24 baseline distinct from
   any newer audit.

Commands:

```bash
cd /home/diogo/Zith--
agent-run -t 30 -c 50 -- rg -n '^#{1,4} ' docs/Zith--.md docs/Zith---implementation.md docs/impl-status.md
agent-run -t 30 -c 50 -- python3 scripts/rag.py search "Zith-- implementation status canonical specification accepted ADR discrepancy" --kind docs --json
```

Expected output: one ledger disposition for every status row, with citations
to repository paths and anchors, and no claim that a documentation-only
comparison proves runtime behavior on a release candidate.

Failure checks:

- If a status row lacks a test or source reference, mark its implementation
  truth as unverified. Do not invent evidence or change its status.
- If an ADR conflicts with the canonical specification and no later decision
  resolves it, preserve both records and register the owner decision.
- If a finding depends on a dirty or unapproved revision, label it local
  evidence and do not call it beta acceptance evidence.

Success criteria: every status row has a disposition and source references;
every unresolved normative conflict has a matching open-register entry.

### 3. Reconcile Supporting Documentation

Goal: align every inventoried supporting document with the authority map while
preserving valid historical and design-only records.

Sub-steps:

1. Review every file in `docs/specs/` and `docs/adr/`. For each, record status,
   language scope, current owner document, and whether its decision is
   implemented, pending, proposed, superseded, or full-Zith-only.
2. Review every file in `docs/` outside `docs/adr/`, `docs/specs/`,
   `docs/plans/`, `docs/research/`, and `docs/deltas/`, including chapters,
   `docs/roadmap.md`, `docs/beta-module-list.md`, `docs/implementation-debt.md`,
   README-style indexes, schemas, and generated-API contracts. Record which
   claims duplicate status and which link to the authority instead.
3. Review active plan files in `docs/plans/`, the beta roadmap, local issue
   dossiers, research audits, and deltas. Mark completed work as historical
   only when the recorded evidence supports it. Keep draft proposals separate
   from accepted behavior.
4. Review each file under `memory/` using `memory/README.md`. Replace stale
   contract restatements with links to their owner documents while retaining
   unique implementation facts.
5. Review root Markdown, `scripts/`, `tests/`, `examples/`, `benchmarks/`, and
   repository-level `archive/` files. Classify templates and examples by their
   role, and check that active guidance does not copy stale contracts.
6. Check historical/archive documents for an explicit historical boundary
   and for active indexes that do not present them as current normative
   sources. Do not rewrite history.
7. Record every inspected file's disposition in
   `docs/research/documentation-reconciliation-audit.md`. Add only confirmed
   contradictions to the conflict register.

Commands:

```bash
cd /home/diogo/Zith--
agent-run -t 30 -c 50 -- rg --files docs memory
agent-run -t 30 -c 50 -- rg --files -g '*.md' -g '!build/**' -g '!build-*/**'
agent-run -t 30 -c 50 -- rg -n '^Status:|^Date:|^## (Status|Scope|Decision|Authority)' docs/adr docs/specs docs/plans docs/research memory
agent-run -t 30 -c 50 -- python3 scripts/rag.py search "stale documentation superseded status source of truth Zith--" --kind docs --json
```

Expected output: a per-file coverage ledger, a bounded set of actual
contradictions, and no duplicate open issue for an existing dossier.

Failure checks:

- If a file is generated, archived, or a proposal, classify it instead of
  silently treating it as current contract.
- If a document's status cannot be established from its contents and links,
  record that uncertainty; do not infer acceptance from age or filename.
- If a proposed cleanup would change a signed decision, stop and register the
  conflict rather than editing the ADR.

Success criteria: every inventoried supporting file has a recorded
disposition, including explicit historical/non-normative classifications.

### 4. Reconcile The Open-Conflict Register

Goal: make the existing conflict register a complete, non-duplicated index of
all unresolved language-contract and beta-scope decisions found by the audit.

Sub-steps:

1. Compare the ledger's open decisions with every dossier in
   `docs/research/local-issues/`.
2. Keep evidence-quality tasks and implemented-local-but-unpublished tasks
   out of the contract-conflict list unless they expose an unresolved
   normative decision.
3. For each open conflict, retain a question, evidence boundary, decision
   required, and source dossier. Do not prescribe implementation as the
   decision.
4. Remove a conflict from the open register only when an accepted decision or
   explicit owner disposition resolves it. Preserve its dossier as history.
5. Update `docs/research/local-issues/README.md` so its open, resolved, and
   evidence-only categories match the register and dossier statuses.
6. Check all cross-links between the audit report, register, README, and
   dossiers.

Commands:

```bash
cd /home/diogo/Zith--
agent-run -t 30 -c 50 -- python3 scripts/rag.py search "local issue needs-triage evidence-only resolved owner decision" --kind docs --json
agent-run -t 30 -c 50 -- python3 scripts/check-docs-consistency.py
```

Expected output: each unresolved normative decision appears once in the open
register and each register item resolves to one dossier.

Failure checks:

- If an issue asks only for a test or evidence, classify it as evidence work,
  not a contract conflict.
- If one dossier covers multiple independent decisions, split only with a
  stable cross-link and without losing prior evidence.
- If an owner decision is missing, leave the conflict open.

Success criteria: the register is complete against the audit ledger and
contains no resolved or evidence-only item presented as an unresolved
contract decision.

### 5. Verify Coverage And Documentation Gates

Goal: prove that the full declared inventory is accounted for and that
documentation validators pass without modifying user-owned files.

Sub-steps:

1. Re-run the Markdown inventory from Step 1 and compare it with the coverage
   ledger. Add any new file or explain its exclusion.
2. Run the documentation consistency checker, delta checker, concept checker,
   and CTest documentation consistency test through `agent-run`.
3. Run `git diff --check` for the task changes and inspect the full status.
   Do not fix pre-existing whitespace or modify either preserved user change.
4. Review the audit ledger for missing rows, unverified claims mislabeled as
   verified, and open conflicts without dossiers.
5. Update the Sequenta task to `done` only after the matching coverage and
   validation checks pass.

Commands:

```bash
cd /home/diogo/Zith--
agent-run -t 30 -c 50 -- python3 scripts/check-docs-consistency.py
agent-run -t 30 -c 50 -- python3 scripts/check-deltas.py
agent-run -t 30 -c 50 -- python3 scripts/check-concepts.py
agent-run -t 120 -c 50 -- ctest --test-dir build -R '^(docs-consistency|deltas-consistency|concepts-consistency)$' --output-on-failure
agent-run -t 30 -c 50 -- git diff --check
agent-run -t 30 -c 50 -- git status --short
```

Expected output: all applicable documentation checks exit `0`; the report
states any unavailable or unrun check and preserves the pre-existing worktree
changes.

Failure checks:

- If a checker fails on a task edit, fix only the task's documentation and
  rerun that checker.
- If a checker fails on a pre-existing user change, report it and leave it
  untouched.
- If the test selection attempts unrelated compiler targets or times out, run
  only the specific documentation checker and CTest case, then record the
  broader suite as unverified.

Success criteria: the final audit report accounts for every inventoried
document, the open register matches the unresolved normative findings, and all
applicable focused documentation checks pass.
