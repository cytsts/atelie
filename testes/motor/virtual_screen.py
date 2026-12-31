# SPDX-License-Identifier: MIT
"""Uma tela virtual (Xvfb) com teclado brasileiro, e quem aperta as teclas dela."""
import contextlib, ctypes as c, os, shutil, subprocess, sys, threading, time

SKIP = 77


class Screen:
    program = None                                         # quem a usa e conta os quadros; cada batida espera ele a ver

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

    def settle(self, seconds):
        """Dois quadros depois da batida: o que já estava no meio pode não a ter visto. Numa máquina cheia um quadro demora, e só esperar um tempo não bastava."""
        self.X.XSync(self.d, 0)
        if not self.program or not self.program.frame:
            return time.sleep(seconds)
        until = self.program.frame + 2
        self.program.wait(lambda: self.program.frame >= until)

    @contextlib.contextmanager
    def without_waiting(self):
        """Para bater enquanto o programa está parado, ou ver várias batidas num quadro só."""
        program, self.program = self.program, None
        yield
        self.program = program

    def key(self, name, down):
        code = self.X.XKeysymToKeycode(self.d, c.c_ulong(self.X.XStringToKeysym(name.encode())))
        assert code, name
        self.T.XTestFakeKeyEvent(self.d, c.c_uint(code), int(down), 0), self.settle(.06)

    def tap(self, name):
        self.key(name, True), self.key(name, False)

    def button(self, n):
        for down in (1, 0):
            self.hold(n, down)

    def hold(self, n, down):
        self.T.XTestFakeButtonEvent(self.d, n, int(down), 0), self.settle(.06)

    def move_to(self, x, y):
        self.T.XTestFakeMotionEvent(self.d, -1, x, y, 0), self.settle(.06)

    def move_by(self, dx, dy):
        self.T.XTestFakeRelativeMotionEvent(self.d, dx, dy, 0), self.settle(.04)


class Program:
    """Um programa aberto na tela virtual, que conta o que entendeu e, com "quadro 1", "quadro 2", quantos já fez."""
    def __init__(self, path, screen, *options):
        self.p = subprocess.Popen([path, *options], env=screen.environment, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, text=True)
        self.lines, self.frame, screen.program = [], 0, self
        threading.Thread(target=self.listen, daemon=True).start()

    def listen(self):
        for line in self.p.stdout:
            if line.startswith("quadro "):
                self.frame = int(line.split()[1])
            else:
                self.lines.append(line)

    def said(self):
        return [line.strip() for line in list(self.lines)]

    def last(self, which):
        return next((line for line in reversed(self.said()) if line.startswith(which)), "")

    def wait(self, right, limit=5.):
        end = time.time() + limit
        while time.time() < end and not right() and self.p.poll() is None:
            time.sleep(.02)
        return right()

    def expect(self, right, what, limit=5.):
        if self.wait(right, limit):
            return print("certo:", what)
        self.p.kill()
        sys.exit(f"ERRO: {what}\nsaída {self.p.poll()}, últimas linhas: {[line for line in self.said() if not line.startswith('20')][-12:]}")

    def ends_well(self):
        self.p.wait(10)
        assert self.p.returncode == 0, f"fechou com {self.p.returncode}"
        print("tudo certo")
