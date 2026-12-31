# Sessão: o chat jogando

Como o chat controla a partida, e como experimentar isso sem a Twitch.

## Experimentar

```bash
cmake --preset dev && cmake --build --preset dev
```

```bash
build/dev/bin/advent-chatsim --pessoas 20
```

O que você escreve vale como o streamer. Para falar por outra pessoa, use
`ana: norte` ou `bia(moderador): !pausar`. Para sair, `@sair`.

| Opção | Para quê |
|---|---|
| `--pasta <pasta>` | Onde ficam as expedições. Padrão: `expedicoes` |
| `--config <arquivo>` | Configuração em JSON |
| `--pessoas <n>` | Gente simulada: vota, conversa e segue a maioria |
| `--nova` | Começa outra expedição, em vez de retomar a última |
| `--semente <n>` | Repete a sorte |
| `--roteiro <arquivo>` | Executa um roteiro, sem esperar o tempo passar |
| `--hud` | Mostra o jogo em páginas, com um painel: ver [HUD.md](HUD.md) |
| `--config-padrao` | Mostra a configuração padrão |

## O que conta como comando

Uma mensagem só vale se o jogo conhecer **todas** as palavras dela. "Norte", "n" e
"vamos para o norte!" somam votos na mesma opção; "norte de quê?" é conversa. Como no
terminal, só as duas primeiras palavras contam: "jogar machado no anão" é "jogar machado".

| Mensagem | O que acontece |
|---|---|
| Conversa, palavra desconhecida, frase sem sentido no jogo | Nada. Não chega ao jogo |
| `ajuda ajuda` | Nada: a lista mostra as palavras mágicas. `lista_de_palavras` libera |
| `salvar`, `restaurar` | Um aviso: a partida é salva sozinha |
| `dizer <palavra>` | Só com palavras do jogo, para ninguém usá-lo para fazer o jogo repetir ofensas |
| `!` desconhecido | Nada: pode ser de outro robô do canal |

## Modos

| Modo | Quem decide |
|---|---|
| `democracia` | O mais votado ao fim da rodada. Um voto por pessoa, que pode mudar |
| `direto` | O primeiro comando, com um intervalo entre um e outro |
| `rodizio` | Cada pessoa da fila, uma ação por vez. Quem some duas vezes sai |
| `sorteio` | Uma pessoa sorteada, por um tempo. Se ficar parada, sorteia-se outra |
| `streamer` | O streamer, vendo os votos do chat como sugestões |

O tempo de uma rodada só começa no primeiro voto. Chat parado não gasta turno.

**Empate** (`empate`): `primeiro` a chegar à contagem, `sorteio`, `streamer`, `nova`
votação só entre os empatados, ou `nada`. O sorteio é da sessão, e não mexe na sorte do
jogo.

## Situações especiais

| Situação | O que muda |
|---|---|
| Pergunta de sim ou não | Só "sim" e "não" valem |
| Ressurreição | Rodada mais longa, com o número da morte |
| Desistir | Dois terços dos votos **e** confirmação do streamer. Sem resposta, é não |
| "Pegar o quê?" | Uma dica para escrever a frase inteira |
| Final ruim ou desistência | Proposta de reinício, conforme `reinicio` |
| Vitória | Só comemora. `!reiniciar` começa outra |

| `reinicio` | Depois de um final ruim |
|---|---|
| `streamer` | Espera `!reiniciar`, `!desfazer` ou `!votar` |
| `votacao` | Pergunta ao chat. Vale a maioria |
| `automatico` | Recomeça depois de um tempo, se o streamer não usar `!recusar` |

No meio de uma partida, `!votar` exige dois terços, e `!reiniciar` precisa ser repetido.
A expedição abandonada continua gravada.

## Comandos

| Comando | Quem | O que faz |
|---|---|---|
| `!ajuda` | todos | Explica como jogar |
| `!votos` | todos | Mostra a votação |
| `!onde` | todos | Repete o último texto do jogo, sem gastar turno |
| `!entrar`, `!deixar` | todos | Entra na fila ou no sorteio, ou sai |
| `!fila` | todos | Mostra a fila do rodízio |
| `!pausar`, `!continuar` | moderador | Para todos os relógios |
| `!vetar [número ou comando]` | moderador | Tira uma opção da rodada, ou cancela a rodada |
| `!apurar` | moderador | Encerra a rodada agora |
| `!salvar` | moderador | Grava um instantâneo |
| `!bloquear`, `!desbloquear <pessoa>` | moderador | Impede alguém de participar |
| `!proibir`, `!permitir <palavra>` | moderador | Vale para todos os sinônimos dela |
| `!modo <modo>` | streamer | Troca o modo |
| `!tempo <segundos>` | streamer | Muda a duração da rodada |
| `!escolher <número>` | streamer | Escolhe uma opção votada |
| `!forcar <comando>` | streamer | Faz agora, sem votação |
| `!desfazer [n]` | streamer | Volta até 50 ações |
| `!reiniciar`, `!votar` | streamer | Começa outra expedição, ou pergunta ao chat |
| `!confirmar`, `!recusar` | streamer | Responde à desistência ou ao reinício automático |

No mapa. **Nada disto chega ao jogo nem gasta turno:**

| Comando | Quem | O que faz |
|---|---|---|
| `!nome <nome>` | todos | Dá um nome a este lugar, de até 28 letras |
| `!nota <texto>` | todos | Escreve uma nota neste lugar |
| `!marcar <marca>`, `!desmarcar <marca>` | todos | `perigo`, `tesouro`, `agua`, `saida`, `magica`, `voltar` ou `duvida` |
| `!lembrar [lugar]` | todos | Repete o que o jogo já contou de um lugar, pelo nome ou número, e as notas |
| `!apagar <número>`, `!apagar nome` | todos | Tira uma nota, ou o nome deste lugar. Só quem escreveu, ou um moderador |
| `!desenhar` | todos | Põe este lugar no mapa, no modo manual |
| `!ligar`, `!ligar <direção> <lugar>` | todos | Desenha o caminho por onde vocês vieram, ou um palpite |
| `!unir <lugar>` | todos | Este lugar e aquele são o mesmo |
| `!cortar <direção>` | moderador | Tira um caminho do mapa |
| `!separar` | moderador | Desfaz `!unir` |
| `!mover @<lugar> <coluna> <linha>` | moderador | Muda a posição no desenho |
| `!mapa <modo>` | streamer | `automatico`, `assistido` ou `manual` |
| `!auxilio <qual>` | streamer | Liga ou desliga `valores`, `salas` ou `saidas` |

Para escrever em outro lugar, comece com o número dele: `!nota @5 o machado ficou aqui`.

Acentos não fazem diferença. Quem tem um papel maior pode tudo o que os menores podem.
Mensagem apagada, ou de alguém expulso, perde o voto. O modo, a duração, a pausa, os
bloqueios, as proibições, o modo do mapa e os auxílios continuam valendo depois de fechar o
programa.

## O mapa

| Modo | O que aparece sozinho |
|---|---|
| `automatico` | Os lugares visitados e os caminhos usados |
| `assistido` | Os lugares. Os caminhos ficam pontilhados até alguém usar `!ligar` |
| `manual` | Só o lugar de agora. O resto é com `!desenhar` e `!ligar` |

- **Observado e palpite são diferentes.** Um caminho que ninguém percorreu aparece tracejado,
  com "?". Um caminho vale só no sentido em que foi usado, pode voltar ao mesmo lugar, e a
  mesma palavra pode levar a dois lugares.
- **Lugares iguais** só se juntam com `!unir`, e só se o jogo os descreve do mesmo jeito. O
  programa não diz se vocês acertaram.
- **`!desfazer`** tira do mapa os lugares que deixaram de ter sido descobertos, com as notas.
- **Moderação.** Apagar a mensagem no chat apaga o que ela escreveu, e bloquear ou expulsar
  alguém apaga tudo o que a pessoa escreveu. Endereços da internet não entram, nem os textos de
  `textos_vetados`.

**Auxílios** contam o que o jogo não conta, e por isso começam desligados:

| Auxílio | O que mostra |
|---|---|
| `valores` | Quantos turnos a lâmpada ainda tem, e os pontos de agora |
| `salas` | Quais lugares iguais do mapa são de fato o mesmo |
| `saidas` | As direções daqui com caminho que ninguém tentou. Palavras mágicas não entram |

## Configuração

Só é preciso escrever o que muda. Tempos em segundos. Nome ou valor errado é recusado.

```json
{
  "modo": "democracia",
  "rodada": 30,
  "permissoes": { "pausar": "vip" }
}
```

| Nome | Padrão | O que é |
|---|---|---|
| `regras` | `corrigido` | As regras do jogo, como em `advent --rules` |
| `modo` | `democracia` | Um dos modos |
| `empate` | `primeiro` | O que fazer no empate |
| `reinicio` | `streamer` | O que fazer depois de um final ruim |
| `rodada` | 20 | Duração da votação |
| `rodada_ressurreicao` | 40 | Duração da votação da ressurreição |
| `espera_streamer` | 60 | Espera por confirmação e desempate |
| `espera_reinicio` | 30 | Antes do reinício automático |
| `intervalo_direto` | 3 | Entre dois comandos no modo direto |
| `vez` | 30 | A vez de cada um, no rodízio e no sorteio |
| `controle` | 120 | Quanto dura o controle sorteado |
| `participacao_recente` | 300 | Quem mandou um comando há menos que isso concorre |
| `votos_minimos` | 1 | Com menos, a rodada continua |
| `intervalo_por_pessoa` | 1 | Mensagens mais rápidas são ignoradas |
| `tamanho_maximo` | 60 | Letras por mensagem |
| `dias_de_conta` | 0 | Contas mais novas não participam |
| `prefixo` | vazio | Se houver, só valem mensagens que começam com ele |
| `mapa` | `automatico` | O modo do mapa |
| `auxilios` | `[]` | Os auxílios ligados |
| `tamanho_da_nota` | 120 | Letras por nota, até 300 |
| `textos_vetados` | `[]` | Trechos que nenhum nome ou nota pode ter |
| `lista_de_palavras` | `false` | Permite `ajuda ajuda` |
| `instantaneo_a_cada` | 25 | Ações entre dois instantâneos |
| `permissoes` | acima | Papel mínimo por comando: `todos`, `inscrito`, `vip`, `moderador` ou `streamer` |

Streamer e moderadores não têm limite de mensagens.

## O registro

Cada expedição é um arquivo `expedicao-0001.jsonl`, que só cresce. **Cada ação é gravada
no disco antes de aparecer no chat**, com o estado resultante. Repetir o arquivo dá a
mesma partida.

| `t` | O que é |
|---|---|
| `inicio` | Correções, semente e versão |
| `entrada` | A linha que o jogo recebeu, como foi dita, quem pediu, os votos e o estado |
| `desfazer` | Quantas ações voltaram |
| `instantaneo` | A partida inteira |
| `pessoa` | O nome de um participante |
| `sorteio` | Um sorteio da sessão, entre quem e quem saiu |
| `mapa` | Uma mudança no mapa, e quem fez |
| `auxilio` | Um auxílio ligado ou desligado |

- **Queda:** ao abrir, o programa repete o registro e confere cada estado. Uma última
  linha pela metade é descartada: ela não chegou a ser mostrada. Só os votos da rodada
  aberta se perdem.
- **Versão nova com outras regras:** se um passo der outro resultado, vale o próximo
  instantâneo. Fechar o programa normalmente grava um. Sem nenhum depois, o programa
  recusa o arquivo, sem alterá-lo, e `--nova` começa outra expedição.
- **Disco cheio:** a sessão para onde estava, avisa e espera `!continuar`.
- **Privacidade:** o arquivo tem identificadores, nomes e votos dos participantes. Ele
  fica só no seu computador.

## Roteiros

Um roteiro é um chat com hora marcada. Os testes usam os de `tests/host/roteiros/`.

```
@config {"rodada": 10}
ana: não
+10
? fim de uma estrada
```

| Linha | O que faz |
|---|---|
| `nome: mensagem`, `nome(papel): mensagem` | Alguém fala. O papel fica valendo |
| `+10` | Passam 10 segundos |
| `? texto`, `?! texto` | O texto apareceu, ou não, desde a última conferência |
| `@config {...}`, `@semente <n>` | Antes do chat; a semente também vale para a próxima expedição |
| `@apagar <nome>`, `@banir <nome>` | Apaga a última mensagem, ou expulsa |
| `@queda`, `@fechar` | Mata o programa, ou fecha direito, e retoma |
| `# ...` | Comentário |

No fim, o registro é reaberto e a partida precisa voltar igual.
