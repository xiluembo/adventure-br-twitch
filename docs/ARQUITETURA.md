# Arquitetura

O que existe hoje. O desenho completo, com as etapas seguintes, está em
[PLANO.md](PLANO.md).

```
apps/cli ──► advent_core (regras) ──► falas ──► pacote de textos ──► tela
   ▲              struct adv_game                data/lang/en/textos.txt
   └── arquivos e teclado
```

| Pasta | Conteúdo |
|---|---|
| `core/` | As regras, em C11, sem entrada, saída, relógio nem variáveis globais |
| `data/lang/<idioma>/` | Os textos, por chave |
| `apps/cli/` | O terminal: teclado, tela e partidas salvas |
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
regras. O salto nunca atravessa código de fora, desde que a função `say` não
lance exceções nem salte.

### Falas

O motor não produz texto. Ele emite falas (`struct adv_speech`: descrição de
local, objeto, mensagem ou frase, com número e palavra), e
`adv_text_render()` as transforma no idioma escolhido.

### Sorteio

`core/src/rng.c` repete a sequência de `rand()` da glibc em qualquer sistema. O
gerador faz parte da partida.

## Textos

`data/lang/en/textos.txt` tem blocos com chave, e explica o formato no começo. O
build falha com o número da linha se houver chave desconhecida, repetida ou
faltando, ou se faltar a linha vazia antes de uma chave.

Com `ADVENT_BUILTIN=OFF`, o executável lê `share/advent/en/textos.txt` ao abrir,
com as mesmas conferências.

## Diferenças intencionais do original

As regras são as do original, com os defeitos de [AUDITORIA.md](AUDITORIA.md). As
correções entram na Etapa 2. Só mudou o que era estrutura:

| Tema | Original | Agora |
|---|---|---|
| Partida salva inválida ou incompleta (A06) | Carrega assim mesmo, ou deixa a partida pela metade | Recusa sem alterar nada |
| Partida salva no "local 0" (A04) | Carrega e encerra com erro fatal no próximo movimento | Recusa |
| Windows (A07) | Salva em modo texto, o que corrompe | Salva em modo binário |
| Estado impossível que se repete sem fim | Trava o programa | Encerra com o erro 44. Só um arquivo alterado chega lá |
| `HOME` muito longo | Corta o caminho | Usa o caminho inteiro |
| `ADVENT_BUILTIN=OFF` | Quatro arquivos, com "ok." na mensagem 54 | Um arquivo, com "OK", como no modo embutido |
| `-d -d` | Várias linhas de depuração | Uma linha por comando |

O formato da partida salva é o mesmo, e cada versão lê os arquivos da outra. Ele
não guarda o sorteio nem as visitas ao local 140; o formato novo vem na Etapa 2.

## Testes

```bash
ctest --preset dev
```

| Rótulo | O que prova |
|---|---|
| `auditoria` | Cada defeito do original existe |
| `differential` | O núcleo se comporta como o original |
| `nucleo` | Partidas independentes, instantâneos, arquivos corrompidos, textos inválidos |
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

Para uma rodada longa, com outra semente:

```bash
build/dev/tests/differential/test_differential sessoes 50000 1000000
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
