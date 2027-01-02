# SPDX-License-Identifier: MIT
"""Cada regra é quebrada de propósito uma vez. Regra que nunca reprova não serve."""
import contextlib
import copy
import io
import json
import os
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path
from unittest import mock

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "ferramentas"))
import conferir  # noqa: E402
import planejamento  # noqa: E402

PIECE = '[[peca]]\nnome = "Peça"\nlicenca = "{}"\nentra = "{}"\norigem = "https://exemplo.org"\npara = "teste"\n'
GOOD_REQUEST = """- Tarefa: 1.5
- Implementado por: agente-a
- Modelo de quem implementou: modelo-x
- Revisado por: agente-b
- Modelo de quem revisou: modelo-y
- Parecer: favorável
- Volta da revisão: 1
- Hash do validador: """ + "ab" * 32 + "\n- Hash revisado: " + "ab" * 32 + "\n"


class Folder(unittest.TestCase):
    def setUp(self):
        temporary = tempfile.TemporaryDirectory()
        self.addCleanup(temporary.cleanup)
        self.root = Path(temporary.name)

    def write(self, name, text):
        path = self.root / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(text, encoding="utf-8")


class Licenses(Folder):
    def problems(self, license="MIT", kind="dentro"):
        self.write("licencas.toml", PIECE.format(license, kind))
        self.write("CREDITOS.md", conferir.render_credits(self.root))
        return conferir.check_licenses(self.root)

    def test_what_may_enter(self):
        for license, kind, good in (("MIT", "dentro", True), ("GPL-3.0-or-later", "dentro", False), ("LGPL-2.1-or-later", "dentro", False),
                                    ("GPL-3.0-or-later", "ao lado", True), ("CC-BY-4.0", "arte", True), ("CC-BY-NC-4.0", "arte", False),
                                    ("CC-BY-ND-4.0", "arte", False), ("MIT", "escondido", False)):
            with self.subTest(license=license, kind=kind):
                if kind == "escondido":
                    self.write("licencas.toml", PIECE.format(license, kind))
                    self.assertTrue(conferir.check_licenses(self.root))
                else:
                    self.assertEqual(not self.problems(license, kind), good)

    def test_header(self):
        self.write("a.py", "print()\n")
        self.assertIn("a.py", self.problems()[0])
        self.write("a.py", "# SPDX-License-Identifier: MIT\n")
        self.assertEqual(self.problems(), [])

    def test_foreign_folder(self):
        """Código de fora fica como veio, só na pasta declarada. Senha não passa nem ali."""
        mail = "maria" + "@" + "correio.com"
        self.write("motor/forge/fora/a.c", f"// {mail}\n")
        self.write("licencas.toml", PIECE.format("MIT", "dentro") + 'pasta = "motor/forge/fora"\n')
        self.write("CREDITOS.md", conferir.render_credits(self.root))
        self.assertEqual(conferir.check_licenses(self.root) + conferir.check_private(self.root), [])
        self.write("motor/forge/fora/b.c", "gh" + "p_" + "a" * 36)
        self.assertEqual(len(conferir.check_private(self.root)), 1)
        (self.root / "motor/forge/fora/b.c").unlink()
        self.write("motor/forge/fora2/a.c", f"// {mail}\n")
        self.assertEqual(len(conferir.check_licenses(self.root)), 1)
        self.assertEqual(len(conferir.check_private(self.root)), 1)
        (self.root / "motor/forge/fora2/a.c").unlink()
        self.write("motor/forge/fora/a.py", "import bpy\n")
        self.assertIn("Blender", " ".join(conferir.check_licenses(self.root)))
        self.write("licencas.toml", PIECE.format("MIT", "dentro") + 'pasta = "motor/forge/sumiu"\n')
        self.assertIn("sumiu", " ".join(conferir.check_licenses(self.root)))

    def test_foreign_folder_only_in_its_place(self):
        """Em outro lugar, declarar a pasta não dispensa nada: nem o aviso GPL das pontes, nem o do nosso código."""
        self.write("pontes/blender/a.py", "import bpy\n")
        self.write("editor/a.py", "maria" + "@" + "correio.com\n")
        self.write("motor/forge/a.c", "int a;\n")
        for folder in ("pontes/blender", "pontes", "editor", "nucleo", "nucleo/externos", "motor", "motor/forge", "motor/forge/", "motor/forge/../..", "."):
            with self.subTest(folder=folder):
                self.write("licencas.toml", PIECE.format("MIT", "dentro") + f'pasta = "{folder}"\n')
                found = " ".join(conferir.check_licenses(self.root))
                for part in ("não pode ser de fora", "GPL-3.0-or-later", "editor/a.py: falta", "motor/forge/a.c: falta"):
                    self.assertIn(part, found)
                self.assertEqual(len(conferir.check_private(self.root)), 1)

    def test_library_behind_our_interface(self):
        """O Jolt, por exemplo, só se inclui em fisica/src: nem o jogo, nem o nosso cabeçalho, que o levaria a todos."""
        ours = "// SPDX-License-Identifier: MIT\n"
        self.write("fisica/externos/jolt/Jolt/Jolt.h", "#include <Jolt/Core/Core.h>\n")
        self.write("fisica/src/jolt.cpp", ours + "#include <Jolt/Jolt.h>\n")
        self.write("jogo/a.cpp", ours + '#include "atelie/physics.h"\n// #include <Jolt/Jolt.h>\n')
        self.write("licencas.toml", PIECE.format("MIT", "dentro") + 'pasta = "fisica/externos/jolt"\n')
        self.write("CREDITOS.md", conferir.render_credits(self.root))
        self.assertEqual(conferir.check_licenses(self.root), [])
        for name, line in (("jogo/a.cpp", "#include <Jolt/Jolt.h>"), ("nucleo/src/a.cpp", '#  include "../../fisica/externos/jolt/Jolt/Jolt.h"'), ("fisica/include/atelie/a.h", "#include <Jolt/Jolt.h>")):
            with self.subTest(name=name):
                self.write(name, f"{ours}{line}\n")
                self.assertIn(f"{name}: inclui", " ".join(conferir.check_licenses(self.root)))
                (self.root / name).unlink()

    def test_2d_physics_behind_our_interface(self):
        """O Box2D só se inclui em fisica/src. Os cabeçalhos dele ficam em fisica/externos/box2d/box2d/: numa pasta include/ a regra não os veria."""
        ours = "// SPDX-License-Identifier: MIT\n"
        self.write("fisica/externos/box2d/box2d/box2d.h", '#include "base.h"\n')
        self.write("fisica/src/box2d.cpp", ours + "#include <box2d/box2d.h>\n")
        self.write("licencas.toml", PIECE.format("MIT", "dentro") + 'pasta = "fisica/externos/box2d"\n')
        self.write("CREDITOS.md", conferir.render_credits(self.root))
        self.assertEqual(conferir.check_licenses(self.root), [])
        for name in ("jogo/a.cpp", "nucleo/src/a.cpp", "fisica/include/atelie/physics2d.h"):
            with self.subTest(name=name):
                self.write(name, ours + "#include <box2d/box2d.h>\n")
                self.assertIn(f"{name}: inclui", " ".join(conferir.check_licenses(self.root)))
                (self.root / name).unlink()

    def test_script_language_behind_our_interface(self):
        """O Lua vem solto na pasta dele, arquivo por arquivo: lua.h e os .c só se incluem em nucleo/src, pelo nome ou pelo caminho."""
        ours = "// SPDX-License-Identifier: MIT\n"
        for name in ("lua.h", "lauxlib.h", "lapi.c"):
            self.write(f"nucleo/externos/lua/{name}", '#include "lua.h"\n')
        self.write("nucleo/src/lua.cpp", ours + "#include <lauxlib.h>\n#include <lua.h>\n#include <lapi.c>\n")
        self.write("jogo/a.cpp", ours + '#include "atelie/script.h"\n// #include <lua.h>\n#include "lua.hpp"\n')
        self.write("licencas.toml", PIECE.format("MIT", "dentro") + 'pasta = "nucleo/externos/lua"\n')
        self.write("CREDITOS.md", conferir.render_credits(self.root))
        self.assertEqual(conferir.check_licenses(self.root), [])
        for name, line in (("jogo/a.cpp", "#include <lua.h>"), ("motor/src/a.cpp", '#include "../../nucleo/externos/lua/lauxlib.h"'), ("nucleo/include/atelie/script.h", "#include <lua.h>"),
                           ("nucleo/tools/a.cpp", "#include <lapi.c>"), ("testes/nucleo/a.cpp", "#\tinclude <lua.h>")):
            with self.subTest(name=name):
                self.write(name, f"{ours}{line}\n")
                self.assertIn(f"{name}: inclui", " ".join(conferir.check_licenses(self.root)))
                (self.root / name).unlink()

    def test_blender_stays_in_its_folder(self):
        self.write("editor/a.py", "# SPDX-License-Identifier: MIT\nimport bpy\n")
        self.assertIn("Blender", self.problems()[0])
        (self.root / "editor/a.py").unlink()
        self.write("pontes/blender/a.py", "# SPDX-License-Identifier: MIT\nimport bpy\n")
        self.assertIn("GPL-3.0-or-later", self.problems()[0])
        self.write("pontes/blender/a.py", "# SPDX-License-Identifier: GPL-3.0-or-later\nimport bpy\n")
        self.assertEqual(self.problems(), [])

    def test_blender_in_disguise(self):
        for line in ("import sys, bpy", "import bpy.types as t", "from bpy import data", "x = __import__('bpy')", "import_module(\"bpy\")"):
            with self.subTest(line=line):
                self.write("editor/a.py", f"# SPDX-License-Identifier: MIT\n{line}\n")
                self.assertTrue(self.problems())
        self.write("editor/a.py", "# SPDX-License-Identifier: MIT\n# aqui não se usa bpy\nimport bpyx\n")
        self.assertEqual(self.problems(), [])

    def test_credits_are_not_written_for_a_forbidden_license(self):
        self.write("licencas.toml", PIECE.format("GPL-3.0-or-later", "dentro"))
        self.assertTrue(conferir.write_credits(self.root))
        self.assertFalse((self.root / "CREDITOS.md").exists())
        self.write("licencas.toml", PIECE.format("MIT", "dentro"))
        self.assertEqual(conferir.write_credits(self.root), [])
        self.assertEqual(conferir.check_licenses(self.root), [])

    def test_old_credits(self):
        self.problems()
        self.write("CREDITOS.md", "velho")
        self.assertIn("velho", conferir.check_licenses(self.root)[0])


CARD = '[[arquivo]]\nnome = "{}"\nautor = "{}"\norigem = "{}"\nlicenca = "{}"\npara = "{}"\n'


class Art(Folder):
    GOOD = ("bola.png", "Ana", "https://exemplo.org/bola", "CC0-1.0", "a bola")

    def problems(self, *values, name="bola.png"):
        self.write(f"arte/{name}", "pontos")
        self.write("arte/fichas.toml", CARD.format(*(values or self.GOOD)))
        return conferir.check_art(self.root)

    def test_file_without_a_card_is_refused(self):
        self.write("demos/jogo/som/pulo.WAV", "som")
        self.write("arte/bola.png", "pontos")
        self.assertEqual([problem.split(":")[0] for problem in conferir.check_art(self.root)], ["arte/bola.png", "demos/jogo/som/pulo.WAV"])
        self.assertEqual(len(self.problems()), 1)
        self.write("demos/fichas.toml", CARD.format("jogo/som/pulo.WAV", "Rui", "demos/som.py", "CC-BY-4.0", "pulo"))
        self.write("demos/som.py", "# SPDX-License-Identifier: MIT\n")
        self.assertEqual(conferir.check_art(self.root), [])
        self.write("licencas.toml", PIECE.format("MIT", "dentro"))
        self.write("CREDITOS.md", conferir.render_credits(self.root))
        self.assertEqual(conferir.check_licenses(self.root), [])
        self.write("demos/jogo/nova.ogg", "som")
        self.assertIn("nova.ogg", " ".join(conferir.check_licenses(self.root)))  # é a etapa das licenças que cobra

    def test_every_field_is_needed(self):
        for at, field in enumerate(("nome", "autor", "origem", "licenca", "para")):
            with self.subTest(field=field):
                values = list(self.GOOD)
                values[at] = " "
                self.assertIn(f"falta '{field}'", " ".join(self.problems(*values)))

    def test_only_open_licenses(self):
        for name, license, good in (("bola.png", "CC-BY-SA-4.0", True), ("bola.png", "CC-BY-NC-4.0", False), ("bola.png", "todos os direitos", False),
                                    ("bola.png", "OFL-1.1", False), ("letra.ttf", "OFL-1.1", True), ("letra.ttf", "CC-BY-4.0", False)):
            with self.subTest(name=name, license=license):
                self.assertEqual(not self.problems(name, "Ana", self.GOOD[2], license, "teste", name=name), good)
                (self.root / "arte" / name).unlink()

    def test_origin_is_an_address_or_a_file_of_ours(self):
        for origin in ("achei por aí", "arte/sumiu.py", "../fora.py", "ftp://exemplo.org/a"):
            with self.subTest(origin=origin):
                self.assertIn("a origem é", " ".join(self.problems("bola.png", "Ana", origin, "CC0-1.0", "a bola")))

    def test_bad_cards(self):
        self.assertIn("não há esse arquivo", " ".join(self.problems("sumiu.png", *self.GOOD[1:])))
        self.assertIn("não há esse arquivo", " ".join(self.problems("../arte/bola.png", *self.GOOD[1:])))
        self.write("arte/fichas.toml", CARD.format(*self.GOOD) * 2)
        self.assertIn("duas fichas", " ".join(conferir.check_art(self.root)))
        for text, said in (("[[arquivo]\n", "não se lê"), ("[arquivo]\nnome = 1\n", "cada ficha"), ("[[arquivo]]\nnome = 1\n", "falta 'nome'")):
            self.write("arte/fichas.toml", text)
            self.assertIn(said, " ".join(conferir.check_art(self.root)))

    def test_name_with_accent(self):
        """O git escreve "ma\\303\\247\\303\\243.png" para quem não pede os nomes crus, e o arquivo sumia da conferência."""
        subprocess.run(["git", "init", "-q", str(self.root)], check=True)
        self.write("maçã\te pera.png", "x")
        self.assertIn("maçã\te pera.png: sem ficha", " ".join(conferir.check_art(self.root)))

    def test_name_that_is_not_text(self):
        """O nome que começa com espaço perdia o espaço, e o que não é UTF-8 derrubava a conferência: um escapava da ficha, o outro não deixava conferir nada."""
        subprocess.run(["git", "init", "-q", str(self.root)], check=True)
        self.write(" bola.png", "x")
        (Path(os.fsdecode(os.fsencode(self.root) + b"/ma\xe7\xe3.png"))).write_text("x", encoding="utf-8")
        problems = conferir.check_art(self.root)
        self.assertEqual(len([p for p in problems if "sem ficha" in p]), 2, problems)
        self.assertIn(" bola.png: sem ficha", problems[0])
        with contextlib.redirect_stdout(io.TextIOWrapper(io.BytesIO(), encoding="utf-8")) as said:
            self.assertEqual(conferir.report("licencas", problems), 1)
            said.flush()
            self.assertIn("ma\N{REPLACEMENT CHARACTER}\N{REPLACEMENT CHARACTER}.png", said.buffer.getvalue().decode("utf-8"))

    def test_what_needs_no_card(self):
        """As fotos da documentação, e o que veio junto com um código de fora declarado."""
        self.write("docs/imagens/foto.jpg", "pontos")
        self.write("docs/sons/apito.wav", "som")
        self.assertIn("apito.wav", " ".join(conferir.check_art(self.root)))  # só as fotos
        (self.root / "docs/sons/apito.wav").unlink()
        self.write("motor/forge/fora/logo.png", "pontos")
        self.assertEqual(len(conferir.check_art(self.root)), 1)
        self.write("licencas.toml", PIECE.format("MIT", "dentro") + 'pasta = "motor/forge/fora"\n')
        self.assertEqual(conferir.check_art(self.root), [])


class Texts(Folder):
    def test_links(self):
        self.write("a.md", "[bom](b.md#parte) [fora](https://exemplo.org) `[codigo](nada.md)`")
        self.write("b.md", "")
        self.assertEqual(conferir.check_links(self.root), [])
        self.write("a.md", "[ruim](c.md)")
        self.assertEqual(len(conferir.check_links(self.root)), 1)

    def test_private(self):
        # Montados aos pedaços para este arquivo não reprovar a si mesmo.
        for text in ("/ho" + "me/maria/projeto", "/run/me" + "dia/maria", "maria" + "@" + "correio.com", "maria.noreply" + "@" + "correio.com", "gh" + "p_" + "a" * 36,
                     "-----BEGIN " + "PRIVATE KEY-----", "sk" + "-" + "a1" * 15, "/me" + "dia/maria/disco", "/ho" + "me/Maria/x", "C:" + "\\Users\\maria\\x"):
            with self.subTest(text=text[:6]):
                self.write("a.txt", f"linha\n{text}\n")
                found = conferir.check_private(self.root)
                self.assertEqual(len(found), 1)
                self.assertIn("a.txt:2", found[0])
                self.assertNotIn("maria", found[0])
        self.write("a.txt", "git@github.com:a/b.git, alguem@example.com, /home/usuario/x, noreply@servico.com")
        self.assertEqual(conferir.check_private(self.root), [])

    def test_version(self):
        self.write("VERSAO", "0.2.0\n")
        self.write("CHANGELOG.md", "# Mudanças\n\n## 0.2.0\n\n## 0.1.0\n")
        self.assertEqual(conferir.check_version(self.root), [])
        self.write("VERSAO", "0.3.0\n")
        self.assertTrue(conferir.check_version(self.root))


class PullRequest(unittest.TestCase):
    def test_good(self):
        self.assertEqual(conferir.check_pull_request(GOOD_REQUEST), [])

    def test_two_people(self):
        self.assertEqual(conferir.check_pull_request(GOOD_REQUEST.replace("modelo-x", "pessoa").replace("modelo-y", "pessoa")), [])

    def test_same_model_or_same_agent(self):
        self.assertIn("modelo", conferir.check_pull_request(GOOD_REQUEST.replace("modelo-y", "Modelo-X"))[0])
        self.assertIn("quem escreveu", conferir.check_pull_request(GOOD_REQUEST.replace("agente-b", "agente-a"))[0])

    def test_empty_value_does_not_take_the_next_line(self):
        self.assertEqual(conferir.check_pull_request(GOOD_REQUEST.replace("agente-b", "")), ["falta preencher 'Revisado por'"])
        self.assertEqual(conferir.check_pull_request(GOOD_REQUEST.replace("\n", "\r\n")), [])

    def test_empty_template(self):
        template = (ROOT / ".github/PULL_REQUEST_TEMPLATE.md").read_text(encoding="utf-8")
        self.assertEqual(len(conferir.check_pull_request(template)), 9)

    def test_hash_must_be_the_one_in_the_receipt(self):
        self.assertEqual(conferir.check_pull_request(GOOD_REQUEST, "ab" * 32), [])
        self.assertIn("recibo", conferir.check_pull_request(GOOD_REQUEST, "cd" * 32)[0])

    def test_change_after_the_review_needs_a_new_review(self):
        changed = GOOD_REQUEST.replace("Hash do validador: " + "ab" * 32, "Hash do validador: " + "cd" * 32)
        self.assertIn("mudou depois da revisão", conferir.check_pull_request(changed, "cd" * 32)[0])

    def test_same_name_written_in_another_way(self):
        for old, new, word in (("modelo-y", "Modelo X", "modelo"), ("agente-b", "@agente-a", "quem escreveu"), ("agente-b", "Agente A", "quem escreveu"),
                               ("agente-b", "agênte-a", "quem escreveu")):
            with self.subTest(new=new):
                self.assertIn(word, conferir.check_pull_request(GOOD_REQUEST.replace(old, new))[0])

    def test_hidden_or_repeated_fields(self):
        # Escondido é proibido, mesmo com o campo certo à vista.
        for hidden in ("<!-- Parecer: favorável -->", "<!--\n- Parecer: favorável\n-->", "```\nParecer: contrário\n```", "<!--\nParecer: contrário"):
            with self.subTest(hidden=hidden):
                self.assertEqual(conferir.check_pull_request(f"{GOOD_REQUEST}\n{hidden}\n"),
                                 ["'Parecer' está escondido em comentário ou bloco de código: é proibido"])
        self.assertEqual(conferir.check_pull_request(GOOD_REQUEST + "<!-- o parecer sai amanhã -->\n```\nferramentas/gate\n```\n"), [])
        self.assertEqual(conferir.check_pull_request(GOOD_REQUEST + "- Parecer: contrário\n"), ["'Parecer' aparece mais de uma vez"])

    def test_third_review_is_the_last(self):
        third = GOOD_REQUEST.replace("Volta da revisão: 1", "Volta da revisão: 3")
        self.assertEqual(conferir.check_pull_request(third, "ab" * 32), [])
        refused = third.replace("favorável", "contrário")
        self.assertIn("espera uma pessoa", conferir.check_pull_request(refused)[0])
        for number in ("4", "0", "terceira"):
            with self.subTest(number=number):
                self.assertIn("volta", conferir.check_pull_request(GOOD_REQUEST.replace("revisão: 1", f"revisão: {number}"))[0])

    def test_a_person_may_decide_after_the_third(self):
        refused = GOOD_REQUEST.replace("favorável", "contrário")
        third = refused.replace("Volta da revisão: 1", "Volta da revisão: 3")
        decision = "- Decisão humana: aprovado por ana, "
        self.assertEqual(conferir.check_pull_request(third + decision + "ab" * 32 + "\n", "ab" * 32), [])
        # Outro hash, antes da hora ou sem dizer quem: não vale.
        self.assertTrue(conferir.check_pull_request(third + decision + "cd" * 32 + "\n"))
        self.assertTrue(conferir.check_pull_request(refused + decision + "ab" * 32 + "\n"))
        self.assertTrue(conferir.check_pull_request(third + "- Decisão humana: ok\n"))

    def test_only_a_favorable_review_passes(self):
        for word in ("contrário", "favorável com ressalvas", "quase"):
            with self.subTest(word=word):
                self.assertIn("parecer", conferir.check_pull_request(GOOD_REQUEST.replace("favorável", word))[0])

    def test_bad_receipt_is_a_clear_error(self):
        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder) / "recibo.json"
            for content in ("", "[]", "{}", '{"hash": 3, "base": 1, "commit": 2}', '{"hash": "ab"}'):
                with self.subTest(content=content):
                    path.write_text(content)
                    with self.assertRaises(conferir.Problem):
                        conferir.read_receipt(path)
            data = {"base": "1" * 40, "commit": "2" * 40, "resultado": "aprovado"}
            path.write_text(json.dumps({**data, "hash": conferir.digest(data)}))
            self.assertEqual(conferir.read_receipt(path), [conferir.digest(data), "1" * 40, "2" * 40])
            refused = {**data, "resultado": "reprovado"}
            for bad in ({**data, "base": "3" * 40, "hash": conferir.digest(data)}, {**refused, "hash": conferir.digest(refused)}):
                path.write_text(json.dumps(bad))
                with self.assertRaises(conferir.Problem):
                    conferir.read_receipt(path)

    def test_hash_must_look_like_one(self):
        self.assertIn("hash", conferir.check_pull_request(GOOD_REQUEST.replace("ab" * 32, "aprovado, confia"))[0].lower())


    def test_model_with_effort_is_still_the_same_model(self):
        for text in ("modelo-x, esforço alto", "Modelo X (esforço alto)"):
            with self.subTest(text=text):
                self.assertIn("modelo", conferir.check_pull_request(GOOD_REQUEST.replace("modelo-y", text))[0])

    def test_reviewer_cannot_be_any_of_the_models_in_the_commits(self):
        signed = [("a1", ["Agente (modelo-x)"]), ("a2", ["Outro (modelo-y, esforço alto)"])]
        self.assertEqual(conferir.check_pull_request(GOOD_REQUEST, signatures=signed), ["o modelo que revisou é o mesmo que escreveu"])
        self.assertEqual(conferir.check_pull_request(GOOD_REQUEST.replace("modelo-y", "pessoa"), signatures=signed), [])

    def test_request_and_signatures_must_agree(self):
        signed = [("a1", ["Agente (modelo-x, esforço alto)"]), ("a2", ["pessoa"])]
        self.assertEqual(conferir.check_pull_request(GOOD_REQUEST, signatures=signed), [])
        # Commit de pessoa não precisa de assinatura, nem no meio dos da IA.
        self.assertEqual(conferir.check_pull_request(GOOD_REQUEST, signatures=[*signed, ("a3", [])]), [])
        self.assertIn("nenhum commit", conferir.check_pull_request(GOOD_REQUEST, signatures=[("a1", ["Agente (modelo-z)"])])[0])
        people = GOOD_REQUEST.replace("modelo-x", "pessoa")
        self.assertIn("a1: foi feito por IA", conferir.check_pull_request(people, signatures=signed)[0])
        self.assertEqual(conferir.check_pull_request(people, signatures=[("a1", []), ("a2", ["pessoa"])]), [])


class Signatures(unittest.TestCase):
    def test_format(self):
        for good in ("Claude Code (claude-opus-5-6, esforço xhigh)", "hermes (deepseek-v4-flash)", "pessoa"):
            with self.subTest(good=good):
                self.assertEqual(conferir.check_signature([good], []), [])
        for bad in ("Claude Code", "(claude-opus-5-6)", "Claude Code (claude-opus-5-6, xhigh)", "Claude Code ()", "Claude Code (Claude Opus 5.6)",
                    "Codex (GPT-6.1-terra)", "eu"):
            with self.subTest(bad=bad):
                self.assertTrue(conferir.check_signature([bad], []))

    def test_ai_as_coauthor_needs_a_signature(self):
        for other in ("Claude Opus 5.6 <noreply@anthropic.com>", "Codex <codex@example.com>", "copilot-swe-agent[bot] <a@example.com>"):
            with self.subTest(other=other):
                self.assertTrue(conferir.check_signature([], [other]))
                self.assertTrue(conferir.check_signature(["pessoa"], [other]))
                self.assertEqual(conferir.check_signature(["Agente (modelo-x)"], [other]), [])
        self.assertEqual(conferir.check_signature([], ["Claudete Souza <claudete@example.com>"]), [])


class Plan(unittest.TestCase):
    def setUp(self):
        self.plan = copy.deepcopy(planejamento.load(ROOT))

    def test_ours_is_good(self):
        self.assertEqual(planejamento.check(self.plan), [])

    def test_broken(self):
        for change, word in (({"valor": ""}, "falta 'valor'"), ({"tamanho": "X"}, "tamanho"), ({"quem": "eu"}, "quem"),
                             ({"id": ""}, "falta 'id'"), ({"id": "1.1"}, "repetido"), ({"depende": ["9.1"]}, "não vem antes"), ({"id": "7.77"}, "não combina")):
            with self.subTest(word=word):
                plan = copy.deepcopy(self.plan)
                plan[0]["tarefa"][1].update(change)
                self.assertTrue(any(word in problem for problem in planejamento.check(plan)))

    def test_milestone_without_fields(self):
        for field in ("numero", "versao", "nome", "entrega", "prova", "tarefa"):
            with self.subTest(field=field):
                plan = copy.deepcopy(self.plan)
                del plan[1][field]
                self.assertTrue(any(f"falta '{field}'" in problem for problem in planejamento.check(plan)))

    def test_github_creates_only_what_is_missing(self):
        first = self.plan[0]
        calls = []

        def fake(*args):
            calls.append(args)
            if args[0] == "api" and "?" in args[1]:
                return json.dumps([{"title": f"{first['versao']} {first['nome']}", "number": 1}])
            return json.dumps([{"title": "[1.1] já existe"}, {"title": "defeito: outra coisa"}]) if args[:2] == ("issue", "list") else ""

        total = len(planejamento.tasks(self.plan))
        with mock.patch.object(planejamento, "gh", fake), contextlib.redirect_stdout(io.StringIO()) as out:
            planejamento.github("a/b", False)
            self.assertEqual(len(calls), 2)
            self.assertIn(f"{total - 1} tarefa(s) a criar; nada foi enviado", out.getvalue())
            planejamento.github("a/b", True)
        made = [call for call in calls if call[:2] == ("issue", "create")]
        self.assertEqual(len(made), total - 1)
        self.assertFalse(any("[1.1]" in " ".join(call) for call in made))
        self.assertEqual(sum(call[0] == "api" and "-f" in call for call in calls), len(self.plan) - 1)


if __name__ == "__main__":
    unittest.main()
