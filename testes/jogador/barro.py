# SPDX-License-Identifier: MIT
"""O que Barro e Brasa, de demos/barro-e-brasa, tem além do que `conferir.py demo` cobra de toda demo.
Uso: barro.py <atelie_walk_test> <letra.ttf>                       sem placa nem janela
         o mesmo percurso com os efeitos e os sons desligados acaba na mesma partida; joga-se também só com o dedo e só com o controle; o fim não se perde;
         partida estragada não some sem aviso; o jogo pausa em qualquer momento; e, com entradas ao acaso, ninguém fica preso, fora do mapa ou sem comando, e o guardado é o jogado
     barro.py <atelie_walk_test> <letra.ttf> --refazer             põe quem joga (testes/apoio/player.lua) numa cópia do jogo, anota o que ele aperta e grava testes/percurso.txt: é o que se faz depois de mudar o jogo de propósito
     barro.py <atelie_walk_test> <letra.ttf> --acaso SEMENTE QUANTAS   só as entradas ao acaso, tantas partidas, a partir dessa semente"""
import json
import os
import random
import re
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parents[1] / "ferramentas"))
from demo import match_of, read_route  # noqa: E402

GAME = HERE.parents[1] / "demos/barro-e-brasa"
ROUTE = GAME / "testes/percurso.txt"
KEPT = "atelie/Barro-e-Brasa"                                # dentro da pasta da pessoa
# Tudo o que se liga e desliga, desligado.
QUIET = """[opcoes]
formato = 1
efeitos.reduzido = true
som.geral = 0
som.efeitos = 0
som.musica = 0
""" + "".join(f"efeitos.{name} = false\n" for name in ("deslizar", "rodar", "crescer", "escurecer", "tremer", "poeira"))

# ---- o percurso: o que se aperta em cada tela. Quem joga só sabe jogar; as telas param o jogo, e ele com ele.
BEGIN = """espera 20
foto menu
aperta pular                 # Jogo novo
"""
AGAIN = """espera 20
aperta pular                 # Continuar
"""
SCREENS = {
    "duplo": """espera 20
foto achado
botao GPAD_START             # o Start pausa também aqui
espera 5
botao GPAD_B                 # e o B volta ao achado
espera 5
botao GPAD_A
""",
    "achado": "espera 20\naperta pular\n",
    "sair": """aperta pausa
espera 5
aperta direita direita pular # para o menu
espera 40
foto guardada
aperta baixo pular           # Jogo novo pergunta antes
espera 5
foto pergunta
aperta pausa                 # e o Esc não começa outra
espera 5
aperta pular                 # Continuar
""",
    "pausa": """aperta pausa
espera 10
foto mapa
aperta direita pular         # as Opções
espera 5
foto opcoes
botao GPAD_B
espera 5
aperta esquerda pular        # voltar ao jogo
""",
    "fim": """espera 20
foto fim
aperta pular                 # continuar explorando
segura esquerda
espera 90
solta esquerda
foto depois
botao GPAD_START
espera 5
aperta direita direita pular
espera 40                    # quem venceu também pode continuar
""",
}
ALONE = ("duplo", "achado", "fim")                           # as que abrem sozinhas: começam quando o jogo para


class Walk:
    """Joga sem placa nem janela."""

    def __init__(self, program, font, place):
        self.program, self.font, self.place = program, font, Path(place)

    def run(self, moments, home, game=GAME):
        """O que o jogo disse em cada quadro, [(quadro, linha)], e o resumo do fim."""
        file = self.place / "momentos.txt"
        file.write_text("atelie-momentos 1\n" + "\n".join(moments) + "\n")
        env = os.environ | {"XDG_DATA_HOME": str(self.place / home), "LC_ALL": "pt_BR.UTF-8"}
        done = subprocess.run([self.program, game, self.font, file], env=env, capture_output=True, text=True, timeout=300)
        said = [(int(n), line) for n, line in re.findall(r"^(\d+) (.*)$", done.stdout, re.M)]
        assert "DEFEITO" not in done.stdout and done.returncode == 0, "\n".join(line for line in done.stdout.splitlines() if "TECLAS" not in line)[-1500:] + done.stderr[-500:]
        return said, re.search(r"^fim: .*$", done.stdout, re.M)[0]

    def orders(self, text, home, game=GAME):
        """O mesmo, com as ordens de um percurso, que ferramentas/demo.py entende."""
        file = self.place / "ordens.txt"
        file.write_text(text, encoding="utf-8")
        for life in read_route(file):
            out = self.run([moment for moments, _ in life for moment in moments], home, game)
        return out

    def saved(self, home):
        return match_of(self.place / home)

    def kept(self, home):
        return self.place / home / KEPT


def length(text, place):
    file = place / "pedaco.txt"
    file.write_text(text, encoding="utf-8")
    return sum(len(moments) for moments, _ in read_route(file)[0])


# ---- gravar o percurso

def write_keys(frames, marks):
    """As ordens que apertam, em cada quadro, essas ações."""
    lines, held, still = [], [], 0

    def flush():
        nonlocal still
        if still:
            lines.append(f"espera {still}")
        still = 0
    for i, keys in enumerate([*frames, []]):
        if up := [key for key in held if key not in keys]:
            flush(), lines.append("solta " + " ".join(up))
        if down := [key for key in keys if key not in held]:
            flush(), lines.append("segura " + " ".join(down))
        held = list(keys)
        if i in marks:
            flush(), lines.append(f"foto {marks[i]}")
        still += i < len(frames)
    flush()
    return "".join(line + "\n" for line in lines)


def record(walk):
    """Joga com quem joga no lugar dos controles. Cada tela que aparece pede mais uma volta, com o que se aperta nela."""
    game = walk.place / "gravar"
    shutil.copytree(GAME, game)
    shutil.copyfile(GAME / "testes/apoio/player.lua", game / "scripts/controls.lua")
    lives, before = [], walk.place / "antes"
    before.mkdir()
    while not lives or "fim" not in lives[-1]:
        text, after, played = BEGIN if not lives else AGAIN, 0, 0
        while True:
            shutil.rmtree(walk.place / "volta", ignore_errors=True)
            shutil.copytree(before, walk.place / "volta")
            start = length(text, walk.place)
            said, _ = walk.orders(text + "espera 12000\n", "volta", game)
            pressed = {n: line.split()[1:] for n, line in said if line.startswith("TECLAS") and n >= start}
            lost = [(n, line) for n, line in said if line.startswith("TECLAS") and line.split()[1:] and n < start and n >= start - after]
            assert not lost, f"quem joga já apertava, com a tela de antes ainda se fechando: falta um rest depois dela, em player.lua: {lost[:2]}"
            marks = {n + 6 - start: line.split()[1] for n, line in said if line.startswith("FOTO") and n >= start}
            asked = [(n, line.split()[1]) for n, line in said if line.startswith("TELA")][played:]
            if not asked:
                raise AssertionError(f"parou no meio: {[line for _, line in said if not line.startswith('TECLAS')][-5:]}")
            when, name = asked[0]
            if name in ALONE:                                # abriu, e quem joga parou de apertar
                when = next(n for n in sorted(pressed) if n >= when and n + 1 not in pressed)
            text += write_keys([pressed.get(n, []) for n in range(start, when + 1)], marks)
            played += 1
            print(f"  {name}, no quadro {when}", flush=True)
            if name == "reabrir":
                played_by_hand = walk.saved("volta")
                shutil.rmtree(walk.place / "volta")
                shutil.copytree(before, walk.place / "volta")
                walk.orders(text, "volta")
                assert walk.saved("volta") == played_by_hand, f"o que se gravou não repete o que ele jogou: {walk.saved('volta')}, e não {played_by_hand}"
                shutil.rmtree(before)
                shutil.copytree(walk.place / "volta", before)
                break
            text += SCREENS[name]
            after = length(SCREENS[name], walk.place)
            if name == "fim":
                text += "# fim\n"
                break
        lives.append(text)
    ROUTE.write_text("# Uma partida inteira, do menu ao fim, e a volta ao menu. As ordens estão em ferramentas/demo.py.\n"
                     "# Quem a jogou foi testes/apoio/player.lua: não se edita à mão. Para gravar outra: testes/jogador/barro.py, com --refazer.\n" + "reabrir\n".join(lives).replace("# fim\n", ""), encoding="utf-8")


# ---- as provas

def quiet(walk):
    """Quem desliga os efeitos e os sons chega à mesma partida."""
    walk.orders(ROUTE.read_text(encoding="utf-8"), "comum")
    walk.kept("quieta").mkdir(parents=True)
    (walk.kept("quieta") / "opcoes.toml").write_text(QUIET)
    said, _ = walk.orders(ROUTE.read_text(encoding="utf-8"), "quieta")
    assert "efeitos.tremer = false" in (walk.kept("quieta") / "opcoes.toml").read_text() and not any("opções" in line for _, line in said), f"as opções desligadas não valeram: {said[:5]}"
    saved = walk.saved("comum")
    assert saved == walk.saved("quieta"), f"sem efeitos e sem som, a partida acabou de outro jeito: {walk.saved('quieta')}, e não {saved}"
    game = saved["jogo"]
    assert game["boss"] and set(game["skills"]) == {"duplo", "garra", "peso"} and set(game["doors"]) == {"a", "b", "c"} and len(game["seen"]) == 15 and len(game["jugs"]) == 2, f"o percurso não passa por tudo: {game}"


def one_hand(walk):
    """Sem teclado: começa, anda até o forninho, que guarda a partida, abre o mapa e volta ao menu. Uma vez com o dedo, e outra com o controle."""
    def touch(x, y):
        return [f" dedo 1 {x} {y}"] * 2 + [""] * 4

    def press(*keys):
        return [line for key in keys for line in (f" tecla {key}", "", "")]
    drag = [f" dedo 1 {300 + min(i * 12, 120)} 400" for i in range(75)]
    for name, lines in {
        "dedo": touch(640, 361) + [""] * 50 + drag + [""] * 30 + touch(500, 400) + [""] * 60 + touch(1190, 43) + [""] * 5 + touch(879, 519) + [""] * 20,
        "controle": press("GPAD_A") + [""] * 50 + [" eixo GPAD_LX 1"] * 70 + [""] * 30 + press("GPAD_A") + [""] * 60 + press("GPAD_START", "GPAD_RIGHT", "GPAD_RIGHT", "GPAD_A") + [""] * 20,
    }.items():
        _, end = walk.run([f"0.016666668{line}" for line in [" tela 1280 720 3.7795277", *[""] * 10, *lines]], name)
        saved = walk.saved(name)["jogo"]
        assert saved["x"] > 100 and "em cenas/menu.cena.toml" in end, f"{name}: não chegou ao forninho, ou não voltou ao menu: {saved}, {end}"


def damaged(walk):
    """Partida estragada, sem cópia: Jogo novo pergunta antes de gravar por cima."""
    for name, more, same in (("pergunta", "", True), ("aceita", "aperta baixo pular\nespera 30\n", False)):
        file = walk.kept(f"estragada-{name}") / "automatico.partida.toml"
        file.parent.mkdir(parents=True)
        file.write_text("isto não é uma partida\n")
        _, end = walk.orders("espera 10\naperta pular\nespera 10\n" + more, f"estragada-{name}")
        assert (file.read_text() == "isto não é uma partida\n") == same and ("em cenas/menu.cena.toml" in end) == same, f"partida estragada, {name}: {end}"


def ending(walk, game):
    """O fim chega sempre: para quem corre para a saída logo depois do último golpe, e para quem fecha o jogo antes de ele aparecer e continua. A grade só abre com ele."""
    text = ROUTE.read_text(encoding="utf-8")
    won = text[:text.index("foto vitoria")]
    won += "solta " + " ".join(held) + "\n" if (held := [key for key in ("esquerda", "direita", "baixo", "pular", "agir") if won.count(f" {key}") and last_order(won, key) == "segura"]) else ""
    leave = "espera 10\naperta pausa\nespera 20\n"           # na tela do fim, o Esc vai para o menu
    run = won + "segura esquerda\nespera 300\n"
    said, _ = walk.orders(run + "solta esquerda\nespera 5\naperta pular\nsegura esquerda\nespera 120\nsolta esquerda\n", "grade", game)
    rooms = [(n, more.split()[0]) for n, what, more in told(said) if what == "aqui"]
    seen = next(n for n, what, more in told(said) if what == "botão" and more == "explorar")
    inside = next(n for n, room in reversed(rooms) if n < seen and room != "f5")
    assert seen - inside > 1000 and [1 for n, room in rooms if n > seen and room != "f5"], f"a grade do Fole se abriu antes do fim, no quadro {inside}, ou não se abriu com ele, no {seen}"
    _, end = walk.orders(won + "segura esquerda\nespera 300\nsolta esquerda\n" + leave, "foge")
    saved = walk.saved("foge")
    assert "em cenas/menu.cena.toml" in end and saved["acabou"] and saved["jogo"]["boss"], f"quem corre para a saída não vê o fim: {saved}, {end}"
    walk.orders(won + "espera 40\n", "fecha")
    saved = walk.saved("fecha")
    assert saved["jogo"]["boss"] and not saved["acabou"], f"a vitória não se guardou na hora: {saved}"
    _, end = walk.orders("espera 10\naperta pular\nespera 330\n" + leave, "fecha")
    saved = walk.saved("fecha")
    assert "em cenas/menu.cena.toml" in end and saved["acabou"], f"quem fecha o jogo antes do fim e continua não o vê: {saved}, {end}"


def last_order(text, key):
    """A última ordem que fala desta ação, `segura` ou `solta`."""
    return re.findall(rf"^(segura|solta|aperta)(?: \w+)* {key}\b", text, re.M)[-1]


# ---- entradas ao acaso

KEYS = ["K_A", "K_D", "K_S", "K_SPACE", "K_E", "GPAD_LEFT", "GPAD_RIGHT", "GPAD_A", "GPAD_X"]
SCREEN_KEYS = ["K_ESCAPE", "GPAD_START", "GPAD_B", "K_ENTER", "K_SPACE", "K_DOWNARROW", "K_UPARROW", "K_LEFTARROW", "K_RIGHTARROW", "K_BACKSPACE"]


def by_chance(luck, steps):
    """O que alguém aperta sem pensar: anda um bom pedaço para um lado, pula, bate, e a qualquer momento pausa, volta, escolhe ou encosta o dedo."""
    moments, way, restless = [], luck.choice(KEYS[:2]), luck.choice((.02, .08, .4))   # há quem quase só jogue, e quem não largue os botões
    while len(moments) < steps:
        if luck.random() < .12:
            way = luck.choice(KEYS[:2])
        held = [way] * (luck.random() < .8) + [key for key in KEYS[2:] if luck.random() < .22]
        moments += ["".join(f" tecla {key}" for key in held)] * luck.choice((1, 3, 8, 20, 45))
        if luck.random() < .3:
            moments += [""] * luck.choice((1, 2, 10))
        for _ in range(luck.choice((1, 2, 4)) if luck.random() < restless else 0):
            moments += [f" tecla {luck.choice(SCREEN_KEYS)}"] * luck.choice((1, 3)) + [""] * luck.choice((1, 2, 6, 30))
        if luck.random() < .1:
            moments += [f" dedo 1 {luck.randrange(1280)} {luck.randrange(720)}"] * luck.choice((2, 12)) + ["", ""]
    return ["0.016666668" + (" tela 1280 720 3.7795277" if i == 0 else "") + more for i, more in enumerate(moments[:steps])]


def watched(walk, name, options):
    """A cópia do jogo com quem vigia. Nas entradas ao acaso, as Opções ficam fechadas: trocar as teclas é prova do motor, e aqui estragaria a conta de quem aperta."""
    game = walk.place / name
    shutil.copytree(GAME, game)
    with open(game / "scripts/jogo.lua", "a", encoding="utf-8") as script:
        script.write("\n" + (GAME / "testes/apoio/watch.lua").read_text(encoding="utf-8"))
    for name in () if options else ("menu", "pausa"):
        file = game / f"telas/{name}.tela.toml"
        file.write_text(file.read_text(encoding="utf-8").replace("[opcoes]\n", "[opcoes]\nativo = false\n"), encoding="utf-8")
    return game


FAR = {"b5": (5, 9), "c1": (3, 9), "c3": (3, 9), "c5": (3, 9)}   # coluna, e fileira do chão


def stages(walk):
    """Pastas da pessoa em vários pontos da partida: do zero, de cada vez que o percurso fecha o jogo, da porta do chefe, de quem já venceu, e das salas a que o acaso não chega."""
    text = ROUTE.read_text(encoding="utf-8")
    for name, upto in (("zero", 0), ("garra", text.index("foto guardada")), ("peso", text.index("reabrir\n")), ("chefe", text.index("foto chefe")), ("venceu", len(text))):
        if upto:
            walk.orders(text[:upto], f"ponto-{name}")
        else:
            (walk.place / f"ponto-{name}").mkdir()
        yield name
    for room, place in FAR.items():                          # a partida de `peso`, posta nessa sala por uma cópia do jogo que só faz isso
        game = walk.place / f"por-{room}"
        shutil.copytree(GAME, game)
        with open(game / "scripts/jogo.lua", "a", encoding="utf-8") as script:
            script.write(f"""
function comeco()
  world = rooms.load(ler_texto("salas/mundo.txt"), function(id) return ler_texto("salas/" .. id .. ".txt") end)
  local kept, to = recuperar(), world.rooms.{room}
  state.rest(kept.jogo, to.id, to.left + {place[0]} * T + 8, to.top + {place[1]} * T)
  assert(not guardar(kept))
  fechar_jogo()
end""")
        shutil.copytree(walk.place / "ponto-peso", walk.place / f"ponto-{room}")
        walk.orders("espera 10\naperta pular\nespera 10\n", f"ponto-{room}", game)
        assert walk.saved(f"ponto-{room}")["jogo"]["room"] == room
        yield room


def told(said):
    return [(n, *line.split(" ", 2)[1:]) for n, line in said if line.startswith("VIGIA")]


def check_told(lines, kept, where, again=False):
    """Nenhum defeito, e o que se abre ou se recupera é o último guardado. Com `again`, só se continuou: partida nova não serve. Devolve o último guardado."""
    for n, what, more in lines:
        assert what != "defeito", f"{where}, quadro {n}: {more}"
        if what == "guardou":
            kept = more
        elif what == "abriu":
            assert kept is None or more == kept or fresh(more) and not again, f"{where}, quadro {n}: abriu {more}, e o guardado era {kept}"
            kept = more
        elif what == "voltou":
            falls, state = more.split(" ", 1)
            assert state == kept.split(" ", 1)[1], f"{where}, quadro {n}: apagou-se e voltou a {state}, e o guardado era {kept}"
    return kept


def fresh(state):
    return state.startswith("0 ") and "seen={b1=true}" in state and "room=b1" in state


def pauses(walk, game):
    """O jogo pausa e volta de onde estava também quando ele não ouve quem joga: na troca de sala, na luta, na brasa que se apaga e entre a vitória e o fim."""
    first, last = read_route(ROUTE)
    begin, still = [moment for moments, _ in first for moment in moments], ["0.016666668"]
    walk.run(begin, "pausa-antes", game)
    upto, at = [], {}
    for moments, photo in last:
        upto += moments
        at[photo] = len(upto)

    def play(moments):
        shutil.rmtree(walk.place / "pausa", ignore_errors=True)
        if moments[:200] != begin[:200]:
            shutil.copytree(walk.place / "pausa-antes", walk.place / "pausa")
        return told(walk.run(moments, "pausa", game)[0])
    door = next(n for n, what, more in play(begin) if what == "aqui" and more.endswith("espera"))
    idle = upto[:at["chefe"]] + still * 2400                 # parada na frente do Fole, ela se apaga
    assert [more[:2] for n, what, more in play(idle) if what == "aqui" and n > at["chefe"]][0] == "f5", "o percurso não chega à sala do chefe"
    asleep = next(n for n, what, _ in play(idle) if what == "voltou")
    for where, moments, n in (("na troca de sala", begin, door), ("na luta", idle, at["chefe"]), ("quando a brasa se apaga", idle, asleep - 30), ("depois da vitória", upto[:at["vitoria"]] + still * 400, at["vitoria"] + 20)):
        for shut, back in (("K_ESCAPE", "GPAD_B"), ("GPAD_START", "GPAD_START")):
            lines = play([*moments[:n], f"{still[0]} tecla {shut}", *still * 4, f"{still[0]} tecla {back}", *moments[n:]])
            check_told(lines, None, where)
            assert [more for m, what, more in lines if what == "botão" and n <= m < n + 7] == ["seguir"], f"{where}: {shut} não pausa, ou {back} não volta: {[line for line in lines if n - 9 < line[0] < n + 20]}"
            held = [m for m, what, _ in lines if what == "aqui" and n < m < n + 5]
            assert not held and [1 for m, what, more in lines if what == "aqui" and m > n + 60 and more.endswith("joga")], f"{where}: o jogo andou com a pausa aberta, ou não voltou: {held}"


def chance(walk, game, first, many, steps=4800):
    """Cada partida: três vidas do programa, fechado num passo qualquer. Depois de cada uma, abre-se de novo, continua-se, e a Moringa obedece."""
    points, seen = list(stages(walk)), {"voltou": 0}
    for seed in range(first, first + many):
        luck, point, home = random.Random(seed), points[seed % len(points)], f"acaso-{seed}"
        shutil.copytree(walk.place / f"ponto-{point}", walk.place / home)
        kept = None
        for life in range(3):
            where = f"semente {seed}, do ponto {point}, vida {life + 1}"
            start = ["0.016666668 tela 1280 720 3.7795277", *["0.016666668"] * 10, "0.016666668 tecla K_ENTER", *["0.016666668"] * 5]
            said, _ = walk.run(start + by_chance(luck, luck.randrange(steps // 4, steps))[1:], home, game)
            kept = check_told(told(said), kept, where)
            for _, what, more in told(said):
                seen[what] = seen.get(what, 0) + 1
                if what == "aqui":
                    seen.setdefault("salas", set()).add(more.split()[0])
            obeys(walk, game, home, kept, where)
    print(f"{many} partidas ao acaso, desde a semente {first}: {seen['guardou']} vezes guardada, {seen['voltou']} apagada, {seen['abriu']} aberta, {len(seen['salas'])} salas")


def obeys(walk, game, home, kept, where):
    """Abre de novo, continua, e espera: no fim, andar para um lado ou para o outro, ou pular, muda o lugar dela."""
    apart = walk.place / "obedece"
    shutil.rmtree(apart, ignore_errors=True)
    shutil.copytree(walk.place / home, apart)
    said, end = walk.orders("espera 10\naperta pular\nespera 300\naperta pular\nespera 20\nsegura esquerda\nespera 15\nsolta esquerda\nsegura direita\nespera 30\nsolta direita\naperta pular\nespera 20\n", "obedece", game)
    lines = told(said)
    check_told(lines, kept, where + ", ao reabrir", True)
    places = {more for n, what, more in lines if what == "aqui" and n > 330}
    assert len(places) > 2, f"{where}: reaberto o jogo, ela não obedece: {places}, {end}"


def main(args):
    with tempfile.TemporaryDirectory() as place:
        walk = Walk(*args[:2], place)
        if "--refazer" in args:
            return record(walk)
        if "--acaso" in args:
            return chance(walk, watched(walk, "acaso", False), int(args[3]), int(args[4]))
        open_game = watched(walk, "vigiada", True)
        quiet(walk), one_hand(walk), ending(walk, open_game), damaged(walk)
        pauses(walk, open_game), chance(walk, watched(walk, "acaso", False), 1, 18)
        print("tudo certo")


if __name__ == "__main__":
    main(sys.argv[1:])
