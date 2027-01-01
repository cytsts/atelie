# SPDX-License-Identifier: MIT
"""O depurador e o pacote na janela do editor, numa tela virtual: o ponto de parada na margem, a pilha e as variáveis com o jogo parado, um valor mudado, o erro que
para sozinho; o F5 comum sem depurador; e o pacote, que não sai com mudança sem gravar e no fim abre a pasta. Nenhum programa sobra.
Uso: debug.py <atelie_editor_window> <pasta>"""
import ctypes, os, shutil, sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "motor"))
from virtual_screen import Program, Screen
from hand import Hand
from picture import write_png

program, folder = sys.argv[1], Path(sys.argv[2]).resolve() / "editor-depurar"
shutil.rmtree(folder, ignore_errors=True)
game, temporary, packed = folder / "jogo", folder / "temporaria", folder / "aqui"
for name in ("arte", "cenas", "scripts"):
    (game / name).mkdir(parents=True)
temporary.mkdir(), packed.mkdir(), (folder / "programas").mkdir()
write_png(game / "arte/caixa.png", [[(230, 40, 40)] * 32 for _ in range(32)])
(game / "projeto.toml").write_text('[projeto]\nformato = 1\nnome = "Prova"\ncena = "cenas/rua.cena.toml"\npontos_por_metro = 16\njanela = [320, 240]\n')
scene = game / "cenas/rua.cena.toml"
scene.write_text('[cena]\nformato = 1\ntipo = "2d"\nscript.arquivo = "scripts/rua.lua"\n\n[caixa]\nnome = "Caixa"\nimagem.arquivo = "arte/caixa.png"\nlugar.em = [64, 96]\n\n[camera]\nnome = "Câmera"\ncamera.altura = 240\nlugar.em = [128, 96]\n')
(game / "scripts/rua.lua").write_text('local passos = 0\n\nfunction comeco()\n  dizer("começou")\nend\n\nfunction passo()\n  passos = passos + 1\n  if passos > 1000000 then\n    local nada = nil\n    dizer(nada.campo)\n  end\nend\n')
opener = folder / "programas/xdg-open"
opener.write_text(f'#!/bin/sh\nprintf %s "$1" > "{folder}/aberta"\n'), opener.chmod(0o755)
os.environ |= {"XDG_CONFIG_HOME": str(folder / "ajustes"), "XDG_DATA_HOME": str(folder / "pessoa"), "TMPDIR": str(temporary), "PATH": f"{folder}/programas:{os.environ['PATH']}"}


def children(pid):
    return [int(n) for n in Path(f"/proc/{pid}/task/{pid}/children").read_text().split()]


with Screen() as t:
    p = Program(program, t, "--tela", "1200x760", scene, "--foto", folder / "janela.png", "--limite", "220")
    p.expect(lambda: "PRONTO" in p.said(), "o editor abriu", 20)
    hand, editor, how = Hand(t, p), ctypes.c_ulong(), ctypes.c_int()
    t.X.XGetInputFocus(t.d, ctypes.byref(editor), ctypes.byref(how))
    to_editor = lambda: (t.X.XSetInputFocus(t.d, editor, 1, 0), t.X.XRaiseWindow(t.d, editor), t.settle())  # a janela do jogo abre por cima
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

    def press(panel, name):
        p.expect(lambda: name in spots(panel), f"{name} aparece em {panel}")
        click(spots(panel)[name][0])

    def write(text):
        for _ in range(12):
            t.tap("BackSpace")
        for letter in text:
            t.tap(letter)
        t.tap("Return")

    state = lambda: p.last("depurador ").removeprefix("depurador ")
    value = lambda name: next((spots("depurar").get(key.replace("nome", "valor"), ((0, 0), ""))[1] for key, (_, text) in spots("depurar").items() if key.startswith("linha nome") and text == name), None)

    tab("depurar"), press("depurar", "linha margem 8")
    p.expect(lambda: "linha ponto 0" in spots("depurar"), "o ponto de parada entrou")
    press("depurar", "depurar")
    p.expect(lambda: state().startswith("parado scripts/rua.lua:8"), "o jogo para no ponto", 60)
    p.expect(lambda: value("passos") == "0", "e a variável aparece"), to_editor()
    (player,) = children(p.p.pid)
    assert b"ATELIE_DEPURAR_SENHA" not in Path(f"/proc/{player}/cmdline").read_bytes() and b"--depurar" in Path(f"/proc/{player}/cmdline").read_bytes()
    press("depurar", "passar")
    p.expect(lambda: state().startswith("parado scripts/rua.lua:9") and value("passos") == "1", "passa por cima, e ela mudou")
    row = next(key for key, (_, text) in spots("depurar").items() if key.startswith("linha nome") and text == "passos")
    press("depurar", row.replace("nome", "valor")), write("2000000")
    p.expect(lambda: value("passos") == "2000000", "muda o valor")
    press("depurar", "linha margem 8")
    p.expect(lambda: " - 8\t" in p.last("depurar "), "o ponto sai")
    press("depurar", "seguir")
    p.expect(lambda: state().startswith("parado scripts/rua.lua:11 Parou no erro"), "e para sozinho no erro", 20)
    press("depurar", "parar")
    p.expect(lambda: state().startswith("fora") and not children(p.p.pid) and not list(temporary.iterdir()), "o jogo se encerra, e nada sobra")
    tab("registro")
    p.expect(lambda: any("começou" in text for _, text in spots("registro").values()) and sum("nada" in text for _, text in spots("registro").values()) == 1, "o que ele disse, e o erro uma vez só, estão no registro")

    tab("exportar"), press("exportar", "exportar")
    p.expect(lambda: p.last("pacote ").startswith("pacote Pronto: ") and (folder / "aberta").exists(), "o pacote sai, e a pasta se abre", 90)
    made = Path(p.last("pacote ").removeprefix("pacote Pronto: ").split(". Há")[0])
    assert made.is_file() and (folder / "aberta").read_text() == str(made.parent), made
    assert any("arte/caixa.png não tem ficha" in text for _, text in spots("exportar").values()), "a arte sem crédito não apareceu"
    made.unlink()
    tab("vista"), click(where("plana peça caixa")), hand.carry(where("plana peça caixa"), tuple(a + b for a, b in zip(where("plana peça caixa"), (80, 0)))), hand.drop()
    p.expect(lambda: p.last("passos ") == "passos 1 0", "a caixa mudou de lugar, e não foi gravada")
    press("exportar", "exportar")
    p.expect(lambda: p.last("pacote ").startswith("pacote recusa Há mudança"), "com mudança sem gravar, não há pacote")

    t.tap("F5")
    p.expect(lambda: p.last("fora ") == "fora jogando" and children(p.p.pid), "F5 joga sem depurador", 60), to_editor()
    (player,) = children(p.p.pid)
    assert b"--depurar" not in Path(f"/proc/{player}/cmdline").read_bytes()
    t.tap("F5"), p.expect(lambda: not children(p.p.pid), "e para")
    tab("depurar"), press("depurar", "linha margem 9")
    p.expect(lambda: " * 9\t" in p.last("depurar "), "outro ponto")
    press("depurar", "depurar")
    p.expect(lambda: state().startswith("parado scripts/rua.lua:9") and value("passos") == "1", "a cópia com a mudança também para; e fecha-se o editor com o jogo parado", 60), to_editor()
    (player,) = children(p.p.pid)
    t.tap("F10"), p.ends_well()
    assert not Path(f"/proc/{player}").exists() and not list(temporary.iterdir()), "algo sobrou depois do editor"
print("o script se vê por dentro na janela, o pacote sai dela, e nada sobra")
