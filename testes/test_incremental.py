# SPDX-License-Identifier: MIT
"""O que não mudou não roda de novo, e nada do que mudou escapa. O projeto de mentira é compilado de verdade."""
import json
import os
import shutil
import subprocess
import unittest
from unittest import mock

from test_validador import STEPS, Repository

PROJECT = {
    "CMakeLists.txt": """cmake_minimum_required(VERSION 3.25)
project(prova CXX)
enable_testing()
add_library(base STATIC base.cpp)
add_executable(um um.cpp)
target_link_libraries(um base)
add_executable(dois dois.cpp)
add_test(NAME um COMMAND um)
add_test(NAME dois COMMAND dois)
add_test(NAME dado COMMAND dois "${CMAKE_CURRENT_SOURCE_DIR}/dados/a.txt")
add_test(NAME roteiro COMMAND python3 -B "${CMAKE_CURRENT_SOURCE_DIR}/testes/x/roteiro.py" $<TARGET_FILE:dois>)
add_test(NAME "sinal+no.nome" COMMAND dois)
add_test(NAME pulado COMMAND sh -c "exit 77")
set_tests_properties(pulado PROPERTIES SKIP_RETURN_CODE 77)
set_tests_properties(um PROPERTIES REQUIRED_FILES "${CMAKE_CURRENT_SOURCE_DIR}/longe/guia.md")
""",
    "base.h": "int base();\n",
    "base.cpp": '#include "base.h"\nint base() { return 0; }\n',
    "um.cpp": '#include "base.h"\nint main() { return base(); }\n',
    "dois.cpp": "#include <cstdio>\nint main(int n, char** v) { return n > 1 && !fopen(v[1], \"r\"); }\n",
    "dados/a.txt": "a\n",
    "dados/b.txt": "b\n",
    "longe/guia.md": "guia\n",
    "testes/x/roteiro.py": "import sys\nsys.path.insert(0, __file__.rsplit('/', 2)[0] + '/y')\nimport ajuda\n",
    "testes/y/ajuda.py": "\n",
}
BUILD = """
[[etapa]]
nome = "compila"
comando = ["sh", "-c", "cmake -S . -B '{montagem}' -G Ninja && cmake --build '{montagem}'"]

[[etapa]]
nome = "roda"
depois = "compila"
comando = ["python3", "ferramentas/ctest.py", "{montagem}"]
"""


@unittest.skipUnless(shutil.which("cmake") and shutil.which("ninja") and shutil.which("c++"), "precisa de cmake, ninja e compilador")
class ByContent(Repository):
    def setUp(self):
        super().setUp()
        for name, text in PROJECT.items():
            self.write(name, text)
        self.write("validador/etapas.toml", STEPS + BUILD)
        self.commit("feat: projeto")

    def validate(self, *options, code=0):
        """Os testes que rodaram nesta volta."""
        done = self.tool("validar", "rodar", *options)
        self.assertEqual(done.returncode, code, done.stdout + done.stderr)
        note = self.root / "out/validador/montagem/passou.json"
        now = json.loads(note.read_text()) if note.exists() else {}
        before, self.before = getattr(self, "before", {}), now
        self.said = done.stdout
        return {name for name in now if now[name] != before.get(name)} - {"máquina"}

    def change(self, name, text):
        self.write(name, text)
        self.commit("feat: muda")
        return self.validate()

    def test_only_what_changed(self):
        self.assertEqual(self.validate(), {"um", "dois", "dado", "roteiro", "sinal+no.nome"})
        first = self.said
        self.assertIn("6 de 6 testes rodados", first)
        self.assertEqual(self.validate(), set())
        self.assertIn("1 de 6 testes rodados", self.said)      # o pulado não passou: tenta sempre
        self.assertEqual([line for line in self.said.splitlines() if line.startswith("hash")], [line for line in first.splitlines() if line.startswith("hash")])

        self.assertEqual(self.change("base.cpp", '#include "base.h"\nint base() { return 1 - 1 * 1 + 0 * __LINE__; }\n// nada\n'), set(), "o programa pronto é o mesmo")
        self.assertEqual(self.change("base.cpp", '#include "base.h"\n#include <cstdio>\nint base() { return puts("oi") < 0; }\n'), {"um"})
        self.assertEqual(self.change("dois.cpp", PROJECT["dois.cpp"] + "int more() { return 7; }\n"), {"dois", "dado", "roteiro", "sinal+no.nome"})
        self.assertEqual(self.change("dados/b.txt", "outro\n"), {"dado"}, "o vizinho do arquivo pode ser lido também")
        self.assertEqual(self.change("testes/y/ajuda.py", "x = 1\n"), {"roteiro"}, "um roteiro usa os de outra pasta")
        self.assertEqual(self.change("longe/guia.md", "outro\n"), {"um"}, "o que o teste diz que lê")
        self.assertEqual(self.change("CMakeLists.txt", PROJECT["CMakeLists.txt"].replace("NAME dois COMMAND dois)", "NAME dois COMMAND dois /dev/null)")), {"dois"})

    def test_what_fails_is_not_remembered(self):
        """Falhou, roda de novo até passar. E quem volta ao que era não aproveita um resultado mais velho por engano."""
        self.validate()
        self.write("base.cpp", '#include "base.h"\nint base() { return 3; }\n')
        self.commit("feat: quebra")
        for _ in range(2):
            self.assertNotIn("um", self.validate(code=1))
            self.assertIn("um (Failed)", self.said)
        self.assertEqual(self.change("base.cpp", '#include "base.h"\nint base() { return 0; }\n'), set())

    def test_how_the_test_is_described(self):
        """O mesmo programa com outra regra é outro teste: nestes dois, a volta do zero reprovaria."""
        plain = PROJECT["CMakeLists.txt"] + 'add_test(NAME oi COMMAND sh -c "echo oi")\nadd_test(NAME oba COMMAND sh -c "echo oba")\n'
        self.assertLessEqual({"oi", "oba"}, self.change("CMakeLists.txt", plain))
        for rule in ("oi PROPERTIES WILL_FAIL TRUE", "oba PROPERTIES FAIL_REGULAR_EXPRESSION oba"):
            self.write("CMakeLists.txt", plain + f"set_tests_properties({rule})\n")
            self.commit("feat: outra regra")
            self.validate(code=1)
            self.assertIn("2 de 8 testes rodados", self.said)

    def test_same_name_twice(self):
        """O CMake aceita, em pastas diferentes. A memória guardaria um só, e o outro passaria sem rodar."""
        self.write("CMakeLists.txt", PROJECT["CMakeLists.txt"] + "add_subdirectory(z)\n")
        self.write("z/CMakeLists.txt", 'add_test(NAME um COMMAND sh -c "exit 1")\n')
        self.commit("feat: dois")
        self.validate(code=1)
        self.assertIn("mais de um teste chamado um", self.said)

    def test_script_library_and_environment(self):
        """Um roteiro que deixa de ser programa, uma biblioteca que se junta ao abrir e um arquivo que só o ambiente aponta."""
        self.write("CMakeLists.txt", PROJECT["CMakeLists.txt"].replace("STATIC", "SHARED") + """add_test(NAME direto COMMAND "${CMAKE_CURRENT_SOURCE_DIR}/r/s.sh")
add_test(NAME ambiente COMMAND sh -c "cat $LISTA")
set_tests_properties(ambiente PROPERTIES ENVIRONMENT "LISTA=${CMAKE_CURRENT_SOURCE_DIR}/lista/l.txt")
""")
        self.write("r/s.sh", "#!/bin/sh\n")
        self.write("lista/l.txt", "1\n")
        (self.root / "r/s.sh").chmod(0o755)
        self.commit("feat: mais")
        self.validate()
        self.assertEqual(self.change("lista/l.txt", "2\n"), {"ambiente"})
        self.assertIn("um", self.change("base.cpp", '#include "base.h"\nint base() { volatile int none = 0; return none; }\n'), "o programa pronto não muda, e a biblioteca sim")
        (self.root / "r/s.sh").chmod(0o644)
        self.commit("feat: não roda mais")
        self.validate(code=1)

    def test_file_saved_in_the_middle(self):
        """Gravado enquanto o teste rodava: não se sabe qual dos dois passou, e então nenhum passou."""
        self.write("CMakeLists.txt", PROJECT["CMakeLists.txt"] + 'add_test(NAME meio COMMAND sh -c "echo x >> ${CMAKE_CURRENT_SOURCE_DIR}/meio/a.txt")\n')
        self.write("meio/a.txt", "")
        self.commit("feat: meio")
        self.assertNotIn("meio", self.validate())

    def test_older_commit(self):
        """Voltar a um commit antigo também é mudar: a hora dele é mais velha que a do que já se compilou."""
        self.validate()
        self.write("dois.cpp", PROJECT["dois.cpp"] + "int more() { return 7; }\n")
        with mock.patch.dict(os.environ, GIT_COMMITTER_DATE="2020-01-01T10:00:00", GIT_AUTHOR_DATE="2020-01-01T10:00:00"):
            self.commit("feat: antigo")
        self.assertEqual(self.validate(), {"dois", "dado", "roteiro", "sinal+no.nome"})

    def test_deleted_file(self):
        """O commit que apaga um arquivo não o acha na pasta guardada da volta anterior."""
        self.validate()
        self.git("rm", "-q", "base.h")
        self.git("commit", "-q", "-m", "feat: apaga")
        self.validate(code=1)
        self.assertIn("FALHOU  compila", self.said)
        self.assertIn("parada  roda", self.said)

    def test_file_that_becomes_a_folder(self):
        self.validate()
        self.git("rm", "-q", "dados/b.txt")
        self.write("dados/b.txt/c.txt", "c\n")
        self.write("dados/liga", "x")
        self.assertEqual(self.change("dados/d.txt", "d\n"), {"dado"})
        (self.root / "dados/liga").unlink()
        (self.root / "dados/liga").symlink_to("d.txt")
        self.commit("feat: liga")
        self.validate()
        source = self.root / "out/validador/fonte"
        self.assertEqual((source / "dados/b.txt/c.txt").read_text(), "c\n")
        self.assertTrue((source / "dados/liga").is_symlink())
        said = subprocess.run(["diff", "-r", "--exclude=.git", "--exclude=out", self.root, source], capture_output=True, text=True).stdout
        self.assertEqual(said, "", "a pasta guardada tem de ser igual ao commit")

    def test_complete_starts_from_nothing(self):
        self.validate()
        mark = (self.root / "out/validador/montagem/build.ninja").stat().st_mtime_ns
        self.assertEqual(self.validate("--completa"), set())
        self.assertIn("6 de 6 testes rodados", self.said)
        self.assertIn("do zero", self.said)
        self.assertEqual((self.root / "out/validador/montagem/build.ninja").stat().st_mtime_ns, mark, "a completa não usa nem mexe na guardada")

    def test_another_compiler(self):
        """O ninja não percebe que o compilador mudou. A marca da máquina, sim."""
        self.validate()
        note = self.root / "out/validador/montagem/passou.json"
        note.write_text(json.dumps(json.loads(note.read_text()) | {"máquina": "outra"}))
        self.validate()
        self.assertIn("6 de 6 testes rodados", self.said)


class Tools(Repository):
    STEP = '\n[[etapa]]\nnome = "olha"\nolha = ["a", "b*.txt"]\ncomando = ["sh", "-c", "cat a/x b1.txt && ! ls c.txt"]\n'
    TESTS = """import os, unittest
class A(unittest.TestCase):
    def test_one(self): pass
    def test_two(self): self.assertNotIn("RUIM", os.environ)
    @unittest.skipUnless("TEM" in os.environ, "falta uma coisa")
    def test_three(self): pass
"""

    def setUp(self):
        super().setUp()
        for name in ("a/x", "b1.txt", "c.txt"):
            self.write(name, "1\n")

    def said(self, step, stderr=False):
        self.write("validador/etapas.toml", STEPS + step)
        self.commit("feat: olha")
        done = self.tool("validar", "rodar")
        return done.stderr if stderr else done.stdout

    def test_only_what_was_declared(self):
        """A etapa roda numa pasta sem o resto: se precisar de algo que não declarou, falha na hora."""
        self.assertIn("passou  olha", self.said(self.STEP))
        self.assertIn("FALHOU  olha", self.said(self.STEP.replace("! ls", "ls")))
        self.assertIn("não há nada em 'nada'", self.said(self.STEP.replace('"a"', '"nada"'), stderr=True))

    def test_tests_of_the_tools(self):
        """O que passou não roda de novo; o que falhou, ou foi pulado, sim, até passar."""
        def ran(**env):
            with mock.patch.dict(os.environ, env):
                return self.tool("testes", "--lembrar", str(self.base / "guarda")).stdout.splitlines()[-1]
        self.write("testes/test_a.py", self.TESTS)
        self.assertEqual(ran(RUIM="1"), "3 testes, 1 com erro, 1 pulados")
        self.assertEqual(ran(RUIM="1"), "2 testes, 1 com erro, 1 pulados; os outros 1 já tinham passado assim")
        self.assertEqual(ran(), "2 testes, 0 com erro, 1 pulados; os outros 1 já tinham passado assim")
        self.assertEqual(ran(), "1 testes, 0 com erro, 1 pulados; os outros 2 já tinham passado assim")
        self.assertEqual(ran(TEM="1"), "1 testes, 0 com erro, 0 pulados; os outros 2 já tinham passado assim")
        self.assertEqual(ran(), "0 testes, 0 com erro, 0 pulados; os outros 3 já tinham passado assim")
        self.write("nota.txt", "outra\n")
        self.assertEqual(ran(), "3 testes, 0 com erro, 1 pulados")


if __name__ == "__main__":
    unittest.main()
