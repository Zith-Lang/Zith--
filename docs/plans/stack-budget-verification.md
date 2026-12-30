# Proposta: verificação do orçamento de stack em Full Zith

**Estado:** rascunho de discussão. Não altera a especificação de Zith nem o contrato do compilador Zith--.

Este documento avalia uma garantia limitada: rejeitar código Full Zith cujo uso de stack gerido pela linguagem não possa ser provado dentro do espaço que a thread recebe. Não promete eliminar todos os stack overflows do processo.

## 1. Âmbito e termos

| Termo | Uso neste rascunho |
|---|---|
| **Stack utilizável** | Bytes que o runtime reserva de facto para o código analisado naquela thread, depois de descontar qualquer espaço reservado ao runtime. |
| **Custo de stack** | Espaço ocupado simultaneamente por frames, arrays locais, temporários e alinhamento. Não é a soma de todas as alocações feitas ao longo da execução. |
| **NIA** | Numeric Interval Analysis, o subsistema de ZPK que prova factos numéricos, versões, junções de controlo e cabeçalhos de função. |
| **`[:]T`** | Forma proposta nesta discussão para um array de comprimento dinâmico. Só é aceite quando o NIA prova que a alocação cabe no orçamento disponível. |
| **FFI** | Foreign Function Interface, a fronteira para funções implementadas fora do código analisado, como funções C. |

A proposta pertence ao desenho de **Full Zith**. Não descreve uma alteração a Zith-- nem ao compilador atual.

## 2. Intenção e limite da garantia

O verificador deve provar, para cada execução abrangida, que as alocações e chamadas geridas pela linguagem cabem na stack utilizável atribuída à thread. Uma prova inconclusiva não conta como prova de segurança.

A garantia não cobre o consumo interno de stack de uma função FFI. Uma anotação que declare um custo para essa função não transforma esse custo numa prova verificável. A chamada atravessa uma fronteira de confiança e fica fora da garantia, tal como outros comportamentos externos não verificados.

A formulação que este desenho pode sustentar é, portanto:

> Full Zith pode rejeitar alocações de stack geridas pela linguagem quando não consegue provar que cabem no orçamento declarado e efetivamente reservado à thread.

Isto não equivale a prometer ausência total de stack overflow no processo.

## 3. Base no NIA e no modelo SSA

O NIA usa factos versionados num modelo SSA. O estado numérico da stack tem de seguir o mesmo modelo: cada ponto de alocação ou chamada produz factos associados à versão e ao ponto de controlo correspondentes. Não se introduz um contador global mutável, separado do NIA.

O valor analisado representa o pico de espaço simultaneamente ocupado no caminho atual. Uma alocação deixa de contribuir quando o seu armazenamento deixa de estar vivo. Uma chamada contribui enquanto o frame da função chamada está ativo. Uma chamada que retorna não consome permanentemente espaço para as chamadas seguintes.

Em cada junção, o verificador tem de preservar um limite conservador que seja válido em todos os caminhos ainda possíveis. `Unknown` e `Maybe` não provam que uma alocação cabe. Esta proposta usa os estados de prova existentes do NIA e não redefine o seu significado.

O NIA continua responsável pelos factos numéricos. RRA continua responsável pela geometria de arrays e regiões. MRA continua responsável por regiões e permissões. NRA continua responsável pela identidade dos recursos, vida útil e escape. A atribuição exata do resumo de stack entre estas fronteiras permanece em aberto.

## 4. Contrato proposto para arrays locais

Arrays de tamanho estático continuam a consumir stack. Conhecer o comprimento em compilação não remove o custo, por isso o compilador tem de o incluir no limite do frame ou no pico do caminho.

Um array `[:]T` só pode ser usado num ponto em que o NIA prove que o custo completo da alocação cabe no espaço restante. O programa pode validar um valor dinâmico num ramo e usar o array nesse ramo. A condição tem de estabelecer uma relação que continue válida no ponto de uso.

O cálculo considera, no mínimo:

- o comprimento do array.
- o tamanho dos elementos.
- o alinhamento necessário.
- os custos fixos do frame e do código gerado.
- a validade aritmética do cálculo do tamanho, sem overflow.

Se o NIA devolver `False`, `Maybe` ou `Unknown` para a condição necessária, o compilador rejeita o uso da alocação nesse ponto. O comportamento não depende de uma anotação de custo fornecida pelo programa.

Este rascunho fixa a forma de tipo `[:]T` usada nesta conversa. Não fixa ainda a sintaxe completa de inicialização ou declaração de um array desse tipo.

## 5. Chamadas e ciclos

Os frames de chamadas ativas coexistem. A prova tem, por isso, de compor o custo da função atual com o maior custo adicional possível das chamadas alcançáveis em cada caminho. Chamadas sequenciais que já retornaram não se somam como se os seus frames continuassem vivos.

Uma hipótese é exigir que o grafo de chamadas analisadas seja acíclico. Nesse caso, o compilador pode calcular limites por função sem uma recursão de chamadas sem limite. Uma chamada indireta só participa da prova quando o conjunto de destinos possíveis é fechado e conhecido. Se o destino ou o limite não puder ser provado, o compilador não aceita a alocação que depende dessa prova.

A nota de desenho em [`memory/nia-design.md`](../../memory/nia-design.md) já regista a recusa de recursão ordinária como direção pretendida para Zith. A conversa que originou esta proposta ainda trata a recusa de ciclos de chamadas como uma escolha a confirmar. Este documento não promove essa escolha a regra aceite.

Ciclos de controlo dentro de uma função, incluindo ciclos de `jump`, não são ciclos de chamadas. Não devem ser recusados apenas por repetirem execução. O NIA deve tratá-los com as suas regras de junção e fixpoint. Quando uma transição de estado usa a garantia stackless do backend, essa transição não deve ser contada como uma chamada que acrescenta um frame. A dependência concreta do backend ainda precisa de uma regra de conformidade.

## 6. Contrato da thread

O limite usado pela prova tem de corresponder à stack utilizável que o runtime realmente atribui à thread. Um valor apenas declarativo não basta.

O backend deve:

1. receber ou determinar o limite da thread antes de iniciar o código analisado.
2. reservar pelo menos o espaço utilizável que a prova pressupõe.
3. comunicar falha se não conseguir criar a thread com esse espaço.
4. definir que parte da stack fica reservada ao runtime, ao ponto de entrada e a custos fixos do ABI.

A mesma regra precisa de cobrir a thread principal ou excluí-la explicitamente. A representação desse limite no tipo, na configuração do backend ou noutro contrato ainda não está decidida. Este rascunho não fixa uma sintaxe como `Thread<Stack=...>`.

## 7. Resultado da prova

| Resultado no ponto de alocação | Resultado proposto |
|---|---|
| O NIA prova que o pico calculado cabe na stack utilizável | Aceitar a alocação dentro do âmbito desta garantia. |
| O NIA prova que não cabe | Rejeitar a alocação. |
| O NIA não consegue decidir | Rejeitar a alocação, pois a ausência de prova não autoriza consumo de stack sem limite conhecido. |
| O caminho atravessa FFI ou outro código não analisado | Não alegar prova sobre o consumo interno desse código. |

O resultado é uma verificação estática de orçamento, não uma consulta ao tamanho da stack depois de a thread começar a executar.

## 8. Obrigações para fechar o desenho

Antes de escrever esta regra na especificação, o desenho precisa de decidir:

1. **Origem dos custos:** se o tamanho dos frames vem de um limite definido pela linguagem ou de uma análise conservadora por alvo e ABI.
2. **Momento da prova:** em que etapa o compilador conhece os custos de frames, alinhamento, temporários e geração de código.
3. **Resumo de chamadas:** se o custo máximo entra no cabeçalho numérico de função do NIA ou se outro contrato numérico é consumido pelo NIA.
4. **Ciclos de chamadas:** se todos os ciclos são rejeitados, se alguns recebem um limite explícito, e como chamadas indiretas são tratadas.
5. **Vida útil:** como arrays dinâmicos, `defer`, destrutores e temporários alteram o pico em cada caminho.
6. **Contrato do runtime:** qual é o limite utilizável, como os backends o garantem e que espaço fixo precisa de ser reservado.
7. **Fronteira externa:** como o diagnóstico identifica que uma cadeia de execução atravessou FFI e saiu do âmbito provado.

## 9. Critério para aceitar a proposta

A proposta só deve avançar para a especificação quando houver uma conta conservadora para cada frame e alocação abrangidos, uma composição definida para chamadas e junções SSA, e um contrato de runtime que garanta a stack utilizável assumida pela prova.

Se um destes elementos faltar, a linguagem pode ainda rejeitar alguns arrays locais de tamanho excessivo, mas não deve afirmar que provou o orçamento completo da thread.

## 10. Referências

- [`docs/nia-spec.md`](../nia-spec.md), modelo de factos versionados, cabeçalhos de função, junções e estados de prova do NIA.
- [`docs/proof-model.md`](../proof-model.md), fronteiras entre NIA, RRA, MRA e NRA.
- [`docs/09-control-flow.md`](../09-control-flow.md), ciclos de controlo e transições de estado.
- [`docs/10-concurrency.md`](../10-concurrency.md), desenho Full-Zith de threads e limite entre linguagem e runtime.
- [`docs/13-raw-unsafe.md`](../13-raw-unsafe.md) e [`docs/adr/0043-full-zith-safety-levels-safe-trust-hazard.md`](../adr/0043-full-zith-safety-levels-safe-trust-hazard.md), fronteiras de código externo e confiança.
- [`memory/nia-design.md`](../../memory/nia-design.md), critérios de desenho e direção anterior sobre recursão.
