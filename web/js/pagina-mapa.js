import { el, nomeDe, ouvir, vestirTema } from "./ligacao.js";
import { Mapa, ficha } from "./mapa.js";

const $ = (id) => document.getElementById(id);
let escolhido = null, dados = null, lembrancas = {}, auxilios = {}, mostrado = "";

function mostrarLugar(lugar) {
	const assinatura = JSON.stringify([lugar, dados?.caminhos, lembrancas[lugar?.id], auxilios.salas]);
	mapa.realcar(lugar?.n ?? 0);
	if (!lugar || assinatura === mostrado) return; // sem anunciar de novo o que não mudou
	mostrado = assinatura;
	$("nome").textContent = `${lugar.n}. ${nomeDe(lugar)}`;
	$("ficha").replaceChildren(...ficha(lugar, dados, lembrancas, auxilios));
}

function escolher(lugar) {
	escolhido = lugar.n === dados.atual ? null : lugar.n; // no de agora, continua seguindo
	mostrarLugar(lugar);
}

function atualizar() {
	if (!dados) return;
	const por = (n) => dados.lugares.find((l) => l.n === n || l.unidos.includes(n));
	mostrarLugar(por(escolhido) ?? por(dados.atual));
}

const mapa = new Mapa($("mapa"), { interativo: true, escolher });

$("mais").onclick = () => mapa.aproximar(1.25);
$("menos").onclick = () => mapa.aproximar(0.8);
$("tudo").onclick = () => mapa.verTudo();
$("aqui").onclick = () => { escolhido = null; mapa.centralizar(); atualizar(); };

ouvir({
	mapa(m) {
		const foco = document.activeElement?.dataset?.item;
		dados = m;
		mapa.mostrar(m);
		atualizar();
		$("lista").replaceChildren(...m.lugares.map((l) => el("li", {},
			el("button", { onclick: () => escolher(l), "data-item": l.n, "aria-current": l.n === m.atual && "location" },
				`${l.n}. ${nomeDe(l)}` + (l.talvez && !l.unidos.length ? " (talvez)" : "")))));
		if (foco) document.querySelector(`[data-item="${CSS.escape(foco)}"]`)?.focus();
	},
	lembrancas(l) { lembrancas = l; atualizar(); },
	auxilios(a) { auxilios = a; atualizar(); },
	aparencia: (a) => vestirTema(a.tema),
});
