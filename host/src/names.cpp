// Identificadores e nomes curtos do que o texto mostra. Os identificadores são os nomes dos
// arquivos de imagem e não mudam. Lugares com o mesmo texto têm uma linha só, e uma imagem só.
#include "advent/host/names.hpp"

#include "advent/text_pt_BR.h"

namespace advent {
namespace {

struct Row {
	int number, state; // state < 0: qualquer situação
	Name name;
};

// Pelo valor de adv_place_look()
const Row places[] = {
	{ 0, -1, { "escuridao", "No escuro" } },
	{ 1, -1, { "fim-da-estrada", "Fim da estrada" } },
	{ 2, -1, { "colina", "Colina da estrada" } },
	{ 3, -1, { "casa", "Dentro da casa" } },
	{ 4, -1, { "vale", "Vale" } },
	{ 5, -1, { "floresta-do-vale", "Floresta, ao lado do vale" } },
	{ 6, -1, { "floresta-da-estrada", "Floresta, perto da estrada" } },
	{ 7, -1, { "fresta-do-riacho", "Fresta do leito do riacho" } },
	{ 8, -1, { "fora-da-grade", "Do lado de fora da grade" } },
	{ 9, -1, { "embaixo-da-grade", "Embaixo da grade" } },
	{ 10, -1, { "passagem-dos-seixos", "Passagem dos seixos" } },
	{ 11, -1, { "sala-dos-detritos", "Sala dos Detritos" } },
	{ 12, -1, { "canion-inclinado", "Cânion inclinado" } },
	{ 13, -1, { "camara-do-passarinho", "Câmara do Passarinho" } },
	{ 14, -1, { "pequeno-poco", "Alto do pequeno poço" } },
	{ 15, -1, { "salao-das-nevoas", "Salão das Névoas" } },
	{ 16, -1, { "rachadura-pequena", "Rachadura pequena demais" } },
	{ 17, -1, { "margem-leste-da-fissura", "Margem leste da fissura" } },
	{ 18, -1, { "sala-da-pepita", "Sala da Pepita de Ouro" } },
	{ 19, -1, { "salao-do-rei", "Salão do Rei da Montanha" } },
	{ 20, -1, { "fundo-do-poco", "Fundo do poço" } },
	{ 21, -1, { "salto-perdido", "Não conseguiu" } },
	{ 22, -1, { "domo", "Domo impossível de escalar" } },
	{ 23, -1, { "dois-pocos-oeste", "Dois Poços, ponta oeste" } },
	{ 24, -1, { "poco-leste", "Poço leste" } },
	{ 25, -1, { "poco-oeste", "Poço oeste" } },
	{ 26, -1, { "escalada-da-planta", "Subindo pela planta" } },
	{ 27, -1, { "lado-oeste-da-fissura", "Lado oeste da fissura" } },
	{ 28, -1, { "buraco-no-chao", "Passagem do buraco no chão" } },
	{ 29, -1, { "camara-lateral-sul", "Câmara lateral sul" } },
	{ 30, -1, { "camara-lateral-oeste", "Câmara lateral oeste" } },
	{ 31, -1, { "passagem-sem-nome", "Passagem" } },
	{ 32, -1, { "diante-da-cobra", "Diante da cobra" } },
	{ 33, -1, { "y2", "Y2" } },
	{ 34, -1, { "amontoado-de-rochas", "Amontoado de rochas" } },
	{ 35, -1, { "janela-nevoa-a-direita", "Janela, névoa à direita" } },
	{ 36, -1, { "passagem-suja", "Passagem suja" } },
	{ 37, -1, { "beira-do-poco-limpo", "Beira do poço limpo" } },
	{ 38, -1, { "poco-do-riachinho", "Fundo do poço do riachinho" } },
	{ 39, -1, { "rochas-empoeiradas", "Sala das Rochas Empoeiradas" } },
	{ 40, -1, { "ao-norte-das-nevoas", "Passagem ao norte das Névoas" } },
	{ 41, -1, { "nevoas-ponta-oeste", "Ponta oeste das Névoas" } },
	{ 42, -1, { "labirinto-igual", "Labirinto, tudo igual" } },
	{ 46, -1, { "beco-sem-saida", "Beco sem saída" } },
	{ 57, -1, { "beira-do-poco", "Beira do poço" } },
	{ 60, -1, { "salao-comprido-leste", "Salão comprido, ponta leste" } },
	{ 61, -1, { "salao-comprido-oeste", "Salão comprido, ponta oeste" } },
	{ 62, -1, { "cruzamento", "Cruzamento de passagens" } },
	{ 64, -1, { "entroncamento", "Entroncamento" } },
	{ 65, -1, { "colcha-de-retalhos", "Colcha de Retalhos" } },
	{ 66, -1, { "queijo-suico", "Sala do Queijo Suíço" } },
	{ 67, -1, { "dois-pocos-leste", "Dois Poços, ponta leste" } },
	{ 68, -1, { "sala-da-laje", "Sala da Laje" } },
	{ 69, -1, { "canion-acima-da-sala", "Cânion acima da sala grande" } },
	{ 70, -1, { "canion-acima-da-passagem", "Cânion acima da passagem" } },
	{ 71, -1, { "juncao-dos-canions", "Junção de três cânions" } },
	{ 72, -1, { "sala-grande-e-baixa", "Sala grande e baixa" } },
	{ 73, -1, { "passagem-sem-saida", "Passagem baixa sem saída" } },
	{ 74, -1, { "canion-secreto-leste-oeste", "Cânion secreto leste-oeste" } },
	{ 75, -1, { "canion-trecho-largo", "Trecho largo do cânion" } },
	{ 76, -1, { "canion-estreito-demais", "Cânion estreito demais" } },
	{ 77, -1, { "canion-alto", "Cânion leste-oeste alto" } },
	{ 78, -1, { "canion-dos-rochedos", "Fim do cânion, rochedos" } },
	{ 79, -1, { "canos-de-esgoto", "Canos de esgoto" } },
	{ 88, -1, { "corredor-estreito", "Corredor estreito" } },
	{ 89, -1, { "nada-para-escalar", "Nada para escalar" } },
	{ 90, -1, { "saida-do-poco", "Saindo do poço pela planta" } },
	{ 91, -1, { "ladeira-ingreme", "Ladeira íngreme" } },
	{ 92, -1, { "sala-do-gigante", "Sala do Gigante" } },
	{ 93, -1, { "desmoronamento", "Desmoronamento" } },
	{ 94, -1, { "imensa-passagem", "Imensa passagem norte-sul" } },
	{ 95, -1, { "gruta-da-cachoeira", "Gruta da Cachoeira" } },
	{ 96, -1, { "sala-macia", "Sala Macia" } },
	{ 97, -1, { "sala-oriental", "Sala Oriental" } },
	{ 98, -1, { "gruta-enevoada", "Gruta Enevoada" } },
	{ 99, -1, { "nicho", "Nicho" } },
	{ 100, -1, { "sala-da-tarambola", "Sala da Tarambola" } },
	{ 101, -1, { "camara-escura", "Câmara escura" } },
	{ 102, -1, { "salao-abobadado", "Salão Abobadado" } },
	{ 103, -1, { "sala-das-conchas", "Sala das Conchas" } },
	{ 104, -1, { "corredor-aspero", "Corredor de paredes ásperas" } },
	{ 105, -1, { "recanto-fechado", "Recanto fechado" } },
	{ 106, -1, { "antessala", "Antessala" } },
	{ 107, -1, { "labirinto-de-pequenas-passagens-sinuosas",
		     "Labirinto de pequenas passagens sinuosas" } },
	{ 108, -1, { "fim-da-picada", "Fim da Picada" } },
	{ 109, -1, { "canion-do-espelho", "Cânion do Espelho" } },
	{ 110, -1, { "janela-nevoa-a-esquerda", "Janela, névoa à esquerda" } },
	{ 111, -1, { "estalactite", "Alto da estalactite" } },
	{ 112, -1, { "pequeno-labirinto-de-passagens-tortuosas",
		     "Pequeno labirinto de passagens tortuosas" } },
	{ 113, -1, { "reservatorio", "Reservatório" } },
	{ 115, -1, { "deposito-nordeste", "Depósito, ponta nordeste" } },
	{ 116, -1, { "deposito-sudoeste", "Depósito, ponta sudoeste" } },
	{ 117, -1, { "abismo-sudoeste", "Lado sudoeste do abismo" } },
	{ 118, -1, { "corredor-inclinado", "Corredor inclinado" } },
	{ 119, -1, { "canion-secreto-norte-e-leste", "Cânion secreto, norte e leste" } },
	{ 122, -1, { "abismo-nordeste", "Lado nordeste do abismo" } },
	{ 123, -1, { "corredor-leste-oeste", "Corredor leste-oeste" } },
	{ 124, -1, { "bifurcacao", "Bifurcação do caminho" } },
	{ 125, -1, { "paredes-quentes", "Junção das paredes quentes" } },
	{ 126, -1, { "vista-do-vulcao", "Vista de tirar o fôlego" } },
	{ 127, -1, { "camara-dos-rochedos", "Câmara dos Rochedos" } },
	{ 128, -1, { "passagem-de-calcario", "Passagem de calcário" } },
	{ 129, -1, { "diante-da-sala-arida", "Diante da Sala Árida" } },
	{ 130, -1, { "sala-arida", "Sala Árida" } },
	{ 131, -1, { "labirinto-de-pequenas-passagens-tortuosas",
		     "Labirinto de pequenas passagens tortuosas" } },
	{ 132, -1, { "pequeno-labirinto-de-passagens-sinuosas",
		     "Pequeno labirinto de passagens sinuosas" } },
	{ 133, -1, { "labirinto-tortuoso-de-pequenas-passagens",
		     "Labirinto tortuoso de pequenas passagens" } },
	{ 134, -1, { "pequeno-labirinto-tortuoso", "Pequeno labirinto tortuoso de passagens" } },
	{ 135, -1, { "pequeno-labirinto-sinuoso", "Pequeno labirinto sinuoso de passagens" } },
	{ 136, -1, { "labirinto-sinuoso-de-pequenas-passagens",
		     "Labirinto sinuoso de pequenas passagens" } },
	{ 137, -1, { "labirinto-pequeno-e-sinuoso", "Labirinto pequeno e sinuoso de passagens" } },
	{ 138, -1, { "labirinto-de-passagens-pequenas-e-tortuosas",
		     "Labirinto de passagens pequenas e tortuosas" } },
	{ 139, -1, { "labirinto-de-passagens-pequenas-e-sinuosas",
		     "Labirinto de passagens pequenas e sinuosas" } },
	{ 141, -1, { "floresta", "Floresta" } },
	{ 142, -1, { "janela", "Janela sobre o poço" } },
};

// No local. As situações sem texto não aparecem: ver scene_name().
const Row things[] = {
	{ 1, -1, { "chaves", "Chaves" } },
	{ 2, 0, { "lampada", "Lâmpada" } },
	{ 2, 1, { "lampada-acesa", "Lâmpada acesa" } },
	{ 3, 0, { "grade-trancada", "Grade trancada" } },
	{ 3, 1, { "grade-aberta", "Grade aberta" } },
	{ 4, -1, { "gaiola", "Gaiola de vime" } },
	{ 5, -1, { "vara-com-estrela", "Vara com uma estrela" } },
	{ 6, -1, { "vara-com-marca", "Vara com uma marca" } },
	{ 7, 0, { "degraus-que-descem", "Degraus que descem" } },
	{ 7, 1, { "degraus-que-sobem", "Degraus que sobem" } },
	{ 8, 0, { "passarinho", "Passarinho" } },
	{ 8, 1, { "passarinho-na-gaiola", "Passarinho na gaiola" } },
	{ 9, 0, { "porta-enferrujada", "Porta enferrujada" } },
	{ 9, 1, { "porta-aberta", "Porta aberta" } },
	{ 10, -1, { "almofada", "Almofada de veludo" } },
	{ 11, -1, { "cobra", "Cobra" } },
	{ 12, 1, { "ponte-de-cristal", "Ponte de cristal" } },
	{ 13, -1, { "lapide", "Lápide de pedra" } },
	{ 14, -1, { "mexilhao", "Mexilhão gigante" } },
	{ 15, -1, { "ostra", "Ostra gigante" } },
	{ 16, -1, { "revistas", "Revistas" } },
	{ 19, -1, { "comida", "Comida" } },
	{ 20, 0, { "garrafa-de-agua", "Garrafa de água" } },
	{ 20, 1, { "garrafa-vazia", "Garrafa vazia" } },
	{ 20, 2, { "garrafa-de-oleo", "Garrafa de óleo" } },
	{ 24, 0, { "plantinha", "Plantinha" } },
	{ 24, 2, { "pe-de-feijao", "Pé de feijão" } },
	{ 24, 4, { "pe-de-feijao-gigante", "Pé de feijão gigantesco" } },
	{ 25, 1, { "topo-do-pe-de-feijao", "Topo de um pé de feijão" } },
	{ 25, 2, { "pe-de-feijao-enorme", "Pé de feijão enorme" } },
	{ 27, -1, { "vulto", "Vulto" } },
	{ 28, -1, { "machado", "Machado" } },
	{ 31, 0, { "dragao", "Dragão" } },
	{ 31, 2, { "dragao-morto", "Dragão morto" } },
	{ 32, 0, { "ponte-de-madeira", "Ponte de madeira" } },
	{ 32, 1, { "ponte-destruida", "Ponte destruída" } },
	{ 33, -1, { "troll", "Troll" } },
	{ 35, 0, { "urso-feroz", "Urso feroz" } },
	{ 35, 1, { "urso-manso", "Urso manso" } },
	{ 35, 2, { "urso-solto", "Urso solto" } },
	{ 36, -1, { "mensagem", "Mensagem na poeira" } },
	{ 38, -1, { "maquina-de-vendas", "Máquina de vendas" } },
	{ 39, 0, { "pilhas", "Pilhas novas" } },
	{ 39, 1, { "pilhas-gastas", "Pilhas gastas" } },
	{ 50, -1, { "pepita-de-ouro", "Pepita de ouro" } },
	{ 51, -1, { "diamantes", "Diamantes" } },
	{ 52, -1, { "barras-de-prata", "Barras de prata" } },
	{ 53, -1, { "joias", "Joias" } },
	{ 54, -1, { "moedas", "Moedas raras" } },
	{ 55, -1, { "bau-do-tesouro", "Baú do tesouro" } },
	{ 56, -1, { "ovos-de-ouro", "Ovos de ouro" } },
	{ 57, -1, { "tridente", "Tridente" } },
	{ 58, 0, { "vaso-ming", "Vaso Ming" } },
	{ 58, 2, { "cacos-do-vaso", "Cacos do vaso" } },
	{ 59, -1, { "esmeralda", "Esmeralda" } },
	{ 60, -1, { "piramide", "Pirâmide de platina" } },
	{ 61, -1, { "perola", "Pérola" } },
	{ 62, 0, { "tapete-persa", "Tapete persa" } },
	{ 62, 1, { "tapete-sob-o-dragao", "Tapete persa, sob o dragão" } },
	{ 63, -1, { "especiarias", "Especiarias" } },
	{ 64, 0, { "corrente-de-ouro", "Corrente de ouro" } },
	{ 64, 1, { "urso-acorrentado", "Urso preso por uma corrente" } },
	{ 64, 2, { "corrente-na-parede", "Corrente presa à parede" } },
};

// Nas mãos o nome é o do inventário do jogo, que não separa as duas varas
const Row carried[] = {
	{ 5, -1, { "vara", "Vara preta" } },
	{ 6, -1, { "vara", "Vara preta" } },
	{ 8, -1, { "passarinho-na-gaiola", "Passarinho na gaiola" } },
	{ 20, -1, { "garrafa", "Garrafa" } },
	{ 21, -1, { "agua", "Água na garrafa" } },
	{ 22, -1, { "oleo", "Óleo na garrafa" } },
	{ 35, -1, { "urso-manso", "Urso, que segue você" } },
	{ 39, -1, { "pilhas", "Pilhas" } },
};

template <std::size_t n>
const Name *find(const Row (&rows)[n], int number, int state)
{
	for (const Row &r : rows)
		if (r.number == number && (r.state < 0 || r.state == state))
			return &r.name;
	return nullptr;
}

} // namespace

const Name *place_name(int look) { return find(places, look, 0); }

const Name *scene_name(int object, int state)
{
	if (object < 1 || object > ADV_NAMED || state < 0 || state >= ADV_MAX_STATES)
		return nullptr;

	const char *text = adv_text_pt_BR.object[object][state];

	return text && *text && *text != '\n' ? find(things, object, state) : nullptr;
}

const Name *carried_name(int object, int state)
{
	const Name *n = find(carried, object, state);

	return n ? n : find(things, object, state);
}

bool known_picture(const std::string &kind, const std::string &id)
{
	auto in = [&](const auto &rows) {
		for (const Row &r : rows)
			if (id == r.name.id)
				return true;
		return false;
	};

	return kind == "locais" ? in(places) : kind == "objetos" && (in(things) || in(carried));
}

std::vector<std::pair<std::string, Name>> all_pictures()
{
	std::vector<std::pair<std::string, Name>> all;

	for (const Row &r : places)
		all.push_back({ "locais", r.name });
	for (const Row &r : things)
		all.push_back({ "objetos", r.name });
	for (const Row &r : carried)
		all.push_back({ "objetos", r.name });
	return all;
}

} // namespace advent
