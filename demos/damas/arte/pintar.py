# SPDX-License-Identifier: MIT
"""Pinta as imagens das damas. Mudou aqui? Rode de novo: python3 arte/pintar.py"""
import math
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path[:0] = [str(HERE.parent / "comum"), str(HERE)]
sys.dont_write_bytecode = True
from pincel import Picture, backwards, box, circle, line, polygon  # noqa: E402
import tabuleiro  # noqa: E402

FRAME, LIGHT, DARK = (0x5B3A29, 0x3A2419), (0xEBD3A6, 0xD2B27E), (0x94603C, 0x7B4C2D)
# De cada cor: a face, a face iluminada, o sulco, a beira e o lado da pedra, de cima para baixo na luz.
WHITE = (0xF6EBD3, 0xFFFAEC, 0xCDB68C, 0xE2D1AE, 0xA68F69)
BLACK = (0x2E3440, 0x465064, 0x151920, 0x3B4454, 0x10131A)
GOLD = (0xF2B632, 0xFFE08A, 0x8A5A12)


def table():
    """O fundo: couro verde-escuro, mais claro no meio. A cena o estica."""
    def paint(x, y):
        light = 1 - min(1, math.hypot(x - 127.5, y - 127.5) / 110) * .5
        return 0x2C * light, 0x50 * light, 0x4A * light
    return Picture(256, 256).each(paint)


def focus():
    """Um canto do foco; a mesa gira os outros três."""
    corner = [(13, 31), (13, 13), (31, 13)]
    return Picture(40, 40).fill(line(corner, 11), 0x10201E, .8).fill(line(corner, 6), 0x7FE3FF)


def disc(p, y, colors):
    """Uma pedra deitada, vista um pouco de cima: o lado, a beira, a face e dois sulcos."""
    face, lit, groove, edge, side = colors
    p.fill(circle(80, y + 11, 61, 57), side).fill(box(19, y, 122, 11), side)
    p.fill(circle(80, y, 61, 57), edge).fill(circle(80, y - 1, 56, 52), face)
    for radius in (47, 31):
        p.fill(circle(80, y, radius, radius * .93) + backwards(circle(80, y, radius - 5, (radius - 5) * .93)), groove)
    p.fill(line([(80 + 53 * math.cos(a), y - 1 + 49 * math.sin(a)) for a in (math.radians(200 + i * 5) for i in range(17))], 4), lit)


def man(colors):
    p = Picture(160, 160).fill(circle(83, 97, 64, 57), 0x1C0F08, .35)
    disc(p, 77, colors)
    return p


def king(colors):
    """A dama: duas pedras empilhadas, com uma coroa."""
    p = Picture(160, 160).fill(circle(84, 105, 65, 54), 0x1C0F08, .4)
    disc(p, 88, colors)
    disc(p, 66, colors)
    crown = polygon((47, 87), (41, 47), (62, 64), (80, 36), (98, 64), (119, 47), (113, 87))
    balls = circle(41, 46, 6) + circle(80, 35, 7) + circle(119, 46, 6)
    wide = line([(47, 87), (41, 47), (62, 64), (80, 36), (98, 64), (119, 47), (113, 87), (47, 87)], 9)
    p.fill(wide + crown + circle(41, 46, 10) + circle(80, 35, 11) + circle(119, 46, 10), GOLD[2])
    p.fill(crown + balls, GOLD[0]).fill(box(50, 76, 60, 7), GOLD[1])
    return p


PICTURES = {
    "fundo.png": table, "foco.png": focus,
    "tabuleiro.png": lambda: tabuleiro.board(FRAME, LIGHT, DARK, 0xE8CFA2, False), "tabuleiro-virado.png": lambda: tabuleiro.board(FRAME, LIGHT, DARK, 0xE8CFA2, True),
    "pedra-branca.png": lambda: man(WHITE), "pedra-preta.png": lambda: man(BLACK), "dama-branca.png": lambda: king(WHITE), "dama-preta.png": lambda: king(BLACK),
    "ultimo.png": lambda: tabuleiro.tint(0xF2D14B, .42), "pode.png": lambda: tabuleiro.ring(0x8FE388, 0x16301A, 7),
    "escolhida.png": lambda: tabuleiro.ring(0xFFD84D, 0x3B2A05, 12), "destino.png": lambda: tabuleiro.dot(0xFFD84D, 0x3B2A05),
}

if __name__ == "__main__":
    for name, paint in PICTURES.items():
        paint().save(HERE / name)
