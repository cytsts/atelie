#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Cria, compila e aceita extensões de um jogo, em Lua ou em C++.

    extensao.py nova lua|cpp PASTA NOME      na pasta de um jogo, cria extensoes/NOME; em outra, cria NOME ali mesmo
    extensao.py compilar PASTA [--aceitar]   a de C++, na pasta dela, com o compilador e os cabeçalhos do jogador; --aceitar já dá o sim
    extensao.py aceitar JOGO NOME            dá o sim a uma de C++ que veio de fora: ela pode tudo o que você pode nesta máquina

Como usar: docs/projeto.md, "Extensões"
"""
import argparse
import hashlib
import os
import re
import subprocess
import sys
from pathlib import Path

from comum import ROOT, Problem, read_toml

MOLDS = ROOT / "ferramentas/moldes"
NAME = "nome_da_extensao"                                   # no molde, onde vai o nome, também no nome do arquivo
LIST = "extensoes-aceitas.txt"                              # o mesmo nome em jogador/src/extensions.cpp
MARK = b"atelie-extensao: "                                 # o selo, de jogador/include/atelie/native.h


def create(kind, where, name):
    where = Path(where)
    if not re.fullmatch(r"[a-z][a-z0-9_]{0,39}", name):
        raise Problem("o nome é de minúsculas sem acento, números e _, e começa com letra, como vento")
    if not where.is_dir():
        raise Problem(f"não achei a pasta {where}")
    game = (where / "projeto.toml").is_file()
    folder = where / "extensoes" / name if game else where / name
    if folder.exists():
        raise Problem(f"já existe {folder}")
    mold = MOLDS / f"extensao-{kind}"
    for source in sorted(path for path in mold.rglob("*") if path.is_file()):
        target = folder / str(source.relative_to(mold)).replace(NAME, name)
        target.parent.mkdir(parents=True, exist_ok=True)
        text = re.sub(r"\A(#|--|//) SPDX-License-Identifier: .*\n+", "", source.read_text(encoding="utf-8"))  # o que se cria é de quem criou
        target.write_text(text.replace(NAME, name), encoding="utf-8")
    print(folder)
    if kind == "cpp":
        print(f"  compile com: python3 ferramentas/extensao.py compilar {folder} --aceitar")
    print(f'  e ligue no projeto.toml do jogo: extensoes.usa = ["{name}"]')
    return folder


def card(folder):
    path = Path(folder) / "extensao.toml"
    if not path.is_file():
        raise Problem(f"não achei {path}")
    try:
        read = read_toml(path)["extensao"]
        name, file = read["nome"], read["arquivo"]
    except (ValueError, KeyError) as wrong:
        raise Problem(f"{path}: {wrong}") from None
    if not isinstance(file, str) or not file.endswith(".so"):
        raise Problem(f"{name}: só a de C++ se compila e se aceita, e o arquivo dela é {file}")
    place, home = (Path(folder) / file).resolve(), Path(folder).resolve()
    if not place.is_relative_to(home):
        raise Problem(f"{name}: {file} sai da pasta dela")
    return name, place


def build(folder, player, accepts=False):
    folder = Path(folder)
    name, target = card(folder)
    made = Path(player) / "extensao.txt"
    if not made.is_file():
        raise Problem(f"não achei {made}: compile o jogador antes, ou diga onde ele está com --jogador")
    how = dict(line.split("=", 1) for line in made.read_text(encoding="utf-8").splitlines())
    sources = sorted(path.resolve() for path in folder.rglob("*.cpp") if "testes" not in path.relative_to(folder).parts)
    if not sources:
        raise Problem(f"{name}: não há nenhum .cpp em {folder}")
    unfinished = target.with_name(target.name + ".parte")
    command = [how["compilador"], "-std=c++20", "-O2", "-Wall", "-Wextra", "-Wno-missing-field-initializers", "-shared", "-fPIC", "-fvisibility=hidden", "-mavx2", "-mfma", f"-ffile-prefix-map={folder.resolve()}=.",
               *(f"-D{one}" for one in how["definicoes"].split(";") if one), *(part for one in dict.fromkeys(how["pastas"].split(";")) if one for part in ("-isystem", one)),
               *(str(path.relative_to(folder.resolve())) for path in sources), "-o", str(unfinished)]
    if subprocess.run(command, cwd=folder).returncode:
        unfinished.unlink(missing_ok=True)
        raise Problem(f"{name}: não compilou")
    unfinished.replace(target)
    print(target)
    if accepts:
        accept(name, target)


def accept(name, library):
    home = os.environ.get("XDG_CONFIG_HOME", "")
    path = (Path(home) if home.startswith("/") else Path.home() / ".config") / "atelie" / LIST
    line = f"{hashlib.sha256(library.read_bytes()).hexdigest()} {name}\n"
    if not path.is_file() or line not in path.read_text(encoding="utf-8").splitlines(keepends=True):
        path.parent.mkdir(parents=True, exist_ok=True)
        with open(path, "a", encoding="utf-8") as file:
            file.write(line)
    print(f"  aceita: {name}, só este arquivo. Para voltar atrás, apague a linha dela em {path}")


def ask(game, name):
    """O sim é de uma pessoa, no terminal: um programa não o dá por ela."""
    found, library = card(Path(game) / "extensoes" / name)
    if not library.is_file():
        raise Problem(f"{found}: não há {library.name}: compile antes")
    print(f"{library}\n  sha256 {hashlib.sha256(library.read_bytes()).hexdigest()}\n  É código nativo: pode ler, mudar e apagar tudo o que você pode, e usar a rede.")
    if not sys.stdin.isatty():
        raise Problem("o sim se dá num terminal, por uma pessoa")
    if input("  Confia em quem fez este arquivo? Escreva sim: ").strip().lower() != "sim":
        raise Problem("não foi aceita")
    accept(found, library)


def carried(inside, program):
    """Para o pacote de um jogo: as somas das extensões em C++ que vão nele. A que não serve para este jogador não passa."""
    natives = {part: path for part, path in inside.items() if re.fullmatch(r"dados/extensoes/.+\.so", part)}
    if not natives:
        return ""
    ours = [found.split(b"\0")[0] for found in program.read_bytes().split(MARK)[1:]]
    for part, path in natives.items():
        seal = path.read_bytes().partition(MARK)[2].split(b"\0")[0]
        if not seal or seal not in ours:
            raise Problem(f"{part.removeprefix('dados/')} não foi compilada para este jogador: rode ferramentas/extensao.py compilar")
    return "".join(f"{hashlib.sha256(path.read_bytes()).hexdigest()} {part.split('/')[2]}\n" for part, path in sorted(natives.items()))


def main(args):
    asked = argparse.ArgumentParser(description="Cria, compila e aceita extensões de um jogo.")
    does = asked.add_subparsers(dest="does", required=True)
    new = does.add_parser("nova", help="cria uma, que já funciona")
    new.add_argument("tipo", choices=("lua", "cpp"))
    new.add_argument("pasta")
    new.add_argument("nome")
    compiles = does.add_parser("compilar", help="compila uma de C++")
    compiles.add_argument("pasta")
    compiles.add_argument("--aceitar", action="store_true", help="e deixa o jogador carregá-la: só para a que é sua")
    compiles.add_argument("--jogador", default=ROOT / "build/jogador", help="a pasta do jogador já compilado")
    accepts = does.add_parser("aceitar", help="dá o sim a uma de C++ que veio de fora")
    accepts.add_argument("jogo")
    accepts.add_argument("nome")
    given = asked.parse_args(args)
    if given.does == "nova":
        create(given.tipo, given.pasta, given.nome)
    elif given.does == "compilar":
        build(given.pasta, given.jogador, given.aceitar)
    else:
        ask(given.jogo, given.nome)


if __name__ == "__main__":
    try:
        main(sys.argv[1:])
    except Problem as problem:
        sys.exit(f"extensao: {problem}")
