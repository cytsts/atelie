# SPDX-License-Identifier: MIT
"""Pintar um mapa de azulejos na janela do editor, como quem usa, numa tela virtual: um traço arrastado, a borracha, o balde, as camadas e a grade, com o
mouse e o teclado. Grava, e confere o arquivo lugar por lugar; desfaz tudo, e ele volta igual ao do começo, byte a byte. Com a cena aberta ao lado, as
teclas de um painel não mexem no outro. Por fim, a foto mostra a cor de cada azulejo. Uso: paint.py <atelie_editor_window> <pasta>"""
import shutil, struct, subprocess, sys, tomllib, zlib
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "motor"))
from virtual_screen import Program, Screen
from hand import Hand

program, folder = sys.argv[1], Path(sys.argv[2]).resolve() / "editor-pintar"
shutil.rmtree(folder, ignore_errors=True)
(folder / "arte").mkdir(parents=True)
kept, size, fase, scene = folder / "arrumacao", ("--tela", "960x540"), folder / "fase.mapa.toml", folder / "sala.cena.toml"
WIDE, TALL = 12, 8                                         # o mapa de prova, em lugares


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


def tiles(text, layer):
    """Os azulejos de uma camada do arquivo, pelo lugar."""
    found = {}
    for y, pieces in tomllib.loads(text)["camada"][layer].items():
        if y[0] == "y" and isinstance(pieces, dict):
            for x, row in pieces.items():
                found |= {(int(x[1:]) + i, int(y[1:])): tile for i, tile in enumerate(row) if tile != -1}
    return found


write_png(folder / "arte" / "folha.png", [[color(y // 16 * 16 + x // 16) for x in range(256)] for y in range(96)])
fase.write_text(
    '[mapa]\nformato = 1\nnome = "Fase de prova"\nfolha.arquivo = "arte/folha.png"\nfolha.azulejo = [16, 16]\nfolha.colunas = 16\nfolha.beira = 0\nfolha.espaco = 0\n\n'
    '[terreno.grama]\nnome = "Grama"\nregra = "lados"\nprimeiro = 16\n\n[camada.agua]\nnome = "Água"\nordem = 0\n'
    + "".join(f"y{y}.x0 = {[0] * WIDE}\n" for y in range(TALL)) + '\n[camada.chao]\nnome = "Chão"\nordem = 1\n')
scene.write_text('[cena]\nformato = 1\ntipo = "3d"\n\n[caixa]\nnome = "Caixa"\nlugar.em = [0, 0, 0.5]\ncolisao.medida = [1, 1, 1]\n')

with Screen() as t:
    def chord(*keys):
        for key in keys[:-1]:
            t.key(key, True)
        t.tap(keys[-1])
        for key in reversed(keys[:-1]):
            t.key(key, False)

    p = Program(program, t, *size, "--arrumacao", kept, fase, scene, "--foto", folder / "janela.png", "--limite", "220")
    p.expect(lambda: "PRONTO" in p.said(), "o editor abriu o mapa e a cena", 20)
    hand = Hand(t, p)
    where = lambda which: tuple(int(v) for v in p.last(which + " ")[len(which):].split()[:2])
    steps = lambda: p.last("mapa passos ")[12:]
    choice = lambda: p.last("mapa escolha ")[13:]

    def spot(x, y):
        """O meio de um lugar do mapa, em pontos da janela."""
        left, top, side = (float(v) for v in p.last("mapa canto ").split()[2:])
        return left + (x + .5) * side, top + (y + .5) * side

    def click(at):
        hand.to(*at), t.button(1)

    def step(number, what):
        p.expect(lambda: steps() == f"{number} 0", f"passo {number}: {what}")


    assert p.last("teclado ") == "teclado mapa" and choice() == "chao pincel grama com grade" and steps() == "0 0", p.said()[-30:]
    chord("Control_L", "s")
    p.expect(lambda: p.last("mapa aviso ") == "mapa aviso Gravado em fase.mapa.toml.", "Ctrl+S grava o mapa como abriu")
    begin = fase.read_text()

    # Um arrasto rápido, em dois pulos: sete lugares seguidos, com a borda certa, e um passo só.
    hand.carry(spot(2, 2), spot(8, 2), steps=2)
    assert steps() == "0 0", "antes de soltar, o traço já era um passo"
    hand.drop()
    step(1, "o traço inteiro")
    hand.carry(spot(2, 5), spot(6, 5), steps=2)
    t.tap("Escape"), hand.to(*spot(9, 5)), hand.drop()
    assert steps() == "1 0", "o traço largado com Esc virou passo"
    t.tap("x")
    p.expect(lambda: choice() == "chao apagar grama com grade", "X pega a borracha")
    click(spot(5, 2))
    step(2, "a borracha tira um lugar do meio")

    click(where("mapa linha agua"))
    step(3, "um clique na camada troca para ela")
    click(where("mapa botão balde")), click(where("mapa azulejo 83"))
    p.expect(lambda: choice() == "agua balde 83 com grade", "o balde e o azulejo se escolhem na coluna")
    click(spot(1, 1))
    step(4, "o balde troca a água toda")
    t.tap("g")
    step(5, "G desliga a grade")
    assert choice() == "agua balde 83 sem grade", choice()
    click(where("mapa botão nova"))
    step(6, "a camada nova")
    t.tap("p"), click(spot(0, 7))
    step(7, "o pincel pinta nela um azulejo")
    click(where("mapa olho chao"))
    step(8, "o olho esconde o chão")
    assert choice() == "camada-1 pincel 83 sem grade" and p.last("mapa camadas ") == "mapa camadas camada-1 chao(escondida) agua", p.last("mapa camadas ")

    chord("Control_L", "s")
    p.expect(lambda: p.last("mapa aviso ") == "mapa aviso Gravado em fase.mapa.toml.", "e Ctrl+S grava")
    end = fase.read_text()
    # A regra dos lados: 2 é vizinho à direita, 8 à esquerda. O traço foi partido ao meio pela borracha.
    road = {(2, 2): 18, (3, 2): 26, (4, 2): 24, (6, 2): 18, (7, 2): 26, (8, 2): 24}
    assert tiles(end, "chao") == road, tiles(end, "chao")
    assert tiles(end, "agua") == {(x, y): 83 for x in range(WIDE) for y in range(TALL)} and tiles(end, "camada-1") == {(0, 7): 83}
    assert tomllib.loads(end)["camada"]["chao"]["visivel"] is False
    print("certo: o arquivo gravado tem cada azulejo no lugar em que foi pintado")

    for left in range(7, -1, -1):
        chord("Control_L", "z")
        p.expect(lambda: steps() == f"{left} {8 - left}", f"Ctrl+Z: {left} passos")
    assert choice().startswith("chao ") and choice().endswith(" com grade"), f"desfeito tudo, a camada e a grade deviam ser as do começo: {choice()}"
    chord("Control_L", "s")
    p.expect(lambda: fase.read_text() == begin, "desfeito tudo, o arquivo gravado volta igual ao do começo")
    for _ in range(8):
        chord("Control_L", "Shift_L", "z")
    p.expect(lambda: steps() == "8 0", "Ctrl+Shift+Z refaz os oito")
    chord("Control_L", "s")
    p.expect(lambda: fase.read_text() == end, "e o arquivo gravado volta igual ao do fim")

    # As teclas de um painel não mexem no outro.
    tab = lambda panel: tuple(int(v) for v in p.last(f"painel {panel} ").split()[7:9])
    click(where("linha caixa"))
    p.expect(lambda: p.last("teclado ") == "teclado vista" and p.last("escolhida ") == "escolhida caixa", "um clique na lista da cena leva as teclas para ela")
    chord("Control_L", "z"), t.tap("g"), t.tap("x")
    assert p.last("aviso ") == "aviso Não há o que desfazer." and steps() == "8 0" and choice() == "camada-1 pincel 83 sem grade", f"com as teclas na cena, o mapa mudou: {steps()}, {choice()}"
    click(tab("mapa"))
    p.expect(lambda: p.last("teclado ") == "teclado mapa", "um clique na aba do mapa as traz de volta")
    t.tap("Delete"), chord("Control_L", "d")
    assert p.last("passos ") == "passos 0 0" and p.last("lista ") == "lista caixa de 1", "com as teclas no mapa, Delete ou Ctrl+D mexeu na cena"

    # A vista: a roda aproxima, Shift e arrastar leva, e nada disso é passo.
    side = lambda: float(p.last("mapa canto ").split()[4])
    hand.to(*spot(6, 4))
    before = side()
    t.button(4)
    p.expect(lambda: side() > before, "a roda aproxima")
    t.button(5)
    p.expect(lambda: side() == before, "e afasta")
    corner, grab = p.last("mapa canto "), spot(6, 4)
    t.key("Shift_L", True), hand.carry(grab, (grab[0] + 40, grab[1] + 24)), hand.drop(), t.key("Shift_L", False)
    p.expect(lambda: p.last("mapa canto ") == "mapa canto {:.0f} {:.0f} {}".format(int(corner.split()[2]) + 40, int(corner.split()[3]) + 24, corner.split()[4]), "Shift e arrastar leva a vista junto do mouse")
    t.tap("f")
    p.expect(lambda: p.last("mapa canto ") == corner and steps() == "8 0", "F enquadra de novo, e nada disso virou passo")

    click(where("mapa olho chao"))
    step(9, "o chão aparece de novo")

    # O que outro programa gravou com a janela aberta não se perde; sem arquivo nenhum no lugar, não há o que perder.
    outside = fase.read_text().replace("Fase de prova", "Fase de outro")
    assert outside != fase.read_text()
    fase.write_text(outside), chord("Control_L", "s")
    p.expect(lambda: p.last("mapa aviso ").startswith("mapa aviso Não gravou: fase.mapa.toml mudou por fora."), "Ctrl+S recusa quando o arquivo mudou por fora, e diz")
    assert fase.read_text() == outside, "recusado, e o arquivo mudou"
    fase.rename(folder / "de-outro.mapa.toml"), chord("Control_L", "s")
    p.expect(lambda: p.last("mapa aviso ") == "mapa aviso Gravado em fase.mapa.toml." and 'nome = "Fase de prova"' in fase.read_text(), "tirado o de fora do lugar, grava")
    chord("Control_L", "s")
    assert p.last("mapa aviso ") == "mapa aviso Gravado em fase.mapa.toml.", "gravar outra vez, sem ninguém ter mexido, foi recusado"
    shown, side_now = {place: spot(*place) for place in [(x, y) for x in range(WIDE) for y in range(TALL)]}, side()
    hand.to(5, 530)                                        # fora do mapa, para a moldura do ponteiro não sair na foto
    t.tap("F10")
    p.ends_well()

# A foto: em cada lugar, a cor do azulejo da camada mais da frente. O meio do azulejo fica longe da grade e das letras, que estão nas beiras do painel.
photo = read_png(folder / "janela.png")
for (x, y), (px, py) in shown.items():
    want = color(road.get((x, y), 83))
    got = photo[int(py)][int(px)]
    assert all(abs(a - b) <= 1 for a, b in zip(want, got)), f"no lugar {x}, {y}, a foto mostra {got}, e o azulejo é {want}"
edge = [photo[int(shown[x, 6][1])][round(shown[x, 6][0] - side_now / 2)] for x in range(1, WIDE)]
assert all(all(abs(a - b) <= 1 for a, b in zip(point, color(83))) for point in edge), f"com a grade desligada, ainda há linha entre os azulejos: {edge}"
fase.write_text(end)
done = subprocess.run([program, "--sem-janela", *size, fase, folder / "aberta.png"], capture_output=True, text=True, timeout=60)
assert done.returncode == 0, done.stdout[-600:] + done.stderr[-600:]
photo = read_png(folder / "aberta.png")
edge = [photo[int(shown[x, 6][1])][round(shown[x, 6][0] - side_now / 2)] for x in range(1, WIDE)]
assert all(sum(point) > sum(color(83)) + 30 for point in edge), f"ao abrir, a grade devia aparecer entre os azulejos: {edge}"
assert all(abs(a - b) <= 1 for a, b in zip(photo[int(shown[3, 2][1])][int(shown[3, 2][0])], color(83))), "a camada escondida no arquivo apareceu na foto"
print("as fotos conferem: cada lugar tem a cor do azulejo dele, e a grade aparece e some")

fase.write_text(end.replace("arte/folha.png", "arte/outra.png"))
done = subprocess.run([program, "--sem-janela", *size, fase, folder / "nada.png"], capture_output=True, text=True, timeout=60)
assert done.returncode != 0 and not (folder / "nada.png").exists() and "arte/outra.png não abriu" in done.stdout + done.stderr, done.stdout[-600:] + done.stderr[-600:]
print("certo: sem a folha, o editor diz qual é e não abre")

outside = folder.parent / "editor-pintar-fora.png"
shutil.copy(folder / "arte" / "folha.png", outside), (folder / "arte" / "outra.png").symlink_to(outside)
done = subprocess.run([program, "--sem-janela", *size, fase, folder / "nada.png"], capture_output=True, text=True, timeout=60)
assert done.returncode != 0 and not (folder / "nada.png").exists() and "arte/outra.png é um atalho para fora da pasta do mapa" in done.stdout + done.stderr, done.stdout[-600:] + done.stderr[-600:]
(folder / "arte" / "outra.png").unlink(), (folder / "arte" / "outra.png").symlink_to("folha.png")
done = subprocess.run([program, "--sem-janela", *size, fase, folder / "atalho.png"], capture_output=True, text=True, timeout=60)
assert done.returncode == 0 and (folder / "atalho.png").exists(), done.stdout[-600:] + done.stderr[-600:]
print("certo: a folha que é atalho para fora da pasta do mapa é recusada, e a que é atalho para dentro abre")
