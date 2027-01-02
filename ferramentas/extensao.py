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
import shutil
import subprocess
import sys
from pathlib import Path

from comum import ROOT, Problem, read_toml

MOLDS = ROOT / "ferramentas/moldes"
NAME = "nome_da_extensao"                                   # no molde, onde vai o nome, também no nome do arquivo
LIST = "extensoes-aceitas.txt"                              # o mesmo nome em jogador/src/extensions.cpp
RULE = r"[a-z][a-z0-9_]{0,39}"                               # o nome: vai para a lista de aceites, uma por linha
LUA = set("and break do else elseif end false for function goto if in local nil not or repeat return then true until while".split())
MARK = b"atelie-extensao: "                                 # o selo, de jogador/include/atelie/native.h


def create(kind, where, name):
    where = Path(where)
    if not re.fullmatch(RULE, name):
        raise Problem("o nome é de minúsculas sem acento, números e _, e começa com letra, como vento")
    if name in LUA:
        raise Problem(f"{name} é palavra da própria Lua, e o script do jogo não conseguiria chamar {name}.alguma_coisa: dê outro nome")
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
    except (ValueError, KeyError, TypeError) as wrong:
        raise Problem(f"{path}: {wrong}") from None
    if not isinstance(name, str) or not re.fullmatch(RULE, name):
        raise Problem(f"{path}: o nome {name!r} não serve: é de minúsculas sem acento, números e _, e começa com letra")
    if name != Path(os.path.abspath(folder)).name:
        raise Problem(f"{path}: o nome lá é {name}, e a pasta tem de ter o mesmo")
    if not isinstance(file, str) or not file.isprintable() or not file.endswith(".so"):
        raise Problem(f"{name}: só a de C++ se compila e se aceita, e o arquivo dela é {file!r}")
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
    # Com ./ na frente, um arquivo de nome torto, como @x.cpp ou -fplugin=x.cpp, é só um arquivo, e não uma ordem para o compilador.
    command = [how["compilador"], "-std=c++20", "-O2", "-Wall", "-Wextra", "-Wno-missing-field-initializers", "-shared", "-fPIC", "-fvisibility=hidden", "-mavx2", "-mfma", f"-ffile-prefix-map={folder.resolve()}=.",
               *(f"-D{one}" for one in how["definicoes"].split(";") if one), *(part for one in dict.fromkeys(how["pastas"].split(";")) if one for part in ("-isystem", str(ROOT / one))),
               *(f"./{path.relative_to(folder.resolve())}" for path in sources), "-o", str(unfinished)]
    if not shutil.which(how["compilador"]):
        raise Problem(f"não achei o compilador de C++, {how['compilador']}: instale o g++")
    if subprocess.run(command, cwd=folder).returncode:
        unfinished.unlink(missing_ok=True)
        raise Problem(f"{name}: não compilou")
    unfinished.replace(target)
    print(target)
    if accepts:
        accept(name, total(target))


def total(library):
    return hashlib.sha256(library.read_bytes()).hexdigest()


def person():
    """A lista da pessoa, no mesmo lugar em que o jogador a lê. Nunca a partir da pasta atual, que pode ser a de um projeto de fora."""
    config, home = os.environ.get("XDG_CONFIG_HOME", ""), os.environ.get("HOME", "")
    if not config.startswith("/") and not home.startswith("/"):
        raise Problem("não sei onde fica a sua lista de extensões aceitas: HOME não é um caminho inteiro")
    return (Path(config) if config.startswith("/") else Path(home) / ".config") / "atelie" / LIST


def accept(name, seen):
    """Grava o sim para a soma que a pessoa viu, e não para o que estiver no arquivo agora."""
    path, line = person(), f"{seen} {name}\n"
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
    seen = total(library)
    print(f"{library}\n  sha256 {seen}\n  É código nativo: pode ler, mudar e apagar tudo o que você pode, e usar a rede.")
    if not sys.stdin.isatty():
        raise Problem("o sim se dá num terminal, por uma pessoa")
    if input("  Confia em quem fez este arquivo? Escreva sim: ").strip().lower() != "sim":
        raise Problem("não foi aceita")
    accept(found, seen)


def carried(inside, program):
    """Para o pacote de um jogo: as somas das extensões em C++ que vão nele. A que não serve para este jogador, ou ainda não tem o sim da pessoa, não passa."""
    natives = {part: path for part, path in inside.items() if part.startswith("dados/extensoes/") and part.endswith(".so")}
    if not natives:
        return ""
    ours = [found.split(b"\0")[0] for found in program.read_bytes().split(MARK)[1:]]
    agreed = {line.split(" ")[0] for line in person().read_text(encoding="utf-8").splitlines()} if person().is_file() else set()
    lines = []
    for part, path in sorted(natives.items()):
        name = part.split("/")[2]
        if not re.fullmatch(RULE, name):
            raise Problem(f"{part.removeprefix('dados/')!r} não está na pasta de uma extensão, com o nome dela")
        seal = path.read_bytes().partition(MARK)[2].split(b"\0")[0]
        if not seal or seal not in ours:
            raise Problem(f"{part.removeprefix('dados/')} não foi compilada para este jogador: rode ferramentas/extensao.py compilar")
        if (seen := total(path)) not in agreed:
            raise Problem(f"{part.removeprefix('dados/')} é código nativo e ainda não tem o seu sim. Se confia em quem o fez, rode: python3 ferramentas/extensao.py aceitar PASTA-DO-JOGO {name}")
        lines.append(f"{seen} {name}\n")
    return "".join(lines)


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
