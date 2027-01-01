#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Cria a vila de exemplo dos eventos sem código. A gente e o chão são da arte de começo; o resto é pintado aqui. Nada foi baixado.

    criar.py PASTA
"""
import math
import shutil
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
sys.path.insert(0, str(ROOT / "ferramentas"))
from arte_2d import Canvas  # noqa: E402


def disc(c, x, y, wide, tall, rgb):
    for j in range(c.height):
        for i in range(c.width):
            if math.hypot((i + .5 - x) / wide, (j + .5 - y) / tall) <= 1:
                c.dot(i, j, rgb)


def chest():
    """Fechado, e aberto ao lado."""
    c = Canvas(96, 48)
    for side in (0, 48):
        c.left = side
        c.box(4, 18, 40, 26, 0x4A2C16), c.box(6, 20, 36, 22, 0x8A5A30), c.box(6, 30, 36, 2, 0x6E4523), c.box(12, 18, 4, 26, 0xC9A23A), c.box(32, 18, 4, 26, 0xC9A23A)
        if side:
            c.box(4, 4, 40, 8, 0x4A2C16), c.box(6, 6, 36, 4, 0xA9733F), c.box(8, 14, 32, 10, 0x1C120A)
        else:
            c.box(4, 10, 40, 12, 0x4A2C16), c.box(6, 12, 36, 8, 0xA9733F), c.box(12, 10, 4, 12, 0xC9A23A), c.box(32, 10, 4, 12, 0xC9A23A), c.box(21, 18, 6, 9, 0xE8C85A), c.box(23, 21, 2, 4, 0x2A1E16)
    return c


def house():
    c = Canvas(256, 192)
    c.box(16, 80, 224, 112, 0x5E4632), c.box(20, 84, 216, 108, 0xE6D3AE)
    for x in (20, 88, 160, 228):
        c.box(x, 84, 8, 108, 0x7A5A3A)
    for y in range(84):                                     # o telhado, em fileiras
        half = 56 + y * 72 // 84
        c.box(128 - half, y, 2 * half, 1, 0x8E3F2A if y % 12 < 2 else 0xB5573A)
    c.box(100, 124, 56, 68, 0x3A2818), c.box(104, 128, 48, 64, 0x120C08)
    for x in (44, 180):
        c.box(x, 112, 36, 36, 0x5E4632), c.box(x + 4, 116, 28, 28, 0x9CC7D8), c.box(x + 16, 116, 4, 28, 0x5E4632)
    return c


def door():
    c = Canvas(48, 64)
    c.box(0, 0, 48, 64, 0x4A2C16)
    for x in range(2, 46, 11):
        c.box(x, 2, 10, 60, 0x8A5A30)
    c.box(2, 12, 44, 4, 0x3E4650), c.box(2, 46, 44, 4, 0x3E4650), c.box(36, 28, 6, 8, 0xE8C85A), c.box(38, 31, 2, 4, 0x2A1E16)
    return c


def lemon():
    c = Canvas(64, 64)
    disc(c, 32, 30, 28, 24, 0x2B5F2E), disc(c, 30, 27, 25, 20, 0x3E8A3E), c.box(28, 48, 8, 14, 0x6E4523)
    for x, y in ((20, 24), (40, 20), (34, 36)):
        disc(c, x, y, 7, 6, 0xB8900F), disc(c, x - 1, y - 1, 6, 5, 0xF6DE4C)
    return c


def sign():
    c = Canvas(48, 56)
    c.box(21, 26, 6, 28, 0x6E4523), c.box(2, 6, 44, 24, 0x4A2C16), c.box(4, 8, 40, 20, 0xC79A5E)
    for y, wide in ((12, 30), (17, 24), (22, 28)):
        c.box(9, y, wide, 2, 0x5E3C1E)
    return c


def stairs():
    c = Canvas(64, 48)
    for i in range(5):
        c.box(2 + i * 3, 38 - i * 9, 60 - i * 6, 9, 0x8A8F98 + i * 0x0A0A0A), c.box(2 + i * 3, 46 - i * 9, 60 - i * 6, 1, 0x3A3E46)
    return c


def cat():
    c = Canvas(40, 32)
    dark, light = 0x3A3030, 0xD98A3E
    disc(c, 20, 21, 15, 9, dark), disc(c, 20, 21, 13, 7, light), disc(c, 30, 13, 9, 8, dark), disc(c, 30, 13, 7, 6, light)
    c.box(24, 2, 4, 6, dark), c.box(33, 2, 4, 6, dark), c.box(3, 6, 3, 14, dark), c.box(27, 12, 2, 3, dark), c.box(33, 12, 2, 3, dark)
    for x in (10, 16, 24, 30):
        c.box(x, 27, 3, 5, dark)
    return c


def face(skin, hair, shirt, old=False, long=False):
    c = Canvas(128, 128)
    c.box(0, 0, 128, 128, 0x35506B), disc(c, 64, 64, 60, 60, 0x4A6C8C)
    if long:
        disc(c, 64, 66, 44, 52, hair)
    disc(c, 64, 132, 52, 34, shirt), c.box(54, 88, 20, 20, skin), disc(c, 64, 62, 34, 40, skin)
    for y in range(18, 46):                                 # o cabelo, só por cima da testa
        for x in range(24, 104):
            if math.hypot((x - 64) / 37, (y - 62) / 43) <= 1 and y < 36 + abs(x - 64) * .35:
                c.dot(x, y, hair)
    for x in (50, 78):
        disc(c, x, 64, 6, 5, 0xFFFFFF), disc(c, x, 65, 3.4, 4, 0x2A1E16), c.box(x - 7, 54, 14, 3, hair)
    c.box(62, 66, 4, 12, skin - 0x181818), c.box(54, 84, 20, 3, 0xA04A3E)
    if old:
        disc(c, 64, 98, 26, 20, hair), c.box(54, 86, 20, 4, 0xA04A3E), disc(c, 56, 81, 11, 4, hair), disc(c, 72, 81, 11, 4, hair)
    return c


PICTURES = {"bau.png": chest, "casa.png": house, "porta.png": door, "limao.png": lemon, "placa.png": sign, "escada.png": stairs, "gato.png": cat,
            "rosto-rosa.png": lambda: face(0xE8B98C, 0x6B3A22, 0xB04A5A, long=True), "rosto-nilo.png": lambda: face(0xD9A47A, 0xE4E4E0, 0x4A6B3A, old=True)}


def create(where):
    where = Path(where)
    shutil.copytree(HERE, where, ignore=shutil.ignore_patterns("criar.py", "__pycache__"))  # se já existe, para aqui: nada seu é trocado
    for name in ("arte", "sons"):
        (where / name).mkdir()
    for file, paint in PICTURES.items():
        (where / "arte" / file).write_bytes(paint().png())
    shutil.copy(ROOT / "arte/azulejos/terrenos.png", where / "arte")
    for name in ("heroi", "heroina", "anciao"):
        shutil.copy(ROOT / f"arte/personagens/{name}.png", where / "arte")
        frames = (ROOT / f"arte/personagens/{name}.quadros.toml").read_text(encoding="utf-8")
        (where / f"arte/{name}.quadros.toml").write_text(frames.replace('imagem = "', 'imagem = "arte/'), encoding="utf-8")  # no jogo, o caminho é a partir da pasta do projeto
    for name, sound in (("bau", "escolher"), ("porta", "porta"), ("colher", "moeda")):
        shutil.copy(ROOT / f"arte/sons/{sound}.wav", where / f"sons/{name}.wav")


if __name__ == "__main__":
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    try:
        create(sys.argv[1])
    except OSError as problem:
        sys.exit(str(problem))
    print(f"build/jogador/jogador {sys.argv[1]}")
