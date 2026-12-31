# Adventure BR + Twitch: auditoria, arquitetura e plano por etapas

## 1. Contexto

O repositório é um fork de `troglobit/adventure` v4.2: C com autotools, cerca de 3.500 linhas de código, 140 locais, 306 palavras e 201 mensagens. O objetivo é ter o jogo em português do Brasil, jogável pelo chat da Twitch, com HUD para OBS, **sem perder a equivalência com o original**.

A auditoria mudou o ponto de partida. A versão atual tem falhas fatais em jogadas comuns, então "traduzir preservando tudo" preservaria também os travamentos.

**Decisões já tomadas por você**

| Tema | Decisão |
|---|---|
| Regras | Dois perfis: `corrigido` (padrão) e `legado` (referência dos testes). Cada correção é uma chave individual |
| HUD e painel | Páginas web servidas em localhost, capturadas no OBS como Fonte de Navegador |
| Linguagem | Núcleo em C puro sem dependências; auxiliares em C++20 |
| Tradução | Clássica, com "você", e **palavras mágicas substituídas** (aprovadas, seção 5.2) |
| Twitch | Aplicativo "Adventure BR" já registrado (seção 6.1) |

> Plano aprovado antes da implementação. Os números da auditoria foram depois
> verificados na prática; em caso de diferença, vale [AUDITORIA.md](AUDITORIA.md).

## 2. Auditoria do código original

Método: leitura integral dos `.c` e `.h`, mais modelagem em memória do mapa, do vocabulário e do comando `back`. Nada foi compilado ainda. Reproduzir cada item na prática é o primeiro entregável (Etapa 0), em `docs/AUDITORIA.md`.

**Tratamento:** **C** = corrigir no perfil `corrigido` (o `legado` mantém); **P** = preservar nos dois; **S** = resolver na estrutura, sem efeito nas regras.

### 2.1 Falhas fatais e memória inválida

| ID | Achado | Onde | Trat. |
|---|---|---|---|
| A01 | Local 140 (máquina de vendas): qualquer movimento encerra com "Fatal error 42", pois o teste usa `loc >= cavesz` | `database.c` `gettrav` | C |
| A02 | `cond[140]` e `visited[140]` são acessados com `MAXLOC` = 140 (fora do vetor) | `advent.h`, `turn.c` | S |
| A03 | `back`: `copytrv` não avança os ponteiros e a tabela de viagem é sobrescrita pela do vizinho. Em 422 passagens comuns: 235 corretas, 94 vão ao lugar errado, 48 são fatais, 45 têm outro resultado | `turn.c` `goback`, `copytrv` | C |
| A04 | `look` com um anão que já estava ao lado leva a `loc = 0`; o movimento seguinte é fatal | `turn.c` `turn` + `domove` | C |
| A05 | `log <objeto presente>` encerra com "Fatal error 39" | `verb.c` `actspk` | C |
| A06 | `load` não valida o arquivo; arquivo corrompido gera índices inválidos e uma leitura parcial deixa estado misto | `advent.c` `restore` | S |
| A07 | Save é um despejo de `int` em modo texto: corrompe no Windows e depende da arquitetura. Não guarda o gerador aleatório | `advent.c` | S |
| A08 | Depende de `-funsigned-char`; sem isso, mensagens acima de 127 quebram | `Makefile.am`, `actspk` | S |

### 2.2 Defeitos que afetam o jogo

| ID | Achado | Trat. |
|---|---|---|
| B01 | `fee fie foe foo` nunca funciona. A busca binária dupla encontra a entrada errada: `fee` imprime a tela de boas-vindas, `fie` fala de um anão, `foe` diz "Nothing happens" | C |
| B02 | Especiarias presas (`fixed[63] = -1`) e corrente solta: índices trocados. Com B01, o máximo real fica abaixo de 350 (estimativa: 326) | C |
| B03 | `plant` resolve para o objeto 25 (planta fantasma), então "take plant" no poço responde "I see no plant here". Só `beans` funciona | C |
| B04 | `say X` só funciona com as chaves presentes, porque usa o objeto 1 como marcador | C |
| B05 | Abrir a ostra recoloca a pérola no local 105, mesmo já guardada na casa | C |
| B06 | Ao fechar a caverna, o jogador vai ao depósito sem receber a descrição | C |
| B07 | Líquido na garrafa ao fechar deixa `holding` em -1 (carrega 8 itens) | C |
| B08 | Zona livre do pirata deslocada: 53, 55 e 57 em vez de 54, 56 e 58 | C |
| B09 | `steps` é sempre lida como objeto, nunca como movimento, embora o mapa tenha passagens para ela | P |
| B10 | Falha ao restaurar com `-r` começa o jogo com 100 turnos de lâmpada | C |
| B11 | Semente fixa (`srand(511)`): toda partida tem a mesma sorte. Usa `rand()` da libc, que muda entre sistemas | C (semente por expedição) / S (gerador próprio) |
| B12 | ">$<" aparece na tela no local 31; mensagem 136 (anões acordados) nunca é exibida | C |
| B13 | Escuro + acender a lâmpada descreve o local, mas não lista os objetos | P |
| B14 | Esmeralda é largada em silêncio ao tentar levá-la por `plover`, e o jogador não se move | P (com evento) |
| B15 | `downstream` anda rio acima (achado na Etapa 3, ao traduzir) | C |

### 2.3 Peculiaridades não documentadas

Todas **P**, salvo indicação.

- **Instruções mudam a dificuldade:** responder "sim" no início dá 1000 turnos de lâmpada; "não", 330. O texto não avisa.
- **Qualquer resposta que não comece com `n` vale "sim"**, inclusive vazio. No `corrigido`, a pergunta é refeita se a resposta não for reconhecida.
- **Palavra desconhecida consome um número aleatório** (`rand() % 3`), mas não gasta turno. `score` e `inventory` gastam.
- `turns` conta mudanças de local, não comandos.
- Anões agem a cada comando, não só ao andar, e se movem por sorteio entre os locais 15 e 120. Podem atacar até no depósito final.
- Com anão ativo por perto, qualquer objeto ausente vira "anão" ("take gold" tenta pegar o anão).
- O pirata avalia tesouros pelo local **anterior** do jogador.
- `drop` não confirma nada; o acerto do machado é de 33%.
- `examine`, `describe` e `touch` são `look`; `turn` é andar; `free` é largar.
- `help help` lista todo o vocabulário, **inclusive as palavras mágicas**. Bloqueado por padrão na Twitch.
- Linhas com mais de 79 caracteres viram dois comandos; palavras com mais de 19 transbordam para a segunda.
- A ostra diz custar 10 pontos, mas nada é descontado.
- Fim normal sai com código 255; fim de entrada (EOF) sai com 0 sem salvar.
- `/` e `#` são separadores nos arquivos de texto. Um "N/S" num texto de objeto quebraria o jogo. **S**: novo formato por chaves.

### 2.4 Documentação × implementação

| Documentação diz | Código faz | Proposta |
|---|---|---|
| Só as 5 primeiras letras contam | Compara a palavra inteira | Texto em português descreve o comportamento real |
| Há dicas que custam pontos | Sistema de dicas não existe (25 mensagens nunca usadas) | Preservar; dicas viram melhoria futura |
| `brief`, `hours` e `read` sozinho funcionam | "not implemented yet" | `corrigido`: respostas próprias, sem jargão técnico |
| "take inventory" é aceito | "bad grammar..." | Aceitar em português |
| `-d` três vezes (comentário) | Duas bastam; ausente no manual | Documentar |
| Mapa e manual citam versões OS/2 | — | Reescrever a documentação |

Diferenças prováveis em relação ao Fortran de 1977 (vulcão sem luz própria, machado menos eficaz) serão anotadas como "a confirmar" e **não** alteradas: a referência é este repositório.

## 3. Arquitetura

```
 stdin ─┐
 Twitch ├─► host (C++20) ─► intenção ─► advent_core (C) ─► eventos + textos
 simul. ┘     │ votação, permissões          sem E/S, sem globais,      │
              │ diário, campanhas            sem relógio, sem exit()     │
              └────────── filtro de visibilidade ◄──────────────────────┘
                                   │
                    HUD público (/hud)   painel (/painel, com token)
```

### 3.1 Núcleo (`advent_core`, C11)

- Todo o estado em `struct adv_game`: sem globais, `exit()`, `printf` ou `stdin`.
- **Máquina de estados em vez de leitura bloqueante.** `adv_submit()` recebe uma entrada e roda até precisar da próxima. As perguntas de `yes()` (instruções, ressurreição, desistência, dragão, ostra) viram estados explícitos com tipo próprio.
- Gerador aleatório próprio, compatível com o da glibc, guardado no estado. Mesma sequência no Windows e no Linux.
- Principais funções: `adv_init`, `adv_parse` (pura, não altera nada), `adv_submit`, `adv_pending`, `adv_snapshot`/`adv_restore`, `adv_state_hash`.
- As correções **não mudam a ordem de consumo do gerador**. Quando uma delas atua, o núcleo emite `fix_applied(ID)`, e o teste sabe exatamente onde a divergência é esperada.

### 3.2 Eventos estruturados

Emitidos na origem, com identificadores estáveis e sem texto traduzido: `location_entered`, `location_described{longa|curta|escuro}`, `object_seen/taken/dropped/state_changed`, `message{id}`, `dwarf_*`, `pirate_*`, `lamp_*`, `cave_closing/closed`, `question_opened/answered`, `death`, `resurrected`, `score_shown`, `game_ended{motivo}`, `fix_applied`.

Cada evento traz **visibilidade**: `publico` (o texto já revelou) ou `interno` (posição de anões, contadores, número do local). O filtro fica no servidor, então o dado oculto nunca chega ao navegador.

### 3.3 Fins de jogo

| Motivo | Classe | Ação na Twitch |
|---|---|---|
| Vitória (explosão certa, bônus 45) | Bom | Celebração e resumo |
| Lava; explosão sobre si; anões acordados; morte com a caverna fechando | Ruim | Propõe reinício |
| Recusou ressurreição; terceira morte | Ruim | Propõe reinício |
| Lâmpada esgotada do lado de fora | Ruim | Propõe reinício |
| Desistência confirmada | Neutro | Propõe reinício |
| Salvamento, encerramento do programa, erro interno | Não é fim | Retomada ou recuperação |

### 3.4 Host (`advent_host`, C++20)

- **Fonte da verdade: registro sequencial** (JSONL) por expedição, com semente, perfil, versão e cada entrada aceita, gravado antes de responder. Diário, reprodução, recuperação, recapitulação e conquistas derivam dele.
- Instantâneo periódico com gravação atômica. Recuperar = último instantâneo + reexecução do restante, conferindo o hash do estado.
- Na Etapa 4, o instantâneo passou a ser uma linha do próprio registro: um arquivo só, sem
  dois lados para ficarem diferentes. A recuperação repete o registro inteiro, que leva
  milissegundos, e só usa um instantâneo se as regras mudaram. Veja [SESSAO.md](SESSAO.md).
- Relógio injetável: testes de votação rodam sem esperar tempo real.
- Comandos `!` do bot, votos e períodos ociosos nunca chegam ao núcleo. Palavra desconhecida é barrada antes, o que evita consumir o gerador.

### 3.5 Alternativas consideradas

| Tema | Escolha | Descartado e por quê |
|---|---|---|
| Separar o núcleo | Máquina de estados | Thread ou processo com pipe: menos mudança, mas mantém `exit()`, globais e interpretação de texto |
| Tradução | Núcleo recebe intenções | Trocar só os textos: a comparação exata de palavras e a busca dupla (B01) quebrariam com sinônimos |
| Oráculo dos testes | Código original congelado, compilado à parte | Gravar saídas esperadas: não cobre sequências geradas |
| HUD | Web com SSE + POST | Qt e SDL3 (sua decisão); WebSocket no HUD não traz ganho aqui |
| Twitch | EventSub por WebSocket + API de envio | IRC: ainda existe, mas a Twitch publica guia de migração. Fica possível atrás da interface `ChatSource` |
| Login na Twitch | Device Code, cliente público | Segredo de cliente num executável distribuído seria exposto |
| Persistência | JSONL | SQLite: mais uma dependência sem necessidade no volume previsto |

Referências: [migração do IRC](https://dev.twitch.tv/docs/chat/irc-migration/), [autenticação do chat](https://dev.twitch.tv/docs/chat/authenticating/), [tokens OAuth](https://dev.twitch.tv/docs/authentication/getting-tokens-oauth/), [OBS Browser Source](https://obsproject.com/kb/browser-source).

**Dependências** (só dos auxiliares, versões fixadas, baixadas ou do sistema): nlohmann/json, cpp-httplib e OpenSSL (só Twitch). A cpp-httplib passou a ter WebSocket, o que dispensou a IXWebSocket, e os testes não precisaram do doctest. Manutenção e licenças serão conferidas na etapa em que cada uma entrar.

## 4. Organização do repositório

```
CMakeLists.txt  CMakePresets.json  cmake/
legacy/              original congelado (oráculo); só compila com testes
core/                include/advent/*.h, src/ (motor, mapa, parser, eventos)
data/lang/{en,pt_BR} textos.txt, lexico.txt, glossario.md
data/world/          locais e objetos: IDs estáveis e classes de equivalência
data/conquistas.json regras das conquistas (seção 7.1)
apps/cli  apps/twitch  apps/hud  apps/chatsim
host/                sessão, votação, diário, campanhas, mapa, conquistas
web/hud  web/painel  HTML/CSS/JS sem etapa de build
assets/              img/, som/, temas/, manifest.json
tools/               advtextc (textos→C), gerador de placeholders, relatórios
tests/               unit/, differential/, lexico/, text/, e2e/, fuzz/
docs/                AUDITORIA, ARQUITETURA, TRADUCAO, VOCABULARIO, STREAMER
```

| Alvo | Função | Opção CMake |
|---|---|---|
| `advent_core`, `advent` | Núcleo e terminal (`--lang`, `--rules`) | sempre |
| `advent-hud` | Partida local com HUD, ou reprodução | `ADVENT_BUILD_HUD` |
| `advent-twitch` | Partida pelo chat (`--hud` liga o HUD no mesmo processo) | `ADVENT_BUILD_TWITCH` |
| `advent-chatsim` | Simulador de chat, interativo ou por roteiro | `ADVENT_BUILD_HOST` |

Os arquivos de autotools saem quando o CMake atingir paridade (`BUILTIN`, `SAVEDIR`, instalação, `.desktop`, manual). `debian/`, `Dockerfile` e os workflows passam a usar CMake. `doc/map.jpg` não será reaproveitado no HUD: revela o mapa e é de terceiros.

## 5. Tradução e parser

### 5.1 Fluxo do parser

UTF-8 válido → minúsculas e remoção de acentos → separação em palavras → expressões compostas → remoção opcional de artigos e preposições → léxico → **conceito** → código original → gramática original de duas palavras.

- Cada conceito do original tem ao menos uma forma em português. Conceitos distintos no original nunca se fundem.
- Flexões aceitas: infinitivo, imperativo e presente ("pegar", "pegue", "pega").
- Abreviações: lista curada e prefixo único com 4+ letras. Prefixos **nunca** completam nem sugerem palavras mágicas.
- O teste de vocabulário falha se surgir colisão não declarada e gera `docs/VOCABULARIO.md`.

**Colisões já identificadas**

| Entrada | Conflito | Regra |
|---|---|---|
| `o` | oeste × artigo | Sozinho = oeste; antes de palavra = artigo |
| `n`, `s` | norte/sul × não/sim | Decide o tipo de pergunta aberta |
| `no`, `se` | noroeste/sudeste × "no", "se" | Sozinho = direção; antes de palavra = descartado |
| `l` | leste × `look` do inglês | Leste em português |
| `subir` | `up` × `climb` (destinos diferentes no poço) | Com planta = escalar; sozinho = cima |
| `carregar` | pegar × carregar jogo | Pegar; jogo usa "restaurar" ou "retomar" |
| `sair` | mover para fora × encerrar | Sempre mover; encerrar é "desistir" |
| `nada` | "nothing" × nadar | Sozinho = "nothing"; nadar exige "nadar" ou "nade" |
| `corrente` | corrente de ouro × correnteza | Corrente = objeto; água = "correnteza" ou "riacho" |
| `tapete` | tapete persa × carpete/musgo | Tapete = tesouro; "carpete" e "musgo" à parte |
| `concha` | sala das conchas × molusco/ostra | Concha = lugar |
| rachadura, fissura, fresta, abismo | `crack`, `fissure`, `slit`, `chasm` | Um termo fixo para cada |

Mensagens que repetem a palavra digitada ("I see no X here") usam a forma do jogador e concordância vinda do léxico.

**Na Etapa 3, o conceito virou a própria palavra em inglês:** o núcleo continua
recebendo as linhas do original, e o léxico só as troca. Isso dispensou uma segunda
gramática. A situação atual está em [ARQUITETURA.md](ARQUITETURA.md#português).

### 5.2 Palavras mágicas (aprovadas)

| Original | Em português | Motivo |
|---|---|---|
| XYZZY | **XAZZU** | Sem sentido e não adivinhável, como o original |
| PLUGH (voz cavernosa) | **PLUFT** | Som de fantasma, familiar ao público brasileiro |
| PLOVER | **TARAMBOLA** | É a mesma ave; mantém a pista "do tamanho de um ovo de tarambola" |
| FEE FIE FOE FOO {sic} | **FI FA FO FU** {sic} | Mantém quatro passos e a armadilha (`FUM` no lugar de `FU`) |
| Y2 | **Y2** | É marca de local, não palavra mágica |
| abracadabra, shazam, sésamo... | abracadabra, shazam, abre-te sésamo, pirlimpimpim | "Palavra mágica velha e gasta" |

As originais (`xyzzy`, `plugh`...) respondem como "velhas e gastas" por padrão; uma opção permite aceitá-las.

### 5.3 Medidas

Conversões fixas no glossário: 2 pol → 5 cm; 8 pol → 20 cm; 1 pé → 30 cm; 2 pés → 60 cm; 3 pés → 1 m; 5 pés → 1,5 m; 6 pés → 2 m; 8 pés → 2,5 m; 10 pés → 3 m; 12 pés → 4 m; 15 pés → 5 m; 20 pés → 6 m; 25 pés → 8 m; 30 pés → 9 m; 50 pés → 15 m; 100 pés → 30 m. Grade 3x3 → 1 m x 1 m. A mesma medida recebe sempre o mesmo valor.

### 5.4 Identidade e diferença entre descrições

- Tabela de classes gerada do original: 14 salas "all alike" idênticas; 119 a 121 idênticas; 11 variações "all different" distintas entre si; 5/6 e 35/110 iguais **só** na descrição curta.
- Diferenças acidentais (ponto final em "Dead end", "paralled") são unificadas e registradas como tal.
- Um teste exige: iguais no original ⇔ iguais em português. As 11 variações usam combinações próprias de "labirinto", "pequeno", "passagens" e "sinuosas/retorcidas/tortuosas".
- **A mesma regra vale para imagem, som e nome no HUD:** a mídia depende do *texto exibido*, nunca do número do local.

## 6. Twitch: sessão e votação

| Área | Proposta |
|---|---|
| Modos | Democracia, execução direta, rodízio, controle temporário por sorteio, escolha do streamer |
| Votos | Agrupados por intenção ("n", "norte" e "ir para o norte" somam); um voto por pessoa, alterável até o fim da rodada |
| Desempate | Primeiro a atingir (padrão), sorteio registrado, streamer, nova rodada ou nenhuma ação |
| Spam | Limite por pessoa, mensagens repetidas, tamanho máximo, conta nova; mensagens excedentes são ignoradas |
| Permissões | Streamer > moderador > VIP > inscrito > todos, por comando |
| Intervenção | Pausar, vetar, forçar, desfazer (volta a um instantâneo, com registro), bloquear pessoa ou palavra |
| Moderação | Mensagem apagada no chat cancela o voto. `dizer X` só ecoa palavras do léxico, por padrão |

**Perguntas e atos especiais têm fluxo próprio**, fora da votação comum:

| Situação | Tratamento padrão |
|---|---|
| Sim/não do jogo (dragão, ostra, instruções) | Rodada só com "sim" e "não"; sem voto, prorroga |
| Informação adicional ("Pegar o quê?") | Rodada comum com sugestão de completar a frase |
| Ressurreição | Rodada mais longa, com aviso do número de mortes |
| Desistência | Maioria de 2/3 **e** confirmação do streamer |
| Salvamento | Instantâneo sem encerrar a partida |
| Encerramento / reinício | Só streamer, ou votação que ele abrir |

### 6.1 Aplicativo e login

| Item | Valor |
|---|---|
| Aplicativo | Adventure BR |
| Client ID | `o30lshm0ryj0e3q56ibg9foms2rzw8` |
| URL de redirecionamento | `http://localhost:9134/` |
| Conta que fala no chat | A própria conta do canal |
| Permissões pedidas | `user:read:chat` e `user:write:chat`; as de moderação só se o recurso for ligado |

- **Uma conta só para ler e falar:** basta uma autorização. Em troca, as mensagens do jogo e as que você digita chegam com o mesmo autor. O programa reconhece as próprias pelo ID devolvido no envio, com um prefixo fixo ("🕯️") como reserva, e as ignora. As suas continuam valendo como voto e como comando de streamer.
- **Teste obrigatório da Etapa 5:** nenhuma mensagem do jogo pode virar voto ou comando, mesmo que o eco chegue antes da resposta do envio ou após uma reconexão.
- O canal é configuração, não fica fixo no código.
- **Login por Device Code:** o programa mostra um código e um endereço, e você autoriza no navegador. Funciona também sem interface gráfica.
- Esse fluxo não usa a URL de redirecionamento. Ela fica reservada para o login direto pelo navegador (código de autorização com PKCE), alternativa a implementar só se o Device Code se mostrar incômodo.
- **Porta 9134** passa a ser a padrão do servidor local: `http://localhost:9134/hud` e `/painel`. A raiz `/` fica livre para o retorno do login. Se a porta mudar, só o login por navegador é afetado.
- O Client ID é público e vai como valor padrão de configuração, substituível por quem fizer um fork. **Nenhum segredo de cliente** será pedido, usado ou gravado.
- Os tokens ficam na pasta de configuração do usuário, com permissão restrita, e nunca aparecem em registros, diário ou HUD. O token de renovação é de uso único, então o novo é gravado de forma atômica antes de ser usado.

## 7. HUD, mapa, mídia e memória

- **HUD:** cena, texto, inventário, mapa, votação com tempo, participantes e legendas. Layouts 16:9 e 9:16, componentes arrastáveis pelo painel, temas em CSS, fundo transparente opcional.
- **Sem revelações:** a lâmpada aparece como "acesa", "fraca" ou "apagada", e a pontuação é a última consultada. Valores exatos, identidade real das salas e saídas não testadas são **auxílios desligados por padrão**.
- **Cartografia:** manual, assistida e automática. Arestas são dirigidas e guardam a palavra usada e cada resultado observado, o que cobre mão única, laços, distâncias impossíveis e passagens condicionais. Salas idênticas criam nós "talvez a mesma", unidos só por jogadores.
- **Anotações:** `!nome`, `!nota`, `!marcar`, `!lembrar` (repete descrição já vista). Gratuitas e moderáveis.
- **Imagens:** (na Etapa 6, uma por lugar e por objeto, ligada pelo nome do arquivo; ver [HUD.md](HUD.md). O que segue é da Etapa 7.) `manifest.json` liga IDs estáveis a camadas (fundo, estado, objetos, escuridão) com transparência e variantes. Trocar o arquivo atualiza o HUD sem recompilar. Placeholders em SVG para todos os 140 locais; **os idênticos compartilham o mesmo arquivo**, cerca de 113 no total.
- **Som:** efeitos, música e ambiente com volumes separados, legendas e placeholders sintetizados por ferramenta própria.
- **Diário, campanhas e recapitulação:** derivados do registro sequencial. Guarda ID e nome público do participante, com retenção configurável e `!esquecer` para anonimizar.
- **Conquistas:** regras em dados sobre eventos, individuais e coletivas, sem tocar na pontuação do jogo. Lista na seção 7.1.
- **Vestígios de expedições (opcional, desligado):** epitáfios e últimas palavras no local da morte. Exigem aprovação do streamer, usam sorteio próprio e não aparecem em salas idênticas, onde serviriam de marco.
- **Acessibilidade:** tamanho de fonte, alto contraste, movimento reduzido, legendas, HTML semântico com regiões anunciáveis e modo texto linear no terminal.
- **Segurança:** servidor só em 127.0.0.1, painel com token e checagem de origem, todo texto do chat escapado, credenciais fora do repositório e dos registros.

### 7.1 Conquistas sugeridas

**I** = individual (só quem cumpriu a condição), **C** = coletiva (todos que participaram da expedição). 🔒 = secreta: nome e condição só aparecem depois de obtida, para não entregar enigmas. Os números são valores iniciais, configuráveis.

**Suas sugestões, com a condição verificável**

| Conquista | Tipo | Condição |
|---|---|---|
| **Confia em mim** | I | Uma ação sugerida por apenas uma pessoa vence e resulta em descoberta (local, tesouro ou palavra mágica inéditos na expedição) |
| **Democracia funciona** | C | Uma votação unânime, com 3 ou mais votos, resulta em morte naquela mesma ação |
| **Já estivemos aqui?** | C | Fazer o mesmo percurso circular (3 ou mais passagens, voltando ao início) 3 vezes seguidas |
| **Cartógrafo** | I | Votar na ação vencedora que levou a 25 locais inéditos. Salas idênticas contam como uma só |
| **Prometeu e cumpriu** | I | Ser a primeira pessoa a sugerir a ação vencedora que revela um tesouro |
| **Medo do escuro** | C | Passar 40 comandos seguidos sem entrar na parte escura da caverna |
| **Isso estava escrito?** 🔒 | C | Usar com efeito, pela primeira vez, uma palavra mágica já vista ou ouvida na expedição |
| **De novo não** | C | Morrer pela mesma causa em duas expedições consecutivas da campanha |

**Exploração e enigmas**

| Conquista | Tipo | Condição |
|---|---|---|
| **Com licença** | C | Entrar na caverna pela primeira vez |
| **Faça-se a luz** | C | Acender a lâmpada estando no escuro |
| **Passarinho valente** 🔒 | C | Afugentar a cobra |
| **De mãos vazias** 🔒 | C | Vencer o dragão |
| **Pedágio** 🔒 | C | Atravessar a ponte do troll |
| **Amigo urso** 🔒 | C | Ser seguido pelo urso |
| **Jardineiro** 🔒 | C | Fazer a planta chegar ao tamanho máximo |
| **Primeira pepita** | C | Deixar o primeiro tesouro dentro da casa |
| **Colecionador** | C | Deixar 5 tesouros na casa em uma mesma expedição |
| **Nada ficou para trás** 🔒 | C | Deixar todos os tesouros na casa |
| **Hora de fechar** 🔒 | C | Ouvir o aviso de fechamento da caverna |
| **Pôr do sol** 🔒 | C | Alcançar o final de vitória |

**Desastres**

| Conquista | Tipo | Condição |
|---|---|---|
| **Olha o degrau** | C | Cair em um poço por andar no escuro |
| **Mira de anão** | C | Morrer pela faca de um anão |
| **Peso máximo** 🔒 | C | Derrubar a ponte com o urso |
| **Tesouro alheio** | C | Ser roubado pelo pirata |
| **Delicadeza** | C | Quebrar o vaso |
| **Sem pilha** | C | Ficar sem lâmpada |
| **Fumaça laranja** | C | Ser ressuscitado |
| **Expedição relâmpago** | C | Terminar em um final ruim em menos de 30 comandos |

**Chat e comunidade**

| Conquista | Tipo | Condição |
|---|---|---|
| **Primeiros passos** | I | Votar pela primeira vez |
| **Voz do povo** | I | Votar na ação vencedora em 10 rodadas seguidas |
| **Do contra** | I | Votar em ações perdedoras em 10 rodadas seguidas |
| **Mudei de ideia** | I | Trocar o voto e, com isso, mudar o resultado da rodada |
| **Voto de minerva** | I | Dar o voto que decide a rodada por diferença de 1 |
| **No fio da navalha** | C | Três empates seguidos |
| **Fala que eu te escuto** | I | Controlar o jogo por sorteio e fazer uma descoberta |
| **Veterano** | I | Participar de 5 expedições |
| **Memória boa** | I | Escrever 10 anotações ou nomes aceitos no mapa |
| **Lendo as paredes** | I | Ter um epitáfio encontrado por outra expedição (exige vestígios ligados) |

**Regras de concessão**

- Usam apenas eventos **públicos**. Uma conquista nunca avisa algo que o texto do jogo ainda não mostrou.
- Cada uma é concedida uma vez por pessoa ou por campanha, conforme o tipo, e registrada no diário com a ação que a causou.
- As que dependem de votos só valem no modo democrático e com pelo menos 3 pessoas votando, salvo **Confia em mim** e **Primeiros passos**.
- Votos anulados, pessoas bloqueadas e ações forçadas pelo streamer não contam. Ao desfazer uma ação, o progresso volta, mas a conquista já anunciada permanece.
- Reproduzir uma partida gera a mesma lista, sem concedê-las de novo.
- Definidas em `data/conquistas.json` (ID estável, nome, texto, tipo, segredo, condição e limites). Dá para editar, desativar ou criar outras combinando os eventos existentes, sem recompilar.
- **Teste:** para cada conquista, um roteiro que a concede e outro que chega perto sem conceder.

## 8. Testes de equivalência

1. **Oráculo:** `legacy/` compilado sem editar a lógica. Uma camada de cabeçalho intercepta entrada, saída, `rand` e `exit`, e copia as variáveis globais a cada pedido de comando. Um patch mínimo e documentado apenas dá memória válida a A02 e A03.
2. **Três execuções paralelas:** oráculo em inglês × núcleo novo em inglês (`legado`) × núcleo novo em português (`legado`).
3. **Comparação após cada ação:** local, inventário, objetos, `prop`, pontuação, relógios, anões, pirata, gerador, pergunta aberta e fim de jogo.
4. **Sequências:** roteiros escritos (vitória, cada morte, cada fim), cobertura das 740 entradas do mapa e de todo verbo × objeto, e geração aleatória com redução automática da falha.
5. **`corrigido` × `legado`:** iguais até o primeiro `fix_applied`; cada correção tem teste próprio.
6. **Demais:** léxico, classes de texto, medidas, fuzzing do parser e do save, votação com relógio simulado e ponta a ponta com o simulador.

## 9. Etapas

Cada etapa termina com CTest verde no Linux (gcc e clang) e no Windows, commit e push em `claude/gracious-darwin-p66qt9`. PR só se você pedir. **E** = essencial, **M** = melhoria posterior.

| # | Etapa | Entregáveis | Aceite | Depende | Risco principal |
|---|---|---|---|---|---|
| 0 **E** | Base e auditoria | CMake do original, `legacy/`, `docs/AUDITORIA.md` com reprodução de cada item, CI | Saída idêntica à do autotools; itens A e B reproduzidos ou retificados | — | Comportamento indefinido varia por compilador |
| 1 **E** | Núcleo separado | `core/`, estado único, máquina de estados, gerador, textos por chave, terminal | Equivalência total em inglês no perfil `legado`; sanitizers limpos | 0 | Retomar corretamente após morte no meio do turno |
| 2 **E** | Eventos, save e correções | Eventos com visibilidade, save versionado, perfil `corrigido`, gravação e reprodução | Reprodução com hash idêntico entre Windows e Linux; partida de 350 pontos possível | 1 | Correção alterar a ordem do gerador |
| 3 **E** | Português | Glossário revisado por você, textos, léxico, parser UTF-8, manual | Diferencial em português sem divergência; zero colisões não declaradas; classes preservadas | 1 (2 em paralelo) | Pistas de enigma perdidas na tradução |
| 4 **E** | Sessão e simulador | `host/`, votação, modos, perguntas especiais, salvamento automático, recuperação, `advent-chatsim` | Queda forçada em qualquer ponto recupera o mesmo estado; votos e `!` não mudam o hash | 2, 3 | Regras de sessão vazarem para o núcleo |
| 5 **E** | Twitch | `advent-twitch`, login, reconexão, envio, moderação, fins de jogo e reinício | Roteiro completo contra servidor simulado; teste real em canal seu | 4 | Mudança de API; tipo de cliente do aplicativo (seção 6.1) |
| 6 **E** | HUD e painel | Servidor, HUD 16:9 e 9:16, painel, placeholders, mapa automático | Nenhum dado interno no tráfego; captura transparente no OBS | 4 | Vazamento de informação |
| 7 **M** | Cartografia completa e mídia | Mapa manual e assistido, anotações, camadas e variantes, som, temas, acessibilidade ampliada | Troca de imagem sem reiniciar; navegação por teclado e leitor de tela | 6 | Complexidade do editor de mapa |
| 8 **M** | Memória da comunidade | Campanhas múltiplas, recapitulação, diário navegável, conquistas, vestígios | Tudo reconstruível a partir do registro; anonimização funciona; as 38 conquistas da seção 7.1 com teste positivo e negativo | 4, 6 | Moderação e privacidade |
| 9 **M** | Distribuição | Pacotes Windows, `.deb` e contêiner; guia do streamer; dicas opcionais | Instalação limpa nos dois sistemas | 5, 6 | Bibliotecas TLS no Windows |

Acessibilidade básica (contraste, fonte, movimento reduzido, legendas) entra já na Etapa 6.

**Arquivos mais afetados no início:** `src/turn.c`, `src/verb.c`, `src/itverb.c`, `src/english.c`, `src/database.c`, `src/advent.c` (viram `core/`, com cópia intacta em `legacy/`); `src/advcave.h` e `src/advword.h` (dados reaproveitados sem alteração de valores); `src/advent[1-4].txt` (base do pacote `en`); `configure.ac`, `Makefile.am`, `.github/workflows/*`, `Dockerfile`, `debian/`.

## 10. Verificação

```bash
cmake --preset dev
cmake --build --preset dev
ctest --preset dev --output-on-failure
```

- **Jogo:** `advent` em português, seguindo o roteiro de `doc/cheat.txt` traduzido até afugentar a cobra.
- **Equivalência:** `ctest -L differential`, com sementes fixas no CI e rodada longa agendada.
- **Chat:** `advent-chatsim --roteiro` reproduz uma live com votos, empate, spam, morte e reinício.
- **HUD:** capturas automáticas nos dois formatos com Chromium e inspeção do tráfego em busca de dados internos.
- **Twitch e OBS reais:** exigem sua conta e sua máquina; farei tudo antes disso com o servidor simulado.

## 11. O que vou precisar de você


- **Etapa 3:** revisar o glossário (nomes de locais e objetos). As palavras mágicas já estão aprovadas.
- **Etapa 5:** confirmar no console da Twitch que o tipo de cliente do "Adventure BR" é **Público**. Se for Confidencial, a renovação do login exigiria um segredo, o que não serve para um programa distribuído.
- **Etapa 5:** autorizar o aplicativo no navegador com a conta do canal de teste.
