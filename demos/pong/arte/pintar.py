# SPDX-License-Identifier: MIT
"""Pinta a quadra, as raquetes, a bola, o anel da batida, a seta do saque e os números do placar. Mudou aqui? Rode de novo: python3 arte/pintar.py"""
import math
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent / "comum"))
sys.dont_write_bytecode = True
from pincel import Picture, backwards, box, circle, line, polygon  # noqa: E402

# Quatro pontos da cena valem um das regras: a quadra tem 1280 por 720. As mesmas medidas estão em scripts/jogo.lua.
WIDE, TALL, RAIL = 1280, 720, 22                              # RAIL: a tabela, de madeira, por fora da quadra
NIGHT, COURT, CHALK, WOOD = 0x101B24, 0x1F5B63, 0xEFE9D8, 0xA9713F
LEFT, RIGHT, BALL = 0xF27A5E, 0xF4C04E, 0xFFF6DF


def parts(color):
    return color >> 16, color >> 8 & 255, color & 255


def shade(color, much):
    """A cor mais clara, acima de 1, ou mais escura."""
    return sum(min(255, round(value * much)) << place for value, place in zip(parts(color), (16, 8, 0)))


def around():
    """O que se vê em volta: escuro, um pouco mais claro no meio."""
    red, green, blue = parts(NIGHT)
    return Picture(160, 96).each(lambda x, y: [value * (1.45 - .75 * min(1, math.hypot((x - 79.5) / 80, (y - 47.5) / 48))) for value in (red, green, blue)])


def court():
    across, down = WIDE + 2 * RAIL, TALL + 2 * RAIL
    picture = Picture(across, down)
    picture.fill(box(0, 0, across, down, round=16), shade(WOOD, .55))
    for y in (0, down - RAIL):                                # as duas tabelas, com um fio de luz
        picture.fill(box(4, y + 3, across - 8, RAIL - 6, round=6), WOOD)
        picture.fill(box(10, y + 5, across - 20, 3, round=1), shade(WOOD, 1.35), .8)
    picture.fill(box(4, RAIL - 2, across - 8, TALL + 4), shade(COURT, .7))
    for i in range(8):                                        # faixas de grama cortada, quase iguais
        picture.fill(box(RAIL + i * WIDE / 8, RAIL, WIDE / 8, TALL), shade(COURT, 1.04 if i % 2 else .96))
    middle = across / 2
    picture.fill(circle(middle, down / 2, 132) + backwards(circle(middle, down / 2, 128)), CHALK, .4)
    for i in range(18):                                       # a linha do meio, tracejada
        picture.fill(box(middle - 2.5, RAIL + 8 + i * 40, 5, 24, round=2), CHALK, .55)
    for x in (RAIL + 44, across - RAIL - 48):                 # a linha em que a raquete bate
        picture.fill(box(x, RAIL, 4, TALL), CHALK, .16)
    return picture


def paddle(color):
    """16 por 128, com uma beira para a sombra."""
    picture = Picture(28, 140)
    picture.fill(box(8, 10, 16, 128, round=8), 0x08131A, .35)
    picture.fill(box(6, 6, 16, 128, round=8), shade(color, .8))
    picture.fill(box(6, 6, 13, 128, round=6), color)
    return picture.fill(box(9, 14, 3, 112, round=1), 0xFFFFFF, .45)


def ball():
    return Picture(32, 32).fill(circle(17, 18, 12), 0x08131A, .35).fill(circle(16, 16, 12), shade(BALL, .82)).fill(circle(15.2, 15, 10.6), BALL).fill(circle(12, 11.5, 3), 0xFFFFFF)


def crowd():
    """A plateia, em fileiras que somem no escuro: fica acima e abaixo da quadra, e só aparece na janela em pé, que tem altura sobrando."""
    picture = Picture(1330, 500)
    for row in range(7):
        for place in range(23):
            x, y = 5 + place * 60 + row % 2 * 30, 470 - row * 68
            tone = (0x2F6F78, 0x3A5F7D, 0x8C5A4C, 0x86703F, 0x4A5A68)[(place * 7 + row * 11 + place * row) % 5]
            picture.fill(circle(x, y, 21), tone, .62 - row * .08)
    return picture


def ring():
    return Picture(128, 128).fill(circle(64, 64, 62) + backwards(circle(64, 64, 54)), 0xFFFFFF)


def arrow():
    return Picture(60, 44).fill(polygon((8, 4), (54, 22), (8, 40), (20, 22)), CHALK)


def glow():
    """A tabela que acende onde a bola bate."""
    picture = Picture(240, 12)
    for i in range(12):
        picture.fill(box(i * 10, 2, 240 - i * 20, 8, round=4), 0xFFE6A8, .12)
    return picture


# ---- os números: traços redondos, numa caixa de 0,6 por 1 ----
def arc(x, y, wide, tall, start, end):
    steps = max(4, int(abs(end - start) / 10))
    return [(x + wide * math.cos(math.radians(start + (end - start) * i / steps)), y + tall * math.sin(math.radians(start + (end - start) * i / steps))) for i in range(steps + 1)]


NINE = [arc(.3, .31, .28, .31, 0, 360), [(.58, .31), (.55, .62), (.4, .85), (.2, 1)]]
DIGITS = [
    [arc(.3, .3, .28, .3, 180, 360) + arc(.3, .7, .28, .3, 0, 180) + [(.02, .3)]],
    [[(.12, .2), (.36, 0), (.36, 1)]],
    [arc(.3, .29, .27, .29, 190, 395) + [(.03, 1), (.59, 1)]],
    [arc(.28, .25, .26, .25, 205, 450), arc(.28, .74, .3, .26, 270, 515)],
    [[(.44, 1), (.44, 0), (.01, .7), (.6, .7)]],
    [[(.54, 0), (.11, 0), (.07, .44)] + arc(.28, .68, .3, .32, 232, 505)],
    [[(.6 - x, 1 - y) for x, y in stroke] for stroke in NINE],
    [[(.02, 0), (.58, 0), (.22, 1)]],
    [arc(.3, .25, .25, .25, 0, 360), arc(.3, .75, .29, .25, 0, 360)],
    NINE,
]


def digits():
    """Uma folha: dez casas de 100 por 140."""
    sheet = Picture(1000, 140)
    for i, strokes in enumerate(DIGITS):
        for stroke in strokes:
            sheet.fill(line([(i * 100 + 17 + x * 110, 15 + y * 110) for x, y in stroke], 15), CHALK)
    return sheet


PICTURES = {
    "fundo.png": around, "quadra.png": court, "raquete-1.png": lambda: paddle(LEFT), "raquete-2.png": lambda: paddle(RIGHT), "bola.png": ball,
    "anel.png": ring, "plateia.png": crowd, "seta.png": arrow, "luz.png": glow, "numeros.png": digits,
}

if __name__ == "__main__":
    for name, paint in PICTURES.items():
        paint().save(HERE / name)
