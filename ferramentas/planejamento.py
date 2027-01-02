#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Marcos e tarefas. A fonte é planejamento/marcos.toml; o ROTEIRO.md e o GitHub saem dela.

    planejamento.py conferir                 campos, dependências e ROTEIRO.md em dia
    planejamento.py gerar                    escreve o ROTEIRO.md
    planejamento.py github REPO [--enviar]   mostra o que falta criar no GitHub; com --enviar, cria
"""
import json
import subprocess
import sys

from comum import ROOT, Problem, read_toml, report

SOURCE, TARGET = "planejamento/marcos.toml", "ROTEIRO.md"
FIELDS = ("id", "titulo", "valor", "pronto", "quem", "tamanho")
SIZES = {"P": "até meio dia", "M": "um ou dois dias", "G": "mais que isso; dividir se der"}


def load(root=ROOT):
    return read_toml(root / SOURCE)["marco"]


def tasks(milestones):
    return [(milestone, task) for milestone in milestones for task in milestone.get("tarefa", [])]


def check(milestones):
    order = {}
    problems = [f"marco {m.get('versao', position)}: falta '{f}'" for position, m in enumerate(milestones, 1)
                for f in ("numero", "versao", "nome", "entrega", "prova", "tarefa") if not m.get(f)]
    for position, (milestone, task) in enumerate(tasks(milestones)):
        name = task.get("id") or f"tarefa {position + 1}"
        problems += [f"{name}: falta '{field}'" for field in FIELDS if not str(task.get(field, "")).strip()]
        if name in order:
            problems.append(f"{name}: número repetido")
        if not name.startswith(f"{milestone.get('numero')}."):
            problems.append(f"{name}: não combina com o marco {milestone.get('numero')}")
        if task.get("tamanho") not in SIZES:
            problems.append(f"{name}: tamanho é P, M ou G")
        if task.get("quem") not in ("qualquer", "manutenção"):
            problems.append(f"{name}: quem é 'qualquer' ou 'manutenção'")
        # A dependência vem antes na lista. Isso também impede volta em círculo.
        problems += [f"{name}: depende de {other}, que não vem antes" for other in task.get("depende", []) if other not in order]
        order[name] = position
    return problems


def cell(text):
    return text.replace("|", "\\|")


def render(milestones):
    total = len(tasks(milestones))
    out = ["# Roteiro", "", f"<!-- Gerado por ferramentas/planejamento.py a partir de {SOURCE}. Não edite aqui. -->", "",
           f"{len(milestones)} marcos e {total} tarefas. Cada marco é uma versão publicada, com teste de regressão.", "",
           "- **Quem:** \"qualquer\" é tarefa boa para quem chega, pessoa ou IA: um teste diz se está certa. \"Manutenção\" mexe em imagem, "
           "movimento ou na ligação entre as partes.",
           "- **Tamanho:** " + "; ".join(f"{key}, {text}" for key, text in SIZES.items()) + ".",
           "- **Foto aprovada:** comparada lado a lado com a anterior ou com a referência, e com nota 8 ou mais de quem não escreveu e usa outro "
           "modelo. A manutenção olha todas.",
           "- **Tempo e memória medidos:** o teto se escreve na tarefa antes de começar, com a máquina usada, e se confere no fim.",
           "- A versão `0.1` do marco sai como `0.1.0`; o terceiro número é dos consertos, ou de um marco curto entre dois grandes.",
           "- Depois da `0.9` vem a `0.10`, e assim por diante. A `1.0.0` não tem data nem marco: sai quando quem criou o projeto disser.",
           "- O andamento fica nas tarefas do GitHub, não aqui.", ""]
    for milestone in milestones:
        out += [f"## {milestone['versao']} — {milestone['nome']}", "", f"**Entrega:** {milestone['entrega']}", "",
                f"**Prova da versão:** {milestone['prova']}", "",
                "| Tarefa | O quê | Para quê | Pronto quando | Depende de | Quem | Tam. |", "|---|---|---|---|---|---|---|"]
        out += ["| " + " | ".join([t["id"], cell(t["titulo"]), cell(t["valor"]), cell(t["pronto"]), ", ".join(t.get("depende", [])) or "—",
                                   t["quem"], t["tamanho"]]) + " |" for t in milestone["tarefa"]]
        out.append("")
    return "\n".join(out)


def body(task):
    needs = ", ".join(task.get("depende", [])) or "nada"
    return (f"**Para quê:** {task['valor']}\n\n**Pronto quando:** {task['pronto']}\n\n**Depende de:** {needs}\n\n"
            f"**Quem:** {task['quem']} · **Tamanho:** {task['tamanho']}\n\nRamo: `feature/{task['id']}-assunto`, a partir de `develop`. "
            "Regras em `CONTRIBUTING.md`; agentes de IA, em `AGENTS.md`.\n")


def gh(*args):
    done = subprocess.run(["gh", *args], capture_output=True, text=True)
    if done.returncode:
        raise Problem(f"gh {args[0]}: {done.stderr.strip()}")
    return done.stdout


def github(repo, send):
    """Cria só o que falta, pelo número entre colchetes. Pode rodar de novo sem repetir nada."""
    milestones = load()
    if check(milestones):
        raise Problem("o planejamento tem problema: rode 'conferir' antes")
    have = {m["title"]: m["number"] for m in json.loads(gh("api", f"repos/{repo}/milestones?state=all&per_page=100"))}
    titles = [i["title"] for i in json.loads(gh("issue", "list", "-R", repo, "--state", "all", "--limit", "1000", "--json", "title"))]
    done = {title.split("]")[0][1:] for title in titles if title.startswith("[")}
    made = 0
    for milestone in milestones:
        name = f"{milestone['versao']} {milestone['nome']}"
        if name not in have:
            print(f"marco   {name}")
            if send:
                gh("api", f"repos/{repo}/milestones", "-f", f"title={name}", "-f", f"description={milestone['entrega']}")
        for task in milestone["tarefa"]:
            if task["id"] in done:
                continue
            made += 1
            print(f"tarefa  [{task['id']}] {task['titulo']}")
            if send:
                gh("issue", "create", "-R", repo, "--title", f"[{task['id']}] {task['titulo']}", "--body", body(task), "--milestone", name)
    print(f"{made} tarefa(s) {'criadas' if send else 'a criar; nada foi enviado'}")


def main(args):
    command = args[0] if args else ""
    if command == "conferir":
        milestones = load()
        problems = check(milestones)
        target = ROOT / TARGET
        if not problems and (not target.exists() or target.read_text(encoding="utf-8") != render(milestones)):
            problems.append(f"{TARGET} está velho: rode ferramentas/planejamento.py gerar")
        return report("planejamento", problems)
    if command == "gerar":
        milestones = load()
        problems = check(milestones)
        if not problems:
            (ROOT / TARGET).write_text(render(milestones), encoding="utf-8")
        return report("planejamento", problems)
    if command == "github" and len(args) >= 2:
        github(args[1], "--enviar" in args[2:])
        return 0
    print(__doc__)
    return 2


if __name__ == "__main__":
    try:
        sys.exit(main(sys.argv[1:]))
    except Problem as problem:
        sys.exit(f"erro: {problem}")
