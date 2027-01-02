# SPDX-License-Identifier: MIT
"""Os inimigos, virados para a esquerda, em quadros de 192 por 192: dois de cada, que respiram. O chefe tem 320 por 320 e quatro: inteiro e com o casco rachado."""
import math

from gente import INK, Pen, blob, curve, moved
from pincel import box, circle, line, polygon

CELL, TALL = 192, 320


def eye(c, x, y, r, color, pupil=True):
    c.fill(circle(x, y, r + 2), INK), c.fill(circle(x, y, r), color)
    if pupil:
        c.fill(circle(x - r * .25, y, r * .45, r * .7), INK)


def rat(c, f):
    low = f * 3
    c.fill(circle(98, 172, 66, 9), INK, .25)
    c.stroke(curve((150, 150), (176, 140), (180, 112), (166, 100)), 10, INK), c.stroke(curve((150, 150), (176, 140), (180, 112), (166, 100)), 5, 0xF58B7C)
    for x in (80, 132):
        c.stroke([(x, 150), (x - 8, 168)], 15, INK), c.stroke([(x, 150), (x - 8, 167)], 8, 0xF58B7C)
    c.draw(blob((160, 150), (158, 112 + low), (122, 88 + low), (84, 98 + low), (58, 132 + low), (70, 158), (120, 164)), 0xA9B0C4, 0x6E689A, 0xD8DDE8)
    for x, y, r, t in ((142, 96, 17, 20), (118, 82, 21, 2), (96, 90, 14, -18)):  # o sal que cresceu nas costas
        c.draw(moved(polygon((-r * .5, 8), (-r * .35, -r * .7), (0, -r * 1.3), (r * .4, -r * .6), (r * .5, 8)), x, y + low, 1, t), 0xFFFDF5, 0xB4E8FA, edge=2.2)
    c.draw(circle(82, 108 + low, 13, 15), 0xF58B7C, 0xDB4D5B)
    c.draw(blob((84, 112 + low), (62, 106 + low), (30, 134 + low), (22, 146 + low), (44, 156 + low), (80, 152 + low)), 0xA9B0C4, 0x6E689A)
    c.fill(circle(24, 144 + low, 6), INK), c.fill(polygon((34, 153 + low), (42, 155 + low), (37, 166 + low)), 0xFFFDF5)
    eye(c, 57, 128 + low, 6, 0xFFDF85)
    for y in (-3, 4):
        c.stroke([(38, 146 + low + y), (20, 150 + low + y * 3)], 1.6, INK)


def bat(c, f):
    tip, y = ((-26, 92), (22, 86))[f]
    for s in (-1, 1):
        at = lambda dx, dy: (96 + s * dx, y + dy)
        c.draw(polygon(at(16, -8), at(40, tip * .7 - 12), at(84, tip - 6), at(76, tip * .6 + 22), at(58, tip * .35 + 12), at(48, tip * .2 + 32), at(32, 16), at(16, 26)), 0x8C5FC9, 0x5A3B8C, edge=3)
        for ex, ey in ((84, tip - 6), (60, tip * .4 + 10)):
            c.stroke([at(18, -4), at(ex * .96, ey)], 3.5, 0x5A3B8C)
        c.draw(polygon(at(8, -26), at(20, -58), at(36, -18)), 0x8C5FC9, 0xF58B7C)
    c.draw(circle(96, y, 36, 35), 0x8C5FC9, 0x5A3B8C, 0xC3A0F0)
    for x in (80, 106):                                     # olhos que não enxergam
        c.stroke(curve((x - 8, y - 4), (x, y + 1), (x + 8, y - 4)), 4, INK)
    c.draw(polygon((88, y + 6), (98, y + 6), (93, y + 12)), 0xF58B7C, edge=1.5)
    c.fill(blob((78, y + 17), (94, y + 15), (110, y + 17), (94, y + 28)), INK)
    for x in (84, 100):
        c.fill(polygon((x - 4, y + 17), (x + 4, y + 17), (x, y + 27)), 0xFFFDF5)


def slime(c, f):
    w, h = ((74, 92), (80, 82))[f]
    base = 168
    c.fill(circle(96, 170, 82, 9), INK, .25)
    c.draw(blob((96 - w, base - 8), (96 - w * .9, base - h * .5), (96 - w * .5, base - h * .9), (92, base - h), (96 + w * .5, base - h * .88), (96 + w * .9, base - h * .45), (96 + w, base - 8), (96 + w * .5, base), (96 - w * .6, base)), 0x3B8FD6, 0x2A5FA5, 0xB4E8FA)
    for x, y, r in ((130, 50, 9), (118, 24, 5), (142, 30, 6), (66, 30, 6)):
        c.fill(circle(x, base - h * .2 - y * .5, r), 0x66BDEE, .8), c.fill(circle(x - 2, base - h * .2 - y * .5 - 2, r * .35), 0xFFFDF5, .9)
    eye(c, 66, base - h * .5, 11, 0xFFFDF5), eye(c, 102, base - h * .54, 8, 0xFFFDF5)
    c.fill(blob((56, base - 26), (84, base - 22), (114, base - 28), (86, base - 12)), INK), c.fill(blob((68, base - 20), (86, base - 18), (100, base - 21), (86, base - 15)), 0xDB4D5B)
    for x, d in ((34, 16), (150, 22)):
        c.draw(blob((x - 6, base - 30), (x + 6, base - 30), (x + 7, base - 30 + d), (x, base - 23 + d), (x - 7, base - 30 + d)), 0x66BDEE, 0x3B8FD6, edge=2)


def spider(c, f):
    low = f * 4
    c.fill(circle(96, 172, 70, 8), INK, .25)
    for s in (-1, 1):
        for i, (kx, ky, ex) in enumerate(((36, 62, 62), (50, 74, 84), (40, 90, 74), (26, 104, 52))):
            way = [(96 + s * 14, 118 + low), (96 + s * kx, ky + low + (i % 2) * 3), (96 + s * ex, 168)]
            c.stroke(way, 11, INK), c.stroke(way, 4.5, 0x6E689A)
    c.draw(circle(118, 96 + low, 44, 40), 0x443E6B, 0x2F2A4E, 0x6E689A)
    for x, y, r in ((112, 84, 9), (132, 98, 7), (108, 108, 6)):
        c.fill(circle(x, y + low, r), 0xDB4D5B), c.fill(circle(x, y + low, r * .5), 0xF3AE3D)
    c.draw(circle(70, 122 + low, 28, 25), 0x443E6B, 0x2F2A4E, 0x6E689A)
    for x, y, r in ((56, 116, 6), (72, 112, 7), (48, 127, 3.6), (82, 124, 3.6)):
        eye(c, x, y + low, r, 0xFFDF85)
    for x in (58, 72):
        c.draw(polygon((x - 5, 138 + low), (x + 5, 138 + low), (x - 2, 154 + low)), 0xFFFDF5, edge=2)


def stump(c, f):
    low = f * 2
    c.fill(circle(96, 176, 74, 9), INK, .25)
    for a, b in (((60, 150), (32, 174)), ((132, 150), (164, 174)), ((84, 156), (74, 178)), ((112, 156), (122, 178))):
        c.stroke([a, b], 22, INK), c.stroke([a, b], 14, 0x6B4038)
    for s, lift in ((-1, -14 if f else 0), (1, 0)):          # os braços são escoras
        a, b, d = (96 + s * 46, 100 + low), (96 + s * 76, 112 + lift), (96 + s * 82, 78 + lift)
        c.stroke([a, b, d], 20, INK), c.stroke([a, b, d], 12, 0x9C6242)
    c.draw(blob((50, 48 + low), (142, 48 + low), (146, 110 + low), (152, 158), (96, 166), (40, 158), (46, 110 + low)), 0x9C6242, 0x6B4038, 0xCC9760)
    c.draw(circle(96, 46 + low, 47, 15), 0xEBCB94, 0xCC9760)
    c.fill(line(circle(96, 46 + low, 28, 8)[0], 2), 0x9C6242), c.fill(circle(96, 46 + low, 8, 3), 0x9C6242)
    for x in (64, 126):
        c.stroke([(x, 68 + low), (x + 3, 92 + low)], 2.5, 0x6B4038)
    for x, t in ((74, 8), (110, -8)):
        c.fill(blob((x - 15, 92 + low - t), (x + 15, 92 + low + t), (x + 11, 106 + low), (x - 11, 106 + low)), INK), c.fill(circle(x - 3, 99 + low, 5), 0xB2E27A)
    c.fill(blob((62, 128 + low), (80, 122 + low), (98, 129 + low), (118, 122 + low), (128, 132 + low), (96, 146 + low)), INK)
    for x in (76, 96, 114):
        c.fill(polygon((x - 6, 126 + low), (x + 5, 126 + low), (x, 137 + low)), 0xEBCB94)
    for x, y, t in ((138, 40, 30), (150, 46, 70), (52, 38, -40)):
        c.draw(moved(blob((0, 0), (9, -10), (0, -25), (-9, -10)), x, y + low, 1, t), 0x7CC761, 0x4FA65A, edge=2)


def ember(c, f):
    w = (0, 7)[f]
    c.fill(circle(96, 174, 46, 7), INK, .22)
    c.fill(circle(96, 110, 86), 0xF3AE3D, .12), c.fill(circle(96, 112, 68), 0xF3AE3D, .14)
    c.draw(blob((96, 164), (48, 146), (38, 108), (54 - w, 70), (64, 88), (78 + w, 30), (98, 66), (118 + w, 42), (126, 84), (146 - w, 72), (154, 112), (140, 148)), 0xDB4D5B, 0x9C2F4B)
    c.fill(blob((96, 158), (58, 140), (54, 110), (66, 92), (84 + w, 58), (100, 86), (118, 74), (134, 112), (130, 142)), 0xF3AE3D)
    c.fill(blob((94, 154), (72, 138), (72, 116), (92, 88 + w), (110, 112), (118, 136)), 0xFFDF85)
    for x in (76, 104):
        c.fill(blob((x - 10, 112), (x + 8, 118), (x + 6, 130), (x - 8, 130)), INK), c.fill(circle(x - 1, 124, 3), 0xFFFDF5)
    c.fill(blob((74, 140), (92, 136), (110, 140), (92, 150)), 0x9C2F4B)
    for x, y, r in ((40, 52, 5), (152, 44, 6), (134, 22, 4)):
        c.fill(circle(x, y - w, r + 2), 0xDB4D5B), c.fill(circle(x, y - w, r), 0xFFDF85)


def miner(c, f):
    up = -f * 4
    c.fill(circle(96, 178, 52, 7), INK, .25)
    c.stroke([(40, 150 + up), (66, 52 + up)], 11, INK), c.stroke([(40, 150 + up), (66, 52 + up)], 5.5, 0x9C6242)  # a picareta
    way = curve((30, 66 + up), (52, 44 + up), (76, 46 + up), (98, 62 + up))
    c.stroke(way, 14, INK), c.stroke(way, 7.5, 0xA9B0C4)
    c.draw(blob((62, 84 + up), (132, 84 + up), (146, 124 + up), (150, 158 + up), (132, 170 + up), (118, 158 + up), (100, 174 + up), (80, 158 + up), (62, 170 + up), (48, 156 + up), (52, 120 + up)), 0x2A5FA5, 0x443E6B, 0x3B8FD6)
    c.fill(polygon((84, 86 + up), (110, 86 + up), (98, 116 + up)), INK)
    for y in (122, 138, 152):
        c.fill(circle(98, y + up, 3.4), 0xFFDF85)
    c.stroke([(66, 98 + up), (50, 112 + up), (54, 124 + up)], 21, INK), c.stroke([(66, 98 + up), (50, 112 + up), (54, 124 + up)], 13, 0x2A5FA5)
    c.draw(circle(54, 128 + up, 9), 0x6E689A, 0x443E6B)
    c.stroke([(130, 98 + up), (150, 124 + up)], 21, INK), c.stroke([(130, 98 + up), (150, 124 + up)], 13, 0x2A5FA5)
    c.fill(blob((66, 54 + up), (124, 54 + up), (124, 82 + up), (96, 94 + up), (70, 82 + up)), INK)  # dentro do casaco, nada
    for x in (80, 104):
        c.fill(circle(x, 70 + up, 8), 0x66BDEE, .3), c.fill(circle(x, 70 + up, 4), 0xB4E8FA)
    top = [(96 + 38 * math.cos(math.radians(a)), 56 + up + 34 * math.sin(math.radians(a))) for a in range(180, 361, 10)]
    c.draw([top], 0xF3AE3D, 0xC56A2E, 0xFFDF85), c.draw(box(50, 52 + up, 92, 9, 4), 0xC56A2E, edge=2.4)
    c.draw(circle(78, 38 + up, 11), 0xA9B0C4, 0x515675), c.fill(circle(77, 38 + up, 6), 0x443E6B)


def dark(c, f):
    """O Apaga-luz: um apagador de velas do tamanho de uma casa, com o que ele já apagou pendurado."""
    up, cracked = -5 * (f % 2), f > 1
    c.fill(circle(160, 302, 120, 13), INK, .35)
    for r, a in ((150, .1), (120, .12)):
        c.fill(circle(160, 170 + up, r), 0x2A2440, a)
    c.draw(blob((112, 118 + up), (208, 118 + up), (238, 190 + up), (262, 290), (226, 276), (204, 304), (174, 280), (148, 306), (118, 280), (90, 302), (60, 286), (84, 196 + up)), 0x443E6B, 0x2F2A4E, 0x6E689A, edge=4)
    for s, by in ((-1, 0), (1, 8)):
        way = curve((160 + s * 52, 142 + up), (160 + s * 104, 158 + up + by), (160 + s * 116, 214 + up + by))
        c.stroke(way, 27, INK), c.stroke(way, 18, 0x443E6B)
        for spread in (-16, -3, 11):
            tip = curve((160 + s * 116, 212 + up + by), (160 + s * (118 + spread), 236 + up + by), (160 + s * (112 + spread * 1.5), 262 + up + by))
            c.stroke(tip, 11, INK), c.stroke(tip, 5, 0xA9B0C4)
    for x, y in ((128, 214), (164, 236), (198, 208)):        # as lanternas de Cinzal, apagadas
        c.stroke([(x, y - 30 + up), (x, y - 12 + up)], 3, 0x7C839E)
        c.draw(box(x - 10, y - 12 + up, 20, 25, 4), 0x515675, 0x2A2440, edge=2.4), c.fill(box(x - 5, y - 6 + up, 10, 13, 2), 0x2A2440)
    c.fill(circle(160, 128 + up, 62, 24), INK)
    c.fill(circle(160, 122 + up, 50, 18), 0x120E22)
    for x in (134, 180):
        c.fill(circle(x, 124 + up, 15), 0xC3A0F0 if not cracked else 0xF58B7C, .25), c.fill(circle(x, 124 + up, 7, 5), 0xFFFDF5)
    c.draw(polygon((160, 12 + up), (176, 20 + up), (232, 118 + up), (222, 128 + up), (160, 108 + up), (98, 128 + up), (88, 118 + up), (144, 20 + up)), 0x7C839E, 0x515675, 0xD8DDE8, edge=4)
    c.stroke(curve((92, 118 + up), (160, 98 + up), (228, 118 + up)), 9, 0xA9B0C4), c.draw(circle(160, 14 + up, 11), 0xF3AE3D, 0xC56A2E)
    for x, y in ((122, 88), (198, 88), (160, 74)):
        c.fill(circle(x, y + up, 4), 0x443E6B)
    if cracked:
        for way in (((164, 30), (152, 52), (170, 66), (154, 92)), ((192, 62), (180, 78), (194, 98)), ((130, 60), (138, 76), (122, 96))):
            way = [(x, y + up) for x, y in way]
            c.stroke(way, 7, INK), c.stroke(way, 2.5, 0x8C5FC9)


FOES = {"rato-de-sal": rat, "morcego-cego": bat, "limo-de-poco": slime, "aranha-de-fuligem": spider, "toco-andante": stump, "brasa-solta": ember, "mineiro-oco": miner}
