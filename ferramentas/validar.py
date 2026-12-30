#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Valida um commit e entrega um hash que se repete em qualquer máquina. Limites em docs/validador.md.

    validar.py rodar [--base RAMO] [--versao]     valida o commit atual e grava o recibo
    validar.py rodar --aqui                       confere a pasta como está, sem recibo
    validar.py conferir RECIBO [--refazer] [--base RAMO] [--validador-novo]
"""
import argparse
import io
import json
import os
import subprocess
import sys
import tarfile
import tempfile
import tomllib
from pathlib import Path

from comum import ROOT, Problem, digest, git, read_toml

STEPS = "validador/etapas.toml"
# Tudo o que decide o resultado. Mudou um destes, mudou o validador.
JUDGES = (STEPS, "ferramentas/comum.py", "ferramentas/conferir.py", "ferramentas/planejamento.py", "ferramentas/validar.py")
LIMIT_S = 600


def judge_at(commit):
    """Resumo do validador que está dentro de um commit. Vazio se o commit ainda não o tinha."""
    listed = git("ls-tree", "-r", commit, "--", *JUDGES)
    return digest(sorted(line.split()[2:] for line in listed.splitlines())) if listed else ""


def is_ancestor(old, new):
    return subprocess.run(["git", "merge-base", "--is-ancestor", old, new], cwd=ROOT, capture_output=True).returncode == 0


def find_base(name, commit):
    """A ponta do ramo de destino, que o trabalho precisa trazer: assim o que se testa é igual ao que fica depois da junção.

    O ramo do servidor vale mais que o local, que pode estar velho."""
    for candidate in (f"origin/{name}", name):
        found = subprocess.run(["git", "rev-parse", "-q", "--verify", f"{candidate}^{{commit}}"], cwd=ROOT, capture_output=True, text=True)
        if found.returncode == 0:
            tip = found.stdout.strip()
            if not is_ancestor(tip, commit):
                raise Problem(f"o ramo não traz a '{name}' mais nova ({tip[:12]}): git merge {candidate}, e valide de novo")
            return tip
    raise Problem(f"não achei o ramo '{name}': diga outro com --base")


def run_steps(folder, values, release):
    """Roda tudo mesmo se algo falhar, para mostrar todos os problemas de uma vez."""
    passed, ok = [], True
    with tempfile.TemporaryDirectory(prefix="atelie-casa-") as home:
        env = {"PATH": os.environ["PATH"], "HOME": home, "LANG": "C.UTF-8", "PYTHONDONTWRITEBYTECODE": "1"}
        for step in read_toml(folder / STEPS)["etapa"]:
            if step.get("quando", "sempre") == "versao" and not release:
                continue
            in_repository = step.get("onde", "copia") == "repositorio"
            if in_repository and not values:
                continue
            command = [part.format(**values) for part in step["comando"]]
            try:
                done = subprocess.run(command, cwd=ROOT if in_repository else folder, env=env, capture_output=True, text=True, timeout=LIMIT_S)
                good, output = done.returncode == 0, done.stdout + done.stderr
            except (subprocess.TimeoutExpired, OSError) as problem:
                good, output = False, str(problem)
            print(f"{'passou ' if good else 'FALHOU '} {step['nome']}")
            if good:
                passed.append(step["nome"])
            else:
                ok = False
                print("\n".join(f"        {line}" for line in output.strip().splitlines()[-25:]))
    return passed, ok


def validate(commit, base, release):
    """Roda numa cópia limpa do commit e devolve o recibo, ou None se algo falhou."""
    if judge_at("HEAD") != judge_at(commit) or git("status", "--porcelain"):
        raise Problem("o validador desta pasta não é o do commit, ou há mudança não guardada: vá para o commit com a pasta limpa")
    packed = subprocess.run(["git", "archive", "--format=tar", commit], cwd=ROOT, capture_output=True, check=True).stdout
    with tempfile.TemporaryDirectory(prefix="atelie-valida-") as place:
        with tarfile.open(fileobj=io.BytesIO(packed)) as tar:
            tar.extractall(place, filter="data")
        passed, ok = run_steps(Path(place), {"base": base, "commit": commit}, release)
    if not ok:
        return None
    # Sem hora nem máquina: por isso o hash se repete.
    data = {"formato": 1, "commit": commit, "arvore": git("rev-parse", f"{commit}^{{tree}}"), "base": base,
            "validador": judge_at(commit), "versao": release, "etapas": passed, "resultado": "aprovado"}
    return {**data, "hash": digest(data)}


def run(options):
    if options.aqui:
        return 0 if run_steps(ROOT, {}, options.versao)[1] else 1
    commit = git("rev-parse", "HEAD")
    receipt = validate(commit, find_base(options.base, commit), options.versao)
    if not receipt:
        print("\nREPROVADO: sem recibo")
        return 1
    path = ROOT / "out" / "recibos" / f"{commit[:12]}{'-versao' if options.versao else ''}.json"
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(json.dumps(receipt, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
    print(f"\nAPROVADO {commit[:12]}\nhash   {receipt['hash']}\nrecibo {path.relative_to(ROOT)}")
    return 0


def check(options):
    try:
        receipt = json.loads(Path(options.recibo).read_text(encoding="utf-8"))
        claimed = receipt.pop("hash")
        commit, base = receipt["commit"], receipt["base"]
    except (OSError, ValueError, KeyError, TypeError, AttributeError) as problem:
        raise Problem(f"recibo ilegível: {problem}") from None
    if digest(receipt) != claimed or receipt.get("formato") != 1 or receipt.get("resultado") != "aprovado":
        raise Problem("o recibo foi alterado: o hash não bate")
    if git("rev-parse", "--verify", f"{commit}^{{commit}}") != commit or git("rev-parse", f"{commit}^{{tree}}") != receipt["arvore"]:
        raise Problem("o recibo não fala deste commit")
    if judge_at(commit) != receipt["validador"]:
        raise Problem("o recibo foi feito com outro validador")
    if base != find_base(options.base, commit):
        raise Problem(f"a base mudou desde o recibo: valide de novo sobre '{options.base}'")
    steps = [step["nome"] for step in tomllib.loads(git("show", f"{commit}:{STEPS}"))["etapa"]
             if step.get("quando", "sempre") == "sempre" or receipt["versao"]]
    if receipt["etapas"] != steps:
        raise Problem("o recibo não traz todas as etapas")
    if judge_at(base) != receipt["validador"] and not options.validador_novo:
        raise Problem("esta mudança mexe no validador: a manutenção precisa ler e usar --validador-novo")
    if options.refazer:
        again = validate(commit, base, receipt["versao"])
        if not again or again["hash"] != claimed:
            raise Problem("refeito aqui, o resultado foi outro")
    print(f"CONFERE {commit[:12]} {claimed}" + ("" if options.refazer else "\n        só o recibo; para provar o resultado, use --refazer"))
    return 0


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    commands = parser.add_subparsers(required=True, metavar="comando")
    first = commands.add_parser("rodar")
    first.add_argument("--base", default="develop")
    first.add_argument("--versao", action="store_true")
    first.add_argument("--aqui", action="store_true")
    first.set_defaults(action=run)
    second = commands.add_parser("conferir")
    second.add_argument("recibo")
    second.add_argument("--base", default="develop")
    second.add_argument("--refazer", action="store_true")
    second.add_argument("--validador-novo", action="store_true")
    second.set_defaults(action=check)
    options = parser.parse_args()
    return options.action(options)


if __name__ == "__main__":
    try:
        sys.exit(main())
    except Problem as problem:
        sys.exit(f"erro: {problem}")
