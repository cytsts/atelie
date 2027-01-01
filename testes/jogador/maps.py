# SPDX-License-Identifier: MIT
"""O jogo dos três mapas, de exemplos/mapas: o percurso gravado passa pelo campo, pela casa e pela gruta de 256 por 256, e termina igual.
Uso: maps.py <atelie_game_maps_test> <mapa> [--refazer]   ou   maps.py <jogador> <atelie_compare> <PASTA DAS FOTOS>
--refazer joga a história do teste e a grava em exemplos/mapas/percurso.txt: é o que se faz depois de mudar o jogo de propósito."""
import re
import subprocess
import sys
import tempfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
GAME = HERE.parents[1] / "exemplos" / "mapas"
ROUTE = GAME / "percurso.txt"
STOPS = {"campo": 60, "escuro": 120, "casa": 200, "gruta": 700}  # em que quadro do percurso sai cada foto; ao refazê-lo, acerte aqui
again = "--refazer" in sys.argv
args = [a for a in sys.argv[1:] if a != "--refazer"]

with tempfile.TemporaryDirectory() as place:
    place = Path(place)
    game = place / "jogo"
    subprocess.run([sys.executable, "-B", GAME / "criar.py", game], check=True, timeout=60, stdout=subprocess.DEVNULL)
    assert subprocess.run([sys.executable, "-B", GAME / "criar.py", game], timeout=60, capture_output=True).returncode, "criar.py trocou uma pasta que já existia"
    if len(args) == 2:
        tree = subprocess.run([args[1], "--arvore", game], capture_output=True, text=True, timeout=60)
        assert tree.returncode == 0 and tree.stdout.count(", leva a ") == 4, f"as passagens dos três mapas: {tree.stdout}{tree.stderr}"
        for one in sorted((game / "mapas").iterdir()):
            before = one.read_bytes()
            subprocess.run([args[1], "--arrumar", one], check=True, timeout=60, stdout=subprocess.DEVNULL)
            assert one.read_bytes() == before, f"{one.name} não está escrito como o Ateliê o grava"
        if again and subprocess.run([args[0], "--refazer", game, ROUTE, place / "fora"], timeout=100).returncode:
            sys.exit(1)
        sys.exit(subprocess.run([args[0], "--percurso", game, ROUTE, place / "fora"], timeout=100).returncode)

    sys.path.insert(0, str(HERE.parent / "motor"))
    from virtual_screen import Screen  # noqa: E402

    player, compare, photos = args[0], args[1], Path(args[2])
    photos.mkdir(parents=True, exist_ok=True)
    lines = ROUTE.read_text(encoding="utf-8").splitlines(keepends=True)
    head, moments = lines[0], lines[1:]
    with Screen() as screen:
        def play(name, stops):
            """O percurso inteiro, com uma foto em cada parada. Devolve o que o jogo disse."""
            orders, start = [], 0
            for i, (photo, end) in enumerate([*stops, ("fim", len(moments))]):
                part = moments[start:end]
                if start:                                   # cada pedaço diz a tela outra vez
                    seconds, *rest = part[0].split(" ", 1)
                    part[0] = " ".join([seconds.strip(), *moments[0].split()[1:5], *rest]).strip() + "\n"
                (place / f"{i}.txt").write_text("".join([head, *part]), encoding="utf-8")
                orders += ["--repetir", place / f"{i}.txt", "--foto", photos / f"{name}{photo}.png"]
                start = end
            done = subprocess.run([player, game, "--sem-janela", "--tela", "1280x720", "--semente", "7", *orders],
                                  env=screen.environment | {"XDG_DATA_HOME": str(place / f"pessoa{name}"), "LC_ALL": "pt_BR.UTF-8"}, capture_output=True, text=True, timeout=200)
            assert done.returncode == 0, f"saiu com {done.returncode}: {done.stdout[-900:]}{done.stderr[-900:]}"
            return done.stdout.splitlines()

        def changed(one, two):
            done = subprocess.run([compare, photos / f"{one}.png", photos / f"{two}.png"], capture_output=True, text=True)
            assert done.returncode in (0, 1), done.stderr
            found = re.search(r"([\d.]+)%", done.stdout)
            return float(found[1]) if found else 0

        whole = play("", STOPS.items())
        assert whole[0] == "chegou em mapas/campo.mapa.toml" and whole[-1] == whole[0] and "achou o cristal" in whole, whole
        assert play("de-novo-", ()) == whole and changed("fim", "de-novo-fim") == 0, "duas voltas acabaram diferentes"
        for one, two in (("campo", "escuro"), ("campo", "casa"), ("campo", "gruta"), ("casa", "gruta")):
            assert changed(one, two) > 5, f"{one} e {two} saíram iguais"
print("tudo certo")
