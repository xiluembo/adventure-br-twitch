import { el, ouvir } from "./ligacao.js";
import { Mapa, descrever } from "./mapa.js";

const $ = (id) => document.getElementById(id);
let escolhido = null, dados = null;

function mostrarLugar(lugar) {
	escolhido = lugar?.n ?? null;
	if (!lugar) return;
	$("nome").textContent = lugar.nome;
	$("saidas").replaceChildren(...descrever(lugar, dados).map((t) => el("li", {}, t)));
}

const mapa = new Mapa($("mapa"), { interativo: true, escolher: mostrarLugar });

$("mais").onclick = () => mapa.aproximar(1.25);
$("menos").onclick = () => mapa.aproximar(0.8);
$("tudo").onclick = () => mapa.verTudo();
$("aqui").onclick = () => mapa.centralizar();

ouvir({
	mapa(m) {
		dados = m;
		mapa.mostrar(m);
		mostrarLugar(m.lugares.find((l) => l.n === (escolhido ?? m.atual)) ?? m.lugares.find((l) => l.n === m.atual));
		if (escolhido === m.atual) escolhido = null; // continua seguindo
		$("lista").replaceChildren(...m.lugares.map((l) => el("li", {},
			el("button", { onclick: () => mostrarLugar(l), "aria-current": l.n === m.atual && "location" },
				l.nome + (l.talvez ? " (talvez)" : "")))));
	},
	aparencia: (a) => (document.documentElement.dataset.tema = a.tema),
});
