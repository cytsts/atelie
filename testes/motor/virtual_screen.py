# SPDX-License-Identifier: MIT
"""Uma tela virtual (Xvfb) com teclado brasileiro, e quem aperta as teclas dela."""
import ctypes as c, os, shutil, subprocess, sys, time

SKIP = 77


class Screen:
    def __enter__(self):
        if not shutil.which("Xvfb"):
            print("pulado: não há Xvfb"), sys.exit(SKIP)
        reading, writing = os.pipe()                       # o próprio Xvfb escolhe um número livre e o escreve aqui
        self.x = subprocess.Popen(["Xvfb", "-displayfd", str(writing), "-screen", "0", "1280x800x24", "-noreset"], pass_fds=[writing], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        os.close(writing)
        with os.fdopen(reading) as f:
            self.name = ":" + f.readline().strip()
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

    def focus(self):
        """Sem gerente de janelas ninguém dá o foco: é preciso pedir."""
        root, parent, children, n = c.c_ulong(), c.c_ulong(), c.POINTER(c.c_ulong)(), c.c_uint()
        self.X.XQueryTree(self.d, c.c_ulong(self.X.XDefaultRootWindow(self.d)), c.byref(root), c.byref(parent), c.byref(children), c.byref(n))
        for i in range(n.value):
            self.X.XSetInputFocus(self.d, c.c_ulong(children[i]), 1, 0)
        self.X.XSync(self.d, 0)

    def key(self, name, down):
        code = self.X.XKeysymToKeycode(self.d, c.c_ulong(self.X.XStringToKeysym(name.encode())))
        assert code, name
        self.T.XTestFakeKeyEvent(self.d, c.c_uint(code), int(down), 0), self.X.XSync(self.d, 0), time.sleep(.06)

    def tap(self, name):
        self.key(name, True), self.key(name, False)

    def button(self, n):
        for down in (1, 0):
            self.T.XTestFakeButtonEvent(self.d, n, down, 0), self.X.XSync(self.d, 0), time.sleep(.06)

    def move_to(self, x, y):
        self.T.XTestFakeMotionEvent(self.d, -1, x, y, 0), self.X.XSync(self.d, 0), time.sleep(.06)

    def move_by(self, dx, dy):
        self.T.XTestFakeRelativeMotionEvent(self.d, dx, dy, 0), self.X.XSync(self.d, 0), time.sleep(.04)
