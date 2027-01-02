# SPDX-License-Identifier: MIT
"""Monta a coleção: junta num projeto só os jogos de mesa das outras demos, lidos como estão, atrás de uma estante.

    python3 demos/colecao-de-mesa/montar.py PASTA      a pasta não pode existir

Cada jogo vai para uma pasta com o nome dele. Os caminhos, as chaves dos textos e os nomes das telas ganham esse nome na frente, e cada um guarda a partida
nos seus espaços. Quem faz a parte do meio do jogo é comum/parte.lua. Jogo novo: uma linha em GAMES, outra em JOGOS de scripts/estante.lua,
o cartão dele em telas/estante.tela.toml e em arte/pintar.py, e a entrada em ENTER de testes/percursos.py.
"""
import re
import shutil
import sys
import tomllib
from pathlib import Path

HERE = Path(__file__).resolve().parent
DEMOS = HERE.parent
GAMES = {"velha": "jogo-da-velha", "damas": "damas", "xadrez": "xadrez", "domino": "domino"}   # o nome aqui dentro, e a pasta da demo
FOLDERS = ("arte", "cenas", "comum", "partidas", "regras", "scripts")
OWN = ("projeto.toml", "cenas", "comum", "scripts", "telas", "idiomas")
WRAPPED = ("abrir_tela", "fechar_tela", "criar_tela", "mudar_na_tela", "ler_da_tela", "por_na_tela", "guardar", "recuperar", "fechar_jogo")
QUIT = {"pt-BR": "Voltar à estante", "en": "Back to the shelf"}


def rename(text, name, keys):
    """Os caminhos e as chaves escritos entre aspas, com o nome do jogo na frente. Um campo, como "menu.escolhas", parece chave, e não está em `keys`."""
    def key(found):
        at, word = found.groups()
        return f'"{at}{name}_{word}' if any(one.startswith(word) for one in keys) else found[0]  # só o começo dela, quando o jogo junta o resto
    return re.sub(r'"(@?)([a-z_]+\.[a-z_0-9]*)', key, re.sub(rf'"({"|".join(FOLDERS)})/', rf'"{name}/\1/', text))


def script(text, name, slot):
    """Tudo entra na primeira linha e depois da última: o número de cada linha, que aparece nos erros, continua o da demo."""
    first, rest = text.split("\n", 1)
    if not first.startswith("--"):
        raise SystemExit(f"{name}: um script sem a licença na primeira linha")
    head = f'local parte = incluir("comum/parte.lua")("{name}", {slot}); local {", ".join(WRAPPED)} = {", ".join("parte." + one for one in WRAPPED)}  {first}'
    tail = "\nacionou = parte.acionou(acionou)\n" if re.search(r"^function acionou\(", rest, re.M) else ""
    return head + "\n" + rest + tail


def language(text, name, code):
    """As chaves do jogo, sem o cabeçalho; e Sair, que aqui volta à estante."""
    lines = [f"{name}_{line}" for line in text.splitlines() if re.match(r"[a-z_]+\.[a-z_]", line)]
    return "\n".join(f'{name}_menu.sair = "{QUIT[code]}"' if line.startswith(f"{name}_menu.sair ") else line for line in lines) + "\n"


def credits(text, name):
    return [re.sub(r'^nome = "arte/', f'nome = "{name}/arte/', part, flags=re.M).strip() for part in text.split("[[arquivo]]")[1:]]


def build(target):
    target.mkdir(parents=True)
    for one in OWN:
        source = HERE / one
        (shutil.copytree if source.is_dir() else shutil.copy)(source, target / one)
    (target / "arte").mkdir()
    (target / "som").mkdir()
    for image in (HERE / "arte").glob("*.png"):
        shutil.copy(image, target / "arte")
    parts = (HERE / "fichas.toml").read_text("utf-8").split("[[arquivo]]")
    sheets = {tomllib.loads(part)["nome"]: part.strip() for part in parts[1:]}
    for index, (name, folder) in enumerate(GAMES.items(), 1):
        source = DEMOS / folder
        keys = set(re.findall(r"^([a-z_]+\.[a-z_0-9]+) =", (source / "idiomas/pt-BR.idioma.toml").read_text("utf-8"), re.M))
        for file in sorted(source.rglob("*")):
            part = file.relative_to(source)
            if not file.is_file() or part.parts[0] not in FOLDERS + ("telas",) or file.suffix == ".py":
                continue
            to = target / "telas" / f"{name}-{file.name}" if part.parts[0] == "telas" else target / name / part
            to.parent.mkdir(parents=True, exist_ok=True)
            if file.suffix not in (".lua", ".toml"):
                shutil.copy(file, to)
                continue
            text = rename(file.read_text("utf-8"), name, keys)
            to.write_text(script(text, name, index * 10) if file.suffix == ".lua" and part.parts[0] in ("comum", "scripts") else text, "utf-8")
        for file in sorted((source / "som").glob("*")):
            to = target / "som" / file.name
            if to.exists() and to.read_bytes() != file.read_bytes():
                raise SystemExit(f"{folder}: som/{file.name} é outro som em outro jogo")
            shutil.copy(file, to)
        for code in QUIT:
            with (target / f"idiomas/{code}.idioma.toml").open("a", encoding="utf-8") as out:
                out.write(language((source / f"idiomas/{code}.idioma.toml").read_text("utf-8"), name, code).replace("partidas/abrir.txt", f"{name}/partidas/abrir.txt"))
        for sheet in credits((source / "fichas.toml").read_text("utf-8"), name):
            sheets.setdefault(tomllib.loads(sheet)["nome"], sheet)
    (target / "fichas.toml").write_text(parts[0] + "\n\n".join("[[arquivo]]\n" + one for one in sheets.values()) + "\n", "utf-8")


if __name__ == "__main__":
    if len(sys.argv) != 2 or Path(sys.argv[1]).exists():
        raise SystemExit(__doc__)
    build(Path(sys.argv[1]))
    print(f"coleção montada em {sys.argv[1]}")
