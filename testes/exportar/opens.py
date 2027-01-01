# SPDX-License-Identifier: MIT
"""O pacote de um exemplo abre noutra pasta, em janela e em tela cheia, numa tela virtual e sem ver o projeto. Uso: opens.py <imagens>"""
import contextlib, ctypes as c, io, subprocess, sys, tempfile, time
from pathlib import Path

from outside import ROOT, boxed, unpack
sys.path.insert(0, str(ROOT / "testes/motor"))
import exportar
from virtual_screen import Screen

WIDE, TALL = 1280, 800                                      # a tela virtual


class Event(c.Structure):
    """O pedaço de um aviso do X11 que interessa aqui: o de ClientMessage."""
    _fields_ = [("type", c.c_int), ("serial", c.c_ulong), ("sent", c.c_int), ("display", c.c_void_p), ("window", c.c_ulong), ("kind", c.c_ulong), ("format", c.c_int), ("data", c.c_long * 5), ("rest", c.c_long * 12)]


class Image(c.Structure):
    _fields_ = [("width", c.c_int), ("height", c.c_int), ("xoffset", c.c_int), ("format", c.c_int), ("data", c.c_void_p), ("orders", c.c_int * 5), ("line", c.c_int)]


class Manager:
    """O mínimo de um gerente de janelas: escuta na janela raiz e atende quem pede tela cheia, como os de verdade."""
    def __init__(self, screen):
        self.X, self.d = screen.X, screen.d
        self.X.XInternAtom.restype, self.X.XGetImage.restype = c.c_ulong, c.POINTER(Image)
        self.root = c.c_ulong(self.X.XDefaultRootWindow(self.d))
        self.state, self.full = (self.X.XInternAtom(self.d, name, 0) for name in (b"_NET_WM_STATE", b"_NET_WM_STATE_FULLSCREEN"))
        self.X.XSelectInput(self.d, self.root, c.c_long(1 << 19)), self.X.XSync(self.d, 0)

    def serve(self, size):
        event = Event()
        while self.X.XPending(self.d):
            self.X.XNextEvent(self.d, c.byref(event))
            if event.type == 33 and event.kind == self.state and event.data[1] == self.full:
                place = (0, 0, WIDE, TALL) if event.data[0] else (0, 0, *size)
                self.X.XMoveResizeWindow(self.d, c.c_ulong(event.window), *place), self.X.XSync(self.d, 0)

    def colors(self, x, y, side=60):
        """As cores de um quadrado da tela: uma só quer dizer que ali ninguém desenhou. O chão do exemplo tem três."""
        image = self.X.XGetImage(self.d, self.root, x, y, side, side, c.c_ulong(0xFFFFFFFF), 2)
        data = c.string_at(image.contents.data, image.contents.line * side)
        self.X.XFree(c.c_void_p(image.contents.data)), self.X.XFree(image)
        return {data[i:i + 3] for i in range(0, len(data), 4)}


with tempfile.TemporaryDirectory() as place, Screen() as screen:
    said = io.StringIO()
    with contextlib.redirect_stdout(said):
        package = exportar.export(sys.argv[1], name="Vila", out=place)
    assert "caminho desta máquina" not in said.getvalue(), said.getvalue()
    folder = unpack(package, Path(place, "aberto"))
    credits = (folder / "CREDITOS.txt").read_text()
    assert "The Forge" in credits and "Noto Sans" in credits and "Jolt" not in credits and "cgltf" not in credits, credits
    assert all((folder / "licencas" / f"{name}.txt").stat().st_size > 500 for name in ("atelie", "the-forge", "stb", "volk", "noto-sans"))
    screen.connect(), screen.promise_borders()
    manager, size = Manager(screen), (640, 360)
    line, env = boxed(folder, ["PACOTE/jogar", "--tela", "%dx%d" % size], DISPLAY=screen.name)
    log = Path(place, "saida.txt")                          # num arquivo: um cano que ninguém lê enche, e o programa para
    with open(log, "w") as output:
        game = subprocess.Popen(line, env=env, cwd="/", stdout=output, stderr=subprocess.STDOUT)

    def expect(right, what):
        end = time.time() + 60
        while not right():
            if time.time() > end or game.poll() is not None:
                game.kill()
                sys.exit(f"ERRO: {what}\nsaída {game.poll()}: {log.read_text()[-2000:]}")
            manager.serve(size), time.sleep(.05)
        print("certo:", what)

    inner, corner = (size[0] - 70, size[1] - 70), (WIDE - 70, TALL - 70)
    expect(lambda: len(manager.colors(*inner)) > 1, "abre em janela e desenha")
    assert len(manager.colors(*corner)) == 1, "a janela já ocupava a tela toda"
    screen.focus(), screen.tap("F11")
    expect(lambda: len(manager.colors(*corner)) > 1, "F11 enche a tela, e o desenho vai até o canto")
    screen.tap("F11")
    expect(lambda: len(manager.colors(*corner)) == 1 and len(manager.colors(*inner)) > 1, "F11 de novo volta à janela")
    screen.tap("Escape")
    assert game.wait(20) == 0, f"fechou com {game.returncode}: {log.read_text()[-2000:]}"
print("tudo certo")
