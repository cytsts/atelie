# SPDX-License-Identifier: MIT
"""O baralho, as letras e as peças da mesa de cartas. Igual no truco e no pôquer: mudou num, copie para o outro. Quem o usa é arte/pintar.py.

As letras são desenhadas aqui, traço a traço, porque a cena não escreve: scripts/cartas.lua junta as de arte/letras-*.png, pelas medidas de arte/letras.lua.
"""
import math
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "comum"))
from pincel import Picture, box, circle, line, polygon  # noqa: E402

WIDE, TALL = 132, 184                                         # uma carta, em pontos; as mesmas medidas estão em scripts/cartas.lua
RANKS, SUITS = ("2", "3", "4", "5", "6", "7", "8", "9", "10", "J", "Q", "K", "A"), "poce"  # paus, ouros, copas, espadas
INK = {"p": 0x1B7A4B, "o": 0xDD6B12, "c": 0xCC2540, "e": 0x22305A}  # quatro cores: o naipe se vê de longe
PAPER, EDGE, GOLD, WINE = 0xFFFBF0, 0xB9AD93, 0xF2B23E, 0x8E2A3C

# ---- as letras: o esqueleto de cada uma. A linha é o zero, a maiúscula sobe até T, e a minúscula, até X ----
T, X, THICK = -84, -60, 17


def arc(x, y, wide, tall, start, end):
    """Um pedaço de elipse. Zero é a direita, e noventa, embaixo."""
    steps = max(3, int(abs(end - start) / 12))
    return [(x + wide * math.cos(math.radians(start + (end - start) * i / steps)), y + tall * math.sin(math.radians(start + (end - start) * i / steps))) for i in range(steps + 1)]


BOWL = arc(26, -30, 26, 30, 0, 360)
GLYPHS = {
    "A": (64, [[(0, 0), (32, T), (64, 0)], [(11, -28), (53, -28)]]),
    "B": (54, [[(30, -44), (0, -44), (0, T), *arc(30, -64, 21, 20, -90, 90), *arc(31, -22, 24, 22, -90, 90), (0, 0), (0, -44)]]),
    "C": (62, [arc(36, -42, 36, 42, -48, -312)]),
    "D": (62, [[(0, 0), (0, T), *arc(24, -42, 38, 42, -90, 90), (0, 0)]]),
    "E": (48, [[(48, T), (0, T), (0, 0), (48, 0)], [(0, -43), (40, -43)]]),
    "F": (46, [[(46, T), (0, T), (0, 0)], [(0, -42), (38, -42)]]),
    "G": (66, [[*arc(36, -42, 36, 42, -48, -360), (40, -42)]]),
    "H": (58, [[(0, 0), (0, T)], [(58, 0), (58, T)], [(0, -42), (58, -42)]]),
    "I": (0, [[(0, 0), (0, T)]]),
    "J": (42, [[(42, T), *arc(20, -22, 22, 22, 0, 160)]]),
    "K": (54, [[(0, 0), (0, T)], [(52, T), (2, -36)], [(20, -50), (54, 0)]]),
    "L": (44, [[(0, T), (0, 0), (44, 0)]]),
    "M": (74, [[(0, 0), (0, T), (37, -26), (74, T), (74, 0)]]),
    "N": (58, [[(0, 0), (0, T), (58, 0), (58, T)]]),
    "O": (72, [arc(36, -42, 36, 42, 0, 360)]),
    "P": (52, [[(0, 0), (0, T), *arc(28, -61, 24, 23, -90, 90), (0, -38)]]),
    "Q": (72, [arc(36, -42, 36, 42, 0, 360), [(44, -22), (70, 6)]]),
    "R": (54, [[(0, 0), (0, T), *arc(29, -62, 23, 22, -90, 90), (0, -40)], [(26, -40), (54, 0)]]),
    "S": (52, [arc(26, -63, 25, 21, -35, -270) + arc(26, -21, 26, 21, -90, 150)]),
    "T": (58, [[(0, T), (58, T)], [(29, T), (29, 0)]]),
    "U": (58, [[(0, T), *arc(29, -29, 29, 29, 180, 0), (58, T)]]),
    "V": (62, [[(0, T), (31, 0), (62, T)]]),
    "W": (92, [[(0, T), (22, 0), (46, -62), (70, 0), (92, T)]]),
    "X": (58, [[(0, T), (58, 0)], [(58, T), (0, 0)]]),
    "Y": (60, [[(0, T), (30, -38), (60, T)], [(30, -38), (30, 0)]]),
    "Z": (54, [[(0, T), (54, T), (0, 0), (54, 0)]]),
    "a": (52, [BOWL, [(52, X), (52, 0)]]),
    "b": (52, [BOWL, [(0, T), (0, 0)]]),
    "c": (46, [arc(26, -30, 26, 30, -45, -315)]),
    "d": (52, [BOWL, [(52, T), (52, 0)]]),
    "e": (52, [[(2, -31), *arc(26, -30, 26, 30, 0, -310)]]),
    "f": (34, [[*arc(30, -66, 16, 18, -70, -180), (14, 0)], [(0, -56), (32, -56)]]),
    "g": (52, [BOWL, [(52, X), *arc(27, 2, 25, 20, 0, 150)]]),
    "h": (48, [[(0, T), (0, 0)], [*arc(24, -34, 24, 26, -180, 0), (48, 0)]]),
    "i": (0, [[(0, X), (0, 0)], [(0, -83), (0, -84)]]),
    "j": (16, [[(16, X), *arc(-1, 5, 17, 17, 0, 110)], [(16, -83), (16, -84)]]),
    "k": (44, [[(0, 0), (0, T)], [(40, -58), (2, -24)], [(16, -35), (44, 0)]]),
    "l": (0, [[(0, T), (0, 0)]]),
    "m": (78, [[(0, X), (0, 0)], [*arc(19, -36, 19, 24, -180, 0), (38, 0)], [*arc(58, -36, 20, 24, -180, 0), (78, 0)]]),
    "n": (48, [[(0, X), (0, 0)], [*arc(24, -34, 24, 26, -180, 0), (48, 0)]]),
    "o": (54, [arc(27, -30, 27, 30, 0, 360)]),
    "p": (52, [BOWL, [(0, X), (0, 22)]]),
    "q": (52, [BOWL, [(52, X), (52, 22)]]),
    "r": (30, [[(0, X), (0, 0)], arc(26, -30, 26, 30, -180, -75)]),
    "s": (40, [arc(20, -45, 19, 15, -30, -270) + arc(20, -15, 20, 15, -90, 150)]),
    "t": (34, [[(13, -78), *arc(29, -16, 16, 16, 180, 70)], [(0, -58), (32, -58)]]),
    "u": (48, [[(0, X), *arc(24, -26, 24, 26, 180, 0)], [(48, X), (48, 0)]]),
    "v": (48, [[(0, X), (24, 0), (48, X)]]),
    "w": (74, [[(0, X), (18, 0), (37, -44), (56, 0), (74, X)]]),
    "x": (44, [[(0, X), (44, 0)], [(44, X), (0, 0)]]),
    "y": (48, [[(0, X), (25, -4)], [(48, X), (16, 20), (4, 20)]]),
    "z": (42, [[(0, X), (42, X), (0, 0), (42, 0)]]),
    "0": (56, [arc(28, -42, 28, 42, 0, 360)]),
    "1": (26, [[(0, -66), (26, T), (26, 0)]]),
    "2": (52, [[*arc(26, -59, 25, 25, -165, 25), (0, 0), (53, 0)]]),
    "3": (52, [arc(25, -63, 23, 21, -150, 90) + arc(25, -21, 27, 21, -90, 150)]),
    "4": (58, [[(44, 0), (44, T), (0, -24), (58, -24)]]),
    "5": (52, [[(47, T), (8, T), (4, -46), *arc(25, -26, 27, 26, -125, 145)]]),
    "6": (54, [arc(27, -26, 27, 26, 0, 360), [(1, -30), *arc(37, -36, 36, 48, -170, -78)]]),
    "7": (52, [[(0, T), (52, T), (18, 0)]]),
    "8": (54, [arc(27, -64, 22, 20, 0, 360), arc(27, -22, 27, 22, 0, 360)]),
    "9": (54, [arc(27, -58, 27, 26, 0, 360), [(53, -54), *arc(17, -48, 36, 48, 10, 102)]]),
    ".": (0, [[(0, 0), (0, -1)]]), ",": (6, [[(6, -2), (0, 16)]]), ":": (0, [[(0, 0), (0, -1)], [(0, -46), (0, -47)]]), "!": (0, [[(0, T), (0, -30)], [(0, 0), (0, -1)]]),
    "?": (46, [[*arc(23, -61, 23, 23, -170, 60), (24, -28)], [(24, 0), (24, -1)]]), "-": (30, [[(0, -34), (30, -34)]]), "–": (50, [[(0, -34), (50, -34)]]),
    "+": (52, [[(0, -40), (52, -40)], [(26, -66), (26, -14)]]), "×": (40, [[(0, -58), (40, -18)], [(40, -58), (0, -18)]]), "/": (36, [[(36, T), (0, 4)]]), "'": (0, [[(0, T), (0, -66)]]),
    "(": (18, [arc(34, -38, 34, 56, -130, -230)]), ")": (18, [arc(-16, -38, 34, 56, -50, 50)]), "…": (64, [[(0, 0), (0, -1)], [(32, 0), (32, -1)], [(64, 0), (64, -1)]]), "·": (0, [[(0, -38), (0, -39)]]),
    "½": (92, [[(0, -72), (14, T), (14, -40)], [(70, T), (22, 0)], [*arc(76, -28, 14, 14, -165, 25), (62, 0), (92, 0)]]),
}
MARKS = {"´": [[(-7, 0), (9, -16)]], "`": [[(7, 0), (-9, -16)]], "^": [[(-16, 0), (0, -15), (16, 0)]], "~": [[(-19, -2), *arc(-9, -6, 9, 8, -180, 0), *arc(9, -8, 9, 8, 180, 0)]]}
JOINED = {"á": "a´", "à": "a`", "â": "a^", "ã": "a~", "é": "e´", "ê": "e^", "í": "i´", "ó": "o´", "ô": "o^", "õ": "o~", "ú": "u´", "Á": "A´", "À": "A`", "Â": "A^", "Ã": "A~", "É": "E´", "Ê": "E^", "Í": "I´", "Ó": "O´",
          "Ô": "O^", "Õ": "O~", "Ú": "U´"}
for made, (base, mark) in JOINED.items():
    width, strokes = GLYPHS[base]
    strokes = strokes[:1] if base == "i" else strokes          # o acento fica no lugar do pingo
    GLYPHS[made] = (width, strokes + [[(x + width / 2, y + (-84 if base.islower() else -108)) for x, y in stroke] for stroke in MARKS[mark]])
for base in "cC":
    width, strokes = GLYPHS[base]
    GLYPHS["ç" if base == "c" else "Ç"] = (width, strokes + [[(width / 2 + 4, 4), (width / 2 - 2, 22)]])
SYMBOLS = {"♣": "p", "♦": "o", "♥": "c", "♠": "e"}


def glyph(letter, x, y, size, thick=THICK):
    """O desenho de uma letra, com a esquerda em `x`, apoiada em `y`, e a maiúscula com `size` pontos."""
    s = size / 101
    return [contour for stroke in GLYPHS[letter][1] for contour in line([(x + (px + 8.5) * s, y + (py - 8.5) * s) for px, py in stroke], thick * s)]


def wide(letter, size):
    return (100 if letter in SYMBOLS else 34 if letter == " " else GLYPHS[letter][0] + 27) * size / 101


def word(text, x, y, size, thick=THICK):
    """O texto com o meio em `x`."""
    at, shape = x - (sum(wide(letter, size) for letter in text) - 10 * size / 101) / 2, []
    for letter in text:
        shape += glyph(letter, at, y, size, thick)
        at += wide(letter, size)
    return shape


# ---- os naipes ----
def suit(name, x, y, size, turned=False):
    """Um naipe num quadrado de lado `size`, com o meio em (x, y)."""
    s, way = size / 2, -1 if turned else 1

    def place(points):
        points = [(x + px * s * way, y + py * s * way) for px, py in points]
        area = sum(a[0] * b[1] - b[0] * a[1] for a, b in zip(points, points[1:] + points[:1]))
        return points if area > 0 else points[::-1]            # todos no mesmo sentido: um não fura o outro

    turn = [i / 48 * math.tau for i in range(48)]
    heart = [(.0585 * 16 * math.sin(t) ** 3, -.061 * (13 * math.cos(t) - 5 * math.cos(2 * t) - 2 * math.cos(3 * t) - math.cos(4 * t)) - .12) for t in turn]
    stem = [(-.3, .96), (-.1, .7), (-.06, .2), (.06, .2), (.1, .7), (.3, .96)]
    if name == "c":
        return [place(heart)]
    if name == "e":
        return [place([(px, -py * .92 - .14) for px, py in heart]), place(stem)]
    if name == "o":
        corners = [(0, -1), (.74, 0), (0, 1), (-.74, 0)]
        return [place([(a[0] + (b[0] - a[0]) * t - (a[0] + b[0]) * .1 * t * (1 - t) * 2, a[1] + (b[1] - a[1]) * t - (a[1] + b[1]) * .1 * t * (1 - t) * 2)
                       for a, b in zip(corners, corners[1:] + corners[:1]) for t in (i / 8 for i in range(8))])]
    leaves = [(0, -.48), (-.49, .2), (.49, .2)]
    return [place([(px + .44 * math.cos(t), py + .44 * math.sin(t)) for t in turn]) for px, py in leaves] + [place([(-.3, -.1), (.3, -.1), (.2, .4), (-.2, .4)]), place(stem)]


# ---- as cartas ----
def emblem(p, rank, color):
    """O que diz de longe que é figura: o chapéu com pena do valete, a flor da dama e a coroa do rei."""
    if rank == "K":
        p.fill(polygon((68, 60), (62, 26), (78, 40), (91, 16), (104, 40), (120, 26), (114, 60)), GOLD).fill(box(68, 56, 46, 9, round=4), color)
        for x, y in ((62, 24), (91, 15), (120, 24)):
            p.fill(circle(x, y, 5), color)
    elif rank == "Q":
        for i in range(6):
            p.fill(circle(99 + 14 * math.cos(i * math.tau / 6 - .5), 40 + 14 * math.sin(i * math.tau / 6 - .5), 10), color)
        p.fill(circle(99, 40, 9), GOLD)
    elif rank == "J":
        p.fill(line([(96, 46), (106, 30), (117, 18)], 9), GOLD)
        p.fill([arc(90, 54, 25, 27, 180, 360)], color).fill(box(60, 51, 60, 11, round=5), GOLD)


def face(rank, name):
    p = Picture(WIDE, TALL).fill(box(0, 0, WIDE, TALL, round=14), EDGE).fill(box(2.5, 2, WIDE - 5, TALL - 6, round=12), PAPER)
    color = INK[name]
    p.fill(word(rank, 34 if rank != "10" else 39, 74, 60 if rank != "10" else 54, 20), color)
    if rank in "JQK":
        emblem(p, rank, color)
    else:
        p.fill(suit(name, 100, 42, 40), color)
    return p.fill(suit(name, 66, 126, 90), color)


def back():
    """O verso: ondas de calçada, de duas cores, numa moldura."""
    p = Picture(WIDE, TALL).fill(box(0, 0, WIDE, TALL, round=14), EDGE).fill(box(2.5, 2, WIDE - 5, TALL - 6, round=12), PAPER).fill(box(10, 9, WIDE - 20, TALL - 20, round=7), WINE)
    inner = Picture(WIDE - 28, TALL - 28, WINE)
    for row in range(-1, 8):
        top = [(x, row * 24 + 7 * math.sin(x / (WIDE - 28) * math.tau * 2)) for x in range(-4, WIDE - 20, 4)]
        inner.fill([top + [(x, y + 11) for x, y in top[::-1]]], 0xF6DDB4)
    return p.paste(inner, 14, 13)


def deck():
    """A folha: uma linha por naipe, na ordem de SUITS, e uma coluna por valor, na de RANKS. O verso fica sozinho, na quinta linha."""
    sheet = Picture(WIDE * 13, TALL * 5)
    for row, name in enumerate(SUITS):
        for column, rank in enumerate(RANKS):
            sheet.paste(face(rank, name), column * WIDE, row * TALL)
    sheet.edge = PAPER
    return sheet.paste(back(), 0, TALL * 4)


# ---- as peças da mesa, brancas: o script lhes dá a cor ----
def letters_sheet(size):
    """Todas as letras, brancas, em 16 colunas. Devolve a folha e as medidas de cada uma.

    Em volta de cada célula há uma beira vazia: a imagem alisada é lida, de longe, em versões menores dela, e sem a beira a letra do lado aparece como um risco solto."""
    wide_cell, tall_cell, gap, names = math.ceil(size * 1.3), math.ceil(size * 1.9), size // 6, sorted([*GLYPHS, *SYMBOLS])
    sheet, places = Picture((wide_cell + 2 * gap) * 16, (tall_cell + 2 * gap) * math.ceil(len(names) / 16)), {}
    for i, name in enumerate(names):
        x, y = i % 16 * (wide_cell + 2 * gap) + gap, i // 16 * (tall_cell + 2 * gap) + gap
        base = y + size * 1.45
        shape = suit(SYMBOLS[name], x + size * .54, base - size * .5, size * .98) if name in SYMBOLS else glyph(name, x + size / 12, base, size)
        points = [point for contour in shape for point in contour]
        if min(px for px, _py in points) < x or max(px for px, _py in points) > x + wide_cell or min(py for _px, py in points) < y or max(py for _px, py in points) > y + tall_cell:
            raise SystemExit(f"a letra {name} sai da célula dela em letras-{size}.png, e apareceria na do lado")
        sheet.fill(shape, 0xFFFFFF)
        places[name] = (x, y, wide(name, size))
    return sheet, (wide_cell, tall_cell, places)


def measures(sizes):
    """O texto de arte/letras.lua."""
    lines = ["-- SPDX-License-Identifier: MIT", "-- Onde está cada letra nas folhas, e quanto ela ocupa: {x, y, largura}. Escrito por arte/pintar.py; não mude à mão.", "return {"]
    for size, (wide_cell, tall_cell, places) in sizes.items():
        lines.append(f'  {{altura = {size}, arquivo = "arte/letras-{size}.png", celula = {{{wide_cell}, {tall_cell}}}, linha = {size * 1.45:g}, espaco = {wide(" ", size):.2f}, letras = {{')
        row = "   "
        for name, (x, y, w) in places.items():
            one = f' ["{name}"] = {{{x}, {y}, {w:.2f}}},'
            if len(row) + len(one) > 150:
                lines.append(row)
                row = "   "
            row += one
        lines += [row, "  }},"]
    return "\n".join(lines + ["}", ""])


def button(wide=176):
    return Picture(wide, 60).fill(box(0, 4, wide, 56, round=18), 0x8C8C8C).fill(box(0, 0, wide, 54, round=18), 0xFFFFFF)


def plate():
    return Picture(168, 36).fill(box(0, 0, 168, 36, round=12), 0xFFFFFF)


def bubble():
    """O balão de fala, com o bico embaixo e à esquerda."""
    p = Picture(190, 82)
    for color, more in ((0x2A2233, 0), (0xFFFFFF, 4)):
        p.fill(box(more, more, 190 - 2 * more, 64 - 2 * more, round=24 - more), color)
        p.fill(polygon((34 + more, 56), (66 - more, 56), (38 + more * .6, 80 - more * 2)), color)
    return p


def focus():
    """Um canto do foco; a mesa gira os outros três."""
    corner = [(14, 34), (14, 14), (34, 14)]
    return Picture(40, 40).fill(line(corner, 14), 0x1C1626, .8).fill(line(corner, 8), 0xFFD25A)


def star():
    points = [(18 + r * math.sin(i * math.pi / 5), 18 - r * math.cos(i * math.pi / 5)) for i in range(10) for r in [17 if i % 2 == 0 else 8]]
    return Picture(36, 36).fill([points], 0x7A4B00).fill([[(18 + (x - 18) * .74, 18 + (y - 18) * .74) for x, y in points]], 0xFFCE4A)


def cloth(color, light, rim):
    """O pano da mesa, com a beira de madeira."""
    p = Picture(716, 716).fill(box(2, 6, 712, 710, round=70), 0x120C16, .5).fill(box(2, 0, 712, 708, round=70), rim[0]).fill(box(8, 5, 700, 694, round=64), rim[1])
    return p.fill(box(16, 13, 684, 678, round=56), light).fill(box(20, 18, 676, 670, round=52), color)


def backdrop(red, green, blue):
    """O fundo, mais claro no meio. A cena o estica."""
    def paint(x, y):
        light = 1 - min(1, math.hypot(x - 127.5, y - 127.5) / 110) * .55
        return red * light, green * light, blue * light
    return Picture(256, 256).each(paint)


def paint(folder, own):
    """Grava em `folder` o que é das duas demos, e as imagens de `own`: {nome: desenho}."""
    sheets = {size: letters_sheet(size) for size in (18, 36)}
    pictures = {"baralho.png": deck(), "botao.png": button(), "placa.png": plate(), "balao.png": bubble(), "foco.png": focus(), "estrela.png": star()} | own
    for name, picture in (pictures | {f"letras-{size}.png": sheet for size, (sheet, _places) in sheets.items()}).items():
        picture.save(folder / name)
    (folder / "letras.lua").write_text(measures({size: places for size, (_sheet, places) in sheets.items()}), encoding="utf-8")
