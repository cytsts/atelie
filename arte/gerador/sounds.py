# SPDX-License-Identifier: MIT
"""Os sons curtos e as duas músicas, feitos por conta: ondas, chiado e envelopes. Um canal, 22 050 amostras por segundo, 16 bits."""
import array
import math
import random
import struct
import sys

RATE = 22050
TABLE = 2048


def wave(*harmonics):
    """Uma volta da onda: a força de cada harmônico, do primeiro em diante."""
    return [sum(force * math.sin(math.tau * (k + 1) * i / TABLE) for k, force in enumerate(harmonics)) for i in range(TABLE)]


PURE = wave(1)
SOFT = wave(1, .35, .12, .05)                               # flauta
BELL = wave(1, 0, .4, 0, 0, .25)                            # sino
REED = wave(1, 0, .33, 0, .2, 0, .14, 0, .11)               # oca, de jogo antigo
PLUCK = wave(1, .6, .4, .25, .15, .1)                       # corda


def note(name):
    """A frequência de uma nota: "a4" é 440 Hz; "c#5", "eb3"."""
    step = {"c": -9, "d": -7, "e": -5, "f": -4, "g": -2, "a": 0, "b": 2}[name[0]] + name.count("#") - name[1:].count("b")
    return 440 * 2 ** ((step + 12 * (int(name[-1]) - 4)) / 12)


class Track:
    """Um som sendo montado. Com `loop`, o que passa do fim continua no começo: é o que tira a emenda da música."""

    def __init__(self, seconds, loop=False):
        self.data, self.loop = [0.] * round(seconds * RATE), loop

    def add(self, at, values):
        start, size = round(at * RATE), len(self.data)
        for i, value in enumerate(values):
            place = start + i
            if place >= size:
                if not self.loop:
                    break
                place %= size
            self.data[place] += value

    def tone(self, at, seconds, first, last=None, force=1., shape=SOFT, fall=5., attack=.004, shake=0.):
        """Uma nota que vai de `first` a `last` hertz. `fall`: o quanto ela já morreu no fim; `shake`: o tremor, em hertz."""
        last, count, turn, out = last or first, round(seconds * RATE), 0., []
        slide = math.log(last / first)
        for i in range(count):
            t = i / count
            turn += (first * math.exp(slide * t) * (1 + (.02 * math.sin(math.tau * shake * i / RATE) if shake else 0))) * TABLE / RATE
            out.append(shape[int(turn) % TABLE] * force * envelope(i, count, attack, fall))
        self.add(at, out)

    def hiss(self, at, seconds, low, force=1., fall=5., attack=.002, high=0., seed=1, end=None):
        """Chiado filtrado: passa o que está abaixo de `low` hertz, que pode deslizar até `end`, e acima de `high`."""
        dice, count, soft, slow, out = random.Random(seed), round(seconds * RATE), 0., 0., []
        for i in range(count):
            cut = low + ((end or low) - low) * i / count
            soft += (dice.random() * 2 - 1 - soft) * (1 - math.exp(-math.tau * cut / RATE))
            slow += (soft - slow) * (1 - math.exp(-math.tau * high / RATE)) if high else 0
            out.append((soft - slow) * force * envelope(i, count, attack, fall))
        self.add(at, out)

    def wav(self, peak=.8):
        """O arquivo WAV, com o ponto mais alto em `peak`."""
        top = max(map(abs, self.data)) or 1
        body = array.array("h", (round(value / top * peak * 32767) for value in self.data))
        if sys.byteorder == "big":
            body.byteswap()
        body = body.tobytes()
        return b"RIFF" + struct.pack("<I", 36 + len(body)) + b"WAVEfmt " + struct.pack("<IHHIIHH", 16, 1, 1, RATE, RATE * 2, 2, 16) + b"data" + struct.pack("<I", len(body)) + body


def envelope(i, count, attack, fall):
    """Sobe depressa, morre aos poucos e fecha em zero, para não estalar."""
    rise = min(1., i / max(1, attack * RATE))
    return rise * math.exp(-fall * i / count) * min(1., (count - i) / (.008 * RATE))


def steps(track, at, each, notes, seconds, **how):
    for i, name in enumerate(notes.split()):
        if name != "-":
            track.tone(at + i * each, seconds, note(name), **how)


def sounds():
    """Cada som curto: nome -> (para que serve, Track)."""
    made = {}

    def new(name, use, seconds):
        made[name] = (use, Track(seconds))
        return made[name][1]

    t = new("clique", "apertar um botão", .07)
    t.tone(0, .06, 900, 600, shape=PURE, fall=6), t.hiss(0, .015, 6000, .4)
    t = new("escolher", "passar de um botão para outro", .06)
    t.tone(0, .055, 620, 700, .8, PURE, 5)
    t = new("voltar", "fechar uma tela", .14)
    t.tone(0, .07, note("e5"), shape=SOFT), t.tone(.05, .09, note("b4"), shape=SOFT)
    t = new("acerto", "resposta certa ou jogada boa", .4)
    steps(t, 0, .08, "e5 b5", .3, shape=BELL)
    t = new("erro", "jogada que não vale", .32)
    t.tone(0, .13, 185, 170, shape=REED, fall=2), t.tone(.14, .17, 145, 130, shape=REED, fall=3)
    t = new("pulo", "o herói salta", .22)
    t.tone(0, .21, 260, 720, shape=REED, fall=3)
    t = new("pulo-duplo", "o segundo salto, no ar", .25)
    t.tone(0, .11, 380, 800, .8, REED, 3), t.tone(.08, .16, 520, 1150, shape=REED, fall=3)
    t = new("pouso", "o herói toca o chão", .16)
    t.tone(0, .12, 130, 60, shape=PURE, fall=5), t.hiss(0, .12, 900, .8, seed=2)
    t = new("moeda", "pegar uma moeda", .42)
    t.tone(0, .08, note("b5"), shape=REED, fall=1), t.tone(.07, .34, note("e6"), shape=REED, fall=5)
    t = new("passo-1", "o pé na terra", .1)
    t.hiss(0, .09, 1300, fall=7, high=150, seed=3), t.tone(0, .05, 110, 70, .5, PURE)
    t = new("passo-2", "o outro pé, para alternar com o primeiro", .1)
    t.hiss(0, .085, 1000, fall=7, high=120, seed=4), t.tone(0, .05, 95, 62, .5, PURE)
    t = new("vitoria", "ganhar a partida ou a fase", 1.75)
    steps(t, 0, .13, "c5 e5 g5 c6 - g5 c6", .28, shape=REED, fall=3, force=.8)
    steps(t, .78, 0, "c5 e5 g5 c6", .95, shape=SOFT, fall=4, force=.7)
    t = new("derrota", "perder a partida ou a vida", 1.5)
    steps(t, 0, .24, "g4 f#4 f4", .26, shape=REED, fall=2)
    t.tone(.72, .75, note("e4"), note("e3"), shape=REED, fall=3, shake=6)
    t = new("carta", "pôr uma carta na mesa", .13)
    t.hiss(0, .07, 5500, .7, 3, .02, 900, 5), t.hiss(.05, .07, 2200, 1, 6, high=150, seed=6)
    t = new("embaralhar", "embaralhar o baralho", .85)
    for i in range(22):
        t.hiss(.03 * i + .002 * (i % 3), .05, 4800, .4 + .6 * math.sin(math.pi * (i + 1) / 23), 6, .004, 800, 10 + i)
    t.hiss(.72, .1, 2200, 1.2, 6, high=150, seed=40)
    t = new("pedra", "pôr uma pedra de dominó na mesa", .15)
    t.tone(0, .09, 1750, 1600, .7, BELL, 9, .001), t.tone(0, .12, 330, 240, 1, PURE, 7, .001), t.hiss(0, .03, 7000, .8, seed=7)
    t = new("peca", "mover uma peça no tabuleiro", .13)
    t.tone(0, .1, 420, 300, 1, SOFT, 8, .001), t.hiss(0, .04, 3000, .7, seed=8)
    t = new("captura", "tomar uma peça", .26)
    t.tone(0, .08, 420, 300, .8, SOFT, 8, .001), t.hiss(0, .04, 3000, .6, seed=9), t.tone(.09, .15, 300, 170, 1, SOFT, 6, .001), t.hiss(.09, .05, 2400, .9, seed=10)
    t = new("golpe", "a espada corta o ar", .22)
    t.hiss(0, .2, 900, 1, 2, .07, 400, 11, end=5200)
    t = new("pancada", "o golpe acerta", .22)
    t.hiss(0, .12, 2600, 1, 6, seed=12), t.tone(0, .2, 210, 65, 1.1, SOFT, 5, .001)
    t = new("machuca", "o herói se fere", .3)
    t.tone(0, .28, 520, 160, shape=REED, fall=3, shake=22), t.hiss(0, .08, 3000, .5, seed=13)
    t = new("explosao", "a bomba ou o inimigo estoura", .9)
    t.hiss(0, .88, 2600, 1.4, 4, seed=14, end=200), t.tone(0, .5, 110, 35, .9, PURE, 4)
    t = new("empurrar", "a caixa arrasta no chão", .3)
    t.hiss(0, .29, 650, 1, 1.2, .03, 90, 15), t.tone(0, .28, 78, 84, .25, REED, 1.5, .03, 18)
    t = new("porta", "a porta abre", .5)
    t.tone(0, .36, 170, 310, .35, REED, 1, .05, 27), t.hiss(.34, .14, 1100, 1, 7, seed=16), t.tone(.34, .14, 120, 70, 1, PURE)
    t = new("poder", "ganhar uma habilidade ou uma vida", .8)
    steps(t, 0, .06, "c5 e5 g5 b5 c6 e6 g6", .3, shape=BELL, fall=4)
    t = new("salvar", "a partida foi guardada", .6)
    steps(t, 0, .1, "g5 d6 g6", .36, shape=SOFT, fall=5)
    t = new("aviso", "algo pede atenção", .42)
    steps(t, 0, .17, "a5 a5", .2, shape=BELL, fall=3)
    t = new("tempo", "o relógio está no fim", .08)
    t.tone(0, .07, 1250, 1150, shape=PURE, fall=8, attack=.001)
    return made


def drum(track, at, kind, force, seed):
    if kind == "x":                                         # bumbo
        track.tone(at, .16, 120, 45, force * 1.3, PURE, 5, .002)
    elif kind == "o":                                       # caixa
        track.hiss(at, .12, 5000, force * .7, 6, high=700, seed=seed), track.tone(at, .07, 210, 150, force * .5, PURE)
    elif kind == ".":                                       # chimbal
        track.hiss(at, .04, 9000, force * .35, 6, high=4000, seed=seed)


def song(beat, chords, tune, bass, beats, lead, guitar):
    """Monta a música: um acorde por compasso de quatro tempos, a melodia em meios tempos ("-" segura, "." cala), o baixo e a bateria."""
    each = round(beat * RATE) / RATE                        # o tempo cai em amostra inteira: a volta fecha certinho
    track = Track(each * 4 * len(chords), loop=True)
    for bar, chord in enumerate(chords):
        names = chord.split()
        for i, place in enumerate(bass):
            track.tone((bar * 4 + place) * each, each * .9, note(names[0][:-1] + "2") * (1.5 if i % 2 else 1), force=.55, shape=SOFT, fall=2.5)
        for half in range(8):
            track.tone((bar * 4 + half / 2) * each, each * 1.1, note(names[(0, 1, 2, 1)[half % 4]]), force=.2, shape=guitar, fall=5)
        for quarter, kind in enumerate(beats):
            if kind != " ":
                drum(track, (bar * 4 + quarter / 4) * each, kind, .5, bar * 16 + quarter + 1)
    line = tune.split()
    if len(line) != 8 * len(chords):
        raise ValueError(f"a melodia tem {len(line)} meios tempos, e os acordes pedem {8 * len(chords)}")
    for i, name in enumerate(line):
        if name in "-.":
            continue
        held = 1
        while i + held < len(line) and line[i + held] == "-":
            held += 1
        track.tone(i * each / 2, each / 2 * held * 1.05, note(name), force=.5, shape=lead, fall=2, attack=.012, shake=5 if held > 2 else 0)
    return track


def songs():
    """As duas músicas: nome -> (para que serve, Track)."""
    calm = song(.56, ("c4 e4 g4", "a3 c4 e4", "f3 a3 c4", "g3 b3 d4", "c4 e4 g4", "e3 g3 b3", "f3 a3 c4", "g3 b3 d4"),
                "e5 - g5 - e5 d5 c5 -  a4 - c5 - e5 - d5 c5  f5 - e5 c5 a4 - c5 -  d5 - - - b4 - g4 -  "
                "e5 - g5 - c6 b5 g5 -  b5 - g5 e5 g5 - e5 -  f5 e5 d5 c5 a4 - c5 d5  d5 - b4 - g4 - . .",
                (0, 2), "x   .   o   .   ", SOFT, PLUCK)
    brave = song(.4, ("a3 c4 e4", "a3 c4 e4", "f3 a3 c4", "g3 b3 d4", "a3 c4 e4", "c4 e4 g4", "f3 a3 c4", "e3 g#3 b3") + ("d4 f4 a4", "a3 c4 e4", "e3 g#3 b3", "a3 c4 e4"),
                 "a4 - a4 c5 e5 - d5 c5  b4 c5 a4 - - - e4 g4  a4 - c5 - f5 - e5 c5  d5 - b4 - g4 - b4 d5  "
                 "e5 - e5 d5 c5 - a4 c5  g5 - e5 - c5 - e5 g5  a5 - f5 - c5 - a4 c5  b4 - - - g#4 - e4 -  "
                 "d5 - f5 - a5 - f5 d5  c5 - e5 - a5 - e5 c5  b4 - d5 - g#5 - e5 d5  c5 b4 a4 - - - . .",
                 (0, 1, 2, 3), "x . o . x x o . ", REED, PLUCK)
    return {"passeio": ("menu, vila e jogo de tabuleiro", calm), "aventura": ("fase, masmorra e batalha", brave)}
