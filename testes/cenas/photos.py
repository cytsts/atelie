# SPDX-License-Identifier: MIT
"""As duas cenas saem iguais em duas voltas, com e sem janela, e não saem vazias nem trocadas. Uso: photos.py <cenas> <atelie_compare> <pasta>"""
import re, subprocess, sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "motor"))
from virtual_screen import Screen

program, compare, folder = sys.argv[1], sys.argv[2], Path(sys.argv[3])


def shoot(name, *options, environment=None):
    photo = folder / f"{name}.png"
    photo.unlink(missing_ok=True)
    subprocess.run([program, *options[:1], photo, *options[1:], "--tela", "960x540"], check=True, timeout=40, env=environment, stdout=subprocess.DEVNULL)
    return photo.read_bytes()


def compared(*names):
    done = subprocess.run([compare, *(folder / f"{name}.png" for name in names)], capture_output=True, text=True)
    assert done.returncode in (0, 1), done.stderr
    return done.stdout


def changed(*names):
    found = re.search(r"([\d.]+)%", compared(*names))
    return float(found[1]) if found else 0


for scene in ("fora", "dentro"):
    assert shoot(f"cenas-{scene}", "--sem-janela", scene) == shoot(f"cenas-{scene}-de-novo", "--sem-janela", scene), f"{scene}: duas voltas deram fotos diferentes"
    dark, light = map(int, re.search(r"do escuro (\d+) ao claro (\d+)", compared(f"cenas-{scene}")).groups())
    assert light - dark > 60, f"{scene}: a foto saiu quase lisa, do escuro {dark} ao claro {light}"
shoot("cenas-noite", "--sem-janela", "fora", "22")
assert changed("cenas-fora", "cenas-dentro") > 90, "o vale e a sala deram a mesma foto"
assert changed("cenas-fora", "cenas-noite") > 90, "a hora não muda a foto"
low = shoot("cenas-celular", "--sem-janela", "fora", "--nivel", "celular")
assert low == shoot("cenas-celular-de-novo", "--sem-janela", "fora", "--nivel", "celular"), "no nível do celular, duas voltas deram fotos diferentes"
assert changed("cenas-fora", "cenas-celular") > 50, "o nível não muda a foto"
with Screen() as t:
    shoot("cenas-na-janela", "--ensaio", "dentro", environment=t.environment)
    assert changed("cenas-dentro", "cenas-na-janela") == 0, "a janela não mostra a mesma sala da foto"
print("fora e dentro: a mesma foto em duas voltas, uma diferente da outra, e a sala na janela é a mesma")
