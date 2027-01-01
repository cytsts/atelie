# SPDX-License-Identifier: MIT
"""Dois personagens diferentes, saídos do mesmo arquivo de pintura, andam nas quatro direções pela animação em quadros: na foto, cada um mostra, ponto
por ponto, o quadro da folha dele que o tempo pede; a foto sai igual em duas voltas e na janela. Uso: characters.py <personagens> <atelie_compare> <pasta>"""
import re, struct, subprocess, sys, zlib
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "motor"))
from virtual_screen import Screen

program, compare, folder = sys.argv[1], sys.argv[2], Path(sys.argv[3])
folder.mkdir(parents=True, exist_ok=True)
SIDE, FRAMES = 32, 4                                       # o quadro do boneco, e quantos cada direção tem
FACINGS = ("baixo", "esquerda", "direita", "cima")         # as linhas da folha
SECONDS = {"ruiva": .15, "guarda": .2}                     # o tempo de cada quadro, na receita de cada um


def shoot(name, *options, how="--sem-janela", environment=None):
    photo = folder / f"personagens-{name}.png"
    photo.unlink(missing_ok=True)
    done = subprocess.run([program, how, photo, *options, "--tela", "960x540"], timeout=100, env=environment, capture_output=True, text=True)
    assert done.returncode == 0 and photo.is_file(), f"{name}: {done.stdout[-600:]}{done.stderr[-600:]}"
    return done.stdout


def changed(*names):
    done = subprocess.run([compare, *(folder / f"personagens-{name}.png" for name in names)], capture_output=True, text=True)
    assert done.returncode in (0, 1), done.stderr
    found = re.search(r"([\d.]+)%", done.stdout)
    return float(found[1]) if found else 0


def read_png(path):
    """Largura, altura e as linhas de um PNG de 8 bits, RGB ou RGBA, cada ponto como uma tupla."""
    data = path.read_bytes()
    assert data[:8] == b"\x89PNG\r\n\x1a\n", path
    at, packed = 8, b""
    while at < len(data):
        size, kind = struct.unpack(">I4s", data[at:at + 8])
        body, at = data[at + 8:at + 8 + size], at + 12 + size
        if kind == b"IHDR":
            wide, tall, depth, color = struct.unpack(">IIBB", body[:10])
        if kind == b"IDAT":
            packed += body
    assert depth == 8 and color in (2, 6), path
    step, raw = (3, 4)[color == 6], zlib.decompress(packed)
    line, rows, above = wide * step + 1, [], bytes(wide * step)
    for y in range(tall):
        how, row = raw[y * line], bytearray(raw[y * line + 1:(y + 1) * line])
        for i in range(len(row)):
            a, b, c = row[i - step] if i >= step else 0, above[i], above[i - step] if i >= step else 0
            near = min((abs(b - c), 0, a), (abs(a - c), 1, b), (abs(a + b - 2 * c), 2, c))[2]   # o filtro de Paeth: o vizinho mais perto de a + b - c
            row[i] = (row[i] + (0, a, b, (a + b) // 2, near)[how]) & 255
        rows.append([tuple(row[x * step:(x + 1) * step]) for x in range(wide)])
        above = row
    return wide, tall, rows


def walkers(said):
    """O que o programa conta de cada um: quem é, para onde anda, o quadro da folha que mostra, e onde e com que zoom ele caiu na foto."""
    found = re.findall(r"^(\w+) (\w+): quadro (\d+) da folha, em (-?\d+) (-?\d+), com zoom (\d+)$", said, re.M)
    assert len(found) == 8, said
    return [(who, facing, int(cell), int(x), int(y), int(zoom)) for who, facing, cell, x, y, zoom in found]


def on_photo(name, seconds, sheets):
    """Cada personagem mostra o quadro que o tempo pede, e cada ponto dele na foto é o ponto da folha: o opaco na cor dele, o vazio deixando ver o fundo."""
    said = shoot(name, *([str(seconds)] if seconds else []))
    wide, tall, photo = read_png(folder / f"personagens-{name}.png")
    blocks = {}
    for who, facing, cell, x, y, zoom in walkers(said):
        wanted = FACINGS.index(facing) * FRAMES + int(seconds / SECONDS[who] + 1e-6) % FRAMES
        assert cell == wanted, f"{name}: em {seconds} s, {who} para {facing} era para mostrar o quadro {wanted} da folha, e mostra o {cell}"
        assert zoom >= 2 and 0 <= x and 0 <= y and x + SIDE * zoom <= wide and y + SIDE * zoom <= tall, f"{name}: {who} para {facing} caiu fora da foto"
        floor = photo[y + zoom][x - 4 * zoom]              # a faixa de chão de cada um, ao lado do primeiro quadro
        sheet = sheets[who]
        for py in range(SIDE):
            for px in range(SIDE):
                point = sheet[cell // FRAMES * SIDE + py][cell % FRAMES * SIDE + px]
                want = point[:3] if point[3] == 255 else floor
                assert point[3] in (0, 255), "o boneco não tem ponto meio transparente"
                got = {photo[y + py * zoom + j][x + px * zoom + i][:3] for j in range(zoom) for i in range(zoom)}
                assert got == {want[:3]}, f"{name}: o ponto {px}, {py} de {who} para {facing} era {want[:3]}, e na foto é {sorted(got)}"
        blocks[who, facing] = [row[x:x + SIDE * zoom] for row in photo[y:y + SIDE * zoom]]
    steps = int(re.search(r"^(\d+) avisos de passo", said, re.M)[1])
    heard = sum(len([at for at in (1, 3) if at * SECONDS[who] <= seconds + 1e-6]) * 4 for who in SECONDS)   # os quadros pares avisam; quatro direções
    assert steps == heard, f"{name}: em {seconds} s eram {heard} avisos de passo, e foram {steps}"
    return blocks


done = subprocess.run([program, "--folhas", folder], capture_output=True, text=True, timeout=100)
assert done.returncode == 0, done.stdout + done.stderr
sheets = {who: read_png(folder / f"{who}.png")[2] for who in SECONDS}
assert sheets["ruiva"] != sheets["guarda"], "as duas receitas deram a mesma folha"

still = on_photo("parados", 0, sheets)
shoot("parados-de-novo")
assert changed("parados", "parados-de-novo") == 0, "duas voltas deram fotos diferentes"
for facing in FACINGS:
    assert still["ruiva", facing] != still["guarda", facing], f"os dois personagens aparecem iguais para {facing}"
assert len({str(block) for block in still.values()}) == 8, "as quatro direções de cada um são diferentes entre si"
second = on_photo("no-segundo-quadro", .25, sheets)        # os dois no segundo quadro, em que o corpo desce um ponto
assert all(second[key] != still[key] for key in still) and changed("parados", "no-segundo-quadro") > 0, "um quarto de segundo depois, todos trocaram de quadro"
walking = on_photo("andando", .5, sheets)                  # a ruiva já está no quarto quadro, e o guarda, mais lento, no terceiro
assert all(walking["ruiva", facing] != still["ruiva", facing] for facing in FACINGS) and changed("no-segundo-quadro", "andando") > 0, "meio segundo depois, cada um está no quadro do tempo dele"

with Screen() as t:
    shoot("na-janela", how="--ensaio", environment=t.environment)
    assert changed("parados", "na-janela") == 0, "a janela não mostra a mesma cena da foto"
print("dois personagens do mesmo arquivo, nas quatro direções: em três instantes, cada ponto na foto é o do quadro da folha que o tempo pede; igual em duas voltas e na janela")
