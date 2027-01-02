#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Cria o jogo de exemplo dos efeitos, para o jogador, com a arte pintada por código. Nada foi baixado.

    criar.py PASTA      a pasta do jogo, que ainda não existe
"""
import math
import shlex
import shutil
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parents[1] / "ferramentas"))
from arte_2d import Canvas, chance  # noqa: E402


def cards():
    """As costas, em losangos, e a frente, com um sol."""
    c = Canvas(64, 48)
    for c.left in (0, 32):
        c.box(1, 0, 30, 48, 0xF4EFE2), c.box(0, 1, 32, 46, 0xF4EFE2)
    c.left = 0
    for y in range(3, 45):
        for x in range(3, 29):
            c.dot(x, y, 0xC9777F if (x + y) % 6 == 0 or (x - y) % 6 == 0 else 0x7A2A3A)
    c.left = 32
    for y in range(48):
        for x in range(32):
            far, way = math.hypot(x - 15.5, y - 23.5), math.atan2(y - 23.5, x - 15.5)
            if far < 6 or (7.5 < far < 12 and math.cos(way * 8) > .3):
                c.dot(x, y, 0xE0902A if far > 5 else 0xF2C230)
    return c


def coin():
    c = Canvas(14, 14)
    for y in range(14):
        for x in range(14):
            far = math.hypot(x - 6.5, y - 6.5)
            if far < 7:
                c.dot(x, y, 0xB8860B if far > 5.6 else 0xF2C230)
    c.box(6, 4, 2, 6, 0xFFF0A0)
    return c


def door():
    c = Canvas(28, 44)
    c.box(0, 0, 28, 44, 0x4A2E18), c.box(3, 3, 22, 41, 0x9A6233)
    for x in (10, 17):
        c.box(x, 3, 1, 41, 0x6E4523)
    c.box(20, 23, 3, 3, 0xF2C230)
    return c


def table():
    c = Canvas(64, 184)
    for y in range(184):
        for x in range(64):
            c.dot(x, y, 0x2F7D5B if chance(x + y * 64, 1) > .5 else 0x327F5F)
    return c


def yard():
    """Noite: o céu, estrelas e a grama."""
    c = Canvas(64, 184)
    for y in range(184):
        c.box(0, y, 64, 1, (0x14 + y // 8) << 16 | (0x1C + y // 6) << 8 | (0x3C + y // 4) if y < 144 else 0x1E4A34)
    for i in range(14):
        c.dot(int(chance(i, 2) * 64), int(chance(i, 3) * 120), 0xE8ECFF)
    for x in range(64):
        c.box(x, 144 - int(chance(x, 4) * 4), 1, 4, 0x1E4A34)
    return c


PICTURES = {"cartas.png": cards, "mesa.png": table, "moeda.png": coin, "porta.png": door, "quintal.png": yard}


def create(folder):
    shutil.copytree(HERE / "jogo", folder)                  # se já existe, para aqui: nada seu é trocado
    (folder / "arte").mkdir()
    for name, paint in PICTURES.items():
        (folder / "arte" / name).write_bytes(paint().png())


if __name__ == "__main__":
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    try:
        create(Path(sys.argv[1]))
    except OSError as problem:
        sys.exit(str(problem))
    print("build/jogador/jogador", shlex.quote(sys.argv[1]))
