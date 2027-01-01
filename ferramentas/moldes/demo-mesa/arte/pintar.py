# SPDX-License-Identifier: MIT
"""Pinta as imagens deste jogo. Mudou aqui? Rode de novo: python3 arte/pintar.py"""
import math
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent / "comum"))
sys.dont_write_bytecode = True
from pincel import Picture, box, circle, line  # noqa: E402


def table():
    """O fundo: pano verde, mais claro no meio. A cena o estica."""
    def paint(x, y):
        light = 1 - min(1, math.hypot(x - 127.5, y - 127.5) / 90) * .55
        return 0x2F * light, 0x6B * light, 0x58 * light
    return Picture(256, 256).each(paint)


def focus():
    """Um canto do foco; a mesa gira os outros três."""
    return Picture(40, 40).fill(line([(14, 34), (14, 14), (34, 14)], 12), 0x1B2B26, .5).fill(line([(14, 34), (14, 14), (34, 14)], 7), 0xFFD166)


def stick():
    p = Picture(36, 200)
    p.fill(box(9, 12, 22, 184, round=8), 0x12241E, .35)
    p.fill(box(6, 8, 22, 184, round=8), 0xE9C48B).fill(box(6, 8, 7, 184, round=3), 0xF7DDB0)
    return p.fill(circle(17, 22, 16, 20), 0xB83B34).fill(circle(13, 15, 5, 7), 0xE4756B)


PICTURES = {"fundo.png": table, "foco.png": focus, "palito.png": stick}

if __name__ == "__main__":
    for name, paint in PICTURES.items():
        paint().save(HERE / name)
