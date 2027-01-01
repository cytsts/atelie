# SPDX-License-Identifier: MIT
"""A folha de azulejos de prova, com uma cor para cada um, e como gravar e ler um PNG para conferir a foto da janela."""
import struct, zlib


def color(tile):
    """Uma cor para cada azulejo da folha; nenhuma é cinzenta como o fundo."""
    return 40 + tile % 16 * 13, 250 - tile // 16 * 35, 30 + tile * 7 % 64


def write_png(path, rows):
    chunk = lambda kind, body: struct.pack(">I", len(body)) + kind + body + struct.pack(">I", zlib.crc32(kind + body))
    raw = b"".join(b"\0" + bytes(v for point in row for v in point) for row in rows)
    path.write_bytes(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", len(rows[0]), len(rows), 8, 2, 0, 0, 0)) + chunk(b"IDAT", zlib.compress(raw)) + chunk(b"IEND", b""))


def read_png(path):
    data, at, packed = path.read_bytes(), 8, b""
    while at < len(data):
        length, kind = struct.unpack(">I4s", data[at:at + 8])
        body = data[at + 8:at + 8 + length]
        if kind == b"IHDR":
            wide, tall, _, kind_of_color = struct.unpack(">IIBB", body[:10])
        packed, at = packed + (body if kind == b"IDAT" else b""), at + 12 + length
    each = 3 if kind_of_color == 2 else 4
    raw, line, above, rows = zlib.decompress(packed), wide * each + 1, bytes(wide * each), []
    for y in range(tall):
        how, row = raw[y * line], bytearray(raw[y * line + 1:(y + 1) * line])
        for i in range(len(row)):
            a, b, c = row[i - each] if i >= each else 0, above[i], above[i - each] if i >= each else 0
            near = min((abs(b - c), 0, a), (abs(a - c), 1, b), (abs(a + b - 2 * c), 2, c))[2]
            row[i] = (row[i] + (0, a, b, (a + b) // 2, near)[how]) & 255
        above = bytes(row)
        rows.append([tuple(row[x * each:x * each + 3]) for x in range(wide)])
    return rows
