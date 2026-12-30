# SPDX-License-Identifier: MIT
"""O validador e as cópias, num repositório pequeno feito na hora."""
import json
import os
import shutil
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
STEPS = """[[etapa]]
nome = "nota"
comando = ["grep", "-q", "boa", "nota.txt"]

[[etapa]]
nome = "commits"
onde = "repositorio"
comando = ["python3", "ferramentas/conferir.py", "commits", "{base}", "{commit}"]

[[etapa]]
nome = "versão"
quando = "versao"
comando = ["true"]
"""
PERSON = {"GIT_AUTHOR_NAME": "a", "GIT_AUTHOR_EMAIL": "a@example.com", "GIT_COMMITTER_NAME": "a", "GIT_COMMITTER_EMAIL": "a@example.com",
          "GIT_CONFIG_GLOBAL": os.devnull, "GIT_CONFIG_SYSTEM": os.devnull}


class Repository(unittest.TestCase):
    def setUp(self):
        temporary = tempfile.TemporaryDirectory()
        self.addCleanup(temporary.cleanup)
        self.base = Path(temporary.name)
        self.root = self.base / "atelie"
        shutil.copytree(ROOT / "ferramentas", self.root / "ferramentas", ignore=shutil.ignore_patterns("__pycache__"))
        shutil.copytree(ROOT / "planejamento", self.root / "planejamento")
        self.write("validador/etapas.toml", STEPS)
        self.write("nota.txt", "boa\n")
        self.write(".gitignore", "/out/\n__pycache__/\n")
        self.git("init", "-q", "-b", "develop")
        self.commit("chore: começo")
        self.git("checkout", "-q", "-b", "feature/x")

    def write(self, name, text):
        path = self.root / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(text, encoding="utf-8")

    def call(self, *command, cwd=None):
        return subprocess.run(command, cwd=cwd or self.root, env={**os.environ, **PERSON}, capture_output=True, text=True)

    def git(self, *args, cwd=None):
        done = self.call("git", *args, cwd=cwd)
        self.assertEqual(done.returncode, 0, done.stderr)
        return done.stdout.strip()

    def commit(self, title):
        self.git("add", "-A")
        self.git("commit", "-q", "-m", title)

    def tool(self, name, *args, cwd=None):
        return self.call(sys.executable, f"ferramentas/{name}.py", *args, cwd=cwd)

    def receipt(self):
        done = self.tool("validar", "rodar")
        self.assertEqual(done.returncode, 0, done.stdout + done.stderr)
        return next((self.root / "out/recibos").glob("*.json"))


class Validator(Repository):
    def test_same_hash_in_another_clone(self):
        self.write("a.txt", "a")
        self.commit("feat: a")
        first = json.loads(self.receipt().read_text())["hash"]
        other = self.base / "outro"
        self.git("clone", "-q", str(self.root), str(other))
        done = self.tool("validar", "rodar", cwd=other)
        self.assertIn(first, done.stdout, done.stderr)

    def test_failure_gives_no_receipt(self):
        self.write("nota.txt", "ruim\n")
        self.commit("feat: ruim")
        done = self.tool("validar", "rodar")
        self.assertEqual(done.returncode, 1)
        self.assertIn("FALHOU  nota", done.stdout)
        self.assertFalse((self.root / "out").exists())

    def test_bad_commit_title(self):
        self.write("a.txt", "a")
        self.commit("mexi numas coisas")
        self.assertIn("FALHOU  commits", self.tool("validar", "rodar").stdout)

    def test_ai_commit_without_signature(self):
        self.write("a.txt", "a")
        self.commit("feat: a\n\nCo-Authored-By: Claude <noreply@anthropic.com>")
        self.assertIn("falta a assinatura", self.tool("validar", "rodar").stdout)
        self.git("commit", "-q", "--amend", "-m", "feat: a\n\nImplementado-por: Claude Code (modelo-x, esforço alto)\n"
                 "Co-Authored-By: Claude <noreply@anthropic.com>")
        path = str(self.receipt())

        # O pedido é conferido contra as assinaturas dos commits de verdade.
        code = json.loads(Path(path).read_text())["hash"]
        text = (f"- Tarefa: 1.5\n- Implementado por: a\n- Modelo de quem implementou: modelo-x\n- Hash do validador: {code}\n- Revisado por: b\n"
                f"- Modelo de quem revisou: modelo-y\n- Hash revisado: {code}\n- Volta da revisão: 1\n- Parecer: favorável\n")
        (self.base / "pedido.md").write_text(text)
        done = self.tool("conferir", "pr", str(self.base / "pedido.md"), path)
        self.assertEqual(done.returncode, 0, done.stdout + done.stderr)
        (self.base / "pedido.md").write_text(text.replace("modelo-x", "pessoa"))
        self.assertIn("feito por IA", self.tool("conferir", "pr", str(self.base / "pedido.md"), path).stdout)

    def test_only_what_is_committed_counts(self):
        self.write("nota.txt", "ruim\n")
        self.commit("feat: ruim")
        self.write("nota.txt", "boa\n")
        self.assertIn("não guardada", self.tool("validar", "rodar").stderr)
        self.assertEqual(self.tool("validar", "rodar", "--aqui").returncode, 0)

    def test_changed_receipt_is_refused(self):
        path = self.receipt()
        self.assertEqual(self.tool("validar", "conferir", str(path), "--refazer").returncode, 0)
        good = json.loads(path.read_text())
        for change in ({"commit": "0" * 40}, {"etapas": ["nota"]}, {"hash": "0" * 64}):
            path.write_text(json.dumps({**good, **change}))
            self.assertIn("não bate", self.tool("validar", "conferir", str(path)).stderr)
        path.write_text("[]")
        self.assertIn("ilegível", self.tool("validar", "conferir", str(path)).stderr)

    def test_forged_receipt_falls_when_redone(self):
        """Quem recalcula o hash engana a conferência simples, mas não a refeita. Está escrito em docs/validador.md."""
        path = self.receipt()
        self.write("nota.txt", "ruim\n")
        self.commit("feat: ruim")
        forged = json.loads(path.read_text())
        forged.pop("hash")
        forged.update(commit=self.git("rev-parse", "HEAD"), arvore=self.git("rev-parse", "HEAD^{tree}"))
        sys.path.insert(0, str(ROOT / "ferramentas"))
        from validar import digest
        path.write_text(json.dumps({**forged, "hash": digest(forged)}))
        self.assertEqual(self.tool("validar", "conferir", str(path)).returncode, 0)
        self.assertIn("foi outro", self.tool("validar", "conferir", str(path), "--refazer").stderr)

    def test_change_to_the_validator_stops(self):
        self.write("validador/etapas.toml", STEPS.replace('"grep", "-q", "boa", "nota.txt"', '"true"'))
        self.commit("chore: afrouxa")
        path = str(self.receipt())
        self.assertIn("mexe no validador", self.tool("validar", "conferir", path).stderr)
        self.assertEqual(self.tool("validar", "conferir", path, "--validador-novo").returncode, 0)

    def test_branch_must_bring_the_newest_develop(self):
        """Só assim o que foi testado é igual ao que fica depois da junção."""
        self.write("a.txt", "a")
        self.commit("feat: a")
        path = str(self.receipt())
        self.git("checkout", "-q", "develop")
        self.write("b.txt", "b")
        self.commit("feat: outro pedido entrou antes")
        self.git("checkout", "-q", "feature/x")
        for done in (self.tool("validar", "rodar"), self.tool("validar", "conferir", path)):
            self.assertIn("não traz a 'develop' mais nova", done.stderr)
        self.git("merge", "-q", "--no-edit", "develop")
        self.assertEqual(self.tool("validar", "rodar").returncode, 0)
        tested = self.git("rev-parse", "HEAD^{tree}")
        self.git("checkout", "-q", "develop")
        self.git("merge", "-q", "--no-ff", "--no-edit", "feature/x")
        self.assertEqual(self.git("rev-parse", "HEAD^{tree}"), tested)

    def test_release_runs_more(self):
        self.assertNotIn("versão", self.tool("validar", "rodar").stdout)
        self.assertIn("passou  versão", self.tool("validar", "rodar", "--versao").stdout)


class Copies(Repository):
    def test_life_of_a_copy(self):
        folder = self.base / "disco"
        done = self.tool("copia", "criar", "1.5", "agente-a", "--em", str(folder))
        self.assertEqual(done.returncode, 0, done.stderr)
        work = folder / "agente-a" / "1.5"
        self.assertEqual(self.git("branch", "--show-current", cwd=work), "feature/1.5-comparador-fotos-tempos")
        self.assertEqual(self.tool("copia", "criar", "1.5", "agente-b", "--em", str(folder)).returncode, 0)

        (work / "novo.txt").write_text("a")
        self.assertIn("não guardado", self.tool("copia", "apagar", "1.5", "agente-a", "--em", str(folder)).stderr)
        self.git("add", "-A", cwd=work)
        self.git("commit", "-q", "-m", "feat: novo", cwd=work)
        self.assertIn("não foi enviado", self.tool("copia", "apagar", "1.5", "agente-a", "--em", str(folder)).stderr)
        self.git("push", "-q", "origin", "HEAD", cwd=work)

        # Commit solto, fora de qualquer ramo, e commit só com etiqueta: também são trabalho.
        self.git("checkout", "-q", "--detach", cwd=work)
        self.git("commit", "-q", "--allow-empty", "-m", "feat: solto", cwd=work)
        self.assertIn("não foi enviado", self.tool("copia", "apagar", "1.5", "agente-a", "--em", str(folder)).stderr)
        self.git("tag", "guardado", cwd=work)
        self.git("checkout", "-q", "feature/1.5-comparador-fotos-tempos", cwd=work)
        self.assertIn("não foi enviado", self.tool("copia", "apagar", "1.5", "agente-a", "--em", str(folder)).stderr)
        self.git("tag", "-d", "guardado", cwd=work)
        self.assertEqual(self.tool("copia", "apagar", "1.5", "agente-a", "--em", str(folder)).returncode, 0)
        self.assertFalse(work.exists())
        self.assertTrue((folder / "agente-b" / "1.5" / "nota.txt").exists())

    def test_refuses_bad_names(self):
        self.assertIn("nome do agente", self.tool("copia", "criar", "1.5", "../fora").stderr)
        self.assertIn("não está no roteiro", self.tool("copia", "criar", "99.9", "a").stderr)


if __name__ == "__main__":
    unittest.main()
