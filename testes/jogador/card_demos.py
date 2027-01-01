# SPDX-License-Identifier: MIT
"""O truco e o pôquer dividem cinco arquivos, um em cada pasta: têm de ser iguais. Diz qual mudou, e em que linha.
Uso: card_demos.py [PASTA DO truco] [PASTA DO pôquer]"""
import sys
from itertools import zip_longest
from pathlib import Path

DEMOS = Path(__file__).resolve().parents[2] / "demos"
SHARED = ("arte/baralho.py", "arte/letras.lua", "scripts/cartas.lua", "telas/passar.tela.toml", "testes/apoio/motor.lua")


def differences(one, other):
    """Uma frase por arquivo que falta ou que não é igual nas duas pastas."""
    wrong = []
    for name in SHARED:
        files = [folder / name for folder in (one, other)]
        missing = [str(file) for file in files if not file.is_file()]
        if missing:
            wrong.append(f"falta {' e '.join(missing)}")
            continue
        if files[0].read_bytes() != files[1].read_bytes():
            pairs = zip_longest(*(file.read_bytes().split(b"\n") for file in files))
            line = next(i for i, (a, b) in enumerate(pairs, 1) if a != b)
            wrong.append(f"{name} não é igual em {one.name} e em {other.name}, a partir da linha {line}: copie o que mudou para a outra")
    return wrong


if __name__ == "__main__":
    folders = [Path(arg) for arg in sys.argv[1:3]] or [DEMOS / "truco", DEMOS / "poquer"]
    wrong = differences(*folders)
    print("\n".join(wrong) or f"{len(SHARED)} arquivos iguais")
    sys.exit(1 if wrong else 0)
