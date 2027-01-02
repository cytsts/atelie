# SPDX-License-Identifier: MIT
"""Pinta as 28 pedras, o verso delas, quem está à mesa, as marcas e o pano. Mudou aqui? Rode de novo: python3 arte/pintar.py"""
import math
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent / "comum"))
sys.dont_write_bytecode = True
from pincel import Font, Picture, backwards, box, circle, letters, line, polygon  # noqa: E402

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


# Os três que jogam com a pessoa. Cada retrato é pintado num quadro de 128, e o disco o recorta.
SIDE, DISC, RING = 128, 62, 7                                 # o quadro, o disco e o aro; scripts/jogo.lua o mostra pela metade
NAMES = {"a": "Ana", "b": "Beto", "c": "Caio"}


def bust(picture, skin, shade, shirt, collar):
    """O que os três têm: ombros, gola, pescoço, orelhas e cabeça."""
    picture.fill(circle(64, 128, 46, 34), shirt).fill(circle(64, 98, 17, 12), collar)
    picture.fill(box(54, 76, 20, 24, round=9), shade)
    picture.fill(circle(39, 62, 6, 8) + circle(89, 62, 6, 8), shade)
    return picture.fill(circle(64, 58, 25, 29), skin)


def face(picture, brow, mouth, wide=9):
    """Olhos, sobrancelhas, nariz e um sorriso."""
    for x in (54, 74):
        picture.fill(circle(x, 59, 3.4, 4), INK).fill(circle(x + 1.2, 57.6, 1.2), 0xFFFFFF)
        picture.fill(line([(x - 6, 51), (x, 49), (x + 6, 51)], 2.8), brow)
    picture.fill(line([(64, 62), (62, 68), (65, 69)], 2), mouth, .55)
    return picture.fill(line([(64 + wide * math.cos(a / 8 * math.pi), 72 + 6 * math.sin(a / 8 * math.pi)) for a in range(9)], 2.8), mouth)


def ana():
    """Cabelo cacheado e solto, e brincos."""
    picture, hair = Picture(SIDE, SIDE, 0x3F8F8A), 0x3A2219
    for x, y, radius in ((64, 34, 25), (42, 42, 18), (86, 42, 18), (33, 60, 15), (95, 60, 15), (34, 78, 14), (94, 78, 14), (41, 92, 11), (87, 92, 11)):
        picture.fill(circle(x, y, radius), hair)
    bust(picture, 0xB9774F, 0x965A3A, 0xF2C14E, 0x965A3A)
    for x, y, radius in ((48, 35, 10), (61, 31, 11), (75, 33, 11), (85, 42, 7), (42, 44, 7)):
        picture.fill(circle(x, y, radius), hair)
    picture.fill(circle(38, 74, 4) + circle(90, 74, 4), 0xFFE08A)
    return face(picture, hair, 0x7A2E2A)


def beto():
    """O mais velho: boina e bigode branco."""
    picture = Picture(SIDE, SIDE, 0x4B6FA5)
    picture.fill(circle(41, 50, 7, 11) + circle(87, 50, 7, 11), 0xE4E2DC)
    bust(picture, 0x7C4B32, 0x603722, 0xE9E3D3, 0xC9BFA6)
    face(picture, 0xE4E2DC, 0x45201A, 7)
    picture.fill(circle(56, 69, 9.5, 4.6) + circle(72, 69, 9.5, 4.6), 0xF1EFEA)
    picture.fill(circle(64, 32, 31, 15), 0x8C3B34).fill(line([(39, 41), (64, 37), (89, 41)], 7), 0x6E2B27)
    return picture.fill(circle(64, 18, 3), 0x6E2B27)


def caio():
    """Óculos, barba curta e topete."""
    picture, hair = Picture(SIDE, SIDE, 0x8A5FA0), 0x8A4B22
    bust(picture, 0xF0C29C, 0xD49E78, 0x2F6B4F, 0x24523D)
    beard = [(64 + 25.5 * math.cos(a / 16 * math.pi), 62 + 26.5 * math.sin(a / 16 * math.pi)) for a in range(17)]
    picture.fill([beard + [(46, 65), (54, 66), (64, 64.5), (74, 66), (82, 65)]], hair)
    face(picture, hair, 0xF7E4D4, 7)
    picture.fill(circle(64, 33, 26, 12) + circle(48, 31, 11, 9) + circle(78, 27, 15, 10) + circle(40, 42, 5, 9) + circle(88, 42, 5, 9), hair)
    for x in (53, 75):
        picture.fill(circle(x, 59, 10) + backwards(circle(x, 59, 7.6)), INK)
    return picture.fill(line([(62, 58), (66, 58)], 2.4), INK)


def seat(letter, color):
    """Quem está à mesa: o retrato num disco, com o aro da cor do lado, e o nome embaixo."""
    portrait, shape = {"a": ana, "b": beto, "c": caio}[letter](), Picture(SIDE, SIDE).fill(circle(64, 64, DISC - RING + 1), INK)
    for row, hole in zip(portrait.rows, shape.rows):
        row[3::4] = hole[3::4]
    picture = Picture(SIDE, 148).fill(circle(64, 66, DISC), 0x07140E, .4).fill(circle(64, 64, DISC), color)
    for y, row in enumerate(portrait.rows):                   # por cima do aro, misturando só a beira do recorte
        for x in range(0, SIDE * 4, 4):
            much = row[x + 3] / 255
            if much:
                picture.rows[y][x:x + 3] = bytes(round(new * much + old * (1 - much)) for new, old in zip(row[x:x + 3], picture.rows[y][x:x + 3]))
    picture.fill(box(18, 108, 92, 38, round=19), color).fill(box(22, 112, 84, 30, round=15), INK)
    return picture.fill(letters(NAMES[letter], 64, 135.5, 18, Font(HERE.parents[2] / "motor/fonts/NotoSans-Regular.ttf")), IVORY)


def turn():
    """O anel de quem está na vez."""
    return Picture(148, 148).fill(circle(74, 74, 73) + backwards(circle(74, 74, 61)), 0xFFFFFF)


def knock():
    """Passou: o balão com um traço, que aparece ao lado de quem bateu na mesa."""
    picture = Picture(64, 56).fill(box(2, 2, 60, 42, round=14) + polygon((20, 42), (36, 42), (24, 55)), IVORY)
    return picture.fill(line([(20, 23), (44, 23)], 8), 0xBE3A2B)


def end():
    """Aonde a pedra pode ir, quando serve nas duas pontas."""
    picture = Picture(84, 84)
    picture.fill(circle(42, 42, 40), 0x12241C, .6).fill(circle(42, 42, 40) + backwards(circle(42, 42, 34)), GOLD)
    return picture.fill(line([(42, 26), (42, 58)], 8) + line([(26, 42), (58, 42)], 8), 0xFFFFFF)


def numbers():
    """De 0 a 14, um por pedaço: quantas pedras há no monte."""
    picture, font = Picture(15 * 88, 64), Font(HERE.parents[2] / "motor/fonts/NotoSans-Regular.ttf")
    for number in range(15):
        picture.fill(box(number * 88 + 6, 2, 76, 60, round=30), INK, .85).fill(letters(str(number), number * 88 + 44, 47, 42, font), IVORY)
    return picture


def hem():
    """O bordado do pano, acima e abaixo da mesa: só aparece na janela em pé, que tem altura sobrando."""
    picture = Picture(720, 48).fill(line([(0, 6), (720, 6)], 3) + line([(0, 42), (720, 42)], 3), GOLD, .45)
    for x in range(30, 720, 60):
        picture.fill(polygon((x - 18, 24), (x, 13), (x + 18, 24), (x, 35)), GOLD, .55).fill(circle(x + 30, 24, 3.5), IVORY, .5)
    return picture


PICTURES = {
    "fundo.png": table, "foco.png": focus, "pedras.png": lambda: sheet(1), "pedras-da-mesa.png": lambda: sheet(.6), "verso.png": back, "vez.png": turn, "passou.png": knock,
    "ponta.png": end, "bordado.png": hem, "numeros.png": numbers, **{f"lugar-{letter}-{side}.png": (lambda letter=letter, color=color: seat(letter, color)) for letter in NAMES for side, color in (("nos", GOLD), ("eles", CORAL))},
}

if __name__ == "__main__":
    for name, paint in PICTURES.items():
        paint().save(HERE / name)
