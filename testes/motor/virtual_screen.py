# SPDX-License-Identifier: MIT
"""Uma tela virtual (Xvfb) com teclado brasileiro, e quem aperta as teclas dela."""
import contextlib, ctypes as c, os, shutil, signal, subprocess, sys, threading, time
from pathlib import Path

SKIP = 77


class Screen:
    program = None                                         # quem a usa; cada batida espera ele a ver

    def __enter__(self):
        if not shutil.which("Xvfb"):
            print("pulado: não há Xvfb"), sys.exit(SKIP)
        reading, writing = os.pipe()                       # o próprio Xvfb escolhe um número livre e o escreve aqui
        self.x = subprocess.Popen(["Xvfb", "-displayfd", str(writing), "-screen", "0", "1280x800x24", "-noreset", "-r"], pass_fds=[writing], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)  # -r: com a máquina cheia, uma tecla demora a soltar e se repetiria
        os.close(writing)
        with os.fdopen(reading) as f:
            number = f.readline().strip()
        if not number:                                     # a caixa de alguns agentes não deixa abrir tela nenhuma
            self.x.wait(), print("pulado: o Xvfb está instalado e não abre aqui"), sys.exit(SKIP)
        self.name = ":" + number
        # Nada chega à tela de verdade: sem WAYLAND_DISPLAY o GTK ainda acharia a "wayland-0" sozinho, e por isso também se diz que é X11.
        self.environment = {k: v for k, v in os.environ.items() if k not in ("WAYLAND_DISPLAY", "DBUS_SESSION_BUS_ADDRESS")} | {"DISPLAY": self.name, "GDK_BACKEND": "x11", "ATELIE_SEM_CAIXA": "1"}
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

    def resize(self, wide, high):
        """Como quem puxa o canto da janela. O foco tem de estar nela."""
        who, how = c.c_ulong(), c.c_int()
        self.X.XGetInputFocus(self.d, c.byref(who), c.byref(how))
        self.X.XResizeWindow(self.d, who, wide, high), self.settle()

    def title(self):
        """O nome da janela que está com o foco, como os gerentes de janelas o leem."""
        who, how, kind, bits, many, left, text = c.c_ulong(), c.c_int(), c.c_ulong(), c.c_int(), c.c_ulong(), c.c_ulong(), c.c_char_p()
        self.X.XInternAtom.restype = c.c_ulong
        name, utf8 = (c.c_ulong(self.X.XInternAtom(self.d, one, 0)) for one in (b"_NET_WM_NAME", b"UTF8_STRING"))
        self.X.XGetInputFocus(self.d, c.byref(who), c.byref(how))
        self.X.XGetWindowProperty(self.d, who, name, c.c_long(0), c.c_long(256), 0, utf8, c.byref(kind), c.byref(bits), c.byref(many), c.byref(left), c.byref(text))
        return (text.value or b"").decode()

    def ask_to_close(self):
        """Como quem clica no X da janela. O foco tem de estar nela."""
        who, how, event = c.c_ulong(), c.c_int(), (c.c_long * 24)()
        self.X.XGetInputFocus(self.d, c.byref(who), c.byref(how)), self.X.XInternAtom.__setattr__("restype", c.c_ulong)
        event[0], event[4], event[5], event[6] = 33, who.value, self.X.XInternAtom(self.d, b"WM_PROTOCOLS", 0), 32
        event[7] = self.X.XInternAtom(self.d, b"WM_DELETE_WINDOW", 0)
        self.X.XSendEvent(self.d, who, 0, 0, event), self.settle()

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

    def settle(self):
        """Espera o programa ver a batida, por mais que ele demore. Esperar um tempo, ou contar quadros, falhava em máquina cheia."""
        self.X.XSync(self.d, 0), self.X.XSync(self.d, 0)     # na volta da segunda, o que a primeira soltou já foi entregue a todos
        if self.program:
            self.program.catch_up()

    @contextlib.contextmanager
    def without_waiting(self):
        """Para bater enquanto o programa está parado, ou ver várias batidas num quadro só."""
        program, self.program = self.program, None
        yield
        self.program = program

    def key(self, name, down):
        code = self.X.XKeysymToKeycode(self.d, c.c_ulong(self.X.XStringToKeysym(name.encode())))
        assert code, name
        self.T.XTestFakeKeyEvent(self.d, c.c_uint(code), int(down), 0), self.settle()

    def tap(self, name):
        self.key(name, True), self.key(name, False)

    def button(self, n):
        for down in (1, 0):
            self.hold(n, down)

    def hold(self, n, down):
        self.T.XTestFakeButtonEvent(self.d, n, int(down), 0), self.settle()

    def move_to(self, x, y):
        self.T.XTestFakeMotionEvent(self.d, -1, x, y, 0), self.settle()

    def move_by(self, dx, dy):
        self.T.XTestFakeRelativeMotionEvent(self.d, dx, dy, 0), self.settle()


class Program:
    """Um programa aberto na tela virtual, que conta o que entendeu e responde "visto 1", "visto 2" a quem pergunta: veja seen.h."""
    def __init__(self, path, screen, *options):
        self.p = subprocess.Popen([path, *options], env=screen.environment, stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, text=True)
        self.lines, self.asked, self.seen, screen.program = [], 0, 0, self
        threading.Thread(target=self.listen, daemon=True).start()

    def listen(self):
        for line in self.p.stdout:
            if line.startswith("visto "):
                self.seen = int(line.split()[1])
            else:
                self.lines.append(line)

    def catch_up(self):
        """Volta quando o programa já viu tudo o que foi batido, ou se ele fechou: a última tecla pode ser a que o fecha."""
        self.asked += 1
        with contextlib.suppress(BrokenPipeError):
            os.write(self.p.stdin.fileno(), b"?")
        if not self.wait(lambda: self.seen >= self.asked, 60) and self.p.poll() is None:
            self.p.kill(), sys.exit("ERRO: em um minuto, o programa não viu a batida")

    def pause(self):
        """Para o programa, e só volta quando ele parou mesmo: o que se bater agora chega a ele de uma vez."""
        while Path(f"/proc/{self.p.pid}/stat").read_text().rsplit(")", 1)[1].split()[0] != "T":
            self.p.send_signal(signal.SIGSTOP), time.sleep(.001)

    def said(self):
        return [line.strip() for line in list(self.lines)]

    def last(self, which):
        return next((line for line in reversed(self.said()) if line.startswith(which)), "")

    def wait(self, right, limit=5.):
        end = time.time() + limit
        while time.time() < end and not right() and self.p.poll() is None:
            time.sleep(.02)
        return right()

    def expect(self, right, what, limit=30.):
        if self.wait(right, limit):
            return print("certo:", what)
        self.p.kill()
        sys.exit(f"ERRO: {what}\nsaída {self.p.poll()}, últimas linhas: {[line for line in self.said() if not line.startswith('20')][-12:]}")

    def ends_well(self):
        self.p.wait(10)
        assert self.p.returncode == 0, f"fechou com {self.p.returncode}"
        print("tudo certo")
