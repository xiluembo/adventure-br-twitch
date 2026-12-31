// O jogo todo em texto corrido, para leitores de tela: o que acontece vai para o registro, que é
// anunciado; o resto fica parado, para se ler quando quiser.
import { FINS, el, nomeDe, ouvir, paragrafos, tituloDosVotos, vestirTema } from "./ligacao.js";
import { ficha } from "./mapa.js";

const $ = (id) => document.getElementById(id);
const LIMITE = 200;
let estado = null, mapa = null, lembrancas = {}, auxilios = {}, texto = null, aviso = 0, som = null;

function contar(...partes) {
	const fim = scrollY + innerHeight >= document.body.scrollHeight - 80;
	$("registro").append(el("article", {}, ...partes));
	while ($("registro").children.length > LIMITE) $("registro").firstChild.remove();
	if (fim && $("seguir").checked) $("registro").lastChild.scrollIntoView({ block: "nearest" });
}

/** Troca uma lista só se ela mudou: refazer faria o leitor perder o lugar. */
function por(id, linhas) {
	const lista = $(id);
	if (JSON.stringify([...lista.children].map((c) => c.textContent)) === JSON.stringify(linhas)) return;
	lista.replaceChildren(...linhas.map((l) => el("li", {}, l)));
}

const nomes = (coisas, vazio) => (coisas.length ? coisas.map((c) => c.nome).join(", ") : vazio);

function mostrarEstado(e) {
	const chave = e.acao + "\n" + e.texto;
	if (chave !== texto) {
		texto = chave;
		contar(...(e.acao ? [el("h3", {}, e.acao)] : []), ...paragrafos(e.texto).map((p) => el("p", {}, p)));
	}
	if (e.fim != null && estado?.fim == null) contar(el("p", {}, FINS[e.fim]));
	const novos = e.avisos.filter((a) => a.n > aviso);
	if (novos.length) {
		aviso = novos.at(-1).n;
		if ($("com-avisos").checked && estado) contar(...novos.map((a) => el("p", {}, `Aviso: ${a.texto}`)));
	}
	estado = e;
	por("situacao", [
		`Lugar: ${e.lugar?.nome ?? "não se sabe"}`,
		`Aqui: ${nomes(e.objetos, "nada de especial")}`,
		`Nas mãos: ${nomes(e.inventario, "nada")}`,
		...(e.lampada !== "ausente" ? [`Lâmpada: ${e.lampada}`] : []),
		...(e.anoes ? [`Anões por perto: ${e.anoes}`] : []),
		...(e.fechando ? ["A caverna está fechando"] : []),
		...(e.tesouros.length ? [`Tesouros vistos: ${nomes(e.tesouros)}`] : []),
		...(e.pontos ? [`Pontos na última consulta: ${e.pontos.valor} de ${e.pontos.maximo}`] : []),
		...(auxilios.valores ? [`Auxílio: lâmpada para ${auxilios.valores.lampada} turnos, ${auxilios.valores.pontos} pontos agora`] : []),
		...(auxilios.saidas?.length ? [`Auxílio: por tentar daqui: ${auxilios.saidas.join(", ")}`] : []),
		`Expedição ${e.expedicao}`,
	]);
	$("votos-titulo").textContent = tituloDosVotos(e) || "Votação";
	por("votos", e.votos.length ? e.votos.map((v) => `${v.acao}: ${v.votos} ${v.votos === 1 ? "voto" : "votos"}`)
		: [e.vez ? `Vez de ${e.vez}` : "Nenhum voto ainda"]);
}

function mostrarMapa() {
	if (!mapa) return;
	const aqui = mapa.lugares.find((l) => l.n === mapa.atual);
	const assinatura = JSON.stringify([mapa, lembrancas, auxilios]);
	if ($("aqui").dataset.assinatura === assinatura) return;
	$("aqui").dataset.assinatura = assinatura;
	$("aqui").replaceChildren(...(aqui ? [el("p", {}, `${nomeDe(aqui)}, nº ${aqui.n}`), ...ficha(aqui, mapa, lembrancas, auxilios)]
		: [el("p", {}, "Este lugar não está no mapa.")]));
	const abertos = new Set([...$("lugares").querySelectorAll("details[open]")].map((d) => d.dataset.n));
	$("lugares").replaceChildren(...mapa.lugares.filter((l) => l !== aqui).map((l) => el("li", {},
		el("details", { "data-n": l.n, open: abertos.has(String(l.n)) },
			el("summary", {}, `${nomeDe(l)}, nº ${l.n}` + (l.talvez && !l.unidos.length ? ", talvez já visto" : "")),
			...ficha(l, mapa, lembrancas, auxilios)))));
}

ouvir({
	estado: mostrarEstado,
	mapa: (m) => { mapa = m; mostrarMapa(); },
	lembrancas: (l) => { lembrancas = l; mostrarMapa(); },
	auxilios: (a) => { auxilios = a; if (estado) mostrarEstado(estado); mostrarMapa(); },
	som: (s, idade) => {
		if (som !== null && s.n !== som && idade < 3000 && $("com-sons").checked && s.efeitos.length)
			contar(el("p", {}, `Som: ${s.efeitos.map((e) => e.legenda).filter(Boolean).join(", ")}`));
		som = s.n;
	},
	aparencia: (a) => vestirTema(a.tema),
}, (ligado) => ($("ligacao").textContent = ligado ? "" : "Sem conexão com o jogo. Tentando de novo."));

for (const id of ["com-avisos", "com-sons", "seguir"]) {
	const guardado = localStorage.getItem(id);
	if (guardado) $(id).checked = guardado === "sim";
	$(id).addEventListener("change", () => localStorage.setItem(id, $(id).checked ? "sim" : "nao"));
}
