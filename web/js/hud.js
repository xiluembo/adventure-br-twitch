import { FINS, Relogio, el, imagem, ouvir, paragrafos, tituloDosVotos } from "./ligacao.js";
import { Mapa } from "./mapa.js";

const $ = (id) => document.getElementById(id);
const formato = new URLSearchParams(location.search).get("formato") === "vertical" ? "vertical" : "horizontal";
const mapa = new Mapa($("mapa"));
let estado = null, versao = 0, nomes = true, textoMostrado = null, parado = false;

document.documentElement.dataset.formato = formato;

function icone(coisa) {
	const i = el("img", { src: imagem("objetos", coisa.id, versao), alt: "" });
	i.addEventListener("error", () => i.remove());
	return i;
}

const coisa = (c) => el("li", {}, icone(c), el("span", {}, c.nome));

// ---- cena ----

let cenaMostrada = "";

function mostrarCena(lugar) {
	const src = lugar ? imagem("locais", lugar.id, versao) : "";
	if (src === cenaMostrada) return;
	cenaMostrada = src;
	const antigas = [...$("fotos").children];
	const tirar = () => setTimeout(() => antigas.forEach((a) => a.remove()), parado ? 0 : 700);
	if (!src) return tirar();
	const nova = el("img", { src, alt: "" });
	// Só some a antiga quando a nova estiver pronta; se faltar o arquivo, fica o fundo liso
	nova.addEventListener("load", tirar);
	nova.addEventListener("error", () => { nova.remove(); tirar(); });
	$("fotos").append(nova);
}

// ---- texto ----

let rolagem = 0;

function ajustarTexto() {
	const caixa = $("texto");
	let tamanho = 1;
	clearInterval(rolagem);
	caixa.scrollTop = 0;
	caixa.style.setProperty("--ajuste", tamanho);
	while (caixa.scrollHeight > caixa.clientHeight + 1 && tamanho > 0.72) {
		tamanho -= 0.04;
		caixa.style.setProperty("--ajuste", tamanho);
	}
	if (caixa.scrollHeight <= caixa.clientHeight + 1) return;
	// Comprido demais: vai passando sozinho, porque no OBS ninguém rola a página
	let espera = 0;
	rolagem = setInterval(() => {
		const fim = caixa.scrollTop + caixa.clientHeight >= caixa.scrollHeight - 1;
		if (++espera < (parado ? 14 : 8)) return;
		espera = 0;
		if (fim) caixa.scrollTop = 0;
		else caixa.scrollBy({ top: caixa.clientHeight * (parado ? 0.8 : 0.35), behavior: parado ? "auto" : "smooth" });
	}, 500);
}

function mostrarTexto(e) {
	const chave = e.acao + "\n" + e.texto;
	if (chave === textoMostrado) return;
	textoMostrado = chave;
	$("texto").replaceChildren(
		...(e.acao ? [el("p", { class: "acao" }, e.acao)] : []),
		...paragrafos(e.texto).map((p) => el("p", {}, p)));
	ajustarTexto();
}

// ---- o resto ----

/** Com muita coisa para mostrar, as letras do quadro diminuem até caber. */
function caber(id) {
	const quadro = $(id);
	let tamanho = 1;
	quadro.style.fontSize = "";
	while ((quadro.scrollHeight > quadro.clientHeight + 1) && tamanho > 0.6)
		quadro.style.fontSize = `${(tamanho -= 0.05)}em`;
}

const LAMPADAS = { acesa: "Lâmpada acesa", fraca: "Lâmpada fraca", apagada: "Lâmpada apagada", gasta: "Lâmpada sem carga" };

function mostrarSituacao(e) {
	const itens = [];
	if (LAMPADAS[e.lampada])
		itens.push(el("li", { class: "lampada " + e.lampada }, icone({ id: e.lampada === "acesa" || e.lampada === "fraca" ? "lampada-acesa" : "lampada" }), LAMPADAS[e.lampada]));
	if (e.anoes) itens.push(el("li", { class: "perigo" }, e.anoes === 1 ? "Anão por perto!" : `${e.anoes} anões por perto!`));
	if (e.fechando) itens.push(el("li", { class: "perigo" }, "A caverna está fechando"));
	if (e.tesouros.length) itens.push(el("li", {}, `Tesouros vistos: ${e.tesouros.length}`));
	if (e.pontos) itens.push(el("li", {}, `Pontos: ${e.pontos.valor} de ${e.pontos.maximo}`));
	itens.push(el("li", { class: "discreto" }, `Expedição ${e.expedicao}`));
	$("situacao").replaceChildren(el("ul", {}, ...itens));
}

function mostrarVotos(e) {
	const total = e.votos.reduce((s, v) => s + v.votos, 0);
	$("votos-titulo").textContent = e.modo === "reproducao" ? "Reprodução" : tituloDosVotos(e);
	$("votos").dataset.fase = e.fase;
	const linhas = e.votos.slice(0, 5).map((v, i) => {
		const barra = el("i");
		barra.style.width = `${(100 * v.votos) / total}%`;
		return el("li", { class: i === 0 ? "primeiro" : "" }, barra,
			el("b", {}, v.acao), el("span", {}, String(v.votos)),
			nomes && v.nomes.length ? el("small", {}, v.nomes.join(", ") + (v.votos > v.nomes.length ? "…" : "")) : null);
	});
	$("opcoes").replaceChildren(...linhas);
	let recado = "";
	if (e.fase === "fim") recado = FINS[e.fim ?? ""];
	else if (e.fase === "confirmacao") recado = "O streamer decide.";
	else if (e.vez) recado = `Vez de ${e.vez}`;
	else if (!e.votos.length && e.fase === "reinicio") recado = "Escreva sim ou não no chat.";
	else if (!e.votos.length && e.fase === "pergunta") recado = "Escreva sim ou não no chat.";
	else if (!e.votos.length && e.fase === "jogando" && e.modo === "democracia")
		recado = "Escreva uma ação no chat: norte, pegar lâmpada, olhar…";
	else if (!e.votos.length && e.fase === "jogando" && (e.modo === "rodizio" || e.modo === "sorteio"))
		recado = "!entrar para jogar.";
	if (e.fila.length > 1) recado += `. Depois: ${e.fila.slice(1, 4).join(", ")}`;
	$("recado").textContent = recado;
}

function mostrar() {
	const e = estado;
	if (!e) return;
	document.body.dataset.pronto = "sim";
	mostrarCena(e.lugar);
	$("lugar").textContent = e.lugar?.nome ?? "";
	$("lugar").hidden = !e.lugar;
	$("objetos").replaceChildren(...e.objetos.map(coisa));
	$("itens").replaceChildren(...(e.inventario.length ? e.inventario.map(coisa) : [el("li", { class: "discreto" }, "Nada nas mãos")]));
	$("avisos-lista").replaceChildren(...e.avisos.slice(-4).map((a) => el("li", {}, a.texto)));
	mostrarTexto(e);
	mostrarSituacao(e);
	mostrarVotos(e);
	["q-inventario", "q-votos", "q-avisos"].forEach(caber);
}

const relogio = new Relogio((falta, parte) => {
	$("tempo").textContent = falta === null ? "" : `${falta} s`;
	$("barra").style.transform = `scaleX(${parte})`;
});

function vestir(a) {
	const raiz = document.documentElement;
	raiz.dataset.tema = a.tema;
	parado = !a.movimento || matchMedia("(prefers-reduced-motion: reduce)").matches;
	raiz.dataset.movimento = parado ? "nao" : "sim";
	raiz.style.setProperty("--letra", a.letra / 100);
	nomes = a.nomes;
	for (const [nome, q] of Object.entries(a[formato])) {
		const e = $("q-" + nome);
		e.hidden = !q.ver;
		Object.assign(e.style, { left: q.x + "%", top: q.y + "%", width: q.l + "%", height: q.a + "%" });
	}
	// Sem a cena, o nome do lugar fica sobre o que estiver atrás no OBS, e precisa de fundo
	raiz.dataset.cena = a[formato].cena.ver ? "sim" : "nao";
	mostrar();
	ajustarTexto();
}

ouvir({
	estado: (e, idade) => { estado = e; mostrar(); relogio.acertar(e, idade); },
	mapa: (m) => mapa.mostrar(m),
	aparencia: vestir,
	imagens: (i) => { versao = i.versao; mostrar(); },
});
new ResizeObserver(ajustarTexto).observe($("texto"));
