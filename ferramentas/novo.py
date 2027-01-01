#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Cria a pasta de um jogo novo, que já roda sem edição.

    novo.py "Meu jogo" --2d                  em meu-jogo, na pasta em que se está
    novo.py "Meu jogo" --2d --em JOGOS       em JOGOS/meu-jogo
    novo.py "Damas" --demo mesa --em demos   uma demo inteira: menu, continuar, opções, pausa, fim, salvar, dois idiomas, testes e documentos. Veja docs/demos.md
    novo.py "Pong" --demo acao --em demos    o mesmo, para jogo que não para. Se a pasta já existe, com as regras, só entra o que falta
    novo.py --comum demos/damas              põe de novo na demo os arquivos de comum/, que são iguais em todas
"""
import argparse
import json
import re
import shlex
import subprocess
import sys
import tomllib
import unicodedata
from pathlib import Path

import arte_2d
from comum import ROOT, Problem

MOLDS = ROOT / "ferramentas" / "moldes"
NAME = "NOME DO JOGO"                                       # no molde, onde vai o nome
KINDS = {"mesa": ("demo", "demo-mesa"), "acao": ("demo", "demo-acao")}  # as pastas do molde, uma por cima da outra
SOUNDS = {"mesa": ("clique", "derrota", "escolher", "peca", "vitoria", "voltar"), "acao": ("clique", "derrota", "escolher", "moeda", "pulo", "vitoria")}  # de arte/sons
PAINTED = {"mesa": (), "acao": tuple(arte_2d.PICTURES)}     # as imagens que arte_2d faz; as outras são do arte/pintar.py da demo


def folder_name(name):
    plain = unicodedata.normalize("NFKD", name).encode("ascii", "ignore").decode().lower()
    return re.sub(r"[^a-z0-9]+", "-", plain).strip("-")


def place(name, where):
    if not folder_name(name) or not name.isprintable():
        raise Problem("o nome precisa de ao menos uma letra ou um algarismo, e cabe numa linha")
    return Path(where) / folder_name(name)


def sources(mold):
    return sorted(path for path in (MOLDS / mold).rglob("*") if path.is_file() and path.suffix != ".pyc")


def written(source, name, ours):
    """O texto do molde com o nome do jogo. O aviso de licença é do arquivo que está aqui: o projeto criado fora daqui é de quem o criou."""
    text = source.read_text(encoding="utf-8")
    if not ours:
        text = re.sub(r"\A(#|--) SPDX-License-Identifier: .*\n+", "", text)
    return text.replace(f'"{NAME}"', json.dumps(name, ensure_ascii=False)).replace(NAME, name)


def copy(mold, folder, name, ours=False, without=()):
    """Os arquivos que faltavam, com o nome do jogo. O que já há na pasta fica como está."""
    made = []
    for source in sources(mold):
        target = folder / source.relative_to(MOLDS / mold)
        if not target.exists() and source.relative_to(MOLDS / mold).as_posix() not in without:
            target.parent.mkdir(parents=True, exist_ok=True)
            target.write_text(written(source, name, ours), encoding="utf-8")
            made.append(target)
    return made


def create(name, where):
    """A pasta criada. Não mexe no que já existe."""
    folder = place(name, where)
    if folder.exists():
        raise Problem(f"já existe {folder}: escolha outro nome, ou outra pasta com --em")
    copy("2d", folder, name)
    for file, paint in arte_2d.PICTURES.items():
        (folder / "arte" / file).write_bytes(paint().png())
    return folder


def card(name, author, origin, licence, use):
    return "[[arquivo]]\n" + "".join(f"{field} = {json.dumps(value, ensure_ascii=False)}\n" for field, value in (("nome", name), ("autor", author), ("origem", origin), ("licenca", licence), ("para", use)))


def create_demo(name, where, kind):
    """A pasta da demo. Numa que já existe, com as regras, só entra o que falta; as do molde, que são de outro jogo, não."""
    folder = place(name, where)
    without = ("regras/jogo.lua", "testes/jogo.lua") if list(folder.glob("regras/*.lua")) else ()
    ours = folder.resolve().is_relative_to(ROOT)
    for mold in reversed(KINDS[kind]):                      # o de cima primeiro: o que ele traz vale mais
        copy(mold, folder, name, ours, without)
    base = f"{folder.resolve().relative_to(ROOT).as_posix()}/" if ours else ""
    cards, art, sounds = [], folder / "arte", folder / "som"
    for file in PAINTED[kind]:
        if not (art / file).exists():
            (art / file).write_bytes(arte_2d.PICTURES[file]().png())
        cards.append(card(f"arte/{file}", "Colaboradores do Ateliê", "ferramentas/arte_2d.py" if ours else "https://github.com/cytsts/atelie", "CC0-1.0", "imagem do jogo"))
    subprocess.run([sys.executable, "-B", art / "pintar.py"], check=True, timeout=120)
    cards += [card(f"arte/{file.name}", "Colaboradores do Ateliê", f"{base}arte/pintar.py" if ours else "https://github.com/cytsts/atelie", "CC0-1.0", "imagem do jogo")
              for file in sorted(art.glob("*.png")) if file.name not in PAINTED[kind]]
    known = {one["nome"]: one for one in tomllib.loads((ROOT / "arte/fichas.toml").read_text(encoding="utf-8"))["arquivo"]}
    sounds.mkdir(exist_ok=True)
    for sound in SOUNDS[kind]:
        if not (sounds / f"{sound}.wav").exists():
            (sounds / f"{sound}.wav").write_bytes((ROOT / f"arte/sons/{sound}.wav").read_bytes())
        one = known[f"sons/{sound}.wav"]
        cards.append(card(f"som/{sound}.wav", one["autor"], one["origem"] if ours else "https://github.com/cytsts/atelie", one["licenca"], one["para"]))
    if not (folder / "fichas.toml").exists():
        (folder / "fichas.toml").write_text("# De quem é cada imagem e cada som: vai nos créditos do pacote exportado.\n" + "\n".join(cards), encoding="utf-8")
    return folder


def shared(folder):
    """Os arquivos de comum/ de uma demo: onde cada um fica nela, e o do molde."""
    kind = "mesa" if (folder / "comum/mesa.lua").exists() else "acao"
    return {folder / source.relative_to(MOLDS / mold): source for mold in KINDS[kind] for source in sources(mold) if source.parent.name == "comum"}


def refresh(folder):
    if not (folder / "comum").is_dir():
        raise Problem(f"{folder} não é uma demo: não tem a pasta comum/")
    for target, source in shared(folder).items():
        target.write_text(written(source, "", folder.resolve().is_relative_to(ROOT)), encoding="utf-8")


def main(args):
    asked = argparse.ArgumentParser(description="Cria a pasta de um jogo novo, que já roda sem edição.")
    asked.add_argument("nome", nargs="?")
    kind = asked.add_mutually_exclusive_group(required=True)
    kind.add_argument("--2d", dest="flat", action="store_true", help="um jogo 2D vazio, com um personagem que anda; o 3D ainda não existe")
    kind.add_argument("--demo", choices=sorted(KINDS), help="uma demo inteira: de mesa, como damas e truco, ou de ação, como pong")
    kind.add_argument("--comum", metavar="PASTA", type=Path, nargs="+", help="põe de novo em cada demo os arquivos de comum/")
    asked.add_argument("--em", default=".", help="onde a pasta nasce")
    chosen = asked.parse_args(args)
    if chosen.comum:
        for folder in chosen.comum:
            if len(chosen.comum) == 1 or (folder / "comum").is_dir():  # em demos/*/ há as que ainda só têm regras
                refresh(folder)
        return 0
    if not chosen.nome:
        asked.error("falta o nome do jogo")
    folder = create_demo(chosen.nome, chosen.em, chosen.demo) if chosen.demo else create(chosen.nome, chosen.em)
    if not (folder / "regras/jogo.lua").exists() and chosen.demo:
        print("As regras que já havia ficaram. Falta scripts/jogo.lua usar as suas, no lugar das do molde: docs/demos.md diz como.")
    print(f"{folder} pronto. Para jogar, na pasta do Ateliê:\n    build/jogador/jogador {shlex.quote(str(folder))}")
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main(sys.argv[1:]))
    except (Problem, OSError, subprocess.CalledProcessError) as problem:
        sys.exit(str(problem))
