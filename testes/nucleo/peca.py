# SPDX-License-Identifier: MIT
"""O programa `peca` confere um .glb feito aqui: o módulo de parede do guia passa, cada cópia estragada é recusada, e as respostas são as que o guia mostra."""
import json
import re
import struct
import subprocess
import sys
import tempfile
from pathlib import Path

TOOL, GUIDE = Path(sys.argv[1]).resolve(), Path(__file__).resolve().parent.parent.parent / "docs" / "conferencia-de-peca.md"
errors = checks = 0


def check(good, what):
    global errors, checks
    checks += 1
    if not good:
        errors += 1
        print(f"ERRO: {what}")


def box(start=(0, 0, 0), end=(2, .5, 3)):
    """A mesma caixa de testes/nucleo/workpiece.cpp: cada lado com os seus quatro pontos, a normal para fora e o UV de 0 a 1. Em metros, com z para cima."""
    points, normals, uvs, faces = [], [], [], []
    for axis in range(3):
        for side in range(2):
            u, v = (axis + (1 if side else 2)) % 3, (axis + (2 if side else 1)) % 3
            first, normal = len(points), [0, 0, 0]
            normal[axis] = 1 if side else -1
            for j in range(2):
                for i in range(2):
                    point = [0, 0, 0]
                    point[axis], point[u], point[v] = (end if side else start)[axis], (end if i else start)[u], (end if j else start)[v]
                    points.append(tuple(point)), normals.append(tuple(normal)), uvs.append((i, j))
            faces += [first, first + 1, first + 3, first, first + 3, first + 2]
    return points, normals, uvs, faces


def without(piece, triangle):
    """A peça sem um triângulo, e sem o ponto que ficou sem uso."""
    points, normals, uvs, faces = piece
    faces = faces[:triangle * 3] + faces[triangle * 3 + 3:]
    kept = [i for i in range(len(points)) if i in faces]
    return [points[i] for i in kept], [normals[i] for i in kept], [uvs[i] for i in kept], [kept.index(i) for i in faces]


def glb(piece, **node):
    """Um glTF de um trecho só. No arquivo, y é para cima: o z daqui vira o y de lá."""
    points, normals, uvs, faces = piece
    data, views, accessors = bytearray(), [], []

    def put(form, kind, component, rows):
        raw = b"".join(struct.pack("<" + form, *(row if isinstance(row, tuple) else (row,))) for row in rows)
        views.append({"buffer": 0, "byteOffset": len(data), "byteLength": len(raw)})
        data.extend(raw + bytes(-len(raw) % 4))
        accessors.append({"bufferView": len(views) - 1, "componentType": component, "count": len(rows), "type": kind})
        return len(accessors) - 1

    attributes = {"POSITION": put("3f", "VEC3", 5126, [(x, z, -y) for x, y, z in points])}
    if normals:
        attributes["NORMAL"] = put("3f", "VEC3", 5126, [(x, z, -y) for x, y, z in normals])
    if uvs:
        attributes["TEXCOORD_0"] = put("2f", "VEC2", 5126, uvs)
    text = json.dumps({"asset": {"version": "2.0"}, "scene": 0, "scenes": [{"nodes": [0]}], "nodes": [{"mesh": 0} | node], "bufferViews": views, "accessors": accessors,
                       "meshes": [{"primitives": [{"attributes": attributes, "indices": put("H", "SCALAR", 5123, faces)}]}], "buffers": [{"byteLength": len(data)}]}).encode()
    text += b" " * (-len(text) % 4)
    return struct.pack("<4sII", b"glTF", 2, 28 + len(text) + len(data)) + struct.pack("<I4s", len(text), b"JSON") + text + struct.pack("<I4s", len(data), b"BIN\0") + bytes(data)


def main():
    blocks = re.findall(r"```(\w*)\n(.*?)```", GUIDE.read_text(encoding="utf-8"), re.S)
    contract = next(body for kind, body in blocks if kind == "toml")
    accepted, refused = next(body for _, body in blocks if ": certa, " in body), next(body for _, body in blocks if ": recusada, " in body)
    equal, other = next(body for _, body in blocks if ": igual a " in body), next(body for _, body in blocks if ": mesma seed: " in body)
    good = box()
    with tempfile.TemporaryDirectory(prefix="atelie-peca-") as name:
        folder = Path(name)

        def run(*args, **files):
            for file, content in files.items():
                (folder / file.replace("_", ".")).write_bytes(content)
            done = subprocess.run([TOOL, *args], cwd=folder, capture_output=True, text=True)
            return done.returncode, done.stdout

        (folder / "parede.ferramenta.toml").write_text(contract, encoding="utf-8")
        both = ("parede.glb", "parede.ferramenta.toml")
        code, said = run(*both, parede_glb=glb(good))
        check(code == 0 and said == accepted, f"a peça boa do guia dá a resposta do guia: {said}")
        code, said = run(*both, parede_glb=glb(without(good, 11)))
        check(code == 1 and said == refused, f"a estragada do guia também: {said}")
        code, said = run("parede.glb")
        check(code == 0 and "certa, com 11 triângulos e 23 pontos; conferida como aberta, sem grade, UV livre" in said, f"sem contrato, a peça é aberta e a borda passa: {said}")

        points, normals, uvs, faces = good
        code, said = run(*both, parede_glb=glb((points, None, uvs, faces)))
        check(code == 1 and "parede.glb: normal: a peça não tem normais: falta nos 24 pontos dela\n" in said and "recusada, com 1 defeito" in said, f"sem normal no arquivo, nenhuma é inventada: {said}")
        code, said = run(*both, parede_glb=glb((points, normals, None, faces)))
        check(code == 1 and "parede.glb: uv: a peça não tem UV: falta nos 24 pontos dela\n" in said and "recusada, com 1 defeito" in said, f"nem o UV: {said}")
        short = [(0, -.5, 0) if i == 9 else normal for i, normal in enumerate(normals)]
        code, said = run(*both, parede_glb=glb((points, short, uvs, faces)))
        check(code == 1 and "1 ponto com normal de tamanho diferente de 1, além da folga de 0.02; o primeiro é o ponto 9, com tamanho 0.5, em (2, 0, 0) m" in said and "recusada, com 1 defeito" in said, f"a normal vem com o tamanho do arquivo: {said}")
        turned = [faces[i + k] for i in range(0, len(faces), 3) for k in (0, 2, 1)]
        code, said = run(*both, parede_glb=glb((points, [(-x, -y, -z) for x, y, z in normals], uvs, turned)))
        check(code == 1 and "face virada: a peça inteira está do avesso: o volume dela dá -3 m³" in said and "recusada, com 1 defeito" in said, f"a peça do avesso: {said}")

        # A peça girada, esticada e espelhada pelo arquivo continua boa: o sentido das faces e as normais acompanham.
        for node, size in (({"rotation": [0, 1, 0, 0]}, "12 triângulos"), ({"scale": [2, 2, 2]}, "12 triângulos"), ({"scale": [-1, 1, 1]}, "12 triângulos"), ({"scale": [1, 1, -1], "translation": [4, 0, 0]}, "12 triângulos")):
            code, said = run(*both, parede_glb=glb(good, **node))
            check(code == 0 and size in said, f"com {node}, a peça passa: {said}")
        code, said = run(*both, parede_glb=glb(good, translation=[.1, 0, 0]))
        check(code == 1 and "grade: 2 lados da caixa da peça fora da grade" in said and "x = 0.1 no ponto 0" in said, f"deslocada pelo arquivo, sai da grade: {said}")

        moved = [(x, y + 1e-6 if i == 5 else y, z) for i, (x, y, z) in enumerate(points)]
        code, said = run("--igual", "parede.glb", "outra.glb", "parede.ferramenta.toml", parede_glb=glb(good), outra_glb=glb(good))
        check(code == 0 and said == equal, f"duas rodadas iguais, como no guia: {said}")
        code, said = run("--igual", "parede.glb", "outra.glb", "parede.ferramenta.toml", outra_glb=glb((moved, normals, uvs, faces)))
        check(code == 1 and said == other, f"e duas diferentes: {said}")
        (folder / "folga.ferramenta.toml").write_text(contract + "folga_entre_rodadas = 0.00001\n", encoding="utf-8")
        code, said = run("--igual", "parede.glb", "outra.glb", "folga.ferramenta.toml")
        check(code == 0 and said == "parede.glb: igual a outra.glb, dentro da folga\n", f"com a folga do contrato, passam: {said}")

        check(run()[0] == 2 and run("--ajuda")[0] == 2 and run("parede.glb", "outra.glb")[0] == 2 and run("--igual", "parede.glb")[0] == 2, "chamado errado, ensina o uso")
        code, said = run("nao-ha.glb")
        check(code == 1 and said.startswith("nao-ha.glb: não consegui ler"), f"arquivo que não há: {said}")
        code, said = run("lixo.glb", lixo_glb=b"lixo")
        check(code == 1 and said.startswith("lixo.glb: "), f"arquivo que não é modelo: {said}")
        (folder / "ruim.ferramenta.toml").write_text(contract.replace("fechada = true", "fechada = 1"), encoding="utf-8")
        code, said = run("parede.glb", "ruim.ferramenta.toml")
        check(code == 1 and said.startswith("ruim.ferramenta.toml: linha ") and "peca, fechada: é true ou false" in said, f"contrato com defeito não confere nada: {said}")
    print(f"{checks} conferências, {errors} erros")
    return 1 if errors or checks < 15 else 0


sys.exit(main())
