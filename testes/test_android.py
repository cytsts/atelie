# SPDX-License-Identifier: MIT
"""O que a ferramenta do Android aceita e recusa. Montar um APK de verdade pede o kit; compilar o motor para ele é etapa do validador."""
import re
import subprocess
import sys
import tempfile
import unittest
import zipfile
from pathlib import Path
from xml.dom import minidom

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "ferramentas"))
import android  # noqa: E402
from comum import Problem  # noqa: E402

GOOD = {"id": '"a.b"', "nome": '"Rato & <Gato>"', "tela": '"em-pe"', "icone": '"icone.xml"', "fundo": '"#102030"'}


class Game(unittest.TestCase):
    def setUp(self):
        temporary = tempfile.TemporaryDirectory()
        self.addCleanup(temporary.cleanup)
        self.folder = Path(temporary.name)

    def write(self, **changes):
        (self.folder / "android.toml").write_text("".join(f"{k} = {v}\n" for k, v in {**GOOD, **changes}.items() if v))

    def test_what_is_refused(self):
        with self.assertRaisesRegex(Problem, "falta .*android.toml"):
            android.read_game(self.folder)
        for change, says in (({"nome": None}, "falta nome"), ({"id": '"Rato"'}, "id é como"), ({"id": '"a.b-c"'}, "id é como"), ({"tela": '"torta"'}, "tela é"), ({"fundo": '"azul"'}, "fundo é")):
            self.write(**change)
            with self.assertRaisesRegex(Problem, says):
                android.read_game(self.folder)

    def test_manifest(self):
        self.write()
        page = minidom.parseString(android.manifest(android.read_game(self.folder), "0.3.12"))
        one = lambda tag, name: page.getElementsByTagName(tag)[0].getAttribute(name)
        self.assertEqual(one("application", "android:label"), "Rato & <Gato>")
        self.assertEqual((one("manifest", "package"), one("manifest", "android:versionCode"), one("manifest", "android:versionName")), ("a.b", "3012", "0.3.12"))
        self.assertEqual(one("activity", "android:screenOrientation"), "sensorPortrait")
        self.assertFalse(page.getElementsByTagName("uses-permission"))

    def test_newer_version_has_bigger_number(self):
        codes = [android.version_code(v) for v in ("0.0.0", "0.0.2", "0.1.0", "0.1.999", "0.999.0", "1.0.0")]
        self.assertEqual(codes, sorted(set(codes)))
        self.assertGreater(codes[0], 0)
        with self.assertRaises(Problem):
            android.version_code("0.1000.0")

    def test_names_match_the_engine(self):
        """A parte em Java e a em C++ se acham pelo nome: um erro aqui só apareceria no aparelho."""
        java = (ROOT / "motor/android/AtelieActivity.java").read_text()
        engine = (ROOT / "motor/forge/Common_3/OS/Android/AndroidBase.cpp").read_text()
        native = re.findall(r"native void (\w+)", java)
        self.assertEqual(sorted(f"Java_io_github_cytsts_atelie_AtelieActivity_{name}" for name in native), sorted(android.ENTRIES[1:]))
        for name in native:
            self.assertIn(f"TF_ANDROID_JAVA_NATIVE_EVENT(ForgeBaseActivity, {name})", engine)
        kinds = {"Ljava/lang/String;": "String", "Landroid/view/Surface;": "Surface", "F": "float", "[F": "float[]", "V": "void"}
        plain = "\n".join(line for line in engine.splitlines() if "showAutoDismissAlert" not in line)
        called = set(re.findall(r'"(\w+)",\s*"\(([^)]*)\)([^"]+)"', plain)) - {("getIntent", "", "Landroid/content/Intent;"), ("getStringExtra", "Ljava/lang/String;", "Ljava/lang/String;")}
        self.assertEqual({name for name, _, _ in called}, {"showAlert", "getSupportedRefreshRates", "setRefreshRate"})
        for name, takes, gives in called:
            kind = [kinds[k] for k in re.findall(r"\[?(?:L[^;]+;|[A-Z])", takes)]
            self.assertRegex(java, rf"public {re.escape(kinds[gives])} {name}\({', '.join(rf'{k} \w+' for k in kind)}\)")


def kit():
    try:
        return android.Kit()
    except Problem as problem:
        return str(problem)


@unittest.skipIf(isinstance(kit(), str), "sem o kit do Android")
class Package(unittest.TestCase):
    """Um APK de mentira, com uma biblioteca de três linhas: o certo passa, e cada defeito é dito."""

    @classmethod
    def setUpClass(cls):
        temporary = tempfile.TemporaryDirectory()
        cls.addClassCleanup(temporary.cleanup)
        cls.kit, cls.base = kit(), Path(temporary.name)
        game = cls.base / "rato"
        for name in ("PathStatement.txt", "gpu.data", "GPUCfg/gpu.cfg", "Fonts/NotoSans-Regular.ttf", "CompiledShaders/ANDROID_VULKAN/atelie-window.vert"):
            file = cls.base / "build/rato/assets" / name
            file.parent.mkdir(parents=True, exist_ok=True)
            file.write_text("x")
        game.mkdir()
        (game / "android.toml").write_text("".join(f"{k} = {v}\n" for k, v in GOOD.items()))
        (game / "icone.xml").write_text((ROOT / "exemplos/ola/icone.xml").read_text())
        cls.library("build/rato/libjogo.so")
        cls.apk = android.pack(cls.kit, game, android.read_game(game), cls.base / "build")

    @classmethod
    def library(cls, name, *options, target="aarch64", names=tuple(android.ENTRIES), calls="", api=android.MINIMUM):
        source = "".join(f"void {n}(void) {{}}\n" for n in names) + (f"void {calls}(void);\nvoid use(void) {{ {calls}(); }}\n" if calls else "")
        out = cls.base / name
        clang = cls.kit.llvm("strip").parent / f"{target}-linux-android{api}-clang"
        subprocess.run([clang, "-shared", "-x", "c", "-", "-o", out, *(options or ["-Wl,-z,max-page-size=16384"])], input=source, text=True, check=True)
        return out.read_bytes()

    def remade(self, change=None, drop="", pack=zipfile.ZIP_STORED):
        """O mesmo APK com a biblioteca trocada, um arquivo a menos ou compressão. A biblioteca começa numa página, menos quando se comprime."""
        out = self.base / f"{self.id().rpartition('.')[2]}.apk"
        with zipfile.ZipFile(self.apk) as old, zipfile.ZipFile(out, "w") as new:
            for item in old.infolist():
                if item.filename == drop:
                    continue
                data = old.read(item)
                if item.filename != android.LIBRARY:
                    new.writestr(item, data)
                    continue
                info = zipfile.ZipInfo(item.filename)
                info.compress_type = pack
                start = new.fp.tell() + 30 + len(item.filename)
                info.extra = bytes(-start % android.PAGE) if pack == zipfile.ZIP_STORED else b""
                new.writestr(info, change or data)
        return out

    def refused(self, says, **how):
        with self.assertRaisesRegex(Problem, says):
            android.check(self.kit, self.remade(**how))

    def test_good_one_passes(self):
        android.check(self.kit, self.apk)

    def test_changed_after_signing(self):
        self.refused("apksigner falhou")

    def test_small_pages(self):
        self.refused("não serve a aparelho com páginas de 16 KB", change=self.library("pequena.so", "-Wl,-z,max-page-size=4096"))

    def test_compressed(self):
        self.refused("sem compressão", pack=zipfile.ZIP_DEFLATED)

    def test_other_processor(self):
        self.refused("não é arm64", change=self.library("outra.so", target="x86_64"))

    def test_asks_what_android_lacks(self):
        self.refused(r"pede o que o Android não tem: libEGL\.so", change=self.library("pede.so", "-Wl,-z,max-page-size=16384", "-Wl,--no-as-needed", "-lEGL"))

    def test_calls_what_came_later(self):
        data = self.library("nova.so", "-Wl,-z,max-page-size=16384", "-landroid", target="aarch64", calls="AChoreographer_postVsyncCallback", api=33)
        self.refused("chama o que o Android 10 não tem: AChoreographer_postVsyncCallback", change=data)

    def test_lost_name(self):
        self.refused("não oferece .*nativeThermalEvent", change=self.library("falta.so", "-Wl,-z,max-page-size=16384", names=android.ENTRIES[:-1]))

    def test_missing_file(self):
        self.refused("falta assets/gpu.data", drop="assets/gpu.data")


if __name__ == "__main__":
    unittest.main()
