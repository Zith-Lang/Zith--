# Generic Owner Type Resolution Scope And Ambiguity

Status: review
Target: docs/Zith--.md#parâmetros-e-self
Owner: Diogo
Related: docs/research/local-issues/optional-slice-blanket-owners.md

### docs/Zith--.md#parâmetros-e-self

- add: O tipo `T` dentro de um owner de `implement` (`implement []T as Trait`, `implement ?T as Trait`) não é um parâmetro de tipo livre. É um nome de tipo resolvido no âmbito do módulo onde o `implement` aparece, pela mesma regra que qualquer outro nome de tipo nesse módulo: um tipo declarado nesse módulo, ou um nome importado e visível nesse módulo.
- add: A resolução não é global. Um `T` que exista em dois módulos carregados é resolvido pelo que está visível no módulo do `implement`; não há pesquisa implícita entre módulos. Quando um `T` importado está visível em mais do que um alias ou caminho no mesmo módulo, os dois candidatos são igualmente válidos e o compilador recusa a ambiguidade com um diagnóstico, em vez de escolher um deles. O mesmo critério de empate usado na seleção de sobrecargas e nos métodos de traits genéricos aplica-se aqui.
- add: Aplica-se à resolução nominal do nome, não a matching estrutural de tipos. `implement []u8 as Trait` continua a ser um owner concreto; `implement []T as Trait` só é válido quando `T` resolve para um único tipo nomeado visível no módulo.

## Rationale

The canonical section names `?T` and `[]T` as owner forms but only demonstrates
concrete owners (`?char`, `[]char`). The preserved probes
(`docs/research/reproducers/optional-slice-blanket/`) fail with
`E2001: unknown type 'T'` because the current compiler reads `T` as an owner
name and does not resolve it as a generic parameter. The owner decision
(2026-12-29) is that `T` is a module-scoped type name, not a free generic
parameter, and that two equally valid resolutions are an error rather than an
arbitrary pick. Recording the rule in the contract lets the compiler implement
it without inventing blanket-pattern semantics, and lets the slice helpers stay
concrete until a named owner type exists.
