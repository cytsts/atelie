#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Uma cópia de trabalho por tarefa e por agente. Cada uma é um clone inteiro e pode ficar em outro disco.

    copia.py criar TAREFA AGENTE [--em PASTA]    clona e abre o ramo feature/TAREFA-assunto
    copia.py listar [--em PASTA]
    copia.py apagar TAREFA AGENTE [--em PASTA]   só se não houver trabalho que se perca

A pasta é a de --em, a da variável ATELIE_COPIAS ou atelie-copias, ao lado do repositório.
"""
import argparse
import os
import re
import shutil
import subprocess
import sys
import unicodedata
from pathlib import Path

import planejamento
from comum import ROOT, Problem, git


def slug(title):
    plain = unicodedata.normalize("NFKD", title).encode("ascii", "ignore").decode().lower()
    return "-".join([word for word in re.findall(r"[a-z0-9]+", plain) if word not in ("de", "do", "da", "e", "com", "a", "o", "para")][:4])


def place(options):
    if not re.fullmatch(r"[a-z0-9][a-z0-9-]*", options.agente):
        raise Problem("nome do agente: só letra minúscula sem acento, número e traço")
    found = [task for _, task in planejamento.tasks(planejamento.load()) if task["id"] == options.tarefa]
    if not found:
        raise Problem(f"a tarefa {options.tarefa} não está no roteiro")
    return Path(options.em).resolve() / options.agente / options.tarefa, found[0]


def create(options):
    target, task = place(options)
    if target.exists():
        raise Problem(f"já existe: {target}")
    remotes = git("remote").split()
    source = git("remote", "get-url", "origin") if "origin" in remotes else str(ROOT)
    target.parent.mkdir(parents=True, exist_ok=True)
    # --no-hardlinks: nem os objetos do git são divididos entre as cópias.
    done = subprocess.run(["git", "clone", "-q", "--no-hardlinks", "--branch", "develop", source, str(target)], capture_output=True, text=True)
    if done.returncode:
        raise Problem(f"não consegui clonar: {done.stderr.strip()}")
    for key in ("user.name", "user.email"):
        value = subprocess.run(["git", "config", key], cwd=ROOT, capture_output=True, text=True).stdout.strip()
        if value:
            git("config", key, value, cwd=target)
    branch = f"feature/{task['id']}-{slug(task['titulo'])}"
    git("checkout", "-q", "-b", branch, cwd=target)
    print(f"{target}\nramo   {branch}\npronto quando: {task['pronto']}")


def unsaved(folder):
    """O que se perderia ao apagar a cópia."""
    reasons = []
    if git("status", "--porcelain", cwd=folder):
        reasons.append("há arquivo não guardado")
    if git("stash", "list", cwd=folder):
        reasons.append("há mudança no stash")
    # HEAD e etiquetas também: um commit fora de ramo não aparece em --branches.
    if git("log", "--oneline", "HEAD", "--branches", "--tags", "--not", "--remotes", cwd=folder):
        reasons.append("há commit que não foi enviado")
    return reasons


def remove(options):
    target, _ = place(options)
    if target.is_symlink() or not (target / ".git").is_dir():
        raise Problem(f"não é uma cópia de trabalho: {target}")
    reasons = unsaved(target)
    if reasons:
        raise Problem(f"não apaguei {target}: {'; '.join(reasons)}")
    shutil.rmtree(target)
    print(f"apagada: {target}")


def show(options):
    for folder in sorted(Path(options.em).glob("*/*/.git")):
        copy = folder.parent
        print(f"{copy.name:6} {copy.parent.name:12} {git('branch', '--show-current', cwd=copy):40} {'; '.join(unsaved(copy)) or 'tudo enviado'}")


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    commands = parser.add_subparsers(required=True, metavar="comando")
    for name, action in (("criar", create), ("apagar", remove), ("listar", show)):
        command = commands.add_parser(name)
        if name != "listar":
            command.add_argument("tarefa")
            command.add_argument("agente")
        command.add_argument("--em", default=os.environ.get("ATELIE_COPIAS", ROOT.parent / "atelie-copias"))
        command.set_defaults(action=action)
    options = parser.parse_args()
    options.action(options)


if __name__ == "__main__":
    try:
        sys.exit(main())
    except Problem as problem:
        sys.exit(f"erro: {problem}")
