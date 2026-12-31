/* O console do Windows em UTF-8. Nos outros sistemas, só fgets(). */
#ifndef CONSOLE_H
#define CONSOLE_H

/* Antes da primeira saída. A página de código volta ao que era no fim. */
void console_open(void);

/* Só para quem termina com _Exit(), que pula o que console_open() deixou combinado. */
void console_close(void);

/* Como fgets(line, size, stdin) */
char *console_gets(char *line, int size);

#endif
