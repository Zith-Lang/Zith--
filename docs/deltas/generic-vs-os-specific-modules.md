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

### docs/Zith--.md#imports-platform-specific — overload atrás de uma interface base

- add: A forma genérica é o **contrato**: define os traits de comportamento e o
  tipo de erro. Cada variante é a **implementação** por target. Quem importa vê
  sempre a interface base; a variante fica escondida atrás dela. É esta a razão
  para existirem variantes: a ABI difere por target (símbolos, layout, chamadas
  do sistema) e o overload por ficheiro esconde essa diferença sem a espalhar
  pelo código que chama.
- add: O ficheiro genérico declara os traits e o erro; a variante declara os
  símbolos externos e as implementações. O código que chama nunca nomeia a
  variante: importa o nome genérico e o resolver escolhe o ficheiro pelo target.

### Escolher entre enum e trait para o erro

A escolha segue a invariância, não o gosto:

- **Enum** quando os casos de falha são os **mesmos em qualquer OS** e só o
  mapeamento para o host muda. Exemplos no repo: `IoError` (`Ok`, `fWrite`,
  `fNoProgress`, `fInvalidCount`) e `EnvironmentErrorKind` (`InvalidName`,
  `AllocationFailure`, `ProgramNameUnavailable`, `Unsupported`).
- **Trait** quando cada OS tem o seu **próprio conjunto** de casos e a base só
  pode declarar o comportamento. O contrato já existe:
  `pub trait Error { fn code(self: view Self): u32; fn message(self: view Self): []char; }`
  (`stdlib/experiment/error.zithm`). Cada variante traz os seus códigos.
- **Detalhe específico do OS ao lado de um enum estável:** quando o enum é
  invariante mas o host devolve um código cru, esse código vai num **campo
  opcional**, nunca numa variante nova do enum. O `EnvironmentError` já o faz:
  `pub struct EnvironmentError { pub kind: EnvironmentErrorKind, pub hostCode: ?i64 }`.
  O campo `hostCode` é a ponte; se a parte específica do OS crescer para lá de um
  código, passa a ser um trait, não mais campos.

### As duas formas de variante (e quando usar cada uma)

- **Ficheiro-variante** (`foo.<os>.zithm`): para bindings puros cujo conteúdo
  diverge por OS. Exemplo: `c/posix.linux.zithm` (declara `open`/`read`/`write`/
  `mmap` e as constantes). É a forma preferida, porque o nome do import é único e
  a variante fica escondida atrás dele.
- **Ponte de runtime** (`zith_environment_runtime_*`, `src/runtime/environment-posix.c`):
  quando o detalhe do OS precisa de **estado de arranque do processo** que o
  código Zith não vê, como `argc`/`argv`. A variante Zith declara o `extern fn`
  e o runtime C preenche-o. Usar só quando o ficheiro-variante não chega.

## Rationale

O contrato atual descreve a ordem de procura mas não nomeia as duas formas, o
que deixa a distinção implícita e verificável apenas pela leitura do resolver.
Nomear as formas fixa três coisas: que a genérica é o padrão, que uma variante
só se justifica quando o conteúdo diverge de facto, e que as variantes ficam
separadas em vez de se sobreporem ao genérico. É a distinção que a superfície
`c` já usa e que o resto da biblioteca vai precisar à medida que cresce.

Nomear a divisão base/variante e a regra enum-vs-trait fixa também **onde vive o
erro**: o enum invariante (ou o trait) fica no ficheiro genérico, e a variante só
acrescenta o código cru do host. Sem isto, cada módulo com variantes inventa a
sua própria forma de erro, que é o problema que o `EnvironmentError.hostCode`
já resolveu uma vez.

## Exemplo de referência (a construir)

O exemplo canónico (base + variante) ainda **não existe** no repo: `c/posix` só
tem `posix.linux.zithm`, sem `posix.zithm` genérico com os traits partilhados. O
`soon/environment` é o exemplo mais completo que já existe — tem os três
elementos do padrão:

- superfície de comportamento: `get`, `programName`, `arguments`;
- variante: `src/runtime/environment-posix.c`;
- erro: `EnvironmentError` com `kind` invariante e `hostCode` opcional.

Quando houver um `c/posix` genérico com um trait de comportamento e uma variante
`.linux` que o implementa, essa passa a ser a referência a copiar.

## Open Owner Decisions

- O cabeçalho do ZIRL (`FileHeader`, `src/zirl/zirl-header.hpp`) não tem hoje
  campo de alvo. Registar o target da resolução exige um campo novo e um bump de
  `kContainerVersion`. Decisão do owner: adicionar agora ou manter a identidade
  do artefacto por target sem a gravar.
- `docs/Zith-spec.md` abre a dizer que Zith "is neither a superset of `Zith--`
  nor a roadmap for its evolution". A leitura de que Zith é fronteira de Zith--
  (mesmo lowering, `slice` como ponteiro em Zith--) contradiz esse cabeçalho.
  Decisão do owner: reconciliar o cabeçalho ou manter os contratos separados.
