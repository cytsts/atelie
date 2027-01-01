# SPDX-License-Identifier: MIT
"""Arquivos de pintura: .png, .psd, .kra e .ora abrem com os pontos certos, e o .ora também camada por camada; o estragado é recusado com o motivo,
sem derrubar nem encher a memória.

Uso: paintings.py <atelie_painting>. Os arquivos são feitos aqui, por código, e conferidos por um leitor de PNG que também é daqui.
"""
import io, random, resource, struct, subprocess, sys, tempfile, warnings, zipfile, zlib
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


def deflated(data, filler=b"", times=0, **how):
    """O deflate cru de `data`, com `times` blocos sem byte nenhum na frente."""
    squeeze = zlib.compressobj(9, zlib.DEFLATED, -15, **how)
    return filler * times + squeeze.compress(data) + squeeze.flush()


# Recheio: blocos do deflate que não dão byte nenhum. Os guardados têm 5 bytes cada um; os de código fixo, 10 bits, e aqui vão de quatro em quatro.
EMPTY = {"guardados": b"\0\0\0\xff\xff", "fixos": sum(1 << at for at in (1, 11, 21, 31)).to_bytes(5, "little")}


def with_packed(name, data, packed, stack):
    """Um .ora em que o arquivo `name`, que é `data`, está comprimido do jeito que veio em `packed`."""
    made = archive([("stack.xml", stack.encode()), (name, packed)], method=zipfile.ZIP_STORED)
    at = listed(made, name.encode())
    made = patched(made, at + 10, "<H", 8)
    return patched(made, at + 16, "<III", zlib.crc32(data), len(packed), len(data))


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

    # As camadas do .ora: o nome com os grupos, o lugar, a opacidade já com a dos grupos, a escondida e os pontos de cada uma, da de baixo para a de cima.
    small = bytes(v for i in range(6) for v in (i * 40, 9, 200 - i, (255, 90, 0)[i % 3]))   # 3 × 2, com ponto opaco, meio transparente e vazio
    wide_one = bytes(v for i in range(5) for v in (7, i * 50, 1, 255))                      # 5 × 1
    STACK = """<?xml version='1.0' encoding='UTF-8'?>
<!-- o Krita chama o grupo de fora de root; o nome dele não entra no caminho -->
<image version="0.0.3" w="9" h="5" xres="72" yres="72">
 <stack name="root" opacity="1" visibility="visible">
  <layer name="solta &amp; com &#233;" src="data/c.png" x="-2" y="7" composite-op="svg:multiply"/>
  <stack name='cabelo' opacity="0.5" visibility="visible" x="40" y="40">
   <stack name="curto" visibility="hidden">
    <layer name="1" src="data/b.png" x="3" y="-2" opacity="0.5" visibility="visible" composite-op="svg:src-over" />
   </stack>
   <layer name="cima/2" src="data/a.png" opacity="0.4"></layer>
  </stack>
  <layer name="fundo" src="data/a.png"/>
 </stack>
</image>
"""

    def layered(stack=STACK, files=(("data/a.png", png()), ("data/b.png", png(small, 3, 2)), ("data/c.png", png(wide_one, 5, 1))), **how):
        return archive([("mimetype", b"image/openraster"), ("stack.xml", stack.encode() if isinstance(stack, str) else stack), *files, ("mergedimage.png", png())], **how)

    def layers_of(data, name="camadas.ora", out=True, patience=60):
        """Devolve (código, as linhas que o programa disse, os pontos de cada camada gravada)."""
        (folder / name).write_bytes(data)
        for old in (folder / "dentro").glob("camada-*.png"):
            old.unlink()
        done = subprocess.run([TOOL, "--camadas", folder / name] + [folder / "dentro"] * out, capture_output=True, text=True, timeout=patience, cwd=folder / "dentro")
        assert done.returncode in (0, 1), f"{name}: o programa caiu, com {done.returncode}: {done.stderr}"
        saved = sorted((folder / "dentro").glob("camada-*.png"), key=lambda each: int(each.stem[7:]))
        return done.returncode, (done.stdout + done.stderr).strip().split("\n"), [read_png(each.read_bytes()) for each in saved]

    def no_layers(data, why, name="camadas-estragadas.ora", patience=60):
        code, said, saved = layers_of(data, name, patience=patience)
        assert code == 1 and said[0].startswith("não abriu: ") and why in said[0] and not saved, (name, why, code, said)
        assert len(said) == 1 and said[0].isprintable(), f"{name}: letra de controle do arquivo chegou ao terminal: {said}"

    WANTED = ["9 x 5, 4 camadas", "0\tfundo\t0\t0\t9 x 5\t255\taparece", "1\tcabelo/cima/2\t0\t0\t9 x 5\t51\taparece", "2\tcabelo/curto/1\t3\t-2\t3 x 2\t64\tescondida",
              "3\tsolta & com é\t-2\t7\t5 x 1\t255\taparece\tsvg:multiply"]
    for how in ({}, {"method": zipfile.ZIP_STORED}, {"stream": True}):
        code, said, saved = layers_of(layered(**how))
        assert (code, said) == (0, WANTED), (how, code, said)
        assert saved == [(WIDE, TALL, POINTS), (WIDE, TALL, POINTS), (3, 2, small), (5, 1, wide_one)], "os pontos das camadas não são os que entraram"
    assert layers_of(layered(), out=False)[:2] == (0, WANTED)
    assert open_it(layered(), "com-camadas.ora")[2] == (WIDE, TALL, POINTS), "a imagem juntada do mesmo arquivo continua abrindo"
    bare = layered('<image w="2" h="3"><stack/></image>')
    assert layers_of(bare)[1] == ["2 x 3, 0 camadas"], "um .ora sem camada nenhuma abre vazio"
    # A mistura de um grupo vale para as camadas de dentro, e a da própria camada ganha dela; fora do grupo, nada muda.
    blended = layered('<image w="9" h="5"><stack><layer name="fora" src="data/a.png"/><stack name="g" composite-op="svg:multiply"><layer name="1" src="data/a.png"/>'
                      '<stack name="h" composite-op="svg:src-over"><layer name="2" src="data/a.png" composite-op="svg:src-over"/><layer name="3" src="data/a.png" composite-op="svg:screen"/>'
                      '</stack></stack><layer name="fundo" src="data/a.png"/></stack></image>')
    said = [line.split("\t") for line in layers_of(blended)[1][1:]]
    assert [(line[1], line[7:]) for line in said] == [("fundo", []), ("g/h/3", ["svg:screen"]), ("g/h/2", ["svg:multiply"]), ("g/1", ["svg:multiply"]), ("fora", [])], said
    # Quebra de linha e tab num nome, soltas ou por número, viram espaço.
    said = layers_of(layered(STACK.replace("cima/2", "c&#10;i\nm\ta/2")))[1]
    assert len(said) == 5 and said[2].startswith("1\tcabelo/c i m a/2\t0"), said
    big = SIGN + chunk(b"IHDR", struct.pack(">IIBBBBB", 4096, 4096, 8, 6, 0, 0, 0)) + chunk(b"IDAT", zlib.compress(bytes(4096 * (4096 * 4 + 1)), 9)) + chunk(b"IEND", b"")  # transparente: 64 MB de pontos em poucos milhares de bytes
    many = "".join(f'<layer name="{i}" src="data/a.png"/>' for i in range(4097))
    last = '<layer name="4096" src="data/a.png"/>'
    spoiled = [
        (png(), "só são lidas do .ora"), (psd(), "só são lidas do .ora"), (kra(), "não traz a lista de camadas"), (ora(), "não tem tamanho"), (b"", "vazio"),
        (layered(STACK.replace("</image>", "")), "stack.xml) está estragada"), (layered(STACK.replace("</stack>\n</image>", "</image>")), "stack.xml) está estragada"),
        (layered(STACK.replace('<image ', '<!DOCTYPE image [<!ENTITY a "aaaaaaaaaa">]><image ')), "stack.xml) está estragada"), (layered(STACK.replace("&amp;", "&nada;")), "stack.xml) está estragada"),
        (layered(STACK.replace('name="fundo"', 'name="fundo')), "stack.xml) está estragada"), (layered(STACK.replace("<image ", "<imagem ")), "não começa por <image>"),
        (layered(STACK + STACK[STACK.index("<image"):]), "stack.xml) está estragada"), (layered(STACK.replace('w="9"', 'w="nove"')), "stack.xml) está estragada"),
        (layered(STACK.replace('w="9"', 'w="60000"')), "o teto é"), (layered(STACK.replace(' src="data/b.png"', "")), "cabelo/curto/1 não diz o arquivo"),
        (layered(STACK.replace("data/b.png", "data/falta.png")), "não traz a camada data/falta.png"), (layered(STACK.replace("data/b.png", "../data/b.png")), "não traz a camada ../data/b.png"),
        (layered(STACK.replace('x="3"', 'x="3.5"')), "lugar que não é número inteiro"), (layered(STACK.replace('x="3"', 'x="99999"')), "lugar que não é número inteiro"),
        (layered(STACK.replace('opacity="0.4"', 'opacity="muita"')), "opacidade que não é número"), (layered(STACK.replace('opacity="0.4"', 'opacity="1.5"')), "opacidade que não é número"),
        (layered(files=(("data/a.png", png()), ("data/b.png", png()[:40]), ("data/c.png", png()))), "a camada data/b.png: o PNG está estragado"),
        (layered(files=(("data/a.png", png()), ("data/b.png", png(says=(60000, 5))), ("data/c.png", png()))), "a camada data/b.png: a imagem diz 60000 x 5"),
        (layered(files=(("data/a.png", png()), ("data/b.png", tiny_bomb), ("data/c.png", png()))), "a camada data/b.png: o PNG está estragado"),
        (layered(STACK.replace('x="3"', 'x="99999999999999999999"')), "lugar que não é número inteiro"), (layered(STACK.replace('w="9"', 'w="99999999999999999999"')), "stack.xml) está estragada"),
        (layered(STACK.replace('opacity="0.4"', 'opacity="1e999"')), "opacidade que não é número"),
        (layered(f'<image w="9" h="5"><stack>{many}</stack></image>'), "mais de 4096 camadas"),
        (layered(STACK.replace("svg:multiply", "m" * 5000)), "mistura com nome de mais de 80 letras"),
        # Um ponto só e 8 MB de zeros atrás, em poucos milhares de bytes, citado 4096 vezes: seriam 32 GB desdobrados. Recusa antes de passar de 256 MB.
        (layered(f'<image w="9" h="5"><stack>{many.replace(last, "")}</stack></image>', files=(("data/a.png", png(POINTS[:4], 1, 1) + bytes(8 << 20)),)), "desdobradas, somam mais que o teto de 256 MB"),
        (layered('<image w="9" h="5"><stack>' + '<layer name="grande" src="data/a.png"/>' * 5 + "</stack></image>", files=(("data/a.png", big),)), "somam mais pontos que o teto"),
        (layered('<image w="9" h="5">' + "<stack>" * 70 + "</stack>" * 70 + "</image>"), "stack.xml) está estragada"),
        (layered("<image w='9' h='5'><stack><stack name='" + "n" * 5000 + "'/></stack></image>"), "passa de 4096 letras"),
    ]
    stored = layered(method=zipfile.ZIP_STORED)
    where = listed(stored, b"data/b.png")
    spoiled += [(patched(stored, where + 16, "<I", 4321), "a camada data/b.png está estragada: a soma do zip não confere"), (patched(stored, where + 8, "<H", 1), "a camada data/b.png está protegida por senha"),
                (patched(stored, listed(stored, b"stack.xml") + 24, "<I", 5 << 20), "stack.xml) diz que passa do teto de 4 MB")]
    # Letra de controle no nome, na mistura ou no arquivo de uma camada mexeria no terminal de quem lê: solta ou por número, é recusada.
    for escape in ("&#27;[2J", "&#x1b;]0;oi&#7;", "\x1b[2J", "&#127;", "\x7f", "&#155;2J", "\x9b2J"):
        for place, other in (('name="1" src="data/b.png"', f'name="{escape}"'), ("svg:multiply", "svg:" + escape), ("data/b.png", "data/" + escape)):
            spoiled.append((layered(STACK.replace(place, other)), "stack.xml) está estragada"))
    # O que entra no deflate também tem teto, e não só o que sai: um ponto em 1 MB de recheio, citado por 4096 camadas, é recusado logo.
    dot, cited = png(POINTS[:4], 1, 1), f'<image w="9" h="5"><stack>{many.replace(last, "")}</stack></image>'
    for kind, filler in EMPTY.items():
        assert zlib.decompress(deflated(dot, filler, 100), -15) == dot, f"o recheio de blocos {kind} não é deflate de verdade"
        no_layers(with_packed("data/a.png", dot, deflated(dot, filler, 200000), cited), "é maior comprimida do que solta", f"recheio-{kind}.ora", 10)
        # O recheio que cabe no teto de bytes não cabe no de blocos; nem o que vem por dentro do PNG, que o zip encolhe mil vezes.
        few = deflated(dot, filler, 200)
        stuffed = SIGN + dot[8:33] + chunk(b"IDAT", b"\x78\x9c" + deflated(b"\0" + POINTS[:4], filler, (1 << 20) + 1 if kind == "guardados" else 300000) + struct.pack(">I", zlib.adler32(b"\0" + POINTS[:4]))) + chunk(b"IEND", b"")
        if kind == "fixos":
            no_layers(with_packed("data/a.png", dot, few, cited), "não se desdobra no tamanho", "recheio-pequeno.ora", 10)
        no_layers(layered('<image w="9" h="5"><stack>' + '<layer name="a" src="data/a.png"/>' * 40 + "</stack></image>", files=(("data/a.png", stuffed),)), "PNG está estragado", f"recheio-no-png-{kind}.ora", 10)
        refused(stuffed, "PNG está estragado", f"recheio-{kind}.png")
        refused(kra(stuffed), "PNG está estragado", f"recheio-{kind}.kra")
    # Nenhum jeito de comprimir de verdade passa do teto: código fixo com bytes que não comprimem, memória mínima, e nem um arquivo de poucos bytes.
    noise = random.Random(1).randbytes(300 * 200 * 4)
    for how in ({"strategy": zlib.Z_FIXED}, {"memLevel": 1}, {"strategy": zlib.Z_FIXED, "memLevel": 1}, {"strategy": zlib.Z_HUFFMAN_ONLY}):
        for points, wide, tall in ((noise, 300, 200), (POINTS, WIDE, TALL)):
            whole = png(points, wide, tall)
            code, said, saved = layers_of(with_packed("data/a.png", whole, deflated(whole, **how), '<image w="9" h="5"><stack><layer name="a" src="data/a.png"/></stack></image>'), "de-verdade.ora")
            assert code == 0 and saved == [(wide, tall, points)], (how, said)
    # Quem fecha um bloco a cada linha, e quem comprime com a menor memória, tem muitos blocos e abre.
    tall_one, squeeze = bytes(v for i in range(4 * 2000) for v in (i % 256, i % 7, 9, 255)), zlib.compressobj()
    lines = b"".join(squeeze.compress(b"\0" + tall_one[y * 400:(y + 1) * 400]) + squeeze.flush(zlib.Z_SYNC_FLUSH) for y in range(80)) + squeeze.flush()
    opens(SIGN + chunk(b"IHDR", struct.pack(">IIBBBBB", 100, 80, 8, 6, 0, 0, 0)) + chunk(b"IDAT", lines) + chunk(b"IEND", b""), "bloco-por-linha.png", tall_one, 100, 80)
    squeeze = zlib.compressobj(9, zlib.DEFLATED, 15, 1)
    lines = squeeze.compress(b"".join(b"\0" + noise[y * 1200:(y + 1) * 1200] for y in range(200))) + squeeze.flush()
    opens(SIGN + chunk(b"IHDR", struct.pack(">IIBBBBB", 300, 200, 8, 6, 0, 0, 0)) + chunk(b"IDAT", lines) + chunk(b"IEND", b""), "memoria-minima.png", noise, 300, 200)
    # Uma lista com 60 mil nomes, procurada por 4096 camadas; e, do nome repetido, vale o primeiro.
    crowd = [(f"{i:05}", b"") for i in range(60000)] + [("data/a.png", dot), ("data/a.png", png())]
    with warnings.catch_warnings():
        warnings.simplefilter("ignore")                      # o zipfile avisa do nome repetido
        code, said, _ = layers_of(layered(cited, files=crowd, method=zipfile.ZIP_STORED), "multidao.ora", out=False, patience=10)
    assert code == 0 and len(said) == 4097 and "\t1 x 1\t" in said[1], said[:2]
    # Byte que não é UTF-8: solto, cortado, comprido demais, metade de par e além do último. O 0x9B sozinho é de controle em terminal de 8 bits.
    for byte in (b"\x9b2J", b"\xff", b"\xc3", b"\xc0\xaf", b"\xe0\x80\xaf", b"\xed\xa0\x80", b"\xf4\x90\x80\x80", b"\xe2\x82"):
        spoiled.append((layered(STACK.encode().replace(b"fundo", byte)), "stack.xml) está estragada"))
    said = layers_of(layered(STACK.replace("fundo", "chão ♞ 𝄞")))[1]
    assert said[1].startswith("0\tchão ♞ 𝄞\t"), said
    for number, (data, why) in enumerate(spoiled):
        no_layers(data, why, f"camadas-estragadas-{number}.ora")
    luck, mixed_layers = random.Random(617), 0
    for _ in range(120):                                     # bytes trocados ao acaso, sempre os mesmos: abre ou recusa, e nunca cai
        other = bytearray(stored)
        for _ in range(luck.choice((1, 1, 2, 4))):
            other[luck.randrange(len(other))] = luck.choice((0, 1, 127, 128, 255, luck.randrange(256)))
        layers_of(bytes(other), "camadas-trocadas.ora")
        mixed_layers += 1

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
print(f"{len(good_ones)} arquivos bons abertos, {cuts} cortes, {len(lies) + 3} mentiras e 7 caminhos maliciosos recusados, e {mixed} com bytes trocados ({opened} ainda abrem); "
      f"as camadas de um .ora em 3 jeitos de zip, {len(spoiled)} listas de camadas estragadas recusadas e {mixed_layers} com bytes trocados; nunca mais que {most} MB")
