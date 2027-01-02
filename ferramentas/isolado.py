#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Valida um commit dentro do Docker, sem lhe dar rede, pasta nem senha desta máquina. Guia em docs/docker.md.

    isolado.py [COMMIT ou RAMO] [--base RAMO] [--versao]

Nada daqui é montado na imagem: o commit entra por um cano e o recibo sai por outro. Rode da sua cópia, na develop: assim as regras
do isolamento são as suas, e não as que vieram na mudança.
"""
import argparse
import codecs
import contextlib
import json
import subprocess
import sys
import tempfile
import threading
import uuid
from pathlib import Path

import pesado
import validar
from comum import ROOT, Problem, git, tip

IMAGE = "atelie:local"
LIMIT_S = 5400
MOST = 1 << 20                                             # um recibo não chega a 10 KB
# O que a mudança escreve na tela vai pela saída de erro. Pela outra só sai o recibo.
INSIDE = """set -e
cat > /tmp/pedido
git init -q -b vazio /tmp/atelie && cd /tmp/atelie
git fetch -q /tmp/pedido 'refs/*:refs/*' && rm /tmp/pedido
git checkout -q pedido
python3 ferramentas/validar.py rodar --completa "$@" >&2
cat out/recibos/*.json"""


def fence(name):
    """As grades. Os tetos são os mesmos de fora. O de memória vale para tudo o que houver lá dentro, também a pasta de trabalho, e não há troca com o disco."""
    memory, threads = str(pesado.ceiling()), str(pesado.processors())
    return ["docker", "run", "--rm", "--interactive", "--init", "--name", name, "--pull", "never", "--network", "none", "--log-driver", "none", "--read-only",
            "--tmpfs", "/tmp:exec,mode=1777",
            "--memory", memory, "--memory-swap", memory, "--cpus", threads, "--cpu-shares", "256", "--pids-limit", "512", "--cap-drop", "ALL", "--security-opt", "no-new-privileges",
            "--env", f"ATELIE_MEMORIA={pesado.ceiling() >> 20}m", "--env", f"ATELIE_PROCESSADORES={threads}", IMAGE]


def pack(commit, base, name, file):
    """Só os commits e as pontas que o validador olha. O resto da sua cópia, como o endereço do servidor e os outros ramos, fica."""
    with tempfile.TemporaryDirectory(prefix="atelie-isolado-") as place:
        git("init", "-q", "--bare", place)
        Path(place, "objects/info/alternates").write_text(git("rev-parse", "--path-format=absolute", "--git-path", "objects") + "\n", encoding="utf-8")
        points = {"heads/pedido": commit, f"remotes/origin/{name}": base, "remotes/origin/develop": tip("develop"), "remotes/origin/main": tip("main")}
        for point, where in points.items():
            if where:
                git("update-ref", f"refs/{point}", where, cwd=place)
        subprocess.run(["git", "bundle", "create", "-q", "-", "--all"], cwd=place, stdout=file, check=True)
    file.seek(0)


def ready():
    try:
        if subprocess.run(["docker", "version"], capture_output=True).returncode:
            raise Problem("o Docker não responde: ligue-o e tente de novo")
    except FileNotFoundError:
        raise Problem("não achei o Docker: veja docs/docker.md") from None
    if subprocess.run(["docker", "image", "inspect", IMAGE], capture_output=True).returncode:
        raise Problem("falta montar a imagem, uma vez: docker compose build")


def letters(text):
    """O que se diz lá dentro vem de código de estranho: passa só o que é letra. Código de terminal apaga a tela e mexe no que você copiou."""
    return "".join(letter for letter in text if letter.isprintable() or letter in "\n\t")


def show(pipe):
    decode = codecs.getincrementaldecoder("utf-8")("replace").decode
    for part in iter(lambda: pipe.read1(65536), b""):
        with contextlib.suppress(OSError):                 # ninguém mais lê a tela: o cano se esvazia assim mesmo, ou lá dentro tudo para
            sys.stderr.write(letters(decode(part)))
            sys.stderr.flush()


def run(commit, base, options):
    """O que saiu pelo cano do recibo, ou vazio se a mudança não passou."""
    name, turn, late = f"atelie-{uuid.uuid4().hex[:12]}", pesado.Turn(), threading.Event()
    remove = ["docker", "rm", "--force", name]
    extra = ["--base", options.base, *(["--versao"] if options.versao else [])]
    with tempfile.TemporaryFile() as file:
        pack(commit, base, options.base, file)
        turn.take()
        # Quem conta o tempo está aqui fora, onde a mudança não o alcança. O timeout de dentro é para o caso de este programa ser morto.
        clock = threading.Timer(LIMIT_S, lambda: (late.set(), subprocess.run(remove, capture_output=True)))
        clock.daemon = True
        clock.start()
        try:
            process = subprocess.Popen([*fence(name), "timeout", "-k", "5", str(LIMIT_S + 60), "sh", "-c", INSIDE, "sh", *extra], stdin=file, stdout=subprocess.PIPE, stderr=subprocess.PIPE)
            screen = threading.Thread(target=show, args=[process.stderr], daemon=True)
            screen.start()
            said = process.stdout.read(MOST)
            more = process.stdout.read(1)
            if more:
                raise Problem("saiu coisa demais no lugar do recibo")
            code = process.wait()
            screen.join(5)
        finally:
            clock.cancel()
            subprocess.run(remove, capture_output=True)
            turn.give()
    if late.is_set():
        raise Problem(f"passou de {LIMIT_S // 60} minutos")
    if code == 137:
        raise Problem("foi morto à força: passou do teto de memória")
    return b"" if code else said


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("commit", nargs="?", default="HEAD")
    parser.add_argument("--base", default="develop")
    parser.add_argument("--versao", action="store_true")
    options = parser.parse_args()
    pesado.close_when_told()
    pesado.give_way()
    commit = git("rev-parse", "--verify", f"{options.commit}^{{commit}}")
    base = validar.find_base(options.base, commit)
    changed = git("diff", "--name-only", base, commit, "--", "ferramentas", "validador")  # também arquivo novo, que pode tomar o lugar de um conhecido
    ready()
    said = run(commit, base, options)
    if not said:
        print("\nREPROVADO no isolamento: sem recibo")
        return 1
    # Lá dentro rodou código de outra pessoa: aqui fora se confere se o recibo fala mesmo do commit pedido, com todas as etapas.
    try:
        receipt = json.loads(said)
    except (ValueError, RecursionError):
        raise Problem("o que saiu não é um recibo") from None
    if validar.check_receipt(receipt) != (commit, base):
        raise Problem("o recibo que saiu é de outro commit")
    path = ROOT / "out" / "recibos" / f"{commit[:12]}{'-versao' if options.versao else ''}.json"
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(json.dumps(receipt, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
    print(f"\nAPROVADO no isolamento {commit[:12]}\nhash   {receipt['hash']}\nrecibo {path.relative_to(ROOT)}")
    if changed:
        print("ATENÇÃO: esta mudança mexe no validador, e foi o dela que rodou. Leia-a antes de acreditar no resultado")
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except Problem as problem:
        sys.exit(f"isolado: {letters(str(problem))}")
    except KeyboardInterrupt:
        sys.exit(130)
