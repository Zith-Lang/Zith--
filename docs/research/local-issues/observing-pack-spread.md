# Borrow Expanded Pack Members In `also` Pipeline Stages

Status: needs-triage

Register entry: [open-contract-conflicts.md](open-contract-conflicts.md).

## Problem Statement

The accepted observing-stage rule for pack spreading in `also` remains
incomplete. The audit has not shown that this behavior belongs to an approved
beta route, so implementation priority is unresolved.

## Solution

First decide whether the behavior is part of the approved beta surface. If it
is, implement and test read-only borrows for expanded members. Otherwise,
record it as post-beta without changing compiler behavior.

## User Stories

1. As a language user, I want each expanded member to be borrowed as a
   read-only view when the feature is supported, so that observing a pack
   does not consume its members.
2. As a language user, I want those borrows prevented from escaping or being
   mutated, so that the observing-stage contract preserves ownership.
3. As a language user, I want `|>` consumption behavior to remain distinct,
   so that adding an observing-stage rule does not silently change pipeline
   ownership.
4. As a compiler maintainer, I want evaluation to occur once, so that
   borrowing expanded members does not duplicate side effects.
5. As a beta reviewer, I want the scope decision tied to an approved beta
   route, so that a design note alone does not become a release blocker.

## Implementation Decisions

- Decide beta scope before implementation.
- If approved, borrow multiple expanded members through read-only `view`
  parameters.
- Define and preserve borrow non-escape and non-mutation behavior.
- Preserve `|>` consumption semantics and single evaluation.
- Keep this separate from Zith generic type packs, which are outside the
  Zith-- contract.

## Testing Decisions

- Test externally visible value, borrowing, and evaluation behavior.
- If in scope, cover multiple expanded members, rejected escape or mutation,
  preserved `|>` consumption, and single evaluation.
- Use the accepted pipeline-stage design record as prior art.
- Do not add implementation tests until beta scope is approved.

## Out Of Scope

- Zith generic type packs.
- Changing consuming pipeline behavior.
- Promoting this design to a beta commitment without an approved route.
- Any API or behavior from `stdlib/experiment`.

## Further Notes

The source draft marks this `ready-for-agent` only if it is included in the
approved language surface. Until that decision is recorded, this local spec
remains `needs-triage`. The source draft is in
[`generics-traits-beta-queries.md`](../generics-traits-beta-queries.md).
