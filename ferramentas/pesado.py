#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Roda um comando sem travar a máquina: teto de memória, de threads e de tempo, prioridade baixa e um trabalho pesado por vez.

    pesado.py COMANDO...      para o que se roda à mão, como: pesado.py cmake --build build

O teto de memória é a soma do comando e de tudo o que ele abre, olhada cinco vezes por segundo. Evita que a máquina trave; não segura código mal-intencionado:
para isso existe o Docker, em docs/docker.md.
"""
import fcntl
import os
import re
import signal
import subprocess
import sys
import tempfile
import threading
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


def processors():
    """Quantas threads usar: um quarto das que a máquina tem, e no mínimo duas. O resto é de quem está trabalhando nela."""
    text = os.environ.get("ATELIE_PROCESSADORES") or str(max(2, (os.cpu_count() or 1) // 4))
    if not re.fullmatch(r"[1-9]\d{0,3}", text):
        raise Problem(f"ATELIE_PROCESSADORES é um número maior que zero, e não '{text}'")
    return min(int(text), len(os.sched_getaffinity(0)))


def give_way():
    """Prende este programa, e tudo o que ele abrir, a essas threads, e deixa os outros passarem na frente. Chamar de novo não aperta mais."""
    def rank(thread):                                      # uma de cada núcleo antes da segunda de qualquer um: rendem mais
        try:
            text = Path(f"/sys/devices/system/cpu/cpu{thread}/topology/thread_siblings_list").read_text(encoding="ascii")
            return re.split("[,-]", text.strip())[0] != str(thread), thread
        except OSError:
            return False, thread
    os.sched_setaffinity(0, sorted(os.sched_getaffinity(0), key=rank)[:processors()])
    os.setpriority(os.PRIO_PROCESS, 0, max(15, os.getpriority(os.PRIO_PROCESS, 0)))


def free():
    with open("/proc/meminfo", encoding="ascii") as file:
        return next(int(line.split()[1]) * 1024 for line in file if line.startswith("MemAvailable"))


def jobs():
    """Quantos arquivos compilar juntos: cada um pode gastar perto de 0,7 GB."""
    return max(1, min(processors(), int(min(ceiling(), free()) / (0.7 * GIGA))))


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


def hold():
    """Segura o pedido de parar enquanto o comando nasce, e devolve quem o solta. Chegando antes de se saber quem é o comando, ninguém o fecharia."""
    asked, before = [], {}
    if threading.current_thread() is threading.main_thread():  # só ela recebe o pedido, e só ela pode trocar quem o atende
        for number in (signal.SIGTERM, signal.SIGHUP, signal.SIGINT):
            if callable(signal.getsignal(number)):         # o que este programa não atende o derruba na hora, com ou sem espera
                before[number] = signal.signal(number, lambda number, _frame: asked.append(number))

    def release():
        for number, handler in before.items():
            signal.signal(number, handler)
        for number in asked:
            signal.raise_signal(number)
    return release


def run(command, folder, env, seconds, live=False):
    """Devolve se deu certo, o que o comando escreveu e o máximo de memória que gastou. Com `live`, ele escreve direto na tela."""
    limit, most, reason = ceiling(), 0, ""
    with tempfile.TemporaryFile() as output:
        release = hold()
        try:
            process = subprocess.Popen(command, cwd=folder, env=env, stdin=subprocess.DEVNULL, stdout=None if live else output, stderr=None if live else subprocess.STDOUT, start_new_session=True)
        except OSError as problem:
            release()
            return False, str(problem), 0
        except BaseException:                              # erro de quem chamou, como byte nulo no comando: quem atendia o pedido de parar volta ao lugar
            release()
            raise
        end = time.monotonic() + seconds
        try:
            release()                                      # daqui em diante o `finally` fecha o comando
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


def card():
    """Quanto a placa de vídeo está ocupada, de 0 a 100, e quanta memória dela sobra. Sem quem responda, ela conta como livre."""
    try:
        said = subprocess.run(["nvidia-smi", "--query-gpu=utilization.gpu,memory.free", "--format=csv,noheader,nounits"], capture_output=True, text=True, timeout=10).stdout
        busy, left = said.splitlines()[0].split(",")
        return int(busy), int(left) << 20
    except (OSError, ValueError, IndexError, subprocess.TimeoutExpired):
        pass
    for path in Path("/sys/class/drm").glob("card*/device/gpu_busy_percent"):  # as da AMD
        try:
            return int(path.read_text(encoding="ascii")), 1 << 40
        except (OSError, ValueError):
            pass
    return 0, 1 << 40


def card_is_free(wait=600, rest=1.0):
    """Espera outro programa largar a placa: dois juntos nela atrasam os dois, e já travaram o computador. Um pico curto não conta."""
    end, warned, calm = time.monotonic() + wait, False, 0
    while True:
        busy, left = card()
        calm = calm + 1 if busy <= 50 and left >= GIGA else 0
        if calm == 2 or not busy and calm:
            return True
        if time.monotonic() > end:
            return False
        if not calm and not warned:
            warned = True
            print(f"espera  a placa de vídeo está ocupada: {busy}% de uso, {left / GIGA:.1f} GB livres", flush=True)
        time.sleep(rest)


class Turn:
    """A vez de usar a máquina. Quem chega depois espera; se quem estava nela cai, o sistema a libera sozinho.

    Morto com kill -9, o validador larga a vez e deixa aberto o que abriu: não há como evitar daqui."""

    def __init__(self):
        self.file = None

    def take(self):
        if self.file or os.environ.get("ATELIE_NA_VEZ"):   # quem nos abriu já está com a vez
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


def main(command):
    if not command:
        sys.exit(__doc__.strip())
    give_way()
    turn = Turn()
    turn.take()
    start = time.monotonic()
    try:
        # Sem -j, o CMake usa este tanto.
        env = {**os.environ, "ATELIE_NA_VEZ": "1", "CMAKE_BUILD_PARALLEL_LEVEL": str(jobs())}
        good, said, most = run(command, None, env, 3600, live=True)
    finally:
        turn.give()
    print(f"{said}\n{'passou' if good else 'FALHOU'}  em {time.monotonic() - start:.1f} s, com {processors()} threads e até {most / GIGA:.1f} GB".strip(), flush=True)
    return 0 if good else 1


if __name__ == "__main__":
    close_when_told()
    try:
        sys.exit(main(sys.argv[1:]))
    except Problem as problem:
        sys.exit(f"erro: {problem}")
