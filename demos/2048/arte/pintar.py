# SPDX-License-Identifier: MIT
"""Pinta as imagens do 2048: a mesa, uma peça para cada valor e os algarismos delas. Mudou aqui? Rode de novo: python3 arte/pintar.py"""
import math
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent / "comum"))
sys.dont_write_bytecode = True
from pincel import Picture, box, line, polygon  # noqa: E402

TILE, GAP = 142, 12                                            # em pontos: as mesmas medidas estão em scripts/jogo.lua
BOARD = 4 * TILE + 5 * GAP
DARK, LIGHT = 0x2B2140, 0xFFFFFF

# Do mar claro ao fim da tarde: de cada valor, a cor da peça e a do número.
TILES = {
    2: (0xE3F4EC, DARK), 4: (0xAEE3D6, DARK), 8: (0x63C7BE, DARK), 16: (0x2E9DB0, LIGHT), 32: (0x2F78BD, LIGHT), 64: (0x4B5FD0, LIGHT),
    128: (0x7B57D1, LIGHT), 256: (0xA94BC4, LIGHT), 512: (0xCF3F9B, LIGHT), 1024: (0xE8476B, LIGHT), 2048: (0xFFC83D, DARK),
    4096: (0xFF9A3D, DARK), 8192: (0xF2703A, DARK), 16384: (0xB83A2E, LIGHT), 32768: (0x7A2A3C, LIGHT), 65536: (0x3D4A57, LIGHT), 131072: (0x16131F, 0xFFC83D),
}


def arc(x, y, wide, tall, start, end):
    """Os pontos de um pedaço de elipse, em graus: 0 é a direita, e 90, embaixo."""
    steps = max(4, int(abs(end - start) / 12))
    turns = [math.radians(start + (end - start) * i / steps) for i in range(steps + 1)]
    return [(x + wide * math.cos(a), y + tall * math.sin(a)) for a in turns]


# Cada algarismo são traços, numa caixa de 0,6 de largura por 1 de altura. O 1 é mais estreito.
SIX = [[(.46, 0), (.27, .17), (.11, .38), (.02, .6)], arc(.3, .69, .29, .31, 180, 540)]
DIGITS = {
    "0": [arc(.3, .5, .29, .5, 0, 360)],
    "1": [[(.04, .2), (.28, 0), (.28, 1)]],
    "2": [arc(.3, .29, .28, .29, 195, 385) + [(.02, 1), (.6, 1)]],
    "3": [arc(.28, .26, .26, .26, 205, 450), arc(.28, .74, .31, .26, 270, 515)],
    "4": [[(.44, 1), (.44, 0), (0, .7), (.64, .7)]],
    "5": [[(.54, 0), (.1, 0), (.06, .44)] + arc(.27, .68, .32, .32, 228, 505)],
    "6": SIX,
    "7": [[(.02, 0), (.6, 0), (.22, 1)]],
    "8": [arc(.3, .25, .24, .25, 0, 360), arc(.3, .74, .3, .26, 0, 360)],
    "9": [[(.6 - x, 1 - y) for x, y in stroke] for stroke in SIX],
}
WIDE = {"1": .3, "4": .64}


def number(text, x, y, tall, thick):
    """O número com o meio em x, y."""
    space = .27
    long = sum(WIDE.get(letter, .6) for letter in text) + space * (len(text) - 1)
    at, shape = x - long * tall / 2, []
    for letter in text:
        for stroke in DIGITS[letter]:
            shape += line([(at + px * tall, y + (py - .5) * tall) for px, py in stroke], thick)
        at += (WIDE.get(letter, .6) + space) * tall
    return shape


def mix(color, other, part):
    return sum(round((color >> shift & 255) * (1 - part) + (other >> shift & 255) * part) << shift for shift in (0, 8, 16))


def tile(value):
    color, ink = TILES[value]
    p = Picture(TILE, TILE)
    p.fill(box(0, 0, TILE, TILE, round=24), mix(color, 0x000000, .28))
    p.fill(box(0, 0, TILE, TILE - 9, round=24), mix(color, LIGHT, .35)).fill(box(0, 4, TILE, TILE - 13, round=22), color)
    if value >= 2048:                                          # as que passam do objetivo têm um filete e quatro brilhos
        for x, y in ((24, 27), (TILE - 24, 27), (24, TILE - 33), (TILE - 24, TILE - 33)):
            p.fill(polygon((x, y - 11), (x + 3, y - 3), (x + 11, y), (x + 3, y + 3), (x, y + 11), (x - 3, y + 3), (x - 11, y), (x - 3, y - 3)), ink, .85)
    tall, thick = {1: (70, 14.5), 2: (62, 13.5), 3: (47, 11), 4: (34, 8.5), 5: (27.5, 7), 6: (24, 6)}[len(str(value))]
    return p.fill(number(str(value), TILE / 2, TILE / 2 - 3, tall, thick), ink)


def table():
    """O fundo: roxo da noite, mais claro no meio. A cena o estica."""
    def paint(x, y):
        light = 1 - min(1, math.hypot(x - 127.5, y - 127.5) / 110) * .45
        return 0x54 * light, 0x42 * light, 0x72 * light
    return Picture(256, 256).each(paint)


def board():
    p = Picture(BOARD, BOARD)
    p.fill(box(0, 0, BOARD, BOARD, round=34), 0x1D162C).fill(box(0, 0, BOARD, BOARD - 8, round=34), 0x2B2140)
    for row in range(4):
        for column in range(4):
            x, y = GAP + column * (TILE + GAP), GAP + row * (TILE + GAP)
            p.fill(box(x, y, TILE, TILE, round=24), 0x221A34).fill(box(x, y + 5, TILE, TILE - 5, round=22), 0x3B2F55)
    return p


def focus():
    """Um canto do foco, que comum/mesa.lua pede; aqui não há casa para escolher, e ele não aparece."""
    corner = [(14, 34), (14, 14), (34, 14)]
    return Picture(40, 40).fill(line(corner, 8), 0xFFC83D)


PICTURES = {"fundo.png": table, "foco.png": focus, "mesa.png": board} | {f"peca-{value}.png": lambda value=value: tile(value) for value in TILES}

if __name__ == "__main__":
    for name, paint in PICTURES.items():
        paint().save(HERE / name)
