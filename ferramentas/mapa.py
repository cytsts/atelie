#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""O mapa do código para IA: o que cada módulo faz, o que oferece, o que usa e que teste o cobre.

    mapa.py escrever    grava o mapa.json
    mapa.py conferir    reprova se o mapa.json não é o do código que está aqui, ou se um módulo não diz para que serve
"""
import ast
import json
import re
import sys
from pathlib import PurePosixPath as Path

from comum import ROOT, Problem, files, report

TARGET = "mapa.json"
OUTSIDE = ("motor/forge/", "motor/sistema/", "motor/externos/", "nucleo/externos/", "fisica/externos/", "som/externos/", "editor/externos/")  # de fora: o LEIA-ME de cada pasta diz o que há nela
ABOUT = ("Um módulo por linha, para procurar com grep. 'arquivo' é por onde começar e 'com' são os outros do mesmo módulo; 'testes' passam por ele: nomes "
         "para ctest -R ou, quando terminam em .py, para ferramentas/testes.py. Sem 'testes', nenhum chega nele direto. Gerado por ferramentas/mapa.py; não edite.")
SHADERS = "As sombras desta pasta, os programas da placa de vídeo. A lista diz quais são compiladas."


def bare(code):
    """C++ sem comentário, sem o miolo dos textos e sem as linhas do pré-processador."""
    code = re.sub(r'//[^\n]*|/\*.*?\*/|"(?:\\.|[^"\\\n])*"|\'(?:\\.|[^\'\\\n])\'', lambda found: '""' if found[0][0] in "\"'" else " ", code, flags=re.S)
    return re.sub(r"^[ \t]*#(?:[^\n]*\\\n)*[^\n]*", "", code, flags=re.M)


def statements(text):
    """As declarações de fora das chaves, uma a uma, cada uma com o que há dentro das suas. Só `namespace` se abre."""
    depth, start, opened, rounds = 0, 0, 0, 0
    for position, letter in enumerate(text):
        if not depth:
            rounds += (letter == "(") - (letter == ")")
            if rounds:
                continue                                    # o {} de um valor de partida não abre nada
        if letter == "{":
            if not depth and re.search(r"\bnamespace\b[^;{}]*$", text[start:position]):
                start = position + 1
                continue
            if not depth:
                opened = position
            depth += 1
        elif letter == "}":
            if depth == 1:
                yield text[start:opened], text[opened + 1:position]
            depth = max(depth - 1, 0)
            if not depth:
                start = position + 1
        elif letter == ";" and not depth:
            if text[start:position].strip():
                yield text[start:position] + ";", ""
            start = position + 1


def functions(part):
    flat = part
    while (shorter := re.sub(r"\([^()]*\)", "§", flat)) != flat:            # só os nomes de fora dos parênteses
        flat = shorter
    return [name for name in re.findall(r"(?<![~\w])(\w+)\s*§", flat) if name not in ("decltype", "noexcept", "alignas", "void")]


def methods(kind, name, body):
    """As funções públicas de uma classe. Nela, o que vem antes do primeiro aviso é fechado; numa struct, é aberto."""
    found, public = [], kind != "class"
    for part, _inside in statements(body):
        for label in re.findall(r"\b(public|private|protected)\s*:(?!:)", part):
            public = label == "public"
        part = re.sub(r"\b(?:public|private|protected)\s*:(?!:)", "", part)
        if public and "(" in part and not re.match(r"\s*(?:class|struct|union|enum|using|friend|static_assert)\b", part) and "operator" not in part and "=" not in part.split("(")[0]:
            found += [one for one in functions(part) if one != name]
    return list(dict.fromkeys(found))


def offers_cpp(code):
    names = []
    for part, body in statements(bare(code)):
        part = re.sub(r"^\s*template\s*<[^{}]*?>\s*(?=[a-z])", "", part)
        kind = re.match(r"\s*(class|struct|union|enum(?:\s+class)?)\s+(\w+)\s*(?:final\s*)?(?::[^;]*)?$", part)
        if kind:
            inside = [] if kind[1].startswith("enum") else methods(kind[1], kind[2], body)
            names.append(f"{kind[2]}: {', '.join(inside)}" if inside else kind[2])
        elif re.match(r"\s*(?:class|struct|union|enum|using|typedef|extern|static_assert)\b", part):
            continue
        elif "(" in part and "=" not in part.split("(")[0]:
            names += functions(part)
        else:
            names += re.findall(r"\b(\w+)\s*=", part)
    return names


def offers_python(code):
    names = []
    for node in ast.parse(code).body:
        if isinstance(node, (ast.FunctionDef, ast.ClassDef)) and not node.name.startswith("_") and node.name != "main":
            inside = [one.name for one in getattr(node, "body", []) if isinstance(node, ast.ClassDef) and isinstance(one, ast.FunctionDef) and not one.name.startswith("_")]
            names.append(f"{node.name}: {', '.join(inside)}" if inside else node.name)
    return names


def purpose(name, code):
    """A primeira frase do comentário, ou do texto, que abre o arquivo."""
    if name.endswith(".py"):
        text = ast.get_docstring(ast.parse(code)) or ""
        text = text.split("\n\n")[0]
    else:
        lines = []
        for line in code.splitlines():
            found = re.match(r"(?://|#(?!\w+\s*[<\"]|pragma|!|ifndef|define))\s?(.*)", line)
            if found and lines and found[1].startswith("  "):
                break                                       # daqui em diante é o modo de usar
            if found and "SPDX-License-Identifier" not in line:
                lines.append(found[1].strip())
            elif lines or line.strip() and not line.startswith("#!") and "SPDX" not in line:
                break
        text = " ".join(lines)
    return re.split(r"(?<=[.!?])\s+(?=[A-ZÀ-Ý`<-])", " ".join(text.split()))[0]


def home(name, sources):
    """De que módulo o arquivo é: cabeçalho e código juntos, e as sombras de uma pasta numa coisa só."""
    path = Path(name)
    if path.parent.name == "src" and f"{path.parent.parent}/include/atelie/{path.stem}.h" not in sources:
        made = set(offers_cpp(sources[name]))               # sem cabeçalho seu, é do que promete uma função que está aqui
        path = path.with_name(next((Path(used).name for used in included(name, sources) if used.endswith(".h") and made & set(offers_cpp(sources[used]))), path.name))
    if path.parent.name == "shaders":
        return str(path.parent)
    return str(path.with_suffix("")).replace("/include/atelie/", "/src/")


def tests_of(sources):
    """Teste de ctest -> os arquivos que ele põe à prova: os que o programa dele compila e os cabeçalhos que esses incluem."""
    built, asked = {}, []
    for name, text in sources.items():
        if not name.endswith("CMakeLists.txt"):
            continue
        folder = str(Path(name).parent)
        values = {found[1]: found[2].replace("${CMAKE_SOURCE_DIR}/", "") for found in re.finditer(r'^set\((\w+) "([^"]+)"\)', text, re.M)}
        whole = lambda part: re.sub(r"\$\{(\w+)\}", lambda found: values.get(found[1], found[0]), part)
        for target, parts in re.findall(r"^add_(?:executable|library)\((\w+)(?: STATIC)?\s+([^)]*)\)", text, re.M):
            built[target] = [part if part in sources else f"{folder}/{part}" for part in map(whole, parts.split())]
        for test, command in re.findall(r"^add_test\(NAME (\w+) COMMAND (.*)\)$", text, re.M):
            scripts = [f"{folder}/{script}" for script in re.findall(r"\$\{CMAKE_CURRENT_SOURCE_DIR\}/([\w.-]+)", command)]
            asked.append((test, scripts, re.findall(r"\$<TARGET_FILE:(\w+)>", command) + [command.split()[0]], command))
    found = {}
    for test, scripts, targets, command in asked:
        touched = [name for target in targets for name in built.get(target, [])]
        for name in touched:                                # e os cabeçalhos que esses cabeçalhos trazem
            touched += [used for used in included(name, sources) if used not in touched]
        touched += [name for name in sources if f"/{name.removeprefix('motor/')}" in command and name.startswith("motor/")]
        found[test] = set(scripts + touched)
    for name, text in sources.items():
        if re.fullmatch(r"testes/test_\w+\.py", name):
            found[name] = {name} | {other for other in sources if re.fullmatch(r"ferramentas/\w+(\.py)?", other)
                                    and re.search(rf"\b{re.escape(other)}\b|[\"']{Path(other).stem}[\"']|^import .*\b{Path(other).stem}\b|^from {Path(other).stem} import", text, re.M)}
    return found


def included(name, sources):
    """Os nossos arquivos que este inclui ou importa."""
    text, folder, found = sources[name] if name in sources else "", Path(name).parent, []
    if name.endswith(".py"):
        for line in re.findall(r"^\s*(?:from (\w+) import|import ([\w, ]+))", text, re.M):
            found += [f"{place}/{part.strip()}.py" for part in (line[0] or line[1]).split(",") for place in (folder, "ferramentas")]
        return list(dict.fromkeys(part for part in found if part in sources))
    for part in re.findall(r'^\s*#include "([^"]+)"', text, re.M):
        near = [place for place in (f"{folder}/{part}", f"motor/include/{part}", f"motor/{part}") if place in sources]
        found += near[:1] or (["motor/forge/"] if part.startswith("Common_3/") else [other for other in sources if other.endswith(f"/{part}")][:1])
    return [part for part in found if part in sources or part == "motor/forge/"]


def build(root=ROOT):
    names = [path.relative_to(root).as_posix() for path in files(root)]
    ours = [name for name in names if not name.startswith((*OUTSIDE, "build"))]
    sources = {name: (root / name).read_text(encoding="utf-8") for name in ours
               if name.endswith((".cpp", ".h", ".py", ".fsl", ".sh", ".list", "CMakeLists.txt")) or name == "ferramentas/gate"}
    groups = {}
    for name in sources:
        if not name.endswith("CMakeLists.txt"):
            groups.setdefault(home(name, sources), []).append(name)
    order = (".list", ".h", ".py", ".cpp")
    for group in groups.values():
        group.sort(key=lambda name: (next((k for k, end in enumerate(order) if name.endswith(end)), 9), name))
    tests, modules = tests_of(sources), []
    for group in groups.values():
        first, inside = group[0], set(group)
        shaders = Path(first).parent.name == "shaders"
        offers = [] if shaders or first.startswith("testes/test_") else offers_python(sources[first]) if first.endswith(".py") else offers_cpp(sources[first]) if first.endswith(".h") else []
        uses = {home(used, sources) if used != "motor/forge/" else used for name in group for used in included(name, sources)} - {home(first, sources)}
        module = {
            "arquivo": first, "com": group[1:], "para": SHADERS if shaders else purpose(first, sources[first]),
            "oferece": list(dict.fromkeys(offers)),
            "usa": sorted(used if used == "motor/forge/" else groups[used][0] for used in uses),
            "testes": sorted(test for test, covered in tests.items() if inside & covered),
        }
        modules.append({key: value for key, value in module.items() if value or key == "para"})
    return sorted(modules, key=lambda module: module["arquivo"])


def text_of(modules):
    lines = ",\n".join(json.dumps(module, ensure_ascii=False) for module in modules)
    return f'{{"sobre": {json.dumps(ABOUT, ensure_ascii=False)},\n"de_fora": {json.dumps(list(OUTSIDE))},\n"modulos": [\n{lines}\n]}}\n'


def check(root=ROOT):
    modules = build(root)
    problems = [f"{module['arquivo']}: diga, na primeira linha depois da licença, para que ele serve" for module in modules if not module["para"]]
    path = root / TARGET
    if not path.exists() or path.read_text(encoding="utf-8") != text_of(modules):
        problems.append(f"{TARGET} está velho: rode python3 ferramentas/mapa.py escrever")
    return problems


def main(args):
    if args == ["escrever"]:
        modules = build()
        (ROOT / TARGET).write_text(text_of(modules), encoding="utf-8")
        print(f"{TARGET}: {len(modules)} módulos")
        return 0
    if args == ["conferir"]:
        return report("mapa", check())
    raise Problem(__doc__)


if __name__ == "__main__":
    try:
        sys.exit(main(sys.argv[1:]))
    except Problem as problem:
        sys.exit(str(problem))
