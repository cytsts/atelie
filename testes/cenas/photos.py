# SPDX-License-Identifier: MIT
"""As duas cenas saem iguais em duas voltas, com e sem janela, e não saem vazias. Uso: photos.py <cenas> <pasta>"""
import subprocess, sys, zlib
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "motor"))
from virtual_screen import Screen

program, folder = sys.argv[1], Path(sys.argv[2])


def shoot(name, *options, environment=None):
    photo = folder / f"{name}.png"
    photo.unlink(missing_ok=True)
    subprocess.run([program, *options[:1], photo, *options[1:], "--tela", "960x540"], check=True, timeout=40, env=environment, stdout=subprocess.DEVNULL)
    return photo.read_bytes()


def variety(png):
    """Quantos valores diferentes há nas linhas da foto: uma tela de uma cor só tem poucos."""
    at, packed = 8, b""
    while at < len(png):
        size = int.from_bytes(png[at:at + 4], "big")
        if png[at + 4:at + 8] == b"IDAT":
            packed += png[at + 8:at + 8 + size]
        at += size + 12
    return len(packed) / len(zlib.decompress(packed))


photos = {}
for scene in ("fora", "dentro"):
    photos[scene] = shoot(f"cenas-{scene}", "--sem-janela", scene)
    assert photos[scene] == shoot(f"cenas-{scene}-de-novo", "--sem-janela", scene), f"{scene}: duas voltas deram fotos diferentes"
    assert variety(photos[scene]) > .2, f"{scene}: a foto saiu quase lisa"
assert shoot("cenas-noite", "--sem-janela", "fora", "22") != photos["fora"], "a hora não muda a foto"
with Screen() as t:
    assert shoot("cenas-na-janela", "--ensaio", "dentro", environment=t.environment) == photos["dentro"], "a janela não mostra a mesma sala da foto"
print("fora e dentro: a mesma foto em duas voltas, e a mesma na janela")
