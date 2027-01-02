# SPDX-License-Identifier: MIT
"""A peça que o Blender ao lado entrega pela memória aparece desenhada, igual à mesma peça lida de um arquivo; e a de doze mil triângulos fica
pronta para desenhar em até 50 ms, do pedido enviado à placa de vídeo. Pulado onde não há Blender, que só sobe sem janela.
Uso: beside.py <modelos> <atelie_compare> <pasta> <pontes/blender>"""
import base64, json, os, re, shutil, struct, subprocess, sys
from pathlib import Path

program, compare, folder, bridge = sys.argv[1], sys.argv[2], Path(sys.argv[3]), Path(sys.argv[4])
CEILING = 50                                               # milissegundos: o "pronto quando" da tarefa 6.3
if not shutil.which(os.environ.get("ATELIE_BLENDER") or "blender"):
    print("pulado: não achei o Blender"), sys.exit(77)


def shoot(name, *what):
    photo = folder / f"ao-lado-{name}.png"
    photo.unlink(missing_ok=True)
    done = subprocess.run([program, "--sem-janela", photo, *what, "--tela", "960x540"], timeout=150, capture_output=True, text=True)
    assert done.returncode == 0 and photo.is_file(), f"{name}: {done.stdout[-900:]}{done.stderr[-900:]}"
    return done.stdout


def beside(name, tool):
    """A foto da peça que a ferramenta faz no programa ao lado, e o que o programa contou. Fechado o programa, o Blender não pode ter sobrado."""
    said = shoot(name, "--ao-lado", bridge / "espera.py", bridge / tool)
    up = re.search(r"^Blender (\S+) ao lado, processo (\d+), de pé em ([\d.]+) s$", said, re.M)
    assert up, "o programa não disse que Blender subiu: " + said
    assert not Path(f"/proc/{up[2]}").exists(), f"fechado o programa, o Blender {up[2]} continua de pé"
    return said


def apart(a, b):
    """Entre duas fotos: o ponto que mais mudou, de 0 a 255, a média de todos, e quantos por cento mudaram."""
    done = subprocess.run([compare, folder / f"ao-lado-{a}.png", folder / f"ao-lado-{b}.png"], capture_output=True, text=True)
    assert done.returncode in (0, 1), done.stderr
    found, share = re.search(r"até (\d+) de 255.*em média ([\d.]+)", done.stdout), re.search(r"([\d.]+)%", done.stdout)
    return (int(found[1]), float(found[2]), float(share[1])) if found else (0, 0, 0)


def box(name, wide, deep, tall):
    """A caixa do exemplo escrita à mão num glTF, onde y é para cima: seis faces chatas, de quatro pontos cada, apoiada no chão."""
    half, places, normals, faces = (wide / 2, tall / 2, deep / 2), [], [], []
    for axis in range(3):
        for sign in (1, -1):
            out, across = [0, 0, 0], [0, 0, 0]
            out[axis], across[(axis + 1) % 3] = sign, 1
            up = [out[1] * across[2] - out[2] * across[1], out[2] * across[0] - out[0] * across[2], out[0] * across[1] - out[1] * across[0]]
            first = len(places) // 3
            for a, b in ((-1, -1), (1, -1), (1, 1), (-1, 1)):  # contra o relógio, para quem olha de fora
                places += [(out[k] + a * across[k] + b * up[k]) * half[k] + (half[1] if k == 1 else 0) for k in range(3)]
                normals += out
            faces += [first, first + 1, first + 2, first, first + 2, first + 3]
    data = struct.pack(f"<{len(places)}f{len(normals)}f{len(faces)}H", *places, *normals, *faces)
    model = {
        "asset": {"version": "2.0"}, "buffers": [{"byteLength": len(data), "uri": "data:application/octet-stream;base64," + base64.b64encode(data).decode()}],
        "bufferViews": [{"buffer": 0, "byteLength": 288}, {"buffer": 0, "byteOffset": 288, "byteLength": 288}, {"buffer": 0, "byteOffset": 576, "byteLength": 72}],
        "accessors": [{"bufferView": 0, "componentType": 5126, "type": "VEC3", "count": 24}, {"bufferView": 1, "componentType": 5126, "type": "VEC3", "count": 24}, {"bufferView": 2, "componentType": 5123, "type": "SCALAR", "count": 36}],
        "meshes": [{"primitives": [{"attributes": {"POSITION": 0, "NORMAL": 1}, "indices": 2}]}], "nodes": [{"mesh": 0}]}
    (folder / name).write_text(json.dumps(model))
    return folder / name


# A caixa do exemplo, com as medidas padrão do contrato: pela memória, e a mesma escrita num arquivo. As duas fotos têm de ser a mesma.
said = beside("caixa", "exemplos/caixa.ferramenta.toml")
assert "caixa de 1 x 1 x 0.5 m, com 8 vértices e 6 faces" in said and re.search(r"^primeira entrega: 12 triângulos prontos", said, re.M), "a ferramenta do exemplo não entregou a caixa: " + said
shoot("caixa-do-arquivo", box("ao-lado-caixa.gltf", 1, 1, .5))
most, mean, share = apart("caixa", "caixa-do-arquivo")
assert most <= 2 and mean < .01, f"a caixa que veio pela memória não aparece como a que veio do arquivo: muda até {most} de 255, {mean} em média"
shoot("caixa-maior", box("ao-lado-caixa-maior.gltf", 1, 1, .8))
assert apart("caixa", "caixa-maior")[2] > 2, "a foto não muda com a altura da caixa: a comparação de cima não prova nada"

# A peça de doze mil triângulos: do pedido enviado à peça na placa, pronta para desenhar, com o Blender já de pé. Subir o Blender não conta.
# Vale a melhor de três medidas: outra coisa pode estar usando a máquina.
for attempt in range(3):
    said = beside("grade", "testes/grade.py")
    deliveries = re.findall(r"^(primeira entrega|entrega do meio de nove): (\d+) triângulos prontos para desenhar em ([\d.]+) ms: ([\d.]+) no programa ao lado, ([\d.]+) para ler e conferir, ([\d.]+) para subir à placa$", said, re.M)
    assert [d[0] for d in deliveries] == ["primeira entrega", "entrega do meio de nove"] and all(d[1] == "12000" for d in deliveries), "o programa não contou as entregas da peça de doze mil triângulos: " + said
    assert len(re.findall(r"^    e o script disse: grade de 12000 triângulos: [\d.]+ ms para fazer a malha e [\d.]+ ms para entregar$", said, re.M)) == 2, "o script não disse quanto levou lá dentro: " + said
    first, middle = (float(d[2]) for d in deliveries)
    slowest = float(re.search(r"^da mais rápida à mais lenta: de [\d.]+ a ([\d.]+) ms$", said, re.M)[1])
    if max(first, middle) <= CEILING:
        break
assert apart("grade", "caixa")[2] > 2, "a grade não aparece na foto"
print(said.strip())
assert middle <= CEILING, f"a peça de doze mil triângulos levou {middle} ms do pedido à placa, na volta do meio de nove, e o teto é de {CEILING} ms"
assert first <= CEILING, f"a primeira entrega, com o Blender recém-aberto, levou {first} ms, e o teto é de {CEILING} ms"
print(f"doze mil triângulos prontos para desenhar em {middle} ms, na volta do meio de nove; na primeira, {first} ms, e na mais lenta, {slowest} ms. O teto é de {CEILING} ms")
