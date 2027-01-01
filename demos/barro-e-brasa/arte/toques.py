# SPDX-License-Identifier: MIT
"""Os sons e as músicas do Barro e Brasa, feitos por conta com o mesmo sintetizador de arte/gerador/sounds.py."""
from sounds import BELL, PLUCK, PURE, REED, SOFT, Track, song, steps


def sounds():
    made = {}

    def new(name, use, seconds):
        made[f"sons/{name}.wav"] = (Track(seconds), .7, use)
        return made[f"sons/{name}.wav"][0]

    t = new("clique", "apertar um botão", .09)
    t.tone(0, .07, 520, 380, shape=PLUCK, fall=6), t.hiss(0, .02, 4000, .3)
    t = new("pulo", "Moringa pula", .2)
    t.tone(0, .18, 210, 520, shape=SOFT, fall=3), t.hiss(0, .05, 2000, .3, seed=2)
    t = new("vapor", "o segundo pulo, de vapor", .32)
    t.tone(0, .2, 340, 860, .6, SOFT, 3), t.hiss(0, .3, 5200, .9, 3, .01, 1500, 3, 2400)
    t = new("parede", "o pulo na parede", .2)
    t.hiss(0, .07, 5000, .9, 5, .001, 1200, 4), t.tone(.02, .16, 300, 620, .8, SOFT, 3)
    t = new("queda", "o peso bate no chão", .5)
    t.tone(0, .42, 130, 38, 1.2, PURE, 5, .002), t.hiss(0, .3, 900, 1, 5, seed=5)
    t = new("racha", "o chão quebra", .7)
    for i in range(7):
        t.hiss(.05 * i, .2, 2400 - 220 * i, .9, 6, .002, 200, 20 + i)
    t.tone(0, .4, 95, 40, .9, PURE, 4)
    t = new("golpe", "o golpe de brasa corta o ar", .2)
    t.hiss(0, .18, 1200, 1, 2, .04, 500, 6, 4800), t.tone(0, .12, 700, 300, .25, SOFT, 4)
    t = new("acerta", "o golpe acerta", .2)
    t.hiss(0, .09, 3000, 1, 6, seed=7), t.tone(0, .18, 260, 90, 1, PLUCK, 5, .001)
    t = new("quebra", "um jarro ou um bicho de barro se parte", .35)
    for i, high in enumerate((1900, 2600, 1500, 2200)):
        t.tone(.03 * i, .16, high, high * .9, .4, BELL, 8, .001)
    t.hiss(0, .14, 5000, .9, 6, high=900, seed=8)
    t = new("fere", "Moringa se fere", .34)
    t.tone(0, .3, 480, 150, 1, REED, 3, shake=20), t.hiss(0, .1, 2600, .5, seed=9)
    t = new("apaga", "a brasa se apaga", 1.3)
    steps(t, 0, .2, "e4 c4 a3", .26, shape=SOFT, fall=2), t.hiss(.5, .8, 3800, .5, 3, .05, 900, 10, 700)
    t = new("salva", "o forninho guarda a partida", .9)
    steps(t, 0, .1, "c5 g5 c6 e6", .42, shape=BELL, fall=4), t.hiss(0, .4, 1400, .3, 3, .1, 200, 11)
    t = new("achado", "uma habilidade ou um cântaro", 1.3)
    steps(t, 0, .09, "a4 c5 e5 a5 c6 e6 a6", .4, shape=BELL, fall=4), steps(t, .68, 0, "a4 e5 a5", .6, shape=SOFT, fall=3, force=.6)
    t = new("alavanca", "a alavanca vira e a porta abre", .7)
    t.tone(0, .08, 300, 180, .9, PLUCK, 6, .001), t.hiss(.12, .5, 700, .9, 1.5, .03, 90, 12), t.tone(.12, .48, 70, 92, .4, REED, 1.5, .03, 17), t.tone(.6, .1, 120, 60, 1, PURE)
    t = new("cospe", "a Fuligem cospe", .22)
    t.hiss(0, .12, 1700, .9, 4, .004, 200, 13), t.tone(0, .16, 240, 120, .7, SOFT, 4)
    t = new("puxa", "o Fole puxa o ar: lá vem golpe", .6)
    t.hiss(0, .58, 500, 1, -1.5, .2, 150, 14, 2600)
    t = new("sopra", "o Fole sopra", .7)
    t.hiss(0, .66, 3000, 1.2, 3, .01, 250, 15, 700), t.tone(0, .4, 90, 60, .5, REED, 3)
    t = new("salta", "o Fole salta", .35)
    t.tone(0, .32, 90, 240, 1, REED, 2), t.hiss(0, .2, 1200, .6, 4, seed=16)
    t = new("tomba", "o Fole cai no chão", .6)
    t.tone(0, .5, 110, 32, 1.3, PURE, 5, .002), t.hiss(0, .4, 700, 1.1, 5, seed=17)
    t = new("vence", "o Grande Forno acende", 2.2)
    steps(t, 0, .15, "a4 c#5 e5 a5 - e5 a5", .34, shape=PLUCK, fall=3, force=.8), steps(t, 1.05, 0, "a4 c#5 e5 a5 c#6", 1.1, shape=SOFT, fall=3, force=.55), t.hiss(.9, 1.2, 900, .5, 2, .3, 80, 18)
    return made


def songs():
    """Quatro músicas curtas, que repetem sem emenda: uma por área, e a do chefe. A do Barreiro é também a do menu."""
    clay = song(.52, ("a3 c4 e4", "f3 a3 c4", "c4 e4 g4", "g3 b3 d4", "a3 c4 e4", "f3 a3 c4"),
                "a4 - c5 e5 - d5 c5 -  c5 - a4 - f4 - a4 -  g4 - c5 e5 - g5 e5 -  d5 - b4 - g4 - b4 -  a4 - c5 e5 a5 - g5 e5  f5 - e5 c5 a4 - . .", (0, 2), "x     . o   .   ", SOFT, PLUCK)
    water = song(.6, ("d4 f4 a4", "a3 c4 e4", "b3 d4 f4", "g3 b3 d4", "d4 f4 a4", "a3 c4 e4"),
                 "a5 - - f5 - - d5 -  e5 - - c5 - - a4 -  d5 - - f5 - - b4 -  d5 - - - b4 - - -  a5 - - f5 - d5 a4 -  c5 - - e5 - - . .", (0,), ".   .   .   . . ", BELL, SOFT)
    fire = song(.44, ("e3 g3 b3", "e3 g3 b3", "c4 e4 g4", "d4 f#4 a4", "e3 g3 b3", "a3 c4 e4", "b3 d4 f#4", "e3 g3 b3"),
                "e4 - e4 g4 b4 - a4 g4  f#4 - g4 - e4 - - -  g4 - g4 c5 e5 - d5 c5  d5 - a4 - f#4 - a4 -  b4 - e5 - d5 - b4 -  c5 - b4 a4 - - e4 -  f#4 - a4 - b4 - d5 -  b4 - - - - - . .", (0, 1.5, 2), "x  .o . x . o  .", PLUCK, REED)
    boss = song(.33, ("a3 c4 e4", "a3 c4 e4", "a#3 d4 f4", "a3 c4 e4", "d4 f4 a4", "a3 c4 e4", "e3 g#3 b3", "e3 g#3 b3"),
                "a4 a4 - a4 c5 - b4 a4  a4 a4 - a4 e5 - d5 c5  a#4 a#4 - d5 f5 - d5 a#4  a4 - e5 - c5 - a4 -  d5 d5 - f5 a5 - f5 d5  c5 c5 - e5 a5 - e5 c5  b4 - g#4 - e4 - g#4 b4  d5 - b4 - g#4 - . .", (0, 1, 2, 3), "x .xo . x .xo o ", REED, PLUCK)
    return {f"musicas/{name}.wav": (track, .5, use) for name, track, use in (
        ("barreiro", clay, "o menu e o Barreiro"), ("cisterna", water, "a Cisterna"), ("fornalha", fire, "a Fornalha"), ("chefe", boss, "a luta com o Fole"))}


def everything():
    return sounds() | songs()
