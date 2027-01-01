# SPDX-License-Identifier: MIT
"""Muitos passos na janela do editor, como quem usa, numa tela virtual: clica para criar, arrasta as alças, escreve números, duplica com Ctrl+D e pelo
botão, apaga com Delete e pelo botão. Depois aperta Ctrl+Z uma vez por passo, grava e compara o arquivo com o do começo, byte a byte; refaz todos, grava e
compara com o do fim. No caminho, a escolha nunca fica numa peça que sumiu, nem com um arrasto no meio. Por fim, a gravação dos gestos é repetida
sem janela, e a foto tem de ser a mesma. São onze passos por volta, e um antes delas:
nove voltas dão cem. Uso: undo.py <atelie_editor_window> <atelie_compare> <pasta> <voltas, de 1 a 9>"""
import json, math, re, shutil, subprocess, sys, tomllib
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "motor"))
from virtual_screen import Program, Screen
from hand import Hand

program, compare = sys.argv[1:3]
folder = Path(sys.argv[3]).resolve() / "editor-desfazer"
shutil.rmtree(folder, ignore_errors=True)
(folder / "projeto" / "pecas").mkdir(parents=True)
kept, size, scene, recorded = folder / "arrumacao", ("--tela", "960x540"), folder / "projeto" / "rua.cena.toml", folder / "gravado.txt"
ROUNDS = int(sys.argv[4])
assert 1 <= ROUNDS <= 9, "as voltas vão de 1 a 9: mais do que isso não cabe no chão da vista"
STEPS, KEPT = 1 + 11 * ROUNDS, 2 + 2 * ROUNDS              # um arrasto que gruda e vira, e onze passos por volta; no fim ficam as duas paredes e, de cada volta, uma cópia e um poste
MIDDLE = ROUNDS // 2                                       # a volta em que se para no meio do desfazer
GONE = 1 + 11 * MIDDLE + 8                                 # quantos passos há quando a caixa dela acaba de ser apagada: é o oitavo da volta. A cópia nasceu no quinto
START = ["grupo", ">vaso", "a", "b", "de", "4"]            # a lista do começo, em árvore e por ordem de nome

# O projeto: uma rua com duas paredes, a segunda virada, um grupo com um vaso dentro, e um poste que serve de peça pronta.
ends = 'encaixe.leste = [2, 0, 0, 1, 0, 0]\nencaixe.oeste = [-2, 0, 0, -1, 0, 0]\n'
scene.write_text(
    '[cena]\nformato = 1\ntipo = "3d"\nnome = "Rua dos cem passos"\n\n'
    f'[a]\nnome = "Parede solta"\nlugar.em = [0, 0, 1.5]\ncolisao.medida = [4, 0.2, 3]\n{ends}\n'
    f'[b]\nnome = "Parede virada"\nlugar.em = [4.25, 2.25, 1.5]\nlugar.giro = [0, 0, 90]\ncolisao.medida = [4, 0.2, 3]\n{ends}\n'
    '[grupo]\nnome = "Grupo"\nlugar.em = [-3, 3, 0]\n\n[vaso]\nnome = "Vaso"\npai = "grupo"\nlugar.em = [0, 0, 0.25]\ncolisao.medida = [0.5, 0.5, 0.5]\n')
(folder / "projeto" / "pecas" / "poste.cena.toml").write_text(
    '[cena]\nformato = 1\ntipo = "3d"\n\n[haste]\nnome = "Haste"\nlugar.em = [0, 0, 1.5]\ncolisao.medida = [0.25, 0.25, 3]\n\n'
    '[lampada]\nnome = "Lâmpada"\npai = "haste"\nlugar.em = [0, 0, 1.625]\ncolisao.medida = [0.5, 0.5, 0.25]\n')


def spot(lines, which, after=None):
    """Onde o programa disse que uma coisa aparece, em pontos da janela."""
    words = next((line for line in reversed(lines) if line.startswith(which)), "")[len(which):].split()
    at = words.index(after) + 1 if after else 0
    return int(words[at]), int(words[at + 1])


def along(start, towards, far):
    """O ponto a `far` pontos de `start`, na direção de `towards`."""
    length = math.hypot(towards[0] - start[0], towards[1] - start[1])
    return start[0] + (towards[0] - start[0]) * far / length, start[1] + (towards[1] - start[1]) * far / length


def changed(a, b):
    done = subprocess.run([compare, folder / f"{a}.png", folder / f"{b}.png"], capture_output=True, text=True)
    assert done.returncode in (0, 1), done.stderr
    found = re.search(r"([\d.]+)%", done.stdout)
    return float(found[1]) if found else 0


def shape(text):
    """A cena sem os números fixos, que são sorteados: cada peça com os campos dela e o nome do pai, em ordem."""
    pieces = {number: piece for number, piece in tomllib.loads(text).items() if number != "cena"}
    return sorted(json.dumps(piece | {"pai": pieces[piece["pai"]]["nome"] if "pai" in piece else ""}, sort_keys=True) for piece in pieces.values())


with Screen() as t:
    def chord(*keys):
        for key in keys[:-1]:
            t.key(key, True)
        t.tap(keys[-1])
        for key in reversed(keys[:-1]):
            t.key(key, False)

    p = Program(program, t, *size, "--arrumacao", kept, "--gravar", recorded, scene, "--foto", folder / "janela.png", "--limite", "280")
    p.expect(lambda: "PRONTO" in p.said(), "o editor abriu a rua", 20)
    hand = Hand(t, p)
    steps = 0

    def where(which, after=None):
        return spot(p.said(), which, after)

    def click(at):
        hand.to(*at), t.button(1)

    def chosen():
        return p.last("escolhida ").split()[1]

    def listed():
        return p.last("lista ").split()[1:]

    def sound():
        """A escolha é de uma peça que está na lista, ou de nenhuma."""
        return chosen() == "-" or chosen() in [row.lstrip(">") for row in listed()]

    def step(what):
        """O gesto que acabou de ser feito virou um passo do desfazer, e um só."""
        global steps
        steps += 1
        p.expect(lambda: p.last("passos ") == f"passos {steps} 0" and p.last("mudanças ") == f"mudanças {changes + steps}", f"passo {steps}: {what}")
        assert sound(), f"depois de {what}, a escolha ficou em {chosen()}, que não está na lista: {listed()}"

    def choose(piece):
        click(where(f"linha {piece} "))
        p.expect(lambda: chosen() == piece, "um clique na linha da lista escolhe a peça")

    def pull(handle, metres):
        """Arrasta a seta da peça escolhida por tantos metros, e solta."""
        p.expect(lambda: where(f"alça {handle} ") != where(f"alça {handle} ", "ponta"), f"a alça {handle} está desenhada")
        grab, tip = where(f"alça {handle} "), where(f"alça {handle} ", "ponta")
        hand.carry(grab, along(grab, tip, metres * float(p.last("metro ").split()[1])), steps=3)

    def create(what, at):
        click(where(f"oferta {what} "))
        p.expect(lambda: p.last("pondo ") == f"pondo {what}", f"um clique em {what}, no painel das peças, arma a criação")
        before = chosen()
        click(at)
        step(f"um clique no chão cria: {what}")
        assert p.last("pondo ") == "pondo -" and chosen() not in ("-", before) and chosen() in listed(), f"a peça nova devia ficar escolhida e na lista: {chosen()}, {listed()}"
        return chosen()

    def write(field, *keys):
        click(where(f"campo {field} "))
        p.expect(lambda: p.last("escreve ") == f"escreve {field} []", "um clique no número abre o campo")
        for key in (*keys, "Return"):
            t.tap(key)

    def save():
        chord("Control_L", "s")
        p.expect(lambda: p.last("aviso ") == "aviso Gravada em rua.cena.toml.", "Ctrl+S grava a cena")
        return scene.read_bytes()

    view = [int(v) for v in p.last("painel vista ").split()[2:6]]
    ground = lambda column, row: (view[0] + view[2] * (.08 + .1 * column), view[1] + view[3] * row)  # o chão, na metade de baixo da vista
    assert p.last("passos ") == "passos 0 0" and listed() == START and [p.last(f"oferta {what} ") != "" for what in ("Caixa", "Parede", "Vazia", "poste")] == [True] * 4, p.said()[-30:]
    begin, changes = save(), int(p.last("mudanças ").split()[1])
    assert begin and b"Parede virada" in begin, "a cena do começo não foi gravada"

    # Um arrasto que gruda e faz a parede virar muda o lugar e o giro: tem de ser um passo só.
    choose("a")
    grab, tip = where("alça mover-x "), where("alça mover-x ", "ponta")
    hand.to(*grab), t.hold(1, True)
    for far in range(4, 480, 4):                           # vai pela seta, de quatro em quatro pontos, até a parede grudar
        hand.to(*along(grab, tip, far))
        if p.last("gruda ") == "gruda b oeste":
            break
    p.expect(lambda: p.last("gruda ") == "gruda b oeste" and p.last("passos ") == "passos 0 0", "arrastada até perto da outra, a parede gruda, e ainda não é passo")
    hand.drop()
    step("o arrasto que gruda e vira")
    assert p.last("giro ") == "giro 0 0 90" and p.last("lugar a ") == "lugar a 4.25 -1.75 1.5", f"a parede devia ter virado ao grudar: {p.last('giro ')}, {p.last('lugar a ')}"

    boxes, copies, posts = [], [], []
    for turn in range(ROUNDS):
        column, row = turn % 6, .6 + .1 * (turn // 6)
        box = create("Caixa", ground(column, row))
        boxes.append(box)
        if not turn:
            # Desfazer no meio de um arrasto: a peça que estava sendo levada é a que deixa de existir.
            place = p.last(f"lugar {box} ")
            pull("mover-x", 1.5)
            p.expect(lambda: p.last(f"lugar {box} ") != place and p.last("passos ") == f"passos {steps} 0", "no meio do arrasto, a peça nova anda na vista e ainda não é passo")
            chord("Control_L", "z")
            p.expect(lambda: chosen() == "-" and p.last("passos ") == f"passos {steps - 1} 1" and box not in listed(), "Ctrl+Z no meio do arrasto tira a peça criada, e a escolha não fica nela")
            hand.drop()
            p.expect(lambda: p.last("passos ") == f"passos {steps - 1} 1" and p.last("aviso ") == "aviso Desfeito.", "soltar o mouse depois não faz mais nada")
            chord("Control_L", "Shift_L", "z")
            p.expect(lambda: p.last("passos ") == f"passos {steps} 0" and box in listed() and chosen() == "-" and p.last(f"lugar {box} ") == place, "refazer traz a peça de volta onde nasceu, sem escolher")
            changes += 2
            choose(box)
        pull("mover-x", 1.5), hand.drop()
        step("a seta de x leva a caixa")
        hand.carry(where("alça girar-z "), where("alça girar-z ", "fim"), steps=3), hand.drop()
        step("o arco de z gira a caixa")
        write("em 2", "2")
        step("a altura da caixa, por número")
        chord("Control_L", "d")
        step("Ctrl+D duplica a caixa")
        copy = chosen()
        copies.append(copy)
        assert copy != box and box in listed(), f"a cópia devia ser outra peça, e ficar escolhida: {copy}"
        pull("mover-y", 1.5), hand.drop()
        step("a seta de y leva a cópia")
        post = create("poste", ground(column + .3, row + .24))
        posts.append(post)
        choose(box), t.tap("Delete")
        step("Delete apaga a caixa")
        assert box not in listed() and chosen() == "-", f"a caixa apagada continua na lista, ou escolhida: {listed()}"
        choose(post), click(where("botão duplicar "))
        step("o botão duplica o poste")
        twin = chosen()
        assert twin not in (post, "-"), "a cópia do poste devia ficar escolhida"
        click(where("botão apagar "))
        step("o botão apaga a cópia")
        assert twin not in listed() and post in listed(), f"a cópia apagada continua na lista: {listed()}"
        if turn + 1 < ROUNDS:
            choose(copy), write("giro 2", "7")
            step("o giro da cópia, por número")
        else:
            choose("grupo"), t.tap("Delete")
            step("Delete apaga o grupo, com o vaso que estava nele")
            assert "grupo" not in listed() and ">vaso" not in listed() and chosen() == "-", f"o grupo apagado, ou o que estava nele, continua na lista: {listed()}"
    assert steps == STEPS and len(listed()) == KEPT + 2, f"eram {STEPS} passos, e a cena acabava com {KEPT} peças: {steps}, {listed()}"
    end = save()
    names = sorted(piece["nome"] for number, piece in tomllib.loads(end.decode()).items() if number != "cena")
    assert len(names) == len(set(names)) == KEPT and f"Caixa {ROUNDS + 1}" in names and ("poste" if ROUNDS == 1 else f"poste {ROUNDS}") in names, f"cada peça criada devia ter um nome só dela: {names}"

    # A volta: um Ctrl+Z por passo. No meio, escolhe-se uma caixa que o desfazer ainda vai tirar.
    def back(times, key="Control_L"):
        global steps
        for held in key.split("+"):
            t.key(held, True)
        for _ in range(times):
            t.tap("z")
            steps += -1 if key == "Control_L" else 1
            assert p.wait(lambda: p.last("passos ") == f"passos {steps} {STEPS - steps}", 10), f"cada {key}+Z anda um passo: {p.last('passos ')}, e eram {steps}"
            assert sound(), f"com {steps} passos, a escolha ficou em {chosen()}, que não está na lista: {listed()}"
        for held in reversed(key.split("+")):
            t.key(held, False)

    back(STEPS - GONE)
    assert copies[MIDDLE] in listed() and boxes[MIDDLE] not in listed(), f"com {GONE} passos, a cópia da volta do meio estava na cena, e a caixa tinha acabado de sair: {listed()}"
    choose(copies[MIDDLE])
    back(3)
    assert chosen() == copies[MIDDLE] and boxes[MIDDLE] in listed(), "desfazer o que mexeu numa peça não larga a escolha dela, e a caixa apagada volta com o mesmo número"
    back(1)
    assert chosen() == "-" and copies[MIDDLE] not in listed(), "desfeito o Ctrl+D, a cópia escolhida saiu, e a escolha saiu junto"
    back(GONE - 4)
    assert p.last("passos ") == f"passos 0 {STEPS}" and listed() == START, f"desfeitos todos, a lista devia ser a do começo: {listed()}"
    chord("Control_L", "z")
    p.expect(lambda: p.last("aviso ") == "aviso Não há o que desfazer." and p.last("passos ") == f"passos 0 {STEPS}", "depois do último, não há mais o que desfazer")
    undone = save()
    assert undone == begin, "depois de desfazer todos os passos, o arquivo gravado não é igual ao do começo, byte a byte"
    print(f"certo: desfeitos os {STEPS} passos, o arquivo gravado é igual ao do começo, byte a byte")

    # E a ida de novo: um Ctrl+Shift+Z por passo.
    back(STEPS, "Control_L+Shift_L")
    chord("Control_L", "Shift_L", "z")
    p.expect(lambda: p.last("aviso ") == "aviso Não há o que refazer." and p.last("passos ") == f"passos {STEPS} 0", "depois do último, não há mais o que refazer")
    redone = save()
    assert redone == end, "depois de refazer todos os passos, o arquivo gravado não é igual ao do fim, byte a byte"
    print(f"certo: refeitos os {STEPS} passos, o arquivo gravado é igual ao do fim, byte a byte")
    assert chosen() == "-"

    t.tap("F10")
    p.ends_well()

# A foto da janela é a mesma de quem repete a gravação dos gestos sem ela. Os números fixos das peças novas são sorteados, e por isso a cena gravada
# pela repetição se compara sem eles.
scene.write_bytes(begin)
done = subprocess.run([program, "--sem-janela", *size, scene, folder / "repetida.png", recorded], capture_output=True, text=True, timeout=180)
assert done.returncode == 0 and (folder / "repetida.png").is_file(), f"a repetição não chegou ao fim: {done.stdout[-600:]}{done.stderr[-600:]}"
told = done.stdout.splitlines()
assert next(line for line in reversed(told) if line.startswith("passos ")) == f"passos {STEPS} 0", f"a repetição sem janela não chegou aos mesmos {STEPS} passos"
assert shape(scene.read_text()) == shape(end.decode()), "a repetição sem janela não chegou à mesma cena"
assert changed("janela", "repetida") == 0, "a janela não mostra o mesmo que a repetição sem ela"
print("as fotos conferem: a janela mostra o mesmo que a repetição sem ela")
