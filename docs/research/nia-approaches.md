# Abordagens de Verificação Comparáveis ao NIA

**Data de consulta:** 2026-11-29

Esta nota compara abordagens de análise numérica e prova de contratos com o
NIA proposto. O NIA em [nia-spec.md](../nia-spec.md) é uma especificação de
futuro, não uma garantia já implementada.

## Síntese

O NIA aproxima-se da análise abstrata/dataflow: procura inferir factos
numéricos úteis sem exigir uma prova escrita para cada expressão. Dafny e
SPARK dão garantias mais dirigidas a propriedades expressas em contratos, mas
exigem invariantes e especificações quando a automação não chega. Liquid
Haskell mantém a especificação junto aos tipos e restringe a lógica para
aproveitar SMT. Tipos dependentes, aqui representados por Lean, permitem
enunciar propriedades mais gerais, à custa de construir provas e gerir
explicitamente a base de confiança. Em todos os casos, “não provado” não
significa “falso”: deve impedir a otimização ou gerar uma obrigação explícita,
nunca ser tratado como prova.

## Análise abstrata e dataflow

Na interpretação abstrata, a análise calcula uma aproximação da semântica do
programa num domínio abstrato; o modelo formaliza propriedades como fixpoints
de equações associadas ao programa. A análise abstrata pode ser conservadora,
mas incompleta: uma aproximação pode perder precisão, pelo que não provar um
limite não demonstra que ele seja falso. O §9 introduz métodos de aproximação
finita de fixpoints quando as sequências de Kleene são infinitas. [Cousot &
Cousot, “Abstract Interpretation: A Unified Lattice Model for Static Analysis
of Programs by Construction or Approximation of Fixpoints” (1977), §§1, 6–9]
(https://www.di.ens.fr/~cousot/COUSOTpapers/POPL77.shtml)

O NIA segue esta opção com valores exatos, intervalos e relações afins, além
de propagar factos entre pontos de controlo. O draft prevê que ciclos atinjam
um fixpoint ou parem ao exceder orçamento, e declara que `NIA_BUDGET` e
`NIA_DEPTH` são limites de segurança, não provas adicionais. Os cabeçalhos de
função podem expor pré-condições e pós-condições numéricas, aplicadas nos
pontos de chamada. A inferência de factos locais pode reduzir anotações
repetitivas, mas a garantia fica limitada à expressividade e precisão dos
domínios implementados; o draft não promete propriedade de memória, validade
geral de ponteiros ou ausência de todos os erros. [“NIA Spec - Numeric
Interval Analysis (Draft)”, §§1, 3, 4.2–4.3 e 5](../nia-spec.md)

**Trade-off:** menor carga de prova manual e boa integração com remoção de
checks quando os limites são inferíveis; maior risco de “desconhecido” em
relações que o domínio não representa, e custo de convergência nos joins e
ciclos. O draft reconhece que o pior caso depende do CFG, dos joins, dos
factos e dos fixpoints, sem garantir uma melhoria assintótica. [“NIA Spec -
Numeric Interval Analysis (Draft)”, §§4.2–4.3](../nia-spec.md)

## Contratos com SMT: Dafny e SPARK

Em Dafny, `requires` limita as entradas para as quais se verifica uma função
ou método e `ensures` especifica o resultado prometido; o corpo tem de
estabelecer o pós-contrato sob o pré-contrato, e os chamadores têm de cumprir
o pré-contrato. Para ciclos, a prova usa invariantes: Dafny verifica a
inicialização e a preservação, mas propriedades não triviais normalmente têm
de ser fornecidas pelo programador. `decreases` prova terminação;
`decreases *` permite declarar ciclos e métodos compilados potencialmente
não terminantes e omitir essa prova. [Dafny Reference, §§7.1.1–7.1.3
(specifications and termination) e 8.15 (loop statements)](https://dafny.org/dafny/DafnyRef/DafnyRef.html)

SPARK/GNATprove verifica checks de execução e pode provar contratos
funcionais. Invariantes de ciclo precisam de ser iniciados e preservados;
for-loops simples com até 20 iterações podem ser desenrolados sem invariante.
A prova de terminação tem âmbito específico: funções regulares são
verificadas por omissão, mas procedimentos e entradas só o são quando
solicitado por contrato. GNATprove distingue código ou especificação
incorretos de propriedades não prováveis e limitações do provador. [SPARK
User’s Guide 28.0w, “Loop Invariants”, “Subprogram Termination”,
“GNATprove Limitations” e “Functional Contracts”](https://docs.adacore.com/live/wave/spark2014/html/spark2014_ug/en/)

**Trade-off:** contratos documentam e verificam garantias entre funções que
uma análise numérica geral poderia não inferir, mas aumentam a anotação em
fronteiras e ciclos. A garantia é a obrigação efetivamente provada, não uma
promessa sobre código fora do subconjunto SPARK ou sobre propriedades que
não foram especificadas. [Dafny Reference, §§7.1 e 8.15](https://dafny.org/dafny/DafnyRef/DafnyRef.html);
[SPARK User’s Guide 28.0w, “Functional Contracts” e “GNATprove
Limitations”](https://docs.adacore.com/live/wave/spark2014/html/spark2014_ug/en/)

## Tipos de refinamento: Liquid Haskell

Liquid Haskell acrescenta predicados a tipos e assinaturas de função para
representar domínios de entrada, pré-condições e pós-condições. O verificador
gera condições de verificação para o solver SMT. O tutorial mostra inferência
de refinamentos em funções recursivas, mas também apresenta especificações
explícitas de tipos e contratos. [Liquid Haskell Tutorial, §§2 “Logic & SMT”,
2.3 “Verification Conditions”, 3.4–3.6 e 4.3
“Inference”](https://ucsd-progsys.github.io/liquidhaskell-tutorial/)

A gramática dos refinamentos e as limitações documentadas delimitam o que o
solver pode verificar diretamente. A terminação usa métricas estruturais,
numéricas ou lexicográficas. Marcar uma função como `lazy` desativa a
verificação e assume que ela termina; se essa suposição for falsa, os checks
estáticos podem tornar-se insoundos. [Liquid Haskell, “Formal Grammar of
Refinement Predicates”, “Limitations” e “Termination Metrics”, incluindo
“Disabling Termination Checking”](https://ucsd-progsys.github.io/liquidhaskell/specifications/)

**Trade-off:** mais expressivo do que intervalos simples, mantendo verificação
automática para uma classe disciplinada de refinamentos; as anotações passam a
fazer parte da API de tipos, e propriedades fora da lógica/heurísticas do
solver podem exigir reformulação ou prova auxiliar.

## Tipos dependentes: Lean

Lean é baseado em teoria dos tipos dependentes: uma prova é um termo que o
kernel verifica. Táticas e elaboradores ajudam a construir esse termo, mas não
substituem a verificação do kernel. Definições recursivas são elaboradas em
recursores primitivos; recursão bem fundada permite medidas mais gerais, e
definições parciais podem omitir a prova de terminação, ficando opacas à
lógica. [Lean Reference, §§2.3 “The Kernel” e 7.6 “Recursive
Definitions”](https://lean-lang.org/doc/reference/latest/Elaboration-and-Compilation/)

Esta expressividade não torna automaticamente verdadeira a especificação:
o programador ainda escolhe a proposição e precisa de produzir uma prova
aceitável. A garantia também depende dos axiomas usados; Lean regista essas
dependências, mas não demonstra a consistência de axiomas novos. [Lean
Reference, “Axioms” e “External
Kernels”](https://lean-lang.org/doc/reference/latest/Axioms)

**Trade-off:** permite garantias matemáticas muito mais gerais que as de um
domínio de intervalos, mas tende a deslocar esforço de anotações concisas para
termos de prova, lemas e manutenção da base axiomática. É uma opção para
propriedades que justificam prova explícita, não um substituto barato para
inferência rotineira de limites.

## Implicação para o NIA

Para o objetivo descrito no draft, análise abstrata com contratos numéricos
nas fronteiras parece o ponto de equilíbrio: inferir limites e relações
comuns, consumir cabeçalhos em chamadas, e reservar anotações para
pré-condições, pós-condições ou invariantes não inferíveis. O contrato de
implementação deve distinguir “provado”, “refutado” e “desconhecido/limite de
análise”; só “provado” pode autorizar remover um check. Se a meta passar a
incluir propriedades funcionais gerais, Dafny/SPARK ou refinamentos são
comparações mais diretas; provas dependentes só se justificam quando a
expressividade adicional compensa o custo de prova. [“NIA Spec - Numeric
Interval Analysis (Draft)”, §§1, 3 e
4.2–4.3](../nia-spec.md); [Dafny Reference, §§7.1 e
8.15](https://dafny.org/dafny/DafnyRef/DafnyRef.html); [Liquid Haskell
Tutorial, §§2–3](https://ucsd-progsys.github.io/liquidhaskell-tutorial/);
[Lean Reference, “The
Kernel”](https://lean-lang.org/doc/reference/latest/Elaboration-and-Compilation/)

### Orçamentos por função

Um atributo futuro de orçamento pode ser útil como override local, mas não
deve ser a primeira interface nem mudar o significado de uma prova. Dafny
oferece um precedente direto com `{:resource_limit N}` por método ou função,
além do limite global de linha de comando. Isso demonstra que a granularidade
por função é utilizável, não que a unidade ou a semântica de Dafny devam ser
copiadas para o NIA. [Dafny Reference, §11.2.15,
“`{:resource_limit}` and `{:rlimit}`”](https://dafny.org/dafny/DafnyRef/DafnyRef.html)

Proposta: primeiro, expor um limite global determinístico e estatísticas por
função. Se workloads reais mostrarem que uma função legítima precisa de mais
trabalho sem aumentar o limite para todo o projeto, um atributo poderá
sobrescrever o orçamento local, ainda sujeito a um teto global. O orçamento
deve contar trabalho da análise, não tempo de parede, e a métrica deve tornar
visíveis transferências de factos, combinações em joins, iterações de
fixpoint e resolução de dependências. Um limite sobre a quantidade de
alternativas, sozinho, apenas corta uma execução cara. Não melhora a
complexidade assintótica que causou o custo.

Esgotar o orçamento deve produzir `Unknown` para a pergunta afetada. A
otimização dependente do facto não acontece e o check de execução permanece.
Uma obrigação explícita como `@ensure`, quando não pode ser provada por causa
do limite, deve falhar com diagnóstico de limite atingido, nunca ser aceite
como se estivesse provada. Assim, o atributo regula custo, não concede
autoridade de prova. O contador de trabalho também precisa de uma semântica
estável por versão do compilador, pois alterações na análise podem alterar o
custo medido. Antes de definir a sintaxe do atributo, é preciso escolher a
unidade orçamentada. Chamadas normais podem ser analisadas por header, mas um
ciclo de `jump` entre declarações `state` partilha o fixpoint de um componente
fortemente conexo. Contar cada estado como orçamento isolado pode esconder ou duplicar
esse trabalho. O contador deve, no mínimo, expor custos por função e por
componente cíclico, com um teto global de compilação.

Como Zith proíbe recursão comum, a terminação de chamadas recursivas não deve
ser a carga de prova usada para avaliar o NIA. Isso não elimina ciclos de
controlo: transições de `state` com `jump` ainda podem formar componentes
cíclicos e exigir fixpoint. O NIA deve modelar essas transições como arestas
do grafo de controlo, não tratá-las como reanálise recursiva de corpos nem
enumerar a máquina manualmente escrita pelo utilizador. Assim, o caso de teste
é a primitiva de estado idiomática de Zith, não um state machine artificial.

### Workloads para validar o limite

Antes de escolher valores predefinidos ou expor o atributo, medir código Zith
representativo com casos que favoreçam formas diferentes de análise:

- **Estreito e repetido:** guards de índice e comprimento, poucos joins, e
  muitas chamadas que reutilizam os mesmos headers.
- **Join largo, premissa partilhada:** vários braços `when` ou `if` que
  herdam o mesmo guard, para medir o benefício de agrupar premissas.
- **Join largo, factos independentes:** muitos braços com relações distintas,
  para revelar crescimento em expansão, comparação e merge.
- **Loops:** desde contadores que estabilizam depressa até fixpoints que
  precisam de mais iterações, incluindo loops aninhados quando forem
  idiomáticos.
- **State functions:** programas com `state`, `dock` e `jump` reais, incluindo
  ciclos de transição. Como `jump` é uma transição terminal entre estados, a
  análise deve tratar os ciclos no grafo de controlo e resolver o fixpoint.
  Não deve enumerar execuções nem exigir que o utilizador escreva à mão uma
  máquina de estados densa. [Control Flow, §9.4](../09-control-flow.md)

Cada caso deve registar tempo e CPU sem estrangular o processo, além de
contagens de factos, grupos, joins, comparações, merges, rondas de fixpoint e
acertos de cache. A comparação deve separar tempo frio e quente e repetir as
execuções. Os casos largos não substituem os estreitos, nem o inverso.
O objetivo inicial é descobrir se há um gargalo nas formas de código que
Zith realmente espera receber, não validar o protótipo com entradas
artificiais.
