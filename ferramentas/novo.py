#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Cria a pasta de um jogo novo, que já roda sem edição.

    novo.py "Meu jogo" --2d                  em meu-jogo, na pasta em que se está
    novo.py "Meu jogo" --2d --em JOGOS       em JOGOS/meu-jogo
    novo.py "Damas" --demo mesa --em demos   uma demo inteira: menu, continuar, opções, pausa, fim, salvar, dois idiomas, testes e documentos. Veja docs/demos.md
    novo.py "Corrida" --demo acao --em demos o mesmo, para jogo que não para. Se a pasta já existe, com as regras, só entra o que falta
    novo.py "Damas" --demo mesa --nova       o mesmo, mas a pasta que já existe se recusa. É o que o botão Novo projeto do editor pede
    novo.py --comum demos/damas              põe de novo na demo os arquivos de comum/, que são iguais em todas. Diz cada um que trocou, e guarda o anterior ao lado
"""
import argparse
import json
import re
import shlex
import shutil
import subprocess
import sys
import tempfile
import tomllib
import unicodedata
from pathlib import Path

import arte_2d
from comum import INSTALLED, ROOT, Problem

MOLDS = ROOT / "ferramentas" / "moldes"
NAME = "NOME DO JOGO"                                       # no molde, onde vai o nome
KINDS = {"mesa": ("demo", "demo-mesa"), "acao": ("demo", "demo-acao")}  # as pastas do molde, uma por cima da outra
SOUNDS = {"mesa": ("clique", "derrota", "escolher", "peca", "vitoria", "voltar"), "acao": ("clique", "derrota", "escolher", "moeda", "pulo", "vitoria")}  # de arte/sons
PAINTED = {"mesa": (), "acao": tuple(arte_2d.PICTURES)}     # as imagens que arte_2d faz; as outras são do arte/pintar.py da demo

SITE = "https://github.com/cytsts/atelie"
BEFORE = ".antes"                                           # no fim do nome do arquivo de comum/ que --comum trocou
MEDIA = (".png", ".wav", ".ogg", ".ttf", ".otf")


def folder_name(name):
    plain = unicodedata.normalize("NFKD", name).encode("ascii", "ignore").decode().lower()
    return re.sub(r"[^a-z0-9]+", "-", plain).strip("-")


def place(name, where):
    if not folder_name(name) or not name.isprintable():
        raise Problem("o nome precisa de ao menos uma letra ou um algarismo, e cabe numa linha")
    return Path(where) / folder_name(name)


def refuse_old(folder):
    if folder.exists():
        raise Problem(f"já existe {folder}: escolha outro nome ou outra pasta")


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
    refuse_old(folder)
    copy("2d", folder, name)
    for file, paint in arte_2d.PICTURES.items():
        (folder / "arte" / file).write_bytes(paint().png())
    return folder


def card(name, author, origin, licence, use):
    return "[[arquivo]]\n" + "".join(f"{field} = {json.dumps(value, ensure_ascii=False)}\n" for field, value in (("nome", name), ("autor", author), ("origem", origin), ("licenca", licence), ("para", use)))


def create_demo(name, where, kind):
    """A pasta da demo. Numa que já existe só entra o que falta: nada se troca, e só o que veio do molde ganha ficha. Havendo regras nela, as do molde, que são de outro jogo, não entram."""
    folder = place(name, where)
    named = with_card(folder)                               # antes de trazer qualquer coisa: o que entra sem ficha, na vez seguinte, parece da pessoa
    without = ("regras/jogo.lua", "testes/jogo.lua") if list(folder.glob("regras/*.lua")) else ()
    ours = folder.resolve().is_relative_to(ROOT)
    for mold in reversed(KINDS[kind]):                      # o de cima primeiro: o que ele traz vale mais
        copy(mold, folder, name, ours, without)
    cards = [*mold_art(folder, name, kind, ours), *mold_sounds(folder, kind, ours)]
    file = folder / "fichas.toml"
    if not file.exists():
        file.write_text("# De quem é cada imagem e cada som: vai nos créditos do pacote exportado.\n", encoding="utf-8")
    text = file.read_text(encoding="utf-8")
    if fresh := [card(*fields) for fields in cards if fields[0] not in named]:
        file.write_text(text.rstrip("\n") + "\n\n" * bool(text.strip()) + "\n".join(fresh), encoding="utf-8")
    return folder


def bring(source, target):
    """Se o arquivo faltava e veio."""
    if target.exists():
        return False
    target.parent.mkdir(exist_ok=True)
    shutil.copyfile(source, target)
    return True


def mold_art(folder, name, kind, ours):
    """Pinta a arte do molde numa pasta à parte e traz só a que falta. Devolve as fichas do que veio."""
    with tempfile.TemporaryDirectory() as apart:
        apart = Path(apart)
        for mold in reversed(KINDS[kind]):
            copy(mold, apart, name)
        for file in PAINTED[kind]:
            (apart / "arte" / file).write_bytes(arte_2d.PICTURES[file]().png())
        subprocess.run([sys.executable, "-B", apart / "arte/pintar.py"], check=True, timeout=120)
        came = [file.name for file in sorted((apart / "arte").glob("*.png")) if bring(file, folder / "arte" / file.name)]
    painter = f"{folder.resolve().relative_to(ROOT).as_posix()}/arte/pintar.py" if ours else ""
    return [(f"arte/{file}", "Colaboradores do Ateliê", ("ferramentas/arte_2d.py" if file in PAINTED[kind] else painter) if ours else SITE, "CC0-1.0", "imagem do jogo") for file in came]


def mold_sounds(folder, kind, ours):
    known = {one["nome"]: one for one in tomllib.loads((ROOT / "arte/fichas.toml").read_text(encoding="utf-8"))["arquivo"]}
    for sound in SOUNDS[kind]:
        if bring(ROOT / f"arte/sons/{sound}.wav", folder / f"som/{sound}.wav"):
            one = known[f"sons/{sound}.wav"]
            yield f"som/{sound}.wav", one["autor"], one["origem"] if ours else SITE, one["licenca"], one["para"]


def kind_of(folder):
    """De mesa, de ação, ou None se não é uma demo. Quem diz é o que a demo chama, e não o que está em comum/: assim se sabe também o que falta ali."""
    def calls(what, pattern):
        return any(what in file.read_text(encoding="utf-8") for file in folder.glob(pattern))
    if (folder / "comum/mesa.lua").exists() or calls('incluir("comum/mesa.lua")', "scripts/**/*.lua"):
        return "mesa"
    return "acao" if (folder / "comum").is_dir() or calls('"comum/', "cenas/*.toml") else None


def shared(folder):
    """Os arquivos de comum/ de uma demo: onde cada um fica nela, e o do molde."""
    return {folder / source.relative_to(MOLDS / mold): source for mold in KINDS[kind_of(folder)] for source in sources(mold) if source.parent.name == "comum"}


def body(file):
    """O texto sem o aviso de licença, que um projeto de fora não tem."""
    return "\n".join(line for line in file.read_text(encoding="utf-8").splitlines() if "SPDX-License-Identifier" not in line).strip()


def refresh(folder):
    """Põe em comum/ os arquivos do molde, e devolve o que fez, uma linha por arquivo. O que era diferente fica ao lado, com .antes no nome: pode ter edição da pessoa."""
    if not kind_of(folder):
        raise Problem(f"{folder} não é uma demo: não tem a pasta comum/, e nenhuma cena a usa")
    done = []
    for target, source in shared(folder).items():
        if target.exists() and body(target) == body(source):
            continue
        if target.exists():
            kept, number = target.with_name(target.name + BEFORE), 2
            while kept.exists():
                kept, number = target.with_name(f"{target.name}{BEFORE}-{number}"), number + 1
            target.rename(kept)
            done.append(f"{target}: trocado pelo do molde; o anterior ficou em {kept.name}")
        else:
            done.append(f"{target}: faltava, e foi posto")
        target.parent.mkdir(exist_ok=True)
        target.write_text(written(source, "", folder.resolve().is_relative_to(ROOT)), encoding="utf-8")
    return done


def with_card(folder):
    """Os nomes que fichas.toml diz de quem são. Sem o arquivo, nenhum."""
    file = folder / "fichas.toml"
    try:
        return {card.get("nome") for card in tomllib.loads(file.read_text(encoding="utf-8")).get("arquivo", [])} if file.exists() else set()
    except (tomllib.TOMLDecodeError, UnicodeDecodeError) as problem:
        raise Problem(f"{file} não é um TOML certo: {problem}. Nada mudou na pasta: conserte e rode de novo") from None


def without_card(folder):
    """As imagens e os sons da pasta que fichas.toml não diz de quem são."""
    named = with_card(folder)
    return [name for file in sorted(folder.rglob("*")) if file.suffix in MEDIA and (name := file.relative_to(folder).as_posix()) not in named]


def main(args):
    asked = argparse.ArgumentParser(description="Cria a pasta de um jogo novo, que já roda sem edição.")
    asked.add_argument("nome", nargs="?")
    kind = asked.add_mutually_exclusive_group(required=True)
    kind.add_argument("--2d", dest="flat", action="store_true", help="um jogo 2D vazio, com um personagem que anda; o 3D ainda não existe")
    kind.add_argument("--demo", choices=sorted(KINDS), help="uma demo inteira: de mesa, como damas e truco, ou de ação, como o das raquetes")
    kind.add_argument("--comum", metavar="PASTA", type=Path, nargs="+", help="põe de novo em cada demo os arquivos de comum/")
    asked.add_argument("--em", default=".", help="onde a pasta nasce")
    asked.add_argument("--nova", action="store_true", help="recusa a pasta que já existe, também com --demo")
    chosen = asked.parse_args(args)
    if chosen.comum:
        for folder in chosen.comum:
            if len(chosen.comum) == 1 or kind_of(folder):   # em demos/*/ há as que ainda só têm regras
                print("\n".join(refresh(folder)) or f"{folder}: comum/ já era igual ao molde")
        return 0
    if not chosen.nome:
        asked.error("falta o nome do jogo")
    if chosen.nova:
        refuse_old(place(chosen.nome, chosen.em))
    folder = create_demo(chosen.nome, chosen.em, chosen.demo) if chosen.demo else create(chosen.nome, chosen.em)
    if not (folder / "regras/jogo.lua").exists() and chosen.demo:
        print("As regras que já havia ficaram. Falta scripts/jogo.lua usar as suas, no lugar das do molde: docs/demos.md diz como.")
    if chosen.demo and (lacking := without_card(folder)):
        print(f"Falta dizer em fichas.toml de quem é: {', '.join(lacking)}. Já estavam na pasta, e só você sabe.")
    print(f"{folder} pronto. Para jogar{'' if INSTALLED else ', na pasta do Ateliê'}:\n    {'atelie-jogar' if INSTALLED else 'build/jogador/jogador'} {shlex.quote(str(folder))}")
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main(sys.argv[1:]))
    except Problem as problem:
        sys.exit(str(problem))
    except (OSError, subprocess.SubprocessError) as problem:
        sys.exit(f"não consegui criar o jogo: {problem}")
