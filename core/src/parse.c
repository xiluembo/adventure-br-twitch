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

/* No mapa, 4 é rio acima e 5 é rio abaixo. A tabela do original dá 4 às duas. */
#define DOWNSTREAM 5

/* A correção que vale para uma palavra, ou -1 */
static int fix_for(const char *word, uint32_t fixes)
{
	int i = binary(word, adv_vocab_size), id;

	if (i < 0)
		return -1;
	if (adv_vocab[i].code == 2000 + FOO || adv_vocab[i].code / 1000 == WORD_NOTICE)
		id = ADV_FIX_B01;
	else if (adv_vocab[i].code == 1000 + PLANT || adv_vocab[i].code == 1000 + PLANT2)
		id = ADV_FIX_B03;
	else if (strcmp(word, "downstream") == 0)
		id = ADV_FIX_B15;
	else
		return -1;
	return fixes >> id & 1 ? id : -1;
}

int adv_vocab_fixed(const char *word, int min, uint32_t fixes)
{
	int i, best = -1, id = fix_for(word, fixes);

	if (id < 0)
		return adv_vocab_code(word, min);
	if (id == ADV_FIX_B15)
		return min ? -1 : DOWNSTREAM;
	for (i = 0; i < adv_vocab_size; ++i)
		if (strcmp(word, adv_vocab[i].text) == 0 && adv_vocab[i].code >= min &&
		    (best < 0 || adv_vocab[i].code < best))
			best = adv_vocab[i].code;
	return best >= 0 && min ? best % 1000 : best;
}

/* Código para a frase; anota em cmd se a correção fez diferença */
static int lookup(const char *word, uint32_t fixes, struct adv_command *cmd)
{
	int code = adv_vocab_fixed(word, 0, fixes);

	if (code != adv_vocab_code(word, 0))
		cmd->fixed = 1 + fix_for(word, fixes);
	return code;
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

void adv_parse(const char *line, uint32_t fixes, struct adv_command *cmd)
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
	code = lookup(cmd->word1, fixes, cmd);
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
		code = lookup(cmd->word2, fixes, cmd);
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
