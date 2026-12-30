# Generic ABI And Stable Runtime Type Identity

Status: dropped
Target: -
Owner: Diogo
Related: docs/adr/0066-module-abi-and-runtime-type-identity.md

> Dropped 2026-12-29 by owner decision. ADR-0066 is accepted and records the
> module-ABI and runtime opaque-tag identity decisions (D1-D6), and the
> canonical specification already carries them in `docs/Zith--.md#objetivo`,
> `#opaque-tagged` (including the durable registry and fingerprint), and
> `#abi-de-modulos`. This delta predates that ADR and its `docs/impl-status.md`
> "Release blocker" text and its "module ABI as future work" wording contradict
> the accepted decision, so it is not imported. The only remaining condition on
> a public stability claim is the beta acceptance gate on every supported
> target. Kept in `archive/` so the decision is not reopened without context.

## Problem

The current non-generic linkage name carries module and parameter context, but
generic instances currently use only the source name and concrete type
spellings. This permits collisions between methods on different generic
owners and between explicit trait implementations. Cache construction also
recovers generic arguments from emitted names instead of structured
instantiation metadata. Runtime opaque tags already use a project-local
registry that persists between sessions, but the initial sequential
assignment has not been proved independent of module compilation order, and
survival of disposable artifact cleanup has not been verified. The canonical
type identity also does not distinguish `component` from `struct`, so a
C-compatible component with the same fields in a different order can share one
identity while having a different layout. These gaps prevent a verified
stable-ABI and stable-runtime-identity claim for the public beta.

## Change

### docs/Zith--.md#objetivo

- change: Zith-- está em beta: a superfície atual está quase completa e o seu comportamento é considerado estável. O trabalho previsto concentra-se em extensões aditivas da linguagem e da standard library, sem expectativa de alterar o comportamento existente. -> Zith-- está em beta: a superfície atual está quase completa e o seu comportamento é considerado estável. A ABI dos módulos e a estabilidade dos runtime opaque tags ainda não são garantidas. A publicação da beta pública fica condicionada à verificação dos contratos de ABI e identidade runtime definidos nesta especificação. O trabalho previsto pode incluir as alterações de compilador necessárias para cumprir esses gates, sem implicar uma reescrita geral da arquitetura.
- add: ## ABI de módulos e identidade de tipos
- add: Zith e Zith-- usam a mesma regra lógica para identificar símbolos de funções. A ABI é específica do target e da sua versão. A estabilidade prometida aplica-se apenas a módulos produzidos para targets e versões de ABI compatíveis.
- add: Para funções não genéricas, a emissão preserva, tanto quanto possível, os nomes de ligação atuais. `extern fn`, aliases declarados com `= extern` e `main` mantêm as respetivas exceções de ligação.
- add: Um símbolo de uma função genérica inclui o módulo que define a declaração, o nome da função e o contexto de assinatura necessário para o distinguir. A identidade inclui os argumentos genéricos concretos através dos canonical type ids de 128 bits, nunca através dos runtime opaque tags `u32`. A representação distingue aridades e ordena primeiro os argumentos genéricos do owner e depois os argumentos da função.
- add: Num método de um owner genérico, a instanciação concreta do owner aparece uma só vez. Os parâmetros usam o padrão de tipos declarado pelo template, não os tipos expandidos da instanciação. O parâmetro implícito `self` e o tipo de retorno não fazem parte da identidade do símbolo.
- add: Num método de uma implementação explícita de trait, a identidade inclui o módulo que define o trait e o seu nome, além do owner e da função.
- add: O cache conserva a identidade da instanciação como metadados estruturados. A hidratação não extrai argumentos genéricos do nome do símbolo.
- add: As grafias `<>` e `@hi:lo` ficam provisórias para representar a instanciação e as duas words do canonical type id. A codificação textual final tem de ser validada em todos os targets da beta antes de a ABI ser declarada estável.
- add: A identidade canónica de um tipo distingue `component` de `struct`. Um `component` é C-compatível, por isso a ordem dos seus campos é layout e faz parte da identidade: os campos são hasheados por ordem de declaração. Um `struct` comum mantém a ordem canónica por tamanho e nome, independente da ordem de declaração. O `component` (futuro `pod`) tem de continuar a ser distinguível de um `struct` com o mesmo nome e os mesmos campos.
- add: Uma alteração incompatível a nomes públicos, convenções de chamada ou layouts públicos exige uma nova versão de ABI do módulo ou artefacto. A ABI não promete conservar cópias dos símbolos antigos.
- add: A estabilidade dos nomes de símbolos e da ABI não garante compatibilidade dos artefactos de cache entre versões do compilador.

### docs/Zith--.md#opaque-tagged

- change: O runtime opaque tag é um `u32` local ao projeto, atribuído pelo registry persistente a partir do canonical type id e preservado por imports e cache. -> O runtime opaque tag é um `u32` local ao projeto, associado a um canonical type id. Depois de atribuído, o tag desse canonical type id não muda enquanto o estado durável de identidades do projeto for preservado. A mesma identidade produz o mesmo tag em builds frias e quentes, independentemente da ordem de compilação. Adicionar ou remover módulos não renumera tags já atribuídos, incluindo quando um tipo é posteriormente reintroduzido. O estado de identidades não é descartado ao limpar os artefactos de cache. O formato e a localização desse estado são decisões de implementação separadas.

### docs/impl-status.md#functions--bindings

- add: | Generic ABI and runtime type identity | **Release blocker** | Current generic linkage names can collide because they omit owner/module context. Cache instantiation recovery still parses generated names. The project-local opaque-tag registry persists between sessions, but order-independent initial assignment and survival of disposable artifact cleanup are not verified. Do not claim a stable ABI or stable runtime opaque tags until the beta gate passes. |

## Open Decisions

These choices are recorded explicitly so implementation is not started while any
of them is implicit. The delta review fixes the direction; the module/artifact
ABI ADR (0066) records the final choices. D1-D4 are required by the beta
roadmap; D5 and D6 are owner decisions added during review.

- **D1 - Target-safe symbol text encoding.** Represent the identity of a generic
  instantiation without depending on source spellings and without using `u32`
  tags. Recommended: keep the readable `<module>.<Owner>.<fn>` name and express
  each concrete argument as the two 64-bit words of its canonical type id in
  hexadecimal, with an ASCII-safe separator. Human spellings stay in diagnostics
  and cache, never in the symbol. Validate on the single beta target, Linux
  x86-64. The identity is computed during HIR lowering, where the canonical id
  exists; the instantiation pass supplies structured `owner_args` and
  `method_args` separately, and a trait-implementation method includes the
  trait's defining module and name (ADR-0066 D1).
- **D2 - Durable registry storage and lifecycle.** Keep the `canonical-any`
  registry (ADR-0005) but explicitly outside the disposable artifact directory
  (`.zirl`), so clearing artifacts does not erase it. Initial assignment
  deterministic by sorting canonical ids `(hi, lo)` before the sequential
  assignment.
- **D3 - Determinism of the first assignment.** The initial tag assignment must
  not depend on module compilation order. With the D2 ordering, a clean registry
  assigns the same tags to the same canonical types regardless of the order in
  which modules are compiled.
- **D4 - Module/artifact ABI versioning.** Carry an ABI version in the
  module/artifact header; bump it on an incompatible change to public symbols,
  calling convention, or public layout; reject cross-version consumption with a
  diagnostic; do not retain old symbol copies. The version is a compiler ABI
  revision constant, distinct from the container format version and from the
  per-module `public_abi` hash. A mismatch rejects the artifact with a diagnostic
  and rebuilds; a hard error is reserved for the D5 trust boundary
  (ADR-0066 D4).
- **D5 - Fingerprint of the tag listing (owner).** A 64-bit FNV-1a fingerprint
  (the same primitive as `public_abi`) over the canonical id -> tag map, ordered
  by `(hi, lo)`, so it is independent of assignment order. Store it in the
  durable registry file (its identity) and in the artifact header (the build's
  snapshot identity). It is checked at trust boundaries: exchanging artifacts
  between builds/people (different fingerprint is a hard error, never silent
  reuse with swapped tags) and the beta determinism gate (two clean builds must
  produce the same fingerprint). Scope is only the mapping: the field shape is
  already inside the canonical id, so covering it again would be redundant.
- **D6 - `component`/`pod` field order (owner).** A `component` (the future
  `pod`) is C-compatible: its field order **is** layout and therefore identity,
  so it must not be reordered. The canonical hash must use declaration order for
  a `component` and the size-then-name canonical order only for an ordinary
  `struct`. The `component`/`pod` kind must also enter the hash so it cannot
  collide with a same-named `struct`. Today `types::canonicalTypeId` treats
  every `TypeKind::Struct` the same (canonical order) and `isComponent` never
  reaches `types::TypeIntern`, so two `component`s with the same fields in
  different orders currently share one canonical id while having different C
  layouts.

## Rationale

The symbol identity uses canonical type identities so it remains independent
of the allocation order of project-local runtime tags. The durable identity
state is a stability requirement, not a commitment to a separate lockfile or
to any particular file format. This keeps the design open until the delta is
reviewed and the implementation trade-offs are recorded. The beta roadmap
requires reproducible evidence before these properties can be used as a public
selling point.

The current ABI text spelling and the durable registry's physical location
remain implementation decisions. They must be resolved and validated for the
supported target matrix before the beta publication gate can pass.
