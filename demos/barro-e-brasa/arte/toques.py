# SPDX-License-Identifier: MIT
"""Faz os sons e as músicas do Barro e Brasa, com o sintetizador de arte/gerador/sounds.py, do Ateliê. Mudou aqui? Rode de novo: python3 arte/toques.py
Com `conferir`, não grava: diz o que não é igual ao gravado."""
import sys
from pathlib import Path

GAME = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(GAME.parents[1] / "arte/gerador"))
from sounds import BELL, PLUCK, PURE, REED, SOFT, Track, song, steps  # noqa: E402


def sounds():
    made = {}

    def new(name, seconds):
        made[f"som/{name}.wav"] = (Track(seconds), .7)
        return made[f"som/{name}.wav"][0]

    t = new("clique", .09)
    t.tone(0, .07, 520, 380, shape=PLUCK, fall=6), t.hiss(0, .02, 4000, .3)
    t = new("pulo", .2)
    t.tone(0, .18, 210, 520, shape=SOFT, fall=3), t.hiss(0, .05, 2000, .3, seed=2)
    t = new("vapor", .32)
    t.tone(0, .2, 340, 860, .6, SOFT, 3), t.hiss(0, .3, 5200, .9, 3, .01, 1500, 3, 2400)
    t = new("parede", .2)
    t.hiss(0, .07, 5000, .9, 5, .001, 1200, 4), t.tone(.02, .16, 300, 620, .8, SOFT, 3)
    t = new("queda", .5)
    t.tone(0, .42, 130, 38, 1.2, PURE, 5, .002), t.hiss(0, .3, 900, 1, 5, seed=5)
    t = new("racha", .7)
    for i in range(7):
        t.hiss(.05 * i, .2, 2400 - 220 * i, .9, 6, .002, 200, 20 + i)
    t.tone(0, .4, 95, 40, .9, PURE, 4)
    t = new("golpe", .2)
    t.hiss(0, .18, 1200, 1, 2, .04, 500, 6, 4800), t.tone(0, .12, 700, 300, .25, SOFT, 4)
    t = new("acerta", .2)
    t.hiss(0, .09, 3000, 1, 6, seed=7), t.tone(0, .18, 260, 90, 1, PLUCK, 5, .001)
    t = new("quebra", .35)
    for i, high in enumerate((1900, 2600, 1500, 2200)):
        t.tone(.03 * i, .16, high, high * .9, .4, BELL, 8, .001)
    t.hiss(0, .14, 5000, .9, 6, high=900, seed=8)
    t = new("fere", .34)
    t.tone(0, .3, 480, 150, 1, REED, 3, shake=20), t.hiss(0, .1, 2600, .5, seed=9)
    t = new("apaga", 1.3)
    steps(t, 0, .2, "e4 c4 a3", .26, shape=SOFT, fall=2), t.hiss(.5, .8, 3800, .5, 3, .05, 900, 10, 700)
    t = new("salva", .9)
    steps(t, 0, .1, "c5 g5 c6 e6", .42, shape=BELL, fall=4), t.hiss(0, .4, 1400, .3, 3, .1, 200, 11)
    t = new("achado", 1.3)
    steps(t, 0, .09, "a4 c5 e5 a5 c6 e6 a6", .4, shape=BELL, fall=4), steps(t, .68, 0, "a4 e5 a5", .6, shape=SOFT, fall=3, force=.6)
    t = new("alavanca", .7)
    t.tone(0, .08, 300, 180, .9, PLUCK, 6, .001), t.hiss(.12, .5, 700, .9, 1.5, .03, 90, 12), t.tone(.12, .48, 70, 92, .4, REED, 1.5, .03, 17), t.tone(.6, .1, 120, 60, 1, PURE)
    t = new("cospe", .22)
    t.hiss(0, .12, 1700, .9, 4, .004, 200, 13), t.tone(0, .16, 240, 120, .7, SOFT, 4)
    t = new("puxa", .6)
    t.hiss(0, .58, 500, 1, -1.5, .2, 150, 14, 2600)
    t = new("sopra", .7)
    t.hiss(0, .66, 3000, 1.2, 3, .01, 250, 15, 700), t.tone(0, .4, 90, 60, .5, REED, 3)
    t = new("salta", .35)
    t.tone(0, .32, 90, 240, 1, REED, 2), t.hiss(0, .2, 1200, .6, 4, seed=16)
    t = new("tomba", .6)
    t.tone(0, .5, 110, 32, 1.3, PURE, 5, .002), t.hiss(0, .4, 700, 1.1, 5, seed=17)
    t = new("vence", 2.2)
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
    return {f"musicas/{name}.wav": (track, .5) for name, track in (("barreiro", clay), ("cisterna", water), ("fornalha", fire), ("chefe", boss))}


if __name__ == "__main__":
    wrong = []
    for name, (track, peak) in (sounds() | songs()).items():
        if sys.argv[1:] != ["conferir"]:
            (GAME / name).parent.mkdir(exist_ok=True)
            (GAME / name).write_bytes(track.wav(peak))
        elif not (GAME / name).exists() or (GAME / name).read_bytes() != track.wav(peak):
            wrong.append(f"{name}: falta, ou não é o que arte/toques.py faz")
    sys.exit("\n".join(wrong) or None)
