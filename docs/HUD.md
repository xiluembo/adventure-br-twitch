# HUD, mapa e painel

Páginas que mostram o jogo no OBS, e um painel para o streamer. Funcionam com os três
programas, na internet ou sem ela. Para instalar, siga o [guia do streamer](STREAMER.md).

## Começar

```bash
cmake --preset dev && cmake --build --preset dev
```

| Para | Programa |
|---|---|
| Jogar no chat da Twitch | `advent-twitch --hud` |
| Experimentar com um público simulado | `advent-chatsim --hud --pessoas 20` |
| Jogar sem chat | `advent-hud` |
| Mostrar uma expedição gravada | `advent-hud --reproduzir expedicoes/expedicao-0001.jsonl` |

Os programas ficam em `build/dev/bin/`. Ao abrir, eles mostram os endereços:

| Página | Endereço |
|---|---|
| HUD horizontal, 16:9 | `http://localhost:9134/hud` |
| HUD vertical, 9:16 | `http://localhost:9134/hud?formato=vertical` |
| Mapa, com zoom e lista | `http://localhost:9134/mapa` |
| Só texto, para leitores de tela | `http://localhost:9134/texto` |
| Diário e conquistas | `http://localhost:9134/diario` |
| Painel | O que aparece no terminal, que termina com `#` e uma chave |

**Não mostre o endereço do painel na transmissão:** quem o tiver neste computador controla o
jogo. O painel tira a chave da barra de endereço assim que abre.

| Opção | Para quê |
|---|---|
| `--porta <n>` | Outra porta. Padrão: 9134 |
| `--imagens <pasta>` | Suas imagens, em `locais/`, `objetos/` e `camadas/` |
| `--sons <pasta>` | Seus sons |
| `--temas <pasta>` | Seus temas, em `.css` |
| `--web <pasta>` | Outra cópia das páginas, para mudar o visual |
| `--escutar 0.0.0.0` | Só para contêiner: atende de fora dele |

`advent-hud` também tem `--pasta`, `--nova`, `--campanha`, `--reproduzir`, `--ritmo <segundos>` e `--linear`.
Nele, tudo o que você escreve vale na hora, sem votação.

## No OBS

1. Adicione uma **Fonte de navegador** com o endereço do HUD.
2. Use 1920 x 1080, ou 1080 x 1920 para o vertical. O desenho se ajusta a qualquer tamanho.
3. Para pôr o jogo sobre outra coisa, desligue o quadro "Cena" no painel. O fundo fica
   transparente, sem CSS nem chroma key.
4. Os sons saem pela fonte. Marque "Controlar áudio via OBS" para regular o volume no OBS. Se
   usar duas fontes, ponha `?som=nao` no endereço de uma delas (`&som=nao` no vertical).

O painel também pode ficar dentro do OBS, em Painéis > Painéis de navegador personalizados.

## O painel

- **Jogo:** escrever como streamer, com os mesmos comandos `!` de [SESSAO.md](SESSAO.md).
  "Forçar" faz a ação na hora, sem votação.
- **Votação:** apurar, cancelar a rodada, vetar, escolher no desempate, confirmar a desistência.
- **Partida:** pausar, desfazer, recomeçar, trocar o modo e o tempo da rodada.
- **Moderação:** bloquear pessoas e proibir palavras, e desfazer os dois.
- **Memória:** a campanha, aprovar ou apagar inscrições, e esquecer uma pessoa.
- **Mapa:** o modo, os auxílios, e um editor para nomes, notas, marcas, caminhos e lugares
  iguais. Arraste um lugar para mudar a posição, ou use os botões de seta.
- **Aparência:** tema, volume dos sons, tamanho das letras, animações, nomes de quem votou, e a posição de cada
  quadro. Arraste, ou escolha um quadro com Tab e use as setas; com Shift, elas mudam o
  tamanho. Cada formato tem a própria arrumação.

A aparência fica em `aparencia.json`, na pasta das expedições. Apagar o arquivo volta ao padrão.

## O que o HUD mostra

**Só o que o texto do jogo já contou.** Lugares com o mesmo texto têm o mesmo nome e a mesma
imagem, a lâmpada só fica "fraca" depois do aviso, e a pontuação é a última consultada.

No modo automático, o mapa se desenha sozinho, com os lugares visitados e as palavras usadas.
Os outros modos e os comandos do chat estão em [SESSAO.md](SESSAO.md#o-mapa).

- A posição é aproximada: na caverna, ir e voltar nem sempre são direções opostas.
- Um lugar cujo texto serve para vários, como os do labirinto igual, aparece tracejado e com
  "(talvez)". Cada chegada vira um lugar novo, porque o jogo não diz se é o mesmo.
- Depois de uma morte ou de uma palavra mágica sem caminho, o mapa continua em outro pedaço.
- `!desfazer` volta o mapa também. Se o programa cair, ele é refeito a partir do registro.

## O diário

`/diario` mostra as expedições da campanha: cada ação com a hora, quem pediu e os votos, e o que
veio dela, como lugares, tesouros, mortes e conquistas. A de agora se atualiza sozinha. "Só os
acontecimentos" esconde as ações em que nada mudou.

As conquistas estão no mesmo endereço, com `#conquistas`. As secretas só são contadas até alguém
obtê-las. No HUD, cada uma nova aparece por alguns segundos, com um som. O quadro
"Conquistas" fica vazio no resto do tempo, e pode ser movido ou desligado no painel.

O diário é público como o HUD: não tem identificadores, nem inscrições que esperam aprovação.

## Trocar as imagens

As de `web/imagens/` são provisórias. Para usar as suas, crie uma pasta e abra o programa com
`--imagens <pasta>`. O nome do arquivo é o da imagem provisória, em PNG, WebP, JPEG, GIF ou SVG:

```
minhas-imagens/
  locais/casa.png          no lugar de web/imagens/locais/casa.svg
  objetos/lampada.webp     no lugar de web/imagens/objetos/lampada.svg
  camadas/neblina.png      uma camada nova
  manifest.json            se quiser mudar as camadas
```

- **Salvou o arquivo, a página muda em um ou dois segundos.** Não precisa reiniciar nem
  recarregar. O mesmo vale para sons e temas.
- As que faltarem continuam sendo as provisórias.
- Locais ocupam a tela inteira e são cortados para caber: use 1600 x 900 ou mais, com o
  importante no centro. Objetos são quadrados, de preferência com fundo transparente.
- Lugares que o jogo não diferencia usam um arquivo só. Uma imagem para cada um seria uma
  revelação.

`python3 tools/placeholders.py` recria as provisórias que faltarem, e `--refazer` refaz todas.

### Camadas e variantes

O `manifest.json` diz o que aparece em cada situação. Copie o de `web/imagens/` para a sua pasta
e mude: o seu vale no lugar dele.

```json
{
  "camadas": [
    { "camada": "fundo", "arquivo": "locais/casa-fechando", "quando": { "lugar": ["casa"], "fechando": true } },
    { "camada": "fundo", "arquivo": "locais/{lugar}" },
    { "camada": "objetos", "arquivo": "objetos/cobra", "x": 31, "y": 31, "l": 15, "quando": { "objetos": ["cobra"] } },
    { "camada": "escuridao", "arquivo": "camadas/penumbra", "opacidade": 80, "quando": { "lampada": ["fraca"] } }
  ]
}
```

| Campo | O que é |
|---|---|
| `camada` | `fundo`, `estado`, `objetos` ou `escuridao`, de baixo para cima |
| `arquivo` | A pasta e o nome, sem o tipo. `{lugar}` é o lugar de agora |
| `x`, `y`, `l` | O centro e a largura, em % da cena. Sem `l`, ocupa a cena toda |
| `opacidade` | De 0 a 100 |
| `quando` | Todas as condições precisam valer; em uma lista, basta um item |

| Condição | Valores |
|---|---|
| `lugar`, `objetos`, `maos` | Lista de nomes de `locais/` ou `objetos/` |
| `lampada` | Lista de `ausente`, `apagada`, `acesa`, `fraca`, `gasta` |
| `fechando`, `anoes`, `fim` | `true` ou `false` |

Só um `fundo` aparece: o primeiro que valer e tiver arquivo. Por isso, ponha as variantes antes
da imagem comum. As outras camadas se somam. Só dá para usar o que o jogo já mostrou.

Se o arquivo tiver um erro, o painel diz qual é, em "Aparência", e o que valia continua.

## Trocar os sons

Os de `web/sons/` também são provisórios, feitos por `tools/sons.py`. Funciona como as imagens:
`--sons <pasta>`, com o mesmo nome, em OGG, MP3, M4A, FLAC ou WAV, e um `manifest.json` se quiser.

| Parte do manifesto | O que é |
|---|---|
| `efeitos` | O arquivo e a legenda de cada acontecimento, como `passos` ou `tesouro` |
| `ambientes` | Sons de fundo, com `quando`. Toca o primeiro que valer |
| `musicas` | O mesmo, para a música |

Os três volumes ficam no painel. Fora do OBS, o navegador só toca depois do primeiro clique na
página. As legendas aparecem mesmo com o volume em zero.

## Criar um tema

Copie um arquivo de `web/temas/` para a sua pasta, com outro nome, e mude as cores. Ele aparece
na lista do painel assim que for salvo, com o nome que está no comentário da primeira linha. É
CSS comum: pode mudar letras, bordas e o que mais quiser nas páginas.

## Acessibilidade

- **Só texto:** a página `/texto` conta cada ação em uma lista que o leitor de tela anuncia, com
  avisos e sons opcionais. A situação, a votação e o mapa vêm depois, em texto.
- **No terminal:** `--linear`, em `advent` e `advent-hud`, junta as linhas de cada frase. Em
  `advent-hud`, `@situacao` e `@mapa` contam o que as páginas mostram.
- **Ver melhor:** dois temas de alto contraste, letras de 60% a 200%, e legendas para os sons.
- **Menos movimento:** sem animações, pelo painel ou pela preferência do sistema.
- **Teclado:** tudo no painel e no mapa. No mapa, setas, `+`, `-`, Home, Tab e Enter; ele também
  tem uma lista equivalente.
- Texto comprido diminui e, se não couber, passa sozinho.

## Segurança

- O servidor só atende este computador (`127.0.0.1`). No contêiner, é o `-p 127.0.0.1:9134:9134`
  do Docker que garante isso. Ele também recusa pedidos vindos de outros sites.
- Só o painel muda alguma coisa, e só com a chave, guardada em `painel.chave` na pasta das
  expedições. Apagar o arquivo cria outra.
- Pessoas bloqueadas, palavras proibidas e erros do programa só vão para o painel.
- O que vem do chat aparece como texto puro, nunca como HTML.
- As páginas não carregam nada da internet.
