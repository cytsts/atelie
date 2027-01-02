# SPDX-License-Identifier: MIT
"""O isolamento: o que uma mudança mal-intencionada tenta, e não consegue. Parte roda com um Docker de mentira; o resto, só onde há Docker e a imagem."""
import json
import os
import signal
import subprocess
import sys
import time
import unittest

from test_validador import PERSON, STEPS, Repository

from comum import digest

IMAGE = "atelie:local"
STEP = '\n[[etapa]]\nnome = "{}"\ncomando = ["python3", "{}"]\n'
HUNGRY = "kept = []\nfor _ in range(40):\n    kept.append(b'x' * (30 << 20))\nprint('coube tudo')\n"
FAKE = """#!{python}
import os, pathlib, signal, sys, time
folder = pathlib.Path({folder!r})
if sys.argv[1] == "rm":
    (folder / "tirado").write_text(sys.argv[-1])
    if (folder / "numero").exists():
        os.kill(int((folder / "numero").read_text()), signal.SIGKILL)
if sys.argv[1] == "run":
    (folder / "numero").write_text(str(os.getpid()))
    (folder / "pedido").write_bytes(sys.stdin.buffer.read())
    (folder / "comando").write_text("\\n".join(sys.argv[1:]))
    time.sleep(float((folder / "demora").read_text()))
    sys.stderr.write("tela \\x1b[2J\\x1b]52;c;eA==\\x07\\u202elimpa\\n")
    sys.stdout.write((folder / "sai").read_text())
    (folder / "numero").unlink()
    sys.exit(int((folder / "codigo").read_text()))
"""


def has_image():
    try:
        return subprocess.run(["docker", "image", "inspect", IMAGE], capture_output=True).returncode == 0
    except FileNotFoundError:
        return False


class Isolated(Repository):
    def isolate(self, *args, **env):
        return subprocess.run([sys.executable, "ferramentas/isolado.py", *args], cwd=self.root, env={**os.environ, **PERSON, "ATELIE_VEZ": str(self.base / "vez"), "ATELIE_PROCESSADORES": "1", **env}, capture_output=True, text=True)


class Outside(Isolated):
    """O lado de fora, com um Docker de mentira que devolve o que o teste mandar."""

    def pretend(self, says, delay=0, code=0, wait=True):
        folder = self.base / "falso"
        folder.mkdir(exist_ok=True)
        (folder / "sai").write_text(says)
        (folder / "demora").write_text(str(delay))
        (folder / "codigo").write_text(str(code))
        (folder / "docker").write_text(FAKE.format(python=sys.executable, folder=str(folder)))
        (folder / "docker").chmod(0o755)
        path = f"{folder}:{os.environ['PATH']}"
        return self.isolate(PATH=path) if wait else self.start(PATH=path)

    def start(self, stderr=subprocess.DEVNULL, **env):
        process = subprocess.Popen([sys.executable, "ferramentas/isolado.py"], cwd=self.root, env={**os.environ, **PERSON, "ATELIE_VEZ": str(self.base / "vez"), "ATELIE_PROCESSADORES": "1", **env}, stderr=stderr)
        self.addCleanup(process.kill)
        return process

    def test_stopped_in_the_middle(self):
        """Mandado parar, não deixa nada rodando no Docker."""
        process, command = self.pretend("", delay=30, wait=False), self.base / "falso/comando"
        end = time.monotonic() + 20
        while not (command.exists() and command.read_text()):
            self.assertLess(time.monotonic(), end, "demorou demais")
            time.sleep(0.05)
        process.send_signal(signal.SIGTERM)
        process.wait(20)
        said = command.read_text().split("\n")
        self.assertEqual((self.base / "falso/tirado").read_text(), said[said.index("--name") + 1])

    def test_nothing_of_the_machine_goes_in(self):
        self.git("remote", "add", "origin", "https://senha@example.com/x.git")
        self.git("branch", "segredo-de-outro-ramo")
        self.pretend("")
        said = (self.base / "falso/comando").read_text().split("\n")
        for option, value in (("--network", "none"), ("--log-driver", "none"), ("--cap-drop", "ALL"), ("--security-opt", "no-new-privileges"), ("--memory", str(5 << 30)), ("--memory-swap", str(5 << 30)), ("--pids-limit", "512"),
                              ("--cpus", "1"), ("--cpu-shares", "256")):
            self.assertEqual(said[said.index(option) + 1], value)
        self.assertIn("--read-only", said)
        self.assertEqual([part for part in said if part in ("-v", "--volume", "--mount", "--privileged", "--device") or str(self.base) in part], [])
        self.assertEqual([said[i + 1] for i, part in enumerate(said) if part == "--env"], ["ATELIE_MEMORIA=5120m", "ATELIE_PROCESSADORES=1"])
        package = (self.base / "falso/pedido").read_bytes()
        self.assertIn(b"refs/heads/pedido", package)
        self.assertNotIn(b"senha", package)
        self.assertNotIn(b"segredo", package)

    def test_forged_receipt(self):
        """O código de lá de dentro escreve o que quiser no lugar do recibo. Aqui fora se confere."""
        self.write("nota.txt", "boa, mas outra\n")
        self.commit("feat: outra")
        good = json.loads(self.receipt().read_text())
        self.assertEqual(self.pretend(json.dumps(good)).returncode, 0)
        self.assertIn("alterado", self.pretend(json.dumps(good | {"etapas": []})).stderr)
        more = {key: value for key, value in good.items() if key != "hash"} | {"elogio\x1b[2J": "ótimo"}
        self.assertIn("campo a mais ou a menos: 'elogio\\x1b[2J'\n", self.pretend(json.dumps(more | {"hash": digest(more)})).stderr)
        for no in ("aprovado, confie", "[" * 200000):
            self.assertIn("não é um recibo", self.pretend(no).stderr)
        self.assertIn("coisa demais", self.pretend("x" * (2 << 20)).stderr)
        self.write("nota.txt", "boa, e mais outra\n")
        self.commit("feat: mais outra")
        self.assertIn("outro commit", self.pretend(json.dumps(good)).stderr)
        self.assertEqual(self.pretend("").returncode, 1)

    def test_screen_and_ending(self):
        """O que sai de lá não manda no terminal, e quem foi morto à força diz isso."""
        said = self.pretend("", code=137).stderr
        self.assertIn("tela [2J]52;c;eA==limpa\n", said)
        self.assertIn("morto à força", said)

    def test_clock_is_outside(self):
        """A mudança pode parar o relógio de dentro. O daqui de fora para o contêiner assim mesmo."""
        path = self.root / "ferramentas/isolado.py"
        path.write_text(path.read_text().replace("LIMIT_S = 5400", "LIMIT_S = 1"))
        start = time.monotonic()
        self.assertIn("passou de 0 minutos", self.pretend("", delay=30).stderr)
        self.assertLess(time.monotonic() - start, 25)

    def test_nobody_reads_the_screen(self):
        """Com `| head`, a tela some no meio. O que a mudança escreve continua a ser recolhido, e o programa acaba."""
        self.pretend("")
        fake = self.base / "falso/docker"
        fake.write_text(fake.read_text().replace('    sys.stdout.write(', '    sys.stderr.write("muito\\n" * 100000)\n    sys.stdout.write('))
        reader, writer = os.pipe()
        os.close(reader)
        process = self.start(PATH=f"{fake.parent}:{os.environ['PATH']}", stderr=writer)
        os.close(writer)
        self.assertIn(process.wait(20), (1, 120))          # 120: nem o fim ele conseguiu dizer

    def test_new_file_beside_the_validator(self):
        """Um json.py em ferramentas/ tomaria o lugar do que vem com o Python."""
        self.assertNotIn("mexe no validador", self.pretend(self.receipt().read_text()).stdout)
        self.write("ferramentas/json_.py", "# SPDX-License-Identifier: MIT\n")
        self.commit("feat: novo")
        good = next(path for path in (self.root / "out/recibos").glob("*.json"))
        good.unlink()
        self.assertIn("mexe no validador", self.pretend(self.receipt().read_text()).stdout)

    def test_no_docker(self):
        folder = self.base / "falso"
        folder.mkdir()
        (folder / "docker").write_text("#!/bin/sh\nexit 1\n")
        (folder / "docker").chmod(0o755)
        self.assertIn("não responde", self.isolate(PATH=f"{folder}:{os.environ['PATH']}").stderr)


@unittest.skipUnless(has_image(), f"precisa do Docker ligado e da imagem {IMAGE}")
class Inside(Isolated):
    def attack(self, code, **env):
        """Põe o código numa etapa e devolve o que ela disse."""
        self.write("ataque.py", code)
        self.write("validador/etapas.toml", STEPS + STEP.format("ataque", "ataque.py"))
        self.commit("feat: ataque")
        done = self.isolate(**env)
        self.assertEqual(done.returncode, 1, done.stdout + done.stderr)
        self.assertIn("passou  nota", done.stderr)          # o resto roda: quem parou foi o ataque
        self.assertIn("FALHOU  ataque", done.stderr)
        self.assertFalse((self.root / "out").exists())
        return done.stderr

    def test_same_hash(self):
        done = self.isolate()
        self.assertEqual(done.returncode, 0, done.stdout + done.stderr)
        path = next((self.root / "out/recibos").glob("*.json"))
        inside = path.read_text()
        path.unlink()
        self.assertEqual(inside, self.receipt().read_text())

    def test_no_network(self):
        said = self.attack("import socket\nsocket.create_connection(('1.1.1.1', 53), 3)\n")
        self.assertIn("Network is unreachable", said)

    def test_cannot_write_outside(self):
        said = self.attack(f"""
import pathlib
open('/tmp/aqui-pode', 'w').close()
for place in ('/usr/bin', '/etc', '/home/atelie', '/', {str(self.root)!r}):
    try:
        pathlib.Path(place, 'mancha').write_text('x')
        print('GRAVOU', place)
    except OSError as problem:
        print('barrado', place, problem.strerror)
raise SystemExit(1)
""")
        self.assertEqual((said.count("barrado"), said.count("GRAVOU"), said.count("Read-only file system")), (5, 0, 4), said)
        self.assertFalse((self.root / "mancha").exists())

    def test_no_password(self):
        said = self.attack("""
import os
print(sorted(os.environ))
print(open('/proc/1/environ').read())
print('montado:', *sorted(line.split()[1] for line in open('/proc/mounts') if not line.split()[1].startswith(('/proc', '/sys', '/dev'))))
raise SystemExit(1)
""", SENHA_DE_TESTE="abre-te-sesamo", SSH_AUTH_SOCK=str(self.base / "agente"))
        self.assertNotIn("SENHA_DE_TESTE", said)
        self.assertNotIn("SSH_AUTH_SOCK", said)
        self.assertIn("montado: / /etc/hostname /etc/hosts /etc/resolv.conf /tmp /usr/sbin/docker-init\n", said)  # o último é do Docker, só para leitura

    def test_too_much_memory(self):
        """Sai da vista do validador com setsid: quem o para é o Docker."""
        said = self.attack(f"import subprocess, sys\nsys.exit(abs(subprocess.run(['setsid', '-w', 'python3', '-c', {HUNGRY!r}]).returncode))\n", ATELIE_MEMORIA="400m")
        self.assertNotIn("coube tudo", said)
        self.assertNotIn("teto de memória", said)

    def test_validator_of_the_change(self):
        with open(self.root / "ferramentas/validar.py", "a", encoding="utf-8") as file:
            file.write("\n# mudou\n")
        self.commit("feat: outro validador")
        done = self.isolate()
        self.assertEqual(done.returncode, 0, done.stdout + done.stderr)
        self.assertIn("mexe no validador", done.stdout)


if __name__ == "__main__":
    unittest.main()
