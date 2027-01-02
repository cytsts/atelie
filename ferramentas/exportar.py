#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Faz o pacote de um jogo para Linux, que abre em outro computador, sem o Ateliê: um .tar.gz, que se descompacta, ou um .deb ou .rpm, que se instala.

    exportar.py PROGRAMA [PASTA]     PROGRAMA já compilado, como build/imagens/imagens; PASTA é a do jogo, e o programa a recebe como primeiro parâmetro
    exportar.py PASTA --tipo deb     um projeto 2D, com o jogador do Ateliê

O mesmo programa e a mesma pasta dão o mesmo pacote, byte a byte. Como usar: docs/exportar.md
"""
import argparse
import itertools
import os
import re
import sys
import unicodedata
from pathlib import Path, PurePosixPath

import conferir
import extensao
import pacote
from comum import INSTALLED, LETTERS, MEDIA, ROOT, Problem, read_toml
from pacote import tool

# O que o motor procura ao lado do programa. Shaders/ fica de fora: é o texto das sombras, e o motor só lê as compiladas.
BESIDE = ("CompiledShaders", "CompiledMaterials", "Textures", "Meshes", "Fonts", "Animation", "Audio", "GPUCfg", "Scripts", "gpu.data", "PathStatement.txt")
# Sem isto o motor não abre. O programa que usa o motor se reconhece pelo nome da lista de pastas, que o strip não tira.
ENGINE = {"as sombras compiladas, em CompiledShaders": ("CompiledShaders/", ".spv"), "as letras, em Fonts": ("Fonts/", (".ttf", ".otf")), "PathStatement.txt": ("PathStatement.txt", ""),
          "gpu.data": ("gpu.data", ""), "GPUCfg": ("GPUCfg/", ".cfg")}
WRITTEN = ("Debug", "Logs", "PipelineCaches")               # onde ele escreve: vão vazias
SYSTEM = set(pacote.DEBIAN)                                   # as bibliotecas que não vão junto
DRAWN = ROOT / "ferramentas/icone-do-jogo.svg"              # o ícone de quem não trouxe o seu
PLAYER = ROOT / "build/jogador/jogador"                     # o programa de quem dá só a pasta do jogo
OUT = Path() if INSTALLED else ROOT / "out/pacotes"         # o Ateliê instalado não grava na pasta dele
NO_TEXT = ("domínio público", "CC0-1.0")                    # as que não pedem o texto da licença junto
LONGEST = 80                                                # letras do nome do jogo: ele vira nome de arquivo e título no menu

LAUNCHER = r"""#!/bin/sh
# Abre o jogo, de qualquer pasta. O que vier depois do nome vai para o programa. Antes, confere se este computador serve.
here=$(dirname "$(readlink -f "$0")")
loader=/lib64/ld-linux-x86-64.so.2
lacks=
lack() {{ lacks="$lacks
- $1"; }}
newest() {{ printf '%s\n' "$said" | sed -n "/weak version/d; s/.*version .$1\([0-9.]*\)' not found.*/\1/p" | sort -V | tail -n 1; }}

if [ "$(uname -m)" != x86_64 ] || [ ! -e "$loader" ]; then
  lack "um Linux de 64 bits, para Intel ou AMD, com glibc"
else
  grep -qw avx2 /proc/cpuinfo || lack "um processador com AVX2"
  # Quem diz o que falta é o carregador do sistema, o mesmo que abriria o programa. Aqui ele só olha. Sem uma "weak version" o programa abre assim mesmo.
  said=$(LC_ALL=C LD_TRACE_LOADED_OBJECTS=1 "$loader" "$here/programa/{program}" 2>&1)
  version=$(newest GLIBC_)
  [ -z "$version" ] || lack "glibc $version ou mais nova: o Linux daqui é mais velho do que o jogo pede"
  for kind in GLIBCXX_ CXXABI_; do
    version=$(newest $kind)
    [ -z "$version" ] || lack "a biblioteca do C++ (libstdc++) com $kind$version ou mais nova"
  done
  for library in $(printf '%s\n' "$said" | sed -n 's/^[[:space:]]*\([^ ]*\) => not found.*/\1/p' | sort -u); do
    lack "a biblioteca $library"
  done
fi
if [ -n "$lacks" ]; then
  text="O jogo não abre neste computador. Falta:$lacks"
  printf '%s\n' "$text" >&2
  if [ -n "$DISPLAY$WAYLAND_DISPLAY" ]; then
    if command -v zenity >/dev/null; then zenity --error --no-markup --text="$text" 2>/dev/null
    elif command -v kdialog >/dev/null; then kdialog --error "$text" 2>/dev/null
    fi
  fi
  exit 1
fi
exec "$here/programa/{program}"{folder} "$@"
"""
DESKTOP = """[Desktop Entry]
Type=Application
Name={name}
Exec=sh -c "exec \\\\"\\\\$(dirname \\\\"\\\\$1\\\\")/jogar\\\\"" sh %k
Icon={slug}
Categories=Game;
Terminal=false
"""
MENU = """#!/bin/sh
# Põe o jogo no menu de aplicativos, apontando para esta pasta. Mudou a pasta de lugar? Rode de novo.
here=$(dirname "$(readlink -f "$0")")
case $here in *[\\"\\\\\\$\\`\\%\\|\\&]*) echo "mude a pasta para um caminho sem aspas, barra invertida, \\$, %, | nem &" >&2; exit 1 ;; esac
menu=${{XDG_DATA_HOME:-$HOME/.local/share}}/applications
mkdir -p "$menu"
sed "s|^Exec=.*|Exec=\\"$here/jogar\\"|; s|^Icon=.*|Icon=$here/{icon}|" "$here/{slug}.desktop" > "$menu/{slug}.desktop"
echo "no menu. Para tirar: rm '$menu/{slug}.desktop'"
"""
README = """{name}

Para jogar, abra o arquivo "jogar". Para ter o jogo no menu, rode "por-no-menu.sh" uma vez.

Abriu um texto em vez do jogo? O GNOME faz isso. Clique no arquivo com o botão direito e escolha "Executar como um programa", ou abra um
terminal nesta pasta e escreva:

    ./jogar

Se faltar alguma coisa no computador, ele diz o quê.

Precisa de Linux de 64 bits com glibc {glibc} ou mais nova, processador com AVX2 e placa de vídeo com Vulkan 1.1.
Do sistema, o programa usa: {system}.

De quem é cada peça: CREDITOS.txt. O texto de cada licença: pasta licencas.
"""


def slug(name):
    plain = unicodedata.normalize("NFKD", name.casefold()).encode("ascii", "ignore").decode()
    return re.sub(r"[^a-z0-9]+", "-", plain).strip("-")


def needs(path):
    """As bibliotecas que um programa pede, as pastas em que ele as procura e a glibc mais velha em que ele abre."""
    dynamic, versions = tool("readelf", "-dW", str(path)), tool("readelf", "-VW", str(path))
    places = [place for found in re.findall(r"\((?:RPATH|RUNPATH)\).*\[(.*)\]", dynamic) for place in found.split(":") if place]
    glibc = max((tuple(map(int, found.split("."))) for found in re.findall(r"\bGLIBC_(\d+(?:\.\d+)+)", versions)), default=(2, 0))
    return re.findall(r"\(NEEDED\).*\[(.*)\]", dynamic), places, glibc


def libraries(program):
    """Nome -> arquivo das que não são do sistema, com as que elas pedem; as do sistema que alguém pede; e a glibc que serve a todos."""
    found = dict(re.findall(r"^\s*(\S+) => (/.*) \(0x", tool("ldd", str(program)), re.M))
    carried, system, glibc, queue = {}, set(), (0,), [program]
    while queue:
        wanted, places, version = needs(queue.pop())
        glibc = max(glibc, version)
        system |= SYSTEM & set(wanted)
        for name in sorted(set(wanted) - SYSTEM - set(carried)):
            if name not in found:
                raise Problem(f"não achei a biblioteca {name}, que o programa pede")
            carried[name] = Path(found[name])
            queue.append(carried[name])
    places = needs(program)[1]
    if any(not place.startswith("$ORIGIN") for place in places):
        raise Problem(f"o programa procura bibliotecas numa pasta desta máquina: {':'.join(places)}")
    if carried and "$ORIGIN/lib" not in places:
        raise Problem(f"{', '.join(carried)} não é do sistema, e o programa não a procura em $ORIGIN/lib: ligue-o com atelie_program, ou junte a biblioteca a ele")
    return carried, sorted(system), ".".join(map(str, glibc))


def own(folder, name, says):
    """A única porta para ler o que veio com o jogo: um arquivo comum de dentro da pasta. Um projeto baixado não pode pôr no pacote um arquivo desta máquina."""
    path, parts = Path(folder), Path(name).parts
    if Path(name).is_absolute() or ".." in parts or "\0" in str(name):
        raise Problem(f"{says}: '{name}' sai da pasta; diga o caminho a partir dela, sem '..'")
    if any(part.startswith(".") for part in parts):
        raise Problem(f"{says}: '{name}' tem parte que começa com ponto, e isso nunca vai no pacote")
    for part in parts:
        path /= part
        if path.is_symlink():
            raise Problem(f"{says}: '{name}' passa por um atalho: ponha o arquivo de verdade na pasta")
    if not path.is_file():
        raise Problem(f"{says}: '{name}' não existe, ou não é um arquivo comum")
    return path


def read(folder, name):
    """Um .toml da pasta. Ele pode ter sido escrito por qualquer um: o que vier errado vira frase."""
    try:
        return read_toml(own(folder, name, name))
    except (ValueError, RecursionError) as problem:
        raise Problem(f"{name}: não se lê: {problem}") from None


def project_name(game):
    """O nome que o jogo tem no projeto.toml dele (docs/projeto.md), ou vazio se não há esse arquivo."""
    if not (game / "projeto.toml").exists():
        return ""
    project = read(game, "projeto.toml").get("projeto")
    name = project.get("nome") if isinstance(project, dict) else None
    if not isinstance(name, str) or not name.strip():
        raise Problem("projeto.toml: falta o nome do jogo, em [projeto]. Escreva-o lá, ou diga com --nome")
    return name


def named(name):
    """O nome do jogo, conferido, e o que ele vira em nome de arquivo."""
    short = slug(name)
    if not short or "\\" in name or any(unicodedata.category(letter) in ("Cc", "Zl", "Zp") for letter in name):
        raise Problem("o nome do jogo precisa de ao menos uma letra ou número, numa linha só, sem barra invertida nem caractere de controle")
    if max(len(name), len(short)) > LONGEST:
        raise Problem(f"o nome do jogo tem {max(len(name), len(short))} letras, e cabem {LONGEST}")
    return name, short


def listed(folder, name, key):
    """As tabelas [[key]] de um .toml da pasta."""
    found = read(folder, name).get(key)
    if not found or not isinstance(found, list) or not all(isinstance(entry, dict) for entry in found):
        raise Problem(f"{name}: falta [[{key}]], um para cada um")
    return found


def declared(root):
    """As peças de licencas.toml, com cada campo do tipo certo."""
    found = listed(root, "licencas.toml", "peca")
    for piece in found:
        label = f"licencas.toml: {piece.get('nome', 'peça sem nome')}"
        for field in ("nome", "licenca", "entra", "origem", "para", "situacao", "pasta", "arquivo", "simbolo"):
            if not isinstance(piece.get(field, ""), str):
                raise Problem(f"{label}: '{field}' é um texto entre aspas")
        texts = piece.get("texto", [])
        if not isinstance(texts, (str, list)) or not all(isinstance(name, str) for name in texts):
            raise Problem(f"{label}: 'texto' é um arquivo ou uma lista deles")
        try:
            re.compile(piece.get("simbolo", ""))
        except re.error as problem:
            raise Problem(f"{label}: 'simbolo' não se lê: {problem}") from None
    if problems := conferir.check_pieces(root):
        raise Problem("licencas.toml: " + "; ".join(problems))
    return found


def notice(path):
    """O texto de uma licença: o arquivo todo ou, num cabeçalho de C, os comentários que falam dela."""
    text = path.read_text(encoding="utf-8", errors="replace")
    if path.suffix != ".h":
        return text.strip()
    comments = re.findall(r"/\*.*?\*/|(?:^[ \t]*//[^\n]*\n)+", text, re.S | re.M)
    return "\n\n".join(part.strip() for part in comments if re.search("copyright", part, re.I) and re.search("permission|as.is", part, re.I))


def covers(piece, root, inside):
    """Os arquivos do pacote que são esta peça: ao lado do programa, pelo nome; na pasta do jogo, só o que está no caminho que ele escreveu."""
    wanted = piece.get("arquivo")
    return {part for part in inside if wanted and (part.startswith("programa/") and PurePosixPath(part).name == wanted or root != ROOT and part == f"dados/{PurePosixPath(wanted)}")}


def one_line(text):
    """O que vem de um .toml pode ter várias linhas, e nos créditos uma delas pareceria outra peça."""
    return " ".join(text.split())


def with_text(piece, root):
    """A peça, pronta para os créditos, e o texto da licença dela."""
    files = piece.get("texto", [])
    texts = [notice(own(root, name, f"o texto da licença de {piece['nome']}")) for name in ([files] if isinstance(files, str) else files)]
    if not all(texts) or not texts and piece["entra"] in ("dentro", "letra") and piece["licenca"] not in NO_TEXT:
        raise Problem(f"{piece['nome']}: falta 'texto', o arquivo com a licença, em licencas.toml")
    return {**piece, **{field: one_line(piece[field]) for field in ("nome", "origem", "para")}}, "\n\n".join(texts)


def pieces(program, inside, game, reader="nm"):
    """As peças de fora que vão neste pacote, cada uma com o texto da licença, e os arquivos que são delas. As nossas se reconhecem no programa; as do jogo, ele as declara."""
    try:
        symbols = tool(reader, "-C", str(program))
    except Problem:
        symbols = ""
    if "no symbols" in symbols or not symbols.strip():
        symbols = None
        print("aviso: o programa veio sem os nomes das funções (strip), e não dá para saber que peças há nele: vão os créditos de todas")
    chosen, known = [], set()
    for root in (ROOT, game):
        if not root or not (root / "licencas.toml").is_file():
            continue
        for piece in declared(root):
            state = piece.get("situacao", "planejado" if root == ROOT else "em uso")
            if piece["entra"] == "ao lado" or state != "em uso":
                continue
            covered = covers(piece, root, inside)
            if "arquivo" in piece and not covered:
                continue
            if "simbolo" in piece and symbols is not None and not re.search(piece["simbolo"], symbols):
                continue
            chosen.append(with_text(piece, root))
            known |= covered
    return chosen, known


def cards(game, inside):
    """As fichas dos fichas.toml do jogo: o nome de cada arquivo no pacote -> autor, origem, licença e para que serve."""
    found = {}
    for part in sorted(inside):
        if not part.startswith("dados/") or PurePosixPath(part).name != "fichas.toml":
            continue
        where = part.removeprefix("dados/")
        for entry in listed(game, where, "arquivo"):
            fields = {field: entry.get(field) for field in ("nome", "autor", "origem", "licenca", "para")}
            label = f"{where}: {fields['nome'] or 'ficha sem nome'}"
            if lacks := [field for field, value in fields.items() if not isinstance(value, str) or not value.strip()]:
                raise Problem(f"{label}: falta {', '.join(lacks)}, entre aspas")
            # Só conta o que já está no pacote: assim a ficha não consegue apontar para fora da pasta.
            target = (PurePosixPath(part).parent / fields["nome"]).as_posix()
            if target not in inside:
                print(f"aviso: {label}: esse arquivo não está no pacote, e a ficha ficou fora dos créditos")
                continue
            kind = "letra" if target.lower().endswith(LETTERS) else "arte"
            if fields["licenca"] not in conferir.ALLOWED[kind]:
                raise Problem(f"{label}: a licença {fields['licenca']} não pode entrar como '{kind}'")
            if target in found:
                raise Problem(f"{label}: tem duas fichas")
            found[target] = {field: one_line(value) for field, value in fields.items()}
    return found


def licensed(program, inside, game, icon, reader="nm"):
    """As peças de fora e as fichas do jogo, depois de recusar a letra e a biblioteca sem licença dita e de avisar da arte sem ficha."""
    (chosen, known), carded = pieces(program, inside, game, reader), cards(game, inside)
    known |= {part for part, card in carded.items() if part.lower().endswith(LETTERS) and card["licenca"] in NO_TEXT}
    for part in sorted(inside):
        if (part.startswith("programa/lib/") or part.lower().endswith(LETTERS)) and part not in known:
            named = part.removeprefix("dados/") if part.startswith("dados/") else PurePosixPath(part).name
            raise Problem(f"{named} vai no pacote e ninguém disse a licença: ponha em licencas.toml uma peça com arquivo = \"{named}\"")
    credited, shown = {inside[part] for part in carded}, {path: part for part, path in inside.items() if part.startswith("dados/")}
    for path, part in {icon: f"o ícone {icon.name}", **shown}.items():
        if path != DRAWN and path.name.lower().endswith(MEDIA) and path not in credited and part not in known:
            print(f"aviso: {part} não tem ficha, e os créditos não dizem de quem é: ponha autor, origem e licença num fichas.toml")
    return chosen, carded


def credits(name, chosen, carded):
    kinds = {"dentro": "Dentro do programa", "letra": "Letras", "arte": "Arte e som", "texto": "Textos"}
    lines = [f"Créditos de {name}", "", "Feito com o Ateliê, editor e motor abertos, de licença MIT: https://github.com/cytsts/atelie"]
    for kind, title in kinds.items():
        some = [piece for piece, _text in chosen if piece["entra"] == kind]
        made = [(part, card) for part, card in carded.items() if kind == ("letra" if part.lower().endswith(LETTERS) else "arte")]
        lines += ["", title, ""] * bool(some or made) + [f"- {piece['nome']}: {piece['para']}. Licença {piece['licenca']}. {piece['origem']}" for piece in some]
        lines += [f"- {one_line(part.removeprefix('dados/'))}: {card['para']}. De {card['autor']}. Licença {card['licenca']}. {card['origem']}" for part, card in made]
    return "\n".join(lines) + "\n"


def tree(folder, inside):
    """Os arquivos de uma pasta, com o nome que terão no pacote. O que começa com ponto fica de fora."""
    found = {}
    for path in sorted(folder.rglob("*")):
        part = path.relative_to(folder)
        if any(piece.startswith(".") or piece == "__pycache__" for piece in part.parts):
            continue
        if path.is_symlink() or path.is_file():
            found[f"{inside}/{part.as_posix()}"] = own(folder, part, folder.name)
    return found


def rights(credited, chosen):
    """Os créditos e, depois deles, o texto de cada licença, num arquivo só: é o que um pacote instalado deixa em /usr/share/doc."""
    texts = [("Ateliê", (ROOT / "LICENSE").read_text(encoding="utf-8"))] + [(piece["nome"], text) for piece, text in chosen if text]
    return credited + "".join(f"\n{'-' * 80}\n{name}\n\n{text.strip()}\n" for name, text in texts)


def installed(name, short, version, entries, icon, rights_text, libraries_asked, programs):
    """O mesmo jogo, arrumado para se instalar. O nome do pacote começa com jogo-, para um jogo chamado Vim não tomar o lugar do vim."""
    package = f"jogo-{short}"
    beside = {"por-no-menu.sh", f"{short}.desktop", "LEIA-ME.txt", f"icone{icon.suffix}"}  # quem faz isto é o sistema
    inside = {part: entry for part, entry in entries.items() if part not in beside and entry[0] is not None}  # sem as pastas em que o motor escreve, ele usa a da pessoa
    return pacote.Package(package, version, name, f"{name}, um jogo feito com o Ateliê.", f"Quem fez {name}", "LicenseRef-Jogo", "Game", (icon.suffix, icon.read_bytes()), rights_text,
                          {*libraries_asked, *(("libvulkan.so.1",) if "programa/PathStatement.txt" in inside else ())}, pacote.versions(programs), inside, {package: f'exec /usr/lib/{package}/jogar "$@"'})


def export(program, game=None, name="", icon=None, out=OUT, kind="tar", version="1.0"):
    """Faz o pacote e devolve onde ele ficou."""
    program, game, asked = Path(program).resolve(), Path(game).resolve() if game else None, game and os.path.abspath(game)
    icon = Path(os.path.abspath(icon)) if icon else DRAWN
    if not program.is_file():
        raise Problem(f"não achei o programa {program.name}: compile antes")
    if game and not game.is_dir():
        raise Problem(f"não achei a pasta do jogo: {game.name}")
    if game and Path(out).resolve().is_relative_to(game):
        raise Problem("o pacote ficaria dentro da pasta do jogo, e iria junto no próximo: escolha outro lugar com --para")
    name, short = named(name or game and project_name(game) or program.name)
    if icon.suffix not in (".svg", ".png"):
        raise Problem("o ícone é um arquivo .png ou .svg")
    if game and icon.is_relative_to(asked):
        icon = own(game, icon.relative_to(asked), "o ícone")
    else:
        own(icon.parent, icon.name, "o ícone")

    carried, system, glibc = libraries(program)
    inside = {f"programa/{program.name}": program, f"icone{icon.suffix}": icon}
    for part in BESIDE:
        path = program.parent / part
        if path.is_symlink():
            own(program.parent, part, "ao lado do programa")
        inside |= tree(path, f"programa/{part}") if path.is_dir() else {f"programa/{part}": path} if path.is_file() else {}
    if b"PathStatement.txt" in program.read_bytes():
        if lacks := [what for what, (start, end) in ENGINE.items() if not any(part.startswith(f"programa/{start}") and part.endswith(end) for part in inside)]:
            raise Problem(f"ao lado do programa falta: {'; '.join(lacks)}. Ele foi copiado sozinho? Use o que está na pasta em que foi compilado")
    inside |= {f"programa/lib/{library}": path for library, path in carried.items()}
    if game:
        inside |= tree(game, "dados")

    accepted = extensao.carried(inside, program)            # as em C++ são parte do jogo, e o sim delas vai ao lado do programa
    native = [path for part, path in inside.items() if part.startswith("dados/extensoes/") and part.endswith(".so")]
    for path in native:
        wanted, places, least = needs(path)
        if places:
            raise Problem(f"a extensão {path.name} procura bibliotecas em {', '.join(places)} (RUNPATH), e o jogador não a carrega: compile sem isso")
        if strange := sorted(set(wanted) - SYSTEM):
            raise Problem(f"a extensão {path.name} pede {', '.join(strange)}, que não é do sistema: junte a biblioteca a ela")
        glibc = ".".join(map(str, max(least, tuple(map(int, glibc.split("."))))))

    chosen, carded = licensed(program, inside, game, icon)
    entries = {part: (path.read_bytes(), part == f"programa/{program.name}") for part, path in inside.items()}
    if (program.parent / "PathStatement.txt").is_file():
        entries |= {f"programa/{part}": (None, False) for part in WRITTEN}
    texts = {
        "jogar": LAUNCHER.format(program=program.name, folder=' "$here/dados"' if game else ""),
        "por-no-menu.sh": MENU.format(slug=short, icon=f"icone{icon.suffix}"),
        f"{short}.desktop": DESKTOP.format(name=name, slug=short),
        "LEIA-ME.txt": README.format(name=name, glibc=glibc, system=", ".join(system)),
        "CREDITOS.txt": credits(name, chosen, carded),
        "licencas/atelie.txt": (ROOT / "LICENSE").read_text(encoding="utf-8"),
    }
    if accepted:
        texts[f"programa/{extensao.LIST}"] = accepted
    for piece, text in chosen:
        if text:
            base = slug(piece["nome"]) or "peca"            # nomes iguais, ou que só mudam no acento, não gravam um por cima do outro
            free = next(name for name in itertools.chain([base], (f"{base}-{number}" for number in itertools.count(2))) if f"licencas/{name}.txt" not in texts)
            texts[f"licencas/{free}.txt"] = f"{piece['nome']}\n{piece['origem']}\n{piece['licenca']}\n\n{text}\n"
    entries |= {part: (text.encode(), part in ("jogar", "por-no-menu.sh")) for part, text in texts.items()}

    for part, (data, _runs) in sorted(entries.items()):
        if data and any(str(place).encode() in data for place in (ROOT, Path.home()) if len(str(place)) > 1):
            print(f"aviso: {part} traz escrito um caminho desta máquina")
    if kind == "tar":
        target = Path(out).resolve() / f"{short}-linux-x86_64.tar.gz"
        pacote.pack(target, short, entries)
    else:
        package = installed(name, short, version, entries, icon, rights(texts["CREDITOS.txt"], chosen), system, [program, *carried.values(), *native])
        target, entries = pacote.write(package, kind, out), package.files()
    print(f"{target}\n  {target.stat().st_size / 1e6:.1f} MB, {len(entries)} arquivos e pastas; {len(chosen)} peças de fora nos créditos")
    print(f"  pede glibc {glibc} ou mais nova e, do sistema: {', '.join(system)}")
    print(f"  leva junto: {', '.join(carried) or 'nenhuma biblioteca'}")
    return target


def main(args):
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("programa", help="o programa compilado; se for a pasta de um jogo, vai com o jogador")
    parser.add_argument("pasta", nargs="?")
    parser.add_argument("--nome", default="", help="o nome do jogo, como aparece no menu; sem ele, é o do projeto.toml da PASTA ou, sem esse arquivo, o do programa")
    parser.add_argument("--icone", help=".png ou .svg; sem ele, vai o do Ateliê")
    parser.add_argument("--para", default=OUT, help="onde pôr o pacote; sem ele, out/pacotes, ou a pasta em que se está, com o Ateliê instalado")
    parser.add_argument("--tipo", choices=("tar", *pacote.KINDS), default="tar", help="tar, que se descompacta; deb, para Debian, Ubuntu e Mint; rpm, para Fedora e Red Hat")
    parser.add_argument("--versao", default="1.0", help="a versão do jogo no .deb e no .rpm: aumente-a para quem já instalou receber a nova")
    asked = parser.parse_args(args)
    if not asked.pasta and Path(asked.programa).is_dir():
        asked.programa, asked.pasta = PLAYER, asked.programa
    export(asked.programa, asked.pasta, asked.nome, asked.icone, asked.para, asked.tipo, asked.versao)
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main(sys.argv[1:]))
    except Problem as problem:
        sys.exit(f"erro: {problem}")
