# SPDX-License-Identifier: MIT
"""O tabuleiro de oito por oito, com as letras e os números na beira, e as marcas que vão nas casas. Igual em demos/damas e em demos/xadrez; as cores vêm de pintar.py.

Tudo é pintado com o dobro do tamanho que tem na cena, para continuar nítido numa tela grande.
"""
import math

from pincel import Picture, backwards, box, circle, line

CELL, EDGE = 160, 48                                         # a casa e a beira, na imagem; na cena, a metade, como em scripts/tabuleiro.lua
SIDE = 8 * CELL + 2 * EDGE


def arc(x, y, radius, start, end, tall=None):
    """Um pedaço de círculo, em graus, para `line`."""
    return [(x + radius * math.cos(math.radians(start + (end - start) * i / 12)), y + (tall or radius) * math.sin(math.radians(start + (end - start) * i / 12))) for i in range(13)]


# Cada sinal em traços, numa caixa de 4 de largura por 6 de altura: y cresce para baixo.
SIGNS = {
    "a": [arc(2, 4, 2, 0, 360), [(4, 2), (4, 6)]], "b": [arc(2, 4, 2, 0, 360), [(0, 0), (0, 6)]], "c": [arc(2.2, 4, 2, 45, 315)],
    "d": [arc(2, 4, 2, 0, 360), [(4, 0), (4, 6)]], "e": [[(.1, 4), (3.9, 4)], arc(2, 4, 2, 0, -310)], "f": [arc(2.8, 1.2, 1.2, 290, 180) + [(1.6, 6)], [(.4, 2.4), (3, 2.4)]],
    "g": [arc(2, 4, 2, 0, 360), [(4, 2), (4, 6)] + arc(2, 6, 2, 0, 140)], "h": [[(0, 0), (0, 6)], arc(2, 4, 2, 180, 360) + [(4, 6)]],
    "1": [[(.9, 1.4), (2.3, 0), (2.3, 6)]], "2": [arc(2, 1.8, 1.8, 190, 380) + [(.2, 6), (4, 6)]], "3": [arc(1.9, 1.5, 1.5, 200, 450), arc(1.9, 4.4, 1.7, 270, 520)],
    "4": [[(3, 6), (3, 0), (0, 4.2), (4, 4.2)]], "5": [[(3.6, 0), (.7, 0), (.4, 2.6)] + arc(1.9, 4, 2, 225, 510)], "6": [[(3, 0), (.5, 3)], arc(2, 4.1, 1.9, 0, 360)],
    "7": [[(.2, 0), (3.9, 0), (1.5, 6)]], "8": [arc(2, 1.5, 1.5, 0, 360), arc(2, 4.5, 1.6, 0, 360)],
}


def sign(p, text, x, y, size, color):
    """Escreve um sinal com o meio em x, y."""
    scale = size / 6
    for stroke in SIGNS[text]:
        p.fill(line([(x + (a - 2) * scale, y + (b - 3) * scale) for a, b in stroke], size * .15), color)


def board(frame, light, dark, letter, turned):
    """`frame`, `light` e `dark` são pares: a cor, e a do veio."""
    p = Picture(SIDE, SIDE)
    p.fill(box(0, 8, SIDE, SIDE - 8, round=26), frame[1]).fill(box(0, 0, SIDE, SIDE - 10, round=26), frame[0])
    p.fill(box(EDGE - 8, EDGE - 8, SIDE - 2 * EDGE + 16, SIDE - 2 * EDGE + 16, round=6), frame[1])
    for row in range(8):
        for column in range(8):
            x, y = EDGE + column * CELL, EDGE + row * CELL
            color, vein = light if (row + column) % 2 == 0 else dark
            p.fill(box(x, y, CELL, CELL), color)
            for k in range(4):                               # o veio da madeira: linhas quase retas, que mudam de casa para casa
                at = y + 18 + k * 40 + 11 * math.sin(row * 5 + column * 3 + k * 2)
                p.fill(line([(x + 4 + i * 19, at + 5 * math.sin(i * .7 + row + column * 2 + k)) for i in range(9)], 3), vein, .35)
    for i in range(8):
        name, number = "abcdefgh"[7 - i if turned else i], str(i + 1 if turned else 8 - i)
        at = EDGE + CELL * (i + .5)
        for y in (EDGE / 2 - 5, SIDE - EDGE / 2 - 3):
            sign(p, name, at, y, 22, letter)
        for x in (EDGE / 2 - 3, SIDE - EDGE / 2 + 3):
            sign(p, number, x, at, 22, letter)
    return p


def tint(color, opacity):
    """A casa pintada por cima: o último lance, ou o rei em xeque."""
    return Picture(CELL, CELL).fill(box(0, 0, CELL, CELL), color, opacity)


def ring(color, shade, width=9):
    """A beira da casa: a peça que pode jogar, a escolhida, ou a que se pode tomar."""
    def frame(margin, wide):
        return box(margin, margin, CELL - 2 * margin, CELL - 2 * margin, round=22) + backwards(box(margin + wide, margin + wide, CELL - 2 * (margin + wide), CELL - 2 * (margin + wide), round=max(4, 22 - wide)))
    return Picture(CELL, CELL).fill(frame(5, width + 5), shade, .55).fill(frame(7, width), color)


def dot(color, shade):
    """Para onde a peça pode ir."""
    return Picture(CELL, CELL).fill(circle(80, 80, 27), shade, .55).fill(circle(80, 80, 22), color)
