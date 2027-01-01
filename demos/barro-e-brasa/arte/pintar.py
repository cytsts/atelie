# SPDX-License-Identifier: MIT
"""Pinta as imagens do Barro e Brasa, ponto por ponto, e escreve as folhas de quadros delas. Mudou aqui? Rode de novo: python3 arte/pintar.py"""
import math
import sys
from pathlib import Path

GAME = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(GAME / "comum"))
sys.dont_write_bytecode = True
from pincel import Picture  # noqa: E402

INK = 0x1C1222                                              # o contorno de tudo o que se mexe
CLAY = (0x8A3F2C, 0xC2653B, 0xE08E52, 0xF6C08A)             # do escuro ao claro
SOOT = (0x241B2E, 0x3A2E48, 0x57476A, 0x8A7AA0)
DROP = (0x1F5C86, 0x3A93BE, 0x79CBE0, 0xD6F6F8)
MUD = (0x5A3A30, 0x845640, 0xAE7D58, 0xD9AF82)
WOOD = (0x4A2C22, 0x754630, 0xA56C42, 0xD29A62)
LEAD = (0x3C4152, 0x626A80, 0x949DB2, 0xCDD5E2)
GLOW = (0xB8321E, 0xE8642C, 0xFFA63D, 0xFFE28A)
AREAS = ("barreiro", "cisterna", "fornalha")
ROCK = {                                                    # fundo da parede, tijolo escuro e claro, beira de cima escura, clara e brilho
    "barreiro": (0x35202B, 0x5B3336, 0x7A4540, 0xA9583A, 0xD9834A, 0xF7BC7C),
    "cisterna": (0x12263A, 0x1F4458, 0x2D5F70, 0x2F7D6E, 0x57B08A, 0xA6E3AE),
    "fornalha": (0x21151F, 0x43262E, 0x5F3638, 0x6B5A62, 0xA0909A, 0xDCCFD0),
}
# As 47 somas de vizinhos, na ordem de docs/mapa-de-azulejos.md: em cima 1, e no sentido do relógio 2, 4, 8, 16, 32, 64, 128.
MASKS = [m for m in range(256) if all(not m & corner or (m & a and m & b) for corner, a, b in ((2, 1, 4), (8, 4, 16), (32, 16, 64), (128, 64, 1)))]


def chance(i, which):
    """De 0 a 1, sempre o mesmo para os mesmos números."""
    value = math.sin(i * 127.1 + which * 311.7) * 43758.547
    return value - math.floor(value)


class Cell(Picture):
    """Um quadro, ou uma folha deles, em pixel art: cada ponto tem uma cor inteira, ou nada."""

    def dot(self, x, y, rgb):
        if 0 <= x < self.width and 0 <= y < self.height:
            self.rows[y][x * 4:x * 4 + 4] = rgb.to_bytes(3, "big") + b"\xff"

    def box(self, x, y, width, height, rgb):
        for j in range(y, y + height):
            for i in range(x, x + width):
                self.dot(i, j, rgb)

    def at(self, x, y):
        inside = 0 <= x < self.width and 0 <= y < self.height
        return int.from_bytes(self.rows[y][x * 4:x * 4 + 3], "big") if inside and self.rows[y][x * 4 + 3] else None

    def ball(self, cx, cy, rx, ry, tones):
        """Uma bola com quatro tons, iluminada de cima e da esquerda."""
        for y in range(self.height):
            for x in range(self.width):
                dx, dy = (x + .5 - cx) / rx, (y + .5 - cy) / ry
                if dx * dx + dy * dy <= 1:
                    light = -dx * .55 - dy * .8
                    self.dot(x, y, tones[0 if light < -.5 else 1 if light < .15 else 2 if light < .68 else 3])

    def shape(self, points, rgb):
        """Um polígono cheio."""
        for y in range(self.height):
            for x in range(self.width):
                inside, px, py = False, x + .5, y + .5
                for (ax, ay), (bx, by) in zip(points, points[1:] + points[:1]):
                    if (ay > py) != (by > py) and px < ax + (py - ay) / (by - ay) * (bx - ax):
                        inside = not inside
                if inside:
                    self.dot(x, y, rgb)

    def outline(self, rgb=INK):
        edge = [(x, y) for y in range(self.height) for x in range(self.width) if self.at(x, y) is None
                and any(self.at(x + i, y + j) is not None for i, j in ((1, 0), (-1, 0), (0, 1), (0, -1)))]
        for x, y in edge:
            self.dot(x, y, rgb)
        return self

    def flip(self):
        out = Cell(self.width, self.height)
        for y in range(self.height):
            for x in range(self.width):
                if self.at(x, y) is not None:
                    out.dot(self.width - 1 - x, y, self.at(x, y))
        return out


def paste(sheet, cell, left, top):
    for y in range(cell.height):
        for x in range(cell.width):
            if cell.at(x, y) is not None:
                sheet.dot(left + x, top + y, cell.at(x, y))


# --- terreno

def brick(area, x, y):
    """A parede perto da beira: tijolo na Cisterna e na Fornalha, barro amassado no Barreiro. `x` e `y` dão a volta em 16."""
    _, dark, light = ROCK[area][:3]
    if area == "barreiro":
        k = chance(x + y * 16, 3)
        return light if k > .8 else ROCK[area][0] if k < .12 else dark
    row = y // 4
    seam = y % 4 == 3 or (x + (row % 2) * 4) % 8 == 7
    return ROCK[area][0] if seam else light if y % 4 == 0 or chance(row * 9 + (x + (row % 2) * 4) // 8, 5) > .8 else dark


def ground(area, mask):
    """Um azulejo de parede. Cada ponto olha a que distância está do vazio, e de que lado."""
    c = Cell(16, 16)
    deep, _, _, rim, bright, shine = ROCK[area]
    for y in range(16):
        for x in range(16):
            up = y if not mask & 1 else 99
            down = 15 - y if not mask & 16 else 99
            left = x if not mask & 64 else 99
            right = 15 - x if not mask & 4 else 99
            for bit, a, b, far in ((2, 1, 4, max(15 - x, y)), (8, 4, 16, max(15 - x, 15 - y)), (32, 16, 64, max(x, 15 - y)), (128, 64, 1, max(x, y))):
                if mask & a and mask & b and not mask & bit:  # a quina de dentro
                    if bit in (2, 128):
                        up = min(up, far)
                    else:
                        down = min(down, far)
            near = min(up, down, left, right)
            wave = int(chance(x // 2, 11) * 3)               # a beira não é uma régua
            if near >= 9 + wave:
                rgb = deep
            elif near >= 7 + wave:
                rgb = deep if (x + y) % 2 else brick(area, x, y)
            else:
                rgb = brick(area, x, y)
            if min(left, right) == 0:
                rgb = rim
            if down == 0:
                rgb = deep
            elif down == 1:
                rgb = ROCK[area][1]
            if up < 3 + (chance(x, 12) > .5):
                rgb = shine if up == 0 else bright if up == 1 else rim
            if up >= 1 and (left == 0 or right == 0) and up < 3:
                rgb = bright
            if area == "fornalha" and near in (4, 5) and chance(x + y * 16 + mask, 21) > .965:
                rgb = GLOW[1]
            c.dot(x, y, rgb)
    return c


def terrain():
    sheet = Cell(47 * 16, 48)
    for row, area in enumerate(AREAS):
        for i, mask in enumerate(MASKS):
            paste(sheet, ground(area, mask), i * 16, row * 16)
    return sheet


# --- fundos: 320 por 180, a altura da tela, e se repetem de lado

def backdrop(area):
    c = Cell(320, 180)
    top, low, far, near, spark = {"barreiro": (0x6E4A4E, 0xB57A58, 0x8B5A50, 0x754A48, 0xF0B070), "cisterna": (0x1D4A60, 0x3C8490, 0x2C667A, 0x245669, 0x9CE0D8),
                                  "fornalha": (0x3A2230, 0x84403A, 0x5C2F38, 0x4A2732, 0xF08A48)}[area]
    for y in range(180):
        for x in range(320):
            t = y / 179 + (((x % 2) + (y % 2) * 2) % 4 - 1.5) * .02    # a passagem de cor é pontilhada, e não lisa
            step = max(0, min(7, int(t * 8))) / 7
            c.dot(x, y, sum(round((top >> s & 255) + ((low >> s & 255) - (top >> s & 255)) * step) << s for s in (16, 8, 0)))
    for base, tall, wide, rgb, gap in ((180, 122, 80, far, 24), (180, 96, 160, near, 44)):  # arcos ao longe, e os de perto
        for start in range(0, 320, wide):
            for x in range(wide):
                inside = gap // 2 <= x < wide - gap // 2
                half = (wide - gap) / 2
                arch = math.sqrt(max(0, half * half - (x + .5 - wide / 2) ** 2)) if inside else 0
                for y in range(base - tall - 14, base):
                    if not inside or y < base - tall + half - arch:
                        c.dot(start + x, y, rgb)
            edge = {far: near}.get(rgb, ROCK[area][1])
            c.box(start, base - tall - 14, wide, 2, edge)
            c.box(start + gap // 2 - 3, base - tall + (wide - gap) // 2, 3, 3, edge), c.box(start + wide - gap // 2, base - tall + (wide - gap) // 2, 3, 3, edge)
    if area == "barreiro":                                  # prateleiras com potes
        for shelf, (x0, y0) in enumerate(((20, 96), (100, 124), (186, 104), (262, 130))):
            c.box(x0, y0, 52, 3, ROCK[area][1]), c.box(x0 + 4, y0 + 3, 2, 5, ROCK[area][1]), c.box(x0 + 46, y0 + 3, 2, 5, ROCK[area][1])
            for i in range(4):
                w, h = 6 + int(chance(i, shelf) * 5), 7 + int(chance(i, shelf + 9) * 9)
                x = x0 + 3 + i * 12
                rgb = (0x93563F, 0xA5664A, 0x84503F)[(i + shelf) % 3]
                c.box(x, y0 - h + 2, w, h - 2, rgb), c.box(x + 1, y0 - h, w - 2, h, rgb), c.box(x + 1, y0 - h - 2, w - 2, 1, rgb), c.box(x + 1, y0 - h + 2, 1, h - 4, 0xC58A62)
    elif area == "cisterna":                                # a água parada no fundo, e fios que escorrem
        for y in range(146, 180):
            for x in range(320):
                shine = math.sin(x * math.tau / 80 + y * 1.7) + math.sin(x * math.tau / 32 - y)
                c.dot(x, y, 0x5FB6B8 if shine > 1.55 else 0x2A6F84 if y > 148 else spark)
        for i in range(9):
            x, tall = int(chance(i, 31) * 318), 20 + int(chance(i, 32) * 60)
            c.box(x, 0, 1, tall, 0x6FC0C8)
    else:                                                   # bocas de forno acesas ao longe
        for x0, y0, size in ((38, 122, 15), (118, 134, 11), (200, 118, 17), (284, 136, 10)):
            for y in range(-size - 4, size):
                for x in range(-size - 4, size + 5):
                    d = math.hypot(x, min(0, y))
                    if d < size + 4 and y < size - 2:
                        c.dot(x0 + x, y0 + y, ROCK[area][1] if d >= size else 0x6A2A2C if d > size - 3 else 0x84382C if d > size - 7 else 0x9C4A30)  # apagadas: as que brilham são as de verdade
    return c


# --- Moringa: 24 por 24, com o pé no meio de baixo, virada para a direita

def jug(pose):
    c = Cell(24, 24)
    lean, tall, feet = {"run0": (1, 0, (-4, 3)), "run1": (1, -1, (-1, 1)), "run2": (1, 0, (3, -4)), "run3": (1, -1, (1, -1)), "jump": (0, -1, (-2, 2)), "fall": (0, -1, (-4, 4)),
                        "strike": (2, 0, (-4, 4)), "wall": (-1, 0, (3, 4)), "stomp": (0, 1, (-2, 2)), "hurt": (-2, 0, (-4, 4))}.get(pose, (0, 0, (-3, 3)))
    air = pose in ("jump", "fall", "stomp", "wall")
    for i, step in enumerate(feet):                          # as pernas curtas
        lift = 2 if pose in ("run0", "run2") and step < 0 else 0
        x = 11 + step
        c.box(x, 19 - lift + (0 if not air else -1), 2, 4, CLAY[0]), c.box(x, 22 - lift + (0 if not air else -1), 3, 1 if air else 2, INK if i else 0x5A2A22)
    body = CLAY if pose != "hurt" else (CLAY[1], CLAY[2], CLAY[3], 0xFFF0D8)
    y = 14 + tall + (1 if pose == "crouch" else 0)
    c.ball(12 + lean * .5, y, 6.6, 6.2 if tall < 1 else 5.4, body)
    c.box(9 + lean, y - 9, 6, 4, body[2]), c.box(9 + lean, y - 9, 1, 4, body[3]), c.box(14 + lean, y - 9, 1, 4, body[1])   # o gargalo
    c.box(8 + lean, y - 10, 8, 2, body[2]), c.box(8 + lean, y - 10, 8, 1, body[3])                                       # e a boca dele
    c.box(5, y - 5, 1, 4, body[1]), c.box(6, y - 6, 2, 1, body[1]), c.box(6, y - 1, 1, 1, body[1])                       # a asa, atrás
    c.box(7, y + 2, 11, 1, body[0]), c.box(8, y + 1, 1, 1, 0xF4E3C4), c.box(11, y + 1, 1, 1, 0xF4E3C4), c.box(14, y + 1, 1, 1, 0xF4E3C4), c.box(17, y + 1, 1, 1, 0xF4E3C4)  # a faixa pintada
    c.outline()
    top = y - 11                                             # a brasa, que passa da boca
    sway = {"jump": 0, "fall": 0, "run0": -1, "run2": -1, "strike": -2}.get(pose, 0)
    flame = {"fall": 4, "jump": 1, "stomp": 1}.get(pose, 3 if pose not in ("idle1", "run1", "run3") else 2)
    c.box(10 + lean, top, 4, 1, GLOW[2])
    for i in range(flame):
        wide = 3 - i if i < 3 else 1
        c.box(11 + lean + (sway * (i + 1)) // 2, top - 1 - i, max(1, wide), 1, GLOW[3] if i == 0 else GLOW[2] if i < 2 else GLOW[1])
    eye = y - 2                                              # os olhos olham para onde ela vai
    if pose in ("blink", "hurt"):
        c.box(13 + lean, eye + 1, 2, 1, INK), c.box(17, eye + 1, 1, 1, INK)
    else:
        back = pose == "wall"
        for x in ((7, 11) if back else (13, 16)):
            c.box(x + (0 if back else lean // 2), eye, 2, 3, 0xFFF8E8), c.box(x + (0 if back else 1 + lean // 2), eye + (0 if pose == "jump" else 1), 1, 2, INK)
    if pose == "strike":
        c.box(18, y, 3, 2, CLAY[2]), c.box(20, y - 1, 2, 3, GLOW[2])
    return c


HERO = ("idle0", "idle1", "blink", "run0", "run1", "run2", "run3", "jump", "fall", "strike", "wall", "stomp", "hurt")


# --- os bichos

def shard(step):
    """Caco: pedaços de pote que andam como um caranguejo."""
    c = Cell(24, 24)
    for i, x in enumerate((5, 9, 14, 18)):
        lift = (i + step) % 2
        c.box(x, 19 - lift, 1, 4, 0xF0D8B0), c.box(x + (-1 if x < 12 else 1), 22 - lift, 1, 2, 0xF0D8B0)
    c.shape([(3, 19), (6, 9), (11, 13), (12, 19)], CLAY[1]), c.shape([(9, 19), (12, 6), (17, 11), (17, 19)], CLAY[2]), c.shape([(15, 19), (18, 11), (22, 18)], CLAY[1])
    c.shape([(6, 10), (7, 12), (5, 18), (4, 18)], CLAY[3]), c.shape([(12, 7), (13, 9), (11, 18), (10, 18)], CLAY[3])
    c.box(4, 18, 17, 2, CLAY[0])
    c.outline()
    c.box(8, 15, 2, 2, GLOW[3]), c.box(14, 15, 2, 2, GLOW[3]), c.box(9, 16, 1, 1, INK), c.box(15, 16, 1, 1, INK)
    return c


def drip(step):
    """Pingo: uma gota com asas de folha."""
    c = Cell(24, 24)
    wing = -3 if step else 3
    c.shape([(9, 11), (2, 9 + wing), (4, 13 + wing // 2), (9, 15)], DROP[2]), c.shape([(15, 11), (22, 9 + wing), (20, 13 + wing // 2), (15, 15)], DROP[2])
    c.shape([(12, 3), (17, 12), (7, 12)], DROP[1]), c.ball(12, 14, 5.6, 5.4, DROP), c.box(11, 6, 1, 4, DROP[2])
    c.outline(0x0E2A44)
    c.box(9, 13, 2, 3, 0xFFFFFF), c.box(13, 13, 2, 3, 0xFFFFFF), c.box(10, 14, 1, 2, INK), c.box(13, 14, 1, 2, INK)
    return c


def lump(step):
    """Bolota: barro mole, que se agacha para saltar."""
    c = Cell(24, 24)
    rx, ry = ((8.5, 6.5), (10, 4.6), (6.8, 8.4))[step]
    c.ball(12, 23 - ry, rx, ry, MUD)
    c.outline(0x2A1A1C)
    eye = int(23 - ry * 1.25)
    c.box(8, eye, 3, 3, 0xFFF3D6), c.box(13, eye, 3, 3, 0xFFF3D6), c.box(9, eye + 1, 1, 2, INK), c.box(14, eye + 1, 1, 2, INK)
    c.box(10, eye + 4, 4, 1, MUD[0])
    return c


def smudge(step):
    """Fuligem: fica grudada no lugar e cospe. Antes, acende a boca."""
    c = Cell(24, 24)
    c.ball(12, 15, 8.4, 8, SOOT)
    for i in range(7):
        a = math.pi * (1 + i / 6)
        x, y = 12 + math.cos(a) * 9, 15 + math.sin(a) * 9
        c.box(int(x), int(y) - 1 + (i + step) % 2, 2, 2, SOOT[2] if i % 2 else SOOT[1])
    c.outline(0x120C18)
    c.box(7, 11, 3, 2, GLOW[3]), c.box(14, 11, 3, 2, GLOW[3]), c.box(8, 12, 1, 1, INK), c.box(15, 12, 1, 1, INK)
    if step == 2:
        c.ball(12, 17, 3.6, 3, GLOW), c.box(11, 16, 2, 2, 0xFFF6D0)
    else:
        c.box(10, 17, 4, 1, 0x120C18)
    return c


FOES = [shard(0), shard(1), drip(0), drip(1), lump(0), lump(1), lump(2), smudge(0), smudge(1), smudge(2)]


# --- o Fole: 72 por 56, com o bico para a direita

def bellows(pose):
    c = Cell(72, 56)
    puff = {"rest": 20, "breathe": 23, "draw": 31, "blow": 11, "crouch": 9, "air": 28, "tired": 12, "gone": 7}[pose]
    low = 50 if pose != "air" else 46
    top = low - puff
    for i in range(3):                                       # o couro, em três dobras
        y0, y1 = low - puff * i / 3, low - puff * (i + 1) / 3
        mid = (y0 + y1) / 2
        out = 3 + puff / 9
        c.shape([(12, y0), (9 - out, mid), (12, y1), (48, y1), (51 + out / 2, mid), (48, y0)], 0x7C3038)
        c.shape([(12, mid), (9 - out, mid), (12, y1), (48, y1), (51 + out / 2, mid)], 0xA64A48)
        c.box(12, int(y1), 36, 1, 0x4C1C2A), c.box(14, int(mid) - 1, 30, 1, 0xCF7460)
    tilt = 3 if pose in ("draw", "air") else -1 if pose == "blow" else 0
    for y, way in ((low, 0), (top - 5, tilt)):               # as duas tábuas
        c.shape([(6, y - way), (52, y), (58, y + 2), (58, y + 4), (52, y + 6), (6, y + 6 - way)], WOOD[1])
        c.shape([(6, y - way), (52, y), (56, y + 2), (6, y + 2 - way)], WOOD[2]), c.box(10, y + 3, 40, 1, WOOD[0])
        c.box(14, y + 1, 2, 2, LEAD[3]), c.box(44, y + 1, 2, 2, LEAD[3])
    middle = (low + top) // 2
    c.shape([(50, middle - 5), (64, middle - 2), (70, middle - 4), (70, middle + 6), (64, middle + 4), (50, middle + 7)], LEAD[1])   # o bico de ferro
    c.shape([(50, middle - 5), (64, middle - 2), (70, middle - 4), (70, middle - 1), (50, middle - 1)], LEAD[2]), c.box(69, middle - 2, 2, 6, LEAD[0])
    c.box(0, top - 9 - tilt, 9, 4, WOOD[1]), c.box(0, top - 9 - tilt, 9, 1, WOOD[3])       # o cabo
    if pose != "air":
        c.box(12, 55, 8, 1, WOOD[0]), c.box(40, 55, 8, 1, WOOD[0])
    c.outline()
    eye = top - 4
    for x in (30, 42):
        if pose in ("tired", "gone"):
            c.box(x, eye + 2, 6, 1, INK), c.box(x + 1, eye + 3, 4, 1, 0xE8D4B0)
        else:
            wide = 6 if pose == "draw" else 5
            c.box(x, eye - 1, wide, 5, 0xFFF1C8), c.box(x + 3, eye, 2, 3, 0xC02A1E if pose in ("draw", "crouch", "air", "blow") else INK)
            c.box(x - 1, eye - 2, wide + 1, 1, INK), c.box(x + wide - 2, eye - 1, 2, 1, INK)   # a sobrancelha zangada
    if pose == "draw":
        for i in range(3):
            c.box(62 + i * 3, middle + 1 - i % 2, 2, 1, 0xE8F4F8)
    return c


BOSS = ("rest", "breathe", "draw", "blow", "crouch", "air", "tired", "gone")


# --- as coisas, cada uma com o tamanho dela

def tiny(w, h, *boxes):
    c = Cell(w, h)
    for x, y, a, b, rgb in boxes:
        c.box(x, y, a, b, rgb)
    return c


def kiln(lit):
    """O forninho de salvar: 32 por 32."""
    c = Cell(32, 32)
    c.ball(16, 20, 13, 14, CLAY), c.box(3, 24, 26, 7, CLAY[1]), c.box(3, 24, 26, 1, CLAY[2]), c.box(3, 30, 26, 1, CLAY[0])
    c.box(12, 3, 8, 6, CLAY[1]), c.box(11, 2, 10, 2, CLAY[2]), c.box(6, 18, 2, 4, CLAY[0]), c.box(24, 18, 2, 4, CLAY[0])
    c.outline()
    for y in range(14, 29):
        for x in range(8, 24):
            d = math.hypot(x + .5 - 16, min(0, y + .5 - 21))
            if d < 7:
                c.dot(x, y, 0x2A1620 if d < 6 else CLAY[0])
    if lit:
        for x in range(11, 21):
            tall = 3 + int((6 - abs(x - 15.5)) * (1.1 + .4 * chance(x, lit)))
            for i in range(tall):
                c.dot(x, 28 - i, GLOW[3] if i < tall * .35 else GLOW[2] if i < tall * .7 else GLOW[1])
        c.box(14, 0 + lit % 2, 2, 1, 0xC9B8B0), c.box(16, 1 - lit % 2, 2, 1, 0xC9B8B0)
    else:
        c.box(12, 27, 8, 2, 0x5A4650), c.box(14, 26, 3, 1, 0x7A6470)
    return c


def pot(broken=False):
    c = Cell(16, 16)
    if broken:
        c.shape([(2, 15), (4, 11), (7, 15)], CLAY[1]), c.shape([(8, 15), (11, 12), (13, 15)], CLAY[2])
        return c.outline()
    c.ball(8, 10, 5.6, 5.4, CLAY), c.box(5, 3, 6, 2, CLAY[2]), c.box(6, 5, 4, 1, CLAY[1]), c.box(4, 10, 8, 1, 0xF4E3C4)
    return c.outline()


def big_jug():
    """O cântaro: cabe mais brasa."""
    c = Cell(24, 24)
    c.ball(12, 15, 7.5, 7.5, LEAD), c.box(8, 4, 8, 2, LEAD[3]), c.box(9, 6, 6, 3, LEAD[2]), c.box(4, 8, 2, 5, LEAD[1]), c.box(18, 8, 2, 5, LEAD[1])
    c.outline(), c.ball(12, 15, 3.4, 3.8, GLOW), c.box(11, 13, 2, 3, 0xFFF6D0)
    return c


def lever(on):
    c = Cell(16, 16)
    c.box(3, 12, 10, 3, LEAD[1]), c.box(3, 12, 10, 1, LEAD[3])
    for i in range(8):
        c.box((8 + i // 2) if on else (7 - i // 2), 12 - i, 2, 1, WOOD[2])
    c.ball(12 if on else 4, 4, 2.6, 2.6, (0x2F7D4A, 0x4FB06A, 0x8ADF8E, 0xD8FFD0) if on else GLOW)
    return c.outline()


def skill(kind):
    """Cada habilidade é uma plaquinha de barro com o desenho do que ela faz: 24 por 24."""
    c = Cell(24, 24)
    c.ball(12, 12, 10, 10, CLAY), c.ball(12, 12, 7.6, 7.6, (0x3A2030,) * 4)
    if kind == "duplo":
        for y in (7, 12):
            c.shape([(12, y), (17, y + 5), (14, y + 5), (12, y + 3), (10, y + 5), (7, y + 5)], 0xE8FBFF)
    elif kind == "garra":
        for i in range(3):
            c.shape([(8 + i * 3, 6), (10 + i * 3, 7), (9 + i * 3, 17), (7 + i * 3, 13)], LEAD[3])
    else:
        c.shape([(9, 7), (15, 7), (18, 16), (6, 16)], LEAD[2]), c.box(10, 5, 4, 2, LEAD[3]), c.box(8, 14, 8, 1, LEAD[0])
    return c.outline()


def gate():
    c = Cell(16, 16)
    c.box(2, 0, 12, 16, WOOD[1]), c.box(3, 0, 2, 16, WOOD[2]), c.box(8, 0, 1, 16, WOOD[0]), c.box(1, 6, 14, 3, LEAD[1]), c.box(1, 6, 14, 1, LEAD[3]), c.box(4, 7, 1, 1, LEAD[0]), c.box(11, 7, 1, 1, LEAD[0])
    c.box(1, 0, 1, 16, INK), c.box(14, 0, 1, 16, INK)
    return c


def bars():
    c = Cell(16, 16)
    for x in (2, 7, 12):
        c.box(x - 1, 0, 4, 16, INK), c.box(x, 0, 2, 16, LEAD[1]), c.box(x, 0, 1, 16, LEAD[3])
    c.box(0, 7, 16, 2, LEAD[0])
    return c


def cracked():
    c = Cell(16, 16)
    c.box(0, 0, 16, 16, 0x8A6A58), c.box(0, 0, 16, 2, 0xD8B490), c.box(0, 15, 16, 1, 0x5A4238), c.box(0, 2, 1, 13, 0xA88870)
    for x, y, w, h in ((4, 0, 1, 4), (5, 4, 1, 3), (6, 6, 3, 1), (9, 7, 1, 4), (10, 11, 1, 5), (3, 7, 3, 1), (2, 8, 1, 4), (11, 4, 1, 3), (12, 2, 1, 2), (10, 6, 1, 1), (13, 11, 3, 1)):
        c.box(x, y, w, h, 0x2E1C22)
    return c


def plank():
    c = Cell(16, 16)
    c.box(0, 0, 16, 5, WOOD[1]), c.box(0, 0, 16, 1, WOOD[3]), c.box(0, 1, 16, 1, WOOD[2]), c.box(0, 5, 16, 1, INK), c.box(0, 3, 9, 1, WOOD[0]), c.box(15, 0, 1, 5, WOOD[0]), c.box(3, 2, 1, 1, LEAD[3]), c.box(12, 2, 1, 1, LEAD[3])
    return c


def spikes():
    c = Cell(16, 16)
    for x, tall in ((0, 9), (4, 12), (8, 10), (12, 13)):
        c.shape([(x, 16), (x + 2, 16 - tall), (x + 4, 16)], 0xE8D8C0), c.shape([(x + 2, 16 - tall), (x + 4, 16), (x + 2, 16)], 0xA88878)
    c.box(0, 15, 16, 1, 0x6A4A48)
    return c


def pool(step, tones):
    """A água da Cisterna e as brasas da Fornalha, em quatro quadros que emendam de lado."""
    c = Cell(16, 16)
    for x in range(16):
        high = 5 + round(1.4 * math.sin((x + step * 4) * math.tau / 16))
        for y in range(high, 16):
            c.dot(x, y, tones[3] if y == high else tones[2] if y == high + 1 else tones[0] if (x * 3 + y * 5 + step * 4) % 16 > 1 or y > 12 else tones[1])
    return c


def slash(step):
    """O golpe de brasa: 32 por 24, virado para a direita."""
    c = Cell(32, 24)
    for y in range(24):
        for x in range(32):
            d, turn = math.hypot(x - 4, (y - 12) * 1.25), math.degrees(math.atan2(y - 12, x - 4))
            outer, inner = 25 - step, 16 + step * 3
            if inner < d < outer and -62 + step * 22 < turn < 20 + step * 26:
                c.dot(x, y, GLOW[3] if d > outer - 2.5 else GLOW[2] if d > outer - 5 else GLOW[1])
    return c


def ball(tones, size=10):
    c = Cell(size + 2, size + 2)
    c.ball((size + 2) / 2, (size + 2) / 2, size / 2, size / 2, tones)
    return c.outline(0x120C18)


def gust(step):
    """A rajada do Fole, rente ao chão: 24 por 24."""
    c = Cell(24, 24)
    for i, (y, w) in enumerate(((3, 10), (8, 18), (13, 22), (18, 20), (22, 14))):
        x = 1 + (i * 5 + step * 6) % 9
        c.box(x, y, min(w, 23 - x), 2, 0xDCEBF0 if i % 2 else 0x9FC0CE), c.box(min(20, x + w - 3), y - 1, 2, 1, 0xFFFFFF)
    return c


def crest(step):
    """A onda de poeira do salto do Fole: 16 por 20."""
    c = Cell(16, 20)
    for i in range(4):
        r = 5 - i
        c.ball(5 + i * 2 + step, 18 - i * 4, r, r, (0x6A5048, 0x8E6E5E, 0xB8977E, 0xE2C8A8))
    return c.outline(0x3A2828)


def notice():
    """Onde a fuligem vai cair."""
    c = Cell(16, 16)
    c.box(6, 1, 4, 8, GLOW[2]), c.box(6, 11, 4, 3, GLOW[2])
    return c.outline(0x4A1018)


def great_kiln(lit):
    """O Grande Forno, no fundo da sala do chefe: 128 por 112."""
    c = Cell(128, 112)
    for y in range(112):
        for x in range(128):
            d = math.hypot((x + .5 - 64) / 62, (y + .5 - 62) / 60) if y < 62 else abs(x + .5 - 64) / 62
            if d > 1:
                continue
            row = y // 8
            seam = y % 8 == 7 or (x + (row % 2) * 8) % 16 == 15
            c.dot(x, y, 0x3A2028 if seam else 0x6A3C38 if d < .97 else 0x8A5448)
            hole = math.hypot((x + .5 - 64) / 34, (y + .5 - 70) / 36) if y < 70 else abs(x + .5 - 64) / 34
            if hole < 1.16:
                c.dot(x, y, 0xA06048 if hole > 1.04 else 0x140C14)
            if lit and hole < 1:
                high = (111 - y) / 77 + .16 * math.sin(x * .45 + lit * 2.1) + .1 * math.sin(x * 1.1 - lit)
                c.dot(x, y, GLOW[3] if high < .3 else GLOW[2] if high < .55 else GLOW[1] if high < .8 else GLOW[0])
    if not lit:
        c.box(36, 104, 56, 8, 0x3E3038), c.box(46, 101, 30, 3, 0x54444C)
    return c


def deco(kind):
    """Miudezas para quebrar a repetição: nada disto segura nem machuca. 16 por 16, com o pé embaixo; as três últimas pendem do teto."""
    c = Cell(16, 16)
    if kind == "mato":
        for x, tall, rgb in ((3, 5, 0xB8703E), (5, 8, 0xD9934E), (7, 6, 0xB8703E), (10, 9, 0xD9934E), (12, 5, 0xB8703E)):
            c.box(x, 16 - tall, 1, tall, rgb), c.box(x + 1, 16 - tall, 1, 2, 0xF2C078)
    elif kind == "cacos":
        c.shape([(2, 16), (4, 12), (7, 16)], CLAY[1]), c.shape([(8, 16), (12, 13), (13, 16)], CLAY[0]), c.box(5, 14, 1, 1, CLAY[3])
    elif kind == "cogumelo":
        c.box(5, 11, 2, 5, 0xD8EAD8), c.box(3, 9, 6, 3, 0x4FC0A8), c.box(4, 8, 4, 1, 0xA8F0D0), c.box(11, 13, 1, 3, 0xD8EAD8), c.box(10, 12, 3, 1, 0x4FC0A8)
    elif kind == "juncos":
        for x, tall in ((3, 10), (6, 14), (9, 9), (12, 12)):
            c.box(x, 16 - tall, 1, tall, 0x3E8F78), c.box(x, 16 - tall, 1, 3, 0x9AD6A0)
    elif kind == "lenha":
        for x, y in ((1, 12), (8, 12), (4, 8)):
            c.box(x, y, 7, 4, WOOD[1]), c.box(x, y, 7, 1, WOOD[2]), c.box(x + 5, y + 1, 2, 2, WOOD[3])
        c.outline()
    elif kind == "cinza":
        c.shape([(1, 16), (5, 12), (9, 11), (15, 16)], 0x6A5A64), c.box(6, 12, 3, 1, 0xA0909A), c.box(8, 14, 1, 1, GLOW[1])
    elif kind == "raiz":
        for x, tall in ((3, 9), (7, 14), (11, 7)):
            c.box(x, 0, 1, tall, 0x8A4E3A), c.box(x + 1, tall // 2, 1, tall // 3, 0x6A3A30)
    elif kind == "limo":
        for x, tall in ((1, 5), (4, 10), (7, 6), (10, 12), (13, 4)):
            c.box(x, 0, 2, tall, 0x2F8A74), c.box(x, 0, 1, tall - 2, 0x64BE94)
    else:                                                    # corrente
        for y in range(0, 14, 4):
            c.box(6, y, 3, 1, LEAD[1]), c.box(6, y + 2, 3, 1, LEAD[1]), c.box(6, y, 1, 3, LEAD[1]), c.box(8, y, 1, 3, LEAD[2])
    return c


WATER, COALS = (0x1C5878, 0x2F7FA0, 0x5FB6C8, 0xD8F8F4), (0x7A2018, 0xC8401E, 0xF58A32, 0xFFE08A)


def things():
    """Nome da animação -> (quadros, segundos de cada um, repete)."""
    still = lambda c: ([c], 1, True)
    found = {
        "forninho-apagado": still(kiln(0)), "forninho-aceso": ([kiln(1), kiln(2), kiln(3)], .14, True), "jarro": still(pot()), "jarro-quebrado": still(pot(True)), "cantaro": still(big_jug()),
        "alavanca": still(lever(False)), "alavanca-aberta": still(lever(True)), "duplo": still(skill("duplo")), "garra": still(skill("garra")), "peso": still(skill("peso")),
        "porta": still(gate()), "grade": still(bars()), "rachado": still(cracked()), "tabua": still(plank()), "espinhos": still(spikes()),
        "agua": ([pool(i, WATER) for i in range(4)], .2, True), "brasas": ([pool(i, COALS) for i in range(4)], .24, True),
        "corte": ([slash(0), slash(1), slash(2)], .05, False), "cuspe": still(ball(SOOT)), "fuligem-caindo": still(ball(SOOT, 14)), "rajada": ([gust(0), gust(1)], .07, True), "onda": ([crest(0), crest(1)], .08, True),
        "cuidado": still(notice()), "forno-apagado": still(great_kiln(0)), "forno-aceso": ([great_kiln(1), great_kiln(2), great_kiln(3)], .13, True),
    }
    for kind in ("mato", "cacos", "cogumelo", "juncos", "lenha", "cinza", "raiz", "limo", "corrente"):
        found["enfeite-" + kind] = still(deco(kind))
    return found


def pack(named, width=512):
    """Arruma quadros de tamanhos diferentes numa folha só, em prateleiras. Devolve a folha e o pedaço de cada quadro."""
    order = sorted(((name, i, cell) for name, (cells, _, _) in named.items() for i, cell in enumerate(cells)), key=lambda one: (-one[2].height, one[0], one[1]))
    x = y = shelf = 0
    places = {}
    for name, i, cell in order:
        if x + cell.width > width:
            x, y, shelf = 0, y + shelf + 1, 0
        places[name, i] = (x, y, cell.width, cell.height)
        x, shelf = x + cell.width + 1, max(shelf, cell.height)
    sheet = Cell(width, y + shelf)
    for name, i, cell in order:
        paste(sheet, cell, *places[name, i][:2])
    return sheet, places


def strip(cells):
    sheet = Cell(sum(c.width for c in cells), cells[0].height)
    for i, cell in enumerate(cells):
        paste(sheet, cell, i * cell.width, 0)
    return sheet


# --- o placar e o mapa

def marks():
    """Duas fileiras de seis quadros de 24. Em cima: brasa acesa, brasa apagada, vida do chefe cheia e vazia, e, para o mapa, quem está aqui e o forninho.
    Embaixo: as três habilidades, o cântaro e a habilidade que falta."""
    full, empty = Cell(24, 24), Cell(24, 24)
    for c, tones in ((full, GLOW), (empty, (0x3A2C3C, 0x4A3A4C, 0x5A485C, 0x6A586C))):
        c.shape([(12, 1), (20, 13), (18, 20), (12, 23), (6, 20), (4, 13)], tones[1]), c.shape([(12, 7), (17, 15), (15, 20), (9, 20), (7, 15)], tones[2]), c.shape([(12, 13), (14, 17), (12, 20), (10, 17)], tones[3])
        c.outline()
    bar, gone = Cell(24, 24), Cell(24, 24)
    bar.box(2, 7, 20, 10, GLOW[0]), bar.box(2, 7, 20, 3, GLOW[1]), bar.outline(), gone.box(2, 7, 20, 10, 0x3A2C3C), gone.outline()
    here, rest = Cell(24, 24), Cell(24, 24)
    here.ball(12, 12, 7, 7, (0xFFFFFF, 0xFFFFFF, 0xFFFFFF, 0xFFFFFF)), here.ball(12, 12, 4, 4, GLOW), here.outline()
    rest.ball(12, 13, 8, 8, CLAY), rest.box(8, 12, 8, 8, GLOW[2]), rest.box(9, 11, 6, 2, GLOW[2]), rest.outline()
    lacks = Cell(24, 24)
    lacks.ball(12, 12, 10, 10, (0x3A2C3C, 0x3A2C3C, 0x4A3A4C, 0x4A3A4C)), lacks.outline()
    sheet = Cell(144, 48)
    for i, cell in enumerate((full, empty, bar, gone, here, rest, skill("duplo"), skill("garra"), skill("peso"), big_jug(), lacks)):
        paste(sheet, cell, i % 6 * 24, i // 6 * 24)
    return sheet


def raft():
    """A tábua que anda por cima da água: 48 por 10, com a tábua nos seis pontos de cima."""
    c = Cell(48, 10)
    for i in range(3):
        c.box(i * 16, 0, 16, 5, WOOD[1]), c.box(i * 16, 0, 16, 1, WOOD[3]), c.box(i * 16 + 15, 1, 1, 4, WOOD[0]), c.box(i * 16 + 3, 2, 1, 1, LEAD[3])
    c.box(0, 5, 48, 1, INK), c.box(6, 6, 4, 4, LEAD[1]), c.box(38, 6, 4, 4, LEAD[1]), c.box(6, 6, 4, 1, LEAD[3]), c.box(38, 6, 4, 1, LEAD[3])
    return c


def chart():
    """Os pedaços do mapa, de 40 por 24. Em cada lado: parede, passagem ou a mesma sala. O número é em base três: cima, direita, baixo, esquerda; uma fileira de 81 por área."""
    sheet = Cell(27 * 40, 9 * 24)
    for row, (fill, line) in enumerate(((0x9A5440, 0xF6C08A), (0x2C7088, 0xB4F0E4), (0x7A3038, 0xFFB070))):
        for number in range(81):
            c = Cell(40, 24)
            c.box(0, 0, 40, 24, fill)
            up, right, down, left = number // 27, number // 9 % 3, number // 3 % 3, number % 3
            for kind, x, y, w, h, gap in ((up, 0, 0, 40, 2, (14, 0, 12, 2)), (right, 38, 0, 2, 24, (38, 8, 2, 8)), (down, 0, 22, 40, 2, (14, 22, 12, 2)), (left, 0, 0, 2, 24, (0, 8, 2, 8))):
                if kind < 2:
                    c.box(x, y, w, h, line)
                if kind == 1:
                    c.box(*gap, fill)
            paste(sheet, c, number % 27 * 40, (row * 3 + number // 27) * 24)
    return sheet


def frames_text(image, clips):
    """O arquivo .quadros.toml, com o pedaço de cada quadro."""
    text = f'# SPDX-License-Identifier: MIT\n# Feito por arte/pintar.py: não edite.\n[folha]\nformato = 1\nimagem = "{image}"\n'
    for name, (regions, seconds, loop) in sorted(clips.items()):
        text += f"\n[{name}]\npedacos = {[n for region in regions for n in region]}\ntempo = {float(seconds)}\nrepete = {'true' if loop else 'false'}\n"
    return text


def everything():
    """Nome do arquivo, nesta pasta -> a imagem, ou o texto da folha de quadros."""
    hero, foes, boss = [jug(p) for p in HERO], FOES, [bellows(p) for p in BOSS]
    cell = lambda size, tall: lambda *which: [(i * size, 0, size, tall) for i in which]
    h, f, b = cell(24, 24), cell(24, 24), cell(72, 56)
    at = {name: i for i, name in enumerate(HERO)}
    named = things()
    sheet, places = pack(named)
    return {
        "terreno.png": terrain(), **{f"fundo-{area}.png": backdrop(area) for area in AREAS},
        "moringa.png": strip(hero), "bichos.png": strip(foes), "fole.png": strip(boss), "coisas.png": sheet, "balsa.png": raft(),
        "vazio.png": Cell(16, 16),                          # o azulejo que não se vê, dos mapas que dizem à câmera o tamanho da sala
        "placar.png": marks(), "mapa.png": chart(),
        "moringa.quadros.toml": frames_text("arte/moringa.png", {
            "para": (h(at["idle0"], at["idle1"], at["idle0"], at["idle1"], at["idle0"], at["blink"]), .22, True), "anda": (h(at["run0"], at["run1"], at["run2"], at["run3"]), .085, True),
            "pula": (h(at["jump"]), 1, True), "cai": (h(at["fall"]), 1, True), "golpe": (h(at["strike"]), 1, True), "parede": (h(at["wall"]), 1, True), "peso": (h(at["stomp"]), 1, True), "fere": (h(at["hurt"]), 1, True)}),
        "bichos.quadros.toml": frames_text("arte/bichos.png", {
            "caco": (f(0, 1), .12, True), "pingo": (f(2, 3), .1, True), "bolota": (f(4), 1, True), "bolota-agacha": (f(5), 1, True), "bolota-salta": (f(6), 1, True), "fuligem": (f(7, 8), .3, True), "fuligem-avisa": (f(9, 7), .09, True)}),
        "fole.quadros.toml": frames_text("arte/fole.png", {
            "para": (b(0, 1), .35, True), "puxa": (b(2), 1, True), "sopra": (b(3), 1, True), "agacha": (b(4), 1, True), "salta": (b(5), 1, True), "cansado": (b(6, 0), .3, True), "caido": (b(7), 1, True)}),
        "coisas.quadros.toml": frames_text("arte/coisas.png", {name: ([places[name, i] for i in range(len(cells))], seconds, loop) for name, (cells, seconds, loop) in named.items()}),
    }


if __name__ == "__main__":
    checking, wrong = sys.argv[1:] == ["conferir"], []       # as imagens quem compara é `conferir.py demo`; as folhas .quadros.toml, só isto
    for name, what in everything().items():
        if checking:
            file = GAME / "arte" / name
            if isinstance(what, str) and (not file.exists() or file.read_text(encoding="utf-8") != what):
                wrong.append(f"arte/{name}: falta, ou não é o que arte/pintar.py faz")
        elif isinstance(what, str):
            (GAME / "arte" / name).write_text(what, encoding="utf-8")
        else:
            what.save(GAME / "arte" / name)
    sys.exit("\n".join(wrong) or None)
