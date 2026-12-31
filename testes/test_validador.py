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
sys.path.insert(0, str(ROOT / "ferramentas"))
from comum import digest  # noqa: E402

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
        self.assertFalse((self.root / "out/recibos").exists())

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
        # Hash refeito, mas com etapa a menos.
        short = {**{key: value for key, value in good.items() if key != "hash"}, "etapas": ["nota"]}
        path.write_text(json.dumps({**short, "hash": digest(short)}))
        self.assertIn("todas as etapas", self.tool("validar", "conferir", str(path)).stderr)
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


class Certificates(Repository):
    """A corrente toda, com chaves feitas na hora. Cada jeito de enganar precisa ser recusado."""

    def setUp(self):
        super().setUp()
        for name in ("ana", "estranho"):
            self.call("ssh-keygen", "-q", "-t", "ed25519", "-N", "", "-C", "", "-f", str(self.base / name))
        self.write("validador/assinantes", "# lista\n  # recuado\n" + self.line("ana"))
        self.commit("chore: primeira lista")

    def line(self, name):
        return f"{name} {(self.base / name).with_suffix('.pub').read_text()}"

    def certify(self, *args, key="ana"):
        return self.tool("validar", "certificar", *args, "--chave", str(self.base / key))

    def good(self, done):
        self.assertEqual(done.returncode, 0, done.stdout + done.stderr)
        return done.stdout

    def trust(self, *args):
        return self.tool("validar", "confiar", *args)

    def merge(self, *branches):
        self.git("checkout", "-q", "develop")
        for branch in branches:
            self.git("merge", "-q", "--no-ff", "--no-edit", branch)

    def forge(self, receipt, key):
        """Um certificado feito à mão, sem passar pelo comando que recusa."""
        code = ("import json, sys; sys.path.insert(0, 'ferramentas'); import certificado\n"
                "data = {'recibo': json.loads(sys.argv[1]), 'sistema': 'x'}; certificado.store(data, certificado.sign(data, sys.argv[2]))")
        done = self.call(sys.executable, "-c", code, json.dumps(receipt), str(self.base / key))
        self.assertEqual(done.returncode, 0, done.stderr)

    def branch(self, name):
        """Um ramo com um arquivo novo, a partir de develop."""
        self.git("checkout", "-q", "-b", name, "develop")
        self.write(f"{name}.txt", name)
        self.commit(f"feat: {name}")

    def test_chain(self):
        before = self.good(self.tool("validar", "rodar"))
        self.assertIn("por ana", self.good(self.certify()))
        # O certificado não muda os arquivos nem o hash de quem revisa depois dele.
        self.assertEqual(self.git("rev-parse", "HEAD^{tree}"), self.git("rev-parse", "HEAD^^{tree}"))
        self.assertIn(before.split("hash   ")[1][:64], self.good(self.tool("validar", "rodar")))
        self.assertIn("já está certificado", self.certify().stderr)
        self.merge("feature/x")
        self.assertIn("1 certificado(s)", self.good(self.trust("develop")))

        self.branch("dois")
        self.assertIn("não tem certificado", self.trust().stderr)
        self.good(self.certify())
        self.good(self.trust("--pedido"))
        self.merge("dois")
        # Quem clona confere tudo, sem servidor e sem rodar nada.
        other = self.base / "outro"
        self.git("clone", "-q", str(self.root), str(other))
        self.assertIn("2 certificado(s) até o começo, por ana", self.good(self.tool("validar", "confiar", cwd=other)))

    def test_ready_receipt_can_be_signed_elsewhere(self):
        """A validação pesada roda na imagem; a chave fica fora dela."""
        old = str(self.receipt())
        self.write("a.txt", "a")
        self.commit("feat: a")
        self.assertIn("outro commit", self.certify(old).stderr)
        self.good(self.tool("validar", "rodar"))
        self.good(self.certify(f"out/recibos/{self.git('rev-parse', 'HEAD')[:12]}.json"))
        self.assertIn("CONFIÁVEL", self.good(self.trust()))

    def test_only_who_is_in_the_list_of_the_base(self):
        self.assertIn("não está em", self.certify(key="estranho").stderr)
        self.good(self.certify())
        self.merge("feature/x")
        # Entrar na lista pela própria mudança não vale; alguém da lista precisa assinar.
        self.git("checkout", "-q", "-b", "invasor")
        self.write("validador/assinantes", self.line("estranho"))
        self.commit("chore: me inclui")
        self.assertIn("não está em", self.certify(key="estranho").stderr)
        self.good(self.certify())
        self.assertIn("mexe no validador", self.trust("--pedido").stderr)
        self.good(self.trust("--pedido", "--validador-novo"))
        self.git("checkout", "-q", "-b", "apaga", "develop")
        self.write("validador/assinantes", "# ninguém\n")
        self.commit("chore: apaga a lista")
        self.assertIn("vazio", self.certify().stderr)

    def test_nobody_starts_a_chain_of_their_own(self):
        """Partir de antes da lista e se pôr nela não faz de ninguém o primeiro assinante."""
        start = self.git("rev-parse", "develop")
        self.good(self.certify())
        self.merge("feature/x")
        self.git("checkout", "-q", "-b", "paralelo", start)
        self.write("validador/assinantes", self.line("estranho"))
        self.commit("chore: outra lista")
        self.git("branch", "antiga", start)
        self.assertIn("não está em", self.certify("--base", "antiga", key="estranho").stderr)
        self.good(self.trust("develop"))

    def test_changed_certificate(self):
        self.good(self.certify())
        message = self.git("log", "-1", "--format=%B")
        for old, new in (('"sistema": "', '"sistema": "Windows '), ('"versao": false', '"versao": true'), ('"aprovado"', '"APROVADO"')):
            with self.subTest(old=old):
                self.assertIn(old, message)
                self.git("commit", "-q", "--amend", "--allow-empty", "--cleanup=verbatim", "-m", message.replace(old, new))
                self.assertEqual(self.trust().returncode, 1)
        # Certificado bom, colado em cima de outro trabalho.
        self.git("reset", "-q", "--hard", "HEAD^")
        self.write("a.txt", "a")
        self.commit("feat: sem validar")
        self.git("commit", "-q", "--allow-empty", "--cleanup=verbatim", "-m", message)
        self.assertIn("não tem certificado", self.trust().stderr)

    def test_develop_without_certificate_stops_everything(self):
        self.good(self.certify())
        self.merge("feature/x")
        self.write("direto.txt", "x")
        self.commit("feat: direto na develop")
        self.assertIn("não tem certificado", self.trust().stderr)
        self.branch("dois")
        self.assertIn("devia ter certificado", self.tool("validar", "rodar").stderr)

    def test_paused_and_back(self):
        """Na pausa entra pedido sem certificado. Religar é um pedido como os outros, e dali em diante volta a cobrar."""
        self.good(self.certify())
        self.merge("feature/x")
        self.branch("pausa")
        self.write("validador/etapas.toml", 'certificado = "pausado"\n' + STEPS)
        self.commit("chore(validador): pausa")
        self.good(self.tool("validar", "rodar"))
        self.merge("pausa")
        for name in ("dois", "tres"):
            self.branch(name)
            self.good(self.tool("validar", "rodar"))
        # Vários sobre a mesma base, juntos num ramo só.
        self.branch("soma")
        for name in ("dois", "tres"):
            self.git("merge", "-q", "--no-ff", "--no-edit", name)
        self.good(self.tool("validar", "rodar"))
        self.merge("soma")
        self.assertIn("está pausado", self.trust("develop").stderr)
        self.branch("religa")
        self.write("validador/etapas.toml", STEPS)
        self.commit("chore(validador): religa")
        self.good(self.certify())
        self.merge("religa")
        self.good(self.trust("develop"))
        self.write("direto.txt", "x")
        self.commit("feat: direto na develop")
        self.branch("quatro")
        self.assertIn("devia ter certificado", self.tool("validar", "rodar").stderr)

    def test_a_request_cannot_pause_for_itself(self):
        self.good(self.certify())
        self.merge("feature/x")
        self.write("direto.txt", "x")
        self.commit("feat: direto na develop")
        self.branch("pausa")
        self.write("validador/etapas.toml", 'certificado = "pausado"\n' + STEPS)
        self.commit("chore(validador): pausa")
        self.assertIn("devia ter certificado", self.tool("validar", "rodar").stderr)

    def test_certificate_of_another_branch_does_not_hide_commits(self):
        """Os arquivos ficam iguais aos do pedido certificado, mas a história traz commit que ninguém conferiu."""
        self.good(self.certify())
        self.merge("feature/x")
        self.branch("bom")
        self.good(self.certify())
        self.branch("escondido")
        self.git("rm", "-q", "escondido.txt")
        self.git("commit", "-q", "-m", "mexi e desfiz")
        self.git("merge", "-q", "--no-ff", "--no-edit", "bom")
        self.assertEqual(self.git("rev-parse", "HEAD^{tree}"), self.git("rev-parse", "bom^{tree}"))
        self.assertIn("não tem certificado", self.trust("--pedido").stderr)
        self.assertIn("FALHOU  commits", self.certify().stdout)

    def test_the_list_of_develop_rules_every_path(self):
        """Trocou a chave na develop, a nova assina e a velha não, em pedido, versão e conserto urgente. O que já entrou continua valendo."""
        self.git("branch", "main", "develop")
        self.good(self.certify())
        self.merge("feature/x")

        def release(number, key):
            self.git("checkout", "-q", "-b", f"release/{number}", "develop")
            self.write("versao.txt", number)
            self.commit(f"chore(release): {number}")
            if key == "estranho":
                self.assertIn("não está em", self.certify("--versao", "--base", "main").stderr)
            self.good(self.certify("--versao", "--base", "main", key=key))
            self.git("checkout", "-q", "main")
            self.git("merge", "-q", "--no-ff", "--no-edit", f"release/{number}")

        release("0.1.0", "ana")
        self.git("checkout", "-q", "-b", "volta", "develop")
        self.git("merge", "-q", "--no-ff", "--no-edit", "main")
        self.good(self.certify())
        self.merge("volta")

        self.branch("parado")
        self.good(self.certify())
        self.branch("troca")
        self.write("validador/assinantes", self.line("estranho"))
        self.commit("chore: troca de chave")
        self.assertIn("não está em", self.certify(key="estranho").stderr)
        self.good(self.certify())
        self.merge("troca")
        for branch in ("main", "develop"):
            self.good(self.trust(branch))

        # O que ainda não entrou precisa da lista nova, mesmo que já estivesse assinado.
        self.assertIn("a lista de quem assina mudou", self.trust("parado").stderr)
        self.git("checkout", "-q", "parado")
        self.git("merge", "-q", "--no-edit", "develop")
        self.good(self.certify(key="estranho"))
        self.good(self.trust("--pedido"))
        self.merge("parado")
        self.good(self.trust("develop", "--refazer"))

        self.git("checkout", "-q", "-b", "hotfix/0.1.1", "main")
        self.write("urgente.txt", "u")
        self.commit("fix: urgente")
        self.assertIn("não está em", self.certify("--base", "main").stderr)
        self.good(self.certify("--base", "main", key="estranho"))
        self.git("checkout", "-q", "main")
        self.git("merge", "-q", "--no-ff", "--no-edit", "hotfix/0.1.1")
        self.git("checkout", "-q", "-b", "volta2", "develop")
        self.git("merge", "-q", "--no-ff", "--no-edit", "main")
        self.good(self.certify(key="estranho"))
        self.merge("volta2")
        release("0.2.0", "estranho")
        for branch in ("main", "develop"):
            self.good(self.trust(branch))

    def test_release_right_after_the_list_changed(self):
        self.git("branch", "main", "develop")
        self.good(self.certify())
        self.merge("feature/x")
        self.branch("troca")
        self.write("validador/assinantes", self.line("estranho"))
        self.commit("chore: troca de chave")
        self.good(self.certify())
        self.merge("troca")
        self.git("checkout", "-q", "-b", "release/0.1.0")
        self.write("versao.txt", "0.1.0")
        self.commit("chore(release): 0.1.0")
        self.good(self.certify("--versao", "--base", "main", key="estranho"))
        self.good(self.trust("--refazer"))

    def test_removed_key_signs_nothing_new(self):
        """Nem de novo um trabalho que já entrou: o que vale da época é o certificado que está lá, não outro feito agora."""
        ready = []
        for branch in ("feature/x", "outro"):
            if branch == "outro":
                self.branch(branch)
            self.git("branch", "-f", f"base-{branch[:5]}", "develop")
            self.good(self.tool("validar", "rodar"))
            work = self.git("rev-parse", "HEAD")
            ready.append((work, str(self.root / f"out/recibos/{work[:12]}.json"), f"base-{branch[:5]}"))
            self.good(self.certify())
            self.merge(branch)
        self.branch("troca")
        self.write("validador/assinantes", self.line("estranho"))
        self.commit("chore: troca de chave")
        self.good(self.certify())
        self.merge("troca")
        self.good(self.trust("develop"))
        for work, path, base in ready:
            with self.subTest(base=base):
                self.git("checkout", "-q", "--detach", work)
                done = self.tool("validar", "certificar", path, "--base", base, "--chave", str(self.base / "ana"))
                self.assertIn("a lista de quem assina mudou", done.stderr)
                # Nem feito à mão. O primeiro dos dois é o começo da corrente, que não tem lista de onde vir.
                self.forge(json.loads(Path(path).read_text()), "ana")
                self.assertIn("a lista de quem assina mudou", self.trust().stderr)

    def test_forged_certificate_inside_a_branch_changes_nothing(self):
        """Quem saiu da lista assina de novo um trabalho antigo, e um ramo segue dali: não vale, e o hash do ramo se repete depois."""
        self.good(self.certify())
        self.merge("feature/x")
        self.branch("antigo")
        work = self.git("rev-parse", "HEAD")
        self.good(self.tool("validar", "rodar"))
        old = json.loads((self.root / f"out/recibos/{work[:12]}.json").read_text())
        self.good(self.certify())
        self.merge("antigo")
        self.branch("troca")
        self.write("validador/assinantes", self.line("estranho"))
        self.commit("chore: troca de chave")
        self.good(self.certify())
        self.merge("troca")
        self.git("checkout", "-q", "-b", "segue", work)
        self.forge(old, "ana")
        self.assertIn("a lista de quem assina mudou", self.trust().stderr)
        self.write("mais.txt", "mais")
        self.commit("feat: mais")
        self.git("merge", "-q", "--no-ff", "--no-edit", "develop")
        self.good(self.certify(key="estranho"))
        self.good(self.trust("--pedido"))
        self.merge("segue")
        self.assertIn("refeito aqui, com o mesmo hash", self.good(self.trust("develop", "--refazer")))

    def test_emptied_list_lets_nobody_sign(self):
        self.good(self.certify())
        self.merge("feature/x")
        self.branch("depois")
        self.good(self.certify())
        self.git("checkout", "-q", "develop")
        self.write("validador/assinantes", "# ninguém\n")
        self.commit("chore: esvazia")
        self.assertNotEqual(self.trust("depois").returncode, 0)

    def test_receipt_only_names_commits(self):
        """Nome de ramo muda de lugar, e texto com traço viraria opção do git."""
        self.good(self.tool("validar", "rodar"))
        path = next((self.root / "out/recibos").glob("*.json"))
        receipt = json.loads(path.read_text())
        for field, value in (("base", "develop"), ("lista", "develop"), ("lista", "--output=x"), ("commit", "HEAD"), ("lista", 3)):
            with self.subTest(field=field, value=value):
                data = {**{key: item for key, item in receipt.items() if key != "hash"}, field: value}
                path.write_text(json.dumps({**data, "hash": digest(data)}))
                self.assertIn("recibo ilegível", self.tool("validar", "conferir", str(path)).stderr)

    def test_release_that_changes_the_list(self):
        self.git("branch", "main", "develop")
        self.good(self.certify())
        self.merge("feature/x")
        self.git("checkout", "-q", "-b", "release/0.1.0")
        self.write("validador/assinantes", self.line("estranho"))
        self.commit("chore(release): 0.1.0")
        self.good(self.certify("--versao", "--base", "main"))
        self.git("checkout", "-q", "main")
        self.git("merge", "-q", "--no-ff", "--no-edit", "release/0.1.0")
        self.good(self.trust("main"))
        self.git("checkout", "-q", "-b", "volta", "develop")
        self.git("merge", "-q", "--no-ff", "--no-edit", "main")
        self.good(self.certify())
        self.merge("volta")
        for branch in ("main", "develop"):
            self.good(self.trust(branch))

    def test_forged_certificate(self):
        """Feito à mão, sem passar pelo comando: recibo com hash certo, assinatura boa, e uma lista escolhida por quem ataca."""
        self.good(self.certify())
        self.merge("feature/x")
        self.git("checkout", "-q", "-b", "invasor")
        self.write("validador/assinantes", self.line("estranho"))
        self.commit("chore: me inclui")
        mine = self.git("rev-parse", "HEAD")
        self.good(self.tool("validar", "rodar"))
        receipt = json.loads((self.root / f"out/recibos/{mine[:12]}.json").read_text())
        for used, word in ((mine, "devia ter certificado"), ("", "mudou"), (receipt["lista"], "não está em")):
            with self.subTest(used=used[:7]):
                self.git("reset", "-q", "--hard", mine)
                data = {**{key: value for key, value in receipt.items() if key != "hash"}, "lista": used}
                self.forge({**data, "hash": digest(data)}, "estranho")
                self.assertIn(word, self.trust().stderr)
                # Nem empurrado direto para a develop: a exceção do primeiro certificado é só do primeiro.
                before = self.git("rev-parse", "develop")
                self.git("branch", "-q", "-f", "develop", "HEAD")
                self.assertIn(word, self.trust("develop").stderr)
                self.git("branch", "-q", "-f", "develop", before)

    def test_who_does_not_trust_runs_again(self):
        self.good(self.certify())
        self.merge("feature/x")
        self.assertIn("refeito aqui, com o mesmo hash", self.good(self.trust("develop", "--refazer")))

    def test_requests_joined_over_the_same_base(self):
        self.good(self.certify())
        self.merge("feature/x")
        for name in ("um", "dois", "antigo", "sem"):
            self.branch(name)
            if name != "sem":
                self.good(self.certify())
        self.git("checkout", "-q", "-b", "soma", "develop")
        for name in ("um", "dois"):
            self.git("merge", "-q", "--no-ff", "--no-edit", name)
        self.good(self.certify())
        data = self.git("log", "-1", "--format=%B")
        self.assertEqual(len(json.loads(data[data.index("{"):data.index("-----BEGIN")])["recibo"]["certificados"]), 2)
        self.good(self.trust("--pedido"))
        # Juntado sem commit de junção, o primeiro pedido também é citado.
        self.git("checkout", "-q", "-b", "soma-direta", "um")
        self.git("merge", "-q", "--no-ff", "--no-edit", "dois")
        self.good(self.certify())
        data = self.git("log", "-1", "--format=%B")
        self.assertEqual(len(json.loads(data[data.index("{"):data.index("-----BEGIN")])["recibo"]["certificados"]), 2)

        self.git("checkout", "-q", "-b", "soma-ruim", "develop")
        for name in ("um", "sem"):
            self.git("merge", "-q", "--no-ff", "--no-edit", name)
        self.assertIn("sem certificado sobre a base", self.certify().stderr)

        # A develop andou: pedido feito sobre a base antiga não entra, nem na soma.
        self.merge("soma")
        self.git("checkout", "-q", "um")
        self.assertIn("não traz a 'develop' mais nova", self.trust("--pedido").stderr)
        self.branch("tres")
        self.good(self.certify())
        self.git("checkout", "-q", "-b", "soma-velha", "develop")
        for name in ("tres", "antigo"):
            self.git("merge", "-q", "--no-ff", "--no-edit", name)
        self.assertIn("sem certificado sobre a base", self.certify().stderr)


    def test_release_goes_to_main_and_back(self):
        self.git("branch", "main", "develop")
        self.good(self.certify())
        self.merge("feature/x")
        self.git("checkout", "-q", "-b", "release/0.1.0")
        self.write("versao.txt", "0.1.0")
        self.commit("chore(release): 0.1.0")
        self.good(self.certify("--versao", "--base", "main"))
        self.git("checkout", "-q", "main")
        self.git("merge", "-q", "--no-ff", "--no-edit", "release/0.1.0")
        self.good(self.trust("main"))
        # Trocar quem assina, na develop, não derruba o que já foi certificado.
        self.git("checkout", "-q", "-b", "troca", "develop")
        self.write("validador/assinantes", self.line("estranho"))
        self.commit("chore: troca de chave")
        self.good(self.certify())
        self.git("branch", "guardada", "develop")
        self.merge("troca")
        self.good(self.trust("main"))
        self.git("branch", "-q", "-f", "troca", "guardada")
        self.git("reset", "-q", "--hard", "guardada")
        # A develop andou enquanto isso. A volta é um pedido, e a main, já certificada, pode ter outra base.
        self.branch("meio")
        self.good(self.certify())
        self.merge("meio")
        self.git("checkout", "-q", "-b", "volta")
        self.git("merge", "-q", "--no-edit", "main")
        self.good(self.certify())
        self.good(self.trust("--pedido"))
        # Mas só a main: o mesmo trabalho, antes de ser publicado, ainda é um pedido sobre outra base.
        self.git("checkout", "-q", "-b", "cedo", "develop")
        self.git("merge", "-q", "--no-edit", "main")
        self.git("branch", "-q", "-f", "main", "main^")
        self.assertIn("sem certificado sobre a base", self.certify().stderr)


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
