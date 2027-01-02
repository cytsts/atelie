# SPDX-License-Identifier: MIT
"""Joga na coleção o percurso de cada demo, entrando pela estante, e confere que termina na mesma partida e na mesma tela da demo sozinha.
Depois exporta a coleção e, no pacote, vai da estante a um jogo e volta, nos dois idiomas.

    python3 demos/colecao-de-mesa/testes/percursos.py PASTA_DO_BUILD FOTOS [JOGO ...]
"""
import contextlib
import io
import json
import re
import shutil
import subprocess
import sys
import tempfile
import tomllib
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

HERE = Path(__file__).resolve().parent
DEMOS = HERE.parent.parent
sys.path[:0] = [str(HERE.parent), str(DEMOS.parent / "ferramentas"), str(DEMOS.parent / "testes/motor"), str(DEMOS.parent / "testes/exportar")]
import exportar
from demo import Runner
from montar import GAMES, QUIT, build
from outside import unpack
from virtual_screen import Screen

ENTER = {"velha": "toca 290 310", "damas": "toca 524 310", "xadrez": "toca 757 310", "domino": "toca 990 310"}
SHELF = f"""espera 30
foto estante-nova
{ENTER["damas"]}
espera 30
aperta pular
espera 5
aperta pular
espera 60
toca 520 480
toca 600 400
espera 150
aperta pausa baixo baixo baixo pular
espera 30
aperta baixo baixo baixo pular
espera 30
foto estante-volta
reabrir
espera 30
foto estante-reaberta
"""                                                          # damas, um lance, menu e Voltar à estante


class Any(Runner):
    """Os percursos da demo, sem perguntar pela partida: na coleção ela fica noutro espaço."""

    def run(self, command, name, language="pt_BR"):
        folder = self.place / name
        folder.mkdir()
        said = ""
        for life in range(len(self.lives)):
            environment = self.environment | {"XDG_DATA_HOME": str(folder / "pessoa"), "LC_ALL": f"{language}.UTF-8", "LANGUAGE": language}
            done = subprocess.run([*command, *self.arguments(life, folder, None, self.photos)], env=environment, capture_output=True, text=True, timeout=600)
            said += done.stdout + done.stderr
            if done.returncode:
                raise SystemExit(f"{name}: saiu com {done.returncode}: {said[-1500:]}")
        return said, folder


def kept(folder):
    """O que cada espaço guardou, sem o número do espaço e sem a hora."""
    found = []
    for path in sorted((folder / "pessoa").rglob("*.partida.toml")):
        data = tomllib.loads(path.read_text("utf-8")).get("dados")
        found.append(json.dumps(data, sort_keys=True))
    return found


def shelf(package, compare, environment, place, photos):
    """Voltar chega à mesma estante de quem abre o jogo de novo, e nela a partida no meio aparece."""
    route = place / "estante.txt"
    route.write_text(SHELF, "utf-8")
    wrong, fresh = [], []
    for language in ("pt_BR", "en_US"):
        seen = photos / f"estante-{language}"
        seen.mkdir(exist_ok=True)
        said, folder = Any(route, environment, place, seen).run([str(package / "jogar")], f"estante-{language}", language)
        new, back, again = (seen / f"estante-{one}.png" for one in ("nova", "volta", "reaberta"))
        fresh.append(new)
        if [path.name for path in folder.rglob("*.partida.toml")] != ["espaco-20.partida.toml"]:
            wrong.append(f"{language}: só damas devia ter partida guardada")
        if subprocess.run([compare, back, again], capture_output=True).returncode:
            wrong.append(f"{language}: voltar não chega à estante de quem abre de novo")
        if not subprocess.run([compare, new, back], capture_output=True).returncode:
            wrong.append(f"{language}: a estante não mostra a partida no meio")
    if not subprocess.run([compare, *fresh], capture_output=True).returncode:
        wrong.append("a estante é a mesma nos dois idiomas")
    return "estante", wrong


def main(build_at, photos, only):
    player, compare = build_at / "jogador/jogador", build_at / "motor/atelie_compare"
    photos.mkdir(parents=True, exist_ok=True)
    with Screen() as screen, tempfile.TemporaryDirectory() as place:
        place = Path(place)
        build(place / "colecao")

        def check(name):
            route = (DEMOS / GAMES[name] / "testes/percurso.txt").read_text("utf-8")
            enter = f"espera 30\n{ENTER[name]}\nespera 30\n"
            shelf = place / f"{name}.txt"
            shelf.write_text(enter + "\n".join(line + ("\n" + enter if line.split("#")[0].strip() == "reabrir" else "") for line in route.splitlines()) + "\n", "utf-8")
            demo = place / f"{name}-demo"                    # a demo sozinha, só com o texto que na coleção é outro
            shutil.copytree(DEMOS / GAMES[name], demo)
            words = demo / "idiomas/pt-BR.idioma.toml"
            words.write_text(re.sub(r"^menu\.sair = .*", f'menu.sair = "{QUIT["pt-BR"]}"', words.read_text("utf-8"), flags=re.M), "utf-8")
            alone = Any(demo / "testes/percurso.txt", dict(screen.environment), place).run([str(player), str(demo)], f"{name}-so")
            mine = photos / name
            mine.mkdir(exist_ok=True)
            joined = Any(shelf, dict(screen.environment), place, mine).run([str(player), str(place / "colecao")], f"{name}-colecao")
            wrong = []
            if kept(alone[1]) != kept(joined[1]) or not kept(alone[1]):
                wrong.append(f"a partida guardada é outra: {kept(alone[1])} e {kept(joined[1])}"[:900])
            for which, folder in (("so", alone[1]), ("colecao", joined[1])):
                (photos / f"{name}-fim-{which}.png").write_bytes((folder / "fim.png").read_bytes())
            if subprocess.run([compare, alone[1] / "fim.png", joined[1] / "fim.png"], capture_output=True).returncode:
                wrong.append("a tela do fim é outra")
            wrong += [line for line in joined[0].splitlines() if "erro" in line.lower() or "falta" in line.lower()][:5]
            return name, wrong

        with ThreadPoolExecutor(2) as pool:
            results = list(pool.map(check, only or GAMES))
        if not only:
            with contextlib.redirect_stdout(io.StringIO()) as said:
                package = unpack(exportar.export(player, place / "colecao", out=place / "pacotes"), place / "aberto")
            name, wrong = shelf(package, compare, dict(screen.environment), place, photos)
            results.append((name, wrong + [line.strip() for line in said.getvalue().splitlines() if "não tem ficha" in line or "caminho desta máquina" in line]))
    for name, wrong in results:
        print(f"{name}: " + ("certo" if not wrong else "\n  ".join(["errado", *wrong])))
    return any(wrong for _, wrong in results)


if __name__ == "__main__":
    sys.exit(main(Path(sys.argv[1]), Path(sys.argv[2]), sys.argv[3:]))
