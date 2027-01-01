# SPDX-License-Identifier: MIT
"""Um pincel para a arte das demos: formas lisas e letras, sem serrilhado, gravadas em PNG. Igual em todas as demos: não mude aqui. Quem o usa é arte/pintar.py.

    p = Picture(200, 200)                                    # transparente
    p.fill(box(10, 10, 180, 180, round=24), 0xF2E6C9)        # a cor é 0xVERMELHOVERDEAZUL
    p.fill(circle(100, 100, 60) + backwards(circle(100, 100, 40)), 0x2A9D8F)   # um anel
    p.fill(line([(60, 60), (140, 140)], 24), 0xE76F51, .8)   # a última conta é a opacidade
    p.fill(letters("Q", 100, 150, 80, FONT), 0x222222)       # o meio da palavra, a linha em que ela se apoia, e a altura da letra
    p.save("arte/peca.png")
"""
import math
import struct
import zlib
from pathlib import Path

FINE = 4                                                     # faixas por ponto, de cima para baixo; de lado a conta é exata


def circle(x, y, radius, tall=None):
    """Um círculo ou, com `tall`, uma elipse. Toda forma é uma lista de contornos, e cada contorno, uma lista de pontos."""
    tall = tall or radius
    steps = max(16, int(radius + tall))
    return [[(x + radius * math.cos(i / steps * math.tau), y + tall * math.sin(i / steps * math.tau)) for i in range(steps)]]


def box(x, y, width, height, round=0):
    if not round:
        return [[(x, y), (x + width, y), (x + width, y + height), (x, y + height)]]
    points, steps = [], max(4, int(round / 2))
    for cx, cy, turn in ((x + width - round, y + round, 3), (x + width - round, y + height - round, 0), (x + round, y + height - round, 1), (x + round, y + round, 2)):
        points += [(cx + round * math.cos((turn + i / steps) * math.pi / 2), cy + round * math.sin((turn + i / steps) * math.pi / 2)) for i in range(steps + 1)]
    return [points]


def polygon(*points):
    return [list(points)]


def line(points, width):
    """Um traço de pontas redondas que passa pelos pontos."""
    shape = []
    for (x0, y0), (x1, y1) in zip(points, points[1:]):
        long = math.hypot(x1 - x0, y1 - y0) or 1
        a, b = (y1 - y0) / long * width / 2, (x1 - x0) / long * width / 2
        shape.append([(x0 + a, y0 - b), (x1 + a, y1 - b), (x1 - a, y1 + b), (x0 - a, y0 + b)])
    return shape + [contour for x, y in points for contour in circle(x, y, width / 2)]


def backwards(shape):
    """A mesma forma ao contrário: dentro de outra, abre um buraco nela."""
    return [contour[::-1] for contour in shape]


class Picture:
    def __init__(self, width, height, color=None):
        self.width, self.height, self.edge = width, height, color
        pixel = bytes(4) if color is None else color.to_bytes(3, "big") + b"\xff"
        self.rows = [bytearray(pixel * width) for _ in range(height)]

    def fill(self, shape, color, opacity=1):
        """Pinta a forma. Onde ela se cobre no mesmo sentido, continua cheia."""
        if self.edge is None:
            self.edge = color                                # a cor por baixo do transparente: sem ela, a beira escurece
        solid = color.to_bytes(3, "big")
        sides = []
        for contour in shape:
            for (x0, y0), (x1, y1) in zip(contour, contour[1:] + contour[:1]):
                if y0 != y1:
                    sides.append((y0, y1, x0, (x1 - x0) / (y1 - y0), 1) if y0 < y1 else (y1, y0, x1, (x0 - x1) / (y0 - y1), -1))
        if not sides:
            return self
        sides.sort()
        first, active = 0, []
        for y in range(max(0, math.floor(sides[0][0])), min(self.height, math.ceil(max(side[1] for side in sides)))):
            cover = [0.0] * (self.width + 1)                 # quanto muda a cobertura a partir de cada ponto
            touched = False
            while first < len(sides) and sides[first][0] < y + 1:
                active.append(sides[first])
                first += 1
            active = [side for side in active if side[1] > y]
            for k in range(FINE):
                at = y + (k + .5) / FINE
                cuts = sorted((x + (at - top) * slope, way) for top, bottom, x, slope, way in active if top <= at < bottom)
                inside = 0
                for i, (x, way) in enumerate(cuts):
                    if inside == 0:
                        start = x
                    inside += way
                    if inside == 0:
                        a, b = max(0.0, start), min(float(self.width), x)
                        if b > a:
                            touched = True
                            for place, sign in ((a, 1), (b, -1)):
                                whole = int(place)
                                part = place - whole
                                cover[whole] += sign * (1 - part)
                                if whole < self.width:
                                    cover[whole + 1] += sign * part
            if touched:
                self._blend(y, cover, solid, opacity)
        return self

    def _blend(self, y, cover, solid, opacity):
        row, amount, x = self.rows[y], 0.0, 0
        while x < self.width:
            amount += cover[x]
            end = x + 1
            while end < self.width and cover[end] == 0:
                end += 1
            alpha = min(1.0, amount / FINE) * opacity
            if alpha > .998:
                row[x * 4:end * 4] = (solid + b"\xff") * (end - x)
            elif alpha > .002:
                for i in range(x * 4, end * 4, 4):
                    under = row[i + 3] / 255 * (1 - alpha)
                    total = alpha + under
                    for c in range(3):
                        row[i + c] = round((solid[c] * alpha + row[i + c] * under) / total)
                    row[i + 3] = round(total * 255)
            x = end

    def each(self, paint):
        """Cada ponto recebe paint(x, y), que devolve (vermelho, verde, azul), de 0 a 255: para um fundo."""
        for y, row in enumerate(self.rows):
            for x in range(self.width):
                row[x * 4:x * 4 + 4] = bytes(max(0, min(255, round(value))) for value in paint(x, y)) + b"\xff"
        return self

    def paste(self, other, x, y):
        """Copia outra para cá, por cima do que houver: é como se monta uma folha."""
        for j, row in enumerate(other.rows):
            self.rows[y + j][x * 4:(x + other.width) * 4] = row
        return self

    def png(self):
        under = (self.edge or 0).to_bytes(3, "big")
        lines = bytearray()
        for row in self.rows:
            lines += b"\0"
            for i in range(0, len(row), 4):
                lines += row[i:i + 4] if row[i + 3] else under + b"\0"

        def part(name, data):
            return struct.pack(">I", len(data)) + name + data + struct.pack(">I", zlib.crc32(name + data))
        return b"\x89PNG\r\n\x1a\n" + part(b"IHDR", struct.pack(">2I5B", self.width, self.height, 8, 6, 0, 0, 0)) + part(b"IDAT", zlib.compress(bytes(lines), 9)) + part(b"IEND", b"")

    def save(self, path):
        Path(path).write_bytes(self.png())


# ---- letras: os contornos saem do arquivo da letra, em TrueType ----
def _curve(a, b, c, steps=6):
    return [((1 - t) ** 2 * a[0] + 2 * t * (1 - t) * b[0] + t * t * c[0], (1 - t) ** 2 * a[1] + 2 * t * (1 - t) * b[1] + t * t * c[1]) for t in (i / steps for i in range(1, steps + 1))]


class Font:
    def __init__(self, path):
        self.data = data = Path(path).read_bytes()
        self.tables = {data[12 + i * 16:16 + i * 16]: struct.unpack_from(">I", data, 20 + i * 16)[0] for i in range(struct.unpack_from(">H", data, 4)[0])}
        self.units, self.long = struct.unpack_from(">H", data, self.tables[b"head"] + 18)[0], struct.unpack_from(">h", data, self.tables[b"head"] + 50)[0]
        self.metrics = struct.unpack_from(">H", data, self.tables[b"hhea"] + 34)[0]
        self.tall = -min(y for contour in self.glyph(self.number("H")) for _x, y in contour)  # a altura da maiúscula

    def number(self, letter):
        data, table = self.data, self.tables[b"cmap"]
        for i in range(struct.unpack_from(">H", data, table + 2)[0]):
            at = table + struct.unpack_from(">I", data, table + 8 + i * 8)[0]
            if struct.unpack_from(">H", data, at)[0] != 4:
                continue
            count = struct.unpack_from(">H", data, at + 6)[0] // 2
            for k in range(count):
                last = struct.unpack_from(">H", data, at + 14 + k * 2)[0]
                if ord(letter) > last:
                    continue
                start, delta = struct.unpack_from(">H", data, at + 16 + (count + k) * 2)[0], struct.unpack_from(">H", data, at + 16 + (2 * count + k) * 2)[0]
                where = at + 16 + (3 * count + k) * 2
                jump = struct.unpack_from(">H", data, where)[0]
                if ord(letter) < start:
                    break
                found = struct.unpack_from(">H", data, where + jump + (ord(letter) - start) * 2)[0] if jump else ord(letter)
                return found + delta & 0xFFFF if found else 0
        return 0

    def wide(self, number):
        return struct.unpack_from(">H", self.data, self.tables[b"hmtx"] + min(number, self.metrics - 1) * 4)[0]

    def glyph(self, number):
        data, loca = self.data, self.tables[b"loca"]
        start, end = struct.unpack_from(">2I", data, loca + number * 4) if self.long else (2 * v for v in struct.unpack_from(">2H", data, loca + number * 2))
        if start == end:
            return []
        at = self.tables[b"glyf"] + start
        count = struct.unpack_from(">h", data, at)[0]
        return self._simple(at + 10, count) if count >= 0 else self._joined(at + 10)

    def _joined(self, at):                                   # letra com acento: feita de outras
        shape, more = [], True
        while more:
            flags, number = struct.unpack_from(">2H", self.data, at)
            dx, dy = struct.unpack_from(">2h" if flags & 1 else ">2b", self.data, at + 4)
            at += 8 if flags & 1 else 6
            at += 2 if flags & 8 else 4 if flags & 0x40 else 8 if flags & 0x80 else 0
            shape += [[(x + dx, y - dy) for x, y in contour] for contour in self.glyph(number)]
            more = flags & 0x20
        return shape

    def _simple(self, at, count):
        data = self.data
        ends = struct.unpack_from(f">{count}H", data, at)
        at += count * 2
        at += 2 + struct.unpack_from(">H", data, at)[0]
        flags = []
        while len(flags) <= ends[-1]:
            flag = data[at]
            at += 1
            flags.append(flag)
            if flag & 8:
                flags += [flag] * data[at]
                at += 1
        places = []
        for short, same in ((2, 16), (4, 32)):
            value, values = 0, []
            for flag in flags:
                if flag & short:
                    value += data[at] if flag & same else -data[at]
                    at += 1
                elif not flag & same:
                    value += struct.unpack_from(">h", data, at)[0]
                    at += 2
                values.append(value)
            places.append(values)
        shape, first = [], 0
        for end in ends:
            points = [(places[0][i], -places[1][i], flags[i] & 1) for i in range(first, end + 1)]
            first = end + 1
            full = []                                        # entre dois pontos de fora da linha há um, no meio deles
            for a, b in zip(points, points[1:] + points[:1]):
                full.append(a)
                if not a[2] and not b[2]:
                    full.append(((a[0] + b[0]) / 2, (a[1] + b[1]) / 2, 1))
            while full and not full[0][2]:
                full.append(full.pop(0))
            contour, i = [], 0
            while i < len(full):
                if full[i][2]:
                    contour.append(full[i][:2])
                else:
                    contour += _curve(contour[-1], full[i], full[(i + 1) % len(full)])[:-1]
                i += 1
            shape.append(contour)
        return shape


def letters(text, x, y, size, font):
    """As letras de `text`, com o meio em `x`, apoiadas na linha `y`, e a maiúscula com `size` pontos de altura."""
    scale, shape, at = size / font.tall, [], 0
    for letter in text:
        number = font.number(letter)
        shape += [[(px * scale + at, py * scale + y) for px, py in contour] for contour in font.glyph(number)]
        at += font.wide(number) * scale
    return [[(px + x - at / 2, py) for px, py in contour] for contour in shape]
