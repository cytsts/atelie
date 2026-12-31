# SPDX-License-Identifier: MIT
"""A imagem na janela tem de ser a mesma de quando não há janela. Uso: window.py <programa> <pasta>"""
import subprocess, sys
from pathlib import Path

from virtual_screen import Screen

program, folder = sys.argv[1:3]
without, with_window = folder + "/ola-sem-janela.png", folder + "/ola-na-janela.png"
Path(without).unlink(missing_ok=True)
subprocess.run([program, "--sem-janela", without], check=True, timeout=30)
a = Path(without).read_bytes()
assert len(a) > 5000, "a foto sem janela saiu vazia"
with Screen() as t:
    t.connect(), t.promise_borders()
    subprocess.run([program, "--ensaio", with_window], check=True, timeout=30, env=t.environment, stdout=subprocess.DEVNULL)
assert a == Path(with_window).read_bytes(), f"as fotos diferem: {without} e {with_window}"
print("a janela mostra o mesmo que a foto sem janela")
