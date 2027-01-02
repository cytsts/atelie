#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Faz o .deb ou o .rpm do próprio Ateliê, do que já está compilado. O pacote de um jogo é com exportar.py.

    empacotar.py deb                       de build/ para out/pacotes/atelie_VERSÃO_amd64.deb
    empacotar.py rpm --de build --para .   o .rpm precisa do rpmbuild

O que se instala é esta mesma árvore, em /usr/lib/atelie, só com o que usa quem faz um jogo: as ferramentas acham tudo nos lugares de sempre.
"""
import argparse
import subprocess
import sys
from pathlib import Path

import exportar
import pacote
from comum import ROOT, Problem, files

ENGINE = ("atelie/atelie", "jogador/jogador", "foto/foto")  # levam junto o que o motor procura ao lado deles
PLAIN = ("mcp/mcp", *(f"nucleo/{name}" for name in ("testar", "cena", "resumo", "peca", "fichas", "idiomas", "mapa", "personagem", "eventos", "ferramenta")))
PYTHON = ("novo", "exportar", "extensao")                               # as que viram comando; o que elas usam está em WHOLE
WHOLE = ("LICENSE", "VERSAO", "licencas.toml", "arte/", "ferramentas/moldes/", "ferramentas/icone-do-jogo.svg", "ferramentas/fichas.toml",
         *(f"ferramentas/{name}.py" for name in ("arte_2d", "comum", "conferir", "pacote", *PYTHON)))
RENAMED = {"atelie": "atelie", "jogador": "atelie-jogar"}   # os outros são atelie-NOME



def for_extensions(build):
    """O que uma extensão em C++ precisa para compilar contra o jogador do pacote: os cabeçalhos do Ateliê a que native.h chega, e com que ele foi feito."""
    how = dict(line.split("=", 1) for line in (Path(build) / "jogador/extensao.txt").read_text(encoding="utf-8").splitlines())
    folders = [Path(one) for one in dict.fromkeys(how["pastas"].split(";")) if one]
    asked = [how["compilador"], "-std=c++20", "-mavx2", "-mfma", "-M", *(f"-D{one}" for one in how["definicoes"].split(";") if one), *(part for one in folders for part in ("-isystem", str(one))), "-x", "c++", "-"]
    done = subprocess.run(asked, input='#include "atelie/native.h"\n', capture_output=True, text=True)
    if done.returncode:
        raise Problem(f"native.h não compila: {done.stderr[-500:]}")
    places = {"build": Path(build).resolve(), "": ROOT}     # a pasta compilada pode ser outra; no pacote, é sempre build
    inside, used = {}, {}
    for path in (Path(one).resolve() for one in done.stdout.replace("\\\n", " ").split()[1:]):
        for where, top in places.items():
            if path.is_relative_to(top):
                folder = next(one for one in folders if path.is_relative_to(one.resolve()))
                inside[(Path(where) / path.relative_to(top)).as_posix()] = (path.read_bytes(), False)
                used[(Path(where) / folder.resolve().relative_to(top)).as_posix()] = True
                break
    inside["build/jogador/extensao.txt"] = (f"compilador={Path(how['compilador']).name}\npastas={';'.join(used)}\ndefinicoes={how['definicoes']}\n".encode(), False)
    return inside


def package(build):
    """O que há no pacote do Ateliê."""
    chosen = [exportar.with_text(piece, ROOT) for piece in exportar.declared(ROOT) if piece.get("situacao", "planejado") == "em uso" and piece["entra"] != "ao lado"]
    texts = {name for piece, _text in chosen for name in ([piece["texto"]] if isinstance(piece.get("texto"), str) else piece.get("texto", []))}
    inside = {name: (path.read_bytes(), False) for path in files(ROOT) if (name := path.relative_to(ROOT).as_posix()) in texts or name.startswith(WHOLE)}
    inside |= for_extensions(build)
    commands, programs = {}, []
    for name in (*ENGINE, *PLAIN):
        program = Path(build).resolve() / name
        if not program.is_file():
            raise Problem(f"não achei o programa {name}: compile antes")
        programs.append(program)
        inside[f"build/{name}"] = (program.read_bytes(), True)
        commands[RENAMED.get(program.name, f"atelie-{program.name}")] = f'exec /usr/lib/atelie/build/{name} "$@"'
        for part in exportar.BESIDE if name in ENGINE else ():
            path, place = program.parent / part, f"build/{Path(name).parent}/{part}"
            inside |= {where: (file.read_bytes(), False) for where, file in (exportar.tree(path, place) if path.is_dir() else {place: path} if path.is_file() else {}).items()}
    commands |= {f"atelie-{name}": f'exec python3 -B /usr/lib/atelie/ferramentas/{name}.py "$@"' for name in PYTHON}  # -B: nem o Python grava na pasta do sistema
    asked = {"libvulkan.so.1"}
    for program in programs:
        carried, system, _glibc = exportar.libraries(program)
        if carried:
            raise Problem(f"{program.name} pede {', '.join(carried)}, que não é do sistema: diga em empacotar.py como ela vai junto")
        asked |= set(system)
    return pacote.Package("atelie", (ROOT / "VERSAO").read_text(encoding="utf-8").strip(), "Ateliê", "Editor e motor de jogos em 2D e 3D, com as ferramentas de quem faz o jogo.", "Colaboradores do Ateliê",
                          " AND ".join(sorted({"MIT"} | {piece["licenca"] for piece, _text in chosen if piece["licenca"] != "domínio público"})), "Development", (".svg", exportar.DRAWN.read_bytes()),
                          exportar.rights(exportar.credits("o Ateliê", chosen, {}), chosen), asked, pacote.versions(programs), inside, commands,
                          {"deb": ("python3 (>= 3.11.4)", "binutils"), "rpm": ("python3 >= 3.11.4", "binutils")})  # do binutils: readelf e nm, com que o exportar lê o programa


def main(args):
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("tipo", choices=pacote.KINDS)
    parser.add_argument("--de", default=ROOT / "build", help="a pasta compilada; sem ela, build")
    parser.add_argument("--para", default=ROOT / "out/pacotes", help="onde pôr o pacote; sem ele, out/pacotes")
    asked = parser.parse_args(args)
    target = pacote.write(package(asked.de), asked.tipo, asked.para)
    print(f"{target}\n  {target.stat().st_size / 1e6:.1f} MB")
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main(sys.argv[1:]))
    except Problem as problem:
        sys.exit(f"erro: {problem}")
