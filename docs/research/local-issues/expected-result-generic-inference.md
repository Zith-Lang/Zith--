# Document Expected-Result Generic Inference

Status: needs-triage

Register entry: [open-contract-conflicts.md](open-contract-conflicts.md).

## Problem Statement

The implementation status describes generic inference from binding
annotations and declared returns, while the canonical specification and
implementation guide describe optional-coercion inference instead. The
approved contract has not yet resolved this discrepancy.

## Solution

Record a Step 2 decision about whether the observed expected-result behavior
belongs to the language contract. If it does, align the specification and
implementation guide with the supported contexts and propagation limits. Do
not change compiler behavior as part of this documentation task.

## User Stories

1. As a language user, I want the specification to describe inference from a
   binding annotation, so that I can understand when result-only generic
   parameters are determined by context.
2. As a language user, I want the specification to describe inference from a
   declared return type, so that function return contexts have a predictable
   contract.
3. As a language user, I want the documented precedence for weak unsuffixed
   literals to match the approved behavior, so that examples do not imply
   contradictory type choices.
4. As a language user, I want the limits on expected-result propagation
   stated explicitly, so that argument types are not mistaken for result
   context.
5. As a beta reviewer, I want status, specification, and implementation notes
   reconciled, so that the beta claims describe one approved behavior.

## Implementation Decisions

- Make the contract decision before editing normative documentation.
- If retained, document binding-annotation and declared-return contexts,
  weak unsuffixed literal precedence, and propagation limits.
- Keep generic-parameter inference from declared argument parameter types
  distinct from expected-result hints.
- Add tests only if the approved contract claims a context without coverage.
- Do not modify compiler behavior or broaden beta scope through `soon/`.

## Testing Decisions

- Test the documentation contract against current focused inference tests.
- Review the specification, implementation guide, and implementation-status
  entry together.
- Use existing binding-annotation and declared-return inference tests as prior
  art.
- Do not add a compiler target unless the approved decision exposes a coverage
  gap.

## Out Of Scope

- Changing inference behavior.
- Adding inference through call argument result contexts.
- Treating experimental `soon/` or `experiment/` modules as beta promises.

## Further Notes

This is a Step 2 documentation reconciliation, not a compiler implementation
request or beta blocker by itself. The observed call path passes expected
result hints from binding annotations and declared returns. The source draft
is in [`generics-traits-beta-queries.md`](../generics-traits-beta-queries.md).
