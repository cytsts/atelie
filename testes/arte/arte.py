# SPDX-License-Identifier: MIT
"""A arte e o som de começo são os que o gerador faz, sempre iguais; há tudo o que foi prometido, a letra tem os acentos, e os sons não estalam."""
import array
import io
import shutil
import sys
import tempfile
import unittest
import unittest.mock
import wave
from pathlib import Path

ART = Path(sys.argv.pop(1)).resolve()
sys.path[:0] = [str(ART), str(ART / "gerador")]
import fazer  # noqa: E402
import games  # noqa: E402
import letters  # noqa: E402
import screen  # noqa: E402
from draw import read_png  # noqa: E402


def cells(name, w, h):
    """Os quadros de uma folha, na ordem dos números."""
    wide, tall, data = read_png((ART / name).read_bytes())
    return [b"".join(data[((y + row) * wide + x) * 4:((y + row) * wide + x + w) * 4] for row in range(h)) for y in range(0, tall, h) for x in range(0, wide, w)]


def heard(name):
    with wave.open(io.BytesIO((ART / name).read_bytes())) as file:
        assert (file.getnchannels(), file.getsampwidth(), file.getframerate()) == (1, 2, 22050), name
        samples = array.array("h", file.readframes(file.getnframes()))
    if sys.byteorder == "big":
        samples.byteswap()
    return samples


class Made(unittest.TestCase):
    def test_files_are_what_the_generator_makes(self):
        """De uma vez só, porque fazer tudo leva dez segundos: os de verdade batem, e numa cópia estragada cada estrago aparece."""
        made = list(fazer.made())
        for name, content in made:
            self.assertTrue(fazer.same(name, (ART / name).read_bytes(), content), f"{name}: rode python3 arte/fazer.py escrever")
        self.assertLess(sum(len(content) for _name, content in made), 10e6)
        with tempfile.TemporaryDirectory() as place, unittest.mock.patch.object(fazer, "made", lambda: made):
            copy = Path(shutil.copytree(ART, Path(place) / "arte"))
            self.assertEqual(fazer.check(copy), [])
            sound = bytearray((copy / "sons/pulo.wav").read_bytes())
            sound[2000] ^= 1
            (copy / "sons/pulo.wav").write_bytes(sound)
            (copy / "mesa/domino.png").write_bytes((copy / "mesa/pecas.png").read_bytes())
            (copy / "fichas.toml").unlink()
            self.assertEqual(sorted(problem.split(":")[0] for problem in fazer.check(copy)), ["fichas.toml", "mesa/domino.png", "sons/pulo.wav"])

    def test_small_pieces_come_out_the_same_twice(self):
        for draw in (screen.panels, games.pieces, lambda: games.card("copas", "K", games.Font())):
            self.assertEqual(draw().png(), draw().png())


class Promised(unittest.TestCase):
    def all_different(self, found, count):
        self.assertEqual(len(set(found[:count])), count)
        self.assertTrue(all(any(cell[3::4]) for cell in found[:count]), "há um quadro vazio")
        self.assertFalse(any(any(cell[3::4]) for cell in found[count:]), "sobra desenho depois do último")

    def test_table_games(self):
        self.all_different(cells("mesa/baralho.png", *games.CARD), 52 + 4)
        self.all_different(cells("mesa/domino.png", *games.STONE), 28 + 1)
        self.all_different(cells("mesa/pecas.png", games.PIECE, games.PIECE), 16)
        self.assertEqual(len(games.STONES), 28)
        self.assertTrue(all(len(dots) == value for value, dots in games.DOTS.items()))
        for face, pips in games.PIPS.items():
            self.assertEqual(len(set(pips)), face)
        for name in ("madeira", "verde"):                   # a casa de baixo à esquerda é escura, e a do lado, clara
            wide, _tall, data = read_png((ART / f"mesa/tabuleiro-{name}.png").read_bytes())
            dark, light = (sum(data[((32 + 7 * 96 + 48) * wide + 32 + 96 * x + 48) * 4:][:3]) for x in (0, 1))
            self.assertLess(dark + 100, light)

    def test_screen(self):
        self.all_different(cells("tela/icones.png", screen.ICON, screen.ICON), len(screen.ICONS))
        self.assertEqual(len(set(screen.ICONS)), len(screen.ICONS))

    def test_accents(self):
        font = letters.Font()
        self.assertEqual(font.missing(), [])
        for letter, bare in zip("áàâãéêíóôõúüç", "aaaaeeiooouuc"):
            self.assertGreater(len(font.glyph(font.codes[ord(letter)])), len(font.glyph(font.codes[ord(bare)])) - (bare in "ci"), letter)
            self.assertNotEqual(font.glyph(font.codes[ord(letter)]), font.glyph(font.codes[ord(bare)]), letter)
        self.assertEqual(font.missing("a\ue000b"), ["\ue000"])


class Heard(unittest.TestCase):
    def test_sounds(self):
        names = sorted(path.relative_to(ART).as_posix() for path in (ART / "sons").glob("*.wav"))
        self.assertGreaterEqual(len(names), 20)
        self.assertEqual(len({bytes(heard(name)) for name in names}), len(names))
        for name in names:
            with self.subTest(name=name):
                samples = heard(name)
                self.assertLess(len(samples) / 22050, 2)
                self.assertEqual((samples[0], samples[-1]), (0, 0))  # começa e acaba no silêncio: não estala
                self.assertTrue(20000 < max(map(abs, samples)) < 32000)

    def test_songs_repeat_without_a_seam(self):
        """A primeira amostra é a que a última pedia: a cauda das notas do fim continua no começo, sem degrau nem silêncio."""
        for name in ("passeio", "aventura"):
            with self.subTest(name=name):
                samples = heard(f"musicas/{name}.wav")
                self.assertGreater(abs(samples[-1]), 50)     # o fim ainda soa: sem isso, não haveria emenda a conferir
                self.assertLess(abs(samples[0] - (2 * samples[-1] - samples[-2])), 20)
                self.assertGreater(len(samples) / 22050, 15)


if __name__ == "__main__":
    unittest.main()
