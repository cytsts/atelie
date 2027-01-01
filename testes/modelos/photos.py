# SPDX-License-Identifier: MIT
"""Mil colunas com as versões de longe: a foto é quase a mesma de quando cada cópia vai inteira, com muito menos triângulos.
Um modelo e uma cena de arquivo aparecem com a cor e no lugar que dizem. E o boneco: a pele que a placa dobra sai igual à dobrada na conta,
os movimentos se misturam e os pés assentam na rampa. Uso: photos.py <modelos> <atelie_compare> <pasta> [--soltos]"""
import base64, json, re, struct, subprocess, sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "motor"))
from virtual_screen import Screen

program, compare, folder = sys.argv[1], sys.argv[2], Path(sys.argv[3])


def shoot(name, *options, how="--sem-janela", environment=None, level=None):
    photo = folder / f"modelos-{name}.png"
    photo.unlink(missing_ok=True)
    flags = [o for o in options if str(o).startswith("--")]
    done = subprocess.run([program, how, *flags, photo, *options[len(flags):], "--tela", "960x540", *(["--nivel", level] if level else [])], timeout=150, env=environment, capture_output=True, text=True)
    assert done.returncode == 0 and photo.is_file(), f"{name}: {done.stdout[-600:]}{done.stderr[-600:]}"
    return done.stdout


def compared(*names):
    done = subprocess.run([compare, *(folder / f"modelos-{name}.png" for name in names)], capture_output=True, text=True)
    assert done.returncode in (0, 1), done.stderr
    return done.stdout


def changed(*names):
    found = re.search(r"([\d.]+)%", compared(*names))
    return float(found[1]) if found else 0


def counted(text, line):
    """De uma linha do que o programa conta: cópias à vista, milhões de triângulos e desenhos."""
    return [float(n) for n in re.search(rf"^{line} .*?([\d]+) à vista, ([\d.]+) milhões de triângulos, (\d+) desenhos", text, re.M).groups()]


def square(name, color, two_sided=True):
    """Um quadrado em pé, sem imagem nenhuma: a cor vem só do material."""
    data = struct.pack("<12f6H", -1, -1, 0, 1, -1, 0, 1, 1, 0, -1, 1, 0, 0, 1, 2, 0, 2, 3)
    model = {
        "asset": {"version": "2.0"}, "buffers": [{"byteLength": len(data), "uri": "data:application/octet-stream;base64," + base64.b64encode(data).decode()}],
        "bufferViews": [{"buffer": 0, "byteLength": 48}, {"buffer": 0, "byteOffset": 48, "byteLength": 12}],
        "accessors": [{"bufferView": 0, "componentType": 5126, "type": "VEC3", "count": 4}, {"bufferView": 1, "componentType": 5123, "type": "SCALAR", "count": 6}],
        "materials": [{"doubleSided": two_sided, "pbrMetallicRoughness": {"baseColorFactor": [*color, 1], "metallicFactor": 0}}],
        "meshes": [{"primitives": [{"attributes": {"POSITION": 0}, "indices": 1, "material": 0}]}], "nodes": [{"mesh": 0}]}
    (folder / name).write_text(json.dumps(model))
    return folder / name


def thousand():
    said = shoot("colunas")
    shoot("colunas-de-novo"), shoot("colunas-inteiras", "--inteiras"), shoot("colunas-versoes", "--versoes")
    said_covered = shoot("colunas-tapadas", "--tapadas")    # o processador escolhe, e o que está tapado também é desenhado
    covered, covered_whole = counted(said_covered, "com as versões de longe")[0], counted(said_covered, "sem elas")[0]
    every, *_ = counted(shoot("colunas-todas", "--todas"), "com as versões de longe")
    seen, light, draws = counted(said, "com as versões de longe")
    seen_whole, heavy, draws_whole = counted(said, "sem elas")
    assert changed("colunas", "colunas-de-novo") == 0, "duas voltas deram fotos diferentes"
    assert covered == covered_whole > 1000, f"era para haver mais de mil cópias à vista, e as mesmas nos dois jeitos: {covered:.0f} e {covered_whole:.0f}"
    assert every > covered + 100 and changed("colunas", "colunas-todas") == 0, "uma cópia que aparecia foi pulada, ou nenhuma foi"
    assert 0 < seen < covered and 0 < seen_whole < covered and changed("colunas", "colunas-tapadas") == 0, f"a placa deixou de fora uma cópia que aparecia, ou nenhuma das tapadas: {seen:.0f} de {covered:.0f}"
    assert light * 10 < heavy and draws < 200, f"as versões de longe pouparam pouco: {light} de {heavy} milhões de triângulos, em {draws:.0f} desenhos"
    apart = float(re.search(r"em média ([\d.]+)", compared("colunas", "colunas-inteiras"))[1])
    painted = float(re.search(r"em média ([\d.]+)", compared("colunas", "colunas-versoes"))[1])
    assert 0 < apart < 1.6, f"com as versões de longe a foto mudou demais, ou nada: {apart} de 255, em média"
    assert painted > 10, "pintar cada versão de uma cor não mudou a foto"
    print(f"{covered:.0f} cópias à vista, {seen:.0f} sem as tapadas: {light} milhões de triângulos em vez de {heavy}, e a foto muda {apart} de 255 em média")


def walker():
    def soles(text):
        return [float(n) for n in re.findall(r"sola a (-?[\d.]+) mm do chão", text)]

    def weight(text, name):
        found = re.search(rf"\b{name} com peso ([\d.]+)", text)
        return float(found[1]) if found else 0

    def apart(*names):
        """O ponto que mais mudou, de 0 a 255, e a média de todos."""
        found = re.search(r"até (\d+) de 255.*em média ([\d.]+)", compared(*names))
        return (int(found[1]), float(found[2])) if found else (0, 0)

    still, loose = shoot("boneco", "--boneco"), shoot("boneco-sem-pe", "--boneco", "--sem-pe")
    planted, floating = soles(still), soles(loose)
    assert len(planted) == 2 and max(abs(d) for d in planted) < 1, f"parado, era para as duas solas encostarem na rampa: {planted} mm"
    assert len(floating) == 2 and max(floating) > 15 and min(floating) < -15, f"sem assentar, era para um pé ficar no ar e o outro afundar: {floating} mm"
    assert apart("boneco", "boneco-sem-pe")[1] > .02, "assentar os pés não mudou a foto"
    assert weight(still, "parado") == 1 and weight(still, "andar") == 0, "no começo ele está parado: " + still
    passing = shoot("boneco-passagem", "--boneco", "--tempo=1.2")
    assert .4 < weight(passing, "andar") < .6 and abs(weight(passing, "andar") + weight(passing, "parado") - 1) < .01, "no meio da passagem os dois movimentos se misturam: " + passing
    walking = shoot("boneco-andando", "--boneco", "--tempo=2.3")
    assert weight(walking, "andar") == 1 and weight(walking, "parado") == 0, "acabada a passagem, só anda: " + walking
    assert apart("boneco", "boneco-passagem")[1] > .02 and apart("boneco-passagem", "boneco-andando")[1] > .02, "o boneco não se mexeu de um instante para outro"
    shoot("boneco-de-novo", "--boneco", "--tempo=2.3"), shoot("boneco-na-conta", "--boneco", "--tempo=2.3", "--na-conta")
    assert changed("boneco-andando", "boneco-de-novo") == 0, "o mesmo instante deu duas fotos diferentes"
    shoot("boneco-tapadas", "--boneco", "--tempo=2.3", "--tapadas")  # o processador escolhe tudo; na de cima, a placa escolhe a rampa e ele o boneco
    assert changed("boneco-andando", "boneco-tapadas") == 0, "o boneco não sai igual com a placa escolhendo as outras cópias"
    most, mean = apart("boneco-andando", "boneco-na-conta")
    assert most <= 12 and mean < .02, f"a pele dobrada na placa não é a dobrada na conta: muda até {most} de 255, {mean} em média"
    print(f"boneco: solas a {planted} mm da rampa, e sem assentar a {floating}; a placa e a conta diferem até {most} de 255, {mean} em média")


if "--soltos" not in sys.argv:                              # a placa imitada pelo processador levaria minutos nas colunas
    thousand()
walker()

# Sem imagem nenhuma, a cor do material chega inteira. Já saiu preta: a imagem branca de um ponto só era lida errado.
for name, color in {"claro": (.8, .8, .8), "escuro": (.02, .02, .02), "vermelho": (.8, .02, .02), "verde": (.02, .8, .02)}.items():
    shoot(name, square(f"modelos-{name}.gltf", color))
assert 8 < changed("vermelho", "verde") < 60 and 8 < changed("claro", "escuro") < 60, "a cor do material não aparece no modelo sem imagem"
(folder / "modelos.cena.toml").write_text('[cena]\nformato = 1\ntipo = "3d"\n\n[esquerda]\nlugar.em = [-1.5, 0, 0]\nmalha.arquivo = "modelos-vermelho.gltf"\n\n[direita]\nlugar.em = [1.5, 0, 0]\nmalha.arquivo = "modelos-verde.gltf"\n')
said = shoot("cena", folder / "modelos.cena.toml")
assert said.startswith("2 cópias") and counted(said, "com as versões de longe")[0] == 2, "a cena tem duas peças, e era para as duas aparecerem: " + said

# De um lado só, a peça some de costas. Espelhada, o lado de fora dela troca, e o desenho tem de trocar junto.
square("modelos-de-um-lado.gltf", (.8, .8, .02), False)
for name, place in {"de-frente": "", "de-costas": "lugar.giro = [0, 0, 180]\n", "espelhada": "lugar.escala = -1\n", "espelhada-de-costas": "lugar.giro = [0, 0, 180]\nlugar.escala = -1\n"}.items():
    (folder / "modelos-lado.cena.toml").write_text(f'[cena]\nformato = 1\ntipo = "3d"\n\n[peca]\n{place}malha.arquivo = "modelos-de-um-lado.gltf"\n')
    shoot(name, folder / "modelos-lado.cena.toml")
assert changed("de-frente", "de-costas") > 8, "a peça de um lado só não some de costas"
assert changed("de-costas", "espelhada") == 0 and changed("de-frente", "espelhada-de-costas") < 1 and changed("de-costas", "espelhada-de-costas") > 8, "a peça espelhada ficou do avesso"
with Screen() as t:
    shoot("na-janela", folder / "modelos.cena.toml", how="--ensaio", environment=t.environment)
    assert changed("cena", "na-janela") == 0, "a janela não mostra a mesma cena da foto"
    shoot("boneco-na-janela", "--boneco", "--tempo=2.3", how="--ensaio", environment=t.environment)
    assert changed("boneco-andando", "boneco-na-janela") == 0, "a janela não mostra o mesmo boneco da foto"
shoot("cena-celular", folder / "modelos.cena.toml", level="celular"), shoot("cena-alto", folder / "modelos.cena.toml", level="alto")
assert changed("cena-celular", "cena-alto") > 0, "no nível do celular a cena não ficou menor: a foto é a mesma do alto"
most = float(re.search(r"em média ([\d.]+)", compared("cena-celular", "cena-alto"))[1])  # o comparador recusa fotos de tamanhos diferentes
assert 0 < most < 1.5, f"no celular a cena é menor e ampliada, e era para ficar perto da inteira: muda {most} de 255 em média"
print("modelo sem imagem, cena e janela conferem, e a peça espelhada não vira do avesso")
