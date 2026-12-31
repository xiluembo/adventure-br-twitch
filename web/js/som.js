// Toca os sons que o servidor escolheu. Só o HUD usa: o OBS capta o som da fonte de navegador.
const FUNDOS = ["ambiente", "musica"];
const TROCA = 1.5; // segundos para um fundo dar lugar a outro

export class Som {
	constructor() {
		this.volumes = { efeitos: 0, ambiente: 0, musica: 0 };
		this.gravacoes = new Map();
		this.tocando = {};
		this.versao = 0;
		this.dados = null;
		// Fora do OBS, o navegador só deixa tocar depois de um clique ou de uma tecla
		for (const gesto of ["pointerdown", "keydown"])
			addEventListener(gesto, () => this.contexto?.resume());
	}

	regular(volumes) {
		this.volumes = volumes;
		if (!Object.values(volumes).some((v) => v > 0) && !this.contexto) return;
		this.contexto ??= new AudioContext();
		this.saidas ??= Object.fromEntries(Object.keys(volumes).map((nome) => {
			const g = this.contexto.createGain();
			g.connect(this.contexto.destination);
			return [nome, g];
		}));
		// O ouvido percebe volume em proporção: 50% soa como a metade
		for (const [nome, v] of Object.entries(volumes))
			this.saidas[nome].gain.setTargetAtTime((v / 100) ** 2, this.contexto.currentTime, 0.1);
		this.acertarFundos();
	}

	/** Um arquivo foi trocado: esquece os que já tinham sido lidos. */
	trocar(versao) {
		if (versao === this.versao) return;
		this.versao = versao;
		this.gravacoes.clear();
		for (const f of FUNDOS) this.parar(f);
		this.acertarFundos();
	}

	/** novos: os efeitos acabaram de acontecer; se não, já tocaram. */
	mostrar(dados, novos) {
		this.dados = dados;
		this.acertarFundos();
		if (novos && this.contexto && this.volumes.efeitos > 0)
			dados.efeitos.filter((e) => e.som).forEach((e, i) => this.efeito(e.som, i * 0.35));
	}

	ler(nome) {
		if (!this.gravacoes.has(nome))
			this.gravacoes.set(nome, fetch(`/sons/${nome}?v=${this.versao}`)
				.then((r) => (r.ok ? r.arrayBuffer() : Promise.reject(new Error(r.status))))
				.then((b) => this.contexto.decodeAudioData(b))
				.catch(() => null)); // um arquivo estragado só não toca
		return this.gravacoes.get(nome);
	}

	async efeito(nome, espera) {
		const gravacao = await this.ler(nome);
		if (!gravacao || this.contexto.state !== "running") return;
		const s = this.contexto.createBufferSource();
		s.buffer = gravacao;
		s.connect(this.saidas.efeitos);
		s.start(this.contexto.currentTime + espera);
	}

	parar(fundo) {
		const t = this.tocando[fundo];
		if (!t) return;
		delete this.tocando[fundo];
		if (!t.fonte) return;
		t.ganho.gain.setTargetAtTime(0, this.contexto.currentTime, TROCA / 4);
		t.fonte.stop(this.contexto.currentTime + TROCA);
	}

	acertarFundos() {
		if (!this.contexto || !this.dados) return;
		for (const fundo of FUNDOS) {
			const nome = this.volumes[fundo] > 0 ? this.dados[fundo]?.som : "";
			if (nome === (this.tocando[fundo]?.nome ?? "")) continue;
			this.parar(fundo);
			if (nome) this.comecar(fundo, nome);
		}
	}

	async comecar(fundo, nome) {
		const vez = (this.tocando[fundo] = { nome });
		const gravacao = await this.ler(nome);
		if (this.tocando[fundo] !== vez || !gravacao) return; // já mudou enquanto lia
		vez.ganho = this.contexto.createGain();
		vez.ganho.gain.value = 0;
		vez.ganho.gain.setTargetAtTime(1, this.contexto.currentTime, TROCA / 3);
		vez.ganho.connect(this.saidas[fundo]);
		vez.fonte = this.contexto.createBufferSource();
		vez.fonte.buffer = gravacao;
		vez.fonte.loop = true;
		vez.fonte.connect(vez.ganho);
		vez.fonte.start();
	}
}
