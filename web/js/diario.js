// O diário da campanha: cada expedição, passo a passo, e as conquistas. A de agora se atualiza
// sozinha; as outras são lidas do registro quando alguém as abre.
import { FINS, el, ouvir, vestirTema } from "./ligacao.js";

const $ = (id) => document.getElementById(id);
const PASSOS = 200; // de cada vez: uma expedição pode ter milhares
let indice = null, mostrada = null, diario = null, limite = PASSOS, pedido = 0;

const conta = (n, um, varios) => `${n} ${n === 1 ? um : varios}`;
const hora = (s) => new Date(s * 1000);
const DIA = new Intl.DateTimeFormat("pt-BR", { dateStyle: "medium" });
const HORA = new Intl.DateTimeFormat("pt-BR", { timeStyle: "short" });

function pessoas(nomes, limite = 6) {
	if (!nomes?.length) return "";
	const resto = nomes.length - limite;
	return nomes.slice(0, limite).join(", ") + (resto > 0 ? ` e mais ${resto}` : "");
}

// ---- uma expedição ----

const COMO = {
	sorteio: "sorteio", rodizio: "rodízio", direto: "direto", forcado: "forçada pelo streamer",
	streamer: "escolha do streamer", desempate: "desempate", automatico: "automática",
};

function votos(passo) {
	if (!passo.votos) return "";
	return Object.entries(passo.votos).sort((a, b) => b[1] - a[1]).map(([acao, n]) => `${acao}: ${n}`).join(" · ");
}

const TIPOS = {
	comeco: () => ["Começou a expedição"],
	continuacao: () => ["Continuou"],
	salto: () => ["Parte do registro não pôde ser repetida"],
	acao: (p) => [p.acao, [votos(p), COMO[p.origem], p.origem !== "forcado" && pessoas(p.quem)].filter(Boolean).join(" — ")],
	desfazer: (p) => [p.quantas === 1 ? "Voltou 1 ação" : `Voltou ${p.quantas} ações`, pessoas(p.quem)],
	conquista: (p) => [`Conquista: ${p.nome}`, [p.texto, pessoas(p.quem)].filter(Boolean).join(" ")],
	vestigio: (p) => [`“${p.texto}”`, `Inscrição da expedição nº ${p.de}${p.quem?.length ? `, de ${pessoas(p.quem)}` : ""}`],
	dica: (p) => ["Dica", [p.texto, pessoas(p.quem)].filter(Boolean).join(" — ")],
	empate: (p) => ["Empate", (p.entre ?? []).join(", ")],
};

function linha(p) {
	const [titulo, detalhe] = TIPOS[p.tipo]?.(p) ?? [p.tipo];
	const fatos = p.tipo === "empate" ? [] : p.fatos;
	return el("li", { class: `${p.tipo}${p.desfeita ? " desfeita" : ""}` },
		p.hora ? el("time", { datetime: hora(p.hora).toISOString() }, HORA.format(hora(p.hora))) : el("time", {}),
		el("div", {},
			el(p.desfeita ? "s" : "b", {}, titulo), p.desfeita && el("small", {}, " desfeita"),
			detalhe && el("small", { class: "detalhe" }, detalhe),
			fatos.length > 0 && el("ul", {}, ...fatos.map((f) => el("li", { class: f.tipo }, f.texto)))));
}

function mostrarExpedicao() {
	const d = diario;
	if (!d?.n) return;
	$("titulo").textContent = `Expedição nº ${d.n}`;
	$("resumo").textContent = [
		d.comeco && DIA.format(hora(d.comeco)),
		conta(d.acoes, "ação", "ações"), conta(d.lugares, "lugar", "lugares"),
		conta(d.mortes, "morte", "mortes"), conta(d.votacoes, "votação", "votações"),
		d.fim ? FINS[d.fim] : d.n === indice.atual ? "Em andamento." : "Não terminou.",
	].filter(Boolean).join(" · ");
	$("tesouros").textContent = d.tesouros.length ? `Tesouros vistos: ${d.tesouros.join(", ")}.` : "";
	$("quantos").textContent = d.participantes.length;
	$("participantes").textContent = d.participantes.join(", ");
	const lista = $("filtro").value === "tudo" ? d.passos
		: d.passos.filter((p) => p.fatos.length || !["acao", "continuacao"].includes(p.tipo));
	$("mais").hidden = lista.length <= limite;
	$("passos").start = Math.max(1, lista.length - limite + 1);
	$("passos").replaceChildren(...lista.slice(-limite).map(linha));
}

async function abrir(n) {
	const este = ++pedido;
	try {
		const r = await fetch(`/diario/${n}.json`);
		if (este !== pedido) return; // já pediram outra
		if (!r.ok) throw new Error(r.status);
		diario = await r.json();
		if (este === pedido) mostrarExpedicao();
	} catch {
		if (este !== pedido) return;
		$("titulo").textContent = `Expedição nº ${n}`;
		$("resumo").textContent = "O registro desta expedição não pôde ser lido.";
		$("tesouros").textContent = "";
		$("passos").replaceChildren();
	}
}

// ---- o índice, e o que está aberto ----

function escolher(focar) {
	if (!indice) return;
	const conquistas = location.hash === "#conquistas";
	const pedida = Number(location.hash.slice(1));
	const n = indice.expedicoes.some((e) => e.n === pedida) ? pedida : indice.atual;
	$("s-conquistas").hidden = !conquistas;
	$("s-expedicao").hidden = conquistas;
	for (const a of document.querySelectorAll("nav a"))
		if (a.hash === (conquistas ? "#conquistas" : `#${n}`)) a.setAttribute("aria-current", "page");
		else a.removeAttribute("aria-current");
	if (focar) $(conquistas ? "t-conquistas" : "titulo").focus();
	if (conquistas) return;
	const chave = `${indice.campanha}/${n}${n === indice.atual ? `/${indice.versao}` : ""}`;
	if (chave === mostrada) return;
	if (mostrada?.split("/")[1] !== String(n)) limite = PASSOS;
	mostrada = chave;
	abrir(n);
}

function mostrarIndice(d) {
	const foco = document.activeElement?.hash;
	if (indice && indice.campanha !== d.campanha) mostrada = null;
	indice = d;
	$("campanha").textContent = d.campanha ? `— ${d.campanha}` : "";
	$("expedicoes").replaceChildren(...d.expedicoes.toReversed().map((e) => el("li", {},
		el("a", { href: `#${e.n}` }, `Nº ${e.n}`, el("small", {},
			` ${e.comeco ? DIA.format(hora(e.comeco)) + " · " : ""}${conta(e.acoes, "ação", "ações")}`
			+ (e.fim ? ` · ${FINS[e.fim]}` : e.n === d.atual ? " · em andamento" : ""))))));
	if (foco) document.querySelector(`nav a[href="${foco}"]`)?.focus();
	escolher();
}

// ---- conquistas ----

function mostrarConquistas(c) {
	const total = c.obtidas.length + c.faltam.length + c.secretas;
	$("placar").textContent = `${c.obtidas.length} de ${total}.`;
	$("obtidas").replaceChildren(...(c.obtidas.length ? c.obtidas.map((p) => el("li", {},
		el("b", {}, p.nome), el("span", {}, p.texto),
		el("small", {}, `Expedição nº ${p.expedicao}${p.acao ? `, com “${p.acao}”` : ""}.`
			+ (p.individual && p.quantas ? ` ${conta(p.quantas, "pessoa", "pessoas")}: ${p.quem.toReversed().join(", ")}${p.quantas > p.quem.length ? "…" : ""}` : ""))))
		: [el("li", { class: "nota" }, "Nenhuma ainda.")]));
	$("faltam").replaceChildren(...c.faltam.map((p) => el("li", {},
		el("b", {}, p.nome), el("span", {}, p.texto), el("small", {}, p.individual ? "Individual" : "De toda a expedição"))));
	$("secretas").textContent = c.secretas ? `E mais ${conta(c.secretas, "conquista secreta", "conquistas secretas")}.` : "";
}

addEventListener("hashchange", () => escolher(true));
$("filtro").addEventListener("change", mostrarExpedicao);
$("mais").addEventListener("click", () => { limite += PASSOS; mostrarExpedicao(); });

ouvir({
	diario: mostrarIndice,
	conquistas: mostrarConquistas,
	aparencia: (a) => vestirTema(a.tema),
}, (ligado) => ($("ligacao").textContent = ligado ? "" : "Sem conexão com o jogo. Tentando de novo."));
