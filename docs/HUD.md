# HUD, mapa e painel

Páginas que mostram o jogo no OBS, e um painel para o streamer. Funcionam com os três
programas, na internet ou sem ela.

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
| Painel | O que aparece no terminal, que termina com `#` e uma chave |

**Não mostre o endereço do painel na transmissão:** quem o tiver neste computador controla o
jogo. O painel tira a chave da barra de endereço assim que abre.

| Opção | Para quê |
|---|---|
| `--porta <n>` | Outra porta. Padrão: 9134 |
| `--imagens <pasta>` | Suas imagens, em `locais/` e `objetos/` |
| `--web <pasta>` | Outra cópia das páginas, para mudar o visual |

`advent-hud` também tem `--pasta`, `--nova`, `--reproduzir` e `--ritmo <segundos>`. Nele, tudo o
que você escreve vale na hora, sem votação.

## No OBS

1. Adicione uma **Fonte de navegador** com o endereço do HUD.
2. Use 1920 x 1080, ou 1080 x 1920 para o vertical. O desenho se ajusta a qualquer tamanho.
3. Para pôr o jogo sobre outra coisa, desligue o quadro "Cena" no painel. O fundo fica
   transparente, sem CSS nem chroma key.

O painel também pode ficar dentro do OBS, em Painéis > Painéis de navegador personalizados.

## O painel

- **Jogo:** escrever como streamer, com os mesmos comandos `!` de [SESSAO.md](SESSAO.md).
  "Forçar" faz a ação na hora, sem votação.
- **Votação:** apurar, cancelar a rodada, vetar, escolher no desempate, confirmar a desistência.
- **Partida:** pausar, desfazer, recomeçar, trocar o modo e o tempo da rodada.
- **Moderação:** bloquear pessoas e proibir palavras, e desfazer os dois.
- **Aparência:** tema, tamanho das letras, animações, nomes de quem votou, e a posição de cada
  quadro. Arraste, ou escolha um quadro com Tab e use as setas; com Shift, elas mudam o
  tamanho. Cada formato tem a própria arrumação.

A aparência fica em `aparencia.json`, na pasta das expedições. Apagar o arquivo volta ao padrão.

## O que o HUD mostra

**Só o que o texto do jogo já contou.** Lugares com o mesmo texto têm o mesmo nome e a mesma
imagem, a lâmpada só fica "fraca" depois do aviso, e a pontuação é a última consultada.

O mapa se desenha sozinho, com os lugares visitados e as palavras usadas.

- A posição é aproximada: na caverna, ir e voltar nem sempre são direções opostas.
- Um lugar cujo texto serve para vários, como os do labirinto igual, aparece tracejado e com
  "(talvez)". Cada chegada vira um lugar novo, porque o jogo não diz se é o mesmo.
- Depois de uma morte ou de uma palavra mágica sem caminho, o mapa continua em outro pedaço.
- `!desfazer` volta o mapa também. Se o programa cair, ele é refeito a partir do registro.

## Trocar as imagens

As de `web/imagens/` são provisórias. Para usar as suas, crie uma pasta com `locais/` e
`objetos/` e abra o programa com `--imagens <pasta>`. O nome do arquivo é o da imagem
provisória, em PNG, WebP, JPEG, GIF ou SVG:

```
minhas-imagens/
  locais/casa.png          no lugar de web/imagens/locais/casa.svg
  objetos/lampada.webp     no lugar de web/imagens/objetos/lampada.svg
```

- As que faltarem continuam sendo as provisórias.
- Trocou um arquivo com o jogo aberto? "Recarregar imagens", no painel, mostra a nova.
- Locais ocupam a tela inteira e são cortados para caber: use 1600 x 900 ou mais, com o
  importante no centro. Objetos são quadrados, de preferência com fundo transparente.
- Lugares que o jogo não diferencia usam um arquivo só. Uma imagem para cada um seria uma
  revelação.

`python3 tools/placeholders.py` recria as provisórias que faltarem, e `--refazer` refaz todas.

## Acessibilidade

- Temas "Noite", "Pergaminho" e "Alto contraste", e letras de 60% a 200%.
- Sem animações, pelo painel ou pela preferência do sistema.
- Texto comprido diminui e, se não couber, passa sozinho.
- O texto do jogo é anunciado por leitores de tela. O mapa funciona com teclado (setas, `+`,
  `-`, Home, Tab e Enter) e tem uma lista equivalente.

## Segurança

- O servidor só atende este computador (`127.0.0.1`), e recusa pedidos vindos de outros sites.
- Só o painel muda alguma coisa, e só com a chave, guardada em `painel.chave` na pasta das
  expedições. Apagar o arquivo cria outra.
- Pessoas bloqueadas, palavras proibidas e erros do programa só vão para o painel.
- O que vem do chat aparece como texto puro, nunca como HTML.
- As páginas não carregam nada da internet.
