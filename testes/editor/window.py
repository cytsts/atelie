# SPDX-License-Identifier: MIT
"""A janela do editor, como quem usa: com o mouse, puxa uma divisória e arrasta um painel para outro lugar; fecha, reabre e confere que tudo voltou
igual, também na foto. Arquivo estragado dá a arrumação padrão. Uso: window.py <atelie_editor_window> <atelie> <atelie_compare> <pasta>"""
import os, re, shutil, subprocess, sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "motor"))
from virtual_screen import Program, Screen

program, editor, compare = sys.argv[1:4]
folder = Path(sys.argv[4]).resolve() / "editor-janela"       # inteira: o programa entra na pasta dele, e pasta de ajustes pela metade não vale
shutil.rmtree(folder, ignore_errors=True)
folder.mkdir(parents=True)
kept, size = folder / "arrumacao", ("--tela", "960x540")
os.environ["XDG_CONFIG_HOME"] = str(folder / "ajustes")      # nada deste teste chega à pasta de ajustes de quem o roda


def shoot(name, *options, exe=program, script=None):
    """A foto sem janela, com a arrumação que estiver na pasta; com um roteiro, depois de repeti-lo."""
    done = subprocess.run([exe, "--sem-janela", *size, *options, folder / f"{name}.png", *([script] if script else [])], capture_output=True, text=True, timeout=60)
    assert done.returncode == 0 and (folder / f"{name}.png").is_file(), f"{name}: {done.stdout[-600:]}{done.stderr[-600:]}"


def changed(a, b):
    done = subprocess.run([compare, folder / f"{a}.png", folder / f"{b}.png"], capture_output=True, text=True)
    assert done.returncode in (0, 1), done.stderr
    found = re.search(r"([\d.]+)%", done.stdout)
    return float(found[1]) if found else 0


def places(p):
    """De cada painel, a última coisa que o programa disse: x, y, largura e altura do lugar, o meio da aba e se está à frente."""
    found = {}
    for line in p.said():
        if line.startswith("painel "):
            name, x, y, w, h, _, tab_x, tab_y, front = line.split()[1:]
            found[name] = (int(x), int(y), int(w), int(h), int(tab_x), int(tab_y), front == "frente")
    return found


def written(name, start, end, release):
    """Um arrasto escrito à mão, no formato que --gravar guarda: um dedo que vai de um ponto ao outro, e solta ou não."""
    steps = [(start[0] + (end[0] - start[0]) * i / 6, start[1] + (end[1] - start[1]) * i / 6) for i in range(7)]
    lines = ["atelie-momentos 1"] + [f"0.016{' tela 960 540 4' if not i else ''} dedo 0 {x:.0f} {y:.0f}" for i, (x, y) in enumerate(steps)] + ["0.016"] * release
    (folder / f"{name}.txt").write_text("\n".join(lines) + "\n")
    return folder / f"{name}.txt"


class Hand:
    """O mouse, em pontos da janela."""
    def __init__(self, screen, p):
        self.t, self.p = screen, p
        screen.connect(), screen.promise_borders(), screen.focus(), screen.move_to(100, 300)
        p.expect(lambda: p.last("mouse") not in ("", "mouse 0 0"), "o mouse está na janela")
        before = p.last("mouse")
        screen.move_to(120, 320)
        p.expect(lambda: p.last("mouse") != before, "e anda")
        x, y = (int(v) for v in p.last("mouse").split()[1:])
        self.left, self.top = 120 - x, 320 - y            # onde a janela ficou na tela

    def to(self, x, y):
        self.t.move_to(self.left + round(x), self.top + round(y))

    def carry(self, start, end, steps=8):
        """Aperta num ponto e vai até o outro, sem soltar."""
        self.to(*start), self.t.hold(1, True)
        for i in range(1, steps + 1):
            self.to(start[0] + (end[0] - start[0]) * i / steps, start[1] + (end[1] - start[1]) * i / steps)

    def drop(self):
        self.t.hold(1, False)


shoot("padrao", "--arrumacao", kept)
assert not kept.exists(), "só de abrir, sem mexer em nada, o editor gravou alguma coisa"
shoot("padrao-do-editor", "--arrumacao", kept, exe=editor)
assert changed("padrao", "padrao-do-editor") == 0, "o programa do editor não mostra o mesmo que o do teste"

with Screen() as t:
    p = Program(program, t, *size, "--arrumacao", kept, "--foto", folder / "mexida.png")
    p.expect(lambda: "PRONTO" in p.said(), "o editor abriu", 20)
    hand, usual = Hand(t, p), places(p)
    assert set(usual) == {"pecas", "vista", "propriedades", "arquivos", "conversa", "fichas"} and usual["arquivos"][:4] == usual["conversa"][:4] and usual["vista"][:4] == usual["fichas"][:4], usual
    assert usual["arquivos"][6] and not usual["conversa"][6] and usual["vista"][6] and not usual["fichas"][6], "das duas abas, a primeira começa à frente"

    hand.to(*usual["conversa"][4:6]), t.button(1)
    p.expect(lambda: places(p)["conversa"][6] and not places(p)["arquivos"][6], "um clique na aba a traz para a frente")

    x, y = (int(v) for v in p.last("divisória 0").split()[2:4])
    hand.carry((x, y), (x + 100, y)), hand.drop()
    p.expect(lambda: 95 <= places(p)["pecas"][2] - usual["pecas"][2] <= 105 and 95 <= places(p)["vista"][0] - usual["vista"][0] <= 105, "a divisória puxada cem pontos alarga um lado e empurra o outro")
    hand.carry((x + 100, y), (2, y)), hand.drop()
    p.expect(lambda: places(p)["pecas"][2] == 80, "e para no tamanho mínimo, por mais que o mouse vá")
    assert (kept / "paineis.txt").read_text().startswith("atelie-paineis 1\n"), "mexer na divisória não guardou a arrumação"

    view = places(p)["vista"]
    hand.carry(places(p)["conversa"][4:6], (view[0] + view[2] * .9, view[1] + view[3] * .5))
    p.expect(lambda: p.last("leva") == "leva conversa" and p.last("cai") == "cai direita vista", "arrastando a aba, o editor mostra onde o painel vai cair")
    hand.drop()
    p.expect(lambda: p.last("leva") == "leva -" and places(p)["conversa"][0] > view[0] + view[2] / 2 - 5 and places(p)["conversa"][1] == view[1] and places(p)["conversa"][3] == view[3], "solto, o painel fica à direita da vista, com a altura dela")
    assert places(p)["arquivos"][:4] != places(p)["conversa"][:4] and places(p)["vista"][2] < view[2] / 2 + 5, "a vista não deu a metade dela, ou a aba não saiu de onde estava"

    before, view = places(p), places(p)["vista"]
    hand.carry(before["pecas"][4:6], (view[0] + view[2] * .5, view[1] + view[3] * .5))
    p.expect(lambda: p.last("leva") == "leva pecas" and p.last("cai") == "cai meio vista", "outro painel vai para o meio da vista")
    t.tap("Escape")
    p.expect(lambda: p.last("leva") == "leva -", "Esc larga o painel")
    hand.to(view[0] + view[2] * .4, view[1] + view[3] * .4), hand.drop()
    assert places(p) == before and p.last("leva") == "leva -", "depois do Esc, soltar ainda mudou a arrumação"

    moved, saved = places(p), (kept / "paineis.txt").read_text()
    t.tap("F10")
    p.ends_well()
    assert (kept / "paineis.txt").read_text() == saved and not (kept / "paineis.txt.novo").exists(), "fechar mudou o arquivo da arrumação"

    p = Program(program, t, *size, "--arrumacao", kept, "--foto", folder / "reaberta.png")
    p.expect(lambda: "PRONTO" in p.said(), "o editor abriu de novo", 20)
    assert places(p) == moved, f"ao reabrir, os painéis não voltaram para o lugar:\n{moved}\n{places(p)}"
    print("certo: ao reabrir, cada painel está onde foi deixado")
    t.focus(), t.tap("F10")
    p.ends_well()
    assert not (folder / "ajustes").exists(), "com a pasta dita, o editor também escreveu na de ajustes"

    p = Program(program, t, *size)                         # sem dizer a pasta, vale a de ajustes de quem usa
    p.expect(lambda: "PRONTO" in p.said(), "o editor abriu sem pasta dita", 20)
    assert places(p) == usual, "sem pasta dita, e sem nada guardado nela, o editor não abriu com a arrumação padrão"
    t.focus(), hand.carry((x, y), (x + 60, y)), hand.drop()
    p.expect(lambda: (folder / "ajustes" / "atelie" / "paineis.txt").is_file(), "e guarda a arrumação na pasta de ajustes")
    t.tap("F10")
    p.ends_well()

assert changed("mexida", "reaberta") == 0, "a janela reaberta não mostra o mesmo que a de antes de fechar"
shoot("guardada", "--arrumacao", kept)
assert changed("guardada", "reaberta") == 0, "a foto sem janela não mostra a arrumação guardada"
assert changed("padrao", "reaberta") > 1, "a foto da arrumação mexida é quase a da padrão"
shoot("sem-pasta")
assert changed("padrao", "sem-pasta") == 0, "sem janela e sem pasta dita, o editor leu a arrumação da pasta de ajustes"
for name, text in {"estragada": "lado lado lado\n\x00\xff", "de-outra-versao": saved.replace("atelie-paineis 1", "atelie-paineis 2")}.items():
    (kept / "paineis.txt").write_text(text, encoding="latin-1")
    shoot(name, "--arrumacao", kept)
    assert changed("padrao", name) == 0, f"com a arrumação {name}, o editor não abriu com a padrão"

# O mesmo arrasto, de um roteiro escrito e sem janela: parado no meio, a foto mostra onde o painel vai cair; solto, ele fica lá e a arrumação é guardada.
other, view = folder / "outra", usual["vista"]
start, end = usual["conversa"][4:6], (view[0] + view[2] * .9, view[1] + view[3] * .5)
shoot("arrastando", "--arrumacao", other, script=written("arrastando", start, end, False))
assert not other.exists(), "antes de soltar, a arrumação já foi guardada"
shoot("solta", "--arrumacao", other, script=written("solta", start, end, True))
shoot("solta-de-novo", "--arrumacao", other)
assert changed("padrao", "arrastando") > 15 and changed("arrastando", "solta") > 15, "a foto não mostra onde o painel arrastado vai cair"
assert changed("solta", "solta-de-novo") == 0 and changed("padrao", "solta") > .3, "o painel solto pelo roteiro não ficou no lugar, ou não voltou ao reabrir"
print("as fotos conferem: reaberta igual à de antes, arquivo estragado ou de outra versão dá a arrumação padrão, e o arrasto aparece")
