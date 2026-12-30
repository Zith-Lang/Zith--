# Clarify Zith-- Function Overload Selection

Status: needs-triage

Register entry: [open-contract-conflicts.md](open-contract-conflicts.md).

## Problem Statement

Roadmap feature F-33 records function overloading as working and describes
selection by arity and parameter types. The canonical Zith-- specification
lists `E2007` for no matching overload and `E2008` for an ambiguous call, but
the inspected section does not define the complete candidate-selection rules.

`docs/05-functions.md:100-145` gives more detail, including duplicate
signatures, return types and memory qualifiers, conversion ranking, scope
shadowing, `extern fn`, and linkage names. However,
`docs/Zith-spec.md:119-135` explicitly says its chapters define Zith, not
Zith--. Those details therefore cannot be treated as Zith-- rules without an
explicit scope decision.

This is a documentation and contract-scope question. The audit did not retest
compiler behavior and does not establish an implementation defect.

## Decision Required

Decide whether the detailed overload rules in the Zith chapter also define
Zith-- behavior. If they do, add or link the accepted rules from the canonical
Zith-- contract. If they do not, state the intended Zith-- candidate-selection
rules independently. Do not infer contract authority from the Zith chapter or
change compiler behavior as part of this audit.
