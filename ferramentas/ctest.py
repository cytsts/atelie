#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Roda os testes do que foi compilado, menos os que já passaram com o mesmo programa, o mesmo roteiro e os mesmos dados.

    ctest.py PASTA_COMPILADA [opções do ctest que escolhem testes, como -L gpu ou -R ^input]

Quem decide é o conteúdo do programa pronto. Mudar um módulo só refaz os testes dos programas em que ele entra, e quem usa a interface dele sem mudar
um byte não roda de novo. Para rodar tudo, compile numa pasta nova: é o que `validar.py rodar --completa` faz.

Um teste depende do programa e do que há ao lado dele, das pastas do repositório que recebe na linha de comando ou no ambiente, dos roteiros em testes/
e de como o CMakeLists.txt o descreve. Se lê mais alguma coisa, diga ali, com REQUIRED_FILES.
"""
import functools
import json
import re
import subprocess
import sys
import tempfile
import xml.etree.ElementTree as xml
from collections import Counter
from pathlib import Path

import pesado
from comum import Problem, files
from lembranca import NAME, Memory, mark

WRITTEN = ("Logs", "PipelineCaches", "Debug", "Screenshots")  # o que o programa escreve ao lado dele


def finder(source, build):
    """As perguntas sobre pastas que os testes repetem, respondidas uma vez só: por caminho, um a um, levavam segundos em cada teste."""
    tree = files(source)
    names = [(str(file), file) for file in tree]
    inside = functools.cache(lambda folder: {file for name, file in names if name.startswith(f"{folder}/")})
    beside = functools.cache(lambda folder: {file for file in folder.rglob("*") if file.is_file() and file.relative_to(folder).parts[0] not in WRITTEN})
    return inside, beside, {file for file in build.rglob("*.so*") if file.is_file()}, {file for file in tree if file.match("testes/*/*.py")}


def looks_at(texts, source, build, found_before):
    """Os arquivos de que um teste depende: o programa e o que vai ao lado dele, o roteiro e os dados. Na dúvida, entra."""
    found, (inside, beside, libraries, scripts) = set(), found_before
    for part in {Path(path) for text in texts for path in [text, *re.findall(r"/[^\s\"'`:;,=()<>|&$]+", text)]}:  # também o caminho no meio de uma frase
        if not part.is_absolute() or not part.exists():
            continue
        if part.is_relative_to(build):
            if part.is_dir():
                continue                                   # é onde ele escreve
            found.add(part)
            found |= libraries                             # biblioteca que se junta na hora de abrir: qualquer uma
            if (part.parent / "PathStatement.txt").exists():  # feito por atelie_program: as sombras e as letras estão ali
                found |= beside(part.parent)
        elif part.is_relative_to(source):
            found |= inside(part if part.is_dir() else part.parent)
            if part.suffix == ".py":                       # um roteiro usa os de outra pasta
                found |= scripts
        elif part.is_file():
            found.add(part)
    return found


def listed(build, chosen):
    done = subprocess.run(["ctest", "--test-dir", build, "--show-only=json-v1", *chosen], capture_output=True, text=True)
    if done.returncode:
        raise Problem(done.stderr.strip() or "o ctest não listou os testes")
    return json.loads(done.stdout)["tests"]


def marked(tests, source, build):
    marks, found_before = {}, finder(source, build)
    for test in tests:
        told = {one["name"]: one["value"] for one in test.get("properties", [])}
        texts = [*test["command"], *told.get("REQUIRED_FILES", []), *told.get("ENVIRONMENT", []), told.get("WORKING_DIRECTORY", "")]
        marks[test["name"]] = mark([test["command"], test.get("properties")], looks_at(texts, source, build, found_before), source)
    return marks


def main(build, *chosen):
    build = Path(build).resolve()
    source = Path(next((line.partition("=")[2] for line in (build / "CMakeCache.txt").read_text(encoding="utf-8").splitlines() if line.startswith("CMAKE_HOME_DIRECTORY:")), "."))
    tests, memory, names = listed(build, chosen), Memory(build), Counter(test["name"] for test in listed(build, []))
    if twice := [name for name, times in names.items() if times > 1]:
        raise Problem(f"há mais de um teste chamado {', '.join(twice)}: cada um precisa do seu nome")
    if not tests:
        raise Problem("nenhum teste escolhido")
    marks = marked(tests, source, build)
    new = [name for name in marks if not memory.has(name, marks[name])]
    code = 0
    if new:
        with tempfile.TemporaryDirectory(prefix="atelie-ctest-") as place:
            note = Path(place) / "junto.xml"
            code = subprocess.run(["ctest", "--test-dir", build, "-R", f"^({'|'.join(map(re.escape, new))})$", f"-j{pesado.jobs()}", "--output-on-failure", "--no-tests=error", "--output-junit", note]).returncode
            said = {case.get("name"): case.get("status") for case in xml.parse(note).getroot().iter("testcase")} if note.exists() else {}
        after = marked([test for test in tests if test["name"] in new], source, build)
        # O pulado não passou: tenta de novo na próxima. E se alguém gravou um arquivo no meio, não se sabe qual dos dois passou.
        memory.keep({name: marks[name] for name in new if said.get(name) == "run" and after[name] == marks[name]})
        if lost := [name for name in new if name not in said]:
            raise Problem(f"o ctest não rodou {', '.join(lost)}")
    print(f"{len(new)} de {len(marks)} testes rodados" + (f"; os outros já tinham passado assim, em {NAME}" if len(new) < len(marks) else ""))
    return code


if __name__ == "__main__":
    pesado.close_when_told()
    if len(sys.argv) < 2 or sys.argv[1].startswith("-"):
        sys.exit(__doc__.strip())
    try:
        pesado.give_way()
        sys.exit(main(*sys.argv[1:]))
    except (Problem, OSError) as problem:
        sys.exit(f"erro: {problem}")
