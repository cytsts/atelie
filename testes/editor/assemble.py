# SPDX-License-Identifier: MIT
"""Montar a cena no editor, como quem usa: clica numa parede, arrasta a seta dela, solta perto do ponto de encaixe da outra e confere, na cena
gravada, que ficou grudada no lugar exato. Depois gira pelo arco, escreve um número, desfaz, refaz e mexe a câmera. Primeiro sem janela, com roteiros
escritos, e depois numa tela virtual, com o mouse e o teclado. Uso: assemble.py <atelie_editor_window> <atelie_compare> <pasta>"""
import base64, json, math, re, shutil, struct, subprocess, sys, tomllib, zlib
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "motor"))
from virtual_screen import Program, Screen
from hand import Hand

program, compare = sys.argv[1:3]
folder = Path(sys.argv[3]).resolve() / "editor-montar"
shutil.rmtree(folder, ignore_errors=True)
folder.mkdir(parents=True)
kept, size = folder / "arrumacao", ("--tela", "960x540")
STUCK = "2.25 0.25 1.625"                                    # onde a parede solta fica quando gruda na outra: a ponta leste dela na ponta oeste da outra


def wall_model(path):
    """Uma parede de 4 m por 3 m, com 20 cm de espessura, em glTF, onde o y é para cima: quatro pontos por face, virados para fora."""
    half, points, order = (2, 1.5, .1), [], []
    for axis in range(3):
        for side in (1, -1):
            u, v, first = (axis + 1) % 3, (axis + 2) % 3, len(points)
            for s, t in ((-1, -1), (1, -1), (1, 1), (-1, 1))[::side]:
                corner = [0, 0, 0]
                corner[axis], corner[u], corner[v] = side * half[axis], s * half[u], t * half[v]
                points.append(corner)
            order += [first, first + 1, first + 2, first, first + 2, first + 3]
    data = struct.pack("<72f36H", *(n for corner in points for n in corner), *order)
    model = {
        "asset": {"version": "2.0"}, "buffers": [{"byteLength": len(data), "uri": "data:application/octet-stream;base64," + base64.b64encode(data).decode()}],
        "bufferViews": [{"buffer": 0, "byteLength": 288}, {"buffer": 0, "byteOffset": 288, "byteLength": 72}],
        "accessors": [{"bufferView": 0, "componentType": 5126, "type": "VEC3", "count": 24}, {"bufferView": 1, "componentType": 5123, "type": "SCALAR", "count": 36}],
        "materials": [{"pbrMetallicRoughness": {"baseColorFactor": [.55, .35, .25, 1], "metallicFactor": 0}}],
        "meshes": [{"primitives": [{"attributes": {"POSITION": 0}, "indices": 1, "material": 0}]}], "nodes": [{"mesh": 0}]}
    path.write_text(json.dumps(model))


def street(name):
    """Uma cena nova: duas paredes de 4 m, cada uma com um ponto de encaixe em cada ponta. A solta é uma caixa; a outra, fora da grade, é um modelo."""
    (folder / name).mkdir()
    wall_model(folder / name / "parede.gltf")
    ends = 'encaixe.leste = [2, 0, 0, 1, 0, 0]\nencaixe.oeste = [-2, 0, 0, -1, 0, 0]\n'
    (folder / name / "rua.cena.toml").write_text(
        '[cena]\nformato = 1\ntipo = "3d"\nnome = "Rua de prova"\n\n'
        f'[a]\nnome = "Parede solta"\nlugar.em = [0, 0, 1.5]\ncolisao.medida = [4, 0.2, 3]\n{ends}\n'
        f'[b]\nnome = "Parede de modelo"\nlugar.em = [6.25, 0.25, 1.625]\nmalha.arquivo = "parede.gltf"\n{ends}')
    return folder / name / "rua.cena.toml"


def stored(scene, piece="a"):
    return tomllib.loads(scene.read_text())[piece].get("lugar", {})


def last(lines, which):
    return next((line for line in reversed(lines) if line.startswith(which + " ")), "")


def spot(lines, which, after=None):
    """Onde o programa disse que uma coisa aparece, em pontos da janela."""
    words = last(lines, which)[len(which):].split()
    at = words.index(after) + 1 if after else 0
    return int(words[at]), int(words[at + 1])


def along(start, towards, far):
    """O ponto a `far` pontos de `start`, na direção de `towards`."""
    length = math.hypot(towards[0] - start[0], towards[1] - start[1])
    return start[0] + (towards[0] - start[0]) * far / length, start[1] + (towards[1] - start[1]) * far / length


class Script:
    """Um roteiro escrito à mão, no formato que --gravar guarda: um quadro por linha, com o dedo e as teclas que estão apertados nele."""
    def __init__(self):
        self.lines = []

    def frame(self, finger=None, keys=()):
        self.lines.append("0.016" + ("" if self.lines else " tela 960 540 4") + (f" dedo 0 {finger[0]:.0f} {finger[1]:.0f}" if finger else "") + "".join(f" tecla {key}" for key in keys))

    def rest(self, frames=2):
        for _ in range(frames):
            self.frame()

    def tap(self, at):
        self.frame(at), self.frame(at), self.rest()

    def drag(self, start, end, release=True, keys=(), steps=12):
        for i in range(steps + 1):
            self.frame((start[0] + (end[0] - start[0]) * i / steps, start[1] + (end[1] - start[1]) * i / steps), keys)
        self.rest() if release else None

    def press(self, *keys):
        """As teclas de antes continuam apertadas enquanto a última desce: Ctrl e depois S."""
        self.frame(keys=keys[:-1]) if len(keys) > 1 else None
        self.frame(keys=keys), self.rest()

    def run(self, name, scene):
        """Repete o roteiro sem janela; devolve o que o programa contou, e deixa a foto do fim."""
        (folder / f"{name}.txt").write_text("atelie-momentos 1\n" + "\n".join(self.lines) + "\n")
        done = subprocess.run([program, "--sem-janela", *size, scene, folder / f"{name}.png", folder / f"{name}.txt"], capture_output=True, text=True, timeout=60)
        assert done.returncode == 0 and (folder / f"{name}.png").is_file(), f"{name}: {done.stdout[-600:]}{done.stderr[-600:]}"
        return done.stdout.splitlines()


def changed(a, b):
    done = subprocess.run([compare, folder / f"{a}.png", folder / f"{b}.png"], capture_output=True, text=True)
    assert done.returncode in (0, 1), done.stderr
    found = re.search(r"([\d.]+)%", done.stdout)
    return float(found[1]) if found else 0


def colour(name, at):
    """A cor de um ponto da foto. O PNG é lido à mão: cada linha diz como foi guardada, a partir da de cima e do ponto à esquerda."""
    data, parts, i = (folder / f"{name}.png").read_bytes(), {}, 8
    while i < len(data):
        length, kind = struct.unpack(">I4s", data[i:i + 8])
        parts[kind] = parts.get(kind, b"") + data[i + 8:i + 8 + length]
        i += length + 12
    width, _, depth, kind = struct.unpack(">IIBB", parts[b"IHDR"][:10])
    assert depth == 8 and kind in (2, 6), "a foto não é um PNG de 8 bits por cor"
    size = 3 if kind == 2 else 4
    raw, stride, above = zlib.decompress(parts[b"IDAT"]), width * size + 1, bytearray(width * size)
    for y in range(at[1] + 1):
        how, row = raw[y * stride], bytearray(raw[y * stride + 1:(y + 1) * stride])
        for x in range(len(row) if how else 0):
            a, b, c = row[x - size] if x >= size else 0, above[x], above[x - size] if x >= size else 0
            nearest = a if abs(b - c) <= abs(a - c) and abs(b - c) <= abs(a + b - 2 * c) else b if abs(a - c) <= abs(a + b - 2 * c) else c
            row[x] = (row[x] + (0, a, b, (a + b) // 2, nearest)[how]) & 255
        above = row
    return tuple(above[at[0] * size:at[0] * size + 3])


def apart(one, other):
    return sum(abs(a - b) for a, b in zip(one, other))


# ---- sem janela: os mesmos gestos, de roteiros escritos ----
scene = street("roteiro")
untouched = scene.read_text()
still = Script()
still.rest(3)
seen = still.run("aberta", scene)
assert last(seen, "escolhida") == "escolhida -" and last(seen, "peça a").endswith("caixa") and last(seen, "peça b").endswith("malha"), seen
wall, other = spot(seen, "peça a"), spot(seen, "peça b")

choose = Script()
choose.tap(wall)
seen = choose.run("escolhida", scene)
assert last(seen, "escolhida") == "escolhida a", "o clique em cima da parede não a escolheu"
grab, metre = spot(seen, "alça mover-x"), float(last(seen, "metro").split()[1])
arc, arc_end = spot(seen, "alça girar-z"), spot(seen, "alça girar-z", "fim")
near = along(grab, spot(seen, "alça mover-x", "ponta"), 2.25 * metre)
field = spot(seen, "campo em 1")
assert changed("aberta", "escolhida") > .05, "a foto não mostra qual é a peça escolhida"

model = Script()
model.tap(other)
assert last(model.run("a-de-modelo", scene), "escolhida") == "escolhida b", "o clique em cima do modelo não o escolheu"

carry = Script()
carry.tap(wall), carry.drag(grab, near, release=False)
seen = carry.run("arrastando", scene)
assert last(seen, "gruda") == "gruda b oeste" and last(seen, "lugar a") == "lugar a " + STUCK, f"perto do ponto de encaixe, a parede não grudou: {seen[-12:]}"
assert last(seen, "mudanças") == "mudanças 0", "antes de soltar, a cena já tinha mudado"

drop = Script()
drop.tap(wall), drop.drag(grab, near), drop.press("K_LCTRL", "K_S")
seen = drop.run("grudada", scene)
assert last(seen, "lugar a") == "lugar a " + STUCK and last(seen, "gruda") == "gruda -" and last(seen, "mudanças") == "mudanças 1", seen[-12:]
assert last(seen, "aviso") == "aviso Gravada em rua.cena.toml.", last(seen, "aviso")
assert stored(scene) == {"em": [2.25, .25, 1.625]}, f"a cena gravada não tem a parede grudada no lugar exato: {stored(scene)}"
assert stored(scene, "b") == {"em": [6.25, .25, 1.625]} and scene.read_text().count("encaixe.") == 4, "gravar mexeu no que não era da parede solta"
assert changed("escolhida", "grudada") > .5, "a foto não mostra a parede no lugar novo"
assert apart(colour("aberta", other), colour("aberta", wall)) > 25, "a parede de modelo saiu da cor da caixa, e não do material dela"
assert apart(colour("aberta", wall), colour("grudada", wall)) > 30, "onde a parede solta estava, a foto mostra o mesmo depois que ela saiu: a caixa não é desenhada"
scene.write_text(untouched)

loose = Script()
loose.tap(wall), loose.drag(grab, near, keys=("K_LCTRL",)), loose.press("K_LCTRL", "K_S")
seen = loose.run("solta-da-grade", scene)
free = stored(scene)["em"]
assert 1.9 < free[0] < 2.6 and free[0] not in (2, 2.25, 2.5) and free[1:] == [0, 1.5], f"com Ctrl, a parede devia ficar onde o ponteiro a deixou: {free}"
scene.write_text(untouched)

undo = Script()
undo.tap(wall), undo.drag(grab, near), undo.press("K_LCTRL", "K_Z")
seen = undo.run("desfeita", scene)
assert last(seen, "lugar a") == "lugar a 0 0 1.5" and last(seen, "mudanças") == "mudanças 2" and last(seen, "aviso") == "aviso Desfeito.", seen[-12:]
assert changed("escolhida", "desfeita") < changed("escolhida", "grudada") / 4, "a foto da cena desfeita não voltou a ser a de antes"

number = Script()
number.tap(wall), number.tap(field), number.press("K_3"), number.press("K_COMMA"), number.press("K_5"), number.press("K_ENTER"), number.press("K_LCTRL", "K_S")
seen = number.run("por-numero", scene)
assert last(seen, "lugar a") == "lugar a 0 3.5 1.5" and last(seen, "escreve") == "escreve -" and stored(scene) == {"em": [0, 3.5, 1.5]}, f"o número escrito no campo não foi para a cena: {seen[-12:]}"
scene.write_text(untouched)

# Campo aberto sem nada escrito: Tab passa ao seguinte e Enter fecha, com o valor de antes e sem aviso.
blank = Script()
blank.tap(wall), blank.tap(field), blank.press("K_TAB")
seen = blank.run("campo-vazio-tab", scene)
assert last(seen, "escreve") == "escreve em 2 []" and last(seen, "aviso") == "aviso -", f"Tab num campo vazio devia só passar ao seguinte: {seen[-6:]}"
blank.press("K_ENTER"), blank.press("K_LCTRL", "K_S")
seen = blank.run("campo-vazio", scene)
assert last(seen, "escreve") == "escreve -" and last(seen, "lugar a") == "lugar a 0 0 1.5" and last(seen, "mudanças") == "mudanças 0", f"Enter num campo vazio devia fechar sem mudar nada: {seen[-6:]}"
assert stored(scene) == {"em": [0, 0, 1.5]}, f"campo vazio mudou o valor: {stored(scene)}"
scene.write_text(untouched)

# Com um campo aberto, Ctrl+S grava a cena como está, e Ctrl+Z desfaz o último passo e fecha o campo, sem usar o que se escreveu nele.
busy = Script()
busy.tap(wall), busy.drag(grab, near), busy.tap(field), busy.press("K_7"), busy.press("K_LCTRL", "K_S")
seen = busy.run("campo-aberto-grava", scene)
assert last(seen, "aviso") == "aviso Gravada em rua.cena.toml." and last(seen, "escreve") == "escreve em 1 [7]", f"com o campo aberto, Ctrl+S devia gravar e deixar o campo como está: {seen[-6:]}"
assert stored(scene) == {"em": [2.25, .25, 1.625]}, f"gravou o que ainda estava só no campo, ou não gravou o arrasto: {stored(scene)}"
scene.write_text(untouched)                                # cada roteiro recomeça da cena de antes, e este gravou
busy.press("K_LCTRL", "K_Z")
seen = busy.run("campo-aberto-desfaz", scene)
assert last(seen, "aviso") == "aviso Desfeito." and last(seen, "escreve") == "escreve -" and last(seen, "lugar a") == "lugar a 0 0 1.5" and last(seen, "mudanças") == "mudanças 2", f"com o campo aberto, Ctrl+Z devia desfazer o arrasto e fechar o campo: {seen[-6:]}"
scene.write_text(untouched)
busy.press("K_LCTRL", "K_LSHIFT", "K_Z")
seen = busy.run("campo-aberto-refaz", scene)
assert last(seen, "lugar a") == "lugar a " + STUCK and last(seen, "mudanças") == "mudanças 3", f"e Ctrl+Shift+Z refaz: {seen[-6:]}"
scene.write_text(untouched)

# Solta onde o comando recusa, a peça volta e o aviso diz por quê. A parede já deu cem voltas, o limite do giro: para um dos lados não há mais como girar.
scene.write_text(untouched.replace('[a]\n', '[a]\nlugar.giro = [0, 0, 36000]\n'))
told = []
for name, (start, end) in (("gira-para-la", (arc, arc_end)), ("gira-para-ca", (arc_end, arc))):
    turn = Script()
    turn.tap(wall), turn.drag(start, end)
    told.append(turn.run(name, scene))
refused = [seen for seen in told if "passa do limite" in last(seen, "aviso")]
assert len(refused) == 1, f"de um lado o giro passa do limite, e o aviso tem de dizer: {[last(seen, 'aviso') for seen in told]}"
assert last(refused[0], "aviso").startswith("aviso girar: giro: 360") and last(refused[0], "giro") == "giro 0 0 36000" and last(refused[0], "mudanças") == "mudanças 0", refused[0][-12:]
assert sorted(last(seen, "mudanças") for seen in told) == ["mudanças 0", "mudanças 1"], "para o outro lado, o giro devia entrar"
scene.write_text(untouched)
print("sem janela: o clique escolhe, a seta leva até o ponto de encaixe, a cena gravada tem o lugar exato, e Ctrl, desfazer e número valem")

# ---- na tela virtual, com o mouse e o teclado ----
scene = street("janela")
untouched = scene.read_text()
with Screen() as t:
    def chord(*keys):
        for key in keys[:-1]:
            t.key(key, True)
        t.tap(keys[-1])
        for key in reversed(keys[:-1]):
            t.key(key, False)

    p = Program(program, t, *size, "--arrumacao", kept, scene, "--foto", folder / "janela.png")
    p.expect(lambda: "PRONTO" in p.said(), "o editor abriu a cena", 20)
    hand = Hand(t, p)
    assert spot(p.said(), "peça a") == wall and spot(p.said(), "peça b") == other, "a janela não mostra a cena no mesmo lugar que a foto sem janela"

    hand.to(*wall), t.button(1)
    p.expect(lambda: p.last("escolhida") == "escolhida a", "um clique na parede a escolhe")
    hand.to(*other), t.button(1)
    p.expect(lambda: p.last("escolhida") == "escolhida b", "um clique no modelo troca a escolha")
    view = [int(v) for v in p.last("painel vista").split()[2:6]]
    hand.to(view[0] + 40, view[1] + 70), t.button(1)
    p.expect(lambda: p.last("escolhida") == "escolhida -", "um clique no vazio larga a escolha")
    hand.to(*wall), t.button(1)
    p.expect(lambda: p.last("escolhida") == "escolhida a" and p.last("alça mover-x"), "escolhida de novo, a parede mostra as alças")

    grab, tip = spot(p.said(), "alça mover-x"), spot(p.said(), "alça mover-x", "ponta")
    hand.to(*grab), t.hold(1, True)
    for step in range(1, 120):                             # vai pela seta, de quatro em quatro pontos, até a parede grudar
        hand.to(*along(grab, tip, 4 * step))
        if p.last("gruda") == "gruda b oeste":
            break
    p.expect(lambda: p.last("gruda") == "gruda b oeste" and p.last("lugar a") == "lugar a " + STUCK, "arrastada pela seta até perto da outra, a parede gruda no ponto de encaixe")
    assert p.last("mudanças") == "mudanças 0", "antes de soltar, a cena já tinha mudado"
    hand.drop()
    p.expect(lambda: p.last("gruda") == "gruda -" and p.last("lugar a") == "lugar a " + STUCK and p.last("mudanças") == "mudanças 1", "solta ali, fica grudada")
    chord("Control_L", "s")
    p.expect(lambda: p.last("aviso") == "aviso Gravada em rua.cena.toml.", "Ctrl+S grava a cena")
    assert stored(scene) == {"em": [2.25, .25, 1.625]}, f"a cena gravada não tem a parede grudada no lugar exato: {stored(scene)}"

    chord("Control_L", "z")
    p.expect(lambda: p.last("lugar a") == "lugar a 0 0 1.5" and p.last("mudanças") == "mudanças 2", "Ctrl+Z a devolve para onde estava")
    chord("Control_L", "Shift_L", "z")
    p.expect(lambda: p.last("lugar a") == "lugar a " + STUCK and p.last("mudanças") == "mudanças 3", "e Ctrl+Shift+Z a gruda de novo")

    hand.carry(spot(p.said(), "alça girar-z"), spot(p.said(), "alça girar-z", "fim"))
    p.expect(lambda: p.last("giro") not in ("", "giro 0 0 0"), "arrastada pelo arco, a parede gira")
    hand.drop()
    turn = [float(v) for v in p.last("giro").split()[1:]]
    assert turn[:2] == [0, 0] and turn[2] != 0 and turn[2] % 15 == 0, f"o giro pelo arco devia ser só em z, de 15 em 15 graus: {turn}"
    p.expect(lambda: p.last("mudanças") == "mudanças 4" and p.last("lugar a") == "lugar a " + STUCK, "e girar não a tira do lugar")
    chord("Control_L", "z")
    p.expect(lambda: p.last("giro") == "giro 0 0 0", "o giro também se desfaz")

    hand.to(*spot(p.said(), "campo em 1")), t.button(1)
    p.expect(lambda: p.last("escreve") == "escreve em 1 []", "um clique no número abre o campo")
    t.tap("minus"), t.tap("Return")
    p.expect(lambda: "não é um número" in p.last("aviso") and p.last("escreve") == "escreve em 1 [-]", "o que não é número é recusado, com o motivo, e o campo continua aberto")
    t.tap("BackSpace"), t.tap("3"), t.tap("comma"), t.tap("5")
    p.expect(lambda: p.last("escreve") == "escreve em 1 [3,5]", "o que se bate aparece no campo")
    t.tap("Return")
    p.expect(lambda: p.last("lugar a") == "lugar a 2.25 3.5 1.625" and p.last("escreve") == "escreve -", "com Enter, o número vai para a cena")
    chord("Control_L", "z")
    p.expect(lambda: p.last("lugar a") == "lugar a " + STUCK, "e também se desfaz")

    def camera():
        words = p.last("câmera").split()
        return [float(v) for v in words[1:4] + words[5:8]]

    before, changes = camera(), p.last("mudanças")
    hand.to(view[0] + 40, view[1] + 70), t.button(4)
    p.expect(lambda: camera()[2] < before[2], "a roda do mouse aproxima")
    hand.carry((view[0] + 40, view[1] + 70), (view[0] + 100, view[1] + 90)), hand.drop()
    p.expect(lambda: camera()[0] != before[0] and camera()[1] != before[1] and camera()[3:] == before[3:], "arrastar no vazio gira a câmera em volta do mesmo ponto")
    turned = camera()
    t.key("Shift_L", True), hand.carry((view[0] + 40, view[1] + 70), (view[0] + 90, view[1] + 70)), hand.drop(), t.key("Shift_L", False)
    p.expect(lambda: camera()[3:] != turned[3:] and camera()[:2] == turned[:2], "com Shift, o arrasto anda com ela")
    walked = camera()
    t.key("w", True), p.expect(lambda: camera()[3:] != walked[3:], "W anda para a frente"), t.key("w", False)
    assert p.last("mudanças") == changes and p.last("escolhida") == "escolhida a", "mexer a câmera mudou a cena, ou largou a escolha"

    t.tap("F10")
    p.ends_well()
    assert stored(scene) == {"em": [2.25, .25, 1.625]}, "fechar gravou a cena sem ninguém pedir"

    # A foto da janela é a mesma de quem repete o roteiro sem ela.
    scene.write_text(untouched)
    p = Program(program, t, *size, scene, "--foto", folder / "na-janela.png")
    p.expect(lambda: "PRONTO" in p.said(), "o editor abriu de novo", 20)
    t.focus(), hand.to(*wall), t.button(1)
    p.expect(lambda: p.last("escolhida") == "escolhida a", "a parede foi escolhida")
    t.tap("F10")
    p.ends_well()

assert scene.read_text() == untouched, "só de abrir e escolher, a cena foi gravada"
choose.run("fora-da-janela", scene)
assert changed("na-janela", "fora-da-janela") == 0, "a janela não mostra o mesmo que a foto sem janela"
assert changed("janela", "na-janela") > 1, "a foto do fim, com a parede grudada e a câmera mexida, é quase a do começo"
print("as fotos conferem: a janela mostra o mesmo que a repetição sem ela")
