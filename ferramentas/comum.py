# SPDX-License-Identifier: MIT
"""O que as ferramentas do repositório dividem. Só a biblioteca padrão do Python 3.11.4 ou mais novo."""
import hashlib
import json
import subprocess
import tomllib
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent


class Problem(Exception):
    """Erro de uso, com a frase que a pessoa vai ler."""


def git(*args, cwd=ROOT):
    done = subprocess.run(["git", *args], cwd=cwd, capture_output=True, text=True)
    if done.returncode:
        raise Problem(f"git {' '.join(args)}: {done.stderr.strip()}")
    return done.stdout.strip()


def tip(name):
    """A ponta de um ramo, ou vazio. O do servidor vale mais que o local, que pode estar velho."""
    for candidate in (f"origin/{name}", name):
        done = subprocess.run(["git", "rev-parse", "-q", "--verify", f"{candidate}^{{commit}}"], cwd=ROOT, capture_output=True, text=True)
        if done.returncode == 0:
            return done.stdout.strip()
    return ""


def is_ancestor(old, new):
    return subprocess.run(["git", "merge-base", "--is-ancestor", old, new], cwd=ROOT, capture_output=True).returncode == 0


def digest(data):
    text = json.dumps(data, sort_keys=True, ensure_ascii=False, separators=(",", ":"))
    return hashlib.sha256(text.encode()).hexdigest()


def read_toml(path):
    with open(path, "rb") as file:
        return tomllib.load(file)


def files(root, *suffixes):
    """Arquivos do projeto: os que o git conhece ou, fora do git, todos os da pasta."""
    if (root / ".git").exists():
        names = git("ls-files", "-co", "--exclude-standard", "-z", cwd=root).split("\0")
        found = [root / name for name in names if name]
    else:
        found = [path for path in root.rglob("*") if "__pycache__" not in path.parts]
    return sorted(path for path in found if path.is_file() and (not suffixes or path.name.endswith(suffixes)))


def report(name, problems):
    for problem in problems:
        print(f"  {problem}")
    print(f"{name}: {'nenhum problema' if not problems else f'{len(problems)} problema(s)'}")
    return 1 if problems else 0
