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
	fs.mkdirSync(folder, { recursive: true });
	fs.writeFileSync(path.join(folder, "c.json"), JSON.stringify({ modo: "democracia", rodada: 120 }));

	const game = spawn(program, ["--hud", "--porta", "0", "--pasta", folder, "--semente", "5",
		"--config", path.join(folder, "c.json")]);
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
		for (const theme of ["noite", "pergaminho", "contraste"]) {
			await dress((l) => (l.tema = theme));
			for (const [page, name] of [[wide, "horizontal"], [tall, "vertical"]]) {
				await until(`${name}: tema ${theme}`, () => page.evaluate((t) => document.documentElement.dataset.tema === t, theme));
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
		const corner = async (page) => {
			const png = await page.screenshot({ omitBackground: true, clip: { x: 2, y: 2, width: 6, height: 6 } });
			return page.evaluate(async (data) => {
				const c = new OffscreenCanvas(6, 6).getContext("2d");
				const bytes = Uint8Array.from(atob(data), (x) => x.charCodeAt(0));
				c.drawImage(await createImageBitmap(new Blob([bytes], { type: "image/png" })), 0, 0);
				return c.getImageData(2, 2, 1, 1).data[3];
			}, png.toString("base64"));
		};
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

		// ---- mapa ----
		const map = await open("/mapa", 1000, 700);
		await until("o mapa tem lugares", async () => (await map.locator(".lugar").count()) >= 5);
		await map.locator(".lugar", { hasText: "Dentro da casa" }).focus();
		await map.keyboard.press("Enter");
		check((await text(map, "#nome")) === "Dentro da casa", "o teclado escolhe um lugar");
		check(/xazzu: Sala dos Detritos/.test(await text(map, "#saidas")), "as saídas usadas aparecem");
		const box = () => map.locator("svg.mapa").getAttribute("viewBox");
		const before = await box();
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
		check(errors.length === 0, "erros nas páginas:\n" + errors.join("\n"));
		say("@sair");
		await until("o programa sai com as páginas abertas", () => !running);
		await until("o painel avisa que perdeu o jogo", async () => /Sem conexão/.test(await text(panel, "#problema")));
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
