# SPDX-License-Identifier: MIT
"""As telas do jogo como quem usa: o mouse e o teclado acionam botão, lista, aba e controle deslizante na janela; e o exemplo sai igual em duas voltas e nela,
em três tamanhos. Uso: window.py <atelie_screens> <telas> <atelie_compare> <pasta>"""
import re, subprocess, sys
from pathlib import Path

for beside in ("motor", "editor"):
    sys.path.insert(0, str(Path(__file__).resolve().parent.parent / beside))
from hand import Hand
from virtual_screen import Program, Screen

program, example, compare, folder = sys.argv[1], sys.argv[2], sys.argv[3], Path(sys.argv[4])
folder.mkdir(parents=True, exist_ok=True)


def shoot(name, *options, how="--sem-janela", environment=None):
    photo = folder / f"telas-{name}.png"
    photo.unlink(missing_ok=True)
    done = subprocess.run([example, how, photo, *options], timeout=100, env=environment, capture_output=True, text=True)
    assert done.returncode == 0 and photo.is_file(), f"{name}: {done.stdout[-600:]}{done.stderr[-600:]}"


def changed(*names):
    done = subprocess.run([compare, *(folder / f"telas-{name}.png" for name in names)], capture_output=True, text=True)
    assert done.returncode in (0, 1), done.stderr
    found = re.search(r"([\d.]+)%", done.stdout)
    return float(found[1]) if found else 0


with Screen() as t:
    p = Program(program, t)
    p.expect(lambda: p.last("lugares"), "a tela abriu", 30)
    hand = Hand(t, p)

    def spot(name):
        words = p.last("lugares").split()
        return int(words[words.index(name) + 1]), int(words[words.index(name) + 2])

    said = lambda: [line.removeprefix("acionou ") for line in p.said() if line.startswith("acionou")]
    hand.to(*spot("ir")), t.button(1)
    p.expect(lambda: said() == ["ir true"], "o mouse aciona o botão")
    x, y = spot("fases")
    hand.to(x, y), t.button(1)
    p.expect(lambda: said()[1:] == ["fases 2"], "e escolhe a linha do meio da lista")
    t.hold(1, True)
    for _ in range(8):
        t.move_by(0, -8)
    t.hold(1, False), hand.to(x, y), t.button(1)
    p.expect(lambda: len(said()) == 3 and int(said()[2].split()[1]) > 2, "arrastar a lista a rola: no mesmo lugar há outra linha")
    t.tap("e")
    p.expect(lambda: said()[3:] == ['partes "dois"'] and "volume" in p.last("lugares"), "o E troca de aba")
    t.tap("Down"), t.tap("Right"), t.tap("Return")
    p.expect(lambda: said()[4:] == ["volume 51"], "as setas levam o foco e mudam o número")
    t.tap("Down"), t.tap("Return")
    p.expect(lambda: said()[5:] == ["mudo true"], "e o Enter liga a caixa")
    x, y = spot("volume")
    hand.to(x, y), t.hold(1, True)
    for _ in range(5):
        t.move_by(60, 0)
    t.hold(1, False)
    p.expect(lambda: said()[-1] == "volume 100", "arrastar o controle deslizante o leva ao fim")
    t.tap("F10"), p.ends_well()

    for name, options in {"deitada": ("opcoes", "som", "--tela", "1280x720"), "quadrada": ("inicio", "--tela", "640x480"), "em-pe": ("opcoes", "imagem", "--tela", "450x780", "--recorte", "0,60,0,30")}.items():
        shoot(name, *options), shoot(name + "-de-novo", *options)
        assert changed(name, name + "-de-novo") == 0, f"{name}: duas voltas deram fotos diferentes"
        shoot(name + "-na-janela", *options, how="--ensaio", environment=t.environment)
        assert changed(name, name + "-na-janela") == 0, f"{name}: a janela não mostra o mesmo que a foto"
    shoot("outra-aba", "opcoes", "ajuda", "--tela", "1280x720")
    assert changed("deitada", "outra-aba") > 3, "trocar de aba não muda a foto"
print("as telas atendem a mouse e teclado, e o exemplo sai igual em duas voltas e na janela, em três tamanhos")
