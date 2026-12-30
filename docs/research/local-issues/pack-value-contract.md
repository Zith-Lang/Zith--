# Clarify Named Pack And Positional Conversion Contract

Status: needs-triage

Register entry: [open-contract-conflicts.md](open-contract-conflicts.md).

## Problem Statement

`docs/impl-status.md:96` records named pack types, compile-time positional
indexing, destructuring, and positional coercion to named pack types with
matching arity and member types. The canonical Zith-- specification and
ADR-0061 define value-level argument spread, but the inspected passages do not
establish the full contract for those pack type and conversion claims.

The Zith-only pack chapter provides examples for positional indexing and
destructuring, but `docs/Zith-spec.md:119-135` excludes that chapter from the
Zith-- contract. ADR-0061 governs argument-list expansion and is not a general
decision about pack conversion.

This is a documentation and contract-scope question. The audit did not retest
compiler behavior and does not establish an implementation defect. The
separate `also` limitation for pack spread remains tracked in
[`observing-pack-spread.md`](observing-pack-spread.md).

## Decision Required

Decide which pack-value behaviors in the implementation status are intended
parts of the Zith-- contract. If named packs and positional coercion are
retained, specify their member naming, positional access, destructuring, and
compatibility rules in the canonical contract. If they are not intended as
language guarantees, clarify the status and public documentation.

Do not change compiler behavior solely to resolve this documentation gap.

## Evidence

- `docs/impl-status.md:96` records named packs, positional indexing,
  destructuring, and positional coercion.
- `docs/Zith--.md:426-458` and ADR-0061 define value-level call-argument
  expansion. That decision does not define general pack conversion.
- `docs/Zith--.md:1398-1422` is a relevant binding passage; this audit has not
  established that it fully defines the status claims.
- `docs/06-mutability-bindings.md:73-117` describes positional pack indexing
  for Zith only and is not authority for Zith--.
- `docs/spec-status-discrepancy-table.md:102` is historical evidence, not a
  current runtime retest.
