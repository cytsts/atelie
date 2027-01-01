# SPDX-License-Identifier: MIT
"""O exemplo do mapa de azulejos sai igual em duas voltas e na janela, e uma tela de um mapa de mil por mil cabe no teto de tempo, em poucos desenhos.
Uso: photos.py <azulejos> <atelie_compare> <pasta>"""
import re, subprocess, sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "motor"))
from virtual_screen import Screen

program, compare, folder = sys.argv[1], sys.argv[2], Path(sys.argv[3])
CEILING = 4.0                                              # milissegundos por quadro, no processador e na placa: é o teto escrito em docs/mapa-de-azulejos.md


def shoot(name, *options, how="--sem-janela", screen="960x540", environment=None):
    photo = folder / f"azulejos-{name}.png"
    photo.unlink(missing_ok=True)
    done = subprocess.run([program, how, *options, photo, "--tela", screen], timeout=100, env=environment, capture_output=True, text=True)
    assert done.returncode == 0 and photo.is_file(), f"{name}: {done.stdout[-600:]}{done.stderr[-600:]}"
    return done.stdout


def compared(*names):
    done = subprocess.run([compare, *(folder / f"azulejos-{name}.png" for name in names)], capture_output=True, text=True)
    assert done.returncode in (0, 1), done.stderr
    return done.stdout


def changed(*names):
    found = re.search(r"([\d.]+)%", compared(*names))
    return float(found[1]) if found else 0


def counted(text):
    """Do que o programa conta, em cada linha: azulejos à vista e no mapa, camadas, desenhos, zoom e os milissegundos a escolher, no processador e na placa."""
    found = re.findall(r"(\d+) azulejos à vista de (\d+) no mapa, em (\d+) camadas, (\d+) desenhos, com zoom (\d+): ([\d.]+) ms a escolher, ([\d.]+) ms no processador ao todo, ([\d.]+) ms na placa", text)
    return [[float(n) for n in line] for line in found]


[(seen, held, layers, draws, *_)] = counted(shoot("ilha"))
shoot("ilha-de-novo")
assert changed("ilha", "ilha-de-novo") == 0, "duas voltas deram fotos diferentes"
dark, light = map(int, re.search(r"do escuro (\d+) ao claro (\d+)", compared("ilha")).groups())
assert light - dark > 60, f"a foto saiu quase lisa, do escuro {dark} ao claro {light}"
assert 500 < seen < held < 5000 and layers == 4 and draws <= 4, f"a ilha era para ter centenas de azulejos à vista, em quatro camadas e poucos desenhos: {seen:.0f} de {held:.0f}, {layers:.0f} e {draws:.0f}"

# Um mapa de mil por mil, na tela cheia de um computador comum, de perto e com zoom 1. Vale a melhor de três medidas: outra coisa pode estar usando a máquina.
for attempt in range(3):
    near, far = counted(shoot("mil", "--mil", screen="1920x1080"))
    seen, held, layers, draws, zoom, choosing, arranging, on_card = far
    assert held > 1500000 and zoom == 1 and 8000 < seen < 40000 and near[0] < seen / 4 and draws <= 4, f"de um mapa de mais de um milhão e meio de azulejos, só a tela vai para a placa, em poucos desenhos: {seen:.0f} de {held:.0f}, em {draws:.0f}"
    if arranging + on_card < CEILING:
        break
assert arranging + on_card < CEILING, f"uma tela do mapa grande levou {arranging:.2f} ms no processador e {on_card:.2f} ms na placa: passa do teto de {CEILING} ms"
assert choosing < arranging, "escolher os azulejos da tela é parte da conta do processador"
shoot("mil-menor", "--mil")
assert changed("ilha", "mil-menor") > 10, "o mapa grande não aparece na foto"

with Screen() as t:
    shoot("na-janela", how="--ensaio", environment=t.environment)
    assert changed("ilha", "na-janela") == 0, "a janela não mostra o mesmo mapa da foto"
print(f"a mesma foto em duas voltas e na janela; do mapa de {held:.0f} azulejos, {seen:.0f} à vista em {draws:.0f} desenhos: {choosing:.2f} ms a escolher, {arranging:.2f} ms no processador e {on_card:.2f} ms na placa, e o teto é {CEILING} ms")
