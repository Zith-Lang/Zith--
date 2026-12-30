# Decide Module-Depth Visibility For Declarations

Status: needs-triage

Register entry: [open-contract-conflicts.md](open-contract-conflicts.md).

## Problem Statement

The canonical Zith-- specification says that field `mod(N)` and `mod(..)` use
the same meaning as the visibility modifiers used on declarations.
`docs/impl-status.md` claims that depth visibility works for declarations and
struct fields. The current parser handles bare top-level `mod`, while its
depth parser and sema checks apply to struct fields.

This is a contract and support-status decision. The mismatch does not establish
whether the language contract should be narrowed or whether the implementation
is incomplete. This audit did not run compiler behavior tests.

## Decision Required

Decide whether top-level declarations support `mod(N)` and `mod(..)` using the
same module-depth rule as struct fields.

If declaration depth is part of the contract, define its owner and depth
semantics in `docs/Zith--.md`, align implementation status with verified
support, and record the implementation boundary in the guide and memory.
If depth modifiers apply only to fields, clarify that boundary in the spec,
status, implementation guide, and memory.

Do not change compiler behavior solely to resolve this documentation decision.

## Evidence

- `docs/Zith--.md:1164-1177` says field depth visibility has the same meaning as
  `mod`/`mod(N)`/`mod(..)` used on declarations.
- `docs/impl-status.md:180` says module-depth visibility applies to
  declarations and struct fields.
- `docs/Zith---implementation.md:49-52` describes parsing depth modifiers for
  fields. Its `fieldVisible` note at line 268 says that field visibility
  follows the declaration depth rule.
- `src/frontend/ast-lowerer.cpp:610-615` consumes only bare top-level `mod`.
  `src/frontend/frontend-decl.cpp:960-1009` parses and stores field depth.
  `src/sema/sema-index.cpp:482-511` applies the field metadata.
- `tests/test-frontend.cpp:1548-1558` checks bare top-level `mod`.
  `tests/test-frontend.cpp:1918-1946` checks `mod(N)` and `mod(..)` on fields.
  This audit did not run those tests or test declaration-depth behavior.
