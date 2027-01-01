# SPDX-License-Identifier: MIT
"""A cena 2D sai igual em duas voltas e na janela, e as dez mil imagens em camadas cabem no teto de tempo, em poucos desenhos.
Uso: photos.py <imagens> <atelie_compare> <pasta>"""
import re, subprocess, sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "motor"))
from virtual_screen import Screen

program, compare, folder = sys.argv[1], sys.argv[2], Path(sys.argv[3])
CEILING = 4.0                                              # milissegundos por quadro, no processador e na placa: é o teto escrito em docs/imagens-2d.md


def shoot(name, *options, how="--sem-janela", screen="960x540", environment=None):
    photo = folder / f"imagens-{name}.png"
    photo.unlink(missing_ok=True)
    done = subprocess.run([program, how, *options, photo, "--tela", screen], timeout=100, env=environment, capture_output=True, text=True)
    assert done.returncode == 0 and photo.is_file(), f"{name}: {done.stdout[-600:]}{done.stderr[-600:]}"
    return done.stdout


def compared(*names):
    done = subprocess.run([compare, *(folder / f"imagens-{name}.png" for name in names)], capture_output=True, text=True)
    assert done.returncode in (0, 1), done.stderr
    return done.stdout


def changed(*names):
    found = re.search(r"([\d.]+)%", compared(*names))
    return float(found[1]) if found else 0


def counted(text):
    """Do que o programa conta: imagens à vista, camadas, desenhos e os milissegundos no processador e na placa."""
    return [float(n) for n in re.search(r"(\d+) imagens à vista em (\d+) camadas, (\d+) desenhos: ([\d.]+) ms no processador, ([\d.]+) ms na placa", text).groups()]


seen, layers, draws, *_ = counted(shoot("vila"))
shoot("vila-de-novo")
assert changed("vila", "vila-de-novo") == 0, "duas voltas deram fotos diferentes"
dark, light = map(int, re.search(r"do escuro (\d+) ao claro (\d+)", compared("vila")).groups())
assert light - dark > 60, f"a foto saiu quase lisa, do escuro {dark} ao claro {light}"
assert 50 < seen < 1000 and layers == 7 and draws <= 16, f"a cena era para ter dezenas de imagens em sete camadas e poucos desenhos: {seen:.0f}, {layers:.0f} e {draws:.0f}"

# Dez mil imagens em cinco camadas, na tela cheia de um computador comum. Vale a melhor de três medidas: outra coisa pode estar usando a máquina.
for attempt in range(3):
    seen, layers, draws, arranging, on_card = counted(shoot("dez-mil", "--dez-mil", screen="1920x1080"))
    assert seen >= 10000 and draws <= 30, f"eram para ser mais de dez mil imagens à vista, em poucos desenhos: {seen:.0f} em {draws:.0f}"
    if arranging + on_card < CEILING:
        break
assert arranging + on_card < CEILING, f"dez mil imagens levaram {arranging:.2f} ms no processador e {on_card:.2f} ms na placa: passa do teto de {CEILING} ms"
shoot("dez-mil-menor", "--dez-mil")
assert changed("vila", "dez-mil-menor") > 10, "as dez mil imagens não aparecem na foto"

with Screen() as t:
    shoot("na-janela", how="--ensaio", environment=t.environment)
    assert changed("vila", "na-janela") == 0, "a janela não mostra a mesma cena da foto"
print(f"a mesma foto em duas voltas e na janela; {seen:.0f} imagens em {draws:.0f} desenhos: {arranging:.2f} ms no processador e {on_card:.2f} ms na placa, e o teto é {CEILING} ms")
