# SPDX-License-Identifier: MIT
"""O projeto novo roda sem edição, sem placa de vídeo. Uso: new.py <atelie_game_test>"""
import subprocess
import sys
import tempfile
from pathlib import Path

NEW = Path(__file__).resolve().parents[2] / "ferramentas" / "novo.py"
with tempfile.TemporaryDirectory() as folder:
    subprocess.run([sys.executable, "-B", NEW, "Jogo de prova", "--2d", "--em", folder], check=True, timeout=60)
    sys.exit(subprocess.run([sys.argv[1], "--novo", Path(folder, "jogo-de-prova")], timeout=60).returncode)
