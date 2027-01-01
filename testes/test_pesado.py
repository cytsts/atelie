# SPDX-License-Identifier: MIT
"""O teto de memória e de tempo, a vez de cada um, e as etapas que dependem de outra ou de placa de vídeo."""
import contextlib
import fcntl
import io
import json
import os
import signal
import subprocess
import sys
import tempfile
import time
import unittest
from pathlib import Path
from unittest import mock

from test_validador import ROOT, STEPS, Repository

sys.path.insert(0, str(ROOT / "ferramentas"))
import pesado  # noqa: E402
import validar  # noqa: E402

HUNGRY = "import time\nkept = []\nfor _ in range(40):\n    kept.append(b'x' * (30 << 20))\n    time.sleep(.05)\n"


class Limits(unittest.TestCase):
    def run_here(self, *command, seconds=20):
        return pesado.run(command, ROOT, dict(os.environ), seconds)

    def test_memory_counts_what_the_command_opens(self):
        """Quem gasta é o neto do comando: é ele que o ninja e o ctest abrem."""
        with mock.patch.dict(os.environ, ATELIE_MEMORIA="300m"):
            good, said, most = self.run_here("sh", "-c", f"{sys.executable} -c \"$0\"; true", HUNGRY)
        self.assertFalse(good)
        self.assertIn("teto de memória", said)
        self.assertLess(most, 800 << 20)

    def test_what_fits_passes(self):
        good, said, _most = self.run_here(sys.executable, "-c", "print('oi')")
        self.assertEqual((good, said), (True, "oi"))

    def test_time(self):
        start = time.monotonic()
        good, said, _most = self.run_here("sleep", "30", seconds=1)
        self.assertFalse(good)
        self.assertIn("passou de 1 segundos", said)
        self.assertLess(time.monotonic() - start, 20)

    def test_nothing_stays_open(self):
        good, said, _most = self.run_here("sh", "-c", "sleep 60 & echo $!")
        self.assertTrue(good)
        self.assertFalse(Path("/proc", said).exists() and "Z" not in Path("/proc", said, "stat").read_text().split()[2])

    def test_told_to_stop_while_the_command_starts(self):
        """O pedido de parar que chega antes de o `Popen` voltar espera: o comando já existe, e sem isso ficaria aberto sozinho."""
        for number in (signal.SIGTERM, signal.SIGHUP, signal.SIGINT):
            self.addCleanup(signal.signal, number, signal.getsignal(number))
        pesado.close_when_told()
        signal.signal(signal.SIGINT, signal.default_int_handler)  # lançado com &, o shell manda ignorar o Ctrl+C, e aqui ele tem de valer
        for number, stopped in ((signal.SIGTERM, SystemExit), (signal.SIGHUP, SystemExit), (signal.SIGINT, KeyboardInterrupt)):
            born, before = [], signal.getsignal(number)

            def slow(*args, number=number, born=born, real=subprocess.Popen, **more):
                born.append(real(*args, **more))
                self.addCleanup(born[0].wait)
                self.addCleanup(born[0].kill)
                signal.raise_signal(number)
                time.sleep(0.01)                           # sem o `hold`, é aqui que o pedido vira saída, e o comando se perde
                return born[0]
            with mock.patch.object(subprocess, "Popen", slow), self.assertRaises(stopped):
                self.run_here("sleep", "60")
            self.assertEqual(born[0].returncode, -signal.SIGKILL, f"{number.name}: o comando ficou aberto")
            self.assertIs(signal.getsignal(number), before, "quem atendia o pedido volta ao lugar")

    def test_told_to_stop_is_heard_again_when_the_command_cannot_start(self):
        """Qualquer erro ao criar o comando devolve quem atendia o pedido de parar: sem isso o programa ficaria surdo a ele."""
        self.addCleanup(signal.signal, signal.SIGINT, signal.getsignal(signal.SIGINT))
        signal.signal(signal.SIGINT, signal.default_int_handler)
        with self.assertRaises(ValueError):
            self.run_here("sleep\0", "60")                 # byte nulo no nome: o `Popen` recusa antes de criar, e não com OSError
        self.assertIs(signal.getsignal(signal.SIGINT), signal.default_int_handler, "quem atendia o pedido volta ao lugar")

    def test_missing_program(self):
        self.assertIn("nada-disso", self.run_here("nada-disso")[1])

    def test_ceiling_is_written_right(self):
        for text, size in (("5g", 5 << 30), ("800M", 800 << 20), ("2gb", 2 << 30), ("", 5 << 30)):
            with mock.patch.dict(os.environ, ATELIE_MEMORIA=text):
                self.assertEqual(pesado.ceiling(), size)
        for text in ("5", "muito", "0g", "-1g"):
            with mock.patch.dict(os.environ, ATELIE_MEMORIA=text), self.assertRaises(pesado.Problem):
                pesado.ceiling()


class Machine(unittest.TestCase):
    def shell(self, *command, **env):
        return subprocess.run([sys.executable, str(ROOT / "ferramentas/pesado.py"), *command], env={**os.environ, "ATELIE_NA_VEZ": "1", **env}, capture_output=True, text=True)

    def test_processors(self):
        """Quem abre um programa por outro também fica preso: é o que segura o ninja e o que ele chama."""
        done = self.shell("sh", "-c", "sh -c 'nproc; nice; echo $CMAKE_BUILD_PARALLEL_LEVEL'; exit 3", ATELIE_PROCESSADORES="1")
        self.assertEqual(done.stdout.split()[:3], ["1", "15", "1"], done.stderr)
        self.assertEqual(done.returncode, 1)
        for text in ("0", "-1", "dois", "1.5"):
            self.assertIn("ATELIE_PROCESSADORES", self.shell("true", ATELIE_PROCESSADORES=text).stderr)

    def test_a_quarter_of_the_machine(self):
        with mock.patch.dict(os.environ), mock.patch.object(os, "sched_getaffinity", lambda _who: set(range(64))):
            os.environ.pop("ATELIE_PROCESSADORES", None)
            for all_, some in ((1, 2), (4, 2), (16, 4), (64, 16)):
                with mock.patch.object(os, "cpu_count", lambda all_=all_: all_):
                    self.assertEqual(pesado.processors(), some)

    def test_memory_by_hand(self):
        done = self.shell(sys.executable, "-c", "import time; kept = b'x' * (400 << 20); time.sleep(5)", ATELIE_MEMORIA="200m")
        self.assertIn("teto de memória", done.stdout)
        self.assertEqual(done.returncode, 1)

    def test_busy_card(self):
        """Um pico não segura ninguém; ocupada de verdade, espera; e não espera para sempre."""
        def wait(*readings, limit=5):
            left = iter(readings)
            with mock.patch.object(pesado, "card", lambda: next(left, readings[-1])), contextlib.redirect_stdout(io.StringIO()) as said:
                return pesado.card_is_free(limit, .01), said.getvalue()
        room = 4 << 30
        self.assertEqual(wait((0, room)), (True, ""))
        self.assertEqual(wait((30, room), (40, room)), (True, ""))
        free, said = wait((99, room), (99, room), (10, room), (10, room))
        self.assertTrue(free)
        self.assertEqual(said.count("espera"), 1)
        self.assertFalse(wait((99, room), limit=.05)[0])
        self.assertFalse(wait((0, 100 << 20), limit=.05)[0], "sem memória na placa também não cabe")

    def test_card_that_does_not_answer(self):
        with mock.patch.dict(os.environ, PATH="/nada"):
            self.assertEqual(len(pesado.card()), 2)


def ended(stat):
    """Se o programa acabou. Num contêiner, o que perdeu o dono pode ficar na lista já morto, com a letra Z."""
    try:
        return stat.read_text().rsplit(")", 1)[1].split()[0] == "Z"
    except OSError:
        return True


class Steps(Repository):
    def test_one_at_a_time(self):
        """Duas validações juntas, em duas cópias: a segunda só entra depois que a primeira sai."""
        log = self.base / "vez.txt"
        self.write("validador/etapas.toml", STEPS + f"""
[[etapa]]
nome = "pesada"
pesada = true
comando = ["sh", "-c", "echo entra >> '{log}'; sleep 1; echo sai >> '{log}'"]
""")
        self.commit("feat: pesada")
        other = self.base / "outro"
        self.git("clone", "-q", str(self.root), str(other))
        both = []
        for folder in (self.root, other):                  # cada uma com a sua pasta temporária, como dois programas diferentes
            (folder.parent / f"tmp-{folder.name}").mkdir()
            both.append(self.start(folder, TMPDIR=str(folder.parent / f"tmp-{folder.name}")))
        said = [process.communicate()[0] for process in both]
        self.assertEqual([process.returncode for process in both], [0, 0], said)
        self.assertEqual(log.read_text().split(), ["entra", "sai"] * 2)
        self.assertEqual(sum("outra validação" in text for text in said), 1, said)
        self.assertEqual(len({line for text in said for line in text.splitlines() if line.startswith("hash")}), 1)

    def start(self, folder, **env):
        return subprocess.Popen([sys.executable, "ferramentas/validar.py", "rodar"], cwd=folder, env={**os.environ, "ATELIE_VEZ": str(self.base / "vez"), **env},
                                stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True,
                                preexec_fn=lambda: signal.signal(signal.SIGINT, signal.SIG_DFL))  # lançado com &, o shell manda ignorar o Ctrl+C

    def test_queue_is_the_same_for_everyone(self):
        said = {subprocess.run([sys.executable, "-c", "import sys; sys.path.insert(0, 'ferramentas'); import pesado; print(pesado.QUEUE)"], cwd=ROOT, text=True, capture_output=True,
                               env={key: value for key, value in os.environ.items() if key != "ATELIE_VEZ"} | {"TMPDIR": folder}).stdout for folder in ("/tmp", "/var/tmp", str(self.base))}
        self.assertEqual(len(said), 1, said)

    def test_stopped_in_the_middle(self):
        """Mandado parar, o validador fecha também o que o comando abriu, e larga a vez."""
        note = self.base / "quem.txt"
        self.write("validador/etapas.toml", STEPS + f'\n[[etapa]]\nnome = "longa"\npesada = true\ncomando = ["sh", "-c", "sleep 60 & echo $! > \'{note}\'; wait"]\n')
        self.commit("feat: longa")
        for how in (signal.SIGTERM, signal.SIGHUP, signal.SIGINT):
            note.unlink(missing_ok=True)
            process = self.start(self.root)
            self.addCleanup(process.stdout.close)
            self.wait(lambda: note.exists() and note.read_text().strip())
            worker = Path("/proc", note.read_text().strip(), "stat")
            process.send_signal(how)
            process.wait(30)
            self.wait(lambda worker=worker: ended(worker))
            with open(self.base / "vez", "a", encoding="ascii") as file:
                fcntl.flock(file, fcntl.LOCK_EX | fcntl.LOCK_NB)

    def wait(self, ready):
        end = time.monotonic() + 20
        while not ready():
            self.assertLess(time.monotonic(), end, "demorou demais")
            time.sleep(0.05)

    def test_who_depends_on_a_failure_stops(self):
        self.write("validador/etapas.toml", STEPS + '\n[[etapa]]\nnome = "segunda"\ndepois = "nota"\ncomando = ["true"]\n')
        self.write("nota.txt", "ruim\n")
        self.commit("feat: ruim")
        done = self.tool("validar", "rodar")
        self.assertEqual(done.returncode, 1)
        self.assertIn("parada  segunda", done.stdout)

    def test_docker_builds_in_its_own_folder(self):
        """Lá o projeto está noutro caminho, e o CMake recusa a pasta que outro caminho fez. A validação de um commit é sempre na pasta limpa."""
        self.write("validador/etapas.toml", '[[etapa]]\nnome = "onde"\ncomando = ["sh", "-c", "echo {montagem}; false"]\n')
        for values, expected in (({}, "build-docker"), ({"base": "", "commit": ""}, "build-validador")):
            with mock.patch.dict(os.environ, ATELIE_MONTAGEM="build-docker"), contextlib.redirect_stdout(io.StringIO()) as said:
                validar.run_steps(self.root, values, False)
            self.assertIn(f"{self.root}/{expected}\n", said.getvalue())

    def test_time_of_each_step(self):
        """Uma linha por etapa, também da que falha, com a espera na fila à parte. Sem onde gravar, valida do mesmo jeito."""
        self.write("validador/etapas.toml", STEPS + '\n[[etapa]]\nnome = "lenta"\npesada = true\ncomando = ["sleep", "1.2"]\n\n[[etapa]]\nnome = "ruim"\ncomando = ["false"]\n')
        self.commit("feat: lenta")
        note = self.base / "conta/tempos.csv"
        with open(self.base / "vez", "a", encoding="ascii") as file:
            fcntl.flock(file, fcntl.LOCK_EX)
            process = self.start(self.root, ATELIE_TEMPOS=str(note))
            self.wait(lambda: note.exists())
            time.sleep(1.5)
        said = process.communicate()[0]
        self.assertRegex(said, r"passou  lenta, em [1-9]\d*\.\d s, com até")
        rows = [line.split(",") for line in note.read_text().splitlines()]
        self.assertEqual([row[2] for row in rows], ["nota", "commits", "espera na fila", "lenta", "ruim"])
        self.assertEqual([row[-1] for row in rows], ["passou"] * 4 + ["falhou"])
        self.assertEqual({row[1] for row in rows}, {self.git("rev-parse", "HEAD")[:12]})
        with open(note, "a", encoding="utf-8") as file:
            file.write("cortada,no me\n2026-12-31 10:00:00,abc,nota,,0.10,passou\n\n")  # como a de quem desligou a máquina no meio
        with mock.patch.object(validar, "TIMES", note), contextlib.redirect_stdout(io.StringIO()) as said:
            validar.show_times(None)
        table = said.getvalue().splitlines()
        self.assertEqual({line[:36].strip() for line in table[1:3]}, {"espera na fila", "lenta"})  # o que mais gasta vem primeiro
        self.assertEqual(len(table), 1 + 5 + 2)
        self.assertIn("passou  nota", self.start(self.root, ATELIE_TEMPOS="/proc/nada/tempos.csv").communicate()[0])

    def test_card(self):
        """Onde há placa, a etapa dela reprova; onde não há, é pulada. No recibo não entra nunca, para o hash ser um só."""
        for need, function in (("placa", "has_card"), ("placa imitada", "has_software_card")):
            self.write("validador/etapas.toml", STEPS + f'\n[[etapa]]\nnome = "na placa"\nprecisa = "{need}"\ncomando = ["false"]\n')
            for card in (True, False):
                with mock.patch.object(validar, "has_card", lambda: False), mock.patch.object(validar, function, lambda card=card: card), contextlib.redirect_stdout(io.StringIO()) as said:
                    self.assertEqual(validar.run_steps(self.root, {}, False), (["nota"], not card))
                self.assertIn("FALHOU  na placa" if card else "pulada  na placa", said.getvalue())
        self.write("validador/etapas.toml", STEPS + '\n[[etapa]]\nnome = "na placa"\nprecisa = "placa"\ncomando = ["true"]\n')
        self.commit("feat: placa")
        path = self.receipt()
        self.assertEqual(json.loads(path.read_text())["etapas"], ["nota", "commits"])
        # O recibo está inteiro: quem o confere só para adiante, porque este ramo mexeu no validador.
        self.assertIn("mexe no validador", self.tool("validar", "conferir", str(path)).stderr)


if __name__ == "__main__":
    unittest.main()
