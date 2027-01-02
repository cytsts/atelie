# SPDX-License-Identifier: MIT
"""A tabela das fichas na janela do editor, como quem usa: abre o painel, escolhe o tipo, escreve numa célula, vê a recusa com o motivo, cria e apaga uma
linha, desfaz e rola duas mil fichas. Cada mudança aceita vai para o arquivo. Uso: cards.py <atelie_editor_window> <atelie_compare> <pasta> <fichas de exemplo>"""
import os, re, shutil, subprocess, sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "motor"))
from virtual_screen import Program, Screen

program, compare = sys.argv[1:3]
folder, sample = Path(sys.argv[3]).resolve() / "editor-fichas", Path(sys.argv[4]).resolve()
shutil.rmtree(folder, ignore_errors=True)
folder.mkdir(parents=True)
kept, cards, size = folder / "arrumacao", folder / "fichas", ("--tela", "960x540")
os.environ["XDG_CONFIG_HOME"] = str(folder / "ajustes")      # nada deste teste chega à pasta de ajustes de quem o roda
shutil.copytree(sample, cards)
head, rest = (cards / "inimigo.fichas.toml").read_text(encoding="utf-8").split("\n\n", 1)
many = "".join(f'[bicho-{i:04d}]\nnome = "Bicho {i}"\nvida = {10 + i}\nhabilidades = ["mordida"]\n\n' for i in range(2000))
(cards / "inimigo.fichas.toml").write_text(f"{head}\n\n{many}{rest}", encoding="utf-8")  # duas mil e duas, já na ordem em que o editor grava
text = lambda kind: (cards / f"{kind}.fichas.toml").read_text(encoding="utf-8")
untouched = text("inimigo")


def shoot(name, *options, script=None):
    done = subprocess.run([program, "--sem-janela", *size, *options, folder / f"{name}.png", *([script] if script else [])], capture_output=True, text=True, timeout=60)
    assert done.returncode == 0 and (folder / f"{name}.png").is_file(), f"{name}: {done.stdout[-600:]}{done.stderr[-600:]}"


def changed(a, b):
    done = subprocess.run([compare, folder / f"{a}.png", folder / f"{b}.png"], capture_output=True, text=True)
    assert done.returncode in (0, 1), done.stderr
    found = re.search(r"([\d.]+)%", done.stdout)
    return float(found[1]) if found else 0


def kind(p, name):
    """De um tipo: onde tocar, se está escolhido e quantas fichas tem."""
    x, y, mark, count = p.last(f"tipo {name} ").split()[2:]
    return (int(x), int(y)), mark == "escolhido", int(count)


def lines(p):
    """A primeira linha que aparece, quantas aparecem e quantas o tipo tem."""
    return tuple(int(v) for v in p.last("linhas ").split()[1:])


def rows(p):
    """As fichas que aparecem: de cada uma, em que linha está e onde fica o botão de apagar."""
    found = {}
    for i in range(lines(p)[1]):
        x, y, card = p.last(f"apaga {i} ").split()[2:]
        found[card] = (i, (int(x), int(y)))
    return found


def cell(p, card, field):
    """De uma célula: onde tocar, se está aberta e o que mostra. Nada, se a ficha não aparece."""
    if card not in rows(p):
        return None
    parts = p.last(f"celula {rows(p)[card][0]} {field} ").split(" ", 6)
    return (int(parts[3]), int(parts[4])), parts[5] == "aberta", parts[6] if len(parts) > 6 else ""


def note(p):
    """O recado do rodapé: a recusa, com o motivo, ou o que foi desfeito."""
    return p.last("recado").removeprefix("recado").strip()


def shows(p, card, field):
    return (cell(p, card, field) or (None, None, None))[2]


class Hand:
    """O mouse, em pontos da janela."""
    def __init__(self, screen, p):
        self.t, self.p = screen, p
        screen.connect(), screen.promise_borders(), screen.focus(), screen.move_to(100, 300)
        p.expect(lambda: p.last("mouse") not in ("", "mouse 0 0"), "o mouse está na janela")
        before = p.last("mouse")
        screen.move_to(120, 320)
        p.expect(lambda: p.last("mouse") != before, "e anda")
        x, y = (int(v) for v in p.last("mouse").split()[1:])
        self.left, self.top = 120 - x, 320 - y            # onde a janela ficou na tela

    def click(self, where):
        self.t.move_to(self.left + round(where[0]), self.top + round(where[1])), self.t.button(1)

    def type(self, *keys):
        for key in keys:
            self.t.tap(key)


def taps(name, *points):
    """Toques escritos à mão, no formato que --gravar guarda: o dedo encosta, fica dois quadros e sai."""
    out = ["atelie-momentos 1"]
    for i, (x, y) in enumerate(points):
        out += [f"0.016{' tela 960 540 4' if not i else ''} dedo 0 {x} {y}", f"0.016 dedo 0 {x} {y}", "0.016", "0.016"]
    (folder / f"{name}.txt").write_text("\n".join(out) + "\n")
    return folder / f"{name}.txt"


with Screen() as t:
    p = Program(program, t, *size, "--arrumacao", kept, "--fichas", cards, "--foto", folder / "tabela.png")
    p.expect(lambda: "PRONTO" in p.said(), "o editor abriu com as fichas", 20)
    hand = Hand(t, p)
    assert not p.last("tipo "), "a tabela apareceu antes de o painel dela vir para a frente"
    tab = next(tuple(int(v) for v in line.split()[7:9]) for line in p.said() if line.startswith("painel fichas "))
    hand.click(tab)
    p.expect(lambda: p.last("tipo item ") and p.last("linhas "), "um clique na aba traz a tabela, com os tipos de um lado")
    assert kind(p, "habilidade")[1:] == (True, 4) and kind(p, "heroi")[1:] == (False, 2) and kind(p, "inimigo")[2] == 2002 and kind(p, "item")[2] == 3, p.said()[-30:]
    hand.click(kind(p, "heroi")[0])
    p.expect(lambda: kind(p, "heroi")[1] and lines(p) == (0, 2, 2) and set(rows(p)) == {"lia", "tomas"}, "o clique no tipo mostra as fichas dele")
    assert shows(p, "lia", "ficha") == "lia" and shows(p, "lia", "vida") == "120" and shows(p, "tomas", "oficio") == "curandeiro" and shows(p, "lia", "oficio") == "ferreira", "as células não mostram o que as fichas têm"

    hand.click(cell(p, "lia", "vida")[0])
    p.expect(lambda: p.last("digita ") == "digita 120" and cell(p, "lia", "vida")[1], "o clique na célula a abre para escrever")
    hand.type("BackSpace", "BackSpace", "BackSpace", "9", "5")
    p.expect(lambda: p.last("digita ") == "digita 95", "o que se bate no teclado vai para a célula")
    assert "vida = 120" in text("heroi"), "antes do Enter, o arquivo já mudou"
    hand.type("Return")
    p.expect(lambda: p.last("digita ") == "digita -" and shows(p, "lia", "vida") == "95" and "vida = 95\n" in text("heroi"), "Enter muda a ficha, e a mudança vai para o arquivo")
    assert text("inimigo") == untouched and text("heroi").count("\n") == (sample / "heroi.fichas.toml").read_text(encoding="utf-8").count("\n"), "mudar um campo mexeu em mais de uma linha"

    hand.click(cell(p, "lia", "vida")[0])
    p.expect(lambda: p.last("digita ") == "digita 95", "a célula abre de novo")
    hand.type("0", "0", "0", "Return")
    p.expect(lambda: note(p) == "recusa mudar_ficha: lia, vida: 95000 passa do limite, que vai de 1 a 9999", "o valor fora do limite é recusado, e o motivo aparece")
    assert p.last("digita ") == "digita 95000" and "vida = 95\n" in text("heroi"), "recusado, e a célula fechou ou o arquivo mudou"
    hand.type("Escape")
    p.expect(lambda: p.last("digita ") == "digita -" and note(p) == "" and shows(p, "lia", "vida") == "95", "Esc desiste, e a célula mostra o que a ficha tem")

    hand.click(cell(p, "lia", "nome")[0])
    p.expect(lambda: p.last("digita ") == "digita Lia", "a célula de texto abre")
    hand.type(*(("dead_acute", "e") if t.has_accents else ("e",)), "Return")
    wanted = "Liaé" if t.has_accents else "Liae"
    p.expect(lambda: shows(p, "lia", "nome") == wanted and f'nome = "{wanted}"' in text("heroi"), "o texto aceita o acento de tecla morta" if t.has_accents else "o texto é escrito (sem setxkbmap, o acento não foi conferido)")

    hand.click(kind(p, "item")[0])
    p.expect(lambda: kind(p, "item")[1] and shows(p, "pocao-pequena", "gasta") == "sim", "outro tipo, outras colunas")
    hand.click(cell(p, "pocao-pequena", "gasta")[0])
    p.expect(lambda: shows(p, "pocao-pequena", "gasta") == "não" and "gasta = false" in text("item") and p.last("digita ") == "digita -", "o campo de sim ou não troca no clique")
    hand.click(tuple(int(v) for v in p.last("nova ").split()[1:]))
    p.expect(lambda: p.last("digita ") == "digita nova" and "nova" in rows(p) and "\n[nova]\n" in text("item"), "o botão cria uma ficha, já aberta para dar o nome")
    hand.type("BackSpace", "BackSpace", "BackSpace", "BackSpace", "a", "n", "e", "l", "Return")
    p.expect(lambda: list(rows(p)) == ["anel", "cajado-de-cedro", "espada-curta", "pocao-pequena"] and "\n[anel]\n" in text("item") and "[nova]" not in text("item"), "e o nome escrito fica, na ordem das fichas")
    hand.click(rows(p)["espada-curta"][1])
    p.expect(lambda: note(p) == "recusa apagar_ficha: espada-curta, lia, de heroi, aponta para ela em arma", "a ficha para onde outra aponta não se apaga, e o motivo aparece")
    hand.click(rows(p)["anel"][1])
    p.expect(lambda: "anel" not in rows(p) and lines(p)[2] == 3 and "[anel]" not in text("item") and "[espada-curta]" in text("item"), "o × apaga a linha")
    t.key("Control_L", True), t.tap("z"), t.key("Control_L", False)
    p.expect(lambda: "anel" in rows(p) and note(p) == "desfeito: apagar_ficha" and "\n[anel]\n" in text("item"), "Ctrl+Z desfaz, e o arquivo acompanha")
    spots = kind(p, "item")[0], cell(p, "pocao-pequena", "gasta")[0]  # para tocar de novo, sem janela

    hand.click(kind(p, "inimigo")[0])
    p.expect(lambda: kind(p, "inimigo")[1] and lines(p)[0] == 0 and lines(p)[2] == 2002, "o tipo de duas mil fichas abre")
    fit = lines(p)[1]
    assert 5 < fit < 40 and list(rows(p))[:2] == ["bicho-0000", "bicho-0001"], f"aparecem {fit} linhas"
    p.expect(lambda: p.last("desenhou ") and int(p.last("desenhou ").split()[1]) < 3000, "e o pincel recebe só as linhas que aparecem")
    hand.t.move_to(hand.left + cell(p, "bicho-0003", "nome")[0][0], hand.top + cell(p, "bicho-0003", "nome")[0][1]), t.button(5)
    p.expect(lambda: lines(p) == (3, fit, 2002) and list(rows(p))[0] == "bicho-0003" and shows(p, "bicho-0003", "vida") == "13", "a roda do mouse rola a tabela")
    t.button(4), t.tap("Down")
    p.expect(lambda: lines(p)[0] == 1, "e volta; a seta anda uma linha")
    assert text("inimigo") == untouched, "rolar mexeu no arquivo"
    t.tap("F10")
    p.ends_well()

    # O que foi gravado abre de novo, igual.
    p = Program(program, t, *size, "--arrumacao", kept, "--fichas", cards)
    p.expect(lambda: "PRONTO" in p.said() and p.last("tipo heroi "), "o editor abriu de novo, com o painel das fichas à frente, como ficou", 20)
    hand = Hand(t, p)
    hand.click(kind(p, "heroi")[0])
    p.expect(lambda: shows(p, "lia", "vida") == "95" and shows(p, "lia", "nome") == wanted, "as fichas reabertas são as que foram mudadas")

    # O que outro programa escreve com a janela aberta não se perde.
    outside = text("heroi").replace("ataque = 14", "ataque = 15")
    assert outside != text("heroi")
    (cards / "heroi.fichas.toml").write_text(outside, encoding="utf-8")
    hand.click(kind(p, "item")[0])
    p.expect(lambda: kind(p, "item")[1] and cell(p, "pocao-pequena", "gasta"), "outro tipo")
    hand.click(cell(p, "pocao-pequena", "gasta")[0])
    p.expect(lambda: "gasta = true" in text("item"), "mudar outro tipo grava o arquivo dele")
    assert text("heroi") == outside and note(p) == "", "gravar um tipo desfez o que foi escrito por fora no de outro"
    t.key("Control_L", True), t.tap("z"), t.key("Control_L", False)
    p.expect(lambda: "gasta = false" in text("item"), "e desfazer o devolve")
    hand.click(kind(p, "heroi")[0])
    p.expect(lambda: kind(p, "heroi")[1] and cell(p, "lia", "vida"), "de volta aos heróis")
    hand.click(cell(p, "lia", "vida")[0])
    p.expect(lambda: p.last("digita ") == "digita 95", "a célula abre")
    hand.type("BackSpace", "Return")
    p.expect(lambda: note(p).startswith("recusa heroi.fichas.toml: mudou por fora, e nada foi gravado"), "no mesmo tipo, a recusa aparece no rodapé")
    assert text("heroi") == outside, "recusado, e o arquivo mudou"
    hand.type("Escape"), hand.click(cell(p, "tomas", "nome")[0])
    p.expect(lambda: p.last("digita ") == "digita Tomás" and note(p) == "" and p.last("falta gravar ").startswith("falta gravar heroi.fichas.toml: mudou por fora"), "Esc e outra célula apagam o recado, e o aviso de não gravado fica")
    hand.type("Escape"), t.key("Control_L", True), t.tap("z"), t.key("Control_L", False)
    p.expect(lambda: p.last("falta gravar ") == "falta gravar -" and shows(p, "lia", "vida") == "95", "desfeita a mudança, não falta gravar nada")
    t.tap("F10")
    p.ends_well()

# Sem janela: a foto mostra a tabela, e um toque gravado muda a ficha e o arquivo.
shoot("vista"), shoot("com-fichas", "--arrumacao", kept, "--fichas", cards)
assert changed("vista", "com-fichas") > 2, "a foto com o painel das fichas à frente é quase a da vista vazia"
assert changed("tabela", "com-fichas") > .05, "a foto não mostra o tipo escolhido"
assert "gasta = false" in text("item")
shoot("toque", "--arrumacao", kept, "--fichas", cards, script=taps("toque", *spots))
assert "gasta = true" in text("item") and "gasta = false" not in text("item") and changed("com-fichas", "toque") > .05, "o toque gravado, no tipo e depois na célula de sim ou não, não mudou a ficha"
(cards / "heroi.fichas.toml").write_text(text("heroi").replace("vida = 95", "vida = 95000"), encoding="utf-8")
done = subprocess.run([program, "--sem-janela", *size, "--fichas", cards, folder / "torta.png"], capture_output=True, text=True, timeout=60)
assert done.returncode != 0 and not (folder / "torta.png").exists() and re.search(r"heroi\.fichas\.toml: linha \d+, lia, vida: 95000 passa do limite, que vai de 1 a 9999", done.stderr), f"fichas com defeito abriram: {done.stderr[-600:]}"
print("as fotos conferem: a tabela aparece, e fichas com defeito não abrem, dizendo o arquivo, a linha, a ficha, o campo e o motivo")
