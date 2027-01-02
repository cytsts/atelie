# SPDX-License-Identifier: MIT
"""A cena é TOML de verdade: o que a ferramenta aceita, o leitor do Python aceita, e lê a mesma coisa."""
import random
import subprocess
import sys
import tempfile
import tomllib
from pathlib import Path

TOOL, HERE = Path(sys.argv[1]).resolve(), Path(__file__).resolve().parent
SAMPLES = [(HERE / name).read_text(encoding="utf-8") for name in ("praca.cena.toml", "patio.cena.toml", "rua.cena.toml")]
VALUES = ["1", "-0", "+2.50", "1e3", "1E-7", "0.1", "123456789012", "true", "false", '""', '"a\\tb\\u00e7\\"\\\\"', '"# não é comentário"', "[]", "[1, 2.5,]", '["a", "b]"]', '[ "x" ]',
          "01", "1.", ".5", "1__0", "'a'", '"a', "[1, 'a']", "[1", "[\n  1,\n\n  2,\n]", '["a",\n"b"]', "[1\n2]", "{}", "1979-05-27", "inf", '"""a"""', "tru", "0x1F", "1 2", "[,]", "[1,,2]", '"\\q"', "--1", "1e", "+"]


def damaged(dice, text):
    """O mesmo texto com um valor trocado, uma letra a mais ou uma linha fora do lugar."""
    lines = text.splitlines()
    for _ in range(dice.randint(1, 2)):
        at = dice.randrange(len(lines))
        kind = dice.randrange(4)
        if kind == 0 and "=" in lines[at]:
            lines[at] = lines[at].split("=")[0] + "= " + dice.choice(VALUES)
        elif kind == 1:
            lines[at] += dice.choice([" ", "\t", "#", "]", '"', "=", ",", ".", "x", "é"])
        elif kind == 2:
            lines.insert(dice.randrange(len(lines)), lines[at])
        elif lines[at]:
            cut = dice.randrange(len(lines[at]))
            lines[at] = lines[at][:cut] + dice.choice(["", " ", "[", "\\", '"', "-", "0", "/"]) + lines[at][cut + 1:]
    return "\n".join(lines) + "\n"


def main():
    dice, texts = random.Random(5), list(SAMPLES)
    texts += [f'[cena]\nformato = 1\ntipo = "3d"\n[a]\nx.y = {value}\n' for value in VALUES]
    texts += [damaged(dice, dice.choice(SAMPLES)) for _ in range(1500)]
    with tempfile.TemporaryDirectory(prefix="atelie-toml-") as folder:
        files = [Path(folder) / f"{i:04}.cena.toml" for i in range(len(texts))]
        for file, text in zip(files, texts):
            file.write_text(text, encoding="utf-8")
        said = subprocess.run([TOOL, "--arrumar", *map(str, files)], capture_output=True, text=True, cwd=HERE).stdout
        good = {line.split(": certa, ")[0] for line in said.splitlines() if ": certa, " in line}
        wrong = 0
        for file, text in zip(files, texts):
            now = file.read_text(encoding="utf-8")
            if str(file) not in good:
                problem = "" if now == text else "mudou um arquivo que recusou"
            else:
                try:
                    problem = "" if tomllib.loads(text) == tomllib.loads(now) else "o Python lê outra coisa"
                except tomllib.TOMLDecodeError as error:
                    problem = f"o Python não aceita: {error}"
            if problem:
                wrong += 1
                print(f"ERRO: {problem}\n{text}\n---- gravado:\n{now}")
        ok = SAMPLES == [file.read_text(encoding="utf-8") for file in files[:len(SAMPLES)]] and 100 < len(good) < len(texts) - 100
        print(f"{len(texts)} arquivos, {len(good)} aceitos, {wrong} erros")
        sys.exit(1 if wrong or not ok else 0)


if __name__ == "__main__":                                  # o teste do contrato de ferramenta usa o mesmo sorteio
    main()
