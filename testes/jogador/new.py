# SPDX-License-Identifier: MIT
"""O projeto novo roda sem edição, sem placa de vídeo. Uso: new.py <atelie_game_test>"""
import shlex
import subprocess
import sys
import tempfile
from pathlib import Path

NEW = Path(__file__).resolve().parents[2] / "ferramentas" / "novo.py"
with tempfile.TemporaryDirectory() as folder:
    game = Path(folder, "meus jogos", "jogo-de-prova")
    said = subprocess.run([sys.executable, "-B", NEW, "Jogo de prova", "--2d", "--em", game.parent], check=True, timeout=60, capture_output=True, text=True).stdout
    assert shlex.split(said.splitlines()[-1]) == ["build/jogador/jogador", str(game)], f"o comando de jogar não serve para copiar: {said}"
    sys.exit(subprocess.run([sys.argv[1], "--novo", game], timeout=60).returncode)
