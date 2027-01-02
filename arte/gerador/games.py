# SPDX-License-Identifier: MIT
"""As peças de mesa: damas, xadrez e os tabuleiros, o baralho e o dominó."""
import math

from draw import Canvas, blob, curve, line, moved, oval, poly, rect, sheet, star
from letters import Font

# --- damas e xadrez

PIECE = 96
CHESS = ("peao", "torre", "cavalo", "bispo", "dama", "rei")
SIDES = (("cream", "earth2", "white"), ("dusk", "night", "stone2"))   # as claras e as escuras: cor, sombra e luz


def checker(side, crowned):
    body, dark, pale = SIDES[side] if side == 0 else ("red1", "red0", "red2")
    c = Canvas(PIECE, PIECE)
    c.fill(oval(48, 56, 36, 33), "ink", .25)
    c.draw(oval(48, 52, 34, 33), dark)
    c.draw(oval(48, 45, 34, 33), body, light=pale, line_=3)
    c.fill(line(oval(48, 45, 24, 23)[0], 3, closed=True), dark)
    for turn in range(0, 360, 30):
        a = math.radians(turn)
        c.fill(line([(48 + 28 * math.cos(a), 45 + 27 * math.sin(a)), (48 + 31 * math.cos(a), 45 + 30 * math.sin(a))], 2.5), dark)
    if crowned:
        c.draw(poly((34, 55), (31, 36), (40, 43), (48, 32), (56, 43), (65, 36), (62, 55)), "gold1", "gold0", "gold2", line_=2.6)
    return c


def chessman(side, kind):
    body, dark, pale = SIDES[side]
    c = Canvas(PIECE, PIECE)
    draw = lambda shape, line_=3.2: c.draw(shape, body, dark, pale, line_=line_, away=(4, 3))
    c.fill(oval(48, 85, 31, 7), "ink", .25)
    stem = lambda top, wide: blob((48 - wide, top), (48 + wide, top), (48 + wide + 2, top + (76 - top) * .55), (67, 76), (48, 79), (29, 76), (48 - wide - 2, top + (76 - top) * .55), smooth=8)
    if kind == "peao":
        draw(stem(46, 7))
        draw(rect(33, 42, 30, 8, 4))
        draw(oval(48, 31, 14, 14))
    elif kind == "torre":
        draw(poly((33, 36), (63, 36), (65, 77), (31, 77)))
        draw(poly((27, 16), (37, 16), (37, 23), (43, 23), (43, 16), (53, 16), (53, 23), (59, 23), (59, 16), (69, 16), (69, 32), (62, 40), (34, 40), (27, 32)))
    elif kind == "bispo":
        draw(stem(50, 7))
        draw(rect(33, 48, 30, 8, 4))
        draw(blob((48, 15), (59, 29), (60, 41), (48, 49), (36, 41), (37, 29), smooth=8))
        c.fill(line([(50, 32), (57, 24)], 4), "ink")
        draw(oval(48, 13, 5))
    elif kind == "cavalo":
        draw(blob((36, 78), (36, 64), (45, 52), (44, 48), (34, 51), (25, 53), (21, 46), (29, 34), (34, 24), (40, 18), (42, 10), (49, 16), (62, 23), (70, 40), (69, 60), (65, 78), smooth=8))
        c.fill(line(curve((52, 21), (60, 29), (63, 42), (61, 56)), 3.5), dark)
        c.fill(oval(39, 31, 3.2, 3.8), "ink")
        c.fill(oval(27, 46, 1.8), "ink")
    elif kind == "dama":
        draw(stem(46, 8))
        draw(poly((34, 47), (24, 21), (36, 32), (40, 14), (48, 29), (56, 14), (60, 32), (72, 21), (62, 47)))
        draw(rect(32, 45, 32, 8, 4))
        for x, y in ((24, 19), (40, 12), (56, 12), (72, 19)):
            c.draw(oval(x, y, 4), "gold1", "gold0", line_=2.4)
    else:
        draw(stem(46, 8))
        c.draw(rect(44.5, 5, 7, 22, 1.5), "gold1", "gold0", line_=2.6)
        c.draw(rect(38, 10.5, 20, 7, 1.5), "gold1", "gold0", line_=2.6)
        c.fill(rect(44.5, 6, 7, 20), "gold1")
        draw(blob((48, 26), (60, 22), (69, 30), (63, 46), (48, 48), (33, 46), (27, 30), (36, 22), smooth=8))
        draw(rect(32, 45, 32, 8, 4))
    draw(rect(25, 73, 46, 12, 5))
    return c


def pieces():
    """Duas fileiras, claras e escuras: pedra e dama do jogo de damas, e as seis do xadrez, na ordem de CHESS."""
    return sheet([draw for side in (0, 1) for draw in (checker(side, False), checker(side, True), *(chessman(side, kind) for kind in CHESS))], 8)


def board(light, dark, frame, edge):
    """Oito por oito casas de 96, com moldura de 32. A casa de baixo à esquerda é escura, como pede a regra."""
    c = Canvas(832, 832)
    c.fill(rect(0, 0, 832, 832, 14), "ink")
    c.fill(rect(4, 4, 824, 824, 11), frame)
    c.fill(rect(4, 4, 824, 6, 3), edge, .6)
    c.fill(rect(28, 28, 776, 776, 3), "ink")
    for y in range(8):
        for x in range(8):
            c.fill(rect(32 + 96 * x, 32 + 96 * y, 96, 96), light if (x + y) % 2 == 0 else dark)
    font = Font()
    for i in range(8):
        for shape in (font.text("abcdefgh"[i], 80 + 96 * i, 822, 22), font.text("87654321"[i], 16, 88 + 96 * i, 22)):
            c.fill(shape, "cream")
    return c


# --- baralho

CARD = (160, 224)
SUITS = ("copas", "ouros", "paus", "espadas")
FACES = ("A", "2", "3", "4", "5", "6", "7", "8", "9", "10", "J", "Q", "K")


def suit(kind, x, y, size, turn=0):
    """O naipe, com o meio em (x, y) e `size` de altura."""
    if kind == "copas":
        shape = blob((0, -.27), (.13, -.45), (.34, -.46), (.47, -.27), (.42, -.02), (.2, .28), (0, .5), (-.2, .28), (-.42, -.02), (-.47, -.27), (-.34, -.46), (-.13, -.45))
    elif kind == "ouros":
        shape = poly((0, -.52), (.15, -.25), (.38, 0), (.15, .25), (0, .52), (-.15, .25), (-.38, 0), (-.15, -.25))
    elif kind == "paus":
        shape = moved(oval(0, -25, 22.5) + oval(-25, 10, 22.5) + oval(25, 10, 22.5) + oval(0, 0, 14), scale=.01) + poly((-.05, 0), (.05, 0), (.07, .3), (.17, .48), (-.17, .48), (-.07, .3))
    else:
        shape = blob((0, -.52), (.2, -.24), (.42, .02), (.4, .22), (.24, .31), (.07, .2), (-.07, .2), (-.24, .31), (-.4, .22), (-.42, .02), (-.2, -.24)) + poly((-.05, .1), (.05, .1), (.07, .3), (.17, .49), (-.17, .49), (-.07, .3))
    return moved(shape, x, y, size, turn)


PIPS = {2: ((1, 0), (1, 6)), 3: ((1, 0), (1, 3), (1, 6)), 4: ((0, 0), (2, 0), (0, 6), (2, 6)), 5: ((0, 0), (2, 0), (1, 3), (0, 6), (2, 6)),
        6: ((0, 0), (2, 0), (0, 3), (2, 3), (0, 6), (2, 6)), 7: ((0, 0), (2, 0), (1, 1.5), (0, 3), (2, 3), (0, 6), (2, 6)),
        8: ((0, 0), (2, 0), (1, 1.5), (0, 3), (2, 3), (1, 4.5), (0, 6), (2, 6)),
        9: ((0, 0), (2, 0), (0, 2), (2, 2), (1, 3), (0, 4), (2, 4), (0, 6), (2, 6)),
        10: ((0, 0), (2, 0), (1, 1), (0, 2), (2, 2), (0, 4), (2, 4), (1, 5), (0, 6), (2, 6))}


def blank():
    c = Canvas(*CARD)
    c.fill(rect(1, 1, 158, 222, 15), "ink")
    c.fill(rect(4, 4, 152, 216, 12), "stone3")
    c.fill(rect(4, 4, 152, 213, 12), "white")
    return c


def bold(font, words, x, y, size, width=2.4):
    shape = font.text(words, x, y, size)
    return shape, [part for contour in shape for part in line(contour, width, closed=True)]


def court(c, kind, face):
    """Meia figura na metade de cima do quadro; a outra metade é ela virada."""
    red = kind in ("copas", "ouros")
    cloth, dark, trim = ("red1", "red0", "gold1") if red else ("water0", "night", "gold1")
    hair, hair_dark = {"J": ("gold1", "gold0"), "Q": ("earth1", "earth0"), "K": ("stone3", "stone2")}[face]
    c.fill(rect(36, 32, 88, 160, 6), "ink")
    c.fill(rect(39, 35, 82, 154, 4), "cream")
    half = Canvas(82, 77)
    w = 41
    half.fill(rect(0, 0, 82, 77), "cream")
    for x in range(-60, 90, 16):
        half.fill(line([(x, 80), (x + 60, -4)], 3), "gold2", .6)
    half.draw(blob((w - 42, 90), (w - 32, 61), (w - 13, 53), (w + 13, 53), (w + 32, 61), (w + 42, 90)), cloth, dark)
    half.draw(poly((w - 12, 52), (w + 12, 52), (w + 5, 90), (w - 5, 90)), trim, "gold0", line_=2)
    if face == "Q":
        half.draw(blob((w - 21, 26), (w, 14), (w + 21, 26), (w + 23, 46), (w + 18, 59), (w + 10, 56), (w, 44), (w - 10, 56), (w - 18, 59), (w - 23, 46)), hair, hair_dark)
    if face == "J":
        half.draw(blob((w - 20, 28), (w, 16), (w + 20, 28), (w + 20, 46), (w - 20, 46)), hair, hair_dark)
    half.draw(oval(w, 37, 16, 16), "skin2", "skin1")
    for side in (-1, 1):
        half.fill(oval(w + side * 6.5, 37, 2, 2.8), "ink")
        half.fill(oval(w + side * 10, 43, 2.6, 1.7), "red2", .6)
    if face == "K":
        half.draw(blob((w - 17, 42), (w - 7, 46), (w, 44), (w + 7, 46), (w + 17, 42), (w + 12, 56), (w, 63), (w - 12, 56)), hair, hair_dark, line_=2.4)
    half.fill(line([(w - 3, 48.5), (w + 3, 48.5)] if face == "K" else [(w - 3.5, 46), (w, 47.5), (w + 3.5, 46)], 1.9), "red0")
    if face == "J":
        half.draw(blob((w - 21, 27), (w - 17, 15), (w, 11), (w + 17, 15), (w + 21, 27), (w, 23)), cloth, dark)
        half.draw(blob((w + 9, 17), (w + 18, 5), (w + 30, 5), (w + 25, 14), (w + 14, 21)), "white", "stone2", line_=2.4)
    else:
        if face == "Q":
            half.fill(blob((w - 16, 32), (w - 12, 21), (w, 18), (w + 12, 21), (w + 16, 32), (w, 25)), hair)
        tips = ((-19, 9), (-9, 14), (0, 4), (9, 14), (19, 9)) if face == "K" else ((-16, 10), (-8, 14), (0, 6), (8, 14), (16, 10))
        half.draw(poly((w - 15, 25), *((w + x, y) for x, y in tips), (w + 15, 25)), "gold1", "gold0", "gold2", line_=2.6)
        half.fill(oval(w, 19.5, 2.6), cloth)
    half.fill(suit(kind, 12, 13, 18), "red1" if red else "ink")
    for y in range(77):
        for x in range(82):
            at = (y * 82 + x) * 4
            point = half.data[at:at + 4]
            for px, py in ((39 + x, 35 + y), (120 - x, 188 - y)):
                c.data[(py * c.w + px) * 4:(py * c.w + px) * 4 + 4] = point
    c.fill(rect(39, 111, 82, 2), "ink")
    for sx, sy in ((36, 32), (124, 32), (36, 192), (124, 192)):          # os cantos do quadro voltam a ser redondos
        c.fill(rect(sx - 2, sy - 2, 4, 4), "white")
    c.fill(line(rect(37.5, 33.5, 85, 157, 6)[0], 3, closed=True), "ink")


def card(kind, face, font):
    c = blank()
    color = "red1" if kind in ("copas", "ouros") else "ink"
    words, edge = bold(font, face, 21 if face != "10" else 22.5, 34, 30 if face != "10" else 27)
    corner = [words, edge, suit(kind, 21, 50, 22)]
    for shape in corner:
        c.fill(shape, color)
        c.fill([[(160 - x, 221 - y) for x, y in part] for part in shape], color)
    if face in "JQK":
        court(c, kind, face)
    elif face == "A":
        c.fill(suit(kind, 80, 112, 88), color)
        c.fill(suit(kind, 80, 112, 88 * .62), "red2" if color == "red1" else "dusk", .35)
    else:
        for column, row in PIPS[int(face)]:
            c.fill(suit(kind, 54 + 26 * column, 42 + 23 * row, 32 if int(face) < 9 else 26, 180 if row > 3 else 0), color)
    return c


def joker(font, color, dark):
    c = blank()
    for i, letter in enumerate("CORINGA"):
        for shape in bold(font, letter, 18, 32 + 17 * i, 17, 1.4):
            c.fill(shape, color)
            c.fill([[(160 - x, 221 - y) for x, y in part] for part in shape], color)
    for (x, y), (bx, by), tone in (((40, 84), (62, 66), color), ((120, 84), (98, 66), dark), ((80, 42), (80, 66), "gold1")):
        c.draw(blob((bx - 14, 108), (bx - 8, by), (x, y), (bx + 8, by + 4), (bx + 16, 108)), tone, line_=3)
        c.draw(oval(x, y, 6.5), "gold2", "gold1", line_=2.6)
    c.draw(oval(80, 120, 30, 29), "skin2", "skin1")
    c.draw(rect(48, 92, 64, 12, 6), "gold1", "gold0", line_=2.6)
    for x in (69, 91):
        c.fill(oval(x, 118, 3.6, 5), "ink")
        c.fill(oval(x + 1.2, 116, 1.3), "white")
        c.fill(oval(x + (x - 80) * .6, 128, 5, 3.2), "red2", .7)
    c.fill(line([(68, 131), (74, 136), (80, 137.5), (86, 136), (92, 131)], 3), "red0")
    c.draw(star(80, 172, 20, .5), color, dark, line_=3)
    return c


def back():
    c = blank()
    c.fill(rect(11, 11, 138, 199, 8), "plum0")
    c.inside(rect(11, 11, 138, 199, 8))
    for row in range(-1, 9):
        for column in range(-1, 7):
            x, y = 80 + 28 * (column - 3) + 14 * (row % 2), 110.5 + 28 * (row - 4)
            c.fill(poly((x, y - 11), (x + 11, y), (x, y + 11), (x - 11, y)), "plum1")
            c.fill(oval(x, y, 3.2), "gold2", .8)
    c.clip = None
    c.fill(line(rect(15, 15, 130, 191, 6)[0], 2.4, closed=True), "gold1")
    c.draw(oval(80, 110.5, 30), "plum0", light="plum1", line_=3, ink="gold1")
    c.fill(star(80, 112, 20, .5), "gold1")
    return c


def deck():
    """Treze por fileira, do ás ao rei: copas, ouros, paus e espadas. Na quinta fileira, o verso, o coringa vermelho, o preto e a carta em branco."""
    font = Font()
    return sheet([card(kind, face, font) for kind in SUITS for face in FACES] + [back(), joker(font, "red1", "red0"), joker(font, "dusk", "night"), blank()], 13)


# --- dominó

STONE = (96, 176)
STONES = [(a, b) for a in range(7) for b in range(a, 7)]
DOTS = {0: (), 1: ((0, 0),), 2: ((-1, -1), (1, 1)), 3: ((-1, -1), (0, 0), (1, 1)), 4: ((-1, -1), (1, -1), (-1, 1), (1, 1)),
        5: ((-1, -1), (1, -1), (0, 0), (-1, 1), (1, 1)), 6: ((-1, -1), (1, -1), (-1, 0), (1, 0), (-1, 1), (1, 1))}
DOT_COLORS = ("ink", "water0", "grass0", "red1", "plum1", "gold0", "ink")


def stone(top=None, bottom=None):
    c = Canvas(*STONE)
    c.fill(rect(4, 6, 90, 168, 15), "ink", .25)
    c.fill(rect(3, 2, 90, 169, 15), "ink")
    c.fill(rect(6, 5, 84, 163, 12), "earth2")
    c.fill(rect(6, 5, 84, 157, 12), "cream")
    c.fill(rect(8, 7, 80, 152, 10), "white")
    if top is None:
        c.fill(line(rect(17, 16, 62, 134, 8)[0], 3, closed=True), "earth3")
        c.fill(star(48, 84, 20, .5), "earth3")
        return c
    c.fill(line([(18, 83.5), (78, 83.5)], 3.5), "stone2")
    c.fill(oval(48, 83.5, 4.5), "gold1")
    for value, middle in ((top, 45), (bottom, 122)):
        for x, y in DOTS[value]:
            c.fill(oval(48 + 23 * x, middle + 23 * y, 8.5), DOT_COLORS[value])
            c.fill(oval(45.5 + 23 * x, middle - 2.5 + 23 * y, 2.4), "white", .5)
    return c


def dominoes():
    """As 28 pedras, sete por fileira, na ordem 0-0, 0-1 ... 0-6, 1-1 ... 6-6, e por último o verso."""
    return sheet([stone(a, b) for a, b in STONES] + [stone()], 7)
