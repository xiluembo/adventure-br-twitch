/* Mapa: convertido de legacy/advcave.h. Cada saída é { destino, palavra, condição }.
 *
 * Destino: até 140, local; 301 a 303, movimento especial; acima de 500, mensagem.
 * Condição: 0, livre; até 99, chance; 1xx, com o objeto; 2xx, com ou perto dele;
 * 3xx a 7xx, se prop do objeto for diferente de 0 a 4.
 */
#include "advent/world.h"

#define END { -1, 0, 0 }

static const struct adv_trav from_1[] = {
	{ 2, 2, 0 }, { 2, 44, 0 }, { 2, 29, 0 }, { 3, 3, 0 }, { 3, 12, 0 },
	{ 3, 19, 0 }, { 3, 43, 0 }, { 4, 5, 0 }, { 4, 13, 0 }, { 4, 14, 0 },
	{ 4, 46, 0 }, { 4, 30, 0 }, { 5, 6, 0 }, { 5, 45, 0 }, { 5, 43, 0 },
	{ 8, 63, 0 }, END
};
static const struct adv_trav from_2[] = {
	{ 1, 2, 0 }, { 1, 12, 0 }, { 1, 7, 0 }, { 1, 43, 0 }, { 1, 45, 0 },
	{ 1, 30, 0 }, { 5, 6, 0 }, { 5, 45, 0 }, { 5, 46, 0 }, END
};
static const struct adv_trav from_3[] = {
	{ 1, 3, 0 }, { 1, 11, 0 }, { 1, 32, 0 }, { 1, 44, 0 }, { 11, 62, 0 },
	{ 33, 65, 0 }, { 79, 5, 0 }, { 79, 14, 0 }, END
};
static const struct adv_trav from_4[] = {
	{ 1, 4, 0 }, { 1, 12, 0 }, { 1, 45, 0 }, { 5, 6, 0 }, { 5, 43, 0 },
	{ 5, 44, 0 }, { 5, 29, 0 }, { 7, 5, 0 }, { 7, 46, 0 }, { 7, 30, 0 },
	{ 8, 63, 0 }, END
};
static const struct adv_trav from_5[] = {
	{ 4, 9, 0 }, { 4, 43, 0 }, { 4, 30, 0 }, { 5, 6, 50 }, { 5, 7, 50 },
	{ 5, 45, 50 }, { 6, 6, 0 }, { 5, 44, 0 }, { 5, 46, 0 }, END
};
static const struct adv_trav from_6[] = {
	{ 1, 2, 0 }, { 1, 45, 0 }, { 4, 9, 0 }, { 4, 43, 0 }, { 4, 44, 0 },
	{ 4, 30, 0 }, { 5, 6, 0 }, { 5, 46, 0 }, END
};
static const struct adv_trav from_7[] = {
	{ 1, 12, 0 }, { 4, 4, 0 }, { 4, 45, 0 }, { 5, 6, 0 }, { 5, 43, 0 },
	{ 5, 44, 0 }, { 8, 5, 0 }, { 8, 15, 0 }, { 8, 16, 0 }, { 8, 46, 0 },
	{ 595, 60, 0 }, { 595, 14, 0 }, { 595, 30, 0 }, END
};
static const struct adv_trav from_8[] = {
	{ 5, 6, 0 }, { 5, 43, 0 }, { 5, 46, 0 }, { 5, 44, 0 }, { 1, 12, 0 },
	{ 7, 4, 0 }, { 7, 13, 0 }, { 7, 45, 0 }, { 9, 3, 303 }, { 9, 19, 303 },
	{ 9, 30, 303 }, { 593, 3, 0 }, END
};
static const struct adv_trav from_9[] = {
	{ 8, 11, 303 }, { 8, 29, 303 }, { 593, 11, 0 }, { 10, 17, 0 },
	{ 10, 18, 0 }, { 10, 19, 0 }, { 10, 44, 0 }, { 14, 31, 0 }, { 11, 51, 0 },
	END
};
static const struct adv_trav from_10[] = {
	{ 9, 11, 0 }, { 9, 20, 0 }, { 9, 21, 0 }, { 9, 43, 0 }, { 11, 19, 0 },
	{ 11, 22, 0 }, { 11, 44, 0 }, { 11, 51, 0 }, { 14, 31, 0 }, END
};
static const struct adv_trav from_11[] = {
	{ 8, 63, 303 }, { 9, 64, 0 }, { 10, 17, 0 }, { 10, 18, 0 }, { 10, 23, 0 },
	{ 10, 24, 0 }, { 10, 43, 0 }, { 12, 25, 0 }, { 12, 19, 0 }, { 12, 29, 0 },
	{ 12, 44, 0 }, { 3, 62, 0 }, { 14, 31, 0 }, END
};
static const struct adv_trav from_12[] = {
	{ 8, 63, 303 }, { 9, 64, 0 }, { 11, 30, 0 }, { 11, 43, 0 }, { 11, 51, 0 },
	{ 13, 19, 0 }, { 13, 29, 0 }, { 13, 44, 0 }, { 14, 31, 0 }, END
};
static const struct adv_trav from_13[] = {
	{ 8, 63, 303 }, { 9, 64, 0 }, { 11, 51, 0 }, { 12, 25, 0 }, { 12, 43, 0 },
	{ 14, 23, 0 }, { 14, 31, 0 }, { 14, 44, 0 }, END
};
static const struct adv_trav from_14[] = {
	{ 8, 63, 303 }, { 9, 64, 0 }, { 11, 51, 0 }, { 13, 23, 0 }, { 13, 43, 0 },
	{ 20, 30, 150 }, { 20, 31, 150 }, { 20, 34, 150 }, { 15, 30, 0 },
	{ 16, 33, 0 }, { 16, 44, 0 }, END
};
static const struct adv_trav from_15[] = {
	{ 18, 36, 0 }, { 18, 46, 0 }, { 17, 7, 0 }, { 17, 38, 0 }, { 17, 44, 0 },
	{ 19, 10, 0 }, { 19, 30, 0 }, { 19, 45, 0 }, { 22, 29, 150 },
	{ 22, 31, 150 }, { 22, 34, 150 }, { 22, 35, 150 }, { 22, 23, 150 },
	{ 22, 43, 150 }, { 14, 29, 0 }, { 34, 55, 0 }, END
};
static const struct adv_trav from_16[] = {
	{ 14, 1, 0 }, END
};
static const struct adv_trav from_17[] = {
	{ 15, 38, 0 }, { 15, 43, 0 }, { 596, 39, 312 }, { 21, 7, 412 },
	{ 597, 41, 412 }, { 597, 42, 412 }, { 597, 44, 412 }, { 597, 69, 412 },
	{ 27, 41, 0 }, END
};
static const struct adv_trav from_18[] = {
	{ 15, 38, 0 }, { 15, 11, 0 }, { 15, 45, 0 }, END
};
static const struct adv_trav from_19[] = {
	{ 15, 10, 0 }, { 15, 29, 0 }, { 15, 43, 0 }, { 28, 45, 311 },
	{ 28, 36, 311 }, { 29, 46, 311 }, { 29, 37, 311 }, { 30, 44, 311 },
	{ 30, 7, 311 }, { 32, 45, 0 }, { 74, 49, 35 }, { 32, 49, 211 },
	{ 74, 66, 0 }, END
};
static const struct adv_trav from_20[] = {
	{ 0, 1, 0 }, END
};
static const struct adv_trav from_21[] = {
	{ 0, 1, 0 }, END
};
static const struct adv_trav from_22[] = {
	{ 15, 1, 0 }, END
};
static const struct adv_trav from_23[] = {
	{ 67, 43, 0 }, { 67, 42, 0 }, { 68, 44, 0 }, { 68, 61, 0 }, { 25, 30, 0 },
	{ 25, 31, 0 }, { 648, 52, 0 }, END
};
static const struct adv_trav from_24[] = {
	{ 67, 29, 0 }, { 67, 11, 0 }, END
};
static const struct adv_trav from_25[] = {
	{ 23, 29, 0 }, { 23, 11, 0 }, { 31, 56, 724 }, { 26, 56, 0 }, END
};
static const struct adv_trav from_26[] = {
	{ 88, 1, 0 }, END
};
static const struct adv_trav from_27[] = {
	{ 596, 39, 312 }, { 21, 7, 412 }, { 597, 41, 412 }, { 597, 42, 412 },
	{ 597, 43, 412 }, { 597, 69, 412 }, { 17, 41, 0 }, { 40, 45, 0 },
	{ 41, 44, 0 }, END
};
static const struct adv_trav from_28[] = {
	{ 19, 38, 0 }, { 19, 11, 0 }, { 19, 46, 0 }, { 33, 45, 0 }, { 33, 55, 0 },
	{ 36, 30, 0 }, { 36, 52, 0 }, END
};
static const struct adv_trav from_29[] = {
	{ 19, 38, 0 }, { 19, 11, 0 }, { 19, 45, 0 }, END
};
static const struct adv_trav from_30[] = {
	{ 19, 38, 0 }, { 19, 11, 0 }, { 19, 43, 0 }, { 62, 44, 0 }, { 62, 29, 0 },
	END
};
static const struct adv_trav from_31[] = {
	{ 89, 1, 524 }, { 90, 1, 0 }, END
};
static const struct adv_trav from_32[] = {
	{ 19, 1, 0 }, END
};
static const struct adv_trav from_33[] = {
	{ 3, 65, 0 }, { 28, 46, 0 }, { 34, 43, 0 }, { 34, 53, 0 }, { 34, 54, 0 },
	{ 35, 44, 0 }, { 302, 71, 159 }, { 100, 71, 0 }, END
};
static const struct adv_trav from_34[] = {
	{ 33, 30, 0 }, { 33, 55, 0 }, { 15, 29, 0 }, END
};
static const struct adv_trav from_35[] = {
	{ 33, 43, 0 }, { 33, 55, 0 }, { 20, 39, 0 }, END
};
static const struct adv_trav from_36[] = {
	{ 37, 43, 0 }, { 37, 17, 0 }, { 28, 29, 0 }, { 28, 52, 0 }, { 39, 44, 0 },
	{ 65, 70, 0 }, END
};
static const struct adv_trav from_37[] = {
	{ 36, 44, 0 }, { 36, 17, 0 }, { 38, 30, 0 }, { 38, 31, 0 }, { 38, 56, 0 },
	END
};
static const struct adv_trav from_38[] = {
	{ 37, 56, 0 }, { 37, 29, 0 }, { 37, 11, 0 }, { 595, 60, 0 }, { 595, 14, 0 },
	{ 595, 30, 0 }, { 595, 4, 0 }, { 595, 5, 0 }, END
};
static const struct adv_trav from_39[] = {
	{ 36, 43, 0 }, { 36, 23, 0 }, { 64, 30, 0 }, { 64, 52, 0 }, { 64, 58, 0 },
	{ 65, 70, 0 }, END
};
static const struct adv_trav from_40[] = {
	{ 41, 1, 0 }, END
};
static const struct adv_trav from_41[] = {
	{ 42, 46, 0 }, { 42, 29, 0 }, { 42, 23, 0 }, { 42, 56, 0 }, { 27, 43, 0 },
	{ 59, 45, 0 }, { 60, 44, 0 }, { 60, 17, 0 }, END
};
static const struct adv_trav from_42[] = {
	{ 41, 29, 0 }, { 42, 45, 0 }, { 43, 43, 0 }, { 45, 46, 0 }, { 80, 44, 0 },
	END
};
static const struct adv_trav from_43[] = {
	{ 42, 44, 0 }, { 44, 46, 0 }, { 45, 43, 0 }, END
};
static const struct adv_trav from_44[] = {
	{ 43, 43, 0 }, { 48, 30, 0 }, { 50, 46, 0 }, { 82, 45, 0 }, END
};
static const struct adv_trav from_45[] = {
	{ 42, 44, 0 }, { 43, 45, 0 }, { 46, 43, 0 }, { 47, 46, 0 }, { 87, 29, 0 },
	{ 87, 30, 0 }, END
};
static const struct adv_trav from_46[] = {
	{ 45, 44, 0 }, { 45, 11, 0 }, END
};
static const struct adv_trav from_47[] = {
	{ 45, 43, 0 }, { 45, 11, 0 }, END
};
static const struct adv_trav from_48[] = {
	{ 44, 29, 0 }, { 44, 11, 0 }, END
};
static const struct adv_trav from_49[] = {
	{ 50, 43, 0 }, { 51, 44, 0 }, END
};
static const struct adv_trav from_50[] = {
	{ 44, 43, 0 }, { 49, 44, 0 }, { 51, 30, 0 }, { 52, 46, 0 }, END
};
static const struct adv_trav from_51[] = {
	{ 49, 44, 0 }, { 50, 29, 0 }, { 52, 43, 0 }, { 53, 46, 0 }, END
};
static const struct adv_trav from_52[] = {
	{ 50, 44, 0 }, { 51, 43, 0 }, { 52, 46, 0 }, { 53, 29, 0 }, { 55, 45, 0 },
	{ 86, 30, 0 }, END
};
static const struct adv_trav from_53[] = {
	{ 51, 44, 0 }, { 52, 45, 0 }, { 54, 46, 0 }, END
};
static const struct adv_trav from_54[] = {
	{ 53, 44, 0 }, { 53, 11, 0 }, END
};
static const struct adv_trav from_55[] = {
	{ 52, 44, 0 }, { 55, 45, 0 }, { 56, 30, 0 }, { 57, 43, 0 }, END
};
static const struct adv_trav from_56[] = {
	{ 55, 29, 0 }, { 55, 11, 0 }, END
};
static const struct adv_trav from_57[] = {
	{ 13, 30, 0 }, { 13, 56, 0 }, { 55, 44, 0 }, { 58, 46, 0 }, { 83, 45, 0 },
	{ 84, 43, 0 }, END
};
static const struct adv_trav from_58[] = {
	{ 57, 43, 0 }, { 57, 11, 0 }, END
};
static const struct adv_trav from_59[] = {
	{ 27, 1, 0 }, END
};
static const struct adv_trav from_60[] = {
	{ 41, 43, 0 }, { 41, 29, 0 }, { 41, 17, 0 }, { 61, 44, 0 }, { 62, 45, 0 },
	{ 62, 30, 0 }, { 62, 52, 0 }, END
};
static const struct adv_trav from_61[] = {
	{ 60, 43, 0 }, { 62, 45, 0 }, { 107, 46, 100 }, END
};
static const struct adv_trav from_62[] = {
	{ 60, 44, 0 }, { 63, 45, 0 }, { 30, 43, 0 }, { 61, 46, 0 }, END
};
static const struct adv_trav from_63[] = {
	{ 62, 46, 0 }, { 62, 11, 0 }, END
};
static const struct adv_trav from_64[] = {
	{ 39, 29, 0 }, { 39, 56, 0 }, { 39, 59, 0 }, { 65, 44, 0 }, { 65, 70, 0 },
	{ 103, 45, 0 }, { 103, 74, 0 }, { 106, 43, 0 }, END
};
static const struct adv_trav from_65[] = {
	{ 64, 43, 0 }, { 66, 44, 0 }, { 556, 46, 80 }, { 68, 61, 0 },
	{ 556, 29, 80 }, { 70, 29, 50 }, { 39, 29, 0 }, { 556, 45, 60 },
	{ 72, 45, 75 }, { 71, 45, 0 }, { 556, 30, 80 }, { 106, 30, 0 }, END
};
static const struct adv_trav from_66[] = {
	{ 65, 47, 0 }, { 67, 44, 0 }, { 556, 46, 80 }, { 77, 25, 0 }, { 96, 43, 0 },
	{ 556, 50, 50 }, { 97, 72, 0 }, END
};
static const struct adv_trav from_67[] = {
	{ 66, 43, 0 }, { 23, 44, 0 }, { 23, 42, 0 }, { 24, 30, 0 }, { 24, 31, 0 },
	END
};
static const struct adv_trav from_68[] = {
	{ 23, 46, 0 }, { 69, 29, 0 }, { 69, 56, 0 }, { 65, 45, 0 }, END
};
static const struct adv_trav from_69[] = {
	{ 68, 30, 0 }, { 68, 61, 0 }, { 120, 46, 331 }, { 119, 46, 0 },
	{ 109, 45, 0 }, { 113, 75, 0 }, END
};
static const struct adv_trav from_70[] = {
	{ 71, 45, 0 }, { 65, 30, 0 }, { 65, 23, 0 }, { 111, 46, 0 }, END
};
static const struct adv_trav from_71[] = {
	{ 65, 48, 0 }, { 70, 46, 0 }, { 110, 45, 0 }, END
};
static const struct adv_trav from_72[] = {
	{ 65, 70, 0 }, { 118, 49, 0 }, { 73, 45, 0 }, { 97, 48, 0 }, { 97, 72, 0 },
	END
};
static const struct adv_trav from_73[] = {
	{ 72, 46, 0 }, { 72, 17, 0 }, { 72, 11, 0 }, END
};
static const struct adv_trav from_74[] = {
	{ 19, 43, 0 }, { 120, 44, 331 }, { 121, 44, 0 }, { 75, 30, 0 }, END
};
static const struct adv_trav from_75[] = {
	{ 76, 46, 0 }, { 77, 45, 0 }, END
};
static const struct adv_trav from_76[] = {
	{ 75, 45, 0 }, END
};
static const struct adv_trav from_77[] = {
	{ 75, 43, 0 }, { 78, 44, 0 }, { 66, 45, 0 }, { 66, 17, 0 }, END
};
static const struct adv_trav from_78[] = {
	{ 77, 46, 0 }, END
};
static const struct adv_trav from_79[] = {
	{ 3, 1, 0 }, END
};
static const struct adv_trav from_80[] = {
	{ 42, 45, 0 }, { 80, 44, 0 }, { 80, 46, 0 }, { 81, 43, 0 }, END
};
static const struct adv_trav from_81[] = {
	{ 80, 44, 0 }, { 80, 11, 0 }, END
};
static const struct adv_trav from_82[] = {
	{ 44, 46, 0 }, { 44, 11, 0 }, END
};
static const struct adv_trav from_83[] = {
	{ 57, 46, 0 }, { 84, 43, 0 }, { 85, 44, 0 }, END
};
static const struct adv_trav from_84[] = {
	{ 57, 45, 0 }, { 83, 44, 0 }, { 114, 50, 0 }, END
};
static const struct adv_trav from_85[] = {
	{ 83, 43, 0 }, { 83, 11, 0 }, END
};
static const struct adv_trav from_86[] = {
	{ 52, 29, 0 }, { 52, 11, 0 }, END
};
static const struct adv_trav from_87[] = {
	{ 45, 29, 0 }, { 45, 30, 0 }, END
};
static const struct adv_trav from_88[] = {
	{ 25, 30, 0 }, { 25, 56, 0 }, { 25, 43, 0 }, { 20, 39, 0 }, { 92, 44, 0 },
	{ 92, 27, 0 }, END
};
static const struct adv_trav from_89[] = {
	{ 25, 1, 0 }, END
};
static const struct adv_trav from_90[] = {
	{ 23, 1, 0 }, END
};
static const struct adv_trav from_91[] = {
	{ 95, 45, 0 }, { 95, 73, 0 }, { 95, 23, 0 }, { 72, 30, 0 }, { 72, 56, 0 },
	END
};
static const struct adv_trav from_92[] = {
	{ 88, 46, 0 }, { 93, 43, 0 }, { 94, 45, 0 }, END
};
static const struct adv_trav from_93[] = {
	{ 92, 46, 0 }, { 92, 27, 0 }, { 92, 11, 0 }, END
};
static const struct adv_trav from_94[] = {
	{ 92, 46, 0 }, { 92, 27, 0 }, { 92, 23, 0 }, { 95, 45, 309 },
	{ 95, 3, 309 }, { 95, 73, 309 }, { 611, 45, 0 }, END
};
static const struct adv_trav from_95[] = {
	{ 94, 46, 0 }, { 94, 11, 0 }, { 92, 27, 0 }, { 91, 44, 0 }, END
};
static const struct adv_trav from_96[] = {
	{ 66, 44, 0 }, { 66, 11, 0 }, END
};
static const struct adv_trav from_97[] = {
	{ 66, 48, 0 }, { 72, 44, 0 }, { 72, 17, 0 }, { 98, 29, 0 }, { 98, 45, 0 },
	{ 98, 73, 0 }, END
};
static const struct adv_trav from_98[] = {
	{ 97, 46, 0 }, { 97, 72, 0 }, { 99, 44, 0 }, END
};
static const struct adv_trav from_99[] = {
	{ 98, 50, 0 }, { 98, 73, 0 }, { 301, 43, 0 }, { 301, 23, 0 },
	{ 100, 43, 0 }, END
};
static const struct adv_trav from_100[] = {
	{ 301, 44, 0 }, { 301, 23, 0 }, { 301, 11, 0 }, { 99, 44, 0 },
	{ 302, 71, 159 }, { 33, 71, 0 }, { 101, 47, 0 }, { 101, 22, 0 }, END
};
static const struct adv_trav from_101[] = {
	{ 100, 46, 0 }, { 100, 71, 0 }, { 100, 11, 0 }, END
};
static const struct adv_trav from_102[] = {
	{ 103, 30, 0 }, { 103, 74, 0 }, { 103, 11, 0 }, END
};
static const struct adv_trav from_103[] = {
	{ 102, 29, 0 }, { 102, 38, 0 }, { 104, 30, 0 }, { 618, 46, 114 },
	{ 619, 46, 115 }, { 64, 46, 0 }, END
};
static const struct adv_trav from_104[] = {
	{ 103, 29, 0 }, { 103, 74, 0 }, { 105, 30, 0 }, END
};
static const struct adv_trav from_105[] = {
	{ 104, 29, 0 }, { 104, 11, 0 }, { 103, 74, 0 }, END
};
static const struct adv_trav from_106[] = {
	{ 64, 29, 0 }, { 65, 44, 0 }, { 108, 43, 0 }, END
};
static const struct adv_trav from_107[] = {
	{ 131, 46, 0 }, { 132, 49, 0 }, { 133, 47, 0 }, { 134, 48, 0 },
	{ 135, 29, 0 }, { 136, 50, 0 }, { 137, 43, 0 }, { 138, 44, 0 },
	{ 139, 45, 0 }, { 61, 30, 0 }, END
};
static const struct adv_trav from_108[] = {
	{ 556, 43, 95 }, { 556, 45, 95 }, { 556, 46, 95 }, { 556, 47, 95 },
	{ 556, 48, 95 }, { 556, 49, 95 }, { 556, 50, 95 }, { 556, 29, 95 },
	{ 556, 30, 95 }, { 106, 43, 0 }, { 626, 44, 0 }, END
};
static const struct adv_trav from_109[] = {
	{ 69, 46, 0 }, { 113, 45, 0 }, { 113, 75, 0 }, END
};
static const struct adv_trav from_110[] = {
	{ 71, 44, 0 }, { 20, 39, 0 }, END
};
static const struct adv_trav from_111[] = {
	{ 70, 45, 0 }, { 50, 30, 40 }, { 50, 39, 40 }, { 50, 56, 40 },
	{ 53, 30, 50 }, { 45, 30, 0 }, END
};
static const struct adv_trav from_112[] = {
	{ 131, 49, 0 }, { 132, 45, 0 }, { 133, 43, 0 }, { 134, 50, 0 },
	{ 135, 48, 0 }, { 136, 47, 0 }, { 137, 44, 0 }, { 138, 30, 0 },
	{ 139, 29, 0 }, { 140, 46, 0 }, END
};
static const struct adv_trav from_113[] = {
	{ 109, 46, 0 }, { 109, 11, 0 }, { 109, 109, 0 }, END
};
static const struct adv_trav from_114[] = {
	{ 84, 48, 0 }, END
};
static const struct adv_trav from_115[] = {
	{ 116, 49, 0 }, END
};
static const struct adv_trav from_116[] = {
	{ 115, 47, 0 }, { 593, 30, 0 }, END
};
static const struct adv_trav from_117[] = {
	{ 118, 49, 0 }, { 660, 41, 233 }, { 660, 42, 233 }, { 660, 69, 233 },
	{ 660, 47, 233 }, { 661, 41, 332 }, { 303, 41, 0 }, { 21, 39, 332 },
	{ 596, 39, 0 }, END
};
static const struct adv_trav from_118[] = {
	{ 72, 30, 0 }, { 117, 29, 0 }, END
};
static const struct adv_trav from_119[] = {
	{ 69, 45, 0 }, { 69, 11, 0 }, { 653, 43, 0 }, { 65, 307, 0 }, END
};
static const struct adv_trav from_120[] = {
	{ 69, 45, 0 }, { 74, 43, 0 }, END
};
static const struct adv_trav from_121[] = {
	{ 74, 43, 0 }, { 74, 11, 0 }, { 653, 45, 0 }, { 653, 7, 0 }, END
};
static const struct adv_trav from_122[] = {
	{ 123, 47, 0 }, { 660, 41, 233 }, { 660, 42, 233 }, { 660, 69, 233 },
	{ 660, 49, 233 }, { 303, 41, 0 }, { 596, 39, 0 }, { 124, 77, 0 },
	{ 126, 28, 0 }, { 129, 40, 0 }, END
};
static const struct adv_trav from_123[] = {
	{ 122, 44, 0 }, { 124, 43, 0 }, { 124, 77, 0 }, { 126, 28, 0 },
	{ 129, 40, 0 }, END
};
static const struct adv_trav from_124[] = {
	{ 123, 44, 0 }, { 125, 47, 0 }, { 125, 36, 0 }, { 128, 48, 0 },
	{ 128, 37, 0 }, { 128, 30, 0 }, { 126, 28, 0 }, { 129, 40, 0 }, END
};
static const struct adv_trav from_125[] = {
	{ 124, 46, 0 }, { 124, 77, 0 }, { 126, 45, 0 }, { 126, 28, 0 },
	{ 127, 43, 0 }, { 127, 17, 0 }, END
};
static const struct adv_trav from_126[] = {
	{ 125, 46, 0 }, { 125, 23, 0 }, { 125, 11, 0 }, { 124, 77, 0 },
	{ 610, 30, 0 }, { 610, 39, 0 }, END
};
static const struct adv_trav from_127[] = {
	{ 125, 44, 0 }, { 125, 11, 0 }, { 125, 17, 0 }, { 124, 77, 0 },
	{ 126, 28, 0 }, END
};
static const struct adv_trav from_128[] = {
	{ 124, 45, 0 }, { 124, 29, 0 }, { 124, 77, 0 }, { 129, 46, 0 },
	{ 129, 30, 0 }, { 129, 40, 0 }, { 126, 28, 0 }, END
};
static const struct adv_trav from_129[] = {
	{ 128, 44, 0 }, { 128, 29, 0 }, { 124, 77, 0 }, { 130, 43, 0 },
	{ 130, 19, 0 }, { 130, 40, 0 }, { 130, 3, 0 }, { 126, 28, 0 }, END
};
static const struct adv_trav from_130[] = {
	{ 129, 44, 0 }, { 124, 77, 0 }, { 126, 28, 0 }, END
};
static const struct adv_trav from_131[] = {
	{ 107, 44, 0 }, { 132, 48, 0 }, { 133, 50, 0 }, { 134, 49, 0 },
	{ 135, 47, 0 }, { 136, 29, 0 }, { 137, 30, 0 }, { 138, 45, 0 },
	{ 139, 46, 0 }, { 112, 43, 0 }, END
};
static const struct adv_trav from_132[] = {
	{ 107, 50, 0 }, { 131, 29, 0 }, { 133, 45, 0 }, { 134, 46, 0 },
	{ 135, 44, 0 }, { 136, 49, 0 }, { 137, 47, 0 }, { 138, 43, 0 },
	{ 139, 30, 0 }, { 112, 48, 0 }, END
};
static const struct adv_trav from_133[] = {
	{ 107, 29, 0 }, { 131, 30, 0 }, { 132, 44, 0 }, { 134, 47, 0 },
	{ 135, 49, 0 }, { 136, 43, 0 }, { 137, 45, 0 }, { 138, 50, 0 },
	{ 139, 48, 0 }, { 112, 46, 0 }, END
};
static const struct adv_trav from_134[] = {
	{ 107, 47, 0 }, { 131, 45, 0 }, { 132, 50, 0 }, { 133, 48, 0 },
	{ 135, 43, 0 }, { 136, 30, 0 }, { 137, 46, 0 }, { 138, 29, 0 },
	{ 139, 44, 0 }, { 112, 49, 0 }, END
};
static const struct adv_trav from_135[] = {
	{ 107, 45, 0 }, { 131, 48, 0 }, { 132, 30, 0 }, { 133, 46, 0 },
	{ 134, 43, 0 }, { 136, 44, 0 }, { 137, 49, 0 }, { 138, 47, 0 },
	{ 139, 50, 0 }, { 112, 29, 0 }, END
};
static const struct adv_trav from_136[] = {
	{ 107, 43, 0 }, { 131, 44, 0 }, { 132, 29, 0 }, { 133, 49, 0 },
	{ 134, 30, 0 }, { 135, 46, 0 }, { 137, 50, 0 }, { 138, 48, 0 },
	{ 139, 47, 0 }, { 112, 45, 0 }, END
};
static const struct adv_trav from_137[] = {
	{ 107, 48, 0 }, { 131, 47, 0 }, { 132, 46, 0 }, { 133, 30, 0 },
	{ 134, 29, 0 }, { 135, 50, 0 }, { 136, 45, 0 }, { 138, 49, 0 },
	{ 139, 43, 0 }, { 112, 44, 0 }, END
};
static const struct adv_trav from_138[] = {
	{ 107, 30, 0 }, { 131, 43, 0 }, { 132, 47, 0 }, { 133, 29, 0 },
	{ 134, 44, 0 }, { 135, 45, 0 }, { 136, 46, 0 }, { 137, 48, 0 },
	{ 139, 49, 0 }, { 112, 50, 0 }, END
};
static const struct adv_trav from_139[] = {
	{ 107, 49, 0 }, { 131, 50, 0 }, { 132, 43, 0 }, { 133, 44, 0 },
	{ 134, 45, 0 }, { 135, 30, 0 }, { 136, 48, 0 }, { 137, 29, 0 },
	{ 138, 46, 0 }, { 112, 47, 0 }, END
};
static const struct adv_trav from_140[] = {
	{ 112, 45, 0 }, { 112, 11, 0 }, END
};

const struct adv_trav *const adv_map[ADV_MAXLOC + 1] = {
	NULL,
	from_1, from_2, from_3, from_4, from_5, from_6, from_7, from_8,
	from_9, from_10, from_11, from_12, from_13, from_14, from_15, from_16,
	from_17, from_18, from_19, from_20, from_21, from_22, from_23, from_24,
	from_25, from_26, from_27, from_28, from_29, from_30, from_31, from_32,
	from_33, from_34, from_35, from_36, from_37, from_38, from_39, from_40,
	from_41, from_42, from_43, from_44, from_45, from_46, from_47, from_48,
	from_49, from_50, from_51, from_52, from_53, from_54, from_55, from_56,
	from_57, from_58, from_59, from_60, from_61, from_62, from_63, from_64,
	from_65, from_66, from_67, from_68, from_69, from_70, from_71, from_72,
	from_73, from_74, from_75, from_76, from_77, from_78, from_79, from_80,
	from_81, from_82, from_83, from_84, from_85, from_86, from_87, from_88,
	from_89, from_90, from_91, from_92, from_93, from_94, from_95, from_96,
	from_97, from_98, from_99, from_100, from_101, from_102, from_103, from_104,
	from_105, from_106, from_107, from_108, from_109, from_110, from_111, from_112,
	from_113, from_114, from_115, from_116, from_117, from_118, from_119, from_120,
	from_121, from_122, from_123, from_124, from_125, from_126, from_127, from_128,
	from_129, from_130, from_131, from_132, from_133, from_134, from_135, from_136,
	from_137, from_138, from_139, from_140,
};

/* Bits de cada local: LIGHT, WATOIL, LIQUID, NOPIRAT e as marcas de dica (16 a
 * 128), que nada lê. O valor 2 sozinho é passagem forçada. */
const int adv_cond[ADV_MAXLOC + 1] = {
	0,
	5, 1, 5, 5, 1, 1, 5, 17, 1, 1,
	0, 0, 32, 0, 0, 2, 0, 0, 64, 2,
	2, 2, 0, 6, 0, 2, 0, 0, 0, 0,
	2, 2, 0, 0, 0, 0, 0, 4, 0, 2,
	0, 128, 128, 128, 128, 136, 136, 136, 128, 128,
	128, 128, 136, 128, 136, 0, 8, 0, 2, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 2, 128,
	128, 136, 0, 0, 8, 136, 128, 0, 2, 2,
	0, 0, 0, 0, 4, 0, 0, 0, 0, 1,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 4, 0, 1, 1, 0, 0, 0, 0,
	0, 8, 8, 8, 8, 8, 8, 8, 8, 8,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
};

/* Resposta padrão de cada ação */
const int adv_actmsg[32] = {
	0, 24, 29, 0, 33, 0, 33, 38, 38, 42,
	14, 43, 110, 29, 110, 73, 75, 29, 13, 59,
	59, 174, 109, 67, 13, 147, 155, 195, 146, 110,
	13, 13,
};

const int adv_object_states[ADV_NAMED + 1] = {
	-1,
	1, 2, 2, 1, 1, 1, 2, 2, 2, 1,
	2, 3, 1, 1, 2, 1, -1, -1, 1, 3,
	0, 0, 1, 6, 3, 1, 1, 2, 1, 1,
	3, 2, 3, 1, 4, 1, 1, 1, 2, 1,
	-1, -1, -1, -1, -1, -1, -1, -1, -1, 1,
	1, 1, 1, 1, 1, 3, 1, 4, 1, 1,
	1, 2, 1, 3,
};
