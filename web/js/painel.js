import { FASES, FINS, Relogio, el, ouvirComChave, paragrafos } from "./ligacao.js";

const $ = (id) => document.getElementById(id);
const ROTULOS = {
	cena: "Cena", lugar: "Lugar", situacao: "Situação", texto: "Texto", inventario: "Nas mãos",
	mapa: "Mapa", votos: "Votação", avisos: "Avisos",
};

// A chave vem depois de "#", que o navegador não manda para lugar nenhum. Sai da barra de
// endereço para não aparecer na transmissão.
let chave = location.hash.slice(1);
if (chave) {
	sessionStorage.setItem("chave", chave);
	history.replaceState(null, "", "/painel");
} else {
	chave = sessionStorage.getItem("chave") ?? "";
}

function problema(texto) {
	$("problema").textContent = texto ?? "";
	$("problema").hidden = !texto;
}

async function mandar(caminho, corpo) {
	try {
		const r = await fetch("/painel/" + caminho, {
			method: "POST",
			headers: { "X-Chave": chave, "Content-Type": "application/json" },
			body: JSON.stringify(corpo),
		});
		if (r.ok) return "";
		return (await r.json().catch(() => ({}))).erro ?? `Erro ${r.status}`;
	} catch {
		return "Sem conexão com o jogo.";
	}
}

async function comando(texto) {
	problema(await mandar("comando", { texto }));
}

document.addEventListener("click", (e) => {
	const texto = e.target.closest("[data-manda]")?.dataset.manda;
	if (texto) comando(texto);
});

// ---- jogo ----

let estado = null;

$("jogar").addEventListener("submit", (e) => {
	e.preventDefault();
	if (!$("acao").value.trim()) return;
	comando($("acao").value.trim());
	$("acao").value = "";
});
$("forcar").addEventListener("click", () => {
	const texto = $("acao").value.trim();
	if (!texto) return $("acao").focus();
	comando("!forcar " + texto);
	$("acao").value = "";
});
$("pausa").addEventListener("click", () => comando(estado?.fase === "pausa" ? "!continuar" : "!pausar"));
$("modo").addEventListener("change", () => comando("!modo " + $("modo").value));
$("rodada").addEventListener("submit", (e) => {
	e.preventDefault();
	comando("!tempo " + $("rodada").querySelector("input").value);
});

// No meio de uma partida, o próprio jogo só recomeça no segundo pedido
let pedido = 0;
$("reiniciar").addEventListener("click", () => {
	const b = $("reiniciar");
	comando("!reiniciar");
	clearTimeout(pedido);
	if (estado?.fim != null || b.textContent.startsWith("Clique")) {
		b.textContent = "Começar outra expedição";
		return;
	}
	b.textContent = "Clique de novo para confirmar";
	pedido = setTimeout(() => (b.textContent = "Começar outra expedição"), 8000);
});

for (const form of document.querySelectorAll("form[data-ordem]"))
	form.addEventListener("submit", (e) => {
		e.preventDefault();
		const campo = form.querySelector("input");
		comando(`${form.dataset.ordem} ${campo.value.trim()}`);
		campo.value = "";
	});

const relogio = new Relogio((falta) => ($("tempo").textContent = falta === null ? "" : `${falta} s`));

function mostrarDecisao(e) {
	const botoes = {
		confirmacao: [["Confirmar desistência", "!confirmar"], ["Recusar", "!recusar"]],
		fim: e.restam != null ? [["Começar já", "!reiniciar"], ["Não começar outra", "!recusar"]] : [],
	}[e.fase] ?? [];
	$("decisao").hidden = !botoes.length;
	$("decisao").replaceChildren(...botoes.map(([t, m]) => el("button", { "data-manda": m }, t)));
}

let textoMostrado = null, votosMostrados = "";

function mostrarEstado(e, idade) {
	estado = e;
	$("lugar").textContent = e.lugar?.nome ?? "Adventure BR";
	$("fase").textContent = [`Expedição ${e.expedicao}`, e.fase === "jogando" ? "em jogo" : FASES[e.fase],
		e.fim != null ? FINS[e.fim] : "", e.vez && `vez de ${e.vez}`].filter(Boolean).join(" · ");
	if (e.texto !== textoMostrado) {
		textoMostrado = e.texto;
		$("texto").replaceChildren(...paragrafos(e.texto).map((p) => el("p", {}, p)));
		$("texto").scrollTop = 0;
	}
	$("pausa").textContent = e.fase === "pausa" ? "Continuar" : "Pausar";
	if (document.activeElement !== $("modo")) $("modo").value = e.modo;
	const escolhe = e.fase === "empate" || e.modo === "streamer";
	const assinatura = JSON.stringify([e.votos, escolhe]);
	if (assinatura !== votosMostrados) { // sem refazer os botões à toa: o foco se perderia
		votosMostrados = assinatura;
		$("votos").replaceChildren(...(e.votos.length ? e.votos.map((v, i) => el("li", {},
			el("b", {}, v.acao), el("span", {}, `${v.votos}`),
			escolhe && el("button", { "data-manda": `!escolher ${i + 1}`, "aria-label": `Escolher ${v.acao}` }, "Escolher"),
			el("button", { "data-manda": `!vetar ${v.acao}`, "aria-label": `Vetar ${v.acao}` }, "Vetar")))
			: [el("li", { class: "nota" }, "Nenhum voto ainda.")]));
	}
	$("avisos").replaceChildren(...e.avisos.map((a) => el("li", {}, a.texto)));
	mostrarDecisao(e);
	relogio.acertar(e, idade);
}

function mostrarPainel(p) {
	const fichas = (lista, desfaz) => lista.map((x) =>
		el("li", {}, x, el("button", { "data-manda": `${desfaz} ${x}`, "aria-label": `Liberar ${x}` }, "×")));
	$("bloqueados").replaceChildren(...fichas(p.bloqueados, "!desbloquear"));
	$("proibidas").replaceChildren(...fichas(p.proibidas, "!permitir"));
	$("desfazer").disabled = !p.desfazer;
	const campo = $("rodada").querySelector("input");
	if (document.activeElement !== campo) campo.value = p.rodada;
	$("problemas").textContent = p.registro.length;
	$("registro").replaceChildren(...p.registro.map((t) => el("li", {}, t)));
}

// ---- aparência ----

let aparencia = null, mexendo = false, espera = 0;

function guardar() {
	clearTimeout(espera);
	espera = setTimeout(async () => ($("erro-aparencia").textContent = await mandar("aparencia", aparencia)), 250);
}

function por(quadro, molde) {
	Object.assign(molde.style, { left: quadro.x + "%", top: quadro.y + "%", width: quadro.l + "%", height: quadro.a + "%" });
	molde.hidden = !quadro.ver;
}

function mover(quadro, dx, dy, tamanho) {
	const limite = (v, a, b) => Math.round(Math.min(b, Math.max(a, v)) * 10) / 10;
	if (tamanho) {
		quadro.l = limite(quadro.l + dx, 4, 100 - quadro.x);
		quadro.a = limite(quadro.a + dy, 3, 100 - quadro.y);
	} else {
		quadro.x = limite(quadro.x + dx, 0, 100 - quadro.l);
		quadro.y = limite(quadro.y + dy, 0, 100 - quadro.a);
	}
}

function molde(nome, quadro) {
	const m = el("div", { class: "molde", tabindex: "0", role: "group", "data-nome": nome, "aria-label": `Quadro ${ROTULOS[nome]}` },
		el("span", {}, ROTULOS[nome]), el("i", {}));
	por(quadro, m);
	m.addEventListener("pointerdown", (e) => {
		const tamanho = e.target.tagName === "I", area = $("moldes").getBoundingClientRect();
		let [x, y] = [e.clientX, e.clientY];
		mexendo = true;
		m.setPointerCapture(e.pointerId);
		m.onpointermove = (p) => {
			mover(quadro, (100 * (p.clientX - x)) / area.width, (100 * (p.clientY - y)) / area.height, tamanho);
			[x, y] = [p.clientX, p.clientY];
			por(quadro, m);
		};
		m.onpointerup = m.onpointercancel = () => {
			m.onpointermove = null;
			mexendo = false;
			guardar();
		};
	});
	m.addEventListener("keydown", (e) => {
		const d = { ArrowLeft: [-1, 0], ArrowRight: [1, 0], ArrowUp: [0, -1], ArrowDown: [0, 1] }[e.key];
		if (!d) return;
		e.preventDefault();
		mover(quadro, ...d, e.shiftKey);
		por(quadro, m);
		guardar();
	});
	return m;
}

function mostrarAparencia(a) {
	if (mexendo) return;
	aparencia = a;
	document.documentElement.dataset.tema = a.tema;
	$("tema").value = a.tema;
	$("letra").value = a.letra;
	$("letra-valor").textContent = a.letra + "%";
	$("movimento").checked = a.movimento;
	$("nomes").checked = a.nomes;
	const formato = $("formato").value, foco = document.activeElement?.dataset?.nome;
	$("previa").dataset.formato = formato;
	$("moldes").replaceChildren(...Object.entries(a[formato])
		.sort((p, q) => q[1].l * q[1].a - p[1].l * p[1].a) // os menores por cima
		.map(([n, q]) => molde(n, q)));
	$("quadros").replaceChildren(...Object.entries(ROTULOS).map(([n, t]) => {
		const c = el("input", { type: "checkbox", checked: a[formato][n].ver, "data-nome": "ver-" + n });
		c.addEventListener("change", () => { a[formato][n].ver = c.checked; guardar(); });
		return el("label", {}, c, " " + t);
	}));
	if (foco) document.querySelector(`[data-nome="${CSS.escape(foco)}"]`)?.focus();
}

for (const [id, ler] of [["tema", (c) => c.value], ["letra", (c) => Number(c.value)], ["movimento", (c) => c.checked], ["nomes", (c) => c.checked]])
	$(id).addEventListener("input", (e) => {
		aparencia[id] = ler(e.target);
		if (id === "letra") $("letra-valor").textContent = aparencia.letra + "%";
		guardar();
	});

function mostrarPrevia() {
	const src = $("aparencia").open ? "/hud" + ($("formato").value === "vertical" ? "?formato=vertical" : "") : "about:blank";
	const quadro = $("previa").querySelector("iframe");
	if (quadro.getAttribute("src") !== src) quadro.setAttribute("src", src);
}

$("formato").addEventListener("change", () => { mostrarAparencia(aparencia); mostrarPrevia(); });
$("aparencia").addEventListener("toggle", mostrarPrevia);
$("recarregar").addEventListener("click", async () => problema(await mandar("imagens", {})));

// ---- ligação ----

if (!chave) {
	problema("Falta a chave. Abra o endereço do painel que aparece no terminal do jogo.");
} else {
	ouvirComChave(chave, { estado: mostrarEstado, painel: mostrarPainel, aparencia: mostrarAparencia }, (ligado, motivo) => {
		$("painel").hidden = !ligado && $("painel").hidden;
		if (ligado) problema("");
		else if (motivo === "chave") {
			sessionStorage.removeItem("chave");
			$("painel").hidden = true;
			problema("Esta chave não vale. Abra o endereço do painel que aparece no terminal do jogo.");
		} else problema("Sem conexão com o jogo. Tentando de novo…");
	});
}
