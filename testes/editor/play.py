# SPDX-License-Identifier: MIT
"""Jogar na janela do editor, numa tela virtual: mexe numa peça, aperta F5, o script e a física mudam a cópia, tenta editar e não pode, para, e a cena
gravada é igual à de antes, byte a byte, com a escolha, a câmera e o desfazer onde estavam. Depois começa da câmera, pelo botão; de outra cena, noutro
lugar e com uma partida; e com um script que erra. Por fim, a gravação é repetida sem janela, e a foto tem de ser a mesma.
Uso: play.py <atelie_editor_window> <atelie_compare> <pasta>"""
import shutil, struct, subprocess, sys, zlib
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "motor"))
from virtual_screen import Program, Screen
from hand import Hand

program, compare = sys.argv[1:3]
folder = Path(sys.argv[3]).resolve() / "editor-jogar"
shutil.rmtree(folder, ignore_errors=True)
(folder / "projeto").mkdir(parents=True)
scene, size, recorded = folder / "projeto" / "rua.cena.toml", ("--tela", "960x540"), folder / "gravado.txt"
kept = ("--arrumacao", folder / "arrumacao")
HEAD = '[cena]\nformato = 1\ntipo = "3d"\n'
scene.write_text(
    HEAD + 'jogo.heroi = "heroi"\n\n[caixa]\nnome = "Caixa"\ncolisao.medida = [1, 1, 1]\ncorpo.solto = true\nlugar.em = [3, 0, 4]\n\n'
    '[chao]\nnome = "Chão"\ncolisao.medida = [12, 12, 0.5]\nlugar.em = [0, 0, -0.25]\n\n'
    '[heroi]\nnome = "Herói"\ncolisao.medida = [0.5, 0.5, 1.75]\nlugar.em = [-2, 0, 0.875]\nscript.arquivo = "anda.lua"\n')
(folder / "projeto" / "anda.lua").write_text(
    "local eu\nfunction comeco(peca)\n  eu = peca\n  criar{nome = 'Vela', numero = 'vela', em = {0, 3, 1}}\n  dizer('vida ' .. (ler('cena', 'heroi.vida') or 'nenhuma'))\nend\n"
    "function passo(s)\n  local em = ler(eu, 'lugar.em')\n  mover(eu, {em[1], em[2] + s, em[3]})\nend\n")
(folder / "projeto" / "torre.cena.toml").write_text(HEAD + 'jogo.heroi = "guarda"\n\n[guarda]\nnome = "Guarda"\nlugar.em = [0, 0, 1]\nscript.arquivo = "anda.lua"\n')
(folder / "projeto" / "ruim.cena.toml").write_text(HEAD + '\n[peca]\nnome = "Peça"\nlugar.em = [0, 0, 1]\nscript.arquivo = "erra.lua"\n')
(folder / "projeto" / "erra.lua").write_text("local n = 0\nfunction passo()\n  n = n + 1\n  if n > 20 then mover('ninguem', {0, 0, 0}) end\nend\n")


start = scene.read_bytes()


def numbers(line, skip):
    return [float(v) for v in line.split()[skip:]]


def orange(photo, rect):
    """Quantos pontos da foto, dentro do retângulo, são de um laranja mais claro que o da moldura: só o aviso é assim. A letra, pequena, não chega à cor cheia."""
    data, parts, i = photo.read_bytes(), {}, 8
    while i < len(data):
        length, kind = struct.unpack(">I4s", data[i:i + 8])
        parts[kind], i = parts.get(kind, b"") + data[i + 8:i + 8 + length], i + length + 12
    wide, tall, depth, kind = struct.unpack(">IIBB", parts[b"IHDR"][:10])
    assert depth == 8 and kind in (2, 6), "a foto não é um PNG de 8 bits por cor"
    size, raw, found = 3 if kind == 2 else 4, zlib.decompress(parts[b"IDAT"]), 0
    above, (x, y, w, h) = bytearray(wide * size), rect
    for line in range(min(tall, y + h)):
        at = line * (wide * size + 1)
        how, row = raw[at], bytearray(raw[at + 1:at + 1 + wide * size])
        for k in range(len(row) if how else 0):
            a, b, c = row[k - size] if k >= size else 0, above[k], above[k - size] if k >= size else 0
            near = min((abs(b - c), 0, a), (abs(a - c), 1, b), (abs(a + b - 2 * c), 2, c))[2]
            row[k] = (row[k] + (0, a, b, (a + b) // 2, near)[how]) & 255
        above = row
        if line >= y:
            found += sum(row[k * size] > 186 and row[k * size] - row[k * size + 2] > 85 for k in range(x, min(x + w, wide)))
    return found


with Screen() as t:
    def chord(*keys):
        for key in keys[:-1]:
            t.key(key, True)
        t.tap(keys[-1])
        for key in reversed(keys[:-1]):
            t.key(key, False)

    p = Program(program, t, *size, *kept, "--gravar", recorded, scene, "--foto", folder / "janela.png")
    p.expect(lambda: "PRONTO" in p.said(), "o editor abriu a rua", 20)
    hand = Hand(t, p)

    def click(which):
        hand.to(*numbers(p.last(which), len(which.split()))), t.button(1)

    def save():
        chord("Control_L", "s")
        p.expect(lambda: p.last("aviso ") == "aviso Gravada em rua.cena.toml.", "Ctrl+S grava a cena")
        return scene.read_bytes()

    def state():
        return [p.last(which) for which in ("escolhida ", "passos ", "mudanças ", "câmera ", "lista ", "lugar heroi ", "lugar caixa ", "giro ")]

    click("linha chao "), chord("Control_L", "d")
    p.expect(lambda: p.last("passos ") == "passos 1 0", "há um passo de desfazer")
    click("linha heroi ")
    p.expect(lambda: p.last("escolhida ") == "escolhida heroi", "o herói está escolhido")
    before, was = save(), state()

    t.tap("F5")
    p.expect(lambda: p.last("jogando ") == "jogando sim", "F5 joga")
    p.expect(lambda: p.last("jogo heroi ") and numbers(p.last("jogo heroi "), 2)[1] > .3, "o script anda com o herói da cópia")
    p.expect(lambda: abs(numbers(p.last("jogo caixa "), 2)[2] - .5) < .03, "a caixa solta cai e para no chão")
    assert p.last("jogo vela ") and p.last("recado ") == "recado vida nenhuma", "o script devia ter criado a vela e deixado o recado"
    t.tap("Delete")
    p.expect(lambda: p.last("aviso ").startswith("aviso Jogando: pare com F5"), "durante o jogo, Delete não apaga, e o aviso diz por quê")
    chord("Control_L", "z"), chord("Control_L", "d"), chord("Control_L", "s"), click("linha caixa "), click("oferta Caixa ")
    x, y, w, h = (int(v) for v in p.last("painel vista ").split()[2:6])
    hand.carry((x + w * .3, y + h * .6), (x + w * .5, y + h * .7)), hand.drop()
    hand.to(x + w * .5, y + h * .5), t.button(1), t.tap("w")
    assert p.last("jogando ") == "jogando sim" and state() == was and scene.read_bytes() == before, f"jogando, nada se edita nem se grava: {was}, {state()}"
    t.tap("F5")
    p.expect(lambda: p.last("jogando ") == "jogando não" and p.last("aviso ") == "aviso O jogo parou. A cena está como antes.", "F5 de novo para")
    assert state() == was, f"a escolha, a câmera, a lista e o desfazer deviam ser os de antes: {was}, {state()}"
    assert save() == before, "depois de jogar, a cena gravada não é igual à de antes, byte a byte"
    print("certo: a cena gravada depois do jogo é igual à de antes, byte a byte")

    click("botão daqui ")
    p.expect(lambda: p.last("jogando ") == "jogando sim" and p.last("recado "), "o botão Jogar daqui joga da câmera")
    p.expect(lambda: numbers(p.last("jogo heroi "), 2)[2] > 3, "com o herói na altura dela")
    click("botão jogar ")
    p.expect(lambda: p.last("jogando ") == "jogando não", "o botão para")
    chord("Control_L", "z")
    p.expect(lambda: p.last("passos ") == "passos 0 1", "e o desfazer de antes do jogo ainda vale")
    t.tap("F10"), p.ends_well()

    # De outra cena do projeto, noutro lugar, com uma partida.
    (folder / "meio.partida.toml").write_text('formato = 1\nnome = "No meio"\nheroi.vida = 7.5\n')
    p = Program(program, t, *size, *kept, scene, "--comeco-cena", "torre.cena.toml", "--comeco-em", "4,-6,2", "--comeco-estado", folder / "meio.partida.toml", "--foto", folder / "jogando.png")
    p.expect(lambda: "PRONTO" in p.said(), "o editor abriu com um começo pedido", 20)
    hand = Hand(t, p)
    t.tap("F5")
    p.expect(lambda: p.last("jogo guarda ") and p.last("recado ") == "recado vida 7.5", "o jogo começa na outra cena, com a partida pedida")
    at = numbers(next(line for line in p.said() if line.startswith("jogo guarda ")), 2)
    assert at[0] == 4 and -6 <= at[1] < -4 and at[2] == 2, f"a guarda devia começar no lugar pedido: {at}"
    t.tap("F5")
    p.expect(lambda: p.last("jogando ") == "jogando não" and p.last("lugar heroi "), "parado, a vista volta à rua")
    t.tap("F5")
    p.expect(lambda: p.last("jogando ") == "jogando sim", "e joga outra vez")
    t.tap("Delete")
    p.expect(lambda: p.last("aviso ").startswith("aviso Jogando: pare com F5"), "tentar editar traz o aviso")
    sight = [int(v) for v in p.last("painel vista ").split()[2:6]]
    t.tap("F10"), p.ends_well()                            # fechar no meio do jogo também acaba bem
    seen = orange(folder / "jogando.png", sight)
    assert seen > 20, f"o aviso de parar devia estar escrito na vista, com a cor dele: {seen} pontos"
    print("certo: o aviso está na vista")

    # O script erra no meio do jogo: ele para, o motivo aparece, e o editor continua.
    p = Program(program, t, *size, *kept, folder / "projeto" / "ruim.cena.toml", "--foto", folder / "erro.png")
    p.expect(lambda: "PRONTO" in p.said(), "o editor abriu a cena do script ruim", 20)
    hand = Hand(t, p)
    t.tap("F5")
    p.expect(lambda: "erra.lua, linha 4" in p.last("parou ") and p.last("jogando ") == "jogando não", "o erro do script para o jogo e diz a linha")
    t.tap("F10"), p.ends_well()

scene.write_bytes(start)
done = subprocess.run([program, "--sem-janela", *size, scene, folder / "repetida.png", recorded], capture_output=True, text=True, timeout=180)
assert done.returncode == 0, f"a repetição não chegou ao fim: {done.stdout[-600:]}{done.stderr[-600:]}"
assert "jogando sim" in done.stdout.splitlines(), "a repetição sem janela também devia jogar"
assert subprocess.run([compare, folder / "janela.png", folder / "repetida.png"], capture_output=True).returncode == 0, "a janela não mostra o mesmo que a repetição sem ela"
print("tudo certo")
