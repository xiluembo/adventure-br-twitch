import { FINS, Relogio, el, imagem, ouvir, paragrafos, tituloDosVotos, vestirTema } from "./ligacao.js";
import { MARCAS, Mapa } from "./mapa.js";
import { Som } from "./som.js";

const $ = (id) => document.getElementById(id);
const pedido = new URLSearchParams(location.search);
const formato = pedido.get("formato") === "vertical" ? "vertical" : "horizontal";
const som = pedido.get("som") === "nao" ? null : new Som(); // para duas fontes não tocarem juntas
const mapa = new Mapa($("mapa"));
let estado = null, camadas = [], onde = null, auxilios = {}, aparencia = null, versao = 0, nomes = true, textoMostrado = null, parado = false;

document.documentElement.dataset.formato = formato;

function icone(coisa) {
	const i = el("img", { src: imagem("objetos", coisa.id, versao), alt: "" });
	i.addEventListener("error", () => i.remove());
	return i;
}

const coisa = (c) => el("li", {}, icone(c), el("span", {}, c.nome));

// ---- cena ----

let cenaMostrada = "";

/** As camadas de uma cena são uma pilha só, que surge por cima da anterior quando está inteira. */
async function mostrarCena() {
	const assinatura = JSON.stringify([camadas, versao]);
	if (assinatura === cenaMostrada) return;
	cenaMostrada = assinatura;
	const pilha = el("div", { class: "pilha" });
	await Promise.all(camadas.map((c) => new Promise((pronta) => {
		const [tipo, id] = c.arquivo.split("/");
		const i = el("img", { src: imagem(tipo, id, versao), alt: "", "data-camada": c.camada });
		i.style.opacity = c.opacidade / 100;
		if (c.l < 100) {
			i.classList.add("solta");
			Object.assign(i.style, { left: c.x + "%", top: c.y + "%", width: c.l + "%" });
		}
		i.addEventListener("load", pronta);
		i.addEventListener("error", () => { i.remove(); pronta(); }); // se faltar o arquivo, fica sem ele
		pilha.append(i);
	})));
	if (assinatura !== cenaMostrada) return; // mudou de novo enquanto carregava
	const antigas = [...$("fotos").children];
	$("fotos").append(pilha);
	setTimeout(() => antigas.forEach((a) => a.remove()), parado ? 0 : 700);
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
	if (auxilios.valores) itens.push(el("li", {}, `Lâmpada: ${auxilios.valores.lampada} turnos · Agora: ${auxilios.valores.pontos} pontos`));
	if (auxilios.saidas?.length) itens.push(el("li", {}, `Por tentar: ${auxilios.saidas.join(", ")}`));
	if (e.pontos) itens.push(el("li", {}, `Pontos: ${e.pontos.valor} de ${e.pontos.maximo}`));
	itens.push(el("li", { class: "discreto" }, `${e.campanha && e.campanha !== "Principal" ? `${e.campanha} · ` : ""}Expedição ${e.expedicao}`));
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

function mostrarNotas() {
	const itens = onde ? [
		...onde.marcas.map((m) => el("li", { class: "marca" }, `${MARCAS[m]?.[0] ?? ""} ${MARCAS[m]?.[1] ?? m}`)),
		...onde.notas.slice(-3).map((n) => el("li", {}, n.texto, nomes && el("small", {}, ` — ${n.autor}`))),
	] : [];
	$("notas").replaceChildren(...itens);
}

function legendar(legenda) {
	if (!legenda) return;
	const li = el("li", {}, legenda);
	$("legendas").append(li);
	const l = $("legendas"); // as antigas dão lugar às novas, sem cortar nenhuma
	while (l.children.length > 1 && l.scrollWidth > l.clientWidth) l.firstChild.remove();
	setTimeout(() => li.remove(), 4500);
}

// Uma de cada vez, e só as que chegam com a página aberta
let premiada = null, campanha = null;
const premios = [];

function mostrarPremio() {
	const p = premios[0];
	if (!p) return $("conquistas").replaceChildren();
	$("conquistas").replaceChildren(el("li", {}, el("b", {}, `🏆 ${p.nome}`), el("div", {}, p.texto),
		nomes && p.quem.length ? el("small", {}, p.quem.slice(0, 5).join(", ") + (p.quem.length > 5 ? "…" : "")) : null));
	caber("q-conquistas");
	setTimeout(() => { premios.shift(); mostrarPremio(); }, 7000);
}

function premiar(c) {
	const ultima = c.recentes.at(-1)?.n ?? 0;
	const novas = premiada === null || c.campanha !== campanha ? [] : c.recentes.filter((p) => p.n > premiada);
	const parada = !premios.length;
	premiada = ultima;
	campanha = c.campanha;
	premios.push(...novas);
	premios.splice(6); // muitas de uma vez: o resto fica no diário
	if (parada && novas.length) mostrarPremio();
}

function mostrar() {
	const e = estado;
	if (!e) return;
	document.body.dataset.pronto = "sim";
	mostrarCena();
	$("lugar").replaceChildren(e.lugar?.nome ?? "", ...(e.lugar && onde?.apelido ? [el("span", {}, ` “${onde.apelido}”`)] : []));
	$("lugar").hidden = !e.lugar;
	$("objetos").replaceChildren(...e.objetos.map(coisa));
	$("itens").replaceChildren(...(e.inventario.length ? e.inventario.map(coisa) : [el("li", { class: "discreto" }, "Nada nas mãos")]));
	$("avisos-lista").replaceChildren(...e.avisos.slice(-4).map((a) => el("li", {}, a.texto)));
	mostrarTexto(e);
	mostrarSituacao(e);
	mostrarVotos(e);
	mostrarNotas();
	["q-inventario", "q-votos", "q-avisos", "q-notas"].forEach(caber);
}

const relogio = new Relogio((falta, parte) => {
	$("tempo").textContent = falta === null ? "" : `${falta} s`;
	$("barra").style.transform = `scaleX(${parte})`;
});

function vestir(a) {
	const raiz = document.documentElement;
	aparencia = a;
	vestirTema(a.tema, versao, mostrar); // outras letras ocupam outro espaço
	som?.regular(a.som);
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

let ambiente = null, efeitos = null;

ouvir({
	estado: (e, idade) => { estado = e; mostrar(); relogio.acertar(e, idade); },
	mapa: (m) => {
		mapa.mostrar(m);
		onde = m.lugares.find((l) => l.n === m.atual) ?? null;
		mostrar();
	},
	aparencia: vestir,
	auxilios: (a) => { auxilios = a; mostrar(); },
	conquistas: premiar,
	cena: (c) => { camadas = c; mostrar(); },
	som: (s, idade) => {
		const novos = efeitos !== null && s.n !== efeitos && idade < 3000; // ao abrir, não repete os antigos
		efeitos = s.n;
		som?.mostrar(s, novos);
		if (novos) s.efeitos.forEach((e) => legendar(e.legenda));
		if (s.ambiente?.legenda !== ambiente) legendar(ambiente = s.ambiente?.legenda);
	},
	midia: (m) => {
		versao = m.versao;
		som?.trocar(versao);
		if (aparencia) vestirTema(aparencia.tema, versao, mostrar);
		mostrar();
	},
});
new ResizeObserver(ajustarTexto).observe($("texto"));
