# SPDX-License-Identifier: MIT
"""O comparador de fotos: a mesma dá zero, um ponto trocado aparece no lugar certo, e o que não dá para comparar é erro. Uso: compare.py <atelie_compare>"""
import subprocess, sys, tempfile
from pathlib import Path

with tempfile.TemporaryDirectory() as folder:
    folder = Path(folder)
    points = bytearray((x * 7 + y * 13 + c * 50) % 200 for y in range(20) for x in range(30) for c in range(3))

    def photo(name, data, wide=30, tall=20):
        (folder / name).write_bytes(b"P6 %d %d 255 " % (wide, tall) + bytes(data))
        return str(folder / name)

    def compare(*paths):
        done = subprocess.run([sys.argv[1], *paths], capture_output=True, text=True)
        return done.returncode, (done.stdout + done.stderr).strip()

    before = photo("antes.ppm", points)
    assert compare(before, before) == (0, "iguais")
    assert compare(before, photo("copia.ppm", points)) == (0, "iguais")
    for x, y, c, step in ((0, 0, 0, 1), (29, 19, 2, 1), (17, 4, 1, 40)):         # um ponto só, até com o menor passo que há e nas duas pontas da foto
        other = bytearray(points)
        other[(y * 30 + x) * 3 + c] += step
        code, said = compare(before, photo("depois.ppm", other), str(folder / "diferenca.png"))
        assert code == 1 and said.startswith("diferentes: 1 ponto(s), 0.1667%") and f"até {step} de 255, em {x},{y};" in said and f"entre {x},{y} e {x},{y}" in said, said
        assert (folder / "diferenca.png").read_bytes()[:4] == b"\x89PNG"
        code, said = compare(before, str(folder / "diferenca.png"))
        assert code == 1, "a imagem da diferença não é a própria foto"
    code, said = compare(before, photo("outra.ppm", points, 20, 30))
    assert code == 2 and "tamanhos diferentes" in said, said
    code, said = compare(before, str(folder / "nada.png"))
    assert code == 2 and "não abriu" in said, said
    assert compare(photo("lisa.ppm", [k % 4 for k in range(1800)]))[1].endswith("do escuro 0 ao claro 3") or "ao claro 2" in compare(str(folder / "lisa.ppm"))[1]
    assert compare()[0] == 2
print("mesma foto, um ponto trocado em três lugares e quatro erros conferidos")
