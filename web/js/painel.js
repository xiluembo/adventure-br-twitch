import { FASES, FINS, Relogio, el, nomeDe, ouvirComChave, paragrafos, vestirTema } from "./ligacao.js";
import { MARCAS, Mapa } from "./mapa.js";

let ultimoAviso = 0, pedidoNoMapa = null;
const $ = (id) => document.getElementById(id);
const ROTULOS = {
	cena: "Cena", lugar: "Lugar", situacao: "Situação", texto: "Texto", inventario: "Nas mãos",
	mapa: "Mapa", votos: "Votação", avisos: "Avisos", notas: "Notas do lugar", legendas: "Legendas dos sons",
	conquistas: "Conquistas",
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
	// As ações do jogo também viram avisos, com a seta; a resposta ao editor é o primeiro sem ela
	ultimoAviso = e.avisos.at(-1)?.n ?? 0;
	if (pedidoNoMapa !== null) {
		const resposta = e.avisos.find((a) => a.n > pedidoNoMapa && !a.texto.startsWith("▸"));
		if (resposta) {
			$("resposta-mapa").textContent = resposta.texto;
			pedidoNoMapa = null;
		}
	}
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
	for (const c of document.querySelectorAll("[data-auxilio]")) c.checked = p.auxilios.includes(c.dataset.auxilio);
	mostrarMemoria(p);
	$("problemas").textContent = p.registro.length;
	$("registro").replaceChildren(...p.registro.map((t) => el("li", {}, t)));
}

// ---- memória ----

let inscricoesMostradas = "";

function mostrarMemoria(p) {
	const campo = $("campanhas");
	if (document.activeElement !== campo) {
		campo.replaceChildren(...p.campanhas.map((c) => el("option", { value: c }, c)));
		campo.value = estado?.campanha ?? p.campanhas[0];
	}
	$("vestigios").checked = p.vestigios;
	$("dicas").checked = p.dicas;
	const assinatura = JSON.stringify(p.inscricoes);
	if (assinatura === inscricoesMostradas) return;
	inscricoesMostradas = assinatura;
	const esperam = p.inscricoes.filter((i) => !i.aprovada), prontas = p.inscricoes.filter((i) => i.aprovada);
	$("esperam").textContent = esperam.length;
	$("aprovar-tudo").hidden = esperam.length < 2;
	$("inscricoes").replaceChildren(...(p.inscricoes.length ? [...esperam, ...prontas].map((i) => el("li", {},
		el("p", {}, `“${i.texto}”`, el("small", {}, `${i.codigo} · ${i.quem || "do programa"} · ${i.lugar}${i.aprovada ? " · aprovada" : ""}`)),
		!i.aprovada && el("button", { "data-manda": `!aprovar ${i.codigo}`, "aria-label": `Aprovar ${i.codigo}` }, "Aprovar"),
		el("button", { "data-manda": `!rejeitar ${i.codigo}`, "aria-label": `Apagar ${i.codigo}` }, i.aprovada ? "Apagar" : "Rejeitar")))
		: [el("li", { class: "nota" }, "Nenhuma inscrição.")]));
}

$("vestigios").addEventListener("change", () => comando("!vestigios"));
$("dicas").addEventListener("change", () => comando("!dicas"));
$("campanhas").addEventListener("change", () => comando("!campanha " + $("campanhas").value));

// ---- mapa ----

// Enquanto ninguém escolhe outro, o editor acompanha o lugar da partida
let dadosDoMapa = null, escolhido = 0, seguindo = true;
const escolher = (n) => { seguindo = n === dadosDoMapa?.atual; escolhido = n; mostrarEditor(); };

for (const evento of ["click", "submit", "change"])
	$("cartografia").addEventListener(evento, () => {
		pedidoNoMapa = ultimoAviso;
		$("resposta-mapa").textContent = "";
	}, true);

const mapa = new Mapa($("mapa"), {
	interativo: true,
	escolher: (l) => escolher(l.n),
	mover: (l, x, y) => comando(`!mover @${l.n} ${x} ${y}`),
});
const lugarEscolhido = () => dadosDoMapa?.lugares.find((l) => l.n === escolhido || l.unidos.includes(escolhido));

$("modo-mapa").addEventListener("change", () => comando("!mapa " + $("modo-mapa").value));
$("mapa-aqui").addEventListener("click", () => { mapa.centralizar(); escolher(dadosDoMapa?.atual ?? 0); });
$("mapa-tudo").addEventListener("click", () => mapa.verTudo());
$("mapa-mais").addEventListener("click", () => mapa.aproximar(1.25));
$("mapa-menos").addEventListener("click", () => mapa.aproximar(0.8));
$("lugar-mapa").addEventListener("change", () => escolher(Number($("lugar-mapa").value)));
for (const c of document.querySelectorAll("[data-auxilio]"))
	c.addEventListener("change", () => comando("!auxilio " + c.dataset.auxilio));

function noLugar(form, texto) {
	$(form).addEventListener("submit", (e) => {
		e.preventDefault();
		const pedido = texto(e.target);
		if (pedido) comando(pedido);
	});
}
const campo = (f) => f.querySelector("input").value.trim();
noLugar("f-nome", (f) => campo(f) && `!nome @${escolhido} ${campo(f)}`);
noLugar("f-nota", (f) => {
	const texto = campo(f);
	f.querySelector("input").value = "";
	return texto && `!nota @${escolhido} ${texto}`;
});
noLugar("f-ligar", (f) => `!ligar @${escolhido} ${campo(f)} ${f.querySelector("select").value}`);
noLugar("f-unir", (f) => f.querySelector("select").value && `!unir @${escolhido} ${f.querySelector("select").value}`);
$("sem-nome").addEventListener("click", () => comando(`!apagar @${escolhido} nome`));
for (const b of document.querySelectorAll("[data-passo]"))
	b.addEventListener("click", () => {
		const l = lugarEscolhido(), [dx, dy] = b.dataset.passo.split(" ").map(Number);
		if (l) comando(`!mover @${l.n} ${l.x + dx} ${l.y + dy}`);
	});

/** Refaz uma parte só quando ela muda, para o foco do teclado não se perder. */
function refazer(onde, chave, montar) {
	const assinatura = JSON.stringify(chave);
	if (onde.dataset.assinatura === assinatura) return;
	const foco = onde.contains(document.activeElement) ? document.activeElement.dataset.chave : null;
	const valor = onde.value;
	onde.dataset.assinatura = assinatura;
	onde.replaceChildren(...montar());
	if (onde.tagName === "SELECT" && [...onde.options].some((o) => o.value === valor)) onde.value = valor;
	if (foco) (onde.querySelector(`[data-chave="${CSS.escape(foco)}"]`) ?? onde.querySelector("button, input"))?.focus();
}

const opcao = (l) => el("option", { value: l.n }, `${l.n}. ${nomeDe(l)}`);

function mostrarEditor() {
	const { lugares, caminhos } = dadosDoMapa;
	// Não troca de lugar com alguém no meio de uma nota
	if (seguindo && !$("ferramentas").contains(document.activeElement)) escolhido = dadosDoMapa.atual;
	const l = lugarEscolhido() ?? lugares.find((x) => x.n === dadosDoMapa.atual) ?? lugares[0];
	escolhido = l?.n ?? 0;
	mapa.realcar(escolhido);
	$("ferramentas").hidden = !l;
	const resumo = lugares.map((x) => [x.n, nomeDe(x)]);
	refazer($("lugar-mapa"), resumo, () => lugares.map(opcao));
	if (!l) return;
	$("lugar-mapa").value = l.n;
	const nome = $("f-nome").querySelector("input");
	if (document.activeElement !== nome) nome.value = l.apelido;
	nome.placeholder = l.nome;
	$("sem-nome").disabled = !l.apelido;
	refazer($("notas-mapa"), l.notas, () => l.notas.map((n) => el("li", {}, el("span", {}, n.texto, el("small", {}, ` — ${n.autor}`)),
		el("button", { "data-manda": `!apagar ${n.n}`, "data-chave": "nota" + n.n, "aria-label": `Apagar a nota: ${n.texto}` }, "Apagar"))));
	refazer($("marcas-mapa"), [l.n, l.marcas], () => Object.entries(MARCAS).map(([id, [sinal, titulo]]) => {
		const c = el("input", { type: "checkbox", checked: l.marcas.includes(id), "data-chave": id });
		c.addEventListener("change", () => comando(`!${c.checked ? "marcar" : "desmarcar"} @${l.n} ${id}`));
		return el("label", {}, c, ` ${sinal} ${titulo}`);
	}));
	const daqui = caminhos.filter((c) => c.de === l.n), nomes = new Map(lugares.map((x) => [x.n, nomeDe(x)]));
	refazer($("caminhos-mapa"), [daqui, resumo], () => daqui.flatMap((c) => c.palavras.map((p) => el("li", {},
		el("span", {}, `${p}: ${c.para}. ${nomes.get(c.para)}` + ({ esboco: " (a confirmar)", palpite: " (palpite)" }[c.tipo] ?? "")),
		c.tipo === "esboco" && el("button", { "data-manda": `!ligar @${l.n} ${p} ${c.para}`, "data-chave": `ok${p}${c.para}`, "aria-label": `Confirmar ${p}` }, "Confirmar"),
		el("button", { "data-manda": `!cortar @${l.n} ${p}`, "data-chave": `corta${p}${c.para}`, "aria-label": `Tirar ${p} do mapa` }, "Tirar")))));
	refazer($("f-ligar").querySelector("select"), resumo, () => lugares.map(opcao));
	// Só os que o jogo descreve do mesmo jeito, ou que se viram no escuro
	const iguais = lugares.filter((x) => x !== l && (x.id === l.id || x.id === "escuridao" || l.id === "escuridao"));
	refazer($("f-unir").querySelector("select"), iguais.map((x) => [x.n, nomeDe(x)]), () => iguais.map(opcao));
	$("f-unir").hidden = !iguais.length;
	refazer($("unidos-mapa"), l.unidos, () => l.unidos.map((n) => el("li", {}, `nº ${n}`,
		el("button", { "data-manda": `!separar @${n}`, "data-chave": "sep" + n, "aria-label": `Separar o nº ${n}` }, "×"))));
}

function mostrarMapa(m) {
	dadosDoMapa = m;
	mapa.mostrar(m);
	if (document.activeElement !== $("modo-mapa")) $("modo-mapa").value = m.modo;
	mostrarEditor();
}

// ---- aparência ----

let aparencia = null, mexendo = false, espera = 0, versaoDaMidia = 0;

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
	vestirTema(a.tema, versaoDaMidia);
	$("tema").value = a.tema;
	for (const c of document.querySelectorAll("[data-som]")) {
		c.value = a.som[c.dataset.som];
		c.nextElementSibling.textContent = c.value + "%";
	}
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

for (const c of document.querySelectorAll("[data-som]"))
	c.addEventListener("input", () => {
		aparencia.som[c.dataset.som] = Number(c.value);
		c.nextElementSibling.textContent = c.value + "%";
		guardar();
	});

function mostrarArquivos(a) {
	refazer($("tema"), a.temas, () => a.temas.map((t) => el("option", { value: t.id }, t.nome)));
	if (aparencia) $("tema").value = aparencia.tema;
	$("problema-midia").textContent = a.problema;
}

// A prévia não toca: o som já sai do HUD de verdade
function mostrarPrevia() {
	const src = $("aparencia").open ? "/hud?som=nao" + ($("formato").value === "vertical" ? "&formato=vertical" : "") : "about:blank";
	const quadro = $("previa").querySelector("iframe");
	if (quadro.getAttribute("src") !== src) quadro.setAttribute("src", src);
}

$("formato").addEventListener("change", () => { mostrarAparencia(aparencia); mostrarPrevia(); });
$("aparencia").addEventListener("toggle", mostrarPrevia);

// ---- ligação ----

if (!chave) {
	problema("Falta a chave. Abra o endereço do painel que aparece no terminal do jogo.");
} else {
	ouvirComChave(chave, {
		estado: mostrarEstado, painel: mostrarPainel, aparencia: mostrarAparencia, mapa: mostrarMapa, arquivos: mostrarArquivos,
		midia: (m) => { versaoDaMidia = m.versao; if (aparencia) vestirTema(aparencia.tema, versaoDaMidia); },
	}, (ligado, motivo) => {
		$("painel").hidden = !ligado && $("painel").hidden;
		if (ligado) problema("");
		else if (motivo === "chave") {
			sessionStorage.removeItem("chave");
			$("painel").hidden = true;
			problema("Esta chave não vale. Abra o endereço do painel que aparece no terminal do jogo.");
		} else problema("Sem conexão com o jogo. Tentando de novo…");
	});
}
