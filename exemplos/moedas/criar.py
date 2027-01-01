#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Cria o jogo das três moedas: menu, pausa, opções, física, som, partida guardada e dois idiomas. A arte é pintada por código, e os sons são os de arte/.

    criar.py PASTA
"""
import math
import shlex
import shutil
import sys
import tomllib
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
sys.path.insert(0, str(ROOT / "ferramentas"))
import arte_2d  # noqa: E402
from arte_2d import Canvas  # noqa: E402

SOUNDS = ("musicas/passeio.wav", "sons/clique.wav", "sons/moeda.wav", "sons/pulo.wav", "sons/vitoria.wav")  # de arte/


def coin():
    c = Canvas(10, 10)
    for y in range(10):
        for x in range(10):
            far = math.hypot(x - 4.5, y - 4.5)
            if far <= 5:
                c.dot(x, y, 0xB8860B if far > 4 else 0xF2C230)
    c.box(4, 3, 1, 4, 0xFFF0A0)
    return c


PICTURES = {**arte_2d.PICTURES, "moeda.png": coin}


def card(name, author, origin, licence, use):
    return f'[[arquivo]]\nnome = "{name}"\nautor = "{author}"\norigem = "{origin}"\nlicenca = "{licence}"\npara = "{use}"\n'


def create(folder):
    shutil.copytree(HERE / "jogo", folder)                  # se já existe, para aqui: nada seu é trocado
    for name, paint in PICTURES.items():
        (folder / "arte" / name).write_bytes(paint().png())
    # Com as fichas, o pacote exportado diz de quem é cada imagem e cada som.
    cards = [card(f"arte/{name}", "Colaboradores do Ateliê", "exemplos/moedas/criar.py", "CC0-1.0", "imagem do jogo") for name in PICTURES]
    known = {one["nome"]: one for one in tomllib.loads((ROOT / "arte/fichas.toml").read_text(encoding="utf-8"))["arquivo"]}
    for name in SOUNDS:
        (folder / name).parent.mkdir(exist_ok=True)
        shutil.copyfile(ROOT / "arte" / name, folder / name)
        cards.append(card(name, *(known[name][field] for field in ("autor", "origem", "licenca", "para"))))
    (folder / "fichas.toml").write_text("\n".join(cards), encoding="utf-8")


if __name__ == "__main__":
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    try:
        create(Path(sys.argv[1]))
    except OSError as problem:
        sys.exit(str(problem))
    print("build/jogador/jogador", shlex.quote(sys.argv[1]))
