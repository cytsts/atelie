# SPDX-License-Identifier: MIT
"""Pinta as imagens do jogo da velha. Mudou aqui? Rode de novo: python3 arte/pintar.py"""
import math
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent / "comum"))
sys.dont_write_bytecode = True
from pincel import Picture, backwards, box, circle, line  # noqa: E402

PAPER, EDGE, GROOVE = 0xF4E9D2, 0xD9C7A3, 0xC9B48A
CROSS, RING = (0xD1495B, 0xA83245), (0x2E7D8C, 0x1F5B68)      # a cor, e a da sombra de baixo
BOARD, CELL, GAP = 620, 180, 14                                # em pontos: as mesmas medidas estão em scripts/jogo.lua


def table():
    """O fundo: azul da noite, mais claro no meio. A cena o estica."""
    def paint(x, y):
        light = 1 - min(1, math.hypot(x - 127.5, y - 127.5) / 100) * .5
        return 0x3A * light, 0x45 * light, 0x66 * light
    return Picture(256, 256).each(paint)


def focus():
    """Um canto do foco; a mesa gira os outros três."""
    corner = [(14, 34), (14, 14), (34, 14)]
    return Picture(40, 40).fill(line(corner, 13), 0x2B3350, .7).fill(line(corner, 8), 0xF2A541)


def board():
    """O papel, com as nove casas um pouco fundas."""
    p = Picture(BOARD, BOARD)
    p.fill(box(6, 12, BOARD - 12, BOARD - 14, round=36), 0x1A2036, .45)
    p.fill(box(6, 4, BOARD - 12, BOARD - 16, round=36), EDGE).fill(box(6, 4, BOARD - 12, BOARD - 24, round=36), PAPER)
    first = BOARD / 2 - 1.5 * CELL - GAP
    for row in range(3):
        for column in range(3):
            x, y = first + column * (CELL + GAP), first + row * (CELL + GAP)
            p.fill(box(x, y, CELL, CELL, round=22), GROOVE).fill(box(x, y + 5, CELL, CELL - 5, round=20), 0xFBF4E4)
    return p


def lit():
    """A casa da linha que ganhou."""
    return Picture(CELL, CELL).fill(box(0, 0, CELL, CELL, round=22), 0xE3A93B).fill(box(0, 5, CELL, CELL - 5, round=20), 0xFFDF8E)


def cross():
    p = Picture(150, 150)
    for (color, drop) in ((CROSS[1], 7), (CROSS[0], 0)):
        for ends in ([(33, 31), (117, 115)], [(117, 31), (33, 115)]):
            p.fill(line([(x, y + drop) for x, y in ends], 27), color)
    return p


def ring():
    p = Picture(150, 150)
    for (color, drop) in ((RING[1], 7), (RING[0], 0)):
        p.fill(circle(75, 73 + drop, 58) + backwards(circle(75, 73 + drop, 32)), color)
    return p


PICTURES = {"fundo.png": table, "foco.png": focus, "tabuleiro.png": board, "casa-da-linha.png": lit, "xis.png": cross, "bola.png": ring}

if __name__ == "__main__":
    for name, paint in PICTURES.items():
        paint().save(HERE / name)
