# Generic And OS-Specific Module Forms

Status: draft
Target: docs/Zith--.md#imports-platform-specific
Owner: Diogo
Related: docs/adr/0046-c-file-surface-and-deferred-safe-std-fs.md

## Problem

The platform-specific import rule selects a variant file during the frontend
with the active triple, so the chosen variant is already baked into the
resulting ZIRL artifact. The spec states the search order but never states the
two authoring forms as distinct artifacts: a generic module that is the same on
every target, and an OS-specific module that exists per target. Because the
spec only describes resolution order, a reader cannot tell which form is the
default, when a variant is justified, or what a generic module may not contain.
The `c` surface already relies on the distinction (`c/fs` is generic,
`c/posix` ships only as `c/posix.linux.zithm`), so the rule is in force without
a written contract.

## Change

### docs/Zith--.md#imports-platform-specific

- add: ### Formas genérica e específica do OS
- add: Um módulo existe numa de duas formas. Um módulo **genérico** é o mesmo em todos os targets: um único ficheiro `foo.zithm` cujo conteúdo não depende da ABI, do sistema de ficheiros nem de símbolos externos. Um módulo **específico do OS** existe como variantes `foo.<arch>.<os>.zithm`, `foo.<arch>.zithm` ou `foo.<os>.zithm`, cada uma com o seu próprio conteúdo por target. As duas formas são artefactos distintos e não são intermutáveis.
- add: O padrão é a forma genérica. Só existe variante quando o conteúdo não pode ser escrito uma vez para todos os targets, por exemplo quando chama funções POSIX, usa tipos de layout dependente do target ou liga a símbolos que existem apenas num OS. Um módulo genérico não pode depender da ABI nem de símbolos externos específicos de um target; se o fizer, deixa de ser genérico e passa a exigir variantes.
- add: O overload de plataforma mantém as variantes separadas: cada variante é um módulo independente, com as suas próprias declarações e os seus próprios símbolos. A resolução escolhe uma variante por target na importação, e o artefacto resultante fica ligado ao target dessa escolha. Uma variante não é uma sobreposição parcial do ficheiro genérico nem um delta de texto sobre ele.
- add: A forma genérica é a única que serve vários targets sem reconstrução. Um módulo com variantes só é portátil através do VM, que consome o HIR sem resolver símbolos externos, ou por uma reconstrução para o target de destino.

## Rationale

O contrato atual descreve a ordem de procura mas não nomeia as duas formas, o
que deixa a distinção implícita e verificável apenas pela leitura do resolver.
Nomear as formas fixa três coisas: que a genérica é o padrão, que uma variante
só se justifica quando o conteúdo diverge de facto, e que as variantes ficam
separadas em vez de se sobreporem ao genérico. É a distinção que a superfície
`c` já usa e que o resto da biblioteca vai precisar à medida que cresce.

## Open Owner Decisions

- O cabeçalho do ZIRL (`FileHeader`, `src/zirl/zirl-header.hpp`) não tem hoje
  campo de alvo. Registar o target da resolução exige um campo novo e um bump de
  `kContainerVersion`. Decisão do owner: adicionar agora ou manter a identidade
  do artefacto por target sem a gravar.
- `docs/Zith-spec.md` abre a dizer que Zith "is neither a superset of `Zith--`
  nor a roadmap for its evolution". A leitura de que Zith é fronteira de Zith--
  (mesmo lowering, `slice` como ponteiro em Zith--) contradiz esse cabeçalho.
  Decisão do owner: reconciliar o cabeçalho ou manter os contratos separados.
