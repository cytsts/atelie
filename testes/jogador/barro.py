# SPDX-License-Identifier: MIT
"""Barro e Brasa, de demos/barro-e-brasa, do menu ao fim, pelo percurso gravado.
Uso: barro.py <atelie_walk_test> <letra.ttf> [--refazer]          o percurso termina igual duas vezes, e também com os efeitos e os sons desligados; e o começo se joga com o dedo e com o controle; e o fim não se perde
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
MARKS = GAME / "percurso.fotos.txt"                            # "nome quadro": quando, no percurso, se tira cada foto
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
    assert "DEFEITO" not in done.stdout and done.returncode == 0, "\n".join(line for line in done.stdout.splitlines() if "TECLAS" not in line)[-1500:] + done.stderr[-500:]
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
    typed, at, handled, marks = {}, 0, 0, {"menu": 9}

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
            assert "fechou o jogo" in out, "parou no meio: " + "\n".join(line for line in out.splitlines() if "TECLAS" not in line)[-1500:]
            marks |= {name: int(n) + 6 for n, name in re.findall(r"^(\d+) .*?FOTO ([\w-]+)$", out, re.M)}
            MARKS.write_text("".join(f"{name} {n}\n" for name, n in sorted(marks.items(), key=lambda m: m[1])))
            total = int(re.search(r"^fim: (\d+) de", out, re.M)[1])
            return [typed.get(i, set()) | {KEYS[k] for k in pressed.get(i, [])} for i in range(total)]
        when, name = screens[handled]
        when = int(when) + 3 if name not in ALONE else max(n for n in pressed if n < (int(screens[handled + 1][0]) if handled + 1 < len(screens) else 10**9)) + 25
        marks.setdefault("mapa" if name == "pausa" else name, when - 2 if name in ALONE else when + 2)
        at, handled = add(SCREENS[name], when), handled + 1
        print(f"  {name}, no quadro {when}", flush=True)
    raise AssertionError("telas demais")


def other_hands(program, font, place):
    """Sem teclado: começa, anda até o forninho, que guarda a partida, abre o mapa e volta ao menu. Uma vez com o dedo, e outra com o controle."""
    def touch(x, y, frames=2):
        return [f" dedo 1 {x} {y}"] * frames + [""] * 4

    def press(*keys):
        return [line for key in keys for line in (f" tecla {key}", "", "")]
    drag = [f" dedo 1 {300 + min(i * 12, 120)} 400" for i in range(75)]
    hands = {
        "dedo": [""] * 10 + touch(640, 361) + [""] * 50 + drag + [""] * 30 + touch(500, 400) + [""] * 60 + touch(1190, 43) + [""] * 5 + touch(879, 519) + [""] * 20,
        "controle": [""] * 10 + press("GPAD_A") + [""] * 50 + [" eixo GPAD_LX 1"] * 70 + [""] * 30 + press("GPAD_A") + [""] * 60 + press("GPAD_B", "GPAD_RIGHT", "GPAD_RIGHT", "GPAD_A") + [""] * 20,
    }
    for name, lines in hands.items():
        lines[0] = " tela 1280 720 3.7795277" + lines[0]
        (place / "maos.txt").write_text("atelie-momentos 1\n" + "".join(f"0.016666668{line}\n" for line in lines))
        out, _ = run(program, GAME, font, place / "maos.txt", place / name)
        saved = table(place / name)
        assert saved["x"] > 100 and "em cenas/menu.cena.toml" in out, f"{name}: não chegou ao forninho, ou não voltou ao menu: {saved}, {out}"


def damaged(program, font, place):
    """Partida estragada, sem cópia: Jogo novo pergunta antes de gravar por cima."""
    for name, more, kept_it in (("pergunta", [""] * 30, True), ("aceita", [" tecla K_DOWNARROW", "", "", " tecla K_ENTER", *[""] * 30], False)):
        folder = place / f"estragada-{name}/atelie/Barro-e-Brasa"
        folder.mkdir(parents=True)
        (folder / "espaco-1.partida.toml").write_text("isto não é uma partida\n")
        lines = [" tela 1280 720 3.7795277", *[""] * 10, " tecla K_ENTER", "", "", *more]
        (place / "estragada.txt").write_text("atelie-momentos 1\n" + "".join(f"0.016666668{line}\n" for line in lines))
        out, _ = run(program, GAME, font, place / "estragada.txt", place / f"estragada-{name}")
        same = (folder / "espaco-1.partida.toml").read_text() == "isto não é uma partida\n"
        assert same == kept_it and ("em cenas/menu.cena.toml" in out) == kept_it, f"partida estragada, {name}: {out[-300:]}"


def ending(program, font, place):
    """O fim chega sempre: para quem corre para a saída logo depois do último golpe, e para quem fecha o jogo antes de ele aparecer e continua."""
    won = int(dict(line.split() for line in MARKS.read_text().splitlines())["vitoria"])
    frames = ROUTE.read_text().splitlines()[:won + 1]

    def play(name, home, lines):
        (place / "fim.txt").write_text("\n".join(lines) + "\n")
        out, _ = run(program, GAME, font, place / "fim.txt", place / home)
        return out, table(place / home)
    still, menu = ["0.016666668"], ["0.016666668 tecla K_DOWNARROW", "0.016666668", "0.016666668 tecla K_ENTER", *["0.016666668"] * 20]  # na tela do fim: ir para o menu
    out, saved = play("foge", "foge", [*frames, *["0.016666668 tecla K_A"] * 300, *still * 10, *menu])
    assert "em cenas/menu.cena.toml" in out and saved["boss"] and saved.get("ended"), f"quem corre para a saída não vê o fim: {saved}, {out[-200:]}"
    where = tomllib.loads(kept(place / "foge")["espaco-1.partida.toml"].decode())["partida"]["nome"]   # a sala em que se estava quando o fim apareceu
    assert where == "f5", f"a grade do chefe abriu antes do fim: quem correu já estava em {where}"
    out, saved = play("fecha", "fecha", [*frames, *still * 40])
    assert saved["boss"] and not saved.get("ended"), f"a vitória não se guardou na hora: {saved}"
    out, saved = play("volta", "fecha", ["atelie-momentos 1", "0.016666668 tela 1280 720 3.7795277", *still * 10, "0.016666668 tecla K_ENTER", *still * 330, *menu])
    assert "em cenas/menu.cena.toml" in out and saved.get("ended"), f"quem fecha o jogo antes do fim e continua não o vê: {saved}, {out[-200:]}"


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
        assert saved["boss"] and set(saved["skills"]) == {"duplo", "garra", "peso"} and set(saved["doors"]) == {"a", "b", "c"} and len(saved["seen"]) >= 15 and saved["jugs"], saved
        # Quem desliga os efeitos e os sons chega ao mesmo fim.
        quiet = place / "quieta"
        (quiet / "atelie/Barro-e-Brasa").mkdir(parents=True)
        (quiet / "atelie/Barro-e-Brasa/opcoes.toml").write_text(QUIET)
        out, _ = run(program, GAME, font, ROUTE, quiet)
        assert b"efeitos.tremer = false" in kept(quiet)["opcoes.toml"] and "opções" not in out, f"as opções desligadas não valeram: {out[:400]}"
        assert table(quiet) == saved, f"sem efeitos e sem som, a partida acabou de outro jeito: {table(quiet)}, e não {saved}"
        other_hands(program, font, place)
        ending(program, font, place)
        damaged(program, font, place)
        print(f"{slow.strip()}; {saved['time']:.0f} s de jogo, {len(saved['seen'])} salas, {saved['falls']} quedas")
        print("tudo certo")


def windows(player, compare, photos):
    sys.path[:0] = [str(HERE.parent / "motor"), str(HERE.parent / "exportar"), str(HERE.parents[1] / "ferramentas")]
    from outside import boxed, unpack
    import exportar
    from virtual_screen import Screen
    photos.mkdir(parents=True, exist_ok=True)
    look = ("--sem-janela", "--tela", "1280x720", "--semente", "7")
    with tempfile.TemporaryDirectory() as place, Screen() as screen:
        place = Path(place)
        frames = ROUTE.read_text().splitlines(keepends=True)
        for name, n in (line.split() for line in MARKS.read_text().splitlines()):
            (place / "ate-aqui.txt").write_text("".join(frames[:int(n) + 1]))
            env = screen.environment | {"XDG_DATA_HOME": str(place / name), "LC_ALL": "pt_BR.UTF-8"}
            done = subprocess.run([player, GAME, *look, "--repetir", place / "ate-aqui.txt", "--foto", photos / f"{name}.png"], env=env, capture_output=True, text=True, timeout=300)
            assert done.returncode == 0, f"{name}: saiu com {done.returncode}: {done.stdout[-900:]}{done.stderr[-900:]}"
        # O percurso inteiro, no jogador e no pacote, que se abre de outra pasta, sem a do projeto.
        env["XDG_DATA_HOME"] = str(place / "inteiro")
        done = subprocess.run([player, GAME, *look, "--repetir", ROUTE, "--foto", photos / "ultimo.png"], env=env, capture_output=True, text=True, timeout=400)
        assert done.returncode == 0, f"o percurso saiu com {done.returncode}: {done.stdout[-900:]}{done.stderr[-900:]}"
        saved = table(place / "inteiro")
        assert saved["boss"] and len(saved["seen"]) >= 15, saved
        with contextlib.redirect_stdout(io.StringIO()) as said:
            package = exportar.export(player, GAME, out=place / "pacotes")
        assert "não tem ficha" not in said.getvalue() and "caminho desta máquina" not in said.getvalue(), said.getvalue()
        folder = unpack(package, place / "aberto")
        shutil.copyfile(ROUTE, folder / "percurso.txt")
        line, env = boxed(folder, ["PACOTE/jogar", *look, "--repetir", "PACOTE/percurso.txt", "--foto", "PACOTE/ultimo.png"], DISPLAY=screen.name, LC_ALL="pt_BR.UTF-8")
        env["XDG_DATA_HOME"] = "/outra pasta/pessoa" if line[0] == "bwrap" else str(folder / "pessoa")
        done = subprocess.run(line, env=env, cwd="/", capture_output=True, text=True, timeout=400)
        assert done.returncode == 0, f"o pacote saiu com {done.returncode}: {done.stdout[-900:]}{done.stderr[-900:]}"
        assert table(folder / "pessoa") == saved, "no pacote, a partida acabou de outro jeito"
        done = subprocess.run([compare, photos / "ultimo.png", folder / "ultimo.png"], capture_output=True, text=True)
        assert done.returncode == 0, f"no pacote, a última imagem é outra: {done.stdout}{done.stderr}"
        print("tudo certo")


if __name__ == "__main__" and len([a for a in sys.argv if a != "--refazer"]) == 3:
    numbers(sys.argv[1], sys.argv[2])
elif __name__ == "__main__":
    windows(sys.argv[1], sys.argv[2], Path(sys.argv[3]))
