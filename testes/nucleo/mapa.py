# SPDX-License-Identifier: MIT
"""O mapa de azulejos é TOML de verdade: o que a ferramenta aceita, o leitor do Python aceita, e lê a mesma coisa. E, pela ferramenta, mudar um
azulejo muda uma linha do arquivo."""
import difflib
import random
import shutil
import subprocess
import sys
import tempfile
import tomllib
from pathlib import Path

TOOL, HERE = Path(sys.argv[1]).resolve(), Path(__file__).resolve().parent
SAMPLE = (HERE / "ilha.mapa.toml").read_text(encoding="utf-8")
VALUES = ["1", "-1", "-0", "+2", "1e1", "2.0", "1.5", "true", "false", '""', '"lados"', '"um"', '"a\\tb\\u00e7"', "[]", "[1, 2,]", "[ 3 ]", "[-1, -1]", "[1.0]", '["a"]', "[1, -2]", "[16, 16]", "[0, 8]",
          "01", "'a'", '"a', "[1", "[1\n2]", "{}", "inf", "0x1F", "[,]", "[1,,2]", "--1", "[1] # fim", "1000000", '["cima", "baixo"]', '["y", "x"]', "[0.5, 1]", "[0, 0, 4, 4]", '"vila.mapa.toml"']
KEYS = ["y0.x0", "y0.x16", "y-1.x-16", "y7.x0", "y07.x0", "y0.x8", "y0", "y0.x0.z", "ordem", "nome", "visivel", "solido", "regra", "primeiro", "formato", "folha.colunas", "folha.azulejo", "cor", '"y0".x0', "y0 . x0", "fecha", "dano", "balcao", "marca", "encontros", "paralaxe", "area", "volta", "pai", "em", "chega", "olha"]
TABLES = ["[mapa]", "[camada.chao]", "[camada.nova]", "[terreno.grama]", "[terreno.areia]", "[camada]", "[camada.Chão]", '[camada."b"]', "[[camada]]", "[camada.a.b]", "[objetos]", "[azulejo.3]", "[azulejo.03]", "[regiao.1]", "[regioes]", "[passagem.porta]"]


def damaged(dice, text):
    """O mesmo texto com um valor, um campo ou uma tabela trocados, uma letra a mais ou uma linha fora do lugar."""
    lines = text.splitlines()
    for _ in range(dice.randint(1, 2)):
        at = dice.randrange(len(lines))
        kind = dice.randrange(6)
        if kind == 0 and "=" in lines[at]:
            lines[at] = lines[at].split("=")[0] + "= " + dice.choice(VALUES)
        elif kind == 1 and "=" in lines[at]:
            lines[at] = dice.choice(KEYS) + " =" + lines[at].split("=", 1)[1]
        elif kind == 2:
            lines.insert(at, dice.choice(TABLES))
        elif kind == 3:
            lines[at] += dice.choice([" ", "\t", "#", "]", '"', "=", ",", ".", "x", "é"])
        elif kind == 4:
            lines.insert(dice.randrange(len(lines)), lines[at])
        elif lines[at]:
            cut = dice.randrange(len(lines[at]))
            lines[at] = lines[at][:cut] + dice.choice(["", " ", "[", "\\", '"', "-", "0", "."]) + lines[at][cut + 1:]
    return "\n".join(lines) + "\n"


def meant(text):
    """O que o arquivo quer dizer, sem o que o Ateliê não escreve: o vazio do fim de uma fileira, a fileira vazia e o valor de sempre."""
    doc = tomllib.loads(text)
    for layer in [*doc.get("camada", {}).values(), *([doc["regioes"]] if "regioes" in doc else [])]:
        for row in [key for key in layer if key.startswith("y")]:
            for piece in list(layer[row]):
                tiles = [int(tile) for tile in layer[row][piece]]
                while tiles and tiles[-1] == -1:
                    tiles.pop()
                layer[row][piece] = tiles
                if not tiles:
                    del layer[row][piece]
            if not layer[row]:
                del layer[row]
    for layer in doc.get("camada", {}).values():
        layer.setdefault("ordem", 0)
        if layer.get("visivel") is True:
            del layer["visivel"]
        if layer.get("paralaxe") == [1, 1]:
            del layer["paralaxe"]
    for land in doc.get("terreno", {}).values():
        if land.get("solido") is False:
            del land["solido"]
    sides = ["cima", "direita", "baixo", "esquerda"]
    for rules in [*doc.get("terreno", {}).values(), *doc.get("azulejo", {}).values()]:
        rules["fecha"] = [side for side in sides if side in rules.get("fecha", [])]
        for name in ("fecha", "dano", "balcao", "escada"):
            if not rules.get(name):
                rules.pop(name, None)
    doc["azulejo"] = {tile: rules for tile, rules in doc.get("azulejo", {}).items() if rules}
    for zone in doc.get("regiao", {}).values():
        if not zone.get("encontros"):
            zone.pop("encontros", None)
    for door in doc.get("passagem", {}).values():
        if door.get("ate") == door["em"]:
            del door["ate"]
    doc["mapa"]["volta"] = [axis for axis in "xy" if axis in doc["mapa"].get("volta", [])]
    for name in ("azulejo", "regioes"):
        if not doc.get(name):
            doc.pop(name, None)
    sheet = doc["mapa"].setdefault("folha", {})
    for name, usual in (("azulejo", [16, 16]), ("colunas", 1), ("beira", 0), ("espaco", 0)):
        sheet.setdefault(name, usual)
    return doc


def one_line(folder):
    """O pronto quando da tarefa, pela ferramenta: um azulejo trocado é uma linha que sai e uma que entra."""
    file = Path(folder) / "ilha.mapa.toml"
    shutil.copy(HERE / "ilha.mapa.toml", file)
    done = subprocess.run([TOOL, "--fazer", file, 'pintar camada="cima" em=[12, 0] azulejo=71'], capture_output=True, text=True)
    assert done.returncode == 0, done.stdout + done.stderr
    moved = [line for line in difflib.unified_diff(SAMPLE.splitlines(), file.read_text(encoding="utf-8").splitlines(), lineterm="", n=0) if line[0] in "+-" and line[:3] not in ("+++", "---")]
    assert moved == ["-y0.x0 = [-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, 70]", "+y0.x0 = [-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, 71]"], moved
    refused = subprocess.run([TOOL, "--fazer", file, 'pintar camada="cima" em=[12, 0] azulejo=72', 'pintar camada="ceu" em=[0, 0] azulejo=1'], capture_output=True, text=True)
    assert refused.returncode == 1 and "nada mudou: comando 2, pintar: camada: não há a camada ceu" in refused.stdout and "71]" in file.read_text(encoding="utf-8"), refused.stdout
    fresh = Path(folder) / "nova.mapa.toml"
    made = subprocess.run([TOOL, "--novo", fresh, 'camada numero="chao"', 'pintar camada="chao" em=[0, 0] ate=[1, 0] azulejo=3'], capture_output=True, text=True)
    assert made.returncode == 0 and fresh.read_text(encoding="utf-8").endswith("[camada.chao]\nordem = 0\ny0.x0 = [3, 3]\n"), made.stdout
    again = subprocess.run([TOOL, "--novo", fresh], capture_output=True, text=True)
    assert again.returncode == 1 and "já existe" in again.stdout, again.stdout


def tree(folder):
    """A árvore de um projeto: os filhos embaixo do pai, as passagens, e o defeito na que leva a mapa que não há."""
    root = Path(folder) / "jogo"
    root.mkdir()
    for name, commands in {"vila": ['passagem numero="porta" em=[3, 4] para="casa.mapa.toml" chega=[2, 7] olha="cima"'], "casa": ['pai mapa="vila.mapa.toml"']}.items():
        subprocess.run([TOOL, "--novo", root / f"{name}.mapa.toml", *commands], check=True, capture_output=True)
    said = subprocess.run([TOOL, "--arvore", root], capture_output=True, text=True)
    assert said.returncode == 0 and said.stdout == "vila.mapa.toml\n    - porta, em [3, 4], leva a casa.mapa.toml, [2, 7], olhando para cima\n  casa.mapa.toml\n", said.stdout
    (root / "casa.mapa.toml").unlink()
    said = subprocess.run([TOOL, "--arvore", root], capture_output=True, text=True)
    assert said.returncode == 1 and "defeito: vila.mapa.toml, passagem.porta: leva a casa.mapa.toml, que não está no projeto" in said.stdout, said.stdout


def main():
    dice, texts = random.Random(6), [SAMPLE]
    texts += [damaged(dice, SAMPLE) for _ in range(2500)]
    with tempfile.TemporaryDirectory(prefix="atelie-mapa-") as folder:
        one_line(folder)
        tree(folder)
        files = [Path(folder) / f"{i:04}.mapa.toml" for i in range(len(texts))]
        for file, text in zip(files, texts):
            file.write_text(text, encoding="utf-8")
        said = subprocess.run([TOOL, "--arrumar", *map(str, files)], capture_output=True, text=True).stdout
        good = {line.split(": certo, ")[0] for line in said.splitlines() if ": certo, " in line}
        located = sum(1 for line in said.splitlines() if ".mapa.toml: linha " in line)
        wrong = 0
        for file, text in zip(files, texts):
            now = file.read_text(encoding="utf-8")
            if str(file) not in good:
                problem = "" if now == text else "mudou um arquivo que recusou"
            else:
                try:
                    problem = "" if meant(text) == meant(now) else "o Python lê outra coisa"
                except tomllib.TOMLDecodeError as error:
                    problem = f"o Python não aceita: {error}"
            if problem:
                wrong += 1
                print(f"ERRO: {problem}\n{text}\n---- gravado:\n{now}")
        kept = [file for file in files if str(file) in good]
        first = [file.read_text(encoding="utf-8") for file in kept]
        again = subprocess.run([TOOL, "--arrumar", *map(str, kept)], capture_output=True, text=True)
        same = again.returncode == 0 and first == [file.read_text(encoding="utf-8") for file in kept]  # arrumar o que já está arrumado não muda nada
        ok = SAMPLE == files[0].read_text(encoding="utf-8") and 200 < len(good) < len(texts) - 200 and located > 200 and same
        print(f"{len(texts)} arquivos, {len(good)} aceitos, {located} defeitos com a linha, {wrong} erros")
        sys.exit(1 if wrong or not ok else 0)


main()
