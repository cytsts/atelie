#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Faz a arte e o som do Barro e Brasa, sem baixar nada: as imagens, as folhas de quadros, os sons, as músicas e a ficha de cada arquivo.

    fazer.py escrever    grava tudo na pasta do jogo
    fazer.py conferir    faz de novo e diz o que não é igual ao que está gravado"""
import sys
from pathlib import Path

GAME = Path(__file__).resolve().parents[1]
sys.path[:0] = [str(Path(__file__).resolve().parent), str(GAME.parents[1] / "arte" / "gerador")]
import pintura  # noqa: E402
import toques  # noqa: E402
from draw import read_png  # noqa: E402


def made():
    """Cada arquivo: (caminho, conteúdo). A ficha sai por último."""
    cards = []
    for name, (what, use) in pintura.everything().items():
        if use:
            cards.append((name, use, "pintura"))
        yield name, what.encode() if isinstance(what, str) else what.png()
    for name, (track, peak, use) in toques.everything().items():
        cards.append((name, use, "toques"))
        yield name, track.wav(peak)
    yield "fichas.toml", ("# SPDX-License-Identifier: MIT\n# Feito por arte/fazer.py: não edite.\n" + "".join(
        f'\n[[arquivo]]\nnome = "{name}"\nautor = "Colaboradores do Ateliê"\norigem = "demos/barro-e-brasa/arte/{source}.py"\nlicenca = "CC0-1.0"\npara = "{use}"\n' for name, use, source in sorted(cards))).encode()


def same(name, one, other):
    """PNG se compara pelos pontos: outra versão da zlib aperta os mesmos pontos em outros bytes."""
    if one == other:
        return True
    try:
        return name.endswith(".png") and read_png(one) == read_png(other)
    except Exception:  # noqa: BLE001  o arquivo estragado pode falhar de qualquer jeito, e em todos ele é diferente
        return False


def main(args):
    if args not in (["escrever"], ["conferir"]):
        print(__doc__)
        return 2
    wrong = []
    for name, content in made():
        path = GAME / name
        if args == ["escrever"]:
            path.parent.mkdir(exist_ok=True), path.write_bytes(content)
        elif not path.exists() or not same(name, path.read_bytes(), content):
            wrong.append(f"{name}: falta, ou não é o que o gerador faz")
    print("\n".join(wrong or ["tudo gravado" if args == ["escrever"] else "tudo igual ao que o gerador faz"]))
    return 1 if wrong else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
