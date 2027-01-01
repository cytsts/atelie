# SPDX-License-Identifier: MIT
"""O programa `personagem`: do arquivo de pintura e da receita saem a folha de quadros e as animações, e rodar duas vezes dá os mesmos bytes; a folha
montada na memória pelo exemplo é a mesma; e o arquivo ou a receita com defeito é recusado com o motivo. O arquivo de pintura é o boneco do exemplo,
feito por código. Uso: personagem.py <personagem> <personagens> <pasta>"""
import io, shutil, struct, subprocess, sys, zipfile, zlib
from pathlib import Path

tool, example, folder = sys.argv[1], sys.argv[2], Path(sys.argv[3])
shutil.rmtree(folder, ignore_errors=True)
one, other, memory = folder / "uma", folder / "outra", folder / "memoria"
for each in (one, other, memory, one / "saida"):
    each.mkdir(parents=True)


def run(program, *options, code=0):
    done = subprocess.run([program, *options], capture_output=True, text=True, timeout=100)
    assert done.returncode == code, f"{[str(o) for o in options]}: saiu com {done.returncode}, e era {code}: {done.stdout[-600:]}{done.stderr[-600:]}"
    return done.stdout + done.stderr


def refused(why, *options):
    said = run(tool, *options, code=1)
    assert why in said, f"era para recusar com '{why}', e disse: {said}"


def chunk(kind, data):
    return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))


def ora(names, side=8, group="", src="data/a.png"):
    """Um .ora pequeno, com uma camada branca de 2 × 2 para cada nome, todas num grupo sem nome com os atributos `group`."""
    png = b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", 2, 2, 8, 6, 0, 0, 0)) + chunk(b"IDAT", zlib.compress((b"\0" + b"\xff" * 8) * 2)) + chunk(b"IEND", b"")
    out = io.BytesIO()
    with zipfile.ZipFile(out, "w") as z:
        z.writestr("stack.xml", f'<image w="{side}" h="{side}"><stack><stack {group}>' + "".join(f'<layer name="{name}" src="{src}" x="3" y="3"/>' for name in names) + "</stack></stack></image>")
        z.writestr("data/a.png", png)
    return out.getvalue()


# O boneco e as duas receitas, gravados duas vezes: o mesmo arquivo de pintura, byte a byte.
for where in (one, other):
    assert "boneco.ora" in run(example, "--boneco", where)
names = ["boneco.ora", "ruiva.personagem.toml", "guarda.personagem.toml"]
assert sorted(p.name for p in one.iterdir() if p.is_file()) == sorted(names) and all((one / n).read_bytes() == (other / n).read_bytes() for n in names), "o boneco não sai igual em duas voltas"

# A folha e as animações, ao lado da receita e com o nome dela. Duas voltas, em duas pastas e na mesma, dão os mesmos bytes.
said = run(tool, one / "ruiva.personagem.toml")
assert "ruiva.png: 128 x 128, quatro direções de 4 quadros de 32 x 32, com 4 partes de" in said and "ruiva.quadros.toml: 8 animações, de para-baixo a anda-cima" in said, said
sheet, moves = (one / "ruiva.png").read_bytes(), (one / "ruiva.quadros.toml").read_text()
assert sheet[:8] == b"\x89PNG\r\n\x1a\n" and struct.unpack(">IIBB", sheet[16:26]) == (128, 128, 8, 6), "a folha é um PNG de 128 × 128, com transparência"
assert 'imagem = "ruiva.png"' in moves and "grade.quadro = [32, 32]" in moves and "grade.colunas = 4" in moves and moves.count("\n[") == 9 and "aviso.passo = [1, 3]" in moves, moves
run(tool, other / "ruiva.personagem.toml"), run(tool, one / "ruiva.personagem.toml")
for name in ("ruiva.png", "ruiva.quadros.toml"):
    assert (one / name).read_bytes() == (other / name).read_bytes() == (sheet if name.endswith("png") else moves.encode()), f"duas voltas deram {name} diferentes"

# O outro personagem, do mesmo arquivo, com o nome de saída dito: é outra folha, e o tempo e o nome da imagem são os dele.
run(tool, one / "guarda.personagem.toml", one / "saida" / "soldado.png")
soldier = (one / "saida" / "soldado.quadros.toml").read_text()
assert (one / "saida" / "soldado.png").read_bytes() != sheet and 'imagem = "soldado.png"' in soldier and "tempo = 0.2" in soldier and "tempo = 0.15" in moves, soldier
assert not (one / "guarda.png").exists(), "com o nome de saída dito, nada é gravado ao lado da receita"

# O exemplo monta as mesmas folhas direto na memória, sem passar pelo arquivo em disco nem pelo programa: os bytes são os mesmos.
run(example, "--folhas", memory)
assert (memory / "ruiva.png").read_bytes() == sheet and (memory / "ruiva.quadros.toml").read_text() == moves, "a folha montada na memória não é a do programa"
assert (memory / "guarda.png").read_bytes() == (one / "saida" / "soldado.png").read_bytes()

# Conferir o arquivo inteiro: todas as opções de cada parte com todas as de quem a segura.
said = run(tool, "--conferir", one / "boneco.ora")
assert "quadro de 32 x 32, 4 por direção, 4 partes, 9 opções, 144 camadas" in said and "cabelo, presa a cabeca: curto (direita espelhada) longo (direita espelhada) moicano (direita espelhada)" in said, said
assert "certo, nenhuma parte se solta em 14 pares de opções" in said and "\nsem âncora, não conferidas: corpo\n" in said, said
(one / "sem-ancora.ora").write_bytes(ora([f"{part}/lisa/{facing}/1" for part in ("corpo", "cabeca") for facing in ("baixo", "esquerda", "cima")]))
said = run(tool, "--conferir", one / "sem-ancora.ora")
assert "\nsem âncora, não conferidas: cabeca, corpo\n" in said and "certo" not in said and "não se sabe se alguma se solta" in said, said

# O que é recusado, com o motivo; e nada é gravado.
recipe = (one / "ruiva.personagem.toml").read_text()
cases = {
    "opcao": (recipe.replace('"longo"', '"trancas"'), 'partes, cabelo: a parte não tem a opção "trancas": ela tem curto, longo, moicano'),
    "linha": (recipe.replace('corpo = "magro"', "corpo = magro"), "linha 8, partes, corpo: não entendi o valor"),
    "sem-arquivo": (recipe.replace("boneco.ora", "outro.ora"), "outro.ora: não abriu"),
    "solta": ('[personagem]\nformato = 1\narquivo = "solta.ora"\n[partes]\ncorpo = "magro"\ncabeca = "lisa"\n', "cabeca, lisa/cima/1: solta: nenhum ponto dela encosta em corpo (opção magro)"),
    "errada": (recipe.replace("boneco.ora", "errada.ora"), "cabelo/curto/baxo/1: a direção é baixo, esquerda, direita ou cima"),
}
facings = ("baixo", "esquerda", "cima")
(one / "errada.ora").write_bytes(ora(["cabelo/curto/baxo/1"]))
# A cabeça em cima do corpo, com a âncora pegando as duas; na direção de cima, a cabeça foi pintada longe.
loose = io.BytesIO()
with zipfile.ZipFile(loose, "w") as z:
    layers = "".join(f'<layer name="{part}/{facing}/1" src="data/a.png" x="{x}" y="{y}"/>' for facing in facings
                     for part, x, y in (("cabeca/@corpo", 3, 3), ("cabeca/lisa", 3, 0 if facing == "cima" else 2), ("corpo/magro", 3, 4)))
    z.writestr("stack.xml", f'<image w="8" h="8"><stack>{layers}</stack></image>')
    z.writestr("data/a.png", zipfile.ZipFile(io.BytesIO(ora(["x"]))).read("data/a.png"))
(one / "solta.ora").write_bytes(loose.getvalue())
for name, (text, why) in cases.items():
    (one / f"{name}.personagem.toml").write_text(text)
    refused(why, one / f"{name}.personagem.toml")
    assert not (one / f"{name}.png").exists() and not (one / f"{name}.quadros.toml").exists(), f"{name}: a receita recusada gravou alguma coisa"
refused("solta.ora: cabeca, lisa/cima/1: solta", "--conferir", one / "solta.ora")
(one / "misturada.ora").write_bytes(ora(["corpo/magro/baixo/1"], group='composite-op="svg:multiply"'))
refused("corpo/magro/baixo/1: usa a mistura svg:multiply", "--conferir", one / "misturada.ora")
(one / "escape.ora").write_bytes(ora(["corpo/magro/baixo/1"], src="&#27;[2J"))
said = run(tool, "--conferir", one / "escape.ora", code=1)
assert "stack.xml) está estragada" in said and "\x1b" not in said, f"a letra de controle do arquivo chegou ao terminal: {said!r}"
refused("não consegui ler", one / "nao-existe.personagem.toml")
refused("só são lidas do .ora", "--conferir", one / "ruiva.png")
refused("o nome dela acaba em .png", one / "ruiva.personagem.toml", one / "saida" / "folha.jpg")
for wrong in ((), ("--conferir",), ("--nada", "x"), ("a", "b", "c")):
    assert "uso: personagem" in run(tool, *wrong, code=2)
print("a folha e as animações saem iguais em duas voltas e iguais às montadas na memória; cinco receitas e cinco arquivos com defeito recusados com o motivo")
