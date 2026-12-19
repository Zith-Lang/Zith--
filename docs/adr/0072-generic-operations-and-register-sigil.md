# Generic Operations and the Register Sigil

Status: accepted

Zith gets a low-level instruction set that is written in Zith, not in target
assembly: `@`-prefixed generic operations (`@mov`, `@add`, `@cmp`, ...) whose
semantics the compiler owns and the backend lowers. The full contract is
[`docs/specs/generic-operations.md`](../specs/generic-operations.md). This ADR
records the decisions that are hard to reverse and the surface that this
supersedes.

## Context

Zith needs direct access to machine-level operations without handing the
programmer target assembly. The prior design reserved an
`unsafe asm { template, inputs, outputs, clobbers }` block for single CPU
instructions and kept every machine builtin `unsafe`
([`memory/simd-intrinsics-asm.md`](../../memory/simd-intrinsics-asm.md)). That
path ties the source to one architecture, does not map to WebAssembly, and
forces the compiler to model raw assembly in HIR, the cache, and ZIRL.

## Decision

The generic core of operations is built into the compiler. Target specifics are
declared as overloads in Zith files named with a `.ops` suffix, resolved through
the existing platform import mechanism. An overload declares its operand
effects, its machine effects (clobber, memory effect, `noreturn`), and its
emulation state, and the build rejects a target-specific operation whose target
does not match unless the operation is emulable.

`$` is reserved globally as the register sigil. `let $r` is an SSA value and
`var $r` is a reassignable place, and the backend allocates the physical
register in both cases. The sigil never pins a physical register.

Hand-written assembly leaves the language. The `unsafe asm` block is removed,
and the `[build] asm` dialect key with it.

This is a full-Zith surface. Zith-- keeps its current raw-call contract.

## Considered Options

The generic operations were nearly written with bare instruction names
(`mov $r, x`) instead of the `@` prefix. Bare names pollute the identifier
space, so the `@` prefix won: one grammar for every intrinsic and macro call,
with no new parsing rule.

The overloads were nearly TOML tables keyed by target triple. Reusing the
platform import mechanism keeps one target-dispatch path, reuses the
target-separated cache, and keeps the overloads in the language, so the TOML
form was dropped. TOML keeps only the build policy under `[target]`.

`unsafe asm` was nearly kept as a last-resort escape for instructions with no
generic equivalent. It carried no advantage once target overloads could declare
their machine effects, so it was removed.

`%` was the first candidate for the register sigil, matching the ownership
sigil. It was rejected because `%T` already means the owned form
([ADR-0056](0056-nra-erased-forms-and-spelling.md)) and a second meaning for one
sigil is the context-dependence that ADR-0056 removed. `$` is unclaimed and
already reserved for synthetic names no source can write.

## Consequences

- `memory/simd-intrinsics-asm.md` is superseded where it reserves `unsafe asm`
  for single CPU instructions and marks every machine builtin `unsafe`. The
  portable machine-builtin catalog it proposes survives as the second layer
  above the generic core, at `trust` and `hazard` levels.
- The lexer must reserve `$` as a sigil. It is not recognized today, so the
  change is additive.
- The `[build] asm` key is removed from `ZithProject.toml`, and `[target]` with
  `triple`, `extensions`, and `emulation` is added.
- The declared-global ghost-argument rule is unchanged and is restated in the
  spec, so the analysis contract and the machine-level surface stay aligned.
