# SPDX-License-Identifier: MIT
"""O que já passou com este mesmo conteúdo não precisa rodar de novo. Fica ao lado do que foi compilado: pasta nova começa sem lembrar de nada."""
import hashlib
import json
import os
import platform
from pathlib import Path

NAME = "passou.json"


def content(path, known={}):                               # noqa: B006  a mesma lista a volta toda: vários testes olham os mesmos arquivos
    about = path.stat()
    key = str(path), about.st_mtime_ns, about.st_size
    if key not in known:
        with open(path, "rb") as file:
            known[key] = hashlib.file_digest(file, "sha256").hexdigest()
    return known[key], bool(about.st_mode & 0o100)         # deixar de ser programa também é mudar


def machine():
    """O que muda o resultado sem estar no repositório. Trocar o driver, o Python ou o compilador faz tudo rodar de novo."""
    said = [os.uname().release, os.uname().machine, platform.python_version(), platform.libc_ver()]
    try:
        said.append(Path("/proc/driver/nvidia/version").read_text(encoding="utf-8"))
    except OSError:
        pass
    for path in sorted([*Path("/usr/share/vulkan/icd.d").glob("*.json"), *Path("/usr/lib").glob("*-linux-gnu/libvulkan*.so"), *Path("/usr/bin").glob("*g++*"), *Path("/usr/bin").glob("clang*"), *Path("/usr/bin").glob("Xvfb"), *Path("/usr/bin").glob("setxkbmap"), *Path("/usr/bin").glob("cmake"), *Path("/usr/bin").glob("ninja"), *Path("/usr/bin").glob("git")]):
        if path.exists():
            said.append([str(path), path.stat().st_size, path.stat().st_mtime_ns])
    return said


def mark(what, files, root):
    """A marca de um trabalho: o que se roda, e o conteúdo de cada arquivo que ele olha."""
    seen = {os.path.relpath(path, root): content(path) for path in sorted(files)}
    return hashlib.sha256(json.dumps([what, seen, machine()], sort_keys=True).encode()).hexdigest()


class Memory:
    def __init__(self, folder):
        self.path = Path(folder) / NAME
        self.read()

    def read(self):
        try:
            self.known = dict(json.loads(self.path.read_text(encoding="utf-8")))
        except (OSError, ValueError, TypeError):
            self.known = {}

    def has(self, name, mark_):
        return self.known.get(name) == mark_

    def keep(self, marks):
        """Só a última de cada nome: a de antes não serve mais, e o arquivo não cresce."""
        self.read()                                        # uma etapa pode ter escrito nele enquanto isso
        self.known.update(marks)
        self.path.parent.mkdir(parents=True, exist_ok=True)
        new = self.path.with_suffix(".parte")
        new.write_text(json.dumps(self.known, indent=1, ensure_ascii=False) + "\n", encoding="utf-8")
        new.replace(self.path)
