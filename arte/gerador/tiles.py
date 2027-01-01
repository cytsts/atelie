# SPDX-License-Identifier: MIT
"""Os azulejos: grama, terra, pedra e água, nos dois formatos de borda do mapa, e as peças do empurra-caixas."""
import math

from draw import PALETTE, Canvas, blob, line, oval, poly, rect, sheet, star

SIZE, HALF = 64, 32
GROUP = 64                                                  # azulejos por terreno na folha: 47 da regra dos vizinhos, 16 da dos lados e um enfeitado
TERRAINS = ("grama", "terra", "pedra", "agua")
UP, RIGHT, DOWN, LEFT = 1, 4, 16, 64                        # os lados, na soma dos oito vizinhos; os cantos ficam entre eles


def around_masks():
    """As 47 somas de vizinhos, em ordem crescente: um canto só conta com os dois lados dele. É o `around_mask` do motor."""
    good = lambda mask: all(not mask & corner or (mask & a and mask & b) for corner, a, b in
                            ((2, UP, RIGHT), (8, RIGHT, DOWN), (32, DOWN, LEFT), (128, LEFT, UP)))
    return [mask for mask in range(256) if good(mask)]


def sides_mask(index):
    """O azulejo da regra dos lados, 1 em cima, 2 à direita, 4 embaixo e 8 à esquerda, como soma de vizinhos sem canto nenhum."""
    return sum(side for bit, side in ((1, UP), (2, RIGHT), (4, DOWN), (8, LEFT)) if index & bit)


def distance(x, y, mask, side, top, bottom, r):
    """Quanto falta do ponto até a borda do terreno, em pontos: negativo é dentro. Cada quarto do azulejo só depende de três vizinhos dele."""
    right, low = x >= HALF, y >= HALF
    u, v = (SIZE - x if right else x), (SIZE - y if low else y)
    beside, over = mask & (RIGHT if right else LEFT), mask & (DOWN if low else UP)
    corner = mask & ((8 if low else 2) if right else (32 if low else 128))
    edge = bottom if low else top
    if beside and over:
        if corner:
            return -HALF
        r = min(6, side, edge)                              # o canto de dentro, que a beira do vizinho continua
        px, py = u - side + r, v - edge + r
        return -(math.hypot(max(px, 0), max(py, 0)) + min(max(px, py), 0) - r)
    if beside:
        return edge - v
    if over:
        return side - u
    qx, qy = side + r - u, edge + r - v
    return math.hypot(max(qx, 0), max(qy, 0)) + min(max(qx, qy), 0) - r


# Cada terreno: a beira (cor do contorno, da parede de baixo, da luz), o quanto ela ondula e se ele é fundo, como a água.
LOOKS = {"grama": ("grass0", "earth1", "grass3", 1.1, False), "terra": ("earth0", "earth1", "earth3", .6, False),
         "pedra": ("night", "stone0", "stone3", 0, False), "agua": ("water0", "water0", "water3", .9, True)}


def ground(name, decorated=False):
    """O meio do terreno, sem borda. O desenho não chega à beira do azulejo, e por isso vizinhos não mostram emenda."""
    c = Canvas(SIZE, SIZE)
    c.fill(rect(0, 0, SIZE, SIZE), {"grama": "grass2", "terra": "earth2", "pedra": "stone2", "agua": "water1"}[name])
    if name == "grama":
        for x, y in ((14, 20), (46, 14), (32, 42), (54, 50), (10, 54)):
            c.fill(line([(x - 3, y - 4), (x, y), (x + 3, y - 5)], 2), "grass1", .75)
        if decorated:
            for x, y, color in ((18, 36, "white"), (44, 30, "gold2"), (30, 16, "red2")):
                c.fill(line([(x, y + 1), (x, y + 9)], 2), "grass0")
                for turn in range(5):
                    a = math.radians(72 * turn - 90)
                    c.fill(oval(x + 3.6 * math.cos(a), y + 3.6 * math.sin(a), 2.7), color)
                c.fill(oval(x, y, 2.2), "gold1")
    elif name == "terra":
        for x, y, r in ((14, 16, 2.4), (44, 12, 1.8), (52, 40, 2.6), (24, 46, 2), (34, 28, 1.6), (10, 36, 1.5)):
            c.fill(oval(x, y, r * 1.3, r), "earth1", .55)
        if decorated:
            for x, y, r in ((22, 30, 7), (40, 38, 9), (42, 20, 5)):
                c.draw(oval(x, y, r, r * .8), "stone2", "stone1", "stone3", line_=2, away=(1.5, 2))
    elif name == "pedra":
        # Lajes de dois tamanhos; as juntas passam da beira e continuam no vizinho.
        for x, y, w, h in ((2, 2, 36, 28), (42, 2, 20, 28), (2, 34, 20, 28), (26, 34, 36, 28)):
            c.fill(rect(x - 1, y - 1, w + 2, h + 2, 5), "stone1")
            c.fill(rect(x, y, w, h, 4), "stone1", .6)
            c.fill(rect(x, y, w, h - 2.5, 4), "stone2")
            c.fill(line([(x + 5, y + 3), (x + w - 9, y + 3)], 2), "stone3", .8)
        if decorated:
            c.fill(line([(50, 8), (46, 15), (52, 19), (48, 26)], 2), "stone0")
            c.fill(line([(30, 42), (38, 46), (42, 54)], 2), "stone0")
            c.fill(blob((6, 50), (12, 46), (18, 52), (14, 58), (7, 57)), "grass1", .8)
    else:
        for x, y, w in ((8, 16, 16), (36, 28, 18), (12, 46, 20), (44, 54, 12)):
            c.fill(line([(x, y), (x + w * .25, y - 2.5), (x + w * .5, y), (x + w * .75, y - 2.5), (x + w, y)], 2.4), "water2", .8)
        if decorated:
            c.fill(oval(32, 32, 13, 11), "grass0")
            c.fill(oval(31.5, 30.5, 12, 9.5), "grass1")
            c.fill(poly((32, 31), (48, 22), (48, 30)), "water1")
            for turn in range(6):
                a = math.radians(60 * turn)
                c.fill(oval(27 + 4 * math.cos(a), 28 + 3 * math.sin(a), 3, 2.6), "red2")
            c.fill(oval(27, 28, 2), "gold2")
    return c


def mix(under, over, amount):
    return tuple(a + (b - a) * amount for a, b in zip(under, over))


def cut(name, base, mask, narrow):
    """O terreno recortado pela borda que os vizinhos pedem. `narrow`: a faixa estreita da regra dos lados, para caminho, muro, cerca viva e canal."""
    edge, wall, light, wave, deep = LOOKS[name]
    side, top, bottom, r = (14, 12, 18, 9) if narrow else (5, 5, 11, 13)
    thick = 0 if deep else 6                                # a altura da parede que se vê embaixo
    edge, wall, light = PALETTE[edge], PALETTE[wall], PALETTE[light]
    out, cover = Canvas(SIZE, SIZE), lambda d: min(max(.5 - d, 0), 1)
    for y in range(SIZE):
        for x in range(SIZE):
            px, py, at = x + .5, y + .5, (y * SIZE + x) * 4
            far = distance(px, py, mask, side, top, bottom - thick, r)
            if far <= -HALF:
                out.data[at:at + 4] = base.data[at:at + 4]
                continue
            ripple = wave * math.cos(px * math.tau / 16) * math.cos(py * math.tau / 16)
            shape = cover(far + ripple)
            if shape <= 0:
                continue
            near = distance(px, py, mask, side, top, bottom, r) + ripple if thick else far + ripple
            color = tuple(base.data[at:at + 3])
            if deep:                                        # a água fica mais baixa: a margem faz sombra em cima e espuma embaixo
                shore = distance(px, py, mask, side + 1, top + 7, bottom, r) + ripple
                color = mix(color, edge, .55 * cover(-shore - .5) * (shore > -HALF))
                color = mix(color, light, cover(abs(far + ripple + 4.5) - 1) * .9)
                color = mix(color, edge, cover(-(far + ripple) - 2.5))
            else:
                color = mix(color, light, cover(abs(near + 4.2) - 1.2) * .85)
                color = mix(color, edge, cover(-near - 2.5))
                if thick:
                    color = mix(color, wall, cover(-near))
                    color = mix(color, edge, cover(-(far + ripple) - 2.5))
            out.data[at:at + 4] = bytes([*(int(v + .5) for v in color), int(shape * 255 + .5)])
    return out


def terrains():
    """A folha dos quatro terrenos, 16 por fileira: em cada grupo de 64, os 47 dos vizinhos, os 16 dos lados e um enfeitado."""
    cells = []
    for name in TERRAINS:
        base = ground(name)
        cells += [cut(name, base, mask, False) for mask in around_masks()]
        cells += [cut(name, base, sides_mask(index), True) for index in range(16)]
        cells.append(ground(name, decorated=True))
    return sheet(cells, 16, margin=2, gap=4, repeat=2)


PUZZLE = ("chao", "parede", "alvo", "caixa", "caixa-no-alvo", "buraco", "gelo", "porta")


def puzzle():
    """As peças do empurra-caixas, na ordem de PUZZLE."""
    cells = {name: Canvas(SIZE, SIZE) for name in PUZZLE}
    for name in ("chao", "parede", "alvo", "buraco", "gelo", "porta"):
        c = cells[name]
        c.fill(rect(0, 0, 64, 64), "earth3")
        c.fill(rect(1.5, 1.5, 61, 61, 5), "cream")
        c.fill(line([(8, 6), (40, 6)], 2), "white", .8)
    wall = cells["parede"]
    wall.fill(rect(0, 0, 64, 64), "night")
    for y, xs in ((2, ((-14, 30), (18, 30), (50, 30))), (23, ((2, 28), (34, 28))), (44, ((-14, 30), (18, 30), (50, 30)))):
        for x, w in xs:
            wall.fill(rect(x, y, w, 18, 4), "dusk")
            wall.fill(rect(x, y, w, 15, 4), "stone1")
            wall.fill(line([(x + 5, y + 3.5), (x + w - 10, y + 3.5)], 2), "stone2")
    goal = cells["alvo"]
    goal.fill(oval(32, 32, 19), "red1", .25)
    goal.fill(line(oval(32, 32, 19)[0], 4, closed=True), "red1")
    goal.fill(star(32, 33, 10, .5), "red1")
    for name, body, dark, pale in (("caixa", "earth2", "earth1", "earth3"), ("caixa-no-alvo", "grass2", "grass1", "grass3")):
        c = cells[name]
        c.fill(rect(6, 10, 54, 51, 8), "ink", .25)
        c.draw(rect(6, 5, 52, 52, 6), dark, line_=3)
        c.fill(rect(13, 12, 38, 38, 2), body)
        for y in (24.5, 37.5):
            c.fill(line([(14, y), (50, y)], 2), dark)
        c.fill(line([(17, 46), (47, 16)], 9), dark)
        c.fill(line([(17, 46), (47, 16)], 5), pale)
        c.fill(line([(10, 8.5), (54, 8.5)], 2.5), pale)
        for x in (10.5, 53.5):
            for y in (11, 51.5):
                c.fill(oval(x, y, 2), "ink")
    check = cells["caixa-no-alvo"]
    check.draw(oval(32, 31, 13), "white", "cream", line_=2.5)
    check.fill(line([(26, 31), (30.5, 36), (39, 26)], 4.5), "grass0")
    hole = cells["buraco"]
    hole.fill(oval(32, 34, 24, 22), "earth2")
    hole.fill(oval(32, 34, 21, 19), "ink")
    hole.fill(oval(32, 39, 17, 13), "night")
    ice = cells["gelo"]
    ice.fill(rect(0, 0, 64, 64), "water2")
    ice.fill(rect(1.5, 1.5, 61, 61, 5), "water3")
    for a, b in (((12, 26), (26, 12)), ((18, 32), (32, 18)), ((40, 54), (54, 40))):
        ice.fill(line([a, b], 3), "white", .9)
    door = cells["porta"]
    door.draw(rect(12, 7, 40, 54, 14), "earth1", "earth0", line_=3)
    for x in (25, 39):
        door.fill(line([(x, 12), (x, 58)], 2), "earth0")
    door.draw(oval(44, 37, 3), "gold1", line_=2)
    door.fill(rect(0, 61, 64, 3), "earth3")
    return sheet(list(cells.values()), 8, margin=2, gap=4, repeat=2)
