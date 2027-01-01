# SPDX-License-Identifier: MIT
"""De quem é o teclado, na janela do editor com a vista e a tabela das fichas lado a lado, numa tela virtual: com a tabela em uso, Delete, Ctrl+D e as letras não
chegam à cena; com a cena em uso, não chegam à tabela; e Ctrl+Z desfaz um passo só, na fila que é das duas.
Uso: keyboard.py <atelie_editor_window> <pasta> <fichas de exemplo>"""
import os, shutil, sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "motor"))
from virtual_screen import Program, Screen
from hand import Hand

program = sys.argv[1]
folder, sample = Path(sys.argv[2]).resolve() / "editor-teclado", Path(sys.argv[3]).resolve()
shutil.rmtree(folder, ignore_errors=True)
folder.mkdir(parents=True)
kept, cards = folder / "arrumacao", folder / "fichas"
os.environ["XDG_CONFIG_HOME"] = str(folder / "ajustes")      # nada deste teste chega à pasta de ajustes de quem o roda
shutil.copytree(sample, cards)
kept.mkdir()
(kept / "paineis.txt").write_text("atelie-paineis 1\nlado 0.18\n  abas 0 pecas\n  pilha 0.75\n    lado 0.35\n      abas 0 vista\n      abas 0 fichas\n    abas 0 propriedades arquivos conversa\n")
heroes = lambda: (cards / "heroi.fichas.toml").read_text(encoding="utf-8")


def spot(p, which):
    """Onde o programa disse que uma coisa aparece, em pontos da janela."""
    return tuple(int(v) for v in p.last(which).removeprefix(which).split()[:2])


def scene(p):
    """O que o teclado poderia mudar na cena: as peças, a escolhida, o lugar da câmera e o campo de número."""
    return [p.last(which) for which in ("lista ", "escolhida ", "câmera ", "escreve ", "mudanças ")]


def steps(p):
    return tuple(int(v) for v in p.last("passos ").split()[1:])


def life(p):
    return next((line.split(" ", 6)[6] for line in reversed(p.said()) if line.startswith("celula 0 vida ")), "")


with Screen() as t:
    def chord(*keys):
        for key in keys[:-1]:
            t.key(key, True)
        t.tap(keys[-1])
        for key in reversed(keys[:-1]):
            t.key(key, False)

    def click(which):
        hand.to(*spot(p, which)), t.button(1)

    p = Program(program, t, "--tela", "1200x700", "--arrumacao", kept, "--fichas", cards)
    p.expect(lambda: "PRONTO" in p.said() and p.last("tipo heroi "), "o editor abriu com a vista e a tabela à frente", 20)
    hand = Hand(t, p)
    assert p.last("teclado ") == "teclado cena", "com a vista à frente, o teclado começa na cena"
    click("linha parede-1 ")
    p.expect(lambda: p.last("escolhida ") == "escolhida parede-1", "a peça escolhida na lista")
    chord("Control_L", "d")
    p.expect(lambda: steps(p) == (1, 0) and p.last("lista ").endswith("de 5"), "com a cena em uso, Ctrl+D duplica")

    click("tipo heroi ")
    p.expect(lambda: p.last("teclado ") == "teclado fichas" and life(p) == "120", "um clique na tabela leva o teclado para ela")
    before, file = scene(p), heroes()
    t.tap("Delete"), chord("Control_L", "d"), [t.tap(key) for key in "wasdqef"]
    t.button(4), t.button(5)
    assert scene(p) == before and steps(p) == (1, 0) and heroes() == file, f"com a tabela em uso, uma tecla chegou à cena: {before} virou {scene(p)}"
    print("certo: com a tabela em uso, Delete, Ctrl+D, as letras e a roda não mexem na cena")

    click("celula 0 nome ")
    p.expect(lambda: p.last("digita ") == "digita Lia", "a célula abre")
    t.tap("Delete"), chord("Control_L", "d"), [t.tap(key) for key in "wasd"]
    p.expect(lambda: p.last("digita ") == "digita Liawasd", "as letras vão para a célula, e só para ela")
    assert scene(p) == before and steps(p) == (1, 0), "escrevendo na célula, uma tecla chegou à cena"
    t.tap("Return")
    p.expect(lambda: steps(p) == (2, 0) and 'nome = "Liawasd"' in heroes(), "Enter muda a ficha, na mesma fila da cena")
    click("celula 0 vida ")
    p.expect(lambda: p.last("digita ") == "digita 120", "outra célula abre")
    t.tap("BackSpace"), t.tap("5"), t.tap("Return")
    p.expect(lambda: steps(p) == (3, 0) and life(p) == "125", "e muda também")

    chord("Control_L", "z")
    p.expect(lambda: life(p) == "120" and "vida = 120" in heroes(), "Ctrl+Z desfaz na tabela")
    assert steps(p) == (2, 1) and scene(p) == before and 'nome = "Liawasd"' in heroes(), f"uma batida desfez mais de um passo: {steps(p)}"
    chord("Control_L", "z"), chord("Control_L", "z")
    p.expect(lambda: steps(p) == (0, 3) and p.last("lista ").endswith("de 4") and p.last("recado ").startswith("recado desfeito: "), "a mesma fila chega ao passo da cena, e a lista acompanha")
    assert heroes() == file and p.last("escolhida ") == "escolhida -", "desfeito tudo, o arquivo é o do começo, e a cópia não fica escolhida"
    chord("Control_L", "y"), chord("Control_L", "y"), chord("Control_L", "y")
    p.expect(lambda: steps(p) == (3, 0) and life(p) == "125" and p.last("lista ").endswith("de 5"), "Ctrl+Y refaz os três, um por batida")

    # Sair da tabela com uma célula aberta manda o que estava nela, e o teclado volta para a cena.
    click("celula 0 vida ")
    p.expect(lambda: p.last("digita ") == "digita 125", "a célula abre")
    t.tap("BackSpace"), t.tap("6")
    click("linha parede-1 ")
    p.expect(lambda: p.last("teclado ") == "teclado cena" and p.last("digita ") == "digita -" and "vida = 126" in heroes(), "um clique na lista das peças fecha a célula e manda o que estava escrito")
    t.tap("7"), t.tap("Delete")
    p.expect(lambda: "parede-1" not in p.last("lista ") and steps(p) == (5, 0), "e agora Delete apaga a peça")
    assert p.last("digita ") == "digita -" and "vida = 126" in heroes(), "com a cena em uso, uma tecla chegou à tabela"
    chord("Control_L", "z"), chord("Control_L", "z")
    p.expect(lambda: steps(p) == (3, 2) and "parede-1" in p.last("lista ") and "vida = 125" in heroes(), "da cena também se desfaz a ficha, e o arquivo dela acompanha")
    t.tap("F10")
    p.ends_well()
