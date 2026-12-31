# SPDX-License-Identifier: MIT
"""O mapa do código: acha o que cada módulo oferece, usa e que teste o cobre, e reprova quando fica velho."""
import json
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "ferramentas"))
import mapa  # noqa: E402

LICENSE = "// SPDX-License-Identifier: MIT\n"
HEADER = LICENSE + """// Guarda as pedras do rio. Só as grandes.
//   pedra --lista    não faz parte da frase
#pragma once
#define LARGE(x) \\
    large_macro(x)
#include "Common_3/Coisa.h"
#include "atelie/agua.h"
struct Outside; class Later;
namespace atelie {
constexpr int Limit = 2, Other = 3;  // esta chave { não fecha
constexpr const char* Word = "{ (";  /* nem
    esta ( */
constexpr float half(float x) { return x / 2; }
struct Stone { float size = 1; void roll(int turns = 0); bool big() const { return size > 1; } };  // struct Fake { }
class River final : public Water {
    void hidden_first();
public:
    River(int);
    ~River();
    float wide() const, deep_at(Stone where = {1}) const;
    std::function<void(int)> when_full;
    template <class F> void each(F&& what) { what(1); }
    struct Bank { void inner(); };
    bool operator==(const River&) const;
private:
    friend class Boat;
    void hidden_last();
};
enum class Kind { Big, Small };
template <class T> T pick(const std::vector<T>& from, const std::vector<int>& skip = {}, const char* why = "; struct Text {");
void drop(Stone&), drop(River&), lift(Stone&, float (*how)(int));
inline Stone operator+(Stone a, Stone) { return a; }
using Name = int;
extern int hidden;
namespace detail { int deep(); }
}
int global_one(void);
"""


class Map(unittest.TestCase):
    def setUp(self):
        temporary = tempfile.TemporaryDirectory()
        self.addCleanup(temporary.cleanup)
        self.root = Path(temporary.name)
        for name, text in {
            "motor/include/atelie/pedra.h": HEADER,
            "motor/include/atelie/agua.h": LICENSE + "// A água.\nstruct Water {};\n",
            "motor/src/pedra.cpp": LICENSE + '#include "atelie/pedra.h"\nstatic int only_here() { return 1; }\n',
            "motor/src/areia.cpp": LICENSE + '// A areia, que o cabeçalho das pedras promete.\n#include "atelie/agua.h"\n#include "atelie/pedra.h"\nvoid drop(Stone&) {}\n',
            "motor/forge/Common_3/Coisa.h": "struct Foreign {};\n",
            "nucleo/include/atelie/mapa.h": LICENSE + "// O mapa do rio.\nint bends();\n",
            "nucleo/src/mapa.cpp": LICENSE + '#include "atelie/mapa.h"\n#include "atelie/agua.h"\nint bends() { return 3; }\n',
            "testes/motor/pedra.cpp": LICENSE + '// Confere as pedras.\n#include "atelie/pedra.h"\n',
            "testes/motor/CMakeLists.txt": 'add_executable(t_pedra pedra.cpp)\nadd_test(NAME pedras COMMAND t_pedra)\n',
            "ferramentas/rio.py": '"""Mede o rio.\n\nMais coisa."""\nimport os\nimport comum\n\n\ndef measure():\n    pass\n\n\ndef _inner():\n    pass\n\n\nclass Tide:\n    def rise(self):\n        pass\n\n    def _hidden(self):\n        pass\n',
            "ferramentas/comum.py": '"""O comum."""\n',
            "testes/test_rio.py": '"""O rio."""\nimport rio\nTEXT = """\n#include "Common_3/Coisa.h"\n"""\n',
        }.items():
            (self.root / name).parent.mkdir(parents=True, exist_ok=True)
            (self.root / name).write_text(text, encoding="utf-8")

    def module(self, name):
        return next(module for module in mapa.build(self.root) if module["arquivo"] == name)

    def test_cpp(self):
        stone = self.module("motor/include/atelie/pedra.h")
        self.assertEqual(stone["oferece"], ["Limit", "Other", "Word", "half", "Stone: roll, big", "River: wide, deep_at, each", "Kind", "pick", "drop", "lift", "deep", "global_one"])
        self.assertEqual(stone["para"], "Guarda as pedras do rio.")
        self.assertEqual(stone["com"], ["motor/src/areia.cpp", "motor/src/pedra.cpp"])
        self.assertEqual(stone["usa"], ["motor/forge/", "motor/include/atelie/agua.h"])
        self.assertEqual(stone["testes"], ["pedras"])
        self.assertEqual(self.module("motor/include/atelie/agua.h")["testes"], ["pedras"], "o teste chega na água pelo cabeçalho das pedras")

    def test_program_built_another_way(self):
        for way in ("if(NOT ANDROID)\n  add_executable(t_pedra pedra.cpp)\nendif()", 'atelie_program(t_pedra pedra.cpp FOLDER "${CMAKE_BINARY_DIR}/t")'):
            (self.root / "testes/motor/CMakeLists.txt").write_text(way + "\nadd_test(NAME pedras COMMAND t_pedra)\n")
            self.assertEqual(self.module("motor/include/atelie/pedra.h")["testes"], ["pedras"], way)
    def test_other_folder(self):
        module = self.module("nucleo/include/atelie/mapa.h")
        self.assertEqual((module["com"], module["usa"]), (["nucleo/src/mapa.cpp"], ["motor/include/atelie/agua.h"]))

    def test_python(self):
        river = self.module("ferramentas/rio.py")
        self.assertEqual((river["para"], river["oferece"], river["usa"], river["testes"]), ("Mede o rio.", ["measure", "Tide: rise"], ["ferramentas/comum.py"], ["testes/test_rio.py"]))

    def test_test_uses_the_tool_and_not_what_it_quotes(self):
        self.assertEqual(self.module("testes/test_rio.py")["usa"], ["ferramentas/rio.py"])

    def test_foreign_code_stays_out(self):
        self.assertFalse([module for module in mapa.build(self.root) if module["arquivo"].startswith("motor/forge")])

    def test_old_map_fails(self):
        self.assertIn("está velho", " ".join(mapa.check(self.root)))
        (self.root / "mapa.json").write_text(mapa.text_of(mapa.build(self.root)), encoding="utf-8")
        self.assertEqual(mapa.check(self.root), [])
        self.assertEqual(len(json.loads((self.root / "mapa.json").read_text(encoding="utf-8"))["modulos"]), 7)
        (self.root / "motor/src/pedra.cpp").write_text(LICENSE + '#include "atelie/pedra.h"\nstatic int only_here() { return 2; }\n')
        self.assertEqual(mapa.check(self.root), [], "mudar só por dentro não envelhece o mapa")
        for name, before, now in (("ferramentas/rio.py", "class Tide:", "def new():\n    pass\n\n\nclass Tide:"), ("motor/include/atelie/pedra.h", "    River(int);", "    River(int); void flood();")):
            path, text = self.root / name, (self.root / name).read_text(encoding="utf-8")
            path.write_text(text.replace(before, now), encoding="utf-8")
            self.assertIn("está velho", " ".join(mapa.check(self.root)), name)
            path.write_text(text, encoding="utf-8")
            self.assertEqual(mapa.check(self.root), [])

    def test_module_without_purpose_fails(self):
        (self.root / "ferramentas/mudo.py").write_text("x = 1\n")
        (self.root / "mapa.json").write_text(mapa.text_of(mapa.build(self.root)), encoding="utf-8")
        self.assertEqual(len(mapa.check(self.root)), 1)
        self.assertIn("ferramentas/mudo.py: diga", mapa.check(self.root)[0])


if __name__ == "__main__":
    unittest.main()
