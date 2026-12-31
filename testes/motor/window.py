# SPDX-License-Identifier: MIT
"""A imagem na janela tem de ser a mesma de quando não há janela. Uso: window.py <programa> <pasta>"""
import subprocess, sys

from virtual_screen import Screen

program, folder = sys.argv[1:3]
without, with_window = folder + "/ola-sem-janela.png", folder + "/ola-na-janela.png"
subprocess.run([program, "--sem-janela", without], check=True, timeout=30)
with Screen() as t:
    t.connect(), t.promise_borders()
    subprocess.run([program, "--ensaio", with_window], check=True, timeout=30, env=t.environment, stdout=subprocess.DEVNULL)
a, b = open(without, "rb").read(), open(with_window, "rb").read()
assert len(a) > 5000, "a foto sem janela saiu vazia"
assert a == b, f"as fotos diferem: {without} e {with_window}"
print("a janela mostra o mesmo que a foto sem janela")
