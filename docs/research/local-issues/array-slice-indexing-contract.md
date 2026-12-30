# Clarify Checked Array And Slice Indexing

Status: needs-triage

Register entry: [open-contract-conflicts.md](open-contract-conflicts.md).

## Problem Statement

`docs/impl-status.md` records that array and slice indexing returns `?T` with
bounds checks, while `raw` indexing skips bounds handling and returns `T`.
The canonical Zith-- specification contains adjacent array, slice, and raw
examples, but the inspected sections do not define the complete checked and
unchecked indexing contract. Zith-only chapters describe checked indexing,
but `docs/Zith-spec.md` explicitly excludes those chapters from the Zith--
contract.

This is a documentation and contract-scope question. The audit did not retest
compiler behavior and does not establish an implementation defect.

## Decision Required

Decide whether the checked and `raw` indexing behavior recorded in status is
part of the approved Zith-- contract. If retained, define the result type and
bounds behavior for array and slice indexing, the corresponding slice-range
behavior, and the boundary of `raw`. If it is not intended as a language
guarantee, clarify the status and public documentation before treating it as
one.

Do not change compiler behavior solely to resolve this documentation gap.

## Evidence

- `docs/impl-status.md:96,127` records optional results and checked versus
  `raw` indexing.
- `docs/Zith--.md:381-435,713-777,992-1018,1114-1145` covers arrays, slices,
  iteration, and variadic slices, but the inspected passages do not provide
  the full indexing rule.
- `docs/Zith---implementation.md:605-643,794-846` covers adjacent array,
  slice, and iteration behavior without defining the full indexing contract.
- `docs/05-functions.md:5-31` and `docs/09-control-flow.md:160-181` describe
  checked indexing for Zith only. `docs/Zith-spec.md:119-135` states that
  these chapters do not define Zith--.
- `tests/lang/tests/arrays_slices.zithm:1-26` contains positive raw-index and
  view examples. This audit did not run it or establish bounds-failure
  coverage.
- `docs/spec-status-discrepancy-table.md:102` is a historical baseline, not
  current runtime evidence.
