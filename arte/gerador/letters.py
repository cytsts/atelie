# SPDX-License-Identifier: MIT
"""Ler um arquivo de letra .ttf: que letras ele tem e a forma de cada uma, para conferir os acentos e desenhar números e letras nas peças."""
import struct
from pathlib import Path

FONT = Path(__file__).resolve().parents[2] / "motor/fonts/NotoSans-Regular.ttf"
# O que um texto em português usa, e o que aparece nas telas: se faltar uma, a letra não serve.
PORTUGUESE = ("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789" "ÁÀÂÃÄÉÈÊËÍÌÎÏÓÒÔÕÖÚÙÛÜÇÑáàâãäéèêëíìîïóòôõöúùûüçñ"
              "ªº°§.,;:!?…-–—'\"‘’“”«»()[]{}/\\|@#$%&*+=<>~^`´_×÷±R€£©®™•")


class Font:
    def __init__(self, path=FONT):
        self.data = Path(path).read_bytes()
        count = struct.unpack(">H", self.data[4:6])[0]
        self.tables = {}
        for i in range(count):
            tag, _sum, start, size = struct.unpack(">4s3I", self.data[12 + 16 * i:28 + 16 * i])
            self.tables[tag.decode()] = (start, size)
        head, hhea = self.tables["head"][0], self.tables["hhea"][0]
        self.em = self.number(head + 18)
        self.long = self.number(head + 50)
        self.wide = self.number(hhea + 34)
        self.codes = self.read_codes()

    def number(self, at, kind="H"):
        return struct.unpack_from(">" + kind, self.data, at)[0]

    def read_codes(self):
        start, found = self.tables["cmap"][0], {}
        for i in range(self.number(start + 2)):
            at = start + self.number(start + 4 + 8 * i + 4, "I")
            if self.number(at) != 4:                        # o formato 4 guarda tudo o que é comum; os outros não fazem falta aqui
                continue
            half = self.number(at + 6)
            for k in range(0, half, 2):
                last, first = self.number(at + 14 + k), self.number(at + 16 + half + k)
                delta, place = self.number(at + 16 + 2 * half + k), at + 16 + 3 * half + k
                jump = self.number(place)
                for code in range(first, last + 1):
                    glyph = self.number(place + jump + 2 * (code - first)) if jump else code
                    if glyph and code != 0xFFFF:
                        found[code] = (glyph + delta) & 0xFFFF
        return found

    def missing(self, letters=PORTUGUESE):
        """As letras que o arquivo não tem, ou que tem sem desenho."""
        return [letter for letter in letters if not self.codes.get(ord(letter)) or not self.glyph(self.codes[ord(letter)])]

    def glyph(self, index):
        """Os contornos de um desenho, em unidades da letra, com y para cima."""
        loca, glyf = self.tables["loca"][0], self.tables["glyf"][0]
        start, end = ((self.number(loca + 4 * (index + k), "I") for k in (0, 1)) if self.long else (2 * self.number(loca + 2 * (index + k)) for k in (0, 1)))
        if start == end:
            return []
        at = glyf + start
        count = self.number(at, "h")
        at += 10
        if count < 0:
            return self.compound(at)
        ends = [self.number(at + 2 * i) for i in range(count)]
        at += 2 * count
        at += 2 + self.number(at)
        flags = []
        while len(flags) <= ends[-1]:
            flag = self.data[at]
            at += 1
            flags.append(flag)
            if flag & 8:
                flags += [flag] * self.data[at]
                at += 1
        places = []
        for short, same in ((2, 16), (4, 32)):
            value, line = 0, []
            for flag in flags:
                if flag & short:
                    value += self.data[at] if flag & same else -self.data[at]
                    at += 1
                elif not flag & same:
                    value += self.number(at, "h")
                    at += 2
                line.append(value)
            places.append(line)
        points, out, first = list(zip(*places, (flag & 1 for flag in flags))), [], 0
        for last in ends:
            out.append(rounded(points[first:last + 1]))
            first = last + 1
        return out

    def compound(self, at):
        out = []
        while True:
            flags, index = self.number(at), self.number(at + 2)
            dx, dy = struct.unpack_from(">2h" if flags & 1 else ">2b", self.data, at + 4)
            at += 8 if flags & 1 else 6
            a, b, c, d = 1, 0, 0, 1
            if flags & 8:
                a = d = self.number(at, "h") / 16384
                at += 2
            elif flags & 0x40:
                a, d = (v / 16384 for v in struct.unpack_from(">2h", self.data, at))
                at += 4
            elif flags & 0x80:
                a, b, c, d = (v / 16384 for v in struct.unpack_from(">4h", self.data, at))
                at += 8
            out += [[(x * a + y * c + dx, x * b + y * d + dy) for x, y in part] for part in self.glyph(index)]
            if not flags & 0x20:
                return out

    def width(self, letter):
        return self.number(self.tables["hmtx"][0] + 4 * min(self.codes[ord(letter)], self.wide - 1))

    def text(self, words, x, y, size, center=True):
        """O texto como uma forma: `y` é a linha em que as letras se apoiam, e `size` a altura da letra inteira."""
        scale = size / self.em
        if center:
            x -= sum(self.width(letter) for letter in words) * scale / 2
        out = []
        for letter in words:
            out += [[(x + px * scale, y - py * scale) for px, py in part] for part in self.glyph(self.codes[ord(letter)])]
            x += self.width(letter) * scale
        return out


def rounded(points):
    """Os pontos de fora da curva viram pedaços de curva: entre dois deles há um ponto de dentro, no meio."""
    full = []
    for (x, y, on), (nx, ny, non) in zip(points, points[1:] + points[:1]):
        full.append((x, y, on))
        if not on and not non:
            full.append(((x + nx) / 2, (y + ny) / 2, 1))
    while full and not full[0][2]:
        full = full[1:] + full[:1]
    out, i = [], 0
    while i < len(full):
        x, y, on = full[i]
        if on:
            out.append((x, y))
        else:
            (ax, ay, _), (bx, by, _) = full[i - 1], full[(i + 1) % len(full)]
            out += [((1 - t) ** 2 * ax + 2 * t * (1 - t) * x + t * t * bx, (1 - t) ** 2 * ay + 2 * t * (1 - t) * y + t * t * by) for t in (.2, .4, .6, .8)]
        i += 1
    return out
