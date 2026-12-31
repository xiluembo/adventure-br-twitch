#!/usr/bin/env python3
"""Sintetiza os sons provisórios de web/sons, um por arquivo citado em manifest.json.

    python3 tools/sons.py            cria os que faltam
    python3 tools/sons.py --refazer  refaz todos, por cima do que houver

Só usa a biblioteca padrão. O som sai do nome: rodar de novo dá o mesmo arquivo. Os ambientes e
as músicas terminam como começam, para tocar em volta.
"""
import array
import json
import math
import pathlib
import random
import sys
import wave
import zlib

OUT = pathlib.Path(__file__).resolve().parent.parent / "web" / "sons"
FAST, SLOW = 16000, 11025  # efeitos; ambientes e músicas
TAU = 2 * math.pi


class Sound:
    def __init__(self, name, seconds, rate=FAST, loop=False):
        self.r = random.Random(zlib.crc32(name.encode()))
        self.rate, self.loop = rate, loop
        self.data = [0.0] * int(seconds * rate)

    def add(self, start, samples):
        """Soma um trecho. Em volta, o que passa do fim continua no começo."""
        at, n = int(start * self.rate), len(self.data)
        for i, v in enumerate(samples):
            if at + i < n or self.loop:
                self.data[(at + i) % n] += v

    def tone(self, start, freq, seconds, volume=.4, end=None, attack=.01, overtones=(1,), decay=4):
        """Uma nota que some aos poucos, podendo escorregar até outra altura"""
        n, phase, out = int(seconds * self.rate), 0.0, []
        for i in range(n):
            t = i / n
            f = freq if end is None else freq * (end / freq) ** t
            phase += TAU * f / self.rate
            shape = min(1, i / (attack * self.rate)) * math.exp(-decay * t) * min(1, (1 - t) * 20)
            out.append(volume * shape * sum(math.sin(phase * (k + 1)) * a for k, a in enumerate(overtones)))
        self.add(start, out)

    def noise(self, start, seconds, volume=.4, low=2000, end=None, attack=.005, decay=4):
        """Chiado que passa por um filtro: low é até onde ele deixa subir"""
        n, y, z, out = int(seconds * self.rate), 0.0, 0.0, []
        for i in range(n):
            t = i / n
            f = low if end is None else low * (end / low) ** t
            k = 1 - math.exp(-TAU * f / self.rate)
            y += k * (self.r.uniform(-1, 1) - y)
            z += k * (y - z)
            shape = min(1, i / (attack * self.rate)) * math.exp(-decay * t) * min(1, (1 - t) * 20)
            out.append(volume * shape * z * math.sqrt(1 / k))
        self.add(start, out)

    def bed(self, volume, low, sway=0, period=4):
        """Chiado contínuo que emenda no próprio começo"""
        n, fade = len(self.data), self.rate // 2
        k, y, z, raw = 1 - math.exp(-TAU * low / self.rate), 0.0, 0.0, []
        for i in range(n + fade):
            y += k * (self.r.uniform(-1, 1) - y)
            z += k * (y - z)
            raw.append(z * math.sqrt(1 / k))
        for i in range(n):
            v = raw[i]
            if i < fade:
                v = v * math.sqrt(i / fade) + raw[n + i] * math.sqrt(1 - i / fade)
            self.data[i] += volume * v * (1 + sway * math.sin(TAU * i / n * period))

    def save(self, path):
        top = max(map(abs, self.data), default=0)
        k = .85 / top if top > .85 else 1
        data = array.array("h", (round(32767 * k * v) for v in self.data))
        if sys.byteorder == "big":
            data.byteswap()
        with wave.open(str(path), "wb") as f:
            f.setnchannels(1)
            f.setsampwidth(2)
            f.setframerate(self.rate)
            f.writeframes(data.tobytes())


BELL = (1, .5, .25, .3, .1)


def draw(name):
    def new(seconds, **k):
        return Sound(name, seconds, **k)

    if name == "passos":
        s = new(1.1)
        for i in range(3):
            s.noise(.06 + i * .32, .16, .5 - i * .1, 700, 250)
            s.tone(.06 + i * .32, 95, .12, .3, 60)
    elif name == "pegar":
        s = new(.4)
        s.tone(0, 420, .16, .3, 640)
        s.tone(.1, 640, .25, .3, 700)
    elif name == "largar":
        s = new(.4)
        s.tone(0, 260, .3, .5, 110)
        s.noise(.02, .2, .35, 900)
    elif name == "tesouro":
        s = new(1.5)
        for i, f in enumerate((1047, 1319, 1568, 2093)):
            s.tone(i * .1, f, 1.1, .22, overtones=BELL, decay=5)
    elif name == "ferro":
        s = new(1.0)
        for i in range(24):
            s.tone(.03 * i, 300 + 14 * i + s.r.uniform(-30, 30), .07, .16, overtones=(1, .6, .5, .4), decay=2)
        s.noise(.8, .2, .5, 1500)
    elif name == "lampada-acesa":
        s = new(.6)
        s.noise(0, .05, .6, 5000)
        s.tone(.05, 330, .5, .25, 660, overtones=(1, .3), decay=3)
    elif name == "lampada-apagada":
        s = new(.6)
        s.noise(0, .05, .6, 4000)
        s.tone(.05, 520, .5, .25, 160, overtones=(1, .3), decay=3)
    elif name == "lampada-fraca":
        s = new(1.0)
        for t in (0, .14, .2, .45, .52, .8):
            s.tone(t, 480 - 250 * t, .1, .3, overtones=(1, .4, .3), decay=2)
    elif name == "anao":
        s = new(1.0)
        for i in range(7):
            s.noise(i * .12, .07, .45, 1600)
            s.tone(i * .12, 210 if i % 2 else 180, .06, .2)
    elif name == "faca":
        s = new(.5)
        s.noise(0, .28, .6, 900, 6000, attack=.1, decay=2)
        s.tone(.26, 2300, .22, .25, overtones=(1, .7, .5))
    elif name == "golpe":
        s = new(.6)
        s.noise(0, .15, .7, 1200)
        s.tone(.02, 160, .5, .6, 50)
    elif name == "pirata":
        s = new(1.4)
        for t in (0, .35, .5, .95):
            s.noise(t, .25, .4, 500, 1400, attack=.08)
    elif name == "roubo":
        s = new(1.3)
        for i in range(5):
            s.tone(i * .2, 260 - 16 * i, .17, .35, 190 - 14 * i, overtones=(1, .7, .5, .3, .2), decay=2)
    elif name == "sino":
        s = new(3.2)
        for t in (0, 1.1):
            s.tone(t, 196, 2.1, .4, overtones=(1, .6, .4, .3, .25))
            s.tone(t, 233, 2.0, .2, overtones=(1, .5))
    elif name == "clarao":
        s = new(1.8)
        s.noise(0, 1.7, .9, 7000, 150, decay=3)
        s.tone(0, 90, 1.4, .5, 30)
    elif name == "morte":
        s = new(2.2)
        for f in (220, 262, 311):
            s.tone(0, f, 2.1, .2, f / 2, overtones=(1, .4), decay=2)
    elif name == "fumaca":
        s = new(1.6)
        s.noise(0, 1.4, .6, 300, 3500, attack=.4, decay=2)
        s.tone(.3, 330, 1.1, .2, 880, attack=.2)
    elif name == "vitoria":
        s = new(2.6)
        for t, f, d in ((0, 523, .3), (.18, 523, .3), (.36, 523, .3), (.54, 698, 1.0), (.9, 880, 1.2), (1.2, 1047, 1.4)):
            s.tone(t, f, d, .28, overtones=(1, .6, .4, .2), decay=2)
    elif name == "fim":
        s = new(2.4)
        for t, f in ((0, 392), (.35, 330), (.7, 262)):
            s.tone(t, f, 1.6, .25, overtones=(1, .5, .2), decay=3)
    elif name == "conquista":
        s = new(1.4)
        for t, f in ((0, 784), (.09, 988), (.18, 1175), (.27, 1568)):
            s.tone(t, f, 1.0, .2, overtones=(1, 0, .3), decay=5)
    elif name == "agua":
        s = new(6, rate=SLOW, loop=True)
        s.bed(.3, 1100, .25, 3)
        for _ in range(70):
            f = s.r.uniform(500, 1500)
            s.tone(s.r.uniform(0, 6), f, .08, .06, f * 1.5)
    elif name == "mata":
        s = new(8, rate=SLOW, loop=True)
        s.bed(.14, 450, .5, 2)
        for _ in range(9):
            t, f = s.r.uniform(0, 8), s.r.uniform(1800, 3200)
            for i in range(s.r.randint(2, 5)):
                s.tone(t + i * .13, f, .1, .11, f * s.r.choice((.8, 1.25)))
    elif name == "vulcao":
        s = new(6, rate=SLOW, loop=True)
        s.bed(.6, 90, .4, 2)
        for _ in range(12):
            s.noise(s.r.uniform(0, 6), .5, .2, 400)
    elif name == "caverna":
        s = new(9, rate=SLOW, loop=True)
        s.bed(.13, 200, .4, 1)
        for _ in range(6):
            t, f = s.r.uniform(0, 9), s.r.uniform(900, 1700)
            for i in range(4):  # a gota e o eco dela
                s.tone(t + i * .27, f, .16, .2 * .45 ** i, f * 1.35)
    elif name in ("exploracao", "perigo"):
        tense = name == "perigo"
        beat = .5 if tense else 1.0
        chords = ((110, 131, 165), (104, 131, 156)) if tense else (
            (110, 165, 262), (98, 147, 247), (87, 131, 220), (98, 165, 247))
        s = new(8 * beat * len(chords) / (1 if tense else 2), rate=SLOW, loop=True)
        length = len(s.data) / SLOW / len(chords)
        for i, chord in enumerate(chords):
            for f in chord:
                s.tone(i * length, f, length * 1.25, .09, attack=.6 if not tense else .15, overtones=(1, .3), decay=1.2)
            for k in range(int(length / beat)):
                f = chord[k % 3] * (1 if tense else 4)
                s.tone(i * length + k * beat, f, beat * (.7 if tense else 1.6), .13 if tense else .07, decay=5)
    else:
        raise SystemExit(f"{name}: falta dizer como é este som")
    return s


def main():
    again = sys.argv[1:] == ["--refazer"]
    if sys.argv[1:] and not again:
        raise SystemExit(__doc__)
    manifest = json.loads((OUT / "manifest.json").read_text(encoding="utf-8"))
    rules = [*manifest["efeitos"].values(), *manifest["ambientes"], *manifest["musicas"]]
    for name in sorted({r["arquivo"] for r in rules if "arquivo" in r}):
        path = OUT / f"{name}.wav"
        if again or not any(OUT.glob(name + ".*")):
            draw(name).save(path)
            print(path.relative_to(OUT.parent.parent))


main()
