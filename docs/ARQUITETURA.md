# Arquitetura

O que existe hoje. O desenho original, por etapas, está em [PLANO.md](PLANO.md).

```
apps/cli ─► léxico ─► advent_core (regras) ─┬► falas ─► textos e léxico ─► tela
   ▲       (português)     struct adv_game  │          data/lang/<idioma>/
   │                                        └► eventos ─► mapa, HUD, conquistas
   └── arquivos, teclado e gravações

chat ─► host (sessão, votação, registro) ─► advent_core ─► host ─► chat
(Twitch ou simulado)                │
                                    └─► hud ─► páginas no OBS, mapa e painel
```

| Pasta | Conteúdo |
|---|---|
| `core/` | As regras, em C11, sem entrada, saída, relógio nem variáveis globais |
| `data/lang/<idioma>/` | Os textos, por chave; em português, também o vocabulário e o glossário |
| `apps/cli/` | O terminal: teclado, tela, partidas salvas e gravações |
| `host/` | O chat jogando, em C++20: votação, modos, moderação e registro. Sem rede e sem relógio |
| `twitch/` | A ligação com a Twitch, em C++20: login, eventos e envio. Só aqui se usa a internet |
| `apps/twitch/` | O programa que joga no chat |
| `hud/` | O servidor das páginas, em C++20: canais, painel, imagens, sons e temas |
| `web/` | As páginas: HTML, CSS e JavaScript, sem etapa de build, e as imagens |
| `apps/hud/` | Jogar sem chat, ou reproduzir uma expedição, com o HUD |
| `apps/chatsim/` | O chat no terminal, com público simulado e roteiros |
| `tools/` | `advtextc`, que confere os textos e o vocabulário e os embute no executável; `placeholders.py`, que desenha as imagens provisórias |
| `packaging/`, `debian/`, `Dockerfile` | O que se distribui: ver [Pacotes](#pacotes) |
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
`adv_language_render()` as transforma no idioma escolhido.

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

Com `ADVENT_BUILTIN=OFF`, o executável lê `share/advent/<idioma>/` ao abrir,
com as mesmas conferências.

## Português

**O motor só conhece as palavras do original.** O léxico troca cada linha pela
equivalente em inglês antes de entregá-la, e por isso todas as regras, manias e
correções valem igual nos dois idiomas:

```
"Pegue a lanterna!" ─► adv_hear() ─► "take lamp" ─► adv_submit()
"Não vejo nenhuma lanterna aqui." ◄─ adv_language_render() ◄─ fala NOT_HERE "lamp"
```

A resposta usa a palavra que o jogador digitou, com a concordância dela.

| Passo de `adv_hear()` | Regra |
|---|---|
| Letras | Aceita UTF-8 com acento junto ou separado, e Latin-1. Acentos e maiúsculas não contam |
| Pontuação | Separa palavras. `?` sozinho é "ajuda" |
| Expressões | A mais comprida vence: "jogar fora" é largar, "jogar" é atirar. Conta como uma palavra |
| Ignoradas | Artigos e preposições saem quando há outra palavra depois. No fim da linha, `o`, `no`, `se` e `so` são direções |
| Incompletas | Com 4 letras ou mais, se só puderem ser uma coisa. **Palavras mágicas nunca são completadas** |
| Duas palavras | Como no original, só as duas primeiras contam |
| Sim ou não | Em uma pergunta, `s` e `n` são respostas; fora dela, sul e norte |
| Inglês | Não funciona. `xyzzy`, `plugh` e `plover` respondem que são velhas e gastas |

A gravação guarda a linha já trocada: serve para os dois idiomas e continua valendo se
o vocabulário mudar.

### Vocabulário

`data/lang/pt_BR/lexico.txt` explica o formato no começo. O build falha se uma palavra
aparecer duas vezes, se faltar uma do original, ou se a forma principal tiver mais de
uma palavra. A lista completa está em [VOCABULARIO.md](VOCABULARIO.md). Depois de mudar
o arquivo, gere-a de novo:

```bash
cmake --build build/dev --target vocabulario
```

As escolhas de tradução, os nomes e as palavras com dois sentidos estão no
[glossário](../data/lang/pt_BR/glossario.md).

## Sessão

`host/` transforma um chat em uma pessoa jogando. O uso está em [SESSAO.md](SESSAO.md).

```
mensagem ─► Session ─► understand() ─► Ballot ─► Expedition::submit() ─► núcleo
             (quem,       (intenção)    (votos)     (grava e só então mostra)
              papel, hora)
```

| Classe | Cuida de |
|---|---|
| `Session` | Modos, prazos, permissões, perguntas, moderação e reinício |
| `Expedition` | Uma partida e o registro dela: repetir, desfazer, recuperar |
| `Ballot` | Contar votos |
| `Scene` | O que o público sabe, montado só com o texto e os eventos visíveis |
| `Map` | Lugares e caminhos observados, reconhecidos pelo texto |
| `Chart` | O que os jogadores escreveram por cima do mapa, sem alterá-lo |
| `Aids` | Os auxílios: a única classe daqui que mostra o que o público não sabe |
| `History` | A cena de cada ação, para acompanhar `!desfazer` e a retomada |
| `Observer` | Transforma cada passo do registro em fatos: "lugar novo", "morte no poço" |
| `Rules`, `Progress` | As conquistas: regras em dados sobre os fatos, e quanto falta para cada uma |
| `Memory` | O que a campanha lembra: diário, conquistas e inscrições de todas as expedições |
| `Intent` | O que uma mensagem quer. Mensagens com a mesma `key` têm o mesmo efeito no jogo |

- **O núcleo não sabe que há um chat.** Só recebe linhas, as mesmas que o terminal
  mandaria. Voto, conversa, `!` e tempo não chegam a ele.
- **A hora vem de fora.** `tick(agora)` e `deadline()` bastam: os testes correm horas em
  milissegundos, e chamar `tick()` mais ou menos vezes não muda o resultado.
- **Nada vindo do chat é repetido.** Opções e comandos aparecem com as palavras do
  vocabulário. A exceção são os nomes, sem caracteres de controle e com até 25 letras.
- **O mapa sai do registro.** Cada mudança é uma linha `mapa`, gravada antes de valer. Repetir o
  registro refaz o mapa, com notas e autores.
- **Notas são a exceção ao item acima:** aparecem como foram escritas, sem controles, marcas
  invisíveis nem endereços, e só como texto.
- **A memória também sai do registro.** Não há outro arquivo: ao abrir, todas as expedições da
  campanha são repetidas, e delas saem o diário, as conquistas e as inscrições. As linhas
  `conquista` só dizem o que já foi anunciado; sem elas, a conta chega às mesmas.
- **Fatos só vêm de eventos públicos.** Uma conquista não tem como contar o que o jogo escondeu.
- **`!esquecer` é a exceção ao registro que só cresce.** Troca o arquivo inteiro de uma vez, e
  muda só quem e o que foi escrito: as entradas do jogo e os estados ficam, e a repetição confere.
- **Só eventos públicos** saem em `Output`. `View` é o que se pode mostrar da votação.

O host só é compilado com `ADVENT_BUILD_HOST=ON`, como nos presets `dev` e `sanitize`. O
jogo no terminal continua precisando só de um compilador C. A única dependência é a
nlohmann/json (MIT): a do sistema, ou a oficial, baixada com versão e soma fixas.

## Twitch

O uso está em [TWITCH.md](TWITCH.md). `Bot` liga as partes, e só ele conhece todas:

| Classe | Cuida de |
|---|---|
| `Link` | Quando conectar, trocar de servidor, esperar ou desistir. Sem rede nem relógio |
| `Outbox` | Tamanho, ritmo e repetição do que o jogo diz, e o reconhecimento do próprio eco |
| `read_message()` | Um evento da Twitch vira a mesma `Message` do simulador |
| `Auth`, `Api` | O login e os pedidos. Uma chave vencida é renovada e o pedido, repetido |
| `Socket`, `http()` | A rede, com a cpp-httplib |

- **Uma linha de execução cuida do jogo.** A do WebSocket e a dos pedidos só deixam recados,
  então nenhuma classe acima precisa de trava, e um pedido lento não atrasa a votação.
- **O relógio da sessão só anda com a conexão no ar.** Uma queda não gasta a vez de ninguém.
- **O eco.** O jogo pode falar pela conta do streamer. Uma mensagem dessa conta é do jogo se
  tem a marca 🕯️, se tem o número que a Twitch devolveu no envio, ou se repete um envio que
  ficou sem resposta. Durante um envio, as outras esperam, porque o eco pode chegar antes.
- **A chave de renovação só serve uma vez**, então a nova vai para o disco antes do uso.
- **Trocas de servidor** só são aceitas para endereços `wss://` de `twitch.tv`.
- `flatten()` junta as linhas do jogo em uma. O teste `textos` confere que nenhum texto perde
  letras e que textos diferentes continuam diferentes.

`ADVENT_BUILD_TWITCH=ON` baixa a cpp-httplib (MIT), com versão e soma fixas, e usa o OpenSSL
do sistema.

## HUD

O uso está em [HUD.md](HUD.md).

```
Expedition ─► Step ─► History ─► Scene ─► estado, mapa ─┐
Session ─► View ────────────────────────► votos, tempo ─┴► Hud ─► Server ─► SSE ─► páginas
                     painel ◄─ comandos, como se digitados ◄──────────────────────┘
```

| Classe | Cuida de |
|---|---|
| `Media` | Escolhe imagens e sons pelos manifestos, e percebe arquivos trocados |
| `Server` | Só `127.0.0.1`: arquivos, canais e o painel, com chave |
| `Hud` | Junta a sessão, a cena e o servidor |

- **O segredo se resolve aqui, e não na página.** O número do local, os anões que ninguém viu e
  os contadores nunca entram em `Scene`, então não há o que esconder no navegador.
- **Cada canal chega inteiro.** Uma página que abre no meio, ou reconecta, recebe o estado de
  agora e está em dia. Os canais públicos são `estado`, `mapa`, `lembrancas`, `auxilios`, `cena`,
  `som`, `midia`, `aparencia`, `conquistas` e `diario`; `painel` e `arquivos` só saem com a chave.
- **O tempo da rodada corre na página.** O servidor manda quanto falta e há quanto tempo o
  aviso foi feito, e só avisa de novo se o prazo mudar.
- **O diário vem por pedido.** O canal `diario` só tem o índice e uma versão. A página pede
  `/diario/<n>.json`; a expedição de agora já está pronta, e as outras são lidas do arquivo delas.
- **O manifesto não vai para a página.** O servidor aplica as regras e manda só as camadas de
  agora: um manifesto com nomes de lugares ainda não vistos seria uma revelação.
- **Arquivos trocados** são percebidos por nome, tamanho e data, uma vez por segundo. O número da
  `midia` muda, e as páginas pedem tudo de novo.
- **O nome das coisas é o do arquivo de imagem**, em `host/src/names.cpp`. Ele não muda: as
  imagens de cada um dependem dele.
- **O painel não tem atalhos.** O que ele manda entra na mesma fila do teclado, e a linha de
  execução do jogo continua sendo uma só.

`ADVENT_BUILD_HUD=ON` usa a cpp-httplib, a mesma da Twitch, sem precisar do OpenSSL.

## Pacotes

| Pacote | Como é feito |
|---|---|
| `.zip` para Windows | Preset `pacote`, com MinGW. Tudo vai dentro dos executáveis, o OpenSSL também, e só se usam DLLs do Windows. Os certificados são os do sistema |
| `.deb` | `debian/`, construído no Debian 12 para servir nos mais novos. `advent` é o terminal; `adventure-br`, o resto. O OpenSSL é o da distribuição |
| Contêiner | `Dockerfile`, com dois alvos: `terminal`, o padrão, e `twitch` |

- **Pasta do usuário.** Um programa instalado não pode gravar onde está, então expedições e
  login vão para `%LOCALAPPDATA%` ou para as pastas do padrão XDG (`folders.hpp`).
- **Acentos no Windows.** Um manifesto põe os programas em UTF-8, senão `--pasta` e
  `--campanha` perderiam letras.
- **O workflow `Pacotes`** instala cada um em uma máquina que não o construiu e executa
  `tests/pacotes/`: jogar, abrir as páginas e fazer uma conexão segura com a Twitch de
  verdade, sem login. O `Release General` publica os mesmos arquivos quando se cria uma
  etiqueta `v` com a versão do `CMakeLists.txt`.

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
| `idioma` | O português equivale ao inglês |
| `sessao` | A sessão e o registro, e os roteiros de chat |
| `twitch` | O chat da Twitch, contra um servidor simulado |
| `hud` | O que as páginas recebem, o servidor e as páginas em um navegador |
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
| `correcoes` | Um roteiro para cada uma das 17; em A03, `back` depois de cada passagem direta do mapa |
| `iguais` | 6.000 sessões nos dois perfis, com todas as correções ou uma só: iguais até o `fix_applied` |
| `robusto` | 3.000 sessões no `corrigido`, sem erro interno |
| `eventos` | 2.000 sessões reconstruídas só pelos eventos, e o que é público conferido com o que o jogador vê |
| `lugares` | Todo par de descrições: `look` igual se, e somente se, o texto é igual |
| `instantaneos` | 400 pontos sorteados continuam iguais; 8.000 arquivos com um bit trocado são recusados |
| `forjados` | 5.000 arquivos com valores absurdos e soma correta, e os limites de cada campo |
| `salvas` | Partidas antigas e novas entre os perfis |
| `nomes` | As 131.072 combinações de correções, ida e volta |

Os testes `idioma.*`:

| Teste | Casos |
|---|---|
| `vocabulario` | As 661 formas, com e sem acento, em maiúsculas, em outras codificações e com artigo; 134 frases escolhidas |
| `incompletas` | Todo começo de toda palavra: não engana nem revela palavra mágica |
| `lexico` | O que o arquivo pode ter de errado, e a leitura na hora igual à embutida |
| `classes` | 639 textos, par a par: iguais em português se, e somente se, iguais em inglês |
| `textos` | Medidas, largura, dados das frases, restos de inglês |
| `frases` | Concordância, eco, e a lista de "ajuda ajuda" completa |
| `partidas` | 2.000 sessões, cerca de 177 mil linhas: cada comando dito de um jeito sorteado em português, com o original jogando em inglês ao lado |
| `lixo` | 100 mil linhas de bytes ao acaso |
| `terminal` | Uma partida de 350 pontos toda em português |
| `documentado` | `VOCABULARIO.md` em dia |

Duas diferenças do inglês são descuidos, e não distinguem lugares: o ponto final que
falta em "Dead end" e a palavra "paralled". Em português, esses textos são iguais.

Os testes `sessao`:

| Teste | Casos |
|---|---|
| `intencoes` | O que é comando e o que é conversa |
| `efeito` | 1.200 grupos de comandos que somam votos, em 25 partidas: o mesmo estado, dito de qualquer jeito |
| `urna` | 75 mil passos sorteados, contra uma contagem ingênua |
| `queda` | O registro cortado em centenas de pontos, inclusive em volta de cada fim de linha |
| `morte` | O processo morto 40 vezes com `SIGKILL`: o que o chat viu está gravado (Linux) |
| `registro` | Regras mudadas, arquivos estragados e em uso |
| `disco` | Disco cheio: para, avisa e retoma (Linux) |
| `isolamento` | 60 chats aleatórios, com quedas: só muda a partida o que está no registro, que o núcleo sozinho repete |
| `relogio` | O mesmo chat com `tick()` frequente ou raro |
| `visao` | O que o HUD vai receber, e os limites por pessoa |
| `mapa` | Os três modos, notas, palpites, lugares unidos, auxílios, moderação e retomada |
| `configuracao`, `documentado` | Valores errados, e `SESSAO.md` em dia |
| `vitoria` | A partida de 350 pontos, retomada do registro e terminada por votação |
| `conquistas.regras` | Cada uma das 38, com uma cena que a dá e outra que chega perto |
| `conquistas.vitoria` | As que a partida de 350 pontos dá, e as que não pode dar |
| `conquistas.arquivo`, `conquistas.documentado` | Regras mudadas e erradas, e `CONQUISTAS.md` em dia |
| `memoria.registro` | 12 chats aleatórios: o diário e as conquistas são os mesmos ao vivo, ao reabrir, e sem as linhas `conquista` |
| `memoria.esquecer`, `memoria.nomes` | O nome, o identificador e os textos somem de todos os arquivos, e a partida volta igual |
| `memoria.vestigios` | Quem pode escrever, aprovação, achado único, e a sorte do jogo intacta |
| `memoria.campanhas`, `memoria.anuncios` | Trocar e retomar; o que é anunciado, e uma vez só |
| `roteiro.*` | Transmissões curtas: modos, empates, moderação, fins de jogo |

Os testes `twitch` não usam a internet. `tests/twitch/fake.cpp` é uma Twitch simulada, escrita
a partir da documentação oficial, que recusa e acusa pedidos fora das regras:

| Teste | Casos |
|---|---|
| `eventos`, `textos`, `caixa`, `horas` | Leitura dos eventos, uma linha por texto, ritmo de envio |
| `conexao`, `quedas-*` | 60 conexões com falhas sorteadas: volta sempre, sem repetir eventos |
| `eco-*` | O eco antes, depois, nunca ou sem resposta: nada do que o jogo diz vira comando |
| `login`, `renovacao`, `revogacao` | Código vencido, chave vencida no meio do jogo, autorização retirada |
| `queda`, `reconexao`, `mudo` | Queda na votação, troca de servidor, conexão que para sem avisar |
| `partida`, `moderacao`, `idade`, `recusas`, `outro` | Transmissões curtas |
| `programa`, `programa-hud` | O executável, do login ao fim, sem e com o HUD, e `--verificar` com a Twitch no ar e fora dele |

Em todos, nenhuma chave pode aparecer no terminal nem no registro.

Os testes `hud`:

| Teste | Casos |
|---|---|
| `segredo-*` | 60 situações com 40 partidas cada, de estado oculto sorteado, que recebem as mesmas ordens. Enquanto a tela é a mesma, o que o HUD publica precisa ser idêntico |
| `trafego` | Uma transmissão agitada, lida como o navegador lê: nada fora do formato previsto |
| `nomes` | Mesmo texto, mesmo nome e mesma imagem; textos diferentes, imagens diferentes |
| `cena` | 40 partidas pela caverna toda: inventário, lâmpada e lugar iguais aos do jogo |
| `historia` | Desfazer e retomar dão a mesma cena e o mesmo mapa |
| `mapa`, `aparencia` | Regras do mapa, e o que a aparência recusa |
| `midia` | Camadas, variantes e manifestos errados; imagem, som e tema trocados com o servidor no ar |
| `diario` | O diário ao vivo e o lido do arquivo são iguais; sem identificadores nem textos por aprovar |
| `servidor` | Chave, outros sites, caminhos para fora da pasta, excesso de conexões |
| `programa` | Jogar, retomar e reproduzir sem alterar o registro |
| `navegador` | As páginas no Chromium: seis temas, dois formatos, fundo transparente, painel, editor do mapa pelo teclado, arquivos trocados, sons, página só de texto e nomes hostis. Pulado sem Node.js e Playwright |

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

- **Sessões longas:** 200 mil, com 11,3 milhões de linhas, sem divergência. Em português,
  60 mil, com 5,3 milhões de linhas, também sem divergência.
- **Defeitos de propósito:** 960 alterações de um operador, número ou desvio nas
  regras, uma por vez, em três rodadas sorteadas (pode haver repetições entre elas). Os testes diferenciais acusaram 858; 5 não
  compilaram e 97 passaram. As lacunas de teste encontradas entre as 97 viraram
  roteiros. As demais foram lidas, e não injetadas de novo: na maioria não mudam o
  comportamento (um limite que nunca é atingido) ou estão em ramos de estado
  impossível.
- **Defeitos de propósito no tradutor:** todas as 238 alterações possíveis do mesmo
  tipo em `lexicon.c`, uma por vez. Os testes acusaram 191. As outras 47 foram lidas:
  mudam folgas de memória, limites que nenhum texto atinge ou o espaçamento da lista.
- **Linhas não alcançadas** pelos testes diferenciais: erros internos, chamadas
  fora de hora e recusa de arquivos. As duas últimas são cobertas por `nucleo`.
