# SPDX-License-Identifier: MIT
"""A arte do projeto novo em 2D, toda feita por código: céu, serras, azulejos e personagem. Nada foi baixado."""
import math
import struct
import zlib


class Canvas:
    """Uma imagem com transparência, que se pinta ponto por ponto. `left` é onde começa o quadro em que se pinta."""

    def __init__(self, width, height):
        self.width, self.height, self.left = width, height, 0
        self.data = bytearray(width * height * 4)

    def dot(self, x, y, rgb):
        x += self.left
        if 0 <= x < self.width and 0 <= y < self.height:
            at = (y * self.width + x) * 4
            self.data[at:at + 4] = rgb.to_bytes(3, "big") + b"\xff"

    def box(self, x, y, width, height, rgb):
        for j in range(y, y + height):
            for i in range(x, x + width):
                self.dot(i, j, rgb)

    def png(self):
        def part(name, data):
            return struct.pack(">I", len(data)) + name + data + struct.pack(">I", zlib.crc32(name + data))
        row = self.width * 4
        lines = b"".join(b"\0" + self.data[y * row:(y + 1) * row] for y in range(self.height))
        return b"\x89PNG\r\n\x1a\n" + part(b"IHDR", struct.pack(">2I5B", self.width, self.height, 8, 6, 0, 0, 0)) + part(b"IDAT", zlib.compress(lines, 9)) + part(b"IEND", b"")


def chance(i, which):
    """De 0 a 1, sempre o mesmo para os mesmos números."""
    value = math.sin(i * 127.1 + which * 311.7) * 43758.547
    return value - math.floor(value)


def sky():
    c = Canvas(1, 64)
    for y in range(64):
        t = y / 63
        c.dot(0, y, sum(round(a + (b - a) * t) << shift for a, b, shift in ((0x5A, 0xE6, 16), (0xA9, 0xF2, 8), (0xE0, 0xE8, 0))))
    return c


def hills():
    """Duas serras, que se repetem de lado sem emenda."""
    c = Canvas(256, 96)
    for x in range(256):
        a = x / 256 * 2 * math.pi
        for tall, color in ((62 + 16 * math.sin(a * 2) + 8 * math.sin(a * 5 + 1), 0x9DC3CF), (34 + 10 * math.sin(a * 3 + 2) + 5 * math.sin(a * 7), 0x6FA69B)):
            c.box(x, 96 - int(tall), 1, int(tall), color)
    return c


def earth(c, seed):
    for y in range(16):
        for x in range(16):
            k = chance(x + y * 16, seed)
            c.dot(x, y, 0x8E5B36 if k > .88 else 0x66401F if k < .1 else 0x7A4B2A)


def tiles():
    """Seis azulejos de 16 pontos: grama, terra, pedra, flor, arbusto e capim."""
    c = Canvas(96, 16)
    earth(c, 1), c.box(0, 0, 16, 4, 0x5DAA3C), c.box(0, 0, 16, 1, 0x7BC950)
    for x in range(16):
        if chance(x, 3) > .45:
            c.dot(x, 4, 0x5DAA3C)
    c.left = 16
    earth(c, 2)
    c.left = 32
    c.box(0, 0, 16, 16, 0x8A8F98)
    for x, y, width, height in ((0, 0, 16, 1), (0, 8, 16, 1), (0, 0, 1, 8), (8, 8, 1, 8)):
        c.box(x, y, width, height, 0x5E636B)
    c.box(1, 1, 15, 1, 0xA9AEB6), c.box(0, 9, 8, 1, 0xA9AEB6), c.box(9, 9, 7, 1, 0xA9AEB6)
    c.left = 48
    c.box(7, 9, 1, 7, 0x2E7A34), c.box(5, 13, 2, 1, 0x2E7A34), c.box(6, 5, 3, 3, 0xF2C230)
    for x, y, width, height in ((7, 3, 1, 2), (7, 8, 1, 2), (4, 6, 2, 1), (9, 6, 2, 1)):
        c.box(x, y, width, height, 0xFFF6D0)
    c.left = 64
    for y in range(16):
        for x in range(16):
            far = math.hypot(x - 7.5, (y - 11) * 1.3)
            if far < 7:
                c.dot(x, y, 0x1F5A3A if far > 5.8 else 0x3E9A5C if chance(x + y * 16, 9) > .8 else 0x2B7A4B)
    c.left = 80
    for x in range(2, 14, 2):
        tall = 4 + int(chance(x, 5) * 5)
        c.box(x, 16 - tall, 1, tall, 0x4A9030 if x % 4 else 0x7BC950)
    return c


def hero():
    """Quatro quadros de 16 × 28 pontos: parado, um passo, o outro e piscando. A 16 pontos por metro, tem 1,75 m."""
    c = Canvas(64, 28)
    skin, hair, shirt, sleeve, trousers, boots = 0xF0C8A0, 0x5A3A22, 0x2E6FB0, 0x24598F, 0x4A4038, 0x2A1E16
    for pose in range(4):
        c.left = pose * 16
        c.box(5, 1, 6, 3, hair), c.box(4, 2, 1, 4, hair), c.box(5, 4, 6, 4, skin), c.box(7, 8, 2, 1, skin)
        c.dot(7, 5, 0xC89870 if pose == 3 else boots), c.dot(10, 5, 0xC89870 if pose == 3 else boots)
        c.box(5, 9, 6, 9, shirt), c.box(5, 17, 6, 1, boots)
        swing = {1: 1, 2: -1}.get(pose, 0)
        c.box(4 - swing, 10, 1 + abs(swing), 6, sleeve), c.box(4 - swing, 16, 1, 2, skin)
        c.box(11, 10, 1 + (swing < 0), 6, sleeve), c.box(11 + (swing < 0), 16, 1, 2, skin)
        if pose in (1, 2):                                  # um pé à frente, no chão, e o outro atrás, no ar
            near, far = (9, 4) if pose == 1 else (8, 4)
            c.box(6, 18, 4, 3, trousers), c.box(near, 20, 2, 6, trousers), c.box(near, 26, 3, 2, boots)
            c.box(far + 1, 20, 2, 5, trousers), c.box(far, 24 + (pose == 2), 3, 2, boots)
        else:
            c.box(5, 18, 2, 8, trousers), c.box(9, 18, 2, 8, trousers), c.box(7, 18, 2, 2, trousers), c.box(5, 26, 3, 2, boots), c.box(9, 26, 3, 2, boots)
    return c


PICTURES = {"ceu.png": sky, "serras.png": hills, "azulejos.png": tiles, "heroi.png": hero}
