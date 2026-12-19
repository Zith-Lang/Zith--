# Generic Operations

Design record for the full-Zith generic operation surface, decided 2026-12-19.
The contract is [docs/specs/generic-operations.md](../docs/specs/generic-operations.md)
and [ADR-0072](../docs/adr/0072-generic-operations-and-register-sigil.md). This
note records the non-obvious facts and the decisions behind them. It does not
restate the spec.

## Ground Truth

- `$` is not recognized by the lexer today. It is not in `isOperator`,
  `isPunctuation`, or `isIdentifierStart` in `src/frontend/ast-lowerer.cpp`, and
  it falls through to the branch that advances `position` without emitting a
  token. Reserving `$` is additive and breaks nothing.
- `$` appears only in synthetic names that no source can write: `$anon` in
  `frontend-decl.cpp`, `__scope$N` and `$m` in `macro-expand.cpp`.
- No generic operation name (`mov`, `add`, `load`, `store`, `cmp`, `jmp`, `br`,
  `call`, `ret`) collides with the lexer keyword list. `and`, `or`, `not`, and
  `xor` are keywords, but the operations are `@`-prefixed, so there is no
  collision.
- `targetTriple` already exists in the CLI options (`--target`) and participates
  in `CacheKey::identity()`. Platform variants already resolve as
  `foo.<arch>.<os>.zithm` in `src/session/frontend-module-analysis.cpp`. The
  overload mechanism reuses both.

## Decisions Worth Remembering

- `%` was the first candidate for the register sigil and was rejected. `%T` is
  the owned form (ADR-0056), and a second meaning for one sigil reintroduces the
  context-dependence that ADR-0056 removed. `$` is unclaimed.
- `unsafe asm` is removed. Instructions that have a generic operation use it,
  and an instruction with no generic equivalent is a target overload that
  declares its machine effects. There is no inline assembly path and no input
  assembly dialect.
- Emulation is declared per operation, never per width. Composing two `n`-bit
  vectors into a `2n`-bit vector is wrong for shuffles across the split,
  reductions, saturation, and floating-point rounding.
- An overload that omits its clobber set is rejected. The compiler never assumes
  an empty clobber, because a missing clobber is a silent miscompile.
- The `[build] asm` key is removed from `ZithProject.toml`. A `[target]` section
  with `triple`, `extensions`, and `emulation` replaces it.
- Scope is full Zith only. Zith-- keeps its raw-call contract.

## Superseded

- `memory/simd-intrinsics-asm.md`, the section "Decisão 2026-09-14 - Machine
  intrinsics e `unsafe asm`". Its portable catalog (`@fence`, `@pause`,
  `@timeStamp`, `@byteSwap`) survives as the second layer above the generic
  core.

## Open

- The concrete schema syntax inside a `.ops` file is declared as a normal Zith
  declaration with a contract annotation, but the annotation spelling is not
  fixed here.
- The initial generic core is a starting set. New operations may be added, and
  the hardware catalog is expected to grow.
- A future `zasm`, an older Zith-flavored assembly, is a possible source of
  tests. It is not part of this design.
