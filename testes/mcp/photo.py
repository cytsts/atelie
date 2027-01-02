# SPDX-License-Identifier: MIT
"""A foto pelo servidor MCP, de ponta a ponta e com a placa de vídeo: um agente monta a cena, pede a foto e confere que é um PNG do tamanho pedido,
que mostra a peça onde ela está e no material que ela escolheu, e que mudar a cena muda a foto. Roda na placa de verdade e na imitada pelo processador: quem escolhe é o ambiente.

Uso: photo.py <mcp> <cena> <foto> <fichas de exemplo>, os mesmos do client.py"""
import base64
import struct
import sys
import tempfile
import zlib
from pathlib import Path

import client
from client import Agent, check

SIGN = b"\x89PNG\r\n\x1a\n"
MOST_PHOTO = 2 << 20                                        # o teto da foto, em bytes: o guia diz este número


def shoot(agent, **arguments):
    """A foto e o texto que vem com ela; sem foto, o motivo."""
    result = agent.ask("tools/call", name="foto", arguments=arguments).get("result") or {}
    content = result.get("content") or [{}]
    if result.get("isError") is not False:
        return None, content[0].get("text", "")
    good = len(content) == 2 and content[0].get("type") == "text" and content[1].get("type") == "image" and content[1].get("mimeType") == "image/png"
    check(good, f"a foto vem como um texto e uma imagem PNG: {str(result)[:300]}")
    return (base64.b64decode(content[1]["data"], validate=True) if good else None), content[0].get("text", "")


def size(png):
    return struct.unpack(">II", png[16:24]) if png and png[:8] == SIGN and png[12:16] == b"IHDR" else None


def points(png):
    """Os pontos de um PNG de 8 bits, RGB ou RGBA, linha por linha: points(png)[y][x] é (vermelho, verde, azul)."""
    at, packed = 8, b""
    while at < len(png):
        length, kind = struct.unpack(">I4s", png[at:at + 8])
        body, at = png[at + 8:at + 8 + length], at + 12 + length
        if kind == b"IHDR":
            wide, tall, depth, color = struct.unpack(">IIBB", body[:10])
        if kind == b"IDAT":
            packed += body
    assert depth == 8 and color in (2, 6), "a foto é RGB ou RGBA de 8 bits"
    each = 3 if color == 2 else 4
    raw, line, above, rows = zlib.decompress(packed), wide * each + 1, bytes(wide * each), []
    for y in range(tall):
        how, row = raw[y * line], bytearray(raw[y * line + 1:(y + 1) * line])
        for i in range(len(row)):
            a, b, c = row[i - each] if i >= each else 0, above[i], above[i - each] if i >= each else 0
            near = min((abs(b - c), 0, a), (abs(a - c), 1, b), (abs(a + b - 2 * c), 2, c))[2]   # o filtro de Paeth
            row[i] = (row[i] + (0, a, b, (a + b) // 2, near)[how]) & 255
        above = bytes(row)
        rows.append([tuple(row[x * each:x * each + 3]) for x in range(wide)])
    return rows


def red(point):
    """Se o ponto é da caixa, que é cor de tijolo: o céu e o chão são cinzentos."""
    return point[0] > point[2] + 40


def blue(point):
    """Se o ponto é da caixa revestida de azul."""
    return point[2] > point[0] + 40


def at(rows, x, y):
    """O ponto em (x, y), de 0 a 1: a partir da esquerda e de cima."""
    return rows[min(int(y * len(rows)), len(rows) - 1)][min(int(x * len(rows[0])), len(rows[0]) - 1)]


def differ(one, other):
    """Quantos pontos, de 0 a 1, mudaram de uma foto para a outra mais do que o ruído de uma placa."""
    return sum(max(abs(a - b) for a, b in zip(p, q)) > 12 for row, line in zip(one, other) for p, q in zip(row, line)) / (len(one) * len(one[0]))


def pictures(folder):
    client.box(folder / "modelos" / "caixa.gltf", 2, 1, 3)  # a caixa vai de [0, 0, 0] a [2, 1, 3]
    (folder / "vazia.cena.toml").write_text(client.START.partition("[mesa]")[0], encoding="utf-8")
    agent = Agent("--pasta", str(folder), "--foto", str(client.DRAWER), "vazia.cena.toml")
    crate, good = agent.call("criar", nome="Caixa", numero="caixa")
    check(good and agent.call("mudar", peca=crate, campo="malha.arquivo", valor="modelos/caixa.gltf")[1], "uma peça que mostra o modelo")

    # De baixo e de lado: a caixa fica à direita e acima do horizonte. Foto espelhada ou de ponta-cabeça a poria em outro canto.
    low = {"lugar": [-1, -9, 0.2], "alvo": [-1, 0, 0.2], "largura": 192, "altura": 128}
    png, said = shoot(agent, **low)
    check(size(png) == (192, 128) and len(png) <= MOST_PHOTO, f"a foto é um PNG do tamanho pedido: {size(png)} {said}")
    check(said == "foto de 192 × 128 pontos, de [-1, -9, 0.2] para [-1, 0, 0.2], com abertura de 60 graus", f"e o texto diz de onde ela é: {said}")
    first = points(png)
    check(red(at(first, .7, .3)) and not red(at(first, .3, .3)) and not red(at(first, .7, .92)) and not red(at(first, .05, .05)), "a caixa aparece onde está: à direita de quem olha, do chão para cima")

    # Mudar a cena muda a foto, antes de gravar: o arquivo continua sem peça nenhuma.
    check(agent.call("mover", peca=crate, em=[-4, 0, 0])[1], "a caixa vai para a esquerda")
    moved = points(shoot(agent, **low)[0])
    check(red(at(moved, .3, .3)) and not red(at(moved, .7, .3)) and differ(first, moved) > .05, f"mudou a cena, mudou a foto: {differ(first, moved):.3f} dos pontos")
    check("caixa" not in (folder / "vazia.cena.toml").read_text(encoding="utf-8"), "e a foto é da cena que está aberta, não do arquivo")
    check(agent.call("desfazer")[1], "desfeito o passo")
    back = points(shoot(agent, **low)[0])
    check(differ(first, back) < .01, f"desfeito, a foto volta a ser a de antes: {differ(first, back):.3f} dos pontos")

    # O material que a peça escolheu entra na foto, e só nela: a vizinha, do mesmo modelo, fica com o que veio nele.
    (folder / "materiais").mkdir(exist_ok=True)
    (folder / "materiais" / "azul.material.toml").write_text("[material]\nformato = 1\ncor = [0.05, 0.1, 0.9]\naspereza = 1\nmetal = 0\n", encoding="utf-8")
    twin, good = agent.call("copiar", peca=crate, em=[-4, 0, 0])
    check(good and agent.call("mudar", peca=crate, campo="material.arquivo", valor="materiais/azul.material.toml")[1], "duas caixas do mesmo modelo, uma delas com outro material")
    dressed = points(shoot(agent, **low)[0])
    check(blue(at(dressed, .7, .3)) and red(at(dressed, .3, .3)), f"a caixa revestida sai azul, e a outra, da cor do modelo: {at(dressed, .7, .3)} {at(dressed, .3, .3)}")
    check(agent.call("mudar", peca=twin, campo="material.parte_1", valor="materiais/azul.material.toml")[1], "a outra escolhe o material só para a primeira parte")
    check(blue(at(points(shoot(agent, **low)[0]), .3, .3)), "e a parte escolhida também sai na foto")
    check(agent.call("mudar", peca=crate, campo="material.arquivo", valor="materiais/nao-ha.material.toml")[1], "um material que não existe")
    png, said = shoot(agent, **low)
    check(png is None and said == "foto: caixa, materiais/nao-ha.material.toml: não consegui ler, ou está vazio", f"o material que falta é dito, com a peça: {said}")
    check(all(agent.call("desfazer")[1] for _ in range(4)) and differ(first, points(shoot(agent, **low)[0])) < .01, "desfeitos os quatro passos, a foto volta a ser a de antes")

    # A câmera é uma peça da cena: olha para onde o y dela aponta, e a abertura dela fecha ou abre a vista.
    camera, good = agent.call("criar", nome="Câmera", em=[1, -9, 1.5])
    png, said = shoot(agent, camera="Câmera", largura=192, altura=128)
    seen = points(png)
    check(said == "foto de 192 × 128 pontos, de [1, -9, 1.5] para [1, -8, 1.5], com abertura de 60 graus" and red(at(seen, .5, .5)), f"a câmera pelo nome vê a caixa à frente dela: {said}")
    wide = points(shoot(agent, camera=camera, largura=192, altura=128, abertura=120)[0])
    close = points(shoot(agent, camera=camera, largura=192, altura=128, abertura=10)[0])
    share = lambda rows: sum(red(point) for row in rows for point in row) / (len(rows) * len(rows[0]))
    check(share(close) > .95 and share(wide) < share(seen) < share(close), f"a abertura pequena chega perto, e a grande afasta: {share(wide):.3f} {share(seen):.3f} {share(close):.3f}")
    check(agent.call("girar", peca=camera, giro=[0, 0, 180])[1], "a câmera vira de costas")
    check(share(points(shoot(agent, camera=camera, largura=192, altura=128)[0])) == 0, "de costas, ela não vê a caixa")

    # Os tetos do tamanho: o menor e o maior lado dão foto, e ela cabe no teto em bytes.
    for side in (64, 1024):
        png, said = shoot(agent, lugar=[6, -8, 5], alvo=[1, 0.5, 1.5], largura=side, altura=side)
        check(size(png) == (side, side) and len(png) <= MOST_PHOTO, f"a foto de {side} × {side} pontos: {size(png)}, com {len(png or b'')} bytes. {said}")
    png, said = shoot(agent, lugar=[6, -8, 5], alvo=[1, 0.5, 1.5])
    check(size(png) == (640, 480), f"sem dizer o tamanho, ela tem 640 × 480 pontos: {size(png)} {said}")
    for arguments, why in (({"lugar": [6, -8, 5], "alvo": [1, 0.5, 1.5], "largura": 1025}, "foto: largura: 1025 passa do limite, que vai de 64 a 1024"), ({"lugar": [6, -8, 5]}, "foto: diga de onde olhar"),
                           ({"camera": "Lanterna"}, "foto: camera: não há peça Lanterna")):
        png, said = shoot(agent, **arguments)
        check(png is None and said.startswith(why), f"foto {arguments} é recusada com o motivo: {said}")

    # O que só quem desenha descobre também volta como motivo, e o servidor segue.
    check(agent.call("mudar", peca=crate, campo="malha.arquivo", valor="modelos/nao-ha.glb")[1], "um modelo que não existe")
    png, said = shoot(agent, **low)
    check(png is None and said.startswith("foto: caixa, malha.arquivo: modelos/nao-ha.glb: "), f"o modelo que falta: {said}")
    check(agent.call("apagar", peca=crate)[1], "a cena sem modelo nenhum")
    png, said = shoot(agent, **low)
    check(png is None and said == "foto: nenhuma peça desta cena tem malha.arquivo: não há o que desenhar", f"a cena sem o que desenhar: {said}")
    check(agent.call("desfazer")[1] and agent.call("desfazer")[1] and size(shoot(agent, **low)[0]) == (192, 128), "desfeitos os dois passos, a foto volta")
    check(agent.ask("ping").get("result") == {} and agent.close() == 0, "o servidor segue de pé, e sai sem erro quando a entrada fecha")


def main():
    with tempfile.TemporaryDirectory(prefix="atelie-mcp-foto-") as folder:
        pictures(Path(folder))
    print(f"{client.checks} conferências, {client.wrong} erros")
    sys.exit(1 if client.wrong else 0)


main()
