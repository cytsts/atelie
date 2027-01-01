# SPDX-License-Identifier: MIT
"""A gente do jogo, desenhada uma vez só: a mesma função faz quem anda pelo mapa, o rosto da conversa e quem luta. Quem a usa é pintar.py."""
import math

from pincel import box, circle, line, polygon

INK = 0x2A2440


def blob(*points, smooth=6):
    """Uma curva fechada e macia que passa por todos os pontos."""
    out, n = [], len(points)
    for i in range(n):
        p0, p1, p2, p3 = (points[(i + k) % n] for k in (-1, 0, 1, 2))
        for s in range(smooth):
            t = s / smooth
            out.append(tuple(.5 * (2 * p1[k] + (p2[k] - p0[k]) * t + (2 * p0[k] - 5 * p1[k] + 4 * p2[k] - p3[k]) * t * t + (3 * p1[k] - p0[k] - 3 * p2[k] + p3[k]) * t ** 3) for k in (0, 1)))
    return [out]


def curve(*points, smooth=8):
    """Os pontos de uma curva aberta que passa por todos: serve para `line`."""
    full, out = [points[0], *points, points[-1]], []
    for i in range(len(points) - 1):
        p0, p1, p2, p3 = full[i:i + 4]
        for s in range(smooth):
            t = s / smooth
            out.append(tuple(.5 * (2 * p1[k] + (p2[k] - p0[k]) * t + (2 * p0[k] - 5 * p1[k] + 4 * p2[k] - p3[k]) * t * t + (3 * p1[k] - p0[k] - 3 * p2[k] + p3[k]) * t ** 3) for k in (0, 1)))
    return out + [points[-1]]


def moved(shape, x=0, y=0, scale=1, turn=0, flip=False):
    """A forma girada em volta do zero, em graus, aumentada e levada até (x, y)."""
    c, s = math.cos(math.radians(turn)), math.sin(math.radians(turn))
    return [[(x + (px * c - py * s) * scale * (-1 if flip else 1), y + (px * s + py * c) * scale) for px, py in part] for part in shape]


class Pen:
    """Desenha numa figura com outra medida: (x, y) é onde fica o zero, e `k`, quanto cada unidade cresce."""

    def __init__(self, picture, x=0, y=0, k=1, flip=False, turn=0, wide=0):
        self.picture, self.x, self.y, self.k, self.flip, self.turn, self.wide = picture, x, y, k, flip, turn, wide

    def place(self, shape):
        if self.flip:
            shape = [[(self.wide - x, y) for x, y in part][::-1] for part in shape]
        return moved(shape, self.x, self.y, self.k, self.turn)

    def fill(self, shape, color, opacity=1):
        self.picture.fill(self.place(shape), color, opacity)

    def stroke(self, points, width, color, opacity=1):
        self.fill(line(points, width), color, opacity)

    def draw(self, shape, color, shade=None, light=None, edge=2.6, lit=.84):
        """O jeito da casa: contorno escuro, a sombra na forma inteira, a cor por cima, um pouco menor e para cima e à esquerda, e um fio de luz."""
        for part in shape if edge else []:
            self.fill([contour for contour in line(part + part[:1], edge * 2)], INK)
        self.fill(shape, shade if shade is not None else color)
        if shade is not None:
            for part in shape:
                xs, ys = [x for x, _ in part], [y for _, y in part]
                cx, cy = min(xs) + (max(xs) - min(xs)) * .36, min(ys) + (max(ys) - min(ys)) * .3
                self.fill([[(cx + (x - cx) * lit, cy + (y - cy) * lit) for x, y in part]], color)
                if light is not None:
                    self.fill(circle(cx - (cx - min(xs)) * .25, cy - (cy - min(ys)) * .35, (max(xs) - min(xs)) * .1, (max(ys) - min(ys)) * .07), light, .9)


# pele, sombra, cabelo, sombra, roupa, sombra, calça, e o jeito: o cabelo e o que mais a pessoa tem
PEOPLE = {
    "dalva": (0xEAA880, 0xB96F55, 0x5B2E28, 0x3B1E22, 0xF3AE3D, 0xC56A2E, 0x443E6B, {"trança", "capuz"}),
    "tiao": (0x9C6242, 0x6B4038, 0x2A2440, 0x1B1830, 0x4FA65A, 0x2F7554, 0x6B4038, {"curto", "barba"}),
    "nara": (0xC98A62, 0x94583F, 0xD8DDE8, 0xA9B0C4, 0x8C5FC9, 0x5A3B8C, 0x2F7554, {"longo", "folha"}),
    "amalia": (0xFAD3AC, 0xEAA880, 0xD8DDE8, 0xA9B0C4, 0x3B8FD6, 0x2A5FA5, 0x443E6B, {"coque", "xale"}),
    "bento": (0xFAD3AC, 0xEAA880, 0x9C6242, 0x6B4038, 0xDB4D5B, 0x9C2F4B, 0x6B4038, {"careca", "bigode", "avental"}),
    "celeste": (0x9C6242, 0x6B4038, 0x3B1E22, 0x2A2440, 0x66BDEE, 0x3B8FD6, 0x2A5FA5, {"longo", "avental"}),
    "zeca": (0xEAA880, 0xB96F55, 0xC56A2E, 0x9C2F4B, 0xFFDF85, 0xF3AE3D, 0x2A5FA5, {"curto", "crianca"}),
}
FACING = ("baixo", "cima", "esquerda", "direita")
POSES = ("parado", "pisca", "passo", "junto", "outro-passo", "junto-de-novo")
WALKER = (64, 80)


def person(picture, who, facing, pose, x=0, y=0, k=1., turn=0, hand=None, tool=None, hurt=False, shadow=True):
    """Uma pessoa num lugar de 64 por 80. `hand`: onde vai a mão da frente, de lado; `tool`: o que está nela."""
    skin, skin_dark, hair, hair_dark, cloth, cloth_dark, trousers, style = PEOPLE[who]
    c = Pen(picture, x, y, k, facing == "esquerda", turn, 64)
    small = "crianca" in style
    step = {"passo": 1, "outro-passo": -1}.get(pose, 0)
    up = (0 if step else -1.5 if pose.startswith("junto") else 0) + (7 if small else 0)
    side, back = facing in ("esquerda", "direita"), facing == "cima"
    hy = 26 + up
    if shadow:
        c.fill(circle(32, 73, 16, 4.5), INK, .25)
    if side:
        for swing in (-step, step):
            fx, fy = 32 + swing * 8, 71 - (2 if swing < 0 else 0)
            c.stroke([(32, 58), (fx, fy)], 13, INK), c.stroke([(32, 58), (fx, fy - 3)], 7.5, trousers), c.stroke([(fx - 1, fy), (fx + 3, fy)], 6.5, 0x6B4038)
    else:
        for sign in (-1, 1):
            lift = 5 if step == sign else 0
            at = 32 + sign * 6.5
            c.stroke([(at, 58), (at, 71 - lift)], 13, INK), c.stroke([(at, 58), (at, 68 - lift)], 7.5, trousers), c.stroke([(at - 1, 71 - lift), (at + 1, 71 - lift)], 6.5, 0x6B4038)

    def arm(ax, ay, bx, by):
        c.stroke([(ax, ay), (bx, by)], 12, INK), c.stroke([(ax, ay), (bx, by)], 6.5, cloth_dark), c.fill(circle(bx, by, 3.6), skin)

    def mane():
        if "longo" in style:
            c.draw(blob((14, hy - 2), (28, hy - 17), (42, hy - 4), (34, hy + 8), (28, hy + 25), (16, hy + 27), (11, hy + 12)) if side else
                   blob((15, hy - 2), (32, hy - 17), (49, hy - 2), (51, hy + 15), (45, hy + 27), (32, hy + 24), (19, hy + 27), (13, hy + 15)), hair, hair_dark)
        if "coque" in style:
            c.draw(circle(20 if side else 32, hy - 16, 8, 7), hair, hair_dark)

    if not back:
        mane()
    if side:
        arm(31, 47 + up, 32 + step * 9, 57 + up)
    else:
        for sign in (-1, 1):
            arm(32 + sign * 12, 47 + up, 32 + sign * 14.5, 57 + up - (4 if step == -sign else 0))
    wide, low = 9.5 if side else 12.5, 55 if small else 61
    c.draw(blob((34 - wide, 41 + up), (30 + wide, 41 + up), (32 + wide, 52 + up), (31.5 + wide, low + up), (32.5 - wide, low + up), (32 - wide, 52 + up)), cloth, cloth_dark)
    if "avental" in style and not back:
        c.fill(box((33 if side else 25), 45 + up, (8 if side else 14), 16, 3), 0xF4E7CB)
    elif "xale" in style:
        c.fill(polygon((32 - wide, 42 + up), (32 + wide, 42 + up), (32 + wide * .2, 53 + up), (32 - wide * .2, 53 + up)), 0xF58B7C)
    elif not small:
        c.fill(box(32.6 - wide, 55 + up, 2 * wide - 1.2, 3.6), 0x6B4038)
        if not back:
            c.fill(box(37 if side else 29.5, 54.4 + up, 5, 4.8, 1), 0xFFDF85)
    if back:
        mane()
    if "trança" in style:                                   # por trás do pescoço, sobre o ombro
        for i in range(4):
            at = (23 - i * .8, hy + 8 + i * 5) if side else (32, hy + 10 + i * 5) if back else (47, hy + 7 + i * 5)
            if back or i:
                c.fill(circle(*at, 5.4 - i * .5), INK), c.fill(circle(*at, 3.4 - i * .4), hair if i % 2 else hair_dark)
    if side and hand:
        if tool:
            tool(c, *hand)
        arm(31, 48 + up, *hand)
    elif side:
        arm(31, 48 + up, 31 - step * 9, 57.5 + up)
    c.draw(circle(32, hy, 16.5, 15.5), skin, skin_dark, lit=.9)
    if side:
        c.fill(circle(28, hy + 3.5, 3, 3.8), skin_dark)
    if not back:
        for at in (39.5,) if side else (25.5, 38.5):
            if pose == "pisca" or hurt:
                c.stroke([(at - 2, hy + 4), (at + 2, hy + (5.5 if hurt else 4))], 2, INK)
            else:
                c.fill(circle(at, hy + 3.5, 2.5, 3.6), INK), c.fill(circle(at + .8, hy + 2.2, 1), 0xFFFDF5)
            c.stroke([(at - 2.8, hy - 2.2), (at + 2.4, hy - 2.6)], 1.5, hair_dark)
        for at in (36,) if side else (21.5, 42.5):
            c.fill(circle(at, hy + 8.5, 2.8, 1.8), 0xF58B7C, .55)
        mouth = (39.5, 41.5, 43.5) if side else (29.5, 32, 34.5)
        if "barba" in style:
            c.fill(blob((24, hy + 7), (34, hy + 9), (48, hy + 6), (45, hy + 15), (36, hy + 19), (27, hy + 15)) if side else
                   blob((16.5, hy + 4), (24, hy + 9), (32, hy + 7.5), (40, hy + 9), (47.5, hy + 4), (43, hy + 14), (32, hy + 19), (21, hy + 14)), hair)
            c.stroke([(mouth[0], hy + 11), (mouth[2], hy + 11)], 1.8, 0xB96F55)
        else:
            c.stroke(curve((mouth[0], hy + 9), (mouth[1], hy + 10.4), (mouth[2], hy + 9)), 1.7, 0x9C2F4B)
        if "bigode" in style:
            c.fill(blob((mouth[1] - 7, hy + 9), (mouth[1], hy + 6), (mouth[1] + 7, hy + 9), (mouth[1], hy + 9.5)), hair)
    # o cabelo por cima da testa, na forma da cabeça
    top = [(32 + 17 * math.cos(math.radians(a)), hy + 16 * math.sin(math.radians(a))) for a in range(180, 361, 12)]
    if "careca" in style:
        for sign in (-1, 1) if not side else (-1,):
            c.fill(blob((32 + sign * 17, hy - 4), (32 + sign * 13, hy - 1), (32 + sign * 14, hy + 5), (32 + sign * 17, hy + 4)), hair)
        if back:
            c.fill(blob((15.5, hy - 2), (48.5, hy - 2), (46, hy + 9), (32, hy + 12), (18, hy + 9)), hair)
    elif back:
        c.fill([top + [(48, hy + 6), (41, hy + 12), (32, hy + 13), (23, hy + 12), (16, hy + 6)]], hair)
        for at in (25, 32, 39):
            c.stroke(curve((at, hy - 7), (at + (at - 32) * .12, hy), (at + (at - 32) * .1, hy + 6)), 1.6, hair_dark)
    elif side:
        c.fill([[p for p in top if p[0] < 45] + [(44, hy - 7), (36, hy - 5), (30, hy - 2), (26, hy + 5), (21, hy + 10), (16, hy + 5)]], hair)
    else:
        c.fill([top + [(46, hy - 1), (41, hy - 6), (31, hy - 3), (22, hy - 6), (18, hy)]], hair)
    if "careca" not in style:
        c.stroke(curve((22, hy - 9), (28, hy - 12.5), (35, hy - 12.5)), 2.2, 0xFFFDF5, .28)
    if "capuz" in style:                                    # a faixa de quem cuida das lanternas
        c.stroke(curve((16.5, hy - 5), (25, hy - 9), (39, hy - 9), (47.5, hy - 5)), 5, 0xDB4D5B)
        if not back:
            c.fill(circle(42 if side else 32, hy - 9, 3.4), INK), c.fill(circle(42 if side else 32, hy - 9, 2.2), 0xFFDF85)
    if "folha" in style and not back:
        for turn_ in (-35, 15):
            c.fill(moved(blob((0, 0), (4, -5), (0, -11), (-4, -5)), 23, hy - 8, 1, turn_), 0x7CC761)


# ---- o que se leva na mão ----
def pole(c, x, y):
    c.stroke([(x - 6, y + 12), (x + 7, y - 26)], 5.5, INK), c.stroke([(x - 6, y + 12), (x + 7, y - 26)], 2.6, 0xCC9760)
    c.fill(circle(x + 12, y - 20, 11), 0xFFDF85, .28)
    c.draw(box(x + 7, y - 25, 10, 12, 3), 0xFFDF85, 0xF3AE3D, edge=2)
    c.stroke([(x + 7, y - 27), (x + 17, y - 27)], 2.6, 0x443E6B)


def axe(c, x, y):
    c.stroke([(x - 7, y + 10), (x + 6, y - 22)], 6, INK), c.stroke([(x - 7, y + 10), (x + 6, y - 22)], 3, 0x9C6242)
    c.draw(blob((x + 2, y - 24), (x + 12, y - 29), (x + 19, y - 19), (x + 14, y - 10), (x + 7, y - 15)), 0xD8DDE8, 0x7C839E, edge=2)


def sickle(c, x, y):
    c.stroke([(x - 3, y + 6), (x + 2, y - 7)], 6, INK), c.stroke([(x - 3, y + 6), (x + 2, y - 7)], 3, 0x9C6242)
    way = curve((x + 2, y - 8), (x + 12, y - 12), (x + 13, y - 24), (x + 3, y - 29))
    c.stroke(way, 6.5, INK), c.stroke(way, 3.2, 0xD8DDE8)


TOOLS = {"dalva": pole, "tiao": axe, "nara": sickle}
