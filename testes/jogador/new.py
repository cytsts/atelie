# SPDX-License-Identifier: MIT
"""O projeto novo roda sem edição, sem placa de vídeo, e também com o script de exemplo de docs/projeto.md. Uso: new.py <atelie_game_test>"""
import re
import shlex
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
NEW = ROOT / "ferramentas" / "novo.py"
with tempfile.TemporaryDirectory() as folder:
    game = Path(folder, "meus jogos", "jogo-de-prova")
    said = subprocess.run([sys.executable, "-B", NEW, "Jogo de prova", "--2d", "--em", game.parent], check=True, timeout=60, capture_output=True, text=True).stdout
    assert shlex.split(said.splitlines()[-1]) == ["build/jogador/jogador", str(game)], f"o comando de jogar não serve para copiar: {said}"
    odd = Path(folder, "os $(echo meus) `jogos` \"de\" d'água")
    told = subprocess.run([sys.executable, "-B", NEW, "Outro", "--2d", "--em", odd], check=True, timeout=60, capture_output=True, text=True).stdout.splitlines()[-1]
    assert subprocess.run(["sh", "-c", "printf %s " + told.split(maxsplit=1)[1]], capture_output=True, text=True, timeout=60).stdout == str(odd / "outro"), f"o terminal entende outra pasta: {told}"
    subprocess.run([sys.argv[1], "--novo", game], timeout=60, check=True)

    # O exemplo do guia, como está lá: a música, as fichas, o sorteio e a partida guardada.
    example = re.search(r"```lua\n(local partida\n.*?)```", (ROOT / "docs/projeto.md").read_text(encoding="utf-8"), re.S)
    assert example, "docs/projeto.md não mostra mais o script da cena"
    (game / "scripts/cena.lua").write_text(example[1], encoding="utf-8")
    scene = game / "cenas/inicio.cena.toml"
    scene.write_text(scene.read_text(encoding="utf-8").replace('tipo = "2d"\n', 'tipo = "2d"\nscript.arquivo = "scripts/cena.lua"\n', 1), encoding="utf-8")
    shutil.copytree(ROOT / "testes/nucleo/fichas", game / "fichas")
    (game / "sons").mkdir()
    for name in ("praia", "moeda"):
        shutil.copy(ROOT / "testes/som/la.ogg", game / f"sons/{name}.ogg")
    sys.exit(subprocess.run([sys.argv[1], "--guia", game], timeout=60).returncode)
