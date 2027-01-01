// As páginas em um navegador de verdade. Uso: node navegador.js <advent-chatsim> <pasta> [capturas]
// Sai com 77 se não houver Playwright.
"use strict";
const { spawn } = require("child_process");
const fs = require("fs");
const path = require("path");

let chromium;
try {
	({ chromium } = require("playwright"));
} catch {
	console.log("sem Playwright");
	process.exit(77);
}

const [program, folder, shots] = process.argv.slice(2);
const HOSTILE = "<svg/onload=alert`1`>";
let failures = 0;

function check(ok, what) {
	if (ok) return;
	console.log("falhou: " + what);
	++failures;
}

const sleep = (ms) => new Promise((r) => setTimeout(r, ms));

async function until(what, f, limit = 6000) {
	for (const end = Date.now() + limit; Date.now() < end; await sleep(50)) if (await f()) return true;
	check(false, what);
	return false;
}

async function main() {
	fs.rmSync(folder, { recursive: true, force: true });
	const mine = path.join(folder, "minhas");
	fs.mkdirSync(path.join(mine, "locais"), { recursive: true });
	fs.writeFileSync(path.join(folder, "c.json"), JSON.stringify({ modo: "democracia", rodada: 120 }));

	const game = spawn(program, ["--hud", "--porta", "0", "--pasta", folder, "--semente", "5",
		"--config", path.join(folder, "c.json"), "--imagens", mine, "--temas", mine]);
	let printed = "";
	game.stdout.on("data", (d) => (printed += d));
	game.stderr.on("data", (d) => (printed += d));
	let running = true;
	game.on("exit", () => (running = false));
	const browser = await chromium.launch().catch((e) => {
		console.log("sem navegador: " + e.message.split("\n")[0]);
		game.kill();
		process.exit(77);
	});

	try {
		await until("o programa mostra os endereços", () => /painel#\w{32}/.test(printed));
		const [, site, key] = /(http:\/\/localhost:\d+)\/painel#(\w+)/.exec(printed);
		const say = (line) => game.stdin.write(line + "\n");
		const errors = [];
		const open = async (address, width, height, options = {}) => {
			const page = await browser.newPage({ viewport: { width, height }, ...options });
			page.on("console", (m) => m.type() === "error" && errors.push(address + ": " + m.text()));
			page.on("pageerror", (e) => errors.push(address + ": " + e));
			page.on("request", (r) => r.url().startsWith(site) || r.url() === "about:blank" ||
				errors.push("pedido para fora: " + r.url()));
			page.on("dialog", (d) => (errors.push(address + ": o chat executou algo"), d.dismiss()));
			await page.goto(site + address);
			return page;
		};
		const text = (page, where) => page.locator(where).innerText();
		const shot = async (page, name) =>
			shots && page.screenshot({ path: path.join(shots, name + ".png"), omitBackground: true });

		for (const s of ["não", "casa", "pegar lâmpada", "pegar chaves", "pegar garrafa", "xazzu", "acender lâmpada",
			"leste", "pegar gaiola", "oeste", "oeste", "oeste", "pegar passarinho"])
			say("!forcar " + s);

		// ---- HUD ----
		const wide = await open("/hud", 1280, 720), tall = await open("/hud?formato=vertical", 540, 960);
		await until("o lugar aparece", async () => (await text(wide, "#lugar")) === "Câmara do Passarinho");
		check(/Passarinho na gaiola/.test(await text(wide, "#itens")), "o inventário mostra o passarinho");
		check(/Lâmpada acesa/.test(await text(wide, "#situacao")), "a lâmpada aparece acesa");

		say(`${HOSTILE}: oeste`);
		say("bia: oeste");
		say("caio: leste");
		await until("os votos aparecem", async () => /oeste\s*2/.test(await text(wide, "#opcoes")));
		check((await text(wide, "#opcoes")).includes(HOSTILE), "o nome hostil aparece como texto");
		check((await wide.locator("#opcoes :is(img, svg)").count()) === 0, "o nome hostil não vira imagem");
		const first = await text(wide, "#tempo");
		await until("o tempo corre sozinho", async () => (await text(wide, "#tempo")) !== first);

		const look = JSON.parse(JSON.stringify(await wide.evaluate(() => new Promise((done) => {
			const s = new EventSource("/eventos");
			s.addEventListener("aparencia", (e) => { s.close(); done(JSON.parse(e.data).dados); });
		}))));
		const dress = (change) => {
			change(look);
			return fetch(site.replace("localhost", "127.0.0.1") + "/painel/aparencia",
				{ method: "POST", headers: { "X-Chave": key }, body: JSON.stringify(look) });
		};

		// Os quadros ficam na tela, e o que está dentro cabe neles, em qualquer tema
		say("eva: !nota cuidado com o passarinho, ele tem medo da vara");
		say("fred: !marcar perigo");
		say("gabi: !nome Viveiro");
		await until("as notas do lugar aparecem", async () => /medo da vara — eva/.test(await text(wide, "#notas")));
		await until("e o nome dado pelo chat", async () => (await text(wide, "#lugar")) === "Câmara do Passarinho “Viveiro”");
		for (const theme of ["noite", "pergaminho", "contraste", "contraste-claro", "terminal", "gelo"]) {
			await dress((l) => (l.tema = theme));
			for (const [page, name] of [[wide, "horizontal"], [tall, "vertical"]]) {
				await until(`${name}: tema ${theme}`, () => page.evaluate((t) =>
					[...document.querySelectorAll("link[data-tema]")].map((l) => l.dataset.tema).join() === t, theme));
				await sleep(750); // a troca de imagem termina
				const bad = await page.evaluate(() => {
					const out = [];
					for (const q of document.querySelectorAll(".quadro")) {
						const r = q.getBoundingClientRect();
						if (r.left < -1 || r.top < -1 || r.right > innerWidth + 1 || r.bottom > innerHeight + 1)
							out.push(q.id + " sai da tela");
						if (q.id !== "q-cena" && (q.scrollHeight > q.clientHeight + 2 || q.scrollWidth > q.clientWidth + 2))
							out.push(`${q.id} não cabe: ${q.scrollWidth}x${q.scrollHeight} em ${q.clientWidth}x${q.clientHeight}`);
					}
					return out;
				});
				check(!bad.length, `${name}, ${theme}: ${bad.join("; ")}`);
				await shot(page, `${name}-${theme}`);
			}
		}

		// Sem a cena, o canto da tela é transparente: é o que o OBS captura
		const pixel = async (page) => {
			const png = await page.screenshot({ omitBackground: true, clip: { x: 2, y: 2, width: 6, height: 6 } });
			return page.evaluate(async (data) => {
				const c = new OffscreenCanvas(6, 6).getContext("2d");
				const bytes = Uint8Array.from(atob(data), (x) => x.charCodeAt(0));
				c.drawImage(await createImageBitmap(new Blob([bytes], { type: "image/png" })), 0, 0);
				return [...c.getImageData(2, 2, 1, 1).data];
			}, png.toString("base64"));
		};
		const corner = async (page) => (await pixel(page))[3];
		check((await corner(wide)) === 255, "com a cena, o fundo é cheio");
		await dress((l) => {
			l.tema = "noite";
			l.horizontal.cena.ver = false;
			l.horizontal.mapa = { x: 50, y: 10, l: 40, a: 30, ver: true };
			l.movimento = false;
			l.letra = 130;
		});
		await until("o quadro muda de lugar sem recarregar", () =>
			wide.evaluate(() => document.getElementById("q-mapa").getBoundingClientRect().left === innerWidth / 2));
		check((await corner(wide)) === 0, "sem a cena, o fundo é transparente");
		check(await wide.evaluate(() => document.documentElement.dataset.movimento === "nao"), "o movimento se desliga");
		await shot(wide, "transparente");

		// Quem pediu menos movimento ao sistema também é atendido
		await dress((l) => { l.movimento = true; l.letra = 100; l.horizontal.cena.ver = true; });
		const calm = await open("/hud", 640, 360, { reducedMotion: "reduce" });
		await until("movimento reduzido do sistema", () => calm.evaluate(() => document.documentElement.dataset.movimento === "nao"));

		// ---- trocar arquivos com tudo aberto ----
		await wide.evaluate(() => (window.mesma = true));
		const square = (color) => `<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 16 9"><path fill="${color}" d="M0 0h16v9H0z"/></svg>`;
		const place = await wide.evaluate(() => /locais\/([a-z-]+)/.exec(document.querySelector('[data-camada="fundo"]').src)[1]);
		fs.writeFileSync(path.join(mine, "locais", place + ".svg"), square("#00ff00"));
		await until("a imagem nova aparece sem reiniciar", async () => (await pixel(wide)).join() === "0,255,0,255");
		fs.writeFileSync(path.join(mine, "manifest.json"), JSON.stringify({ camadas: [
			{ camada: "fundo", arquivo: "locais/{lugar}" },
			{ camada: "estado", arquivo: "camadas/poeira", quando: { lampada: ["acesa"] } },
			{ camada: "objetos", arquivo: "objetos/chaves", x: 20, y: 30, l: 10, quando: { maos: ["chaves"] } },
		] }));
		await until("as camadas seguem o manifesto novo", () => wide.evaluate(() =>
			[...document.querySelectorAll(".pilha:last-child img")].map((i) => i.dataset.camada).join() === "fundo,estado,objetos"));
		fs.writeFileSync(path.join(mine, "azul.css"), "/* Azulão */ :root { --destaque: rgb(0, 0, 255); }");
		await sleep(1300);
		check((await dress((l) => (l.tema = "azul"))).status === 204, "o tema novo é aceito");
		const accent = () => wide.evaluate(() => getComputedStyle(document.getElementById("votos-titulo")).color);
		await until("o tema novo vale", async () => (await accent()) === "rgb(0, 0, 255)");
		fs.writeFileSync(path.join(mine, "azul.css"), "/* Azulão */ :root { --destaque: rgb(9, 9, 9); }");
		await until("mudar o tema aparece sem reiniciar", async () => (await accent()) === "rgb(9, 9, 9)");
		check(await wide.evaluate(() => window.mesma), "nada disso recarrega a página");
		await dress((l) => (l.tema = "noite"));

		// ---- som ----
		const heard = [];
		wide.on("response", (r) => r.url().includes("/sons/") && heard.push(`${r.status()} ${new URL(r.url()).pathname}`));
		await wide.mouse.click(5, 5);
		say("!forcar largar chaves");
		await until("o som do passo é pedido", async () => heard.includes("200 /sons/largar"));
		await until("com legenda", async () => /Algo é largado/.test(await text(wide, "#legendas")));
		for (const page of [wide, tall]) { // muitas de uma vez: nenhuma sai cortada
			await until("as legendas cabem", async () => /Algo é/.test(await text(page, "#legendas")));
			check(await page.evaluate(() => { const l = document.getElementById("legendas"); return l.scrollWidth <= l.clientWidth; }), "uma legenda cortada");
		}
		for (const s of ["pegar chaves", "largar chaves", "apagar lâmpada", "acender lâmpada", "pegar chaves"]) {
			say("!forcar " + s);
			await sleep(150);
			check(await tall.evaluate(() => { const l = document.getElementById("legendas"); return l.scrollWidth <= l.clientWidth; }), "legenda cortada depois de " + s);
		}
		const sounds = fs.readdirSync(path.join(__dirname, "../../web/sons")).filter((f) => !f.endsWith(".json"));
		const silent = await wide.evaluate(async (names) => {
			const audio = new OfflineAudioContext(1, 1, 16000), bad = [];
			for (const name of names) {
				const read = await audio.decodeAudioData(await (await fetch("/sons/" + name.split(".")[0])).arrayBuffer()).catch(() => null);
				const top = read?.getChannelData(0).reduce((a, v) => Math.max(a, Math.abs(v)), 0) ?? 0;
				if (top < 0.05 || top > 0.99) bad.push(`${name}: ${top}`);
			}
			return bad;
		}, sounds);
		check(sounds.length > 20 && !silent.length, "o navegador entende todos os sons: " + silent.join("; "));

		// ---- só texto ----
		const plain = await open("/texto", 800, 900);
		await until("o texto do jogo chega ao registro", async () => /pegar chaves/.test(await text(plain, "#registro")));
		check((await plain.locator("#registro").getAttribute("role")) === "log", "o registro é anunciado");
		check(/Nas mãos: .*Lâmpada acesa/.test(await text(plain, "#situacao")), "a situação em texto");
		check(/medo da vara/.test(await text(plain, "#aqui")), "as notas em texto");
		check((await plain.locator("#registro article").count()) === 1, "abrir não repete o passado");
		say("!forcar olhar");
		await until("cada ação é um item a mais", async () => (await plain.locator("#registro article").count()) >= 2);
		check((await plain.locator("img, svg").count()) === 0, "nada depende de imagem");
		await shot(plain, "texto");

		say("bia: oeste"); // as ações forçadas fecharam a rodada de antes
		say("caio: leste");

		// ---- mapa ----
		const map = await open("/mapa", 1000, 700);
		await until("o mapa tem lugares", async () => (await map.locator(".lugar").count()) >= 5);
		await map.locator(".lugar", { hasText: "Dentro da casa" }).focus();
		await map.keyboard.press("Enter");
		check(/^\d+\. Dentro da casa$/.test(await text(map, "#nome")), "o teclado escolhe um lugar");
		check(/xazzu: Sala dos Detritos/.test(await text(map, "#ficha")), "as saídas usadas aparecem");
		const box = () => map.locator("svg.mapa").getAttribute("viewBox");
		const before = await box();
		check(/Você está dentro de uma/.test(await text(map, "#ficha")), "a descrição já lida pode ser relida");
		await map.keyboard.press("ArrowRight");
		check((await box()) !== before, "as setas movem o mapa");
		await map.click("#tudo");
		await shot(map, "mapa");

		// ---- painel ----
		const lost = await open("/painel", 800, 600);
		await until("sem a chave, o painel explica", async () => /Falta a chave/.test(await text(lost, "#problema")));
		check(!(await lost.locator("#painel").isVisible()), "sem a chave, nada do painel aparece");
		const panel = await open("/painel#" + key, 1280, 900);
		await until("o painel abre", () => panel.locator("#painel").isVisible());
		check(!panel.url().includes(key), "a chave sai da barra de endereço");
		check((await panel.locator("#votos :is(img, svg)").count()) === 0, "o painel também não monta HTML do chat");
		await panel.fill("#acao", "norte");
		await panel.keyboard.press("Enter");
		await until("o voto do painel conta", async () => /norte\s*1/.test(await text(wide, "#opcoes")));
		await panel.click("#pausa");
		await until("a pausa chega ao HUD", async () => (await text(wide, "#votos-titulo")) === "Em pausa");
		await until("o botão muda", async () => (await text(panel, "#pausa")) === "Continuar");
		await panel.click("#pausa");
		await until("continua", async () => (await text(wide, "#votos-titulo")) === "Votação");
		await panel.click('[aria-label="Vetar oeste"]');
		await until("o veto chega", async () => !/oeste/.test(await text(wide, "#opcoes")));
		await panel.click("text=Apurar agora");
		await until("a rodada se fecha", async () => (await wide.locator("#opcoes li").count()) === 0);
		await panel.fill('[data-ordem="!proibir"] input', "comida");
		await panel.click("text=Proibir >> nth=-1");
		await until("a palavra proibida aparece", async () => /comida/.test(await text(panel, "#proibidas")));

		// O editor do mapa, só com o teclado
		await panel.locator("#cartografia summary").focus();
		await panel.keyboard.press("Enter");
		await until("o editor começa onde se está", async () =>
			(await panel.locator("#lugar-mapa").evaluate((s) => s.selectedOptions[0]?.textContent ?? "")).endsWith(". " + (await text(wide, "#lugar"))));
		await panel.locator("#f-nota input").focus();
		await panel.keyboard.type("escrita pelo painel");
		await panel.keyboard.press("Enter");
		await until("a nota do painel chega ao HUD", async () => /escrita pelo painel/.test(await text(wide, "#notas")));
		await until("o painel responde", async () => /^Nota \d+ em/.test(await text(panel, "#resposta-mapa")));
		await panel.getByLabel(/tesouro/).focus();
		await panel.keyboard.press("Space");
		await until("a marca do painel chega ao HUD", async () => /tesouro/.test(await text(wide, "#notas")));
		check(await panel.evaluate(() => document.activeElement.dataset.chave === "tesouro"), "o foco fica onde estava");
		await panel.getByLabel(/Apagar a nota: escrita/).focus();
		await panel.keyboard.press("Enter");
		await until("a nota se apaga", async () => !/escrita pelo painel/.test(await text(wide, "#notas")));
		await panel.selectOption("#lugar-mapa", { label: await panel.locator("#lugar-mapa option", { hasText: "Dentro da casa" }).textContent() });
		const spot = () => panel.locator("#mapa .lugar.escolhido").getAttribute("transform");
		const old = await spot();
		await panel.locator('[data-passo="-1 0"]').focus();
		await panel.keyboard.press("Enter");
		await until("o lugar anda no desenho", async () => (await spot()) !== old);
		await panel.selectOption("#modo-mapa", "manual");
		await until("no modo manual, some o que ninguém desenhou", async () => (await map.locator(".lugar").count()) <= 2);
		await panel.selectOption("#modo-mapa", "automatico");
		await until("e volta tudo no automático", async () => (await map.locator(".lugar").count()) >= 5);
		check(!/Lâmpada: \d/.test(await text(wide, "#situacao")), "os auxílios começam desligados");
		await panel.getByLabel(/Turnos da lâmpada/).check();
		await until("o auxílio ligado aparece", async () => /Lâmpada: \d+ turnos/.test(await text(wide, "#situacao")));
		await panel.getByLabel(/Turnos da lâmpada/).uncheck();
		await until("e some ao desligar", async () => !/Lâmpada: \d/.test(await text(wide, "#situacao")));
		await shot(panel, "painel-mapa");
		await panel.click("#cartografia summary");

		// ---- a memória ----
		const diary = await open("/diario", 1200, 900);
		await until("o diário abre na expedição de agora", async () => /Expedição nº 1/.test(await text(diary, "#titulo")));
		check(/xazzu/.test(await text(diary, "#passos")) && /forçada pelo streamer/.test(await text(diary, "#passos")), "o diário conta cada ação");
		await until("depois de mostrar as novas, o quadro fica vazio", async () => !(await wide.locator("#conquistas li").count()), 9000);
		for (const a of ["apagar lâmpada", "olhar"]) say("!forcar " + a);
		for (const who of ["ana", "bia", "caio"]) say(`${who}: acender lâmpada`);
		say("!apurar");
		await until("a conquista aparece no HUD", async () => /Faça-se a luz/.test(await wide.locator("#conquistas").textContent()));
		await sleep(shots ? 900 : 0);
		await shot(wide, "hud-conquista");
		await shot(tall, "hud-conquista-vertical");
		await until("e no diário, sem recarregar", async () => /Conquista: Faça-se a luz/.test(await text(diary, "#passos")));
		await panel.getByLabel("Inscrições de expedições passadas").check();
		await panel.getByLabel(/Dicas do jogo/).check();
		await sleep(300);
		check(await panel.getByLabel(/Dicas do jogo/).isChecked(), "as dicas ficam ligadas, com o que o servidor responde");
		say("!forcar apagar lâmpada");
		for (let i = 0; i < 60 && !/Ressurreição|Sim ou não/i.test(await text(wide, "#votos-titulo")); ++i) {
			say("!forcar " + (i % 2 ? "leste" : "oeste"));
			await sleep(60);
		}
		await sleep(1100); // intervalo_por_pessoa: ana acabou de votar
		say(`ana: !epitafio ${HOSTILE} eu avisei`);
		await panel.click("text=/Inscrições \\(/");
		await until("a inscrição espera no painel", async () => (await text(panel, "#inscricoes")).includes(HOSTILE));
		check(!(await text(diary, "body")).includes("eu avisei") && !(await text(plain, "body")).includes("eu avisei"), "e em mais lugar nenhum");
		await panel.getByLabel(/^Aprovar 1\.1/).click();
		await until("a inscrição é aprovada", async () => /aprovada/.test(await text(panel, "#inscricoes")));
		await shot(panel, "painel-memoria");
		await shot(diary, "diario");
		await diary.selectOption("#filtro", "marcos");
		check(!/apagar lâmpada/.test(await text(diary, "#passos")), "o filtro esconde as ações em que nada mudou");
		await diary.click("#ir-conquistas");
		await until("as conquistas abrem", async () => /Faça-se a luz/.test(await text(diary, "#obtidas")));
		check(!/Pôr do sol|Passarinho valente/.test(await text(diary, "#s-conquistas")), "as secretas não têm nome");
		await until("o foco vai para o que abriu", () => diary.evaluate(() => document.activeElement.id === "t-conquistas"));
		await shot(diary, "diario-conquistas");
		await diary.setViewportSize({ width: 390, height: 800 });
		check(await diary.evaluate(() => document.documentElement.scrollWidth <= innerWidth), "o diário cabe no celular");
		await shot(diary, "diario-celular");
		say("!forcar sim");

		// Todo controle tem nome, para quem não vê a tela
		for (const [page, name] of [[panel, "painel"], [map, "mapa"], [plain, "texto"], [diary, "diario"]]) {
			const nameless = await page.evaluate(() => [...document.querySelectorAll("button, input, select, a, iframe, [tabindex]")]
				.filter((e) => !(e.getAttribute("aria-label") || e.getAttribute("title") || e.textContent.trim() || e.labels?.length))
				.map((e) => e.outerHTML.slice(0, 120)));
			check(!nameless.length, `${name}: sem nome: ${nameless.join("; ")}`);
		}

		await panel.click("#aparencia summary");
		await until("a prévia abre", () => panel.frameLocator("iframe").locator("#lugar").isVisible());
		const left = () => wide.evaluate(() => Math.round((1000 * document.getElementById("q-texto").getBoundingClientRect().left) / innerWidth) / 10);
		await panel.locator('[data-nome="texto"]').focus();
		const at = await left();
		await panel.keyboard.press("ArrowRight");
		await until("a seta move o quadro", async () => (await left()) === at + 1);
		const mold = await panel.locator('[data-nome="texto"]').boundingBox();
		await panel.mouse.move(mold.x + 60, mold.y + 60);
		await panel.mouse.down();
		await panel.mouse.move(mold.x + 160, mold.y + 40, { steps: 4 });
		await panel.mouse.up();
		await until("arrastar move o quadro", async () => (await left()) > at + 5);
		await panel.locator('[data-nome="ver-mapa"]').uncheck();
		await until("o quadro some", async () => !(await wide.locator("#q-mapa").isVisible()));
		await shot(panel, "painel");

		// ---- outra expedição, e o fim ----
		await panel.click("#reiniciar");
		await until("o painel pede o segundo clique", async () => /Clique de novo/.test(await text(panel, "#reiniciar")));
		check(/Expedição 1/.test(await text(wide, "#situacao")), "um clique não abandona a partida");
		await panel.click("#reiniciar");
		await until("outra expedição começa", async () => /Expedição 2/.test(await text(wide, "#situacao")));
		await until("o mapa recomeça vazio", async () => (await map.locator(".lugar").count()) <= 1);
		await diary.evaluate(() => (location.hash = "#1"));
		await until("o diário da anterior continua lá", async () => /Expedição nº 1/.test(await text(diary, "#titulo")) &&
			/Conquista: Faça-se a luz/.test(await text(diary, "#passos")));
		await panel.getByLabel("Outra campanha").fill("Noite dois");
		await panel.keyboard.press("Enter");
		await until("a campanha muda em tudo", async () => /Noite dois/.test(await text(diary, "#campanha")) &&
			/Noite dois · Expedição 1/.test(await text(wide, "#situacao")));
		await panel.selectOption("#campanhas", "Principal");
		await until("e volta", async () => /Expedição 2/.test(await text(wide, "#situacao")));
		check(errors.length === 0, "erros nas páginas:\n" + errors.join("\n"));
		say("@sair");
		await until("o programa sai com as páginas abertas", () => !running);
		await until("o painel avisa que perdeu o jogo", async () => /Sem conexão/.test(await text(panel, "#problema")));
	} catch (e) {
		check(false, String(e));
	} finally {
		await browser.close();
		if (running) game.kill();
	}
	if (failures) console.log(printed.slice(-1500));
	process.exit(failures ? 1 : 0);
}

main().catch((e) => {
	console.log(e);
	process.exit(1);
});
