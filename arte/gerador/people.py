# SPDX-License-Identifier: MIT
"""Quem anda pelo jogo: quatro pessoas vistas de cima em quatro direções, o herói de plataforma e três inimigos."""
import math

from draw import Canvas, blob, curve, line, oval, poly, rect, sheet

# --- vistos de cima

WALKER = (64, 80)
FACING = ("baixo", "cima", "esquerda", "direita")
POSES = ("parado", "pisca", "passo", "junto", "outro-passo", "junto-de-novo")
# Cada pessoa: pele, sombra da pele, cabelo, sombra do cabelo, roupa, sombra da roupa, calça, e o jeito do cabelo.
PEOPLE = {
    "heroi": ("skin2", "skin1", "earth1", "earth0", "red1", "red0", "water0", "curto"),
    "heroina": ("skin1", "skin0", "gold0", "red0", "plum1", "plum0", "night", "longo"),
    "anciao": ("skin2", "skin1", "stone3", "stone2", "water1", "water0", "earth0", "barba"),
    "guarda": ("skin0", "earth1", "stone2", "stone1", "grass1", "grass0", "stone0", "elmo"),
}


def walker(who, facing, pose):
    skin, skin_dark, hair, hair_dark, cloth, cloth_dark, trousers, style = PEOPLE[who]
    c = Canvas(*WALKER)
    step = {"passo": 1, "outro-passo": -1}.get(pose, 0)
    up = 0 if step else (-1.5 if pose.startswith("junto") else 0)   # o corpo sobe quando os pés se cruzam
    side, back = facing in ("esquerda", "direita"), facing == "cima"
    flip = facing == "esquerda"
    X = lambda shape: [[(64 - x, y) for x, y in part] for part in shape] if flip else shape
    c.fill(oval(32, 73, 16, 4.5), "ink", .25)
    # pernas
    if side:
        for swing, color in ((-step, "ink"), (step, trousers)):
            foot = (32 + swing * 8, 71 - (2 if swing < 0 else 0))
            c.fill(X(line([(32, 58), foot], 13)), "ink")
            c.fill(X(line([(32, 58), (foot[0], foot[1] - 3)], 7.5)), trousers if color != "ink" else trousers)
            c.fill(X(line([(foot[0] - 1, foot[1]), (foot[0] + 3, foot[1])], 6.5)), "earth0")
    else:
        for sign in (-1, 1):
            lift = 5 if step == sign else 0
            c.fill(line([(32 + sign * 6.5, 58), (32 + sign * 6.5, 71 - lift)], 13), "ink")
            c.fill(line([(32 + sign * 6.5, 58), (32 + sign * 6.5, 68 - lift)], 7.5), trousers)
            c.fill(line([(32 + sign * 6.5 - 1, 71 - lift), (32 + sign * 6.5 + 1, 71 - lift)], 6.5), "earth0")

    def arm(x, y, hx, hy):
        c.fill(X(line([(x, y), (hx, hy)], 12)), "ink")
        c.fill(X(line([(x, y), (hx, hy)], 6.5)), cloth_dark)
        c.fill(X(oval(hx, hy, 3.6)), skin)

    hy = 26 + up

    def mane():
        if style == "longo":
            c.draw(X(blob((14, hy - 2), (28, hy - 17), (42, hy - 4), (34, hy + 8), (28, hy + 25), (16, hy + 27), (11, hy + 12)) if side else
                     blob((15, hy - 2), (32, hy - 17), (49, hy - 2), (51, hy + 15), (45, hy + 27), (32, hy + 24), (19, hy + 27), (13, hy + 15))), hair, hair_dark)

    if not back:
        mane()
    if side:
        arm(31, 47 + up, 32 + step * 9, 57 + up)
    else:
        for sign in (-1, 1):
            arm(32 + sign * 12, 47 + up, 32 + sign * 14.5, 57 + up - (4 if step == -sign else 0))
    # tronco
    wide = 9.5 if side else 12.5
    trunk = blob((32 - wide + 2, 41 + up), (32 + wide - 2, 41 + up), (32 + wide, 52 + up), (32 + wide - .5, 61 + up), (32 - wide + .5, 61 + up), (32 - wide, 52 + up))
    c.draw(X(trunk), cloth, cloth_dark)
    c.inside(X(trunk))
    c.fill(X(rect(16, 55.5 + up, 32, 3.6)), "earth0")
    if not back:
        c.fill(X(rect(37 if side else 29.5, 55 + up, 5, 4.6, 1)), "gold1")
    c.clip = None
    if side:
        arm(31, 48 + up, 31 - step * 9, 57.5 + up)
    # cabeça
    if back:
        mane()
    head = oval(32, hy, 16.5, 15.5)
    c.draw(X(head), skin, skin_dark)
    if side:
        c.draw(X(oval(29.5, hy + 3.5, 3, 3.8)), skin_dark, line_=0)
    # rosto
    if not back:
        eyes = (39.5,) if side else (25.5, 38.5)
        for x in eyes:
            if pose == "pisca":
                c.fill(X(line([(x - 2, hy + 4), (x + 2, hy + 4)], 2)), "ink")
            else:
                c.fill(X(oval(x, hy + 3.5, 2.5, 3.6)), "ink")
                c.fill(oval((64 - x if flip else x) + .8, hy + 2.2, 1), "white")
        for x in ((36,) if side else (21.5, 42.5)):
            c.fill(X(oval(x, hy + 8.5, 2.8, 1.8)), "red2", .6)
        if style != "barba":
            c.fill(X(line(curve((39.5, hy + 9.5), (41.5, hy + 10.2), (43.5, hy + 9.2)) if side else curve((29.5, hy + 9), (32, hy + 10.5), (34.5, hy + 9)), 1.7)), "red0")
    c.inside(X(line(head[0], 3, closed=True) + head))
    if style == "barba" and not back:
        c.draw(X(blob((16, hy + 6), (25, hy + 9), (32, hy + 7.5), (39, hy + 9), (48, hy + 6), (44, hy + 18), (32, hy + 24), (20, hy + 18)) if not side else
                 blob((26, hy + 5), (35, hy + 9), (42, hy + 7), (52, hy + 7), (46, hy + 20), (34, hy + 22))), hair, hair_dark, line_=0)
        c.fill(X(line([(40, hy + 10.5), (44, hy + 10.5)] if side else [(29.5, hy + 11), (34.5, hy + 11)], 1.7)), "red0")
    # cabelo
    if back:
        c.fill(rect(8, hy - 20, 48, 29 if style != "longo" else 40), hair)
        for x in (24, 32, 40):
            c.fill(line(curve((x, hy - 6), (x + (x - 32) * .12, hy), (x + (x - 32) * .1, hy + 5)), 1.8), hair_dark)
    elif style == "elmo":
        pass
    elif side:
        c.fill(X(blob((8, hy - 20), (44, hy - 20), (52, hy - 4), (43, hy - 6), (36, hy - 5), (29, hy - 1), (26, hy + 7), (18, hy + 11), (8, hy + 8))), hair)
    elif style == "barba":
        for sign in (-1, 1):
            c.fill(blob((32 + sign * 18, hy - 10), (32 + sign * 11, hy - 8), (32 + sign * 13, hy + 4), (32 + sign * 18, hy + 8)), hair)
    else:
        c.fill(blob((10, hy - 20), (54, hy - 20), (52, hy + 2), (45, hy - 2), (40, hy - 6), (30, hy - 3), (22, hy - 5), (18, hy + 1), (12, hy + 4)), hair)
    if style != "elmo" and (style != "barba" or back or side):
        c.fill(X(line(curve((22, hy - 9), (28, hy - 12.5), (35, hy - 12.5)), 2.4)), hair_dark, .55)
    c.clip = None
    if style == "elmo":
        dome = [[(x, min(y, hy - 3 if not back else hy + 8)) for x, y in oval(32, hy - 1, 18, 17)[0]]]
        c.draw(X(dome), hair, hair_dark, "stone3")
        if not back:
            c.draw(X(rect(13, hy - 7, 38, 4.5, 2)), "gold1", line_=2)
        c.draw(X(rect(29.5, hy - 21.5, 5, 7.5, 2.5)), "red1", line_=2)
    return c


def walkers(who):
    return sheet([walker(who, facing, pose) for facing in FACING for pose in POSES], len(POSES))


def walker_frames(name):
    """As animações da folha de quadros: parado, que pisca, e andar, com o aviso do passo, para cada direção."""
    out = [f'# SPDX-License-Identifier: MIT\n\n[folha]\nformato = 1\nimagem = "{name}.png"\ngrade.quadro = [{WALKER[0]}, {WALKER[1]}]\ngrade.colunas = {len(POSES)}\n']
    for row, facing in enumerate(FACING):
        at = row * len(POSES)
        out.append(f"\n[para-{facing}]\nquadros = [{at}, {at + 1}]\ntempo = [2.6, 0.14]\nrepete = true\n")
        out.append(f"\n[anda-{facing}]\nquadros = [{at + 2}, {at + 3}, {at + 4}, {at + 5}]\ntempo = 0.14\nrepete = true\naviso.passo = [0, 2]\n")
    return "".join(out)


# --- de lado

JUMPER = (96, 96)
# Cada quadro: altura do quadril, inclinação do tronco, e o pé e a mão de trás e da frente, medidos do quadril e do ombro; por último, os olhos.
MOVES = (
    ("para", (0, 0, (-5, 24), (6, 24), (-4, 17), (6, 17), True)), ("para", (1, 0, (-5, 23), (6, 23), (-4, 18), (6, 18), True)),
    ("para", (0, 0, (-5, 24), (6, 24), (-4, 17), (6, 17), False)),
    ("anda", (1, 3, (-16, 20), (16, 22), (14, 11), (-12, 13), True)), ("anda", (2.5, 3, (-12, 14), (9, 21.5), (8, 15), (-5, 16), True)),
    ("anda", (-1, 3, (3, 15), (-2, 25), (0, 17), (2, 17), True)),
    ("anda", (1, 3, (16, 22), (-16, 20), (-12, 13), (14, 11), True)), ("anda", (2.5, 3, (9, 21.5), (-12, 14), (-5, 16), (8, 15), True)),
    ("anda", (-1, 3, (-2, 25), (3, 15), (2, 17), (0, 17), True)),
    ("abaixa", (8, 2, (-8, 16), (8, 16), (-10, 12), (-2, 15), True)),
    ("sobe", (-6, 3, (-10, 21), (7, 13), (-12, 8), (12, -12), True)),
    ("topo", (-8, 1, (-9, 15), (8, 14), (-14, 2), (14, 0), True)),
    ("cai", (-6, -2, (-6, 21), (10, 17), (-13, -9), (13, -8), True)),
    ("golpe", (1, -4, (-9, 23), (9, 23), (-6, 14), (-12, -11), True)), ("golpe", (2, 6, (-13, 21.5), (13, 22), (-10, 12), (18, 3), True)),
    ("machuca", (0, -7, (-3, 23), (12, 21), (-14, -3), (10, -6), False)),
)


def jumper(pose, sword=0):
    low, lean, *ends, awake = pose
    back_foot, front_foot, back_hand, front_hand = ends
    c = Canvas(*JUMPER)
    hx, hy = 41, 64 + low
    sx, sy = hx + lean, hy - 17

    def leg(foot, color):
        fx, fy = hx + foot[0], hy + foot[1]
        bend = max(0, 24 - math.hypot(*foot)) * .8
        knee = ((hx + fx) / 2 + bend + 1, (hy + fy) / 2 - bend * .2)
        path = curve((hx, hy), knee, (fx, fy - 2))
        c.fill(line(path, 14) + line([(fx - 1, fy), (fx + 5, fy)], 12.5), "ink")
        c.fill(line(path, 8), color)
        c.fill(line([(fx - 1, fy), (fx + 5, fy)], 6.5), "earth0")

    def arm(hand, color):
        tx, ty = sx + hand[0], sy + 2 + hand[1]
        path = curve((sx, sy + 2), ((sx + tx) / 2 - 2, (sy + ty) / 2 + 3), (tx, ty))
        c.fill(line(path, 12.5), "ink")
        c.fill(line(path, 6.5), color)
        c.fill(oval(tx, ty, 4), "skin2")

    # A capa balança para trás quando ele corre ou cai.
    blow = {True: 5, False: 0}[abs(back_foot[0]) > 9 or low < -3]
    c.draw(blob((sx - 2, sy - 2), (sx - 10, sy + 6), (sx - 14 - blow * 1.6, sy + 20 - blow * 1.3), (sx - 9 - blow, sy + 25 - blow), (sx + 2, sy + 16)), "gold1", "gold0")
    arm(back_hand, "red0")
    leg(back_foot, "night")
    leg(front_foot, "water0")
    trunk = blob((sx - 7, sy - 3), (sx + 7, sy - 3), (sx + 9, sy + 8), (hx + 8, hy + 3), (hx - 8, hy + 3), (sx - 9, sy + 8))
    c.draw(trunk, "red1", "red0")
    c.inside(trunk)
    c.fill(rect(hx - 14, hy - 3, 30, 4), "earth0")
    c.fill(rect(hx + 2, hy - 3.5, 5, 5, 1), "gold1")
    c.clip = None
    if sword:
        tx, ty = sx + front_hand[0], sy + 2 + front_hand[1]
        a = math.radians(-115 if sword == 1 else 5)
        reach = lambda far: (tx + far * math.cos(a), ty + far * math.sin(a))
        c.fill(line([reach(2), reach(23)], 9), "ink")
        c.fill(line([reach(4), reach(23)], 4.5), "stone3")
        cross = [(reach(5)[0] - 5 * math.sin(a), reach(5)[1] + 5 * math.cos(a)), (reach(5)[0] + 5 * math.sin(a), reach(5)[1] - 5 * math.cos(a))]
        c.fill(line(cross, 6.5), "ink")
        c.fill(line(cross, 3), "gold1")
    arm(front_hand, "red0")
    # cabeça, com o cabelo e a faixa
    kx, ky = sx + 3 + lean * .5, sy - 18
    head = oval(kx, ky, 15, 14)
    c.draw(head, "skin2", "skin1")
    c.fill(oval(kx - 2, ky + 3, 2.6, 3.4), "skin1")
    if awake:
        c.fill(oval(kx + 7, ky + 2.5, 2.3, 3.5), "ink")
        c.fill(oval(kx + 7.8, ky + 1.2, .9), "white")
    else:
        c.fill(line([(kx + 5, ky + 3), (kx + 9.5, ky + 3)], 2), "ink")
    c.fill(oval(kx + 4, ky + 7.5, 2.5, 1.6), "red2", .6)
    c.fill(line(curve((kx + 8, ky + 8.5), (kx + 10, ky + 9), (kx + 11.5, ky + 8)), 1.7), "red0")
    c.draw(blob((kx + 15, ky - 5), (kx + 7, ky - 15), (kx - 7, ky - 16), (kx - 17, ky - 8), (kx - 18, ky + 3), (kx - 12, ky + 9), (kx - 7, ky + 2), (kx - 3, ky - 5), (kx + 6, ky - 4)), "earth1", "earth0", line_=2.6)
    c.fill(line(curve((kx - 13, ky - 3), (kx, ky - 7), (kx + 14, ky - 5)), 4), "gold1")
    return c


def jumpers():
    swords = iter((1, 2))
    return sheet([jumper(pose, next(swords) if name == "golpe" else 0) for name, pose in MOVES], 8)


JUMPER_FRAMES = f"""# SPDX-License-Identifier: MIT

[folha]
formato = 1
imagem = "heroi-de-lado.png"
grade.quadro = [{JUMPER[0]}, {JUMPER[1]}]
grade.colunas = 8

[para]
quadros = [0, 1, 0, 1, 0, 2]
tempo = [0.5, 0.5, 0.5, 0.5, 0.5, 0.14]
repete = true

[anda]
quadros = [3, 4, 5, 6, 7, 8]
tempo = 0.09
repete = true
aviso.passo = [0, 3]

[pula]
quadros = [9, 10, 11]
tempo = [0.06, 0.18, 0.12]
repete = false
aviso.salto = [1]

[cai]
quadros = [12]
tempo = 0.1
repete = true

[pousa]
quadros = [9]
tempo = 0.1
repete = false

[golpe]
quadros = [13, 14]
tempo = [0.1, 0.18]
repete = false
aviso.golpe = [1]

[machuca]
quadros = [15]
tempo = 0.3
repete = false
"""

# --- inimigos

ENEMY = (64, 64)
ENEMIES = ("geleia", "morcego", "besouro")


def jelly(frame):
    c = Canvas(*ENEMY)
    w, h, up = ((21, 30, 0), (24, 24, 0), (18, 35, 5), (19, 33, 9))[frame]
    base = 57 - up
    c.fill(oval(32, 58, 20 - up, 4.5), "ink", .25)
    body = blob((32 - w, base - 4), (32 - w * .92, base - h * .5), (32 - w * .5, base - h * .93), (32, base - h), (32 + w * .5, base - h * .93),
                (32 + w * .92, base - h * .5), (32 + w, base - 4), (32 + w * .6, base), (32 - w * .6, base))
    c.draw(body, "grass2", "grass1", "grass3", away=(3.5, 5))
    c.fill(oval(32 - w * .45, base - h * .74, 4.5, 3), "white", .9)
    for x in (26, 40):
        c.fill(oval(x, base - h * .42, 3, 4.4), "ink")
        c.fill(oval(x + 1, base - h * .42 - 1.6, 1.2), "white")
    c.fill(line(curve((29.5, base - h * .2), (33, base - h * .15), (36.5, base - h * .2)), 2.2), "grass0")
    return c


def bat(frame):
    c = Canvas(*ENEMY)
    tip, bob = ((-15, 2), (-3, 0), (13, -3), (-3, 0))[frame]
    y = 30 + bob
    for sign in (-1, 1):
        s = lambda dx, dy: (32 + sign * dx, y + dy)
        c.draw(poly(s(6, -4), s(15, tip * .7 - 6), s(28, tip - 2), s(25, tip * .6 + 7), s(19, tip * .35 + 4), s(16, tip * .2 + 10), s(11, 5), s(6, 9)), "plum1", "plum0")
        c.fill(line([s(8, -2), s(16, tip * .6 - 2), s(25, tip)], 2), "plum0")
        c.draw(poly(s(3, -9), s(7, -20), s(12, -7)), "plum1", line_=2.6)
    c.draw(oval(32, y, 12.5, 12), "plum1", "plum0", "plum2")
    for x in (27, 37):
        c.fill(oval(x, y - 1, 3.4, 4), "gold2")
        c.fill(oval(x + .3, y, 1.6, 2.6), "ink")
    for x in (28.5, 35.5):
        c.fill(poly((x - 2, y + 5.5), (x + 2, y + 5.5), (x, y + 10)), "white")
    return c


def beetle(frame):
    c = Canvas(*ENEMY)
    c.fill(oval(31, 58, 22, 4), "ink", .25)
    for i, x in enumerate((18, 30, 42)):
        swing = (-4, 0, 4, 0)[(frame + 2 * i) % 4]
        lift = 3 if (frame + 2 * i) % 4 == 1 else 0
        c.fill(line([(x, 46), (x + swing, 56 - lift)], 7.5), "ink")
        c.fill(line([(x, 46), (x + swing, 55.5 - lift)], 2.5), "earth1")
    bob = (0, 1, 0, 1)[frame]
    c.draw(oval(49.5, 42 + bob, 10, 10), "earth2", "earth1")
    c.fill(line(curve((52, 34 + bob), (55, 27 + bob), (60, 26 + bob)), 3), "ink")
    c.fill(oval(52.5, 41 + bob, 2.6, 3.6), "ink")
    c.fill(oval(53.3, 39.6 + bob, 1), "white")
    shell = [[(x, min(y, 50 + bob)) for x, y in oval(25, 44 + bob, 19.5, 23)[0]]]
    for x, top in ((12, 20), (25, 12), (38, 21)):
        c.draw(poly((x - 6, top + 12 + bob), (x + (x - 25) * .25, top + bob), (x + 6, top + 12 + bob)), "gold2", "gold1", line_=2.6)
    c.draw(shell, "red1", "red0", "red2", away=(3, 4.5))
    c.inside(shell)
    for x, y, r in ((15, 38, 4), (27, 31, 4.5), (35, 42, 3.4), (23, 46, 3)):
        c.fill(oval(x, y + bob, r, r * .9), "red0")
    c.clip = None
    return c


def enemies():
    return sheet([draw(frame) for draw in (jelly, bat, beetle) for frame in range(4)], 4)


ENEMY_FRAMES = f'# SPDX-License-Identifier: MIT\n\n[folha]\nformato = 1\nimagem = "inimigos.png"\ngrade.quadro = [{ENEMY[0]}, {ENEMY[1]}]\ngrade.colunas = 4\n' + "".join(
    f"\n[{name}]\nquadros = [{', '.join(map(str, range(4 * i, 4 * i + 4)))}]\ntempo = {seconds}\nrepete = true\n" for i, (name, seconds) in enumerate(zip(ENEMIES, ("[0.24, 0.12, 0.12, 0.2]", "0.1", "0.13"))))
