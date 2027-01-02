#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Pinta toda a arte do RPG, com o pincel de comum/. Só a biblioteca padrão. Mudou algo aqui ou em gente.py e bichos.py? Rode de novo:

    python3 demos/rpg-pequeno/arte/pintar.py [NOME ...]

O chão de fora começa de terrenos.png, da arte de começo do Ateliê, e ganha embaixo as árvores e as pedras."""
import math
import struct
import sys
import zlib
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path[:0] = [str(HERE), str(HERE.parent / "comum")]
from bichos import CELL, FOES, TALL, dark  # noqa: E402
from gente import FACING, INK, PEOPLE, POSES, TOOLS, WALKER, Pen, blob, curve, moved, person  # noqa: E402
from pincel import Picture, box, circle, line, polygon  # noqa: E402

TILE, STEP = 64, 68                                         # o azulejo, e de quanto em quanto ele fica na folha


def read(name):
    """Um PNG que o Ateliê fez: RGBA de 8 bits, sem filtro."""
    data, at, packed = (HERE / name).read_bytes(), 8, b""
    while at < len(data):
        size, kind = struct.unpack_from(">I4s", data, at)
        if kind == b"IHDR":
            width, height = struct.unpack_from(">2I", data, at + 8)
        elif kind == b"IDAT":
            packed += data[at + 8:at + 8 + size]
        at += size + 12
    rows, picture = zlib.decompress(packed), Picture(width, height, 0)
    picture.rows = [bytearray(rows[y * (width * 4 + 1) + 1:(y + 1) * (width * 4 + 1)]) for y in range(height)]
    picture.edge = None
    return picture


def noise(x, y=0, seed=0):
    """De 0 a 1, sempre o mesmo para o mesmo lugar."""
    n = (x * 374761393 + y * 668265263 + seed * 1274126177) & 0xFFFFFFFF
    n = ((n ^ n >> 13) * 1103515245) & 0xFFFFFFFF
    return ((n ^ n >> 16) & 0xFFFF) / 0xFFFF


def sheet(cells, columns):
    """Azulejos em grade, com a beira repetida em volta de cada um, para dois vizinhos não mostrarem emenda."""
    rows = -(-len(cells) // columns)
    out = Picture(columns * STEP, rows * STEP)
    for i, cell in enumerate(cells):
        left, top = i % columns * STEP, i // columns * STEP
        for y in range(STEP):
            row = cell.rows[min(max(y - 2, 0), TILE - 1)]
            out.rows[top + y][left * 4:(left + STEP) * 4] = row[:4] * 2 + row + row[-4:] * 2
    out.edge = INK
    return out


# ---- o chão de fora ----
def tree(p, c):
    c.fill(circle(32, 57, 24, 6), INK, .28)
    c.stroke([(32, 42), (32, 56)], 13, INK), c.stroke([(32, 42), (32, 55)], 7, 0x9C6242)
    c.draw(blob((8, 34), (10, 17), (22, 7), (36, 4), (52, 12), (57, 28), (50, 42), (32, 47), (15, 44)), 0x4FA65A, 0x2F7554, edge=2.4)
    for x, y in ((20, 18), (36, 13), (44, 26), (26, 31)):
        c.fill(blob((x - 8, y + 3), (x, y - 5), (x + 8, y + 2), (x, y)), 0x7CC761)


def pine(p, c):
    c.fill(circle(32, 58, 21, 5), INK, .28)
    c.stroke([(32, 46), (32, 57)], 11, INK), c.stroke([(32, 46), (32, 56)], 6, 0x6B4038)
    for y, w in ((48, 25), (35, 21), (22, 15)):
        c.draw(polygon((32, y - 21), (32 + w, y), (32 + w * .5, y + 3), (32, y), (32 - w * .5, y + 3), (32 - w, y)), 0x2F7554, 0x245B48, edge=2.2)
        c.stroke([(30, y - 14), (32 - w * .6, y - 3)], 2.2, 0x4FA65A)


def bush(p, c):
    c.fill(circle(32, 54, 25, 5), INK, .25)
    c.draw(blob((7, 46), (12, 30), (25, 23), (40, 22), (54, 31), (57, 47), (44, 54), (20, 54)), 0x7CC761, 0x4FA65A, edge=2.4)
    for x, y in ((21, 36), (41, 33), (32, 46), (49, 44)):
        c.fill(circle(x, y, 3.4), 0xDB4D5B), c.fill(circle(x - 1, y - 1, 1.1), 0xFFFDF5)


def boulder(p, c):
    c.fill(circle(32, 55, 26, 5), INK, .28)
    c.draw(blob((6, 46), (11, 27), (26, 14), (42, 16), (56, 32), (58, 48), (44, 55), (18, 55)), 0xA9B0C4, 0x6E689A, 0xFFFDF5, edge=2.6)
    c.stroke([(36, 22), (31, 33), (39, 41)], 2.2, 0x6E689A)


def dead(p, c):
    c.fill(circle(32, 57, 16, 4), INK, .25)
    for w, color in ((9.5, INK), (4.6, 0x6E689A)):
        c.stroke([(32, 56), (31, 32), (18, 14)], w, color), c.stroke([(31, 34), (46, 18), (48, 8)], w * .85, color), c.stroke([(25, 23), (12, 24)], w * .7, color)


def reed(p, c):
    for x, h, t in ((14, 34, -3), (24, 46, 2), (36, 40, -2), (48, 50, 3)):
        c.stroke([(x, 58), (x + t, 58 - h)], 5.5, INK), c.stroke([(x, 58), (x + t, 58 - h)], 2.4, 0x7CC761)
        c.draw(moved(circle(0, 0, 3.4, 8), x + t, 58 - h, 1, t), 0x9C6242, edge=1.6)


def salt(p, c):
    for x, y, r, t in ((22, 46, 15, -16), (42, 46, 18, 14), (32, 50, 22, 0)):
        c.draw(moved(polygon((-r * .5, 6), (-r * .42, -r * .8), (0, -r * 1.5), (r * .42, -r * .7), (r * .5, 6)), x, y, 1, t), 0xFFFDF5, 0xB4E8FA, edge=2.2)


def stub(p, c):
    c.fill(circle(32, 54, 20, 5), INK, .25)
    c.draw(blob((15, 32), (49, 32), (52, 52), (32, 57), (12, 52)), 0x9C6242, 0x6B4038, edge=2.4), c.draw(circle(32, 32, 17.5, 7.5), 0xEBCB94, 0xCC9760, edge=2.4)
    c.fill(line(circle(32, 32, 9, 3.6)[0], 1.5), 0x9C6242)


WILD = (tree, pine, bush, boulder, dead, reed, salt, stub)   # os azulejos 256 a 263 da folha do campo


def over(paint):
    picture = Picture(TILE, TILE)
    paint(picture, Pen(picture))
    return picture


def field():
    base, extra = read("terrenos.png"), sheet([over(paint) for paint in WILD], 16)
    return [*base.rows, *extra.rows]


# ---- o chão de dentro: a mina e as casas ----
def cave_floor(seed, more=None):
    def paint(p, c):
        c.fill(box(0, 0, 64, 64), 0x5C5878)
        for i in range(9):
            x, y, r = 6 + noise(i, 1, seed) * 52, 6 + noise(i, 2, seed) * 52, 1.6 + noise(i, 3, seed) * 3.4
            c.fill(circle(x, y + 1, r * 1.4, r), 0x443E6B, .55), c.fill(circle(x, y, r * 1.4, r), 0x6E689A, .8)
        if more:
            more(c)
    return paint


def rails(c):
    for y in (8, 29, 50):
        c.fill(box(8, y, 48, 8, 2), 0x6B4038), c.fill(box(8, y, 48, 3, 1), 0x9C6242)
    for x in (17, 43):
        c.fill(box(x, 0, 6, 64), 0x2A2440), c.fill(box(x + 1, 0, 3, 64), 0xA9B0C4)


def puddle(c):
    c.fill(blob((8, 34), (20, 20), (44, 18), (57, 32), (48, 46), (22, 48)), 0x2A5FA5), c.fill(blob((12, 33), (22, 23), (43, 21), (53, 32), (45, 42), (24, 44)), 0x3B8FD6)
    c.stroke([(22, 30), (34, 28)], 2.4, 0xB4E8FA)


def rock_top(p, c):
    c.fill(box(0, 0, 64, 64), 0x241F3A)
    for i in range(6):
        x, y = 8 + noise(i, 4) * 48, 8 + noise(i, 5) * 48
        c.fill(circle(x, y, 7, 4), 0x2F2A4E)


def rock_face(more=None):
    def paint(p, c):
        c.fill(box(0, 0, 64, 64), 0x443E6B)
        c.fill(box(0, 0, 64, 7), 0x8A86B0), c.fill(box(0, 7, 64, 3), 0x6E689A)
        for y, xs in ((12, (0, 27, 47)), (29, (-9, 15, 40)), (45, (0, 23, 51))):
            for i, x in enumerate(xs):
                w = (xs[i + 1] if i < 2 else xs[0] + 64) - x - 2
                for shift in (0, 64) if x < 0 or x + w > 64 else (0,):
                    c.fill(box(x + shift, y, w, 14, 4), 0x5C5878), c.fill(box(x + shift + 2, y, w - 4, 4, 2), 0x6E689A)
        c.fill(box(0, 59, 64, 5), 0x2A2440, .55)
        if more:
            more(c)
    return paint


def beam(c):
    for x, y, w, h in ((8, 6, 11, 58), (45, 6, 11, 58), (0, 2, 64, 13)):
        c.fill(box(x - 2, y - 2, w + 4, h + 4, 2), INK), c.fill(box(x, y, w, h, 1), 0x9C6242), c.fill(box(x, y, w if h < 20 else 4, 4 if h < 20 else h, 1), 0xCC9760)


def crystals(c):
    for x, y, r, t in ((18, 44, 13, -24), (44, 42, 15, 20), (31, 46, 20, 0)):
        c.draw(moved(polygon((-r * .5, 4), (-r * .4, -r * .8), (0, -r * 1.5), (r * .4, -r * .7), (r * .5, 4)), x, y, 1, t), 0xFFFDF5, 0xB4E8FA, edge=2)


def boards(p, c):
    c.fill(box(0, 0, 64, 64), 0xCC9760)
    for i, y in enumerate((0, 16, 32, 48)):
        c.fill(box(0, y + 14, 64, 2), 0x9C6242), c.fill(box(0, y, 64, 1.6), 0xEBCB94, .8)
        cut = (18, 46, 8, 34)[i]
        c.fill(box(cut, y, 2, 15), 0x9C6242), c.stroke([((cut + 20) % 56 + 2, y + 7), ((cut + 20) % 56 + 8, y + 7)], 1.4, 0x9C6242, .6)


def wall_top(p, c):
    c.fill(box(0, 0, 64, 64), 0x3B1E22), c.fill(box(0, 56, 64, 8), 0x6B4038)


def plaster(more=None):
    def paint(p, c):
        c.fill(box(0, 0, 64, 64), 0xF4E7CB), c.fill(box(0, 0, 64, 6), 0x6B4038), c.fill(box(0, 50, 64, 14), 0x9C6242), c.fill(box(0, 50, 64, 3), 0xCC9760)
        for x in (15, 31, 47, 63):
            c.fill(box(x, 53, 2, 11), 0x6B4038)
        if more:
            more(c)
    return paint


def window(c):
    c.draw(box(14, 13, 36, 29, 3), 0x66BDEE, edge=3), c.fill(box(17, 16, 12, 10), 0xB4E8FA), c.fill(box(30.5, 13, 3, 29), 0x6B4038), c.fill(box(14, 26, 36, 3), 0x6B4038)


def mat(p, c):
    boards(p, c), c.fill(box(6, 6, 52, 52, 5), 0x6B4038), c.fill(box(8, 8, 48, 48, 4), 0xDB4D5B), c.fill(box(14, 14, 36, 36, 3), 0xF3AE3D), c.fill(box(18, 18, 28, 28, 2), 0xDB4D5B)


def counter(p, c):
    c.fill(box(0, 8, 64, 54), INK), c.fill(box(0, 10, 64, 22), 0xCC9760), c.fill(box(0, 10, 64, 4), 0xEBCB94), c.fill(box(0, 32, 64, 27), 0x9C6242)
    for x in (20, 42):
        c.fill(box(x, 34, 2.5, 25), 0x6B4038)


def shelf(p, c):
    c.fill(box(2, 0, 60, 60, 3), INK), c.fill(box(5, 2, 54, 55, 2), 0x6B4038)
    for y, row in ((20, (0xDB4D5B, 0xF3AE3D, 0x66BDEE)), (44, (0x7CC761, 0xF4E7CB, 0xC3A0F0))):
        c.fill(box(5, y, 54, 4), 0xCC9760)
        for i, color in enumerate(row):
            c.draw(box(10 + i * 17, y - 13, 11, 13, 4), color, edge=1.8)


def barrel(p, c):
    c.fill(circle(32, 57, 21, 5), INK, .28)
    c.draw(blob((14, 16), (50, 16), (54, 36), (49, 57), (15, 57), (10, 36)), 0x9C6242, 0x6B4038, edge=2.6), c.draw(circle(32, 15, 18, 6), 0xCC9760, edge=2.4)
    for y in (27, 45):
        c.stroke(curve((11.5, y), (32, y + 4), (52.5, y)), 4, 0x515675)


def table(p, c):
    for x in (11, 47):
        c.fill(box(x - 2, 38, 9, 21), INK), c.fill(box(x, 38, 5, 19), 0x6B4038)
    c.draw(box(3, 14, 58, 29, 6), 0xCC9760, 0x9C6242, edge=2.6, lit=.92), c.draw(circle(24, 27, 7, 5), 0xF4E7CB, edge=1.8), c.draw(circle(44, 25, 5, 6), 0xDB4D5B, edge=1.8)


def bed_head(p, c):
    c.fill(box(5, 4, 54, 62, 4), INK), c.fill(box(8, 7, 48, 57, 3), 0x9C6242), c.fill(box(11, 20, 42, 44), 0xF4E7CB), c.draw(box(15, 24, 34, 19, 7), 0xFFFDF5, 0xD8DDE8, edge=2)
    c.fill(box(11, 50, 42, 14), 0x3B8FD6), c.fill(box(11, 50, 42, 5), 0xB4E8FA)


def bed_foot(p, c):
    c.fill(box(5, -2, 54, 58, 4), INK), c.fill(box(11, 0, 42, 42), 0x3B8FD6), c.fill(box(8, 41, 48, 12, 3), 0x9C6242), c.fill(box(8, 41, 48, 3), 0xCC9760)
    for x in (20, 36):
        c.fill(box(x, 0, 6, 41), 0x66BDEE)


def stove(p, c):
    c.draw(box(6, 6, 52, 54, 5), 0x7C839E, 0x515675, edge=3, lit=.94), c.fill(box(17, 28, 30, 25, 9), INK)
    c.fill(blob((32, 51), (22, 46), (24, 37), (29, 41), (33, 31), (38, 40), (42, 38), (42, 47)), 0xDB4D5B), c.fill(blob((32, 51), (27, 47), (32, 38), (37, 47)), 0xFFDF85)
    c.draw(circle(32, 11, 12, 5), 0x443E6B, edge=2)


def plant(p, c):
    c.draw(polygon((19, 40), (45, 40), (41, 60), (23, 60)), 0xDB4D5B, 0x9C2F4B, edge=2.4)
    for t in (-60, -30, 0, 30, 60):
        c.draw(moved(blob((0, 2), (7, -14), (0, -33), (-7, -14)), 32, 40, 1, t), 0x7CC761, 0x4FA65A, edge=1.8)


INSIDE = (rock_top, rock_face(), rock_face(beam), rock_face(crystals), cave_floor(1), cave_floor(2), cave_floor(3, rails), cave_floor(4, puddle),
          wall_top, plaster(), plaster(window), boards, mat, counter, shelf, barrel, table, bed_head, bed_foot, stove, plant, salt, boulder, stub)


# ---- as coisas ----
def chest(c, opened):
    c.fill(circle(28, 44, 25, 5), INK, .28)
    if opened:
        c.draw(box(5, 3, 46, 15, 5), 0x6B4038, 0x3B1E22), c.fill(box(8, 15, 40, 12), INK)
    c.draw(box(5, 21, 46, 23, 3), 0x9C6242, 0x6B4038, lit=.93)
    if not opened:
        c.draw(box(4, 7, 48, 17, 7), 0xCC9760, 0x9C6242, lit=.93)
    for x in (11, 39):
        c.fill(box(x, 7 if not opened else 22, 6, 37 if not opened else 22), 0xF3AE3D)
    if not opened:
        c.draw(box(23, 18, 10, 12, 2), 0xFFDF85, 0xF3AE3D, edge=2), c.fill(circle(28, 23, 1.8), INK)


def two(width, height, paint):
    """Dois quadros lado a lado: o de antes e o de depois."""
    p = Picture(width * 2, height)
    for i in (0, 1):
        paint(Pen(p, i * width), bool(i))
    return p


def lamp(c, lit):
    c.fill(circle(32, 88, 17, 4.5), INK, .28)
    if lit:
        c.fill(circle(32, 30, 31), 0xFFDF85, .2), c.fill(circle(32, 30, 22), 0xFFDF85, .25)
    c.stroke([(32, 46), (32, 86)], 10, INK), c.stroke([(32, 46), (32, 86)], 5, 0x515675), c.draw(box(22, 82, 20, 7, 2), 0x515675, edge=2)
    c.draw(box(19, 17, 26, 29, 4), 0xFFDF85 if lit else 0x443E6B, 0xF3AE3D if lit else 0x2F2A4E)
    if lit:
        c.fill(blob((32, 42), (26, 36), (32, 23), (38, 36)), 0xFFFDF5)
    c.fill(box(30.8, 17, 2.4, 29), INK, .5), c.draw(polygon((15, 18), (32, 5), (49, 18)), 0x515675, 0x2A2440)


def fire(c, second):
    c.fill(circle(40, 58, 36, 7), INK, .28)
    for x in range(10, 74, 12):
        c.draw(circle(x, 58 + abs(x - 40) * -.12 + 3, 7, 5.5), 0x7C839E, 0x515675, edge=2)
    for a, b in (((18, 56), (58, 44)), ((62, 56), (22, 44))):
        c.stroke([a, b], 12, INK), c.stroke([a, b], 7, 0x9C6242)
    w = 4 if second else 0
    c.draw(blob((40, 54), (22, 46), (24, 30), (31, 36), (36 + w, 8), (45, 26), (51 - w, 20), (57, 40)), 0xF3AE3D, 0xDB4D5B, edge=2), c.fill(blob((40, 53), (31, 46), (38, 26 + w), (48, 46)), 0xFFDF85)


def gate(c, _=None):
    for x in range(8, 124, 18):
        c.stroke([(x, 8), (x, 90)], 9, INK), c.stroke([(x, 8), (x, 90)], 4.6, 0x7C839E)
    for y in (22, 74):
        c.fill(box(0, y - 2, 128, 13), INK), c.fill(box(0, y, 128, 9), 0x515675), c.fill(box(0, y, 128, 3), 0xA9B0C4)
    c.draw(box(50, 38, 28, 27, 5), 0xF3AE3D, 0xC56A2E), c.fill(circle(64, 48, 4), INK), c.fill(polygon((62, 50), (66, 50), (68, 59), (60, 59)), INK)


def house(roof, roof_dark, sign=None):
    def paint(c, _=None):
        c.fill(box(8, 226, 272, 14, 7), INK, .28)
        c.draw(box(24, 108, 240, 124, 4), 0xF4E7CB, 0xCC9760, edge=3, lit=.95)
        for x in (24, 252):
            c.fill(box(x, 108, 12, 124), 0x6B4038)
        c.fill(box(24, 212, 240, 20), 0x7C839E)
        for x in range(28, 260, 29):
            c.fill(box(x, 215, 25, 14, 4), 0xA9B0C4)
        c.draw(polygon((72, 14), (216, 14), (282, 124), (6, 124)), roof, roof_dark, edge=3.4, lit=.97)
        for row in range(5):
            y = 32 + row * 20
            half = 72 + (y - 14) * .6
            c.stroke([(144 - half + 6, y), (144 + half - 6, y)], 2.6, roof_dark)
            for i in range(int(half * 2 // 24)):
                x = 144 - half + 14 + i * 24 + row % 2 * 11
                if x < 144 + half - 10:
                    c.stroke([(x, y - 13), (x, y)], 2.4, roof_dark)
        c.stroke([(70, 14), (218, 14)], 9, INK), c.stroke([(70, 14), (218, 14)], 5, 0xEBCB94)
        c.draw(box(206, -8 + 12, 24, 40, 2), 0x7C839E, 0x515675), c.draw(box(202, 2, 32, 9, 2), 0xA9B0C4, edge=2.4)
        for x in (52, 196):
            c.draw(box(x, 146, 40, 38, 4), 0x66BDEE, edge=3.4), c.fill(box(x + 3, 149, 14, 13), 0xB4E8FA), c.fill(box(x + 18.5, 146, 3, 38), 0x6B4038), c.fill(box(x, 163, 40, 3), 0x6B4038)
            c.draw(box(x - 4, 184, 48, 10, 3), 0x9C6242, edge=2)
            for i in range(4):
                c.fill(circle(x + 4 + i * 11, 183, 4.5), (0xDB4D5B, 0xFFDF85, 0xF58B7C, 0xFFFDF5)[i])
        c.draw(box(118, 150, 52, 82, 8), 0x6B4038, 0x3B1E22, edge=3.4), c.fill(box(124, 157, 40, 75, 5), 0x2A2440)
        if sign:
            c.stroke([(144, 126), (144, 134)], 4, INK), c.draw(box(106, 132, 76, 20, 5), 0xCC9760, 0x9C6242, edge=2.6, lit=.95), sign(c)
    return paint


def sign_shop(c):
    for x, color in ((124, 0xDB4D5B), (144, 0xFFDF85), (164, 0x7CC761)):
        c.draw(circle(x, 142, 6), color, edge=1.6)


def sign_inn(c):
    c.fill(box(124, 142, 40, 5, 1), 0x6B4038), c.fill(box(124, 136, 4, 12), 0x6B4038), c.fill(box(160, 139, 4, 9), 0x6B4038), c.fill(box(129, 137, 10, 5, 2), 0xFFFDF5), c.fill(box(139, 138, 21, 4, 1), 0x3B8FD6)


def notice(c, _=None):
    c.fill(circle(28, 60, 15, 4), INK, .28)
    c.stroke([(28, 34), (28, 59)], 9, INK), c.stroke([(28, 34), (28, 58)], 4.6, 0x6B4038), c.draw(box(4, 9, 48, 27, 4), 0xCC9760, 0x9C6242, lit=.93)
    for y, w in ((16, 34), (22, 26), (28, 31)):
        c.fill(box(11, y, w, 2.6, 1), 0x6B4038)


def mouth(c, _=None):
    """A boca da mina, na encosta."""
    c.draw(blob((4, 226), (10, 110), (64, 34), (150, 10), (240, 32), (300, 104), (316, 226)), 0x7C839E, 0x515675, edge=4)
    for x, y, r in ((52, 120, 20), (102, 54, 16), (232, 66, 22), (272, 136, 18), (40, 184, 15), (284, 192, 16)):
        c.fill(blob((x - r, y + r * .4), (x - r * .4, y - r * .5), (x + r * .6, y - r * .4), (x + r, y + r * .5), (x, y + r * .7)), 0xA9B0C4)
    c.fill(blob((88, 228), (92, 120), (124, 82), (160, 72), (196, 82), (228, 120), (232, 228)), 0x120E22)
    for x, y, w, h in ((84, 104, 20, 124), (216, 104, 20, 124), (72, 84, 176, 24)):
        c.draw(box(x, y, w, h, 3), 0x9C6242, 0x6B4038, edge=3, lit=.9)
    c.draw(box(147, 94, 26, 34, 5), 0x443E6B, 0x2F2A4E), c.stroke([(160, 84), (160, 95)], 3, INK)
    for x in (136, 178):
        c.fill(box(x, 196, 6, 32), 0x7C839E)


def beacon(c, lit):
    """O farol de dentro da montanha: uma taça de pedra, com o vidro em cima."""
    if lit:
        for r, a in ((112, .12), (88, .16), (62, .22)):
            c.fill(circle(112, 92, r), 0xFFDF85, a)
    c.fill(circle(112, 244, 84, 11), INK, .3)
    c.draw(polygon((66, 242), (76, 166), (148, 166), (158, 242)), 0xA9B0C4, 0x515675, edge=4)
    for y in (186, 206, 226):
        c.stroke([(72, y), (152, y)], 2.6, 0x515675)
    c.draw(box(50, 150, 124, 20, 5), 0xD8DDE8, 0x7C839E, edge=3.4)
    c.draw(box(66, 48, 92, 102, 12), 0xFFDF85 if lit else 0x443E6B, 0xF3AE3D if lit else 0x2F2A4E, edge=4)
    if lit:
        c.fill(blob((112, 144), (84, 124), (92, 94), (100, 102), (114, 58), (126, 92), (136, 88), (142, 122)), 0xF3AE3D), c.fill(blob((112, 142), (98, 126), (112, 84), (128, 124)), 0xFFFDF5)
    for x in (94, 127):
        c.fill(box(x, 48, 4, 102), INK, .6)
    c.draw(polygon((52, 52), (112, 12), (172, 52)), 0xF3AE3D, 0xC56A2E, edge=4), c.draw(circle(112, 12, 8), 0xFFDF85, edge=3)


def well(c, _=None):
    c.fill(circle(48, 84, 40, 8), INK, .28)
    c.draw(blob((8, 56), (88, 56), (84, 86), (48, 93), (12, 86)), 0xA9B0C4, 0x515675), c.draw(circle(48, 56, 41, 14), 0xD8DDE8, 0x7C839E), c.fill(circle(48, 57, 31, 9), 0x2A5FA5)
    for x in (14, 82):
        c.stroke([(x, 54), (x, 18)], 9, INK), c.stroke([(x, 54), (x, 18)], 4.6, 0x9C6242)
    c.draw(polygon((0, 22), (48, 0), (96, 22)), 0xDB4D5B, 0x9C2F4B)


def spark(c, second):
    """A lanterna do Anselmo no chão, e a marca do que se acha."""
    c.fill(circle(24, 42, 14, 4), INK, .28), c.draw(box(13, 16, 22, 24, 4), 0xF3AE3D, 0xC56A2E), c.fill(box(18, 21, 12, 14, 2), 0xFFFDF5 if second else 0xFFDF85), c.stroke(curve((15, 16), (24, 5), (33, 16)), 3.4, INK)


def one(width, height, paint):
    p = Picture(width, height)
    paint(Pen(p))
    return p


# ---- gente, rosto e luta ----
def walkers(who):
    p = Picture(WALKER[0] * len(POSES), WALKER[1] * len(FACING))
    for row, facing in enumerate(FACING):
        for column, pose in enumerate(POSES):
            person(p, who, facing, pose, column * WALKER[0], row * WALKER[1])
    return p


def face(who):
    p = Picture(160, 160)
    p.fill(box(0, 0, 160, 160, 22), INK), p.fill(box(5, 5, 150, 150, 18), 0x443E6B), p.fill(circle(80, 84, 66), 0x6E689A, .7)
    low = 7 if "crianca" in PEOPLE[who][7] else 0
    inner = Picture(160, 160)
    person(inner, who, "baixo", "parado", 80 - 32 * 3.1, 82 - (26 + low) * 3.1, 3.1, shadow=False)
    for y in range(5, 155):
        for x in range(5, 155):
            a = inner.rows[y][x * 4 + 3] / 255
            corner = max(0, abs(x + .5 - 80) - 57) ** 2 + max(0, abs(y + .5 - 80) - 57) ** 2
            if a and corner < 324:
                for i in range(3):
                    p.rows[y][x * 4 + i] = round(p.rows[y][x * 4 + i] * (1 - a) + inner.rows[y][x * 4 + i] * a)
    return p


FIGHTER, MOVES = (176, 192), ("parado", "respira", "ataca", "chama", "ferido", "caido")


def fighters():
    """Os três heróis na luta, um por fileira."""
    p = Picture(FIGHTER[0] * len(MOVES), FIGHTER[1] * len(TOOLS))
    for row, (who, tool) in enumerate(TOOLS.items()):
        for column, move in enumerate(MOVES):
            x, y, k = column * FIGHTER[0], row * FIGHTER[1], 2.2
            pose, hand = {"parado": ("parado", (42, 54)), "respira": ("junto", (42, 53)), "ataca": ("passo", (50, 46)), "chama": ("parado", (42, 36)), "ferido": ("parado", (34, 56)), "caido": ("parado", None)}[move]
            if move == "caido":
                person(p, who, "direita", pose, x + 170, y + 92, 1.95, 90, hurt=True, shadow=False)
            else:
                person(p, who, "direita", pose, x + (6 if move != "ferido" else 14), y + (14 if move != "ferido" else 6), k, 0 if move != "ferido" else -5, hand, tool, hurt=move == "ferido")
    return p


def foes():
    p = Picture(CELL * 2, CELL * len(FOES))
    for row, paint in enumerate(FOES.values()):
        for f in (0, 1):
            paint(Pen(p, f * CELL, row * CELL), f)
    return p


def boss():
    p = Picture(TALL * 2, TALL * 2)
    for f in range(4):
        dark(Pen(p, f % 2 * TALL, f // 2 * TALL), f)
    return p


# ---- os golpes: uma fileira cada, cinco quadros ----
def strikes():
    size, p = 160, Picture(160 * 5, 160 * 7)
    for row, paint in enumerate((cut, shine, flame, root, water, heal, gloom)):
        for f in range(5):
            paint(Pen(p, f * size + 80, row * size + 80), f)
    return p


def cut(c, f):
    first, last = ((-68, -30), (-68, 24), (-58, 68), (-8, 70), (36, 70))[f]
    way = [(x, x * .85 - 18 * math.cos(x / 44)) for x in range(first, last + 1, 4)]
    if len(way) > 1:
        for i, (a, b) in enumerate(zip(way, way[1:])):
            thick = math.sin((i + 1) / len(way) * math.pi) * 17 + 2
            c.stroke([a, b], thick + 7, 0xF3AE3D, .55)
        for i, (a, b) in enumerate(zip(way, way[1:])):
            c.stroke([a, b], math.sin((i + 1) / len(way) * math.pi) * 13 + 2, 0xFFFDF5)


def shine(c, f):
    r, a = (18, 44, 66, 72, 76)[f], (1, 1, .9, .55, .2)[f]
    c.fill(circle(0, 0, r), 0xFFDF85, a * .45)
    for i in range(8):
        t = math.radians(i * 45 + f * 9)
        c.fill(moved(polygon((0, -5 + f * .6), (r, 0), (0, 5 - f * .6)), 0, 0, 1, math.degrees(t)), 0xFFDF85 if i % 2 else 0xFFFDF5, a)
    c.fill(circle(0, 0, r * .36), 0xFFFDF5, a)


def flame(c, f):
    k, a = (.45, .8, 1.05, 1.1, 1)[f], (1, 1, 1, .75, .35)[f]
    up = (18, 6, -4, -14, -24)[f]
    for color, s in ((0xDB4D5B, 1), (0xF3AE3D, .74), (0xFFDF85, .46)):
        c.fill(moved(blob((0, 62), (-42, 40), (-46, 2), (-26, -16), (-18, 4), (-4, -66), (16, -22), (28, -40), (46, 2), (40, 42)), 0, up + 50 * (1 - s), k * s), color, a)


def root(c, f):
    h = (.25, .7, 1, 1, .6)[f]
    for x, tall, t in ((-38, 74, -12), (-14, 104, 5), (14, 92, -4), (38, 70, 14)):
        way = [(x + math.sin(i * 1.3) * 5 + t * i / 6, 68 - tall * h * i / 6) for i in range(7)]
        c.stroke(way, 15, INK), c.stroke(way, 9, 0x4FA65A)
        for i in (2, 4):
            c.fill(moved(polygon((0, -5), (15, 0), (0, 5)), *way[i], 1, 20 if i == 2 else 160), 0x7CC761)
        c.fill(polygon((way[-1][0] - 7, way[-1][1] + 2), (way[-1][0], way[-1][1] - 16), (way[-1][0] + 7, way[-1][1] + 2)), 0xB2E27A)


def water(c, f):
    for i in range(10):
        t, far = math.radians(i * 36 + 10), (14, 36, 56, 68, 76)[f]
        x, y, r = far * math.cos(t), far * math.sin(t) * .8 - 10 + f * f * 1.6, (13, 12, 10, 7, 4)[f] * (1 if i % 2 else .7)
        c.fill(circle(x, y, r + 2.4), 0x2A5FA5), c.fill(circle(x, y, r), 0x66BDEE), c.fill(circle(x - r * .3, y - r * .3, r * .35), 0xFFFDF5)
    if f < 3:
        c.fill(circle(0, 0, 30 - f * 5), 0xB4E8FA, .8 - f * .2)


def heal(c, f):
    c.fill(circle(0, 62, 46, 12), 0xB2E27A, (.3, .5, .5, .35, .15)[f])
    for i, (x, s) in enumerate(((-34, .8), (-12, 1.15), (14, .9), (36, 1.05))):
        y = 40 - f * 15 - (i * 29 % 40)
        a = max(0., 1 - abs(f - 2) * .28)
        for w, color in ((11, 0x2F7554), (5.5, 0xB2E27A)):
            c.stroke([(x - 9 * s, y), (x + 9 * s, y)], w * s, color, a), c.stroke([(x, y - 9 * s), (x, y + 9 * s)], w * s, color, a)


def gloom(c, f):
    r, a = (70, 58, 44, 28, 12)[f], (.35, .65, .9, .95, .6)[f]
    c.fill(circle(0, 0, r), 0x2A2440, a)
    for i in range(7):
        t = i * 51.4 + f * 34
        c.fill(moved(blob((r * .5, -6), (r * 1.15, 0), (r * .5, 9), (r * .2, 2)), 0, 0, 1, t), 0x5A3B8C, a)
    c.fill(circle(0, 0, r * .45), 0x120E22, a)


def strokes(shapes):
    """Cada desenho é uma lista de riscos, num quadro de 36 por 48."""
    p = Picture(36 * len(shapes), 48)
    for i, parts in enumerate(shapes):
        for width, color in ((11, INK), (5, 0xFFFFFF)):
            for part in parts:
                p.fill(line([(x + i * 36, y) for x, y in part], width), color)
    return p


def digits():
    """De 0 a 9, o mais e o menos: brancos com contorno, para a tela dar a cor."""
    arc = lambda cx, cy, rx, ry, a, b: [(cx + rx * math.cos(math.radians(t)), cy + ry * math.sin(math.radians(t))) for t in range(a, b + (1 if b > a else -1), 15 if b > a else -15)]
    shapes = ([arc(18, 24, 8, 13, 0, 360)], [[(12, 16), (19, 11), (19, 37)]], [arc(18, 19, 8, 8, 190, 380) + [(10, 37), (27, 37)]],
              [arc(17, 17.5, 8, 6.5, 200, 450) + arc(17, 30.5, 9, 7, 270, 510)], [[(23, 37), (23, 11), (9, 29), (28, 29)]], [[(26, 11), (12, 11), (11, 22)] + arc(17, 29, 9, 8.5, 235, 500)],
              [[(24, 11), (14, 19), (10, 28)] + arc(18, 29, 8.5, 8, 180, 540)], [[(10, 11), (27, 11), (16, 37)]], [arc(18, 17, 7, 6, 0, 360), arc(18, 30.5, 8.5, 7, 0, 360)],
              [arc(18, 19, 8.5, 8, 0, 360), [(26.5, 19), (24, 30), (15, 37)]], [[(9, 25), (27, 25)], [(18, 16), (18, 34)]], [[(9, 25), (27, 25)]])
    return strokes(shapes)


def letters():
    """De A a H, para dizer qual dos inimigos iguais é qual."""
    arc = lambda cx, cy, rx, ry, a, b: [(cx + rx * math.cos(math.radians(t)), cy + ry * math.sin(math.radians(t))) for t in range(a, b + 1, 15)]
    return strokes(([[(8, 37), (18, 11), (28, 37)], [(12, 29), (24, 29)]], [[(10, 24), (10, 37), (10, 11)] + arc(18, 17.5, 8, 6.5, -90, 90) + [(10, 24)] + arc(19, 30.5, 8, 6.5, -90, 90) + [(10, 37)]],
                    [arc(20, 24, 11, 13, 50, 310)], [[(10, 37), (10, 11)] + arc(15, 24, 12, 13, -90, 90) + [(10, 37)]],
                    [[(26, 11), (10, 11), (10, 37), (26, 37)], [(10, 24), (23, 24)]], [[(26, 11), (10, 11), (10, 37)], [(10, 24), (23, 24)]],
                    [[(20, 26), (30, 26)] + arc(19, 24, 11, 13, 15, 310)], [[(9, 11), (9, 37)], [(27, 11), (27, 37)], [(9, 24), (27, 24)]]))


# ---- os fundos ----
def mixed(a, b, t):
    t = max(0, min(1, t))
    return tuple((a >> s & 255) + ((b >> s & 255) - (a >> s & 255)) * t for s in (16, 8, 0))


def ridge(y, high, step, seed, width):
    return [(-10, 999)] + [(x, y - high * noise(x // step, 0, seed)) for x in range(-10, width + step, step)] + [(width + step, 999)]


def battle_field(p):
    p.each(lambda x, y: mixed(0x66BDEE, 0xFFF0CF, y / 210) if y < 260 else mixed(0x7CC761, 0x2F7554, (y - 250) / 230))
    p.fill([ridge(210, 90, 64, 3, 640)], 0x9DB6D8), p.fill([ridge(236, 60, 48, 5, 640)], 0x6E93B5), c_trees(p, 262, 0x3F8A5C, 7), c_trees(p, 276, 0x2F7554, 9)
    p.fill(polygon((-10, 262), (650, 262), (650, 490), (-10, 490)), 0x7CC761)
    for i in range(7):
        p.fill(circle(noise(i, 1) * 640, 290 + i * 28, 130, 12), 0x93D570 if i % 2 else 0x6BB857, .55)
    for i in range(46):
        x, y = noise(i, 2) * 640, 276 + noise(i, 3) * 196
        p.fill(line([(x - 4, y - 6), (x, y), (x + 4, y - 7)], 2.2), 0x4FA65A)


def c_trees(p, y, color, seed):
    for i in range(34):
        x, r = i * 20 - 10, 13 + noise(i, 0, seed) * 20
        p.fill(circle(x, y - r * .7, r), color)
    p.fill(box(-5, y - 6, 660, 30), color)


def battle_mine(p):
    p.each(lambda x, y: mixed(0x3A3560, 0x241F3A, math.hypot((x - 320) / 420, (y - 150) / 240)) if y < 262 else mixed(0x6E689A, 0x3A3560, (y - 262) / 200))
    for i in range(26):
        x, y, r = noise(i, 1) * 640, noise(i, 2) * 240, 16 + noise(i, 3) * 26
        p.fill(blob((x - r, y + r * .4), (x - r * .5, y - r * .5), (x + r * .6, y - r * .5), (x + r, y + r * .4), (x, y + r * .6)), 0x4A4572, .6)
    for x in (70, 320, 570):
        for bx, by, w, h in ((x - 76, 30, 20, 236), (x + 56, 30, 20, 236), (x - 92, 16, 184, 24)):
            p.fill(box(bx - 3, by - 3, w + 6, h + 6, 3), INK), p.fill(box(bx, by, w, h, 2), 0x8A5840), p.fill(box(bx, by, w if h < 40 else 6, 6 if h < 40 else h, 2), 0xB57F55)
    for x in (195, 445):
        p.fill(circle(x, 118, 78), 0xFFDF85, .09), p.fill(circle(x, 118, 48), 0xFFDF85, .12), p.fill(box(x - 11, 102, 22, 28, 4), INK), p.fill(box(x - 8, 105, 16, 22, 3), 0xFFDF85), p.fill(box(x - 14, 97, 28, 7, 2), 0x515675)
    for i in range(40):
        x, y, r = noise(i, 5) * 640, 276 + noise(i, 6) * 196, 4 + noise(i, 7) * 9
        p.fill(circle(x, y + 2, r * 1.5, r * .7), 0x3A3560, .6), p.fill(circle(x, y, r * 1.5, r * .7), 0x8A86B0, .7)


def battle_light(p):
    p.each(lambda x, y: mixed(0x5A3B8C, 0x120E22, math.hypot((x - 320) / 360, (y - 170) / 230)) if y < 268 else mixed(0x5C5878, 0x241F3A, (y - 268) / 190))
    for i in range(16):
        x, h = i * 43, 60 + noise(i, 1) * 120
        p.fill(polygon((x - 20, 0), (x + 20, 0), (x + 3, h), (x - 3, h)), 0x1C1730)
    c = Pen(p, 208, 24, 1)
    beacon(c, False)
    for i in range(20):
        x, h = noise(i, 2) * 640, 14 + noise(i, 3) * 34
        p.fill(polygon((x - h * .35, 272), (x, 272 - h), (x + h * .35, 272)), 0xB4E8FA, .5), p.fill(polygon((x - h * .1, 272), (x, 272 - h), (x + h * .35, 272)), 0xFFFDF5, .4)
    for i in range(8):
        p.fill(circle(320, 300 + i * 22, 300 - i * 20, 20), 0x6E689A, .1)


def cover(p):
    """A capa: a montanha de sal à noite, com o farol aceso lá dentro e Cinzal embaixo."""
    w, h = p.width, p.height
    p.each(lambda x, y: mixed(0x171331, 0x5A3B8C, (y / h) ** 1.4))
    for i in range(110):
        x, y, r = noise(i, 1) * w, noise(i, 2) * h * .6, .6 + noise(i, 3) * 1.5
        p.fill(circle(x, y, r), 0xFFFDF5, .4 + noise(i, 4) * .6)
    p.fill(polygon((140, 405), (250, 262), (330, 190), (402, 96), (446, 66), (500, 120), (560, 200), (660, 300), (760, 405)), 0x8A86B0)
    p.fill(polygon((446, 66), (500, 120), (560, 200), (660, 300), (760, 405), (520, 405), (470, 250), (480, 150)), 0x5C5878)
    p.fill(polygon((402, 96), (446, 66), (500, 120), (482, 138), (462, 120), (446, 146), (424, 122), (408, 136), (392, 112)), 0xFFFDF5)
    for r, a in ((118, .16), (88, .2), (60, .26)):
        p.fill(circle(440, 286, r), 0xFFDF85, a)
    p.fill(blob((392, 356), (386, 280), (414, 236), (446, 226), (482, 244), (500, 292), (494, 356)), 0x2A2440), p.fill(blob((400, 352), (396, 284), (420, 246), (446, 236), (476, 252), (490, 294), (484, 352)), 0xF3AE3D)
    p.fill(circle(440, 300, 48), 0xFFDF85), beacon(Pen(p, 392, 226, .43), True)
    for y, color, seed in ((368, 0x2F2A4E, 3), (392, 0x241F3A, 8)):
        c_trees(p, y, color, seed)
    for x, k in ((64, .34), (150, .42), (250, .36)):
        house(0x9C2F4B, 0x5B2E28)(Pen(p, x, 392 - 228 * k, k))
        for side in (52, 196):
            p.fill(box(x + side * k, 392 - 228 * k + 146 * k, 40 * k, 38 * k, 1), 0xFFDF85)
    p.fill(box(0, 388, w, h - 388), 0x1B1730)


def whole(width, height, paint):
    p = Picture(width, height, 0)
    paint(p)
    return p


def paint_all(wanted):
    made = {
        "dentro": lambda: sheet([over(paint) for paint in INSIDE], 8), "lutam": fighters, "inimigos": foes, "apaga-luz": boss, "golpes": strikes, "numeros": digits, "letras": letters, "branco": lambda: whole(8, 8, lambda p: p.fill(box(0, 0, 8, 8), 0xFFFFFF)),
        "bau": lambda: two(56, 50, chest), "lampiao": lambda: two(64, 94, lamp), "fogueira": lambda: two(80, 68, fire), "farol": lambda: two(224, 256, beacon), "lanterna": lambda: two(48, 48, spark),
        "grade": lambda: one(128, 96, gate), "placa": lambda: one(56, 66, notice), "boca": lambda: one(320, 230, mouth), "poco": lambda: one(96, 96, well),
        "casa-1": lambda: one(288, 244, house(0xDB4D5B, 0x9C2F4B)), "casa-2": lambda: one(288, 244, house(0x3B8FD6, 0x2A5FA5, sign_inn)), "casa-3": lambda: one(288, 244, house(0x4FA65A, 0x2F7554, sign_shop)), "casa-4": lambda: one(288, 244, house(0x8C5FC9, 0x5A3B8C)),
        "luta-campo": lambda: whole(640, 480, battle_field), "luta-mina": lambda: whole(640, 480, battle_mine), "luta-farol": lambda: whole(640, 480, battle_light), "capa": lambda: whole(854, 480, cover)}
    for who in PEOPLE:
        made[who] = lambda who=who: walkers(who)
        made[f"rosto-{who}"] = lambda who=who: face(who)
    for name, paint in made.items():
        if not wanted or name in wanted:
            paint().save(HERE / f"{name}.png")
    if not wanted or "campo" in wanted:
        rows = field()
        p = Picture(len(rows[0]) // 4, len(rows), None)
        p.rows, p.edge = rows, INK
        p.save(HERE / "campo.png")


if __name__ == "__main__":
    paint_all(sys.argv[1:])
