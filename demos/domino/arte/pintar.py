# SPDX-License-Identifier: MIT
"""Pinta as 28 pedras, o verso delas, quem está à mesa, as marcas e o pano. Mudou aqui? Rode de novo: python3 arte/pintar.py"""
import math
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent / "comum"))
sys.dont_write_bytecode = True
from pincel import Picture, backwards, box, circle, line, polygon  # noqa: E402

LONG, SHORT, EDGE = 168, 84, 4                                # a pedra da mão, deitada, e a beira em volta; as mesmas medidas estão em scripts/jogo.lua
IVORY, INK, GOLD, CORAL = 0xF8F1DF, 0x1E2A33, 0xFFC857, 0xEF7B5E
# Cada número tem a sua cor, todas escuras sobre o marfim: ajuda a achar, e quem não as distingue conta os pontos.
PIPS = {1: 0x1D6FA8, 2: 0x24794A, 3: 0xBE3A2B, 4: 0x6F3E91, 5: 0xA85B08, 6: 0x1E2A33}
PLACES = {
    0: [], 1: [(0, 0)], 2: [(-1, -1), (1, 1)], 3: [(-1, -1), (0, 0), (1, 1)], 4: [(-1, -1), (1, -1), (-1, 1), (1, 1)],
    5: [(-1, -1), (1, -1), (0, 0), (-1, 1), (1, 1)], 6: [(-1, -1), (0, -1), (1, -1), (-1, 1), (0, 1), (1, 1)],
}


def table():
    """O pano verde, mais claro no meio. A cena o estica."""
    def paint(x, y):
        light = 1.12 - min(1, math.hypot(x - 127.5, y - 127.5) / 110) * .62
        return 0x24 * light, 0x5A * light, 0x47 * light
    return Picture(256, 256).each(paint)


def focus():
    """Um canto do foco; a mesa gira os outros três."""
    return Picture(40, 40).fill(line([(14, 34), (14, 14), (34, 14)], 13), 0x12241C, .6).fill(line([(14, 34), (14, 14), (34, 14)], 7), 0xFFFFFF)


def stone(size, face):
    """O corpo da pedra, deitado: sombra em volta, a grossura embaixo e a face. `size` é quanto vale um ponto da pedra grande."""
    picture = Picture(round((LONG + 2 * EDGE) * size), round((SHORT + 2 * EDGE) * size))
    at = lambda x, y, wide, tall, round: box((EDGE + x) * size, (EDGE + y) * size, wide * size, tall * size, round=round * size)  # noqa: E731
    picture.fill(at(-3, -3, LONG + 6, SHORT + 6, 15), 0x07140E, .38)
    picture.fill(at(0, 0, LONG, SHORT, 12), face[1]).fill(at(2.5, 2.5, LONG - 5, SHORT - 5, 10), face[0])
    return picture, at


def tile(first, second, size):
    picture, at = stone(size, (IVORY, 0xC9B998))
    picture.fill(at(LONG / 2 - 1.5, 10, 3, SHORT - 20, 1.5), 0x8B7B5E)
    picture.fill(circle((EDGE + LONG / 2) * size, (EDGE + SHORT / 2) * size, 5 * size), 0xB98A35)
    for half, number in enumerate((first, second)):
        for x, y in PLACES[number]:
            place = (EDGE + SHORT / 2 + half * SHORT + x * 23) * size, (EDGE + SHORT / 2 + y * 23) * size
            picture.fill(circle(*place, 9.6 * size), PIPS[number])
            picture.fill(circle(place[0] - 2.6 * size, place[1] - 2.6 * size, 2.6 * size), 0xFFFFFF, .35)
    return picture


def sheet(size):
    """Uma folha com as 28: a linha é o número maior, e a coluna, o menor."""
    wide, tall = round((LONG + 2 * EDGE) * size), round((SHORT + 2 * EDGE) * size)
    picture = Picture(7 * wide, 7 * tall)
    for high in range(7):
        for low in range(high + 1):
            picture.paste(tile(high, low, size), low * wide, high * tall)
    return picture


def back():
    picture, at = stone(.5, (0x2F5D7C, 0x1C3B50))
    picture.fill(at(12, 12, LONG - 24, SHORT - 24, 8), 0x82AFC8, .55).fill(at(16, 16, LONG - 32, SHORT - 32, 6), 0x2F5D7C)
    middle = (EDGE + LONG / 2) * .5, (EDGE + SHORT / 2) * .5
    return picture.fill(polygon((middle[0] - 20, middle[1]), (middle[0], middle[1] - 11), (middle[0] + 20, middle[1]), (middle[0], middle[1] + 11)), 0x82AFC8, .8)


LETTERS = {
    "A": [[(0, 1), (.4, 0), (.8, 1)], [(.16, .64), (.64, .64)]],
    "B": [[(0, 0), (0, 1)], [(0, 0), (.36, 0), (.58, .08), (.64, .24), (.56, .4), (.36, .47), (0, .47)], [(.36, .47), (.64, .56), (.72, .74), (.62, .92), (.36, 1), (0, 1)]],
    "C": [[(.38 + .38 * math.cos(math.radians(a)), .5 + .5 * math.sin(math.radians(a))) for a in range(48, 313, 12)]],
}


def seat(letter, color):
    """Quem está à mesa: a letra do nome, com a cor do lado."""
    picture = Picture(72, 72).fill(circle(36, 37, 34), 0x07140E, .4).fill(circle(36, 36, 31), color).fill(circle(36, 36, 25), INK)
    wide = {"A": .8, "B": .68, "C": .7}[letter]
    for stroke in LETTERS[letter]:
        picture.fill(line([(36 + (x - wide / 2) * 27, 36 + (y - .5) * 27) for x, y in stroke], 5), IVORY)
    return picture


def turn():
    """O anel de quem está na vez."""
    return Picture(92, 92).fill(circle(46, 46, 44) + backwards(circle(46, 46, 37)), 0xFFFFFF)


def knock():
    """Passou: o balão com um traço, que aparece ao lado de quem bateu na mesa."""
    picture = Picture(64, 56).fill(box(2, 2, 60, 42, round=14) + polygon((20, 42), (36, 42), (24, 55)), IVORY)
    return picture.fill(line([(20, 23), (44, 23)], 8), 0xBE3A2B)


def end():
    """Aonde a pedra pode ir, quando serve nas duas pontas."""
    picture = Picture(84, 84)
    picture.fill(circle(42, 42, 40), 0x12241C, .6).fill(circle(42, 42, 40) + backwards(circle(42, 42, 34)), GOLD)
    return picture.fill(line([(42, 26), (42, 58)], 8) + line([(26, 42), (58, 42)], 8), 0xFFFFFF)


def hem():
    """O bordado do pano, acima e abaixo da mesa: só aparece na janela em pé, que tem altura sobrando."""
    picture = Picture(720, 48).fill(line([(0, 6), (720, 6)], 3) + line([(0, 42), (720, 42)], 3), GOLD, .45)
    for x in range(30, 720, 60):
        picture.fill(polygon((x - 18, 24), (x, 13), (x + 18, 24), (x, 35)), GOLD, .55).fill(circle(x + 30, 24, 3.5), IVORY, .5)
    return picture


PICTURES = {
    "fundo.png": table, "foco.png": focus, "pedras.png": lambda: sheet(1), "pedras-da-mesa.png": lambda: sheet(.6), "verso.png": back, "vez.png": turn, "passou.png": knock,
    "ponta.png": end, "bordado.png": hem, **{f"lugar-{letter}-{side}.png".lower(): (lambda letter=letter, color=color: seat(letter, color)) for letter in "ABC" for side, color in (("nos", GOLD), ("eles", CORAL))},
}

if __name__ == "__main__":
    for name, paint in PICTURES.items():
        paint().save(HERE / name)
