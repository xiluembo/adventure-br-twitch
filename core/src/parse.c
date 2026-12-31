/* Vocabulário e frases de até duas palavras, como em legacy/english.c. */
#include <string.h>

#include "vm.h"

static int binary(const char *w, int count)
{
	int lo = 0, hi = count - 1;

	while (lo <= hi) {
		int mid = (lo + hi) / 2;
		int check = strcmp(w, adv_vocab[mid].text);

		if (check < 0)
			hi = mid - 1;
		else if (check > 0)
			lo = mid + 1;
		else
			return mid;
	}
	return -1;
}

/*
 * Uma palavra pode ter dois códigos. O original esperava que duas buscas, uma
 * com um elemento a menos, achassem um de cada. Nem sempre acham (B01, B03).
 *
 * min = 0: o menor dos códigos achados. Senão, o primeiro a partir de min, sem o
 * milhar. -1: não achou.
 */
int adv_vocab_code(const char *word, int min)
{
	int a = binary(word, adv_vocab_size);
	int b;

	if (a < 0)
		return -1;
	b = binary(word, adv_vocab_size - 1);
	if (b < 0)
		b = a;
	a = adv_vocab[a].code;
	b = adv_vocab[b].code;

	if (!min)
		return a < b ? a : b;
	if (min <= a)
		return a % 1000;
	if (min <= b)
		return b % 1000;
	return -1;
}

static int blank(char c)
{
	return c == ' ' || (c >= '\t' && c <= '\r');
}

/* Como sscanf("%19s"): o que passa de 19 letras fica para a palavra seguinte */
static const char *next_word(const char *s, char word[ADV_WORDSIZE])
{
	int n = 0;

	while (blank(*s))
		++s;
	while (*s && !blank(*s) && n < ADV_WORDSIZE - 1) {
		char c = *s++;

		word[n++] = c >= 'A' && c <= 'Z' ? (char)(c - 'A' + 'a') : c;
	}
	word[n] = '\0';
	return s;
}

void adv_parse(const char *line, struct adv_command *cmd)
{
	int type1, val1, type2 = -1, val2 = -1, code;

	memset(cmd, 0, sizeof(*cmd));
	line = next_word(line, cmd->word1);
	next_word(line, cmd->word2);

	if (!cmd->word1[0]) {
		cmd->kind = ADV_PARSE_EMPTY;
		return;
	}

	cmd->kind = ADV_PARSE_UNKNOWN;
	code = adv_vocab_code(cmd->word1, 0);
	if (code < 0)
		return;
	type1 = code / 1000;
	val1 = code % 1000;

	if (type1 == WORD_VERB && val1 == SAY) {
		cmd->kind = ADV_PARSE_COMMAND;
		cmd->verb = SAY;
		cmd->object = KEYS; /* só um marcador, mas exige as chaves (B04) */
		return;
	}

	if (cmd->word2[0]) {
		code = adv_vocab_code(cmd->word2, 0);
		if (code < 0)
			return;
		type2 = code / 1000;
		val2 = code % 1000;
	}

	if (type1 == WORD_NOTICE && type2 == WORD_NOTICE && val1 == 51 && val2 == 51) {
		cmd->kind = ADV_PARSE_WORDS;
		return;
	}
	if (type1 == WORD_NOTICE || type2 == WORD_NOTICE) {
		cmd->kind = ADV_PARSE_NOTICE;
		cmd->message = type1 == WORD_NOTICE ? val1 : val2;
		return;
	}
	if (type1 == type2) {
		cmd->kind = ADV_PARSE_GRAMMAR;
		return;
	}

	cmd->kind = ADV_PARSE_COMMAND;
	if (type1 == WORD_MOTION) {
		cmd->motion = val1;
	} else if (type2 == WORD_MOTION) {
		cmd->motion = val2;
	} else {
		if (type1 == WORD_OBJECT)
			cmd->object = val1;
		else
			cmd->verb = val1;
		if (type2 == WORD_OBJECT)
			cmd->object = val2;
		else if (type2 == WORD_VERB)
			cmd->verb = val2;
	}
}
