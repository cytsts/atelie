#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Cria a pasta de um jogo novo, que já roda sem edição.

    novo.py "Meu jogo" --2d              em meu-jogo, na pasta em que se está
    novo.py "Meu jogo" --2d --em JOGOS   em JOGOS/meu-jogo
"""
import argparse
import json
import re
import shlex
import sys
import unicodedata
from pathlib import Path

import arte_2d
from comum import ROOT, Problem

MOLD = ROOT / "ferramentas" / "moldes" / "2d"
NAME = "NOME DO JOGO"                                       # no molde, onde vai o nome


def folder_name(name):
    plain = unicodedata.normalize("NFKD", name).encode("ascii", "ignore").decode().lower()
    return re.sub(r"[^a-z0-9]+", "-", plain).strip("-")


def create(name, where):
    """A pasta criada. Não mexe no que já existe."""
    folder = Path(where) / folder_name(name)
    if not folder_name(name) or not name.isprintable():
        raise Problem("o nome precisa de ao menos uma letra ou um algarismo, e cabe numa linha")
    if folder.exists():
        raise Problem(f"já existe {folder}: escolha outro nome, ou outra pasta com --em")
    for source in sorted(path for path in MOLD.rglob("*") if path.is_file()):
        # O aviso de licença é do arquivo que está aqui; o projeto criado é de quem o criou.
        text = re.sub(r"\A(#|--) SPDX-License-Identifier: .*\n+", "", source.read_text(encoding="utf-8"))
        text = text.replace(f'"{NAME}"', json.dumps(name, ensure_ascii=False)).replace(NAME, name)
        target = folder / source.relative_to(MOLD)
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_text(text, encoding="utf-8")
    for file, paint in arte_2d.PICTURES.items():
        (folder / "arte" / file).write_bytes(paint().png())
    return folder


def main(args):
    asked = argparse.ArgumentParser(description="Cria a pasta de um jogo novo, que já roda sem edição.")
    asked.add_argument("nome")
    asked.add_argument("--2d", dest="flat", action="store_true", required=True, help="um jogo 2D; o 3D ainda não existe")
    asked.add_argument("--em", default=".", help="onde a pasta nasce")
    chosen = asked.parse_args(args)
    folder = create(chosen.nome, chosen.em)
    print(f"{folder} pronto. Para jogar, na pasta do Ateliê:\n    build/jogador/jogador {shlex.quote(str(folder))}")
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main(sys.argv[1:]))
    except (Problem, OSError) as problem:
        sys.exit(str(problem))
