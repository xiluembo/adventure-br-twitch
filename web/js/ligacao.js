// A ligação com o jogo. Cada canal chega inteiro, e só quando muda.

/** Páginas públicas: a reconexão é do próprio navegador. */
export function ouvir(canais, aoMudarLigacao = () => {}) {
	const fonte = new EventSource("/eventos");
	for (const [nome, tratar] of Object.entries(canais))
		fonte.addEventListener(nome, (e) => {
			const { dados, idade } = JSON.parse(e.data);
			tratar(dados, idade);
		});
	fonte.onopen = () => aoMudarLigacao(true);
	fonte.onerror = () => aoMudarLigacao(false);
}

/** O painel manda a chave em um cabeçalho, o que EventSource não faz. */
export async function ouvirComChave(chave, canais, aoMudarLigacao) {
	for (;;) {
		try {
			const r = await fetch("/painel/eventos", { headers: { "X-Chave": chave } });
			if (r.status === 401) {
				aoMudarLigacao(false, "chave");
				return;
			}
			if (!r.ok) throw new Error(r.status);
			aoMudarLigacao(true);
			const leitor = r.body.pipeThrough(new TextDecoderStream()).getReader();
			let resto = "";
			for (;;) {
				const { done, value } = await leitor.read();
				if (done) break;
				resto += value;
				const partes = resto.split("\n\n");
				resto = partes.pop();
				for (const parte of partes) {
					const m = /^event: (\w+)\ndata: (.*)$/.exec(parte);
					if (!m) continue;
					const { dados, idade } = JSON.parse(m[2]);
					canais[m[1]]?.(dados, idade);
				}
			}
		} catch {
			// cai na espera abaixo
		}
		aoMudarLigacao(false);
		await new Promise((r) => setTimeout(r, 2000));
	}
}

/** Um elemento com texto puro: nada que venha do chat vira HTML. */
export function el(nome, atributos = {}, ...filhos) {
	const e = document.createElement(nome);
	for (const [k, v] of Object.entries(atributos)) {
		if (k.startsWith("on")) e.addEventListener(k.slice(2), v);
		else if (v === true) e.setAttribute(k, "");
		else if (v !== false && v != null) e.setAttribute(k, v);
	}
	e.append(...filhos.filter((f) => f != null && f !== false));
	return e;
}

/**
 * O jogo quebra as linhas em até 66 letras. Junta as que só quebraram por falta de espaço, e
 * mantém as listas e os letreiros.
 */
export function paragrafos(texto) {
	const saida = [];
	for (const bloco of texto.replace(/\s+$/, "").split(/\n\s*\n/)) {
		const linhas = [];
		let anterior = null;
		for (const linha of bloco.split("\n")) {
			const palavra = linha.split(" ")[0];
			const coube = anterior === null || !palavra || anterior.length + 1 + palavra.length <= 66;
			if (coube) linhas.push(linha);
			else linhas[linhas.length - 1] += " " + linha;
			anterior = linha;
		}
		if (linhas.some((l) => l.trim())) saida.push(linhas.join("\n"));
	}
	return saida;
}

export const FASES = {
	jogando: "Votação",
	pergunta: "Sim ou não?",
	confirmacao: "Desistir mesmo?",
	empate: "Empate",
	reinicio: "Começar outra?",
	fim: "Fim da expedição",
	pausa: "Em pausa",
};

export const FINS = {
	vitoria: "Vitória!",
	ruim: "A expedição terminou mal.",
	desistencia: "A expedição desistiu.",
	"": "O jogo parou.",
};

export function tituloDosVotos(estado) {
	if (estado.fase === "jogando" && estado.modo === "streamer") return "Sugestões";
	if (estado.fase === "jogando" && estado.modo !== "democracia") return "Quem joga";
	return FASES[estado.fase] ?? "";
}

/** Conta o tempo que falta entre um aviso e outro. */
export class Relogio {
	constructor(mostrar) {
		this.mostrar = mostrar;
		this.fim = null;
		this.total = 0;
		setInterval(() => this.bater(), 250);
	}
	acertar(estado, idade) {
		if (estado.restam == null) {
			this.fim = null;
		} else {
			const falta = Math.max(0, estado.restam - (estado.parado ? 0 : idade));
			const fim = performance.now() + falta;
			if (this.fim === null || Math.abs(fim - this.fim) > 400) this.total = Math.max(falta, 1000);
			this.fim = fim;
		}
		this.parado = estado.parado ? estado.restam : null;
		this.bater();
	}
	bater() {
		if (this.fim === null) return this.mostrar(null, 0);
		const falta = this.parado ?? Math.max(0, this.fim - performance.now());
		this.mostrar(Math.ceil(falta / 1000), Math.min(1, falta / this.total));
	}
}

export const imagem = (tipo, id, versao) => `/imagens/${tipo}/${id}?v=${versao}`;

/** Troca o tema sem piscar: o antigo só sai quando o novo chega. */
export function vestirTema(tema, versao = 0, pronto = () => {}) {
	const endereco = `/temas/${tema}.css?v=${versao}`;
	const antigos = [...document.querySelectorAll("link[data-tema]")];
	document.documentElement.dataset.tema = tema;
	if (antigos.at(-1)?.getAttribute("href") === endereco) return;
	const link = el("link", { rel: "stylesheet", href: endereco, "data-tema": tema });
	link.addEventListener("load", () => { antigos.forEach((a) => a.remove()); pronto(); });
	document.head.append(link);
}

/** O nome que os jogadores deram ao lugar, ou o de sempre. */
export const nomeDe = (lugar) => lugar.apelido || lugar.nome;
