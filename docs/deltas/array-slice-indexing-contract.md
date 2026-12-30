# Checked And Raw Array/Slice Indexing Contract

Status: review
Target: docs/Zith--.md#tipos
Owner: Diogo
Related: docs/research/local-issues/open-contract-conflicts.md

## Problem

`docs/impl-status.md` records that array and slice indexing returns `?T` with
bounds checks and that `raw` indexing skips bounds handling and returns `T`.
The canonical Zith-- specification has adjacent array, slice, variadic and
intrinsic examples that use `a[i]`, `raw a[i]` and `raw a[lo..hi]`, but no
section states the complete rule: the result type of a checked index, what a
checked out-of-bounds index produces, the result of a checked slice-range, how
a checked write behaves when the index is out of bounds, the boundary of `raw`,
or how pointer indexing differs. The behaviour is defined and tested in the
compiler (`tests/lang/tests/arrays_slices.zithm`,
`tests/test-trait-conformance.cpp:429-459`), so the gap is a contract gap, not
an implementation defect. The owner decided (2026-12-29) to record the full
rule in the canonical specification without changing compiler behaviour.

## Change

### docs/Zith--.md#tipos

- add: ### Indexação de arrays e slices
- add: Um array `[N]T` e um slice `[]T` suportam indexação `a[i]` e range `a[lo..hi]`. O índice e os bounds têm de ser inteiros (`E3001` "array index must be an integer" e "slice bounds must be integers"); num range, `lo` e `hi` têm de ter o mesmo tipo inteiro (`E3001` "slice bounds must have the same integer type").
- add: Indexação e range num array ou slice são checked por defeito, pelo que o resultado é um optional. `a[i]` devolve `?T` e `a[lo..hi]` devolve `?[]T`. Quando o índice ou os bounds são constantes e ficam fora do array, o compilador rejeita o programa (`E3001` "array index is out of bounds" e "slice bounds are outside the array or reversed"). Quando o valor só é conhecido em runtime, o compilador emite um bounds check; fora de `0 <= i < len` o resultado é `null`, sem panic. O optional resultante integra-se nas regras normais de `?T`: `if (a[i])` testa presença, `must a[i]` extrai o elemento e termina com `R10003` quando o índice está fora de bounds, e `?` propaga a ausência.
- add: Um slice não tem comprimento conhecido em compile-time, por isso a indexação e o range sobre um slice têm apenas o check de runtime; o compilador não rejeita um índice ou bound constante grande sobre um slice, mesmo que exceda o comprimento real.
- add: `raw` marca a indexação ou o range como unchecked. `raw a[i]` devolve `T` e `raw a[lo..hi]` devolve `[]T`, ambos sem bounds handling: o compilador não rejeita índices constantes fora de bounds nem emite o check de runtime. O resultado fora de bounds é comportamento não verificado — lê ou escreve storage fora do array ou slice — e `raw` é o mecanismo explícito que o permite.
- add: A indexação de um pointer `*T` devolve `T` diretamente, sem optional e sem bounds check. Indexar um pointer nullable `?*T` exige prova de não-nulo (por exemplo depois de `is null`); sem ela o compilador reporta `E3005`. `raw` dispensa essa prova. Um range sobre um pointer só é aceite em `raw p[lo..hi]`, que produz um `[]T` unchecked sobre o storage do pointer; o range checked sobre um pointer não é suportado (`E3001` "slice target must be an array or slice").
- add: A escrita por índice segue a regra checked: `a[i] = v` é bounds-checked e termina com o panic de runtime `R10001 Index out of bounds` quando o índice está fora de bounds; `raw a[i] = v` é unchecked. Escrever através de um array ou slice cuja raiz seja `let` ou `const` é rejeitado pela regra de imutabilidade de bindings, tal como qualquer outra escrita nessa raiz.
- add: Num array local, o exemplo seguinte ilustra as quatro formas em conjunto: `let checked: ?i32 = values[i];` (checked, `?i32`), `let unchecked: i32 = raw values[i];` (raw, `i32`), `let part: ?[]i32 = values[i..i + 1];` (range checked, `?[]i32`) e `let all: []i32 = raw values[0..3];` (range raw, `[]i32`); `values[i] = 7;` é a escrita checked e `raw values[i] = 8;` a escrita raw. A indexação de um pointer é a única que não devolve optional: em `fn peek(buffer: *u8, at: u64): u8 { return buffer[at]; }`, `buffer[at]` é `u8`.

## Rationale

The specification already shows checked and `raw` indexing in examples but
never states the contract as a rule, so a reader cannot tell the result type of
`a[i]`, what a failed checked index produces, or how far `raw` reaches. The
rule recorded here matches the compiler as probed on the beta target
(`zithc --include stdlib check` and `run`): a checked read is `?T` and yields
`null` out of bounds, a checked write is bounds-checked and panics with
`R10001` out of bounds, `raw` removes both the static rejection and the runtime
check, pointer indexing is unchecked `T`, and a nullable pointer needs a proof
that `raw` bypasses. Keeping the rule in the canonical section under `## Tipos`,
next to the slice/array intrinsics, gives the indexing behaviour one home
instead of leaving it implied by examples. No compiler behaviour changes; the
delta only writes the contract that `docs/impl-status.md` already records.

## Open Owner Decisions

- Placement. The rule is drafted as a new `### Indexação de arrays e slices`
  subsection under `## Tipos`, immediately before
  `### Intrinsics de slices, arrays, strings e layout`. The owner may prefer it
  folded into that intrinsics subsection or into `## Variadic Slices` instead.
- Out-of-bounds read versus write. The rule records the observed asymmetry: a
  checked read yields `null`, while a checked write (which has no result value)
  traps with `R10001`. If the intended contract is that both should trap, or
  that both should be total, that is a behaviour change and belongs in a
  separate ticket, not in this delta.
