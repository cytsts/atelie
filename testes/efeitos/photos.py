# SPDX-License-Identifier: MIT
"""O exemplo de efeitos sai igual em duas voltas e na janela, cada efeito aparece na foto do momento dele e some quando desligado, e cada um cabe no teto de tempo.
Uso: photos.py <efeitos> <atelie_compare> <pasta>"""
import re, subprocess, sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "motor"))
from virtual_screen import Screen

program, compare, folder = sys.argv[1], sys.argv[2], Path(sys.argv[3])
CEILING = 1.0                                              # milissegundos de cada efeito, somando o passo, o desenho e a placa: é o teto escrito em docs/movimentos-e-efeitos.md
EFFECTS = "deslizar rodar crescer colorir opacidade virar escurecer tom tremer chuva poeira golpe".split()
CALM = "deslizar rodar crescer virar tremer chuva poeira".split()  # os que param no movimento reduzido


def run(*options, environment=None):
    done = subprocess.run([program, *map(str, options)], timeout=200, env=environment, capture_output=True, text=True)
    assert done.returncode == 0, f"{options}: {done.stdout[-600:]}{done.stderr[-600:]}"
    return done.stdout


def changed(a, b):
    done = subprocess.run([compare, a, b], capture_output=True, text=True)
    assert done.returncode in (0, 1), done.stderr
    found = re.search(r"([\d.]+)%", done.stdout)
    return float(found[1]) if found else 0


def proofs(name, *options):
    """Uma foto por efeito, no meio dele."""
    place = folder / f"efeitos-{name}"
    place.mkdir(exist_ok=True)
    for old in place.glob("*.png"):
        old.unlink()
    run("--sem-janela", "--provas", place, "--tela", "960x540", *options)
    photos = {path.stem.removeprefix("efeitos-"): path for path in place.glob("*.png")}
    assert sorted(photos) == sorted(EFFECTS), f"era para haver uma foto de cada efeito: {sorted(photos)}"
    return photos


on, again, off, calm = proofs("ligados"), proofs("de-novo"), proofs("desligados", "--desligados"), proofs("reduzido", "--reduzido")
stopped = proofs("sem-os-que-andam", *(word for name in CALM for word in ("--sem", name)))
for name in EFFECTS:
    assert on[name].read_bytes() == again[name].read_bytes(), f"{name}: duas voltas deram fotos diferentes"
    assert changed(on[name], off[name]) > .05, f"{name}: ligado ou desligado, a foto é a mesma"
    assert calm[name].read_bytes() == stopped[name].read_bytes(), f"{name}: o movimento reduzido não é o mesmo que desligar os que andam"
    if name not in CALM and name != "golpe":               # sem a ida do herói, o golpe sai antes, e já acabou na hora da foto
        assert changed(calm[name], off[name]) > .05, f"{name}: era para continuar no movimento reduzido"

with Screen() as t:
    still, window = folder / "efeitos-parado.png", folder / "efeitos-na-janela.png"
    for photo in (still, window):
        photo.unlink(missing_ok=True)
    run("--sem-janela", still, "--tela", "960x540")
    run("--ensaio", window, "--tela", "960x540", environment=t.environment)
    assert still.is_file() and window.is_file() and changed(still, window) == 0, "a janela não mostra a mesma cena da foto"

# Vale a melhor de três medidas: outra coisa pode estar usando a máquina.
for attempt in range(3):
    told = run("--sem-janela", "--medir", "--tela", "1920x1080")
    costs = {line.split(" | ")[0]: sum(map(float, re.findall(r"([\d.]+) ms", line))) for line in told.splitlines() if " | " in line}
    assert len(costs) == len(EFFECTS), told
    if max(costs.values()) < CEILING:
        break
print(told)
assert max(costs.values()) < CEILING, f"passa do teto de {CEILING} ms: {max(costs, key=costs.get)}"
print(f"doze efeitos: cada um aparece, se desliga e custa menos de {CEILING} ms")
