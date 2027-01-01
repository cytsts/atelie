# SPDX-License-Identifier: MIT
"""De quem é o teclado, na janela do editor com a vista e a tabela das fichas lado a lado, numa tela virtual: com a tabela em uso, Delete, Ctrl+D e as letras não
chegam à cena; com a cena em uso, não chegam à tabela; e Ctrl+Z desfaz um passo só, na fila que é das duas. Jogando, o teclado e os cliques não chegam a
nenhuma das duas, as fichas que o script muda são as da cópia, e F5 e Parar funcionam com a tabela na frente da vista.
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
    assert p.last("painel mapa ").split()[2:6] == p.last("painel vista ").split()[2:6] != p.last("painel pecas ").split()[2:6], "o mapa, que esta arrumação guardada não conhecia, devia vir junto da vista, e não na coluna das peças"
    assert p.last("teclado ") == "teclado vista", "com a vista à frente, o teclado começa na cena"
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
    p.expect(lambda: p.last("teclado ") == "teclado vista" and p.last("digita ") == "digita -" and "vida = 126" in heroes(), "um clique na lista das peças fecha a célula e manda o que estava escrito")
    t.tap("7"), t.tap("Delete")
    p.expect(lambda: "parede-1" not in p.last("lista ") and steps(p) == (5, 0), "e agora Delete apaga a peça")
    assert p.last("digita ") == "digita -" and "vida = 126" in heroes(), "com a cena em uso, uma tecla chegou à tabela"
    chord("Control_L", "z"), chord("Control_L", "z")
    p.expect(lambda: steps(p) == (3, 2) and "parede-1" in p.last("lista ") and "vida = 125" in heroes(), "da cena também se desfaz a ficha, e o arquivo dela acompanha")

    # F5 com uma célula aberta: o que serve vale antes do jogo, e o que não serve não o deixa começar.
    click("celula 0 vida ")
    p.expect(lambda: p.last("digita ") == "digita 125", "a célula abre antes do jogo")
    t.tap("9"), t.tap("9"), t.tap("F5")
    p.expect(lambda: p.last("parou ").startswith("parou O jogo não começou. A ficha que se estava escrevendo não serve: "), "com um valor que não serve na célula, F5 não joga e diz por quê")
    assert p.last("jogando ") == "jogando não" and p.last("digita ") == "digita 12599" and "vida = 125" in heroes(), "a célula devia continuar aberta, com o que se escreveu"
    t.tap("BackSpace"), t.tap("BackSpace"), t.tap("BackSpace"), t.tap("7"), t.tap("F5")
    p.expect(lambda: p.last("jogando ") == "jogando sim" and p.last("digita ") == "digita -" and "vida = 127" in heroes(), "com um que serve, a ficha muda e o jogo começa")
    before, file, now = scene(p), heroes(), steps(p)
    [t.tap(key) for key in ("5", "Return", "Delete", "Down")], chord("Control_L", "z"), chord("Control_L", "y"), chord("Control_L", "d"), t.button(5)
    click("celula 0 vida ")
    p.expect(lambda: p.last("aviso ").startswith("aviso Jogando: pare com F5"), "o clique na tabela, jogando, só traz o aviso")
    click("apaga 0 "), click("nova "), [t.tap(key) for key in ("6", "Return")]
    assert p.last("jogando ") == "jogando sim" and (scene(p), heroes(), steps(p), p.last("digita ")) == (before, file, now, "digita -"), "jogando, o teclado ou um clique mexeu nas fichas ou na cena"
    t.tap("F5")
    p.expect(lambda: p.last("jogando ") == "jogando não", "F5 para, com a tabela em uso")
    assert (scene(p), heroes(), steps(p), life(p), p.last("digita ")) == (before, file, now, "127", "digita -"), "parado o jogo, as fichas e a cena deviam ser as de antes"
    t.tap("F10")
    p.ends_well()

    # A tabela na frente da vista, no mesmo lugar, e um script que muda as fichas da cópia.
    (kept / "paineis.txt").write_text("atelie-paineis 1\nlado 0.18\n  abas 0 pecas\n  pilha 0.75\n    abas 1 vista fichas\n    abas 0 propriedades arquivos conversa\n")
    (folder / "jogo").mkdir()
    (folder / "jogo/rua.cena.toml").write_text('[cena]\nformato = 1\ntipo = "3d"\nscript.arquivo = "fere.lua"\n')
    (folder / "jogo/fere.lua").write_text("function passo()\n  local quem = fichas('heroi')[1]\n  mudar_ficha('heroi', quem, 'vida', 1)\n  criar{nome = 'Marca ' .. ficha('heroi', quem, 'vida')}\n  tirar('cena', 'script.arquivo')\nend\n")
    p = Program(program, t, "--tela", "1200x700", "--arrumacao", kept, "--fichas", cards, folder / "jogo/rua.cena.toml")
    p.expect(lambda: "PRONTO" in p.said() and p.last("tipo heroi "), "o editor abriu com a tabela na frente da vista", 20)
    hand = Hand(t, p)
    click("tipo heroi "), t.tap("F5")
    p.expect(lambda: p.last("jogando ") == "jogando sim" and any(line.startswith("jogo marca-1-") for line in p.said()), "F5 joga com a tabela à frente, e o script muda a ficha da cópia")
    assert heroes() == file and life(p) == "127", "o jogo mudou as fichas do editor"
    click("botão jogar ")
    p.expect(lambda: p.last("jogando ") == "jogando não", "o botão Parar funciona com a tabela na frente da vista")
    assert heroes() == file and life(p) == "127" and p.last("digita ") == "digita -" and steps(p) == (0, 0), "parar não devolveu as fichas, ou o clique em Parar chegou à tabela"
    t.tap("F5"), p.expect(lambda: p.last("jogando ") == "jogando sim", "joga outra vez")
    t.tap("F5"), p.expect(lambda: p.last("jogando ") == "jogando não", "e F5 para")

    # Com a tabela na frente da vista, o motivo de o jogo não começar espera a pessoa chegar à vista para ler.
    tab = lambda panel: tuple(int(v) for v in p.last(f"painel {panel} ").split()[7:9])
    click("celula 0 vida "), t.tap("9"), t.tap("9"), t.tap("F5")
    p.expect(lambda: p.last("parou ").startswith("parou O jogo não começou. "), "com a célula que não serve, F5 não joga")
    hand.to(*tab("vista")), t.button(1)
    p.expect(lambda: p.last("painel vista ").endswith(" frente") and p.last("teclado ") == "teclado vista", "um clique na aba traz a vista")
    assert p.last("parou ").startswith("parou O jogo não começou. "), "o clique que trouxe a vista apagou o motivo antes de dar para ler"
    place = [int(v) for v in p.last("painel vista ").split()[2:6]]
    hand.to(place[0] + place[2] / 2, place[1] + place[3] * .8), t.button(1)
    p.expect(lambda: p.last("parou ") == "parou -", "e o clique seguinte o apaga")
    t.tap("F10")
    p.ends_well()
