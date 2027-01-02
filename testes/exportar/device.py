# SPDX-License-Identifier: MIT
"""Sair, bloquear a tela, girar, dobrar e ser fechado pelo sistema, num aparelho de verdade ou no emulador, com o dominó no meio de uma partida.
Uso: device.py PARTE [VEZES]. Diga o aparelho em ATELIE_APARELHO, com o nome que `adb devices` mostra. Sem ele, o teste se declara pulado: nunca mexe num celular por acaso.
O aplicativo da prova tem identificador próprio, e sai no fim. Os ajustes de tela voltam ao que eram."""
import os
import re
import struct
import subprocess
import sys
import tempfile
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "ferramentas"))
import apk
from comum import Problem

APP = "atelie.prova_do_aparelho"
SCREEN = f"{APP}/com.forge.unittest.ForgeBaseActivity"
HOME, ENTER, SLEEP, WAKE = 3, 66, 223, 224


class Device:
    def __init__(self, sdk, serial):
        self.command = [str(Path(sdk) / "platform-tools/adb"), "-s", serial]

    def run(self, *args, check=True):
        done = subprocess.run([*self.command, *args], capture_output=True, timeout=120)
        if check and done.returncode:
            raise Problem(f"adb {' '.join(args)}: {(done.stderr or done.stdout).decode(errors='replace').strip()}")
        return done.stdout

    def shell(self, line, check=True):
        return self.run("shell", line, check=check).decode(errors="replace").strip()

    def key(self, code):
        """Uma tecla apertada por alguns quadros: o jogo lê as teclas uma vez por quadro. O --duration pede um Android recente no aparelho."""
        self.shell(f"input keyboard keyevent --duration 90 {code}")

    def pid(self):
        return self.shell(f"pidof {APP}", check=False)

    def front(self):
        return APP in self.shell("dumpsys window | grep mCurrentFocus", check=False)

    def open(self):
        self.shell(f"am start -W -n {SCREEN}")

    def photo(self):
        """Largura, altura e uma amostra dos pontos da tela."""
        raw = self.run("exec-out", "screencap")
        wide, high = struct.unpack("<II", raw[:8])
        return wide, high, raw[-wide * high * 4:][::148]

    def table(self):
        """A partida que está guardada. Nada, se ainda não há."""
        text = self.shell(f"run-as {APP} sh -c 'cat files/.local/share/atelie/*/automatico.partida.toml'", check=False)
        return next((line for line in text.splitlines() if line.startswith("jogo.tabela")), "")

    def sounding(self):
        """Se o aplicativo tem um som aberto e tocando."""
        pid = self.pid()
        return any("state:started" in line and f"/{pid} " in line for line in self.shell("dumpsys audio | grep piid").splitlines())


def wait(what, test, seconds=20):
    end = time.monotonic() + seconds
    while not (got := test()):
        if time.monotonic() > end:
            raise Problem(f"esperei {seconds} s e não aconteceu: {what}")
        time.sleep(0.2)
    return got


def alike(a, b):
    """A mesma tela: até um ponto em cem pode mudar, como o relógio do sistema."""
    return a[:2] == b[:2] and sum(x != y for x, y in zip(a[2], b[2])) <= len(a[2]) / 100


def still(device, seconds=30):
    """A tela, quando ela para de mudar."""
    last = [device.photo()]

    def same():
        time.sleep(0.7)
        last.append(device.photo())
        return alike(last[-2], last[-1])
    wait("a tela parar de mudar", same, seconds)
    return last[-1]


def begin(device):
    """Do menu a uma partida, na vez da pessoa."""
    device.open()
    wait("o jogo ficar na frente", device.front)
    still(device)
    device.key(ENTER)                                       # Jogar: o primeiro botão de quem ainda não tem partida
    still(device)
    device.key(ENTER)                                       # Jogar, de novo: a tela já abre nele
    wait("a partida começar", device.table)


def leave(device):
    wait("o som tocar", device.sounding)
    device.key(HOME)
    wait("o jogo sair da frente", lambda: not device.front())
    wait("o som parar", lambda: not device.sounding())
    device.open()


def lock(device):
    wait("o som tocar", device.sounding)
    device.key(SLEEP)
    wait("o som parar", lambda: not device.sounding())
    device.key(WAKE)
    device.shell("wm dismiss-keyguard")


def turn(device):
    wide = device.photo()[0]
    device.shell("cmd window user-rotation lock 1")
    wait("a tela girar", lambda: device.photo()[0] != wide)
    device.shell("cmd window user-rotation lock 0")
    wait("a tela girar de volta", lambda: device.photo()[0] == wide)


def fold(device):
    wide, high, _ = device.photo()
    device.shell(f"wm size {high * 3 // 4}x{high}")          # aberto, quase quadrado
    wait("a tela abrir", lambda: device.photo()[0] != wide)
    device.shell("wm size reset")
    wait("a tela fechar", lambda: device.photo()[0] == wide)


def closed(device):
    """O sistema fecha quem está atrás quando falta memória."""
    device.key(HOME)
    wait("o jogo sair da frente", lambda: not device.front())
    wait("o sistema fechar o jogo", lambda: (device.shell(f"am kill {APP}"), not device.pid())[1])
    device.open()
    wait("o jogo ficar na frente", device.front)
    still(device)
    device.key(ENTER)                                       # Continuar


PARTS = {"sair": leave, "bloquear": lock, "girar": turn, "dobrar": fold, "fechado": closed}


def prove(device, part, times):
    begin(device)
    before, table, pid = still(device), device.table(), device.pid()
    if not table:
        raise Problem("a partida não foi guardada")
    for time_ in range(1, times + 1):
        PARTS[part](device)
        where = f"{part}, vez {time_}"
        wait(f"{where}: o jogo voltar à frente", device.front)
        wait(f"{where}: a tela voltar igual", lambda: alike(before, device.photo()))
        if device.table() != table:
            raise Problem(f"{where}: a partida guardada mudou")
        if part != "fechado" and device.pid() != pid:
            raise Problem(f"{where}: o jogo fechou e abriu de novo")
    wait("o som voltar", device.sounding)
    print(f"{part}: {times} vezes, com a mesma partida{'' if part == 'fechado' else ' e o mesmo processo'}")


def main(part, times=20):
    serial, sdk = os.environ.get("ATELIE_APARELHO"), os.environ.get("ANDROID_HOME")
    if not serial or not sdk:
        print("pulado: diga o aparelho em ATELIE_APARELHO e o kit em ANDROID_HOME")
        return 77
    device = Device(sdk, serial)
    abi = device.shell("getprop ro.product.cpu.abi")
    size, free, side = device.shell("wm size"), device.shell("settings get system accelerometer_rotation"), device.shell("settings get system user_rotation")
    override = re.search(r"Override size: (\S+)", size)
    with tempfile.TemporaryDirectory() as place:
        made = apk.export(ROOT / "demos/domino", apk.Kit(sdk), (abi,), name="Prova do aparelho", ident=APP, out=Path(place))
        try:
            device.run("install", "-r", str(made or next(Path(place).glob("*.apk"))))
            device.shell(f"pm clear {APP}")
            device.key(WAKE)
            device.shell("wm dismiss-keyguard")
            device.shell("cmd window user-rotation lock 0")
            prove(device, part, int(times))
        finally:
            device.shell(f"wm size {override[1] if override else 'reset'}", check=False)
            device.shell(f"settings put system user_rotation {side}; settings put system accelerometer_rotation {free}", check=False)
            device.run("uninstall", APP, check=False)
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main(*sys.argv[1:]))
    except Problem as problem:
        sys.exit(f"falhou: {problem}")
