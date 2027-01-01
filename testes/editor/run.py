# SPDX-License-Identifier: MIT
"""O jogo noutra janela, o registro e os testes, numa tela virtual: F5 joga a cena com a mudança que não foi gravada, o teclado chega ao jogo, o que ele diz
aparece no registro e abre o arquivo na linha; o jogo que fecha ou cai não mexe no editor nem na cena; e os testes do projeto rodam, e param no meio.
Uso: run.py <atelie_editor_window> <pasta>"""
import ctypes, os, shutil, signal, sys, tempfile, time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "motor"))
from virtual_screen import Program, Screen
from hand import Hand
from picture import write_png

program, folder = sys.argv[1], Path(sys.argv[2]).resolve() / "editor-rodar"
shutil.rmtree(folder, ignore_errors=True)
game, temporary = folder / "jogo", folder / "temporaria"
for name in ("arte", "cenas", "scripts", "testes"):
    (game / name).mkdir(parents=True)
temporary.mkdir()
write_png(game / "arte/caixa.png", [[(230, 40, 40)] * 32 for _ in range(32)])
(game / "projeto.toml").write_text('[projeto]\nformato = 1\nnome = "Prova"\ncena = "cenas/inicio.cena.toml"\npontos_por_metro = 16\njanela = [320, 240]\n')
scene = game / "cenas/rua.cena.toml"
scene.write_text('[cena]\nformato = 1\ntipo = "2d"\nscript.arquivo = "scripts/rua.lua"\n\n[caixa]\nnome = "Caixa"\nimagem.arquivo = "arte/caixa.png"\nlugar.em = [64, 96]\n\n[camera]\nnome = "Câmera"\ncamera.altura = 240\nlugar.em = [128, 96]\n')
(game / "cenas/inicio.cena.toml").write_text('[cena]\nformato = 1\ntipo = "2d"\nscript.arquivo = "scripts/inicio.lua"\n')
(game / "scripts/inicio.lua").write_text('function comeco()\n  dizer("aqui é o começo")\nend\n')
(game / "scripts/rua.lua").write_text('function comeco()\n  dizer("a caixa está em " .. math.floor(ler("caixa", "lugar.em")[1]))\n  guardar({moedas = 3}, 1)\nend\n\n'
                                      'function passo()\n  if apertou("direita") then dizer("andou") end\n  if apertou("agir") then\n    local nada = nil\n    nada.x = 1\n  end\nend\n')
(game / "testes/conta.lua").write_text('teste("soma", function() assert(1 + 1 == 2) end)\nteste("erra", function()\n  assert(1 == 2, "não é igual")\nend)\n')
(game / "testes/fim.lua").write_text('for i = 1, 200 do teste("demora " .. i, function() local n = 0 while true do n = n + 1 end end) end\n')  # cada um vai até o teto de contas
os.environ |= {"XDG_CONFIG_HOME": str(folder / "ajustes"), "XDG_DATA_HOME": str(folder / "pessoa"), "TMPDIR": str(temporary)}

layout, got, writer = folder / "arrumacao", folder / "recebeu", folder / "escreve"  # o editor de texto: um programa que anota o que recebeu
layout.mkdir(), (layout / "editor-de-texto.txt").write_text(f"{writer} {{arquivo}} {{linha}}")
writer.write_text(f'#!/bin/sh\nprintf "%s:%s" "$1" "$2" > "{got}"\n'), writer.chmod(0o755)


def children(pid):
    return [int(n) for n in Path(f"/proc/{pid}/task/{pid}/children").read_text().split()]


def alive(pid):
    return Path(f"/proc/{pid}").exists()


with Screen() as t:
    p = Program(program, t, "--tela", "1200x760", scene, "--arrumacao", layout, "--foto", folder / "janela.png", "--limite", "220")
    p.expect(lambda: "PRONTO" in p.said(), "o editor abriu", 20)
    hand, editor, how = Hand(t, p), ctypes.c_ulong(), ctypes.c_int()
    t.X.XGetInputFocus(t.d, ctypes.byref(editor), ctypes.byref(how))
    to_editor = lambda: (t.X.XSetInputFocus(t.d, editor, 1, 0), t.X.XRaiseWindow(t.d, editor), t.settle())
    where = lambda which: tuple(int(v) for v in p.last(which + " ")[len(which):].split()[:2])
    click = lambda at: (hand.to(*at), t.button(1))
    tab = lambda name: click(tuple(int(v) for v in p.last(f"painel {name} ").split(" aba ")[1].split()[:2]))

    def spots(panel):
        line = next((l for l in reversed(list(p.lines)) if l.startswith(panel + " ") and not l.startswith((panel + " abre ", panel + " tem "))), "")
        found = {}
        for one in line.rstrip("\n").removeprefix(panel + " ").split("\t"):
            if one.strip():
                head, _, text = one.partition(" * " if " * " in one else " - ")
                name, x, y = head.rsplit(" ", 2)
                found[name] = ((int(x), int(y)), text)
        return found

    says = lambda text: next((name for name, (_, line) in spots("registro").items() if text in line), None)
    outside = lambda: p.last("fora ") == "fora jogando"

    before = scene.read_bytes()
    click(where("plana peça caixa")), hand.carry(where("plana peça caixa"), tuple(a + b for a, b in zip(where("plana peça caixa"), (160, 0)))), hand.drop()
    p.expect(lambda: p.last("passos ") == "passos 1 0", "a caixa mudou de lugar, e não foi gravada")
    t.tap("F5")
    p.expect(lambda: outside() and says("a caixa está em "), "F5 abre o jogo noutra janela, e o que ele diz aparece", 60)
    told = spots("registro")[says("a caixa está em ")][1]
    assert told != "a caixa está em 64", "o jogo abriu a cena gravada, e não a da janela"
    assert scene.read_bytes() == before, "jogar gravou a cena"
    p.expect(lambda: list((folder / "pessoa/atelie-editor").rglob("*.toml")) and not (folder / "pessoa/atelie").exists(), "a partida do teste fica longe das de quem joga")
    assert len(list(temporary.iterdir())) == 1, "a cópia devia ser uma pasta só"
    (player,) = children(p.p.pid)

    def to_game(key, right, what):
        end = time.time() + 40
        while time.time() < end and not right():
            t.focus(), t.tap(key), time.sleep(.2)
        p.expect(right, what, 1)

    to_game("Right", lambda: says("andou"), "o teclado chega ao jogo")
    to_game("e", lambda: says("rua.lua, linha 10"), "e o erro do script aparece na hora, com o lugar")
    to_editor(), t.key("Control_L", True), t.tap("z"), t.key("Control_L", False)
    p.expect(lambda: p.last("passos ") == "passos 0 1" and outside(), "com o jogo aberto, o editor segue livre")
    click(spots("registro")[says("rua.lua, linha 10")][0])
    p.expect(lambda: p.last("registro abre ") == "registro abre scripts/rua.lua:10", "um clique leva ao arquivo na linha")
    opened = lambda file: p.expect(lambda: got.exists() and got.read_text() == f"{game}/{file}", f"o editor de texto abriu {file}")
    opened("scripts/rua.lua:10")
    t.tap("m"), t.tap("o"), t.tap("u")
    t.tap("BackSpace"), t.tap("BackSpace"), t.tap("BackSpace"), t.tap("a"), t.tap("n"), t.tap("d")
    p.expect(lambda: [n for n in spots("registro") if n.startswith("linha ")] == ["linha 0"] and says("andou"), "a procura deixa só o que tem o texto")
    t.tap("Escape")
    p.expect(lambda: says("a caixa está em "), "e Esc a limpa")

    os.kill(player, signal.SIGSEGV)
    p.expect(lambda: not outside() and says("O jogo caiu"), "o jogo caiu, e o registro diz")
    p.expect(lambda: p.p.poll() is None and not list(temporary.iterdir()) and not alive(player), "o editor continua, e nada ficou para trás")
    click(where("botão daqui"))
    p.expect(lambda: outside() and says("aqui é o começo"), "o outro botão joga da primeira cena", 60)
    (player,) = children(p.p.pid)
    os.kill(player, signal.SIGSTOP), to_editor(), click(where("botão jogar"))
    p.expect(lambda: not outside() and not alive(player), "o jogo travado se encerra pelo editor")
    assert scene.read_bytes() == before, "a cena gravada mudou"

    tab("testes")
    p.expect(lambda: p.last("provas ").startswith("provas -soma -erra -demora 1 ") and p.last("provas ").endswith(" parado"), "os testes do projeto aparecem", 20)
    click(spots("testes")["todos"][0])
    p.expect(lambda: any(l.startswith("provas csoma Xerra ") and " rdemora " in l and l.endswith(" rodando") for l in p.said()), "certo, caído e em andamento", 20)
    (runner,) = children(p.p.pid)
    click(spots("testes")["parar"][0])
    p.expect(lambda: p.last("provas ").startswith("provas csoma Xerra ") and p.last("provas ").endswith("-demora 200 parado") and not alive(runner), "e para no meio")
    click(spots("testes")["linha 1"][0])
    p.expect(lambda: p.last("testes abre ") == "testes abre testes/conta.lua:3", "o que caiu abre na linha")
    opened("testes/conta.lua:3")
    click(spots("testes")["linha 0"][0]), click(spots("testes")["um"][0])
    p.expect(lambda: p.last("provas ").startswith("provas csoma Xerra ") and p.last("provas ").endswith("-demora 200 parado"), "roda um só")

    t.tap("F5"), p.expect(lambda: outside() and len(children(p.p.pid)) == 1, "joga de novo", 60)
    (player,) = children(p.p.pid)
    to_editor(), t.tap("F10"), p.ends_well()
    assert not alive(player) and not list(temporary.iterdir()), "o jogo ficou aberto depois do editor"
print("o jogo abre noutra janela, o registro e os testes acompanham, e nada sobra")
