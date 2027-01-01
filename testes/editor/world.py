# SPDX-License-Identifier: MIT
"""O que o jogo entende de um mapa, pintado na janela do editor, com o mouse e o teclado, numa tela virtual: o que cada azulejo faz, uma região com
quem aparece nela, uma passagem que chega em outro mapa, escolhido na árvore, o fundo e a volta. Grava e confere o arquivo; desfaz tudo, e ele volta
igual ao do começo. Por fim, a foto mostra o lado fechado e o mapa que se repete. Uso: world.py <atelie_editor_window> <pasta>"""
import shutil, sys, tomllib
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "motor"))
from virtual_screen import Program, Screen
from hand import Hand
from picture import color, read_png, write_png

program, folder = sys.argv[1], Path(sys.argv[2]).resolve() / "editor-mundo"
shutil.rmtree(folder, ignore_errors=True)
(folder / "arte").mkdir(parents=True)
fase, casa, kept, size = folder / "fase.mapa.toml", folder / "casa.mapa.toml", folder / "arrumacao", ("--tela", "1280x720")
WIDE, TALL = 12, 8

for name, shift in ("folha", 0), ("casa", 32):             # duas folhas: abrir o outro mapa traz a dele
    write_png(folder / "arte" / f"{name}.png", [[color((y // 16 * 16 + x // 16 + shift) % 96) for x in range(256)] for y in range(96)])
ground = "".join(f"y{y}.x0 = {[0] * WIDE}\n" for y in range(TALL))
top = '[mapa]\nformato = 1\nfolha.arquivo = "arte/{}.png"\nfolha.azulejo = [16, 16]\nfolha.colunas = 16\nfolha.beira = 0\nfolha.espaco = 0\n'
fase.write_text(top.format("folha") + '\n[terreno.lava]\nregra = "um"\nprimeiro = 83\n\n[camada.chao]\nordem = 0\n' + ground.replace("y2.x0 = [0, 0, 0, 0,", "y2.x0 = [0, 0, 0, 83,"))
casa.write_text(top.format("casa") + 'pai = "fase.mapa.toml"\n\n[camada.chao]\nordem = 0\n' + ground)

(folder / "estragado.mapa.toml").write_text("nada\n")        # a árvore o diz, e o resto abre

with Screen() as t:
    def chord(*keys):
        for key in keys[:-1]:
            t.key(key, True)
        t.tap(keys[-1])
        for key in reversed(keys[:-1]):
            t.key(key, False)

    p = Program(program, t, *size, "--arrumacao", kept, fase, "--foto", folder / "janela.png", "--limite", "220")
    p.expect(lambda: "PRONTO" in p.said(), "o editor abriu o mapa", 20)
    hand = Hand(t, p)
    steps = lambda: p.last("mapa passos ")[12:]
    page = lambda: p.last("mapa página ")[len("mapa página "):]

    def spot(x, y):
        left, top, side = (float(v) for v in p.last("mapa canto ").split()[2:])
        return left + (x + .5) * side, top + (y + .5) * side

    def click(at):
        hand.to(*at), t.button(1)

    def press(which):
        p.expect(lambda: p.last(f"mapa {which} "), f"há na coluna: {which}")
        click(tuple(int(v) for v in p.last(f"mapa {which} ")[len(f"mapa {which} "):].split()[:2]))

    def write(text):
        for letter in text:
            t.tap({",": "comma", " ": "space"}.get(letter, letter))
        t.tap("Return")

    def step(number, what):
        p.expect(lambda: steps() == f"{number} 0", f"passo {number}: {what}")

    chord("Control_L", "s")
    p.expect(lambda: p.last("mapa aviso ") == "mapa aviso Gravado em fase.mapa.toml.", "grava o mapa como abriu")
    begin = fase.read_text()
    changed = lambda: p.last("mapa mudados")[len("mapa mudados "):]
    p.expect(lambda: p.last("mapa defeito ").startswith("mapa defeito Na árvore: estragado.mapa.toml: "), "o defeito da árvore é dito")

    press("botão regras"), press("item machuca"), press("item dano")
    p.expect(lambda: p.last("mapa campo ") == "mapa campo dano [10]", "o campo do dano abre com o de agora")
    write("5")
    p.expect(lambda: p.last("mapa campo ") == "mapa campo -", "Enter fecha o campo")
    click(spot(3, 2))
    step(1, "a lava machuca")
    press("item fecha-direita"), press("azulejo 0")
    step(2, "o azulejo do chão fecha um lado")

    press("botão regioes"), press("botão nova")
    step(3, "a região nova")
    press("item encontros")
    write("lobo, slime")
    step(4, "quem aparece nela")
    hand.carry(spot(1, 4), spot(5, 4), steps=2), hand.drop()
    step(5, "o traço da região")

    press("botão mapas")
    hand.carry(spot(8, 0), spot(9, 0), steps=2), hand.drop()
    step(6, "a passagem")
    press("item chegada"), press("item casa.mapa.toml")
    p.expect(lambda: page() == "mapas casa.mapa.toml", "a árvore abre o outro mapa")
    hand.carry(spot(4, 6), spot(5, 6), steps=2), hand.drop()  # de mouse tremido: vale como clique, e não cria passagem aqui
    p.expect(lambda: page() == "mapas fase.mapa.toml", "o clique diz onde se chega, e volta ao primeiro")
    step(7, "aonde a passagem leva")
    p.expect(lambda: changed() == "fase.mapa.toml", "só o mapa que mudou está por gravar")
    press("item olha")
    step(8, "para que lado se chega olhando")
    press("item volta-x")
    step(9, "o mapa dá a volta")
    press("botão azulejos"), press("botão nova")
    step(10, "uma camada")
    press("item fundo")
    step(11, "e ela vira fundo")

    chord("Control_L", "s")
    p.expect(lambda: p.last("mapa aviso ") == "mapa aviso Gravado em fase.mapa.toml." and fase.read_text() != begin, "grava")
    press("botão mapas")
    p.expect(lambda: page().startswith("mapas") and changed() == "-", "gravado, não está mais")
    end, doc = fase.read_text(), tomllib.loads(fase.read_text())
    assert doc["terreno"]["lava"]["dano"] == 105 and doc["azulejo"] == {"0": {"fecha": ["direita"]}}, doc["terreno"]
    assert doc["regiao"] == {"1": {"encontros": ["lobo", "slime"]}} and doc["regioes"] == {"y4": {"x0": [-1, 1, 1, 1, 1, 1]}}, doc["regiao"]
    assert doc["passagem"] == {"passagem-1": {"em": [8, 0], "ate": [9, 0], "para": "casa.mapa.toml", "chega": [4, 6], "olha": "cima"}}, doc["passagem"]
    assert doc["mapa"]["volta"] == ["x"] and doc["mapa"]["area"] == [0, 0, WIDE - 1, TALL - 1] and doc["camada"]["camada-1"]["paralaxe"] == [.75, .75]
    print("certo: o arquivo gravado tem tudo o que se pintou")

    for left in range(10, -1, -1):
        chord("Control_L", "z")
        p.expect(lambda: steps() == f"{left} {11 - left}", f"Ctrl+Z: {left} passos")
    chord("Control_L", "s")
    p.expect(lambda: fase.read_text() == begin, "desfeito tudo, o arquivo gravado volta igual ao do começo")
    for _ in range(9):
        chord("Control_L", "Shift_L", "z")
    p.expect(lambda: steps() == "9 2", "refaz até a volta")

    # Desfazer enquanto se aponta a chegada tira a passagem, e o clique seguinte é um clique comum.
    press("botão mapas"), click(spot(2, 6))
    step(10, "outra passagem")
    press("item chegada")
    p.expect(lambda: p.last("mapa aviso ").startswith("mapa aviso Clique onde se chega."), "espera o lugar de chegada")
    chord("Control_L", "z")
    p.expect(lambda: steps() == "9 1", "Ctrl+Z tira a passagem que esperava")
    click(spot(2, 6))
    step(10, "e o clique cria outra, em vez de dizer a chegada da que não há")
    chord("Control_L", "z"), click(spot(8, 0)), press("item chegada"), chord("Control_L", "y")
    p.expect(lambda: steps() == "10 0", "Ctrl+Y, apontando a chegada da primeira, refaz a outra")
    click(spot(4, 6))
    step(11, "e também desiste de apontar")
    p.expect(lambda: p.last("mapa item passagem-3 "), "o clique criou a terceira")
    for left in (10, 9):
        chord("Control_L", "z")
    p.expect(lambda: steps() == "9 2", "e tudo se desfaz")

    press("botão regras")
    t.tap("g")                                             # a grade sai da foto
    p.expect(lambda: steps() == "10 0", "G desliga a grade")
    side = float(p.last("mapa canto ").split()[4])
    places = {place: spot(*place) for place in [(1, 1), (-1, 1)]}
    bar = spot(1, 1)[0] + side / 2 - 2, spot(1, 1)[1]
    hand.to(5, 715)
    t.tap("F10")
    p.ends_well()

photo = read_png(folder / "janela.png")
near = lambda got, want: all(abs(a - b) <= 1 for a, b in zip(got, want))
at = lambda place: photo[int(place[1])][int(place[0])]
assert near(at(places[1, 1]), color(0)), f"no chão, a foto mostra {at(places[1, 1])}"
assert near(at(places[-1, 1]), color(0)), f"o mapa dá a volta, e à esquerda dele a foto mostra {at(places[-1, 1])}"
red = at(bar)
assert red[0] > 220 and red[1] < 90 and red[2] < 90, f"o lado fechado não aparece: {red}"
print("a foto confere: o mapa se repete, e o lado fechado tem uma barra vermelha")
