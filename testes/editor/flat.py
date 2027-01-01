# SPDX-License-Identifier: MIT
"""A cena 2D na vista do editor, numa tela virtual: cada gesto com o mouse e o teclado, e o desfazer até o arquivo voltar igual, byte a byte.
Uso: flat.py <atelie_editor_window> <pasta>"""
import shutil, sys, time, tomllib
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "motor"))
from virtual_screen import Program, Screen
from hand import Hand
from picture import color, read_png, write_png

program, folder = sys.argv[1], Path(sys.argv[2]).resolve() / "editor-plana"
shutil.rmtree(folder, ignore_errors=True)
for name in ("arte", "mapas", "cenas"):
    (folder / name).mkdir(parents=True)
RED, BLUE, scene = (230, 40, 40), (40, 60, 230), folder / "cenas" / "rua.cena.toml"
write_png(folder / "arte" / "folha.png", [[color(y // 16 * 16 + x // 16) for x in range(256)] for y in range(96)])
write_png(folder / "arte" / "caixa.png", [[RED] * 32 for _ in range(32)])
(folder / "projeto.toml").write_text('[projeto]\nformato = 1\nnome = "Prova"\ncena = "cenas/rua.cena.toml"\npontos_por_metro = 16\njanela = [320, 240]\n')
(folder / "mapas" / "chao.mapa.toml").write_text('[mapa]\nformato = 1\nfolha.arquivo = "arte/folha.png"\nfolha.azulejo = [16, 16]\nfolha.colunas = 16\n\n[camada.chao]\nordem = -1\n' + "".join(f"y{y}.x0 = {[3] * 16}\n" for y in range(12)))
scene.write_text('[cena]\nformato = 1\ntipo = "2d"\n\n[caixa]\nnome = "Caixa"\nimagem.arquivo = "arte/caixa.png"\nlugar.em = [64, 96]\n\n[camera]\nnome = "Câmera"\ncamera.altura = 240\nlugar.em = [128, 96]\n\n'
                 '[mapa]\nnome = "Chão"\nmapa.arquivo = "mapas/chao.mapa.toml"\n\n[porta]\nnome = "Porta"\nevento.nome = "passagem"\nevento.tamanho = [16, 32]\nlugar.em = [192, 64]\n')

with Screen() as t:
    def chord(*keys):
        for key in keys[:-1]:
            t.key(key, True)
        t.tap(keys[-1])
        for key in reversed(keys[:-1]):
            t.key(key, False)

    p = Program(program, t, "--tela", "1200x760", scene, "--foto", folder / "janela.png", "--limite", "220")
    p.expect(lambda: "PRONTO" in p.said(), "o editor abriu a cena 2D", 20)
    hand = Hand(t, p)
    where = lambda which: tuple(int(v) for v in p.last(which + " ")[len(which):].split()[:2])
    steps = lambda: p.last("passos ")[7:]
    chosen = lambda: p.last("escolhida ")[10:]
    zoom = lambda: float(p.last("plana zoom ").split()[-1])
    click = lambda at: (hand.to(*at), t.button(1))

    def stored(piece="caixa"):
        chord("Control_L", "s")
        p.expect(lambda: p.last("aviso ") == "aviso Gravada em rua.cena.toml.", "gravou")
        return tomllib.loads(scene.read_text())[piece]["lugar"]

    assert p.last("plana defeitos ") == "plana defeitos -" and zoom() == 1, p.said()[-20:]
    stored()
    begin = scene.read_bytes()

    click(where("plana peça caixa"))
    p.expect(lambda: chosen() == "caixa", "o clique escolhe a que se vê por cima")
    click(where("plana marca porta"))
    p.expect(lambda: chosen() == "porta", "a peça sem imagem se escolhe pela marca")
    x, y = where("plana peça caixa")
    click((x + 60, y + 30))
    p.expect(lambda: chosen() == "mapa", "e o chão, pelo azulejo")

    click((x, y)), hand.carry((x, y), (x + 35, y - 18)), hand.drop()
    p.expect(lambda: steps() == "1 0", "arrastar é um passo")
    assert stored() == {"em": [96, 80]}, f"a caixa devia parar na grade de meio azulejo: {stored()}"
    x, y = where("plana peça caixa")
    t.key("Control_L", True), hand.carry((x, y), (x + 21, y + 13)), hand.drop(), t.key("Control_L", False)
    p.expect(lambda: steps() == "2 0", "com Ctrl, também")
    assert stored() == {"em": [117, 93]}, f"com Ctrl, a caixa devia ficar onde o ponteiro a deixou: {stored()}"
    knob, (x, y) = where("plana girar"), where("plana lugar")
    hand.carry(knob, (x + 60, y + 2)), hand.drop()
    p.expect(lambda: steps() == "3 0", "o botão redondo gira")
    assert stored()["giro"] == 90, stored()
    chord("Control_L", "d")
    p.expect(lambda: steps() == "4 0" and chosen() != "caixa", "Ctrl+D duplica, e a cópia fica escolhida")
    click(where("campo em 0")), t.tap("7"), t.tap("Return")
    p.expect(lambda: steps() == "5 0", "o número também se escreve")
    click(where("oferta Vazia")), click((where("plana quadro")[0] + 40, where("plana quadro")[1] + 40))
    p.expect(lambda: steps() == "6 0", "e se cria onde se clica")
    t.tap("Delete")
    p.expect(lambda: steps() == "7 0" and chosen() == "-", "Delete apaga")

    # A câmera não mexe na cena.
    place, before = where("plana peça caixa"), zoom()
    hand.to(*place), t.button(4)
    p.expect(lambda: zoom() > before, "a roda aproxima")
    assert max(abs(a - b) for a, b in zip(where("plana peça caixa"), place)) <= 1, "e o que está sob o ponteiro não sai dele"
    place = where("plana peça caixa")
    hand.to(*place), t.hold(2, True), hand.to(place[0] + 50, place[1] + 20), t.hold(2, False)
    p.expect(lambda: where("plana peça caixa") == (place[0] + 50, place[1] + 20), "o botão do meio anda com a vista")
    t.key("Shift_L", True), hand.carry((place[0] + 50, place[1] + 20), (place[0], place[1])), hand.drop(), t.key("Shift_L", False)
    p.expect(lambda: where("plana peça caixa") == place, "Shift e arrastar, também, mesmo em cima da peça")
    t.key("d", True), p.expect(lambda: where("plana peça caixa")[0] < place[0], "D anda para a direita"), t.key("d", False)
    t.tap("f"), p.expect(lambda: zoom() != before, "F enquadra"), t.tap("c")
    p.expect(lambda: zoom() == 1, "C volta à câmera do jogo")
    assert steps() == "7 0", "mexer a câmera virou passo"

    for left in range(6, -1, -1):
        chord("Control_L", "z")
        p.expect(lambda: steps() == f"{left} {7 - left}", f"desfaz: faltam {left}")
    stored()
    assert scene.read_bytes() == begin, "desfeito tudo, o arquivo não voltou igual"
    chord("Control_L", "Shift_L", "z")
    p.expect(lambda: steps() == "1 6", "e refaz"), chord("Control_L", "z")

    middle, mark = where("plana peça caixa"), where("plana quadro")
    write_png(folder / "arte" / "caixa.png", [[BLUE] * 32 for _ in range(32)])
    time.sleep(1.5)                                         # a vista olha os arquivos de meio em meio segundo
    click((middle[0] + 60, middle[1] + 30)), t.tap("F10")
    p.ends_well()
    photo = read_png(folder / "janela.png")
    assert photo[middle[1] + 5][middle[0] + 5] == BLUE and photo[middle[1] + 30][middle[0] + 60] == color(3), "a foto não mostra a caixa, como outro programa a deixou, e o chão"
print("a cena 2D se monta na vista, e desfeita volta igual")
