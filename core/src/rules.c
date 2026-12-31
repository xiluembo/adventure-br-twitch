#include "advent/rules.h"

#include <string.h>

static const char *const names[] = {
#define X(id) #id,
	ADV_FIXES(X)
#undef X
};

const char *adv_fix_name(enum adv_fix_id id)
{
	return (unsigned)id < ADV_FIX_COUNT ? names[id] : "";
}

int adv_rules_parse(const char *s, uint32_t *fixes)
{
	size_t n = strcspn(s, ",");
	uint32_t f;
	int i;

	if (n == 9 && strncmp(s, "corrigido", n) == 0)
		f = ADV_RULES_FIXED;
	else if (n == 6 && strncmp(s, "legado", n) == 0)
		f = ADV_RULES_LEGACY;
	else
		return 0;

	for (s += n; *s; s += 4) {
		if (s[0] != ',' || (s[1] != '+' && s[1] != '-'))
			return 0;
		n = strcspn(s + 2, ",");
		for (i = 0; i < ADV_FIX_COUNT; ++i)
			if (n == 3 && strncmp(s + 2, names[i], n) == 0)
				break;
		if (i == ADV_FIX_COUNT)
			return 0;
		if (s[1] == '+')
			f |= 1u << i;
		else
			f &= ~(1u << i);
		++s;
	}
	*fixes = f;
	return 1;
}

void adv_rules_format(uint32_t fixes, char out[ADV_RULES_TEXT])
{
	uint32_t base = ADV_RULES_LEGACY;
	int i, on = 0;

	for (i = 0; i < ADV_FIX_COUNT; ++i)
		on += fixes >> i & 1;
	if (on > ADV_FIX_COUNT / 2)
		base = ADV_RULES_FIXED;
	strcpy(out, base ? "corrigido" : "legado");
	for (i = 0; i < ADV_FIX_COUNT; ++i) {
		if (!((fixes ^ base) >> i & 1))
			continue;
		strcat(out, base ? ",-" : ",+");
		strcat(out, names[i]);
	}
}
