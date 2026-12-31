# Oráculo

O jogo original (`legacy/`) compilado como biblioteca, para servir de referência
nos testes. `shim.h` é incluído à força antes de cada `.c` e desvia:

| Chamada original | Desvio |
|---|---|
| `fgets(stdin)` | Pede a próxima linha ao teste, que pode ler ou montar o estado |
| `printf`, `fputs`, `putchar`, `fputc` | Guardam o texto na memória |
| `exit`, `err` | Voltam ao teste com o código de saída |
| `rand`, `srand` | O gerador do núcleo (`core/src/rng.c`), igual ao da glibc, para repetir em qualquer sistema |
| `getenv("HOME")` | Pasta escolhida pelo teste |

## Ajustes no código

A cópia em `build/` recebe só três ajustes, para dar comportamento definido a
acessos fora dos vetores. O CMake falha se o trecho a trocar não existir.

| Arquivo | Ajuste | Item da auditoria |
|---|---|---|
| `advent.h` | `MAXLOC` de 140 para 141, para que o local 140 caiba em `cond` e `visited` | A02 |
| `advdef.h` | `travel` com 256 posições: `goback` usa o número de um local como índice | A03 |
| `database.c` | A descrição do "local 0" é vazia, em vez de ler antes do início da tabela | A04 |

Nenhum deles muda uma decisão do jogo. O local 140 continua fatal (A01), pois
esse teste usa o tamanho de `cave`, não `MAXLOC`.
