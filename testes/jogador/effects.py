# SPDX-License-Identifier: MIT
"""O jogo de exemplos/efeitos, criado do zero, com os scripts como o guia os mostra: jogado por contas ou, com o jogador, fotografado.
Uso: effects.py <atelie_game_effects_test>   ou   effects.py <jogador> <atelie_compare> [PASTA DAS FOTOS]"""
import re
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
MAKE = ROOT / "exemplos" / "efeitos" / "criar.py"

with tempfile.TemporaryDirectory() as folder:
    folder = Path(folder)
    game = folder / "carta"
    subprocess.run([sys.executable, "-B", MAKE, game], check=True, timeout=60, stdout=subprocess.DEVNULL)
    assert subprocess.run([sys.executable, "-B", MAKE, game], timeout=60, capture_output=True).returncode, "criar.py trocou uma pasta que já existia"
    if len(sys.argv) == 2:
        guide = (ROOT / "docs" / "movimentos-e-efeitos.md").read_text(encoding="utf-8")
        shown = {name: text for text, name in re.findall(r"```lua\n(-- (scripts/\w+\.lua)\n.*?)```", guide, re.S)}
        files = {f"scripts/{path.name}": path.read_text(encoding="utf-8").split("\n", 1)[1] for path in (game / "scripts").iterdir()}
        assert shown == files, f"o guia não mostra os scripts do exemplo como estão: {[name for name in shown.keys() | files.keys() if shown.get(name) != files.get(name)]}"
        sys.exit(subprocess.run([sys.argv[1], "--exemplo", game], timeout=100).returncode)

    sys.path.insert(0, str(HERE.parent / "motor"))
    from virtual_screen import Screen  # noqa: E402

    player, compare = sys.argv[1], sys.argv[2]
    with Screen() as screen:
        environment = screen.environment | {"XDG_DATA_HOME": str(folder / "dados")}

        def run(*options):
            done = subprocess.run([player, game, "--tela", "640x360", *options], env=environment, capture_output=True, text=True, timeout=100)
            assert done.returncode == 0, f"saiu com {done.returncode}: {done.stdout[-600:]}{done.stderr[-600:]}"

        def compared(*names):
            done = subprocess.run([compare, *(folder / f"{name}.png" for name in names)], capture_output=True, text=True)
            assert done.returncode in (0, 1), done.stderr
            return done.stdout

        def changed(*names):
            found = re.search(r"([\d.]+)%", compared(*names))
            return float(found[1]) if found else 0

        def range_of(name):
            return tuple(map(int, re.search(r"do escuro (\d+) ao claro (\d+)", compared(name)).groups()))

        def press(action, steps):
            return "--segura", action, "--passos", str(steps), "--solta", action

        # Cada foto, e o que se faz antes dela. A virada leva 24 passos; a tela tapa em 24, e a cena troca no seguinte.
        story = {"clara": ("--passos", "40"), "de-lado": press("agir", 11), "virada": ("--passos", "40"), "poeira": press("direita", 10), "sem-moeda": ("--passos", "60"),
                 "escurece": press("voltar", 14), "preta": ("--passos", "11"), "abrindo": ("--passos", "14"), "quintal": ("--passos", "40")}
        orders = [[*how, "--foto", folder / f"{name}.png"] for name, how in story.items()]
        run("--sem-janela", *sum(orders, []))
        run("--sem-janela", *sum(([*how, "--foto", folder / f"{name}-de-novo.png"] for name, how in story.items()), []))
        for name in story:
            assert changed(name, f"{name}-de-novo") == 0, f"{name}: duas voltas deram fotos diferentes"
        if len(sys.argv) > 3:
            Path(sys.argv[3]).mkdir(parents=True, exist_ok=True)
            for name in story:
                shutil.copy(folder / f"{name}.png", sys.argv[3])
        for one, two, least in (("clara", "de-lado", 1), ("de-lado", "virada", 1), ("virada", "poeira", .05), ("poeira", "sem-moeda", .05), ("sem-moeda", "escurece", 50), ("abrindo", "quintal", 50)):
            assert changed(one, two) >= least, f"de {one} para {two} quase nada mudou: {changed(one, two)}%"
        assert range_of("preta") == (0, 0), f"na troca de cena, a tela não ficou toda preta: {range_of('preta')}"
        light = [range_of(name)[1] for name in ("sem-moeda", "escurece", "preta", "abrindo", "quintal")]
        assert light[0] > light[1] > light[2] < light[3] < light[4], f"a tela não escurece e clareia aos poucos: {light}"
        run("--ensaio", folder / "na-janela.png", *story["clara"], *story["de-lado"], *story["virada"], *story["poeira"])
        assert changed("poeira", "na-janela") == 0, "a janela não mostra o mesmo jogo da foto"
