# Conquistas

As conquistas não mexem no jogo nem na pontuação dele. Saem do registro das expedições: quem
repetir o registro chega às mesmas. Cada pessoa, ou cada campanha, ganha cada uma só uma vez.

**Este documento conta segredos do jogo.** As marcadas com 🔒 só têm o nome revelado depois de
obtidas.

**I**: individual, de quem fez. **C**: coletiva, de quem tinha participado da expedição até ali.

| Conquista | | Condição |
|---|---|---|
| **Confia em mim** | I | Dar sozinho a ideia que ganhou, e que levou a uma descoberta. |
| **Democracia funciona** | C | Todos votaram na mesma ação, e ela matou a expedição. |
| **Já estivemos aqui?** | C | Fazer o mesmo percurso em círculo três vezes seguidas. |
| **Cartógrafo** | I | Votar nas ações que levaram a 25 lugares inéditos. |
| **Prometeu e cumpriu** | I | Ser a primeira pessoa a sugerir a ação que revelou um tesouro. |
| **Medo do escuro** | C | Passar 40 ações seguidas sem entrar na parte escura da caverna. |
| **Isso estava escrito?** 🔒 | C | Usar uma palavra mágica que a expedição leu ou ouviu, e ver que funciona. |
| **De novo não** | C | Morrer do mesmo jeito em duas expedições seguidas. |
| **Com licença** | C | Entrar na caverna pela primeira vez. |
| **Faça-se a luz** | C | Acender a lâmpada no escuro. |
| **Passarinho valente** 🔒 | C | Pôr a cobra para correr. |
| **De mãos vazias** 🔒 | C | Vencer o dragão. |
| **Pedágio** 🔒 | C | Atravessar a ponte do troll. |
| **Amigo urso** 🔒 | C | Ser seguido pelo urso. |
| **Jardineiro** 🔒 | C | Fazer o pé de feijão chegar ao tamanho máximo. |
| **Primeira pepita** | C | Deixar o primeiro tesouro dentro da casa. |
| **Colecionador** | C | Deixar cinco tesouros na casa em uma mesma expedição. |
| **Nada ficou para trás** 🔒 | C | Deixar todos os tesouros na casa. |
| **Hora de fechar** 🔒 | C | Ouvir o aviso de que a caverna vai fechar. |
| **Pôr do sol** 🔒 | C | Chegar ao melhor final. |
| **Olha o degrau** | C | Cair em um poço por andar no escuro. |
| **Mira de anão** | C | Morrer pela faca de um anão. |
| **Peso máximo** 🔒 | C | Derrubar a ponte com o urso em cima. |
| **Tesouro alheio** | C | Ser roubado pelo pirata. |
| **Delicadeza** | C | Quebrar o vaso. |
| **Sem pilha** | C | Gastar a lâmpada até o fim. |
| **Fumaça laranja** | C | Morrer e voltar. |
| **Expedição relâmpago** | C | Terminar mal em menos de 30 ações. |
| **Primeiros passos** | I | Votar pela primeira vez. |
| **Voz do povo** | I | Votar na ação vencedora em 10 rodadas seguidas. |
| **Do contra** | I | Votar em ações que perderam, em 10 rodadas seguidas. |
| **Mudei de ideia** | I | Trocar o voto e, com isso, mudar o resultado da rodada. |
| **Voto de minerva** | I | Dar o voto que decidiu a rodada por um. |
| **No fio da navalha** | C | Empatar três votações seguidas. |
| **Fala que eu te escuto** | I | Controlar o jogo por sorteio e fazer uma descoberta. |
| **Veterano** | I | Participar de cinco expedições. |
| **Memória boa** | I | Escrever dez notas ou nomes no mapa. |
| **Lendo as paredes** | I | Deixar uma inscrição que outra expedição encontrou. |

O que não conta:

- O que o streamer fez com `!forcar`, e quem está bloqueado.
- Ações desfeitas: `!desfazer` volta a conta. O que já foi anunciado continua valendo.
- Nas que falam de votos, rodadas com menos de três pessoas, salvo **Confia em mim** e
  **Primeiros passos**.

`"conquistas": false`, na configuração da sessão, desliga todas.

## Mudar, desligar ou criar

Crie `conquistas.json` na pasta das expedições. Só é preciso escrever o que muda: um `id` que já
existe é alterado, e um novo é acrescentado. Vale para todas as campanhas, a partir da próxima vez
que o programa abrir, inclusive para o que já aconteceu.

```json
[
  { "id": "colecionador", "quando": { "fato": "tesouro_guardado", "total": { "min": 3 } } },
  { "id": "olha-o-degrau", "ativa": false },
  { "id": "turista", "nome": "Turista", "tipo": "coletiva", "texto": "Conhecer 40 lugares.",
    "quando": { "fato": "lugar", "novo": true }, "vezes": 40 }
]
```

Para ver as que vêm com o programa, no mesmo formato:

```bash
advent-chatsim --conquistas-padrao
```

| Campo | O que é |
|---|---|
| `id` | Não mude depois de usar: é o que fica no registro. Letras minúsculas sem acento, números e `-` |
| `nome`, `texto` | O que aparece |
| `tipo` | `individual` ou `coletiva` |
| `quando` | O fato que conta, e os valores que ele precisa ter |
| `zera` | O fato que faz a conta recomeçar |
| `vezes` | Quantas vezes. Padrão: 1 |
| `distintos` | Conta valores diferentes deste campo do fato, em vez de vezes |
| `conta` | `expedicao` recomeça em cada uma. `campanha` continua. Padrão: `expedicao` |
| `segredo` | `true` esconde o nome e a condição até alguém obter |
| `discreta` | `true` não anuncia no chat nem no HUD |
| `ativa` | `false` desliga |

Em `quando` e `zera`, cada campo pode ser um valor, uma lista em que basta um, ou
`{ "min": 3, "max": 9 }`. As individuais precisam de `quem`, com um dos grupos do fato. Um erro
no arquivo é explicado ao abrir, e nada é alterado.

## Fatos

Só entra aqui o que o jogo contou a todos. `expedicao`, o número dela, está em todos os fatos.

### `acao`

Uma por ação do jogo, venha de onde vier.

| Campo | O que é |
|---|---|
| `acao` | Com as palavras do vocabulário: `pegar lâmpada` |
| `origem` | `votacao`, `desempate`, `direto`, `rodizio`, `sorteio`, `streamer`, `forcado` ou `automatico` |
| `votantes`, `apoio` | Quantos votaram, e quantos nela |
| `unanime` | Ninguém votou em outra |
| `diferenca` | Votos a mais que a segunda. Falta se não houve segunda |
| `empatada` | Veio depois de um empate |
| `descoberta` | Levou a um lugar, um tesouro ou uma palavra mágica inédita |
| `lugares`, `tesouro`, `palavra` | O que foi descoberto: a lista de lugares, e `true` ou `false` |
| `morte` | Matou a expedição |
| `escuro`, `dentro` | Terminou em um lugar sem luz própria, ou dentro da caverna |
| `magia`, `magia_lida` | A palavra mágica que funcionou, e se o jogo já a tinha mostrado |

| Grupo | Quem é |
|---|---|
| `participantes` | Todos os que tomaram parte |
| `votantes`, `apoiadores`, `perdedores` | Quem votou, quem votou nela, e quem votou em outra |
| `primeiro`, `ultimo` | Quem a sugeriu, e quem deu o último voto nela |
| `viradas` | Quem trocou o voto, e com isso mudou o resultado |

### Acontecimentos

| Fato | Campos | Quando |
|---|---|---|
| `lugar` | `lugar`, `novo`, `dentro`, `escuro` | O jogo descreve onde se está. `novo`: pela primeira vez na expedição |
| `passagem` | `de`, `para` | A expedição andou de um lugar a outro |
| `circuito` | `voltas`, `passagens` | O mesmo percurso circular, três vezes seguidas |
| `tesouro_achado` | `objeto` | Um tesouro aparece pela primeira vez |
| `tesouro_guardado` | `total`, `faltam` | Mais um tesouro na casa |
| `objeto_visto`, `objeto_pego`, `objeto_largado`, `objeto_perdido`, `objeto_sumiu`, `objeto_surgiu` | `objeto` | O que o nome diz |
| `objeto_mudou` | `objeto`, `estado`, `antes`, `no_escuro` | Um objeto passa a outra situação, pelo número dela no jogo |
| `lampada_fraca`, `lampada_gasta`, `lampada_recarregada` | | A lâmpada |
| `anao_surgiu`, `anao_bloqueou` | | O primeiro anão, e o que fecha o caminho |
| `anao_perto` | `quantos` | Anões à vista |
| `anao_atacou` | `facas` | Facas atiradas |
| `anao_morreu` | `total` | Quantos já foram |
| `pirata_ouvido`, `pirata_roubou`, `pirata_escondeu` | | O pirata |
| `caverna_fechando`, `caverna_fechou` | | O aviso, e o fim do prazo |
| `morte` | `causa`, `repetida`, `lugar` | `causa`: `poco`, `faca`, `ponte` ou `anoes-acordados`. `repetida`: a mesma da expedição anterior |
| `ressurreicao` | `mortes` | A expedição volta à vida |
| `pontos` | `valor` | Alguém consultou a pontuação |
| `fim` | `final`, `acoes` | `final`: `vitoria`, `ruim` ou `desistencia` |

### Da comunidade

| Fato | Campos | Grupo | Quando |
|---|---|---|---|
| `empate` | | | Uma votação empata |
| `escrita` | `tipo`, `chave` | `autor` | Alguém escreve uma `nota` ou dá um `nome`. Use `chave` em `distintos` |
| `vestigio_achado` | `de` | `autor` | A expedição encontra uma inscrição de outra, a de número `de` |

Uma escrita apagada sai da conta de `distintos`.

### Objetos

`agua`, `almofada`, `bau`, `chaves`, `cobra`, `comida`, `corrente`, `degraus`, `diamantes`,
`dragao`, `especiarias`, `esmeralda`, `gaiola`, `garrafa`, `grade`, `joias`, `lampada`, `lapide`,
`machado`, `maquina-de-vendas`, `mensagem`, `mexilhao`, `moedas`, `oleo`, `ostra`, `ovos`,
`passarinho`, `pepita`, `perola`, `pilhas`, `piramide`, `planta`, `ponte-de-cristal`,
`ponte-de-madeira`, `porta`, `prata`, `revistas`, `tapete`, `tridente`, `troll`, `urso`,
`vara-com-estrela`, `vara-com-marca`, `vaso`.

Os lugares têm o nome do arquivo de imagem, em `web/imagens/locais/`.
