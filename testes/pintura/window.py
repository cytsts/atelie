# SPDX-License-Identifier: MIT
"""O editor aberto numa tela virtual, com um modelo cuja imagem está ao lado dele: salvar a imagem muda o que a janela mostra, e ela fica igual à de
quem abre o editor depois. Uso: window.py <atelie_editor_window> <atelie_compare> <pasta>"""
import base64, json, os, re, shutil, struct, subprocess, sys, time, zlib
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "motor"))
from virtual_screen import Program, Screen

program, compare = sys.argv[1:3]
folder = Path(sys.argv[3]).resolve() / "textura-viva"
shutil.rmtree(folder, ignore_errors=True)
folder.mkdir(parents=True)


def png(color, side=64):
    def chunk(kind, data):
        return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))
    return b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", side, side, 8, 2, 0, 0, 0)) + chunk(b"IDAT", zlib.compress((b"\0" + bytes(color) * side) * side)) + chunk(b"IEND", b"")


def changed(a, b):
    done = subprocess.run([compare, folder / a, folder / b], capture_output=True, text=True)
    assert done.returncode in (0, 1), done.stderr
    found = re.search(r"([\d.]+)%", done.stdout)
    return float(found[1]) if found else 0


data = struct.pack("<12f8f6H", -2, 0, 0, 2, 0, 0, 2, 3, 0, -2, 3, 0, 0, 1, 1, 1, 1, 0, 0, 0, 0, 1, 2, 0, 2, 3)
(folder / "parede.gltf").write_text(json.dumps({
    "asset": {"version": "2.0"}, "buffers": [{"byteLength": len(data), "uri": "data:application/octet-stream;base64," + base64.b64encode(data).decode()}],
    "bufferViews": [{"buffer": 0, "byteLength": 48}, {"buffer": 0, "byteOffset": 48, "byteLength": 32}, {"buffer": 0, "byteOffset": 80, "byteLength": 12}],
    "accessors": [{"bufferView": 0, "componentType": 5126, "type": "VEC3", "count": 4}, {"bufferView": 1, "componentType": 5126, "type": "VEC2", "count": 4}, {"bufferView": 2, "componentType": 5123, "type": "SCALAR", "count": 6}],
    "images": [{"uri": "parede.png"}], "textures": [{"source": 0}],
    "materials": [{"doubleSided": True, "pbrMetallicRoughness": {"baseColorTexture": {"index": 0}, "metallicFactor": 0}}],
    "meshes": [{"primitives": [{"attributes": {"POSITION": 0, "TEXCOORD_0": 1}, "indices": 2, "material": 0}]}], "nodes": [{"mesh": 0}]}))
(folder / "sala.cena.toml").write_text('[cena]\nformato = 1\ntipo = "3d"\n\n[parede]\nmalha.arquivo = "parede.gltf"\n')
image = folder / "parede.png"


def look(t, name, meanwhile=None):
    p = Program(program, t, "--tela", "960x540", folder / "sala.cena.toml", "--foto", folder / name)
    p.expect(lambda: "PRONTO" in p.said(), "o editor abriu", 20)
    if meanwhile:
        meanwhile()
        time.sleep(1)                                       # o prazo da textura viva
    t.focus(), t.tap("F10")
    p.ends_well()


def save_aside():                                           # um dos jeitos dos programas de pintura: grava ao lado e troca o nome
    (folder / "parede.png~").write_bytes(png((20, 20, 220)))
    os.replace(folder / "parede.png~", image)


image.write_bytes(png((220, 20, 20)))
with Screen() as t:
    t.connect()
    look(t, "antes.png"), look(t, "viva.png", save_aside), look(t, "depois.png")
assert changed("antes.png", "depois.png") > 2, "a imagem do modelo não aparece na vista do editor"
assert changed("viva.png", "depois.png") == 0, "um segundo depois de salvar, a janela aberta não mostra a imagem nova"
print("a janela do editor mostra a imagem salva, igual à de quem abre depois")
