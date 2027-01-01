# Guia do streamer

Do download à primeira live. Não é preciso saber programar.

O chat vota no que fazer, e o jogo responde no chat. No OBS aparecem a cena, o mapa, o que
vocês carregam e a votação. Você controla tudo por um painel no navegador.

## 1. Instalar

Os pacotes ficam na página de
[versões](https://github.com/xiluembo/adventure-br-twitch/releases) do projeto.

### Windows 10 ou 11

1. Baixe o arquivo `adventure-br-…-windows-x64.zip`.
2. Clique nele com o botão direito e em **Extrair tudo**. Abrir de dentro do `.zip` não funciona.
3. Na pasta extraída, abra **Verificar**.

O Windows pode dizer que protegeu o computador, porque o programa não tem assinatura digital.
Se você baixou do endereço acima, clique em **Mais informações** e em **Executar assim mesmo**.

### Debian 12, Ubuntu 24.04, ou mais novos

Baixe os dois arquivos `.deb`. Na pasta deles:

```bash
sudo apt install ./advent_*.deb ./adventure-br_*.deb
```

```bash
advent-twitch --verificar --hud
```

O pacote é para computadores de 64 bits comuns (amd64).

### Contêiner

Para quem já usa o Docker, em um servidor ou em outro sistema:

```bash
docker run -it --rm -v adventure-br:/dados -p 127.0.0.1:9134:9134 ghcr.io/xiluembo/adventure-twitch
```

As partidas e o login ficam no volume `adventure-br`. **Mantenha o `127.0.0.1`:** sem ele, as
páginas ficam abertas para a sua rede.

## 2. Verificar

**Verificar** testa tudo de que o jogo precisa e não escreve nada no chat:

| Se falhar | O que fazer |
|---|---|
| Gravar na pasta das expedições | O disco está cheio, ou outro programa protege a pasta. Escolha outra com `--pasta` |
| Páginas para o OBS | O jogo já está aberto, ou outro programa usa a porta 9134. Feche-o, ou use `--porta 9135` |
| Login da Twitch, API da Twitch | Sem internet, ou um antivírus ou firewall barrou o programa. Confira também a data do computador |
| Eventos do chat | O mesmo. Algumas redes de empresa e de escola barram só este |

## 3. Ensaiar

Abra **Ensaiar sem a Twitch** (no Linux, `advent-chatsim --hud --pessoas 8`). Um chat de
mentira joga sozinho, e você pode arrumar o OBS sem pressa. Para fechar, escreva `@sair`.

Ao abrir, o programa mostra os endereços das páginas. No OBS:

1. Adicione uma **Fonte de navegador** com `http://localhost:9134/hud`, 1920 x 1080.
2. Para o vertical, use `http://localhost:9134/hud?formato=vertical`, 1080 x 1920.
3. Marque **Controlar áudio via OBS** para regular os sons por lá.

Abra no seu navegador o endereço do **painel**, que termina com `#` e uma chave. Nele você
muda o tema, o tamanho e a posição de cada quadro, e o volume.

> **Não mostre na live** o terminal nem o endereço do painel: quem tiver a chave, neste
> computador, controla o jogo.

## 4. Entrar na Twitch

Abra **Jogar na Twitch** (no Linux, `advent-twitch --hud`).

1. O programa mostra um endereço e um código.
2. Abra o endereço, entre com a conta que vai falar no chat e confira o código.
3. O jogo começa no canal dessa conta. Nas próximas vezes, ele entra sozinho.

O programa só pede para ler e escrever no chat, e nunca vê a sua senha. Para falar por outra
conta, entre com ela e use `--canal <o seu canal>`. É preciso que ela possa escrever nele.

O ensaio e a live usam a mesma pasta. Para a live começar do zero, use `!reiniciar`.

## 5. Na live

O chat escreve o que quer fazer: `norte`, `pegar lâmpada`, `entrar na casa`. A cada 20
segundos, o mais votado acontece. `!ajuda` explica o resto.

O que mais serve para você, no painel ou no chat:

| Quero | Faça |
|---|---|
| Parar um pouco | `!pausar` e `!continuar` |
| Votações mais longas | `!tempo 40` |
| Fazer algo agora | `!forcar norte` |
| Voltar atrás | `!desfazer` |
| Trocar votação por fila ou sorteio | `!modo rodizio`, `!modo sorteio` |
| Tirar alguém do jogo | `!bloquear nome` |
| Ajudar um chat perdido | `!dicas`, e então qualquer um pode usar `!dica` |
| Outra história, sem perder esta | `!campanha nova Sexta à noite` |
| Começar de novo | `!reiniciar` |

Se a conexão cair, o relógio do jogo para e ele volta sozinho. Se o programa ou o computador
fechar, abra de novo: a partida continua do mesmo ponto.

Todos os comandos e modos estão em [SESSAO.md](SESSAO.md). Os textos do chat passam pela
moderação do seu canal: mensagem apagada, ou de alguém banido, perde o voto.

## 6. Configurar

O programa mostra ao abrir onde ficam as expedições. No Windows é
`%LOCALAPPDATA%\adventure-br\expedicoes` (cole isso na barra do Explorador de Arquivos). No
Linux, `~/.local/share/adventure-br/expedicoes`.

Para mudar os padrões, crie nessa pasta um arquivo `configuracao.json`, só com o que muda:

```json
{
  "rodada": 30,
  "dias_de_conta": 7,
  "textos_vetados": ["uma palavra"],
  "dicas": true
}
```

A lista completa está em [SESSAO.md](SESSAO.md#configuração). Suas imagens, sons e temas estão
em [HUD.md](HUD.md#trocar-as-imagens).

No Windows, para usar uma opção como `--canal`, crie um atalho para **Jogar na Twitch** e
escreva a opção no fim do campo **Destino**, nas propriedades do atalho.

## Atualizar, guardar e remover

- **Atualizar:** feche o jogo e instale a versão nova. No Windows, extraia em outra pasta e
  apague a antiga. As partidas e o login não ficam nela.
- **Guardar uma cópia:** copie a pasta das expedições, com o jogo fechado.
- **Mudar de computador:** leve a pasta das expedições e entre na Twitch de novo.
- **Remover:** use antes `advent-twitch --esquecer-login`, que retira a autorização. No
  Windows, abra o Terminal na pasta `bin` e escreva `.\advent-twitch --esquecer-login`.
  Depois apague o programa (no Linux, `sudo apt remove advent adventure-br`) e, se quiser, a
  pasta `adventure-br` do seu usuário.

## Se algo der errado

| O que acontece | O que fazer |
|---|---|
| A janela mostra um erro e espera uma tecla | Leia a última linha: ela diz o que falta |
| O OBS mostra uma página vazia | O jogo precisa estar aberto antes. Clique em **Atualizar cache da página atual** na fonte |
| Dois sons ao mesmo tempo | Há duas páginas abertas. Ponha `?som=nao` no endereço de uma delas |
| O chat escreve e nada acontece | Veja se o jogo está em pausa no painel. O terminal mostra cada mensagem que chega |
| "não pode ler o chat desse canal" | Confira `--canal`, e se a conta não foi banida dele |
| "em uso por outro programa, ou sem permissão" | Há outra janela do jogo aberta com a mesma pasta |
| A Twitch pede o login de novo | A autorização venceu ou foi retirada. Entre outra vez, e a partida continua |

Mais casos em [TWITCH.md](TWITCH.md#se-a-conexão-cair). Para contar um problema, abra uma
[questão no projeto](https://github.com/xiluembo/adventure-br-twitch/issues) com o que o
**Verificar** mostrou. Não envie os arquivos `twitch.json` nem `painel.chave`.
