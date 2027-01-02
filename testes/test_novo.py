# SPDX-License-Identifier: MIT
"""O projeto novo nasce inteiro, com o nome certo, e nada que já existe é trocado."""
import struct
import sys
import tempfile
import tomllib
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "ferramentas"))
import novo  # noqa: E402
from comum import Problem  # noqa: E402


class New(unittest.TestCase):
    def setUp(self):
        place = tempfile.TemporaryDirectory()
        self.addCleanup(place.cleanup)
        self.place = Path(place.name)

    def test_the_folder_has_everything_the_scene_asks_for(self):
        folder = novo.create('A "Vó" e o Pão', self.place)
        self.assertEqual(folder.name, "a-vo-e-o-pao")
        project = tomllib.loads((folder / "projeto.toml").read_text(encoding="utf-8"))["projeto"]
        self.assertEqual((project["nome"], project["pontos_por_metro"]), ('A "Vó" e o Pão', 16))
        asked = [project["cena"]]
        for path in folder.rglob("*.toml"):
            for table in tomllib.loads(path.read_text(encoding="utf-8")).values():
                asked += [part["arquivo"] for part in table.values() if isinstance(part, dict) and "arquivo" in part] + [table[key] for key in ("imagem",) if isinstance(table.get(key), str)]
        self.assertGreater(len(asked), 6)
        for name in asked:
            self.assertTrue((folder / name).is_file(), name)
        for path in folder.rglob("*"):
            if path.is_file() and path.suffix != ".png":
                text = path.read_text(encoding="utf-8")
                self.assertNotIn(novo.NAME, text, path)
                self.assertNotIn("SPDX", text, "o projeto é de quem o criou")

    def test_the_hero_is_as_tall_as_a_person(self):
        folder = novo.create("Jogo", self.place)
        width, height = struct.unpack(">2I", (folder / "arte/heroi.png").read_bytes()[16:24])
        self.assertEqual((width / 4, height / 16), (16, 1.75))

    def test_refuses_what_exists_and_empty_names(self):
        folder = novo.create("Jogo", self.place)
        (folder / "projeto.toml").write_text("meu", encoding="utf-8")
        for name in ("Jogo", "jogo!", "", "...", "a\nb"):
            with self.assertRaises(Problem):
                novo.create(name, self.place)
        self.assertEqual((folder / "projeto.toml").read_text(encoding="utf-8"), "meu")
        self.assertEqual([one.name for one in self.place.iterdir()], ["jogo"])

    def test_the_editor_never_fills_a_folder_that_exists(self):
        (self.place / "damas").mkdir()
        for kind in (("--2d",), ("--demo", "mesa")):
            with self.assertRaises(Problem) as said:
                novo.main(["Damas", *kind, "--nova", "--em", str(self.place)])
            self.assertIn("já existe", str(said.exception))
        self.assertEqual(list((self.place / "damas").iterdir()), [])


if __name__ == "__main__":
    unittest.main()
