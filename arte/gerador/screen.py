# SPDX-License-Identifier: MIT
"""O que fica por cima do jogo: botões e painéis que se esticam, e os ícones."""
import math

from draw import Canvas, curve, line, moved, oval, poly, rect, sheet, star

BUTTON = (96, 64)
BUTTON_COLORS = ("verde", "azul", "vermelho", "amarelo")
BUTTON_STATES = ("normal", "escolhido", "apertado", "desligado")
TONES = {"verde": ("grass1", "grass0", "grass3"), "azul": ("water1", "water0", "water3"), "vermelho": ("red1", "red0", "red2"), "amarelo": ("gold1", "gold0", "gold2")}


def button(color, state):
    body, dark, pale = ("stone2", "stone1", "stone3") if state == "desligado" else TONES[color]
    c = Canvas(*BUTTON)
    down = 5 if state == "apertado" else 0
    c.fill(rect(3, 2 + down, 90, 60 - down, 16), "white" if state == "escolhido" else "ink")
    if state == "escolhido":
        c.fill(rect(5.5, 4.5, 85, 55, 14), "ink")
    c.fill(rect(7, 6 + down, 82, 52 - down, 12), dark)
    c.fill(rect(7, 6 + down, 82, 45 if not down else 46, 12), body)
    c.fill(rect(17, 9 + down, 62, 3.5, 1.7), pale, .9)
    return c


def buttons():
    """Uma fileira por cor, uma coluna por estado. Estica-se pelo meio: os 24 pontos de cada lado ficam como estão."""
    return sheet([button(color, state) for color in BUTTON_COLORS for state in BUTTON_STATES], 4)


PANELS = ("claro", "escuro", "madeira")


def panels():
    """Três painéis de 96 por 96, lado a lado. Estica-se pelo meio: os 24 pontos de cada lado ficam como estão."""
    cells = []
    for body, dark, pale in (("cream", "earth2", "white"), ("night", "ink", "dusk"), ("earth1", "earth0", "earth2")):
        c = Canvas(96, 96)
        c.fill(rect(3, 3, 90, 90, 14), "ink")
        c.fill(rect(6, 6, 84, 84, 11), dark)
        c.fill(rect(6, 6, 84, 80, 11), pale)
        c.fill(rect(9, 9, 78, 75, 9), body)
        cells.append(c)
    return sheet(cells, 3)


ICONS = ("jogar", "pausa", "parar", "repetir", "desfazer", "refazer", "casa", "menu", "opcoes", "som", "sem-som", "musica",
         "sem-musica", "certo", "errado", "mais", "menos", "cima", "direita", "baixo", "esquerda", "ajuda", "informacao", "salvar",
         "estrela", "estrela-vazia", "coracao", "coracao-vazio", "trofeu", "moeda", "chave", "cadeado", "relogio", "pessoa", "duas-pessoas", "maquina",
         "xis", "bola", "espada", "escudo", "bomba", "pocao", "mapa", "lixo", "lupa", "tela-cheia", "porta", "bandeira")
ICON = 64


def icon(name):
    """Traço claro com contorno escuro, para se ler sobre qualquer fundo; os que são coisas têm a cor delas."""
    c = Canvas(ICON, ICON)

    def strokes(*lines, width=7, color="white"):
        for points in lines:
            c.fill(line(points, width + 7), "ink")
        for points in lines:
            c.fill(line(points, width), color)

    def solid(shape, color="white", shade="stone3"):
        c.draw(shape, color, shade, line_=3.5)

    def ring(cx, cy, r, start=0, end=360, width=7, color="white"):
        points = oval(cx, cy, r, start=start, end=end)[0]
        strokes(points + points[:1] if end - start >= 360 else points, width=width, color=color)

    def arrow(tip, turn, size=10):
        solid(moved(poly((0, -size), (size * 1.15, 0), (0, size)), *tip, turn=turn))

    def speaker():
        solid(poly((9, 25), (19, 25), (32, 13), (32, 51), (19, 39), (9, 39)))

    def note():
        strokes([(25, 46), (25, 17), (48, 12), (48, 41)], width=6)
        solid(oval(19.5, 46, 7.5, 6)), solid(oval(42.5, 41, 7.5, 6))

    def heart(color, shade):
        from games import suit
        solid(suit("copas", 32, 33, 46), color, shade)

    def person(x, y, k, color, shade):
        solid(moved(oval(0, 22, 17, 17, 180, 360), x, y, k), color, shade)
        solid(oval(x, y - 9 * k, 10 * k), "skin2", "skin1")

    def letter(words):
        from letters import Font
        shape = Font().text(words, 32, 47, 42)
        solid(oval(32, 32, 25), "water1", "water0")
        for part in (shape, [p for contour in shape for p in line(contour, 3, closed=True)]):
            c.fill(part, "white")

    strike = lambda: strokes([(12, 52), (52, 12)], width=6, color="red1")
    if name == "jogar":
        solid(poly((19, 11), (52, 32), (19, 53)), "grass2", "grass1")
    elif name == "pausa":
        solid(rect(15, 12, 12, 40, 3)), solid(rect(37, 12, 12, 40, 3))
    elif name == "parar":
        solid(rect(14, 14, 36, 36, 5), "red1", "red0")
    elif name == "repetir":
        ring(32, 33, 18, -20, 270)
        arrow((31, 15), 0)
    elif name in ("desfazer", "refazer"):
        strokes(curve((18, 23), (38, 22), (50, 34), (42, 48), (26, 49)))
        solid(poly((22, 11), (22, 35), (7, 23)))
        if name == "refazer":
            c.data = bytearray(b"".join(bytes(c.data[(y * 64 + 63 - x) * 4:(y * 64 + 64 - x) * 4]) for y in range(64) for x in range(64)))
    elif name == "casa":
        solid(rect(15, 28, 34, 26, 2), "cream", "earth3")
        solid(poly((32, 8), (57, 31), (7, 31)), "red1", "red0")
        solid(rect(27, 38, 10, 16, 2), "earth1", "earth0")
    elif name == "menu":
        strokes(*[[(13, y), (51, y)] for y in (17, 32, 47)])
    elif name == "opcoes":
        for width, color in ((7, "ink"), (0, "stone3")):
            for turn in range(0, 360, 45):
                a = math.radians(turn)
                c.fill(line([(32, 32), (32 + 21 * math.cos(a), 32 + 21 * math.sin(a))], 9 + width), color)
            c.fill(oval(32, 32, 17.5 + width / 2), color)
        c.fill(oval(32, 32, 10), "ink"), c.fill(oval(32, 32, 6.5), "stone1")
    elif name in ("som", "sem-som"):
        speaker()
        if name == "som":
            ring(32, 32, 11, -45, 45, 5), ring(32, 32, 21, -45, 45, 5)
        else:
            strokes([(42, 25), (55, 39)], [(55, 25), (42, 39)], width=5, color="red1")
    elif name in ("musica", "sem-musica"):
        note()
        if name == "sem-musica":
            strike()
    elif name == "certo":
        strokes([(13, 33), (26, 47), (51, 17)], width=9, color="grass2")
    elif name == "errado":
        strokes([(16, 16), (48, 48)], [(48, 16), (16, 48)], width=9, color="red1")
    elif name in ("mais", "menos"):
        strokes([(13, 32), (51, 32)], *([[(32, 13), (32, 51)]] if name == "mais" else []), width=9)
    elif name in ("cima", "direita", "baixo", "esquerda"):
        turn = {"cima": -90, "direita": 0, "baixo": 90, "esquerda": 180}[name]
        solid(moved(poly((3, -21), (24, 0), (3, 21), (3, 9), (-22, 9), (-22, -9), (3, -9)), 32, 32, turn=turn))
    elif name in ("ajuda", "informacao"):
        letter("?" if name == "ajuda" else "i")
    elif name == "salvar":
        solid(poly((11, 11), (45, 11), (53, 19), (53, 53), (11, 53)), "water1", "water0")
        c.fill(rect(20, 11, 21, 14, 1), "stone3"), c.fill(rect(33, 13, 5, 10, 1), "ink"), c.fill(rect(18, 33, 28, 20, 2), "white")
        c.fill(line([(23, 40), (41, 40)], 2.5), "stone2"), c.fill(line([(23, 46), (36, 46)], 2.5), "stone2")
    elif name == "estrela":
        solid(star(32, 34, 25, .5), "gold1", "gold0")
    elif name == "estrela-vazia":
        solid(star(32, 34, 25, .5), "stone1", "stone0")
    elif name == "coracao":
        heart("red1", "red0")
        c.fill(oval(21.5, 21.5, 4, 3), "white", .85)
    elif name == "coracao-vazio":
        heart("stone1", "stone0")
    elif name == "trofeu":
        ring(18, 21, 8, width=4, color="gold1"), ring(46, 21, 8, width=4, color="gold1")
        solid(rect(28, 36, 8, 14), "gold0", "gold0")
        solid(rect(19, 48, 26, 7, 2), "earth1", "earth0")
        solid(poly((17, 10), (47, 10), (44, 30), (37, 39), (27, 39), (20, 30)), "gold1", "gold0")
        c.fill(star(31, 23, 7.5, .5), "gold2")
    elif name == "moeda":
        solid(oval(32, 32, 23), "gold1", "gold0")
        c.fill(line(oval(32, 32, 16)[0], 3, closed=True), "gold0"), c.fill(star(32, 33, 9.5, .5), "gold2")
    elif name == "chave":
        strokes([(27, 32), (53, 32)], [(50, 32), (50, 42)], [(41, 32), (41, 40)], width=6, color="gold1")
        ring(19, 32, 9, width=6, color="gold1")
    elif name == "cadeado":
        strokes([(21, 32)] + oval(32, 22, 11, start=180, end=360)[0] + [(43, 32)], width=5, color="stone3")
        solid(rect(13, 29, 38, 26, 5), "gold1", "gold0")
        c.fill(oval(32, 39, 4), "ink"), c.fill(line([(32, 40), (32, 47)], 4), "ink")
    elif name == "relogio":
        solid(oval(32, 32, 24), "white", "stone3")
        for turn in range(0, 360, 90):
            a = math.radians(turn)
            c.fill(line([(32 + 18 * math.cos(a), 32 + 18 * math.sin(a)), (32 + 20 * math.cos(a), 32 + 20 * math.sin(a))], 3), "stone1")
        c.fill(line([(32, 17), (32, 32), (42, 37)], 4), "ink")
    elif name == "pessoa":
        person(32, 33, 1.15, "water1", "water0")
    elif name == "duas-pessoas":
        person(42, 29, .9, "red1", "red0"), person(23, 35, 1, "water1", "water0")
    elif name == "maquina":
        strokes([(32, 18), (32, 9)], width=3)
        c.fill(oval(32, 9, 5.5), "ink"), c.fill(oval(32, 9, 3), "red1")
        solid(rect(5, 29, 54, 12, 4), "stone1", "stone0"), solid(rect(12, 18, 40, 35, 8), "stone3", "stone2")
        for x in (23, 41):
            c.fill(oval(x, 32, 5), "ink"), c.fill(oval(x, 32, 2.6), "water2")
        c.fill(line([(25, 44), (39, 44)], 3), "ink")
    elif name == "xis":
        strokes([(14, 14), (50, 50)], [(50, 14), (14, 50)], width=11, color="water1")
    elif name == "bola":
        ring(32, 32, 19, width=11, color="red1")
    elif name == "espada":
        solid(poly((52, 8), (55, 11), (53, 22), (29, 44), (20, 35), (42, 10)), "stone3", "stone2")
        strokes([(16, 33), (31, 48)], width=5, color="gold1"), strokes([(21, 43), (13, 51)], width=5, color="earth1")
    elif name == "escudo":
        solid(poly((32, 8), (53, 14), (51, 34), (43, 47), (32, 56), (21, 47), (13, 34), (11, 14)), "water1", "water0")
        c.fill(star(32, 31, 12, .5), "gold1")
    elif name == "bomba":
        strokes(curve((40, 20), (46, 12), (54, 13)), width=3, color="earth2")
        c.fill(star(54, 13, 8, .45, 6), "gold1"), c.fill(oval(54, 13, 2.5), "white")
        solid(oval(28, 37, 20), "dusk", "night")
        c.fill(oval(21, 29, 5, 4), "stone3", .9)
    elif name == "pocao":
        glass = oval(32, 39, 18, 17) + rect(25, 12, 14, 18)
        c.fill([part for contour in glass for part in line(contour, 7, closed=True)], "ink"), c.fill(glass, "water3")
        c.fill([[(x, max(y, 35)) for x, y in oval(32, 39, 15.5, 14.5)[0]]], "red1")
        c.fill(oval(26, 44, 2.5), "red2"), c.fill(oval(36, 41, 3.2), "red2")
        solid(rect(23, 7, 18, 7, 2), "earth2", "earth1")
    elif name == "mapa":
        solid(poly((8, 15), (24, 10), (40, 15), (56, 10), (56, 49), (40, 54), (24, 49), (8, 54)), "earth3", "earth2")
        for x, y in ((24, 10), (40, 15)):
            c.fill(line([(x, y + 1), (x, y + 38)], 2.5), "earth2")
        c.fill(line([(14, 42), (20, 36)], 3), "earth1"), c.fill(line([(27, 34), (34, 36)], 3), "earth1")
        c.fill(line([(44, 24), (51, 31)], 4.5), "red1"), c.fill(line([(51, 24), (44, 31)], 4.5), "red1")
    elif name == "lixo":
        solid(rect(25, 8, 14, 8, 3)), solid(poly((15, 20), (49, 20), (46, 55), (18, 55)))
        solid(rect(11, 14, 42, 7, 3))
        for x in (25, 32, 39):
            c.fill(line([(x, 28), (x, 47)], 3.5), "stone1")
    elif name == "lupa":
        strokes([(38, 38), (53, 53)], width=8, color="earth1")
        c.fill(oval(26, 26, 20), "ink"), c.fill(oval(26, 26, 16.5), "white"), c.fill(oval(26, 26, 12), "ink"), c.fill(oval(26, 26, 10), "water3")
        c.fill(line(curve((19, 25), (21, 20.5), (25, 19)), 3), "white")
    elif name == "tela-cheia":
        strokes(*[[(x, 32 + (y - 32) * .35 + 0), (x, y), (32 + (x - 32) * .35, y)] for x in (13, 51) for y in (13, 51)], width=6)
    elif name == "porta":
        solid(rect(13, 9, 30, 47, 2), "earth1", "earth0")
        c.fill(oval(36, 33, 2.8), "gold1")
        strokes([(40, 32), (50, 32)], width=5), arrow((49, 32), 0, 8)
    elif name == "bandeira":
        strokes([(17, 11), (17, 55)], width=4, color="stone3")
        solid(poly((20, 11), (53, 21), (20, 34)), "red1", "red0")
    return c


def icons():
    return sheet([icon(name) for name in ICONS], 12)
