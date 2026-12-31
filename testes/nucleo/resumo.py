# SPDX-License-Identifier: MIT
"""O resumo responde sozinho: modelos e cenas feitos aqui, com contas que se sabem de antemão, contra o que a ferramenta escreve."""
import base64
import hashlib
import json
import math
import random
import struct
import subprocess
import sys
import tempfile
from pathlib import Path

TOOL = Path(sys.argv[1]).resolve()
wrong = checks = 0
CORNERS = [(x, y, z) for x in (0, 1) for y in (0, 1) for z in (0, 1)]
SIDES = [(0, 1, 3, 2), (4, 6, 7, 5), (0, 4, 5, 1), (2, 3, 7, 6), (0, 2, 6, 4), (1, 5, 7, 3)]


def check(good, what):
    global wrong, checks
    checks += 1
    if not good:
        wrong += 1
        print("ERRO:", what)


def cube(sides=SIDES):
    """Cada lado com os seus quatro vértices, como sai de todo programa: a malha só fecha se quem lê costurar."""
    points, faces = [], []
    for side in sides:
        first = len(points)
        points += [CORNERS[i] for i in side]
        faces += [first, first + 1, first + 2, first, first + 2, first + 3]
    return points, faces


class Model:
    """Um glTF montado aos poucos. No glTF, y é para cima."""
    def __init__(self):
        self.data = bytearray()
        self.json = {"asset": {"version": "2.0"}, "bufferViews": [], "accessors": [], "meshes": [], "nodes": [], "scenes": [{"nodes": []}], "scene": 0}

    def put(self, form, kind, component, rows):
        while len(self.data) % 4:
            self.data.append(0)
        raw = b"".join(struct.pack("<" + form, *(row if isinstance(row, (tuple, list)) else (row,))) for row in rows)
        self.json["bufferViews"].append({"buffer": 0, "byteOffset": len(self.data), "byteLength": len(raw)})
        self.data += raw
        self.json["accessors"].append({"bufferView": len(self.json["bufferViews"]) - 1, "componentType": component, "count": len(rows), "type": kind})
        return len(self.json["accessors"]) - 1

    def mesh(self, *parts, mode=4):
        self.json["meshes"].append({"primitives": [
            {"attributes": {"POSITION": self.put("3f", "VEC3", 5126, points)}, "mode": mode} | ({"indices": self.put("H", "SCALAR", 5123, faces)} if faces else {}) for points, faces in parts]})
        return len(self.json["meshes"]) - 1

    def node(self, root=True, **fields):
        self.json["nodes"].append(fields)
        if root:
            self.json["scenes"][0]["nodes"].append(len(self.json["nodes"]) - 1)
        return len(self.json["nodes"]) - 1

    def glb(self):
        self.json["buffers"] = [{"byteLength": len(self.data)}]
        text = json.dumps(self.json).encode()
        text += b" " * (-len(text) % 4)
        data = bytes(self.data) + bytes(-len(self.data) % 4)
        return struct.pack("<4sII", b"glTF", 2, 28 + len(text) + len(data)) + struct.pack("<I4s", len(text), b"JSON") + text + struct.pack("<I4s", len(data), b"BIN\0") + data


def run(folder, *args):
    done = subprocess.run([TOOL, *args], cwd=folder, capture_output=True, text=True)
    return done.returncode, done.stdout + done.stderr


def summary(folder, name, content):
    file = folder / name
    file.parent.mkdir(parents=True, exist_ok=True)
    file.write_bytes(content if isinstance(content, bytes) else content.encode())
    code, said = run(folder, name)
    result = folder / (name + ".resumo.json")
    if code:
        check(not result.exists(), f"{name}: recusado, e mesmo assim gravou")
        return said
    said = json.loads(result.read_text(encoding="utf-8"))
    check(said["hash"] == "sha256:" + hashlib.sha256(file.read_bytes()).hexdigest(), f"{name}: o hash é do arquivo")
    return said


def is_(said, **wanted):
    for name, value in wanted.items():
        got = said[name] if isinstance(said, dict) else said
        near = [math.isclose(a, b, abs_tol=2e-4) for a, b in zip(got, value)] if isinstance(value, list) and value and isinstance(value[0], (int, float)) else [math.isclose(got, value, abs_tol=2e-4) if isinstance(value, float) else got == value]
        check(all(near), f"{name}: {got}, e não {value}")


def models(folder):
    m = Model()
    m.node(mesh=m.mesh(cube()), scale=[2, 3, .5], translation=[1, 0, 4])
    is_(summary(folder, "caixa.glb", m.glb()), largura_m=2., profundidade_m=.5, altura_m=3., de_m=[1, -4.5, 0], ate_m=[3, -4, 3], triangulos=12, vertices=24, malhas=1, contornos_abertos=0, materiais=0,
        frase="Modelo de 2 × 0,5 × 3 m, com 12 triângulos, 0 materiais e a malha fechada.", licenca=None)
    m.json["asset"]["copyright"] = "A\ud800\u3164\u061cna"     # meia letra, que não existe, e duas que não se veem
    is_(summary(folder, "MAIUSCULA.GLB", m.glb()), triangulos=12, autor="A???na")

    m = Model()                                             # dois lados que não se encostam: dois furos. Um filho girado, dentro de um pai menor
    one = m.mesh(cube(SIDES[2:]))
    child = m.node(False, mesh=one, rotation=[0, 0, math.sin(math.pi / 4), math.cos(math.pi / 4)], translation=[10, 0, 0])
    m.node(children=[child], scale=[.5, .5, .5])
    m.node(mesh=one)
    is_(summary(folder, "tubo.glb", m.glb()), contornos_abertos=4, triangulos=16, malhas=2, de_m=[0, -1, 0], ate_m=[5, 0, 1], largura_m=5.)

    m = Model()                                             # a mesma caixa em dois materiais: separadas têm borda, juntas não
    m.json["materials"] = [{"name": "Aço \u202e\u200bfosco\n\"x\""}, {"name": "ç" * 200}]
    m.node(mesh=m.mesh(cube(SIDES[:3]), cube(SIDES[3:])))
    said = summary(folder, "duas.glb", m.glb())
    is_(said, contornos_abertos=0, triangulos=12, materiais=2, nomes_dos_materiais=["Aço fosco \"x\"", "ç" * 80 + "…"])

    m = Model()                                             # três folhas na mesma beirada
    m.node(mesh=m.mesh(([(0, 0, 0), (0, 1, 0), (1, 0, 0), (-1, 0, 0), (0, 0, 1)], [0, 1, 2, 0, 1, 3, 0, 1, 4])))
    is_(summary(folder, "folhas.glb", m.glb()), beiradas_com_faces_demais=1, contornos_abertos=1)

    m = Model()                                             # um quadrado em tira, e outro em leque: um contorno cada
    m.node(mesh=m.mesh(([(0, 0, 0), (1, 0, 0), (0, 1, 0), (1, 1, 0)], None), mode=5))
    m.node(mesh=m.mesh(([(0, 0, 0), (1, 0, 0), (1, 1, 0), (0, 1, 0)], None), mode=6))
    m.node(mesh=m.mesh(([(0, 0, 0), (9, 0, 0)], None), mode=1))
    is_(summary(folder, "tira.glb", m.glb()), triangulos=4, contornos_abertos=2, largura_m=9., malhas=3)

    m = Model()                                             # dois ossos: o de cima leva a metade de cima; o lugar da peça não conta
    points, faces = cube()
    skinned = m.mesh((points, faces))
    m.json["meshes"][skinned]["primitives"][0]["attributes"] |= {
        "JOINTS_0": m.put("4B", "VEC4", 5121, [(0, 1, 0, 0)] * 24), "WEIGHTS_0": m.put("4f", "VEC4", 5126, [(1 - y, y, 0, 0) for _, y, _ in points])}
    top = m.node(False, translation=[0, 5, 0])
    low = m.node(children=[top], scale=[2, 2, 2])
    m.json["skins"] = [{"joints": [low, top]}]
    m.node(mesh=skinned, skin=0, translation=[100, 0, 0])
    m.json["animations"] = [{"name": "Andar", "samplers": [{"input": m.put("f", "SCALAR", 5126, [0, .5, 1.25]), "output": m.put("3f", "VEC3", 5126, [(0, 0, 0)] * 3)}], "channels": [{"sampler": 0, "target": {"node": top, "path": "translation"}}]}]
    is_(summary(folder, "ossos.glb", m.glb()), altura_m=12., largura_m=2., de_m=[0, -2, 0], ossos=2, animacoes=1, nomes_das_animacoes=[{"nome": "Andar", "tempo_s": 1.25}])

    m = Model()
    m.json["asset"] |= {"generator": "Teste", "extras": {"author": "Ana \"A\"", "license": "CC-BY-4.0", "source": "https://exemplo.org/x", "title": "Cubo"}}
    m.node(mesh=m.mesh(cube()))
    m.json["nodes"].append({"mesh": 0, "translation": [50, 0, 0]})  # fora da cena: ninguém a vê
    is_(summary(folder, "credito.glb", m.glb()), autor="Ana \"A\"", licenca="CC-BY-4.0", origem="https://exemplo.org/x", titulo="Cubo", feito_com="Teste", largura_m=1.)

    side = m.glb() and dict(m.json)                         # o mesmo em .gltf, com os dados dentro e ao lado
    side["buffers"] = [{"byteLength": len(m.data), "uri": "data:application/octet-stream;base64," + base64.b64encode(m.data).decode()}]
    is_(summary(folder, "dentro.gltf", json.dumps(side)), largura_m=1., triangulos=12)
    (folder / "ao-lado").mkdir()
    (folder / "ao-lado/cubo.bin").write_bytes(m.data)
    side["buffers"] = [{"byteLength": len(m.data), "uri": "cubo.bin"}]
    is_(summary(folder, "ao-lado/cubo.gltf", json.dumps(side)), largura_m=1., triangulos=12)
    refused = {"some.bin": "faltam os dados", "../caixa.glb": "ponha na mesma pasta", "/etc/passwd": "ponha na mesma pasta", "https://exemplo.org/a.bin": "ponha na mesma pasta", "%2e%2e/caixa.glb": "ponha na mesma pasta", None: "faltam os dados"}
    for uri, why in refused.items():
        side["buffers"] = [{"byteLength": len(m.data)} | ({"uri": uri} if uri else {})]
        check(why in str(summary(folder, "ruim.gltf", json.dumps(side))), f"recusa dados em {uri}")
    for change, why in ((lambda j: j.update(extensionsRequired=["KHR_draco_mesh_compression"], extensionsUsed=["KHR_draco_mesh_compression"]), "KHR_draco_mesh_compression"),
                        (lambda j: j["accessors"][0].update(count=10**12), "grande demais"), (lambda j: j["accessors"][0].update(count=25), "dados que não existem"),
                        (lambda j: (j["accessors"][0].pop("bufferView"), j["accessors"][0].update(count=2 * 10**6)), "grande demais"), (lambda j: j["accessors"][0].update(type="VEC2"), "sem três números"),
                        (lambda j: j.update(nodes=[{"mesh": 0, "children": [1]}, {"children": [0]}]), "não é um glTF 2.0 inteiro")):
        broken = Model()
        broken.node(mesh=broken.mesh(cube()))
        change(broken.json)
        said = summary(folder, "ruim.glb", broken.glb())
        check(why in str(said), f"recusa: {why}: {said}")
    broken = Model()                                        # mil peças que pedem a mesma lista, sem haver dado nenhum: pouco arquivo, muito trabalho
    shape = broken.mesh(cube())
    broken.json["accessors"].append({"componentType": 5126, "type": "VEC3", "count": 1 << 20, "min": [0, 0, 0], "max": [0, 0, 0]})
    broken.json["meshes"][shape]["primitives"] = [{"attributes": {"POSITION": len(broken.json["accessors"]) - 1}}] * 1000
    broken.node(mesh=shape)
    check("grande demais" in str(summary(folder, "ruim.glb", broken.glb())), "recusa trabalho sem fim")
    broken = Model()
    broken.node(mesh=broken.mesh(([(-3e38, 0, 0), (3e38, 0, 0), (0, 1, 0)], None)))
    check("longe demais" in str(summary(folder, "ruim.glb", broken.glb())), "recusa medida que não cabe num número")
    broken = Model()
    broken.node(mesh=broken.mesh(([(0, 0, 0), (1, 0, 0), (math.nan, 1, 0)], None)))
    check("não é número" in str(summary(folder, "ruim.glb", broken.glb())), "recusa posição que não é número")
    whole, dice = m.glb(), random.Random(3)                 # estragado ao acaso: recusa ou lê, e nunca quebra
    for _ in range(300):
        bad = bytearray(whole[:dice.choice((len(whole), dice.randrange(len(whole))))])
        for _ in range(dice.randint(0, 3)):
            if bad:
                bad[dice.randrange(len(bad))] = dice.randrange(256)
        (folder / "torto.glb").write_bytes(bad)
        code, said = run(folder, "torto.glb")
        check(code in (0, 1), f"quebrou com {code}: {said}")
    for name in ("ruim.gltf", "ruim.glb", "torto.glb", "torto.glb.resumo.json"):
        (folder / name).unlink(missing_ok=True)


def piece(name, where, **fields):
    return f"[{name}]\nlugar.em = {list(where)}\n" + "".join(f"{key.replace('__', '.')} = {json.dumps(value)}\n" for key, value in fields.items()) + "\n"


def scenes(folder):
    top = '[cena]\nformato = 1\ntipo = "3d"\nnome = "Praia"\n\n'
    dice = random.Random(7)
    kinds = {kind: [tuple(round(dice.uniform(-50, 50), 3) for _ in range(3)) for _ in range(count)] for kind, count in (("Pedra", 300), ("Palmeira", 80), ("Barco", 7), ("Farol", 1))}
    text = top + "".join(piece(f"{kind.lower()}-{i}", where, nome=f"{kind} {i}" if i % 2 else f"{kind}.{i:03}") for kind, all_ in kinds.items() for i, where in enumerate(all_))
    said = summary(folder, "praia.cena.toml", text)
    is_(said, pecas=388, pecas_no_arquivo=388, quantos_tipos=4, dimensoes="3d", nome="Praia", nota=None, faltam=[])
    every = [where for all_ in kinds.values() for where in all_]
    is_(said, de_m=[min(p[i] for p in every) for i in range(3)], ate_m=[max(p[i] for p in every) for i in range(3)])
    check([(t["tipo"], t["quantas"]) for t in said["tipos"]] == [(kind, len(all_)) for kind, all_ in kinds.items()], "os tipos, do mais numeroso ao menos")
    for t in said["tipos"]:
        mine = kinds[t["tipo"]]
        is_({"de": t["de"]}, de=[min(p[i] for p in mine) for i in range(3)])
        others = sorted((min(math.dist(a, b) for a in mine for b in all_), kind) for kind, all_ in kinds.items() if kind != t["tipo"])
        check([near["tipo"] for near in t["perto"]] == [kind for _, kind in others], f"{t['tipo']}: do mais perto ao mais longe")
        for near, (far, kind) in zip(t["perto"], others):
            check(math.isclose(near["a_m"], far, abs_tol=2e-3), f"{t['tipo']} a {kind}: {near['a_m']}, e não {far}")
            a, b = mine[int(near["desta"].split("-")[1])], kinds[kind][int(near["desse"].split("-")[1])]
            check(math.isclose(math.dist(a, b), far, abs_tol=2e-3), f"{near['desta']} e {near['desse']} são as mais próximas")
    check(len(json.dumps(said)) < 4000, "o resumo de 388 peças é curto")

    inside = top + piece("caixa", (0, 0, 1), malha__arquivo="caixa.glb") + piece("luz", (0, 0, 2), nome="Luz")
    summary(folder, "pecas/poste.cena.toml", inside)
    street = top + "".join(piece(f"poste-{i}", (i * 10, 0, 0), cena__arquivo="pecas/poste.cena.toml") for i in range(5)) + piece("sumiu", (0, 0, 0), malha__arquivo="nada.glb") + piece("fora", (0, 0, 0), malha__arquivo="../caixa.glb") + '["poste-1/luz"]\nluz.forca = 0\n'
    said = summary(folder, "rua.cena.toml", street)
    is_(said, pecas=17, pecas_no_arquivo=7, de_m=[0, -4.5, 0], ate_m=[43, 0, 4])  # a caixa vai de (1, -4.5, 0) a (3, -4, 3), e está em z = 1
    check({t["tipo"]: t["quantas"] for t in said["tipos"]} == {"pecas/poste.cena.toml": 5, "caixa.glb": 5, "Luz": 5, "nada.glb": 1, "../caixa.glb": 1}, "conta também as de dentro")
    check(len(said["faltam"]) == 2 and any("fora da pasta" in f for f in said["faltam"]), "diz os modelos que faltam")
    check(len(next(t for t in said["tipos"] if t["tipo"] == "Luz")["perto"]) == 3, "só os três mais perto")

    said = summary(folder, "plana.cena.toml", '[cena]\nformato = 1\ntipo = "2d"\n[a]\nlugar.em = [3, 4]\n[b]\n')
    is_(said, largura_pontos=3., altura_pontos=4., de_pontos=[0, 0], dimensoes="2d", frase="Cena 2D com 2 peças de 2 tipos, em 3 × 4 pontos.")
    check(said["tipos"][0]["perto"][0]["a_pontos"] == 5, "em 2D, a distância é em pontos")
    is_(summary(folder, "vazia.cena.toml", top), pecas=0, tipos=[], frase="Cena 3D com 0 peças de 0 tipos.")
    for text, why in ((top + "[a]\nlugar.em = [1]\n", "lugar.em"), (top + "[longe]\nlugar.em = [1e39, 0, 0]\n", "longe: está num lugar que não é número"), (top + piece("a", (0, 0, 0), malha__arquivo="caixa.glb", lugar__escala=1e30), "a: está grande"), (top + piece("a", (0, 0, 0), cena__arquivo="pecas/nada.cena.toml"), "pecas/nada.cena.toml")):
        said = summary(folder, "ruim.cena.toml", text)
        check(isinstance(said, str) and why in said, f"cena com defeito não ganha resumo: {why}")
    (folder / "ruim.cena.toml").unlink()
    said = summary(folder, "muitos.cena.toml", top + "".join(piece(f"p{i}", (i, 0, 0), nome="t" + chr(97 + i % 26) + chr(97 + i // 26)) for i in range(230)))
    check(said["quantos_tipos"] == 230 and len(said["tipos"]) == 200 and [len(t["perto"]) for t in said["tipos"]] == [3] * 24 + [1] * 176, "tem teto de tamanho")
    crowd = {f"k{chr(97 + i // 26)}{chr(97 + i % 26)}": [tuple(round(dice.uniform(-90, 90), 2) for _ in range(3)) for _ in range(1 + (i * 7) % 5)] for i in range(260)}
    said = summary(folder, "multidao.cena.toml", top + "".join(piece(f"{kind}-{i}", where, nome=kind) for kind, all_ in crowd.items() for i, where in enumerate(all_)))
    for t in said["tipos"]:                                 # o mais perto pode ser um tipo raro, e até um que não coube no resumo
        others = sorted(min(math.dist(a, b) for a in crowd[t["tipo"]] for b in all_) for kind, all_ in crowd.items() if kind != t["tipo"])
        check(all(math.isclose(near["a_m"], far, abs_tol=2e-3) for near, far in zip(t["perto"], others)), f"{t['tipo']}: {[near['a_m'] for near in t['perto']]}, e não {others[:3]}")


def stale(folder):
    code, said = run(folder, "--conferir", ".")
    check(code == 0 and "em dia" in said, f"tudo em dia: {said}")
    was = {file: file.read_bytes() for file in folder.rglob("*.resumo.json")}
    check(run(folder, ".")[0] == 0 and was == {file: file.read_bytes() for file in folder.rglob("*.resumo.json")}, "de novo, dá o mesmo")
    inside = folder / "pecas/poste.cena.toml"
    before = inside.read_text()
    inside.write_text(before.replace("0, 0, 2", "0, 0, 9"))
    code, said = run(folder, "--conferir", ".")
    check(code == 1 and "pecas/poste.cena.toml: o resumo está velho" in said and "rua.cena.toml: o resumo está velho" in said and "praia" not in said, f"aponta o velho, e quem o usa: {said}")
    inside.write_text(before)
    note = folder / "caixa.glb.resumo.json"
    note.write_text(note.read_text().replace('"triangulos": 12', '"triangulos": 13'))
    check("caixa.glb: o resumo está velho" in run(folder, "--conferir", "caixa.glb")[1], "resumo mudado à mão é apontado")
    note.unlink()
    check("caixa.glb: não tem resumo" in run(folder, "--conferir", "caixa.glb")[1], "aponta o que falta")
    check(run(folder, "caixa.glb")[0] == 0 and note.exists(), "e escreve")
    (folder / "caixa.glb").unlink()
    check("caixa.glb.resumo.json: é o resumo de um arquivo que não existe mais" in run(folder, "--conferir", ".")[1], "aponta o que sobrou")
    (folder / "build").mkdir()
    (folder / "build/x.glb").write_bytes(b"lixo")
    (folder / ".git").mkdir()
    (folder / ".git/x.glb").write_bytes(b"lixo")
    check("x.glb" not in run(folder, ".")[1], "não entra em build/ nem em pasta escondida")
    check(run(folder, "nada.glb")[0] == 1 and run(folder)[0] == 2, "arquivo que não há, e chamada sem nada")


with tempfile.TemporaryDirectory(prefix="atelie-resumo-") as name:
    for part in (models, scenes, stale):
        part(Path(name))
print(f"{checks} conferências, {wrong} erros")
sys.exit(1 if wrong else 0)
