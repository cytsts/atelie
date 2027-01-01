# SPDX-License-Identifier: MIT
"""Barro e Brasa, de demos/barro-e-brasa, do menu ao fim, pelo percurso gravado.
Uso: barro.py <atelie_walk_test> <letra.ttf> [--refazer]          o percurso termina igual duas vezes, e também com os efeitos e os sons desligados
     barro.py <jogador> <atelie_compare> <PASTA DAS FOTOS>        com placa: as fotos, e o mesmo fim no pacote exportado, aberto de outra pasta
--refazer põe quem joga (testes/apoio/player.lua) numa cópia do jogo, anota as teclas e grava percurso.txt: é o que se faz depois de mudar o jogo de propósito."""
import contextlib
import io
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
import tomllib
from pathlib import Path

HERE = Path(__file__).resolve().parent
GAME = HERE.parents[1] / "demos" / "barro-e-brasa"
ROUTE = GAME / "percurso.txt"
KEYS = {"direita": "K_D", "esquerda": "K_A", "baixo": "K_S", "pular": "K_SPACE", "agir": "K_E"}
OK, DOWN, UP, LEFT, RIGHT, BACK, LEAVE = "K_ENTER", "K_DOWNARROW", "K_UPARROW", "K_LEFTARROW", "K_RIGHTARROW", "K_BACKSPACE", "K_ESCAPE"
START = [None] * 10 + [OK]                                     # no menu, sem partida guardada: jogo novo
# As teclas de cada tela. As que abrem sozinhas esperam o jogo parar; as outras, quem joga é que abre.
SCREENS = {
    "achado": [OK],
    "pausa": [BACK, None, RIGHT, OK, None, DOWN, DOWN, LEAVE, None, LEFT, OK],         # o mapa, as opções e de volta
    "menu": [BACK, None, RIGHT, RIGHT, OK, *[None] * 20, OK],                         # sai para o menu e continua a partida guardada
    "fim": [None, DOWN, OK, *[None] * 20, DOWN, DOWN, DOWN, OK],                                  # vai para o menu e sai
}
# Tudo o que se liga e desliga, desligado.
QUIET = """[opcoes]
formato = 1
efeitos.reduzido = true
som.geral = 0
som.efeitos = 0
som.musica = 0
""" + "".join(f"efeitos.{name} = false\n" for name in ("deslizar", "rodar", "crescer", "escurecer", "tremer", "poeira"))
ALONE = ("achado", "fim")


def run(program, game, font, route, home, extra=()):
    env = os.environ | {"XDG_DATA_HOME": str(home), "LC_ALL": "pt_BR.UTF-8"}
    done = subprocess.run([program, game, font, route, *extra], env=env, capture_output=True, text=True, timeout=300)
    assert "DEFEITO" not in done.stdout and done.returncode == 0, "\n".join(line for line in done.stdout.splitlines() if "TECLAS" not in line)[-int(os.environ.get("FIM", "1500")):] + done.stderr[-500:]
    return done.stdout, done.stderr


def kept(home):
    """O que ficou na pasta da pessoa."""
    return {path.name: path.read_bytes() for path in sorted((Path(home) / "atelie" / "Barro-e-Brasa").iterdir())}


def table(home):
    """O estado do jogo na partida guardada."""
    return json.loads(tomllib.loads(kept(home)["espaco-1.partida.toml"].decode())["dados"]["jogo"]["tabela"])


def write(path, frames):
    lines = ["atelie-momentos 1"]
    for i, keys in enumerate(frames):
        lines.append("0.016666668" + (" tela 1280 720 3.7795277" if i == 0 else "") + "".join(f" tecla {key}" for key in sorted(keys)))
    path.write_text("\n".join(lines) + "\n")


def record(program, font, place, longest=60 * 60 * 12):
    """Joga com quem joga no lugar dos controles, e devolve as teclas de cada quadro. Cada tela que aparece pede mais uma volta, com as teclas dela."""
    game = place / "gravar"
    shutil.copytree(GAME, game)
    shutil.copyfile(GAME / "testes/apoio/player.lua", game / "scripts/controls.lua")
    typed, at, handled = {}, 0, 0

    def add(names, when):
        for name in names:
            if name:
                typed[when] = {name}
            when += 3
        return when
    at = add(START, 1)
    for lap in range(40):
        home = place / f"volta-{lap}"
        write(place / "teclas.txt", [typed.get(i, set()) for i in range(at + longest)])
        out, _ = run(program, game, font, place / "teclas.txt", home)
        # "quadro TECLAS a b" e "quadro TELA nome": o número é o do quadro em que o jogo disse
        pressed = {int(n): names.split() for n, names in re.findall(r"^(\d+) .*?TECLAS ?(.*)$", out, re.M)}
        screens = re.findall(r"^(\d+) .*?TELA (\w+)$", out, re.M)
        if len(screens) == handled:
            assert "fechou o jogo" in out, "parou no meio: " + "\n".join(line for line in out.splitlines() if "TECLAS" not in line)[-int(os.environ.get("FIM", "600")):]
            total = int(re.search(r"^fim: (\d+) de", out, re.M)[1])
            return [typed.get(i, set()) | {KEYS[k] for k in pressed.get(i, [])} for i in range(total)]
        when, name = screens[handled]
        when = int(when) + 3 if name not in ALONE else max(n for n in pressed if n < (int(screens[handled + 1][0]) if handled + 1 < len(screens) else 10**9)) + 25
        at, handled = add(SCREENS[name], when), handled + 1
        print(f"  {name}, no quadro {when}", flush=True)
    raise AssertionError("telas demais")


def numbers(program, font):
    with tempfile.TemporaryDirectory() as place:
        place = Path(place)
        if "--refazer" in sys.argv:
            write(ROUTE, record(program, font, place))
        laps = []
        for name in ("primeira", "segunda"):
            out, slow = run(program, GAME, font, ROUTE, place / name)
            laps.append((out, kept(place / name)))
        assert laps[0] == laps[1], f"duas rodadas do mesmo percurso acabaram diferentes:\n{laps[0][0][-400:]}\n{laps[1][0][-400:]}"
        saved = table(place / "primeira")
        assert "fechou o jogo, em cenas/menu.cena.toml" in laps[0][0], laps[0][0][-400:]
        assert saved["boss"] and set(saved["skills"]) == {"duplo", "garra", "peso"} and {"a", "b"} <= set(saved["doors"]) and len(saved["seen"]) >= 14, saved
        # Quem desliga os efeitos e os sons chega ao mesmo fim.
        quiet = place / "quieta"
        (quiet / "atelie/Barro-e-Brasa").mkdir(parents=True)
        (quiet / "atelie/Barro-e-Brasa/opcoes.toml").write_text(QUIET)
        out, _ = run(program, GAME, font, ROUTE, quiet)
        assert b"efeitos.tremer = false" in kept(quiet)["opcoes.toml"] and "opções" not in out, f"as opções desligadas não valeram: {out[:400]}"
        assert table(quiet) == saved, f"sem efeitos e sem som, a partida acabou de outro jeito: {table(quiet)}, e não {saved}"
        print(f"{slow.strip()}; {saved['time']:.0f} s de jogo, {len(saved['seen'])} salas, {saved['falls']} quedas")
        print("tudo certo")


if __name__ == "__main__" and len([a for a in sys.argv if a != "--refazer"]) == 3:
    numbers(sys.argv[1], sys.argv[2])
