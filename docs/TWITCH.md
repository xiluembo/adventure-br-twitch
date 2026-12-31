# O jogo no chat da Twitch

Os detalhes da ligação com a Twitch. Para instalar e fazer a primeira live, siga o
[guia do streamer](STREAMER.md). Os comandos e modos de jogo estão em [SESSAO.md](SESSAO.md).

## Começar

Para compilar em vez de usar um pacote, é preciso um compilador C++20 e o OpenSSL (`libssl-dev` no Debian e no Ubuntu).

```bash
cmake --preset dev && cmake --build --preset dev
```

```bash
build/dev/bin/advent-twitch
```

Na primeira vez, o programa mostra um endereço e um código. Abra o endereço, entre com a
conta que vai falar no chat e confira o código. Pronto: o jogo começa no canal dessa conta.
Nas próximas vezes, ele entra sozinho e retoma a partida.

O terminal mostra tudo o que acontece. O que você escrever nele vale como se fosse o
streamer no chat. Para fechar, `@sair` ou Ctrl+C.

| Opção | Para quê |
|---|---|
| `--canal <nome>` | Jogar em outro canal. Padrão: o da conta que entrou |
| `--pasta <pasta>` | Onde ficam as expedições. Padrão: `expedicoes`, se já existir onde você está, ou a pasta do seu usuário, que aparece ao abrir |
| `--config <arquivo>` | Configuração em JSON, a mesma do simulador. Padrão: `configuracao.json` na pasta das expedições, se houver |
| `--nova` | Começa outra expedição, em vez de retomar a última |
| `--campanha <nome>` | Outra campanha, criada se não existir. Padrão: a última usada |
| `--hud` | Mostra o jogo no OBS e abre o painel: ver [HUD.md](HUD.md) |
| `--verificar` | Testa a conexão segura com a Twitch, a pasta e, com `--hud`, as páginas, e sai. Não entra no chat |
| `--esquecer-login` | Revoga a autorização, apaga o login gravado e sai |
| `--credenciais <arquivo>` | Onde guardar o login |
| `--cliente <id>` | Usa outro aplicativo da Twitch, que precisa ser do tipo Público |
| `--servidor <endereço>` | Só para testes: `http://127.0.0.1:porta` |

## Quem é quem

| Na Twitch | No jogo |
|---|---|
| Dono do canal | `streamer` |
| Moderador | `moderador` |
| VIP | `vip` |
| Inscrito | `inscrito` |
| Os outros | `todos` |

- **As mensagens do jogo começam com 🕯️.** A conta pode ser a sua: o programa reconhece o
  que ele mesmo disse, e só o que você digitou vale como comando.
- Emotes no meio de um comando não atrapalham, nem responder a uma mensagem do jogo.
- No chat compartilhado, só participa o público do seu canal.
- Mensagem apagada, ou de alguém banido ou suspenso, perde o voto.
- `dias_de_conta` consulta a idade das contas. Se a Twitch não responder, a pessoa espera.
- `!bloquear` só encontra quem falou desde que o programa abriu.

## Se a conexão cair

O programa reconecta sozinho, e **o relógio do jogo para enquanto isso**. Os votos já
contados ficam. Mensagens escritas durante a queda se perdem, e o chat é avisado se ela
passar de 5 segundos.

| O que aparece | O que fazer |
|---|---|
| "Sem conexão com o chat. O jogo espera." | Nada: ele tenta de novo, a cada minuto no máximo |
| "Para entrar, abra..." no meio do jogo | A autorização venceu ou foi retirada. Entre de novo, e o jogo continua |
| "não pode ler o chat desse canal" | A conta foi banida do canal, ou não autorizou |
| "Mensagem não enviada" | A Twitch recusou o texto. `!onde` repete o último |

## O login

- As permissões pedidas são ler e escrever no chat (`user:read:chat`, `user:write:chat`).
- O programa não tem nem pede o segredo do aplicativo, e nunca vê a sua senha.
- As chaves ficam em um arquivo que só o seu usuário lê: `~/.config/adventure-br/twitch.json`
  no Linux, `%LOCALAPPDATA%\adventure-br\twitch.json` no Windows. **Não mostre esse arquivo
  na transmissão nem o envie a ninguém.** Elas não aparecem no terminal nem no registro.
- Você também pode retirar a autorização nas configurações da Twitch, em Conexões.
