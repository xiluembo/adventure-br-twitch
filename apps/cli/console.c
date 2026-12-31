#include "console.h"

#include <stdio.h>

#ifdef _WIN32
#include <stdlib.h>
#include <string.h>
#include <windows.h>

static UINT old_page;

void console_close(void)
{
	fflush(stdout);
	if (old_page)
		SetConsoleOutputCP(old_page);
}

void console_open(void)
{
	old_page = GetConsoleOutputCP();
	if (old_page && SetConsoleOutputCP(CP_UTF8))
		atexit(console_close);
}

/*
 * Ler UTF-8 do console com fgets() perde as letras acentuadas em várias versões do
 * Windows. Arquivos e pipes não têm o problema, e passam por fgets().
 */
char *console_gets(char *line, int size)
{
	static char left[4096]; /* já convertido, à espera de quem peça */
	static size_t at, len;
	HANDLE in = GetStdHandle(STD_INPUT_HANDLE);
	DWORD mode;
	int n = 0;

	if (!GetConsoleMode(in, &mode))
		return fgets(line, size, stdin);
	if (at == len) {
		WCHAR wide[1024];
		DWORD got = 0;

		if (!ReadConsoleW(in, wide, 1024, &got, NULL) || !got || wide[0] == 26)
			return NULL; /* 26: Ctrl+Z */
		at = 0;
		len = (size_t)WideCharToMultiByte(CP_UTF8, 0, wide, (int)got, left,
						  sizeof(left), NULL, NULL);
	}
	while (n < size - 1 && at < len) {
		line[n++] = left[at++];
		if (line[n - 1] == '\n')
			break;
	}
	line[n] = '\0';
	return n ? line : NULL;
}

#else

void console_open(void)
{
}

void console_close(void)
{
	fflush(stdout);
}

char *console_gets(char *line, int size)
{
	return fgets(line, size, stdin);
}

#endif
