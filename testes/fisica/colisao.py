# SPDX-License-Identifier: MIT
"""O programa que mostra a colisão de uma cena: os números, a foto e o que ele recusa. Uso: colisao.py <colisao>"""
import subprocess, sys, tempfile
from pathlib import Path

HEAD = '[cena]\nformato = 1\ntipo = "3d"\nnome = "Prova"\n'
WALL = '\n[parede]\ncolisao.medida = [4, 0.2, 2]\nlugar.em = [0, 0, 1]\n\n[piso]\ncolisao.medida = [10, 10, 0.5]\nlugar.em = [0, 0, -0.25]\n'


def show(*arguments):
    done = subprocess.run([sys.argv[1], *map(str, arguments)], capture_output=True, text=True, timeout=30)
    return done.returncode, done.stdout + done.stderr


with tempfile.TemporaryDirectory() as place:
    scene, photo = Path(place, "sala.cena.toml"), Path(place, "foto.png")
    scene.write_text(HEAD + WALL, encoding="utf-8")
    code, said = show(scene, photo)
    assert code == 0 and "2 corpos de 2 formas" in said and "     2 x (só colisao.medida)" in said and "10.0 x 10.0 x 2.5 m" in said, said
    first = photo.read_bytes()
    assert first[:4] == b"\x89PNG" and len(first) > 5000, "a foto saiu vazia"
    assert show(scene, photo)[0] == 0 and photo.read_bytes() == first, "a mesma cena deu outra foto"
    assert show(scene, photo, "--de", "0,-8,1", "--para", "0,0,1")[0] == 0 and photo.read_bytes() != first, "de outro lugar, a foto é outra"

    scene.write_text(HEAD + WALL + '\n[mesa]\nmalha.arquivo = "sumiu.glb"\n', encoding="utf-8")
    code, said = show(scene)
    assert code == 1 and "mesa, malha.arquivo" in said and "2 corpos" in said, said
    scene.write_text(HEAD, encoding="utf-8")
    assert show(scene) == (1, f"{scene}: nada aqui para quem anda\n")
    for wrong in ([], [scene, photo, "--de"], [scene, photo, "--de", "1,2"], [scene, "a.png", "b.png"], [scene, "--torto"]):
        code, said = show(*wrong)
        assert code == 2 and said.startswith("uso:"), (wrong, code, said)
print("a colisão de uma cena se mostra, e o que falta é dito")
