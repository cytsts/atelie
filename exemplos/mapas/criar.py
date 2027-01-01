#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Cria o jogo dos três mapas: um campo, uma casa vista de cima e uma gruta de 256 por 256 azulejos. A arte e a gruta são feitas por código.

    criar.py PASTA
"""
import shlex
import shutil
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parents[1] / "ferramentas"))
import arte_2d  # noqa: E402
from arte_2d import Canvas, chance  # noqa: E402

GRASS, EARTH, STONE, DOOR, BRANCH, CRYSTAL, COUNTER, FLOOR, SMITH, DARK = 0, 1, 2, 6, 7, 8, 9, 10, 11, 12
SIDE = 256                                                  # da gruta
HALL = 8                                                    # de quantas em quantas fileiras há uma galeria


def tiles():
    """Os seis azulejos do projeto novo, e mais sete: porta, galho, cristal, balcão, tábua, ferreiro e o fundo da gruta."""
    first, c = arte_2d.tiles(), Canvas(16 * 13, 16)
    for y in range(16):
        for x in range(first.width):
            at = (y * first.width + x) * 4
            if first.data[at + 3]:
                c.dot(x, y, int.from_bytes(first.data[at:at + 3], "big"))
    c.left = DOOR * 16
    c.box(1, 0, 14, 16, 0x4A2E18), c.box(3, 0, 10, 16, 0x7A4B2A), c.box(7, 0, 2, 16, 0x5E3920), c.box(10, 7, 2, 2, 0xF2C230)
    c.left = BRANCH * 16
    c.box(0, 0, 16, 2, 0x5DAA3C), c.box(0, 2, 16, 3, 0x7A4B2A), c.box(0, 5, 16, 1, 0x4A2E18)
    c.left = CRYSTAL * 16
    for y in range(3, 16):
        wide = min(y - 2, 16 - y, 5)
        c.box(8 - wide, y, wide * 2, 1, 0x58C8E8), c.box(8 - wide, y, max(wide - 1, 1), 1, 0xC8F4FF)
    c.left = COUNTER * 16
    c.box(0, 0, 16, 11, 0xA9713C), c.box(0, 11, 16, 5, 0x6A4220), c.box(0, 0, 16, 1, 0xC98F55)
    for left in (FLOOR, SMITH):
        c.left = left * 16
        for y in range(16):
            c.box(0, y, 16, 1, 0x7D5A38 if y % 4 == 3 else 0xB08556)
    c.box(3, 5, 10, 11, 0x8A3B2A), c.box(5, 0, 6, 6, 0xE0B088), c.box(5, 0, 6, 2, 0x2A1E16), c.box(5, 9, 6, 7, 0x3A3A42)
    c.left = DARK * 16
    for y in range(16):
        for x in range(16):
            c.dot(x, y, 0x2C2F3A if chance(x + y * 16, 13) > .9 else 0x24262F)
    return c


PICTURES = {"ceu.png": arte_2d.sky, "heroi.png": arte_2d.hero, "azulejos.png": tiles}


def cave():
    """A gruta: galerias de seis fileiras, uma debaixo da outra, ligadas por um buraco numa ponta e depois na outra, com pedras e galhos no caminho."""
    grid = [[STONE] * SIDE for _ in range(SIDE)]
    for hall in range(SIDE // HALL - 1):
        top = hall * HALL + 1
        for y in range(top, top + 6):
            grid[y][1:SIDE - 1] = [-1] * (SIDE - 2)
        for x in range(8, SIDE - 8):
            if chance(x, hall) > .93 and not (hall == 0 and 24 < x < 36):
                grid[top + 5][x] = STONE
            elif chance(x // 4, hall + 50) > .8:
                grid[top + 3][x] = BRANCH
        hole = 2 if hall % 2 else SIDE - 6
        for y in range(top + 6, top + HALL):
            grid[y][hole:hole + 4] = [-1] * 4
    for y in range(3, 7):                                   # a boca, na beira do mapa
        grid[y][0] = -1
    grid[6][30] = CRYSTAL
    return grid


def rows(grid):
    """As fileiras de uma camada, em pedaços de 16, como o arquivo do mapa as guarda."""
    for top in range(0, len(grid), 16):
        for y in range(top, min(top + 16, len(grid))):
            for x in range(0, len(grid[y]), 16):
                part = grid[y][x:x + 16]
                while part and part[-1] < 0:
                    part = part[:-1]
                if part:
                    yield f"y{y}.x{x} = [{', '.join(map(str, part))}]\n"


def cave_file(head):
    """O arquivo da gruta: o começo é o de jogo/gruta.inicio.toml, e as fileiras, estas."""
    return "".join([head, "\n[camada.fundo]\nnome = \"Fundo\"\nordem = -2\n", *rows([[DARK] * SIDE] * SIDE), "\n[camada.pedras]\nnome = \"Pedras\"\nordem = -1\n", *rows(cave()),
                    "\n[regioes]\n", *rows([[1] * SIDE] * SIDE)])


def create(folder):
    shutil.copytree(HERE / "jogo", folder)                  # se já existe, para aqui: nada seu é trocado
    for name, paint in PICTURES.items():
        (folder / "arte" / name).write_bytes(paint().png())
    head = folder / "mapas" / "gruta.inicio.toml"
    (folder / "mapas" / "gruta.mapa.toml").write_text(cave_file(head.read_text(encoding="utf-8")), encoding="utf-8")
    head.unlink()


if __name__ == "__main__":
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    try:
        create(Path(sys.argv[1]))
    except OSError as problem:
        sys.exit(str(problem))
    print("build/jogador/jogador", shlex.quote(sys.argv[1]))
