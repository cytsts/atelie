# SPDX-License-Identifier: MIT
"""Pinta as imagens do Empurra-caixas: o armazém, as caixas, a pessoa, os cartões das fases e os algarismos. Mudou aqui? Rode de novo: python3 arte/pintar.py"""
import math
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent / "comum"))
sys.dont_write_bytecode = True
from pincel import Picture, backwards, box, circle, line, polygon  # noqa: E402

CELL = 128                                                     # uma casa do desenho; scripts/jogo.lua a encolhe até a fase caber
LIGHT, DARK = 0xFFFFFF, 0x1C2B2E
FLOOR, WALL, WOOD, DONE, STUCK, MARK = 0xE8D9B5, 0x3E6B73, 0xC98443, 0x4FA064, 0x8B7A78, 0xC8443C


def mix(color, other, part):
    return sum(round((color >> shift & 255) * (1 - part) + (other >> shift & 255) * part) << shift for shift in (0, 8, 16))


def table():
    """O fundo: verde-azulado escuro, mais claro no meio. A cena o estica."""
    def paint(x, y):
        light = 1 - min(1, math.hypot(x - 127.5, y - 127.5) / 110) * .5
        return 0x2A * light, 0x4C * light, 0x50 * light
    return Picture(256, 256).each(paint)


def focus():
    """Um canto do foco; a mesa gira os outros três."""
    corner = [(14, 34), (14, 14), (34, 14)]
    return Picture(40, 40).fill(line(corner, 13), DARK, .8).fill(line(corner, 8), 0xFFC94A)


def floor():
    p = Picture(CELL, CELL, mix(FLOOR, DARK, .14))
    return p.fill(box(2, 2, CELL - 4, CELL - 4, round=8), FLOOR)


def wall():
    p = Picture(CELL, CELL, mix(WALL, DARK, .55))
    for x, y, wide in ((3, 3, 74), (83, 3, 42), (3, 66, 42), (51, 66, 74)):
        p.fill(box(x, y, wide, 58, round=9), mix(WALL, DARK, .25)).fill(box(x, y, wide, 50, round=9), mix(WALL, LIGHT, .22)).fill(box(x, y + 4, wide, 46, round=8), WALL)
    return p


def goal():
    """O lugar da caixa: um alvo pintado no chão."""
    p = Picture(CELL, CELL)
    p.fill(box(16, 16, 96, 96, round=18) + backwards(box(27, 27, 74, 74, round=9)), MARK)
    for x, y, wide, tall in ((52, 12, 24, 20), (52, 96, 24, 20), (12, 52, 20, 24), (96, 52, 20, 24)):
        p.fill(box(x, y, wide, tall), FLOOR)
    return p.fill(circle(64, 64, 13), MARK)


def crate(color, sign=None):
    p = Picture(CELL, CELL)
    dark, light = mix(color, DARK, .5), mix(color, LIGHT, .3)
    p.fill(box(9, 16, 112, 108, round=12), DARK, .3)
    p.fill(box(8, 6, 112, 114, round=12), dark).fill(box(8, 6, 112, 106, round=12), light).fill(box(8, 10, 112, 102, round=11), color)
    p.fill(box(24, 26, 80, 70, round=5), mix(color, DARK, .32))
    if sign:
        return sign(p)
    for x in (26, 53, 80):
        p.fill(box(x, 28, 22, 66, round=3), mix(color, LIGHT, .1))
    return p.fill(line([(32, 88), (96, 34)], 15), dark).fill(line([(32, 86), (96, 32)], 13), light)


def check(p):
    """No lugar: verde, com um certo. A forma muda, e não só a cor."""
    return p.fill(line([(42, 64), (58, 80), (88, 44)], 17), mix(DONE, DARK, .55)).fill(line([(42, 61), (58, 77), (88, 41)], 15), LIGHT)


def cross(p):
    """Presa num canto: cinza, com um xis."""
    for ends in ([(46, 43), (82, 79)], [(82, 43), (46, 79)]):
        p.fill(line(ends, 15), 0xFFC94A)
    return p


def person(way):
    """Quem empurra: capacete amarelo e macacão azul. `way` é para onde olha: down, up ou side, que é a direita."""
    skin, suit, hat = 0xC98A5E, 0x2F5FA8, 0xFFC02E
    p = Picture(CELL, CELL)
    p.fill(circle(64, 112, 34, 10), DARK, .3)
    for x in (51, 77):
        p.fill(box(x - 11, 94, 22, 20, round=8), DARK)         # as botas
    p.fill(box(34, 62, 60, 42, round=17), mix(suit, DARK, .35)).fill(box(34, 60, 60, 40, round=17), suit)
    if way == "side":
        p.fill(line([(64, 76), (88, 78)], 15), mix(suit, DARK, .3)).fill(circle(94, 78, 8), skin)
    else:
        for x in (32, 96):
            p.fill(line([(x, 72), (x, 84)], 14), mix(suit, DARK, .3)).fill(circle(x, 90, 8), skin)
    p.fill(circle(64, 44, 31, 29), skin)
    if way != "up":
        for x in ((78, 90) if way == "side" else (53, 75)):
            p.fill(circle(x, 50, 4.5, 6), DARK)
        smile = [(78, 62), (84, 64), (89, 61)] if way == "side" else [(57, 62), (64, 65), (71, 62)]
        p.fill(line(smile, 4), mix(skin, DARK, .55))
    dome = [(64 + 34 * math.cos(math.radians(a)), 40 + 34 * math.sin(math.radians(a))) for a in range(180, 361, 6)]
    p.fill([dome + ([(98, 58), (30, 58)] if way == "up" else [(98, 42), (30, 42)])], hat)
    p.fill(box(57, 5, 14, 34, round=6), mix(hat, LIGHT, .45))
    if way == "down":
        p.fill(box(25, 35, 78, 11, round=5), mix(hat, DARK, .25))
    elif way == "side":
        p.fill(box(34, 35, 82, 11, round=5), mix(hat, DARK, .25))
    return p


def card(color):
    p = Picture(118, 118)
    return p.fill(box(0, 0, 118, 118, round=20), mix(color, DARK, .55)).fill(box(0, 0, 118, 110, round=20), mix(color, LIGHT, .25)).fill(box(0, 4, 118, 106, round=19), color)


def medal():
    """O certo do cartão da fase feita."""
    return Picture(36, 36).fill(circle(18, 18, 17), LIGHT).fill(line([(10, 18), (16, 24), (26, 12)], 6), DONE)


def steps():
    """Duas pegadas: a conta de passos."""
    p = Picture(40, 40)
    for x, y in ((12, 23), (28, 13)):
        p.fill(circle(x, y, 6, 9), LIGHT).fill(circle(x, y + 13, 4.5, 4), LIGHT)
    return p


def target():
    """Onde se tocou, enquanto a pessoa anda até lá."""
    return Picture(CELL, CELL).fill(circle(64, 64, 34) + backwards(circle(64, 64, 24)), 0x2F5FA8, .75)


def arrow(turn):
    """Um botão de direção. `turn` conta quartos de volta a partir da direita."""
    def place(x, y):
        for _ in range(turn):
            x, y = -y, x
        return 75 + x, 72 + y
    p = card_like(150)
    return p.fill(polygon(*(place(x, y) for x, y in ((36, 0), (-20, -38), (-20, 38)))), LIGHT)


def card_like(side):
    p = Picture(side, side)
    return p.fill(box(3, 3, side - 6, side - 6, round=26), mix(WALL, DARK, .6)).fill(box(3, 3, side - 6, side - 15, round=26), mix(WALL, LIGHT, .3)).fill(box(3, 7, side - 6, side - 19, round=25), WALL)


# ---- algarismos: traços numa caixa de 0,6 de largura por 1 de altura ----
def arc(x, y, wide, tall, start, end):
    """Os pontos de um pedaço de elipse, em graus: 0 é a direita, e 90, embaixo."""
    count = max(4, int(abs(end - start) / 12))
    turns = [math.radians(start + (end - start) * i / count) for i in range(count + 1)]
    return [(x + wide * math.cos(a), y + tall * math.sin(a)) for a in turns]


SIX = [[(.46, 0), (.27, .17), (.11, .38), (.02, .6)], arc(.3, .69, .29, .31, 180, 540)]
DIGITS = (
    [arc(.3, .5, .29, .5, 0, 360)],
    [[(.1, .2), (.34, 0), (.34, 1)]],
    [arc(.3, .29, .28, .29, 195, 385) + [(.02, 1), (.6, 1)]],
    [arc(.28, .26, .26, .26, 205, 450), arc(.28, .74, .31, .26, 270, 515)],
    [[(.44, 1), (.44, 0), (0, .7), (.62, .7)]],
    [[(.54, 0), (.1, 0), (.06, .44)] + arc(.27, .68, .32, .32, 228, 505)],
    SIX,
    [[(.02, 0), (.6, 0), (.22, 1)]],
    [arc(.3, .25, .24, .25, 0, 360), arc(.3, .74, .3, .26, 0, 360)],
    [[(.6 - x, 1 - y) for x, y in stroke] for stroke in SIX],
)


def digits():
    """Os dez, lado a lado, cada um em 44 por 64."""
    p = Picture(440, 64)
    for value, strokes in enumerate(DIGITS):
        for stroke in strokes:
            p.fill(line([(value * 44 + 8 + x * 46, 9 + y * 46) for x, y in stroke], 11), LIGHT)
    return p


PICTURES = {
    "fundo.png": table, "foco.png": focus, "chao.png": floor, "parede.png": wall, "lugar.png": goal, "alvo.png": target,
    "caixa.png": lambda: crate(WOOD), "caixa-no-lugar.png": lambda: crate(DONE, check), "caixa-presa.png": lambda: crate(STUCK, cross),
    "pessoa-baixo.png": lambda: person("down"), "pessoa-cima.png": lambda: person("up"), "pessoa-lado.png": lambda: person("side"),
    "cartao.png": lambda: card(WALL), "cartao-feito.png": lambda: card(DONE), "feita.png": medal, "passos.png": steps, "algarismos.png": digits,
    "seta-direita.png": lambda: arrow(0), "seta-baixo.png": lambda: arrow(1), "seta-esquerda.png": lambda: arrow(2), "seta-cima.png": lambda: arrow(3),
}

if __name__ == "__main__":
    for name, paint in PICTURES.items():
        paint().save(HERE / name)
