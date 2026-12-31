// O desenho do mapa, usado no HUD, no painel e na página própria.
const NS = "http://www.w3.org/2000/svg";
const PASSO_X = 272, PASSO_Y = 142, LARGURA = 168, ALTURA = 74;

function svg(nome, atributos = {}, texto) {
	const e = document.createElementNS(NS, nome);
	for (const [k, v] of Object.entries(atributos)) e.setAttribute(k, v);
	if (texto != null) e.textContent = texto;
	return e;
}

function quebrar(nome, limite = 19) {
	const linhas = [""];
	for (const palavra of nome.split(" ")) {
		const atual = linhas[linhas.length - 1];
		if (atual && atual.length + 1 + palavra.length > limite) linhas.push(palavra);
		else linhas[linhas.length - 1] = atual ? atual + " " + palavra : palavra;
	}
	return linhas;
}

const palavras = (lista) => lista.join(", ");

export class Mapa {
	/** interativo: arrastar, aproximar, teclado e escolher um lugar */
	constructor(caixa, { interativo = false, escolher = () => {} } = {}) {
		this.caixa = caixa;
		this.interativo = interativo;
		this.escolher = escolher;
		this.dados = { lugares: [], caminhos: [], atual: 0 };
		this.centro = [0, 0];
		this.zoom = interativo ? 1 : 1.15;
		this.seguir = true;
		this.svg = svg("svg", { class: "mapa", role: interativo ? "application" : "img" });
		caixa.append(this.svg);
		new ResizeObserver(() => this.enquadrar()).observe(caixa);
		if (interativo) this.ligarControles();
	}

	mostrar(dados) {
		this.dados = dados;
		const lugar = new Map(dados.lugares.map((l) => [l.n, l]));
		const atual = lugar.get(dados.atual);
		const focado = document.activeElement?.dataset?.lugar;
		this.svg.setAttribute("aria-label", atual
			? `Mapa com ${dados.lugares.length} lugares. Agora: ${atual.nome}.`
			: `Mapa com ${dados.lugares.length} lugares.`);
		this.svg.replaceChildren(this.seta());

		const caminhos = svg("g", { class: "caminhos" }), rotulos = svg("g", { class: "rotulos" });
		const volta = new Set(dados.caminhos.map((c) => `${c.para} ${c.de}`));
		for (const c of dados.caminhos) {
			const a = lugar.get(c.de), b = lugar.get(c.para);
			if (!a || !b) continue;
			const dupla = volta.has(`${c.de} ${c.para}`);
			const [x1, y1] = [a.x * PASSO_X, a.y * PASSO_Y], [x2, y2] = [b.x * PASSO_X, b.y * PASSO_Y];
			const d = Math.hypot(x2 - x1, y2 - y1) || 1;
			const [ux, uy] = [(x2 - x1) / d, (y2 - y1) / d];
			// Entre vizinhos, uma reta; mais longe, uma curva que não some atrás dos outros
			const longe = Math.max(Math.abs(a.x - b.x), Math.abs(a.y - b.y)) > 1;
			const lado = longe ? Math.min(90, d * 0.16) : dupla ? 16 : 0;
			const [mx, my] = [(x1 + x2) / 2 - uy * lado, (y1 + y2) / 2 + ux * lado];
			const [fx, fy] = this.borda(x2, y2, mx, my), [ix, iy] = this.borda(x1, y1, mx, my);
			caminhos.append(svg("path", {
				d: `M${ix} ${iy}Q${mx} ${my} ${fx} ${fy}`, "marker-end": "url(#seta)",
				class: c.de === dados.atual ? "daqui" : "",
			}));
			const t = dupla ? 0.4 : 0.5; // cada sentido com o seu nome, do lado de onde sai
			const px = (1 - t) ** 2 * ix + 2 * t * (1 - t) * mx + t * t * fx;
			const py = (1 - t) ** 2 * iy + 2 * t * (1 - t) * my + t * t * fy;
			// Os dois sentidos ficam em lados opostos: o nome acompanha o lado da sua linha
			const [nx, ny] = dupla && !longe ? [-uy * 22, ux * 9] : [0, 0];
			rotulos.append(svg("text", { x: px + nx, y: py + ny + 4, class: c.de === dados.atual ? "daqui" : "" },
				palavras(c.palavras.slice(0, 2)) + (c.palavras.length > 2 ? "…" : "")));
		}
		const lugares = svg("g");
		for (const l of dados.lugares) {
			const g = svg("g", {
				class: "lugar" + (l.talvez ? " talvez" : "") + (l.n === dados.atual ? " atual" : ""),
				transform: `translate(${l.x * PASSO_X} ${l.y * PASSO_Y})`,
			});
			g.append(svg("rect", { x: -LARGURA / 2, y: -ALTURA / 2, width: LARGURA, height: ALTURA, rx: 12 }));
			const linhas = quebrar(l.nome + (l.talvez ? " (talvez)" : ""));
			const t = svg("text", { class: "nome" + (linhas.length > 2 ? " pequeno" : "") });
			const passo = linhas.length > 2 ? 17 : 20;
			linhas.forEach((linha, i) =>
				t.append(svg("tspan", { x: 0, y: (i - (linhas.length - 1) / 2) * passo + 6 }, linha)));
			g.append(t);
			if (this.interativo) {
				g.setAttribute("tabindex", "0");
				g.setAttribute("role", "button");
				g.setAttribute("aria-label", l.nome + (l.talvez ? ", talvez já visto" : "") +
					(l.n === dados.atual ? ", lugar atual" : ""));
				g.dataset.lugar = l.n;
				g.addEventListener("click", () => this.escolher(l, dados));
				g.addEventListener("keydown", (e) => {
					if (e.key === "Enter" || e.key === " ") {
						e.preventDefault();
						this.escolher(l, dados);
					}
				});
			}
			lugares.append(g);
		}
		this.svg.append(caminhos, lugares, rotulos);
		if (focado) this.svg.querySelector(`[data-lugar="${CSS.escape(focado)}"]`)?.focus();
		if (atual && this.seguir) this.centro = [atual.x * PASSO_X, atual.y * PASSO_Y];
		this.enquadrar();
	}

	// Onde a linha que vem de (mx, my) encontra o retângulo do lugar
	borda(x, y, mx, my) {
		const dx = mx - x, dy = my - y;
		const k = Math.min((LARGURA / 2 + 5) / Math.abs(dx || 1e-6), (ALTURA / 2 + 5) / Math.abs(dy || 1e-6), 1);
		return [x + dx * k, y + dy * k];
	}

	seta() {
		const defs = svg("defs"), m = svg("marker", {
			id: "seta", viewBox: "0 0 10 10", refX: 9, refY: 5, markerWidth: 7, markerHeight: 7,
			orient: "auto-start-reverse",
		});
		m.append(svg("path", { d: "M0 1L10 5L0 9z", class: "ponta" }));
		defs.append(m);
		return defs;
	}

	enquadrar() {
		const { clientWidth: w, clientHeight: h } = this.caixa;
		if (!w || !h) return;
		// No HUD, cabem sempre uns três lugares de largura, seja qual for o tamanho do quadro
		const escala = this.interativo ? this.zoom : Math.min(w / 700, h / 390) * this.zoom;
		const [vw, vh] = [w / escala, h / escala];
		this.escala = escala;
		this.svg.setAttribute("viewBox", `${this.centro[0] - vw / 2} ${this.centro[1] - vh / 2} ${vw} ${vh}`);
	}

	aproximar(fator) {
		this.zoom = Math.min(2.5, Math.max(0.15, this.zoom * fator));
		this.enquadrar();
	}

	andar(dx, dy) {
		this.seguir = false;
		this.centro = [this.centro[0] + dx / this.escala, this.centro[1] + dy / this.escala];
		this.enquadrar();
	}

	centralizar() {
		this.seguir = true;
		this.mostrar(this.dados);
	}

	verTudo() {
		const { lugares } = this.dados;
		if (!lugares.length) return;
		const xs = lugares.map((l) => l.x * PASSO_X), ys = lugares.map((l) => l.y * PASSO_Y);
		const [x0, x1, y0, y1] = [Math.min(...xs), Math.max(...xs), Math.min(...ys), Math.max(...ys)];
		this.seguir = false;
		this.centro = [(x0 + x1) / 2, (y0 + y1) / 2];
		this.zoom = Math.min(1.2, this.caixa.clientWidth / (x1 - x0 + PASSO_X * 1.2),
			this.caixa.clientHeight / (y1 - y0 + PASSO_Y * 1.3));
		this.enquadrar();
	}

	ligarControles() {
		let arrasto = null;
		this.svg.setAttribute("tabindex", "0");
		this.svg.addEventListener("pointerdown", (e) => {
			arrasto = [e.clientX, e.clientY];
		});
		addEventListener("pointermove", (e) => {
			if (!arrasto) return;
			this.andar(arrasto[0] - e.clientX, arrasto[1] - e.clientY);
			arrasto = [e.clientX, e.clientY];
		});
		addEventListener("pointerup", () => (arrasto = null));
		addEventListener("pointercancel", () => (arrasto = null));
		this.svg.addEventListener("wheel", (e) => {
			e.preventDefault();
			this.aproximar(e.deltaY < 0 ? 1.12 : 1 / 1.12);
		}, { passive: false });
		this.svg.addEventListener("keydown", (e) => {
			const mover = { ArrowLeft: [-60, 0], ArrowRight: [60, 0], ArrowUp: [0, -60], ArrowDown: [0, 60] }[e.key];
			if (mover) this.andar(...mover);
			else if (e.key === "+" || e.key === "=") this.aproximar(1.2);
			else if (e.key === "-") this.aproximar(1 / 1.2);
			else if (e.key === "Home") this.centralizar();
			else return;
			e.preventDefault();
		});
	}
}

/** Em texto, o que o desenho mostra de um lugar. */
export function descrever(lugar, dados) {
	const nome = new Map(dados.lugares.map((l) => [l.n, l.nome]));
	const linhas = dados.caminhos.filter((c) => c.de === lugar.n)
		.map((c) => `${palavras(c.palavras)}: ${nome.get(c.para)}`);
	if (lugar.sem_saida.length) linhas.push(`sem saída: ${palavras(lugar.sem_saida)}`);
	if (lugar.talvez) linhas.push("O texto deste lugar serve para mais de um. Pode ser um já visto.");
	return linhas.length ? linhas : ["Nenhuma saída usada ainda."];
}
