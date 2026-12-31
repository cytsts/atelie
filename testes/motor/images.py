# SPDX-License-Identifier: MIT
"""Comprime imagens pequenas e confere o arquivo que sai, ou a recusa. Uso: images.py <atelie_images>"""
import struct, subprocess, sys, tempfile
from pathlib import Path

with tempfile.TemporaryDirectory() as folder:
    folder = Path(folder)
    for side in (4, 8):
        (folder / f"{side}.ppm").write_bytes(b"P6 %d %d 255 " % (side, side) + bytes(range(side * side * 3)))

    def make(line):
        (folder / "lista").write_text(line + "\n")
        done = subprocess.run([sys.argv[1], folder / "lista", folder / "out"], capture_output=True, text=True)
        return done.returncode, done.stderr

    def path(side):
        return str(folder / f"{side}.ppm")

    for role, block in (("cor", 16), ("orm", 16), ("normal", 16), ("normal_dx", 16), ("opacidade", 8)):
        assert make(f"{role}|8|{role}|{path(8)}|{path(8)}") == (0, ""), role
        data = (folder / f"out/{role}.img").read_bytes()
        magic, _, width, height, mips, layers, size = struct.unpack("<4s6I", data[:28])
        blocks = sum(((max(width >> n, 1) + 3) // 4) * ((max(height >> n, 1) + 3) // 4) for n in range(mips))
        assert (magic, width, height, layers) == (b"IMG1", 8, 8, 2) and size == len(data) - 28 == blocks * block * layers, role
    for wide, tall in ((8, 1), (1, 8), (16, 2)):            # imagem fina: encurta sem sumir
        (folder / "fina.ppm").write_bytes(b"P6 %d %d 255 " % (wide, tall) + bytes(range(wide * tall * 3)))
        assert make(f"cor|4|fina{wide}|{folder}/fina.ppm") == (0, ""), (wide, tall)
        width, height = struct.unpack("<2I", (folder / f"out/fina{wide}.img").read_bytes()[8:16])
        assert (width, height) == {8: (4, 1), 1: (1, 4), 16: (4, 1)}[wide], (width, height)
    for line, why in ((f"cor|8|torta|{path(4)}|{path(8)}", "tamanhos diferentes"), (f"cor|8|nada|{folder}/nada.ppm", "não abriu"),
                      ("cor|8|vazia", "não dá para gravar"), (f"cor|grande|a|{path(8)}", "a linha é"), ("", "a linha é")):
        code, said = make(line)
        assert code == 1 and why in said, (line, code, said)
    assert not (folder / "out/torta.img").exists()
print("cinco papéis e três imagens finas conferidos, e cinco listas erradas recusadas")
