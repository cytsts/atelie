#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Desenha os mapas do jogo: a vila, as casas e a mina saem dos desenhos em letras daqui de baixo, e a serra, de 256 por 256, do caminho dito em PATH.

    python3 demos/rpg-pequeno/mapas/desenhar.py

Depois de desenhado, o mapa também se pinta na janela; mas rodar isto de novo apaga o que se pintou."""
import math
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
UP, RIGHT, DOWN, LEFT = 1, 4, 16, 64
ROUND = [mask for mask in range(256) if all(not mask & corner or (mask & a and mask & b) for corner, a, b in ((2, UP, RIGHT), (8, RIGHT, DOWN), (32, DOWN, LEFT), (128, LEFT, UP)))]
AROUND = ((0, -1, 1), (1, -1, 2), (1, 0, 4), (1, 1, 8), (0, 1, 16), (-1, 1, 32), (-1, 0, 64), (-1, -1, 128))
GRASS, FLOWERS, EARTH, ROCKS, WATER = 46, 63, 64, 127, 192   # o meio da grama, e onde começa cada terreno na folha do campo
TREE, PINE, BUSH, BOULDER, DEAD, REED, SALT, STUB = range(256, 264)
BLOCK = 128                                                  # na camada que não aparece: barra por baixo das casas


def noise(x, y=0, seed=0):
    n = (x * 374761393 + y * 668265263 + seed * 1274126177) & 0xFFFFFFFF
    n = ((n ^ n >> 13) * 1103515245) & 0xFFFFFFFF
    return ((n ^ n >> 16) & 0xFFFF) / 0xFFFF


def blend(cells, first, width, height):
    """O azulejo de cada lugar de um terreno, pelos oito vizinhos. Fora do mapa, ele continua."""
    inside = lambda x, y: (min(max(x, 0), width - 1), min(max(y, 0), height - 1)) in cells
    out = {}
    for x, y in cells:
        mask = sum(bit for dx, dy, bit in AROUND if inside(x + dx, y + dy))
        for corner, a, b in ((2, UP, RIGHT), (8, RIGHT, DOWN), (32, DOWN, LEFT), (128, LEFT, UP)):
            if not (mask & a and mask & b):
                mask &= ~corner
        out[x, y] = first + ROUND.index(mask)
    return out


def rows(cells, width, height):
    for y in range(height):
        for x in range(0, width, 16):
            part = [cells.get((i, y), -1) for i in range(x, min(x + 16, width))]
            while part and part[-1] < 0:
                part.pop()
            if part:
                yield f"y{y}.x{x} = [{', '.join(map(str, part))}]\n"


def write(name, title, sheet, columns, width, height, layers, solid, regions=(), zones=None, hidden=None):
    """`layers`: (nome, {lugar: azulejo}), de baixo para cima. `regions`: (nome, quem aparece)."""
    out = [f'# SPDX-License-Identifier: MIT\n# Feito por mapas/desenhar.py.\n[mapa]\nformato = 1\nnome = "{title}"\nfolha.arquivo = "arte/{sheet}.png"\nfolha.azulejo = [64, 64]\nfolha.colunas = {columns}\nfolha.beira = 2\nfolha.espaco = 4\narea = [0, 0, {width - 1}, {height - 1}]\n']
    out += [f'\n[azulejo.{tile}]\nfecha = ["cima", "direita", "baixo", "esquerda"]\n' for tile in sorted(solid)]
    for i, (zone, foes) in enumerate(regions, 1):
        out.append(f'\n[regiao.{i}]\nnome = "{zone}"\n' + (f"encontros = [{', '.join(chr(34) + f + chr(34) for f in foes)}]\n" if foes else ""))
    for i, (layer, cells) in enumerate(layers):
        out += [f'\n[camada.{layer}]\nnome = "{layer.capitalize()}"\nordem = {i - 5}\n', *rows(cells, width, height)]
    if hidden:
        out += ['\n[camada.barra]\nnome = "Barra"\nordem = -1\nvisivel = false\n', *rows(hidden, width, height)]
    if zones:
        out += ["\n[regioes]\n", *rows(zones, width, height)]
    (HERE / f"{name}.mapa.toml").write_text("".join(out), encoding="utf-8")


# ---- a vila ----
# . grama  , flores  - terra  ~ água  A árvore  P pinheiro  b arbusto  o pedra  s sal  X barra, debaixo de uma casa ou do poço
VILLAGE = """
PPPPPPPPPPPPPPP---PPPPPPPPPPPPPPPP
PAPPAPPPAPPPPPP---PPPPPPAPPPPAPPPP
PP..,.....,..PP---PP.....,......PP
PA.XXXXX.....,.---.....XXXXX.,..AP
PP.XXXXX.......---.....XXXXX....PP
PP.XXXXX.,.....---..,..XXXXX....PP
PA.XX-XX.......---.....XX-XX.b..PP
PP...-.........---.......-......AP
PP.b.---------------------...,..PP
PA....----------------------....PP
PP..,......--------.....,.---...PP
PP.........--------........--...PP
PA....,....---XX---..,.....--...AP
PP.........---XX---........--...PP
PP....b....--------......,.--...PP
PA.........--------.......---...PP
PP.XXXXX---------------------...PP
PP.XXXXX------------------......AP
PP.XXXXX--..,.......XXXXX-..~~~~PP
PA.XX-XX--..........XXXXX-.~~~~~PP
PP...-----..........XXXXX-.~~~~~AP
PP...----.....b.....XX-XX-.~~~~~PP
PP,.......,...........----..~~~.PP
PA....o..........,............b.PP
PPAPPPPPAPPPPPPPPPAPPPPPPAPPPPAPPP
PPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPP
"""


def outside(name, title, art):
    grid = [line for line in art.strip().split("\n")]
    width, height = len(grid[0]), len(grid)
    at = lambda letters: {(x, y) for y, line in enumerate(grid) for x, letter in enumerate(line) if letter in letters}
    ground = {(x, y): FLOWERS if noise(x, y, 4) > .93 else GRASS for y in range(height) for x in range(width)}
    ground |= {place: FLOWERS for place in at(",")}
    things = {(x, y): {"A": TREE, "P": PINE, "b": BUSH, "o": BOULDER, "s": SALT}[grid[y][x]] for x, y in at("APbos")}
    write(name, title, "campo", 16, width, height, [("chao", ground), ("terra", blend(at("-"), EARTH, width, height)), ("agua", blend(at("~"), WATER, width, height)), ("coisas", things)],
          [TREE, PINE, BUSH, BOULDER, SALT, *range(WATER, WATER + 47), BLOCK], hidden={place: BLOCK for place in at("X")})


# ---- a serra ----
SIDE = 256
PATH = [(20, 250), (22, 232), (60, 224), (92, 196), (72, 162), (110, 140), (150, 160), (188, 138), (176, 102), (206, 78), (226, 46), (226, 34)]
TRAILS = [((92, 196), (112, 210), (134, 204)), ((150, 160), (166, 178), (162, 198)), ((188, 138), (210, 146), (230, 138)), ((176, 102), (154, 90), (134, 96)), ((72, 162), (48, 158), (34, 170))]
GLADES = [(22, 234, 7), (60, 224, 8), (92, 196, 9), (110, 140, 11), (150, 160, 8), (188, 138, 8), (206, 78, 9), (226, 42, 12), (134, 204, 7), (162, 198, 7), (230, 138, 7), (134, 96, 7), (34, 170, 7), (176, 104, 15)]
PONDS = [(168, 98, 5), (186, 108, 5), (100, 134, 3), (216, 82, 3), (40, 228, 3), (150, 148, 3), (78, 206, 3)]

CLEAR = [(24, 245), (105, 136), (222, 47), (22, 228), (74, 165), (170, 149), (206, 75), (112, 136), (228, 41), (134, 202), (162, 197), (231, 136), (133, 94), (33, 168), (222, 39), (97, 191), (192, 132)]  # onde a cena põe alguma coisa: nem árvore nem pedra em volta


def along(points):
    for (x0, y0), (x1, y1) in zip(points, points[1:]):
        steps = int(math.hypot(x1 - x0, y1 - y0) * 2)
        for i in range(steps + 1):
            t = i / steps
            bend = math.sin(t * math.pi) * 5 * math.sin((x0 + y1) * .7)
            long = math.hypot(x1 - x0, y1 - y0)
            yield x0 + (x1 - x0) * t + (y1 - y0) / long * bend, y0 + (y1 - y0) * t - (x1 - x0) / long * bend


def disc(cells, x, y, r, seed):
    for j in range(int(y - r - 1), int(y + r + 2)):
        for i in range(int(x - r - 1), int(x + r + 2)):
            if 2 <= i < SIDE - 2 and 2 <= j < SIDE - 2 and math.hypot(i + .5 - x, j + .5 - y) < r - .9 + noise(i, j, seed) * 1.3:
                cells.add((i, j))


def mountain():
    open_, road, lake, marsh = set(), set(), set(), set()
    for x, y in along(PATH):
        disc(open_, x, y, 4.6, 1), disc(road, x, y, 1.9, 0)
    for trail in TRAILS:
        for x, y in along(trail):
            disc(open_, x, y, 3.2, 2)
    for x, y, r in GLADES:
        disc(open_, x, y, r, 3)
    clear = {(x + i, y + j) for x, y in CLEAR for i in (-1, 0, 1) for j in (-1, 0, 1, 2)}
    open_ |= clear
    for x in range(19, 23):                                  # a saída para a vila, na beira de baixo
        for y in range(246, SIDE):
            open_.add((x, y))
            if 19 < x < 22 or y < 254:
                road.add((x, y))
    for x, y, r in PONDS:
        disc(lake, x, y, r, 9)
    wide = clear | {(x + i, y + j) for x, y in road for i in (-1, 0, 1) for j in (-1, 0, 1)}
    lake = {(x, y) for x, y in lake - wide if sum((x + i, y + j) in lake - wide for i in (-1, 0, 1) for j in (-1, 0, 1)) > 5}
    for x, y in open_:
        if math.hypot(x - 176, y - 104) < 27:
            marsh.add((x, y))
    everywhere = [(x, y) for y in range(SIDE) for x in range(SIDE)]
    ground = {(x, y): FLOWERS if (x, y) in open_ and noise(x, y, 4) > .95 else GRASS for x, y in everywhere}
    things = {}
    for x, y in everywhere:
        luck = noise(x, y, 6)
        if (x, y) not in open_:
            if (x, y) not in lake:
                high = (255 - y + x) / 510 + (noise(x // 9, y // 9, 5) - .5) * .5  # quanto mais perto da mina, mais pinheiro e mais pedra
                things[x, y] = BOULDER if luck > .97 - high * .05 else TREE if high < .5 else PINE
        elif (x, y) not in wide and (x, y) not in lake:
            if luck > .975:
                things[x, y] = (REED, DEAD, REED)[int(noise(x, y, 7) * 3)] if (x, y) in marsh else (BUSH, BOULDER, STUB, BUSH)[int(noise(x, y, 7) * 3.99)]
    zones = {(x, y): 2 if (x, y) in marsh else 3 if y < 64 and x > 200 else 1 for x, y in open_ if y < 240}
    for x, y in zones:
        if any(math.hypot(x - i, y - j) < 8 for i, j in ((96, 194), (110, 140), (191, 135), (226, 40))):  # onde se descansa
            zones[x, y] = 0
    write("serra", "A serra", "campo", 16, SIDE, SIDE, [("chao", ground), ("terra", blend(road, EARTH, SIDE, SIDE)), ("agua", blend(lake, WATER, SIDE, SIDE)), ("coisas", things)],
          [TREE, PINE, BUSH, BOULDER, DEAD, SALT, STUB, *range(WATER, WATER + 47)],
          (("A mata", ("ratos", "ratos", "ratos-e-morcego")), ("O brejo", ("poco", "poco", "ratos-e-morcego")), ("O alto", ("chamine", "poco"))), {place: zone for place, zone in zones.items() if zone})


# ---- a mina e as casas ----
# # rocha ou parede  . chão  = trilho  p poça  s sal  b pedra  t toco  B barril
# nas casas: R tapete  C balcão  E estante  M mesa  L cama, a cabeceira  l cama, o pé  F fogão  V planta
LETTERS = {"=": 6, "p": 7, "s": 21, "b": 22, "t": 23, "B": 15, "R": 12, "C": 13, "E": 14, "M": 16, "L": 17, "l": 18, "F": 19, "V": 20}
MINES = {
    "galeria": ("A galeria", ("chamine", "poco", "chamine"), """
##############==################
##############==################
#####.......##==##........######
####........s.==..s........#####
####..........==............####
####..b.......==.......p....####
#####.........==...........#####
########......==......##########
##########....==....############
##########....==....############
######........==.........#######
####..........==...........#####
###...s.......==......b.....####
###...........==...B........####
####..........==..........######
######........==........########
#########.....==.....###########
##########....==....############
###########...==...#############
##############==################
"""),
    "escoras": ("As escoras", ("chamine", "escoras"), """
################..################
################..################
#########.......==......##########
########........==.......#########
########..b.....==.....s.#########
#########.......==......##########
################==################
################==################
#####......#####==#####.......####
####........###.==.###.........###
####..t.........==........p....###
####............==.............###
####........###.==.###...b.....###
#####......####.==.####.......####
##########.#####==#######.########
##########.#####==#######.########
######.........B==B...........####
#####...........==.............###
#####..p........==.......s....####
######..........==..........######
############....==....############
################==################
"""),
    "fogao": ("O fogão velho", (), """
################..################
################..################
############....==....############
##########......==......##########
####............==..........######
###..s..........==...........#####
###.......p.....==.....b......####
####............==............####
######....####..==..####.....#####
########.#####..==..#####.########
########.#####..==..#####.########
#####.......##..==..##.......#####
####.........#..==..#.........####
####..b.........==.......t....####
####............==............####
#####.......##..==..##.......#####
##############..==..##############
###########.....==.....###########
##########...B..==..B...##########
############....==....############
################==################
"""),
    "farol": ("O farol de dentro", (), """
############################
############################
##########........##########
#######..s........s..#######
#####..................#####
####....................####
####.s................s.####
####....................####
#####..................#####
######................######
########............########
###########......###########
############....############
############....############
#########..........#########
########....s..s....########
########............########
#########..........#########
############....############
#############==#############
"""),
}
HOUSES = {
    "casa-dalva": ("A casa da Dalva", "############\n############\n#LE...EF.V.#\n#l.........#\n#....RR..M.#\n#....RR....#\n#V........B#\n#####..#####"),
    "casa-tiao": ("A casa do Tião", "############\n############\n#LBB...FE..#\n#l.........#\n#...MM.....#\n#..........#\n#t........B#\n#####..#####"),
    "venda": ("A venda do Bento", "############\n############\n#EEE.EE.EEE#\n#..........#\n#CCCCCC....#\n#.....V..BB#\n#V.......BB#\n#####..#####"),
    "pouso": ("O pouso da Celeste", "##############\n##############\n#LVLVL...F.E.#\n#l.l.l.......#\n#........CCC.#\n#...RR.......#\n#...RR....MM.#\n#V..........V#\n######..######"),
}


def room(name, title, art, top, face, other, floors, foes=()):
    grid = art.strip().split("\n")
    width, height = len(grid[0]), len(grid)
    assert all(len(line) == width for line in grid), f"{name}: {[len(line) for line in grid]}"
    ground, things, zones = {}, {}, {}
    for y, line in enumerate(grid):
        for x, letter in enumerate(line):
            if letter == "#":
                below = y + 1 < height and grid[y + 1][x] != "#"
                ground[x, y] = (other[int(noise(x, y, 8) * len(other))] if noise(x, 0, 2) > .6 else face) if below else top
                continue
            ground[x, y] = floors[int(noise(x, y, 3) * len(floors))]
            if foes and 2 < y < height - 4:
                zones[x, y] = 1
            if letter in "=p":
                ground[x, y] = LETTERS[letter]
            elif letter != ".":
                things[x, y] = LETTERS[letter]
    write(name, title, "dentro", 8, width, height, [("chao", ground), ("coisas", things)], [0, 1, 2, 3, 8, 9, 10, *range(13, 24)], ((title, foes),) if foes else (), zones)


if __name__ == "__main__":
    outside("vila", "Cinzal", VILLAGE)
    mountain()
    for name, (title, foes, art) in MINES.items():
        room(f"mina-{name}", title, art, 0, 1, (2, 3), (4, 5, 4), foes)
    for name, (title, art) in HOUSES.items():
        room(name, title, art, 8, 9, (10,), (11,))
    sys.exit(0)
