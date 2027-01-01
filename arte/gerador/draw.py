# SPDX-License-Identifier: MIT
"""Desenhar por código: formas de borda lisa, contorno, sombra, recorte e o arquivo PNG. Só a biblioteca padrão.

Uma forma é uma lista de contornos, e um contorno é uma lista de pontos (x, y), com y para baixo. Cada ponto da imagem é medido em quatro linhas
mais finas do que ele, e a parte coberta de cada linha é exata: é o mesmo que desenhar maior e reduzir."""
import math
import struct
import zlib

FINE = 4                                                    # quantas linhas finas há em cada linha da imagem

# Uma paleta só para todo o material: cada família vai do escuro ao claro.
PALETTE = {name: tuple(int(code[i:i + 2], 16) for i in (0, 2, 4)) for name, code in {
    "ink": "2A2440", "night": "443E6B", "dusk": "6E689A",
    "grass0": "2F7554", "grass1": "4FA65A", "grass2": "7CC761", "grass3": "B2E27A",
    "earth0": "6B4038", "earth1": "9C6242", "earth2": "CC9760", "earth3": "EBCB94",
    "stone0": "515675", "stone1": "7C839E", "stone2": "A9B0C4", "stone3": "D8DDE8",
    "water0": "2A5FA5", "water1": "3B8FD6", "water2": "66BDEE", "water3": "B4E8FA",
    "red0": "9C2F4B", "red1": "DB4D5B", "red2": "F58B7C",
    "gold0": "C56A2E", "gold1": "F3AE3D", "gold2": "FFDF85",
    "plum0": "5A3B8C", "plum1": "8C5FC9", "plum2": "C3A0F0",
    "skin0": "B96F55", "skin1": "EAA880", "skin2": "FAD3AC",
    "cream": "F4E7CB", "white": "FFFDF5"}.items()}


# --- formas

def rect(x, y, w, h, r=0):
    if r <= 0:
        return [[(x, y), (x + w, y), (x + w, y + h), (x, y + h)]]
    r = min(r, w / 2, h / 2)
    steps = max(3, int(r / 2) + 2)
    points = []
    for cx, cy, start in ((x + w - r, y + r, -90), (x + w - r, y + h - r, 0), (x + r, y + h - r, 90), (x + r, y + r, 180)):
        for i in range(steps + 1):
            turn = math.radians(start + 90 * i / steps)
            points.append((cx + r * math.cos(turn), cy + r * math.sin(turn)))
    return [points]


def oval(cx, cy, rx, ry=None, start=0, end=360):
    """Um círculo, uma oval ou, com `start` e `end` em graus, a fatia dela fechada em linha reta."""
    ry = rx if ry is None else ry
    steps = max(8, int((max(rx, ry) * 1.5 + 12) * abs(end - start) / 360))
    whole = abs(end - start) >= 360
    return [[(cx + rx * math.cos(t), cy + ry * math.sin(t)) for t in
             (math.radians(start + (end - start) * i / steps) for i in range(steps if whole else steps + 1))]]


def poly(*points):
    return [list(points)]


def blob(*points, smooth=6):
    """Uma curva fechada e macia que passa por todos os pontos."""
    out, n = [], len(points)
    for i in range(n):
        p0, p1, p2, p3 = (points[(i + k) % n] for k in (-1, 0, 1, 2))
        for s in range(smooth):
            t = s / smooth
            out.append(tuple(.5 * (2 * p1[k] + (p2[k] - p0[k]) * t + (2 * p0[k] - 5 * p1[k] + 4 * p2[k] - p3[k]) * t * t
                                   + (3 * p1[k] - p0[k] - 3 * p2[k] + p3[k]) * t ** 3) for k in (0, 1)))
    return [out]


def curve(*points, smooth=8):
    """Os pontos de uma curva aberta que passa por todos: serve para `line`."""
    full, out = [points[0], *points, points[-1]], []
    for i in range(len(points) - 1):
        p0, p1, p2, p3 = full[i:i + 4]
        for s in range(smooth):
            t = s / smooth
            out.append(tuple(.5 * (2 * p1[k] + (p2[k] - p0[k]) * t + (2 * p0[k] - 5 * p1[k] + 4 * p2[k] - p3[k]) * t * t
                                   + (3 * p1[k] - p0[k] - 3 * p2[k] + p3[k]) * t ** 3) for k in (0, 1)))
    return out + [points[-1]]


def line(points, width, closed=False):
    """Um traço de pontas redondas, como uma forma."""
    r, out = width / 2, []
    ends = list(points) + ([points[0]] if closed else [])
    turn = lambda a, b, c: abs(math.remainder(math.atan2(c[1] - b[1], c[0] - b[0]) - math.atan2(b[1] - a[1], b[0] - a[0]), math.tau))
    for i, (a, b) in enumerate(zip(ends, ends[1:])):
        size = math.hypot(b[0] - a[0], b[1] - a[1])
        if size < 1e-9:
            continue
        nx, ny = (b[1] - a[1]) / size * r, -(b[0] - a[0]) / size * r
        before = ends[i - 1] if i else points[-1] if closed else None
        # Curva suave: o pedaço entra um pouco no de trás, e não sobra dente. Quina: um círculo a arredonda.
        bend = turn(before, a, b) if before else 9
        back = math.tan(bend / 2) * 2 if bend < .5 else 0
        ax, ay = a[0] + ny * back, a[1] - nx * back
        out.append([(ax + nx, ay + ny), (b[0] + nx, b[1] + ny), (b[0] - nx, b[1] - ny), (ax - nx, ay - ny)])
        if bend > .3:
            out += oval(*a, r)
    if not closed:
        out += oval(*ends[-1], r)
    return out


def star(cx, cy, r, inner=.5, tips=5, turn=-90):
    return [[(cx + (r if i % 2 == 0 else r * inner) * math.cos(math.radians(turn + 180 * i / tips)),
              cy + (r if i % 2 == 0 else r * inner) * math.sin(math.radians(turn + 180 * i / tips))) for i in range(2 * tips)]]


def moved(shape, x=0, y=0, scale=1, turn=0, flip=False, tall=None):
    """A forma girada em volta do zero (em graus, no sentido do relógio), aumentada e levada até (x, y)."""
    c, s = math.cos(math.radians(turn)), math.sin(math.radians(turn))
    sx, sy = (-scale if flip else scale), scale if tall is None else tall
    return [[(x + (px * c - py * s) * sx, y + (px * s + py * c) * sy) for px, py in part] for part in shape]


# --- cobertura

def covered(shape, w, h):
    """Quanto de cada ponto a forma cobre, de 0 a 1: linha -> (x do primeiro, lista). Contornos do mesmo sentido se juntam; contrário, abre buraco."""
    edges = {}
    for part in shape:
        for (x0, y0), (x1, y1) in zip(part, part[1:] + part[:1]):
            if y0 == y1:
                continue
            way = 1
            if y0 > y1:
                x0, y0, x1, y1, way = x1, y1, x0, y0, -1
            first, last = max(0, math.ceil(y0 * FINE - .5)), min(h * FINE - 1, math.ceil(y1 * FINE - .5) - 1)
            slope = (x1 - x0) / (y1 - y0)
            for fine in range(first, last + 1):
                edges.setdefault(fine, []).append((x0 + ((fine + .5) / FINE - y0) * slope, way))
    rows = {}
    for fine, crossings in edges.items():
        crossings.sort()
        wind, start, spans = 0, 0, rows.setdefault(fine // FINE, [])
        for x, way in crossings:
            if wind == 0:
                start = x
            wind += way
            if wind == 0 and x > start:
                a, b = max(0., min(w, start)), max(0., min(w, x))
                if b > a:
                    spans.append((a, b))
    found = {}
    for y, spans in rows.items():
        if not spans:
            continue
        x0, x1 = int(min(a for a, _ in spans)), min(w, math.ceil(max(b for _, b in spans)))
        part, step = [0.] * (x1 - x0 + 2), [0] * (x1 - x0 + 2)
        for a, b in spans:
            ia, ib = int(a) - x0, int(b) - x0
            if ia == ib:
                part[ia] += b - a
                continue
            part[ia] += ia + 1 - (a - x0)
            part[ib] += b - x0 - ib
            step[ia + 1] += 1
            step[ib] -= 1
        full, out = 0, []
        for i in range(x1 - x0):
            full += step[i]
            value = (full + part[i]) / FINE
            out.append(1. if value > .999 else value)
        found[y] = (x0, out)
    return found


def both(one, other, outside=False):
    """O que está nas duas coberturas; com `outside`, o que está na primeira e fora da segunda."""
    found = {}
    for y, (x0, values) in one.items():
        if y not in other:
            if outside:
                found[y] = (x0, values)
            continue
        ox, others = other[y]
        size = len(others)
        if outside:
            found[y] = (x0, [v * (1 - (others[x0 + i - ox] if 0 <= x0 + i - ox < size else 0)) for i, v in enumerate(values)])
        else:
            found[y] = (x0, [v * (others[x0 + i - ox] if 0 <= x0 + i - ox < size else 0) for i, v in enumerate(values)])
    return found


class Canvas:
    """Uma imagem com transparência. `clip`, quando há, é a cobertura de fora da qual nada se pinta."""

    def __init__(self, w, h):
        self.w, self.h, self.data, self.clip = w, h, bytearray(w * h * 4), None

    def paint(self, cover, color, alpha=1.):
        red, green, blue = PALETTE[color] if isinstance(color, str) else color
        solid, data = bytes((red, green, blue, 255)), self.data
        if self.clip is not None:
            cover = both(cover, self.clip)
        for y, (x0, values) in cover.items():
            at, i, n = (y * self.w + x0) * 4, 0, len(values)
            while i < n:
                a = values[i] * alpha
                if a <= .002:
                    i += 1
                    continue
                p = at + i * 4
                if a >= .999:
                    end = i + 1
                    while end < n and values[end] == 1.:
                        end += 1
                    data[p:p + (end - i) * 4] = solid * (end - i)
                    i = end
                    continue
                under = data[p + 3]
                if under == 255:
                    data[p] = int(data[p] + (red - data[p]) * a + .5)
                    data[p + 1] = int(data[p + 1] + (green - data[p + 1]) * a + .5)
                    data[p + 2] = int(data[p + 2] + (blue - data[p + 2]) * a + .5)
                else:
                    total = a + under / 255 * (1 - a)
                    k = a / total
                    data[p] = int(data[p] + (red - data[p]) * k + .5)
                    data[p + 1] = int(data[p + 1] + (green - data[p + 1]) * k + .5)
                    data[p + 2] = int(data[p + 2] + (blue - data[p + 2]) * k + .5)
                    data[p + 3] = int(total * 255 + .5)
                i += 1

    def fill(self, shape, color, alpha=1.):
        self.paint(covered(shape, self.w, self.h), color, alpha)

    def inside(self, shape):
        """Daqui até `clip = None`, só se pinta dentro desta forma."""
        self.clip = covered(shape, self.w, self.h)

    def draw(self, shape, color, shade=None, light=None, line_=3., ink="ink", away=(2.5, 3.5)):
        """O jeito da casa: contorno por fora, a cor, a sombra do lado de baixo à direita e, se vier, a luz em cima à esquerda."""
        if line_:
            edge = [part for contour in shape for part in line(contour, line_ * 2, closed=True)]
            self.fill(edge, ink)
        body = covered(shape, self.w, self.h)
        self.paint(body, color)
        if shade:
            self.paint(both(body, covered(moved(shape, -away[0], -away[1]), self.w, self.h), outside=True), shade)
        if light:
            self.paint(both(body, covered(moved(shape, away[0] * .7, away[1] * .7), self.w, self.h), outside=True), light)

    def put(self, other, x, y):
        """Copia outra imagem para dentro desta, sem misturar."""
        for row in range(other.h):
            at = ((y + row) * self.w + x) * 4
            self.data[at:at + other.w * 4] = other.data[row * other.w * 4:(row + 1) * other.w * 4]

    def png(self):
        return png(self.w, self.h, self.data)


def sheet(cells, columns, margin=0, gap=0, repeat=0):
    """Junta quadros do mesmo tamanho numa folha. `repeat` repete a beira de cada um para fora, para dois azulejos não mostrarem emenda."""
    w, h = cells[0].w, cells[0].h
    rows = math.ceil(len(cells) / columns)
    out = Canvas(2 * margin + columns * w + (columns - 1) * gap, 2 * margin + rows * h + (rows - 1) * gap)
    for i, cell in enumerate(cells):
        x, y = margin + i % columns * (w + gap), margin + i // columns * (h + gap)
        out.put(cell, x, y)
        for row in range(-repeat, h + repeat if repeat else 0):
            kept = (y + min(max(row, 0), h - 1)) * out.w + x
            whole = bytes(out.data[kept * 4:(kept + w) * 4])
            at = ((y + row) * out.w + x - repeat) * 4
            out.data[at:at + (w + 2 * repeat) * 4] = whole[:4] * repeat + whole + whole[-4:] * repeat
    return out


# --- arquivo

def png(w, h, data):
    chunk = lambda kind, body: struct.pack(">I", len(body)) + kind + body + struct.pack(">I", zlib.crc32(kind + body))
    rows = b"".join(b"\0" + bytes(data[y * w * 4:(y + 1) * w * 4]) for y in range(h))
    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">2I5B", w, h, 8, 6, 0, 0, 0)) + chunk(b"IDAT", zlib.compress(rows, 9)) + chunk(b"IEND", b""))


def read_png(content):
    """(largura, altura, pontos) de um PNG feito aqui: RGBA de 8 bits, sem filtro. Outro tipo é recusado."""
    if content[:8] != b"\x89PNG\r\n\x1a\n":
        raise ValueError("não é PNG")
    at, body, size = 8, b"", None
    while at < len(content):
        length, kind = struct.unpack(">I4s", content[at:at + 8])
        piece = content[at + 8:at + 8 + length]
        if kind == b"IHDR":
            size = struct.unpack(">2I5B", piece)
        elif kind == b"IDAT":
            body += piece
        at += 12 + length
    w, h, *kind = size
    rows = zlib.decompress(body)
    if kind != [8, 6, 0, 0, 0] or any(rows[y * (w * 4 + 1)] for y in range(h)):
        raise ValueError("PNG de outro tipo: este gerador só grava RGBA de 8 bits, sem filtro")
    return w, h, b"".join(rows[y * (w * 4 + 1) + 1:(y + 1) * (w * 4 + 1)] for y in range(h))
