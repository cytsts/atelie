# SPDX-License-Identifier: MIT
"""Do projeto novo ao pacote: um jogo do novo.py, com o jogador, abre noutra pasta e com ambiente limpo, e mostra o mesmo que aqui. Uso: game.py <jogador> <atelie_compare>"""
import contextlib
import io
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

from outside import ROOT, boxed, unpack
sys.path.insert(0, str(ROOT / "testes/motor"))
import exportar  # noqa: E402
from virtual_screen import Screen  # noqa: E402

player, compare = sys.argv[1:3]
WALK = ("--tela", "640x360", "--segura", "direita", "--passos", "150")
with Screen() as screen, tempfile.TemporaryDirectory() as place:
    place = Path(place)
    subprocess.run([sys.executable, "-B", ROOT / "ferramentas/novo.py", "Ilha do Fim", "--2d", "--em", place], check=True, capture_output=True, timeout=60)
    game = place / "ilha-do-fim"
    # O que o pacote tem de levar e o molde não usa: as fichas, um som, uma fase em texto, e a partida guardada na pasta de quem joga.
    shutil.copytree(ROOT / "testes/nucleo/fichas", game / "fichas")
    shutil.copy(ROOT / "testes/som/la.ogg", game / "la.ogg")
    (game / "fases").mkdir()
    (game / "fases/1.txt").write_text("#@.#\n")
    scene = game / "cenas/inicio.cena.toml"
    scene.write_text(scene.read_text().replace('tipo = "2d"\n', 'tipo = "2d"\nscript.arquivo = "scripts/cena.lua"\n', 1))
    (game / "scripts/cena.lua").write_text("""function comeco()
  musica("la.ogg")
  local antes = recuperar() or {vezes = 0}
  guardar({vezes = antes.vezes + 1})
  dizer("vez " .. antes.vezes + 1 .. ", " .. #fichas("heroi") .. " heróis, sorte " .. sortear(1, 1000000) .. ", fase " .. ler_texto("fases/1.txt"))
end
""")

    def run(command, **more):
        done = subprocess.run(command, capture_output=True, text=True, timeout=100, **more)
        assert done.returncode == 0, f"{command[-9:]}: saiu com {done.returncode}: {done.stdout[-1500:]}{done.stderr[-1500:]}"
        return done.stdout

    here = run([player, game, "--sem-janela", "--semente", "7", *WALK, "--foto", place / "aqui.png"], env={**screen.environment, "XDG_DATA_HOME": str(place / "dados"), "LC_ALL": "C.UTF-8"})
    assert "vez 1, " in here and "vez 1, 0 heróis" not in here and "fase #@.#\n" in here, here

    said = io.StringIO()
    with contextlib.redirect_stdout(said):
        package = exportar.export(player, game, out=place / "pacotes")
    assert "caminho desta máquina" not in said.getvalue(), said.getvalue()
    folder = unpack(package, place / "aberto")
    assert folder.name == "ilha-do-fim", folder
    credits = (folder / "CREDITOS.txt").read_text()
    lacks = [piece for piece in ("The Forge", "Lua", "miniaudio", "stb_vorbis", "Noto Sans") if piece not in credits]
    assert not lacks, f"faltam nos créditos: {lacks}\n{credits}"
    shutil.rmtree(game)                                     # a pasta do projeto some: o pacote tem de bastar

    (folder / "fotos").mkdir()
    line, env = boxed(folder, ["PACOTE/jogar", "--sem-janela", "--semente", "7", *WALK, "--foto", "PACOTE/fotos/longe.png"], DISPLAY=screen.name)
    if line[0] != "bwrap":
        env["XDG_DATA_HOME"] = str(place / "longe")         # sem a caixa, a pasta de dados seria a mesma de outra volta
    there = run(line, env=env, cwd="/")
    assert there == here, f"o jogo do pacote disse outra coisa: {there}\nE aqui: {here}"
    line, env = boxed(folder, ["PACOTE/jogar", "--ensaio", "PACOTE/fotos/janela.png", "--semente", "7", *WALK], DISPLAY=screen.name)
    if line[0] != "bwrap":
        env["XDG_DATA_HOME"] = str(place / "janela")
    run(line, env=env, cwd="/")
    for photo in ("longe", "janela"):
        done = subprocess.run([compare, place / "aqui.png", folder / "fotos" / f"{photo}.png"], capture_output=True, text=True)
        assert done.returncode == 0, f"{photo}: não mostra o mesmo que aqui: {done.stdout}{done.stderr}"
print("tudo certo")
