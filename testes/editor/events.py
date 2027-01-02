# SPDX-License-Identifier: MIT
"""Do projeto novo a um baú que dá um item, na janela do editor, só com o mouse e o teclado, numa tela virtual; depois o jogador anda até ele e o abre.
No caminho: o que está pela metade, a busca das escolhas, o aviso de defeito que leva ao comando, desfazer, trocar de painel sem perder o que se escrevia, o F5,
e o arquivo que outro programa muda. As fotos de cada passo ficam na pasta dada, em 1280 × 720.

Uso: events.py <atelie_editor_window> <jogador> <atelie_compare> <pasta das fotos>"""
import re
import subprocess
import sys
import tempfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent / "motor"))
from hand import Hand  # noqa: E402
from virtual_screen import Program, Screen  # noqa: E402

program, player, compare, photos = sys.argv[1], sys.argv[2], sys.argv[3], Path(sys.argv[4]).resolve()
photos.mkdir(parents=True, exist_ok=True)
NAMES = {" ": "space", ".": "period", ",": "comma", "-": "minus", "!": "exclam", ":": "colon", "{": "braceleft", "}": "braceright"}
SHIFTED = "!:{}"

with tempfile.TemporaryDirectory() as folder, Screen() as t:
    folder = Path(folder)
    subprocess.run([sys.executable, "-B", HERE.parents[1] / "ferramentas/novo.py", "Prova", "--2d", "--em", folder], check=True, timeout=60, stdout=subprocess.DEVNULL)
    game = folder / "prova"
    read = lambda file: (game / file).read_text(encoding="utf-8") if (game / file).is_file() else ""
    chest = lambda: read("eventos/bau.evento.toml")

    def opened(photo):
        """O editor na pasta do jogo, com o painel dos eventos à frente."""
        p = Program(program, t, "--tela", "1280x720", "--arrumacao", folder / "arrumacao", game, "--foto", photos / f"{photo}.png", "--limite", "400")
        p.expect(lambda: "PRONTO" in p.said(), "o editor abriu", 40)
        return p, Hand(t, p)

    def seen():
        """Cada coisa do painel: onde está, se está escolhida, e o texto."""
        found = {}
        for one in p.last("eventos ").removeprefix("eventos ").split("\t"):
            if one.strip():
                name, x, y, lit, *text = one.strip().split(" ", 4)
                found[name] = (int(x), int(y), lit == "*", "".join(text))
        return found

    def click(name):
        p.expect(lambda: name in seen(), f"há onde clicar: {name}", 10)
        hand.to(*seen()[name][:2]), t.button(1)

    def chord(*keys):
        for key in keys[:-1]:
            t.key(key, True)
        t.tap(keys[-1])
        for key in reversed(keys[:-1]):
            t.key(key, False)

    def write(text):
        for c in text:
            if c.isupper() or c in SHIFTED:
                chord("Shift_L", NAMES.get(c, c.lower()))
            else:
                t.tap(NAMES.get(c, c))

    def fill(name, text):
        p.expect(lambda: name in seen(), f"há onde clicar: {name}", 10)
        was = seen()[name][:2]
        hand.to(*was), t.button(1)
        p.expect(lambda: seen().get(name, (*was, False))[2] or seen().get(name, was)[:2] != was, f"{name} abre", 10)
        if not seen().get(name, (0, 0, False))[2]:   # uma lista se fechou acima dele, e ele mudou de lugar antes do clique
            click(name), p.expect(lambda: seen().get(name, (0, 0, False))[2], f"{name} abre", 10)
        chord("Control_L", "a"), write(text), t.tap("Return")

    def panel(name):
        tab = [int(v) for v in p.last(f"painel {name} ").split()[7:9]]
        hand.to(*tab), t.button(1)
        p.expect(lambda: p.last(f"painel {name} ").endswith("frente"), f"o painel {name} vem para a frente", 10)

    p, hand = opened("1-comandos")
    panel("eventos"), click("comecar")
    p.expect(lambda: "[estado]" in read("eventos/estado.toml") and (game / "fichas/item.tipo.toml").is_file(), "Começar prepara o projeto")

    # a peça, com a figura que já há no projeto
    click("ir-pecas"), click("nova-peca")
    p.expect(lambda: seen().get("peca-nome", (0, 0, False))[2], "a peça nova nasce com o nome aberto"), chord("Control_L", "a"), write("Bau"), t.tap("Return")
    fill("peca-lugar", "160, 200"), click("peca-imagem"), write("azul"), click("escolha-arte/azulejos.png"), fill("peca-pedaco", "32, 0, 16, 16"), fill("peca-tamanho", "16, 16")
    click("cria-evento"), p.expect(lambda: p.last("evento aberto ").startswith("evento aberto bau/"), "criar o evento da peça o abre")

    # o que acontece: uma fala, o item, que se cria ali mesmo, e a chave de já aberto
    click("linha-fim"), click("por-fala"), write("Achei uma erva!"), t.tap("Return")
    p.expect(lambda: 'fala "Achei uma erva!"' in chest(), "a fala está no arquivo")
    click("por"), click("por-dar"), write("Erva")
    p.expect(lambda: "cria" in seen() and "metade" in seen(), "o item que não há se oferece para criar, e o comando espera pela metade"), click("cria")
    p.expect(lambda: 'dar "erva"' in chest() and "[erva]" in read("fichas/item.fichas.toml"), "o item nasce nas fichas, e o comando entra")
    click("por"), click("por-ligar"), click("escolha-eu.aberto"), t.tap("Return"), p.expect(lambda: 'ligar "eu.aberto"' in chest(), "a chave da peça entra")
    click("nova-pagina"), click("escolha-eu.aberto"), t.tap("Return"), click("linha-fim"), click("por-fala"), write("Vazio. Erva: {item.erva}"), t.tap("Return")
    p.expect(lambda: "[pagina.pagina-2]" in chest() and "{item.erva}" in chest(), "a segunda página vale com ele aberto")

    # desfazer, refazer, e trocar de painel com um campo aberto
    whole = chest()
    chord("Control_L", "z"), p.expect(lambda: "{item.erva}" not in chest(), "Ctrl+Z desfaz, também no disco")
    chord("Control_L", "y"), p.expect(lambda: chest() == whole, "e Ctrl+Y refaz, igual")
    click("pagina-sempre"), click("linha-1"), click("campo-quem"), write("Bau velho"), panel("fichas")
    p.expect(lambda: 'quem="Bau velho"' in chest(), "ir a outro painel usa o que se escrevia")
    panel("eventos")

    # gravar usa o que ainda está no campo, e fechar também
    click("linha-1"), click("campo-rosto"), click("campo-quem"), chord("Control_L", "a"), write("Arca"), chord("Control_L", "s")
    p.expect(lambda: 'quem="Arca"' in chest(), "Ctrl+S usa o campo aberto")
    click("campo-quem"), chord("Control_L", "a"), write("Bau velho"), t.tap("F10"), p.ends_well()
    assert 'quem="Bau velho"' in chest(), "fechar perdeu o que estava no campo"
    p, hand = opened("1-comandos")
    panel("eventos"), click("evento-bau")

    # outro programa muda o arquivo: o defeito aparece, leva ao comando, e se conserta ali
    (game / "eventos/bau.evento.toml").write_text(chest().replace('dar "erva"', 'dar "sumiu"'), encoding="utf-8")
    p.expect(lambda: "(1)" in seen()["ir-defeitos"][3], "o que outro programa gravou entra, e o defeito se conta na aba"), click("ir-defeitos")
    p.expect(lambda: "sumiu" in seen().get("defeito-1", ("",) * 4)[3], "o defeito se lê"), click("defeito-1")
    p.expect(lambda: p.last("evento aberto ") == "evento aberto bau/sempre 1", "e um clique leva ao comando")
    click("campo-item"), click("escolha-erva"), p.expect(lambda: 'dar "erva"' in chest(), "consertado ali mesmo")
    chord("Control_L", "s"), p.expect(lambda: 'evento.nome = "bau"' in read("cenas/inicio.cena.toml"), "Ctrl+S grava a cena, com a peça ligada ao evento")

    click("linha-1"), p.expect(lambda: "conversa" in seen(), "a fala escolhida se vê como no jogo"), p.expect(lambda: seen()["ir-defeitos"][3] == "Defeitos", "e o defeito some da aba"), t.tap("F10"), p.ends_well()

    # jogando, o painel fica parado: numa cena 3D, que é a que o F5 joga
    (game / "cenas/sala.cena.toml").write_text('[cena]\nformato = 1\ntipo = "3d"\n\n[arca]\nnome = "Arca"\ncolisao.medida = [1, 1, 1]\nevento.nome = "bau"\n', encoding="utf-8")
    p = Program(program, t, "--tela", "1280x720", "--arrumacao", folder / "arrumacao", game / "cenas/sala.cena.toml", "--limite", "400")
    p.expect(lambda: "PRONTO" in p.said(), "o editor abre a outra cena do mesmo jogo", 40)
    hand, before = Hand(t, p), chest()
    panel("eventos"), click("evento-bau"), click("linha-2")
    t.tap("F5"), p.expect(lambda: p.last("jogando ") == "jogando sim", "o jogo começa"), t.tap("Delete"), click("linha-1")
    t.tap("F5"), p.expect(lambda: p.last("jogando ") == "jogando não", "e para")
    assert chest() == before and p.last("evento aberto ") == "evento aberto bau/sempre 1", "durante o jogo, o painel dos eventos se mexeu"
    t.tap("Delete"), p.expect(lambda: 'dar "erva"' not in chest(), "parado o jogo, a tecla vale de novo")
    chord("Control_L", "z"), p.expect(lambda: chest() == before, "e se desfaz"), t.tap("F10"), p.ends_well()

    # fechar não grava a cena: o nome que ela usa não troca, e o que se escreveu vai para o arquivo de sobras. No uso, troca, e a janela diz que falta gravar
    state, left = read("eventos/estado.toml"), folder / "arrumacao/eventos-sem-gravar.txt"
    sign = '[cena]\nformato = 1\ntipo = "2d"\n\n[placa]\nnome = "Placa"\nevento.nome = "placa"\nvalor.texto = "Há {v.sorte}"\n\n[nova]\nnome = "Nova"\nevento.nome = "evento-novo"\n'
    mine = {"cenas/placa.cena.toml": sign, "eventos/estado.toml": '[estado]\nformato = 1\n\n[chaves]\n\n[variaveis]\nsorte = ""\n', "eventos/placa.evento.toml": '[evento]\nformato = 1\n\n[pagina.sempre]\nfaz = """\nfala "eu.texto"\n"""\n'.replace('"""', "'''"),
            "eventos/evento-novo.evento.toml": '[evento]\nformato = 1\nnome = "Evento novo"\n\n[pagina.sempre]\n'}

    def reach(name, near):
        """Rola o formulário em que está `near` até o campo aparecer."""
        for _ in range(20):
            if name in seen():
                return
            hand.to(*seen()[near][:2]), t.button(5), p.wait(lambda: name in seen(), .5)

    def sign_open():
        """O editor na cena da placa, com tudo como no começo."""
        for file, words in mine.items():
            (game / file).write_text(words, encoding="utf-8")
        p = Program(program, t, "--tela", "1280x720", "--arrumacao", folder / "arrumacao", game / "cenas/placa.cena.toml", "--limite", "400")
        p.expect(lambda: "PRONTO" in p.said(), "o editor abre a cena da placa", 40)
        return p, Hand(t, p)

    for steps, field, text, old, new in ((["evento-placa", "do-evento"], "evento-arquivo", "aviso", "eventos/placa.evento.toml", "eventos/aviso.evento.toml"), (["evento-evento-novo", "do-evento"], "evento-titulo", "Carta", "eventos/evento-novo.evento.toml", "eventos/carta.evento.toml"), (["ir-nomes", "variavel-sorte"], "nome-nome", "azar", "", "")):
        for closing in (True, False):
            left.unlink(missing_ok=True)
            p, hand = sign_open()
            panel("eventos")
            for step in steps:
                click(step)
            p.expect(lambda: "evento-titulo" in seen() or "nome-nome" in seen(), "o formulário abre", 10)
            reach(field, "evento-titulo" if field.startswith("evento") else "nome-nome"), click(field), chord("Control_L", "a"), write(text)
            p.expect(lambda: text in seen().get(field, ("",) * 4)[3], f"{field} tem o que se escreveu", 10)
            if closing:
                t.tap("F10"), p.ends_well()
                assert read("cenas/placa.cena.toml") == sign and "azar" not in read("eventos/estado.toml"), "fechar mudou um nome que a cena usa"
                assert not new or (read(old) and not read(new)), f"fechar trocou o nome de {old}"
                said = left.read_text(encoding="utf-8")
                assert said.startswith(f"######## do projeto em {game}") and f"o campo aberto, {field}" in said and f"\n{text}\n" in said, f"o que se escrevia não está nas sobras: {said}"
                continue
            t.tap("Return"), p.expect(lambda: "grava-cena" in seen(), f"{field}: trocado o nome, a janela diz que falta gravar a cena", 10)
            click("grava-cena"), p.expect(lambda: "grava-cena" not in seen(), "e o aviso sai depois de gravar", 10), t.tap("F10"), p.ends_well()
            assert ("{v.azar}" in read("cenas/placa.cena.toml")) if not new else (read(new) and f'evento.nome = "{Path(new).name.split(".")[0]}"' in read("cenas/placa.cena.toml")), "a cena gravada não tem o nome novo"
            assert not left.exists(), "gravado tudo, sobrou o arquivo de sobras"
            if new:
                (game / new).unlink()

    # fechar sem gravar a cena conta o que ficou para trás, e não escreve por cima de um arquivo de sobras que não abre
    p, hand = sign_open()
    left.mkdir(), panel("eventos"), click("ir-nomes"), click("variavel-sorte"), fill("nome-nome", "azar"), p.expect(lambda: "grava-cena" in seen(), "falta gravar", 10), t.tap("F10"), p.ends_well()
    second = left.with_name("eventos-sem-gravar-2.txt")
    assert "placa, valor.texto" in second.read_text(encoding="utf-8") and "{v.azar}" in second.read_text(encoding="utf-8") and left.is_dir(), "a cena que ficou para trás não está nas sobras"
    p, hand = sign_open()
    panel("eventos"), p.expect(lambda: "eventos-sem-gravar.txt e " in p.last("recado dos eventos ") and "eventos-sem-gravar-2.txt" in p.last("recado dos eventos "), "aberto de novo, ele diz onde estão"), t.tap("F10"), p.ends_well()
    left.rmdir(), second.unlink()
    for file in mine:
        (game / file).unlink(missing_ok=True)
    (game / "eventos/estado.toml").write_text(state, encoding="utf-8")

    # as outras fotos do guia, cada uma com o editor aberto de novo: nada se perdeu
    for name, steps in {"2-pecas": ["ir-pecas", "peca-bau"], "3-por": ["evento-bau", "por"], "4-chaves": ["ir-nomes"]}.items():
        p, hand = opened(name)
        panel("eventos")
        for step in steps:
            if step == "peca-bau":
                step = next(one for one in seen() if one.startswith("peca-") and "bau" in seen()[one][3])
            click(step)
        if name == "4-chaves":
            click("nova-chave"), chord("Control_L", "a"), write("porta"), t.tap("Return"), p.expect(lambda: "chave-porta" in seen(), "a chave nova está na lista")
        t.tap("F10"), p.ends_well()

    # quem joga anda até o baú e o abre, duas vezes
    def frames(name, *parts):
        lines = ["atelie-momentos 1", "0.016666668 tela 1280 720 3.7795277"]
        for count, key in parts:
            lines += [f"0.016666668{' tecla ' + key if key else ''}"] * count
        (folder / name).write_text("\n".join(lines) + "\n", encoding="utf-8")
        return folder / name

    def play(name, *parts):
        done = subprocess.run([player, game, "--sem-janela", "--tela", "1280x720", "--repetir", frames(name, *parts), "--foto", photos / f"{name}.png"],
                              env=t.environment | {"XDG_DATA_HOME": str(folder / "pessoa"), "LC_ALL": "pt_BR.UTF-8"}, capture_output=True, text=True, timeout=200)
        assert done.returncode == 0, f"o jogador saiu com {done.returncode}: {done.stdout[-600:]}{done.stderr[-600:]}"

    def changed(one, two):
        done = subprocess.run([compare, photos / f"{one}.png", photos / f"{two}.png"], capture_output=True, text=True)
        assert done.returncode in (0, 1), done.stderr
        found = re.search(r"([\d.]+)%", done.stdout)
        return float(found[1]) if found else 0

    walk, act, wait = (20, "K_RIGHTARROW"), (2, "K_E"), (120, "")
    play("5-perto", (30, ""), walk, wait), play("6-abre", (30, ""), walk, (10, ""), act, wait)
    play("7-vazio", (30, ""), walk, (10, ""), act, wait, act, (30, ""), act, wait)
    assert changed("5-perto", "6-abre") > 2, "o baú não abriu: a fala não aparece"
    assert changed("6-abre", "7-vazio") > .2, "aberto, o baú não mudou de página"
print("do projeto novo ao baú aberto, só pela janela")
