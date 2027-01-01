# SPDX-License-Identifier: MIT
"""As três mesas de trabalho da janela do editor em seguida, numa tela virtual: a cena, as fichas e o mapa de azulejos, lado a lado. Escreve numa ficha, pinta
o mapa e escreve num campo dele, move uma peça, desfaz e refaz em cada uma, grava, joga com F5 e para. A cada passo, confere que só mudou a mesa em uso: as outras duas, e os
arquivos delas, ficam como estavam. Uso: desks.py <atelie_editor_window> <pasta> <fichas de exemplo>"""
import os, shutil, sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "motor"))
from virtual_screen import Program, Screen
from hand import Hand

program = sys.argv[1]
folder, sample = Path(sys.argv[2]).resolve() / "editor-mesas", Path(sys.argv[3]).resolve()
shutil.rmtree(folder, ignore_errors=True)
(folder / "arrumacao").mkdir(parents=True)
os.environ["XDG_CONFIG_HOME"] = str(folder / "ajustes")      # nada deste teste chega à pasta de ajustes de quem o roda
shutil.copytree(sample, folder / "fichas")
(folder / "arrumacao/paineis.txt").write_text("atelie-paineis 1\nlado 0.18\n  pilha 0.6\n    abas 0 pecas\n    abas 0 propriedades\n  pilha 0.62\n    lado 0.45\n      abas 0 vista\n      abas 0 mapa\n    abas 0 fichas arquivos conversa\n")
scene, fase, heroes = folder / "sala.cena.toml", folder / "fase.mapa.toml", folder / "fichas/heroi.fichas.toml"
scene.write_text('[cena]\nformato = 1\ntipo = "3d"\n\n[caixa]\nnome = "Caixa"\ncolisao.medida = [1, 1, 1]\nlugar.em = [0, 0, 0.5]\n')
fase.write_text('[mapa]\nformato = 1\nfolha.azulejo = [16, 16]\nfolha.colunas = 16\n\n[terreno.grama]\nnome = "Grama"\nregra = "um"\nprimeiro = 1\n\n[camada.chao]\nnome = "Chão"\ny0.x0 = [0, 0, 0, 0, 0, 0, 0, 0]\ny5.x0 = [0, 0, 0, 0, 0, 0, 0, 0]\n')

with Screen() as t:
    def chord(*keys):
        for key in keys[:-1]:
            t.key(key, True)
        t.tap(keys[-1])
        for key in reversed(keys[:-1]):
            t.key(key, False)

    def spot(which, skip=0):
        """Onde o programa disse que uma coisa aparece, em pontos da janela."""
        return tuple(int(v) for v in p.last(which).removeprefix(which).split()[skip:skip + 2])

    def click(at):
        hand.to(*at), t.button(1)

    def cell(x, y):
        """O meio de um lugar do mapa."""
        left, top, side = (float(v) for v in p.last("mapa canto ").split()[2:])
        return left + (x + .5) * side, top + (y + .5) * side

    def life():
        return next((line.split(" ", 6)[6] for line in reversed(p.said()) if line.startswith("celula 0 vida ")), "")

    def desks():
        """O que há em cada mesa: o que se vê nela e o arquivo dela."""
        return {"vista": [p.last(which) for which in ("lista ", "lugar caixa ", "giro ", "câmera ", "escreve ", "pondo ")] + [scene.read_text()],
                "fichas": [life(), p.last("digita "), heroes.read_text()],
                "mapa": [p.last(which) for which in ("mapa passos ", "mapa escolha ", "mapa camadas ", "mapa canto ", "mapa página ", "mapa campo ")] + [fase.read_text()]}

    steps = lambda: p.last("passos ").removeprefix("passos ")  # a fila da cena e das fichas
    painted = lambda: p.last("mapa passos ").removeprefix("mapa passos ")

    def only(desk, before, what):
        """Depois do que se fez, só esta mesa pode ter mudado; sem mesa, nenhuma."""
        now = desks()
        for name in now:
            assert name == desk or now[name] == before[name], f"{what}: era para mexer só em {desk}, e {name} mudou de {before[name]} para {now[name]}"
        print("certo:", what, "e as outras mesas ficaram como estavam" if desk else "e nada mudou")

    p = Program(program, t, "--tela", "1200x700", "--arrumacao", folder / "arrumacao", "--fichas", folder / "fichas", scene, fase, "--foto", folder / "mesas.png", "--limite", "220")
    p.expect(lambda: "PRONTO" in p.said() and p.last("tipo heroi ") and p.last("mapa canto "), "o editor abriu com a cena, as fichas e o mapa lado a lado", 20)
    hand = Hand(t, p)
    assert p.last("teclado ") == "teclado mapa", "o mapa pedido ao abrir recebe o teclado"

    # Escrever numa ficha: as letras são também atalhos do mapa (x, b, g, p) e da cena (w, a, s, d, f), e Delete apaga peça.
    click(spot("tipo heroi "))
    p.expect(lambda: p.last("teclado ") == "teclado fichas" and life() == "120", "um clique nas fichas leva o teclado para elas")
    before = desks()
    click(spot("celula 0 nome "))
    p.expect(lambda: p.last("digita ") == "digita Lia", "a célula do nome abre")
    [t.tap(key) for key in "xbgpwasdf"], t.tap("Delete"), t.button(4), t.button(5), t.tap("Return")
    p.expect(lambda: 'nome = "Liaxbgpwasdf"' in heroes.read_text() and steps() == "1 0", "o que se escreve vai para a ficha")
    only("fichas", before, "escrever numa ficha")

    # Pintar: o primeiro clique no mapa manda o que ainda estava na célula, e já pinta.
    click(spot("celula 0 vida "))
    p.expect(lambda: p.last("digita ") == "digita 120", "a célula da vida abre")
    t.tap("BackSpace"), t.tap("6")
    before = desks()
    click(cell(2, 2))
    p.expect(lambda: p.last("teclado ") == "teclado mapa" and painted() == "1 0" and p.last("digita ") == "digita -" and "vida = 126" in heroes.read_text() and steps() == "2 0", "o clique no mapa pinta, e a célula que estava aberta vale")
    assert desks()["vista"] == before["vista"], "pintar mexeu na cena"
    before = desks()
    hand.carry(cell(1, 3), cell(6, 3)), hand.drop(), t.tap("Delete"), t.tap("7"), chord("Control_L", "d"), t.tap("g")
    p.expect(lambda: painted() == "3 0" and p.last("mapa escolha ").endswith(" sem grade"), "o traço e a grade são dois passos do mapa")
    only("mapa", before, "pintar, e bater as teclas do mapa")
    assert steps() == "2 0", "pintar virou passo da cena"

    # Escrever num campo do mapa, com as letras que são atalhos dele mesmo e da cena.
    before = desks()
    click(spot("mapa botão regioes "))
    p.expect(lambda: p.last("mapa página ").startswith("mapa página regioes") and p.last("mapa botão nova "), "a página das regiões")
    click(spot("mapa botão nova "))
    p.expect(lambda: painted() == "4 0" and p.last("mapa item encontros "), "uma região nova")
    click(spot("mapa item encontros "))
    p.expect(lambda: p.last("mapa campo ") == "mapa campo encontros []", "o campo de quem aparece nela abre, sem letra nenhuma das de antes")
    [t.tap(key) for key in "xbgpwasd5"], t.tap("Delete"), t.tap("BackSpace")
    p.expect(lambda: p.last("mapa campo ") == "mapa campo encontros [xbgpwasd]", "o que se escreve vai para o campo, cada letra uma vez")
    assert painted() == "4 0", f"escrevendo no campo, uma letra valeu como atalho: {painted()}"
    t.tap("Return")
    p.expect(lambda: painted() == "5 0" and p.last("mapa campo ") == "mapa campo -", "Enter muda a região")
    only("mapa", before, "escrever num campo do mapa")
    click(spot("mapa item encontros ")), t.tap("z")
    p.expect(lambda: p.last("mapa campo ") == "mapa campo encontros [xbgpwasdz]", "o campo abre de novo")

    # Mover a peça pela seta. Sair do mapa com o campo aberto larga o que não foi mandado.
    click(spot("linha caixa "))
    p.expect(lambda: p.last("teclado ") == "teclado vista" and p.last("escolhida ") == "escolhida caixa" and p.last("alça mover-x "), "um clique na lista das peças leva o teclado para a cena")
    assert p.last("mapa campo ") == "mapa campo -" and painted() == "5 0", "sair do mapa devia largar o campo aberto, sem mudar nada"
    before, start, tip = desks(), spot("alça mover-x "), spot("alça mover-x ", 3)
    hand.carry(start, (start[0] + 2 * (tip[0] - start[0]), start[1] + 2 * (tip[1] - start[1]))), hand.drop()
    p.expect(lambda: p.last("lugar caixa ") != before["vista"][1] and steps() == "3 0", "a seta leva a peça")
    moved = p.last("lugar caixa ")
    [t.tap(key) for key in "xbgp5"]
    only("vista", before, "mover a peça, e bater nela as teclas do mapa e um número")

    # Desfazer em cada uma: a cena e as fichas têm uma fila só, e o mapa tem a dele.
    before = desks()
    chord("Control_L", "z")
    p.expect(lambda: p.last("lugar caixa ") == "lugar caixa 0 0 0.5", "Ctrl+Z na cena devolve a peça")
    assert steps() == "2 1", steps()
    only("vista", before, "desfazer na cena")
    before = desks()
    click(spot("painel mapa ", 5))
    p.expect(lambda: p.last("teclado ") == "teclado mapa", "a aba do mapa leva o teclado")
    chord("Control_L", "z"), chord("Control_L", "z")
    p.expect(lambda: painted() == "3 2", "Ctrl+Z no mapa tira os nomes e a região")
    only("mapa", before, "desfazer no mapa")
    assert steps() == "2 1", f"desfazer no mapa mexeu na fila da cena: {steps()}"
    before = desks()
    click(spot("tipo heroi ")), chord("Control_L", "z")
    p.expect(lambda: life() == "120" and "vida = 120" in heroes.read_text() and steps() == "1 2", "Ctrl+Z nas fichas devolve a vida")
    only("fichas", before, "desfazer nas fichas")
    chord("Control_L", "y")
    p.expect(lambda: life() == "126" and steps() == "2 1" and painted() == "3 2", "Ctrl+Y nas fichas refaz só a vida")
    click(spot("linha caixa ")), chord("Control_L", "y")
    p.expect(lambda: p.last("lugar caixa ") == moved and steps() == "3 0", "na cena, refaz o lugar da peça")
    click(spot("painel mapa ", 5)), chord("Control_L", "y"), chord("Control_L", "y")
    p.expect(lambda: painted() == "5 0" and steps() == "3 0", "e no mapa, a região e os nomes")

    # Gravar: cada uma grava o seu arquivo.
    before = desks()
    chord("Control_L", "s")
    p.expect(lambda: fase.read_text() != before["mapa"][-1] and p.last("mapa aviso ") == "mapa aviso Gravado em fase.mapa.toml.", "Ctrl+S no mapa grava o mapa")
    only("mapa", before, "gravar o mapa")
    before = desks()
    click(spot("tipo heroi ")), chord("Control_L", "s")
    p.expect(lambda: scene.read_text() != before["vista"][-1] and p.last("aviso ") == "aviso Gravada em sala.cena.toml.", "Ctrl+S nas fichas grava a cena: elas já estão no disco")
    only("vista", before, "gravar a cena")

    # Jogar com um traço pela metade: ele é largado, e até parar nenhuma mesa muda.
    click(spot("painel mapa ", 5))
    before, queues = desks(), (steps(), painted())
    hand.carry(cell(1, 4), cell(4, 4)), t.tap("F5")
    p.expect(lambda: p.last("jogando ") == "jogando sim", "F5 joga, com o mapa em uso e o botão do mouse apertado")
    hand.to(*cell(6, 4)), hand.drop()
    assert p.last("aviso ").startswith("aviso Jogando uma cópia"), p.last("aviso ")
    click(cell(3, 1))
    p.expect(lambda: p.last("aviso ").startswith("aviso Jogando: pare com F5"), "o clique no mapa, jogando, só traz o aviso")
    hand.carry(cell(1, 1), cell(5, 1)), hand.drop(), click(spot("mapa olho chao ")), click(spot("mapa botão nova ")), click(spot("mapa botão grade ")), click(spot("mapa item encontros ")), t.tap("z")
    [click(spot(f"mapa botão {page} ")) for page in ("azulejos", "regras", "mapas", "regioes")]
    [t.tap(key) for key in ("x", "g", "Delete", "5", "Return")], [chord("Control_L", key) for key in "zysd"]
    click(spot("celula 0 vida ")), t.tap("7"), click(spot("linha caixa ")), t.tap("Delete")
    only("", before, "jogando, o mouse e o teclado em cada mesa")
    hand.carry(cell(1, 1), cell(3, 1)), t.tap("F5")
    p.expect(lambda: p.last("jogando ") == "jogando não", "F5 para, com outro arrasto no meio do mapa")
    hand.to(*cell(6, 1)), hand.drop()
    only("", before, "parado o jogo")
    assert (steps(), painted()) == queues, f"o jogo mexeu nas filas: {queues} virou {(steps(), painted())}"
    assert p.last("teclado ") == "teclado mapa", "depois do jogo, o teclado devia ser de quem o tinha"
    t.tap("g")
    p.expect(lambda: painted() == "6 0" and p.last("mapa escolha ").endswith(" com grade"), "e as teclas do mapa voltam a valer")
    click(spot("mapa botão azulejos ")), click(cell(4, 4))
    p.expect(lambda: painted() == "7 0", "e ele volta a se pintar")
    t.tap("F10")
    p.ends_well()
