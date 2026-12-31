# SPDX-License-Identifier: MIT
"""Uma tela virtual (Xvfb) com teclado brasileiro, e quem aperta as teclas dela."""
import ctypes as c, os, shutil, subprocess, sys, threading, time

SKIP = 77


class Screen:
    def __enter__(self):
        if not shutil.which("Xvfb"):
            print("pulado: não há Xvfb"), sys.exit(SKIP)
        reading, writing = os.pipe()                       # o próprio Xvfb escolhe um número livre e o escreve aqui
        self.x = subprocess.Popen(["Xvfb", "-displayfd", str(writing), "-screen", "0", "1280x800x24", "-noreset"], pass_fds=[writing], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        os.close(writing)
        with os.fdopen(reading) as f:
            number = f.readline().strip()
        if not number:                                     # a caixa de alguns agentes não deixa abrir tela nenhuma
            self.x.wait(), print("pulado: o Xvfb está instalado e não abre aqui"), sys.exit(SKIP)
        self.name = ":" + number
        self.environment = {k: v for k, v in os.environ.items() if k != "WAYLAND_DISPLAY"} | {"DISPLAY": self.name}
        self.has_accents = bool(shutil.which("setxkbmap")) and subprocess.run(["setxkbmap", "-layout", "br"], env=self.environment, stderr=subprocess.DEVNULL).returncode == 0
        return self

    def __exit__(self, *_):
        self.x.terminate(), self.x.wait()

    def connect(self):
        self.X, self.T = c.CDLL("libX11.so.6"), c.CDLL("libXtst.so.6")
        self.X.XOpenDisplay.restype = c.c_void_p
        self.X.XStringToKeysym.restype = c.c_ulong
        self.d = c.c_void_p(self.X.XOpenDisplay(self.name.encode()))

    def promise_borders(self):
        """Deixa a tela como se um programa já tivesse falado das bordas da janela: sem gerente de janelas, ninguém vai dizer o tamanho delas."""
        self.X.XInternAtom(self.d, b"_NET_FRAME_EXTENTS", 0), self.X.XSync(self.d, 0)

    def focus(self):
        """Sem gerente de janelas ninguém dá o foco: é preciso pedir. Há janelas de ajuda que nunca aparecem, e pedir para elas é erro que não importa."""
        ignore = c.CFUNCTYPE(c.c_int, c.c_void_p, c.c_void_p)(lambda *_: 0)
        self.X.XSetErrorHandler.restype = c.c_void_p
        before = self.X.XSetErrorHandler(ignore)
        root, parent, children, n, who, how = c.c_ulong(), c.c_ulong(), c.POINTER(c.c_ulong)(), c.c_uint(), c.c_ulong(), c.c_int()
        for _ in range(40):
            self.X.XQueryTree(self.d, c.c_ulong(self.X.XDefaultRootWindow(self.d)), c.byref(root), c.byref(parent), c.byref(children), c.byref(n))
            for i in range(n.value):
                self.X.XSetInputFocus(self.d, c.c_ulong(children[i]), 1, 0)
            self.X.XSync(self.d, 0), self.X.XGetInputFocus(self.d, c.byref(who), c.byref(how))
            if who.value in children[:n.value]:
                break
            time.sleep(.05)
        self.X.XSetErrorHandler(c.c_void_p(before))

    def key(self, name, down):
        code = self.X.XKeysymToKeycode(self.d, c.c_ulong(self.X.XStringToKeysym(name.encode())))
        assert code, name
        self.T.XTestFakeKeyEvent(self.d, c.c_uint(code), int(down), 0), self.X.XSync(self.d, 0), time.sleep(.06)

    def tap(self, name):
        self.key(name, True), self.key(name, False)

    def button(self, n):
        for down in (1, 0):
            self.hold(n, down)

    def hold(self, n, down):
        self.T.XTestFakeButtonEvent(self.d, n, int(down), 0), self.X.XSync(self.d, 0), time.sleep(.06)

    def move_to(self, x, y):
        self.T.XTestFakeMotionEvent(self.d, -1, x, y, 0), self.X.XSync(self.d, 0), time.sleep(.06)

    def move_by(self, dx, dy):
        self.T.XTestFakeRelativeMotionEvent(self.d, dx, dy, 0), self.X.XSync(self.d, 0), time.sleep(.04)


class Program:
    """Um programa aberto na tela virtual, que conta o que entendeu."""
    def __init__(self, path, screen, *options):
        self.p = subprocess.Popen([path, *options], env=screen.environment, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, text=True)
        self.lines = []
        threading.Thread(target=lambda: self.lines.extend(iter(self.p.stdout.readline, "")), daemon=True).start()

    def said(self):
        return [line.strip() for line in list(self.lines)]

    def last(self, which):
        return next((line for line in reversed(self.said()) if line.startswith(which)), "")

    def expect(self, right, what, limit=5.):
        end = time.time() + limit
        while time.time() < end:
            if right():
                return print("certo:", what)
            if self.p.poll() is not None:
                break
            time.sleep(.02)
        if right():
            return print("certo:", what)
        self.p.kill()
        sys.exit(f"ERRO: {what}\nsaída {self.p.poll()}, últimas linhas: {[line for line in self.said() if not line.startswith('20')][-12:]}")

    def ends_well(self):
        self.p.wait(10)
        assert self.p.returncode == 0, f"fechou com {self.p.returncode}"
        print("tudo certo")
