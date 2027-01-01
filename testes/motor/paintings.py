# SPDX-License-Identifier: MIT
"""Arquivos de pintura: .png, .psd, .kra e .ora abrem com os pontos certos, e o estragado é recusado com o motivo, sem derrubar nem encher a memória.

Uso: paintings.py <atelie_painting>. Os arquivos são feitos aqui, por código, e conferidos por um leitor de PNG que também é daqui.
"""
import io, random, resource, struct, subprocess, sys, tempfile, zipfile, zlib
from pathlib import Path

TOOL = str(Path(sys.argv[1]).resolve())                     # ele roda de dentro de outra pasta
SIGN = b"\x89PNG\r\n\x1a\n"
WIDE, TALL = 9, 5                                           # com linha lisa, linha que varia e transparência: pega canal trocado e linha fora do lugar
POINTS = bytes(v for y in range(TALL) for x in range(WIDE) for v in ((x * 28 if y != 2 else 77), y * 50 + 3, x * y * 7 % 256, (255, 0, 128, 201)[(x + y) % 4]))


def chunk(kind, data):
    return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))


def png(points=POINTS, wide=WIDE, tall=TALL, kind=6, depth=8, says=None):
    """RGBA de 8 bits vira PNG do tipo pedido: 6 é RGBA, 2 é RGB e 0 é cinza (o vermelho). `says` é o tamanho que o cabeçalho diz, quando mente."""
    keep = {6: (0, 1, 2, 3), 2: (0, 1, 2), 0: (0,)}[kind]
    rows = b"".join(b"\0" + bytes(points[(y * wide + x) * 4 + c] for x in range(wide) for c in keep for _ in range(depth // 8)) for y in range(tall))
    return SIGN + chunk(b"IHDR", struct.pack(">IIBBBBB", *(says or (wide, tall)), depth, kind, 0, 0, 0)) + chunk(b"IDAT", zlib.compress(rows, 9)) + chunk(b"IEND", b"")


def read_png(data):
    """Os pontos de um PNG RGBA de 8 bits, com qualquer filtro de linha."""
    assert data[:8] == SIGN, "não saiu um PNG"
    at, packed = 8, b""
    while at < len(data):
        size, kind = struct.unpack(">I4s", data[at:at + 8])
        body, at = data[at + 8:at + 8 + size], at + 12 + size
        if kind == b"IHDR":
            wide, tall, depth, color = struct.unpack(">IIBB", body[:10])
        if kind == b"IDAT":
            packed += body
    assert (depth, color) == (8, 6), "o PNG que sai é sempre RGBA de 8 bits"
    raw, line, out, above = zlib.decompress(packed), wide * 4 + 1, bytearray(), bytes(wide * 4)
    assert len(raw) == line * tall
    for y in range(tall):
        how, row = raw[y * line], bytearray(raw[y * line + 1:(y + 1) * line])
        for i in range(len(row)):
            a, b, c = row[i - 4] if i >= 4 else 0, above[i], above[i - 4] if i >= 4 else 0
            near = min((abs(b - c), 0, a), (abs(a - c), 1, b), (abs(a + b - 2 * c), 2, c))[2]   # o filtro de Paeth: o vizinho mais perto de a + b - c
            row[i] = (row[i] + (0, a, b, (a + b) // 2, near)[how]) & 255
        out, above = out + row, row
    return wide, tall, bytes(out)


def archive(files, method=zipfile.ZIP_DEFLATED, stream=False):
    """Um zip como o do Krita: `files` é uma lista de (nome, conteúdo). Em fluxo, os tamanhos só aparecem na lista do fim."""
    class Stream(io.RawIOBase):
        def __init__(self):
            self.data = bytearray()
        def writable(self):
            return True
        def write(self, data):
            self.data += data
            return len(data)
    out = Stream() if stream else io.BytesIO()
    with zipfile.ZipFile(out, "w") as z:
        for name, data in files:
            z.writestr(zipfile.ZipInfo(name), data, zipfile.ZIP_STORED if name == "mimetype" else method)
    return bytes(out.data) if stream else out.getvalue()


def kra(merged=None, **how):
    return archive([("mimetype", b"application/x-krita"), ("maindoc.xml", b"<DOC/>"), ("teste/layers/layer1", bytes(300)), ("preview.png", png(POINTS[:4], 1, 1)),
                    ("mergedimage.png", png() if merged is None else merged)], **how)


def ora(**how):
    return archive([("mimetype", b"image/openraster"), ("stack.xml", b"<image/>"), ("data/layer0.png", png(bytes(len(POINTS)))), ("Thumbnails/thumbnail.png", png(POINTS[:4], 1, 1)),
                    ("mergedimage.png", png())], **how)


def listed(data, name=b"mergedimage.png"):
    """Onde está, na lista do fim do zip, a entrada com este nome."""
    end = data.rfind(b"PK\x05\x06")
    at = struct.unpack("<I", data[end + 16:end + 20])[0]
    while data[at + 46:at + 46 + struct.unpack("<H", data[at + 28:at + 30])[0]] != name:
        at += 46 + sum(struct.unpack("<3H", data[at + 28:at + 34]))
    return at


def patched(data, at, form, *values):
    return data[:at] + struct.pack(form, *values) + data[at + struct.calcsize(form):]


def pack_bits(row):
    out, at = bytearray(), 0
    while at < len(row):
        run = 1
        while at + run < len(row) and run < 128 and row[at + run] == row[at]:
            run += 1
        if run > 1:
            out, at = out + bytes([257 - run, row[at]]), at + run
            continue
        end = at + 1
        while end < len(row) and end - at < 128 and (end + 1 == len(row) or row[end] != row[end + 1]):
            end += 1
        out, at = out + bytes([end - at - 1]) + row[at:end], end
    return bytes(out)


def psd(points=POINTS, wide=WIDE, tall=TALL, channels=4, packing=0, says=None, version=1, depth=8, mode=3, rows=None, parts=(0, 0, 0)):
    """O PSD só com a imagem juntada: as três partes do meio ficam vazias. `rows` troca as linhas comprimidas por outras, e `parts` mente o tamanho das partes."""
    planes = [bytes(points[c::4]) if c < 4 else bytes(wide * tall) for c in range(channels)]
    head = b"8BPS" + struct.pack(">H6xHIIHH", version, channels, *(says or (tall, wide)), depth, mode) + struct.pack(">3I", *parts)
    if packing != 1:
        return head + struct.pack(">H", packing) + b"".join(planes)
    rows = rows or [pack_bits(plane[y * wide:(y + 1) * wide]) for plane in planes for y in range(tall)]
    return head + struct.pack(">H", 1) + b"".join(struct.pack(">H", len(row)) for row in rows) + b"".join(rows)


with tempfile.TemporaryDirectory() as folder:
    folder = Path(folder)
    (folder / "dentro").mkdir()
    good_ones = []

    def open_it(data, name="pintura", out=True):
        """Devolve (código, o que disse, pontos). Roda de dentro de uma pasta vazia: se algo fosse gravado pelo nome que vem no zip, apareceria."""
        (folder / name).write_bytes(data)
        (folder / "saida.png").unlink(missing_ok=True)
        done = subprocess.run([TOOL, folder / name] + [folder / "saida.png"] * out, capture_output=True, text=True, timeout=60, cwd=folder / "dentro")
        assert done.returncode in (0, 1), f"{name}: o programa caiu, com {done.returncode}: {done.stderr}"
        assert (done.returncode == 0) == (folder / "saida.png").exists() or not out, name
        return done.returncode, (done.stdout + done.stderr).strip(), read_png((folder / "saida.png").read_bytes()) if out and done.returncode == 0 else None

    def opens(data, name, points=POINTS, wide=WIDE, tall=TALL):
        good_ones.append(name)
        code, said, got = open_it(data, name)
        assert (code, said) == (0, f"{wide} x {tall}"), (name, code, said)
        assert got == (wide, tall, points), f"{name}: os pontos não são os que entraram"

    def refused(data, why, name="estragado"):
        code, said, _ = open_it(data, name)
        assert code == 1 and said.startswith("não abriu: ") and any(each in said for each in why.split("|")), (name, why, code, said)

    # Os quatro formatos, e o que cada um tem de diferente por dentro.
    opaque = bytes(255 if i % 4 == 3 else v for i, v in enumerate(POINTS))
    gray = bytes(255 if i % 4 == 3 else POINTS[i - i % 4] for i in range(len(POINTS)))
    opens(png(), "a.png")
    opens(png(kind=2), "rgb.png", opaque)
    opens(png(kind=0), "cinza.png", gray)
    opens(png(depth=16), "16bits.png")
    large = bytes(v for i in range(400 * 400) for v in (i % 251, i % 7, 9, 255))  # grande o bastante para o teto de memória contar, em cada jeito de guardar
    for kind, depth, seen in ((0, 16, (0, 0, 0)), (0, 8, (0, 0, 0)), (2, 16, (0, 1, 2)), (6, 8, (0, 1, 2)), (6, 16, (0, 1, 2))):
        opens(png(large, 400, 400, kind, depth), f"grande-{kind}-{depth}.png", bytes(255 if k % 4 == 3 else large[k - k % 4 + seen[k % 4]] for k in range(len(large))), 400, 400)
    opens(kra(), "a.kra")
    opens(kra(method=zipfile.ZIP_STORED), "sem-compressao.kra")
    opens(kra(stream=True), "em-fluxo.kra")
    opens(ora(), "a.ora")
    opens(ora(method=zipfile.ZIP_STORED), "sem-compressao.ora")
    opens(kra() + b"sobra depois do fim", "com-sobra.kra")
    opens(psd(), "a.psd")
    opens(psd(packing=1), "comprimido.psd")
    opens(psd(channels=3), "rgb.psd", opaque)
    opens(psd(channels=3, packing=1), "rgb-comprimido.psd", opaque)
    opens(psd(channels=6, packing=1), "seis-canais.psd")
    opens(psd(parts=(0, 7, 0)).replace(struct.pack(">3I", 0, 7, 0), struct.pack(">II", 0, 7) + b"recurso" + bytes(4)), "com-recursos.psd")
    long_run = bytes(v for x in range(300 * 2) for v in (9, x % 300 // 150 * 200, x % 7, 255))  # linha larga: passa de 128 iguais e de 128 diferentes
    opens(psd(long_run, 300, 2, packing=1), "larga.psd", long_run, 300, 2)
    quiet = [b"\x80" + pack_bits(bytes(POINTS[c::4])[y * WIDE:(y + 1) * WIDE]) for c in range(4) for y in range(TALL)]  # o -128 não faz nada, e há quem o grave
    opens(psd(packing=1, rows=quiet), "com-pausa.psd")
    opens(kra(), "nome-que-engana.psd")                      # o formato sai do conteúdo
    assert open_it(kra(), "so-o-tamanho.kra", out=False)[:2] == (0, f"{WIDE} x {TALL}")

    # Cortado em qualquer lugar: recusa. Só o PNG aguenta perder os 4 bytes do fim, que são a soma do último pedaço, e aí os pontos têm de estar certos.
    cuts = 0
    for name, data in (("a.png", png()), ("a.kra", kra()), ("a.ora", ora(method=zipfile.ZIP_STORED)), ("a.psd", psd()), ("comprimido.psd", psd(packing=1))):
        for size in sorted({*range(0, len(data), max(1, len(data) // 60)), *range(len(data) - 40, len(data))}):
            code, said, got = open_it(data[:size], "cortado-" + name)
            assert code == 1 or (name == "a.png" and size >= len(data) - 4 and got == (WIDE, TALL, POINTS)), (name, size, said)
            cuts += 1

    # Tamanho mentiroso e bomba: recusa antes de pedir a memória. O teto de cada um está em painting.h.
    bomb = zlib.compress(bytes(128 << 20), 9)                # 128 MB de zeros em menos de 200 mil bytes
    tiny_bomb = SIGN + chunk(b"IHDR", struct.pack(">IIBBBBB", 1, 1, 8, 6, 0, 0, 0)) + chunk(b"IDAT", bomb) + chunk(b"IEND", b"")
    lies = [
        (png(says=(60000, 5)), "o teto é"), (png(says=(16384, 16384)), "o teto é"), (png(says=(0, 5)), "não tem tamanho"), (png(says=(WIDE, TALL + 1)), "PNG está estragado"),
        (png(says=(8192, 8192)), "não cabe tanto em tão pouco"), (tiny_bomb, "PNG está estragado"), (kra(tiny_bomb), "PNG está estragado"),
        (patched(png(), 33, ">I", 0x7FFFFFF0), "PNG está estragado"), (patched(png(), 25, "B", 5), "tipo de cor"), (patched(png(), 24, "B", 3), "tipo de cor"), (patched(png(), 24, "B", 4), "tipo de cor"),
        (patched(png(kind=2), 24, "B", 1), "tipo de cor"), (patched(png(), 24, "BB", 16, 3), "tipo de cor"), (patched(png(), 24, "BB", 2, 4), "tipo de cor"),
        (SIGN + b"e mais nada que preste aqui dentro", "cortado ou não começa"),
        (psd(says=(30000, 30000)), "o teto é"), (psd(says=(8000, 8000)), "faltam pontos"), (psd(says=(8000, 8000), packing=1), "faltam pontos"), (psd(says=(0, 0)), "não tem tamanho"),
        (psd(says=(TALL, 8000), packing=1), "mente o tamanho de uma linha"), (psd(parts=(0, 0xFFFFFFF0, 0)), "maior que o arquivo"), (psd(parts=(0, 0, 4 * WIDE * TALL + 2)), "cortado antes da imagem"),
        (psd(version=2), "outra versão"), (psd(depth=16), "8 bits por canal"), (psd(mode=4), "RGB"), (psd(channels=2), "RGB"), (psd(packing=2), "jeito que não é lido"),
        (psd(packing=1, rows=[bytes([WIDE - 1]) + bytes(WIDE)] * (4 * TALL - 1) + [bytes([WIDE]) + bytes(WIDE + 1)]), "não tem a largura"),
        (psd(packing=1, rows=[bytes([WIDE - 1]) + bytes(WIDE)] * (4 * TALL - 1) + [bytes([WIDE - 2]) + bytes(WIDE - 1)]), "não tem a largura"),
        (psd(packing=1, rows=[bytes([WIDE - 1]) + bytes(WIDE)] * (4 * TALL - 1) + [bytes([256 - WIDE, 7])]), "não tem a largura"),
        (psd(packing=1, rows=[bytes([129, 7]) * 30000] + [bytes([WIDE - 1]) + bytes(WIDE)] * (4 * TALL - 1)), "não tem a largura"),   # 3,8 milhões de pontos numa linha de 9
        (psd(packing=1, rows=[bytes([WIDE - 1]) + bytes(WIDE)] * (4 * TALL - 1) + [bytes([WIDE - 1]) + bytes(WIDE - 2) + b"\x7f"]), "não tem a largura"),
    ]
    good, plain = kra(), kra(method=zipfile.ZIP_STORED)
    at, plain_at = listed(good), listed(plain)
    packed, full = struct.unpack("<II", good[at + 20:at + 28])
    blown = archive([("mergedimage.png", bytes(128 << 20))])
    lies += [
        (patched(good, at + 24, "<I", 0xFFFFFFFE), "passa do teto"), (patched(good, at + 24, "<I", 200 << 20), "não cabe tanto em tão pouco"),
        (patched(blown, listed(blown) + 24, "<I", 1000), "não se desdobra"), (patched(good, at + 24, "<I", full - 1), "não se desdobra"),
        (patched(good, at + 24, "<I", full + 1), "não se desdobra"), (patched(good, at + 20, "<I", packed - 3), "não se desdobra|soma do zip não confere"),
        (patched(plain, plain_at + 24, "<I", full - 1), "mente o tamanho"), (patched(plain, plain_at + 20, "<II", full - 9, full - 9), "soma do zip não confere"),
        (patched(good, at + 16, "<I", 12345), "soma do zip não confere"), (plain.replace(png()[-30:], bytes(30)), "soma do zip não confere"),
        (patched(good, at + 42, "<I", len(good) - 10), "aponta para fora"), (patched(good, at + 42, "<I", 1), "aponta para fora"), (patched(good, at + 20, "<I", len(good)), "não cabe nele"),
        (patched(good, good.rfind(b"PK\x05\x06") + 16, "<I", len(good)), "lista de arquivos do zip aponta para fora"),
        (patched(good, good.rfind(b"PK\x05\x06") + 12, "<I", 50), "lista de arquivos do zip está estragada"),
        (patched(good, good.rfind(b"PK\x05\x06") + 10, "<H", 0xFFFF), "zip64"), (patched(good, at + 28, "<H", 0xFFF0), "lista de arquivos do zip está estragada"),
        (patched(good, at + 8, "<H", 1), "senha"), (patched(good, at + 10, "<H", 12), "jeito que não é lido"), (kra(png()[:20]), "cortado ou não começa"), (kra(b""), "está vazia"), (kra(b"", method=zipfile.ZIP_STORED), "está vazia"),
        (kra(psd()), "cortado ou não começa"), (b"PK\x03\x04" + bytes(40), "falta o fim"), (b"", "vazio"), (b"isto e um texto", "não é PNG, PSD, KRA nem ORA"),
    ]
    for number, (data, why) in enumerate(lies):
        refused(data, why, f"mentira-{number}")
    done = subprocess.run([TOOL, folder / "nao-existe.kra"], capture_output=True, text=True)
    assert done.returncode == 1 and "não existe" in done.stderr, done.stderr
    assert subprocess.run([TOOL, folder], capture_output=True).returncode == 1 and subprocess.run([TOOL], capture_output=True).returncode == 2

    # Caminho malicioso no zip: o nome tem de ser exato, e o que vem ao lado não é aberto nem gravado.
    for name in ("../mergedimage.png", "/mergedimage.png", "dentro/mergedimage.png", "mergedimage.png/", "MERGEDIMAGE.PNG", "mergedimage.png\0.txt", "mergedimage.pn"):
        refused(archive([("x" * len(name), png())]).replace(b"x" * len(name), name.encode()), "não traz a imagem juntada", "caminho.kra")
    opens(archive([("../../fora.txt", b"fora"), ("/tmp/atelie-fora.txt", b"fora"), ("dentro/../../fora.png", png(bytes(len(POINTS)))), ("mergedimage.png", png())]), "com-caminhos.kra")
    assert not list((folder / "dentro").iterdir()) and not list(folder.glob("fora*")) and not list(folder.parent.glob("fora.*")), "algo foi gravado pelo nome que veio no zip"

    # Bytes trocados ao acaso, sempre os mesmos: abrir ou recusar, nunca cair nem passar do teto.
    luck, mixed, opened = random.Random(612), 0, 0
    for name, data in (("a.png", png()), ("rgb.png", png(kind=2)), ("16bits.png", png(depth=16)), ("a.kra", kra()), ("a.ora", ora(method=zipfile.ZIP_STORED)), ("a.psd", psd()),
                       ("comprimido.psd", psd(packing=1))):
        for _ in range(60):
            other = bytearray(data)
            for _ in range(luck.choice((1, 1, 2, 4))):
                other[luck.randrange(len(other))] = luck.choice((0, 1, 127, 128, 255, luck.randrange(256)))
            code, said, got = open_it(bytes(other), "trocado-" + name)
            assert code == 1 or (len(got[2]) == got[0] * got[1] * 4 and got[0] * got[1] <= 1 << 26), (name, said)
            mixed, opened = mixed + 1, opened + (code == 0)

    most = resource.getrusage(resource.RUSAGE_CHILDREN).ru_maxrss // 1024
    assert most < 64, f"um dos arquivos fez o programa usar {most} MB: o teto não segurou"
print(f"{len(good_ones)} arquivos bons abertos, {cuts} cortes, {len(lies) + 3} mentiras e 7 caminhos maliciosos recusados, e {mixed} com bytes trocados ({opened} ainda abrem); nunca mais que {most} MB")
