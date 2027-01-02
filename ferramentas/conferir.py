#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""As regras do projeto que uma máquina consegue cobrar.

    conferir.py licencas            aviso no topo dos arquivos, licença de cada peça de fora, ficha de cada arte e som, e CREDITOS.md em dia
    conferir.py creditos            escreve o CREDITOS.md a partir de licencas.toml
    conferir.py ligacoes            nenhum link quebrado entre os documentos
    conferir.py privado             nenhum segredo, e-mail ou caminho de máquina
    conferir.py commits BASE FIM    título no padrão e assinatura de quem usou IA
    conferir.py pr CORPO.md RECIBO  parecer favorável, de outro agente e outro modelo, para este hash exato
    conferir.py versao              VERSAO e CHANGELOG.md falam da mesma versão
    conferir.py demo PASTA          uma demo inteira: documentos, fichas, testes e o percurso do menu ao fim, em dois idiomas e exportada. Precisa do projeto compilado
                                    com --fotos PASTA, guarda as fotos do percurso; com --tela 480x720, só joga o percurso e fotografa, nesse tamanho
"""
import ast
import json
import re
import sys
import tomllib
import unicodedata
from pathlib import Path

from comum import LETTERS, MEDIA, ROOT, Problem, digest, files, git, read_toml, report

CODE = (".py", ".sh", ".c", ".cc", ".cpp", ".h", ".hpp", ".fsl", ".lua", ".cmake", "CMakeLists.txt", "gate")
BLENDER = "pontes/blender/"
# Como cada peça entra decide o que a licença dela precisa permitir.
OPEN = {"MIT", "MIT-0", "Apache-2.0", "BSD-2-Clause", "BSD-3-Clause", "Zlib", "ISC", "BSL-1.0", "CC0-1.0", "Unlicense", "domínio público"}
ALLOWED = {
    "dentro": OPEN,
    "ao lado": OPEN | {"MPL-2.0", "GPL-2.0-or-later", "GPL-3.0-only", "GPL-3.0-or-later", "LGPL-2.1-or-later", "LGPL-3.0-or-later"},
    "arte": {"CC0-1.0", "CC-BY-4.0", "CC-BY-SA-4.0"},
    "letra": {"OFL-1.1", "CC0-1.0"},
    "texto": {"CC0-1.0", "CC-BY-4.0", "CC-BY-SA-4.0"} | OPEN,
}
FOREIGN = ("motor/forge/", "motor/sistema/", "motor/externos/", "nucleo/externos/", "fisica/externos/", "som/externos/", "editor/externos/")
BEHIND = "/externos/"                                       # o que está em MODULO/externos fica atrás da nossa interface: só MODULO/src o inclui
# As fotos da documentação são nossas, não precisam de ficha e ficam com a licença do projeto.
CARDS, PHOTOS = "fichas.toml", ("docs/", (".png", ".jpg", ".jpeg", ".webp", ".gif", ".svg"))
SECRETS = {
    "chave privada": r"-----BEGIN [A-Z ]*PRIVATE KEY",
    "senha do GitHub": r"\bgh[pousr]_[A-Za-z0-9]{30,}|\bgithub_pat_[A-Za-z0-9_]{30,}",
    "chave de serviço": r"\bsk-[A-Za-z0-9_-]{24,}|\bAKIA[0-9A-Z]{16}\b",
    "caminho de máquina": r"/home/(?!usuario\b)\w[\w.-]*/|/media/\w+|/Users/\w[\w.-]*/|\b[A-Za-z]:\\Users\\\w+",
    "e-mail": r"\b(?!noreply@)[\w.+-]+@(?!example\.|exemplo\.|github\.com\b|users\.noreply\.github\.com|noreply\.)[\w-]+(?:\.[\w-]+)*\.[a-z]{2,}\b",
}
TITLE = re.compile(r"^(feat|fix|docs|style|refactor|perf|test|build|chore|revert)(\([\w.,-]+\))?!?: \S.*$")


def uses_blender(text):
    """Lê o código, não o texto: comentário e frase que citam bpy não contam; "import sys, bpy" e __import__("bpy") contam.

    Pega o descuido, não a má-fé: quem esconder o nome dentro de um exec() passa por aqui e fica para a revisão."""
    try:
        nodes = list(ast.walk(ast.parse(text)))
    except (SyntaxError, ValueError):
        return "bpy" in text
    for node in nodes:
        names = []
        if isinstance(node, ast.Import):
            names = [alias.name for alias in node.names]
        elif isinstance(node, ast.ImportFrom):
            names = [node.module or ""]
        elif isinstance(node, ast.Call) and "import" in ast.unparse(node.func) and node.args and isinstance(node.args[0], ast.Constant):
            names = [str(node.args[0].value)]
        if any(name.split(".")[0] == "bpy" for name in names):
            return True
    return False


def may_be_foreign(folder):
    """Código de fora só mora dentro destas pastas: em outro lugar a exceção dispensaria as regras do nosso código."""
    folder = folder.rstrip("/") + "/"
    return ".." not in folder.split("/") and any(folder.startswith(home) and folder != home for home in FOREIGN)


def foreign(root=ROOT):
    """As pastas com código de fora, guardado como veio. Quem as declara é licencas.toml."""
    listed = root / "licencas.toml"
    pieces = read_toml(listed)["peca"] if listed.exists() else []
    return tuple(f"{piece['pasta'].rstrip('/')}/" for piece in pieces if may_be_foreign(piece.get("pasta", "")))


def check_pieces(root=ROOT):
    problems = []
    for piece in read_toml(root / "licencas.toml")["peca"]:
        label = piece.get("nome", "peça sem nome")
        problems += [f"{label}: falta '{f}'" for f in ("nome", "licenca", "entra", "origem", "para") if not piece.get(f)]
        if piece.get("entra") not in ALLOWED:
            problems.append(f"{label}: 'entra' é um de {', '.join(ALLOWED)}")
        elif piece.get("licenca") not in ALLOWED[piece["entra"]]:
            problems.append(f"{label}: a licença {piece.get('licenca')} não pode entrar como '{piece['entra']}'")
        if piece.get("pasta") and not may_be_foreign(piece["pasta"]):
            problems.append(f"{label}: a pasta {piece['pasta']} não pode ser de fora; só dentro de {' ou '.join(FOREIGN)}")
        elif piece.get("pasta") and not (root / piece["pasta"]).is_dir():
            problems.append(f"{label}: não existe a pasta {piece['pasta']}")
    return problems


def check_art(root=ROOT):
    """Cada arte, som e letra tem autor, origem e licença aberta num fichas.toml da pasta dele ou de uma de cima; sem isso, é recusado."""
    problems, carded = [], set()
    for path in files(root, CARDS):
        if path.name != CARDS:
            continue
        where = path.relative_to(root).as_posix()
        try:
            entries = read_toml(path).get("arquivo", [])
        except (tomllib.TOMLDecodeError, UnicodeDecodeError) as problem:
            problems.append(f"{where}: não se lê: {problem}")
            continue
        if not isinstance(entries, list) or not all(isinstance(entry, dict) for entry in entries):
            problems.append(f"{where}: cada ficha é um [[arquivo]]")
            continue
        for entry in entries:
            values = {field: entry[field].strip() if isinstance(entry.get(field), str) else "" for field in ("nome", "autor", "origem", "licenca", "para")}
            label = f"{where}: {values['nome'] or 'ficha sem nome'}"
            missing = [field for field, value in values.items() if not value]
            problems += [f"{label}: falta '{field}'" for field in missing]
            if not values["nome"]:
                continue
            target = path.parent / values["nome"]
            if ".." in Path(values["nome"]).parts or Path(values["nome"]).is_absolute() or not target.is_file():
                problems.append(f"{label}: não há esse arquivo na pasta da ficha, nem dentro dela")
                continue
            if target in carded:
                problems.append(f"{label}: tem duas fichas")
            carded.add(target)
            kind = "letra" if target.name.lower().endswith(LETTERS) else "arte"
            if values["licenca"] and values["licenca"] not in ALLOWED[kind]:
                problems.append(f"{label}: a licença {values['licenca']} não pode entrar como '{kind}'")
            # De onde veio: uma página, ou o programa deste repositório que o fez.
            if values["origem"] and not re.match(r"https?://\S+$", values["origem"]) and (".." in values["origem"] or not (root / values["origem"]).is_file()):
                problems.append(f"{label}: a origem é um endereço, com https://, ou o arquivo do repositório que o fez")
    skipped = foreign(root)
    for path in files(root):
        name = path.relative_to(root).as_posix()
        if name.lower().endswith(MEDIA + LETTERS) and not name.startswith(skipped) and path not in carded and not (name.startswith(PHOTOS[0]) and name.lower().endswith(PHOTOS[1])):
            problems.append(f"{name}: sem ficha: diga autor, origem e licença num {CARDS} da pasta dele ou de uma de cima")
    return problems


def check_licenses(root=ROOT):
    problems = check_pieces(root) + check_art(root)
    outside = foreign(root)
    for path in files(root, *CODE):
        name = path.relative_to(root).as_posix()
        text = path.read_text(encoding="utf-8", errors="replace")
        found = re.search(r"SPDX-License-Identifier: ([\w.+-]+)", "\n".join(text.splitlines()[:5]))
        wanted = "GPL-3.0-or-later" if name.startswith(BLENDER) else "MIT"
        if not name.startswith(outside) and (not found or found.group(1) != wanted):
            problems.append(f"{name}: falta 'SPDX-License-Identifier: {wanted}' nas cinco primeiras linhas")
        if not name.startswith(BLENDER) and name.endswith(".py") and uses_blender(text):
            problems.append(f"{name}: usa o Python do Blender; só pode ficar em {BLENDER}")
    problems += check_hidden(root, outside)
    credits = root / "CREDITOS.md"
    if not problems and (not credits.exists() or credits.read_text(encoding="utf-8") != render_credits(root)):
        problems.append("CREDITOS.md está velho: rode ferramentas/conferir.py creditos")
    return problems


def check_hidden(root, outside):
    """Biblioteca de fora que se pode trocar: quem a inclui fora do módulo dela a prende no projeto inteiro."""
    owner = {part.name: folder.split(BEHIND)[0] for folder in outside if BEHIND in folder and (root / folder).is_dir() for part in (root / folder).iterdir()}
    problems = []
    for path in files(root, ".c", ".cc", ".cpp", ".h", ".hpp"):
        name = path.relative_to(root).as_posix()
        if name.startswith(outside):
            continue
        for part in re.findall(r"^[ \t]*#[ \t]*include[ \t]*[<\"]([^>\"]+)", path.read_text(encoding="utf-8", errors="replace"), re.M):
            home = next((owner[piece] for piece in Path(part).parts if piece in owner), None)
            if home and not name.startswith(f"{home}/src/"):
                problems.append(f"{name}: inclui {part}, que fica atrás da nossa interface: só {home}/src/ pode")
    return problems


def write_credits(root=ROOT):
    problems = check_pieces(root)
    if not problems:
        (root / "CREDITOS.md").write_text(render_credits(root), encoding="utf-8")
    return problems


def render_credits(root=ROOT):
    kinds = {"dentro": "Dentro do programa", "ao lado": "Programas ao lado", "arte": "Arte", "letra": "Letras", "texto": "Textos"}
    notes = {"dentro": "Compilado junto. Só licença permissiva.",
             "ao lado": "Rodam separados, em outro processo. Nada deles entra no nosso programa."}
    pieces = read_toml(root / "licencas.toml")["peca"]
    out = ["# Créditos", "", "<!-- Gerado por ferramentas/conferir.py a partir de licencas.toml. Não edite aqui. -->", "",
           "O Ateliê existe por causa do trabalho destas pessoas e projetos. Obrigado.", ""]
    for kind, title in kinds.items():
        chosen = [p for p in pieces if p["entra"] == kind]
        if chosen:
            out += [f"## {title}", ""] + ([notes[kind], ""] if kind in notes else [])
            out += ["| Projeto | Para quê | Licença | Situação |", "|---|---|---|---|"]
            out += [f"| [{p['nome']}]({p['origem']}) | {p['para']} | {p['licenca']} | {p.get('situacao', 'planejado')} |" for p in chosen] + [""]
    return "\n".join(out)


def check_links(root=ROOT):
    problems = []
    for path in files(root, ".md", ".txt"):
        text = re.sub(r"```.*?```|`[^`]*`", "", path.read_text(encoding="utf-8"), flags=re.S)
        for link in re.findall(r"\]\(([^)\s]+)\)", text):
            target = link.split("#")[0]
            if target and not re.match(r"[a-z]+:", target) and not (path.parent / target).exists():
                problems.append(f"{path.relative_to(root)}: link quebrado: {link}")
    return problems


def check_private(root=ROOT):
    problems, outside = [], foreign(root)
    for path in files(root):
        data, name = path.read_bytes(), path.relative_to(root).as_posix()
        if b"\0" in data[:4096]:
            continue
        # O e-mail e o caminho que o autor de fora pôs no código dele são públicos. Senha e chave contam em todo lugar.
        rules = {kind: rule for kind, rule in SECRETS.items() if kind not in ("e-mail", "caminho de máquina") or not name.startswith(outside)}
        for number, line in enumerate(data.decode("utf-8", "replace").splitlines(), 1):
            # Diz onde está, nunca o que é: a saída vai para a tarefa pública.
            problems += [f"{name}:{number}: {kind}" for kind, rule in rules.items() if re.search(rule, line)]
    return problems


# "Claude Code (claude-opus-5-6, esforço xhigh)": programa, modelo em minúsculas e sem espaço e, se ele disser, o esforço.
SIGNATURE = re.compile(r"(?P<harness>[^(),]*\w[^(),]*) \((?P<model>[a-z0-9]+([.-][a-z0-9]+)*)(, esforço (?P<effort>[^(),]*\w[^(),]*))?\)")
AI = re.compile(r"\b(claude|anthropic|codex|openai|gpt|copilot|gemini|antigravity|deepseek|hermes|qwen|cursor|devin)\b", re.I)


def check_signature(signatures, coauthors):
    problems = [f"assinatura fora do padrão 'programa (modelo, esforço nível)' ou 'pessoa': {signature}"
                for signature in signatures if signature != "pessoa" and not SIGNATURE.fullmatch(signature)]
    if any(AI.search(name) for name in coauthors) and all(signature == "pessoa" for signature in signatures):
        problems.append("a IA está como coautora, mas falta a assinatura 'Implementado-por: programa (modelo, esforço nível)'")
    return problems


def trailers(name, base, end, root=ROOT):
    """O que cada commit diz no rodapé. Uma linha no meio do texto não é rodapé e não conta."""
    text = git("log", "--no-merges", f"--format=%h%x1f%(trailers:key={name},valueonly,separator=%x1f)", f"{base}..{end}", cwd=root)
    return [(line.split("\x1f")[0], [value.strip() for value in line.split("\x1f")[1:] if value.strip()]) for line in text.splitlines()]


def check_commits(base, end, root=ROOT):
    problems = []
    for (short, signatures), (_, coauthors) in zip(trailers("Implementado-por", base, end, root), trailers("Co-authored-by", base, end, root)):
        problems += [f"{short}: {problem}" for problem in check_signature(signatures, coauthors)]
    for line in git("log", "--no-merges", "--format=%h %s", f"{base}..{end}", cwd=root).splitlines():
        short, _, title = line.partition(" ")
        if not TITLE.match(title):
            problems.append(f"{short}: título fora do padrão 'tipo(escopo): o que muda'")
        elif len(title) > 100:
            problems.append(f"{short}: título com {len(title)} letras; o limite é 100")
    return problems


def plain(name):
    """Nome sem enfeite: 'Claude Opus 5.6' e 'claude-opus-5-6' são o mesmo modelo, e '@ana' é 'ana'."""
    return "".join(letter for letter in unicodedata.normalize("NFKD", name.casefold()) if letter.isalnum())


def model(text):
    """Só o modelo, sem o esforço: 'modelo-x, esforço alto' é o modelo-x."""
    return plain(re.split(r"[,(]", text)[0])


def read_receipt(path):
    try:
        receipt = json.loads(Path(path).read_text(encoding="utf-8"))
        found = [receipt[key] for key in ("hash", "base", "commit")]
    except (OSError, ValueError, KeyError, TypeError) as problem:
        raise Problem(f"recibo ilegível: {problem}") from None
    if not all(isinstance(value, str) and re.fullmatch(r"[0-9a-f]{40,64}", value) for value in found):
        raise Problem("recibo ilegível: hash, base ou commit não é um hash")
    if digest({key: value for key, value in receipt.items() if key != "hash"}) != found[0] or receipt.get("resultado") != "aprovado":
        raise Problem("o recibo foi alterado ou não é de aprovado")
    return found


def check_authorship(writer_model, signatures):
    """O que o pedido diz tem de bater com o que os commits dizem."""
    by_ai = [(short, match) for short, names in signatures for match in map(SIGNATURE.fullmatch, names) if match]
    if writer_model == "pessoa":
        return [f"{short}: foi feito por IA, e o pedido diz 'pessoa'" for short, _ in by_ai]
    if writer_model not in [plain(match["model"]) for _, match in by_ai]:
        return ["nenhum commit foi assinado com o modelo que o pedido diz"]
    return []


def check_pull_request(text, wanted=None, signatures=None):
    names = ("Implementado por", "Modelo de quem implementou", "Revisado por", "Modelo de quem revisou", "Tarefa", "Hash do validador",
             "Hash revisado", "Parecer", "Volta da revisão", "Decisão humana")
    # Campo escondido é proibido: quem lê o pedido no GitHub não veria o que o programa leu. A dica do modelo, entre <!-- -->, não é campo.
    hidden = []

    def hide(match):
        hidden.append(re.sub(r"^<!--|-->$", "", match.group(0)))
        return ""

    text = re.sub(r"<!--.*?(-->|\Z)|^(```|~~~).*?(^\2|\Z)", hide, text, flags=re.S | re.M)
    values, problems = {}, []
    for name in names:
        if any(re.search(rf"^[ \t*-]*{re.escape(name)}[ \t*]*:", part, re.M | re.I) for part in hidden):
            problems.append(f"'{name}' está escondido em comentário ou bloco de código: é proibido")
        found = re.findall(rf"^[ \t*-]*{re.escape(name)}[ \t*]*:(.*)$", text, re.M | re.I)
        values[name] = found[0].strip(" \t\r*`_").casefold() if found else ""
        if len(found) > 1:
            problems.append(f"'{name}' aparece mais de uma vez")
        elif not values[name] and name != "Decisão humana":
            problems.append(f"falta preencher '{name}'")
    writer, writer_model, reviewer, reviewer_model, _, receipt, reviewed, verdict, turn, decision = values.values()
    if receipt and not re.fullmatch(r"[0-9a-f]{64}", receipt):
        problems.append("o hash do validador tem 64 letras e números")
    elif receipt and wanted and receipt != wanted:
        problems.append("o hash do pedido não é o do recibo")
    if turn and turn not in ("1", "2", "3"):
        problems.append("a volta da revisão é 1, 2 ou 3: depois da terceira, quem decide é uma pessoa")
    # Depois da terceira revisão contrária, só uma pessoa libera, e também para um hash só.
    decided = bool(decision) and turn == "3" and bool(re.fullmatch(rf"aprovado por [^,]*\w[^,]*, {receipt or '-'}", decision))
    if decision and not decided:
        problems.append("a decisão humana só vale na terceira volta, como 'aprovado por NOME, HASH', com o hash atual")
    # A revisão vale para um hash só. Qualquer ajuste, por menor que seja, muda o hash e pede outra.
    if receipt and reviewed and reviewed != receipt and not decided:
        problems.append("o trabalho mudou depois da revisão: peça outra")
    if verdict and verdict != "favorável" and not decided:
        problems.append("a terceira revisão foi contrária: o pedido espera uma pessoa" if turn == "3" else "o parecer não é 'favorável'")
    if writer and plain(writer) == plain(reviewer):
        problems.append("quem revisou é quem escreveu")
    # Conta todo modelo que assinou commit, não só o que o pedido diz. Pessoa revisa pessoa: aí não há modelo a comparar.
    signed = [match["model"] for _, names in signatures or [] for match in map(SIGNATURE.fullmatch, names) if match]
    if writer_model and model(reviewer_model) != "pessoa" and model(reviewer_model) in map(model, [writer_model, *signed]):
        problems.append("o modelo que revisou é o mesmo que escreveu")
    if writer_model and signatures is not None:
        problems += check_authorship(model(writer_model), signatures)
    return problems


def check_version(root=ROOT):
    version = (root / "VERSAO").read_text(encoding="utf-8").strip()
    found = re.search(r"^## (\d+\.\d+\.\d+)", (root / "CHANGELOG.md").read_text(encoding="utf-8"), re.M)
    if not re.fullmatch(r"\d+\.\d+\.\d+", version):
        return [f"VERSAO: '{version}' não é uma versão"]
    if not found or found.group(1) != version:
        return [f"CHANGELOG.md: a versão mais nova devia ser {version}"]
    return []


def main(args):
    simple = {"licencas": check_licenses, "ligacoes": check_links, "privado": check_private, "versao": check_version}
    if len(args) == 1 and args[0] in simple:
        return report(args[0], simple[args[0]]())
    if args == ["creditos"]:
        return report("creditos", write_credits())
    if len(args) == 3 and args[0] == "commits":
        return report("commits", check_commits(args[1], args[2]))
    if len(args) == 3 and args[0] == "pr":
        wanted, base, commit = read_receipt(args[2])
        text = Path(args[1]).read_text(encoding="utf-8")
        return report("pr", check_pull_request(text, wanted, trailers("Implementado-por", base, commit)))
    if len(args) in (2, 4, 6) and args[0] == "demo" and all(word in ("--fotos", "--tela") for word in args[2::2]):
        import demo
        more = dict(zip(args[2::2], args[3::2]))
        return report("demo", demo.check_demo(args[1], demo.build_folder(), more.get("--fotos"), more.get("--tela")))
    print(__doc__)
    return 2


if __name__ == "__main__":
    try:
        sys.exit(main(sys.argv[1:]))
    except Problem as problem:
        sys.exit(f"erro: {problem}")
