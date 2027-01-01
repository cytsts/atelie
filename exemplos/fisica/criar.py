#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Cria as duas cenas de exemplo da física 2D, com a arte pintada por código. Nada foi baixado.

    criar.py PASTA      em PASTA/plataforma e PASTA/minigolfe
"""
import math
import shutil
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parents[1] / "ferramentas"))
import arte_2d  # noqa: E402
from arte_2d import Canvas  # noqa: E402


def disc(c, middle, radius, rgb, left=0):
    for y in range(c.height):
        for x in range(c.width):
            if math.hypot(x + .5 - middle - left, y + .5 - middle) <= radius:
                c.dot(x, y, rgb)


def ground():
    """Cinco azulejos: grama, terra, pedra, ponte e subida. Os três primeiros são os do molde."""
    old, c = arte_2d.tiles(), Canvas(80, 16)
    for y in range(16):
        c.data[y * 320:y * 320 + 192] = old.data[y * old.width * 4:y * old.width * 4 + 192]
    c.left = 48
    c.box(0, 0, 16, 4, 0xB07A45), c.box(0, 0, 16, 1, 0xD9A566), c.box(0, 3, 16, 1, 0x6E4523), c.box(7, 1, 1, 2, 0x6E4523)
    c.left = 64
    for x in range(16):
        c.box(x, 15 - x, 1, x + 1, 0x7A4B2A), c.box(x, 15 - x, 1, min(4, x + 1), 0x5DAA3C), c.dot(x, 15 - x, 0x7BC950)
    return c


def crate():
    c = Canvas(14, 14)
    c.box(0, 0, 14, 14, 0x6E4523), c.box(1, 1, 12, 12, 0xB07A45)
    for i in range(1, 13):
        c.dot(i, i, 0x6E4523), c.dot(13 - i, i, 0x6E4523)
    return c


def coin():
    c = Canvas(10, 10)
    disc(c, 5, 5, 0xB8860B), disc(c, 5, 4, 0xF2C230), c.box(4, 3, 1, 4, 0xFFF0A0)
    return c


def lift():
    c = Canvas(48, 8)
    c.box(0, 0, 48, 8, 0x3E4650), c.box(0, 0, 48, 2, 0xE0A030), c.box(2, 4, 44, 2, 0x5E6A78)
    return c


def field():
    """Dois azulejos: grama aparada e tabela de madeira."""
    c = Canvas(32, 16)
    for y in range(16):
        for x in range(16):
            c.dot(x, y, 0x3F9A4B if (x < 8) == (y < 8) else 0x46A653)
    c.box(16, 0, 16, 16, 0x8A5A30), c.box(17, 1, 14, 14, 0xA9733F)
    return c


def ball():
    c = Canvas(8, 8)
    disc(c, 4, 4, 0xC8CCD0), disc(c, 3.5, 3, 0xFFFFFF)
    return c


def hole():
    c = Canvas(14, 14)
    disc(c, 7, 7, 0x2B6B34), disc(c, 7, 6, 0x101810)
    return c


def aim():
    c = Canvas(32, 5)
    for x in range(8, 28, 4):
        c.box(x, 2, 2, 1, 0xFFFFFF)
    for x in range(3):
        c.box(28 + x, x, 1, 5 - 2 * x, 0xFFFFFF)
    return c


PICTURES = {
    "plataforma": {"azulejos.png": ground, "caixa.png": crate, "ceu.png": arte_2d.sky, "elevador.png": lift, "heroi.png": arte_2d.hero, "moeda.png": coin},
    "minigolfe": {"azulejos.png": field, "bola.png": ball, "buraco.png": hole, "mira.png": aim},
}


def create(where):
    for name, pictures in PICTURES.items():
        folder = Path(where) / name
        shutil.copytree(HERE / name, folder)                # se já existe, para aqui: nada seu é trocado
        (folder / "arte").mkdir(exist_ok=True)
        for file, paint in pictures.items():
            (folder / "arte" / file).write_bytes(paint().png())


if __name__ == "__main__":
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    try:
        create(sys.argv[1])
    except OSError as problem:
        sys.exit(str(problem))
    for name in PICTURES:
        print(f"build/jogador/jogador {Path(sys.argv[1]) / name}")
