# SPDX-License-Identifier: MIT
"""As duas cenas de exemplos/fisica, criadas do zero: jogadas por contas ou, com o jogador, fotografadas.
Uso: physics.py <atelie_game_physics_test>   ou   physics.py <jogador> <atelie_compare>"""
import re
import subprocess
import sys
import tempfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
MAKE = HERE.parents[1] / "exemplos" / "fisica" / "criar.py"

with tempfile.TemporaryDirectory() as folder:
    folder = Path(folder)
    subprocess.run([sys.executable, "-B", MAKE, folder], check=True, timeout=60, stdout=subprocess.DEVNULL)
    again = subprocess.run([sys.executable, "-B", MAKE, folder], timeout=60, capture_output=True)
    assert again.returncode, "criar.py trocou uma pasta que já existia"
    if len(sys.argv) == 2:
        sys.exit(subprocess.run([sys.argv[1], "--exemplos", folder], timeout=100).returncode)

    sys.path.insert(0, str(HERE.parent / "motor"))
    from virtual_screen import Screen  # noqa: E402

    player, compare = sys.argv[1], sys.argv[2]
    with Screen() as screen:
        screen.environment |= {"XDG_DATA_HOME": str(folder / "pessoa"), "LC_ALL": "pt_BR.UTF-8"}  # as opções de quem usa esta máquina não entram no teste

        def run(game, *options):
            done = subprocess.run([player, folder / game, "--sem-janela", "--tela", "640x360", *options], env=screen.environment, capture_output=True, text=True, timeout=100)
            assert done.returncode == 0, f"{game}: saiu com {done.returncode}: {done.stdout[-600:]}{done.stderr[-600:]}"

        def changed(one, two):
            done = subprocess.run([compare, folder / f"{one}.png", folder / f"{two}.png"], capture_output=True, text=True)
            assert done.returncode in (0, 1), done.stderr
            found = re.search(r"([\d.]+)%", done.stdout)
            return float(found[1]) if found else 0

        play = {"plataforma": ("--segura", "direita", "--passos", "150"), "minigolfe": ("--segura", "pular", "--passos", "90")}
        for game, orders in play.items():
            run(game, "--foto", folder / f"{game}.png", *orders, "--foto", folder / f"{game}-depois.png")
            run(game, *orders, "--foto", folder / f"{game}-de-novo.png")
            assert changed(f"{game}-depois", f"{game}-de-novo") == 0, f"{game}: duas voltas deram fotos diferentes"
            assert changed(game, f"{game}-depois") > .1, f"{game}: jogar não mudou a foto"
