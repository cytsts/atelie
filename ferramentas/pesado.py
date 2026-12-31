# SPDX-License-Identifier: MIT
"""Roda um comando com teto de memória e de tempo, e deixa um trabalho pesado por vez na máquina.

O teto é a soma do comando e de tudo o que ele abre, olhada cinco vezes por segundo. Evita que a máquina trave; não segura código mal-intencionado:
para isso existe o Docker, em docs/docker.md.
"""
import fcntl
import os
import re
import signal
import subprocess
import sys
import tempfile
import time
from pathlib import Path

from comum import Problem

GIGA = 1 << 30
# Um lugar só para todas as cópias. Não sai de TMPDIR, que muda de um programa para outro e daria duas filas. ATELIE_VEZ é para os testes.
QUEUE = os.environ.get("ATELIE_VEZ") or f"/tmp/atelie-pesado-{os.getuid()}.vez"


def ceiling():
    """O mesmo teto e a mesma variável do compose.yml, como 5g ou 800m."""
    text = os.environ.get("ATELIE_MEMORIA") or "5g"
    found = re.fullmatch(r"(\d+)([gm])b?", text.lower())
    if not found or not int(found[1]):
        raise Problem(f"ATELIE_MEMORIA é um número com g ou m, como 5g, e não '{text}'")
    return int(found[1]) * (GIGA if found[2] == "g" else GIGA >> 10)


def free():
    with open("/proc/meminfo", encoding="ascii") as file:
        return next(int(line.split()[1]) * 1024 for line in file if line.startswith("MemAvailable"))


def jobs():
    """Quantos arquivos compilar juntos: cada um pode gastar perto de 0,7 GB."""
    return max(1, min(os.cpu_count() or 1, int(min(ceiling(), free()) / (0.7 * GIGA))))


def family(session):
    """Os processos que o comando abriu e o quanto gastam, sem contar o que é só arquivo aberto."""
    members, used = [], 0
    for entry in os.scandir("/proc"):
        if not entry.name.isdigit():
            continue
        try:
            fields = Path(entry.path, "stat").read_text(encoding="utf-8", errors="replace").rpartition(")")[2].split()
            if int(fields[3]) != session or fields[0] == "Z":
                continue
            status = Path(entry.path, "status").read_text(encoding="utf-8", errors="replace")
        except (OSError, IndexError, ValueError):
            continue                                       # acabou enquanto se olhava
        members.append(int(entry.name))
        used += 1024 * sum(int(size) for size in re.findall(r"^Rss(?:Anon|Shmem):\s+(\d+)", status, re.M))
    return members, used


def stop(session):
    """Para o comando e o que ele tiver deixado aberto."""
    for _ in range(20):
        members, _used = family(session)
        if not members:
            return
        for member in members:
            try:
                os.kill(member, signal.SIGKILL)
            except ProcessLookupError:
                pass
        time.sleep(0.05)


def close_when_told():
    """Quem manda o validador parar não pode deixar a compilação rodando sozinha: o pedido vira saída, e `run` fecha tudo."""
    for number in (signal.SIGTERM, signal.SIGHUP):
        signal.signal(number, lambda number, _frame: sys.exit(128 + number))


def run(command, folder, env, seconds, turn=None):
    """Devolve se deu certo, o que o comando escreveu e o máximo de memória que gastou.

    O comando herda a vez: se o validador for morto à força, a fila só anda quando o que ele abriu acabar."""
    limit, most, reason = ceiling(), 0, ""
    with tempfile.TemporaryFile() as output:
        try:
            process = subprocess.Popen(command, cwd=folder, env=env, stdin=subprocess.DEVNULL, stdout=output, stderr=subprocess.STDOUT,
                                       start_new_session=True, pass_fds=[turn.file.fileno()] if turn and turn.file else [])
        except OSError as problem:
            return False, str(problem), 0
        end = time.monotonic() + seconds
        try:
            while True:
                try:
                    process.wait(0.2)
                    break
                except subprocess.TimeoutExpired:
                    most = max(most, family(process.pid)[1])
                if most > limit:
                    reason = f"passou do teto de memória: {most / GIGA:.1f} GB, e o teto é {limit / GIGA:.1f} GB (ATELIE_MEMORIA)"
                elif time.monotonic() > end:
                    reason = f"passou de {seconds} segundos"
                if reason:
                    break
        finally:
            stop(process.pid)
            process.wait()
        output.seek(0)
        text = output.read().decode("utf-8", "replace")
    return process.returncode == 0 and not reason, f"{text}\n{reason}".strip(), most


class Turn:
    """A vez de usar a máquina. Quem chega depois espera; se quem estava nela cai, o sistema a libera sozinho."""

    def __init__(self):
        self.file = None

    def take(self):
        if self.file:
            return
        self.file = open(QUEUE, "a", encoding="ascii")
        try:
            fcntl.flock(self.file, fcntl.LOCK_EX | fcntl.LOCK_NB)
        except BlockingIOError:
            print("espera  outra validação está usando a máquina", flush=True)
            fcntl.flock(self.file, fcntl.LOCK_EX)

    def give(self):
        if self.file:
            self.file.close()
            self.file = None
