# Auditoria do jogo original

Referência: [troglobit/adventure](https://github.com/troglobit/adventure) v4.2,
congelado em [`legacy/`](../legacy/LEIAME.md).

Cada item tem um teste com o mesmo ID em
[`tests/legacy/test_auditoria.c`](../tests/legacy/test_auditoria.c). **Um teste
que passa prova que o comportamento existe no original**, não que esteja certo.
Exceções, sem teste próprio, estão marcadas como "por leitura".

```bash
ctest --preset dev -L auditoria
```

## Como cada item será tratado

| Código | Significado |
|---|---|
| **C** | Corrigido no perfil `corrigido`; mantido no perfil `legado` |
| **P** | Preservado nos dois perfis |
| **S** | Resolvido na estrutura do núcleo novo, sem mudar regras |

## A. Falhas fatais e memória inválida

| ID | Achado | Onde | Trat. |
|---|---|---|---|
| A01 | **A sala da máquina de vendas (local 140) é fatal.** Qualquer movimento encerra com "Fatal error number 42": o teste é `loc >= cavesz`, e deveria ser `>` | `database.c`, `gettrav` | C |
| A02 | `cond` e `visited` têm 140 posições (0 a 139), mas o local 140 existe. O AddressSanitizer acusa a leitura em `forced()` | `advent.h`, `MAXLOC` | S |
| A03 | **`back` falha em quase metade dos casos** (tabela abaixo) | `turn.c`, `goback` e `copytrv` | C |
| A04 | `look` com um anão que já estava ao lado leva ao "local 0". O próximo movimento é fatal; acender a lâmpada ali lê fora da tabela de textos | `turn.c`, `turn` e `domove` | C |
| A05 | `log <objeto presente>` encerra com "Fatal error number 39" | `verb.c`, `actspk` | C |
| A06 | `load` não valida o conteúdo: aceita um local inexistente. Arquivo incompleto avisa da falha, mas já alterou o estado | `advent.c`, `restore` | S |
| A07 | A partida salva não guarda o sorteio. É um despejo de `int`, dependente da arquitetura. No Windows, o modo texto também corrompe os dados (por leitura) | `advent.c`, `saveadv` | S |
| A08 | `actspk` guarda o número da mensagem em `char`. Sem `-funsigned-char`, mensagens acima de 127 viram índice negativo | `verb.c`, `actspk` | S |

### Como chegar lá jogando

`back` encerra o jogo em 14 linhas:

```
n, in, get lamp, get keys, on, out, s, s, s, unlock grate, d, w, e, back
```

A sala da máquina de vendas, em 21:

```
n, in, get lamp, on, xyzzy, get rod, w, w, w, d, w, wave rod, over, w, w, w, s, s, e, s, n
```

### `back` em números

O teste A03 percorre as 420 passagens diretas entre dois locais e digita `back`
logo após cada uma:

| Resultado | Passagens |
|---|---|
| Volta ao local anterior | 237 |
| Vai para outro lugar | 87 |
| Encerra com erro fatal | 47 |
| Não sai do lugar | 49 |

Parte das que não saem do lugar está certa: há passagens de mão única. As causas:

- `copytrv` nunca avança os ponteiros, então copia só o primeiro elemento.
- A tabela do local atual é trocada pela do vizinho examinado e não é restaurada.
- `k2` recebe o número de um local, mas é usado como índice da tabela.
- Destinos especiais (acima de 300) são passados a `gettrav`, que encerra o jogo.

## B. Defeitos que afetam o jogo

| ID | Achado | Trat. |
|---|---|---|
| B01 | **`fee fie foe foo` nunca funciona.** Palavras com dois códigos dependem de duas buscas binárias que deveriam achar entradas diferentes, e não acham. `fee` mostra a tela de boas-vindas; `fie`, `foo` e `fum` falam de anões e facas; `foe` responde "Nothing happens" | C |
| B02 | **As especiarias não podem ser pegas**, e a corrente sai na mão com o urso feroz preso nela. O valor -1 está no objeto 63 em vez do 64 | C |
| B03 | `plant` é entendida como a planta vista de longe. No poço, "take plant" responde "I see no plant here"; só `beans` funciona | C |
| B04 | `say X` só funciona com as chaves por perto, pois usa o objeto 1 como marcador | C |
| B05 | Abrir a ostra leva a pérola de volta ao local 105, mesmo já guardada na casa | C |
| B06 | Quando a caverna fecha, o jogador vai ao depósito sem ver a descrição | C |
| B07 | Líquido na garrafa ao fechar deixa a contagem de itens em -1 | C |
| B08 | A zona livre do pirata está deslocada: 53, 55 e 57, em vez dos becos 54, 56 e 58 | C |
| B09 | `steps` é sempre um objeto, embora o mapa tenha passagens para ela | P |
| B10 | `-r` sem partida salva começa um jogo com 100 turnos de lâmpada | C |
| B11 | A semente é sempre 511: toda partida tem a mesma sorte. `rand()` ainda muda conforme o sistema | C e S |
| B12 | O marcador interno `>$<` aparece na tela, e a mensagem dos anões acordados (136) nunca é exibida | C |
| B13 | Acender a lâmpada no escuro descreve o local, mas não os objetos | P |
| B14 | `plover` com a esmeralda na mão a larga em silêncio, sem mover o jogador | P, com evento |
| B15 | **`downstream` anda rio acima.** A tabela de palavras dá a ela o código 4, de `upstream`, e nenhuma palavra tem o 5, que o mapa usa para rio abaixo em 5 locais. O histórico do jogo diz que isso foi corrigido | C |

**Por causa de B01 e B02, ninguém chega aos 350 pontos no original.** O troll fica com
um tesouro, que só `fee fie foe foo` traria de volta (menos 12 pontos com a pepita,
ou 14 com outro), e as especiarias ficam presas. A melhor partida encontrada faz 326,
no original e no perfil `legado`. No `corrigido`, a partida completa faz 350. As duas
estão em `tests/partidas/`.

## P. Peculiaridades sem documentação

Todas preservadas, salvo nota.

| ID | Comportamento |
|---|---|
| P01 | Pedir instruções dá 1000 turnos de lâmpada; recusar, 330 |
| P02 | Tudo que não começa com `n` vale "sim", até vazio ou `quit`. O perfil `corrigido` repete a pergunta |
| P03 | Palavra desconhecida consome um sorteio, mas não gasta turno. `score` e `inventory` gastam; `help` não |
| P04 | `turns` conta mudanças de local, não comandos |
| P05 | Anões agem a cada comando, mesmo com o jogador parado |
| P06 | Com um anão por perto, qualquer objeto ausente é tratado como o anão |
| P07 | O pirata também leva os tesouros do local **anterior** do jogador |
| P08 | `drop` não confirma |
| P09 | `examine` e `touch` são `look`; `turn` é andar; `free` é largar |
| P10 | `help help` lista o vocabulário, **inclusive as palavras mágicas**. Será bloqueado por padrão na Twitch |
| P11 | Linha com mais de 79 caracteres vira dois comandos; palavras são cortadas em 19 |
| P12 | A ostra avisa que a dica custa 10 pontos, mas nada é descontado |
| P13 | O fim normal sai com código -1 (255); o fim da entrada sai com 0, sem salvar |
| P14 | `grate` digitada longe da grade não responde nada |

Por leitura:

- Anões não percorrem passagens: são sorteados entre os locais 15 e 120, o que
  inclui o depósito final.
- O machado acerta 33% das vezes.
- Nos arquivos de texto, `#` e `/` são separadores. Um "N/S" na descrição de um
  objeto quebraria o jogo. **S**: o formato novo usa chaves.

## D. Documentação e implementação

| ID | A documentação diz | O código faz | Proposta |
|---|---|---|---|
| D01 | Só as cinco primeiras letras contam | Compara a palavra inteira; `inven` não existe | O texto em português descreve o comportamento real |
| D02 | `brief` e "take inventory" existem | `brief`, `hours` e `read` respondem "not implemented yet"; "take inventory" é "bad grammar..." | Respostas próprias no perfil `corrigido` |
| D03 | Há dicas que custam pontos | Os marcadores estão no mapa, mas nada os lê. 25 mensagens nunca aparecem | Preservar; dicas ficam para depois |

Por leitura: a depuração liga com dois `-d`, não três, e não consta do manual;
`doc/advent.txt` e `doc/READ.ME` descrevem a versão para OS/2.

Duas diferenças prováveis em relação ao Fortran de 1977 ficam **a confirmar** e
não serão alteradas: o vulcão (126) sem luz própria e o acerto do machado. A
referência deste projeto é este repositório.

## Retificações

O que a leitura do código sugeriu e a execução corrigiu:

- **A03:** a modelagem previa 235, 94, 48 e 45 em 422 passagens. O jogo real deu
  237, 87, 47 e 49 em 420: a contagem agora exclui o local 140 e segue as regras
  das passagens condicionais.
- **A04:** a leitura fora da tabela de textos só apareceu nas sessões aleatórias
  com sanitizer.
- **B15:** a auditoria inicial não viu. Apareceu na tradução, ao escolher as palavras
  para `downstream` e `upstream`. As demais saídas foram então conferidas, e só
  quatro ficam sem palavra. Duas são as de `steps` (B09). As outras duas têm códigos que não
  são de movimento, e não fazem falta: a do local 113 repete a saída sul, e a do 119
  só deixa `forward` sem efeito ali.
- **P11:** palavras com mais de 19 letras transbordam para a segunda, mas isso
  não tem efeito, porque a primeira já é desconhecida.

## Memória: o que foi exercitado

`test_sessoes` joga sessões aleatórias no oráculo, a partir de locais sorteados.
Foram 20 mil sessões com AddressSanitizer e UBSan, sem acessos inválidos além dos
descritos acima, cobertos pelos
[três ajustes do oráculo](../tests/oracle/LEIAME.md). Cerca de 23% delas terminam
em erro fatal, sempre o 42 ou o 39.
