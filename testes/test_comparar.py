# SPDX-License-Identifier: MIT
"""O que o comparador chama de mudança. As fotos são conferidas em testes/motor/compare.py; rodar de verdade pede placa de vídeo."""
import contextlib
import io
import sys
import tempfile
import unittest
from pathlib import Path
from unittest import mock

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "ferramentas"))
import comparar  # noqa: E402


class Times(unittest.TestCase):
    def test_what_is_a_change(self):
        for before, now, moved in (([5, 5.1, 4.9], [5, 5.1, 4.9], False),       # a mesma coisa
                                   ([5, 5.1, 4.9], [6, 6.1, 5.9], True),        # mais lento
                                   ([5, 5.1, 4.9], [4, 4.1, 3.9], True),        # mais rápido também se diz
                                   ([5, 7, 4], [6, 6.1, 5.9], False),           # varia tanto que não dá para saber
                                   ([5, 5, 5], [5.2, 5.2, 5.2], False),         # 4% não se nota
                                   ([.10, .10, .10], [.14, .14, .14], False),   # 40% de quase nada
                                   ([0, 0, 0], [3, 3, 3], True)):               # de nada para alguma coisa
            self.assertEqual(comparar.judge(before, now)[2], moved, (before, now))


class Report(unittest.TestCase):
    def setUp(self):
        temporary = tempfile.TemporaryDirectory()
        self.addCleanup(temporary.cleanup)
        self.base = Path(temporary.name)

    def shots(self, side, **photos):
        folder = self.base / side / "ola"
        folder.mkdir(parents=True)
        for name, text in photos.items():
            (folder / f"{name}.png").write_text(text)
        return folder.parent

    def show(self, before, now, times=({("a", "tudo"): 5.0}, {("a", "tudo"): 5.0})):
        def compare(_build, first, second, shown):
            shown.touch()
            return first.read_text() != second.read_text(), "dito pelo comparador"
        photos = {"antes": comparar.same_every_time([before], "antes"), "agora": comparar.same_every_time([now], "agora")}
        with mock.patch.object(comparar, "compare_photos", compare), mock.patch.object(comparar, "OUT", self.base / "saida"), \
                mock.patch.object(comparar, "ROOT", self.base), contextlib.redirect_stdout(io.StringIO()) as said:
            return comparar.show(photos, {"antes": [times[0]], "agora": [times[1]]}, None), said.getvalue()

    def test_nothing_changed(self):
        code, said = self.show(self.shots("1", a="x"), self.shots("2", a="x"))
        self.assertEqual(code, 0)
        self.assertIn("NADA MUDOU", said)
        self.assertFalse((self.base / "saida/ola/a-diferenca.png").exists())

    def test_photo_changed(self):
        code, said = self.show(self.shots("1", a="x"), self.shots("2", a="y"))
        self.assertEqual(code, 1)
        self.assertIn("ALGO MUDOU", said)
        self.assertEqual({path.name for path in (self.base / "saida/ola").iterdir()}, {"a-antes.png", "a-agora.png", "a-diferenca.png"})

    def test_same_name_in_two_programs(self):
        before, now = self.shots("1", a="x"), self.shots("2", a="x")
        for side, text in ((before, "x"), (now, "y")):
            (side / "cenas").mkdir()
            (side / "cenas/a.png").write_text(text)
        code, said = self.show(before, now)
        self.assertEqual(code, 1)
        self.assertIn("ola/a", said)
        self.assertIn("cenas/a", said)

    def test_photo_came_or_went(self):
        for before, now, said in ({"a": "x"}, {"a": "x", "b": "x"}, "nova"), ({"a": "x", "b": "x"}, {"a": "x"}, "sumiu"):
            code, text = self.show(self.shots(f"{said}-1", **before), self.shots(f"{said}-2", **now))
            self.assertEqual(code, 1)
            self.assertIn(said, text)

    def test_time_changed(self):
        code, said = self.show(self.shots("1", a="x"), self.shots("2", a="x"), ({("a", "tudo"): 5.0}, {("a", "tudo"): 7.5}))
        self.assertEqual(code, 1)
        self.assertIn("mudou +50%", said)

    def test_step_came_or_went_or_was_zero(self):
        two = {("a", "tudo"): 5.0, ("a", "sombras"): 3.0}
        for before, now, text in ((two, {("a", "tudo"): 5.0}, "sumiu"), ({("a", "tudo"): 5.0}, two, "nova"), ({("a", "tudo"): 0.0}, {("a", "tudo"): 5.0}, "mudou")):
            code, said = self.show(self.shots(f"{text}-1", a="x"), self.shots(f"{text}-2", a="x"), (before, now))
            self.assertEqual(code, 1, said)
            self.assertIn(text, said)

    def test_base_from_before_an_example(self):
        (self.base / "exemplos/ola").mkdir(parents=True)
        self.assertEqual(comparar.those_in(self.base), ["ola"])
        self.assertEqual(comparar.those_in(comparar.ROOT), list(comparar.PROGRAMS))

    def test_photo_that_changes_by_itself(self):
        with self.assertRaisesRegex(comparar.Problem, "sem ninguém mexer"):
            comparar.same_every_time([self.shots("1", a="x"), self.shots("2", a="y")], "antes")


if __name__ == "__main__":
    unittest.main()
