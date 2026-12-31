# Arquitetura

O que existe hoje. O desenho completo, com as etapas seguintes, está em
[PLANO.md](PLANO.md).

```
apps/cli ──► advent_core (regras) ─┬► falas ───► pacote de textos ──► tela
   ▲              struct adv_game  │              data/lang/en/textos.txt
   │                               └► eventos ─► diário, mapa, HUD (etapas 4 a 8)
   └── arquivos, teclado e gravações
```

| Pasta | Conteúdo |
|---|---|
| `core/` | As regras, em C11, sem entrada, saída, relógio nem variáveis globais |
| `data/lang/<idioma>/` | Os textos, por chave |
| `apps/cli/` | O terminal: teclado, tela, partidas salvas e gravações |
| `tools/` | `advtextc`, que confere os textos e os embute no executável |
| `legacy/` | O original, sem alteração, só como referência dos testes |
| `tests/` | Ver [Testes](#testes) |

## Núcleo

Toda a partida cabe em `struct adv_game`
([state.h](../core/include/advent/state.h)), sem ponteiros: copiar a struct é
guardar um instantâneo, e várias partidas podem andar ao mesmo tempo.

```c
struct adv_game g;

adv_init(&g);
adv_setup(&g, ADV_RULES_FIXED, semente);
adv_start(&g, &out, 0);
while (g.pending != ADV_OVER)
	adv_submit(&g, &out, proxima_linha());
```

O exemplo omite `ADV_WAIT_LOAD`, que se responde com `adv_load_done()`.

### Pedidos de entrada

O original parava no meio das regras para ler o teclado. O núcleo guarda em
`pending` o que está esperando e devolve o controle:

| `pending` | Espera |
|---|---|
| `ADV_WAIT_COMMAND` | Um comando |
| `ADV_WAIT_YESNO` | Sim ou não; `question` diz qual pergunta |
| `ADV_WAIT_MORE` | Enter, para continuar a lista de palavras |
| `ADV_WAIT_LOAD` | Uma partida salva, trazida por quem usa o núcleo |
| `ADV_OVER` | Nada: `end` diz como a partida acabou |

Uma morte interrompe o turno em pontos diferentes, e o que falta dele depende da
resposta. `resume` guarda de onde continuar:

| `resume` | Continua |
|---|---|
| `ADV_NEXT_TURN` | No turno seguinte |
| `ADV_AFTER_DWARVES` | Depois do ataque dos anões, no mesmo turno |
| `ADV_AFTER_DWARFEND` | Depois dos anões acordados, que encerram a partida mesmo com "sim" |
| `ADV_FIRST_TURN` | No começo da partida, com a opção `-r` |

Dentro de uma chamada, o núcleo usa `setjmp`/`longjmp` para sair do meio das
regras. O salto nunca atravessa código de fora, desde que `say` e `event` não
lancem exceções nem saltem.

### Falas

O motor não produz texto. Ele emite falas (`struct adv_speech`: descrição de
local, objeto, mensagem ou frase, com número e palavra), e
`adv_text_render()` as transforma no idioma escolhido.

### Sorteio

`core/src/rng.c` repete a sequência de `rand()` da glibc em qualquer sistema. O
gerador faz parte da partida, e a semente fica guardada.

## Regras: corrigido e legado

Cada correção da [auditoria](AUDITORIA.md) é um bit em `adv_game.fixes`
([rules.h](../core/include/advent/rules.h)).

| Perfil | Correções | Semente |
|---|---|---|
| `corrigido` (padrão) | Todas | Outra a cada partida |
| `legado` | Nenhuma: igual ao original | 511, sempre |

`--rules corrigido,-B08` desliga uma, e `legado,+A03` liga uma. `--seed` escolhe a
semente em qualquer perfil (é a correção do B11).

| ID | Com a correção |
|---|---|
| A01 | O local 140 aceita movimentos |
| A03 | `back` volta pela saída certa: direta, direta com condição, ou por um local de passagem. Sem nenhuma, diz que não há caminho |
| A04 | `look` descreve o local mesmo com um anão ao lado |
| A05 | `log` diz que não entendeu, com ou sem objeto |
| B01 | `fee fie foe foo` funciona, e a armadilha `fum` também |
| B02 | As especiarias podem ser pegas, e a corrente começa presa à parede |
| B03 | `plant` é a planta que está à vista |
| B04 | `say` funciona sem as chaves; sozinho, pergunta o quê |
| B05 | Abrir a ostra não tira a pérola de onde ela foi guardada |
| B06 | O depósito é descrito quando a caverna fecha |
| B07 | O líquido da garrafa não entra na conta dos itens |
| B08 | O pirata não entra nos becos 54, 56 e 58, e entra nos vizinhos |
| B10 | `-r` sem partida salva começa uma partida normal |
| B12 | `>$<` não aparece, e o aviso dos anões acordados aparece |
| B15 | `downstream` anda rio abaixo |
| P02 | Só `y`, `yes`, `n` e `no` respondem; o resto repete a pergunta |
| D02 | `read` sozinho lê o que houver, `brief` e `hours` respondem, `load <objeto>` não é "carregar" |

Uma correção não consome sorteios próprios. Quando muda alguma coisa, sai o evento
`fix_applied` com o ID. Antes dele as duas partidas são iguais, e os testes conferem.

## Eventos

`adv_out.event` recebe o que aconteceu, com identificadores estáveis e sem texto
([event.h](../core/include/advent/event.h) tem a lista). Pode ser `NULL`.

- **Ordem:** a mudança vem antes da fala que a conta.
- **Completos:** objetos e anões saem da comparação do estado, não de cada regra.
  Quem acompanha os eventos reconstrói lugar, estado e inventário.
- **Públicos ou internos:** `visible` só vale 1 no que o texto do jogo já mostrou.
  Número do local, anões que ninguém viu e correções são sempre internos.

`location_described` traz `look`, o lugar que **o texto identifica**, e não o número
do local. Os 14 locais "all alike" têm o mesmo valor, assim como os becos sem saída e
o desfiladeiro do dragão. A floresta (5 e 6) e a janela (35 e 110) só se confundem na
descrição curta. Imagem, som e nome no HUD devem usar esse valor.

> As **falas** ainda trazem o número do local, porque servem para escolher o texto.
> Elas não podem ir ao navegador.

## Instantâneo e partida salva

`adv_snapshot()` grava a partida inteira em 2.400 bytes, em qualquer ponto, até no
meio de uma pergunta: versão, regras, semente, campos, sorteio e uma soma FNV-1a de
64 bits. `adv_state_hash()` é essa mesma soma. `adv_restore()` recusa, sem alterar a
partida atual, arquivo mexido, de versão mais nova ou com valores impossíveis.

`suspend` grava um instantâneo, que mantém regras e sorteio. No perfil `legado` com a
semente 511, grava o formato antigo, lido também pelo original.

| Arquivo | Lido por este programa | Lido pelo original |
|---|---|---|
| Formato antigo | Sim, em qualquer perfil | Sim |
| Instantâneo | Sim, com as regras em que foi salvo | Não |

## Gravação e reprodução

```bash
advent --record partida.txt
```

```bash
advent --replay partida.txt
```

A gravação é texto: regras, semente, cada linha digitada e, depois dela, a soma do
estado. A reprodução confere a soma a cada linha e para na primeira diferença, com
código 1. Partidas carregadas no meio vão junto, em hexadecimal. **A gravação contém
tudo que foi digitado.**

As de `tests/partidas/` são reproduzidas pelo CTest em todos os sistemas.

## Textos

`data/lang/en/textos.txt` tem blocos com chave, e explica o formato no começo. O
build falha com o número da linha se houver chave desconhecida, repetida ou
faltando, ou se faltar a linha vazia antes de uma chave.

Com `ADVENT_BUILTIN=OFF`, o executável lê `share/advent/en/textos.txt` ao abrir,
com as mesmas conferências.

## Diferenças intencionais do original

Além das correções acima, só mudou o que era estrutura, nos dois perfis:

| Tema | Original | Agora |
|---|---|---|
| Partida salva inválida ou incompleta (A06) | Carrega assim mesmo, ou deixa a partida pela metade | Recusa sem alterar nada |
| Partida salva no "local 0" (A04) | Carrega e encerra com erro fatal no próximo movimento | Recusa |
| Windows (A07) | Salva em modo texto, o que corrompe | Salva em modo binário |
| Estado impossível que se repete sem fim | Trava o programa | Encerra com o erro 44. Só um arquivo alterado chega lá |
| `HOME` muito longo | Corta o caminho | Usa o caminho inteiro |
| `ADVENT_BUILTIN=OFF` | Quatro arquivos, com "ok." na mensagem 54 | Um arquivo, com "OK", como no modo embutido |
| `-d -d` | Várias linhas de depuração | Uma linha por comando |

O formato antigo da partida salva não guarda o sorteio nem as visitas ao local 140.

## Testes

```bash
ctest --preset dev
```

| Rótulo | O que prova |
|---|---|
| `auditoria` | Cada defeito do original existe |
| `differential` | O núcleo se comporta como o original |
| `nucleo` | Partidas independentes, instantâneos, arquivos corrompidos, textos inválidos |
| `regras` | Correções, eventos, instantâneos e nomes das regras |
| `partidas` | As gravações dão o mesmo estado, linha a linha, em qualquer sistema |
| `terminal` | O executável novo e o original dão a mesma saída, o mesmo código e o mesmo arquivo salvo (só Linux com glibc) |

Os testes `diferencial.*` jogam as duas versões juntas. **A cada pedido de entrada**
comparam todas as variáveis do original, o gerador, o texto e o fim da partida.
Quando algo diverge, a sequência é reduzida às linhas necessárias para repetir.

| Teste | Casos |
|---|---|
| `tabelas` | Mapa, vocabulário, condições e todos os textos, byte a byte |
| `roteiros` | 59 cenas escritas: cada morte, cada fim, cada personagem |
| `movimentos` | 65.408 movimentos (cada local, cada palavra) e 125.440 usos de `back` |
| `acoes` | 45.900 combinações de verbo e objeto em situações sorteadas |
| `ovos` | O fim de "fee fie foe foo", que nenhuma digitação alcança (B01) |
| `sessoes` | 3.000 sessões aleatórias, cerca de 167 mil linhas |
| `salvar` | 300 sessões que salvam e continuam |

Os testes `regras.*` usam o `legado`, já provado, como referência:

| Teste | Casos |
|---|---|
| `correcoes` | Um roteiro para cada uma das 16; em A03, `back` depois de cada passagem direta do mapa |
| `iguais` | 6.000 sessões nos dois perfis, com todas as correções ou uma só: iguais até o `fix_applied` |
| `robusto` | 3.000 sessões no `corrigido`, sem erro interno |
| `eventos` | 2.000 sessões reconstruídas só pelos eventos, e o que é público conferido com o que o jogador vê |
| `lugares` | Todo par de descrições: `look` igual se, e somente se, o texto é igual |
| `instantaneos` | 400 pontos sorteados continuam iguais; 8.000 arquivos com um bit trocado são recusados |
| `forjados` | 5.000 arquivos com valores absurdos e soma correta, e os limites de cada campo |
| `salvas` | Partidas antigas e novas entre os perfis |
| `nomes` | As 65.536 combinações de correções, ida e volta |

As gravações incluem duas partidas completas: **350 pontos** no `corrigido` e **326**
no `legado`.

Para uma rodada longa, com outra semente:

```bash
build/dev/tests/differential/test_differential sessoes 50000 1000000
```

```bash
build/dev/tests/rules/test_rules iguais 60000 100000
```

### Os testes detectam erros?

Medido em 31/12/2026, fora do CTest:

- **Sessões longas:** 200 mil, com 11,3 milhões de linhas, sem divergência.
- **Defeitos de propósito:** 960 alterações de um operador, número ou desvio nas
  regras, uma por vez, em três rodadas sorteadas (pode haver repetições entre elas). Os testes diferenciais acusaram 858; 5 não
  compilaram e 97 passaram. As lacunas de teste encontradas entre as 97 viraram
  roteiros. As demais foram lidas, e não injetadas de novo: na maioria não mudam o
  comportamento (um limite que nunca é atingido) ou estão em ramos de estado
  impossível.
- **Linhas não alcançadas** pelos testes diferenciais: erros internos, chamadas
  fora de hora e recusa de arquivos. As duas últimas são cobertas por `nucleo`.
