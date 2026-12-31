#!/usr/bin/env python3
"""Desenha as imagens provisórias de web/imagens, uma por linha de host/src/names.cpp, e as
camadas que ficam por cima delas.

    python3 tools/placeholders.py            cria as que faltam
    python3 tools/placeholders.py --refazer  refaz todas, por cima do que houver

O desenho sai do identificador: rodar de novo dá o mesmo arquivo. Só mostra o que o texto do
lugar conta.
"""
import math
import pathlib
import random
import re
import sys
import zlib

ROOT = pathlib.Path(__file__).resolve().parent.parent
OUT = ROOT / "web" / "imagens"
W, H = 1600, 900


def rgb(h, s, l):
    """HSL em graus e porcentagens para #rrggbb"""
    s, l = s / 100, l / 100
    a = s * min(l, 1 - l)

    def f(n):
        k = (n + h / 30) % 12
        return round(255 * (l - a * max(-1, min(k - 3, 9 - k, 1))))
    return f"#{f(0):02x}{f(8):02x}{f(4):02x}"


def path(points, fill, extra=""):
    d = "M" + "L".join(f"{x:.0f} {y:.0f}" for x, y in points) + "Z"
    return f'<path d="{d}" fill="{fill}"{extra}/>'


def rough(r, points, step, jitter):
    """Uma linha quebrada com irregularidades entre os pontos"""
    out = []
    for (x0, y0), (x1, y1) in zip(points, points[1:]):
        n = max(1, int(math.hypot(x1 - x0, y1 - y0) / step))
        for i in range(n):
            t = i / n
            k = jitter if i else 0
            out.append((x0 + (x1 - x0) * t + r.uniform(-k, k),
                        y0 + (y1 - y0) * t + r.uniform(-k, k)))
    out.append(points[-1])
    return out


def ellipse(x, y, a, b, fill, extra=""):
    return f'<ellipse cx="{x:.0f}" cy="{y:.0f}" rx="{a:.0f}" ry="{b:.0f}" fill="{fill}"{extra}/>'


def rect(x, y, w, h, fill, extra=""):
    return f'<rect x="{x:.0f}" y="{y:.0f}" width="{w:.0f}" height="{h:.0f}" fill="{fill}"{extra}/>'


class Art:
    def __init__(self, name, hue, sat=22):
        self.r = random.Random(zlib.crc32(name.encode()))
        self.h, self.s = hue + self.r.uniform(-7, 7), sat
        self.defs, self.out = [], []

    def tone(self, l, dh=0, ds=0):
        return rgb((self.h + dh) % 360, max(0, min(100, self.s + ds)), l)

    def add(self, *parts):
        self.out += parts

    def glow(self, x, y, size, color, strength=.8):
        i = f"g{len(self.defs)}"
        self.defs.append(
            f'<radialGradient id="{i}"><stop offset="0" stop-color="{color}" '
            f'stop-opacity="{strength}"/><stop offset="1" stop-color="{color}" '
            'stop-opacity="0"/></radialGradient>')
        self.add(ellipse(x, y, size, size, f"url(#{i})"))

    def text(self):
        return (f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {W} {H}">\n<defs>'
                + "".join(self.defs) + "</defs>\n" + "\n".join(self.out) + "\n</svg>\n")

    # ---- partes ----

    def cave(self, x=800, y=470, w=520, h=300, depth=4, light=30):
        """Molduras de rocha, da mais escura e próxima à do fundo"""
        self.add(rect(0, 0, W, H, self.tone(light)))
        self.glow(x, y, max(w, h) * 1.25, self.tone(light + 26, 12, 14), .75)
        for i in range(depth):
            k = 1 + (depth - 1 - i) * -0.0 + i * .42
            ring = []
            n = 26
            for j in range(n):
                a = 2 * math.pi * j / n
                q = self.r.uniform(.88, 1.13)
                ring.append((x + math.cos(a) * w * k * q, y + math.sin(a) * h * k * q))
            d = "M0 0H%dV%dH0Z" % (W, H) + "M" + "L".join(
                f"{px:.0f} {py:.0f}" for px, py in ring) + "Z"
            self.add(f'<path fill-rule="evenodd" d="{d}" '
                     f'fill="{self.tone(max(4, light * .62 - i * 4.6))}"/>')

    def floor(self, y, l=13):
        pts = rough(self.r, [(0, y), (W, y + self.r.uniform(-30, 30))], 90, 14)
        self.add(path(pts + [(W, H), (0, H)], self.tone(l)))

    def spikes(self, n, long=170, top=True, l=9):
        for _ in range(n):
            x, a, b = self.r.uniform(0, W), self.r.uniform(18, 55), self.r.uniform(60, long)
            y = 0 if top else H
            s = 1 if top else -1
            self.add(path([(x - a, y), (x + a, y), (x + a * .2, y + s * b)], self.tone(l)))

    def rocks(self, n, y0=640, y1=880, size=90, l=17):
        for _ in range(n):
            x, y = self.r.uniform(40, W - 40), self.r.uniform(y0, y1)
            a = self.r.uniform(size * .4, size)
            pts = [(x + math.cos(t) * a * self.r.uniform(.75, 1.1),
                    y + math.sin(t) * a * .62 * self.r.uniform(.75, 1.1))
                   for t in [k * math.pi / 4 for k in range(8)]]
            self.add(path(pts, self.tone(self.r.uniform(l - 4, l + 5))))

    def pit(self, x, y, a, l=3):
        self.add(ellipse(x, y, a * 1.12, a * .36, self.tone(21)), ellipse(x, y, a, a * .28, self.tone(l)))

    def mist(self, y=640, n=6, color="#ffffff"):
        for i in range(n):
            self.add(ellipse(self.r.uniform(0, W), y + self.r.uniform(-60, 120),
                             self.r.uniform(260, 520), self.r.uniform(26, 60), color,
                             ' opacity=".09"'))

    def stream(self, y=640, l=42):
        c = rgb(205, 45, l)
        x = 760 + self.r.uniform(-60, 60)
        self.add(path([(x, y), (x + 34, y), (x + 190, H), (x - 170, H)], c),
                 path([(x + 12, y + 20), (x + 22, y + 20), (x + 70, H), (x + 20, H)],
                      rgb(200, 50, l + 22)))

    def tunnel(self, x, y, a, b, l=4):
        self.add(ellipse(x, y, a, b, self.tone(l + 9)), ellipse(x + 8, y + 10, a * .84, b * .86, self.tone(l)))

    def trees(self, n, y, l):
        for _ in range(n):
            x, t = self.r.uniform(0, W), self.r.uniform(150, 330)
            b = y + self.r.uniform(0, 60)
            c = rgb(135 + self.r.uniform(-14, 14), 26, l + self.r.uniform(-3, 3))
            self.add(rect(x - 8, b - 40, 16, 60, rgb(28, 25, l * .8)))
            for k in range(3):
                w = t * (.42 - k * .09)
                top = b - 30 - t * (.28 + k * .26)
                self.add(path([(x - w, top + t * .34), (x + w, top + t * .34), (x, top)], c))


def outdoors(a, trees=14, stream=False, road=False, house=0, hill=False, gully=False, grate=False):
    a.defs.append('<linearGradient id="ceu" x2="0" y2="1"><stop stop-color="%s"/>'
                  '<stop offset="1" stop-color="%s"/></linearGradient>' % (rgb(222, 38, 24), rgb(28, 62, 66)))
    a.add(rect(0, 0, W, H, "url(#ceu)"))
    a.glow(1180, 420, 420, rgb(42, 90, 82), .8)
    a.add(path(rough(a.r, [(0, 520), (420, 390), (840, 500), (1260, 400), (W, 500)], 120, 16)
               + [(W, H), (0, H)], rgb(200, 18, 34)))
    a.trees(trees, 590, 22)
    ground = 560 if hill else 620
    crest = [(0, ground + 60), (800, ground - (120 if hill else 0)), (W, ground + 50)]
    a.add(path(rough(a.r, crest, 100, 9) + [(W, H), (0, H)], rgb(100, 24, 24)))
    if road:
        a.add(path([(770, ground - (110 if hill else -10)), (830, ground - (110 if hill else -10)),
                    (1180, H), (520, H)], rgb(32, 30, 44)))
    if stream:
        a.stream(ground + 20)
    if gully:
        a.add(path([(560, ground + 40), (1040, ground + 40), (1300, H), (300, H)], rgb(28, 22, 20)))
        a.stream(ground + 60)
    if house:
        x, y, k = (980, 560, .42) if house == 1 else (560, 470, 1)
        a.add(rect(x, y, 420 * k, 260 * k, rgb(14, 42, 34)),
              path([(x - 40 * k, y), (x + 460 * k, y), (x + 210 * k, y - 150 * k)], rgb(12, 25, 18)),
              rect(x + 170 * k, y + 110 * k, 80 * k, 150 * k, rgb(28, 30, 12)),
              rect(x + 50 * k, y + 80 * k, 70 * k, 70 * k, rgb(45, 90, 64)),
              rect(x + 300 * k, y + 80 * k, 70 * k, 70 * k, rgb(45, 90, 64)))
    a.trees(5, 790, 12)
    if grate:
        a.add(ellipse(800, 720, 330, 120, rgb(28, 24, 14)), rect(640, 660, 320, 120, rgb(28, 5, 40), ' rx="10"'),
              *[rect(664 + 44 * i, 672, 26, 96, rgb(28, 10, 7)) for i in range(7)])


def room(a, light=30, spikes=9, rocks=5, **k):
    a.cave(light=light, w=a.r.uniform(480, 640), h=a.r.uniform(250, 330), **k)
    a.floor(a.r.uniform(640, 700))
    a.spikes(spikes)
    a.rocks(rocks)


def low(a, light=26, tall=False, cobbles=0):
    a.cave(w=230 if tall else 620, h=390 if tall else 130, y=440 if tall else 560, light=light)
    a.floor(760 if tall else 680)
    a.rocks(5 + cobbles, size=42 if cobbles else 80)


def canyon(a, narrow=1.0, light=27, mist=0):
    a.add(rect(0, 0, W, H, a.tone(light + 14)))
    a.glow(800, 330, 460, a.tone(light + 34, 10, 14))
    for i in range(5):
        g = (90 + i * 120) * narrow
        for s in (-1, 1):
            edge = rough(a.r, [(800 + s * g * .8, 0), (800 + s * g * 1.25, H)], 110, 26)
            side = 0 if s < 0 else W
            a.add(path(edge + [(side, H), (side, 0)], a.tone(max(5, light - 3 - i * 4))))
    if mist:
        a.mist(740, mist)


def maze(a, light=22, walls=3):
    a.add(rect(0, 0, W, H, a.tone(light * .5)))
    for _ in range(walls):
        a.rocks(4, 60, 860, 210, light * .7)
    for _ in range(a.r.randint(5, 8)):
        x, y = a.r.uniform(150, W - 150), a.r.uniform(150, H - 130)
        a.tunnel(x, y, a.r.uniform(80, 170), a.r.uniform(90, 160), 3)
    pts = [(a.r.uniform(0, W), a.r.uniform(80, H - 40)) for _ in range(6)]
    d = f"M0 {a.r.uniform(200, 700):.0f}" + "".join(
        f"S{x:.0f} {y:.0f} {x2:.0f} {y2:.0f}" for (x, y), (x2, y2) in zip(pts[::2], pts[1::2]))
    a.add(f'<path d="{d}" fill="none" stroke="{a.tone(light + 18, 14)}" stroke-width="26" '
          'stroke-linecap="round" opacity=".45"/>')


def blocked(a, light=20):
    room(a, light, 4, 0)
    a.rocks(34, 330, 860, 150, light * .8)


def draw(name):
    """Um desenho por lugar. As cores e formas seguem o texto, nunca o que ele não diz."""
    a = None

    def art(hue, sat=22):
        nonlocal a
        a = Art(name, hue, sat)
        return a

    if name == "escuridao":
        art(230, 20)
        a.add(rect(0, 0, W, H, "#050509"))
        a.glow(800, 450, 620, "#15151f", .9)
    elif name == "fim-da-estrada":
        outdoors(art(100), road=True, house=1, stream=True)
    elif name == "colina":
        outdoors(art(100), hill=True, road=True, trees=22)
    elif name == "casa":
        art(20, 40)
        a.add(rect(0, 0, W, H, rgb(18, 40, 22)))
        for j in range(12):
            for i in range(-1, 13):
                a.add(rect(i * 130 + (j % 2) * 65 + 3, j * 56 + 3, 124, 50,
                           rgb(14 + a.r.uniform(-4, 4), 42, a.r.uniform(24, 31))))
        a.add(path([(0, 660), (W, 660), (W, H), (0, H)], rgb(30, 30, 20)),
              rect(1130, 170, 260, 230, rgb(45, 80, 68)), rect(1252, 170, 14, 230, rgb(28, 30, 14)),
              rect(1130, 278, 260, 14, rgb(28, 30, 14)),
              ellipse(640, 760, 380, 92, rgb(30, 10, 34)), ellipse(640, 752, 330, 70, rgb(200, 55, 44)),
              ellipse(600, 742, 150, 22, rgb(195, 60, 66)))
        a.glow(1260, 285, 520, rgb(45, 90, 72), .4)
    elif name == "vale":
        outdoors(art(100), gully=True, trees=20)
    elif name.startswith("floresta"):
        outdoors(art(100), trees={"floresta": 46, "floresta-do-vale": 38}.get(name, 34),
                 gully=name.endswith("vale"), road=name.endswith("estrada"))
    elif name == "fresta-do-riacho":
        outdoors(art(100), trees=16)
        a.add(path([(0, 700), (W, 680), (W, H), (0, H)], rgb(30, 9, 38)),
              path([(690, 640), (760, 640), (850, 760), (640, 760)], rgb(205, 45, 48)),
              rect(560, 756, 420, 22, rgb(30, 10, 6)))
    elif name == "fora-da-grade":
        outdoors(art(100), trees=18, grate=True)
    elif name == "embaixo-da-grade":
        room(art(32), 28)
        a.glow(800, 60, 460, rgb(48, 80, 84), .9)
        a.add(rect(640, 0, 320, 70, rgb(48, 60, 82)), *[rect(650 + 46 * i, 0, 12, 72, rgb(30, 8, 12)) for i in range(7)])
    elif name in ("passagem-dos-seixos", "sala-dos-detritos"):
        (low if name.startswith("passagem") else room)(art(34), light=26)
        a.rocks(40, 690, 890, 30, 24)
        if name == "sala-dos-detritos":
            for _ in range(14):
                x, y = a.r.uniform(200, 1400), a.r.uniform(640, 840)
                a.add(f'<path d="M{x:.0f} {y:.0f}l{a.r.uniform(80, 240):.0f} {a.r.uniform(-70, 70):.0f}" '
                      f'stroke="{rgb(28, 32, 34)}" stroke-width="{a.r.uniform(8, 20):.0f}" stroke-linecap="round"/>')
    elif name == "camara-do-passarinho":
        art(24, 58)
        room(a, 38, 4, 3)
        for i in range(11):
            x = 140 + i * 132 + a.r.uniform(-30, 30)
            a.add(f'<path d="M{x:.0f} 0C{x + 60:.0f} 260 {x - 60:.0f} 430 {x + a.r.uniform(-40, 40):.0f} 690" '
                  f'fill="none" stroke="{a.tone(a.r.uniform(40, 54))}" stroke-width="{a.r.uniform(22, 50):.0f}" opacity=".6"/>')
    elif name in ("pequeno-poco", "fundo-do-poco", "beira-do-poco-limpo", "beira-do-poco",
                  "buraco-no-chao", "poco-leste", "poco-oeste", "poco-do-riachinho",
                  "nada-para-escalar", "salto-perdido"):
        art({"poco-leste": 45, "beira-do-poco": 26}.get(name, 210), 18)
        if name in ("pequeno-poco", "beira-do-poco-limpo", "beira-do-poco", "buraco-no-chao"):
            room(a, 28, 7, 4)
            a.pit(800, 760, {"pequeno-poco": 240, "beira-do-poco": 430, "buraco-no-chao": 170}.get(name, 280))
            if name == "pequeno-poco":
                a.mist(700, 5)
            if name == "beira-do-poco":
                a.add(path(rough(a.r, [(1050, 0), (1080, 760)], 80, 14)
                           + rough(a.r, [(1210, 760), (1190, 0)], 80, 14), rgb(24, 70, 48)))
        else:  # de dentro, com a boca lá no alto
            a.add(rect(0, 0, W, H, a.tone(12)))
            for i in range(5):
                a.add(ellipse(800, 150 + i * 60, 900 - i * 150, 800 - i * 165, a.tone(9 + i * 4)))
            a.add(ellipse(800, 160, 250, 74, a.tone(46, 10, 10)))
            a.floor(730, 15)
            if name == "poco-leste":
                a.add(ellipse(1080, 810, 190, 36, "#0b0a06"), ellipse(1050, 804, 80, 9, rgb(45, 40, 34)))
            if name == "poco-oeste":
                a.tunnel(1160, 250, 110, 84)
            if name == "poco-do-riachinho":
                a.add(f'<path d="M0 800Q400 740 800 805T{W} 780" fill="none" stroke="{rgb(203, 55, 50)}" stroke-width="34"/>')
            if name in ("fundo-do-poco", "salto-perdido"):
                a.rocks(14 if name == "fundo-do-poco" else 6, 720, 880, 70, 20)
    elif name in ("salao-das-nevoas", "nevoas-ponta-oeste", "gruta-enevoada", "ao-norte-das-nevoas"):
        art(200 if name != "gruta-enevoada" else 260, 14)
        if name == "ao-norte-das-nevoas":
            low(a, 30)
            a.mist(690, 4)
        else:
            a.cave(x=800 if name == "salao-das-nevoas" else 1000, w=700, h=300, light=40, depth=3)
            a.floor(700, 20)
            a.spikes(12)
            a.mist(650, 14)
            if name == "nevoas-ponta-oeste":
                a.tunnel(260, 560, 210, 90)
    elif name in ("margem-leste-da-fissura", "lado-oeste-da-fissura", "abismo-sudoeste", "abismo-nordeste"):
        east = name in ("margem-leste-da-fissura", "abismo-nordeste")
        art(205 if "fissura" in name else 270, 16)
        a.cave(w=700, h=330, light=36, depth=3)
        gap = 330 if "fissura" in name else 560
        x = 560 if east else 1040
        a.floor(640, 17)
        a.add(path(rough(a.r, [(x - gap / 2, 630), (x - gap * .8, H)], 60, 14)
                   + rough(a.r, [(x + gap * .8, H), (x + gap / 2, 630)], 60, 14), a.tone(3)))
        a.mist(660, 9 if "abismo" in name else 6)
    elif name == "sala-da-pepita":
        low(art(44, 40), 32)
        a.add(rect(1050, 470, 130, 90, rgb(45, 40, 70), ' transform="rotate(-4 1115 515)"'),
              *[rect(1068, 488 + 18 * i, 90 - 14 * (i % 2), 5, rgb(30, 25, 30), ' transform="rotate(-4 1115 515)"') for i in range(4)])
    elif name in ("salao-do-rei", "sala-do-gigante", "salao-abobadado"):
        art({"salao-do-rei": 275, "sala-do-gigante": 18, "salao-abobadado": 40}[name], 30)
        a.cave(w=720, h=430, y=420, light=32, depth=3)
        a.floor(720, 15)
        for x in ([260, 520, 1080, 1340] if name == "salao-do-rei" else [330, 1270] if name == "salao-abobadado" else [800]):
            if name == "sala-do-gigante":
                a.tunnel(300, 610, 170, 170)
                a.tunnel(800, 590, 150, 150)
                a.tunnel(1300, 610, 170, 170)
                break
            a.add(path(rough(a.r, [(x - 46, 0), (x - 34, 740)], 90, 8) + rough(a.r, [(x + 34, 740), (x + 46, 0)], 90, 8), a.tone(24)))
        if name == "salao-abobadado":
            a.rocks(16, 520, 840, 110, 20)
    elif name in ("rachadura-pequena", "domo", "saida-do-poco", "escalada-da-planta"):
        if name == "rachadura-pequena":
            low(art(215, 14), 22)
            a.add(path([(770, 260), (810, 430), (790, 640), (840, 760), (760, 640), (772, 430)], "#050507"))
        elif name == "domo":
            art(215, 20)
            a.cave(w=420, h=560, y=300, light=34, depth=4)
            a.floor(790)
        else:
            art(120, 34)
            a.cave(w=360, h=420, y=330, light=30)
            a.add(f'<path d="M780 {H}C700 640 880 480 790 {120 if name == "saida-do-poco" else 0}" fill="none" stroke="{rgb(125, 50, 32)}" stroke-width="64"/>')
            for i in range(9):
                a.add(ellipse(790 + (-1) ** i * 110, 100 + i * 90, 90, 30, rgb(120, 45, 34), f' transform="rotate({(-1) ** i * 24} {790 + (-1) ** i * 110} {100 + i * 90})"'))
    elif name in ("dois-pocos-oeste", "dois-pocos-leste"):
        room(art(34, 20), 30)
        a.pit(520, 770, 220)
        a.pit(1090, 770, 220)
        if name.endswith("oeste"):
            a.tunnel(430, 330, 130, 100)
        else:
            a.rocks(16, 700, 870, 60, 26)
    elif name == "diante-da-cobra":
        room(art(130, 26), 22)
        a.add(f'<path d="M400 820Q560 640 760 790T1120 760T1240 520" fill="none" stroke="{rgb(130, 45, 30)}" stroke-width="80" stroke-linecap="round"/>')
    elif name == "y2":
        room(art(48, 20), 32, 7, 3)
        a.rocks(1, 640, 641, 10)
        a.add(path([(470, 800), (520, 500), (820, 430), (1110, 520), (1150, 800)], a.tone(27)),
              f'<path d="M660 560L730 650L800 560M730 650V750M850 590Q880 550 930 566T900 700L850 750H950" '
              f'fill="none" stroke="{rgb(48, 60, 78)}" stroke-width="22" stroke-linecap="round" stroke-linejoin="round"/>')
    elif name in ("amontoado-de-rochas", "rochas-empoeiradas", "camara-dos-rochedos", "canion-dos-rochedos"):
        room(art({"amontoado-de-rochas": 215, "rochas-empoeiradas": 40, "camara-dos-rochedos": 12}.get(name, 28), 24 if name != "camara-dos-rochedos" else 48), 28, 5, 0)
        a.rocks(26, 430, 860, 130 if name != "camara-dos-rochedos" else 210, 23)
        if name == "rochas-empoeiradas":
            a.pit(800, 800, 190)
    elif name.startswith("janela"):
        art(210, 18)
        a.add(rect(0, 0, W, H, a.tone(9)), ellipse(800, 430, 640, 330, a.tone(17)),
              ellipse(800, 440, 580, 290, a.tone(5)))
        a.glow(800, 300, 190, rgb(44, 80, 70), .9)
        a.add(ellipse(800, 300, 120, 60, rgb(44, 60, 60)),
              path([(778, 350), (786, 296), (800, 270), (814, 296), (822, 350)], "#1a140c"))
        for i in range(8):
            side = 1080 if name.endswith("direita") else 520 if name.endswith("esquerda") else 800
            a.add(ellipse(side + a.r.uniform(-170, 170), 620 + a.r.uniform(-40, 60), 230, 34, "#ffffff", ' opacity=".12"'))
    elif name in ("labirinto-igual",):
        maze(art(222, 12), 24)
    elif "labirinto" in name:
        n = zlib.crc32(name.encode())
        maze(art(n % 360, 20 + n % 17), 22 + n % 9, 2 + n % 4)
    elif name in ("beco-sem-saida", "passagem-sem-saida", "desmoronamento", "canion-estreito-demais"):
        blocked(art({"beco-sem-saida": 225, "desmoronamento": 24}.get(name, 35), 14), 22 if name != "desmoronamento" else 27)
    elif "canion" in name or name == "cruzamento":
        special = {"canion-inclinado": (24, 1.1), "canion-do-espelho": (205, 1.9), "canion-alto": (36, .8),
                   "canion-trecho-largo": (30, 1.5), "canion-secreto-leste-oeste": (300, .9),
                   "canion-secreto-norte-e-leste": (330, 1.2), "canion-acima-da-sala": (16, .9),
                   "canion-acima-da-passagem": (52, .9), "juncao-dos-canions": (280, 1.3), "cruzamento": (190, .7)}
        hue, k = special[name]
        canyon(art(hue, 24), k, 28, 10 if name == "canion-do-espelho" else 0)
        if name in ("juncao-dos-canions", "cruzamento"):
            a.tunnel(250, 640, 150, 160)
            a.tunnel(1350, 640, 150, 160)
        if name == "canion-secreto-norte-e-leste":
            a.tunnel(1330, 620, 170, 190)
        if name.startswith("canion-acima"):
            a.pit(800, 800, 260 if name.endswith("sala") else 150)
    elif name in ("gruta-da-cachoeira", "canos-de-esgoto", "reservatorio"):
        art(200, 34)
        room(a, 30, 8, 3)
        if name == "gruta-da-cachoeira":
            a.add(path([(690, 60), (910, 60), (960, 700), (640, 700)], rgb(200, 60, 66)),
                  *[rect(700 + 40 * i, 70, 10, 620, rgb(195, 70, 84)) for i in range(6)],
                  ellipse(800, 750, 460, 90, rgb(202, 55, 42)), ellipse(800, 745, 270, 40, rgb(198, 60, 70)))
        elif name == "reservatorio":
            a.add(rect(0, 560, W, 340, rgb(205, 50, 24)), *[rect(a.r.uniform(0, 1300), 590 + 30 * i, a.r.uniform(120, 420), 5, rgb(200, 45, 46)) for i in range(9)])
            a.mist(520, 16)
        else:
            a.add(ellipse(600, 640, 110, 110, rgb(25, 12, 36)), ellipse(600, 640, 84, 84, "#070707"),
                  ellipse(1000, 640, 110, 110, rgb(25, 12, 36)), ellipse(1000, 640, 84, 84, "#070707"))
            a.stream(700)
    elif name in ("sala-macia", "sala-oriental", "sala-das-conchas", "colcha-de-retalhos", "queijo-suico",
                  "sala-da-laje", "sala-da-tarambola", "sala-arida", "diante-da-sala-arida", "camara-escura"):
        hue = {"sala-macia": 345, "sala-oriental": 8, "sala-das-conchas": 28, "colcha-de-retalhos": 48,
               "queijo-suico": 46, "sala-da-laje": 210, "sala-da-tarambola": 125, "camara-escura": 235}.get(name, 32)
        room(art(hue, {"queijo-suico": 58, "sala-macia": 38, "sala-da-tarambola": 52, "sala-da-laje": 10}.get(name, 26)),
             {"camara-escura": 13, "sala-da-tarambola": 34, "queijo-suico": 42}.get(name, 30),
             0 if name in ("sala-macia", "queijo-suico") else 6, 0 if "arida" in name else 3)
        if name == "sala-macia":
            for i in range(17):
                a.add(path([(i * 100, 0), (i * 100 + 100, 0), (i * 100 + 74, 640), (i * 100 + 26, 640)], a.tone(24 + 9 * (i % 2))))
            a.add(rect(0, 640, W, 260, a.tone(30, 20)), rect(0, 0, W, 50, rgb(105, 34, 28)))
        if name == "sala-oriental":
            for i in range(5):
                x = 260 + i * 250
                a.add(f'<path d="M{x} 520q60 -150 120 -30t90 -40M{x + 30} 560q50 40 110 0" fill="none" stroke="{rgb(8, 62, 44)}" stroke-width="13" stroke-linecap="round"/>')
        if name == "sala-das-conchas":
            for _ in range(46):
                x, y = a.r.uniform(60, 1540), a.r.uniform(120, 860)
                a.add(f'<path d="M{x:.0f} {y:.0f}a24 24 0 0 1 48 0l-24 22z" fill="{rgb(30, 40, a.r.uniform(58, 76))}" transform="rotate({a.r.uniform(0, 360):.0f} {x + 24:.0f} {y:.0f})"/>')
        if name in ("colcha-de-retalhos", "queijo-suico"):
            for _ in range(20):
                a.tunnel(a.r.uniform(80, 1520), a.r.uniform(110, 820), a.r.uniform(26, 90), a.r.uniform(26, 84), 8)
        if name == "sala-da-laje":
            a.add(path([(170, 700), (1390, 660), (1510, 800), (110, 850)], a.tone(34)), path([(110, 850), (1510, 800), (1510, 850), (110, H)], a.tone(20)))
        if name == "sala-da-tarambola":
            a.glow(800, 420, 640, rgb(125, 80, 62), .55)
        if "arida" in name:
            a.add(rect(0, 690, W, 210, rgb(36, 26, 34)))
            if name.startswith("diante"):
                a.add(rect(560, 130, 480, 130, rgb(30, 40, 26)), rect(580, 150, 440, 90, rgb(44, 45, 62)))
                for i in range(2):
                    a.add(rect(620, 172 + 34 * i, 360 - 90 * i, 10, rgb(30, 40, 22)))
    elif name in ("paredes-quentes", "vista-do-vulcao", "bifurcacao"):
        art(14, 60 if name != "bifurcacao" else 26)
        room(a, 34 if name != "bifurcacao" else 27, 7, 4)
        if name == "vista-do-vulcao":
            a.add(path([(420, 700), (690, 330), (910, 330), (1180, 700)], rgb(10, 45, 14)),
                  path([(740, 330), (860, 330), (930, 700), (690, 700)], rgb(18, 95, 52)))
            a.glow(800, 300, 460, rgb(22, 100, 60), .95)
            for _ in range(22):
                a.add(ellipse(800 + a.r.uniform(-330, 330), a.r.uniform(60, 330), 9, 9, rgb(38, 100, 66)))
        elif name == "paredes-quentes":
            a.glow(800, 180, 620, rgb(16, 95, 50), .5)
            a.tunnel(800, 520, 170, 180)
        else:
            a.tunnel(480, 560, 190, 200)
            a.tunnel(1120, 560, 190, 200)
    elif name == "passagem-de-calcario":
        low(art(42, 16), 44, True)
        a.spikes(26, 330, True, 30)
        a.spikes(18, 200, False, 34)
    elif name == "estalactite":
        room(art(32, 26), 32, 3)
        a.add(path(rough(a.r, [(560, 0), (790, 790)], 90, 14) + rough(a.r, [(810, 790), (1060, 0)], 90, 14), a.tone(44)))
    elif name.startswith("deposito"):
        art(38, 40)
        a.add(rect(0, 0, W, H, a.tone(34)))
        a.add(path([(0, 0), (520, 260), (1080, 260), (W, 0)], a.tone(20)), path([(0, H), (520, 600), (1080, 600), (W, H)], a.tone(24)),
              rect(520, 260, 560, 340, a.tone(42)))
        for i in range(4):
            for s in (0, 1):
                x = (150 + i * 105) if not s else (1450 - i * 105)
                a.glow(x, 250 + i * 32, 90 - i * 14, rgb(42, 100, 72), .95)
        for i in range(9):
            x = 200 + i * 150
            if name.endswith("nordeste"):
                a.add(ellipse(x, 790, 36, 60, rgb(150, 30, 40)), rect(x - 12, 700, 24, 40, rgb(150, 30, 46)))
            else:
                a.add(rect(x - 45, 720, 90, 110, rgb(38, 40, 20)), *[rect(x - 40 + 20 * k, 724, 4, 100, rgb(44, 50, 60)) for k in range(5)])
        if name.endswith("sudoeste"):
            a.pit(330, 640, 190)
    elif name in ("corredor-estreito", "salao-comprido-leste", "salao-comprido-oeste", "corredor-leste-oeste",
                  "corredor-aspero", "corredor-inclinado", "imensa-passagem", "ladeira-ingreme"):
        hue = {"corredor-aspero": 6, "corredor-inclinado": 262, "corredor-leste-oeste": 22, "imensa-passagem": 190,
               "ladeira-ingreme": 55, "salao-comprido-oeste": 235}.get(name, 215)
        art(hue, 20)
        a.add(rect(0, 0, W, H, a.tone(10)))
        cx = {"salao-comprido-leste": 560, "salao-comprido-oeste": 1040}.get(name, 800)
        cy = {"corredor-inclinado": 300, "ladeira-ingreme": 620}.get(name, 450)
        big = 1.5 if name in ("imensa-passagem",) or name.startswith("salao") else 1
        for i in range(7, 0, -1):
            f = (i / 7) ** 1.8 * big
            pts = [(cx - 1000 * f, cy - 560 * f), (cx + 1000 * f, cy - 560 * f), (cx + 900 * f, cy + 560 * f), (cx - 900 * f, cy + 560 * f)]
            a.add(path(rough(a.r, pts + pts[:1], 160, 60 * f if name == "corredor-aspero" else 20 * f), a.tone(9 + (7 - i) * 4)))
    else:
        hues = {"camara-lateral-sul": 180, "camara-lateral-oeste": 300, "passagem-suja": 30, "entroncamento": 60,
                "sala-grande-e-baixa": 200, "nicho": 100, "recanto-fechado": 25, "antessala": 40, "fim-da-picada": 340,
                "passagem-sem-nome": 215}
        (low if name in ("passagem-suja", "sala-grande-e-baixa", "nicho", "passagem-sem-nome") else room)(art(hues[name], 22))
        if name in ("fim-da-picada", "entroncamento", "antessala"):
            for i in range({"fim-da-picada": 6, "entroncamento": 3}.get(name, 2)):
                a.tunnel(230 + i * (1140 / {"fim-da-picada": 5, "entroncamento": 2}.get(name, 1)), 580, 110, 120)
    return a.text()


# ---- objetos -------------------------------------------------------------------
# Em uma grade de 64 x 64

INK, GOLD, STEEL, WOOD = "#1a1613", "#e9b949", "#aeb7bf", "#8a5a34"


def s(d, fill="none", stroke=INK, w=2.5):
    return f'<path d="{d}" fill="{fill}" stroke="{stroke}" stroke-width="{w}" stroke-linejoin="round" stroke-linecap="round"/>'


def c(x, y, r, fill="none", stroke=INK, w=2.5):
    return f'<circle cx="{x}" cy="{y}" r="{r}" fill="{fill}" stroke="{stroke}" stroke-width="{w}"/>'


LAMP = s("M24 22a8 8 0 0 1 16 0", w=3) + s("M20 24h24l-4 28H24z", "%s") + s("M18 52h28v6H18z", GOLD) + s("M22 18h20v6H22z", GOLD)
BIRD = s("M14 38c2-14 18-20 26-10l10 2-9 6c0 12-16 18-27 2z", "#f2c230") + c(38, 30, 1.6, INK) + s("M10 30l10 8M26 50v7M32 49v8")
CAGE = s("M14 26a18 16 0 0 1 36 0v30H14z", "%s") + s("M23 14v42M32 10v46M41 14v42M10 56h44") + s("M32 10V5")
BOTTLE = s("M27 8h10v12c10 4 11 10 11 16v20H16V36c0-6 1-12 11-16z", "%s") + s("M26 5h12v6H26z", WOOD)
SNAKE = s("M12 54c20 4 34-2 26-12s-24-4-20-16 22-14 30-4", stroke="#2f7d3b", w=9) + c(47, 20, 2, INK, INK)
VINE = s("M32 60C22 46 44 38 32 24S36 8 34 %d", stroke="#3f8f3a", w=5) + s("M32 44c-10 0-16-4-18-10 10-2 16 2 18 10zM35 30c9 0 14-4 16-10-9-2-14 2-16 10z", "#5cb452")
BEAR = c(20, 20, 6, "%s") + c(44, 20, 6, "%s") + c(32, 34, 18, "%s") + c(25, 30, 2, INK) + c(39, 30, 2, INK) + s("M27 40h10l-5 5z", INK)
CHAIN = "".join(f'<ellipse cx="{12 + i * 10}" cy="{32 + (i % 2) * 5}" rx="7" ry="5" fill="none" stroke="{GOLD}" stroke-width="4"/>' for i in range(5))
ROD = s("M14 54L46 18", stroke="#2a2a2e", w=6)
DRAGON = s("M8 46c8-22 22-26 34-22l4-12 6 12 6 6-12 6c-2 12-10 20-22 20H10z", "%s") + c(47, 27, 1.8, INK) + s("M18 34l6-14 8 12z", "#8dbb52")
DOOR = s("M14 8h36v50H14z", "%s") + s("M22 8v50M32 8v50M42 8v50M14 20h36M14 46h36") + c(44, 34, 2.4, INK)

THINGS = {
    "chaves": c(20, 22, 10, "none", GOLD, 5) + s("M27 29L50 52M42 44l6-6M47 49l6-6", stroke=GOLD, w=5) + c(20, 22, 10, w=1),
    "lampada": LAMP % "#6b6558", "lampada-acesa": '<circle cx="32" cy="36" r="30" fill="#ffd76a" opacity=".45"/>' + LAMP % "#ffe9a3",
    "grade-trancada": s("M8 12h48v40H8z", "#5b636b") + s("M18 12v40M28 12v40M38 12v40M48 12v40M8 26h48M8 40h48", w=4) + s("M26 32h14v12H26z", GOLD),
    "grade-aberta": s("M8 40h48v14H8z", INK) + s("M8 40L22 8h34L56 40", "#5b636b") + s("M20 40l9-32M32 40l5-32M44 40l3-32", w=3.5),
    "gaiola": CAGE.replace(INK, "#c79a5b") % "#c79a5b33",
    "vara-com-estrela": ROD + s("M46 6l3 8 9 1-7 6 2 9-7-5-8 4 3-9-6-6h8z", "#b5562c"),
    "vara-com-marca": ROD + c(46, 18, 8, "#b5562c"), "vara": ROD,
    "degraus-que-descem": s("M8 14h14v12h12v12h12v12h10v8H8z", "#8b8378"),
    "degraus-que-sobem": s("M8 58V46h12V34h12V22h12V10h12v48z", "#8b8378"),
    "passarinho": BIRD, "passarinho-na-gaiola": f'<g transform="translate(7 14) scale(.78)">{BIRD}</g>' + CAGE.replace(INK, "#c79a5b") % "none",
    "porta-enferrujada": DOOR % "#9c4f2b", "porta-aberta": s("M14 8h36v50H14z", INK) + s("M14 8l20 8v50l-20-8z", "#9c4f2b"),
    "almofada": s("M10 18c14 6 30 6 44 0-4 12-4 18 0 30-14-6-30-6-44 0 4-12 4-18 0-30z", "#8b2f55") + c(32, 33, 2, INK),
    "cobra": SNAKE, "ponte-de-cristal": s("M4 44c16-20 40-20 56 0v8C44 34 20 34 4 52z", "#bfeaf5") + s("M16 36v8M28 31v7M40 31v7M50 36v9", stroke="#6fb7cc"),
    "lapide": s("M14 58V24a18 16 0 0 1 36 0v34z", "#9aa0a3") + s("M22 28h20M22 36h20M22 44h14"),
    "mexilhao": s("M6 36c6-20 46-20 52 0-8 18-44 18-52 0z", "#5a6b7a") + s("M6 36h52M18 24l4 12M32 21v15M46 24l-4 12"),
    "ostra": s("M8 40c0-22 16-30 26-26s26 12 22 26c-10 16-38 16-48 0z", "#a59a88") + s("M8 40c16 6 32 6 48 0M20 24l6 14M34 18l-1 20"),
    "revistas": s("M12 16h30v38H12z", "#c9502f") + s("M20 10h30v38H20z", "#e8dcc0") + s("M26 18h18M26 26h18M26 34h12"),
    "comida": s("M8 38h48c-2 12-12 18-24 18S10 50 8 38z", "#b5763d") + s("M16 38c0-16 32-16 32 0z", "#e2b04a") + s("M26 14c-4 4 4 6 0 10M38 14c-4 4 4 6 0 10"),
    "garrafa-de-agua": BOTTLE % "#7cc4ea", "garrafa-vazia": BOTTLE % "#dfeee855", "garrafa-de-oleo": BOTTLE % "#4a3a1c",
    "garrafa": BOTTLE % "#dfeee8", "agua": s("M32 8c12 18 18 24 18 34a18 18 0 0 1-36 0c0-10 6-16 18-34z", "#58ade0"),
    "oleo": s("M32 8c12 18 18 24 18 34a18 18 0 0 1-36 0c0-10 6-16 18-34z", "#3a2d14"),
    "plantinha": s("M32 58V40", stroke="#3f8f3a", w=5) + s("M32 42c-12 0-16-8-16-14 12 0 16 6 16 14zM32 42c12 0 16-8 16-14-12 0-16 6-16 14z", "#5cb452"),
    "pe-de-feijao": VINE % 14, "pe-de-feijao-gigante": VINE % 2 + s("M18 60C8 44 26 30 14 6", stroke="#357a31", w=6),
    "topo-do-pe-de-feijao": s("M6 48h52", w=4) + s("M32 48C26 36 38 28 32 14", stroke="#3f8f3a", w=5) + s("M33 26c-10 0-14-6-15-11 9-1 14 3 15 11z", "#5cb452"),
    "pe-de-feijao-enorme": s("M6 56h52", w=4) + VINE % 3 + s("M20 56C12 40 26 30 16 4", stroke="#357a31", w=6),
    "vulto": s("M16 58c0-22 6-24 8-28a9 9 0 1 1 16 0c2 4 8 6 8 28z", "#2b2f3b"),
    "machado": s("M20 58L40 10", stroke=WOOD, w=6) + s("M36 10c12-6 20 2 20 14-8-4-14-2-20 2z", STEEL),
    "dragao": DRAGON % "#3f8f3a", "dragao-morto": f'<g transform="rotate(180 32 34)">{DRAGON % "#5d7a5a"}</g>',
    "ponte-de-madeira": s("M4 24q28 18 56 0M4 40q28 18 56 0", stroke=WOOD, w=4) + s("M12 28v16M22 32v16M32 33v16M42 32v16M52 28v16", stroke=WOOD, w=4),
    "ponte-destruida": s("M4 20q10 8 14 24M60 20q-10 8-14 24", stroke=WOOD, w=4) + s("M20 56l10-8M34 58l10-6M28 44l8 6", stroke=WOOD, w=5),
    "troll": s("M14 58c-4-30 6-46 18-46s22 16 18 46z", "#6f8f4f") + c(25, 28, 3, "#f6e05a") + c(39, 28, 3, "#f6e05a") + s("M22 42h20M26 42v-5M38 42v-5"),
    "urso-feroz": BEAR % (("#6b4326",) * 3) + s("M20 24l8 3M44 24l-8 3", w=3) + s("M24 46l4 5 4-5 4 5 4-5", "#fff"),
    "urso-manso": BEAR % (("#8f623c",) * 3), "urso-solto": BEAR % (("#a5764b",) * 3) + s("M26 47q6 5 12 0"),
    "urso-acorrentado": BEAR % (("#6b4326",) * 3) + f'<g transform="translate(6 26) scale(.8)">{CHAIN}</g>',
    "mensagem": s("M6 44c10-10 42-10 52 0 2 12-54 12-52 0z", "#bda77f") + s("M16 42q4-6 8 0t8 0 8 0 8 0"),
    "maquina-de-vendas": s("M14 6h36v52H14z", "#b03a3a") + s("M19 12h18v26H19z", "#dfe9ee") + s("M42 16h4M42 24h4M20 46h24v7H20z", INK) + s("M19 21h18M19 30h18"),
    "pilhas": s("M14 18h14v36H14zM36 18h14v36H36z", "#3d8f6a") + s("M18 12h6v6h-6zM40 12h6v6h-6z", GOLD),
    "pilhas-gastas": s("M8 40l32-12 5 13-32 12z", "#77736a") + s("M22 14h14v22H22z", "#8b877c") + s("M26 8h6v6h-6z", "#9a8f70"),
    "pepita-de-ouro": s("M12 42l6-20 16-8 18 10 2 18-14 12H22z", GOLD) + s("M18 22l14 10 20-8M32 32l-6 22"),
    "diamantes": s("M10 26l10-12h24l10 12-22 30z", "#c9f0ff") + s("M10 26h44M24 26l8 30 8-30-8-12z"),
    "barras-de-prata": s("M8 46l6-12h18l6 12zM30 46l6-12h16l6 12z", STEEL) + s("M18 32l6-12h18l6 12z", "#d5dce1"),
    "joias": c(22, 40, 11, "#d23f5e") + c(42, 42, 10, "#4a7fd6") + c(32, 24, 10, "#57b86a") + s("M28 20l4 4M18 36l4 4M38 38l4 4", stroke="#fff"),
    "moedas": c(24, 42, 13, GOLD) + c(42, 38, 13, "#f3cf6b") + c(32, 22, 12, GOLD) + s("M32 17v10M42 33v10M24 37v10"),
    "bau-do-tesouro": s("M8 30h48v26H8z", WOOD) + s("M8 30c0-20 48-20 48 0z", "#a26e42") + s("M8 30h48M18 18v38M46 18v38") + s("M28 28h8v10h-8z", GOLD),
    "ovos-de-ouro": '<g transform="translate(0 -3)">' + "".join(f'<ellipse cx="{x}" cy="34" rx="8" ry="11" fill="{GOLD}" stroke="{INK}" stroke-width="2.5"/>' for x in (20, 32, 44)) + "</g>" + s("M6 38c10 8 42 8 52 0-2 14-12 18-26 18S8 52 6 38z", WOOD),
    "tridente": s("M32 24v36", stroke=GOLD, w=5) + s("M16 8v12c0 10 32 10 32 0V8M32 6v20", stroke=GOLD, w=5) + c(32, 34, 3.5, "#d23f5e"),
    "vaso-ming": s("M24 8h16l-3 8c14 8 12 28 2 42H25C15 44 13 24 27 16z", "#f4f7fa") + s("M20 32q6-7 12 0t12 0M22 42q5-5 10 0t10 0", stroke="#2f62b5"),
    "cacos-do-vaso": s("M8 54l10-16 8 14zM28 56l6-20 10 12zM46 54l4-12 8 10z", "#f4f7fa") + s("M32 46l5 2M14 48l5 1", stroke="#2f62b5"),
    "esmeralda": s("M20 10h24l12 14v18L44 56H20L8 42V24z", "#3fbf77") + s("M24 20h16l6 8v10l-6 8H24l-6-8V28z", "#7ee0a6"),
    "piramide": s("M32 8l26 44H6z", "#dfe5ea") + s("M32 8l8 44h18z", "#aab4bc"),
    "perola": c(32, 34, 18, "#f7f1e8") + c(26, 28, 4, "#fff", "#fff"),
    "tapete-persa": s("M8 14h48v36H8z", "#a4303f") + s("M14 20h36v24H14z", "#e0b35a") + s("M32 22l12 10-12 10-12-10z", "#2f4f8a") + s("M8 14v36M56 14v36", w=5),
    "tapete-sob-o-dragao": s("M4 44h56v14H4z", "#a4303f") + s("M10 48h44v6H10z", "#e0b35a") + f'<g transform="translate(8 -2) scale(.8)">{DRAGON % "#3f8f3a"}</g>',
    "especiarias": s("M14 26h36l4 32H10z", "#c98a3b") + s("M14 26c4-8 32-8 36 0z", "#7a3e1d") + s("M22 38l4 4M34 36l4 4M28 48l4 4M42 46l3 4", w=3.5),
    "corrente-de-ouro": CHAIN, "corrente-na-parede": s("M4 6h10v52H4z", "#8b8378") + f'<g transform="translate(6 0)">{CHAIN}</g>',
}


def thing(name):
    return ('<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 64 64">\n' + THINGS[name] + "\n</svg>\n")


def layer(name):
    """Uma camada transparente, do tamanho da cena"""
    r = random.Random(zlib.crc32(name.encode()))
    if name == "penumbra":  # a lâmpada fraca só alcança o meio
        defs = ('<radialGradient id="p" cx=".36" cy=".5" r=".75"><stop offset=".15" stop-opacity="0"/>'
                '<stop offset=".6" stop-opacity=".72"/><stop offset="1" stop-opacity=".94"/></radialGradient>')
        body = rect(0, 0, W, H, "url(#p)")
    elif name == "luz-da-lampada":
        defs = ('<radialGradient id="l" cx=".34" cy=".62" r=".6"><stop stop-color="#ffcf7a" stop-opacity=".5"/>'
                '<stop offset="1" stop-color="#ffb84d" stop-opacity="0"/></radialGradient>')
        body = rect(0, 0, W, H, "url(#l)")
    else:  # poeira: o teto começa a ceder
        defs = ""
        body = "".join(ellipse(r.uniform(0, W), r.uniform(0, H), k := r.uniform(2, 9), k,
                               "#e8d9b8", f' opacity="{r.uniform(.25, .7):.2f}"') for _ in range(140))
    return (f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {W} {H}" '
            f'preserveAspectRatio="xMidYMid slice">\n<defs>{defs}</defs>\n{body}\n</svg>\n')


def main():
    source = (ROOT / "host" / "src" / "names.cpp").read_text(encoding="utf-8")
    tables = re.split(r"const Row (\w+)\[\]", source)[1:]
    made = kept = 0
    for table, body in zip(tables[::2], tables[1::2]):
        body = body.split("\n};")[0]
        kind = "locais" if table == "places" else "objetos"
        for name in re.findall(r'\{ "([a-z0-9-]+)",\s*"', body):
            file = OUT / kind / f"{name}.svg"
            if file.exists() and "--refazer" not in sys.argv:
                kept += 1
                continue
            file.parent.mkdir(parents=True, exist_ok=True)
            file.write_text(draw(name) if kind == "locais" else thing(name), encoding="utf-8", newline="\n")
            made += 1
    for name in ("luz-da-lampada", "penumbra", "poeira"):
        file = OUT / "camadas" / f"{name}.svg"
        if file.exists() and "--refazer" not in sys.argv:
            kept += 1
            continue
        file.parent.mkdir(parents=True, exist_ok=True)
        file.write_text(layer(name), encoding="utf-8", newline="\n")
        made += 1
    print(f"{made} criadas, {kept} mantidas")


if __name__ == "__main__":
    main()
