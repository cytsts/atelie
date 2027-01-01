# SPDX-License-Identifier: MIT
"""Pinta as imagens do xadrez. Mudou aqui? Rode de novo: python3 arte/pintar.py"""
import math
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path[:0] = [str(HERE.parent / "comum"), str(HERE)]
sys.dont_write_bytecode = True
from pincel import Picture, box, circle, line, polygon  # noqa: E402
import tabuleiro  # noqa: E402

FRAME, LIGHT, DARK = (0x2C3A4A, 0x1B2530), (0xE6EBE6, 0xCAD4D2), (0x6F93A8, 0x5C7F94)
# De cada cor: a face, a sombra do lado direito, o contorno e o traço de dentro.
WHITE = (0xFFF9EB, 0xDCCFB2, 0x2B2620, 0x6A5D48)
BLACK = (0x4A4F66, 0x2B2E40, 0x0C0D14, 0xB9C0DA)


def table():
    """O fundo: azul de fim de tarde, mais claro no meio. A cena o estica."""
    def paint(x, y):
        light = 1 - min(1, math.hypot(x - 127.5, y - 127.5) / 110) * .5
        return 0x3E * light, 0x3F * light, 0x5E * light
    return Picture(256, 256).each(paint)


def focus():
    """Um canto do foco; a mesa gira os outros três."""
    corner = [(13, 31), (13, 13), (31, 13)]
    return Picture(40, 40).fill(line(corner, 11), 0x2B1607, .8).fill(line(corner, 6), 0xFF9F45)


def smooth(*points, steps=8):
    """Uma curva fechada que passa pelos pontos."""
    shape, n = [], len(points)
    for i in range(n):
        a, b, c, d = points[i - 1], points[i], points[(i + 1) % n], points[(i + 2) % n]
        for k in range(steps):
            t = k / steps
            shape.append(tuple(.5 * (2 * b[j] + (c[j] - a[j]) * t + (2 * a[j] - 5 * b[j] + 4 * c[j] - d[j]) * t * t + (3 * b[j] - a[j] - 3 * c[j] + d[j]) * t ** 3) for j in (0, 1)))
    return [shape]


def both(*half):
    """Os dois lados de uma peça igual à esquerda e à direita: a distância do meio, e a altura, de cima para baixo."""
    return polygon(*[(80 - x, y) for x, y in half], *[(80 + x, y) for x, y in reversed(half)])


def foot():
    return [box(44, 113, 72, 13, round=6), box(36, 124, 88, 17, round=8)]


def piece(colors, parts, details=()):
    """O contorno de todas as partes, depois cada uma: a sombra, e a face, um pouco mais estreita, encostada na luz da esquerda."""
    face, shade, edge, inner = colors
    p = Picture(160, 160).fill(circle(84, 140, 52, 11), 0x101820, .3)
    for part in parts:
        for contour in part:
            p.fill([contour] + line(contour + contour[:1], 9), edge)
    for part in parts:
        for contour in part:
            left = min(x for x, _y in contour)
            p.fill([contour], shade).fill([[(left + (x - left) * .8, y) for x, y in contour]], face)
    for detail in details:
        p.fill(detail, inner)
    return p


def pawn(colors):
    return piece(colors, [both((9, 74), (13, 92), (24, 114)), *foot(), circle(80, 52, 21), box(57, 70, 46, 10, round=5)])


def rook(colors):
    top = polygon((46, 30), (60, 30), (60, 42), (72, 42), (72, 30), (88, 30), (88, 42), (100, 42), (100, 30), (114, 30), (114, 58), (104, 66), (56, 66), (46, 58))
    return piece(colors, [both((21, 66), (23, 92), (29, 114)), *foot(), top], [line([(62, 74), (98, 74)], 4)])


def knight(colors):
    head = smooth((50, 114), (54, 100), (66, 88), (73, 77), (62, 79), (50, 90), (39, 88), (33, 77), (42, 62), (51, 49), (58, 36), (63, 17), (75, 29), (96, 38), (110, 60), (114, 88), (112, 114))
    mane = [line([(86, 42), (98, 58), (103, 80), (103, 102)], 5), line([(78, 50), (88, 64), (92, 82)], 4)]
    return piece(colors, [head, *foot()], [circle(63, 52, 5), circle(42, 77, 3), *mane])


def bishop(colors):
    hat = smooth((80, 28), (97, 46), (104, 66), (96, 84), (80, 88), (64, 84), (56, 66), (63, 46))
    return piece(colors, [both((15, 88), (17, 100), (27, 114)), *foot(), hat, circle(80, 23, 8), box(55, 84, 50, 10, round=5)], [line([(88, 46), (77, 66)], 6)])


def queen(colors):
    points = [(36, 44), (57, 32), (80, 26), (103, 32), (124, 44)]
    crown = polygon((50, 100), (36, 48), (54, 72), (57, 36), (71, 68), (80, 30), (89, 68), (103, 36), (106, 72), (124, 48), (110, 100))
    return piece(colors, [crown, box(48, 98, 64, 15, round=6), *foot(), *(circle(x, y, 7) for x, y in points)], [line([(57, 92), (103, 92)], 4)])


def king(colors):
    """A cruz e os dois lóbulos largos: não se confunde com a dama nem de longe."""
    lobes = smooth((80, 60), (98, 46), (120, 52), (124, 72), (110, 100), (80, 100), (50, 100), (36, 72), (40, 52), (62, 46))
    cross = polygon((75, 44), (75, 31), (64, 31), (64, 21), (75, 21), (75, 11), (85, 11), (85, 21), (96, 21), (96, 31), (85, 31), (85, 44))
    return piece(colors, [cross, smooth((80, 38), (91, 52), (86, 72), (80, 78), (74, 72), (69, 52)), lobes, box(48, 98, 64, 15, round=6), *foot()],
                 [line([(80, 66), (80, 90)], 4), line([(57, 91), (103, 91)], 4)])


SHAPES = {"peao": pawn, "cavalo": knight, "bispo": bishop, "torre": rook, "dama": queen, "rei": king}
PICTURES = {
    "fundo.png": table, "foco.png": focus,
    "tabuleiro.png": lambda: tabuleiro.board(FRAME, LIGHT, DARK, 0xD5E2EA, False), "tabuleiro-virado.png": lambda: tabuleiro.board(FRAME, LIGHT, DARK, 0xD5E2EA, True),
    "ultimo.png": lambda: tabuleiro.tint(0xE8C93A, .45), "xeque.png": lambda: tabuleiro.tint(0xE0352B, .7), "pode.png": lambda: tabuleiro.ring(0x2F8F5B, 0xF4FFF4, 5),
    "escolhida.png": lambda: tabuleiro.ring(0xFF8C1A, 0x3B1E05, 10), "destino.png": lambda: tabuleiro.dot(0xFF8C1A, 0x3B1E05), "tomada.png": lambda: tabuleiro.ring(0xE0352B, 0x3A0B08, 10),
}
for _name, _shape in SHAPES.items():
    PICTURES[f"{_name}-branco.png"] = lambda shape=_shape: shape(WHITE)
    PICTURES[f"{_name}-preto.png"] = lambda shape=_shape: shape(BLACK)

if __name__ == "__main__":
    for name, paint in PICTURES.items():
        paint().save(HERE / name)
